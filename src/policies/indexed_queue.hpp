#pragma once

#include "bufcache/types.hpp"

#include <cassert>
#include <list>
#include <unordered_map>

namespace bufcache::detail {

// Entries are ordered oldest to newest. The index points into this queue's list.
class IndexedQueue {
public:
    IndexedQueue() = default;
    IndexedQueue(const IndexedQueue&) = delete;
    IndexedQueue& operator=(const IndexedQueue&) = delete;

    bool contains(PageId id) const {
        return index_.find(id) != index_.end();
    }

    std::size_t size() const noexcept {
        return entries_.size();
    }

    PageId front() const noexcept {
        assert(!entries_.empty());
        return entries_.front();
    }

    bool move_to_back(PageId id) {
        const auto entry = index_.find(id);
        if (entry == index_.end()) {
            return false;
        }

        entries_.splice(entries_.end(), entries_, entry->second);
        return true;
    }

    void push_back(PageId id) {
        assert(!contains(id));
        const auto entry = entries_.insert(entries_.end(), id);
        try {
            index_.emplace(id, entry);
        } catch (...) {
            entries_.erase(entry);
            throw;
        }
    }

    void erase(PageId id) noexcept {
        const auto entry = index_.find(id);
        assert(entry != index_.end());
        entries_.erase(entry->second);
        index_.erase(entry);
    }

    PageId pop_front() noexcept {
        const auto id = front();
        erase(id);
        return id;
    }

    void clear() noexcept {
        index_.clear();
        entries_.clear();
    }

private:
    using List = std::list<PageId>;
    List entries_;
    std::unordered_map<PageId, List::iterator> index_;
};

}  // namespace bufcache::detail
