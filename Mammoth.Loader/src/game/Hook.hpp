#pragma once

#include "game/Offsets.hpp"

#include <safetyhook.hpp>

// hooks on the game's own code: only code that still starts with its fingerprinted bytes gets patched, so a game
// update or another mod's patch turns one hook off instead of crashing the game
namespace mammoth::game::hook {

bool inline_at(safetyhook::InlineHook& hook, const offsets::Function& site, void* replacement);

bool mid_at(safetyhook::MidHook& hook, const offsets::Function& site, safetyhook::MidHookFn callback);

}
