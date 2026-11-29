#pragma once

#include "indexed_queue.hpp"
#include "replacement_policy.hpp"

namespace bufcache::detail {

class TwoQPolicy final : public ReplacementPolicy {
public:
    TwoQPolicy(std::size_t capacity, TwoQConfig config);

    AccessResult access(PageId id) override;
    bool contains(PageId id) const override;
    std::size_t size() const noexcept override;
    void clear() noexcept override;

private:
    IndexedQueue* choose_eviction_queue(bool from_history) noexcept;

    std::size_t capacity_;
    TwoQConfig config_;
    IndexedQueue a1in_;   // Resident FIFO
    IndexedQueue am_;     // Resident LRU
    IndexedQueue a1out_;  // FIFO history of A1in evictions
};

}  // namespace bufcache::detail
