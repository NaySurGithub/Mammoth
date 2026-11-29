#pragma once

namespace mammoth::game::abi {

// msvc std::_Ref_count_base: vtable, uses, weaks
class SharedCount {
public:
    SharedCount() = delete;

    // gives back a count the game took for us
    void release();

private:
    void** vtable_;
    long uses_;
    long weaks_;
};

}
