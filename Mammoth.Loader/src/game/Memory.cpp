#include "game/Memory.hpp"

#include <windows.h>

namespace mammoth::game::memory {

bool read(std::uintptr_t address, void* out, std::size_t size) {
    if (address == 0) {
        return false;
    }
    // fails instead of faulting on an unmapped page
    SIZE_T copied = 0;
    const BOOL done =
        ReadProcessMemory(GetCurrentProcess(), reinterpret_cast<const void*>(address), out, size, &copied);
    return done && copied == size;
}

bool write(std::uintptr_t address, const void* in, std::size_t size) {
    if (address == 0) {
        return false;
    }
    SIZE_T copied = 0;
    const BOOL done = WriteProcessMemory(GetCurrentProcess(), reinterpret_cast<void*>(address), in, size, &copied);
    return done && copied == size;
}

}
