#pragma once

#include <filesystem>
#include <set>
#include <string>

namespace mammoth::app::home {

// MAMMOTH_HOME when it is set, so a dev build can point at build/dist, else the platform's data directory
const std::filesystem::path& directory();

std::filesystem::path plugins();
std::filesystem::path log_file();

// copies the runtime the app ships with into the directory, leaving plugins, their data and the logs alone
void install_runtime();

[[nodiscard]] bool runtime_installed();

enum class Theme {
    System,
    Light,
    Dark,
};

// mammoth.json, shared with the loader: it reads the disabled plugins from it
struct Settings {
    std::set<std::string> disabled;
    Theme theme = Theme::System;
    // reload while the game runs when a plugin's files change
    bool auto_reload = false;
};

Settings load_settings();
void save_settings(const Settings& settings);

}
