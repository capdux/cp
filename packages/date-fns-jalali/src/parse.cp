// Jalali date/time parser engine (`parse`, `parseISO`, `parseJSON`, `fromUnixTime`, `isMatch`).
// Ported from date-fns-jalali@4.4.0-2 (parse.js, parse/_lib/parsers/*, parseISO.js, parseJSON.js,
// fromUnixTime.js, isMatch.js).

const std = @import("std");
import { isDigit, isAlpha, isSpace } from "cap:ascii";
import {
    DateTime,
    WeekOptions,
    LocaleCode,
    FullJalaliParts,
    DateFnsError,
    millisecondsInSecond,
    isValid,
    invalidDate,
    toDate,
    fromJalaliWithOffset,
    fromGregorian,
    fromEpochMs,
    fromEpochMsWithOffset,
    decomposeJalali,
    isValidJalaaliDate,
    jalaaliMonthLength,
    gregorianMonthLength,
    j2d,
    g2d,
    jdnAndTimeToEpochMs,
    resolveLocale,
    trimAsciiSpace,
} from "./core.cp";
import {
    setWeek,
    setISOWeek,
    setDay,
    setISODay,
    setDayOfYear,
    setQuarter,
} from "./setters.cp";
import {
    LocaleWidth,
    matchMonth,
    matchDay,
    matchEra,
    matchDayPeriodAmPm,
    matchQuarter,
    fromPersianDigits,
} from "./locale.cp";

// ============================================================================
// Parse Options & Internal Accumulator
// ============================================================================

/// Options for `parse(date_str, format_str, reference_date, options)` and `isMatch`.
pub struct ParseOptions {
    pub locale: LocaleCode? = null,
    pub week_starts_on: i32? = null,
    pub first_week_contains_date: i32? = null,
}

/// Intermediate parsed fields accumulated during token-by-token parsing.
struct ParsedFields {
    era: i32? = null,
    year: i32? = null,
    month: i32? = null, // 0-based (0..11)
    day: i32? = null,   // 1-based (1..31)
    day_of_year: i32? = null,
    quarter: i32? = null,
    week: i32? = null,
    iso_week: i32? = null,
    weekday: i32? = null,
    iso_day: i32? = null,
    hours: i32? = null,
    hours12: i32? = null,
    is_pm: bool? = null,
    minutes: i32? = null,
    seconds: i32? = null,
    milliseconds: i32? = null,
    tz_offset_min: i32? = null,
    unix_sec: i64? = null,
    unix_ms: i64? = null,
}

/// Numeric parse result returning parsed value and bytes consumed.
struct NumMatch {
    value: i64 = 0,
    consumed: usize = 0,
}

/// Reads between `min_digits` and `max_digits` ASCII digits at `input[0..]`.
fn parseDigits(input: []const u8, min_digits: usize, max_digits: usize): NumMatch? {
    let i: usize = 0;
    let val: i64 = 0;
    while (i < input.len && i < max_digits && isDigit(input[i])) : (i += 1) {
        val = val * 10 + @as(i64, input[i] - '0');
    }
    if (i < min_digits) return null;
    return NumMatch{ .value = val, .consumed = i };
}

/// Reads an optional sign followed by digits.
fn parseSignedDigits(input: []const u8, min_digits: usize, max_digits: usize): NumMatch? {
    if (input.len == 0) return null;
    let neg = false;
    let start: usize = 0;
    if (input[0] == '-') {
        neg = true;
        start = 1;
    } else if (input[0] == '+') {
        start = 1;
    }
    const nm = parseDigits(input[start..], min_digits, max_digits) ?? return null;
    return NumMatch{
        .value = if (neg) -nm.value else nm.value,
        .consumed = start + nm.consumed,
    };
}

