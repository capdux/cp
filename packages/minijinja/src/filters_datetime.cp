// Pure-calendar date/time formatting filters for MiniJinja (`strftime`, `dateformat`,
// `timeformat`, `datetimeformat`, ISO-8601 parsing, relative time formatting).
// Uses Howard Hinnant's civil-from-days algorithm with zero external time dependencies.
// Mirrors `minijinja-contrib/src/filters/datetime.rs`.

const std = @import("std");
import { isDigit } from "cap:ascii";
import { MjError, ErrorKind, Result } from "./error.cp";
import { Value } from "./value/value_core.cp";
import { SplitArgs } from "./value/value_argtypes.cp";

/// Broken-down UTC calendar date and time.
pub struct CivilDateTime {
    year: i32 = 1970,
    month: u8 = 1,
    day: u8 = 1,
    hour: u8 = 0,
    minute: u8 = 0,
    second: u8 = 0,
    weekday: u8 = 4, // 0=Sun..6=Sat (1970-01-01 was Thursday = 4)
    yearday: u16 = 1, // 1..366

    /// Converts a Unix timestamp (seconds since 1970-01-01T00:00:00Z) to `CivilDateTime`.
    pub static fn fromUnixSeconds(ts: i64): CivilDateTime {
        const secs_per_day: i64 = 86400;
        const days = @divFloor(ts, secs_per_day);
        const rem = @mod(ts, secs_per_day);

        const hour: u8 = (@divTrunc(rem, 3600)) as u8;
        const minute: u8 = (@divTrunc(@mod(rem, 3600), 60)) as u8;
        const second: u8 = (@mod(rem, 60)) as u8;

        // Howard Hinnant civil_from_days
        const z = days + 719468;
        const era = @divFloor(if (z >= 0) z else z - 146096, 146097);
        const doe: u64 = (z - era * 146097) as u64;
        const yoe: u64 = (doe - doe / 1460 + doe / 36524 - doe / 146096) / 365;
        let y: i64 = (yoe as i64) + era * 400;
        const doy: u64 = doe - (365 * yoe + yoe / 4 - yoe / 100);
        const mp: u64 = (5 * doy + 2) / 153;
        const d: u8 = (doy - (153 * mp + 2) / 5 + 1) as u8;
        const m: u8 = (if (mp < 10) mp + 3 else mp - 9) as u8;
        if (m <= 2) y += 1;

        const wd_raw = @mod(days + 4, 7);
        const weekday: u8 = wd_raw as u8;
        const yday = computeDayOfYear(y as i32, m, d);

        return CivilDateTime{
            year: y as i32,
            month: m,
            day: d,
            hour: hour,
            minute: minute,
            second: second,
            weekday: weekday,
            yearday: yday,
        };
    }

    /// Converts this `CivilDateTime` back to Unix timestamp seconds.
    pub fn toUnixSeconds(): i64 {
        let y: i64 = i64(_.year);
        const m: i64 = i64(_.month);
        const d: i64 = i64(_.day);
        if (m <= 2) y -= 1;
        const era = @divFloor(if (y >= 0) y else y - 399, 400);
        const yoe: u64 = (y - era * 400) as u64;
        const adj_m: u64 = if (m > 2) (m - 3) as u64 else (m + 9) as u64;
        const doy: u64 = (153 * adj_m + 2) / 5 + (d as u64) - 1;
        const doe: u64 = yoe * 365 + yoe / 4 - yoe / 100 + doy;
        const days = era * 146097 + (doe as i64) - 719468;
        return days * 86400 + i64(_.hour) * 3600 + i64(_.minute) * 60 + i64(_.second);
    }

