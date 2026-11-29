#pragma once

#include <imgui.h>

#include <cstddef>
#include <span>

// the app's controls, drawn by hand to look like the web design rather than stock ImGui
namespace mammoth::app::widgets {

enum class Kind {
    Primary,
    Secondary,
    Ghost,
    Danger,
};

enum class Icon {
    None,
    Home,
    Plugins,
    Logs,
    Settings,
    Folder,
    Search,
    More,
    Power,
    Trash,
    Check,
    Alert,
    Link,
};

void icon(Icon icon, ImVec2 center, float size, ImU32 color);

// text in one of the theme's fonts
void text(const char* text, ImFont* font, float size, ImU32 color);
void wrapped(const char* text, ImFont* font, float size, ImU32 color);

bool button(const char* label, Kind kind = Kind::Primary, Icon icon = Icon::None, bool enabled = true);
// the width button() takes, to right align a row of them
float button_width(const char* label, Icon icon = Icon::None);
bool icon_button(const char* id, Icon icon, float size = 32);

// true when clicked, the caller flips the value; the knob slides to it
bool toggle(const char* id, bool on, bool enabled = true);

void pill(const char* text, ImU32 background, ImU32 foreground);
void dot(ImU32 color, float radius = 4);

bool nav_item(Icon icon, const char* label, bool selected);
bool segmented(const char* id, std::span<const char* const> items, int& selected, float width);
bool search_field(const char* id, char* buffer, std::size_t size, const char* hint, float width);

// a bordered rounded panel; a height of 0 fits the content
void begin_card(const char* id, float height = 0, ImVec2 padding = ImVec2(22, 20), float width = 0);
void end_card();

// the page title and the line under it
void heading(const char* title, const char* subtitle);

// set while something moves, so the loop draws every frame instead of waiting for input
void mark_animating();
bool take_animating();

}