/// Consumes an optional ordinal suffix (`-ام`, `st`, `nd`, `rd`, `th`) after a number.
fn consumeOrdinalSuffix(input: []const u8, locale: LocaleCode): usize {
    if (locale == LocaleCode.FaIR) {
        const fa_suf = "-ام";
        if (input.len >= fa_suf.len && std.mem.eql(u8, input[0..fa_suf.len], fa_suf)) {
            return fa_suf.len;
        }
        return 0;
    }
    if (input.len >= 2) {
        const a = input[0] | 0x20;
        const b = input[1] | 0x20;
        if ((a == 's' && b == 't') || (a == 'n' && b == 'd') || (a == 'r' && b == 'd') || (a == 't' && b == 'h')) {
            return 2;
        }
    }
    return 0;
}

/// Parses an ISO 8601 timezone offset (`Z`, `+HH:mm`, `-HHmm`, `+HH`) at the start of `input`.
fn parseTimezoneOffset(input: []const u8): NumMatch? {
    if (input.len == 0) return null;
    if (input[0] == 'Z' || input[0] == 'z') {
        return NumMatch{ .value = 0, .consumed = 1 };
    }
    if (input[0] != '+' && input[0] != '-') return null;
    const sign: i64 = if (input[0] == '-') -1 else 1;
    const hh = parseDigits(input[1..], 2, 2) ?? return null;
    if (hh.value > 23) return null;
    let pos: usize = 1 + hh.consumed;
    let mm_val: i64 = 0;
    if (pos < input.len && input[pos] == ':') {
        const mm = parseDigits(input[pos + 1 ..], 2, 2) ?? return null;
        if (mm.value > 59) return null;
        mm_val = mm.value;
        pos += 1 + mm.consumed;
    } else if (pos + 2 <= input.len && isDigit(input[pos]) && isDigit(input[pos + 1])) {
        const mm = parseDigits(input[pos..], 2, 2) ?? return null;
        if (mm.value > 59) return null;
        mm_val = mm.value;
        pos += mm.consumed;
    }
    return NumMatch{
        .value = sign * (hh.value * 60 + mm_val),
        .consumed = pos,
    };
}

