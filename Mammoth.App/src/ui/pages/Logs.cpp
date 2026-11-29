#include "platform/Platform.hpp"
#include "ui/App.hpp"
#include "ui/Theme.hpp"
#include "ui/Widgets.hpp"

#include <algorithm>
#include <cctype>
#include <vector>

namespace mammoth::app::pages {
namespace {

char filter[128] = "";
int level = 0;

bool shown(const logs::Line& line) {
    if (level == 1 && line.level == logs::Level::Info) {
        return false;
    }
    if (level == 2 && line.level != logs::Level::Error) {
        return false;
    }
    const std::string_view query(filter);
    if (query.empty()) {
        return true;
    }
    const auto contains = [query](const std::string& text) {
        return std::ranges::search(text, query, [](char a, char b) {
                   return std::tolower(static_cast<unsigned char>(a)) == std::tolower(static_cast<unsigned char>(b));
               }).begin() != text.end();
    };
    return contains(line.message) || contains(line.source);
}

}

void logs(App& app) {
    const theme::Palette& p = theme::palette();
    const ImVec2 top = ImGui::GetCursorPos();
    widgets::heading("Logs", "What Mammoth and your plugins write to logs/mammoth.log.");
    const ImVec2 after = ImGui::GetCursorPos();
    const float buttons = widgets::button_width("Clear") + 8 + widgets::button_width("Open file", widgets::Icon::Link);
    ImGui::SetCursorPos(ImVec2(top.x + ImGui::GetContentRegionAvail().x - buttons, top.y + 10));
    if (widgets::button("Clear", widgets::Kind::Ghost)) {
        app.log.clear();
    }
    ImGui::SameLine(0, 8);
    if (widgets::button("Open file", widgets::Kind::Secondary, widgets::Icon::Link)) {
        platform::open_path(home::log_file());
    }
    ImGui::SetCursorPos(after);

    constexpr const char* kLevels[] = {"All", "Warnings", "Errors"};
    const float levels_width = 270;
    widgets::search_field("##filter", filter, sizeof(filter), "Filter",
                          ImGui::GetContentRegionAvail().x - levels_width - 12);
    ImGui::SameLine(0, 12);
    widgets::segmented("##level", kLevels, level, levels_width);

    std::vector<const logs::Line*> lines;
    for (const logs::Line& line : app.log.lines()) {
        if (shown(line)) {
            lines.push_back(&line);
        }
    }

    const ImGuiViewport* viewport = ImGui::GetMainViewport();
    const float height = std::max(220.0f, viewport->WorkPos.y + viewport->WorkSize.y - ImGui::GetCursorScreenPos().y - 36);
    ImGui::PushStyleColor(ImGuiCol_ChildBg, p.card);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(18, 14));
    ImGui::PushStyleVar(ImGuiStyleVar_ChildRounding, 14);
    ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(12, 6));
    ImGui::BeginChild("##lines", ImVec2(0, height), ImGuiChildFlags_Borders | ImGuiChildFlags_AlwaysUseWindowPadding);
    ImGui::PopStyleVar(2);
    ImGui::PopStyleColor();
    const bool follow = ImGui::GetScrollY() >= ImGui::GetScrollMaxY() - 4;

    if (lines.empty()) {
        widgets::text(app.log.lines().empty() ? "The log is empty. Mammoth writes here once it's in the game."
                                              : "No line matches.",
                      theme::fonts().regular, theme::size::kBody, p.faint);
    }
    ImGui::PushFont(theme::fonts().regular, 13.5f);
    ImGuiListClipper clipper;
    clipper.Begin(static_cast<int>(lines.size()));
    while (clipper.Step()) {
        for (int index = clipper.DisplayStart; index < clipper.DisplayEnd; ++index) {
            const logs::Line& line = *lines[static_cast<std::size_t>(index)];
            ImGui::PushStyleColor(ImGuiCol_Text, p.faint);
            ImGui::TextUnformatted(line.time.c_str());
            ImGui::PopStyleColor();
            ImGui::SameLine(72);
            const ImU32 color = line.level == logs::Level::Error     ? p.danger
                                : line.level == logs::Level::Warning ? p.warning
                                                                     : p.text;
            if (!line.source.empty()) {
                ImGui::PushFont(theme::fonts().semibold, 13.5f);
                ImGui::PushStyleColor(ImGuiCol_Text, line.level == logs::Level::Info ? p.accent : color);
                ImGui::TextUnformatted(line.source.c_str());
                ImGui::PopStyleColor();
                ImGui::PopFont();
                ImGui::SameLine(0, 8);
            }
            ImGui::PushStyleColor(ImGuiCol_Text, color);
            ImGui::TextUnformatted(line.message.c_str());
            ImGui::PopStyleColor();
        }
    }
    ImGui::PopFont();
    if (follow) {
        ImGui::SetScrollHereY(1.0f);
    }
    ImGui::EndChild();
    ImGui::PopStyleVar();
}

}
