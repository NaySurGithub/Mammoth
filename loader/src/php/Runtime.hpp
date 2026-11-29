#pragma once

#include <filesystem>
#include <string>
#include <vector>

// game thread only: php's state is a plain global, see Compat.h
namespace mammoth::php {

bool start(const std::filesystem::path& extension_dir);
bool execute(const std::filesystem::path& script);
void stop();

// complete lines printed since the last call
std::vector<std::string> take_lines();

}