/// Parses a single UTS #35 token from `input` into `fields`, returning bytes consumed or `null` on mismatch.
fn parseSingleToken(
    input: []const u8,
    token: []const u8,
    fields: *ParsedFields,
    ref_year: i32,
    locale: LocaleCode,
): usize? {
    if (token.len == 0) return 0;
    const ch = token[0];
    const len = token.len;

    // Ordinal tokens (e.g., do, Mo, yo, Qo, wo, Io, Do, Ho, ho, mo, so)
    if (len == 2 && token[1] == 'o') {
        const nm = parseDigits(input, 1, 4) ?? return null;
        const suf_len = consumeOrdinalSuffix(input[nm.consumed..], locale);
        const v = @as(i32, @intCast(nm.value));
        switch (ch) {
            'y' => fields.year = v,
            'M', 'L' => {
                if (v < 1 || v > 12) return null;
                fields.month = v - 1;
            },
            'd' => {
                if (v < 1 || v > 31) return null;
                fields.day = v;
            },
            'D' => {
                if (v < 1 || v > 366) return null;
                fields.day_of_year = v;
            },
            'Q', 'q' => {
                if (v < 1 || v > 4) return null;
                fields.quarter = v;
            },
            'w' => {
                if (v < 1 || v > 53) return null;
                fields.week = v;
            },
            'I' => {
                if (v < 1 || v > 53) return null;
                fields.iso_week = v;
            },
            'H' => {
                if (v < 0 || v > 23) return null;
                fields.hours = v;
            },
            'h' => {
                if (v < 1 || v > 12) return null;
                fields.hours12 = v;
            },
            'm' => {
                if (v < 0 || v > 59) return null;
                fields.minutes = v;
            },
            's' => {
                if (v < 0 || v > 59) return null;
                fields.seconds = v;
            },
            else => return null,
        }
        return nm.consumed + suf_len;
    }

    switch (ch) {
        // Era: G..GGGGG
        'G' => {
            const m = matchEra(locale, input) ?? return null;
            fields.era = m.value;
            return m.consumed;
        },

        // Jalali Year: y, yy, yyy, yyyy (and u, Y, R)
        'y', 'u', 'Y', 'R' => {
            if (len == 2) {
                const nm = parseDigits(input, 2, 2) ?? return null;
                const century = @divFloor(ref_year, 100) * 100;
                fields.year = century + @as(i32, @intCast(nm.value));
                return nm.consumed;
            } else if (len == 1) {
                const nm = parseSignedDigits(input, 1, 6) ?? return null;
                fields.year = @as(i32, @intCast(nm.value));
                return nm.consumed;
            } else {
                const nm = parseSignedDigits(input, len, len) ?? return null;
                fields.year = @as(i32, @intCast(nm.value));
                return nm.consumed;
            }
        },

        // Quarter: Q..QQQQQ, q..qqqqq
        'Q', 'q' => {
            if (len <= 2) {
                const nm = parseDigits(input, 1, len) ?? return null;
                if (nm.value < 1 || nm.value > 4) return null;
                fields.quarter = @as(i32, @intCast(nm.value));
                return nm.consumed;
            }
            const m = matchQuarter(locale, input) ?? return null;
            fields.quarter = m.value;
            return m.consumed;
        },

        // Jalali Month: M..MMMMM, L..LLLLL
        'M', 'L' => {
            if (len == 1) {
                const nm = parseDigits(input, 1, 2) ?? return null;
                if (nm.value < 1 || nm.value > 12) return null;
                fields.month = @as(i32, @intCast(nm.value - 1));
                return nm.consumed;
            } else if (len == 2) {
                const nm = parseDigits(input, 2, 2) ?? return null;
                if (nm.value < 1 || nm.value > 12) return null;
                fields.month = @as(i32, @intCast(nm.value - 1));
                return nm.consumed;
            } else {
                const width = if (len == 3) LocaleWidth.Abbreviated
                    else if (len == 4) LocaleWidth.Wide
                    else LocaleWidth.Narrow;
                const m = matchMonth(locale, input, width) ?? return null;
                fields.month = m.value;
                return m.consumed;
            }
        },

        // Day of month: d, dd
        'd' => {
            const nm = if (len == 1)
                parseDigits(input, 1, 2) ?? return null
            else
                parseDigits(input, 2, 2) ?? return null;
            if (nm.value < 1 || nm.value > 31) return null;
            fields.day = @as(i32, @intCast(nm.value));
            return nm.consumed;
        },

        // Day of year: D, DD, DDD
        'D' => {
            const nm = if (len == 1)
                parseDigits(input, 1, 3) ?? return null
            else
                parseDigits(input, len, len) ?? return null;
            if (nm.value < 1 || nm.value > 366) return null;
            fields.day_of_year = @as(i32, @intCast(nm.value));
            return nm.consumed;
        },

        // Weekday name: E..EEEEEE
        'E' => {
            const width = if (len <= 3) LocaleWidth.Abbreviated
                else if (len == 4) LocaleWidth.Wide
                else if (len == 5) LocaleWidth.Narrow
                else LocaleWidth.Short;
            const m = matchDay(locale, input, width) ?? return null;
            fields.weekday = m.value;
            return m.consumed;
        },

        // Local day of week: e..eeeeee, c..cccccc
        'e', 'c' => {
            if (len <= 2) {
                const nm = parseDigits(input, 1, len) ?? return null;
                if (nm.value < 1 || nm.value > 7) return null;
                fields.weekday = @as(i32, @intCast(nm.value - 1));
                return nm.consumed;
            }
            const width = if (len == 3) LocaleWidth.Abbreviated
                else if (len == 4) LocaleWidth.Wide
                else if (len == 5) LocaleWidth.Narrow
                else LocaleWidth.Short;
            const m = matchDay(locale, input, width) ?? return null;
            fields.weekday = m.value;
            return m.consumed;
        },

        // ISO day of week: i..iiiiii
        'i' => {
            if (len <= 2) {
                const nm = parseDigits(input, 1, len) ?? return null;
                if (nm.value < 1 || nm.value > 7) return null;
                fields.iso_day = @as(i32, @intCast(nm.value));
                return nm.consumed;
            }
            const width = if (len == 3) LocaleWidth.Abbreviated
                else if (len == 4) LocaleWidth.Wide
                else if (len == 5) LocaleWidth.Narrow
                else LocaleWidth.Short;
            const m = matchDay(locale, input, width) ?? return null;
            fields.iso_day = if (m.value == 0) 7 else m.value;
            return m.consumed;
        },

        // Local week: w, ww
        'w' => {
            const nm = if (len == 1)
                parseDigits(input, 1, 2) ?? return null
            else
                parseDigits(input, 2, 2) ?? return null;
            if (nm.value < 1 || nm.value > 53) return null;
            fields.week = @as(i32, @intCast(nm.value));
            return nm.consumed;
        },

        // ISO week: I, II
        'I' => {
            const nm = if (len == 1)
                parseDigits(input, 1, 2) ?? return null
            else
                parseDigits(input, 2, 2) ?? return null;
            if (nm.value < 1 || nm.value > 53) return null;
            fields.iso_week = @as(i32, @intCast(nm.value));
            return nm.consumed;
        },

        // AM/PM: a..aaaaa
        'a', 'b', 'B' => {
            const m = matchDayPeriodAmPm(locale, input) ?? return null;
            fields.is_pm = (m.value == 1);
            return m.consumed;
        },

        // Hour [0..23]: H, HH
        'H' => {
            const nm = if (len == 1)
                parseDigits(input, 1, 2) ?? return null
            else
                parseDigits(input, 2, 2) ?? return null;
            if (nm.value < 0 || nm.value > 23) return null;
            fields.hours = @as(i32, @intCast(nm.value));
            return nm.consumed;
        },

        // Hour [1..12]: h, hh
        'h' => {
            const nm = if (len == 1)
                parseDigits(input, 1, 2) ?? return null
            else
                parseDigits(input, 2, 2) ?? return null;
            if (nm.value < 1 || nm.value > 12) return null;
            fields.hours12 = @as(i32, @intCast(nm.value));
            return nm.consumed;
        },

        // Hour [0..11]: K, KK
        'K' => {
            const nm = if (len == 1)
                parseDigits(input, 1, 2) ?? return null
            else
                parseDigits(input, 2, 2) ?? return null;
            if (nm.value < 0 || nm.value > 11) return null;
            fields.hours12 = if (nm.value == 0) 12 else @as(i32, @intCast(nm.value));
            return nm.consumed;
        },

        // Hour [1..24]: k, kk
        'k' => {
            const nm = if (len == 1)
                parseDigits(input, 1, 2) ?? return null
            else
                parseDigits(input, 2, 2) ?? return null;
            if (nm.value < 1 || nm.value > 24) return null;
            fields.hours = if (nm.value == 24) 0 else @as(i32, @intCast(nm.value));
            return nm.consumed;
        },

        // Minute: m, mm
        'm' => {
            const nm = if (len == 1)
                parseDigits(input, 1, 2) ?? return null
            else
                parseDigits(input, 2, 2) ?? return null;
            if (nm.value < 0 || nm.value > 59) return null;
            fields.minutes = @as(i32, @intCast(nm.value));
            return nm.consumed;
        },

        // Second: s, ss
        's' => {
            const nm = if (len == 1)
                parseDigits(input, 1, 2) ?? return null
            else
                parseDigits(input, 2, 2) ?? return null;
            if (nm.value < 0 || nm.value > 59) return null;
            fields.seconds = @as(i32, @intCast(nm.value));
            return nm.consumed;
        },

        // Fractional seconds: S, SS, SSS
        'S' => {
            const nm = parseDigits(input, len, len) ?? return null;
            let ms: i64 = nm.value;
            if (len == 1) {
                ms = nm.value * 100;
            } else if (len == 2) {
                ms = nm.value * 10;
            }
            fields.milliseconds = @as(i32, @intCast(ms));
            return nm.consumed;
        },

        // Timezone: X..XXXXX, x..xxxxx
        'X', 'x' => {
            const nm = parseTimezoneOffset(input) ?? return null;
            fields.tz_offset_min = @as(i32, @intCast(nm.value));
            return nm.consumed;
        },

        // Unix seconds timestamp: t
        't' => {
            const nm = parseSignedDigits(input, 1, 15) ?? return null;
            fields.unix_sec = nm.value;
            return nm.consumed;
        },

        // Unix milliseconds timestamp: T
        'T' => {
            const nm = parseSignedDigits(input, 1, 18) ?? return null;
            fields.unix_ms = nm.value;
            return nm.consumed;
        },

        else => return null,
    }
}

