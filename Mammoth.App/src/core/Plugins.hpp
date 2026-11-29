#pragma once

#include <filesystem>
#include <optional>
#include <string>
#include <vector>

namespace mammoth::app::plugins {

struct Plugin {
    std::string name;
    std::string version;
    std::string author;
    std::string description;
    std::filesystem::path path;
    bool phar = false;
};

// every plugin folder and .phar in the plugins directory, by name
std::vector<Plugin> scan();

// copies a plugin folder or .phar in; the error when it isn't one or one with its name is there
std::optional<std::string> install(const std::filesystem::path& source);

std::optional<std::string> remove(const Plugin& plugin);

}
