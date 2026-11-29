#include "game/Window.hpp"

#include "game/Image.hpp"

#include <windows.h>

#include <chrono>
#include <thread>

namespace mammoth::game::window {
namespace {

constexpr auto kSearchInterval = std::chrono::milliseconds(100);
constexpr auto kSearchTimeout = std::chrono::minutes(5);

HWND window = nullptr;
WNDPROC original = nullptr;
UINT startup_message = 0;
// the launcher posts the same registered message
UINT uninject_message = 0;
Listeners listening{};
bool installed = false;
// a cancelled key still produces a WM_CHAR, queued before the key was dispatched
bool swallow_char = false;

LRESULT CALLBACK procedure(HWND handle, UINT message, WPARAM wparam, LPARAM lparam) {
    if (message == startup_message) {
        listening.startup();
        return 0;
    }
    if (message == uninject_message) {
        listening.uninject();
        return 0;
    }
    if (!installed) {
        return CallWindowProcW(original, handle, message, wparam, lparam);
    }
    if (message == WM_KEYDOWN || message == WM_SYSKEYDOWN) {
        // bit 30: the key was already down, this is a repeat
        const bool repeat = (lparam & (1 << 30)) != 0;
        const Key key{
            .code = static_cast<unsigned int>(wparam),
            .action = repeat ? KeyAction::Held : KeyAction::Press,
        };
        // alt+f4 always reaches the game, no plugin can trap the player
        const bool closing = message == WM_SYSKEYDOWN && wparam == VK_F4;
        swallow_char = listening.key(key) && !closing;
        if (swallow_char) {
            return 0;
        }
    } else if (message == WM_KEYUP || message == WM_SYSKEYUP) {
        // a swallowed release would leave the key stuck down in the game
        listening.key(Key{.code = static_cast<unsigned int>(wparam), .action = KeyAction::Release});
    } else if ((message == WM_CHAR || message == WM_SYSCHAR) && swallow_char) {
        swallow_char = false;
        return 0;
    }
    return CallWindowProcW(original, handle, message, wparam, lparam);
}

BOOL CALLBACK match(HWND handle, LPARAM found) {
    DWORD process = 0;
    GetWindowThreadProcessId(handle, &process);
    if (process != GetCurrentProcessId() || GetWindow(handle, GW_OWNER) != nullptr) {
        return TRUE;
    }
    // the game's own procedure, not an ime or overlay window of the process
    const auto handler = static_cast<std::uintptr_t>(GetWindowLongPtrW(handle, GWLP_WNDPROC));
    if (!Image::current().contains_code(handler)) {
        return TRUE;
    }
    *reinterpret_cast<HWND*>(found) = handle;
    return FALSE;
}

HWND find() {
    const auto deadline = std::chrono::steady_clock::now() + kSearchTimeout;
    while (std::chrono::steady_clock::now() < deadline) {
        HWND found = nullptr;
        EnumWindows(&match, reinterpret_cast<LPARAM>(&found));
        if (found != nullptr) {
            return found;
        }
        std::this_thread::sleep_for(kSearchInterval);
    }
    return nullptr;
}

}

bool install(const Listeners& listeners) {
    window = find();
    if (window == nullptr) {
        return false;
    }
    listening = listeners;
    startup_message = RegisterWindowMessageW(L"Mammoth.Startup");
    uninject_message = RegisterWindowMessageW(L"Mammoth.Uninject");
    // set before the swap: the window thread may call procedure right away
    original = reinterpret_cast<WNDPROC>(GetWindowLongPtrW(window, GWLP_WNDPROC));
    installed = true;
    if (SetWindowLongPtrW(window, GWLP_WNDPROC, reinterpret_cast<LONG_PTR>(&procedure)) == 0) {
        installed = false;
        return false;
    }
    return PostMessageW(window, startup_message, 0, 0) != FALSE;
}

void request_uninject() {
    PostMessageW(window, uninject_message, 0, 0);
}

bool uninstall() {
    installed = false;
    const auto current = reinterpret_cast<WNDPROC>(GetWindowLongPtrW(window, GWLP_WNDPROC));
    if (current != &procedure) {
        return false;
    }
    SetWindowLongPtrW(window, GWLP_WNDPROC, reinterpret_cast<LONG_PTR>(original));
    return true;
}

}
