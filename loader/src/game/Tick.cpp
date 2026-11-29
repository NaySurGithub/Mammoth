#include "game/Tick.hpp"

#include "game/Image.hpp"
#include "game/Offsets.hpp"

#include <safetyhook.hpp>

#include <atomic>
#include <chrono>
#include <vector>

namespace mammoth::game::tick {
namespace {

using Clock = std::chrono::steady_clock;

constexpr auto kWorldTimeout = std::chrono::seconds(1);

std::vector<Listener> listeners;
safetyhook::MidHook hook;
std::atomic<Clock::rep> last_update{0};

// mid hook at the entry: rcx is the local player, rdx its turn, and the rest of the signature never matters
void on_update(safetyhook::Context& context) {
    last_update.store(Clock::now().time_since_epoch().count(), std::memory_order_relaxed);
    auto* turn = reinterpret_cast<float*>(context.rdx);
    for (const Listener listener : listeners) {
        listener(context.rcx, turn);
    }
}

}

void listen(Listener listener) {
    listeners.push_back(listener);
}

bool install() {
    const auto site = Image::current().resolve(offsets::LocalPlayer::ApplyTurnDelta.rva);
    auto created = safetyhook::MidHook::create(reinterpret_cast<void*>(site), &on_update);
    if (!created) {
        return false;
    }
    hook = std::move(*created);
    return true;
}

void uninstall() {
    (void)hook.disable();
}

bool in_world() {
    const Clock::time_point updated{Clock::duration(last_update.load(std::memory_order_relaxed))};
    return updated.time_since_epoch().count() != 0 && Clock::now() - updated < kWorldTimeout;
}

}