// ============================================================================
// Primary `parse` and `isMatch` Functions
// ============================================================================

/// Parses a Jalali date string according to `format_str`, filling unspecified components from `reference_date`.
/// Automatically normalizes Persian (`۰-۹`) and Arabic-Indic (`٠-٩`) digits before token matching.
/// Returns an invalid `DateTime` if the input does not match the format or represents a nonexistent Jalali date
/// (e.g., `1402/12/30` in a non-leap year).
/// Matches `date-fns-jalali/parse.js`.
pub fn parse(
    allocator: std.mem.Allocator,
    date_str: []const u8,
    format_str: []const u8,
    reference_date: DateTime,
    options: ParseOptions?,
): DateTime! {
    if (!isValid(reference_date)) return invalidDate();
    const opts = options ?? ParseOptions{};
    const locale = resolveLocale(opts.locale);

    const normalized = try fromPersianDigits(allocator, date_str);
    defer { unsafe { allocator.free(normalized); } }

    const ref_parts = decomposeJalali(reference_date);
    let fields = ParsedFields{};

    let s_pos: usize = 0;
    let f_pos: usize = 0;

    while (f_pos < format_str.len) {
        const fch = format_str[f_pos];

        // Escaped literal '...' or ''
        if (fch == '\'') {
            f_pos += 1;
            if (f_pos < format_str.len && format_str[f_pos] == '\'') {
                if (s_pos >= normalized.len || normalized[s_pos] != '\'') return invalidDate();
                s_pos += 1;
                f_pos += 1;
                continue;
            }
            while (f_pos < format_str.len) {
                if (format_str[f_pos] == '\'') {
                    f_pos += 1;
                    if (f_pos < format_str.len && format_str[f_pos] == '\'') {
                        if (s_pos >= normalized.len || normalized[s_pos] != '\'') return invalidDate();
                        s_pos += 1;
                        f_pos += 1;
                        continue;
                    }
                    break;
                }
                if (s_pos >= normalized.len || normalized[s_pos] != format_str[f_pos]) return invalidDate();
                s_pos += 1;
                f_pos += 1;
            }
            continue;
        }

        if (isAlpha(fch)) {
            const start = f_pos;
            while (f_pos < format_str.len && format_str[f_pos] == fch) : (f_pos += 1) {}
            if (f_pos - start == 1 && f_pos < format_str.len && format_str[f_pos] == 'o') {
                f_pos += 1;
            }
            const token = format_str[start..f_pos];
            const consumed = parseSingleToken(normalized[s_pos..], token, &fields, ref_parts.year, locale) ?? return invalidDate();
            s_pos += consumed;
            continue;
        }

        // Literal character match
        if (s_pos >= normalized.len || normalized[s_pos] != fch) return invalidDate();
        s_pos += 1;
        f_pos += 1;
    }

    // Reject trailing unconsumed characters
    if (s_pos != normalized.len) return invalidDate();

    // Direct timestamp overrides
    if (ums := fields.unix_ms) {
        return fromEpochMsWithOffset(ums, fields.tz_offset_min ?? reference_date.tz_offset_min);
    }
    if (usec := fields.unix_sec) {
        return fromEpochMsWithOffset(usec * millisecondsInSecond, fields.tz_offset_min ?? reference_date.tz_offset_min);
    }

    // Resolve Jalali year/month/day
    let target_year = fields.year ?? ref_parts.year;
    if (e := fields.era) {
        if (e == 0 && target_year > 0) {
            target_year = 1 - target_year;
        }
    }

    const has_date_fields = fields.year != null || fields.month != null || fields.day != null ||
        fields.day_of_year != null || fields.quarter != null || fields.week != null || fields.iso_week != null;

    let target_month = fields.month ?? (if (fields.year != null && fields.day == null && fields.day_of_year == null) 0 else ref_parts.month);
    if (q := fields.quarter) {
        if (fields.month == null) {
            target_month = (q - 1) * 3;
        }
    }

    let target_day = fields.day ?? (if (fields.year != null || fields.month != null || fields.quarter != null) 1 else ref_parts.day);

    // Validate exact Jalali calendar date when explicit month/day were provided
    if (fields.day_of_year == null && !isValidJalaaliDate(target_year, target_month + 1, target_day)) {
        return invalidDate();
    }

    // Resolve hours
    let target_hours: i32 = if (has_date_fields) 0 else ref_parts.hours;
    if (h24 := fields.hours) {
        target_hours = h24;
    } else if (h12 := fields.hours12) {
        const pm = fields.is_pm ?? false;
        if (pm) {
            target_hours = if (h12 == 12) 12 else h12 + 12;
        } else {
            target_hours = if (h12 == 12) 0 else h12;
        }
    } else if (pm := fields.is_pm) {
        if (pm && target_hours < 12) target_hours += 12;
        if (!pm && target_hours >= 12) target_hours -= 12;
    }

    const has_time_fields = fields.hours != null || fields.hours12 != null || fields.minutes != null ||
        fields.seconds != null || fields.milliseconds != null;

    const target_minutes = fields.minutes ?? (if (has_date_fields || has_time_fields) 0 else ref_parts.minutes);
    const target_seconds = fields.seconds ?? (if (has_date_fields || has_time_fields) 0 else ref_parts.seconds);
    const target_ms = fields.milliseconds ?? (if (has_date_fields || has_time_fields) 0 else ref_parts.milliseconds);
    const target_tz = fields.tz_offset_min ?? reference_date.tz_offset_min;

    let result = fromJalaliWithOffset(
        target_year,
        target_month,
        target_day,
        target_hours,
        target_minutes,
        target_seconds,
        target_ms,
        target_tz,
    );

    if (doy := fields.day_of_year) {
        result = setDayOfYear(result, doy);
    }

    const week_opts = WeekOptions{
        .week_starts_on = opts.week_starts_on,
        .first_week_contains_date = opts.first_week_contains_date,
        .locale = locale,
    };
    if (w := fields.week) {
        result = setWeek(result, w, week_opts);
    }
    if (iw := fields.iso_week) {
        result = setISOWeek(result, iw);
    }
    if (wd := fields.weekday) {
        result = setDay(result, wd, week_opts);
    }
    if (id := fields.iso_day) {
        result = setISODay(result, id);
    }

    return result;
}

