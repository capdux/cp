// packages/gix-date/src/parse_git.cp
// 1:1 port of gix-date@0.19.0 `parse/git.rs`.

const std = @import("std");
import {
    CivilDate,
    MONTH_NAMES,
    WEEKDAY_NAMES_PLURAL,
    ZonedDateTime,
    eqIgnoreAsciiCase,
    parseFixedDigitsI32,
} from "./civil.cp";
import { Time } from "./time.cp";

/// Helper for matching `am` / `pm` case-insensitively.
pub fn parseMeridian(input: []const u8): bool? {
    if (eqIgnoreAsciiCase(input, "am")) return false;
    if (eqIgnoreAsciiCase(input, "pm")) return true;
    return null;
}

/// Resolve Git's historical named timezone abbreviations (from `date.c::timezone_names`)
/// into their hour offset from UTC.
pub fn namedTimezoneHours(name: []const u8): i32? {
    if (eqIgnoreAsciiCase(name, "IDLW")) return -12;
    if (eqIgnoreAsciiCase(name, "NT")) return -11;
    if (eqIgnoreAsciiCase(name, "CAT") || eqIgnoreAsciiCase(name, "HST")) return -10;
    if (eqIgnoreAsciiCase(name, "HDT") || eqIgnoreAsciiCase(name, "YST")) return -9;
    if (eqIgnoreAsciiCase(name, "YDT") || eqIgnoreAsciiCase(name, "PST")) return -8;
    if (eqIgnoreAsciiCase(name, "PDT") || eqIgnoreAsciiCase(name, "MST")) return -7;
    if (eqIgnoreAsciiCase(name, "MDT") || eqIgnoreAsciiCase(name, "CST")) return -6;
    if (eqIgnoreAsciiCase(name, "CDT") || eqIgnoreAsciiCase(name, "EST")) return -5;
    if (eqIgnoreAsciiCase(name, "EDT")) return -4;
    if (eqIgnoreAsciiCase(name, "AST")) return -3;
    if (eqIgnoreAsciiCase(name, "ADT")) return -2;
    if (eqIgnoreAsciiCase(name, "WAT")) return -1;
    if (eqIgnoreAsciiCase(name, "GMT") || eqIgnoreAsciiCase(name, "UTC") ||
        eqIgnoreAsciiCase(name, "Z") || eqIgnoreAsciiCase(name, "WET"))
    {
        return 0;
    }
    if (eqIgnoreAsciiCase(name, "BST") || eqIgnoreAsciiCase(name, "CET") ||
        eqIgnoreAsciiCase(name, "MET") || eqIgnoreAsciiCase(name, "MEWT") ||
        eqIgnoreAsciiCase(name, "FWT"))
    {
        return 1;
    }
    if (eqIgnoreAsciiCase(name, "MEST") || eqIgnoreAsciiCase(name, "CEST") ||
        eqIgnoreAsciiCase(name, "MESZ") || eqIgnoreAsciiCase(name, "FST") ||
        eqIgnoreAsciiCase(name, "EET"))
    {
        return 2;
    }
    if (eqIgnoreAsciiCase(name, "EEST")) return 3;
    if (eqIgnoreAsciiCase(name, "WAST")) return 7;
    if (eqIgnoreAsciiCase(name, "WADT") || eqIgnoreAsciiCase(name, "CCT")) return 8;
    if (eqIgnoreAsciiCase(name, "JST")) return 9;
    if (eqIgnoreAsciiCase(name, "EAST") || eqIgnoreAsciiCase(name, "GST")) return 10;
    if (eqIgnoreAsciiCase(name, "EADT")) return 11;
    if (eqIgnoreAsciiCase(name, "NZT") || eqIgnoreAsciiCase(name, "NZST") ||
        eqIgnoreAsciiCase(name, "IDLE"))
    {
        return 12;
    }
    if (eqIgnoreAsciiCase(name, "NZDT")) return 13;
    return null;
}

