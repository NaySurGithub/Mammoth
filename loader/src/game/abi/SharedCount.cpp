#include "game/abi/SharedCount.hpp"

#include <windows.h>

namespace mammoth::game::abi {

void SharedCount::release() {
    // slot 0 destroys the object, slot 1 the control block: msvc's _Decref and _Decwref
    using Release = void (*)(SharedCount*);
    if (InterlockedDecrement(&uses_) == 0) {
        reinterpret_cast<Release>(vtable_[0])(this);
        if (InterlockedDecrement(&weaks_) == 0) {
            reinterpret_cast<Release>(vtable_[1])(this);
        }
    }
}

}
