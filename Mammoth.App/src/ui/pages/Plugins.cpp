#include "platform/Platform.hpp"
#include "ui/App.hpp"
#include "ui/Theme.hpp"
#include "ui/Widgets.hpp"

#include <algorithm>
#include <cctype>
#include <format>

namespace mammoth::app::pages {
namespace {

char search[128] = "";
std::string removing;

bool matches(const plugins::Plugin& plugin) {
    const std::string_view query(search);
    if (query.empty()) {
        return true;
    }
    const auto contains = [query](const std::string& text) {
        return std::ranges::search(text, query, [](char a, char b) {
                   return std::tolower(static_cast<unsigned char>(a)) == std::tolower(static_cast<unsigned char>(b));
               }).begin() != text.end();
    };
    return contains(plugin.name) || contains(plugin.author) || contains(plugin.description);
}

void avatar(const std::string& name) {
    const theme::Palette& p = theme::palette();
    const ImVec2 min = ImGui::GetCursorScreenPos();
    const float size = 42;
    ImGui::Dummy(ImVec2(size, size));
    ImDrawList* draw = ImGui::GetWindowDrawList();
    draw->AddRectFilled(min, ImVec2(min.x + size, min.y + size), p.soft, 12);
    const char letter[2] = {static_cast<char>(std::toupper(static_cast<unsigned char>(name.empty() ? '?' : name[0]))),
                            '\0'};
    ImFont* font = theme::fonts().semibold;
    const ImVec2 text = font->CalcTextSizeA(18, FLT_MAX, 0, letter);
    draw->AddText(font, 18, ImVec2(min.x + (size - text.x) * 0.5f, min.y + (size - text.y) * 0.5f), p.on_soft, letter);
}

void row(App& app, const plugins::Plugin& plugin) {
    const theme::Palette& p = theme::palette();
    ImGui::PushID(plugin.path.string().c_str());
    widgets::begin_card("##plugin", 0, ImVec2(20, 18));
    const ImVec2 origin = ImGui::GetCursorScreenPos();
    const float width = ImGui::GetContentRegionAvail().x;
    avatar(plugin.name);
    ImGui::SameLine(0, 16);
    ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(8, 3));
    ImGui::BeginGroup();
    widgets::text(plugin.name.c_str(), theme::fonts().semibold, theme::size::kTitle, p.text);
    if (!plugin.version.empty()) {
        ImGui::SameLine(0, 8);
        ImGui::SetCursorPosY(ImGui::GetCursorPosY() + 1);
        widgets::pill(("v" + plugin.version).c_str(), p.soft, p.on_soft);
    }
    const bool on = app.enabled(plugin);
    if (app.game.connected) {
        const LoadedPlugin* loaded = app.loaded(plugin.name);
        ImGui::SameLine(0, 6);
        ImGui::SetCursorPosY(ImGui::GetCursorPosY() + 1);
        if (loaded != nullptr && loaded->enabled) {
            widgets::pill("Running", theme::fade(p.success, 0.14f), p.success);
        } else if (on && loaded == nullptr) {
            widgets::pill("Loads on enable", theme::fade(p.warning, 0.14f), p.warning);
        }
    }
    std::string detail = plugin.author.empty() ? std::string() : "by " + plugin.author;
    if (plugin.phar) {
        detail += detail.empty() ? "phar" : "  ·  phar";
    }
    if (!detail.empty()) {
        widgets::text(detail.c_str(), theme::fonts().regular, theme::size::kSmall, p.faint);
    }
    if (!plugin.description.empty()) {
        ImGui::PushTextWrapPos(origin.x - ImGui::GetWindowPos().x + width - 130);
        widgets::wrapped(plugin.description.c_str(), theme::fonts().regular, theme::size::kBody, p.muted);
        ImGui::PopTextWrapPos();
    }
    ImGui::EndGroup();
    ImGui::PopStyleVar();