/// Resolve Git's trailing timezone abbreviation into a numeric `+-HH00` suffix so
/// standard parsers don't misinterpret unfamiliar abbreviations as UTC.
pub fn normalizeNamedTimezone(allocator: std.mem.Allocator, input: []const u8): ([]u8)? {
    const trimmed = std.mem.trimEnd(u8, input, " \t\r\n");
    if (trimmed.len == 0) return null;

    let pos: usize = trimmed.len;
    while (pos > 0 && std.ascii.isAlphabetic(trimmed[pos - 1])) {
        pos -= 1;
    }
    if (pos == 0 || pos == trimmed.len) return null;

    const date_part = std.mem.trimEnd(u8, trimmed[0..pos], " \t\r\n");
    const name = trimmed[pos..trimmed.len];
    const hours = namedTimezoneHours(name) ?? return null;

    const sign: u8 = if (hours < 0) '-' else '+';
    const abs_h: u32 = @as(u32, @intCast(@abs(hours)));
    const out = std.fmt.allocPrint(allocator, "{s} {c}{d:0>2}00", .{ date_part, sign, abs_h }) catch return null;
    return out;
}

/// Git accepts case-insensitive month-name prefixes of at least three letters.
pub fn monthName(input: []const u8): i8? {
    if (input.len < 3) return null;
    let idx: usize = 0;
    while (idx < MONTH_NAMES.len) {
        const name = MONTH_NAMES[idx];
        if (input.len <= name.len && eqIgnoreAsciiCase(name[0..input.len], input)) {
            return @as(i8, @intCast(idx + 1));
        }
        idx += 1;
    }
    return null;
}

/// Matches case-insensitive weekday prefixes of at least three letters (Sunday = 0).
pub fn weekdayPrefixIndex(input: []const u8): usize? {
    if (input.len < 3) return null;
    let idx: usize = 0;
    while (idx < WEEKDAY_NAMES_PLURAL.len) {
        const name = WEEKDAY_NAMES_PLURAL[idx];
        if (input.len <= name.len && eqIgnoreAsciiCase(name[0..input.len], input)) {
            return idx;
        }
        idx += 1;
    }
    return null;
}

/// Parse Git-style flexible date formats that aren't covered by standard strptime:
/// - Complete textual dates: `February 14th, 2008 20:30:45 -0500`
/// - Numeric dates with dots or slashes: `2008.02.14 20:30:45`, `14.02.2008 20:30:45`, `02/14/2008 20:30:45`, `02/14/08 20:30:45`
/// - Compact ISO8601: `20080214T203045`, `20080214T20:30:45`, `20080214T2030`, `20080214T20`
/// - Z suffix for UTC: `1970-01-01 00:00:00 Z`
/// - 2-digit hour offset: `2008-02-14 20:30:45 -05`
/// - Colon-separated offset: `2008-02-14 20:30:45 -05:00`
/// - Subsecond precision (ignored): `20080214T203045.019-04:00`
pub fn parseGitDateFormat(input: []const u8, now: ZonedDateTime?): Time? {
    if (t := parseNumericDate(input, now)) return t;
    if (t := parseTextualDate(input, now)) return t;
    if (t := parseCompactIso8601(input, now)) return t;
    return parseFlexibleIso8601(input, now);
}

struct TimeParts {
    hour: u32,
    minute: u32,
    second: u32,
}

struct SplitTimeOffset {
    time_str: []const u8,
    offset_str: []const u8,
}

