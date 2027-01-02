// RFC 7230/7231 HTTP header parsing utilities and IMF-fixdate / RFC 850 / asctime HTTP-date codec.
// Ported 1:1 from crates.io/http-types@2.12.0 src/parse_utils.rs & src/utils/date.rs.

import { eqIgnoreCase, isDigit, isAlpha, isAlnum } from "cap:ascii";
import { OwnedBytes } from "cap:col";

const std = @import("std");

// ============================================================================
// RFC 7230 Character Class Predicates
// ============================================================================

/// RFC 7230 Section 3.2.6 `tchar`:
/// `!` `#` `$` `%` `&` `'` `*` `+` `-` `.` `^` `_` `` ` `` `|` `~` DIGIT ALPHA
pub fn isTchar(b: u8): bool {
    if (isAlnum(b)) return true;
    switch (b) {
        '!', '#', '$', '%', '&', '\'', '*', '+', '-', '.', '^', '_', '`', '|', '~' => return true,
        else => return false,
    }
}

/// RFC 7230 Section 3.2.6 `VCHAR` (`0x21..=0x7E`).
pub fn isVchar(b: u8): bool {
    return b >= 0x21 && b <= 0x7E;
}

/// RFC 7230 Section 3.2.6 `obs-text` (`0x80..=0xFF`).
pub fn isObsText(b: u8): bool {
    return b >= 0x80;
}

/// RFC 7230 Section 3.2.3 optional whitespace (`SP` or `HTAB`).
pub fn isOws(b: u8): bool {
    return b == ' ' || b == '\t';
}

/// RFC 7230 Section 3.2.6 `qdtext` inside quoted-string.
pub fn isQdtext(b: u8): bool {
    return b == '\t' || b == ' ' || b == 0x21 || (b >= 0x23 && b <= 0x5B) || (b >= 0x5D && b <= 0x7E) || b >= 0x80;
}

/// Validate that `s` is a non-empty RFC 7230 `token`.
pub fn isValidToken(s: []const u8): bool {
    if (s.len == 0) return false;
    let i: usize = 0;
    while (i < s.len) {
        if (!isTchar(s[i])) return false;
        i += 1;
    }
    return true;
}

/// Validate that `s` is a valid RFC 7230 header field value (visible ASCII, SP, HTAB, obs-text).
pub fn isValidHeaderValue(s: []const u8): bool {
    let i: usize = 0;
    while (i < s.len) {
        const b = s[i];
        if (!(b == '\t' || (b >= 0x20 && b <= 0x7E) || b >= 0x80)) {
            return false;
        }
        i += 1;
    }
    return true;
}

/// Trim leading and trailing RFC 7230 optional whitespace (SP and HTAB).
pub fn trimOws(s: []const u8): []const u8 {
    let start: usize = 0;
    while (start < s.len && isOws(s[start])) {
        start += 1;
    }
    let end: usize = s.len;
    while (end > start && isOws(s[end - 1])) {
        end -= 1;
    }
    return s[start..end];
}

// ============================================================================
// Quoted-String, Quality Value (qvalue), and Parameter Parsing
// ============================================================================

/// Result of parsing a quoted string or token from the front of a slice.
pub struct ParsedSpan {
    pub value: []const u8,
    pub rest: []const u8,
}

/// Parse an RFC 7230 `quoted-string` starting with `"` and unescape `\"` / `\\` into `out`.
/// Returns the remaining slice after the closing `"`, or `null` on malformed input.
pub fn parseQuotedString(allocator: std.mem.Allocator, input: []const u8, out: *OwnedBytes): ([]const u8)? {
    * = allocator;
    if (input.len < 2 || input[0] != '"') return null;
    let i: usize = 1;
    while (i < input.len) {
        const b = input[i];
        if (b == '"') {
            return input[i + 1 .. input.len];
        }
        if (b == '\\') {
            i += 1;
            if (i >= input.len) return null;
            out.appendByte(input[i]) catch return null;
            i += 1;
        } else {
            out.appendByte(b) catch return null;
            i += 1;
        }
    }
    return null;
}

