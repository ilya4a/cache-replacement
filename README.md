```markdown
# bufcache

Библиотека C++17 для моделирования замещения страниц в буферном кэше и сравнения политик **LRU** и **2Q** на одинаковых последовательностях запросов, плюс численные эксперименты и построение графиков.

## Возможности

- Политики **LRU** и **2Q** через единый класс `bufcache::BufferCache`.
- Модель оперирует идентификаторами страниц (`std::uint64_t`); содержимое страниц и дисковый ввод-вывод — вне библиотеки.
- Численные эксперименты: влияние длины последовательного чтения на долю попаданий и сохранение «горячей» группы страниц.
- Обработка результатов с проверкой согласованности и построение графиков (Matplotlib).

## Быстрый старт

```cpp
#include "bufcache/buffer_cache.hpp"

bufcache::BufferCache lru(40, bufcache::LruConfig{});
bufcache::BufferCache twoq(40, bufcache::TwoQConfig{10, 20});

auto result = twoq.access(1);
// result.status  — Hit / Miss
// result.evicted — вытесненный PageId или std::nullopt
```

**Публичный интерфейс:**

| Метод | Назначение |
|---|---|
| `access(id)` | Моделирует обращение, возвращает `AccessResult` |
| `contains(id)` | Проверка присутствия без изменения порядка замещения |
| `size()` / `capacity()` | Текущий размер / заданная ёмкость |
| `clear()` | Сброс страниц и истории |

**Ограничения параметров:** для LRU ёмкость ≥ 1; для 2Q ёмкость ≥ 2, `in_target` от 1 до `capacity()−1`, `history_capacity` ≥ 1. Нарушения — `std::invalid_argument`.

## Структура проекта

```
include/bufcache/   — публичные заголовки
src/                — реализация, политики в src/policies/
tests/              — тесты (CTest)
experiments/        — генерация трасс, прогон, запись результатов
result_processing/  — проверка CSV/JSON и построение графиков
results/            — metrics.csv, metadata.json
report/figures/     — PNG-графики
```

## Сборка

Нужны CMake и компилятор C++17. Для графиков — Python 3.10+ и Matplotlib.

```bash
./build.sh --lib          # только библиотека → build/lib/
./build.sh --demo         # пример → build/demo/ (запускается)
./build.sh --experiment   # эксперимент → results/
```

## Тесты

```bash
cmake -S . -B build/test -DCMAKE_BUILD_TYPE=Release -DBUILD_TESTING=ON
cmake --build build/test --config Release --target bufcache_tests
ctest --test-dir build/test -C Release --output-on-failure
```

## Графики

```bash
python3 -m venv .venv && . .venv/bin/activate
python3 -m pip install -r result_processing/requirements.txt
./build.sh --report       # использует готовые results/
```

Полное воспроизведение:

```bash
./build.sh --experiment && ./build.sh --report
```

PDF (опционально), из каталога `report/`:

```bash
xelatex main.tex   # дважды — для оглавления и ссылок
```

## Эксперименты кратко

- Ёмкости **40, 80, 160**; для 2Q порог `C/4`, история `C/2`.
- Группа H — 20 страниц (ID 1–20), вспомогательные — 21…C+1, сканирование — с 1000.
- Серии: **single_scan** (один проход длины L) и **mixed** (чередование блоков сканирования и горячих запросов).
- Метрики: `hits`, `misses`, `hit_rate`, `hot_hit_rate`, `retained_hot_pages` и др. — в `results/metrics.csv`; параметры прогонов — в `results/metadata.json`.

Пример (C=40): после сканирования 160 страниц LRU сохраняет 0 страниц группы, 2Q — все 20; в `mixed` при B≥C LRU теряет группу, а 2Q удерживает её в `Am`.
```