/// Recognize complete textual dates without guessing missing fields from the current time.
pub fn parseTextualDate(input: []const u8, now: ZonedDateTime?): Time? {
    if (std.mem.indexOfScalar(u8, input, '\n') != null) {
        return null;
    }

    // Collect relevant tokens (bounded stack array avoids heap allocation).
    let words: [16][]const u8 = undefined;
    let word_count: usize = 0;

    let tok_iter = std.mem.tokenizeAny(u8, input, " \t\r,");
    while (raw_w := tok_iter.next()) {
        const trimmed_dot = std.mem.trimEnd(u8, raw_w, ".");
        const word = if (isAllAsciiAlpha(trimmed_dot) && trimmed_dot.len > 0) trimmed_dot else raw_w;
        if (word.len == 0) continue;

        const is_alpha = isAllAsciiAlpha(word);
        if (!is_alpha ||
            monthName(word) != null ||
            weekdayPrefixIndex(word) != null ||
            namedTimezoneHours(word) != null ||
            parseMeridian(word) != null)
        {
            if (word_count >= words.len) return null;
            words[word_count] = word;
            word_count += 1;
        }
    }

    if (word_count < 2) return null;
    let cursor: usize = 0;
    if (weekdayPrefixIndex(words[cursor]) != null) {
        cursor += 1;
    }
    if (cursor + 1 >= word_count) return null;

    const first = words[cursor];
    const second = words[cursor + 1];
    cursor += 2;

    let month: i8 = 0;
    let day_word: ([]const u8)? = null;
    let first_field: ([]const u8)? = null;

    if (m := monthName(first)) {
        month = m;
        if (std.mem.indexOfScalar(u8, second, ':') != null ||
            (second.len == 4 && isAllAsciiDigits(second)))
        {
            day_word = null;
            first_field = second;
        } else {
            day_word = second;
            first_field = null;
        }
    } else {
        month = monthName(second) ?? return null;
        day_word = first;
        first_field = null;
    }

    let day: i64 = 1;
    if (dw := day_word) {
        let digits: usize = 0;
        while (digits < dw.len && std.ascii.isDigit(dw[digits])) {
            digits += 1;
        }
        if (digits < 1 || digits > 2) return null;
        const suffix = dw[digits..dw.len];
        if (suffix.len > 0 &&
            !eqIgnoreAsciiCase(suffix, "st") &&
            !eqIgnoreAsciiCase(suffix, "nd") &&
            !eqIgnoreAsciiCase(suffix, "rd") &&
            !eqIgnoreAsciiCase(suffix, "th"))
        {
            return null;
        }
        const parsed_day = parseFixedDigitsI32(dw[0..digits]) ?? return null;
        if (parsed_day < 1 || parsed_day > 31) return null;
        day = @as(i64, @intCast(parsed_day));
    }

    let year: i16? = null;
    let clock: ([]const u8)? = null;
    let offset: i32? = null;
    let meridian_opt: bool? = null;

    let rem_idx: usize = 0;
    const total_rem: usize = (if (first_field != null) @as(usize, 1) else @as(usize, 0)) + (word_count - cursor);
    while (rem_idx < total_rem) {
        const w: []const u8 = if (first_field != null && rem_idx == 0)
            (first_field ?? "")
        else
            words[cursor + rem_idx - (if (first_field != null) @as(usize, 1) else @as(usize, 0))];
        rem_idx += 1;

        if (w.len > 0 && (w[0] == '+' || w[0] == '-')) {
            const parsed_off = parseTextualOffset(w) ?? return null;
            if (offset != null) return null;
            offset = parsed_off;
        } else if (hours := namedTimezoneHours(w)) {
            if (offset != null) return null;
            offset = hours * 3600;
        } else if (is_pm := parseMeridian(w)) {
            if (clock != null) {
                meridian_opt = is_pm;
            }
        } else if (std.mem.indexOfScalar(u8, w, ':') != null) {
            let clk_word = w;
            if (alpha_pos := indexOfAsciiAlpha(w)) {
                if (hours := namedTimezoneHours(w[alpha_pos..w.len])) {
                    if (offset != null) return null;
                    offset = hours * 3600;
                    clk_word = w[0..alpha_pos];
                }
            }
            if (clock != null) return null;
            clock = clk_word;
        } else {
            if (!isAllAsciiDigits(w)) return null;
            const y_raw = parseFixedDigitsI32(w) ?? return null;
            let y_val: i16 = 0;
            if (w.len == 4 && y_raw >= 0 && y_raw <= 9999) {
                y_val = @as(i16, @intCast(y_raw));
            } else if (w.len == 2 && y_raw >= 0 && y_raw <= 69) {
                y_val = @as(i16, @intCast(y_raw + 2000));
            } else if (w.len == 2 && y_raw >= 70 && y_raw <= 99) {
                y_val = @as(i16, @intCast(y_raw + 1900));
            } else {
                return null;
            }
            if (year != null) return null;
            year = y_val;
        }
    }

    const final_year = year ?? return null;
    let clk = clock ?? return null;

    let attached_meridian: bool? = null;
    if (clk.len >= 2) {
        if (m := parseMeridian(clk[clk.len - 2 .. clk.len])) {
            attached_meridian = m;
            clk = clk[0 .. clk.len - 2];
        }
    }

    if (dot_pos := std.mem.indexOfScalar(u8, clk, '.')) {
        const frac = clk[dot_pos + 1 .. clk.len];
        if (frac.len == 0 || !isAllAsciiDigits(frac)) return null;
        clk = clk[0..dot_pos];
    }

    // Parse colon-separated clock components
    let c_iter = std.mem.splitScalar(u8, clk, ':');
    const h_str = c_iter.next() ?? return null;
    const m_str = c_iter.next() ?? return null;
    const s_opt = c_iter.next();
    if (c_iter.next() != null) return null;

    if (!isAllAsciiDigits(h_str) || !isAllAsciiDigits(m_str)) return null;
    let hour: i64 = @as(i64, @intCast(parseFixedDigitsI32(h_str) ?? return null));
    const minute: i64 = @as(i64, @intCast(parseFixedDigitsI32(m_str) ?? return null));
    let sec_val: i64 = 0;
    if (s_str := s_opt) {
        if (!isAllAsciiDigits(s_str)) return null;
        sec_val = @as(i64, @intCast(parseFixedDigitsI32(s_str) ?? return null));
    }

    if (hour > 24 || minute > 59 || sec_val > 59 || (hour == 24 && (minute != 0 || sec_val != 0))) {
        return null;
    }

    const eff_meridian = meridian_opt ?? attached_meridian;
    if (is_pm := eff_meridian) {
        if (hour < 1 || hour > 12) return null;
        hour = @mod(hour, 12) + (if (is_pm) @as(i64, 12) else @as(i64, 0));
    }

    const date = CivilDate.new(final_year, month, @as(i8, @intCast(day))) ?? return null;
    const dt = date.at(0, 0, 0, 0).checkedAddSeconds(hour * 3600 + minute * 60 + sec_val) ?? return null;
    const eff_offset: i32 = offset ?? (if (n := now) n.offsetSeconds() else 0);
    const zoned = dt.toZonedDateTime(eff_offset) ?? return null;
    return Time.new(zoned.timestampSeconds(), zoned.offsetSeconds());
}

