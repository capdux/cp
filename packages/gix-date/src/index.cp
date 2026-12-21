// Source: crates.io/gix-date@0.19.0 (https://github.com/GitoxideLabs/gitoxide, MIT OR Apache-2.0) | Upstream LOC: 1903 -> CP LOC: 2006 (105.4%)
const std = @import("std");
import { CivilDate, DateError, ZonedDateTime, parseRfc2822Relaxed, parseSignedI64, strptimeRelaxed } from "./civil.cp";
import { DEFAULT, GITOXIDE, ISO8601, ISO8601_STRICT, Time } from "./time.cp";
import { ParseTimeResult, parseRaw } from "./parse_raw.cp";
import { normalizeNamedTimezone, parseGitDateFormat } from "./parse_git.cp";
import { parseRelative } from "./parse_relative.cp";

export {
    DateErrorKind, DateError, WEEKDAY_ABBR, WEEKDAY_NAMES_PLURAL, MONTH_ABBR, MONTH_NAMES,
    MIN_OFFSET_SECONDS, MAX_OFFSET_SECONDS, isLeapYear, daysInMonth, daysFromCivil,
    CivilDate, CivilTime, CivilDateTime, ZonedDateTime, eqIgnoreAsciiCase,
    parseFixedDigitsI32, parseUnsignedI64, parseSignedI64, parseRfc2822Relaxed, strptimeRelaxed,
} from "./civil.cp";

export {
    SecondsSinceUnixEpoch, OffsetInSeconds, TIME_BUF_CAPACITY, CustomFormat, Format,
    SHORT, RFC2822, GIT_RFC2822, ISO8601, ISO8601_STRICT, UNIX, RAW, GITOXIDE, DEFAULT,
    TimeBuf, Time, countPositiveDigits,
} from "./time.cp";

export { Sign, ParseTimeResult, parseRaw, parseHeader, parseFromStr } from "./parse_raw.cp";

export {
    parseMeridian, namedTimezoneHours, normalizeNamedTimezone, monthName, weekdayPrefixIndex,
    parseGitDateFormat, parseTextualDate, parseTextualOffset, parseNumericDate,
    parseCompactIso8601, parseFlexibleIso8601, splitTimeAndOffset, parseFlexibleOffset,
} from "./parse_git.cp";

export { RelativeParseResult, Clock, RelativeUnit, parseRelative, parseNamed, countWord } from "./parse_relative.cp";

pub fn parse(allocator: std.mem.Allocator, input: []const u8, now: ZonedDateTime?): ParseTimeResult {
    const trimmed = std.mem.trim(u8, input, " \t\r\n");
    const normalized_opt = normalizeNamedTimezone(allocator, trimmed);
    defer if (norm := normalized_opt) unsafe { allocator.free(norm); }
    const absolute_input: []const u8 = normalized_opt ?? trimmed;

    if (trimmed.len > 0 && trimmed[0] == '@') {
        const rest = trimmed[1..trimmed.len];
        if (val := parseRaw(rest)) return ParseTimeResult.ok(val);
        if (seconds := parseSignedI64(rest)) return ParseTimeResult.ok(Time.new(seconds, 0));
    }

    if (date := CivilDate.parseShort(trimmed)) {
        const zdt_opt: ZonedDateTime? = if (n := now)
            date.at(n.time().hour, n.time().minute, n.time().second, n.time().nanosecond).toZonedDateTime(n.offsetSeconds())
        else
            date.at(0, 0, 0, 0).toZonedDateTime(0);
        const zdt = zdt_opt ?? return ParseTimeResult.fail(DateError.validationWithInput("Timezone conversion failed", input));
        return ParseTimeResult.ok(Time.new(zdt.timestampSeconds(), zdt.offsetSeconds()));
    }

    if (val := parseRfc2822Relaxed(absolute_input)) return ParseTimeResult.ok(Time.new(val.timestampSeconds(), val.offsetSeconds()));
    if (val := strptimeRelaxed(ISO8601.pattern, absolute_input)) return ParseTimeResult.ok(Time.new(val.timestampSeconds(), val.offsetSeconds()));
    if (val := strptimeRelaxed(ISO8601_STRICT.pattern, absolute_input)) return ParseTimeResult.ok(Time.new(val.timestampSeconds(), val.offsetSeconds()));
    if (val := strptimeRelaxed(GITOXIDE.pattern, absolute_input)) return ParseTimeResult.ok(Time.new(val.timestampSeconds(), val.offsetSeconds()));
    if (val := strptimeRelaxed(DEFAULT.pattern, absolute_input)) return ParseTimeResult.ok(Time.new(val.timestampSeconds(), val.offsetSeconds()));

    if (val := parseSignedI64(trimmed)) {
        if (val >= 100_000_000) return ParseTimeResult.ok(Time.new(val, 0));
    }
    if (val := parseGitDateFormat(absolute_input, now)) return ParseTimeResult.ok(val);
    if (val := parseRaw(trimmed)) return ParseTimeResult.ok(val);

    const rel = parseRelative(trimmed, now);
    if (rel.matched) {
        if (zdt := rel.value) return ParseTimeResult.ok(Time.new(zdt.timestampSeconds(), zdt.offsetSeconds()));
        return ParseTimeResult.fail(rel.err ?? DateError.validationWithInput("Relative date error", input));
    }
    return ParseTimeResult.fail(DateError.validationWithInput("Unknown date format", input));
}
