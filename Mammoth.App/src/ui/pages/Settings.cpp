#include "platform/Platform.hpp"
#include "ui/App.hpp"
#include "ui/Theme.hpp"
#include "ui/Widgets.hpp"

namespace mammoth::app::pages {
namespace {

void section(const char* title, const char* line) {
    widgets::text(title, theme::fonts().semibold, theme::size::kTitle, theme::palette().text);
    ImGui::SetCursorPosY(ImGui::GetCursorPosY() - 4);
    widgets::wrapped(line, theme::fonts().regular, theme::size::kBody, theme::palette().muted);
    ImGui::Dummy(ImVec2(0, 4));
}

// a path on a soft field with a button at the end of the row
void folder(const char* id, const std::filesystem::path& path) {
    const theme::Palette& p = theme::palette();
    ImGui::PushID(id);
    const ImVec2 min = ImGui::GetCursorScreenPos();
    const float width = ImGui::GetContentRegionAvail().x - 96;
    ImGui::Dummy(ImVec2(width, 36));
    ImDrawList* draw = ImGui::GetWindowDrawList();
    draw->AddRectFilled(min, ImVec2(min.x + width, min.y + 36), theme::dark() ? p.sidebar : p.background, 10);
    draw->AddRect(min, ImVec2(min.x + width, min.y + 36), p.border, 10);
    const std::string text = path.string();
    ImGui::PushClipRect(min, ImVec2(min.x + width - 12, min.y + 36), true);
    draw->AddText(theme::fonts().regular, 13.5f, ImVec2(min.x + 14, min.y + 10), p.muted, text.c_str());
    ImGui::PopClipRect();
    ImGui::SameLine(0, 10);
    if (widgets::button("Open", widgets::Kind::Secondary, widgets::Icon::Folder)) {
        platform::open_path(path);
    }
    ImGui::PopID();
}

}

void settings(App& app) {
    const theme::Palette& p = theme::palette();
    widgets::heading("Settings", "How Mammoth looks and where it keeps your plugins.");

    widgets::begin_card("##appearance", 0, ImVec2(24, 22));
    section("Appearance", "Follow the system, or keep Mammoth light or dark.");
    constexpr const char* kThemes[] = {"System", "Light", "Dark"};
    int selected = static_cast<int>(app.settings.theme);
    if (widgets::segmented("##theme", kThemes, selected, 330)) {
        app.settings.theme = static_cast<home::Theme>(selected);
        home::save_settings(app.settings);
    }
    widgets::end_card();

    widgets::begin_card("##reload", 0, ImVec2(24, 22));
    const ImVec2 row = ImGui::GetCursorPos();
    section("Reload on change", "When a plugin's files change, Mammoth reloads every plugin while you play.");
    const ImVec2 after = ImGui::GetCursorPos();
    ImGui::SetCursorPos(ImVec2(row.x + ImGui::GetContentRegionAvail().x - 40, row.y + 4));
    if (widgets::toggle("##auto_reload", app.settings.auto_reload)) {
        app.settings.auto_reload = !app.settings.auto_reload;
        home::save_settings(app.settings);
    }
    ImGui::SetCursorPos(after);
    widgets::end_card();

    widgets::begin_card("##folders", 0, ImVec2(24, 22));
    section("Mammoth folder", "The runtime, your plugins, their data and the logs. Set MAMMOTH_HOME to use another one.");
    folder("##home", home::directory());
    ImGui::Dummy(ImVec2(0, 2));
    widgets::text("Plugins", theme::fonts().medium, theme::size::kSmall, p.muted);
    folder("##plugins", home::plugins());
    widgets::end_card();

    widgets::begin_card("##about", 0, ImVec2(24, 22));
    const ImVec2 origin = ImGui::GetCursorScreenPos();
    const ImTextureID logo = theme::dark() ? app.textures.logo_white : app.textures.logo;
    const float size = 56;
    ImGui::GetWindowDrawList()->AddRectFilled(origin, ImVec2(origin.x + size, origin.y + size), p.soft, 14);
    if (logo != 0) {
        ImGui::GetWindowDrawList()->AddImage(logo, ImVec2(origin.x + 8, origin.y + 8),
                                             ImVec2(origin.x + size - 8, origin.y + size - 8));
    }
    ImGui::Dummy(ImVec2(size, size));
    ImGui::SameLine(0, 18);
    ImGui::BeginGroup();
    ImGui::SetCursorPosY(ImGui::GetCursorPosY() + 4);
    widgets::text("Mammoth " MAMMOTH_VERSION, theme::fonts().semibold, theme::size::kTitle, p.text);
    ImGui::SetCursorPosY(ImGui::GetCursorPosY() - 4);
    widgets::text("PHP plugins for Minecraft Bedrock. Free software under the LGPL-3.0.", theme::fonts().regular,
                  theme::size::kBody, p.muted);
    ImGui::EndGroup();
    ImGui::SetCursorScreenPos(ImVec2(origin.x + ImGui::GetContentRegionAvail().x - 104, origin.y + 10));
    if (widgets::button("GitHub", widgets::Kind::Secondary, widgets::Icon::Link)) {
        platform::open_url("https://github.com/NaySurGithub/Mammoth");
    }
    ImGui::SetCursorScreenPos(ImVec2(origin.x, origin.y + size));
    ImGui::Dummy(ImVec2(0, 0));
    widgets::end_card();
}

}
