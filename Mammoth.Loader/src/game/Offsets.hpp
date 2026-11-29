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

// generated from Mammoth.Loader/offsets/*.json
#include <mammoth/GeneratedOffsets.hpp>

namespace mammoth::offsets {

// the table of the running build, or the newest one when the build is unknown: fingerprints then turn off what moved
const Table& select(std::string_view build);

// the table select() picked
const Table& get();

}
