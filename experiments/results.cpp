#include "results.hpp"

#include <fstream>
#include <iomanip>
#include <locale>
#include <stdexcept>
#include <string>

namespace cache_experiments {
namespace {

void write_rate(std::ostream& out, std::size_t numerator, std::size_t denominator) {
    if (denominator != 0) {
        out << static_cast<double>(numerator) / static_cast<double>(denominator);
    }
}

template<class Range>
void write_integer_array(std::ostream& out, const Range& values) {
    const char* separator = "";
    out << '[';
    for (const auto value : values) {
        out << separator << value;
        separator = ", ";
    }
    out << ']';
}

void write_metadata(std::ostream& out) {
    out << R"json({
  "schema_version": 1,
  "trace_generation": "Deterministic in-memory sequences. Each run starts with an empty cache. Paired policies receive the same trace and capacity.",
  "encoding": "UTF-8",
  "csv_separator": ",",
  "decimal_separator": ".",
  "rate_decimal_places": 9,
  "row_order": ["scenario (single_scan, mixed)", "capacity_pages ascending", "scan_block_pages ascending", "policy (lru, 2q)"],
  "warmup_included_in_metrics": false,
  "page_id_ranges": {
    "hot_inclusive": )json";
    write_integer_array(out, std::array{hot_first, hot_last});
    out << R"json(,
    "auxiliary_first": )json" << auxiliary_first << R"json(,
    "scan_first": )json" << scan_first << R"json(,
    "range_convention": "Bounds in configurations are inclusive. A single scan of length L uses L consecutive IDs from scan_first, or none for L = 0. Each mixed run uses its full scan range with no repeated scan IDs."
  },
  "warmup_order": [
    "Access all hot IDs in ascending order, then the first C - 20 auxiliary IDs in ascending order to fill the cache.",
    "Access the next auxiliary ID, C + 1.",
    "Repeat the ascending pass over all hot IDs the stated number of times.",
    "Verify that every hot page is resident using contains."
  ],
  "warmup_hot_passes_after_fill": )json" << warmup_hot_passes << R"json(,
  "twoq": {
    "in_target_formula": "C / 4",
    "history_capacity_formula": "C / 2",
    "eviction_at_in_target": {
      "incoming_for_a1in": "Evict the oldest resident page in A1in.",
      "incoming_from_a1out_for_am": "Evict the least recently used resident page in Am."
    }
  },
  "scenarios": {
    "single_scan": {
      "length_parameter": "L",
      "lengths": "Sorted distinct values from {0, C/4, C/2, C-20-1, C-20, C-20+1, C-1, C, C+1, 2C, 4C}.",
      "measured_phase": "Access L consecutive new scan pages once each. Immediately count resident hot pages using contains.",
      "control": "L = 0",
      "lru_retention_check": "max(0, min(20, C - L))"
    },
    "mixed": {
      "length_parameter": "B",
      "lengths": "C/4, C/2, C, 2C, 4C",
      "cycles_formula": "16 * C / B",
      "requests_per_type_factor": )json" << mixed_requests_per_type_factor << R"json(,
      "measured_phase": "Each cycle has B new consecutive scan IDs followed by B accesses to the hot set in cyclic ascending order. Both positions continue across cycle boundaries."
    }
  },
  "configurations": [
)json";
    const char* separator = "";
    for (const auto capacity : capacities) {
        const auto config = twoq_config(capacity);
        const auto single_lengths = single_scan_lengths(capacity);
        const auto mixed_lengths = mixed_block_lengths(capacity);
        const auto requests_per_type = mixed_requests_per_type(capacity);
        out << separator << "    {\"capacity_pages\": " << capacity
            << ", \"twoq_in_target\": " << config.in_target
            << ", \"twoq_history_capacity\": " << config.history_capacity
            << ", \"auxiliary_ids_inclusive\": ";
        write_integer_array(out, std::array<bufcache::PageId, 2>{auxiliary_first, capacity + 1});
        out << ", \"single_scan_max_ids_inclusive\": ";
        write_integer_array(out, std::array<bufcache::PageId, 2>{
            scan_first, scan_first + single_lengths.back() - 1,
        });
        out << ", \"mixed_scan_ids_inclusive\": ";
        write_integer_array(out, std::array<bufcache::PageId, 2>{
            scan_first, scan_first + requests_per_type - 1,
        });
        out << ", \"single_scan_lengths\": ";
        write_integer_array(out, single_lengths);
        out << ", \"mixed_block_lengths\": ";
        write_integer_array(out, mixed_lengths);
        out << ", \"mixed_requests_per_type\": " << requests_per_type << '}';
        separator = ",\n";
    }
    out << R"json(
  ],
  "columns": {
    "scenario": {"unit": "label", "definition": "single_scan or mixed"},
    "policy": {"unit": "label", "definition": "lru or 2q"},
    "capacity_pages": {"unit": "resident pages", "definition": "Cache capacity C"},
    "hot_set_pages": {"unit": "pages", "definition": "Number of distinct hot pages"},
    "scan_block_pages": {"unit": "pages", "definition": "Single scan length L or mixed block length B"},
    "scan_requests": {"unit": "requests", "definition": "Measured accesses to scan pages"},
    "hot_requests": {"unit": "requests", "definition": "Measured accesses to hot pages"},
    "hits": {"unit": "requests", "definition": "All measured accesses with status Hit"},
    "misses": {"unit": "requests", "definition": "All measured accesses with status Miss"},
    "hit_rate": {"unit": "fraction in [0, 1]", "definition": "hits / (hits + misses)", "empty_when": "hits + misses = 0"},
    "hot_hits": {"unit": "requests", "definition": "Measured hot accesses with status Hit. Zero in single_scan."},
    "hot_hit_rate": {"unit": "fraction in [0, 1]", "definition": "hot_hits / hot_requests", "empty_when": "hot_requests = 0"},
    "retained_hot_pages": {"unit": "resident pages", "definition": "Hot pages still resident immediately after the single scan", "empty_when": "scenario is mixed"},
    "retained_hot_rate": {"unit": "fraction in [0, 1]", "definition": "retained_hot_pages / hot_set_pages", "empty_when": "scenario is mixed"},
    "twoq_in_target": {"unit": "resident pages", "definition": "Threshold for selecting an eviction queue", "empty_when": "policy is lru"},
    "twoq_history_capacity": {"unit": "page identifiers", "definition": "Maximum number of IDs tracked in A1out", "empty_when": "policy is lru"}
  },
  "report_plots": [
    {"scenario": "single_scan", "x": "scan_block_pages", "y": "retained_hot_pages", "series": "policy", "group_by": "capacity_pages"},
    {"scenario": "mixed", "x": "scan_block_pages", "y": "hot_hit_rate", "series": "policy", "group_by": "capacity_pages"}
  ],
  "scope": "Comparisons apply to these synthetic traces and the specified 2Q settings."
}
)json";
}

