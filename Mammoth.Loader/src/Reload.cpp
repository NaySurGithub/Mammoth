#include "Reload.hpp"

#include "Log.hpp"
#include "Paths.hpp"

#include <windows.h>

#include <string>

namespace mammoth::reload {

bool request() {
    // its own process, so it outlives the Mammoth it unloads
    std::wstring command = L"\"" + (paths::home() / "MammothLauncher.exe").wstring() + L"\" --reload";
    STARTUPINFOW startup{};
    startup.cb = sizeof(startup);
    PROCESS_INFORMATION process{};
    if (!CreateProcessW(nullptr, command.data(), nullptr, nullptr, FALSE, CREATE_NO_WINDOW | DETACHED_PROCESS, nullptr,
                        paths::home().wstring().c_str(), &startup, &process)) {
        log::error("couldn't start the launcher to reload");
        return false;
    }
    CloseHandle(process.hThread);
    CloseHandle(process.hProcess);
    log::info("reloading");
    return true;
}

}
