#include "results.hpp"

#include <exception>
#include <initializer_list>
#include <iostream>

namespace {

using namespace cache_experiments;

void append_pair(std::vector<Metrics>& rows, Scenario scenario, std::size_t capacity,
                 std::size_t length, const Trace& warmup, const Trace& measured) {
    for (const auto policy : {Policy::lru, Policy::twoq}) {
        rows.push_back(run({scenario, policy, capacity, length}, warmup, measured));
    }
}

std::vector<Metrics> collect_metrics() {
    std::vector<Metrics> rows;
    for (const auto capacity : capacities) {
        const auto warmup = make_warmup(capacity);
        for (const auto length : single_scan_lengths(capacity)) {
            append_pair(rows, Scenario::single_scan, capacity, length, warmup, make_single_scan(length));
        }
    }
    for (const auto capacity : capacities) {
        const auto warmup = make_warmup(capacity);
        for (const auto length : mixed_block_lengths(capacity)) {
            append_pair(rows, Scenario::mixed, capacity, length, warmup, make_mixed_trace(capacity, length));
        }
    }
    return rows;
}

}  // namespace

int main(int argc, char* argv[]) {
    if (argc != 2) {
        std::cerr << "Usage: cache_experiment <output-directory>\n";
        return 2;
    }

    try {
        const auto rows = collect_metrics();
        cache_experiments::write_results(argv[1], rows);
    } catch (const std::exception& error) {
        std::cerr << "cache_experiment: " << error.what() << '\n';
        return 1;
    }
}
