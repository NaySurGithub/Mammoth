#pragma once

#include "game/abi/SharedCount.hpp"

namespace mammoth::game::abi {

// shared_ptr to the owner's control block (first byte: still alive), then the object
template <typename T>
class NonOwnerPointer {
public:
    NonOwnerPointer() = default;

    ~NonOwnerPointer() {
        if (count_ != nullptr) {
            count_->release();
        }
    }

    NonOwnerPointer(const NonOwnerPointer&) = delete;
    NonOwnerPointer& operator=(const NonOwnerPointer&) = delete;

    [[nodiscard]] T* get() const {
        if (control_ == nullptr || !*control_) {
            return nullptr;
        }
        return object_;
    }

private:
    const bool* control_ = nullptr;
    SharedCount* count_ = nullptr;
    T* object_ = nullptr;
};

static_assert(sizeof(NonOwnerPointer<void>) == 24);

}
