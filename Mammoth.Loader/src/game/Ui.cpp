#include "game/Ui.hpp"

#include "game/Hook.hpp"
#include "game/Image.hpp"
#include "game/Memory.hpp"
#include "game/Offsets.hpp"
#include "game/abi/NonOwnerPointer.hpp"
#include "game/abi/SharedCount.hpp"
#include "game/abi/String.hpp"

#include <safetyhook.hpp>

#include <algorithm>
#include <array>
#include <atomic>
#include <cstddef>
#include <string>
#include <type_traits>
#include <vector>

namespace mammoth::game::ui {
namespace {

struct SceneFactory;
struct SceneStack;

// msvc std::shared_ptr: the object, then its control block
struct SharedPointer {
    void* object = nullptr;
    abi::SharedCount* count = nullptr;

    SharedPointer() = default;
    SharedPointer(const SharedPointer&) = delete;
    SharedPointer& operator=(const SharedPointer&) = delete;

    ~SharedPointer() {
        if (count != nullptr) {
            count->release();
        }
    }

    // handed over by value: the callee has released it
    void moved() {
        object = nullptr;
        count = nullptr;
    }
};

constexpr std::uint32_t kButtonEvent = 1;
// the button state the game's click handlers are registered for
constexpr std::uint8_t kButtonClicked = 1;
constexpr std::uint32_t kLastFormId = kFirstFormId + 0xFFFF;

Listeners listeners{};
// mid hooks at the functions' first instruction: they read the arguments without depending on how many there are
safetyhook::MidHook event_hook;
safetyhook::MidHook response_hook;
safetyhook::MidHook cancel_hook;
// the client a menu's controller belongs to: menus have no local player to find it through
std::atomic<std::uintptr_t> menu_client{0};

// the button event last seen and the controllers it reached, ui thread only
std::uintptr_t last_event = 0;
std::array<std::uintptr_t, 8> delivered{};
std::size_t delivered_count = 0;

struct QueuedForm {
    std::uint32_t id;
    std::string json;
};

// game thread only
std::vector<QueuedForm> queued;

bool owned(std::uint32_t id) {
    return id >= kFirstFormId && id <= kLastFormId;
}

bool is_client(std::uintptr_t client) {
    const std::uintptr_t vtable =
        Image::current().resolve(static_cast<std::uintptr_t>(offsets::get().ClientInstance.Vtable));
    return client != 0 && offsets::get().ClientInstance.Vtable != 0 && memory::read<std::uintptr_t>(client) == vtable;
}

void remember_client(std::uintptr_t controller) {
    const offsets::Table& table = offsets::get();
    const auto model = memory::read<std::uintptr_t>(controller + table.ScreenController.Model);
    const auto client =
        model && *model != 0 ? memory::read<std::uintptr_t>(*model + table.ScreenModel.Client) : std::nullopt;
    if (client && is_client(*client)) {
        menu_client.store(*client, std::memory_order_relaxed);
    }
}

// resumed at a function's first instruction, returns to its caller as if the function had run
[[gnu::naked]] void return_to_caller() {
    asm("ret");
}

void skip_function(safetyhook::Context& context) {
    context.rip = reinterpret_cast<std::uintptr_t>(&return_to_caller);
}

// A screen hands each event to all its controllers, one after another: a press is the first time an event reaches
// a controller. The same controller seeing that address again is a new event in reused memory.
bool first_delivery(std::uintptr_t event, std::uintptr_t controller) {
    if (event == last_event && delivered_count < delivered.size() &&
        std::find(delivered.begin(), delivered.begin() + delivered_count, controller) ==
            delivered.begin() + delivered_count) {
        delivered[delivered_count++] = controller;
        return false;
    }
    last_event = event;
    delivered[0] = controller;
    delivered_count = 1;
    return true;
}

void on_event(safetyhook::Context& context) {
    const std::uintptr_t controller = context.rcx;
    const std::uintptr_t event = context.rdx;
    if (menu_client.load(std::memory_order_relaxed) == 0) {
        // any input of a menu, the mouse moving included, finds the client before a button is pressed
        remember_client(controller);
    }
    if (event != 0 && memory::read<std::uint32_t>(event) == kButtonEvent && first_delivery(event, controller)) {
        remember_client(controller);
        // a button sends other events than its click, now and then, under the same hash
        if (memory::read<std::uint8_t>(event + offsets::get().ScreenController.ButtonState) != kButtonClicked) {
            return;
        }
        if (const auto hash = memory::read<std::uint32_t>(event + 8)) {
            listeners.button(*hash);
        }
    }
}

// Json::FastWriter's text of a response the game built
std::string to_json(const void* value) {
    const offsets::Table& table = offsets::get();
    const Image& image = Image::current();
    // vtable and its document string, with room to spare
    alignas(16) std::array<std::byte, 128> writer{};
    alignas(16) std::array<std::byte, 32> text{};
    reinterpret_cast<void (*)(void*)>(image.resolve(table.Json.FastWriter.rva))(writer.data());
    reinterpret_cast<void (*)(void*, void*, const void*)>(image.resolve(table.Json.Write.rva))(writer.data(),
                                                                                               text.data(), value);
    const auto* string = reinterpret_cast<const abi::String*>(text.data());
    std::string json(string->view());
    // both strings came from the game's heap
    const auto release = [&](std::byte* bytes) {
        const auto capacity = *reinterpret_cast<std::size_t*>(bytes + 24);
        if (capacity < 16) {
            return;
        }
        auto* buffer = *reinterpret_cast<std::byte**>(bytes);
        // msvc's big allocations keep their real start just before the aligned buffer
        if (capacity + 1 >= 0x1000) {
            buffer = *reinterpret_cast<std::byte**>(buffer - 8);
        }
        reinterpret_cast<void (*)(void*)>(image.resolve(table.Allocator.Delete.rva))(buffer);
    };
    release(text.data());
    release(writer.data() + 8);
    return json;
}

// (model, int formId, Json::Value response): a Mammoth form's answer goes to its plugin instead of a server
void on_response(safetyhook::Context& context) {
    const auto id = static_cast<std::uint32_t>(context.rdx);
    if (!owned(id)) {
        return;
    }
    auto* value = reinterpret_cast<void*>(context.r8);
    // the response was handed over by value: the callee frees it, here as in the game's own function
    const std::string json = to_json(value);
    reinterpret_cast<void (*)(void*)>(Image::current().resolve(offsets::get().Json.DestroyValue.rva))(value);
    skip_function(context);
    listeners.form(id, json, -1);
}

// (model, int formId, uint8 reason)
void on_cancel(safetyhook::Context& context) {
    const auto id = static_cast<std::uint32_t>(context.rdx);
    if (!owned(id)) {
        return;
    }
    skip_function(context);
    listeners.form(id, {}, static_cast<int>(context.r8 & 0xFF));
}

template <typename T>
T* vtable_call(std::uintptr_t object, std::uintptr_t slot) {
    const auto vtable = memory::read<std::uintptr_t>(object);
    const auto function = vtable ? memory::read<std::uintptr_t>(*vtable + slot) : std::nullopt;
    if (!function || !Image::current().contains_code(*function)) {
        return nullptr;
    }
    return reinterpret_cast<T*>(*function);
}

bool open(std::uint32_t id, std::string_view json, bool in_world, std::uintptr_t world_client) {
    const offsets::Table& table = offsets::get();
    const std::uintptr_t client = in_world ? world_client : menu_client.load(std::memory_order_relaxed);
    if (!is_client(client)) {
        return false;
    }
    using GetFactory = SceneFactory* (*)(std::uintptr_t client);
    using GetStack = void (*)(std::uintptr_t client, abi::NonOwnerPointer<SceneStack>* out);
    using Create = void (*)(SceneFactory*, SharedPointer* out, std::uint32_t id, const abi::String* json);
    // the screen is passed by value, as msvc does: a pointer to the caller's copy, which the callee destroys
    using Push = void (*)(SceneStack*, SharedPointer* screen, bool);

    auto* get_factory = vtable_call<std::remove_pointer_t<GetFactory>>(client, table.ClientInstance.GetSceneFactory);
    // a server's forms go over the world; the menus have their own stack, the one that gets the input there
    auto* get_stack = vtable_call<std::remove_pointer_t<GetStack>>(
        client, in_world ? table.ClientInstance.GetClientSceneStack : table.ClientInstance.GetMainSceneStack);
    if (get_factory == nullptr || get_stack == nullptr) {
        return false;
    }
    SceneFactory* factory = get_factory(client);
    abi::NonOwnerPointer<SceneStack> stack;
    get_stack(client, &stack);
    if (factory == nullptr || stack.get() == nullptr) {
        return false;
    }
    auto* push = vtable_call<std::remove_pointer_t<Push>>(reinterpret_cast<std::uintptr_t>(stack.get()),
                                                          table.SceneStack.PushScreen);
    if (push == nullptr) {
        return false;
    }
    const abi::String text(json);
    SharedPointer screen;
    reinterpret_cast<Create>(Image::current().resolve(table.SceneFactory.CreateServerFormScreen.rva))(factory, &screen,
                                                                                                      id, &text);
    if (screen.object == nullptr) {
        return false;
    }
    push(stack.get(), &screen, false);
    screen.moved();
    return true;
}

}

void install(const Listeners& wanted) {
    listeners = wanted;
    hook::mid_at(event_hook, offsets::get().ScreenController.HandleEvent, &on_event);
    hook::mid_at(response_hook, offsets::get().ScreenModel.SendFormResponse, &on_response);
    hook::mid_at(cancel_hook, offsets::get().ScreenModel.SendFormCancel, &on_cancel);
}

void uninstall() {
    (void)event_hook.disable();
    (void)response_hook.disable();
    (void)cancel_hook.disable();
}

bool show_form(std::uint32_t id, std::string_view json, bool in_world, std::uintptr_t world_client) {
    const std::uintptr_t client = in_world ? world_client : menu_client.load(std::memory_order_relaxed);
    if (!owned(id) || !response_hook || !cancel_hook || !is_client(client) ||
        !Image::current().matches(offsets::get().SceneFactory.CreateServerFormScreen)) {
        return false;
    }
    queued.push_back({id, std::string(json)});
    return true;
}

std::uintptr_t last_menu_client() {
    return menu_client.load(std::memory_order_relaxed);
}

void flush(bool in_world, std::uintptr_t world_client) {
    // a form's own answer may queue the next one
    std::vector<QueuedForm> forms;
    forms.swap(queued);
    for (const QueuedForm& form : forms) {
        if (!open(form.id, form.json, in_world, world_client)) {
            listeners.form(form.id, {}, kNotShown);
        }
    }
}

}
