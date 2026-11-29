#include "game/Timer.hpp"

#include "Log.hpp"
#include "game/Network.hpp"
#include "game/Offsets.hpp"

#include <chrono>
#include <utility>

namespace mammoth::game::timer {
namespace {

using Clock = std::chrono::steady_clock;

constexpr auto kResend = std::chrono::milliseconds(500);

float wanted = 1.0F;
float applied = 1.0F;
Clock::time_point sent_at{};

bool send(float scale) {
    return network::deliver_level_event(offsets::get().LevelEventPacket.SimTimeScale, {scale, 0.0F, 0.0F});
}

}

void set(float scale) {
    wanted = scale > 0.0F ? scale : 1.0F;
}

float get() {
    return wanted;
}

void update() {
    const auto now = Clock::now();
    if (wanted == 1.0F && applied == 1.0F) {
        return;
    }
    if (wanted == applied && now - sent_at < kResend) {
        return;
    }
    if (send(wanted)) {
        applied = wanted;
        sent_at = now;
        return;
    }
    // until the client handled a packet from its server, there is no handler to hand the time scale to
    static bool warned = false;
    if (!std::exchange(warned, true)) {
        log::warning("the timer waits for the client to receive a packet from its server");
    }
}

void uninstall() {
    if (applied != 1.0F && send(1.0F)) {
        applied = 1.0F;
    }
}

}
