#include "game/Screen.hpp"

#include "game/Hook.hpp"
#include "game/Memory.hpp"
#include "game/Offsets.hpp"
#include "game/abi/String.hpp"

#include <safetyhook.hpp>

#include <chrono>
#include <mutex>

namespace mammoth::game::screen {
namespace {

using Clock = std::chrono::steady_clock;

constexpr std::size_t kMaxName = 96;
// a screen no frame drew for this long is closed
constexpr auto kForgotten = std::chrono::milliseconds(200);
// what the world draws under every screen, never a screen of its own
constexpr std::string_view kHud = "hud_screen";

safetyhook::MidHook render_hook;
std::mutex mutex;
std::string top;
Clock::time_point top_at{};

// ScreenView: its tree, the tree's holder, then the root control and its name
std::string name_of(std::uintptr_t view) {
    const auto& layout = offsets::get().ScreenView;
    const auto tree = memory::read<std::uintptr_t>(view + layout.Tree);
    const auto holder = tree && *tree != 0 ? memory::read<std::uintptr_t>(*tree + layout.TreeHolder) : std::nullopt;
    const auto root = holder && *holder != 0 ? memory::read<std::uintptr_t>(*holder + layout.HolderRoot) : std::nullopt;
    return root && *root != 0 ? abi::read_string(*root + layout.ControlName, kMaxName) : std::string();
}

// at the render's entry, once a frame for every screen on the stack: rcx is the view. a mid hook only reads it and
// lets the game's own code run untouched, whatever else it takes
void on_render(safetyhook::Context& context) {
    std::string name = name_of(context.rcx);
    if (!name.empty() && name != kHud) {
        std::lock_guard lock(mutex);
        top = std::move(name);
        top_at = Clock::now();
    }
}

}

void install() {
    hook::mid_at(render_hook, offsets::get().ScreenView.SetupAndRender, &on_render);
}

void uninstall() {
    (void)render_hook.disable();
}

std::string current() {
    std::lock_guard lock(mutex);
    return Clock::now() - top_at < kForgotten ? top : std::string();
}

}