/// Returns `true` if `date_str` can be parsed strictly with `format_str` under `options`.
/// Matches `date-fns-jalali/isMatch.js`.
pub fn isMatch(
    allocator: std.mem.Allocator,
    date_str: []const u8,
    format_str: []const u8,
    options: ParseOptions?,
): bool! {
    const ref_dt = fromJalaliWithOffset(1400, 0, 1, 0, 0, 0, 0, 0);
    const parsed = try parse(allocator, date_str, format_str, ref_dt, options);
    return isValid(parsed);
}

// ============================================================================
// parseISO, parseJSON, fromUnixTime, parseJalaliString
// ============================================================================

/// Parses an ISO 8601 date/time string (Gregorian calendar, matching `date-fns-jalali/parseISO.js`).
/// Supports:
/// - Extended & basic dates: `YYYY-MM-DD`, `YYYYMMDD`, `YYYY-MM`, `YYYY`
/// - Date + time: `YYYY-MM-DDTHH:mm:ss`, `YYYY-MM-DD HH:mm:ss.SSS`
/// - Timezone suffixes: `Z`, `+HH:mm`, `-HH:mm`, `+HHmm`, `+HH`
pub fn parseISO(input: []const u8): DateTime {
    const s = trimAsciiSpace(input);
    if (s.len < 4) return invalidDate();

    let pos: usize = 0;
    const yr_m = parseSignedDigits(s, 4, 6) ?? return invalidDate();
    const year = @as(i32, @intCast(yr_m.value));
    pos += yr_m.consumed;

    let month: i32 = 1;
    let day: i32 = 1;
    let hours: i32 = 0;
    let minutes: i32 = 0;
    let seconds: i32 = 0;
    let ms: i32 = 0;
    let tz_offset: i32 = 0;

    if (pos < s.len && s[pos] == '-') {
        // Extended date format: YYYY-MM or YYYY-MM-DD
        pos += 1;
        const mo_m = parseDigits(s[pos..], 2, 2) ?? return invalidDate();
        month = @as(i32, @intCast(mo_m.value));
        pos += mo_m.consumed;

        if (pos < s.len && s[pos] == '-') {
            pos += 1;
            const dy_m = parseDigits(s[pos..], 2, 2) ?? return invalidDate();
            day = @as(i32, @intCast(dy_m.value));
            pos += dy_m.consumed;
        }
    } else if (pos + 2 <= s.len && isDigit(s[pos])) {
        // Basic date format: YYYYMMDD
        const mo_m = parseDigits(s[pos..], 2, 2) ?? return invalidDate();
        month = @as(i32, @intCast(mo_m.value));
        pos += mo_m.consumed;

        if (pos + 2 <= s.len && isDigit(s[pos])) {
            const dy_m = parseDigits(s[pos..], 2, 2) ?? return invalidDate();
            day = @as(i32, @intCast(dy_m.value));
            pos += dy_m.consumed;
        }
    }

    // Validate Gregorian calendar date
    if (month < 1 || month > 12) return invalidDate();
    if (day < 1 || day > gregorianMonthLength(year, month)) return invalidDate();

    // Optional time portion ('T' or ' ')
    if (pos < s.len && (s[pos] == 'T' || s[pos] == 't' || s[pos] == ' ')) {
        pos += 1;
        const hh_m = parseDigits(s[pos..], 2, 2) ?? return invalidDate();
        hours = @as(i32, @intCast(hh_m.value));
        pos += hh_m.consumed;

        if (pos < s.len && s[pos] == ':') pos += 1;
        if (pos < s.len && isDigit(s[pos])) {
            const mm_m = parseDigits(s[pos..], 2, 2) ?? return invalidDate();
            minutes = @as(i32, @intCast(mm_m.value));
            pos += mm_m.consumed;

            if (pos < s.len && s[pos] == ':') pos += 1;
            if (pos < s.len && isDigit(s[pos])) {
                const ss_m = parseDigits(s[pos..], 2, 2) ?? return invalidDate();
                seconds = @as(i32, @intCast(ss_m.value));
                pos += ss_m.consumed;

                if (pos < s.len && (s[pos] == '.' || s[pos] == ',')) {
                    pos += 1;
                    const start_frac = pos;
                    let frac_val: i64 = 0;
                    let frac_digits: usize = 0;
                    while (pos < s.len && isDigit(s[pos])) : (pos += 1) {
                        if (frac_digits < 3) {
                            frac_val = frac_val * 10 + @as(i64, s[pos] - '0');
                        }
                        frac_digits += 1;
                    }
                    if (pos == start_frac) return invalidDate();
                    if (frac_digits == 1) frac_val *= 100
                    else if (frac_digits == 2) frac_val *= 10;
                    ms = @as(i32, @intCast(frac_val));
                }
            }
        }

        if (hours < 0 || hours > 24 || minutes < 0 || minutes > 59 || seconds < 0 || seconds > 59) {
            return invalidDate();
        }
        if (hours == 24 && (minutes != 0 || seconds != 0 || ms != 0)) {
            return invalidDate();
        }

        // Optional timezone suffix
        if (pos < s.len) {
            const tz_m = parseTimezoneOffset(s[pos..]) ?? return invalidDate();
            tz_offset = @as(i32, @intCast(tz_m.value));
            pos += tz_m.consumed;
        }
    }

    if (pos != s.len) return invalidDate();

    const jdn = g2d(year, month, day);
    const epoch_ms = jdnAndTimeToEpochMs(jdn, hours, minutes, seconds, ms, tz_offset);
    return fromEpochMsWithOffset(epoch_ms, tz_offset);
}

