#include "platform/Platform.hpp"

#include <CoreFoundation/CoreFoundation.h>
#include <arpa/inet.h>
#include <fcntl.h>
#include <libproc.h>
#include <mach-o/dyld.h>
#include <netinet/in.h>
#include <poll.h>
#include <spawn.h>
#include <sys/socket.h>
#include <sys/sysctl.h>
#include <sys/wait.h>
#include <unistd.h>

#include <array>
#include <cstdlib>
#include <cstring>

extern char** environ;

namespace mammoth::app::platform {
namespace {

std::vector<pid_t> processes() {
    const int bytes = proc_listpids(PROC_ALL_PIDS, 0, nullptr, 0);
    std::vector<pid_t> pids(static_cast<std::size_t>(bytes > 0 ? bytes : 0) / sizeof(pid_t) + 16);
    const int filled = proc_listpids(PROC_ALL_PIDS, 0, pids.data(), static_cast<int>(pids.size() * sizeof(pid_t)));
    pids.resize(static_cast<std::size_t>(filled > 0 ? filled : 0) / sizeof(pid_t));
    return pids;
}

std::string path_of(pid_t pid) {
    std::array<char, PROC_PIDPATHINFO_MAXSIZE> path{};
    return proc_pidpath(pid, path.data(), path.size()) > 0 ? std::string(path.data()) : std::string();
}

std::optional<pid_t> find_process(std::string_view suffix) {
    for (const pid_t pid : processes()) {
        if (pid > 0 && path_of(pid).ends_with(suffix)) {
            return pid;
        }
    }
    return std::nullopt;
}

// KERN_PROCARGS2: argc, the executable, padding, argv, then envp, each null terminated
std::vector<std::string> process_strings(pid_t pid) {
    int mib[3] = {CTL_KERN, KERN_PROCARGS2, pid};
    std::size_t size = 0;
    if (sysctl(mib, 3, nullptr, &size, nullptr, 0) != 0 || size <= sizeof(int)) {
        return {};
    }
    std::vector<char> arguments(size);
    if (sysctl(mib, 3, arguments.data(), &size, nullptr, 0) != 0) {
        return {};
    }
    std::vector<std::string> strings;
    for (std::size_t at = sizeof(int); at < size;) {
        const std::size_t length = strnlen(arguments.data() + at, size - at);
        if (length > 0) {
            strings.emplace_back(arguments.data() + at, length);
        }
        at += length + 1;
    }
    return strings;
}

std::optional<std::string> environment_value(pid_t pid, std::string_view key) {
    const std::string prefix = std::string(key) + "=";
    for (const std::string& entry : process_strings(pid)) {
        if (entry.starts_with(prefix)) {
            return entry.substr(prefix.size());
        }
    }
    return std::nullopt;
}

}

std::filesystem::path data_directory() {
    const char* home = std::getenv("HOME");
    return std::filesystem::path(home != nullptr ? home : "/tmp") / "Library/Application Support/Mammoth";
}

std::filesystem::path bundled_runtime() {
    std::array<char, 4096> path{};
    auto size = static_cast<std::uint32_t>(path.size());
    if (_NSGetExecutablePath(path.data(), &size) != 0) {
        return {};
    }
    // Mammoth.app/Contents/MacOS/Mammoth -> Mammoth.app/Contents/Resources/runtime
    const auto runtime = std::filesystem::path(path.data()).parent_path().parent_path() / "Resources/runtime";
    return std::filesystem::exists(runtime / "Mammoth.dll") ? runtime : std::filesystem::path();
}

bool game_running() {
    // under wine the process is a host binary, Blockintosh's or wine's: the game's path is its first argument
    for (const pid_t pid : processes()) {
        if (pid <= 0) {
            continue;
        }
        if (path_of(pid).ends_with("/Minecraft.Windows.exe")) {
            return true;
        }
        const auto strings = process_strings(pid);
        if (strings.size() > 1 && (strings[1].ends_with("/Minecraft.Windows.exe") ||
                                   strings[1].ends_with("\\Minecraft.Windows.exe"))) {
            return true;
        }
    }
    return false;
}

bool system_dark() {
    const CFStringRef key = CFSTR("AppleInterfaceStyle");
    const auto style = static_cast<CFStringRef>(CFPreferencesCopyAppValue(key, kCFPreferencesAnyApplication));
    if (style == nullptr) {
        return false;
    }
    const bool dark = CFStringCompare(style, CFSTR("Dark"), kCFCompareCaseInsensitive) == kCFCompareEqualTo;
    CFRelease(style);
    return dark;
}

Outcome run_launcher(const std::filesystem::path& home, const std::vector<std::string>& arguments) {
    // the wine and the prefix of the wineserver the game runs under, Blockintosh's or any other
    const auto server = find_process("/wineserver");
    if (!server) {
        return {false, "The game isn't running."};
    }
    const std::filesystem::path wine = std::filesystem::path(path_of(*server)).parent_path() / "wine";
    const auto prefix = environment_value(*server, "WINEPREFIX");
    if (!std::filesystem::exists(wine) || !prefix) {
        return {false, "Couldn't find the game's Wine."};
    }

    std::vector<std::string> owned{wine.string(), (home / "MammothLauncher.exe").string()};
    owned.insert(owned.end(), arguments.begin(), arguments.end());
    std::vector<char*> argv;
    for (std::string& argument : owned) {
        argv.push_back(argument.data());
    }
    argv.push_back(nullptr);

    std::vector<std::string> variables{"WINEPREFIX=" + *prefix, "WINEDEBUG=-all"};
    for (char** variable = environ; *variable != nullptr; ++variable) {
        const std::string_view entry(*variable);
        if (!entry.starts_with("WINEPREFIX=") && !entry.starts_with("WINEDEBUG=")) {
            variables.emplace_back(entry);
        }
    }
    std::vector<char*> envp;
    for (std::string& variable : variables) {
        envp.push_back(variable.data());
    }
    envp.push_back(nullptr);

    int output[2] = {-1, -1};
    if (pipe(output) != 0) {
        return {false, "Couldn't start the launcher."};
    }
    posix_spawn_file_actions_t actions;
    posix_spawn_file_actions_init(&actions);
    posix_spawn_file_actions_adddup2(&actions, output[1], STDOUT_FILENO);
    posix_spawn_file_actions_adddup2(&actions, output[1], STDERR_FILENO);
    posix_spawn_file_actions_addclose(&actions, output[0]);
    pid_t child = 0;
    const int spawned = posix_spawn(&child, argv[0], &actions, nullptr, argv.data(), envp.data());
    posix_spawn_file_actions_destroy(&actions);
    ::close(output[1]);
    if (spawned != 0) {
        ::close(output[0]);
        return {false, "Couldn't start the launcher."};
    }
    Outcome outcome;
    std::array<char, 1024> chunk{};
    for (ssize_t read = 0; (read = ::read(output[0], chunk.data(), chunk.size())) > 0;) {
        outcome.output.append(chunk.data(), static_cast<std::size_t>(read));
    }
    ::close(output[0]);
    int status = 0;
    waitpid(child, &status, 0);
    outcome.ok = WIFEXITED(status) && WEXITSTATUS(status) == 0;
    while (!outcome.output.empty() && (outcome.output.back() == '\n' || outcome.output.back() == '\r')) {
        outcome.output.pop_back();
    }
    return outcome;
}

void open_url(const std::string& url) {
    std::string open = "/usr/bin/open";
    std::string target = url;
    char* argv[] = {open.data(), target.data(), nullptr};
    pid_t child = 0;
    if (posix_spawn(&child, argv[0], nullptr, nullptr, argv, environ) == 0) {
        waitpid(child, nullptr, 0);
    }
}

void open_path(const std::filesystem::path& path) {
    open_url(path.string());
}

Socket::Socket() : handle_(-1) {
}

Socket::~Socket() {
    close();
}

bool Socket::connect(std::uint16_t port, std::chrono::milliseconds timeout) {
    close();
    const int fd = socket(AF_INET, SOCK_STREAM, 0);
    if (fd < 0) {
        return false;
    }
    fcntl(fd, F_SETFL, fcntl(fd, F_GETFL, 0) | O_NONBLOCK);
    sockaddr_in address{};
    address.sin_family = AF_INET;
    address.sin_port = htons(port);
    address.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
    if (::connect(fd, reinterpret_cast<sockaddr*>(&address), sizeof(address)) != 0 && errno != EINPROGRESS) {
        ::close(fd);
        return false;
    }
    pollfd waiting{fd, POLLOUT, 0};
    int error = 0;
    socklen_t length = sizeof(error);
    if (poll(&waiting, 1, static_cast<int>(timeout.count())) != 1 ||
        getsockopt(fd, SOL_SOCKET, SO_ERROR, &error, &length) != 0 || error != 0) {
        ::close(fd);
        return false;
    }
    handle_ = fd;
    buffer_.clear();
    return true;
}

void Socket::close() {
    if (handle_ >= 0) {
        ::close(static_cast<int>(handle_));
        handle_ = -1;
    }
}

bool Socket::connected() const {
    return handle_ >= 0;
}

bool Socket::send_line(std::string_view line) {
    std::string data(line);
    data.push_back('\n');
    for (std::size_t sent = 0; sent < data.size();) {
        pollfd waiting{static_cast<int>(handle_), POLLOUT, 0};
        if (poll(&waiting, 1, 1000) != 1) {
            close();
            return false;
        }
        const ssize_t written = ::send(static_cast<int>(handle_), data.data() + sent, data.size() - sent, 0);
        if (written <= 0) {
            close();
            return false;
        }
        sent += static_cast<std::size_t>(written);
    }
    return true;
}

std::optional<std::string> Socket::receive_line(std::chrono::milliseconds timeout) {
    const auto deadline = std::chrono::steady_clock::now() + timeout;
    while (connected()) {
        if (const std::size_t end = buffer_.find('\n'); end != std::string::npos) {
            std::string line = buffer_.substr(0, end);
            buffer_.erase(0, end + 1);
            return line;
        }
        const auto left = std::chrono::duration_cast<std::chrono::milliseconds>(deadline - std::chrono::steady_clock::now());
        pollfd waiting{static_cast<int>(handle_), POLLIN, 0};
        if (left.count() <= 0 || poll(&waiting, 1, static_cast<int>(left.count())) != 1) {
            return std::nullopt;
        }
        std::array<char, 4096> chunk{};
        const ssize_t read = ::recv(static_cast<int>(handle_), chunk.data(), chunk.size(), 0);
        if (read <= 0) {
            close();
            return std::nullopt;
        }
        buffer_.append(chunk.data(), static_cast<std::size_t>(read));
    }
    return std::nullopt;
}

}
