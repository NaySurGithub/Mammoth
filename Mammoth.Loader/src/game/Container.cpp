#include "game/Container.hpp"

#include "game/Hook.hpp"
#include "game/Image.hpp"
#include "game/Memory.hpp"
#include "game/Offsets.hpp"
#include "game/Window.hpp"
#include "game/abi/String.hpp"

#include <safetyhook.hpp>

#include <windows.h>

#include <chrono>
#include <functional>
#include <map>
#include <mutex>
#include <utility>

namespace mammoth::game::container {
namespace {

using Clock = std::chrono::steady_clock;

// a screen no tick reached for this long is closed
constexpr auto kForgotten = std::chrono::milliseconds(300);
// more than any container has, a double chest is 54
constexpr int kMaxSlots = 64;
// what the screens use, read every tick they have them
constexpr const char* kCollections[] = {"container_items", "inventory_items", "hotbar_items", "armor_items",
                                        "offhand_items"};
// a collection no screen has: the slot getter hands back its empty stack for it
constexpr std::string_view kNoCollection = "mammoth.no_collection";

struct ShiftClickClosure {
    const void* table = nullptr;
    void* controller = nullptr;
};

// the drop button's amount: {1, 0} the whole stack, {1, 2} one item, handed over by pointer
struct DropAmount {
    std::int32_t count = 1;
    std::int32_t kind = 0;
    bool flag = false;
};

safetyhook::InlineHook tick_hook;
std::mutex mutex;
Clock::time_point ticked_at{};
std::optional<world::BlockPosition> container_block;
std::map<std::string, std::vector<std::optional<inventory::Item>>> snapshot;
std::vector<std::function<void(void* controller)>> clicks;

template <typename Function>
Function at(const offsets::Function& function) {
    return Image::current().matches(function) ? reinterpret_cast<Function>(Image::current().resolve(function.rva))
                                              : nullptr;
}

std::uintptr_t manager_of(void* controller) {
    return memory::read<std::uintptr_t>(reinterpret_cast<std::uintptr_t>(controller) +
                                        offsets::get().ContainerScreen.Manager)
        .value_or(0);
}

std::uintptr_t slot_stack(std::uintptr_t manager, std::string_view collection, int slot) {
    using GetSlot = std::uintptr_t (*)(std::uintptr_t manager, const abi::String* collection, int slot);
    const auto get = at<GetSlot>(offsets::get().ContainerScreen.GetSlot);
    if (get == nullptr || manager == 0) {
        return 0;
    }
    const abi::String name(collection);
    return get(manager, &name, slot);
}

// game thread, in the screen's tick
void read(void* controller) {
    const std::uintptr_t manager = manager_of(controller);
    const std::uintptr_t empty = slot_stack(manager, kNoCollection, 0);
    std::map<std::string, std::vector<std::optional<inventory::Item>>> seen;
    for (const char* collection : kCollections) {
        std::vector<std::optional<inventory::Item>> slots;
        // past its last slot a collection hands back the same empty stack a missing one does
        for (int slot = 0; slot < kMaxSlots; ++slot) {
            const std::uintptr_t stack = slot_stack(manager, collection, slot);
            if (stack == 0 || stack == empty) {
                break;
            }
            slots.push_back(inventory::item_at(stack));
        }
        if (!slots.empty()) {
            seen.emplace(collection, std::move(slots));
        }
    }
    const auto self = reinterpret_cast<std::uintptr_t>(controller);
    const auto kind = memory::read<std::int32_t>(self + offsets::get().ContainerScreen.Kind);
    const auto position = memory::read<world::BlockPosition>(self + offsets::get().ContainerScreen.BlockPosition);
    std::lock_guard lock(mutex);
    snapshot = std::move(seen);
    // the inventory is opened at your feet like a block; it is the only screen that shows the armor
    const bool inventory = snapshot.contains("armor_items");
    container_block = kind == offsets::get().ContainerScreen.BlockKind && !inventory ? position : std::nullopt;
    ticked_at = Clock::now();
}

std::uint32_t on_tick(void* controller) {
    const auto result = tick_hook.call<std::uint32_t>(controller);
    std::vector<std::function<void(void*)>> pending;
    {
        std::lock_guard lock(mutex);
        pending.swap(clicks);
    }
    for (const auto& click : pending) {
        click(controller);
    }
    read(controller);
    return result;
}

void queue(std::function<void(void* controller)> click) {
    std::lock_guard lock(mutex);
    clicks.push_back(std::move(click));
}

}

void install() {
    hook::inline_at(tick_hook, offsets::get().ContainerScreen.Tick, reinterpret_cast<void*>(&on_tick));
}

void uninstall() {
    (void)tick_hook.disable();
}

bool open() {
    std::lock_guard lock(mutex);
    return Clock::now() - ticked_at < kForgotten;
}

std::optional<world::BlockPosition> block() {
    std::lock_guard lock(mutex);
    return Clock::now() - ticked_at < kForgotten ? container_block : std::nullopt;
}

std::vector<std::optional<inventory::Item>> items(const std::string& collection) {
    std::lock_guard lock(mutex);
    const auto found = snapshot.find(collection);
    return Clock::now() - ticked_at < kForgotten && found != snapshot.end() ? found->second
                                                                            : std::vector<std::optional<inventory::Item>>();
}

std::vector<std::string> collections() {
    std::lock_guard lock(mutex);
    std::vector<std::string> names;
    if (Clock::now() - ticked_at < kForgotten) {
        for (const auto& [name, slots] : snapshot) {
            names.push_back(name);
        }
    }
    return names;
}

void shift_click(std::string collection, int slot) {
    queue([collection = std::move(collection), slot](void* controller) {
        using ShiftClick = std::uint64_t (*)(const void* closure, const void*, const abi::String* collection,
                                             const int* slot);
        if (const auto click = at<ShiftClick>(offsets::get().ContainerScreen.ShiftClick)) {
            const ShiftClickClosure closure{nullptr, controller};
            const abi::String name(collection);
            click(&closure, nullptr, &name, &slot);
        }
    });
}

void swap(std::string from, int from_slot, std::string to, int to_slot) {
    queue([from = std::move(from), from_slot, to = std::move(to), to_slot](void* controller) {
        // the number key swap: select one slot, press the other, put the old selection back
        using AssignSlot = void (*)(std::uintptr_t selected, const abi::String* collection, int slot);
        using PressSlot = std::uint64_t (*)(void* controller, const abi::String* collection, int slot);
        using RestoreSelection = void (*)(void* controller);
        const auto& layout = offsets::get().ContainerScreen;
        const auto assign = at<AssignSlot>(layout.AssignSlot);
        const auto restore = at<RestoreSelection>(layout.RestoreSelection);
        const auto self = reinterpret_cast<std::uintptr_t>(controller);
        const auto vtable = memory::read<std::uintptr_t>(self);
        const auto press = vtable ? memory::read<std::uintptr_t>(*vtable + layout.PressSlot) : std::nullopt;
        if (assign == nullptr || restore == nullptr || !press || !Image::current().contains_code(*press)) {
            return;
        }
        const abi::String source(from);
        const abi::String target(to);
        assign(self + layout.SelectedSlot, &source, from_slot);
        reinterpret_cast<PressSlot>(*press)(controller, &target, to_slot);
        restore(controller);
    });
}

void drop(std::string collection, int slot, bool whole_stack) {
    queue([collection = std::move(collection), slot, whole_stack](void* controller) {
        using DropSlot = void (*)(void* controller, const abi::String* collection, int slot, const DropAmount* amount);
        if (const auto drop_slot = at<DropSlot>(offsets::get().ContainerScreen.DropSlot)) {
            const abi::String name(collection);
            const DropAmount amount{1, whole_stack ? 0 : 2, false};
            drop_slot(controller, &name, slot, &amount);
        }
    });
}

void close() {
    if (HWND window = window::handle()) {
        PostMessageW(window, WM_KEYDOWN, VK_ESCAPE, 0x00010001);
        PostMessageW(window, WM_KEYUP, VK_ESCAPE, static_cast<LPARAM>(0xC0010001));
    }
}

}