/// Validates and parses a signed offset token (`+HH`, `+HHMM`, `+HH:MM`).
pub fn parseTextualOffset(zone: []const u8): i32? {
    if (zone.len < 2 || (zone[0] != '+' && zone[0] != '-')) return null;
    const digits = zone[1..zone.len];
    if (digits.len == 2 || digits.len == 4) {
        if (!isAllAsciiDigits(digits)) return null;
    } else if (digits.len == 5) {
        if (digits[2] != ':') return null;
        if (!isAllAsciiDigits(digits[0..2]) || !isAllAsciiDigits(digits[3..5])) return null;
    } else {
        return null;
    }
    return parseFlexibleOffset(zone);
}

/// Normalize numeric dates using Git's separator-dependent month/day preference.
pub fn parseNumericDate(input: []const u8, now: ZonedDateTime?): Time? {
    const trimmed = std.mem.trim(u8, input, " \t\r\n");
    const ws_pos = indexOfWhitespace(trimmed) ?? return null;
    const date_str = trimmed[0..ws_pos];
    const rest = std.mem.trimStart(u8, trimmed[ws_pos + 1 .. trimmed.len], " \t\r\n");
    if (rest.len == 0) return null;

    const has_slash = std.mem.indexOfScalar(u8, date_str, '/') != null;
    const has_dot = std.mem.indexOfScalar(u8, date_str, '.') != null;
    if (!has_slash && !has_dot) return null;
    if (has_slash && has_dot) return null;
    const sep: u8 = if (has_slash) '/' else '.';

    let parts = std.mem.splitScalar(u8, date_str, sep);
    const p1 = parts.next() ?? return null;
    const p2 = parts.next() ?? return null;
    const p3 = parts.next() ?? return null;
    if (parts.next() != null) return null;
    if (!isAllAsciiDigits(p1) || !isAllAsciiDigits(p2) || !isAllAsciiDigits(p3)) return null;

    const v1 = parseFixedDigitsI32(p1) ?? return null;
    const v2 = parseFixedDigitsI32(p2) ?? return null;
    const v3 = parseFixedDigitsI32(p3) ?? return null;

    let date_opt: CivilDate? = null;
    if (p1.len == 4) {
        date_opt = tryMakeDate(v1, v2, v3) ?? tryMakeDate(v1, v3, v2);
    } else if (p3.len == 4) {
        if (has_slash) {
            date_opt = tryMakeDate(v3, v1, v2) ?? tryMakeDate(v3, v2, v1);
        } else {
            date_opt = tryMakeDate(v3, v2, v1) ?? tryMakeDate(v3, v1, v2);
        }
    } else {
        date_opt = parseNumericDateWithShortYear(v1, v2, v3, sep);
    }

    const date = date_opt ?? return null;
    let buf: [128]u8 = undefined;
    const normalized = std.fmt.bufPrint(&buf, "{d:0>4}-{d:0>2}-{d:0>2} {s}", .{
        @as(u32, @intCast(date.year)),
        @as(u8, @intCast(date.month)),
        @as(u8, @intCast(date.day)),
        rest,
    }) catch return null;
    return parseFlexibleIso8601(normalized, now);
}

