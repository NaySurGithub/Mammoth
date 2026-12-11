#include "game/abi/String.hpp"

#include "game/Memory.hpp"

#include <cstring>

namespace mammoth::game::abi {

String::String(std::string_view text) : size_(text.size()) {
    if (text.size() <= kSmallCapacity) {
        std::memcpy(storage_.small, text.data(), text.size());
        storage_.small[text.size()] = '\0';
        return;
    }
    storage_.large = new char[text.size() + 1];
    std::memcpy(storage_.large, text.data(), text.size());
    storage_.large[text.size()] = '\0';
    capacity_ = text.size();
}

std::string_view String::view() const {
    if (capacity_ > kSmallCapacity) {
        return {storage_.large, size_};
    }
    return {storage_.small, size_};
}

std::string read_string(std::uintptr_t address, std::size_t max) {
    struct Raw {
        char small[16];
        std::size_t size;
        std::size_t capacity;
    };
    const auto raw = game::memory::read<Raw>(address);
    if (!raw || raw->size > max || raw->capacity < raw->size) {
        return {};
    }
    if (raw->capacity < sizeof(raw->small)) {
        return std::string(raw->small, raw->size);
    }
    std::uintptr_t data = 0;
    std::memcpy(&data, raw->small, sizeof(data));
    std::string text(raw->size, '\0');
    if (!game::memory::read(data, text.data(), text.size())) {
        return {};
    }
    return text;
}

std::string read_hashed_string(std::uintptr_t address, std::uintptr_t index_offset, std::size_t max) {
    if (index_offset == 0) {
        return read_string(address, max);
    }
    const auto index = game::memory::read<std::uint8_t>(address + index_offset);
    if (!index) {
        return {};
    }
    if (*index == 0) {
        return read_string(address, max);
    }
    if (*index != 1) {
        return {};
    }
    struct View {
        std::uintptr_t data;
        std::size_t size;
    };
    const auto view = game::memory::read<View>(address);
    if (!view || view->size > max) {
        return {};
    }
    std::string text(view->size, '\0');
    if (!game::memory::read(view->data, text.data(), text.size())) {
        return {};
    }
    return text;
}

String::~String() {
    if (capacity_ > kSmallCapacity) {
        delete[] storage_.large;
    }
}

}
