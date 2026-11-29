#include "game/Window.hpp"

#include "game/Image.hpp"

#include <windows.h>

#include <chrono>
#include <optional>
#include <thread>

namespace mammoth::game::window {
namespace {

constexpr auto kSearchInterval = std::chrono::milliseconds(100);
constexpr auto kSearchTimeout = std::chrono::minutes(5);
// the game's own tick rate; an id no game timer uses
constexpr UINT kTickMilliseconds = 50;
constexpr UINT_PTR kTickTimer = 0x4D414D4D;

HWND window = nullptr;
WNDPROC original = nullptr;
UINT startup_message = 0;
// the launcher posts the same registered message
UINT uninject_message = 0;
Listeners listening{};
bool installed = false;
// a cancelled key still produces a WM_CHAR, queued before the key was dispatched
bool swallow_char = false;

// the button and whether it went down, for the mouse button messages
std::optional<Click> click_of(UINT message, WPARAM wparam) {
    switch (message) {
    case WM_LBUTTONDOWN:
    case WM_LBUTTONDBLCLK:
        return Click{MouseButton::Left, true};
    case WM_LBUTTONUP:
        return Click{MouseButton::Left, false};
    case WM_RBUTTONDOWN:
    case WM_RBUTTONDBLCLK:
        return Click{MouseButton::Right, true};
    case WM_RBUTTONUP:
        return Click{MouseButton::Right, false};
    case WM_MBUTTONDOWN:
    case WM_MBUTTONDBLCLK:
        return Click{MouseButton::Middle, true};
    case WM_MBUTTONUP:
        return Click{MouseButton::Middle, false};
    case WM_XBUTTONDOWN:
    case WM_XBUTTONDBLCLK:
    case WM_XBUTTONUP: {
        const MouseButton button = GET_XBUTTON_WPARAM(wparam) == XBUTTON1 ? MouseButton::Back : MouseButton::Forward;
        return Click{button, message != WM_XBUTTONUP};
    }
    default:
        return std::nullopt;
    }
}

LRESULT CALLBACK procedure(HWND handle, UINT message, WPARAM wparam, LPARAM lparam) {
    if (message == startup_message) {
        // the window's own thread has to start its timers
        SetTimer(handle, kTickTimer, kTickMilliseconds, nullptr);
        listening.startup();
        return 0;
    }
    if (message == WM_TIMER && wparam == kTickTimer) {
        if (installed) {
            listening.tick();
        }
        return 0;
    }
    if (message == uninject_message) {
        listening.uninject();
        return 0;
    }
    if (!installed) {
        return CallWindowProcW(original, handle, message, wparam, lparam);
    }
    if (listening.message(handle, message, wparam, lparam)) {
        return 0;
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
    } else if (const auto click = click_of(message, wparam)) {
        // a swallowed release would leave the button stuck down in the game
        if (listening.click(*click) && click->pressed) {
            // the x buttons expect TRUE back once handled
            return message == WM_XBUTTONDOWN || message == WM_XBUTTONDBLCLK ? TRUE : 0;
        }
    } else if (message == WM_MOUSEWHEEL || message == WM_MOUSEHWHEEL) {
        const Scroll scroll{
            .amount = static_cast<float>(GET_WHEEL_DELTA_WPARAM(wparam)) / WHEEL_DELTA,
            .horizontal = message == WM_MOUSEHWHEEL,
        };
        if (listening.scroll(scroll)) {
            return 0;
        }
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

HWND handle() {
    return window;
}

void request_uninject() {
    PostMessageW(window, uninject_message, 0, 0);
}

bool uninstall() {
    installed = false;
    KillTimer(window, kTickTimer);
    const auto current = reinterpret_cast<WNDPROC>(GetWindowLongPtrW(window, GWLP_WNDPROC));
    if (current != &procedure) {
        return false;
    }
    SetWindowLongPtrW(window, GWLP_WNDPROC, reinterpret_cast<LONG_PTR>(original));
    return true;
}

}
