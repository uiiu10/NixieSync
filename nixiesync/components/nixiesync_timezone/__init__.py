"""Build local-time transitions and cron masks for the entire RTC range."""

from datetime import UTC, datetime
from importlib.resources import files
from io import BytesIO
from json import dumps
from zoneinfo import ZoneInfo

import esphome.codegen as cg
import esphome.config_validation as cv
from esphome.components.time import CRON_KEYS, validate_cron_raw
from esphome.const import CONF_CRON, CONF_SECONDS
from esphome.cpp_generator import add_global_after_includes


def validate_sync_cron(value):
    fields = validate_cron_raw(" ".join(cv.string_strict(value).upper().split()))
    if fields[CONF_SECONDS] == [60]:
        raise cv.Invalid("The clock's seconds run from 0 to 59. Check sync_cron in nix6.yaml.")
    return fields


CONFIG_SCHEMA = cv.Schema({cv.Required(CONF_CRON): validate_sync_cron})


def clock_periods(zone):
    def rule_at(timestamp):
        local = datetime.fromtimestamp(timestamp, zone)
        return int(local.utcoffset().total_seconds()), local.tzname()

    # Track the named zone through 2099, including both sides of the date line.
    # In the supported years changes are more than a week apart. Locate the
    # first affected second of each change without assuming hour-sized steps.
    first = int(datetime(2019, 12, 31, tzinfo=UTC).timestamp())
    last = int(datetime(2100, 1, 2, tzinfo=UTC).timestamp())
    previous = rule_at(first)
    periods = [(first, *previous)]
    step = 7 * 86400
    for start in range(first, last, step):
        end = min(start + step, last)
        current = rule_at(end)
        if current == previous:
            continue
        low, high = start, end
        while high - low > 1:
            mid = (low + high) // 2
            if rule_at(mid) == previous:
                low = mid
            else:
                high = mid
        periods.append((high, *current))
        previous = current
    return tuple(periods)


def calendars():
    # Keep aliases returned by older browsers, deduplicate files and share
    # identical future rules. Only the chosen IANA name goes into preferences.
    data = files("tzdata.zoneinfo")
    rules = {}
    series = {}
    entries = []
    for name in sorted(files("tzdata").joinpath("zones").read_text().splitlines()):
        source = data.joinpath(*name.split("/")).read_bytes()
        if source not in rules:
            rules[source] = clock_periods(ZoneInfo.from_file(BytesIO(source), key=name))
        periods = rules[source]
        offset = series.setdefault(periods, len(series))
        entries.append((name, offset, len(periods)))
    return series, entries


async def to_code(config):
    series, entries = calendars()
    lines = []
    for periods, number in series.items():
        lines.append(f"static const nixiesync::ZonePeriod clock_rules_{number}[] = {{")
        for start, offset, abbr in periods:
            lines.append(f"  {{{start}U, {offset}, {dumps(abbr)}}},")
        lines.append("};")
    lines.append("const nixiesync::ZoneEntry nixiesync::zones[] = {")
    for name, number, count in entries:
        lines.append(f"  {{{dumps(name)}, clock_rules_{number}, {count}}},")
    lines.append("};")
    lines.append(f"const size_t nixiesync::zone_count = {len(entries)};")
    fields = config[CONF_CRON]
    masks = cg.ArrayInitializer(*(sum(1 << n for n in fields[key]) for key in CRON_KEYS))
    lines.append(f"const nixiesync::SyncCron nixiesync::sync_cron = {masks};")
    add_global_after_includes(cg.RawStatement("\n".join(lines)))
