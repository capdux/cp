// Multi-format serializers and deserializers for Jalali & Gregorian dates:
// RFC 2822 / RFC 5322 email dates, compact integer Jalali YYYYMMDD / YYYYMMDDHHmmss keys,
// SQL DATE/TIMESTAMP literals, and HTTP IMF-fixdate parser.

const std = @import("std");
import { isDigit, isSpace } from "cap:ascii";
import {
    DateTime,
    DateFnsError,
    isValid,
    invalidDate,
    fromJalaliWithOffset,
    fromEpochMsWithOffset,
    decomposeJalali,
    decomposeGregorian,
    isValidJalaaliDate,
    gregorianMonthLength,
    g2d,
    jdnAndTimeToEpochMs,
    appendZeroPadded,
    trimAsciiSpace,
    absI64,
    divTrunc,
} from "./core.cp";
import {
    startsWithIgnoreCase,
} from "./locale.cp";

// ============================================================================
// Compact Integer Jalali Date/DateTime Encodings (for DB keys / sorting / partitioning)
// ============================================================================

/// Encodes a `DateTime` as a compact integer `YYYYMMDD` in the Jalali calendar (e.g. `14030101`),
/// or `null` if invalid.
pub fn toJalaliCompactInt(dt: DateTime): i64? {
    if (!isValid(dt)) return null;
    const p = decomposeJalali(dt);
    return @as(i64, p.year) * 10_000 + @as(i64, p.month + 1) * 100 + @as(i64, p.day);
}

/// Decodes a compact Jalali integer `YYYYMMDD` (e.g. `14030101`) into a UTC midnight `DateTime`.
/// Returns an invalid `DateTime` if the Jalali date does not exist.
pub fn fromJalaliCompactInt(code: i64): DateTime {
    if (code < 0) return invalidDate();
    const jy = @as(i32, @intCast(divTrunc(code, 10_000)));
    const rem = @rem(code, 10_000);
    const jm = @as(i32, @intCast(divTrunc(rem, 100)));
    const jd = @as(i32, @intCast(@rem(rem, 100)));
    if (!isValidJalaaliDate(jy, jm, jd)) return invalidDate();
    return fromJalaliWithOffset(jy, jm - 1, jd, 0, 0, 0, 0, 0);
}

/// Encodes a `DateTime` as a compact integer `YYYYMMDDHHmmss` in the Jalali calendar
/// (e.g. `14030101143000`), or `null` if invalid.
pub fn toJalaliCompactDateTimeInt(dt: DateTime): i64? {
    if (!isValid(dt)) return null;
    const p = decomposeJalali(dt);
    const date_part: i64 = @as(i64, p.year) * 10_000 + @as(i64, p.month + 1) * 100 + @as(i64, p.day);
    const time_part: i64 = @as(i64, p.hours) * 10_000 + @as(i64, p.minutes) * 100 + @as(i64, p.seconds);
    return date_part * 1_000_000 + time_part;
}

/// Decodes a compact Jalali integer `YYYYMMDDHHmmss` into a UTC `DateTime`.
pub fn fromJalaliCompactDateTimeInt(code: i64): DateTime {
    if (code < 0) return invalidDate();
    const date_part = divTrunc(code, 1_000_000);
    const time_part = @rem(code, 1_000_000);

    const jy = @as(i32, @intCast(divTrunc(date_part, 10_000)));
    const drem = @rem(date_part, 10_000);
    const jm = @as(i32, @intCast(divTrunc(drem, 100)));
    const jd = @as(i32, @intCast(@rem(drem, 100)));
    if (!isValidJalaaliDate(jy, jm, jd)) return invalidDate();

    const hh = @as(i32, @intCast(divTrunc(time_part, 10_000)));
    const trem = @rem(time_part, 10_000);
    const mm = @as(i32, @intCast(divTrunc(trem, 100)));
    const ss = @as(i32, @intCast(@rem(trem, 100)));
    if (hh > 23 || mm > 59 || ss > 59) return invalidDate();

    return fromJalaliWithOffset(jy, jm - 1, jd, hh, mm, ss, 0, 0);
}

/// Encodes a `DateTime` as a Jalali month partition key `YYYYMM` (e.g. `140301`), or `null` if invalid.
pub fn toJalaliYearMonthInt(dt: DateTime): i32? {
    if (!isValid(dt)) return null;
    const p = decomposeJalali(dt);
    return p.year * 100 + (p.month + 1);
}

// ============================================================================
// RFC 2822 / RFC 5322 Email Date Formatter & Parser
// ============================================================================

const RFC2822_DAYS: [7]string = [ "Sun", "Mon", "Tue", "Wed", "Thu", "Fri", "Sat" ];
const RFC2822_MONTHS: [12]string = [
    "Jan", "Feb", "Mar", "Apr", "May", "Jun",
    "Jul", "Aug", "Sep", "Oct", "Nov", "Dec",
];