    /// Parses an ISO-8601 date or datetime string (`YYYY-MM-DD` or `YYYY-MM-DDTHH:MM:SS[Z]`).
    pub static fn parseIso8601(s: []const u8): CivilDateTime? {
        if (s.len < 10) return null;
        if (s[4] != '-' || s[7] != '-') return null;
        const year = parseFixedInt(s[0..4]) ?? return null;
        const month = parseFixedInt(s[5..7]) ?? return null;
        const day = parseFixedInt(s[8..10]) ?? return null;
        if (month < 1 || month > 12 || day < 1 || day > 31) return null;

        let hour: i32 = 0;
        let minute: i32 = 0;
        let second: i32 = 0;
        if (s.len >= 19 && (s[10] == 'T' || s[10] == 't' || s[10] == ' ')) {
            if (s[13] != ':' || s[16] != ':') return null;
            hour = parseFixedInt(s[11..13]) ?? return null;
            minute = parseFixedInt(s[14..16]) ?? return null;
            second = parseFixedInt(s[17..19]) ?? return null;
            if (hour < 0 || hour > 23 || minute < 0 || minute > 59 || second < 0 || second > 60) return null;
        }
        let dt = CivilDateTime{
            year: year,
            month: month as u8,
            day: day as u8,
            hour: hour as u8,
            minute: minute as u8,
            second: second as u8,
        };
        const ts = dt.toUnixSeconds();
        return CivilDateTime.fromUnixSeconds(ts);
    }

    /// Formats this datetime using strftime directives (`%Y`, `%m`, `%d`, `%H`, `%M`, `%S`,
    /// `%a`, `%A`, `%b`, `%B`, `%I`, `%p`, `%j`, `%w`, `%F`, `%T`, `%%`).
    pub fn formatStrftimeAlloc(alloc: std.mem.Allocator, fmt_str: []const u8): ([]u8)! {
        let out: std.ArrayListUnmanaged(u8) = .empty;
        errdefer out.deinit(alloc);

        let i: usize = 0;
        while (i < fmt_str.len) {
            if (fmt_str[i] != '%' || i + 1 >= fmt_str.len) {
                out.append(alloc, fmt_str[i])?;
                i += 1;
                continue;
            }
            const code = fmt_str[i + 1];
            i += 2;
            switch (code) {
                '%' => out.append(alloc, '%')?,
                'Y' => {
                    const abs_y: u32 = if (_.year < 0) ((-_.year) as u32) else (_.year as u32);
                    if (_.year < 0) out.append(alloc, '-')?;
                    const s = std.fmt.allocPrint(alloc, "{d:0>4}", .{abs_y})?;
                    defer alloc.free(s);
                    out.appendSlice(alloc, s)?;
                },
                'y' => {
                    const yy = @mod(if (_.year < 0) -_.year else _.year, 100);
                    const s = std.fmt.allocPrint(alloc, "{d:0>2}", .{yy})?;
                    defer alloc.free(s);
                    out.appendSlice(alloc, s)?;
                },
                'm' => appendTwoDigits(alloc, *out, _.month)?,
                'd' => appendTwoDigits(alloc, *out, _.day)?,
                'H' => appendTwoDigits(alloc, *out, _.hour)?,
                'M' => appendTwoDigits(alloc, *out, _.minute)?,
                'S' => appendTwoDigits(alloc, *out, _.second)?,
                'I' => {
                    const h12: u8 = if (_.hour == 0) 12 else if (_.hour > 12) _.hour - 12 else _.hour;
                    appendTwoDigits(alloc, *out, h12)?;
                },
                'p' => out.appendSlice(alloc, if (_.hour < 12) "AM" else "PM")?,
                'w' => out.append(alloc, '0' + _.weekday)?,
                'j' => {
                    const s = std.fmt.allocPrint(alloc, "{d:0>3}", .{_.yearday})?;
                    defer alloc.free(s);
                    out.appendSlice(alloc, s)?;
                },
                'a' => out.appendSlice(alloc, shortWeekdayName(_.weekday))?,
                'A' => out.appendSlice(alloc, fullWeekdayName(_.weekday))?,
                'b', 'h' => out.appendSlice(alloc, shortMonthName(_.month))?,
                'B' => out.appendSlice(alloc, fullMonthName(_.month))?,
                'F' => {
                    const abs_y: u32 = if (_.year < 0) ((-_.year) as u32) else (_.year as u32);
                    if (_.year < 0) out.append(alloc, '-')?;
                    const s = std.fmt.allocPrint(alloc, "{d:0>4}-{d:0>2}-{d:0>2}", .{ abs_y, _.month, _.day })?;
                    defer alloc.free(s);
                    out.appendSlice(alloc, s)?;
                },
                'T' => {
                    const s = std.fmt.allocPrint(alloc, "{d:0>2}:{d:0>2}:{d:0>2}", .{ _.hour, _.minute, _.second })?;
                    defer alloc.free(s);
                    out.appendSlice(alloc, s)?;
                },
                else => {
                    out.append(alloc, '%')?;
                    out.append(alloc, code)?;
                },
            }
        }
        return out.toOwnedSlice(alloc);
    }
}

