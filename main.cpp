#include "bufcache/buffer_cache.hpp"

#include <cstddef>
#include <iostream>
#include <iterator>
#include <string_view>

namespace {

void replay_trace(std::string_view name, bufcache::BufferCache& cache) {
    constexpr bufcache::PageId trace[]{1, 2, 3, 1, 4, 1, 2, 5, 6, 7, 1, 2};
    std::size_t hits = 0;

    std::cout << name << " (capacity " << cache.capacity() << ")\n";
    for (const auto id : trace) {
        const auto result = cache.access(id);
        const bool hit = result.status == bufcache::AccessStatus::Hit;
        if (hit) {
            ++hits;
        }

        std::cout << "  page " << id << (hit ? "  Hit" : "  Miss");
        if (result.evicted) {
            std::cout << ", evicted " << *result.evicted;
        }
        std::cout << '\n';
    }
    std::cout << "  Hits " << hits << '/' << std::size(trace) << "\n\n";
}

}

int main() {
    constexpr std::size_t capacity = 3;

    bufcache::BufferCache lru(capacity, bufcache::LruConfig{});

    constexpr std::size_t in_target = 1;
    constexpr std::size_t history_capacity = 3;
    bufcache::BufferCache two_q(capacity, bufcache::TwoQConfig{in_target, history_capacity});

    replay_trace("LRU", lru);
    replay_trace("2Q", two_q);
}