/// Parse a leading RFC 7230 `token` from `input`.
pub fn parseToken(input: []const u8): ParsedSpan? {
    let i: usize = 0;
    while (i < input.len && isTchar(input[i])) {
        i += 1;
    }
    if (i == 0) return null;
    return ParsedSpan {
        value: input[0..i],
        rest: input[i..input.len],
    };
}

/// Parse an RFC 7231 Section 5.3.1 `qvalue` (`0`..`1` with up to 3 decimal digits).
/// Returns `null` if invalid or out of `[0.0, 1.0]`.
pub fn parseQuality(raw: []const u8): f32? {
    const s = trimOws(raw);
    if (s.len == 0 || s.len > 5) return null;
    if (s[0] == '1') {
        if (s.len == 1) return 1.0;
        if (s[1] != '.') return null;
        let i: usize = 2;
        while (i < s.len) {
            if (s[i] != '0') return null;
            i += 1;
        }
        return 1.0;
    }
    if (s[0] == '0') {
        if (s.len == 1) return 0.0;
        if (s[1] != '.') return null;
        let val: f32 = 0.0;
        let scale: f32 = 0.1;
        let i: usize = 2;
        while (i < s.len) {
            if (!isDigit(s[i])) return null;
            val += @as(f32, @floatFromInt(s[i] - '0')) * scale;
            scale *= 0.1;
            i += 1;
        }
        return val;
    }
    return null;
}

/// Parse a `;q=<qvalue>` parameter suffix from a header entry (e.g. `"gzip;q=0.8"`).
/// Returns `{ item, quality }` where `quality` is `null` if no `;q=` parameter was present.
pub struct WeightedItem {
    pub item: []const u8,
    pub quality: f32?,
}

pub fn parseWeightedItem(raw: []const u8): WeightedItem? {
    const trimmed = trimOws(raw);
    if (trimmed.len == 0) return null;
    let semi: usize? = null;
    let i: usize = 0;
    while (i < trimmed.len) {
        if (trimmed[i] == ';') {
            semi = i;
            break;
        }
        i += 1;
    }
    if (semi == null) {
        return WeightedItem { item: trimmed, quality: null };
    }
    const item = trimOws(trimmed[0..semi.?]);
    if (item.len == 0) return null;
    const params = trimmed[semi.? + 1 .. trimmed.len];
    let q: f32? = null;
    let p_start: usize = 0;
    while (p_start <= params.len) {
        let p_end = p_start;
        while (p_end < params.len && params[p_end] != ';') {
            p_end += 1;
        }
        const pair = trimOws(params[p_start..p_end]);
        if (pair.len > 0) {
            let eq_pos: usize? = null;
            let k: usize = 0;
            while (k < pair.len) {
                if (pair[k] == '=') {
                    eq_pos = k;
                    break;
                }
                k += 1;
            }
            if (eq_pos != null) {
                const key = trimOws(pair[0..eq_pos.?]);
                const val = trimOws(pair[eq_pos.? + 1 .. pair.len]);
                if (eqIgnoreCase(key, "q")) {
                    const parsed_q = parseQuality(val);
                    if (parsed_q == null) return null;
                    q = parsed_q;
                }
            }
        }
        if (p_end >= params.len) break;
        p_start = p_end + 1;
    }
    return WeightedItem { item: item, quality: q };
}

/// Format a `qvalue` (`0.0..=1.0`) as `";q=0.xxx"` into `out` (skipping if `1.0`).
pub fn appendQualityParam(allocator: std.mem.Allocator, out: *OwnedBytes, q: f32?): !void {
    * = allocator;
    if (q == null) return;
    const qv = q.?;
    if (qv >= 0.9995) return;
    let clamped = qv;
    if (clamped < 0.0) clamped = 0.0;
    const milli: u32 = @intFromFloat(@round(clamped * 1000.0));
    try out.appendSlice(";q=0.");
    const d1: u8 = @intCast((milli / 100) % 10 + '0');
    const d2: u8 = @intCast((milli / 10) % 10 + '0');
    const d3: u8 = @intCast((milli % 10) + '0');
    try out.appendByte(d1);
    if (d2 != '0' || d3 != '0') {
        try out.appendByte(d2);
        if (d3 != '0') {
            try out.appendByte(d3);
        }
    }
}

