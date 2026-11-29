#pragma once

#include <optional>

// the game's video options: brightness and field of view, read and written where the game keeps them
namespace mammoth::game::options {

// the brightness getter is hooked: the game asks it every frame, which also hands over the options object
void install();
void uninstall();

// what the game gets instead of its own brightness, 1 being its brightest; nullopt gives its own back
void set_gamma(std::optional<float> gamma);
[[nodiscard]] std::optional<float> gamma();

// degrees, as the video settings show it; nullopt before the game asked for its brightness once
[[nodiscard]] std::optional<float> field_of_view();
bool set_field_of_view(float degrees);

}
