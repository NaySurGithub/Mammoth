#pragma once

#include <cstdint>
#include <string_view>

namespace mammoth::offsets {

// a function, or a site inside one for a mid hook
struct Function {
    std::string_view name;
    std::uintptr_t rva;
    // hex bytes, ?? matches any
    std::string_view fingerprint;
};

}

// generated from Mammoth.Loader/offsets/<version>.json
#include <mammoth/GeneratedOffsets.hpp>