/// Parse an unsigned 64-bit decimal integer from ASCII bytes.
pub fn parseU64(raw: []const u8): u64? {
    const s = trimOws(raw);
    if (s.len == 0) return null;
    let acc: u64 = 0;
    let i: usize = 0;
    while (i < s.len) {
        if (!isDigit(s[i])) return null;
        const d: u64 = @as(u64, s[i] - '0');
        if (acc > (18446744073709551615 - d) / 10) return null;
        acc = acc * 10 + d;
        i += 1;
    }
    return acc;
}

/// Append a `u64` in ASCII decimal to `out`.
pub fn appendU64(allocator: std.mem.Allocator, out: *OwnedBytes, val: u64): !void {
    * = allocator;
    let buf: [24]u8 = undefined;
    const s = std.fmt.bufPrint(&buf, "{d}", .{val}) catch return error.OutOfMemory;
    try out.appendSlice(s);
}

// ============================================================================
// RFC 7231 HTTP-Date (`HttpDateTime`) — IMF-fixdate / RFC 850 / asctime
// ============================================================================

const WEEKDAY_NAMES: [7][]const u8 = ["Sun", "Mon", "Tue", "Wed", "Thu", "Fri", "Sat"];
const MONTH_NAMES: [12][]const u8 = ["Jan", "Feb", "Mar", "Apr", "May", "Jun", "Jul", "Aug", "Sep", "Oct", "Nov", "Dec"];

/// UTC date-time representation used by HTTP date headers (`Date`, `Expires`,
/// `Last-Modified`, `If-Modified-Since`, `If-Unmodified-Since`, `Retry-After`).
pub struct HttpDateTime {
    pub year: u16,
    pub month: u8,    // 1..12
    pub day: u8,      // 1..31
    pub hour: u8,     // 0..23
    pub minute: u8,   // 0..59
    pub second: u8,   // 0..59

    /// Construct a validated `HttpDateTime`.
    pub static fn init(year: u16, month: u8, day: u8, hour: u8, minute: u8, second: u8): HttpDateTime? {
        if (year < 1970 || year > 9999) return null;
        if (month < 1 || month > 12) return null;
        const max_day = daysInMonth(year, month);
        if (day < 1 || day > max_day) return null;
        if (hour > 23 || minute > 59 || second > 59) return null;
        return HttpDateTime {
            year: year,
            month: month,
            day: day,
            hour: hour,
            minute: minute,
            second: second,
        };
    }

    /// Construct an `HttpDateTime` from Unix epoch seconds (UTC).
    pub static fn fromUnixSeconds(secs: i64): HttpDateTime {
        let s = secs;
        if (s < 0) s = 0;
        const sec: u8 = @intCast(@mod(s, 60));
        const total_min = @divFloor(s, 60);
        const min: u8 = @intCast(@mod(total_min, 60));
        const total_hr = @divFloor(total_min, 60);
        const hr: u8 = @intCast(@mod(total_hr, 24));
        const z = @divFloor(total_hr, 24) + 719468;
        const era = @divFloor(if (z >= 0) z else z - 146096, 146097);
        const doe: u64 = @intCast(z - era * 146097);
        const yoe: u64 = (doe - doe / 1460 + doe / 36524 - doe / 146096) / 365;
        const y: i64 = @as(i64, @intCast(yoe)) + era * 400;
        const doy: u64 = doe - (365 * yoe + yoe / 4 - yoe / 100);
        const mp: u64 = (5 * doy + 2) / 153;
        const d: u8 = @intCast(doy - (153 * mp + 2) / 5 + 1);
        const m: u8 = @intCast(if (mp < 10) mp + 3 else mp - 9);
        const final_year: u16 = @intCast(if (m <= 2) y + 1 else y);
        return HttpDateTime {
            year: final_year,
            month: m,
            day: d,
            hour: hr,
            minute: min,
            second: sec,
        };
    }

