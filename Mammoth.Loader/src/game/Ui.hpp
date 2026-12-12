#pragma once

#include <cstdint>
#include <string_view>

// the game's own screens: the buttons a resource pack adds to them, and the forms servers show, opened by plugins
namespace mammoth::game::ui {

// first of the form ids Mammoth owns; forms a server opens use small ids
inline constexpr std::uint32_t kFirstFormId = 0x4D4D0000;

struct Listeners {
    // a button of the game's json ui was pressed, by the FNV-1a 32 hash of its $pressed_button_name
    void (*button)(std::uint32_t hash);
    // a Mammoth form was answered: the response as json, or the reason it closed when json is empty
    void (*form)(std::uint32_t id, std::string_view json, int cancel_reason);
};

// game thread; each hook goes in only if its code matches this build
void install(const Listeners& listeners);

void uninstall();

// a form that couldn't be opened answers with this reason
inline constexpr int kNotShown = 255;

// game thread: queues a server form screen with the json of a ModalFormRequestPacket, opened on the next flush, out
// of the screen input a button's handler runs in. False until the client is known: a world joined, or a button of a
// menu pressed
bool show_form(std::uint32_t id, std::string_view json, bool in_world, std::uintptr_t world_client);

// the ClientInstance the last pressed button of a menu belongs to, 0 before one was pressed
std::uintptr_t last_menu_client();

// game thread, between two frames' input: opens the queued forms over the world while in one, over the menus otherwise
void flush(bool in_world, std::uintptr_t world_client);

}
