#include "lru_policy.hpp"

namespace bufcache::detail {

LruPolicy::LruPolicy(std::size_t capacity)
    : capacity_{capacity} {}

AccessResult LruPolicy::access(PageId id) {
    if (pages_.move_to_back(id)) {
        return {AccessStatus::Hit, std::nullopt};
    }

    pages_.push_back(id);
    if (pages_.size() > capacity_) {
        return {AccessStatus::Miss, pages_.pop_front()};
    }
    return {AccessStatus::Miss, std::nullopt};
}

bool LruPolicy::contains(PageId id) const {
    return pages_.contains(id);
}

std::size_t LruPolicy::size() const noexcept {
    return pages_.size();
}

void LruPolicy::clear() noexcept {
    pages_.clear();
}

}  // namespace bufcache::detail
