#include "checks.hpp"

#include "results.hpp"

#include <sstream>

namespace {

using namespace cache_experiments;
constexpr std::size_t capacity = 40;

void check_traces() {
    const auto warmup = make_warmup(capacity);
    check(warmup.size() == 81, "unexpected warmup length");
    for (std::size_t i = 0; i < 41; ++i) {
        check(warmup[i] == i + 1, "unexpected hot or auxiliary ID in warmup");
    }
    for (std::size_t i = 0; i < 40; ++i) {
        check(warmup[41 + i] == 1 + i % 20, "unexpected hot replay in warmup");
    }
    check(hot_first == 1 && hot_last == 20 && auxiliary_first == 21 && scan_first == 1000,
          "unexpected page ID boundaries");
    for (const auto size : capacities) {
        check(hot_last < auxiliary_first && auxiliary_first <= size + 1 && size + 1 < scan_first,
              "page ID ranges overlap");
    }

    check(single_scan_lengths(capacity) ==
              std::vector<std::size_t>{0, 10, 19, 20, 21, 39, 40, 41, 80, 160},
          "single-scan lengths are not sorted and deduplicated");
    check(make_single_scan(0).empty(), "L=0 generated scan requests");
    check(make_single_scan(4) == Trace{1000, 1001, 1002, 1003}, "scan IDs are not consecutive");

    const std::array<std::size_t, 5> lengths{10, 20, 40, 80, 160};
    check(mixed_block_lengths(capacity) == lengths, "unexpected mixed block lengths");
    for (const auto block : lengths) {
        const auto trace = make_mixed_trace(capacity, block);
        check(trace.size() == 1280, "unexpected mixed trace length");
        std::size_t scan_count = 0;
        std::size_t hot_count = 0;
        for (std::size_t i = 0; i < trace.size(); ++i) {
            if ((i / block) % 2 == 0) {
                check(trace[i] == 1000 + scan_count, "scan position did not continue across blocks");
                ++scan_count;
            } else {
                check(trace[i] == 1 + hot_count % 20, "hot position did not continue across blocks");
                ++hot_count;
            }
        }
        check(scan_count == 640 && hot_count == 640, "mixed request counts depend on block length");
    }
}

Metrics check_single_scan(const Trace& warmup, std::size_t length, std::size_t retained) {
    const auto trace = make_single_scan(length);
    const auto row = run({Scenario::single_scan, Policy::lru, capacity, length}, warmup, trace);
    check(row.scan_requests == length && row.hot_requests == 0, "wrong single-scan request counts");
    check(row.hits == 0 && row.misses == length && row.hot_hits == 0,
          "single-scan counters included warmup or missed measured requests");
    check(row.retained_hot_pages == retained, "wrong LRU hot retention at L=" + std::to_string(length));
    return row;
}

void check_metrics() {
    const auto warmup = make_warmup(capacity);
    const auto zero_lru = check_single_scan(warmup, 0, 20);
    check_single_scan(warmup, 19, 20);
    check_single_scan(warmup, 20, 20);
    check_single_scan(warmup, 21, 19);
    check_single_scan(warmup, 39, 1);
    check_single_scan(warmup, 40, 0);
    const auto beyond_capacity = check_single_scan(warmup, 41, 0);

    const auto zero_twoq = run({Scenario::single_scan, Policy::twoq, capacity, 0}, warmup, {});
    check(zero_twoq.retained_hot_pages == 20 && zero_twoq.hits == 0 && zero_twoq.misses == 0,
          "2Q control did not retain all hot pages or included warmup in the counters");

    const auto measured = make_mixed_trace(capacity, 160);
    const auto mixed = run({Scenario::mixed, Policy::lru, capacity, 160}, warmup, measured);
    check(mixed.scan_requests == 640 && mixed.hot_requests == 640, "wrong measured mixed request counts");
    check(mixed.hits + mixed.misses == measured.size() && mixed.hits == 560 &&
              mixed.hot_hits == 560 && !mixed.retained_hot_pages,
          "wrong measured mixed hit or retention counters");

    std::ostringstream csv;
    write_metrics(csv, {zero_lru, zero_twoq, beyond_capacity, mixed});
    const std::string expected =
        "scenario,policy,capacity_pages,hot_set_pages,scan_block_pages,scan_requests,hot_requests,"
        "hits,misses,hit_rate,hot_hits,hot_hit_rate,retained_hot_pages,retained_hot_rate,"
        "twoq_in_target,twoq_history_capacity\n"
        "single_scan,lru,40,20,0,0,0,0,0,,0,,20,1.000000000,,\n"
        "single_scan,2q,40,20,0,0,0,0,0,,0,,20,1.000000000,10,20\n"
        "single_scan,lru,40,20,41,41,0,0,41,0.000000000,0,,0,0.000000000,,\n"
        "mixed,lru,40,20,160,640,640,560,720,0.437500000,560,0.875000000,,,,\n";
    check(csv.str() == expected, "unexpected CSV schema, values, or empty fields");
}

}  // namespace

void check_experiment_code() {
    check_traces();
    check_metrics();
}
