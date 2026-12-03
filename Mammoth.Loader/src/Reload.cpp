#include "Reload.hpp"

namespace mammoth::reload {
namespace {

enum class State {
    Idle,
    Requested,
    Reloading
};
State state = State::Idle;

}

bool request() {
    if (state == State::Reloading) {
        return false;
    }
    state = State::Requested;
    return true;
}

bool begin() {
    if (state != State::Requested) {
        return false;
    }
    state = State::Reloading;
    return true;
}

void complete() {
    state = State::Idle;
}

}
