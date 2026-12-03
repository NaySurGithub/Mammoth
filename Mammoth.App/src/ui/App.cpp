#include "ui/App.hpp"

#include "platform/Platform.hpp"
#include "ui/Theme.hpp"
#include "ui/Widgets.hpp"

#include <algorithm>
#include <cfloat>
#include <cmath>
#include <utility>

namespace mammoth::app {
namespace {

using namespace std::chrono_literals;

constexpr float kSidebarWidth = 236;
constexpr auto kToastLife = 4s;

std::string status_line(const GameState& game) {
    if (game.connected) {
        return game.version.empty() ? "In the game" : "Minecraft " + game.version;
    }
    return game.running ? "Not injected" : "Game not running";
}

}

App::App(Textures textures)
    : log(home::log_file()),
      settings(home::load_settings()),
      textures(textures),
      system_dark_(platform::system_dark()) {
    refresh_plugins();
    log.poll();
}

bool App::wants_dark() const {
    return settings.theme == home::Theme::Dark || (settings.theme == home::Theme::System && system_dark_);
}

void App::toast(bool ok, std::string text) {
    toasts_.push_back({ok, std::move(text), std::chrono::steady_clock::now()});
}

void App::refresh_plugins() {
    installed = plugins::scan();
    next_scan_ = std::chrono::steady_clock::now() + 2s;
}

bool App::enabled(const plugins::Plugin& plugin) const {
    return !settings.disabled.contains(plugin.name);
}

const LoadedPlugin* App::loaded(const std::string& name) const {
    const auto found = std::ranges::find(game.plugins, name, &LoadedPlugin::name);
    return found != game.plugins.end() ? &*found : nullptr;
}

void App::set_enabled(const plugins::Plugin& plugin, bool on) {
    if (on) {
        settings.disabled.erase(plugin.name);
    } else {
        settings.disabled.insert(plugin.name);
    }
    home::save_settings(settings);
    if (game.connected) {
        link.set_enabled(plugin.name, on);
    }
}

void App::drop(std::vector<std::filesystem::path> paths) {
    dropped_.insert(dropped_.end(), std::make_move_iterator(paths.begin()), std::make_move_iterator(paths.end()));
}

void App::watch_plugins(std::chrono::steady_clock::time_point now) {
    if (!settings.auto_reload || !game.connected) {
        plugin_files_.reset();
        reload_after_.reset();
        next_watch_ = {};
        return;
    }
    if (now < next_watch_) {
        return;
    }
    next_watch_ = now + 500ms;

    PluginFiles files;
    std::error_code error;
    const auto root = home::plugins();
    std::filesystem::recursive_directory_iterator entry(root, error);
    const std::filesystem::recursive_directory_iterator end;
    while (!error && entry != end) {
        const auto status = entry->symlink_status(error);
        const auto& path = entry->path();
        if (!error && std::filesystem::is_directory(status) && path.filename() == ".git") {
            entry.disable_recursion_pending();
        }
        if (!error && std::filesystem::is_regular_file(status) && path.filename() != ".DS_Store") {
            const auto modified = entry->last_write_time(error);
            if (error) {
                return;
            }
            const auto size = entry->file_size(error);
            if (error) {
                return;
            }
            files.emplace(path.lexically_relative(root), PluginFile{modified, size});
        }
        if (!error) {
            entry.increment(error);
        }
    }
    if (error) {
        return;
    }

    if (!plugin_files_) {
        plugin_files_ = std::move(files);
        return;
    }
    if (*plugin_files_ != files) {
        plugin_files_ = std::move(files);
        reload_after_ = now + 1s;
        return;
    }
    if (reload_after_ && now >= *reload_after_) {
        reload_after_.reset();
        link.reload();
    }
}

void App::frame() {
    const auto now = std::chrono::steady_clock::now();
    game = link.state();
    for (Notice& notice : link.take_notices()) {
        toast(notice.ok, std::move(notice.text));
    }
    log.poll();
    for (const std::filesystem::path& path : std::exchange(dropped_, {})) {
        if (const auto error = plugins::install(path)) {
            toast(false, *error);
        } else {
            toast(true, "Installed " + path.filename().string() + ".");
            page = Page::Plugins;
        }
        next_scan_ = now;
    }
    if (now >= next_scan_) {
        refresh_plugins();
    }
    watch_plugins(now);
    if (settings.theme == home::Theme::System && now >= next_theme_check_) {
        system_dark_ = platform::system_dark();
        next_theme_check_ = now + 2s;
    }
    if (wants_dark() != theme::dark()) {
        theme::apply(wants_dark());
    }

    const ImGuiViewport* viewport = ImGui::GetMainViewport();
    ImGui::SetNextWindowPos(viewport->WorkPos);
    ImGui::SetNextWindowSize(viewport->WorkSize);
    ImGui::Begin("##root", nullptr,
                 ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoSavedSettings |
                     ImGuiWindowFlags_NoBringToFrontOnFocus | ImGuiWindowFlags_NoScrollWithMouse);
    sidebar();
    ImGui::SameLine(0, 0);

    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(44, 36));
    ImGui::BeginChild("##content", ImVec2(0, 0), ImGuiChildFlags_AlwaysUseWindowPadding);
    ImGui::PopStyleVar();
    const float width = std::min(ImGui::GetContentRegionAvail().x, 880.0f);
    ImGui::PushItemWidth(width);
    ImGui::BeginGroup();
    ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(12, 12));
    ImGui::BeginChild("##page", ImVec2(width, 0), ImGuiChildFlags_AutoResizeY);
    switch (page) {
    case Page::Home:
        pages::home(*this);
        break;
    case Page::Plugins:
        pages::plugins(*this);
        break;
    case Page::Logs:
        pages::logs(*this);
        break;
    case Page::Settings:
        pages::settings(*this);
        break;
    }
    ImGui::EndChild();
    ImGui::PopStyleVar();
    ImGui::EndGroup();
    ImGui::PopItemWidth();
    ImGui::EndChild();
    toasts();
    ImGui::End();
}

