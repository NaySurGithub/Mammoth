#include "core/Plugins.hpp"

#include "core/Home.hpp"

#include <algorithm>
#include <cstdint>
#include <cstring>
#include <fstream>
#include <iterator>
#include <map>
#include <sstream>

namespace mammoth::app::plugins {
namespace {

std::string trim(std::string_view text) {
    const auto start = text.find_first_not_of(" \t\r");
    if (start == std::string_view::npos) {
        return {};
    }
    return std::string(text.substr(start, text.find_last_not_of(" \t\r") - start + 1));
}

// the top level scalars of plugin.yml, which is all the app shows
std::map<std::string, std::string> top_level(const std::string& yaml) {
    std::map<std::string, std::string> values;
    std::istringstream lines(yaml);
    for (std::string line; std::getline(lines, line);) {
        if (line.empty() || line[0] == ' ' || line[0] == '\t' || line[0] == '#' || line[0] == '-') {
            continue;
        }
        const auto colon = line.find(':');
        if (colon == std::string::npos) {
            continue;
        }
        std::string value = trim(std::string_view(line).substr(colon + 1));
        if (value.size() >= 2 && (value.front() == '"' || value.front() == '\'') && value.back() == value.front()) {
            value = value.substr(1, value.size() - 2);
        } else if (const auto comment = value.find(" #"); comment != std::string::npos) {
            value = trim(value.substr(0, comment));
        }
        values[trim(std::string_view(line).substr(0, colon))] = value;
    }
    return values;
}

std::string read_file(const std::filesystem::path& path) {
    std::ifstream input(path, std::ios::binary);
    return {std::istreambuf_iterator<char>(input), std::istreambuf_iterator<char>()};
}

template <typename T>
bool take(std::string_view& data, T& value) {
    if (data.size() < sizeof(T)) {
        return false;
    }
    std::memcpy(&value, data.data(), sizeof(T));
    data.remove_prefix(sizeof(T));
    return true;
}

// plugin.yml from a phar: stub, then the manifest of little endian lengths, then each file's bytes in order
std::optional<std::string> phar_plugin_yml(const std::filesystem::path& path) {
    const std::string file = read_file(path);
    constexpr std::string_view halt = "__HALT_COMPILER();";
    std::size_t at = file.find(halt);
    if (at == std::string::npos) {
        return std::nullopt;
    }
    at += halt.size();
    while (at < file.size() && file[at] == ' ') {
        ++at;
    }
    if (file.compare(at, 2, "?>") == 0) {
        at += 2;
    }
    if (file.compare(at, 2, "\r\n") == 0) {
        at += 2;
    } else if (file.compare(at, 1, "\n") == 0) {
        at += 1;
    }
    std::string_view data(file);
    data.remove_prefix(std::min(at, file.size()));
    std::uint32_t length = 0;
    std::uint32_t count = 0;
    std::uint16_t api = 0;
    std::uint32_t flags = 0;
    std::uint32_t alias = 0;
    std::uint32_t metadata = 0;
    if (!take(data, length) || length > data.size()) {
        return std::nullopt;
    }
    std::string_view contents = data.substr(length);
    data = data.substr(0, length);
    if (!take(data, count) || !take(data, api) || !take(data, flags) || !take(data, alias) || alias > data.size()) {
        return std::nullopt;
    }
    data.remove_prefix(alias);
    if (!take(data, metadata) || metadata > data.size()) {
        return std::nullopt;
    }
    data.remove_prefix(metadata);
    for (std::uint32_t index = 0; index < count; ++index) {
        std::uint32_t name_length = 0;
        if (!take(data, name_length) || name_length > data.size()) {
            return std::nullopt;
        }
        const std::string_view name = data.substr(0, name_length);
        data.remove_prefix(name_length);
        std::uint32_t size = 0;
        std::uint32_t time = 0;
        std::uint32_t compressed = 0;
        std::uint32_t crc = 0;
        std::uint32_t entry_flags = 0;
        std::uint32_t entry_metadata = 0;
        if (!take(data, size) || !take(data, time) || !take(data, compressed) || !take(data, crc) ||
            !take(data, entry_flags) || !take(data, entry_metadata) || entry_metadata > data.size() ||
            compressed > contents.size()) {
            return std::nullopt;
        }
        data.remove_prefix(entry_metadata);
        // a compressed plugin.yml (zlib or bzip2) is left unread
        if ((name == "plugin.yml" || name == "/plugin.yml") && (entry_flags & 0x3000) == 0) {
            return std::string(contents.substr(0, compressed));
        }
        contents.remove_prefix(compressed);
    }
    return std::nullopt;
}

std::optional<Plugin> read_plugin(const std::filesystem::path& path) {
    Plugin plugin;
    plugin.path = path;
    plugin.phar = path.extension() == ".phar";
    std::optional<std::string> yaml;
    if (plugin.phar) {
        yaml = phar_plugin_yml(path);
    } else if (std::filesystem::is_regular_file(path / "plugin.yml")) {
        yaml = read_file(path / "plugin.yml");
    } else {
        return std::nullopt;
    }
    const auto values = yaml ? top_level(*yaml) : std::map<std::string, std::string>();
    const auto value = [&values](const char* key) {
        const auto found = values.find(key);
        return found != values.end() ? found->second : std::string();
    };
    plugin.name = value("name");
    if (plugin.name.empty()) {
        plugin.name = path.stem().string();
    }
    plugin.version = value("version");
    plugin.author = value("author");
    plugin.description = value("description");
    return plugin;
}

}

std::vector<Plugin> scan() {
    std::vector<Plugin> found;
    std::error_code error;
    for (const auto& entry : std::filesystem::directory_iterator(home::plugins(), error)) {
        if (auto plugin = read_plugin(entry.path())) {
            found.push_back(std::move(*plugin));
        }
    }
    std::ranges::sort(found, [](const Plugin& left, const Plugin& right) {
        return std::ranges::lexicographical_compare(left.name, right.name, [](char a, char b) {
            return std::tolower(static_cast<unsigned char>(a)) < std::tolower(static_cast<unsigned char>(b));
        });
    });
    return found;
}

std::optional<std::string> install(const std::filesystem::path& source) {
    const auto plugin = read_plugin(source);
    if (!plugin) {
        return source.filename().string() + " isn't a plugin: it needs a plugin.yml.";
    }
    for (const Plugin& installed : scan()) {
        if (installed.name == plugin->name) {
            return plugin->name + " is already installed.";
        }
    }
    const auto target = home::plugins() / source.filename();
    std::error_code error;
    if (std::filesystem::exists(target, error)) {
        return source.filename().string() + " is already in the plugins folder.";
    }
    std::filesystem::create_directories(home::plugins(), error);
    std::filesystem::copy(source, target, std::filesystem::copy_options::recursive, error);
    if (error) {
        return "Couldn't copy " + plugin->name + ": " + error.message();
    }
    return std::nullopt;
}

std::optional<std::string> remove(const Plugin& plugin) {
    std::error_code error;
    std::filesystem::remove_all(plugin.path, error);
    if (error) {
        return "Couldn't remove " + plugin.name + ": " + error.message();
    }
    return std::nullopt;
}

}
