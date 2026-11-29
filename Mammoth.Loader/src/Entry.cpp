#include "Loader.hpp"

#include <windows.h>

namespace {

DWORD WINAPI run(LPVOID module) {
    mammoth::loader::start(module);
    return 0;
}

}

// no hooks or file work under the loader lock: only start a thread
extern "C" BOOL WINAPI DllMain(HINSTANCE instance, DWORD reason, LPVOID) {
    if (reason != DLL_PROCESS_ATTACH) {
        return TRUE;
    }
    DisableThreadLibraryCalls(instance);
    HANDLE thread = CreateThread(nullptr, 0, &run, instance, 0, nullptr);
    if (thread != nullptr) {
        CloseHandle(thread);
    }
    return TRUE;
}