/// Formats `dt` according to RFC 2822 / RFC 5322 (e.g. `"Wed, 20 Mar 2024 00:00:00 +0330"`).
pub fn formatRFC2822(allocator: std.mem.Allocator, dt: DateTime): ([]u8)! {
    if (!isValid(dt)) return error.InvalidDate;
    const g = decomposeGregorian(dt);

    let out = std.ArrayList(u8).empty;
    errdefer out.deinit(allocator);

    try out.appendSlice(allocator, RFC2822_DAYS[@as(usize, @intCast(g.weekday))]);
    try out.appendSlice(allocator, ", ");
    try appendZeroPadded(&out, allocator, g.day, 2);
    try out.append(allocator, ' ');
    try out.appendSlice(allocator, RFC2822_MONTHS[@as(usize, @intCast(g.month))]);
    try out.append(allocator, ' ');
    try appendZeroPadded(&out, allocator, g.year, 4);
    try out.append(allocator, ' ');
    try appendZeroPadded(&out, allocator, g.hours, 2);
    try out.append(allocator, ':');
    try appendZeroPadded(&out, allocator, g.minutes, 2);
    try out.append(allocator, ':');
    try appendZeroPadded(&out, allocator, g.seconds, 2);
    try out.append(allocator, ' ');

    const sign: u8 = if (dt.tz_offset_min < 0) '-' else '+';
    const abs_off = absI64(@as(i64, dt.tz_offset_min));
    try out.append(allocator, sign);
    try appendZeroPadded(&out, allocator, divTrunc(abs_off, 60), 2);
    try appendZeroPadded(&out, allocator, @rem(abs_off, 60), 2);

    return try out.toOwnedSlice(allocator);
}

fn matchRfcMonth(s: []const u8): i32? {
    if (s.len < 3) return null;
    let i: usize = 0;
    while (i < 12) : (i += 1) {
        if (startsWithIgnoreCase(s, RFC2822_MONTHS[i])) {
            return @as(i32, @intCast(i + 1));
        }
    }
    return null;
}

fn parseUintSlice(s: []const u8, min_len: usize, max_len: usize): struct { val: i64, len: usize }? {
    let i: usize = 0;
    let v: i64 = 0;
    while (i < s.len && i < max_len && isDigit(s[i])) : (i += 1) {
        v = v * 10 + @as(i64, s[i] - '0');
    }
    if (i < min_len) return null;
    return .{ .val = v, .len = i };
}

/// Parses an RFC 2822 / RFC 5322 or RFC 7231 IMF-fixdate string (e.g. `"Wed, 20 Mar 2024 00:00:00 GMT"`
/// or `"Wed, 20 Mar 2024 03:30:00 +0330"`).
pub fn parseRFC2822(input: []const u8): DateTime {
    let s = trimAsciiSpace(input);
    if (s.len < 12) return invalidDate();

    // Optional weekday prefix ("Wed, ")
    let pos: usize = 0;
    let comma_idx: usize? = null;
    let k: usize = 0;
    while (k < s.len && k < 5) : (k += 1) {
        if (s[k] == ',') {
            comma_idx = k;
            break;
        }
    }
    if (ci := comma_idx) {
        pos = ci + 1;
        while (pos < s.len && isSpace(s[pos])) : (pos += 1) {}
    }

    // Day of month (1 or 2 digits)
    const d_m = parseUintSlice(s[pos..], 1, 2) ?? return invalidDate();
    const day = @as(i32, @intCast(d_m.val));
    pos += d_m.len;
    while (pos < s.len && isSpace(s[pos])) : (pos += 1) {}

    // 3-letter month name
    const month = matchRfcMonth(s[pos..]) ?? return invalidDate();
    pos += 3;
    while (pos < s.len && isSpace(s[pos])) : (pos += 1) {}

    // 4-digit year (or 2-digit legacy)
    const y_m = parseUintSlice(s[pos..], 2, 4) ?? return invalidDate();
    let year = @as(i32, @intCast(y_m.val));
    if (y_m.len == 2) {
        year = if (year >= 50) 1900 + year else 2000 + year;
    }
    pos += y_m.len;

    if (day < 1 || day > gregorianMonthLength(year, month)) return invalidDate();

    while (pos < s.len && isSpace(s[pos])) : (pos += 1) {}
    let hh: i32 = 0;
    let mm: i32 = 0;
    let ss: i32 = 0;
    let tz_min: i32 = 0;

    if (pos < s.len && isDigit(s[pos])) {
        const h_m = parseUintSlice(s[pos..], 2, 2) ?? return invalidDate();
        hh = @as(i32, @intCast(h_m.val));
        pos += h_m.len;
        if (pos >= s.len || s[pos] != ':') return invalidDate();
        pos += 1;
        const m_m = parseUintSlice(s[pos..], 2, 2) ?? return invalidDate();
        mm = @as(i32, @intCast(m_m.val));
        pos += m_m.len;
        if (pos < s.len && s[pos] == ':') {
            pos += 1;
            const s_m = parseUintSlice(s[pos..], 2, 2) ?? return invalidDate();
            ss = @as(i32, @intCast(s_m.val));
            pos += s_m.len;
        }
        if (hh > 23 || mm > 59 || ss > 59) return invalidDate();

        while (pos < s.len && isSpace(s[pos])) : (pos += 1) {}
        if (pos < s.len) {
            const tz_str = s[pos..];
            if (startsWithIgnoreCase(tz_str, "GMT") || startsWithIgnoreCase(tz_str, "UTC") || startsWithIgnoreCase(tz_str, "UT")) {
                tz_min = 0;
            } else if (tz_str.len >= 5 && (tz_str[0] == '+' || tz_str[0] == '-')) {
                const sign: i32 = if (tz_str[0] == '-') -1 else 1;
                const th = parseUintSlice(tz_str[1..], 2, 2) ?? return invalidDate();
                const tm = parseUintSlice(tz_str[3..], 2, 2) ?? return invalidDate();
                tz_min = sign * (@as(i32, @intCast(th.val)) * 60 + @as(i32, @intCast(tm.val)));
            } else if (startsWithIgnoreCase(tz_str, "IRST")) {
                tz_min = 210;
            } else if (startsWithIgnoreCase(tz_str, "IRDT")) {
                tz_min = 270;
            }
        }
    }

    const jdn = g2d(year, month, day);
    const ms = jdnAndTimeToEpochMs(jdn, hh, mm, ss, 0, tz_min);
    return fromEpochMsWithOffset(ms, tz_min);
}

