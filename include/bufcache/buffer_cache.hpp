#pragma once

#include "bufcache/types.hpp"

#include <memory>

namespace bufcache {

namespace detail {
class ReplacementPolicy;
}

class BufferCache {
public:
    BufferCache(std::size_t capacity, LruConfig);
    BufferCache(std::size_t capacity, TwoQConfig config);
    ~BufferCache();

    BufferCache(const BufferCache&) = delete;
    BufferCache& operator=(const BufferCache&) = delete;

    AccessResult access(PageId id);
    bool contains(PageId id) const;
    std::size_t size() const noexcept;
    std::size_t capacity() const noexcept;
    void clear() noexcept;

private:
    std::size_t capacity_;
    std::unique_ptr<detail::ReplacementPolicy> policy_;
};

}  // namespace bufcache
