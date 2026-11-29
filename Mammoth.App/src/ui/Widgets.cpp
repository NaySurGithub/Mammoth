#include "ui/Widgets.hpp"

#include "ui/Theme.hpp"

#include <imgui_internal.h>

#include <algorithm>
#include <cmath>
#include <numbers>
#include <utility>

namespace mammoth::app::widgets {
namespace {

bool animating = false;

// eases a stored value toward the target, frame rate independent
float approach(ImGuiID id, float target, float speed = 16) {
    float& value = *ImGui::GetStateStorage()->GetFloatRef(id, target);
    value += (target - value) * std::min(1.0f, ImGui::GetIO().DeltaTime * speed);
    if (std::abs(target - value) > 0.002f) {
        mark_animating();
    } else {
        value = target;
    }
    return value;
}

ImU32 mix(ImU32 from, ImU32 to, float t) {
    const ImVec4 a = theme::vec(from);
    const ImVec4 b = theme::vec(to);
    return ImGui::ColorConvertFloat4ToU32(
        ImVec4(a.x + (b.x - a.x) * t, a.y + (b.y - a.y) * t, a.z + (b.z - a.z) * t, a.w + (b.w - a.w) * t));
}

void hand_cursor() {
    if (ImGui::IsItemHovered()) {
        ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
    }
}

}

void icon(Icon icon, ImVec2 c, float size, ImU32 color) {
    ImDrawList* draw = ImGui::GetWindowDrawList();
    const float s = size * 0.5f;
    const float w = std::max(1.4f, size * 0.09f);
    const auto at = [&](float x, float y) {
        return ImVec2(c.x + x * s, c.y + y * s);
    };
    switch (icon) {
    case Icon::None:
        break;
    case Icon::Home: {
        const ImVec2 roof[] = {at(-0.85f, -0.05f), at(0, -0.8f), at(0.85f, -0.05f)};
        draw->AddPolyline(roof, 3, color, ImDrawFlags_None, w);
        const ImVec2 body[] = {at(-0.6f, -0.25f), at(-0.6f, 0.75f), at(0.6f, 0.75f), at(0.6f, -0.25f)};
        draw->AddPolyline(body, 4, color, ImDrawFlags_None, w);
        draw->AddLine(at(-0.15f, 0.75f), at(-0.15f, 0.25f), color, w);
        draw->AddLine(at(-0.15f, 0.25f), at(0.15f, 0.25f), color, w);
        draw->AddLine(at(0.15f, 0.25f), at(0.15f, 0.75f), color, w);
        break;
    }
    case Icon::Plugins:
        for (const float x : {-0.42f, 0.42f}) {
            for (const float y : {-0.42f, 0.42f}) {
                draw->AddRect(at(x - 0.32f, y - 0.32f), at(x + 0.32f, y + 0.32f), color, size * 0.08f, 0, w);
            }
        }
        break;
    case Icon::Logs:
        for (const float y : {-0.55f, 0.0f, 0.55f}) {
            draw->AddCircleFilled(at(-0.72f, y), w * 0.75f, color);
            draw->AddLine(at(-0.38f, y), at(0.8f, y), color, w);
        }
        break;
    case Icon::Settings:
        for (const auto& [y, knob] : {std::pair{-0.55f, 0.3f}, std::pair{0.0f, -0.35f}, std::pair{0.55f, 0.15f}}) {
            draw->AddLine(at(-0.8f, y), at(0.8f, y), color, w);
            draw->AddCircleFilled(at(knob, y), s * 0.2f, theme::palette().sidebar);
            draw->AddCircle(at(knob, y), s * 0.2f, color, 0, w);
        }
        break;
    case Icon::Folder: {
        const ImVec2 shape[] = {at(-0.85f, -0.6f), at(-0.25f, -0.6f), at(-0.05f, -0.38f), at(0.85f, -0.38f),
                                at(0.85f, 0.65f),  at(-0.85f, 0.65f)};
        draw->AddPolyline(shape, 6, color, ImDrawFlags_Closed, w);
        break;
    }
    case Icon::Search:
        draw->AddCircle(at(-0.12f, -0.12f), s * 0.55f, color, 0, w);
        draw->AddLine(at(0.28f, 0.28f), at(0.75f, 0.75f), color, w);
        break;
    case Icon::More:
        for (const float x : {-0.6f, 0.0f, 0.6f}) {
            draw->AddCircleFilled(at(x, 0), w * 0.9f, color);
        }
        break;
    case Icon::Power:
        draw->PathArcTo(c, s * 0.72f, -std::numbers::pi_v<float> * 0.5f + 0.75f,
                        std::numbers::pi_v<float> * 1.5f - 0.75f, 24);
        draw->PathStroke(color, ImDrawFlags_None, w);
        draw->AddLine(at(0, -0.85f), at(0, -0.1f), color, w);
        break;
    case Icon::Trash: {
        draw->AddLine(at(-0.8f, -0.5f), at(0.8f, -0.5f), color, w);
        draw->AddLine(at(-0.25f, -0.5f), at(-0.25f, -0.8f), color, w);
        draw->AddLine(at(-0.25f, -0.8f), at(0.25f, -0.8f), color, w);
        draw->AddLine(at(0.25f, -0.8f), at(0.25f, -0.5f), color, w);
        const ImVec2 bin[] = {at(-0.6f, -0.5f), at(-0.5f, 0.8f), at(0.5f, 0.8f), at(0.6f, -0.5f)};
        draw->AddPolyline(bin, 4, color, ImDrawFlags_None, w);
        break;
    }
    case Icon::Check: {
        const ImVec2 mark[] = {at(-0.65f, 0.05f), at(-0.2f, 0.5f), at(0.7f, -0.45f)};
        draw->AddPolyline(mark, 3, color, ImDrawFlags_None, w * 1.2f);
        break;
    }
    case Icon::Alert:
        draw->AddCircle(c, s * 0.85f, color, 0, w);
        draw->AddLine(at(0, -0.45f), at(0, 0.12f), color, w * 1.1f);
        draw->AddCircleFilled(at(0, 0.45f), w * 0.8f, color);
        break;
    case Icon::Link: {
        const ImVec2 arrow[] = {at(-0.1f, -0.7f), at(0.7f, -0.7f), at(0.7f, 0.1f)};
        draw->AddPolyline(arrow, 3, color, ImDrawFlags_None, w);
        draw->AddLine(at(0.7f, -0.7f), at(-0.2f, 0.2f), color, w);
        const ImVec2 box[] = {at(-0.25f, -0.55f), at(-0.75f, -0.55f), at(-0.75f, 0.75f), at(0.55f, 0.75f),
                              at(0.55f, 0.25f)};
        draw->AddPolyline(box, 5, color, ImDrawFlags_None, w);
        break;
    }
    }
}

void text(const char* value, ImFont* font, float size, ImU32 color) {
    ImGui::PushFont(font, size);
    ImGui::PushStyleColor(ImGuiCol_Text, color);
    ImGui::TextUnformatted(value);
    ImGui::PopStyleColor();
    ImGui::PopFont();
}

void wrapped(const char* value, ImFont* font, float size, ImU32 color) {
    ImGui::PushFont(font, size);
    ImGui::PushStyleColor(ImGuiCol_Text, color);
    ImGui::PushTextWrapPos(0);
    ImGui::TextUnformatted(value);
    ImGui::PopTextWrapPos();
    ImGui::PopStyleColor();
    ImGui::PopFont();
}

bool button(const char* label, Kind kind, Icon glyph, bool enabled) {
    const theme::Palette& p = theme::palette();
    ImGui::PushFont(theme::fonts().medium, theme::size::kBody);
    const char* end = ImGui::FindRenderedTextEnd(label);
    const ImVec2 label_size = ImGui::CalcTextSize(label, end);
    const float icon_size = 15;
    const float gap = glyph != Icon::None && label != end ? 8 : 0;
    const float icon_width = glyph != Icon::None ? icon_size + gap : 0;
    const ImVec2 size(label_size.x + icon_width + 32, 36);

    ImGui::BeginDisabled(!enabled);
    const bool clicked = ImGui::InvisibleButton(label, size);
    ImGui::EndDisabled();
    const bool hovered = enabled && ImGui::IsItemHovered();
    const bool held = enabled && ImGui::IsItemActive();
    if (enabled) {
        hand_cursor();
    }

    ImU32 fill = 0;
    ImU32 foreground = p.text;
    ImU32 border = 0;
    switch (kind) {
    case Kind::Primary:
        fill = held ? p.accent_active : hovered ? p.accent_hover : p.accent;
        foreground = p.on_accent;
        break;
    case Kind::Secondary:
        fill = held ? p.border : hovered ? p.hover : p.card;
        border = p.border;
        break;
    case Kind::Ghost:
        fill = held ? p.border : hovered ? p.hover : 0;
        foreground = hovered ? p.text : p.muted;
        break;
    case Kind::Danger:
        fill = held ? theme::fade(p.danger, 0.85f) : hovered ? theme::fade(p.danger, 0.92f) : p.danger;
        foreground = IM_COL32_WHITE;
        break;
    }
    const float alpha = enabled ? 1.0f : 0.45f;
    const ImVec2 min = ImGui::GetItemRectMin();
    const ImVec2 max = ImGui::GetItemRectMax();
    ImDrawList* draw = ImGui::GetWindowDrawList();
    if (fill != 0) {
        draw->AddRectFilled(min, max, theme::fade(fill, alpha), 10);
    }
    if (border != 0) {
        draw->AddRect(min, max, theme::fade(border, alpha), 10, 0, 1);
    }
    const float start = min.x + (size.x - label_size.x - icon_width) * 0.5f;
    if (glyph != Icon::None) {
        icon(glyph, ImVec2(start + icon_size * 0.5f, (min.y + max.y) * 0.5f), icon_size,
             theme::fade(foreground, alpha));
    }
    draw->AddText(ImVec2(start + icon_width, min.y + (size.y - label_size.y) * 0.5f), theme::fade(foreground, alpha),
                  label, end);
    ImGui::PopFont();
    return clicked;
}

float button_width(const char* label, Icon glyph) {
    ImGui::PushFont(theme::fonts().medium, theme::size::kBody);
    const char* end = ImGui::FindRenderedTextEnd(label);
    const float text = ImGui::CalcTextSize(label, end).x;
    ImGui::PopFont();
    const float icon_width = glyph != Icon::None ? 15.0f + (label != end ? 8.0f : 0.0f) : 0.0f;
    return text + icon_width + 32;
}

bool icon_button(const char* id, Icon glyph, float size) {
    const theme::Palette& p = theme::palette();
    const bool clicked = ImGui::InvisibleButton(id, ImVec2(size, size));
    hand_cursor();
    const bool hovered = ImGui::IsItemHovered();
    const ImVec2 min = ImGui::GetItemRectMin();
    const ImVec2 max = ImGui::GetItemRectMax();
    if (hovered || ImGui::IsItemActive()) {
        ImGui::GetWindowDrawList()->AddRectFilled(min, max, ImGui::IsItemActive() ? p.border : p.hover, 8);
    }
    icon(glyph, ImVec2((min.x + max.x) * 0.5f, (min.y + max.y) * 0.5f), size * 0.48f, hovered ? p.text : p.muted);
    return clicked;
}

bool toggle(const char* id, bool on, bool enabled) {
    const theme::Palette& p = theme::palette();
    const ImVec2 size(40, 24);
    ImGui::BeginDisabled(!enabled);
    const bool clicked = ImGui::InvisibleButton(id, size);
    ImGui::EndDisabled();
    if (enabled) {
        hand_cursor();
    }
    const float t = approach(ImGui::GetItemID(), on ? 1.0f : 0.0f);
    const ImVec2 min = ImGui::GetItemRectMin();
    const ImVec2 max = ImGui::GetItemRectMax();
    const float alpha = enabled ? 1.0f : 0.45f;
    ImDrawList* draw = ImGui::GetWindowDrawList();
    const ImU32 off = theme::dark() ? p.border : IM_COL32(0xDE, 0xD5, 0xCC, 0xFF);
    draw->AddRectFilled(min, max, theme::fade(mix(off, p.accent, t), alpha), size.y * 0.5f);
    const float radius = size.y * 0.5f - 3;
    const float x = min.x + 3 + radius + t * (size.x - 6 - radius * 2);
    const ImVec2 center(x, (min.y + max.y) * 0.5f);
    draw->AddCircleFilled(ImVec2(center.x, center.y + 0.8f), radius, theme::fade(p.shadow, alpha * 2.0f));
    draw->AddCircleFilled(center, radius, theme::fade(IM_COL32_WHITE, alpha));
    return clicked && enabled;
}

void pill(const char* value, ImU32 background, ImU32 foreground) {
    ImGui::PushFont(theme::fonts().medium, theme::size::kSmall);
    const ImVec2 label = ImGui::CalcTextSize(value);
    const ImVec2 size(label.x + 18, label.y + 8);
    const ImVec2 min = ImGui::GetCursorScreenPos();
    ImGui::Dummy(size);
    ImDrawList* draw = ImGui::GetWindowDrawList();
    draw->AddRectFilled(min, ImVec2(min.x + size.x, min.y + size.y), background, size.y * 0.5f);
    draw->AddText(ImVec2(min.x + 9, min.y + 4), foreground, value);
    ImGui::PopFont();
}

void dot(ImU32 color, float radius) {
    const ImVec2 min = ImGui::GetCursorScreenPos();
    const float height = ImGui::GetTextLineHeight();
    ImGui::Dummy(ImVec2(radius * 2, height));
    const ImVec2 center(min.x + radius, min.y + height * 0.5f);
    ImGui::GetWindowDrawList()->AddCircleFilled(center, radius + 3, theme::fade(color, 0.2f));
    ImGui::GetWindowDrawList()->AddCircleFilled(center, radius, color);
}

bool nav_item(Icon glyph, const char* label, bool selected) {
    const theme::Palette& p = theme::palette();
    const ImVec2 size(ImGui::GetContentRegionAvail().x, 38);
    const bool clicked = ImGui::InvisibleButton(label, size);
    hand_cursor();
    const bool hovered = ImGui::IsItemHovered();
    const float t = approach(ImGui::GetItemID(), selected ? 1.0f : hovered ? 0.5f : 0.0f, 20);
    const ImVec2 min = ImGui::GetItemRectMin();
    const ImVec2 max = ImGui::GetItemRectMax();
    ImDrawList* draw = ImGui::GetWindowDrawList();
    if (t > 0.01f) {
        const ImU32 fill = theme::dark() ? p.card : IM_COL32(0xE8, 0xDF, 0xD6, 0xFF);
        draw->AddRectFilled(min, max, theme::fade(fill, std::min(1.0f, t * (selected ? 1.0f : 1.4f))), 10);
    }
    const ImU32 color = selected ? p.text : hovered ? p.text : p.muted;
    icon(glyph, ImVec2(min.x + 22, (min.y + max.y) * 0.5f), 16, selected ? p.accent : color);
    ImFont* font = selected ? theme::fonts().semibold : theme::fonts().medium;
    const float height = theme::size::kBody;
    draw->AddText(font, height, ImVec2(min.x + 42, min.y + (size.y - height) * 0.5f - 1), color, label);
    return clicked;
}

bool segmented(const char* id, std::span<const char* const> items, int& selected, float width) {
    const theme::Palette& p = theme::palette();
    ImGui::PushID(id);
    const ImVec2 origin = ImGui::GetCursorScreenPos();
    const float height = 36;
    const float segment = width / static_cast<float>(items.size());
    ImDrawList* draw = ImGui::GetWindowDrawList();
    draw->AddRectFilled(origin, ImVec2(origin.x + width, origin.y + height), theme::dark() ? p.sidebar : p.soft, 10);
    const float slide = approach(ImGui::GetID("slide"), static_cast<float>(selected), 18);
    const ImVec2 knob(origin.x + 3 + slide * segment, origin.y + 3);
    draw->AddRectFilled(knob, ImVec2(knob.x + segment - 6, origin.y + height - 3), p.card, 8);
    draw->AddRect(knob, ImVec2(knob.x + segment - 6, origin.y + height - 3), p.border, 8);
    bool changed = false;
    ImGui::PushFont(theme::fonts().medium, theme::size::kBody);
    for (std::size_t index = 0; index < items.size(); ++index) {
        ImGui::SetCursorScreenPos(ImVec2(origin.x + segment * static_cast<float>(index), origin.y));
        ImGui::PushID(static_cast<int>(index));
        if (ImGui::InvisibleButton("segment", ImVec2(segment, height))) {
            changed = selected != static_cast<int>(index);
            selected = static_cast<int>(index);
        }
        hand_cursor();
        const bool active = selected == static_cast<int>(index);
        const ImVec2 label = ImGui::CalcTextSize(items[index]);
        draw->AddText(ImVec2(origin.x + segment * static_cast<float>(index) + (segment - label.x) * 0.5f,
                             origin.y + (height - label.y) * 0.5f),
                      active || ImGui::IsItemHovered() ? p.text : p.muted, items[index]);
        ImGui::PopID();
    }
    ImGui::PopFont();
    ImGui::SetCursorScreenPos(ImVec2(origin.x, origin.y + height));
    ImGui::Dummy(ImVec2(width, 0));
    ImGui::PopID();
    return changed;
}

bool search_field(const char* id, char* buffer, std::size_t size, const char* hint, float width) {
    const theme::Palette& p = theme::palette();
    ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, ImVec2(36, 9));
    ImGui::PushStyleVar(ImGuiStyleVar_FrameRounding, 10);
    ImGui::PushStyleColor(ImGuiCol_TextDisabled, p.faint);
    ImGui::SetNextItemWidth(width);
    const bool changed = ImGui::InputTextWithHint(id, hint, buffer, size);
    const bool focused = ImGui::IsItemActive();
    ImGui::PopStyleColor();
    ImGui::PopStyleVar(2);
    const ImVec2 min = ImGui::GetItemRectMin();
    const ImVec2 max = ImGui::GetItemRectMax();
    if (focused) {
        ImGui::GetWindowDrawList()->AddRect(ImVec2(min.x - 2, min.y - 2), ImVec2(max.x + 2, max.y + 2),
                                            theme::fade(p.accent, 0.35f), 12, 0, 2);
    }
    icon(Icon::Search, ImVec2(min.x + 19, (min.y + max.y) * 0.5f), 14, p.faint);
    return changed;
}

