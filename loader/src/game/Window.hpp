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

struct Listeners {
    // once, right after install
    void (*startup)();
    // true swallows the key, the game never sees it; ignored for releases
    bool (*key)(const Key& key);
    // Mammoth.Uninject was posted, by request_uninject() or the launcher
    void (*uninject)();
};

// waits for the window; every listener runs on its thread
bool install(const Listeners& listeners);

// any thread; the uninject listener runs once the current message is done
void request_uninject();

// window thread; false when another subclass sits on top of ours and the procedure can't be put back
bool uninstall();

}
