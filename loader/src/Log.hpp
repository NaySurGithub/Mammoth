#pragma once

#include <filesystem>
#include <string_view>

// logs/mammoth.log, safe from any thread
namespace mammoth::log {

void open(const std::filesystem::path& file);

void info(std::string_view message);
void warning(std::string_view message);
void error(std::string_view message);

}
