#include "game/Chat.hpp"

#include "game/Image.hpp"
#include "game/Memory.hpp"
#include "game/Offsets.hpp"
#include "game/abi/NonOwnerPointer.hpp"
#include "game/abi/String.hpp"

#include <deque>
#include <mutex>
#include <string>

namespace mammoth::game::chat {
namespace {

struct GuiData;

using GetGuiData = void (*)(std::uintptr_t client, abi::NonOwnerPointer<GuiData>* out);
using DisplayClientMessage = void (*)(GuiData* gui, const abi::String* message,
                                      const abi::EmptyOptionalString* filtered, const abi::String* tts, int type);

std::mutex mutex;
std::deque<std::string> waiting;

bool show(std::uintptr_t local_player, std::string_view text) {
    const Image& image = Image::current();

    const auto client = memory::read<std::uintptr_t>(local_player + offsets::LocalPlayer::Client);
    const auto vtable = client ? memory::read<std::uintptr_t>(*client) : std::nullopt;
    const auto getter =
        vtable ? memory::read<std::uintptr_t>(*vtable + offsets::ClientInstance::GetGuiData) : std::nullopt;
    if (!getter || !image.contains_code(*getter)) {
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
    const auto display =
        reinterpret_cast<DisplayClientMessage>(image.resolve(offsets::GuiData::DisplayClientMessage.rva));
    display(gui.get(), &message, &filtered, &tts, offsets::GuiData::ClientMessageType);
    return true;
}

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