    ImGui::SetCursorScreenPos(ImVec2(origin.x + width - 82, origin.y + 9));
    if (widgets::icon_button("##more", widgets::Icon::More, 30)) {
        ImGui::OpenPopup("##actions");
    }
    ImGui::SameLine(0, 10);
    ImGui::SetCursorScreenPos(ImVec2(ImGui::GetCursorScreenPos().x, origin.y + 12));
    if (widgets::toggle("##enabled", on)) {
        app.set_enabled(plugin, !on);
    }

    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(6, 6));
    ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(0, 2));
    if (ImGui::BeginPopup("##actions")) {
        ImGui::PushFont(theme::fonts().medium, theme::size::kBody);
        ImGui::PushStyleVar(ImGuiStyleVar_SelectableTextAlign, ImVec2(0, 0.5f));
        if (ImGui::Selectable("   Show in folder", false, 0, ImVec2(180, 30))) {
            platform::open_path(plugin.phar ? plugin.path.parent_path() : plugin.path);
        }
        ImGui::PushStyleColor(ImGuiCol_Text, p.danger);
        if (ImGui::Selectable("   Remove", false, 0, ImVec2(180, 30))) {
            removing = plugin.name;
        }
        ImGui::PopStyleColor();
        ImGui::PopStyleVar();
        ImGui::PopFont();
        ImGui::EndPopup();
    }
    ImGui::PopStyleVar(2);
    widgets::end_card();
    ImGui::PopID();
}

void drop_zone() {
    const theme::Palette& p = theme::palette();
    const ImVec2 min = ImGui::GetCursorScreenPos();
    const ImVec2 size(ImGui::GetContentRegionAvail().x, 92);
    ImGui::Dummy(size);
    ImDrawList* draw = ImGui::GetWindowDrawList();
    // dashed border, a segment at a time
    const ImVec2 max(min.x + size.x, min.y + size.y);
    const float dash = 7;
    const float gap = 5;
    for (float x = min.x + 14; x < max.x - 14; x += dash + gap) {
        draw->AddLine(ImVec2(x, min.y), ImVec2(std::min(x + dash, max.x - 14), min.y), p.border, 1.5f);
        draw->AddLine(ImVec2(x, max.y), ImVec2(std::min(x + dash, max.x - 14), max.y), p.border, 1.5f);
    }
    for (float y = min.y + 14; y < max.y - 14; y += dash + gap) {
        draw->AddLine(ImVec2(min.x, y), ImVec2(min.x, std::min(y + dash, max.y - 14)), p.border, 1.5f);
        draw->AddLine(ImVec2(max.x, y), ImVec2(max.x, std::min(y + dash, max.y - 14)), p.border, 1.5f);
    }
    for (const auto& [from, angle] : {std::pair{ImVec2(min.x + 14, min.y + 14), 3.14159f},
                                     std::pair{ImVec2(max.x - 14, min.y + 14), 4.71239f},
                                     std::pair{ImVec2(max.x - 14, max.y - 14), 0.0f},
                                     std::pair{ImVec2(min.x + 14, max.y - 14), 1.5708f}}) {
        draw->PathArcTo(from, 14, angle, angle + 1.5708f, 8);
        draw->PathStroke(p.border, ImDrawFlags_None, 1.5f);
    }
    ImFont* font = theme::fonts().medium;
    const char* title = "Drop a plugin folder or .phar here";
    const char* line = "It goes in the plugins folder, enabled. Inject or toggle it to load it.";
    const ImVec2 title_size = font->CalcTextSizeA(theme::size::kBody, FLT_MAX, 0, title);
    const ImVec2 line_size = theme::fonts().regular->CalcTextSizeA(theme::size::kSmall, FLT_MAX, 0, line);
    widgets::icon(widgets::Icon::Folder, ImVec2(min.x + size.x * 0.5f, min.y + 24), 18, p.faint);
    draw->AddText(font, theme::size::kBody, ImVec2(min.x + (size.x - title_size.x) * 0.5f, min.y + 40), p.text, title);
    draw->AddText(theme::fonts().regular, theme::size::kSmall, ImVec2(min.x + (size.x - line_size.x) * 0.5f, min.y + 62),
                  p.faint, line);
}

