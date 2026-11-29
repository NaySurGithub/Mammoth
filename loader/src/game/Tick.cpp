#include "game/Tick.hpp"

#include "game/Image.hpp"
#include "game/Offsets.hpp"

#include <safetyhook.hpp>

#include <vector>

namespace mammoth::game::tick {
namespace {

std::vector<Listener> listeners;
safetyhook::MidHook hook;

// mid hook at the entry: rcx is the local player and the signature never matters
void on_update(safetyhook::Context& context) {
    for (const Listener listener : listeners) {
        listener(context.rcx);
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

}
