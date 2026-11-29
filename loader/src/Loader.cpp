#include "Loader.hpp"

#include "Log.hpp"
#include "Paths.hpp"
#include "game/Chat.hpp"
#include "game/Image.hpp"
#include "game/Offsets.hpp"
#include "game/Tick.hpp"
#include "php/Runtime.hpp"

#include <windows.h>

#include <deque>
#include <format>
#include <string>
#include <vector>

namespace mammoth::loader {
namespace {

bool booted = false;
// the chat only exists once the hud is up
std::deque<std::string> waiting;

void tell(const std::string& text) {
    const int length = MultiByteToWideChar(CP_UTF8, 0, text.data(), static_cast<int>(text.size()), nullptr, 0);
    std::wstring wide(static_cast<std::size_t>(length), L'\0');
    MultiByteToWideChar(CP_UTF8, 0, text.data(), static_cast<int>(text.size()), wide.data(), length);
    MessageBoxW(nullptr, wide.c_str(), L"Mammoth", MB_OK | MB_ICONWARNING | MB_TOPMOST | MB_SETFOREGROUND);
}

// php starts on the game thread, the only one it ever runs on
void boot() {
    if (!php::start(paths::php() / "ext")) {
        log::error("PHP failed to start");
        waiting.emplace_back("§cMammoth: PHP failed to start, see logs/mammoth.log");
        return;
    }
    log::info("PHP started");
    const auto bootstrap = paths::framework() / "bootstrap.php";
    if (!php::execute(bootstrap)) {
        log::error(std::format("{} failed", bootstrap.string()));
    }
}

void on_tick(std::uintptr_t local_player) {
    if (!booted) {
        booted = true;
        boot();
    }
    for (std::string& line : php::take_lines()) {
        log::info(std::format("php: {}", line));
        waiting.push_back(std::move(line));
    }
    while (!waiting.empty() && game::chat::show(local_player, waiting.front())) {
        waiting.pop_front();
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

    game::tick::listen(&on_tick);
    if (!game::tick::install()) {
        log::error("couldn't hook the game thread");
        return;
    }
    log::info("waiting for a world to start PHP");
}

}
