"""Read and validate the experiment's version 1 CSV and metadata."""

import csv
import json
from dataclasses import dataclass
from decimal import Decimal, InvalidOperation
from fractions import Fraction


POLICIES = ("lru", "2q")
COLUMNS = (
    "scenario", "policy", "capacity_pages", "hot_set_pages", "scan_block_pages",
    "scan_requests", "hot_requests", "hits", "misses", "hit_rate", "hot_hits",
    "hot_hit_rate", "retained_hot_pages", "retained_hot_rate", "twoq_in_target",
    "twoq_history_capacity",
)


@dataclass(frozen=True)
class Measurement:
    retained: int | None
    overall_rate: Fraction | None
    hot_rate: Fraction | None


@dataclass(frozen=True)
class Pair:
    block: int
    lru: Measurement
    twoq: Measurement


def require(condition, context, message):
    if not condition:
        raise ValueError(f"{context}: {message}")


def read_integer(row, key, context, optional=False):
    value = row[key]
    if optional and value == "":
        return None
    require(value.isascii() and value.isdecimal(), context, f"{key} must be a nonnegative integer")
    return int(value)


def read_rate(raw, numerator, denominator, precision, context):
    if denominator == 0:
        require(raw == "", context, "expected an empty rate with zero denominator")
        return None
    try:
        observed = Decimal(raw)
    except InvalidOperation as error:
        raise ValueError(f"{context}: invalid or missing rate {raw!r}") from error
    require(observed.is_finite() and 0 <= observed <= 1, context, "rate is outside [0, 1]")
    exact = Fraction(numerator, denominator)
    require(abs(Fraction(observed) - exact) <= Fraction(1, 2 * 10**precision), context,
            f"reported {observed} disagrees with {numerator}/{denominator}")
    return exact


def expected_grid(metadata):
    context = "metadata.json"
    require(metadata["schema_version"] == 1, context, "unsupported schema version")
    require(set(metadata["columns"]) == set(COLUMNS), context, "CSV column definitions differ")
    require(metadata["csv_separator"] == "," and metadata["decimal_separator"] == ".", context,
            "unexpected separators")
    require(metadata["warmup_included_in_metrics"] is False, context, "warmup must be excluded")
    precision = metadata["rate_decimal_places"]
    require(type(precision) is int and 0 <= precision <= 18, context, "invalid rate precision")
    ranges = metadata["page_id_ranges"]
    first_hot, last_hot = ranges["hot_inclusive"]
    require(first_hot == 1 and first_hot <= last_hot < ranges["auxiliary_first"] == last_hot + 1,
            context, "unexpected hot or auxiliary ID range")
    require(metadata["warmup_hot_passes_after_fill"] >= 1, context, "missing hot pass in warmup")
    hot_size = last_hot - first_hot + 1
    scan_first = ranges["scan_first"]
    factor = metadata["scenarios"]["mixed"]["requests_per_type_factor"]
    require(type(factor) is int and factor > 0, context, "invalid mixed request factor")
    configs = {}
    expected = set()
    for config in metadata["configurations"]:
        capacity = config["capacity_pages"]
        context = f"metadata.json, capacity={capacity}"
        require(capacity > hot_size and capacity not in configs, context, "invalid or duplicate capacity")
        configs[capacity] = config
        require(config["auxiliary_ids_inclusive"] == [ranges["auxiliary_first"], capacity + 1] and
                capacity + 1 < scan_first, context, "invalid or overlapping auxiliary range")
        target = config["twoq_in_target"]
        history = config["twoq_history_capacity"]
        require(1 <= target < capacity and history >= 1, context, "invalid 2Q parameters")
        total = config["mixed_requests_per_type"]
        require(total == factor * capacity, context, "incorrect mixed request count")
        for scenario, key in (("single_scan", "single_scan_lengths"), ("mixed", "mixed_block_lengths")):
            lengths = config[key]
            require(lengths and lengths == sorted(set(lengths)), context, f"invalid {key}")
            if scenario == "single_scan":
                require(lengths[0] >= 0 and config["single_scan_max_ids_inclusive"] ==
                        [scan_first, scan_first + lengths[-1] - 1], context, "invalid single-scan range")
            else:
                require(lengths[0] > 0 and all(total % length == 0 for length in lengths) and
                        config["mixed_scan_ids_inclusive"] == [scan_first, scan_first + total - 1],
                        context, "invalid mixed lengths or scan range")
            expected.update((scenario, capacity, length, policy)
                            for length in lengths for policy in POLICIES)
    require(configs, "metadata.json", "no configurations")
    return configs, expected, hot_size, precision