/// Parses an HTTP RFC 7231 IMF-fixdate string (alias for `parseRFC2822`).
pub fn parseRFC7231(input: []const u8): DateTime {
    return parseRFC2822(input);
}

// ============================================================================
// SQL & Jalali Wire String Serializers
// ============================================================================

/// Formats `dt` as a Jalali SQL-style date string (`"1403-01-01"`).
pub fn formatJalaliSqlDate(allocator: std.mem.Allocator, dt: DateTime): ([]u8)! {
    if (!isValid(dt)) return error.InvalidDate;
    const p = decomposeJalali(dt);
    let out = std.ArrayList(u8).empty;
    errdefer out.deinit(allocator);
    try appendZeroPadded(&out, allocator, p.year, 4);
    try out.append(allocator, '-');
    try appendZeroPadded(&out, allocator, p.month + 1, 2);
    try out.append(allocator, '-');
    try appendZeroPadded(&out, allocator, p.day, 2);
    return try out.toOwnedSlice(allocator);
}

/// Formats `dt` as a Jalali slash-delimited string (`"1403/01/01"`), the standard Iranian form.
pub fn formatJalaliSlashDate(allocator: std.mem.Allocator, dt: DateTime): ([]u8)! {
    if (!isValid(dt)) return error.InvalidDate;
    const p = decomposeJalali(dt);
    let out = std.ArrayList(u8).empty;
    errdefer out.deinit(allocator);
    try appendZeroPadded(&out, allocator, p.year, 4);
    try out.append(allocator, '/');
    try appendZeroPadded(&out, allocator, p.month + 1, 2);
    try out.append(allocator, '/');
    try appendZeroPadded(&out, allocator, p.day, 2);
    return try out.toOwnedSlice(allocator);
}

/// Formats `dt` as a Jalali slash-delimited date-time string (`"1403/01/01 14:30:00"`).
pub fn formatJalaliSlashDateTime(allocator: std.mem.Allocator, dt: DateTime): ([]u8)! {
    if (!isValid(dt)) return error.InvalidDate;
    const p = decomposeJalali(dt);
    let out = std.ArrayList(u8).empty;
    errdefer out.deinit(allocator);
    try appendZeroPadded(&out, allocator, p.year, 4);
    try out.append(allocator, '/');
    try appendZeroPadded(&out, allocator, p.month + 1, 2);
    try out.append(allocator, '/');
    try appendZeroPadded(&out, allocator, p.day, 2);
    try out.append(allocator, ' ');
    try appendZeroPadded(&out, allocator, p.hours, 2);
    try out.append(allocator, ':');
    try appendZeroPadded(&out, allocator, p.minutes, 2);
    try out.append(allocator, ':');
    try appendZeroPadded(&out, allocator, p.seconds, 2);
    return try out.toOwnedSlice(allocator);
}
