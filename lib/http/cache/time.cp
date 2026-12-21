// Source: Absorbed and extended from /data/dev/capsurf/_ref/moli/moli-http-cache/src/time.rs | Synced: 2026-12-03
// packages/http-cache/src/time.cp — Stable hashing, unique suffix generation, wall clock, and RFC 9110 HTTP-date parser.

const std = @import("std");
import { Hash } from "cap:hash";
import { CacheError, trimAscii, eqIgnoreAsciiCase, isHttpWhitespace } from "./types.cp";

let unique_suffix_counter: std.atomic.Value(u64) = std.atomic.Value(u64).init(1);

/// Stable 64-bit cache hash (using cap:hash Wyhash with fixed seed 0).
pub fn stableCacheHash(input: string): u64 {
    return Hash.wyhash(input, 0);
}

/// Formats a 64-bit hash into a 16-char lowercase hex string in caller buffer.
pub fn formatHex64(val: u64, out: *[16]u8): string {
    const hex_chars = "0123456789abcdef";
    let i: usize = 0;
    while (i < 16) {
        const shift: u6 = @intCast((15 - i) * 4);
        const nibble: usize = @intCast((val >> shift) & 0x0F);
        out.*[i] = hex_chars[nibble];
        i += 1;
    }
    return out.*[0..16];
}

/// Allocates a 16-char lowercase hex cache key for a URL or composite key.
pub fn keyForUrlAlloc(alloc: std.mem.Allocator, url: string): ([]u8) ! CacheError {
    const h = stableCacheHash(url);
    let out = unsafe { alloc.alloc(u8, 16) } catch return CacheError.OutOfMemory;
    let tmp: [16]u8 = undefined;
    const hex = formatHex64(h, &tmp);
    let i: usize = 0;
    while (i < 16) {
        out[i] = hex[i];
        i += 1;
    }
    return out;
}

/// Returns current wall clock time in Unix milliseconds.
pub fn unixNowMs(): u64 {
    if (@import("builtin").os.tag == .linux) {
        let ts: std.os.linux.timespec = undefined;
        const rc = std.os.linux.clock_gettime(.REALTIME, &ts);
        if (rc == 0 && ts.sec >= 0) {
            const sec_ms: u64 = @as(u64, @intCast(ts.sec)) * 1000;
            const nsec_ms: u64 = @as(u64, @intCast(ts.nsec)) / 1000000;
            return sec_ms + nsec_ms;
        }
    }
    return 0;
}

/// Generates a unique collision-resistant suffix for temp metadata and body filenames.
pub fn uniqueSuffixAlloc(alloc: std.mem.Allocator): ([]u8) ! CacheError {
    const now = unixNowMs();
    const seq = unique_suffix_counter.fetchAdd(1, .monotonic);
    return std.fmt.allocPrint(alloc, "{d}-{d}", .{ now, seq }) catch return CacheError.OutOfMemory;
}

// ---------------------------------------------------------------------------
// RFC 9110 §5.6.7 HTTP-date Parser (IMF-fixdate, RFC 850, ANSI C asctime)
// ---------------------------------------------------------------------------

fn floorDiv(a: i64, b: i64): i64 {
    const q = @divTrunc(a, b);
    const r = @rem(a, b);
    if (r < 0) return q - 1;
    return q;
}

fn isLeapYear(y: i32): bool {
    return (@mod(y, 4) == 0 && @mod(y, 100) != 0) || (@mod(y, 400) == 0);
}

fn daysInMonth(y: i32, m: u8): u8 {
    if (m == 1 || m == 3 || m == 5 || m == 7 || m == 8 || m == 10 || m == 12) return 31;
    if (m == 4 || m == 6 || m == 9 || m == 11) return 30;
    if (m == 2) return if (isLeapYear(y)) 29 else 28;
    return 0;
}

fn parseMonth3(s: string): u8? {
    if (s.len != 3) return null;
    if (eqIgnoreAsciiCase(s, "Jan")) return 1;
    if (eqIgnoreAsciiCase(s, "Feb")) return 2;
    if (eqIgnoreAsciiCase(s, "Mar")) return 3;
    if (eqIgnoreAsciiCase(s, "Apr")) return 4;
    if (eqIgnoreAsciiCase(s, "May")) return 5;
    if (eqIgnoreAsciiCase(s, "Jun")) return 6;
    if (eqIgnoreAsciiCase(s, "Jul")) return 7;
    if (eqIgnoreAsciiCase(s, "Aug")) return 8;
    if (eqIgnoreAsciiCase(s, "Sep")) return 9;
    if (eqIgnoreAsciiCase(s, "Oct")) return 10;
    if (eqIgnoreAsciiCase(s, "Nov")) return 11;
    if (eqIgnoreAsciiCase(s, "Dec")) return 12;
    return null;
}

