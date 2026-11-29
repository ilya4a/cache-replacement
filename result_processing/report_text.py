"""Render the report template using measurements and exact comparisons."""

from fractions import Fraction
from string import Template


class LatexTemplate(Template):
    delimiter = "@"


def number(value):
    return f"{float(value):.4f}".rstrip("0").rstrip(".").replace(".", "{,}")


def percent(rate):
    return r"\(" + number(100 * rate) + r"\,\%\)"


def joined(values):
    return ", ".join(map(str, values))


def table_rows(rows):
    return "\n".join(" & ".join(map(str, row)) + r" \\" for row in rows)


def scan_curve(pairs, field, label, hot_size):
    first_loss = next((pair for pair in pairs if getattr(pair, field).retained < hot_size), None)
    last = pairs[-1]
    if first_loss:
        decline = (f"{label} впервые на измеренной сетке сохранил "
                   rf"{getattr(first_loss, field).retained} страниц вместо {hot_size} при \(L={first_loss.block}\).")
    else:
        decline = f"Для {label} снижения в исследованном диапазоне не наблюдалось."
    return decline, getattr(last, field).retained


def minimum_description(pairs, field, label):
    rate = lambda pair: getattr(pair, field).hot_rate
    minimum = min(map(rate, pairs))
    blocks = [pair.block for pair in pairs if rate(pair) == minimum]
    if len(blocks) == len(pairs):
        return f"У {label} доля попаданий по группе одинакова на всех измеренных длинах и равна {percent(minimum)}."
    location = "внутри диапазона" if pairs[0].block not in blocks and pairs[-1].block not in blocks else "на измеренной сетке"
    if len(blocks) == 1:
        positions = rf"при \(B={blocks[0]}\)"
    else:
        positions = rf"при следующих значениях \(B\) — {joined(blocks)}"
    return f"Минимум {label} {location} составляет {percent(minimum)} {positions}."


def gap_description(pair):
    gap = 100 * (pair.twoq.hot_rate - pair.lru.hot_rate)
    prefix = rf"При \(B={pair.block}\)"
    if gap == 0:
        return f"{prefix} доли попаданий по группе совпали."
    leader = "2Q" if gap > 0 else "LRU"
    return prefix + rf" доля попаданий по группе у {leader} выше на \({number(abs(gap))}\) п.~п."


def comparison(series, field, subject):
    pairs = [pair for pairs in series.values() for pair in pairs]
    higher = sum(getattr(pair.twoq, field) > getattr(pair.lru, field) for pair in pairs)
    lower = sum(getattr(pair.twoq, field) < getattr(pair.lru, field) for pair in pairs)
    equal = len(pairs) - higher - lower
    if equal == len(pairs):
        return f"{subject} у LRU и 2Q совпали во всех {equal} сопоставлениях."
    counts = []
    if higher:
        counts.append(f"выше у 2Q в {higher}")
    if lower:
        counts.append(f"выше у LRU в {lower}")
    if equal:
        counts.append(f"совпали в {equal}")
    return f"{subject} " + ", ".join(counts) + f" из {len(pairs)} пар конфигураций."


