#pragma once

#include <windows.h>

// Dear ImGui drawn over the game. Frames are built on the window's thread, where php runs, and drawn by the game's
// render thread in Present from a copy of the last frame.
namespace mammoth::render::overlay {

struct Listeners {
    // window thread: a frame is being built, ImGui calls go in it
    void (*frame)();
    // any thread: whether anything wants frames; without, nothing is built or drawn
    bool (*wanted)();
};

// hooks D3D12 through a throwaway swap chain; ImGui starts on the first Present after the game's queue is known
bool install(HWND window, const Listeners& listeners);

// window thread: the message the render thread posts after each Present
bool is_frame_message(UINT message);
void build_frame();

// window thread: feeds ImGui; true when ImGui keeps the message from the game, the mouse over a window or typing
bool handle_message(HWND window, UINT message, WPARAM wparam, LPARAM lparam);

// window thread: inside listeners.frame, the only time ImGui may be called
bool building();

// false when the render thread kept drawing: Mammoth must then stay loaded
bool uninstall();

}