/// Parses a JSON-serialized ISO date string (e.g. `"2024-03-20T00:00:00.000Z"`).
/// Matches `date-fns-jalali/parseJSON.js`.
pub fn parseJSON(input: []const u8): DateTime {
    return parseISO(input);
}

/// Creates a `DateTime` from a Unix timestamp in seconds (floating-point or integer).
/// Matches `date-fns-jalali/fromUnixTime.js`.
pub fn fromUnixTime(unix_time_sec: i64): DateTime {
    const prod = @mulWithOverflow(unix_time_sec, millisecondsInSecond);
    if (prod[1] != 0) return invalidDate();
    return fromEpochMs(prod[0]);
}

/// Convenience parser for common Jalali date strings: `"YYYY/MM/DD"`, `"YYYY-MM-DD"`,
/// optionally followed by `" HH:mm:ss"` (supports both ASCII and Persian digits).
pub fn parseJalaliString(allocator: std.mem.Allocator, input: []const u8): DateTime! {
    const norm = try fromPersianDigits(allocator, trimAsciiSpace(input));
    defer { unsafe { allocator.free(norm); } }

    if (norm.len < 8) return invalidDate();
    const yr_m = parseDigits(norm, 1, 4) ?? return invalidDate();
    let pos = yr_m.consumed;
    if (pos >= norm.len || (norm[pos] != '/' && norm[pos] != '-')) return invalidDate();
    const sep = norm[pos];
    pos += 1;

    const mo_m = parseDigits(norm[pos..], 1, 2) ?? return invalidDate();
    pos += mo_m.consumed;
    if (pos >= norm.len || norm[pos] != sep) return invalidDate();
    pos += 1;

    const dy_m = parseDigits(norm[pos..], 1, 2) ?? return invalidDate();
    pos += dy_m.consumed;

    const jy = @as(i32, @intCast(yr_m.value));
    const jm = @as(i32, @intCast(mo_m.value));
    const jd = @as(i32, @intCast(dy_m.value));
    if (!isValidJalaaliDate(jy, jm, jd)) return invalidDate();

    let hh: i32 = 0;
    let mm: i32 = 0;
    let ss: i32 = 0;

    if (pos < norm.len) {
        if (norm[pos] != ' ' && norm[pos] != 'T') return invalidDate();
        pos += 1;
        const h_m = parseDigits(norm[pos..], 1, 2) ?? return invalidDate();
        hh = @as(i32, @intCast(h_m.value));
        pos += h_m.consumed;
        if (pos < norm.len && norm[pos] == ':') {
            pos += 1;
            const m_m = parseDigits(norm[pos..], 1, 2) ?? return invalidDate();
            mm = @as(i32, @intCast(m_m.value));
            pos += m_m.consumed;
            if (pos < norm.len && norm[pos] == ':') {
                pos += 1;
                const s_m = parseDigits(norm[pos..], 1, 2) ?? return invalidDate();
                ss = @as(i32, @intCast(s_m.value));
                pos += s_m.consumed;
            }
        }
        if (pos != norm.len) return invalidDate();
        if (hh > 23 || mm > 59 || ss > 59) return invalidDate();
    }

    return fromJalaliWithOffset(jy, jm - 1, jd, hh, mm, ss, 0, 0);
}
