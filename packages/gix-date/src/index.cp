// Source: crates.io/gix-date@0.19.0 (https://github.com/GitoxideLabs/gitoxide, MIT OR Apache-2.0) | Upstream LOC: 1903 -> CP LOC: 2832 (148.8%)
//
// Date and time parsing similar to what git can do.
// 1:1 port of `crates.io/gix-date@0.19.0`.
//
// Modules:
// - `civil`: Checked civil calendar, `ZonedDateTime`, `strftime`, `strptimeRelaxed`, `parseRfc2822Relaxed`
// - `time`: `Time`, `Format`, `CustomFormat`, `TimeBuf`, format constants (`SHORT`, `RFC2822`, `GIT_RFC2822`, `ISO8601`, `ISO8601_STRICT`, `UNIX`, `RAW`, `GITOXIDE`, `DEFAULT`)
// - `parse_raw`: `parseRaw`, `parseHeader`, `parseFromStr`, `Sign`
// - `parse_git`: `normalizeNamedTimezone`, `namedTimezoneHours`, `monthName`, `parseGitDateFormat`
// - `parse_relative`: `parseRelative`, `parseNamed`, `Clock`, `RelativeUnit`

const std = @import("std");

import {
    CivilDate,
    DateError,
    ZonedDateTime,
    parseRfc2822Relaxed,
    parseSignedI64,
    strptimeRelaxed,
} from "./civil.cp";

import {
    DEFAULT,
    GITOXIDE,
    ISO8601,
    ISO8601_STRICT,
    Time,
} from "./time.cp";

import {
    ParseTimeResult,
    parseRaw,
} from "./parse_raw.cp";

import {
    normalizeNamedTimezone,
    parseGitDateFormat,
} from "./parse_git.cp";

import {
    parseRelative,
} from "./parse_relative.cp";

export {
    DateErrorKind,
    DateError,
    WEEKDAY_ABBR,
    WEEKDAY_NAMES_PLURAL,
    MONTH_ABBR,
    MONTH_NAMES,
    MIN_OFFSET_SECONDS,
    MAX_OFFSET_SECONDS,
    isLeapYear,
    daysInMonth,
    daysFromCivil,
    CivilDate,
    CivilTime,
    CivilDateTime,
    ZonedDateTime,
    eqIgnoreAsciiCase,
    parseFixedDigitsI32,
    parseUnsignedI64,
    parseSignedI64,
    parseRfc2822Relaxed,
    strptimeRelaxed,
} from "./civil.cp";

export {
    SecondsSinceUnixEpoch,
    OffsetInSeconds,
    TIME_BUF_CAPACITY,
    CustomFormat,
    Format,
    SHORT,
    RFC2822,
    GIT_RFC2822,
    ISO8601,
    ISO8601_STRICT,
    UNIX,
    RAW,
    GITOXIDE,
    DEFAULT,
    TimeBuf,
    Time,
    countPositiveDigits,
} from "./time.cp";

export {
    Sign,
    ParseTimeResult,
    parseRaw,
    parseHeader,
    parseFromStr,
} from "./parse_raw.cp";

export {
    parseMeridian,
    namedTimezoneHours,
    normalizeNamedTimezone,
    monthName,
    weekdayPrefixIndex,
    parseGitDateFormat,
    parseTextualDate,
    parseTextualOffset,
    parseNumericDate,
    parseCompactIso8601,
    parseFlexibleIso8601,
    splitTimeAndOffset,
    parseFlexibleOffset,
} from "./parse_git.cp";

export {
    RelativeParseResult,
    Clock,
    RelativeUnit,
    parseRelative,
    parseNamed,
    countWord,
} from "./parse_relative.cp";

