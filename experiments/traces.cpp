#include "traces.hpp"

#include <algorithm>
#include <numeric>
#include <stdexcept>

namespace cache_experiments {

Trace make_warmup(std::size_t capacity) {
    // The first C requests fill the cache. The extra auxiliary page is C + 1.
    Trace trace(capacity + 1);
    std::iota(trace.begin(), trace.end(), hot_first);
    trace.reserve(trace.size() + warmup_hot_passes * hot_set_pages);
    for (std::size_t pass = 0; pass < warmup_hot_passes; ++pass) {
        for (auto id = hot_first; id <= hot_last; ++id) {
            trace.push_back(id);
        }
    }
    return trace;
}

std::vector<std::size_t> single_scan_lengths(std::size_t capacity) {
    const auto spare = capacity - hot_set_pages;
    std::vector<std::size_t> lengths{
        0, capacity / 4, capacity / 2, spare - 1, spare, spare + 1,
        capacity - 1, capacity, capacity + 1, 2 * capacity, 4 * capacity,
    };
    std::sort(lengths.begin(), lengths.end());
    lengths.erase(std::unique(lengths.begin(), lengths.end()), lengths.end());
    return lengths;
}

std::array<std::size_t, 5> mixed_block_lengths(std::size_t capacity) {
    return {capacity / 4, capacity / 2, capacity, 2 * capacity, 4 * capacity};
}

Trace make_single_scan(std::size_t length) {
    Trace trace(length);
    std::iota(trace.begin(), trace.end(), scan_first);
    return trace;
}

Trace make_mixed_trace(std::size_t capacity, std::size_t block_length) {
    const auto requests = mixed_requests_per_type(capacity);
    if (block_length == 0 || requests % block_length != 0) {
        throw std::invalid_argument("mixed block length must divide the requests per type");
    }

    Trace trace;
    trace.reserve(2 * requests);
    const auto cycles = requests / block_length;
    auto next_scan = scan_first;
    std::size_t hot_index = 0;
    for (std::size_t cycle = 0; cycle < cycles; ++cycle) {
        for (std::size_t i = 0; i < block_length; ++i) {
            trace.push_back(next_scan++);
        }
        for (std::size_t i = 0; i < block_length; ++i) {
            trace.push_back(hot_first + hot_index);
            hot_index = (hot_index + 1) % hot_set_pages;
        }
    }
    return trace;
}

}  // namespace cache_experiments
