#include "game/abi/String.hpp"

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

String::~String() {
    if (capacity_ > kSmallCapacity) {
        delete[] storage_.large;
    }
}

}
