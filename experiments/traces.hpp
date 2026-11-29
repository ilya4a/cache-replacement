#pragma once

#include "bufcache/types.hpp"

#include <array>
#include <vector>

namespace cache_experiments {

using Trace = std::vector<bufcache::PageId>;

inline constexpr std::array<std::size_t, 3> capacities{40, 80, 160};
inline constexpr bufcache::PageId hot_first = 1;
inline constexpr std::size_t hot_set_pages = 20;
inline constexpr bufcache::PageId hot_last = hot_first + hot_set_pages - 1;
inline constexpr bufcache::PageId auxiliary_first = hot_last + 1;
inline constexpr bufcache::PageId scan_first = 1000;
inline constexpr std::size_t warmup_hot_passes = 2;
inline constexpr std::size_t mixed_requests_per_type_factor = 16;

inline constexpr bool is_hot(bufcache::PageId id) noexcept {
    return id >= hot_first && id <= hot_last;
}

inline constexpr bufcache::TwoQConfig twoq_config(std::size_t capacity) noexcept {
    return {capacity / 4, capacity / 2};
}

inline constexpr std::size_t mixed_requests_per_type(std::size_t capacity) noexcept {
    return mixed_requests_per_type_factor * capacity;
}

Trace make_warmup(std::size_t capacity);
std::vector<std::size_t> single_scan_lengths(std::size_t capacity);
std::array<std::size_t, 5> mixed_block_lengths(std::size_t capacity);
Trace make_single_scan(std::size_t length);
Trace make_mixed_trace(std::size_t capacity, std::size_t block_length);

}  // namespace cache_experiments
