#include "php/Runtime.hpp"

#include "Log.hpp"
#include "php/Sapi.h"

#include <format>
#include <string_view>
#include <utility>

namespace mammoth::php {
namespace {

std::string ini;
std::string pending;
std::vector<std::string> lines;

void write(const char* text, std::size_t length) {
    pending.append(text, length);
    std::size_t end = pending.find('\n');
    while (end != std::string::npos) {
        std::string line = pending.substr(0, end);
        if (!line.empty() && line.back() == '\r') {
            line.pop_back();
        }
        lines.push_back(std::move(line));
        pending.erase(0, end + 1);
        end = pending.find('\n');
    }
}

void log_message(const char* message) {
    log::warning(std::format("php: {}", message));
}

std::string make_ini(const std::filesystem::path& extension_dir) {
    // errors are printed for the plugin author in game, and logged
    return std::format("display_errors=1\n"
                       "display_startup_errors=1\n"
                       "html_errors=0\n"
                       "log_errors=1\n"
                       "error_reporting=E_ALL\n"
                       "output_buffering=0\n"
                       "implicit_flush=1\n"
                       "max_execution_time=0\n"
                       "memory_limit=256M\n"
                       "register_argc_argv=0\n"
                       "extension_dir=\"{}\"\n",
                       extension_dir.string());
}

}

bool start(const std::filesystem::path& extension_dir) {
    ini = make_ini(extension_dir);
    const MammothPhpHost host{
        .write = &write,
        .log = &log_message,
        .ini = ini.c_str(),
    };
    return mammoth_php_start(&host);
}

bool execute(const std::filesystem::path& script) {
    const std::u8string path = script.u8string();
    const bool completed = mammoth_php_execute(reinterpret_cast<const char*>(path.c_str()));
    // a last line without a newline still shows
    if (!pending.empty()) {
        write("\n", 1);
    }
    return completed;
}

void stop() {
    mammoth_php_stop();
}

std::vector<std::string> take_lines() {
    return std::exchange(lines, {});
}

}
