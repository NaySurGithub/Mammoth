#include "platform/Platform.hpp"
#include "ui/App.hpp"
#include "ui/Theme.hpp"
#include "ui/Widgets.hpp"

#include <algorithm>
#include <format>

namespace mammoth::app::pages {
namespace {

std::string session_name(const GameState& game) {
    if (!game.connected) {
        return "-";
    }
    if (game.session == "singleplayer") {
        return "Singleplayer";
    }
    if (game.session == "realm") {
        return "Realm";
    }
    if (game.session == "server") {
        return "Server";
    }
    return "Menus";
}

void stat(const char* id, const char* label, const std::string& value, const char* detail, float width) {
    const theme::Palette& p = theme::palette();
    widgets::begin_card(id, 98, ImVec2(20, 16), width);
    ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(0, 4));
    widgets::text(label, theme::fonts().medium, theme::size::kSmall, p.muted);
    widgets::text(value.c_str(), theme::fonts().semibold, theme::size::kHeading, p.text);
    widgets::text(detail, theme::fonts().regular, theme::size::kSmall, p.faint);
    ImGui::PopStyleVar();
    widgets::end_card();
}

void hero(App& app) {
    const theme::Palette& p = theme::palette();
    const GameState& game = app.game;
    const bool runtime = home::runtime_installed();

    const char* title = "Start Minecraft";
    const char* line = "Mammoth waits for the game. Once it runs, inject to load your plugins.";
    ImU32 tint = p.faint;
    if (!runtime) {
        title = "The runtime is missing";
        line = "Mammoth.dll and the launcher aren't in the Mammoth folder. Reinstall the app.";
        tint = p.danger;
    } else if (app.link.busy()) {
        title = "Injecting";
        line = "Loading PHP and your plugins into Minecraft.";
        tint = p.accent;
    } else if (game.connected) {
        title = "Mammoth is in the game";
        line = "Your plugins are running. Changes on the Plugins page apply right away.";
        tint = p.success;
    } else if (game.running) {
        title = "Minecraft is running";
        line = "Inject Mammoth to load PHP and your enabled plugins.";
        tint = p.warning;
    }

    widgets::begin_card("##hero", 0, ImVec2(28, 26));
    const ImVec2 origin = ImGui::GetCursorScreenPos();
    const float badge = 52;
    ImDrawList* draw = ImGui::GetWindowDrawList();
    draw->AddRectFilled(origin, ImVec2(origin.x + badge, origin.y + badge), theme::fade(tint, 0.14f), 14);
    widgets::icon(game.connected ? widgets::Icon::Check : widgets::Icon::Power,
                  ImVec2(origin.x + badge * 0.5f, origin.y + badge * 0.5f), 22, tint);
    if (app.link.busy()) {
        const float angle = static_cast<float>(ImGui::GetTime()) * 5;
        draw->PathArcTo(ImVec2(origin.x + badge * 0.5f, origin.y + badge * 0.5f), 18, angle, angle + 2.2f, 20);
        draw->PathStroke(tint, ImDrawFlags_None, 2.2f);
        widgets::mark_animating();
    }

    ImGui::SetCursorScreenPos(ImVec2(origin.x + badge + 18, origin.y + 2));
    ImGui::BeginGroup();
    widgets::text(title, theme::fonts().semibold, theme::size::kDisplay, p.text);
    ImGui::SetCursorPosY(ImGui::GetCursorPosY() - 4);
    const float buttons = 150;
    ImGui::PushTextWrapPos(ImGui::GetCursorPosX() + ImGui::GetContentRegionAvail().x - buttons);
    widgets::text(line, theme::fonts().regular, theme::size::kBody, p.muted);
    ImGui::PopTextWrapPos();
    ImGui::EndGroup();

    // the action sits on the right, centered on the badge
    const float right = origin.x + ImGui::GetContentRegionAvail().x;
    ImGui::SetCursorScreenPos(ImVec2(right - 116, origin.y + (badge - 36) * 0.5f));
    if (game.connected) {
        const float both = widgets::button_width("Reload") + 8 + widgets::button_width("Uninject", widgets::Icon::Power);
        ImGui::SetCursorScreenPos(ImVec2(right - both, ImGui::GetCursorScreenPos().y));
        if (widgets::button("Reload", widgets::Kind::Secondary)) {
            app.link.reload();
        }
        ImGui::SameLine(0, 8);
        if (widgets::button("Uninject", widgets::Kind::Secondary, widgets::Icon::Power)) {
            app.link.uninject();
        }
    } else if (!runtime) {
        if (widgets::button("Open folder", widgets::Kind::Secondary)) {
            platform::open_path(home::directory());
        }
    } else {
        ImGui::SetCursorScreenPos(ImVec2(right - 100, ImGui::GetCursorScreenPos().y));
        if (widgets::button("Inject", widgets::Kind::Primary, widgets::Icon::Power, game.running && !app.link.busy())) {
            app.link.inject();
        }
    }
    ImGui::SetCursorScreenPos(ImVec2(origin.x, origin.y + badge));
    ImGui::Dummy(ImVec2(0, 0));
    widgets::end_card();
}

void recent(App& app) {
    const theme::Palette& p = theme::palette();
    widgets::begin_card("##recent", 0, ImVec2(24, 20));
    const ImVec2 top = ImGui::GetCursorPos();
    widgets::text("Recent activity", theme::fonts().semibold, theme::size::kTitle, p.text);
    const ImVec2 after = ImGui::GetCursorPos();
    ImGui::SetCursorPos(ImVec2(top.x + ImGui::GetContentRegionAvail().x - 76, top.y - 8));
    if (widgets::button("See all##logs", widgets::Kind::Ghost)) {
        app.page = Page::Logs;
    }
    ImGui::SetCursorPos(after);
    ImGui::Dummy(ImVec2(0, 2));
    const auto& lines = app.log.lines();
    if (lines.empty()) {
        widgets::text("Nothing yet. Mammoth writes here once it's in the game.", theme::fonts().regular,
                      theme::size::kBody, p.faint);
    }
    const std::size_t shown = std::min<std::size_t>(lines.size(), 7);
    for (std::size_t index = lines.size() - shown; index < lines.size(); ++index) {
        const logs::Line& line = lines[index];
        widgets::text(line.time.c_str(), theme::fonts().regular, theme::size::kSmall, p.faint);
        ImGui::SameLine(0, 14);
        const ImU32 color = line.level == logs::Level::Error     ? p.danger
                            : line.level == logs::Level::Warning ? p.warning
                                                                 : p.text;
        const std::string message = line.source.empty() ? line.message : line.source + "  " + line.message;
        ImGui::PushFont(theme::fonts().regular, theme::size::kBody);
        ImGui::PushStyleColor(ImGuiCol_Text, color);
        ImGui::SetCursorPosY(ImGui::GetCursorPosY() - 1);
        ImGui::TextUnformatted(message.c_str());
        ImGui::PopStyleColor();
        ImGui::PopFont();
    }
    widgets::end_card();
}

}

