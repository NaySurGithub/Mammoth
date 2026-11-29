#pragma once

#include <cstddef>
#include <cstdint>
#include <span>

// raw access for plugins that go past the api; nothing here checks what the address means
namespace mammoth::unsafe::memory {

std::uintptr_t game_base();

// false instead of a crash on an unmapped page
bool read(std::uintptr_t address, std::span<std::byte> out);

// code pages too: protection is lifted for the write and the instruction cache flushed
bool write(std::uintptr_t address, std::span<const std::byte> bytes);

// up to 8 integer or pointer arguments, x64 convention; returns rax
std::uint64_t call(std::uintptr_t address, std::span<const std::uint64_t> arguments);

}
