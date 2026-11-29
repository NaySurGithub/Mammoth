#pragma once

#include <cstdint>
#include <filesystem>
#include <initializer_list>
#include <optional>
#include <string>
#include <string_view>

// window thread only: php's state is a plain global, see Compat.h
namespace mammoth::php {

// same ids as framework/src/mammoth/native/NativeEvent.php
enum class Event : int {
    KeyPress = 0,
    KeyHeld = 1,
    KeyRelease = 2,
    PlayerTurn = 3,
    DataPacketReceive = 4,
    DataPacketSend = 5,
    MouseButton = 6,
    MouseScroll = 7,
    ChatSend = 8,
    ChatReceive = 9,
    PlayerInteract = 10,
    BlockBreak = 11,
    PlayerAttack = 12,
    Count,
};

// what the framework's native functions do in the game
struct Bindings {
    void (*send_message)(std::string_view text);
    bool (*in_world)();
    bool (*grab_cursor)();
    bool (*release_cursor)();
    // only asks: php can't be stopped from inside a php call
    void (*uninject)();
    bool (*send_packet)(std::string_view buffer);
};

class Argument {
public:
    Argument(std::int64_t integer);
    Argument(double number);
    // the bytes must outlive the dispatch
    Argument(std::string_view text);

private:
    friend bool dispatch(Event event, std::initializer_list<Argument> arguments);

    enum class Type {
        Integer,
        Float,
        String,
    };

    Type type_;
    std::int64_t integer_ = 0;
    double number_ = 0.0;
    std::string_view text_;
};

bool start(const std::filesystem::path& extension_dir, const Bindings& bindings);
bool execute(const std::filesystem::path& script);
// runs the framework's shutdown functions, so plugins are disabled first
void stop();

// any thread; false while no plugin handles the event, so it is never built
bool listening(Event event);

// the thread php started on, the only one dispatch may run on
bool on_php_thread();

// true when a plugin cancelled the event
bool dispatch(Event event, std::initializer_list<Argument> arguments);

// the packet bytes or chat text a plugin set during the last dispatch, if any
std::optional<std::string> take_replacement();

}
