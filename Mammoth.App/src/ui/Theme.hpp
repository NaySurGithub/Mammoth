#pragma once

#include <imgui.h>

namespace mammoth::app::theme {

struct Palette {
    ImU32 background;
    ImU32 sidebar;
    ImU32 card;
    ImU32 hover;
    ImU32 border;
    ImU32 text;
    ImU32 muted;
    ImU32 faint;
    ImU32 accent;
    ImU32 accent_hover;
    ImU32 accent_active;
    ImU32 on_accent;
    ImU32 soft;
    ImU32 on_soft;
    ImU32 success;
    ImU32 warning;
    ImU32 danger;
    ImU32 shadow;
};

struct Fonts {
    ImFont* regular = nullptr;
    ImFont* medium = nullptr;
    ImFont* semibold = nullptr;
    ImFont* bold = nullptr;
};

namespace size {

inline constexpr float kSmall = 12.5f;
inline constexpr float kBody = 14.0f;
inline constexpr float kTitle = 16.5f;
inline constexpr float kHeading = 26.0f;
inline constexpr float kDisplay = 21.0f;

}

void load_fonts();
const Fonts& fonts();

void apply(bool dark);
[[nodiscard]] bool dark();
const Palette& palette();

// a palette color at another opacity
ImU32 fade(ImU32 color, float alpha);
ImVec4 vec(ImU32 color);

}
