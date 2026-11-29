#include "Loader.hpp"

#include "Log.hpp"
#include "Paths.hpp"
#include "game/Chat.hpp"
#include "game/Client.hpp"
#include "game/Image.hpp"
#include "game/Network.hpp"
#include "game/Offsets.hpp"
#include "game/Tick.hpp"
#include "game/Window.hpp"
#include "php/Runtime.hpp"

#include <windows.h>

#include <format>
#include <optional>
#include <string>
#include <vector>

namespace mammoth::loader {
namespace {

// long enough for a thread inside a disabled hook to leave it before the code goes away
constexpr DWORD kUnloadDelay = 500;

HMODULE self = nullptr;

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
        .uninject = &game::window::request_uninject,
        .send_packet = &game::network::send,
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

// the game sends and receives on its main thread, the window's; singleplayer's server does it on its own thread
bool on_send(const game::network::Packet& packet, std::optional<std::string>& replacement) {
    if (!php::listening(php::Event::DataPacketSend) || !php::on_php_thread()) {
        return false;
    }
    const bool cancelled =
        php::dispatch(php::Event::DataPacketSend, {static_cast<std::int64_t>(packet.id), packet.buffer});
    replacement = php::take_replacement();
    return cancelled;
}

bool on_receive(const game::network::Packet& packet) {
    if (!php::listening(php::Event::DataPacketReceive) || !php::on_php_thread()) {
        return false;
    }
    return php::dispatch(php::Event::DataPacketReceive, {static_cast<std::int64_t>(packet.id), packet.buffer});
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

DWORD WINAPI unload(LPVOID) {
    Sleep(kUnloadDelay);
    FreeLibraryAndExitThread(self, 0);
}

// window thread, between two messages: never inside a php call
void uninject() {
    static bool done = false;
    if (done) {
        return;
    }
    done = true;
    log::info("uninjecting");
    game::tick::uninstall();
    game::network::uninstall();
    const bool restored = game::window::uninstall();
    php::stop();
    if (!restored) {
        log::error("another mod subclassed the window after Mammoth: Mammoth stays loaded, switched off");
        return;
    }
    log::info("Mammoth uninjected");
    HANDLE thread = CreateThread(nullptr, 0, &unload, nullptr, 0, nullptr);
    if (thread != nullptr) {
        CloseHandle(thread);
    }
}

// a changed prologue means another build or another mod's patch: hooking it would crash the game
std::vector<std::string_view> changed_code(const game::Image& image) {
    std::vector<std::string_view> changed;
    for (const offsets::Function& function : offsets::kCode) {
        if (!image.matches(function)) {
            changed.push_back(function.name);
        }
    }
    return changed;
}

}

void start(void* module) {
    self = static_cast<HMODULE>(module);
    paths::init(module);
    log::open(paths::logs() / "mammoth.log");

    const game::Image& image = game::Image::current();
    log::info(std::format("Mammoth loaded into Minecraft {} (offsets for {})", image.build(), offsets::kBuild));

    const auto changed = changed_code(image);
    for (const std::string_view name : changed) {
        log::error(std::format("{} doesn't match this build", name));
    }
    if (!changed.empty()) {
        tell(std::format("Mammoth is made for Minecraft {} and this is {}.\n\n"
                         "Nothing was changed in the game and Mammoth unloaded itself. See logs/mammoth.log.",
                         offsets::kBuild, image.build()));
        FreeLibraryAndExitThread(self, 0);
    }

    game::tick::listen(&on_update);
    if (!game::tick::install()) {
        log::error("couldn't hook the local player's update");
        return;
    }
    if (!game::network::install(&on_send, &on_receive, &php::on_php_thread)) {
        log::error("couldn't hook the network, packet events are off");
    }
    const game::window::Listeners listeners{
        .startup = &boot,
        .key = &on_key,
        .uninject = &uninject,
    };
    if (!game::window::install(listeners)) {
        log::error("couldn't find the game's window");
    }
}

}
