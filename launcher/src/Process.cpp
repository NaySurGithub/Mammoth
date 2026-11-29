#include "Process.hpp"

#include <tlhelp32.h>

#include <cwctype>
#include <utility>

namespace mammoth::launcher {
namespace {

constexpr DWORD kCallTimeout = 30'000;

bool same_name(std::wstring_view left, std::wstring_view right) {
    if (left.size() != right.size()) {
        return false;
    }
    for (std::size_t index = 0; index < left.size(); ++index) {
        if (std::towlower(left[index]) != std::towlower(right[index])) {
            return false;
        }
    }
    return true;
}

}

std::optional<Process> Process::find(std::wstring_view executable) {
    HANDLE snapshot = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
    if (snapshot == INVALID_HANDLE_VALUE) {
        return std::nullopt;
    }
    PROCESSENTRY32W entry{};
    entry.dwSize = sizeof(entry);
    DWORD found = 0;
    for (BOOL more = Process32FirstW(snapshot, &entry); more; more = Process32NextW(snapshot, &entry)) {
        if (same_name(entry.szExeFile, executable)) {
            found = entry.th32ProcessID;
            break;
        }
    }
    CloseHandle(snapshot);
    if (found == 0) {
        return std::nullopt;
    }
    constexpr DWORD access =
        PROCESS_CREATE_THREAD | PROCESS_QUERY_INFORMATION | PROCESS_VM_OPERATION | PROCESS_VM_READ | PROCESS_VM_WRITE;
    HANDLE handle = OpenProcess(access, FALSE, found);
    if (handle == nullptr) {
        return std::nullopt;
    }
    return Process(found, handle);
}

Process::Process(DWORD id, HANDLE handle) : id_(id), handle_(handle) {
}

Process::Process(Process&& other) noexcept
    : id_(std::exchange(other.id_, 0)), handle_(std::exchange(other.handle_, nullptr)) {
}

Process& Process::operator=(Process&& other) noexcept {
    if (this != &other) {
        if (handle_ != nullptr) {
            CloseHandle(handle_);
        }
        id_ = std::exchange(other.id_, 0);
        handle_ = std::exchange(other.handle_, nullptr);
    }
    return *this;
}

Process::~Process() {
    if (handle_ != nullptr) {
        CloseHandle(handle_);
    }
}

DWORD Process::id() const {
    return id_;
}

bool Process::has_module(std::wstring_view name) const {
    HANDLE snapshot = CreateToolhelp32Snapshot(TH32CS_SNAPMODULE | TH32CS_SNAPMODULE32, id_);
    if (snapshot == INVALID_HANDLE_VALUE) {
        return false;
    }
    MODULEENTRY32W entry{};
    entry.dwSize = sizeof(entry);
    bool found = false;
    for (BOOL more = Module32FirstW(snapshot, &entry); more; more = Module32NextW(snapshot, &entry)) {
        if (same_name(entry.szModule, name)) {
            found = true;
            break;
        }
    }
    CloseHandle(snapshot);
    return found;
}

std::optional<DWORD> Process::call(LPTHREAD_START_ROUTINE function, const std::wstring* argument) {
    void* remote = nullptr;
    if (argument != nullptr) {
        const SIZE_T size = (argument->size() + 1) * sizeof(wchar_t);
        remote = VirtualAllocEx(handle_, nullptr, size, MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE);
        if (remote == nullptr || !WriteProcessMemory(handle_, remote, argument->c_str(), size, nullptr)) {
            if (remote != nullptr) {
                VirtualFreeEx(handle_, remote, 0, MEM_RELEASE);
            }
            return std::nullopt;
        }
    }

    std::optional<DWORD> result;
    HANDLE thread = CreateRemoteThread(handle_, nullptr, 0, function, remote, 0, nullptr);
    if (thread != nullptr) {
        DWORD code = 0;
        if (WaitForSingleObject(thread, kCallTimeout) == WAIT_OBJECT_0 && GetExitCodeThread(thread, &code)) {
            result = code;
        }
        CloseHandle(thread);
    }
    if (remote != nullptr) {
        VirtualFreeEx(handle_, remote, 0, MEM_RELEASE);
    }
    return result;
}

}
