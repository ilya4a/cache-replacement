#pragma once

#include "traces.hpp"

#include <optional>

namespace cache_experiments {

enum class Scenario { single_scan, mixed };
enum class Policy { lru, twoq };

struct RunConfig {
    Scenario scenario;
    Policy policy;
    std::size_t capacity;
    std::size_t block_length;
};

struct Metrics {
    RunConfig config;
    std::size_t scan_requests = 0;
    std::size_t hot_requests = 0;
    std::size_t hits = 0;
    std::size_t misses = 0;
    std::size_t hot_hits = 0;
    std::optional<std::size_t> retained_hot_pages = std::nullopt;
};

const char* name(Scenario scenario) noexcept;
const char* name(Policy policy) noexcept;
Metrics run(const RunConfig& config, const Trace& warmup, const Trace& measured);

}  // namespace cache_experiments
