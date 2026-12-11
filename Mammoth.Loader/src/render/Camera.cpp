#include "render/Camera.hpp"

#include "game/Client.hpp"
#include "game/Hook.hpp"
#include "game/Memory.hpp"
#include "game/Offsets.hpp"

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cmath>
#include <cstring>
#include <mutex>
#include <numbers>
#include <optional>
#include <ranges>
#include <thread>
#include <utility>

namespace mammoth::render::camera {
namespace {

using Clock = std::chrono::steady_clock;
using namespace std::chrono_literals;

safetyhook::InlineHook frame_hook;
safetyhook::MidHook pose_hook;
std::mutex mutex;
std::atomic_uint frames_in_flight{0};

struct Flight {
    std::uintptr_t player;
    Clock::time_point start;
    std::vector<Shot> shots;
};

std::optional<Flight> flight;
std::atomic_bool playing{false};

constexpr float kRadians = std::numbers::pi_v<float> / 180.0F;
constexpr float kWorldLimit = 30000000.0F;

struct Sample {
    Shot shot;
    float target_fov;
    float fraction;
};

struct alignas(16) FramePose {
    Sample sample;
    // room for the render camera component of every supported build, 0x128 bytes since 26.70
    alignas(16) std::array<std::byte, 0x180> component;
};

thread_local FramePose* frame_pose = nullptr;

bool valid(const Shot& shot) {
    return std::ranges::all_of(shot.eye,
                               [](float coordinate) {
                                   return std::abs(coordinate) <= kWorldLimit;
                               }) &&
        std::abs(shot.pitch) <= 90.0F && std::abs(shot.yaw) <= 360.0F &&
        (shot.fov == 0.0F || (shot.fov >= 1.0F && shot.fov <= 179.0F)) && shot.seconds >= 0.0F &&
        shot.seconds <= 3600.0F && shot.ease >= Ease::Linear && shot.ease <= Ease::Out;
}

float eased(float t, Ease ease) {
    switch (ease) {
    case Ease::Linear:
        return t;
    case Ease::Smooth:
        return (1.0F - std::cos(t * std::numbers::pi_v<float>)) * 0.5F;
    case Ease::In:
        return t * t * t;
    case Ease::Out: {
        const float left = 1.0F - t;
        return 1.0F - left * left * left;
    }
    }
    return t;
}

std::optional<Sample> sample() {
    if (!playing.load(std::memory_order_relaxed)) {
        return std::nullopt;
    }
    const std::lock_guard lock(mutex);
    if (!flight) {
        return std::nullopt;
    }
    if (game::client::local_player() == flight->player && game::client::in_world()) {
        float elapsed = std::chrono::duration<float>(Clock::now() - flight->start).count();
        for (std::size_t index = 1; index < flight->shots.size(); ++index) {
            const Shot& from = flight->shots[index - 1];
            const Shot& to = flight->shots[index];
            if (elapsed < to.seconds) {
                const float t = eased(elapsed / to.seconds, to.ease);
                Shot result = from;
                for (std::size_t axis = 0; axis < result.eye.size(); ++axis) {
                    result.eye[axis] = std::lerp(from.eye[axis], to.eye[axis], t);
                }
                result.pitch = std::lerp(from.pitch, to.pitch, t);
                result.yaw = from.yaw + std::remainder(to.yaw - from.yaw, 360.0F) * t;
                return Sample{result, to.fov, t};
            }
            elapsed -= to.seconds;
        }
    }
    flight.reset();
    playing = false;
    return std::nullopt;
}

std::array<float, 4> rotation(const Shot& shot) {
    // camera local -z is forward, while bedrock yaw zero faces world +z
    const float pitch = -shot.pitch * kRadians * 0.5F;
    const float yaw = (180.0F - shot.yaw) * kRadians * 0.5F;
    const float sp = std::sin(pitch);
    const float cp = std::cos(pitch);
    const float sy = std::sin(yaw);
    const float cy = std::cos(yaw);
    return {cy * sp, sy * cp, -sy * sp, cy * cp};
}

void on_pose(safetyhook::Context& context) {
    FramePose* pose = frame_pose;
    const auto& layout = offsets::get().CameraFlight;
    if (pose == nullptr || !game::memory::read(context.rbx, pose->component.data(), layout.ComponentSize)) {
        return;
    }
    const auto& [shot, target_fov, fraction] = pose->sample;
    const auto quaternion = rotation(shot);
    std::memcpy(pose->component.data() + layout.Rotation, quaternion.data(), sizeof(quaternion));
    std::memcpy(pose->component.data() + layout.Position, shot.eye.data(), sizeof(shot.eye));
    if (shot.fov != 0.0F || target_fov != 0.0F) {
        float native_fov;
        std::memcpy(&native_fov, pose->component.data() + layout.Fov, sizeof(native_fov));
        const float from = shot.fov != 0.0F ? shot.fov * kRadians : native_fov;
        const float to = target_fov != 0.0F ? target_fov * kRadians : native_fov;
        if (std::isfinite(from) && std::isfinite(to)) {
            const float fov = std::lerp(from, to, fraction);
            std::memcpy(pose->component.data() + layout.Fov, &fov, sizeof(fov));
        }
    }
    context.rbx = reinterpret_cast<std::uintptr_t>(pose->component.data());
}

std::uintptr_t on_frame(std::uintptr_t renderer, std::uintptr_t stacks) {
    frames_in_flight.fetch_add(1);
    const auto shot = sample();
    FramePose local{};
    FramePose* previous = frame_pose;
    if (shot) {
        local.sample = *shot;
        frame_pose = &local;
    } else {
        frame_pose = nullptr;
    }
    const auto result = frame_hook.call<std::uintptr_t>(renderer, stacks);
    frame_pose = previous;
    frames_in_flight.fetch_sub(1);
    return result;
}

}

void install() {
    const auto& layout = offsets::get().CameraFlight;
    if (layout.ComponentSize > sizeof(FramePose::component) ||
        !game::hook::mid_at(pose_hook, layout.ReadPose, &on_pose)) {
        return;
    }
    if (!game::hook::inline_at(frame_hook, layout.BuildView, reinterpret_cast<void*>(&on_frame))) {
        (void)pose_hook.disable();
    }
}

bool uninstall() {
    clear();
    const bool frame_disabled = !frame_hook || frame_hook.disable().has_value();
    const bool pose_disabled = !pose_hook || pose_hook.disable().has_value();
    if (!frame_disabled || !pose_disabled) {
        return false;
    }
    const auto deadline = Clock::now() + 200ms;
    while (frames_in_flight.load() != 0 && Clock::now() < deadline) {
        std::this_thread::yield();
    }
    return frames_in_flight.load() == 0;
}

bool play(std::uintptr_t player, std::vector<Shot> shots) {
    if (!frame_hook.enabled() || !pose_hook.enabled() || shots.size() < 2 || shots.size() > kMaxShots ||
        shots.front().seconds != 0.0F || !std::ranges::all_of(shots, valid) ||
        std::ranges::any_of(shots | std::views::drop(1), [](const Shot& shot) {
            return shot.seconds <= 0.0F;
        })) {
        return false;
    }
    const std::lock_guard lock(mutex);
    flight = Flight{player, Clock::now(), std::move(shots)};
    playing = true;
    return true;
}

bool active() {
    return playing.load(std::memory_order_relaxed);
}

void clear() {
    const std::lock_guard lock(mutex);
    flight.reset();
    playing = false;
}

}