void App::sidebar() {
    const theme::Palette& p = theme::palette();
    ImGui::PushStyleColor(ImGuiCol_ChildBg, p.sidebar);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(14, 22));
    ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(0, 4));
    ImGui::BeginChild("##sidebar", ImVec2(kSidebarWidth, 0), ImGuiChildFlags_AlwaysUseWindowPadding);
    ImGui::PopStyleVar();
    ImGui::PopStyleColor();

    ImDrawList* draw = ImGui::GetWindowDrawList();
    const ImVec2 window_min = ImGui::GetWindowPos();
    const ImVec2 window_max(window_min.x + ImGui::GetWindowWidth(), window_min.y + ImGui::GetWindowHeight());
    draw->AddLine(ImVec2(window_max.x - 1, window_min.y), ImVec2(window_max.x - 1, window_max.y), p.border);

    const ImVec2 brand = ImGui::GetCursorScreenPos();
    const float logo = 30;
    const ImTextureID texture = theme::dark() ? textures.logo_white : textures.logo;
    if (texture != 0) {
        draw->AddImage(texture, ImVec2(brand.x + 8, brand.y), ImVec2(brand.x + 8 + logo, brand.y + logo));
    }
    draw->AddText(theme::fonts().bold, 19, ImVec2(brand.x + 8 + logo + 10, brand.y + (logo - 19) * 0.5f), p.text,
                  "Mammoth");
    ImGui::Dummy(ImVec2(0, logo + 26));

    widgets::text("MENU", theme::fonts().semibold, 11, p.faint);
    ImGui::Dummy(ImVec2(0, 2));
    constexpr std::pair<widgets::Icon, const char*> kItems[] = {
        {widgets::Icon::Home, "Home"},
        {widgets::Icon::Plugins, "Plugins"},
        {widgets::Icon::Logs, "Logs"},
        {widgets::Icon::Settings, "Settings"},
    };
    for (std::size_t index = 0; index < std::size(kItems); ++index) {
        const auto target = static_cast<Page>(index);
        if (widgets::nav_item(kItems[index].first, kItems[index].second, page == target)) {
            page = target;
        }
    }

    // the game's state, pinned to the bottom
    const float card_height = 62;
    ImGui::SetCursorPosY(std::max(ImGui::GetCursorPosY(), ImGui::GetWindowHeight() - card_height - 22));
    const ImVec2 min = ImGui::GetCursorScreenPos();
    const ImVec2 max(min.x + ImGui::GetContentRegionAvail().x, min.y + card_height);
    draw->AddRectFilled(min, max, theme::dark() ? p.background : p.card, 12);
    draw->AddRect(min, max, p.border, 12);
    const ImU32 color = game.connected ? p.success : game.running ? p.warning : p.faint;
    const ImVec2 center(min.x + 20, min.y + card_height * 0.5f);
    draw->AddCircleFilled(center, 8, theme::fade(color, 0.18f));
    draw->AddCircleFilled(center, 4.5f, color);
    const std::string line = status_line(game);
    draw->AddText(theme::fonts().semibold, 13.5f, ImVec2(min.x + 36, min.y + 13), p.text, line.c_str());
    const char* detail = game.connected ? "Mammoth is running" : game.running ? "Inject from Home" : "Start Minecraft";
    draw->AddText(theme::fonts().regular, 12.5f, ImVec2(min.x + 36, min.y + 33), p.muted, detail);
    ImGui::Dummy(ImVec2(0, card_height));

    ImGui::PopStyleVar();
    ImGui::EndChild();
}