/// Parse `input` as a Git-style date, preferring checked calendar semantics over known Git bugs.
///
/// Supports:
/// 1. SHORT (`2018-12-24`)
/// 2. RFC2822 & GIT_RFC2822 (`Thu, 18 Aug 2022 12:45:06 +0800`)
/// 3. ISO8601 & ISO8601_STRICT (`2022-08-17 22:04:58 +0200`, `2022-08-17T21:43:13+08:00`)
/// 4. GITOXIDE & DEFAULT (`Thu Sep 04 2022 10:45:06 -0400`, `Thu Sep 4 10:45:06 2022 -0400`)
/// 5. UNIX Timestamp (`123456789`, `@0`, `@-1000`, `@1745582210 +0200`)
/// 6. Commit Header Raw Format (`1745582210 +0200`)
/// 7. Flexible Git dates (textual, numeric slash/dot, compact ISO8601, named timezones)
/// 8. Relative dates (`2 minutes ago`, `last Friday`, `noon yesterday`, `today`, `never`)
pub fn parse(allocator: std.mem.Allocator, input: []const u8, now: ZonedDateTime?): ParseTimeResult {
    const original_input = input;
    const trimmed = std.mem.trim(u8, input, " \t\r\n");

    const normalized_opt = normalizeNamedTimezone(allocator, trimmed);
    defer if (norm := normalized_opt) allocator.free(norm);
    const absolute_input: []const u8 = normalized_opt ?? trimmed;

    // Leading `@` explicitly names epoch seconds or raw timestamp.
    if (trimmed.len > 0 && trimmed[0] == '@') {
        const rest = trimmed[1..trimmed.len];
        if (val := parseRaw(rest)) {
            return ParseTimeResult.ok(val);
        }
        if (seconds := parseSignedI64(rest)) {
            return ParseTimeResult.ok(Time.new(seconds, 0));
        }
    }

    // 1. SHORT format (YYYY-MM-DD)
    if (date := CivilDate.parseShort(trimmed)) {
        let zdt_opt: ZonedDateTime? = null;
        if (n := now) {
            const clk = n.time();
            zdt_opt = date.at(clk.hour, clk.minute, clk.second, clk.nanosecond).toZonedDateTime(n.offsetSeconds());
        } else {
            zdt_opt = date.at(0, 0, 0, 0).toZonedDateTime(0);
        }
        const zdt = zdt_opt ?? return ParseTimeResult.fail(
            DateError.validationWithInput("Timezone conversion failed", original_input),
        );
        return ParseTimeResult.ok(Time.new(zdt.timestampSeconds(), zdt.offsetSeconds()));
    }

    // 2. RFC2822
    if (val := parseRfc2822Relaxed(absolute_input)) {
        return ParseTimeResult.ok(Time.new(val.timestampSeconds(), val.offsetSeconds()));
    }

    // 3. ISO8601 / ISO8601_STRICT / GITOXIDE / DEFAULT
    if (val := strptimeRelaxed(ISO8601.pattern, absolute_input)) {
        return ParseTimeResult.ok(Time.new(val.timestampSeconds(), val.offsetSeconds()));
    }
    if (val := strptimeRelaxed(ISO8601_STRICT.pattern, absolute_input)) {
        return ParseTimeResult.ok(Time.new(val.timestampSeconds(), val.offsetSeconds()));
    }
    if (val := strptimeRelaxed(GITOXIDE.pattern, absolute_input)) {
        return ParseTimeResult.ok(Time.new(val.timestampSeconds(), val.offsetSeconds()));
    }
    if (val := strptimeRelaxed(DEFAULT.pattern, absolute_input)) {
        return ParseTimeResult.ok(Time.new(val.timestampSeconds(), val.offsetSeconds()));
    }

    // 4. Bare Unix timestamp >= 100_000_000
    if (val := parseSignedI64(trimmed)) {
        if (val >= 100_000_000) {
            return ParseTimeResult.ok(Time.new(val, 0));
        }
    }

    // 5. Flexible Git formats
    if (val := parseGitDateFormat(absolute_input, now)) {
        return ParseTimeResult.ok(val);
    }

    // 6. Strict raw commit header format
    if (val := parseRaw(trimmed)) {
        return ParseTimeResult.ok(val);
    }

    // 7. Relative dates
    const rel = parseRelative(trimmed, now);
    if (rel.matched) {
        if (zdt := rel.value) {
            return ParseTimeResult.ok(Time.new(zdt.timestampSeconds(), zdt.offsetSeconds()));
        }
        return ParseTimeResult.fail(rel.err ?? DateError.validationWithInput("Relative date error", original_input));
    }

    return ParseTimeResult.fail(DateError.validationWithInput("Unknown date format", original_input));
}
