#include "Paths.hpp"

#include <windows.h>

#include <string>

namespace mammoth::paths {
namespace {

std::filesystem::path root;

}

void init(void* module) {
    std::wstring file(MAX_PATH, L'\0');
    DWORD length = GetModuleFileNameW(static_cast<HMODULE>(module), file.data(), static_cast<DWORD>(file.size()));
    while (length == file.size()) {
        file.resize(file.size() * 2);
        length = GetModuleFileNameW(static_cast<HMODULE>(module), file.data(), static_cast<DWORD>(file.size()));
    }
    file.resize(length);
    root = std::filesystem::path(file).parent_path();
}

const std::filesystem::path& home() {
    return root;
}

std::filesystem::path framework() {
    return root / "framework";
}

std::filesystem::path logs() {
    return root / "logs";
}

std::filesystem::path php() {
    return root / "php";
}

std::filesystem::path plugins() {
    return root / "plugins";
}

}
