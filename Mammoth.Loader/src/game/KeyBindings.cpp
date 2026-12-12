#include "game/KeyBindings.hpp"

#include "game/GameFolder.hpp"

#include <charconv>
#include <fstream>
#include <string_view>

namespace mammoth::game::key_bindings {
namespace {

// the keyboard and mouse scheme; the others are the gamepad's and touch's
constexpr std::string_view kPrefix = "keyboard_type_0_key.";

}

std::vector<std::pair<std::string, std::vector<int>>> read() {
    std::vector<std::pair<std::string, std::vector<int>>> bindings;
    const auto folder = game_folder::settings();
    if (!folder) {
        return bindings;
    }
    std::ifstream in(*folder / "options.txt");
    for (std::string line; std::getline(in, line);) {
        const std::string_view text(line);
        const std::size_t colon = text.find(':');
        if (!text.starts_with(kPrefix) || colon == std::string_view::npos) {
            continue;
        }
        std::vector<int> keys;
        // one key or several, by commas; 0 is no key
        std::string_view rest = text.substr(colon + 1);
        while (!rest.empty()) {
            const std::size_t comma = rest.find(',');
            const std::string_view part = rest.substr(0, comma);
            int key = 0;
            const auto [end, error] = std::from_chars(part.data(), part.data() + part.size(), key);
            if (error == std::errc() && key != 0) {
                keys.push_back(key);
            }
            rest = comma == std::string_view::npos ? std::string_view() : rest.substr(comma + 1);
        }
        bindings.emplace_back(std::string(text.substr(kPrefix.size(), colon - kPrefix.size())), std::move(keys));
    }
    return bindings;
}

}
