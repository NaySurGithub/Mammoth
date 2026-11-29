#include "unsafe/Hooks.hpp"

#include <safetyhook.hpp>

#include <cstring>
#include <utility>

namespace mammoth::unsafe::hooks {
namespace {

// a mid hook's callback gets no user data, so each slot has its own function
constexpr std::size_t kSlots = 64;

std::array<safetyhook::MidHook, kSlots> slots;
Listener listening = nullptr;

// the members one by one: walking them as an array from xmm0 isn't defined c++
template <typename Context>
auto xmm_of(Context& context) {
    return std::array{&context.xmm0,  &context.xmm1,  &context.xmm2,  &context.xmm3, &context.xmm4,  &context.xmm5,
                      &context.xmm6,  &context.xmm7,  &context.xmm8,  &context.xmm9, &context.xmm10, &context.xmm11,
                      &context.xmm12, &context.xmm13, &context.xmm14, &context.xmm15};
}

Registers capture(const safetyhook::Context& context) {
    Registers registers{};
    const std::uintptr_t general[] = {context.rax, context.rbx, context.rcx, context.rdx, context.rsi, context.rdi,
                                      context.rbp, context.rsp, context.r8,  context.r9,  context.r10, context.r11,
                                      context.r12, context.r13, context.r14, context.r15, context.rip, context.rflags};
    std::size_t index = 0;
    for (const std::uintptr_t value : general) {
        registers[index++] = static_cast<std::int64_t>(value);
    }
    // the low 64 bits of each xmm register: a double, or a float in the low half
    for (const safetyhook::Xmm* xmm : xmm_of(context)) {
        std::memcpy(&registers[index++], xmm, sizeof(std::int64_t));
    }
    return registers;
}

void apply(const Registers& registers, safetyhook::Context& context) {
    std::uintptr_t* general[] = {&context.rax, &context.rbx, &context.rcx, &context.rdx, &context.rsi, &context.rdi,
                                 &context.rbp, nullptr,      &context.r8,  &context.r9,  &context.r10, &context.r11,
                                 &context.r12, &context.r13, &context.r14, &context.r15, &context.rip, &context.rflags};
    std::size_t index = 0;
    for (std::uintptr_t* target : general) {
        if (target != nullptr) {
            *target = static_cast<std::uintptr_t>(registers[index]);
        }
        ++index;
    }
    for (safetyhook::Xmm* xmm : xmm_of(context)) {
        std::memcpy(xmm, &registers[index++], sizeof(std::int64_t));
    }
}

template <std::size_t Slot>
void on_hit(safetyhook::Context& context) {
    Registers registers = capture(context);
    listening(static_cast<int>(Slot), registers);
    apply(registers, context);
}

template <std::size_t... Slots>
constexpr auto make_callbacks(std::index_sequence<Slots...>) {
    return std::array<safetyhook::MidHookFn, sizeof...(Slots)>{&on_hit<Slots>...};
}

constexpr auto callbacks = make_callbacks(std::make_index_sequence<kSlots>());

}

void listen(Listener listener) {
    listening = listener;
}

int add(std::uintptr_t address) {
    for (std::size_t slot = 0; slot < kSlots; ++slot) {
        if (slots[slot]) {
            continue;
        }
        auto created = safetyhook::MidHook::create(reinterpret_cast<void*>(address), callbacks[slot]);
        if (!created) {
            return -1;
        }
        slots[slot] = std::move(*created);
        return static_cast<int>(slot);
    }
    return -1;
}

void remove(int id) {
    if (id >= 0 && static_cast<std::size_t>(id) < kSlots) {
        // the game may run inside it on another thread, so it's switched off but its memory stays
        (void)slots[static_cast<std::size_t>(id)].disable();
    }
}

void remove_all() {
    for (safetyhook::MidHook& hook : slots) {
        if (hook) {
            (void)hook.disable();
        }
    }
}

}
