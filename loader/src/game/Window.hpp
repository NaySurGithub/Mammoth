#pragma once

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

using Startup = void (*)();
// true swallows the key, the game never sees it; ignored for releases
using KeyListener = bool (*)(const Key& key);

// waits for the window, then runs startup once on its thread; every listener runs on that thread too
bool install(Startup startup, KeyListener on_key);

}