def render(template, metadata, configs, hot_size, series):
    capacities = sorted(configs)
    capacity = capacities[0]
    scan = series["single_scan"][capacity]
    mixed = series["mixed"][capacity]
    lru_scan, lru_end = scan_curve(scan, "lru", "LRU", hot_size)
    twoq_scan, twoq_end = scan_curve(scan, "twoq", "2Q", hot_size)
    start = (rf"При \(C={capacity}\) контроль \(L=0\) дал {scan[0].lru.retained} страниц "
             f"для LRU и {scan[0].twoq.retained} для 2Q." if scan[0].block == 0 else
             rf"При \(C={capacity}\) по окончании прогрева обе политики содержали {hot_size} страниц группы.")
    scan_end = rf"После самого длинного прохода \(L={scan[-1].block}\) в LRU осталось {lru_end} страниц группы, в 2Q — {twoq_end}."
    warm_in_am = all(size - hot_size >= configs[size]["twoq_in_target"] for size in capacities)
    warmup_analysis = (
        r"В 2Q обращение к дополнительной странице вытесняет первый идентификатор группы в \(A_{1out}\). "
        r"Первый повторный проход последовательно возвращает каждый такой идентификатор в \(A_m\), "
        r"вытесняя из \(A_{1in}\) следующий по порядку. До окончания возврата размер \(A_{1in}\) "
        r"при каждом вытеснении больше порога. Второй проход обращается к уже загруженной группе в \(A_m\). "
        "Расположение группы следует из порядка обращений и правил политики. "
        r"При прогреве эксперимент проверяет резидентность через \texttt{contains}."
        if warm_in_am else
        r"При прогреве эксперимент проверяет резидентность через \texttt{contains}. "
        "Из одной проверки резидентности принадлежность всей группы очереди "
        r"\(A_m\) не следует."
    )
    scan_mechanism = (
        r"После прогрева \(C-H\) страниц в \(A_{1in}\) достаточно для выбора жертвы из этой очереди. "
        r"Каждый новый идентификатор заменяет страницу в \(A_{1in}\), сохраняя его размер. "
        r"Поэтому в этой последовательности проходов обращения к новым страницам оставляют группу в \(A_m\)."
        if warm_in_am and all(pair.twoq.retained == hot_size for pairs in series["single_scan"].values() for pair in pairs)
        else "Измеренный остаток группы определяется тем, из какой резидентной очереди выбираются жертвы при проходе."
    )
    shortest, longest = mixed[0], mixed[-1]
    low_lru = min(mixed, key=lambda pair: pair.lru.hot_rate)
    low_twoq = min(mixed, key=lambda pair: pair.twoq.hot_rate)
    shown_blocks = {pair.block for pair in (shortest, low_lru, low_twoq, longest)}
    mixed_table = table_rows(
        (pair.block, percent(pair.lru.hot_rate), percent(pair.twoq.hot_rate),
         percent(pair.lru.overall_rate), percent(pair.twoq.overall_rate))
        for pair in mixed if pair.block in shown_blocks
    )
    comparable = (low_lru.block >= capacity and low_lru.block < longest.block and
                  all(pair.lru.hot_rate == Fraction(pair.block - hot_size, pair.block)
                      for pair in (low_lru, longest)))
    mechanism = (
        rf"При \(B\ge C\) последовательный блок вытесняет из LRU всю группу. Первые \(H={hot_size}\) "
        rf"горячих обращений следующего блока загружают группу заново. Остальные \(B-H\) обращений "
        rf"попадают в кэш, поскольку продолжают тот же цикл по группе. Поэтому доля \((B-H)/B\) "
        rf"растёт между \(B={low_lru.block}\) и \(B={longest.block}\), хотя число промахов "
        "в начале каждого горячего блока одинаково."
        if comparable else
        r"При \(B\ge C\) последовательный блок вытесняет из LRU всю группу. "
        "Если горячий блок продолжается после её повторной загрузки, дальнейшие обращения могут дать попадания."
    )
    values = {
        "hot_size": hot_size,
        "capacities": joined(capacities),
        "scan_first": metadata["page_id_ranges"]["scan_first"],
        "warmup_passes": metadata["warmup_hot_passes_after_fill"],
        "mixed_factor": metadata["scenarios"]["mixed"]["requests_per_type_factor"],
        "method_table": table_rows(
            (size, r"\raggedright " + joined(configs[size]["single_scan_lengths"]),
             r"\raggedright " + joined(configs[size]["mixed_block_lengths"]),
             configs[size]["twoq_in_target"], configs[size]["twoq_history_capacity"],
             configs[size]["mixed_requests_per_type"]) for size in capacities
        ),
        "warmup_analysis": warmup_analysis,
        "example_capacity": capacity,
        "scan_observations": " ".join((start, lru_scan, twoq_scan, scan_end)),
        "lru_thresholds": joined(size - hot_size + 1 for size in capacities),
        "scan_mechanism": scan_mechanism,
        "mixed_table": mixed_table,
        "mixed_minima": " ".join((minimum_description(mixed, "lru", "LRU"),
                                  minimum_description(mixed, "twoq", "2Q"))),
        "mixed_gap": gap_description(longest),
        "mixed_mechanism": mechanism,
        "scan_summary": comparison(series["single_scan"], "retained", "Числа сохранившихся страниц"),
        "mixed_summary": comparison(series["mixed"], "hot_rate", "Доли попаданий по группе"),
    }
    return LatexTemplate(template).substitute(values)
