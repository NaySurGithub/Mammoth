#include "game/Chat.hpp"

#include "game/Hook.hpp"
#include "game/Image.hpp"
#include "game/Memory.hpp"
#include "game/Offsets.hpp"
#include "game/abi/NonOwnerPointer.hpp"
#include "game/abi/String.hpp"

#include <safetyhook.hpp>

#include <deque>
#include <mutex>
#include <string>

namespace mammoth::game::chat {
namespace {

struct GuiData;

using GetGuiData = void (*)(std::uintptr_t client, abi::NonOwnerPointer<GuiData>* out);

std::mutex mutex;
std::deque<std::string> waiting;
safetyhook::InlineHook display_hook;
safetyhook::InlineHook send_hook;
Listener receive_listener = nullptr;
Listener send_listener = nullptr;

// lines Mammoth shows go past the hook, plugins never see their own messages come back
void display(GuiData* gui, const abi::String* message, const void* filtered, const abi::String* tts, int type) {
    if (display_hook) {
        display_hook.call<void>(gui, message, filtered, tts, type);
        return;
    }
    using Display = void (*)(GuiData*, const abi::String*, const void*, const abi::String*, int);
    reinterpret_cast<Display>(Image::current().resolve(offsets::get().GuiData.DisplayClientMessage.rva))(
        gui, message, filtered, tts, type);
}

bool show(std::uintptr_t local_player, std::string_view text) {
    if (!Image::current().matches(offsets::get().GuiData.DisplayClientMessage) && !display_hook) {
        return false;
    }
    const auto client = memory::read<std::uintptr_t>(local_player + offsets::get().LocalPlayer.Client);
    const auto vtable = client ? memory::read<std::uintptr_t>(*client) : std::nullopt;
    const auto getter =
        vtable ? memory::read<std::uintptr_t>(*vtable + offsets::get().ClientInstance.GetGuiData) : std::nullopt;
    if (!getter || !Image::current().contains_code(*getter)) {
        return false;
    }

    abi::NonOwnerPointer<GuiData> gui;
    reinterpret_cast<GetGuiData>(*getter)(*client, &gui);
    if (gui.get() == nullptr) {
        return false;
    }

    const abi::String message(text);
    const abi::EmptyOptionalString filtered;
    abi::String tts;
    display(gui.get(), &message, &filtered, &tts, offsets::get().GuiData.ClientMessageType);
    return true;
}

void on_display(GuiData* gui, const abi::String* message, const void* filtered, const abi::String* tts, int type) {
    std::optional<std::string> replacement;
    if (message != nullptr && receive_listener(message->view(), replacement)) {
        return;
    }
    if (!replacement) {
        display_hook.call<void>(gui, message, filtered, tts, type);
        return;
    }
    // the filtered copy would be shown instead of ours
    const abi::String replaced(*replacement);
    const abi::EmptyOptionalString no_filter;
    display_hook.call<void>(gui, &replaced, &no_filter, tts, type);
}

std::uintptr_t on_send(std::uintptr_t model, const abi::String* message) {
    std::optional<std::string> replacement;
    if (message != nullptr && send_listener(message->view(), replacement)) {
        // the chat box closes and clears as if the line went out
        return 1;
    }
    if (!replacement) {
        return send_hook.call<std::uintptr_t>(model, message);
    }
    const abi::String replaced(*replacement);
    return send_hook.call<std::uintptr_t>(model, &replaced);
}

}

void install(Listener on_receive, Listener on_send_message) {
    receive_listener = on_receive;
    send_listener = on_send_message;
    hook::inline_at(display_hook, offsets::get().GuiData.DisplayClientMessage, reinterpret_cast<void*>(&on_display));
    hook::inline_at(send_hook, offsets::get().ChatScreen.SendChatMessage, reinterpret_cast<void*>(&on_send));
}

void uninstall() {
    (void)display_hook.disable();
    (void)send_hook.disable();
}

void queue(std::string_view text) {
    std::lock_guard lock(mutex);
    waiting.emplace_back(text);
}

void flush(std::uintptr_t local_player) {
    std::lock_guard lock(mutex);
    while (!waiting.empty() && show(local_player, waiting.front())) {
        waiting.pop_front();
    }
}

}
