#include "two_q_policy.hpp"

namespace bufcache::detail {

TwoQPolicy::TwoQPolicy(std::size_t capacity, TwoQConfig config)
    : capacity_{capacity}, config_{config} {}

AccessResult TwoQPolicy::access(PageId id) {
    if (am_.move_to_back(id) || a1in_.contains(id)) {
        return {AccessStatus::Hit, std::nullopt};
    }

    const bool from_history = a1out_.contains(id);
    auto& destination = from_history ? am_ : a1in_;
    auto* victim_queue = choose_eviction_queue(from_history);

    // Stage the insertions before erasing existing entries so allocation failure
    // leaves the resident pages, their order, and the history intact.
    destination.push_back(id);
    if (victim_queue == &a1in_) {
        try {
            a1out_.push_back(a1in_.front());
        } catch (...) {
            destination.erase(id);
            throw;
        }
    }

    // A page returning from history frees its history slot before FIFO trimming.
    if (from_history) {
        a1out_.erase(id);
    }

    if (victim_queue == nullptr) {
        return {AccessStatus::Miss, std::nullopt};
    }

    const auto evicted = victim_queue->pop_front();
    if (a1out_.size() > config_.history_capacity) {
        a1out_.pop_front();
    }
    return {AccessStatus::Miss, evicted};
}

bool TwoQPolicy::contains(PageId id) const {
    return am_.contains(id) || a1in_.contains(id);
}

std::size_t TwoQPolicy::size() const noexcept {
    return a1in_.size() + am_.size();
}

void TwoQPolicy::clear() noexcept {
    a1in_.clear();
    am_.clear();
    a1out_.clear();
}

IndexedQueue* TwoQPolicy::choose_eviction_queue(bool from_history) noexcept {
    if (size() < capacity_) {
        return nullptr;
    }

    const auto in_size = a1in_.size();
    if (in_size > config_.in_target || (in_size == config_.in_target && !from_history)) {
        return &a1in_;
    }
    return &am_;
}

}  // namespace bufcache::detail
