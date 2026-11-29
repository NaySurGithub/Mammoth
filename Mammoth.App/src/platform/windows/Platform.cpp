#include "platform/Platform.hpp"

#include <winsock2.h>
#include <ws2tcpip.h>
#include <windows.h>
#include <shellapi.h>
#include <tlhelp32.h>

#include <array>
#include <cstdlib>

namespace mammoth::app::platform {
namespace {

std::filesystem::path own_directory() {
    std::wstring file(MAX_PATH, L'\0');
    const DWORD length = GetModuleFileNameW(nullptr, file.data(), static_cast<DWORD>(file.size()));
    file.resize(length);
    return std::filesystem::path(file).parent_path();
}

std::wstring widen(std::string_view text) {
    const int length = MultiByteToWideChar(CP_UTF8, 0, text.data(), static_cast<int>(text.size()), nullptr, 0);
    std::wstring wide(static_cast<std::size_t>(length), L'\0');
    MultiByteToWideChar(CP_UTF8, 0, text.data(), static_cast<int>(text.size()), wide.data(), length);
    return wide;
}

struct WinsockStarter {
    WinsockStarter() {
        WSADATA data{};
        WSAStartup(MAKEWORD(2, 2), &data);
    }
};

const WinsockStarter winsock;

}

std::filesystem::path data_directory() {
    const wchar_t* local = _wgetenv(L"LOCALAPPDATA");
    return std::filesystem::path(local != nullptr ? local : L".") / "Mammoth";
}

std::filesystem::path bundled_runtime() {
    // the app ships next to Mammoth.dll in the dist folder
    const auto runtime = own_directory();
    return std::filesystem::exists(runtime / "Mammoth.dll") ? runtime : std::filesystem::path();
}

bool game_running() {
    HANDLE snapshot = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
    if (snapshot == INVALID_HANDLE_VALUE) {
        return false;
    }
    PROCESSENTRY32W entry{};
    entry.dwSize = sizeof(entry);
    bool found = false;
    for (BOOL more = Process32FirstW(snapshot, &entry); more && !found; more = Process32NextW(snapshot, &entry)) {
        found = _wcsicmp(entry.szExeFile, L"Minecraft.Windows.exe") == 0;
    }
    CloseHandle(snapshot);
    return found;
}

bool system_dark() {
    DWORD light = 1;
    DWORD size = sizeof(light);
    RegGetValueW(HKEY_CURRENT_USER, L"Software\\Microsoft\\Windows\\CurrentVersion\\Themes\\Personalize",
                 L"AppsUseLightTheme", RRF_RT_REG_DWORD, nullptr, &light, &size);
    return light == 0;
}

Outcome run_launcher(const std::filesystem::path& home, const std::vector<std::string>& arguments) {
    std::wstring command = L"\"" + (home / "MammothLauncher.exe").wstring() + L"\"";
    for (const std::string& argument : arguments) {
        command += L" " + widen(argument);
    }
    SECURITY_ATTRIBUTES inherit{sizeof(SECURITY_ATTRIBUTES), nullptr, TRUE};
    HANDLE read = nullptr;
    HANDLE write = nullptr;
    if (!CreatePipe(&read, &write, &inherit, 0)) {
        return {false, "Couldn't start the launcher."};
    }
    SetHandleInformation(read, HANDLE_FLAG_INHERIT, 0);
    STARTUPINFOW startup{};
    startup.cb = sizeof(startup);
    startup.dwFlags = STARTF_USESTDHANDLES;
    startup.hStdOutput = write;
    startup.hStdError = write;
    PROCESS_INFORMATION process{};
    const BOOL started = CreateProcessW(nullptr, command.data(), nullptr, nullptr, TRUE, CREATE_NO_WINDOW, nullptr,
                                        home.wstring().c_str(), &startup, &process);
    CloseHandle(write);
    if (!started) {
        CloseHandle(read);
        return {false, "Couldn't start the launcher."};
    }
    Outcome outcome;
    std::array<char, 1024> chunk{};
    DWORD length = 0;
    while (ReadFile(read, chunk.data(), static_cast<DWORD>(chunk.size()), &length, nullptr) && length > 0) {
        outcome.output.append(chunk.data(), length);
    }
    CloseHandle(read);
    WaitForSingleObject(process.hProcess, INFINITE);
    DWORD code = 1;
    GetExitCodeProcess(process.hProcess, &code);
    CloseHandle(process.hProcess);
    CloseHandle(process.hThread);
    outcome.ok = code == 0;
    while (!outcome.output.empty() && (outcome.output.back() == '\n' || outcome.output.back() == '\r')) {
        outcome.output.pop_back();
    }
    return outcome;
}

void open_path(const std::filesystem::path& path) {
    ShellExecuteW(nullptr, L"open", path.wstring().c_str(), nullptr, nullptr, SW_SHOWNORMAL);
}

void open_url(const std::string& url) {
    ShellExecuteW(nullptr, L"open", widen(url).c_str(), nullptr, nullptr, SW_SHOWNORMAL);
}

Socket::Socket() : handle_(static_cast<std::intptr_t>(INVALID_SOCKET)) {
}

Socket::~Socket() {
    close();
}

bool Socket::connect(std::uint16_t port, std::chrono::milliseconds timeout) {
    close();
    SOCKET fd = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
    if (fd == INVALID_SOCKET) {
        return false;
    }
    u_long nonblocking = 1;
    ioctlsocket(fd, FIONBIO, &nonblocking);
    sockaddr_in address{};
    address.sin_family = AF_INET;
    address.sin_port = htons(port);
    address.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
    ::connect(fd, reinterpret_cast<sockaddr*>(&address), sizeof(address));
    WSAPOLLFD waiting{fd, POLLOUT, 0};
    int error = 0;
    int length = sizeof(error);
    if (WSAPoll(&waiting, 1, static_cast<int>(timeout.count())) != 1 ||
        getsockopt(fd, SOL_SOCKET, SO_ERROR, reinterpret_cast<char*>(&error), &length) != 0 || error != 0) {
        closesocket(fd);
        return false;
    }
    handle_ = static_cast<std::intptr_t>(fd);
    buffer_.clear();
    return true;
}

void Socket::close() {
    if (connected()) {
        closesocket(static_cast<SOCKET>(handle_));
        handle_ = static_cast<std::intptr_t>(INVALID_SOCKET);
    }
}

bool Socket::connected() const {
    return handle_ != static_cast<std::intptr_t>(INVALID_SOCKET);
}

bool Socket::send_line(std::string_view line) {
    std::string data(line);
    data.push_back('\n');
    for (std::size_t sent = 0; sent < data.size();) {
        WSAPOLLFD waiting{static_cast<SOCKET>(handle_), POLLOUT, 0};
        if (WSAPoll(&waiting, 1, 1000) != 1) {
            close();
            return false;
        }
        const int written =
            ::send(static_cast<SOCKET>(handle_), data.data() + sent, static_cast<int>(data.size() - sent), 0);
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
        WSAPOLLFD waiting{static_cast<SOCKET>(handle_), POLLRDNORM, 0};
        if (left.count() <= 0 || WSAPoll(&waiting, 1, static_cast<int>(left.count())) != 1) {
            return std::nullopt;
        }
        std::array<char, 4096> chunk{};
        const int read = ::recv(static_cast<SOCKET>(handle_), chunk.data(), static_cast<int>(chunk.size()), 0);
        if (read <= 0) {
            close();
            return std::nullopt;
        }
        buffer_.append(chunk.data(), static_cast<std::size_t>(read));
    }
    return std::nullopt;
}

}
