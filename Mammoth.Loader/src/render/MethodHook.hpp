#pragma once

#include <safetyhook.hpp>

#include <atomic>
#include <cstddef>

namespace mammoth::render {

// a COM method hooked for every object of its class: inline when the code is ours to patch, by swapping the vtable
// slot when it isn't, which is the case for wine's D3DMetal (native macOS code wine reports as free memory)
class MethodHook {
public:
    MethodHook() = default;
    ~MethodHook();
    MethodHook(const MethodHook&) = delete;
    MethodHook& operator=(const MethodHook&) = delete;

    bool attach(void* object, std::size_t index, void* replacement);
    void reset();
    [[nodiscard]] explicit operator bool() const;

    template <typename Result, typename... Arguments>
    Result call(Arguments... arguments) {
        if (void* original = slot_original_.load(std::memory_order_acquire)) {
            return reinterpret_cast<Result (*)(Arguments...)>(original)(arguments...);
        }
        return inline_hook_.call<Result>(arguments...);
    }

private:
    safetyhook::InlineHook inline_hook_;
    void** slot_ = nullptr;
    std::atomic<void*> slot_original_ = nullptr;
    void* replacement_ = nullptr;
    bool installed_ = false;
};

}
