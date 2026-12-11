#pragma once

#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>

namespace mammoth::game::abi {

// msvc std::string: 16 byte small buffer or heap pointer, size, capacity
// only passed as const&: the game copies what it keeps, the buffer stays ours
class String {
public:
    String() = default;
    explicit String(std::string_view text);
    ~String();

    String(const String&) = delete;
    String& operator=(const String&) = delete;

    // works on the game's strings too, the layout is the same
    [[nodiscard]] std::string_view view() const;

private:
    static constexpr std::size_t kSmallCapacity = 15;

    union {
        char small[kSmallCapacity + 1] = {};
        char* large;
    } storage_;
    std::size_t size_ = 0;
    std::size_t capacity_ = kSmallCapacity;
};

static_assert(sizeof(String) == 32);

// a copy of a game string through fault-safe reads, cut at max bytes; empty when unreadable
std::string read_string(std::uintptr_t address, std::size_t max);

// the string of a HashedString; since 26.70 a variant of std::string and {const char*, size_t} with its index
// index_offset past it, 0 for builds where it is a plain std::string
std::string read_hashed_string(std::uintptr_t address, std::uintptr_t index_offset, std::size_t max);

// msvc std::optional<std::string>: storage, then the engaged flag
struct EmptyOptionalString {
    alignas(8) std::byte storage[sizeof(String)] = {};
    bool engaged = false;
};

static_assert(sizeof(EmptyOptionalString) == 40);

}