template<class Writer>
void write_file(const std::filesystem::path& path, Writer writer) {
    try {
        std::ofstream out;
        out.exceptions(std::ios::failbit | std::ios::badbit);
        out.imbue(std::locale::classic());
        out.open(path, std::ios::out | std::ios::binary | std::ios::trunc);
        writer(out);
        out.close();
    } catch (const std::ios_base::failure& error) {
        throw std::runtime_error("cannot write " + path.string() + ": " + error.what());
    }
}

}  // namespace

void write_metrics(std::ostream& out, const std::vector<Metrics>& rows) {
    out.imbue(std::locale::classic());
    out << std::fixed << std::setprecision(9);
    out << "scenario,policy,capacity_pages,hot_set_pages,scan_block_pages,scan_requests,hot_requests,"
           "hits,misses,hit_rate,hot_hits,hot_hit_rate,retained_hot_pages,retained_hot_rate,"
           "twoq_in_target,twoq_history_capacity\n";

    for (const auto& row : rows) {
        const auto& config = row.config;
        out << name(config.scenario) << ',' << name(config.policy) << ',' << config.capacity << ','
            << hot_set_pages << ',' << config.block_length << ',' << row.scan_requests << ','
            << row.hot_requests << ',' << row.hits << ',' << row.misses << ',';
        write_rate(out, row.hits, row.hits + row.misses);
        out << ',' << row.hot_hits << ',';
        write_rate(out, row.hot_hits, row.hot_requests);
        out << ',';
        if (row.retained_hot_pages) {
            out << *row.retained_hot_pages << ',';
            write_rate(out, *row.retained_hot_pages, hot_set_pages);
        } else {
            out << ',';
        }
        out << ',';
        if (config.policy == Policy::twoq) {
            const auto parameters = twoq_config(config.capacity);
            out << parameters.in_target << ',' << parameters.history_capacity;
        } else {
            out << ',';
        }
        out << '\n';
    }
}

void write_results(const std::filesystem::path& directory, const std::vector<Metrics>& rows) {
    std::filesystem::create_directories(directory);
    write_file(directory / "metrics.csv", [&rows](std::ostream& out) { write_metrics(out, rows); });
    write_file(directory / "metadata.json", write_metadata);
}

}  // namespace cache_experiments
