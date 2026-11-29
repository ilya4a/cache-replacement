#pragma once

#include <cstddef>
#include <cstdint>
#include <optional>

namespace bufcache {

using PageId = std::uint64_t;

enum class AccessStatus {
    Hit,
    Miss,
};

struct AccessResult {
    AccessStatus status;
    std::optional<PageId> evicted;
};

struct LruConfig {};

struct TwoQConfig {
    std::size_t in_target;
    std::size_t history_capacity;
};

}  // namespace bufcache
