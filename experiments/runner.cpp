#include "runner.hpp"

#include "bufcache/buffer_cache.hpp"

#include <algorithm>
#include <stdexcept>
#include <string>

namespace cache_experiments {
namespace {

std::size_t count_hot_pages(const bufcache::BufferCache& cache) {
    std::size_t count = 0;
    for (auto id = hot_first; id <= hot_last; ++id) {
        count += cache.contains(id);
    }
    return count;
}

std::string describe(const RunConfig& config) {
    return std::string(name(config.scenario)) + "/" + name(config.policy) +
           ", capacity=" + std::to_string(config.capacity) +
           ", block=" + std::to_string(config.block_length);
}

Metrics measure(const RunConfig& config, bufcache::BufferCache& cache,
                const Trace& warmup, const Trace& measured) {
    for (const auto id : warmup) {
        cache.access(id);
    }
    if (count_hot_pages(cache) != hot_set_pages) {
        throw std::runtime_error("warmup did not retain all hot pages for " + describe(config));
    }

    Metrics metrics{config};
    for (const auto id : measured) {
        const bool hot = is_hot(id);
        if (hot) {
            ++metrics.hot_requests;
        } else {
            ++metrics.scan_requests;
        }

        if (cache.access(id).status == bufcache::AccessStatus::Hit) {
            ++metrics.hits;
            metrics.hot_hits += hot;
        } else {
            ++metrics.misses;
        }
    }

    if (config.scenario == Scenario::single_scan) {
        metrics.retained_hot_pages = count_hot_pages(cache);
        if (config.policy == Policy::lru) {
            const auto length = config.block_length;
            const auto remaining = length < config.capacity ? config.capacity - length : 0;
            const auto expected = std::min(hot_set_pages, remaining);
            if (metrics.retained_hot_pages != expected) {
                throw std::runtime_error("LRU retained-hot count differs from the formula for " +
                                         describe(config));
            }
        }
    }
    return metrics;
}

}  // namespace

const char* name(Scenario scenario) noexcept {
    return scenario == Scenario::single_scan ? "single_scan" : "mixed";
}

const char* name(Policy policy) noexcept {
    return policy == Policy::lru ? "lru" : "2q";
}

Metrics run(const RunConfig& config, const Trace& warmup, const Trace& measured) {
    if (config.policy == Policy::lru) {
        bufcache::BufferCache cache(config.capacity, bufcache::LruConfig{});
        return measure(config, cache, warmup, measured);
    }

    bufcache::BufferCache cache(config.capacity, twoq_config(config.capacity));
    return measure(config, cache, warmup, measured);
}

}  // namespace cache_experiments