void home(App& app) {
    widgets::heading("Home", "PHP plugins for Minecraft Bedrock, in the format you know from PocketMine.");
    hero(app);

    const GameState& game = app.game;
    const auto enabled = std::ranges::count_if(app.installed, [&app](const plugins::Plugin& plugin) {
        return app.enabled(plugin);
    });
    const float spacing = ImGui::GetStyle().ItemSpacing.x;
    const float width = (ImGui::GetContentRegionAvail().x - spacing * 2) / 3;
    stat("##plugins", "Plugins", std::format("{}", enabled), std::format("of {} installed", app.installed.size()).c_str(),
         width);
    ImGui::SameLine();
    const char* where = !game.connected  ? "inject to check"
                        : game.playing   ? "playing"
                        : game.in_world ? "paused or in a menu"
                                         : "not in a world";
    stat("##session", "Playing in", session_name(game), where, width);
    ImGui::SameLine();
    stat("##version", "Game version", game.connected && !game.version.empty() ? game.version : "-",
         game.connected ? "supported" : "inject to check", width);
    if (!game.problems.empty()) {
        const theme::Palette& p = theme::palette();
        widgets::begin_card("##problems", 0, ImVec2(24, 20));
        widgets::text("This game version needs a look", theme::fonts().semibold, theme::size::kTitle, p.warning);
        widgets::wrapped("Mammoth checked its offsets in your world and these parts look wrong. Plugins using them may "
                         "not work until Mammoth is updated:",
                         theme::fonts().regular, theme::size::kBody, p.muted);
        for (const std::string& problem : game.problems) {
            widgets::text(("  -  " + problem).c_str(), theme::fonts().regular, theme::size::kBody, p.text);
        }
        widgets::end_card();
    }
    recent(app);
}

}