fn appendTwoDigits(alloc: std.mem.Allocator, out: *std.ArrayListUnmanaged(u8), v: u8)! {
    const buf: [2]u8 = ['0' + (v / 10), '0' + (v % 10)];
    out.appendSlice(alloc, buf[0..2])?;
}

fn parseFixedInt(s: []const u8): i32? {
    let val: i32 = 0;
    let i: usize = 0;
    while (i < s.len) : (i += 1) {
        if (!isDigit(s[i])) return null;
        val = val * 10 + i32(s[i] - '0');
    }
    return val;
}

pub fn isLeapYear(year: i32): bool {
    return (@mod(year, 4) == 0 && @mod(year, 100) != 0) || @mod(year, 400) == 0;
}

fn computeDayOfYear(year: i32, month: u8, day: u8): u16 {
    const cum_days: [12]u16 = [0, 31, 59, 90, 120, 151, 181, 212, 243, 273, 304, 334];
    const m_idx: usize = if (month >= 1 && month <= 12) usize(month - 1) else 0;
    let total = cum_days[m_idx] + u16(day);
    if (month > 2 && isLeapYear(year)) total += 1;
    return total;
}

fn shortWeekdayName(wd: u8): []const u8 {
    switch (wd) {
        0 => return "Sun",
        1 => return "Mon",
        2 => return "Tue",
        3 => return "Wed",
        4 => return "Thu",
        5 => return "Fri",
        6 => return "Sat",
        else => return "Sun",
    }
}

fn fullWeekdayName(wd: u8): []const u8 {
    switch (wd) {
        0 => return "Sunday",
        1 => return "Monday",
        2 => return "Tuesday",
        3 => return "Wednesday",
        4 => return "Thursday",
        5 => return "Friday",
        6 => return "Saturday",
        else => return "Sunday",
    }
}

fn shortMonthName(m: u8): []const u8 {
    switch (m) {
        1 => return "Jan",
        2 => return "Feb",
        3 => return "Mar",
        4 => return "Apr",
        5 => return "May",
        6 => return "Jun",
        7 => return "Jul",
        8 => return "Aug",
        9 => return "Sep",
        10 => return "Oct",
        11 => return "Nov",
        12 => return "Dec",
        else => return "Jan",
    }
}

fn fullMonthName(m: u8): []const u8 {
    switch (m) {
        1 => return "January",
        2 => return "February",
        3 => return "March",
        4 => return "April",
        5 => return "May",
        6 => return "June",
        7 => return "July",
        8 => return "August",
        9 => return "September",
        10 => return "October",
        11 => return "November",
        12 => return "December",
        else => return "January",
    }
}

/// Extracts a `CivilDateTime` from a Unix timestamp integer/float or ISO-8601 string `Value`.
pub fn valueToDateTime(val: Value): Result(CivilDateTime) {
    if (ts := val.asI64()) {
        return Result(CivilDateTime){ .Ok = CivilDateTime.fromUnixSeconds(ts) };
    }
    if (f := val.asF64()) {
        const ts: i64 = @intFromFloat(f);
        return Result(CivilDateTime){ .Ok = CivilDateTime.fromUnixSeconds(ts) };
    }
    if (s := val.asStr()) {
        if (dt := CivilDateTime.parseIso8601(s)) {
            return Result(CivilDateTime){ .Ok = dt };
        }
        return Result(CivilDateTime){ .Err = MjError.invalidOperation("invalid ISO-8601 datetime string") };
    }
    return Result(CivilDateTime){ .Err = MjError.invalidOperation("expected Unix timestamp or ISO-8601 string") };
}

