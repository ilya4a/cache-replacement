#include "bufcache/buffer_cache.hpp"

#include <cstddef>
#include <iostream>
#include <iterator>
#include <string_view>

namespace {

void replay_trace(std::string_view name, bufcache::BufferCache& cache) {
    // После начального заполнения страницы 1 и 2 снова запрашиваются
    // до и после последовательного чтения новых страниц 5, 6 и 7.
    constexpr bufcache::PageId trace[]{1, 2, 3, 1, 4, 1, 2, 5, 6, 7, 1, 2};
    std::size_t hits = 0;

    std::cout << name << " (capacity " << cache.capacity() << ")\n";
    for (const auto id : trace) {
        // access(id) моделирует одно обращение. После него id находится в кэше.
        // evicted содержит идентификатор вытесненной страницы, если она была.
        const auto result = cache.access(id);
        const bool hit = result.status == bufcache::AccessStatus::Hit;
        if (hit) {
            ++hits;
        }

        std::cout << "  page " << id << (hit ? "  Hit" : "  Miss");
        if (result.evicted) {
            std::cout << ", evicted " << *result.evicted;
        }
        std::cout << '\n';
    }
    std::cout << "  Hits " << hits << '/' << std::size(trace) << "\n\n";
}

}  // namespace

int main() {
    constexpr std::size_t capacity = 3;

    // LRU обновляет порядок при каждом обращении. Когда кэш заполнен,
    // промах вытесняет страницу, к которой дольше всего не обращались.
    bufcache::BufferCache lru(capacity, bufcache::LruConfig{});

    // 2Q принимает новые страницы в FIFO A1in и помнит вытесненные оттуда
    // идентификаторы в A1out. Возврат из истории загружает страницу в LRU Am.
    // Попадание в A1in сохраняет порядок FIFO. История не занимает места в кэше.
    // in_target задаёт порог выбора очереди при вытеснении,
    // history_capacity ограничивает число идентификаторов в A1out.
    constexpr std::size_t in_target = 1;
    constexpr std::size_t history_capacity = 3;
    bufcache::BufferCache two_q(capacity, bufcache::TwoQConfig{in_target, history_capacity});

    // Для эксперимента подайте обеим политикам одну трассу PageId при одинаковой
    // ёмкости и сравните долю попаданий или последовательность вытеснений.
    // contains(id) и size() проверяют состояние кэша без изменения порядка.
    // Вызов clear() перед повторным прогоном сбрасывает страницы и историю.
    // Библиотека моделирует только идентификаторы страниц. Файлы она не читает.
    replay_trace("LRU", lru);
    replay_trace("2Q", two_q);
}
