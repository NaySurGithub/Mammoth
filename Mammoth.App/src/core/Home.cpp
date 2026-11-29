#include "core/Home.hpp"

#include "platform/Platform.hpp"

#include <nlohmann/json.hpp>

#include <cstdlib>
#include <fstream>

namespace mammoth::app::home {
namespace {

// what the player owns in the directory, never overwritten by the runtime
bool owned(const std::filesystem::path& relative) {
    const std::string first = relative.begin()->string();
    return first == "plugins" || first == "plugin_data" || first == "logs" || first == "mammoth.json";
}

}

const std::filesystem::path& directory() {
    static const std::filesystem::path path = [] {
        const char* override = std::getenv("MAMMOTH_HOME");
        // absolute now: GLFW moves the working directory into the bundle on macOS
        return override != nullptr && *override != '\0' ? std::filesystem::absolute(override) : platform::data_directory();
    }();
    return path;
}

std::filesystem::path plugins() {
    return directory() / "plugins";
}

std::filesystem::path log_file() {
    return directory() / "logs" / "mammoth.log";
}

void install_runtime() {
    std::error_code error;
    std::filesystem::create_directories(plugins(), error);
    const std::filesystem::path runtime = platform::bundled_runtime();
    if (runtime.empty() || std::filesystem::equivalent(runtime, directory(), error)) {
        return;
    }
    for (const auto& entry : std::filesystem::recursive_directory_iterator(runtime, error)) {
        const auto relative = entry.path().lexically_relative(runtime);
        if (owned(relative)) {
            continue;
        }
        const auto target = directory() / relative;
        if (entry.is_directory()) {
            std::filesystem::create_directories(target, error);
            continue;
        }
        // a file the same size and no older is the same file
        if (std::filesystem::exists(target, error) && std::filesystem::file_size(target, error) == entry.file_size() &&
            std::filesystem::last_write_time(target, error) >= entry.last_write_time()) {
            continue;
        }
        std::filesystem::copy_file(entry.path(), target, std::filesystem::copy_options::overwrite_existing, error);
    }
}

bool runtime_installed() {
    return std::filesystem::exists(directory() / "Mammoth.dll") &&
           std::filesystem::exists(directory() / "MammothLauncher.exe");
}

Settings load_settings() {
    Settings settings;
    std::ifstream input(directory() / "mammoth.json");
    const auto json = nlohmann::json::parse(input, nullptr, false);
    if (!json.is_object()) {
        return settings;
    }
    if (const auto disabled = json.find("disabled"); disabled != json.end() && disabled->is_array()) {
        for (const auto& name : *disabled) {
            if (name.is_string()) {
                settings.disabled.insert(name.get<std::string>());
            }
        }
    }
    const std::string theme = json.value("theme", "system");
    settings.theme = theme == "light" ? Theme::Light : theme == "dark" ? Theme::Dark : Theme::System;
    settings.auto_reload = json.value("autoReload", false);
    return settings;
}

void save_settings(const Settings& settings) {
    std::ifstream input(directory() / "mammoth.json");
    auto json = nlohmann::json::parse(input, nullptr, false);
    input.close();
    // keys the app doesn't know stay as they are
    if (!json.is_object()) {
        json = nlohmann::json::object();
    }
    json["disabled"] = settings.disabled;
    json["theme"] = settings.theme == Theme::Light ? "light" : settings.theme == Theme::Dark ? "dark" : "system";
    json["autoReload"] = settings.auto_reload;
    std::error_code error;
    std::filesystem::create_directories(directory(), error);
    const auto temporary = directory() / "mammoth.json.tmp";
    std::ofstream(temporary) << json.dump(4) << '\n';
    std::filesystem::rename(temporary, directory() / "mammoth.json", error);
}

}
