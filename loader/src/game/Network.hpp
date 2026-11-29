#pragma once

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

// both run on the thread the game sends or handles the packet on
bool install(SendListener on_send, ReceiveListener on_receive);

// switches the hooks off; their trampolines are only freed with the module
void uninstall();

}
