#include "game/Reach.hpp"

#include "game/Image.hpp"
#include "game/Offsets.hpp"
#include "unsafe/Memory.hpp"

#include <windows.h>

#include <array>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <limits>
#include <span>

namespace mammoth::game::reach {
namespace {

// movss xmm7, [rip + survival]; jmp +8; movss xmm7, [rip + creative]
constexpr std::size_t kSize = 18;
constexpr std::size_t kFirst = 4;
constexpr std::size_t kSecond = 14;
// rip-relative operands reach 2 GiB either way, so the value lives near the code
constexpr std::uintptr_t kRel32 = 0x7FE00000;

std::uintptr_t site = 0;
float* value = nullptr;
std::array<std::byte, kSize> original{};

float* allocate_near(std::uintptr_t code) {
    SYSTEM_INFO info{};
    GetSystemInfo(&info);
    const std::uintptr_t granularity = info.dwAllocationGranularity != 0 ? info.dwAllocationGranularity : 0x10000;
    for (std::uintptr_t distance = granularity; distance < kRel32; distance += granularity) {
        for (const std::uintptr_t candidate : {code > distance ? code - distance : 0, code + distance}) {
            auto* address = reinterpret_cast<void*>(candidate & ~(granularity - 1));
            MEMORY_BASIC_INFORMATION region{};
            if (address == nullptr || VirtualQuery(address, &region, sizeof(region)) == 0 || region.State != MEM_FREE) {
                continue;
            }
            if (void* page = VirtualAlloc(address, 0x1000, MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE)) {
                return static_cast<float*>(page);
            }
        }
    }
    return nullptr;
}

bool write_operand(std::size_t at) {
    // the operand counts from the end of its instruction, four bytes past the operand itself
    const auto next = static_cast<std::intptr_t>(site + at + sizeof(std::int32_t));
    const std::intptr_t delta = reinterpret_cast<std::intptr_t>(value) - next;
    if (delta < std::numeric_limits<std::int32_t>::min() || delta > std::numeric_limits<std::int32_t>::max()) {
        return false;
    }
    const auto operand = static_cast<std::int32_t>(delta);
    return unsafe::memory::write(site + at, std::as_bytes(std::span(&operand, 1)));
}

bool install() {
    if (site != 0) {
        return true;
    }
    const offsets::Function& load = offsets::get().Reach.DistanceLoad;
    if (load.rva == 0 || !Image::current().matches(load)) {
        return false;
    }
    const std::uintptr_t code = Image::current().resolve(load.rva);
    float* page = allocate_near(code);
    if (page == nullptr) {
        return false;
    }
    std::memcpy(original.data(), reinterpret_cast<const void*>(code), kSize);
    site = code;
    value = page;
    if (!write_operand(kFirst) || !write_operand(kSecond)) {
        uninstall();
        return false;
    }
    return true;
}

}

bool set(std::optional<float> blocks) {
    if (!blocks) {
        uninstall();
        return true;
    }
    if (!install()) {
        return false;
    }
    *value = *blocks;
    return true;
}

std::optional<float> get() {
    return value != nullptr ? std::optional<float>(*value) : std::nullopt;
}

void uninstall() {
    if (site == 0) {
        return;
    }
    unsafe::memory::write(site, original);
    site = 0;
    // a thread may still be inside the code that read it: the page stays, it's one page for the whole game
    value = nullptr;
}

}