fn parseNumericDateWithShortYear(first: i32, second: i32, third: i32, separator: u8): CivilDate? {
    let raw_year: i32 = 0;
    let month: i32 = 0;
    let day: i32 = 0;
    if (first > 31) {
        raw_year = first;
        month = second;
        day = third;
    } else if (separator == '/') {
        raw_year = third;
        month = first;
        day = second;
    } else {
        raw_year = third;
        month = second;
        day = first;
    }
    let year: i32 = 0;
    if (raw_year >= 0 && raw_year <= 69) {
        year = raw_year + 2000;
    } else if (raw_year >= 70 && raw_year <= 99) {
        year = raw_year + 1900;
    } else {
        return null;
    }
    return tryMakeDate(year, month, day) ?? tryMakeDate(year, day, month);
}

fn tryMakeDate(year: i32, month: i32, day: i32): CivilDate? {
    if (year < -9999 || year > 9999 || month < 1 || month > 12 || day < 1 || day > 31) {
        return null;
    }
    return CivilDate.new(@as(i16, @intCast(year)), @as(i8, @intCast(month)), @as(i8, @intCast(day)));
}

/// Parse compact ISO8601 formats:
/// `20080214T203045`, `20080214T20:30:45`, `20080214T2030`, `20080214T20`,
/// with optional subsecond precision and optional timezone.
pub fn parseCompactIso8601(input: []const u8, now: ZonedDateTime?): Time? {
    const trimmed = std.mem.trim(u8, input, " \t\r\n");
    const t_pos = std.mem.indexOfScalar(u8, trimmed, 'T') ?? return null;
    if (t_pos != 8) return null;

    const date_part = trimmed[0..8];
    if (!isAllAsciiDigits(date_part)) return null;

    const year = parseFixedDigitsI32(date_part[0..4]) ?? return null;
    const month = parseFixedDigitsI32(date_part[4..6]) ?? return null;
    const day = parseFixedDigitsI32(date_part[6..8]) ?? return null;

    if (trimmed.len <= 9) return null;
    const rest = trimmed[9..trimmed.len];
    const split = splitTimeAndOffset(rest);

    let time_str = split.time_str;
    if (dot_pos := std.mem.indexOfScalar(u8, time_str, '.')) {
        time_str = time_str[0..dot_pos];
    }

    const tp = parseTimeComponent(time_str) ?? return null;
    return buildGitTime(year, month, day, tp, split.offset_str, now);
}

