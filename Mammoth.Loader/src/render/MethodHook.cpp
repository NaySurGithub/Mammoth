#include "render/MethodHook.hpp"

#include <windows.h>

#include <utility>

// D3DMetal's vtables can be writable while wine reports them as free memory, so the slot is swapped with one atomic
// instruction, and a fault on a read-only table is contained to that instruction
extern "C" void* mammoth_exchange_slot(void** slot, void* replacement, void* expected);
extern "C" char mammoth_exchange_slot_end;

asm(R"(
    .text
    .globl mammoth_exchange_slot
mammoth_exchange_slot:
    mov %r8, %rax
    lock cmpxchg %rdx, (%rcx)
    ret
    .globl mammoth_exchange_slot_end
mammoth_exchange_slot_end:
    nop
)");

namespace mammoth::render {
namespace {

LONG CALLBACK on_fault(EXCEPTION_POINTERS* info) {
    const auto start = reinterpret_cast<DWORD64>(&mammoth_exchange_slot);
    const auto end = reinterpret_cast<DWORD64>(&mammoth_exchange_slot_end);
    CONTEXT* context = info->ContextRecord;
    if (info->ExceptionRecord->ExceptionCode != EXCEPTION_ACCESS_VIOLATION || context->Rip < start ||
        context->Rip >= end) {
        return EXCEPTION_CONTINUE_SEARCH;
    }
    // return 0 to the caller, as if the slot held something else
    context->Rax = 0;
    context->Rip = *reinterpret_cast<DWORD64*>(context->Rsp);
    context->Rsp += sizeof(DWORD64);
    return EXCEPTION_CONTINUE_EXECUTION;
}

struct FaultGuard {
    PVOID handler = AddVectoredExceptionHandler(1, &on_fault);

    ~FaultGuard() {
        if (handler != nullptr) {
            RemoveVectoredExceptionHandler(handler);
        }
    }
};

const FaultGuard guard;

bool under_wine() {
    return GetProcAddress(GetModuleHandleW(L"ntdll.dll"), "wine_get_version") != nullptr;
}

}

MethodHook::~MethodHook() {
    reset();
}

bool MethodHook::attach(void* object, std::size_t index, void* replacement) {
    if (installed_) {
        return true;
    }
    if (object == nullptr || replacement == nullptr) {
        return false;
    }
    void** slot = *static_cast<void***>(object) + index;
    void* target = *slot;
    MEMORY_BASIC_INFORMATION memory{};
    if (VirtualQuery(target, &memory, sizeof(memory)) == 0) {
        return false;
    }
    if (memory.State == MEM_COMMIT) {
        auto hook = safetyhook::InlineHook::create(target, replacement);
        if (!hook) {
            return false;
        }
        inline_hook_ = std::move(*hook);
        installed_ = true;
        return true;
    }
    if (memory.State != MEM_FREE || guard.handler == nullptr || !under_wine()) {
        return false;
    }
    slot_ = slot;
    slot_original_.store(target, std::memory_order_release);
    replacement_ = replacement;
    installed_ = mammoth_exchange_slot(slot, replacement, target) == target;
    return installed_;
}

void MethodHook::reset() {
    if (!installed_) {
        return;
    }
    if (slot_ != nullptr) {
        if (mammoth_exchange_slot(slot_, slot_original_.load(std::memory_order_acquire), replacement_) !=
            replacement_) {
            return;
        }
    } else if (!inline_hook_.disable()) {
        return;
    }
    installed_ = false;
}

MethodHook::operator bool() const {
    return installed_;
}

}
