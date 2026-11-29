#pragma once

#include <windows.h>

#include <cstdint>
#include <optional>
#include <string>
#include <string_view>

namespace mammoth::launcher {

class Process {
public:
    static std::optional<Process> find(std::wstring_view executable);

    Process(const Process&) = delete;
    Process& operator=(const Process&) = delete;
    Process(Process&& other) noexcept;
    Process& operator=(Process&& other) noexcept;
    ~Process();

    [[nodiscard]] DWORD id() const;
    [[nodiscard]] bool has_module(std::wstring_view name) const;

    // returns the remote thread's exit code
    // kernel32 sits at the same address in every process of a session: our pointer is valid there
    std::optional<DWORD> call(LPTHREAD_START_ROUTINE function, const std::wstring* argument);

private:
    Process(DWORD id, HANDLE handle);

    DWORD id_ = 0;
    HANDLE handle_ = nullptr;
};

}