    /// Convert this `HttpDateTime` to Unix epoch seconds (UTC).
    pub fn toUnixSeconds(): i64 {
        let y: i64 = @as(i64, _.year);
        const m: i64 = @as(i64, _.month);
        const d: i64 = @as(i64, _.day);
        if (m <= 2) y -= 1;
        const era = @divFloor(if (y >= 0) y else y - 399, 400);
        const yoe: i64 = y - era * 400;
        const mp: i64 = if (m > 2) m - 3 else m + 9;
        const doy: i64 = @divFloor(153 * mp + 2, 5) + d - 1;
        const doe: i64 = yoe * 365 + @divFloor(yoe, 4) - @divFloor(yoe, 100) + doy;
        const days: i64 = era * 146097 + doe - 719468;
        return days * 86400 + @as(i64, _.hour) * 3600 + @as(i64, _.minute) * 60 + @as(i64, _.second);
    }

    /// Compute the day of week (`0 = Sun`, `1 = Mon`, ..., `6 = Sat`).
    pub fn weekday(): u8 {
        const days = @divFloor(_.toUnixSeconds(), 86400);
        // 1970-01-01 was Thursday (4)
        return @intCast(@mod(days + 4, 7));
    }

    /// Compare two `HttpDateTime` values chronologically (`-1`, `0`, `1`).
    pub fn cmp(other: HttpDateTime): i8 {
        const a = _.toUnixSeconds();
        const b = other.toUnixSeconds();
        if (a < b) return -1;
        if (a > b) return 1;
        return 0;
    }

    /// Check equality between two `HttpDateTime` values.
    pub fn eql(other: HttpDateTime): bool {
        return _.year == other.year
            && _.month == other.month
            && _.day == other.day
            && _.hour == other.hour
            && _.minute == other.minute
            && _.second == other.second;
    }

    /// Format this `HttpDateTime` as an RFC 7231 IMF-fixdate string into `buf` (29 bytes):
    /// `"Sun, 06 Nov 1994 08:49:37 GMT"`
    pub fn formatImf(buf: *[32]u8): []const u8 {
        const wd = WEEKDAY_NAMES[@as(usize, _.weekday())];
        const mo = MONTH_NAMES[@as(usize, _.month - 1)];
        const s = std.fmt.bufPrint(
            buf,
            "{s}, {d:0>2} {s} {d:0>4} {d:0>2}:{d:0>2}:{d:0>2} GMT",
            .{ wd, _.day, mo, _.year, _.hour, _.minute, _.second },
        ) catch return "";
        return s;
    }

