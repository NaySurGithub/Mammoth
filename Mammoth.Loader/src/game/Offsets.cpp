#include "game/Offsets.hpp"

#include <iterator>

namespace mammoth::offsets {
namespace {

const Table* active = &kTables[std::size(kTables) - 1];

}

const Table& select(std::string_view build) {
    for (const Table& table : kTables) {
        if (table.build == build) {
            active = &table;
            return *active;
        }
    }
    active = &kTables[std::size(kTables) - 1];
    return *active;
}

const Table& get() {
    return *active;
}

}
