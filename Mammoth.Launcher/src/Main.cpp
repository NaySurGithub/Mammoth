#include "Process.hpp"

#include <cstdio>
#include <filesystem>
#include <string>
#include <string_view>

namespace {

constexpr std::wstring_view kGame = L"Minecraft.Windows.exe";
constexpr std::wstring_view kLoader = L"Mammoth.dll";

std::filesystem::path own_directory() {
    std::wstring file(MAX_PATH, L'\0');
    const DWORD length = GetModuleFileNameW(nullptr, file.data(), static_cast<DWORD>(file.size()));
    file.resize(length);
    return std::filesystem::path(file).parent_path();
}

// php/ joins the game's dll search path while Mammoth.dll loads, for php8ts.dll; put back right after
bool inject(mammoth::launcher::Process& game, const std::filesystem::path& home) {
    HMODULE kernel32 = GetModuleHandleW(L"kernel32.dll");
    const auto set_dll_directory =
        reinterpret_cast<LPTHREAD_START_ROUTINE>(reinterpret_cast<void*>(GetProcAddress(kernel32, "SetDllDirectoryW")));
    const auto load_library =
        reinterpret_cast<LPTHREAD_START_ROUTINE>(reinterpret_cast<void*>(GetProcAddress(kernel32, "LoadLibraryW")));

    const std::wstring php = (home / "php").wstring();
    const std::wstring loader = (home / kLoader).wstring();
    const auto searched = game.call(set_dll_directory, &php);
    const auto loaded = game.call(load_library, &loader);
    if (searched && *searched != 0) {
        game.call(set_dll_directory, nullptr);
    }
    // the module handle comes back cut to 32 bits: only zero matters
    return loaded && *loaded != 0;
}

struct Uninject {
    DWORD process;
    UINT message;
    bool posted;
};

// only Mammoth's window procedure knows the message: the game's other windows ignore it
BOOL CALLBACK post_uninject(HWND window, LPARAM context) {
    auto& uninject = *reinterpret_cast<Uninject*>(context);
    DWORD process = 0;
    GetWindowThreadProcessId(window, &process);
    if (process == uninject.process && PostMessageW(window, uninject.message, 0, 0)) {
        uninject.posted = true;
    }
    return TRUE;
}

int uninject(const mammoth::launcher::Process& game) {
    if (!game.has_module(kLoader)) {
        std::fputs("Mammoth isn't loaded in this game.\n", stdout);
        return 0;
    }
    Uninject uninject{
        .process = game.id(),
        .message = RegisterWindowMessageW(L"Mammoth.Uninject"),
        .posted = false,
    };
    EnumWindows(&post_uninject, reinterpret_cast<LPARAM>(&uninject));
    if (!uninject.posted) {
        std::fputs("Couldn't reach the game's window.\n", stderr);
        return 1;
    }
    std::fputs("Mammoth is leaving the game. See logs/mammoth.log.\n", stdout);
    return 0;
}

}

// Mammoth unloads itself a moment after it was asked to, once PHP and the hooks are gone
bool wait_unloaded(const mammoth::launcher::Process& game) {
    constexpr int kTries = 100;
    constexpr DWORD kStep = 100;
    for (int attempt = 0; attempt < kTries; ++attempt) {
        if (!game.has_module(kLoader)) {
            return true;
        }
        Sleep(kStep);
    }
    return false;
}

int wmain(int argc, wchar_t** argv) {
    const std::wstring_view mode = argc > 1 ? std::wstring_view(argv[1]) : std::wstring_view();
    const bool uninjecting = mode == L"--uninject";
    // what a plugin's code change needs: php can't unload a class, a fresh Mammoth can
    const bool reloading = mode == L"--reload";
    const std::filesystem::path home = own_directory();
    if (!std::filesystem::exists(home / kLoader)) {
        std::fputs("Mammoth.dll is missing, keep the launcher in the Mammoth folder.\n", stderr);
        return 1;
    }

    auto game = mammoth::launcher::Process::find(kGame);
    if (!game) {
        std::fputs("Minecraft isn't running. Start the game, then run the launcher again.\n", stderr);
        return 1;
    }
    if (uninjecting) {
        return uninject(*game);
    }
    if (reloading && game->has_module(kLoader)) {
        if (uninject(*game) != 0) {
            return 1;
        }
        if (!wait_unloaded(*game)) {
            std::fputs("Mammoth didn't leave the game, see logs/mammoth.log.\n", stderr);
            return 1;
        }
    }
    if (game->has_module(kLoader)) {
        std::fputs("Mammoth is already loaded in this game.\n", stdout);
        return 0;
    }
    if (!inject(*game, home)) {
        std::fputs("Minecraft refused to load Mammoth. See logs/mammoth.log if it exists.\n", stderr);
        return 1;
    }
    std::printf("Mammoth is loaded into Minecraft (process %lu).\n", game->id());
    return 0;
}
