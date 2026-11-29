#pragma once

#include "game/Offsets.hpp"

#include <cstdint>
#include <string>

namespace mammoth::game {

class Image {
public:
    static const Image& current();

    [[nodiscard]] const std::string& build() const;
    [[nodiscard]] std::uintptr_t resolve(std::uintptr_t rva) const;
    [[nodiscard]] bool contains_code(std::uintptr_t address) const;

    // still starts with the bytes the offsets were made from
    [[nodiscard]] bool matches(const offsets::Function& function) const;

private:
    Image();

    std::uintptr_t base_ = 0;
    std::uintptr_t code_begin_ = 0;
    std::uintptr_t code_end_ = 0;
    std::string build_;
};

}
