#pragma once

#include <optional>

// how far the player hits entities: the game loads 3 blocks in survival and 7 in creative from two constants, both
// loads are pointed at a value of ours instead
namespace mammoth::game::reach {

// nullopt puts the game's own back; false when the code doesn't match this build
bool set(std::optional<float> blocks);

[[nodiscard]] std::optional<float> get();

// window thread, on uninject
void uninstall();

}
