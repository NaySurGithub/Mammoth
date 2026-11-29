#pragma once

#include <cstdint>
#include <string_view>

namespace mammoth::offsets {

struct Function {
    std::string_view name;
    std::uintptr_t rva;
    // hex bytes, ?? matches any
    std::string_view fingerprint;
};

}

// generated from offsets/<version>.json
#include <mammoth/GeneratedOffsets.hpp>