void begin_card(const char* id, float height, ImVec2 padding, float width) {
    ImGui::PushStyleColor(ImGuiCol_ChildBg, theme::palette().card);
    ImGui::PushStyleColor(ImGuiCol_Border, theme::palette().border);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, padding);
    ImGui::PushStyleVar(ImGuiStyleVar_ChildRounding, 14);
    ImGuiChildFlags flags = ImGuiChildFlags_Borders | ImGuiChildFlags_AlwaysUseWindowPadding;
    if (height <= 0) {
        flags |= ImGuiChildFlags_AutoResizeY;
    }
    ImGui::BeginChild(id, ImVec2(width, height), flags, ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoScrollWithMouse);
    ImGui::PopStyleVar(2);
    ImGui::PopStyleColor(2);
}

void end_card() {
    ImGui::EndChild();
}

void heading(const char* title, const char* subtitle) {
    text(title, theme::fonts().semibold, theme::size::kHeading, theme::palette().text);
    if (subtitle != nullptr) {
        ImGui::SetCursorPosY(ImGui::GetCursorPosY() - 4);
        text(subtitle, theme::fonts().regular, theme::size::kBody, theme::palette().muted);
    }
    ImGui::Dummy(ImVec2(0, 14));
}

void mark_animating() {
    animating = true;
}

bool take_animating() {
    return std::exchange(animating, false);
}

}
