#pragma once

#include <cstddef>
#include <cstdint>
#include <optional>
#include <type_traits>

// game objects come and go: their pointers are never dereferenced directly
namespace mammoth::game::memory {

bool read(std::uintptr_t address, void* out, std::size_t size);

// data pages only, false instead of a fault
bool write(std::uintptr_t address, const void* in, std::size_t size);

template <typename T>
    requires std::is_trivially_copyable_v<T>
bool write(std::uintptr_t address, const T& value) {
    return write(address, &value, sizeof(value));
}

template <typename T>
    requires std::is_trivially_copyable_v<T>
std::optional<T> read(std::uintptr_t address) {
    T value{};
    if (!read(address, &value, sizeof(value))) {
        return std::nullopt;
    }
    return value;
}

}