def parse_row(row, key, context, config, hot_size, precision):
    scenario, capacity, length, policy = key
    require(read_integer(row, "hot_set_pages", context) == hot_size, context, "wrong hot set size")
    scan = read_integer(row, "scan_requests", context)
    hot = read_integer(row, "hot_requests", context)
    hits = read_integer(row, "hits", context)
    misses = read_integer(row, "misses", context)
    hot_hits = read_integer(row, "hot_hits", context)
    retained = read_integer(row, "retained_hot_pages", context, optional=True)
    require(hits + misses == scan + hot, context, "hits + misses differs from request count")
    require(hot_hits <= hot and hits == hot_hits, context,
            "invalid hot hit count or hit on a new scan ID")
    overall_rate = read_rate(row["hit_rate"], hits, scan + hot, precision, context + ", hit_rate")
    hot_rate = read_rate(row["hot_hit_rate"], hot_hits, hot, precision, context + ", hot_hit_rate")
    parameters = tuple(read_integer(row, field, context, optional=True)
                       for field in ("twoq_in_target", "twoq_history_capacity"))
    expected_parameters = ((config["twoq_in_target"], config["twoq_history_capacity"])
                           if policy == "2q" else (None, None))
    require(parameters == expected_parameters, context, "queue parameters disagree with policy or metadata")
    if scenario == "single_scan":
        require((scan, hot) == (length, 0), context, "wrong single-scan request counts")
        require(retained is not None and retained <= hot_size, context, "invalid retained page count")
        read_rate(row["retained_hot_rate"], retained, hot_size, precision, context + ", retained_hot_rate")
        if length == 0:
            require(retained == hot_size, context, "control did not retain the full warm hot set")
        if policy == "lru":
            expected = max(0, min(hot_size, capacity - length))
            require(retained == expected, context,
                    f"LRU retained {retained}, but the warmup and scan imply {expected}")
    else:
        total = config["mixed_requests_per_type"]
        require((scan, hot) == (total, total), context, "mixed request counts disagree with metadata")
        require(retained is None and row["retained_hot_rate"] == "", context,
                "retention fields must be empty in mixed runs")
    return Measurement(retained, overall_rate, hot_rate)


def load_results(directory):
    try:
        with (directory / "metadata.json").open(encoding="utf-8") as source:
            metadata = json.load(source)
        configs, expected, hot_size, precision = expected_grid(metadata)
    except json.JSONDecodeError as error:
        raise ValueError(f"metadata.json:{error.lineno}: {error.msg}") from error
    except KeyError as error:
        raise ValueError(f"metadata.json: missing field {error}") from error
    except TypeError as error:
        raise ValueError(f"metadata.json: invalid field type ({error})") from error
    rows = {}
    with (directory / "metrics.csv").open(encoding="utf-8", newline="") as source:
        reader = csv.DictReader(source, strict=True)
        require(tuple(reader.fieldnames or ()) == COLUMNS, "metrics.csv", "unexpected column header")
        for row in reader:
            context = f"metrics.csv:{reader.line_num}"
            require(None not in row and all(value is not None for value in row.values()),
                    context, "incorrect number of fields")
            capacity = read_integer(row, "capacity_pages", context)
            length = read_integer(row, "scan_block_pages", context)
            key = (row["scenario"], capacity, length, row["policy"])
            context += f" {key}"
            require(key in expected, context, "configuration is absent from metadata")
            require(key not in rows, context, "duplicate row")
            rows[key] = parse_row(row, key, context, configs[capacity], hot_size, precision)
    missing = expected - rows.keys()
    require(not missing, "metrics.csv", f"missing measurements: {sorted(missing)}")
    series = {
        scenario: {
            capacity: [
                Pair(length, rows[scenario, capacity, length, "lru"], rows[scenario, capacity, length, "2q"])
                for length in configs[capacity][length_key]
            ]
            for capacity in sorted(configs)
        }
        for scenario, length_key in (("single_scan", "single_scan_lengths"), ("mixed", "mixed_block_lengths"))
    }
    return metadata, configs, hot_size, series
