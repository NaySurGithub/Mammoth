#pragma once

#include <filesystem>

// everything sits beside Mammoth.dll
namespace mammoth::paths {

void init(void* module);

const std::filesystem::path& home();

std::filesystem::path framework();
std::filesystem::path logs();
std::filesystem::path php();
std::filesystem::path plugins();

}
