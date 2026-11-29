#include "Log.hpp"

#include <windows.h>

#include <format>
#include <fstream>
#include <mutex>

namespace mammoth::log {
namespace {

std::mutex mutex;
std::ofstream output;

void write(std::string_view level, std::string_view message) {
    SYSTEMTIME time{};
    GetLocalTime(&time);
    const std::string line = std::format("{:04}-{:02}-{:02} {:02}:{:02}:{:02} [{}] {}\n", time.wYear, time.wMonth,
                                         time.wDay, time.wHour, time.wMinute, time.wSecond, level, message);
    std::lock_guard lock(mutex);
    if (output.is_open()) {
        output << line;
        output.flush();
    }
    OutputDebugStringA(line.c_str());
}

}

void open(const std::filesystem::path& file) {
    std::error_code error;
    std::filesystem::create_directories(file.parent_path(), error);
    std::lock_guard lock(mutex);
    output.open(file, std::ios::out | std::ios::trunc);
}

void info(std::string_view message) {
    write("info", message);
}

void warning(std::string_view message) {
    write("warning", message);
}

void error(std::string_view message) {
    write("error", message);
}

}
