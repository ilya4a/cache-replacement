#include "checks.hpp"

#include "bufcache/buffer_cache.hpp"

#include <initializer_list>

namespace {

using namespace bufcache;
constexpr auto hit = AccessStatus::Hit;
constexpr auto miss = AccessStatus::Miss;

struct Step {
    PageId id;
    AccessStatus status;
    std::optional<PageId> evicted = std::nullopt;
};

void expect_access(BufferCache& cache, const Step& step) {
    const auto before = cache.size();
    const auto result = cache.access(step.id);
    const auto context = " on access to page " + std::to_string(step.id);
    check(result.status == step.status, "unexpected status" + context);
    check(result.evicted == step.evicted, "unexpected victim" + context);
    check(cache.contains(step.id), "requested page is absent" + context);
    if (step.evicted) {
        check(!cache.contains(*step.evicted), "evicted page is still resident" + context);
    }
    const auto expected_size = before + (step.status == miss && !step.evicted);
    check(cache.size() == expected_size, "unexpected resident size" + context);
    check(cache.size() <= cache.capacity(), "capacity exceeded" + context);
}

void replay(BufferCache& cache, std::initializer_list<Step> steps) {
    for (const auto& step : steps) {
        expect_access(cache, step);
    }
}

template<class Config>
void expect_invalid(std::size_t capacity, Config config, const char* description) {
    try {
        BufferCache cache(capacity, config);
    } catch (const std::invalid_argument&) {
        return;
    }
    check(false, std::string("constructor accepted ") + description);
}

void check_invalid_configurations() {
    expect_invalid(0, LruConfig{}, "LRU capacity 0");
    expect_invalid(0, TwoQConfig{1, 1}, "2Q capacity 0");
    expect_invalid(1, TwoQConfig{1, 1}, "2Q capacity 1");
    expect_invalid(3, TwoQConfig{0, 1}, "in_target 0");
    expect_invalid(3, TwoQConfig{3, 1}, "in_target equal to capacity");
    expect_invalid(3, TwoQConfig{4, 1}, "in_target greater than capacity");
    expect_invalid(3, TwoQConfig{1, 0}, "history_capacity 0");
}

void check_lru() {
    BufferCache cache(3, LruConfig{});
    check(cache.capacity() == 3 && cache.size() == 0, "initial LRU size or capacity");
    check(!cache.contains(0), "page 0 is resident in an empty cache");
    replay(cache, {{0, miss}, {1, miss}, {2, miss}, {0, hit}});
    check(cache.contains(1), "page 1 should be resident before eviction");
    expect_access(cache, {3, miss, 1});
    check(cache.contains(0) && cache.contains(2), "LRU evicted a page other than 1");

    const LruConfig config{};
    BufferCache one_page(1, config);
    const auto trace = {Step{1, miss}, Step{1, hit}, Step{2, miss, 1}, Step{1, miss, 2}};
    replay(one_page, trace);
    one_page.clear();
    check(one_page.size() == 0 && one_page.capacity() == 1 && !one_page.contains(1),
          "LRU clear did not restore the empty cache");
    BufferCache fresh(1, config);
    replay(one_page, trace);
    replay(fresh, trace);

    BufferCache zero(1, config);
    replay(zero, {{0, miss}, {0, hit}, {1, miss, 0}});
}

void warm_two_q(BufferCache& cache) {
    replay(cache, {{1, miss}, {2, miss}, {3, miss}, {1, hit}, {4, miss, 1}});
    check(!cache.contains(1), "2Q contains reported a history entry as resident");
    replay(cache, {{1, miss, 2}, {2, miss, 3}});
    check(cache.contains(1) && cache.contains(2) && cache.contains(4) && !cache.contains(3),
          "unexpected 2Q contents after the promotion trace");
}

void check_two_q() {
    constexpr TwoQConfig config{1, 3};
    BufferCache cache(3, config);
    warm_two_q(cache);
    check(cache.contains(1), "page 1 should be resident in Am");
    expect_access(cache, {1, hit});
    check(cache.contains(2), "page 2 should be resident before Am eviction");
    replay(cache, {{3, miss, 2}, {2, miss, 4}, {5, miss, 2}});

    BufferCache at_target(3, config);
    warm_two_q(at_target);
    expect_access(at_target, {5, miss, 4});

    BufferCache short_history(3, TwoQConfig{1, 1});
    replay(short_history, {{1, miss}, {2, miss}, {3, miss}, {4, miss, 1}, {5, miss, 2},
                           {1, miss, 3}, {6, miss, 4}, {7, miss, 5}, {8, miss, 1}});

    BufferCache cleared(3, config);
    replay(cleared, {{1, miss}, {2, miss}, {3, miss}, {4, miss, 1}});
    cleared.clear();
    check(cleared.size() == 0 && cleared.capacity() == 3 && !cleared.contains(4),
          "2Q clear did not restore the empty cache");
    BufferCache fresh(3, config);
    const auto after_clear = {Step{1, miss}, Step{5, miss}, Step{6, miss}, Step{7, miss, 1}};
    replay(cleared, after_clear);
    replay(fresh, after_clear);

    BufferCache zero(2, TwoQConfig{1, 1});
    check(zero.size() == 0 && zero.capacity() == 2 && !zero.contains(0), "initial 2Q state");
    replay(zero, {{0, miss}, {0, hit}, {1, miss}, {2, miss, 0}});
}

}  // namespace

void check_buffer_cache() {
    check_invalid_configurations();
    check_lru();
    check_two_q();
}