/// `datetimeformat` filter: formats a timestamp or ISO-8601 string using strftime directives.
pub fn filterDatetimeFormat(alloc: std.mem.Allocator, val: Value, args: []const Value): Result(Value) {
    let sa = SplitArgs.fromSlice(args);
    defer sa.deinit(alloc);
    const fmt_str = sa.getStrArg(0, "format") ?? "%Y-%m-%d %H:%M:%S";
    const dt_res = valueToDateTime(val);
    if (dt_res.isErr()) return Result(Value){ .Err = dt_res.unwrapErr() };
    const formatted = dt_res.unwrap().formatStrftimeAlloc(alloc, fmt_str) catch {
        return Result(Value){ .Err = MjError.new(ErrorKind.InternalError, "out of memory") };
    };
    return Result(Value){ .Ok = Value.fromStrTake(formatted) };
}

/// `dateformat` filter: formats the date portion (`%Y-%m-%d` by default).
pub fn filterDateFormat(alloc: std.mem.Allocator, val: Value, args: []const Value): Result(Value) {
    let sa = SplitArgs.fromSlice(args);
    defer sa.deinit(alloc);
    const fmt_str = sa.getStrArg(0, "format") ?? "%Y-%m-%d";
    const dt_res = valueToDateTime(val);
    if (dt_res.isErr()) return Result(Value){ .Err = dt_res.unwrapErr() };
    const formatted = dt_res.unwrap().formatStrftimeAlloc(alloc, fmt_str) catch {
        return Result(Value){ .Err = MjError.new(ErrorKind.InternalError, "out of memory") };
    };
    return Result(Value){ .Ok = Value.fromStrTake(formatted) };
}

/// `timeformat` filter: formats the time portion (`%H:%M:%S` by default).
pub fn filterTimeFormat(alloc: std.mem.Allocator, val: Value, args: []const Value): Result(Value) {
    let sa = SplitArgs.fromSlice(args);
    defer sa.deinit(alloc);
    const fmt_str = sa.getStrArg(0, "format") ?? "%H:%M:%S";
    const dt_res = valueToDateTime(val);
    if (dt_res.isErr()) return Result(Value){ .Err = dt_res.unwrapErr() };
    const formatted = dt_res.unwrap().formatStrftimeAlloc(alloc, fmt_str) catch {
        return Result(Value){ .Err = MjError.new(ErrorKind.InternalError, "out of memory") };
    };
    return Result(Value){ .Ok = Value.fromStrTake(formatted) };
}

/// Formats a duration in seconds as a human-readable relative string (`"5 minutes ago"`, `"in 2 hours"`).
pub fn formatRelativeSecondsAlloc(alloc: std.mem.Allocator, delta_seconds: i64): ([]u8)! {
    const past = delta_seconds < 0;
    const abs_s: u64 = if (past) ((-delta_seconds) as u64) else (delta_seconds as u64);
    if (abs_s < 5) return alloc.dupe(u8, "just now");

    let count: u64 = abs_s;
    let unit: []const u8 = "second";
    if (abs_s >= 31536000) {
        count = abs_s / 31536000;
        unit = "year";
    } else if (abs_s >= 2592000) {
        count = abs_s / 2592000;
        unit = "month";
    } else if (abs_s >= 86400) {
        count = abs_s / 86400;
        unit = "day";
    } else if (abs_s >= 3600) {
        count = abs_s / 3600;
        unit = "hour";
    } else if (abs_s >= 60) {
        count = abs_s / 60;
        unit = "minute";
    }
    const plural: []const u8 = if (count == 1) "" else "s";
    if (past) {
        return std.fmt.allocPrint(alloc, "{d} {s}{s} ago", .{ count, unit, plural });
    }
    return std.fmt.allocPrint(alloc, "in {d} {s}{s}", .{ count, unit, plural });
}
