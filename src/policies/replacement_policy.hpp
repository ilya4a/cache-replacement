#pragma once

#include "bufcache/types.hpp"

namespace bufcache::detail {

class ReplacementPolicy {
public:
    virtual ~ReplacementPolicy() = default;

    virtual AccessResult access(PageId id) = 0;
    virtual bool contains(PageId id) const = 0;
    virtual std::size_t size() const noexcept = 0;
    virtual void clear() noexcept = 0;
};

}  // namespace bufcache::detail