void confirm_removal(App& app) {
    const theme::Palette& p = theme::palette();
    if (!removing.empty() && !ImGui::IsPopupOpen("Remove plugin")) {
        ImGui::OpenPopup("Remove plugin");
    }
    const ImGuiViewport* viewport = ImGui::GetMainViewport();
    ImGui::SetNextWindowPos(viewport->GetCenter(), ImGuiCond_Always, ImVec2(0.5f, 0.5f));
    ImGui::SetNextWindowSize(ImVec2(400, 0));
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(26, 24));
    ImGui::PushStyleVar(ImGuiStyleVar_WindowRounding, 16);
    if (ImGui::BeginPopupModal("Remove plugin", nullptr,
                               ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoMove)) {
        widgets::text(std::format("Remove {}?", removing).c_str(), theme::fonts().semibold, theme::size::kTitle, p.text);
        widgets::wrapped("It's deleted from the plugins folder. Its data in plugin_data stays.",
                         theme::fonts().regular, theme::size::kBody, p.muted);
        ImGui::Dummy(ImVec2(0, 8));
        ImGui::SetCursorPosX(ImGui::GetCursorPosX() + ImGui::GetContentRegionAvail().x - 196);
        if (widgets::button("Cancel", widgets::Kind::Secondary) || ImGui::IsKeyPressed(ImGuiKey_Escape)) {
            removing.clear();
            ImGui::CloseCurrentPopup();
        }
        ImGui::SameLine(0, 8);
        if (widgets::button("Remove", widgets::Kind::Danger)) {
            const auto found = std::ranges::find(app.installed, removing, &plugins::Plugin::name);
            if (found != app.installed.end()) {
                if (const auto error = plugins::remove(*found)) {
                    app.toast(false, *error);
                } else {
                    if (app.game.connected && app.loaded(removing) != nullptr) {
                        app.link.set_enabled(removing, false);
                    }
                    app.toast(true, "Removed " + removing + ".");
                }
            }
            app.refresh_plugins();
            removing.clear();
            ImGui::CloseCurrentPopup();
        }
        ImGui::EndPopup();
    }
    ImGui::PopStyleVar(2);
}

}

void plugins(App& app) {
    const auto enabled = std::ranges::count_if(app.installed, [&app](const plugins::Plugin& plugin) {
        return app.enabled(plugin);
    });
    const std::string subtitle = std::format("{} installed, {} enabled", app.installed.size(), enabled);
    const ImVec2 top = ImGui::GetCursorPos();
    widgets::heading("Plugins", subtitle.c_str());
    const ImVec2 after = ImGui::GetCursorPos();
    ImGui::SetCursorPos(
        ImVec2(top.x + ImGui::GetContentRegionAvail().x - widgets::button_width("Open folder", widgets::Icon::Folder),
               top.y + 10));
    if (widgets::button("Open folder", widgets::Kind::Secondary, widgets::Icon::Folder)) {
        platform::open_path(home::plugins());
    }
    ImGui::SetCursorPos(after);

    widgets::search_field("##search", search, sizeof(search), "Search plugins", ImGui::GetContentRegionAvail().x);
    ImGui::Dummy(ImVec2(0, 2));

    bool any = false;
    for (const plugins::Plugin& plugin : app.installed) {
        if (matches(plugin)) {
            row(app, plugin);
            any = true;
        }
    }
    if (!any && !app.installed.empty()) {
        widgets::text("No plugin matches.", theme::fonts().regular, theme::size::kBody, theme::palette().faint);
    }
    drop_zone();
    confirm_removal(app);
}

}
