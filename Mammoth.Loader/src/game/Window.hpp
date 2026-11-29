#pragma once

#include <windows.h>

// the game's main window, subclassed: no offsets, it survives game updates
namespace mammoth::game::window {

enum class KeyAction {
    Press,
    // windows repeats a key that stays down
    Held,
    Release,
};

struct Key {
    // windows virtual-key code
    unsigned int code;
    KeyAction action;
};

enum class MouseButton {
    Left,
    Right,
    Middle,
    Back,
    Forward,
};

struct Click {
    MouseButton button;
    bool pressed;
};

struct Scroll {
    // notches, positive away from the player or to the right
    float amount;
    bool horizontal;
};

struct Listeners {
    // once, right after install
    void (*startup)();
    // 20 times a second, in menus too
    void (*tick)();
    // every message first; true keeps it from the game and from the listeners below
    bool (*message)(HWND window, UINT message, WPARAM wparam, LPARAM lparam);
    // true swallows the key, the game never sees it; ignored for releases
    bool (*key)(const Key& key);
    // true swallows the press or the scroll; ignored for releases
    bool (*click)(const Click& click);
    bool (*scroll)(const Scroll& scroll);
    // Mammoth.Uninject was posted, by request_uninject() or the launcher
    void (*uninject)();
};

// waits for the window; every listener runs on its thread
bool install(const Listeners& listeners);

// any thread; the uninject listener runs once the current message is done
void request_uninject();

// null until install() found it
HWND handle();

// window thread; false when another subclass sits on top of ours and the procedure can't be put back
bool uninstall();

}
