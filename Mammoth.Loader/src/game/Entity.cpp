#include "game/Entity.hpp"

#include "game/Memory.hpp"
#include "game/Offsets.hpp"
#include "game/abi/String.hpp"

#include <string_view>

namespace mammoth::game::entity {
namespace {

// entt ids: low 18 bits index, high 14 bits version
constexpr std::uint32_t kEntityMask = 0x3FFFF;
constexpr std::uint32_t kVersionMask = 0xFFFC0000;
constexpr std::uintptr_t kNodeSize = 0x20;
constexpr std::uintptr_t kNodeHash = 0x8;
constexpr std::uintptr_t kNodeStorage = 0x10;
constexpr std::uint32_t kSparsePage = 2048;
constexpr std::uint32_t kPackedPage = 128;
// bucket chains are short, a longer one is a broken registry
constexpr int kMaxChain = 64;
constexpr std::size_t kMaxTypeLength = 160;

constexpr std::uint32_t kRuntimeId = type_hash("RuntimeIDComponent");
// {position xyz, previous position xyz, delta xyz}
constexpr std::uint32_t kStateVector = type_hash("StateVectorComponent");

std::optional<std::uintptr_t> storage_of(std::uintptr_t registry, std::uint32_t hash) {
    const auto& layout = offsets::get().EnttRegistry;
    const auto begin = memory::read<std::uintptr_t>(registry + layout.BucketsBegin);
    const auto end = memory::read<std::uintptr_t>(registry + layout.BucketsEnd);
    const auto nodes = memory::read<std::uintptr_t>(registry + layout.NodesBegin);
    const auto nodes_end = memory::read<std::uintptr_t>(registry + layout.NodesEnd);
    if (!begin || !end || !nodes || !nodes_end || *end <= *begin) {
        return std::nullopt;
    }
    // power of two bucket count
    const std::uint64_t buckets = (*end - *begin) / sizeof(std::uint64_t);
    auto index = memory::read<std::uint64_t>(*begin + (hash & (buckets - 1)) * sizeof(std::uint64_t));
    for (int step = 0; step < kMaxChain && index && *index != ~std::uint64_t{0}; ++step) {
        const std::uintptr_t node = *nodes + *index * kNodeSize;
        if (node >= *nodes_end) {
            return std::nullopt;
        }
        if (memory::read<std::uint32_t>(node + kNodeHash) == hash) {
            return memory::read<std::uintptr_t>(node + kNodeStorage);
        }
        index = memory::read<std::uint64_t>(node);
    }
    return std::nullopt;
}

// the actor's dense index in the storage, once its sparse entry checks out
std::optional<std::uint32_t> dense_index(std::uintptr_t actor, std::uintptr_t storage) {
    const auto id = memory::read<std::uint32_t>(actor + offsets::get().Actor.EntityId);
    const auto sparse = memory::read<std::uintptr_t>(storage + offsets::get().EnttStorage.SparseBegin);
    const auto sparse_end = memory::read<std::uintptr_t>(storage + offsets::get().EnttStorage.SparseEnd);
    if (!id || !sparse || !sparse_end) {
        return std::nullopt;
    }
    const std::uint32_t entity = *id & kEntityMask;
    const std::uintptr_t page_index = entity / kSparsePage;
    if (page_index >= (*sparse_end - *sparse) / sizeof(std::uintptr_t)) {
        return std::nullopt;
    }
    const auto page = memory::read<std::uintptr_t>(*sparse + page_index * sizeof(std::uintptr_t));
    const auto entry = page && *page != 0 ? memory::read<std::uint32_t>(*page + (entity % kSparsePage) * 4) : std::nullopt;
    // a stale entry carries another version
    if (!entry || ((*entry ^ (*id & kVersionMask)) >= kEntityMask)) {
        return std::nullopt;
    }
    return *entry & kEntityMask;
}

std::optional<std::uintptr_t> storage_for(std::uintptr_t actor, std::uint32_t hash) {
    const auto registry = memory::read<std::uintptr_t>(actor + offsets::get().Actor.Registry);
    const auto storage = registry ? storage_of(*registry, hash) : std::nullopt;
    return storage && *storage != 0 ? storage : std::nullopt;
}

}

std::optional<std::uintptr_t> component(std::uintptr_t actor, std::uint32_t hash, std::size_t size) {
    const auto storage = storage_for(actor, hash);
    const auto dense = storage ? dense_index(actor, *storage) : std::nullopt;
    if (!dense) {
        return std::nullopt;
    }
    const auto pages = memory::read<std::uintptr_t>(*storage + offsets::get().EnttStorage.PackedPages);
    const auto packed =
        pages ? memory::read<std::uintptr_t>(*pages + (*dense / kPackedPage) * sizeof(std::uintptr_t)) : std::nullopt;
    if (!packed || *packed == 0) {
        return std::nullopt;
    }
    return *packed + (*dense % kPackedPage) * size;
}

bool has_component(std::uintptr_t actor, std::uint32_t hash) {
    const auto storage = storage_for(actor, hash);
    return storage && dense_index(actor, *storage).has_value();
}

std::string type(std::uintptr_t actor) {
    return abi::read_string(actor + offsets::get().Actor.TypeIdentifier, kMaxTypeLength);
}

std::optional<std::uint64_t> runtime_id(std::uintptr_t actor) {
    const auto found = component(actor, kRuntimeId, sizeof(std::uint64_t));
    return found ? memory::read<std::uint64_t>(*found) : std::nullopt;
}

std::optional<std::array<float, 3>> position(std::uintptr_t actor) {
    constexpr std::size_t kStateVectorSize = 36;
    const auto found = component(actor, kStateVector, kStateVectorSize);
    return found ? memory::read<std::array<float, 3>>(*found) : std::nullopt;
}

}
