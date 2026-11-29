#pragma once

#include <cstdint>
#include <optional>
#include <string>
#include <string_view>

namespace mammoth::game::chat {

// true drops the line; a replacement is used instead of the original text
using Listener = bool (*)(std::string_view text, std::optional<std::string>& replacement);

// on_receive: a line about to show in the chat; on_send: a line the chat box is about to send
// each hook goes in only if its code matches this build
void install(Listener on_receive, Listener on_send);

// switches the hooks off; their trampolines are only freed with the module
void uninstall();

// any thread; local only, the server never sees these lines, and they skip on_receive
void queue(std::string_view text);

// game thread, while in a world; lines stay queued until the hud is up
void flush(std::uintptr_t local_player);

}
