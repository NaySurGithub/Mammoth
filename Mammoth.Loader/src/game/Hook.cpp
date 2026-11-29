#include "game/Hook.hpp"

#include "game/Image.hpp"
#include "Log.hpp"

#include <format>

namespace mammoth::game::hook {

bool inline_at(safetyhook::InlineHook& hook, const offsets::Function& site, void* replacement) {
    const Image& image = Image::current();
    if (!image.matches(site)) {
        return false;
    }
    auto created = safetyhook::InlineHook::create(reinterpret_cast<void*>(image.resolve(site.rva)), replacement);
    if (!created) {
        log::warning(std::format("{} couldn't be hooked", site.name));
        return false;
    }
    hook = std::move(*created);
    return true;
}

bool mid_at(safetyhook::MidHook& hook, const offsets::Function& site, safetyhook::MidHookFn callback) {
    const Image& image = Image::current();
    if (!image.matches(site)) {
        return false;
    }
    auto created = safetyhook::MidHook::create(reinterpret_cast<void*>(image.resolve(site.rva)), callback);
    if (!created) {
        log::warning(std::format("{} couldn't be hooked", site.name));
        return false;
    }
    hook = std::move(*created);
    return true;
}

}
