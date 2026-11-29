#pragma once

#include "indexed_queue.hpp"
#include "replacement_policy.hpp"

namespace bufcache::detail {

class LruPolicy final : public ReplacementPolicy {
public:
    explicit LruPolicy(std::size_t capacity);

    AccessResult access(PageId id) override;
    bool contains(PageId id) const override;
    std::size_t size() const noexcept override;
    void clear() noexcept override;

private:
    std::size_t capacity_;
    IndexedQueue pages_;
};

}  // namespace bufcache::detail
