#include "php/Runtime.hpp"

#include "Log.hpp"
#include "php/Sapi.h"

#include <windows.h>

#include <array>
#include <atomic>
#include <format>
#include <string>
#include <thread>
#include <utility>

namespace mammoth::php {
namespace {

constexpr std::size_t kEventCount = static_cast<std::size_t>(Event::Count);
// dispatch runs every frame for some events: arguments stay on the stack
constexpr std::size_t kMaxArguments = 12;

std::string ini;
std::string ini_path;
std::string pending;
Bindings bound{};
std::array<std::atomic<bool>, kEventCount> listened{};
std::atomic<std::thread::id> php_thread{};
std::array<bool, kEventCount> available = [] {
    std::array<bool, kEventCount> all{};
    all.fill(true);
    return all;
}();
std::optional<std::string> replacement;

// echo and php's displayed errors end up here
void write(const char* text, std::size_t length) {
    pending.append(text, length);
    std::size_t end = pending.find('\n');
    while (end != std::string::npos) {
        std::string_view line(pending.data(), end);
        if (!line.empty() && line.back() == '\r') {
            line.remove_suffix(1);
        }
        if (!line.empty()) {
            log::info(std::format("php: {}", line));
        }
        pending.erase(0, end + 1);
        end = pending.find('\n');
    }
}

void log_message(const char* message) {
    log::warning(std::format("php: {}", message));
}

// levels match Mammoth.API/src/mammoth/log/Logger.php
void plugin_log(int level, const char* text, std::size_t length) {
    const std::string_view message(text, length);
    if (level >= 2) {
        log::error(message);
    } else if (level == 1) {
        log::warning(message);
    } else {
        log::info(message);
    }
}

void listen(int event, bool listening) {
    if (event >= 0 && static_cast<std::size_t>(event) < kEventCount) {
        const auto index = static_cast<std::size_t>(event);
        listened[index].store(listening && available[index], std::memory_order_relaxed);
    }
}

bool event_available(int event) {
    return event >= 0 && static_cast<std::size_t>(event) < kEventCount && available[static_cast<std::size_t>(event)];
}

void send_message(const char* text, std::size_t length) {
    bound.send_message(std::string_view(text, length));
}

bool in_world() {
    return bound.in_world();
}

bool grab_cursor() {
    return bound.grab_cursor();
}

bool release_cursor() {
    return bound.release_cursor();
}

void uninject() {
    bound.uninject();
}

int session() {
    return bound.session();
}

bool playing() {
    return bound.playing();
}

const char* game_version() {
    return bound.game_version();
}

std::uint64_t game_base() {
    return bound.game_base();
}

bool memory_read(std::uint64_t address, char* out, std::size_t length) {
    return bound.memory_read(address, std::span(reinterpret_cast<std::byte*>(out), length));
}

bool memory_write(std::uint64_t address, const char* bytes, std::size_t length) {
    return bound.memory_write(address, std::span(reinterpret_cast<const std::byte*>(bytes), length));
}

std::uint64_t call(std::uint64_t address, const std::uint64_t* arguments, std::size_t count) {
    return bound.call(address, std::span(arguments, count));
}

int hook_add(std::uint64_t address) {
    return bound.hook_add(address);
}

void hook_remove(int id) {
    bound.hook_remove(id);
}

bool send_packet(const char* buffer, std::size_t length) {
    return bound.send_packet(std::string_view(buffer, length));
}

void replace_buffer(const char* buffer, std::size_t length) {
    replacement.emplace(buffer, length);
}

// every library next to php8ts.dll but icu's, which only intl needs and weighs tens of megabytes
void preload_libraries(const std::filesystem::path& php_dir) {
    std::error_code error;
    for (const auto& entry : std::filesystem::directory_iterator(php_dir, error)) {
        const std::wstring name = entry.path().filename().wstring();
        if (entry.path().extension() != L".dll" || name == L"php8ts.dll" || name.starts_with(L"icu")) {
            continue;
        }
        LoadLibraryExW(entry.path().wstring().c_str(), nullptr, LOAD_WITH_ALTERED_SEARCH_PATH);
    }
}

// what Mammoth relies on, over whatever php.ini says; errors are printed and logged, so they reach the log either way
std::string make_ini(const std::filesystem::path& extension_dir) {
    return std::format("display_errors=1\n"
                       "display_startup_errors=1\n"
                       "html_errors=0\n"
                       "log_errors=1\n"
                       "error_reporting=E_ALL\n"
                       "output_buffering=0\n"
                       "implicit_flush=1\n"
                       "max_execution_time=0\n"
                       "register_argc_argv=0\n"
                       "extension_dir=\"{}\"\n",
                       extension_dir.string());
}

}

bool start(const std::filesystem::path& php_dir, const Bindings& bindings) {
    bound = bindings;
    ini = make_ini(php_dir / "ext");
    ini_path = (php_dir / "php.ini").string();
    const MammothPhpHost host{
        .write = &write,
        .log = &log_message,
        .plugin_log = &plugin_log,
        .listen = &listen,
        .available = &event_available,
        .send_message = &send_message,
        .in_world = &in_world,
        .grab_cursor = &grab_cursor,
        .release_cursor = &release_cursor,
        .uninject = &uninject,
        .replace_buffer = &replace_buffer,
        .send_packet = &send_packet,
        .session = &session,
        .playing = &playing,
        .game_version = &game_version,
        .game_base = &game_base,
        .memory_read = &memory_read,
        .memory_write = &memory_write,
        .call = &call,
        .hook_add = &hook_add,
        .hook_remove = &hook_remove,
        .imgui = bound.imgui,
        .player = bound.player,
        .scene = bound.scene,
        .ini = ini.c_str(),
        .ini_path = ini_path.c_str(),
    };
    php_thread = std::this_thread::get_id();
    // the extensions load now, and the libraries they link against sit in php_dir, not next to the game. wine
    // doesn't always search the dll directory for an extension's imports, so they are loaded from there first:
    // a module already loaded is found by its name
    SetDllDirectoryW(php_dir.wstring().c_str());
    preload_libraries(php_dir);
    const bool started = mammoth_php_start(&host);
    SetDllDirectoryW(nullptr);
    return started;
}

bool execute(const std::filesystem::path& script) {
    const std::u8string path = script.u8string();
    const bool completed = mammoth_php_execute(reinterpret_cast<const char*>(path.c_str()));
    // a last line without a newline still shows
    if (!pending.empty()) {
        write("\n", 1);
    }
    return completed;
}

void stop() {
    mammoth_php_stop();
    for (std::atomic<bool>& event : listened) {
        event.store(false, std::memory_order_relaxed);
    }
}

bool restart_request() {
    const bool ready = mammoth_php_restart_request();
    for (std::atomic<bool>& event : listened) {
        event.store(false, std::memory_order_relaxed);
    }
    replacement.reset();
    if (!pending.empty()) {
        write("\n", 1);
    }
    return ready;
}

void set_available(Event event, bool is_available) {
    available[static_cast<std::size_t>(event)] = is_available;
}

bool listening(Event event) {
    return listened[static_cast<std::size_t>(event)].load(std::memory_order_relaxed);
}

Argument::Argument(std::int64_t integer) : type_(Type::Integer), integer_(integer) {
}

Argument::Argument(double number) : type_(Type::Float), number_(number) {
}

Argument::Argument(std::string_view text) : type_(Type::String), text_(text) {
}

bool on_php_thread() {
    return std::this_thread::get_id() == php_thread.load(std::memory_order_relaxed);
}

bool dispatch(Event event, std::initializer_list<Argument> arguments) {
    std::array<MammothPhpArgument, kMaxArguments> converted{};
    std::size_t count = 0;
    for (const Argument& argument : arguments) {
        if (count == kMaxArguments) {
            break;
        }
        converted[count++] = MammothPhpArgument{
            .type = argument.type_ == Argument::Type::String ? MAMMOTH_PHP_STRING
                : argument.type_ == Argument::Type::Float    ? MAMMOTH_PHP_FLOAT
                                                             : MAMMOTH_PHP_INTEGER,
            .integer = argument.integer_,
            .number = argument.number_,
            .text = argument.text_.data(),
            .length = argument.text_.size(),
        };
    }
    replacement.reset();
    return mammoth_php_dispatch(static_cast<int>(event), converted.data(), count);
}

void run_hook(int id, std::span<std::int64_t> registers) {
    mammoth_php_hook(id, registers.data(), registers.size());
}

std::optional<std::string> take_replacement() {
    return std::exchange(replacement, std::nullopt);
}

}