void App::toasts() {
    const auto now = std::chrono::steady_clock::now();
    std::erase_if(toasts_, [now](const Toast& toast) {
        return now - toast.shown > kToastLife;
    });
    if (toasts_.empty()) {
        return;
    }
    widgets::mark_animating();
    const theme::Palette& p = theme::palette();
    ImDrawList* draw = ImGui::GetForegroundDrawList();
    const ImGuiViewport* viewport = ImGui::GetMainViewport();
    ImFont* font = theme::fonts().medium;
    const float size = theme::size::kBody;
    float bottom = viewport->WorkPos.y + viewport->WorkSize.y - 24;
    for (auto toast = toasts_.rbegin(); toast != toasts_.rend(); ++toast) {
        const float age = std::chrono::duration<float>(now - toast->shown).count();
        const float life = std::chrono::duration<float>(kToastLife).count();
        const float in = std::min(1.0f, age / 0.18f);
        const float out = std::clamp((life - age) / 0.3f, 0.0f, 1.0f);
        const float alpha = std::min(in, out);
        const float wrap = 320;
        const ImVec2 text = font->CalcTextSizeA(size, FLT_MAX, wrap, toast->text.c_str());
        const ImVec2 box(text.x + 62, std::max(text.y, 18.0f) + 28);
        const float right = viewport->WorkPos.x + viewport->WorkSize.x - 24;
        const float slide = (1 - in) * 12;
        const ImVec2 min(right - box.x, bottom - box.y + slide);
        const ImVec2 max(right, bottom + slide);
        draw->AddRectFilled(ImVec2(min.x, min.y + 4), ImVec2(max.x, max.y + 4), theme::fade(p.shadow, alpha * 1.5f),
                            14);
        draw->AddRectFilled(min, max, theme::fade(p.card, alpha), 14);
        draw->AddRect(min, max, theme::fade(p.border, alpha), 14);
        const ImU32 accent = toast->ok ? p.success : p.danger;
        const ImVec2 badge(min.x + 26, min.y + box.y * 0.5f);
        draw->AddCircleFilled(badge, 11, theme::fade(accent, 0.15f * alpha));
        draw->AddText(font, size, ImVec2(min.x + 46, min.y + (box.y - text.y) * 0.5f), theme::fade(p.text, alpha),
                      toast->text.c_str(), nullptr, wrap);
        // the badge glyph, drawn here since widgets::icon draws in the current window
        if (toast->ok) {
            const ImVec2 mark[] = {ImVec2(badge.x - 4.5f, badge.y + 0.5f), ImVec2(badge.x - 1.2f, badge.y + 3.8f),
                                   ImVec2(badge.x + 4.8f, badge.y - 3.2f)};
            draw->AddPolyline(mark, 3, theme::fade(accent, alpha), ImDrawFlags_None, 1.8f);
        } else {
            draw->AddLine(ImVec2(badge.x, badge.y - 4.5f), ImVec2(badge.x, badge.y + 1.5f), theme::fade(accent, alpha),
                          1.9f);
            draw->AddCircleFilled(ImVec2(badge.x, badge.y + 4.5f), 1.2f, theme::fade(accent, alpha));
        }
        bottom = min.y - 10 - slide;
    }
}

}