/// Parse ISO8601 with flexible timezone (Z suffix, 2-digit offset, colon-separated offset)
/// and optional subsecond precision.
pub fn parseFlexibleIso8601(input: []const u8, now: ZonedDateTime?): Time? {
    const trimmed = std.mem.trim(u8, input, " \t\r\n");
    if (trimmed.len < 12) return null;
    const date_part = trimmed[0..10];
    if (date_part[4] != '-' || date_part[7] != '-') return null;

    const year = parseFixedDigitsI32(date_part[0..4]) ?? return null;
    const month = parseFixedDigitsI32(date_part[5..7]) ?? return null;
    const day = parseFixedDigitsI32(date_part[8..10]) ?? return null;

    const sep = trimmed[10];
    if (sep != 'T' && sep != ' ') return null;
    const rest = trimmed[11..trimmed.len];
    if (rest.len == 0) return null;

    const split = splitTimeAndOffset(rest);
    let time_str = std.mem.trim(u8, split.time_str, " \t\r\n");
    if (dot_pos := std.mem.indexOfScalar(u8, time_str, '.')) {
        const frac = time_str[dot_pos + 1 .. time_str.len];
        if (frac.len == 0 || !isAllAsciiDigits(frac)) return null;
        time_str = time_str[0..dot_pos];
    }

    const tp = parseTimeComponent(time_str) ?? return null;
    return buildGitTime(year, month, day, tp, split.offset_str, now);
}

fn buildGitTime(
    year: i32,
    month: i32,
    day: i32,
    tp: TimeParts,
    offset_str: []const u8,
    now: ZonedDateTime?,
): Time? {
    const date = tryMakeDate(year, month, day) ?? return null;
    const dt = date.at(
        @as(i8, @intCast(tp.hour)),
        @as(i8, @intCast(tp.minute)),
        @as(i8, @intCast(tp.second)),
        0,
    );
    let eff_offset: i32 = 0;
    if (offset_str.len == 0) {
        eff_offset = if (n := now) n.offsetSeconds() else 0;
    } else {
        eff_offset = parseFlexibleOffset(offset_str) ?? return null;
    }
    const zoned = dt.toZonedDateTime(eff_offset) ?? return null;
    return Time.new(zoned.timestampSeconds(), zoned.offsetSeconds());
}

/// Split time string into time component and offset component.
pub fn splitTimeAndOffset(input: []const u8): SplitTimeOffset {
    const trimmed = std.mem.trim(u8, input, " \t\r\n");
    if (trimmed.len > 0 && trimmed[trimmed.len - 1] == 'Z') {
        return SplitTimeOffset {
            time_str: trimmed[0 .. trimmed.len - 1],
            offset_str: "Z",
        };
    }

    if (space_pos := std.mem.lastIndexOfScalar(u8, trimmed, ' ')) {
        if (space_pos > 5) {
            const pot = std.mem.trim(u8, trimmed[space_pos + 1 .. trimmed.len], " \t");
            if (pot.len > 0 && (pot[0] == '+' || pot[0] == '-' || std.mem.eql(u8, pot, "Z"))) {
                return SplitTimeOffset {
                    time_str: trimmed[0..space_pos],
                    offset_str: pot,
                };
            }
        }
    }

    let i: usize = trimmed.len;
    while (i > 2) {
        i -= 1;
        const c = trimmed[i];
        if ((c == '+' || c == '-') && i + 1 < trimmed.len && std.ascii.isDigit(trimmed[i + 1])) {
            return SplitTimeOffset {
                time_str: trimmed[0..i],
                offset_str: trimmed[i..trimmed.len],
            };
        }
    }

    return SplitTimeOffset {
        time_str: trimmed,
        offset_str: "",
    };
}

