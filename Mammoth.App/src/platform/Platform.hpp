#pragma once

#include <chrono>
#include <cstdint>
#include <filesystem>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

// what differs between macOS and Windows; each has its file in macos/ or windows/
namespace mammoth::app::platform {

// where Mammoth keeps its runtime, plugins, configs and logs for this user
std::filesystem::path data_directory();

// the runtime shipped inside the app, copied into the data directory; empty for a build without one
std::filesystem::path bundled_runtime();

bool game_running();

// the system appearance, for the theme that follows it
bool system_dark();

struct Outcome {
    bool ok = false;
    std::string output;
};

// runs MammothLauncher.exe from home; on macOS through the wine the game runs in, so the game must be running
Outcome run_launcher(const std::filesystem::path& home, const std::vector<std::string>& arguments);

// a folder or file in Finder or the Explorer, a link in the browser
void open_path(const std::filesystem::path& path);
void open_url(const std::string& url);

// a line based tcp client on 127.0.0.1
class Socket {
public:
    Socket();
    ~Socket();
    Socket(const Socket&) = delete;
    Socket& operator=(const Socket&) = delete;

    bool connect(std::uint16_t port, std::chrono::milliseconds timeout);
    void close();
    [[nodiscard]] bool connected() const;
    bool send_line(std::string_view line);
    std::optional<std::string> receive_line(std::chrono::milliseconds timeout);

private:
    std::intptr_t handle_;
    std::string buffer_;
};

}
