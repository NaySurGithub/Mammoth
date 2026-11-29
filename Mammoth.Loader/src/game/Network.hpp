#pragma once

#include <array>
#include <optional>
#include <string>
#include <string_view>

// packets between the client and the server, as bytes: header varint first, then the body
namespace mammoth::game::network {

struct Packet {
    int id;
    std::string_view buffer;
};

// true drops the packet; a replacement goes out instead of the original bytes
using SendListener = bool (*)(const Packet& packet, std::optional<std::string>& replacement);
// true drops the packet before the game handles it
using ReceiveListener = bool (*)(const Packet& packet);

// both run on the thread the game sends or handles the packet on; packets sent on the client thread give send()
// its route to the server
// each hook goes in only if its code matches this build
void install(SendListener on_send, ReceiveListener on_receive, bool (*is_client_thread)());

// client thread; false until the client sent a packet of its own, so outside a world or server
bool send(std::string_view buffer);

// client thread: a LevelEventPacket handed to the client's own handler, as if the server sent it; false until the
// client handled a packet from its server
bool deliver_level_event(int event, const std::array<float, 3>& position);

// switches the hooks off; their trampolines are only freed with the module
void uninstall();

}
