#include "game/Commands.hpp"

#include "game/Image.hpp"
#include "game/Memory.hpp"
#include "game/Offsets.hpp"
#include "game/abi/String.hpp"

namespace mammoth::game::commands {
namespace {

// NonOwnerPointer<IClientInstance>: its control block, whose first byte says the client is alive, the owner, the client
struct ClientPointer {
    std::uintptr_t control = 0;
    std::uintptr_t owner = 0;
    std::uintptr_t client = 0;
};

}

bool run(std::uintptr_t local_player, std::string_view line) {
    const offsets::Function& execute = offsets::get().Commands.Execute;
    const auto client = memory::read<std::uintptr_t>(local_player + offsets::get().LocalPlayer.Client);
    if (!line.starts_with('/') || execute.rva == 0 || !Image::current().matches(execute) || !client || *client == 0) {
        return false;
    }
    // the client is its own IClientInstance and keeps the pointer's control block and owner in itself
    const std::uintptr_t control_field = *client + offsets::get().ClientInstance.Control;
    ClientPointer pointer{memory::read<std::uintptr_t>(control_field).value_or(0),
                          memory::read<std::uintptr_t>(control_field + sizeof(std::uintptr_t)).value_or(0), *client};
    if (pointer.control == 0 || (memory::read<std::uint8_t>(pointer.control).value_or(0) & 1) == 0) {
        return false;
    }
    const abi::String text(line);
    using Execute = std::uint8_t (*)(const abi::String* line, ClientPointer* client);
    reinterpret_cast<Execute>(Image::current().resolve(execute.rva))(&text, &pointer);
    return true;
}

}
