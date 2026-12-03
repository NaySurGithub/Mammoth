#pragma once

#include "core/Home.hpp"
#include "core/Link.hpp"
#include "core/Logs.hpp"
#include "core/Plugins.hpp"

#include <imgui.h>

#include <chrono>
#include <filesystem>
#include <map>
#include <optional>
#include <string>
#include <vector>

namespace mammoth::app {

enum class Page {
    Home,
    Plugins,
    Logs,
    Settings,
};

struct Toast {
    bool ok = true;
    std::string text;
    std::chrono::steady_clock::time_point shown;
};

struct Textures {
    ImTextureID logo = 0;
    ImTextureID logo_white = 0;
};

// everything the pages read and change, owned by the window loop
class App {
public:
    explicit App(Textures textures);

    void frame();
    void drop(std::vector<std::filesystem::path> paths);

    // the theme the settings pick, resolved against the system's
    [[nodiscard]] bool wants_dark() const;

    Link link;
    GameState game;
    logs::Tail log;
    home::Settings settings;
    std::vector<plugins::Plugin> installed;
    Textures textures;
    Page page = Page::Home;

    void toast(bool ok, std::string text);
    void refresh_plugins();
    void set_enabled(const plugins::Plugin& plugin, bool enabled);
    [[nodiscard]] bool enabled(const plugins::Plugin& plugin) const;
    [[nodiscard]] const LoadedPlugin* loaded(const std::string& name) const;

private:
    void sidebar();
    void toasts();
    void watch_plugins(std::chrono::steady_clock::time_point now);

    std::vector<Toast> toasts_;
    std::vector<std::filesystem::path> dropped_;
    std::chrono::steady_clock::time_point next_scan_;
    std::chrono::steady_clock::time_point next_theme_check_;
    struct PluginFile {
        std::filesystem::file_time_type modified;
        std::uintmax_t size;
        bool operator==(const PluginFile&) const = default;
    };
    using PluginFiles = std::map<std::filesystem::path, PluginFile>;
    std::optional<PluginFiles> plugin_files_;
    std::optional<std::chrono::steady_clock::time_point> reload_after_;
    std::chrono::steady_clock::time_point next_watch_;
    bool system_dark_ = false;
};

namespace pages {

void home(App& app);
void plugins(App& app);
void logs(App& app);
void settings(App& app);

}

}