fn parse2Digits(s: string): u8? {
    if (s.len != 2) return null;
    if (s[0] < '0' || s[0] > '9' || s[1] < '0' || s[1] > '9') return null;
    return (s[0] - '0') * 10 + (s[1] - '0');
}

fn parse4Digits(s: string): u32? {
    if (s.len != 4) return null;
    let acc: u32 = 0;
    let i: usize = 0;
    while (i < 4) {
        if (s[i] < '0' || s[i] > '9') return null;
        acc = acc * 10 + @as(u32, s[i] - '0');
        i += 1;
    }
    return acc;
}

fn civilToUnixMs(year: i32, month: u8, day: u8, hour: u8, minute: u8, second: u8): u64? {
    if (month < 1 || month > 12) return null;
    if (day < 1 || day > daysInMonth(year, month)) return null;
    if (hour > 23 || minute > 59 || second > 59) return null;
    if (year < 1970) return null;

    let y: i64 = @as(i64, year);
    const m: i64 = @as(i64, month);
    const d: i64 = @as(i64, day);
    if (m <= 2) y -= 1;
    const era = floorDiv(y, 400);
    const yoe: u64 = @intCast(y - era * 400);
    const m_adj: u64 = @intCast(if (m > 2) m - 3 else m + 9);
    const doy: u64 = (m_adj * 153 + 2) / 5 + @as(u64, @intCast(d)) - 1;
    const doe: u64 = yoe * 365 + yoe / 4 - yoe / 100 + doy;
    const days: i64 = era * 146097 + @as(i64, @intCast(doe)) - 719468;
    const secs: i64 = days * 86400 + @as(i64, hour) * 3600 + @as(i64, minute) * 60 + @as(i64, second);
    if (secs < 0) return null;
    return @as(u64, @intCast(secs)) * 1000;
}

/// Parses an HTTP-date in any of the three RFC 9110 §5.6.7 formats:
///   1. IMF-fixdate: `Sun, 06 Nov 1994 08:49:37 GMT`
///   2. obsolete RFC 850: `Sunday, 06-Nov-94 08:49:37 GMT`
///   3. ANSI C asctime: `Sun Nov  6 08:49:37 1994`
/// Returns Unix epoch milliseconds, or `null` if invalid or before 1970-01-01.
pub fn parseHttpDateUnixMs(raw: string): u64? {
    const s = trimAscii(raw);
    if (s.len < 20) return null;

    // 1. IMF-fixdate: "Sun, 06 Nov 1994 08:49:37 GMT" (29 chars)
    if (s.len == 29 && s[3] == ',' && s[4] == ' ' && s[7] == ' ' && s[11] == ' ' &&
        s[16] == ' ' && s[19] == ':' && s[22] == ':' && s[25] == ' ' &&
        eqIgnoreAsciiCase(s[26..29], "GMT"))
    {
        const day = parse2Digits(s[5..7]) ?? return null;
        const month = parseMonth3(s[8..11]) ?? return null;
        const year_u = parse4Digits(s[12..16]) ?? return null;
        const hour = parse2Digits(s[17..19]) ?? return null;
        const minute = parse2Digits(s[20..22]) ?? return null;
        const second = parse2Digits(s[23..25]) ?? return null;
        return civilToUnixMs(@intCast(year_u), month, day, hour, minute, second);
    }

    // 2. RFC 850: "Sunday, 06-Nov-94 08:49:37 GMT"
    let comma_idx: usize? = null;
    let i: usize = 0;
    while (i < s.len) {
        if (s[i] == ',') {
            comma_idx = i;
            break;
        }
        i += 1;
    }
    if (comma_idx != null) {
        const after_comma = trimAscii(s[comma_idx.? + 1 .. s.len]);
        // Expected: "DD-Mon-YY HH:MM:SS GMT" (22 chars)
        if (after_comma.len == 22 && after_comma[2] == '-' && after_comma[6] == '-' &&
            after_comma[9] == ' ' && after_comma[12] == ':' && after_comma[15] == ':' &&
            after_comma[18] == ' ' && eqIgnoreAsciiCase(after_comma[19..22], "GMT"))
        {
            const day = parse2Digits(after_comma[0..2]) ?? return null;
            const month = parseMonth3(after_comma[3..6]) ?? return null;
            const yy = parse2Digits(after_comma[7..9]) ?? return null;
            const year: i32 = if (yy >= 70) (1900 + @as(i32, yy)) else (2000 + @as(i32, yy));
            const hour = parse2Digits(after_comma[10..12]) ?? return null;
            const minute = parse2Digits(after_comma[13..15]) ?? return null;
            const second = parse2Digits(after_comma[16..18]) ?? return null;
            return civilToUnixMs(year, month, day, hour, minute, second);
        }
        return null;
    }

    // 3. ANSI C asctime: "Sun Nov  6 08:49:37 1994" (24 chars)
    if (s.len == 24 && s[3] == ' ' && s[7] == ' ' && s[10] == ' ' &&
        s[13] == ':' && s[16] == ':' && s[19] == ' ')
    {
        const month = parseMonth3(s[4..7]) ?? return null;
        let day: u8 = 0;
        if (s[8] == ' ') {
            if (s[9] < '0' || s[9] > '9') return null;
            day = s[9] - '0';
        } else {
            day = parse2Digits(s[8..10]) ?? return null;
        }
        const hour = parse2Digits(s[11..13]) ?? return null;
        const minute = parse2Digits(s[14..16]) ?? return null;
        const second = parse2Digits(s[17..19]) ?? return null;
        const year_u = parse4Digits(s[20..24]) ?? return null;
        return civilToUnixMs(@intCast(year_u), month, day, hour, minute, second);
    }

    return null;
}

