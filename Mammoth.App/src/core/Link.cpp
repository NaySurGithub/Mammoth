#include "core/Link.hpp"

#include "core/Home.hpp"
#include "platform/Platform.hpp"

#include <chrono>

namespace mammoth::app {
namespace {

using namespace std::chrono_literals;

std::optional<nlohmann::json> call(platform::Socket& socket, std::uint64_t id, nlohmann::json request) {
    request["id"] = id;
    if (!socket.send_line(request.dump())) {
        return std::nullopt;
    }
    // the loader answers on its next tick, so a reply takes a few frames
    const auto deadline = std::chrono::steady_clock::now() + 3s;
    while (std::chrono::steady_clock::now() < deadline) {
        const auto line = socket.receive_line(std::chrono::duration_cast<std::chrono::milliseconds>(
            deadline - std::chrono::steady_clock::now()));
        if (!line) {
            break;
        }
        auto reply = nlohmann::json::parse(*line, nullptr, false);
        if (reply.is_object() && reply.value("id", std::uint64_t{0}) == id) {
            return reply;
        }
    }
    socket.close();
    return std::nullopt;
}

}

Link::Link() : worker_(&Link::run, this) {
}

Link::~Link() {
    stopping_ = true;
    wake_.notify_all();
    worker_.join();
    if (launcher_.joinable()) {
        launcher_.join();
    }
}

GameState Link::state() const {
    std::lock_guard lock(mutex_);
    return state_;
}

bool Link::busy() const {
    return busy_;
}

void Link::inject() {
    if (busy_.exchange(true)) {
        return;
    }
    if (launcher_.joinable()) {
        launcher_.join();
    }
    launcher_ = std::thread([this] {
        const platform::Outcome outcome = platform::run_launcher(home::directory(), {});
        notify(outcome.ok, outcome.output.empty() ? (outcome.ok ? "Mammoth is in the game." : "Injection failed.")
                                                  : outcome.output);
        busy_ = false;
        wake_.notify_all();
    });
}

void Link::uninject() {
    std::lock_guard lock(mutex_);
    requests_.push_back({{"command", "uninject"}});
    wake_.notify_all();
}

void Link::reload() {
    std::lock_guard lock(mutex_);
    requests_.push_back({{"command", "reload"}});
    wake_.notify_all();
}

void Link::set_enabled(const std::string& plugin, bool enabled) {
    std::lock_guard lock(mutex_);
    for (LoadedPlugin& loaded : state_.plugins) {
        if (loaded.name == plugin) {
            loaded.enabled = enabled;
        }
    }
    requests_.push_back({{"command", enabled ? "plugin.enable" : "plugin.disable"}, {"name", plugin}});
    wake_.notify_all();
}

std::vector<Notice> Link::take_notices() {
    std::lock_guard lock(mutex_);
    return std::exchange(notices_, {});
}

void Link::notify(bool ok, std::string text) {
    std::lock_guard lock(mutex_);
    notices_.push_back({ok, std::move(text)});
}

void Link::run() {
    platform::Socket socket;
    std::uint64_t id = 0;
    auto next_scan = std::chrono::steady_clock::time_point();
    bool running = false;
    while (!stopping_) {
        const auto now = std::chrono::steady_clock::now();
        if (now >= next_scan) {
            running = platform::game_running();
            next_scan = now + 1500ms;
        }
        if (!running) {
            socket.close();
        } else if (!socket.connected()) {
            socket.connect(kPort, 150ms);
        }

        std::deque<nlohmann::json> requests;
        {
            std::lock_guard lock(mutex_);
            requests.swap(requests_);
        }
        for (nlohmann::json& request : requests) {
            if (!socket.connected()) {
                notify(false, "Mammoth isn't in the game.");
                continue;
            }
            const std::string command = request.value("command", "");
            const auto reply = call(socket, ++id, std::move(request));
            if (!reply) {
                // the loader closes the connection as it leaves
                if (command != "uninject" && command != "reload") {
                    notify(false, "The game didn't answer.");
                }
            } else if (!reply->value("ok", false)) {
                notify(false, reply->value("error", "The game refused."));
            } else if (command == "uninject") {
                notify(true, "Mammoth is leaving the game.");
            } else if (command == "reload") {
                notify(true, "Reloading your plugins.");
            }
        }

        GameState state;
        state.running = running;
        if (socket.connected()) {
            if (const auto status = call(socket, ++id, {{"command", "status"}}); status && status->value("ok", false)) {
                state.connected = true;
                state.version = status->value("version", "");
                state.session = status->value("session", "");
                state.in_world = status->value("inWorld", false);
                state.playing = status->value("playing", false);
                for (const auto& problem : status->value("problems", nlohmann::json::array())) {
                    if (problem.is_string()) {
                        state.problems.push_back(problem.get<std::string>());
                    }
                }
                for (const auto& plugin : status->value("plugins", nlohmann::json::array())) {
                    state.plugins.push_back({
                        .name = plugin.value("name", ""),
                        .version = plugin.value("version", ""),
                        .enabled = plugin.value("enabled", false),
                    });
                }
            }
        }
        {
            std::unique_lock lock(mutex_);
            state_ = std::move(state);
            wake_.wait_for(lock, 1s, [this] {
                return stopping_ || !requests_.empty();
            });
        }
    }
}

}