    /// Parse an HTTP-date string supporting all three RFC 7231 formats:
    /// 1. IMF-fixdate: `"Sun, 06 Nov 1994 08:49:37 GMT"`
    /// 2. RFC 850:     `"Sunday, 06-Nov-94 08:49:37 GMT"`
    /// 3. asctime():   `"Sun Nov  6 08:49:37 1994"`
    pub static fn parse(raw: []const u8): HttpDateTime? {
        const s = trimOws(raw);
        if (s.len < 20) return null;
        // Format 1: IMF-fixdate (exact length 29, ends with " GMT", comma at index 3)
        if (s.len == 29 && s[3] == ',' && s[4] == ' ' && std.mem.eql(u8, s[25..29], " GMT")) {
            const day = parseTwoDigits(s[5..7]) orelse return null;
            if (s[7] != ' ') return null;
            const month = parseMonthName(s[8..11]) orelse return null;
            if (s[11] != ' ') return null;
            const year = parseFourDigits(s[12..16]) orelse return null;
            if (s[16] != ' ') return null;
            const hour = parseTwoDigits(s[17..19]) orelse return null;
            if (s[19] != ':') return null;
            const minute = parseTwoDigits(s[20..22]) orelse return null;
            if (s[22] != ':') return null;
            const second = parseTwoDigits(s[23..25]) orelse return null;
            return HttpDateTime.init(year, month, day, hour, minute, second);
        }
        // Format 2: RFC 850 ("Sunday, 06-Nov-94 08:49:37 GMT")
        let comma: usize? = null;
        let i: usize = 0;
        while (i < s.len) {
            if (s[i] == ',') {
                comma = i;
                break;
            }
            i += 1;
        }
        if (comma != null && comma.? + 2 < s.len && s[comma.? + 1] == ' ') {
            const rest = s[comma.? + 2 .. s.len];
            if (rest.len == 22 && rest[2] == '-' && rest[6] == '-' && rest[9] == ' ' && std.mem.eql(u8, rest[18..22], " GMT")) {
                const day = parseTwoDigits(rest[0..2]) orelse return null;
                const month = parseMonthName(rest[3..6]) orelse return null;
                const yy = parseTwoDigits(rest[7..9]) orelse return null;
                const year: u16 = if (yy >= 70) @as(u16, 1900) + @as(u16, yy) else @as(u16, 2000) + @as(u16, yy);
                const hour = parseTwoDigits(rest[10..12]) orelse return null;
                if (rest[12] != ':') return null;
                const minute = parseTwoDigits(rest[13..15]) orelse return null;
                if (rest[15] != ':') return null;
                const second = parseTwoDigits(rest[16..18]) orelse return null;
                return HttpDateTime.init(year, month, day, hour, minute, second);
            }
        }
        // Format 3: ANSI C's asctime() ("Sun Nov  6 08:49:37 1994")
        if (s.len == 24 && s[3] == ' ' && s[7] == ' ' && s[10] == ' ' && s[19] == ' ') {
            const month = parseMonthName(s[4..7]) orelse return null;
            let day: u8 = 0;
            if (s[8] == ' ') {
                if (!isDigit(s[9])) return null;
                day = s[9] - '0';
            } else {
                day = parseTwoDigits(s[8..10]) orelse return null;
            }
            const hour = parseTwoDigits(s[11..13]) orelse return null;
            if (s[13] != ':') return null;
            const minute = parseTwoDigits(s[14..16]) orelse return null;
            if (s[16] != ':') return null;
            const second = parseTwoDigits(s[17..19]) orelse return null;
            const year = parseFourDigits(s[20..24]) orelse return null;
            return HttpDateTime.init(year, month, day, hour, minute, second);
        }
        return null;
    }
}

fn isLeapYear(y: u16): bool {
    return (y % 4 == 0 && y % 100 != 0) || (y % 400 == 0);
}

fn daysInMonth(y: u16, m: u8): u8 {
    switch (m) {
        1, 3, 5, 7, 8, 10, 12 => return 31,
        4, 6, 9, 11 => return 30,
        2 => return if (isLeapYear(y)) 29 else 28,
        else => return 0,
    }
}

fn parseTwoDigits(s: []const u8): u8? {
    if (s.len != 2 || !isDigit(s[0]) || !isDigit(s[1])) return null;
    return (s[0] - '0') * 10 + (s[1] - '0');
}

fn parseFourDigits(s: []const u8): u16? {
    if (s.len != 4) return null;
    if (!isDigit(s[0]) || !isDigit(s[1]) || !isDigit(s[2]) || !isDigit(s[3])) return null;
    return @as(u16, s[0] - '0') * 1000
        + @as(u16, s[1] - '0') * 100
        + @as(u16, s[2] - '0') * 10
        + @as(u16, s[3] - '0');
}

fn parseMonthName(s: []const u8): u8? {
    if (s.len != 3) return null;
    let i: usize = 0;
    while (i < 12) {
        if (eqIgnoreCase(s, MONTH_NAMES[i])) {
            return @intCast(i + 1);
        }
        i += 1;
    }
    return null;
}

/// Convenience helper: parse an HTTP-date string (`http_types::utils::parse_http_date`).
pub fn parseHttpDate(raw: []const u8): HttpDateTime? {
    return HttpDateTime.parse(raw);
}

/// Convenience helper: format an `HttpDateTime` as an IMF-fixdate string into `buf`.
pub fn fmtHttpDate(dt: HttpDateTime, buf: *[32]u8): []const u8 {
    return dt.formatImf(buf);
}
