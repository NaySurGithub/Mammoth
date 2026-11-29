#include "game/Image.hpp"

#include <windows.h>
#include <winver.h>

#include <charconv>
#include <cstring>
#include <format>
#include <string_view>

namespace mammoth::game {
namespace {

// read from the loaded resources: no version.dll needed
std::string read_build(HMODULE module) {
    HRSRC resource = FindResourceW(module, MAKEINTRESOURCEW(1), RT_VERSION);
    HGLOBAL loaded = resource != nullptr ? LoadResource(module, resource) : nullptr;
    const auto* data = static_cast<const std::byte*>(loaded != nullptr ? LockResource(loaded) : nullptr);
    const DWORD size = resource != nullptr ? SizeofResource(module, resource) : 0;
    if (data == nullptr) {
        return {};
    }
    for (DWORD at = 0; at + sizeof(VS_FIXEDFILEINFO) <= size; at += 4) {
        VS_FIXEDFILEINFO info{};
        std::memcpy(&info, data + at, sizeof(info));
        if (info.dwSignature == VS_FFI_SIGNATURE) {
            return std::format("{}.{}.{}.{}", HIWORD(info.dwFileVersionMS), LOWORD(info.dwFileVersionMS),
                               HIWORD(info.dwFileVersionLS), LOWORD(info.dwFileVersionLS));
        }
    }
    return {};
}

}

const Image& Image::current() {
    static const Image image;
    return image;
}

Image::Image() {
    HMODULE module = GetModuleHandleW(nullptr);
    base_ = reinterpret_cast<std::uintptr_t>(module);
    build_ = read_build(module);

    const auto* dos = reinterpret_cast<const IMAGE_DOS_HEADER*>(base_);
    const auto* nt = reinterpret_cast<const IMAGE_NT_HEADERS64*>(base_ + dos->e_lfanew);
    const IMAGE_SECTION_HEADER* section = IMAGE_FIRST_SECTION(nt);
    for (WORD index = 0; index < nt->FileHeader.NumberOfSections; ++index, ++section) {
        if ((section->Characteristics & IMAGE_SCN_MEM_EXECUTE) != 0) {
            code_begin_ = base_ + section->VirtualAddress;
            code_end_ = code_begin_ + section->Misc.VirtualSize;
            break;
        }
    }
}

const std::string& Image::build() const {
    return build_;
}

std::uintptr_t Image::resolve(std::uintptr_t rva) const {
    return base_ + rva;
}

bool Image::contains_code(std::uintptr_t address) const {
    return address >= code_begin_ && address < code_end_;
}

bool Image::matches(const offsets::Function& function) const {
    const std::uintptr_t address = resolve(function.rva);
    if (function.rva == 0 || !contains_code(address)) {
        return false;
    }
    const auto* code = reinterpret_cast<const unsigned char*>(address);
    std::string_view rest = function.fingerprint;
    std::size_t index = 0;
    while (!rest.empty()) {
        const std::size_t space = rest.find(' ');
        const std::string_view token = rest.substr(0, space);
        rest = space == std::string_view::npos ? std::string_view() : rest.substr(space + 1);
        if (token != "??") {
            unsigned int expected = 0;
            std::from_chars(token.data(), token.data() + token.size(), expected, 16);
            if (address + index >= code_end_ || code[index] != expected) {
                return false;
            }
        }
        ++index;
    }
    return true;
}

}
