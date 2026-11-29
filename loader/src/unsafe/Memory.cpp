#include "unsafe/Memory.hpp"

#include "game/Memory.hpp"

#include <windows.h>

#include <array>
#include <cstring>

namespace mammoth::unsafe::memory {

std::uintptr_t game_base() {
    return reinterpret_cast<std::uintptr_t>(GetModuleHandleW(nullptr));
}

bool read(std::uintptr_t address, std::span<std::byte> out) {
    return game::memory::read(address, out.data(), out.size());
}

bool write(std::uintptr_t address, std::span<const std::byte> bytes) {
    auto* target = reinterpret_cast<void*>(address);
    DWORD protection = 0;
    if (bytes.empty() || !VirtualProtect(target, bytes.size(), PAGE_EXECUTE_READWRITE, &protection)) {
        return false;
    }
    std::memcpy(target, bytes.data(), bytes.size());
    VirtualProtect(target, bytes.size(), protection, &protection);
    FlushInstructionCache(GetCurrentProcess(), target, bytes.size());
    return true;
}

std::uint64_t call(std::uintptr_t address, std::span<const std::uint64_t> arguments) {
    // extra arguments are ignored by the callee, so every call passes all 8
    std::array<std::uint64_t, 8> passed{};
    for (std::size_t index = 0; index < arguments.size() && index < passed.size(); ++index) {
        passed[index] = arguments[index];
    }
    using Function = std::uint64_t (*)(std::uint64_t, std::uint64_t, std::uint64_t, std::uint64_t, std::uint64_t,
                                       std::uint64_t, std::uint64_t, std::uint64_t);
    return reinterpret_cast<Function>(address)(passed[0], passed[1], passed[2], passed[3], passed[4], passed[5],
                                               passed[6], passed[7]);
}

}
