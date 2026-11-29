#include "bufcache/buffer_cache.hpp"

#include "policies/lru_policy.hpp"
#include "policies/two_q_policy.hpp"

#include <stdexcept>

namespace bufcache {

BufferCache::BufferCache(std::size_t capacity, LruConfig)
    : capacity_{capacity} {
    if (capacity_ == 0) {
        throw std::invalid_argument("LRU requires capacity >= 1");
    }

    policy_ = std::make_unique<detail::LruPolicy>(capacity_);
}

BufferCache::BufferCache(std::size_t capacity, TwoQConfig config)
    : capacity_{capacity} {
    if (capacity_ < 2) {
        throw std::invalid_argument("2Q requires capacity >= 2");
    }
    if (config.in_target == 0 || config.in_target >= capacity_) {
        throw std::invalid_argument("2Q requires 1 <= in_target < capacity");
    }
    if (config.history_capacity == 0) {
        throw std::invalid_argument("2Q requires history_capacity >= 1");
    }

    policy_ = std::make_unique<detail::TwoQPolicy>(capacity_, config);
}

BufferCache::~BufferCache() = default;

AccessResult BufferCache::access(PageId id) {
    return policy_->access(id);
}

bool BufferCache::contains(PageId id) const {
    return policy_->contains(id);
}

std::size_t BufferCache::size() const noexcept {
    return policy_->size();
}

std::size_t BufferCache::capacity() const noexcept {
    return capacity_;
}

void BufferCache::clear() noexcept {
    policy_->clear();
}

}  // namespace bufcache