/// Parse time component: `HH:MM:SS`, `HHMMSS`, `HH:MM`, `HHMM`, or `HH`.
fn parseTimeComponent(time_raw: []const u8): TimeParts? {
    const time = std.mem.trim(u8, time_raw, " \t\r\n");
    if (time.len == 0) return null;

    let hour: i32 = 0;
    let minute: i32 = 0;
    let second: i32 = 0;

    if (std.mem.indexOfScalar(u8, time, ':') != null) {
        let parts = std.mem.splitScalar(u8, time, ':');
        const h_str = parts.next() ?? return null;
        const m_str = parts.next() ?? return null;
        const s_opt = parts.next();
        if (parts.next() != null) return null;
        hour = parseFixedDigitsI32(h_str) ?? return null;
        minute = parseFixedDigitsI32(m_str) ?? return null;
        if (s_str := s_opt) {
            second = parseFixedDigitsI32(s_str) ?? return null;
        }
    } else {
        if (time.len == 2) {
            hour = parseFixedDigitsI32(time) ?? return null;
        } else if (time.len == 4) {
            hour = parseFixedDigitsI32(time[0..2]) ?? return null;
            minute = parseFixedDigitsI32(time[2..4]) ?? return null;
        } else if (time.len == 6) {
            hour = parseFixedDigitsI32(time[0..2]) ?? return null;
            minute = parseFixedDigitsI32(time[2..4]) ?? return null;
            second = parseFixedDigitsI32(time[4..6]) ?? return null;
        } else {
            return null;
        }
    }

    if (hour < 0 || hour > 23 || minute < 0 || minute > 59 || second < 0 || second > 59) {
        return null;
    }
    return TimeParts {
        hour: @as(u32, @intCast(hour)),
        minute: @as(u32, @intCast(minute)),
        second: @as(u32, @intCast(second)),
    };
}

/// Parse flexible timezone offset:
/// - Empty or missing: `+0000`
/// - `Z`: `+0000`
/// - `+/-HH`: `+/-HH00`
/// - `+/-HHMM`: `+/-HHMM`
/// - `+/-HH:MM`: `+/-HHMM`
pub fn parseFlexibleOffset(offset_raw: []const u8): i32? {
    const offset = std.mem.trim(u8, offset_raw, " \t\r\n");
    if (offset.len == 0) return 0;
    if (std.mem.eql(u8, offset, "Z")) return 0;

    const sign: i32 = if (offset[0] == '+') 1 else if (offset[0] == '-') -1 else return null;
    const rest = offset[1..offset.len];

    let digits_buf: [6]u8 = undefined;
    let dlen: usize = 0;
    for (b of rest) {
        if (b == ':') continue;
        if (!std.ascii.isDigit(b) || dlen >= digits_buf.len) return null;
        digits_buf[dlen] = b;
        dlen += 1;
    }

    let hours: i32 = 0;
    let minutes: i32 = 0;
    if (dlen == 2) {
        hours = parseFixedDigitsI32(digits_buf[0..2]) ?? return null;
    } else if (dlen == 4) {
        hours = parseFixedDigitsI32(digits_buf[0..2]) ?? return null;
        minutes = parseFixedDigitsI32(digits_buf[2..4]) ?? return null;
    } else {
        return null;
    }

    if (hours > 23 || minutes > 59) return null;
    return sign * (hours * 3600 + minutes * 60);
}

fn isAllAsciiAlpha(s: []const u8): bool {
    if (s.len == 0) return false;
    for (b of s) {
        if (!std.ascii.isAlphabetic(b)) return false;
    }
    return true;
}

fn isAllAsciiDigits(s: []const u8): bool {
    if (s.len == 0) return false;
    for (b of s) {
        if (!std.ascii.isDigit(b)) return false;
    }
    return true;
}

fn indexOfAsciiAlpha(s: []const u8): usize? {
    let i: usize = 0;
    while (i < s.len) {
        if (std.ascii.isAlphabetic(s[i])) return i;
        i += 1;
    }
    return null;
}

fn indexOfWhitespace(s: []const u8): usize? {
    let i: usize = 0;
    while (i < s.len) {
        if (s[i] == ' ' || s[i] == '\t' || s[i] == '\r' || s[i] == '\n') return i;
        i += 1;
    }
    return null;
}
