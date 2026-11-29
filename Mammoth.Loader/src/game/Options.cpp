#include "game/Options.hpp"

#include "game/Hook.hpp"
#include "game/Image.hpp"
#include "game/Memory.hpp"
#include "game/Offsets.hpp"

#include <safetyhook.hpp>

#include <atomic>
#include <cmath>
#include <cstdint>

namespace mammoth::game::options {
namespace {

// an option can be overridden, by a world's settings for one: the live one is at the end of the chain
constexpr int kMaxOverrides = 8;

safetyhook::InlineHook gamma_hook;
std::atomic<std::uintptr_t> options{0};
std::atomic<bool> overriding{false};
std::atomic<float> wanted{1.0F};

float on_gamma(std::uintptr_t self) {
    options.store(self, std::memory_order_relaxed);
    const float own = gamma_hook.call<float>(self);
    return overriding.load(std::memory_order_relaxed) ? wanted.load(std::memory_order_relaxed) : own;
}

// the option object holding the live value: the lookup is the options' second virtual, (options, Option** out, id)
std::uintptr_t option(int id) {
    const auto& layout = offsets::get().Options;
    const std::uintptr_t self = options.load(std::memory_order_relaxed);
    const auto vtable = self != 0 ? memory::read<std::uintptr_t>(self) : std::nullopt;
    const auto lookup = vtable ? memory::read<std::uintptr_t>(*vtable + layout.LookupSlot) : std::nullopt;
    if (!lookup || !Image::current().contains_code(*lookup) || id == 0) {
        return 0;
    }
    std::uintptr_t found = 0;
    reinterpret_cast<std::uintptr_t* (*)(std::uintptr_t, std::uintptr_t*, int)>(*lookup)(self, &found, id);
    for (int depth = 0; depth < kMaxOverrides && found != 0; ++depth) {
        const auto owner = memory::read<std::uintptr_t>(found + layout.OverrideOwner);
        const auto next = owner && *owner != 0 ? memory::read<std::uintptr_t>(*owner + layout.OverrideNext) : std::nullopt;
        if (!next || *next == 0) {
            break;
        }
        found = *next;
    }
    return found;
}

}

void install() {
    hook::inline_at(gamma_hook, offsets::get().Options.GetGamma, reinterpret_cast<void*>(&on_gamma));
}

void uninstall() {
    overriding = false;
    (void)gamma_hook.disable();
}

void set_gamma(std::optional<float> value) {
    if (value) {
        wanted = *value;
    }
    overriding = value.has_value();
}

std::optional<float> gamma() {
    return overriding ? std::optional<float>(wanted.load()) : std::nullopt;
}

std::optional<float> field_of_view() {
    const std::uintptr_t found = option(offsets::get().Options.FieldOfView);
    const auto value = found != 0 ? memory::read<float>(found + offsets::get().Options.FloatValue) : std::nullopt;
    return value && std::isfinite(*value) && *value > 1.0F && *value < 179.0F ? value : std::nullopt;
}

bool set_field_of_view(float degrees) {
    const std::uintptr_t found = option(offsets::get().Options.FieldOfView);
    return found != 0 && std::isfinite(degrees) && memory::write(found + offsets::get().Options.FloatValue, degrees);
}

}
