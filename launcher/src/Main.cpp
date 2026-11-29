#include "Process.hpp"

#include <cstdio>
#include <filesystem>
#include <string>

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

}

int wmain() {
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
    if (game->has_module(kLoader)) {
        std::fputs("Mammoth is already loaded in this game.\n", stdout);
        return 0;
    }
    if (!inject(*game, home)) {
        std::fputs("Minecraft refused to load Mammoth. See logs/mammoth.log if it exists.\n", stderr);
        return 1;
    }
    std::printf("Mammoth is loaded into Minecraft (process %lu). Join a world to start it.\n", game->id());
    return 0;
}
