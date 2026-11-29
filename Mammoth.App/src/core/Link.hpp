#pragma once

#include <nlohmann/json.hpp>

#include <atomic>
#include <condition_variable>
#include <cstdint>
#include <deque>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

namespace mammoth::app {

struct LoadedPlugin {
    std::string name;
    std::string version;
    bool enabled = false;
};

struct GameState {
    bool running = false;
    // Mammoth is in the game and answers on its port
    bool connected = false;
    std::string version;
    // menu, singleplayer, realm or server
    std::string session;
    // in a world, paused or behind a screen too
    bool in_world = false;
    // in a world with nothing open over it
    bool playing = false;
    std::vector<LoadedPlugin> plugins;
    // what the self check found wrong on this game build
    std::vector<std::string> problems;
};

struct Notice {
    bool ok = true;
    std::string text;
};

// the game as the app sees it: a worker watches the process and talks to the loader, the ui only reads copies
class Link {
public:
    static constexpr std::uint16_t kPort = 47200;

    Link();
    ~Link();
    Link(const Link&) = delete;
    Link& operator=(const Link&) = delete;

    [[nodiscard]] GameState state() const;
    [[nodiscard]] bool busy() const;

    void inject();
    void uninject();
    // a fresh Mammoth, every plugin loaded again from its files
    void reload();
    void set_enabled(const std::string& plugin, bool enabled);

    // what happened since the last call, for the toasts
    std::vector<Notice> take_notices();

private:
    void run();
    void notify(bool ok, std::string text);

    mutable std::mutex mutex_;
    std::condition_variable wake_;
    GameState state_;
    std::deque<nlohmann::json> requests_;
    std::vector<Notice> notices_;
    std::atomic<bool> busy_ = false;
    std::atomic<bool> stopping_ = false;
    std::thread launcher_;
    std::thread worker_;
};

}
