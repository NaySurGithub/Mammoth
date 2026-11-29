#include "Loader.hpp"

#include "Log.hpp"
#include "Paths.hpp"
#include "game/Chat.hpp"
#include "game/Client.hpp"
#include "game/Image.hpp"
#include "game/Offsets.hpp"
#include "game/Tick.hpp"
#include "game/Window.hpp"
#include "php/Runtime.hpp"

#include <windows.h>

#include <format>
#include <string>
#include <vector>

namespace mammoth::loader {
namespace {

void tell(const std::string& text) {
    const int length = MultiByteToWideChar(CP_UTF8, 0, text.data(), static_cast<int>(text.size()), nullptr, 0);
    std::wstring wide(static_cast<std::size_t>(length), L'\0');
    MultiByteToWideChar(CP_UTF8, 0, text.data(), static_cast<int>(text.size()), wide.data(), length);
    MessageBoxW(nullptr, wide.c_str(), L"Mammoth", MB_OK | MB_ICONWARNING | MB_TOPMOST | MB_SETFOREGROUND);
}

// window thread: php starts here and never runs anywhere else
void boot() {
    const php::Bindings bindings{
        .send_message = &game::chat::queue,
        .in_world = &game::tick::in_world,
        .grab_cursor = &game::client::grab_cursor,
        .release_cursor = &game::client::release_cursor,
    };
    if (!php::start(paths::php() / "ext", bindings)) {
        log::error("PHP failed to start");
        return;
    }
    log::info("PHP started");
    const auto bootstrap = paths::framework() / "bootstrap.php";
    if (!php::execute(bootstrap)) {
        log::error(std::format("{} failed", bootstrap.string()));
    }
}

bool on_key(const game::window::Key& key) {
    using game::window::KeyAction;
    const php::Event event = key.action == KeyAction::Press ? php::Event::KeyPress
        : key.action == KeyAction::Held                     ? php::Event::KeyHeld
                                                            : php::Event::KeyRelease;
    if (!php::listening(event)) {
        return false;
    }
    return php::dispatch(event, {static_cast<std::int64_t>(key.code)});
}

// game thread
void on_update(std::uintptr_t local_player, float* turn) {
    game::client::remember(local_player);
    game::chat::flush(local_player);

    if (turn == nullptr || (turn[0] == 0.0F && turn[1] == 0.0F) || !php::listening(php::Event::PlayerTurn)) {
        return;
    }
    // php lives on the window thread; if the game ever updates elsewhere, the event stays off instead of racing
    if (!php::on_php_thread()) {
        static bool warned = false;
        if (!warned) {
            warned = true;
            log::error("the game updates off the window thread, PlayerTurnEvent can't be raised");
        }
        return;
    }
    if (php::dispatch(php::Event::PlayerTurn, {static_cast<double>(turn[0]), static_cast<double>(turn[1])})) {
        turn[0] = 0.0F;
        turn[1] = 0.0F;
    }
}

// a changed prologue means another build or another mod's patch: hooking it would crash the game
std::vector<std::string_view> changed_functions(const game::Image& image) {
    std::vector<std::string_view> changed;
    for (const offsets::Function& function : offsets::kFunctions) {
        if (!image.matches(function)) {
            changed.push_back(function.name);
        }
    }
    return changed;
}

}

void start(void* module) {
    paths::init(module);
    log::open(paths::logs() / "mammoth.log");

    const game::Image& image = game::Image::current();
    log::info(std::format("Mammoth loaded into Minecraft {} (offsets for {})", image.build(), offsets::kBuild));

    const auto changed = changed_functions(image);
    for (const std::string_view name : changed) {
        log::error(std::format("{} doesn't match this build", name));
    }
    if (!changed.empty()) {
        tell(std::format("Mammoth is made for Minecraft {} and this is {}.\n\n"
                         "Nothing was changed in the game. See logs/mammoth.log for details.",
                         offsets::kBuild, image.build()));
        return;
    }

    game::tick::listen(&on_update);
    if (!game::tick::install()) {
        log::error("couldn't hook the local player's update");
        return;
    }
    if (!game::window::install(&boot, &on_key)) {
        log::error("couldn't find the game's window");
    }
}

}
