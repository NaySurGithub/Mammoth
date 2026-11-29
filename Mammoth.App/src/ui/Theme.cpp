#include "ui/Theme.hpp"

#include "app/Assets.hpp"

namespace mammoth::app::theme {
namespace {

// colors are written #rrggbb like the design they come from
constexpr ImU32 rgb(std::uint32_t hex, std::uint8_t alpha = 0xFF) {
    return IM_COL32((hex >> 16) & 0xFF, (hex >> 8) & 0xFF, hex & 0xFF, alpha);
}

// mammouth.ai: cream surfaces and a brown scale for the accents
constexpr Palette kLight{
    .background = rgb(0xFBF7F4),
    .sidebar = rgb(0xF2EDE9),
    .card = rgb(0xFFFDFB),
    .hover = rgb(0xF2EBE1),
    .border = rgb(0xEDE3D4),
    .text = rgb(0x311A17),
    .muted = rgb(0x7D6A60),
    .faint = rgb(0xB3A398),
    .accent = rgb(0x9F6C45),
    .accent_hover = rgb(0x915B3D),
    .accent_active = rgb(0x754533),
    .on_accent = rgb(0xFCFAF7),
    .soft = rgb(0xF2EBE1),
    .on_soft = rgb(0x754533),
    .success = rgb(0x4E8A5C),
    .warning = rgb(0xB8862B),
    .danger = rgb(0xC0463A),
    .shadow = rgb(0x56332D, 0x10),
};

constexpr Palette kDark{
    .background = rgb(0x212121),
    .sidebar = rgb(0x171717),
    .card = rgb(0x2A2A2C),
    .hover = rgb(0x333336),
    .border = rgb(0x3B3B3E),
    .text = rgb(0xF5F5F6),
    .muted = rgb(0x9A9BA3),
    .faint = rgb(0x6A6B73),
    .accent = rgb(0xC8A37C),
    .accent_hover = rgb(0xDDC7AB),
    .accent_active = rgb(0xB88557),
    .on_accent = rgb(0x311A17),
    .soft = rgb(0x3A3029),
    .on_soft = rgb(0xDDC7AB),
    .success = rgb(0x6DBA80),
    .warning = rgb(0xD9A846),
    .danger = rgb(0xE06A5E),
    .shadow = rgb(0x000000, 0x30),
};

const Palette* current = &kLight;
Fonts loaded;

ImFont* add_font(std::span<const std::uint8_t> data) {
    ImFontConfig config;
    config.FontDataOwnedByAtlas = false;
    config.OversampleH = 2;
    return ImGui::GetIO().Fonts->AddFontFromMemoryTTF(const_cast<std::uint8_t*>(data.data()),
                                                      static_cast<int>(data.size()), size::kBody, &config);
}

}

void load_fonts() {
    loaded.regular = add_font(assets::kInterRegular);
    loaded.medium = add_font(assets::kInterMedium);
    loaded.semibold = add_font(assets::kInterSemiBold);
    loaded.bold = add_font(assets::kInterBold);
    ImGui::GetIO().FontDefault = loaded.regular;
}

const Fonts& fonts() {
    return loaded;
}

void apply(bool dark) {
    current = dark ? &kDark : &kLight;
    const Palette& p = *current;
    ImGuiStyle& style = ImGui::GetStyle();
    style.WindowPadding = ImVec2(0, 0);
    style.WindowRounding = 0;
    style.WindowBorderSize = 0;
    style.ChildRounding = 12;
    style.ChildBorderSize = 1;
    style.PopupRounding = 10;
    style.PopupBorderSize = 1;
    style.FrameRounding = 9;
    style.FramePadding = ImVec2(12, 8);
    style.FrameBorderSize = 1;
    style.ItemSpacing = ImVec2(10, 10);
    style.ItemInnerSpacing = ImVec2(8, 6);
    style.ScrollbarSize = 10;
    style.ScrollbarRounding = 10;
    style.GrabRounding = 10;
    style.SelectableTextAlign = ImVec2(0, 0.5f);
    style.AntiAliasedFill = true;
    style.AntiAliasedLines = true;

    ImVec4* colors = style.Colors;
    colors[ImGuiCol_Text] = vec(p.text);
    colors[ImGuiCol_TextDisabled] = vec(p.faint);
    colors[ImGuiCol_WindowBg] = vec(p.background);
    colors[ImGuiCol_ChildBg] = ImVec4(0, 0, 0, 0);
    colors[ImGuiCol_PopupBg] = vec(p.card);
    colors[ImGuiCol_Border] = vec(p.border);
    colors[ImGuiCol_BorderShadow] = ImVec4(0, 0, 0, 0);
    colors[ImGuiCol_FrameBg] = vec(p.card);
    colors[ImGuiCol_FrameBgHovered] = vec(p.card);
    colors[ImGuiCol_FrameBgActive] = vec(p.card);
    colors[ImGuiCol_ScrollbarBg] = ImVec4(0, 0, 0, 0);
    colors[ImGuiCol_ScrollbarGrab] = vec(fade(p.muted, 0.25f));
    colors[ImGuiCol_ScrollbarGrabHovered] = vec(fade(p.muted, 0.4f));
    colors[ImGuiCol_ScrollbarGrabActive] = vec(fade(p.muted, 0.55f));
    colors[ImGuiCol_CheckMark] = vec(p.accent);
    colors[ImGuiCol_Button] = vec(p.soft);
    colors[ImGuiCol_ButtonHovered] = vec(p.hover);
    colors[ImGuiCol_ButtonActive] = vec(p.border);
    colors[ImGuiCol_Header] = vec(p.soft);
    colors[ImGuiCol_HeaderHovered] = vec(p.hover);
    colors[ImGuiCol_HeaderActive] = vec(p.border);
    colors[ImGuiCol_Separator] = vec(p.border);
    colors[ImGuiCol_TextSelectedBg] = vec(fade(p.accent, 0.3f));
    colors[ImGuiCol_NavCursor] = vec(fade(p.accent, 0.6f));
    colors[ImGuiCol_ModalWindowDimBg] = vec(fade(p.text, 0.25f));
    colors[ImGuiCol_InputTextCursor] = vec(p.accent);
}

bool dark() {
    return current == &kDark;
}

const Palette& palette() {
    return *current;
}

ImU32 fade(ImU32 color, float alpha) {
    const auto base = static_cast<float>((color >> IM_COL32_A_SHIFT) & 0xFF);
    return (color & ~IM_COL32_A_MASK) | (static_cast<ImU32>(base * alpha) << IM_COL32_A_SHIFT);
}

ImVec4 vec(ImU32 color) {
    return ImGui::ColorConvertU32ToFloat4(color);
}

}