/// Formats a Unix millisecond timestamp as an RFC 9110 IMF-fixdate (`Sun, 06 Nov 1994 08:49:37 GMT`).
pub fn formatHttpDateUnixMs(unix_ms: u64, out: *[29]u8): string {
    const epoch: i64 = @intCast(unix_ms / 1000);
    const days = floorDiv(epoch, 86400);
    const secs_in_day: u32 = @intCast(epoch - days * 86400);
    const hour: u8 = @intCast(secs_in_day / 3600);
    const rem_h = secs_in_day % 3600;
    const minute: u8 = @intCast(rem_h / 60);
    const second: u8 = @intCast(rem_h % 60);

    const z = days + 719468;
    const era = floorDiv(z, 146097);
    const doe: u64 = @intCast(z - era * 146097);
    const yoe: u64 = (doe - doe / 1460 + doe / 36524 - doe / 146096) / 365;
    let y: i64 = @as(i64, @intCast(yoe)) + era * 400;
    const doy: u64 = doe - (yoe * 365 + yoe / 4 - yoe / 100);
    const mp: u64 = (doy * 5 + 2) / 153;
    const day: u8 = @intCast(doy - (mp * 153 + 2) / 5 + 1);
    const month: u8 = @intCast(if (mp < 10) mp + 3 else mp - 9);
    if (month <= 2) y += 1;

    const wd_raw = @mod(days + 4, 7);
    const wd: usize = @intCast(if (wd_raw < 0) wd_raw + 7 else wd_raw);

    const w = if (wd == 0) "Sun" else if (wd == 1) "Mon" else if (wd == 2) "Tue" else if (wd == 3) "Wed" else if (wd == 4) "Thu" else if (wd == 5) "Fri" else "Sat";
    const m = if (month == 1) "Jan" else if (month == 2) "Feb" else if (month == 3) "Mar" else if (month == 4) "Apr" else if (month == 5) "May" else if (month == 6) "Jun" else if (month == 7) "Jul" else if (month == 8) "Aug" else if (month == 9) "Sep" else if (month == 10) "Oct" else if (month == 11) "Nov" else "Dec";

    out.*[0] = w[0];
    out.*[1] = w[1];
    out.*[2] = w[2];
    out.*[3] = ',';
    out.*[4] = ' ';
    out.*[5] = '0' + (day / 10);
    out.*[6] = '0' + (day % 10);
    out.*[7] = ' ';
    out.*[8] = m[0];
    out.*[9] = m[1];
    out.*[10] = m[2];
    out.*[11] = ' ';
    const y_u: u32 = if (y < 0) 0 else @intCast(y);
    out.*[12] = '0' + @as(u8, @intCast((y_u / 1000) % 10));
    out.*[13] = '0' + @as(u8, @intCast((y_u / 100) % 10));
    out.*[14] = '0' + @as(u8, @intCast((y_u / 10) % 10));
    out.*[15] = '0' + @as(u8, @intCast(y_u % 10));
    out.*[16] = ' ';
    out.*[17] = '0' + (hour / 10);
    out.*[18] = '0' + (hour % 10);
    out.*[19] = ':';
    out.*[20] = '0' + (minute / 10);
    out.*[21] = '0' + (minute % 10);
    out.*[22] = ':';
    out.*[23] = '0' + (second / 10);
    out.*[24] = '0' + (second % 10);
    out.*[25] = ' ';
    out.*[26] = 'G';
    out.*[27] = 'M';
    out.*[28] = 'T';
    return out.*[0..29];
}
