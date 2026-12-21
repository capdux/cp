const std = @import("std");

import { OwnedBytes } from "cap:col";

pub struct Options {
    date1904: bool = false,
    dateNF: ([]const u8)? = null,
}

pub struct DateCode {
    D: i64 = 0,
    T: i64 = 0,
    u: f64 = 0.0,
    y: i32 = 0,
    m: i32 = 0,
    d: i32 = 0,
    H: i32 = 0,
    M: i32 = 0,
    S: i32 = 0,
    q: i32 = 0,
}

pub const DAYS_SHORT: [7][]const u8 = .{ "Sun", "Mon", "Tue", "Wed", "Thu", "Fri", "Sat" };
pub const DAYS_LONG: [7][]const u8 = .{ "Sunday", "Monday", "Tuesday", "Wednesday", "Thursday", "Friday", "Saturday" };

pub const MONTHS_LETTER: [12][]const u8 = .{ "J", "F", "M", "A", "M", "J", "J", "A", "S", "O", "N", "D" };
pub const MONTHS_SHORT: [12][]const u8 = .{ "Jan", "Feb", "Mar", "Apr", "May", "Jun", "Jul", "Aug", "Sep", "Oct", "Nov", "Dec" };
pub const MONTHS_LONG: [12][]const u8 = .{
    "January", "February", "March", "April", "May", "June",
    "July", "August", "September", "October", "November", "December"
};

fn isLeapYear(y: i32): bool {
    if (@rem(y, 400) == 0) return true;
    if (@rem(y, 100) == 0) return false;
    return @rem(y, 4) == 0;
}

fn daysInMonth(y: i32, m: i32): i32 {
    return switch (m) {
        1, 3, 5, 7, 8, 10, 12 => 31,
        4, 6, 9, 11 => 30,
        2 => if (isLeapYear(y)) 29 else 28,
        else => 30,
    };
}

struct YmdDow {
    y: i32,
    m: i32,
    d: i32,
    dow: i32,
}

// Convert days since 1900-01-01 (day 1 = 1900-01-01, Monday) to Gregorian Y/M/D and day-of-week (0=Sun..6=Sat)
fn serialToGregorian(serial: i64): YmdDow {
    let rem = serial - 1;
    // 1900-01-01 was Monday (dow = 1)
    let dow: i32 = @intCast(@mod(rem + 1, 7));
    if (dow < 0) dow += 7;

    let y: i32 = 1900;
    while (true) {
        const yd: i64 = if (isLeapYear(y)) 366 else 365;
        if (rem < yd) break;
        rem -= yd;
        y += 1;
    }

    let m: i32 = 1;
    while (m <= 12) {
        const md: i64 = daysInMonth(y, m);
        if (rem < md) break;
        rem -= md;
        m += 1;
    }
    const d: i32 = @intCast(rem + 1);
    return YmdDow{ y: y, m: m, d: d, dow: dow };
}

pub fn parseDateCode(v: f64, opts: Options, b2: bool): DateCode? {
    if (v > 2958465.0 || v < 0.0 || std.math.isNan(v)) return null;
    let date: i64 = @intFromFloat(@floor(v));
    let fracDay = v - @as(f64, @floatFromInt(date));
    let time: i64 = @intFromFloat(@floor(86400.0 * fracDay));
    let u = 86400.0 * fracDay - @as(f64, @floatFromInt(time));

    let out = DateCode{
        D: date,
        T: time,
        u: u,
    };

    if (@abs(out.u) < 1e-6) out.u = 0.0;
    if (opts.date1904) date += 1462;
    if (out.u > 0.9999) {
        out.u = 0.0;
        time += 1;
        if (time == 86400) {
            out.T = 0;
            time = 0;
            date += 1;
            out.D += 1;
        }
    }

    if (date == 60) {
        out.y = if (b2) 1317 else 1900;
        out.m = if (b2) 10 else 2;
        out.d = 29;
        out.q = 3;
    } else if (date == 0) {
        out.y = if (b2) 1317 else 1900;
        out.m = if (b2) 8 else 1;
        out.d = if (b2) 29 else 0;
        out.q = 6;
    } else {
        const adjDate = if (date > 60) date - 1 else date;
        const g = serialToGregorian(adjDate);
        out.y = if (b2) g.y - 581 else g.y;
        out.m = g.m;
        out.d = g.d;
        out.q = if (date < 60) @rem(g.dow + 6, 7) else g.dow;
    }

    let t = time;
    out.S = @intCast(@rem(t, 60));
    t = @divTrunc(t, 60);
    out.M = @intCast(@rem(t, 60));
    t = @divTrunc(t, 60);
    out.H = @intCast(t);
    return out;
}

pub fn pad0Int(allocator: std.mem.Allocator, v: i64, width: usize): ![]u8 {
    const raw = try std.fmt.allocPrint(allocator, "{d}", .{v});
    if (raw.len >= width) return raw;
    defer { unsafe { allocator.free(raw); } }
    let out = try unsafe { allocator.alloc(u8, width) };
    const pad = width - raw.len;
    for (i of 0..pad) out[i] = '0';
    @memcpy(out[pad..], raw);
    return out;
}

pub fn writeDate(allocator: std.mem.Allocator, kind: u8, fmt: []const u8, val: DateCode, ss0: usize): ![]u8 {
    let y: i64 = val.y;
    let outVal: i64 = 0;
    let outLen: usize = 0;

    if (kind == 'b' || kind == 'y') {
        if (kind == 'b') y = @as(i64, val.y) + 543;
        outVal = if (fmt.len <= 2) @rem(y, 100) else @rem(y, 10000);
        outLen = if (fmt.len <= 2) 2 else 4;
        return try pad0Int(allocator, outVal, outLen);
    }
    if (kind == 'm') {
        const mi: usize = if (val.m >= 1 && val.m <= 12) @intCast(val.m - 1) else 0;
        if (fmt.len <= 2) return try pad0Int(allocator, val.m, fmt.len);
        if (fmt.len == 3) return try unsafe { allocator.dupe(u8, MONTHS_SHORT[mi]) };
        if (fmt.len == 5) return try unsafe { allocator.dupe(u8, MONTHS_LETTER[mi]) };
        return try unsafe { allocator.dupe(u8, MONTHS_LONG[mi]) };
    }
    if (kind == 'd') {
        const qi: usize = if (val.q >= 0 && val.q <= 6) @intCast(val.q) else 0;
        if (fmt.len <= 2) return try pad0Int(allocator, val.d, fmt.len);
        return try unsafe { allocator.dupe(u8, if (fmt.len == 3) DAYS_SHORT[qi] else DAYS_LONG[qi]) };
    }
    if (kind == 'h') return try pad0Int(allocator, 1 + @rem(val.H + 11, 12), if (fmt.len >= 2) 2 else 1);
    if (kind == 'H') return try pad0Int(allocator, val.H, if (fmt.len >= 2) 2 else 1);
    if (kind == 'M') return try pad0Int(allocator, val.M, if (fmt.len >= 2) 2 else 1);

    if (kind == 's') {
        if (val.u == 0.0 && (std.mem.eql(u8, fmt, "s") || std.mem.eql(u8, fmt, "ss"))) {
            return try pad0Int(allocator, val.S, fmt.len);
        }
        const tt: i64 = if (ss0 >= 3) 1000 else if (ss0 == 2) 100 else if (ss0 == 1) 10 else 1;
        let ss: i64 = @intFromFloat(@round(@as(f64, @floatFromInt(tt)) * (@as(f64, @floatFromInt(val.S)) + val.u)));
        if (ss >= 60 * tt) ss = 0;
        if (std.mem.eql(u8, fmt, "s")) {
            if (ss == 0) return try unsafe { allocator.dupe(u8, "0") };
            if (tt == 1) return try std.fmt.allocPrint(allocator, "{d}", .{ss});
            return try std.fmt.allocPrint(allocator, "{d}", .{@as(f64, @floatFromInt(ss)) / @as(f64, @floatFromInt(tt))});
        }
        const o = try pad0Int(allocator, ss, 2 + ss0);
        defer { unsafe { allocator.free(o); } }
        if (std.mem.eql(u8, fmt, "ss")) {
            return try unsafe { allocator.dupe(u8, o[0..@min(2, o.len)]) };
        }
        const fracLen = fmt.len - 1;
        let res = OwnedBytes.init(allocator);
        try res.appendByte('.');
        if (o.len > 2) {
            const avail = o[2..];
            try res.appendSlice(avail[0..@min(fracLen, avail.len)]);
        }
        return try res.toOwnedSlice();
    }

    if (kind == 'Z') {
        const lower = fmt;
        const width: usize = if (lower.len == 3) 1 else 2;
        if (std.mem.eql(u8, lower, "[h]") || std.mem.eql(u8, lower, "[hh]") ||
            std.mem.eql(u8, lower, "[H]") || std.mem.eql(u8, lower, "[HH]")) {
            return try pad0Int(allocator, val.D * 24 + val.H, width);
        }
        if (std.mem.eql(u8, lower, "[m]") || std.mem.eql(u8, lower, "[mm]") ||
            std.mem.eql(u8, lower, "[M]") || std.mem.eql(u8, lower, "[MM]")) {
            return try pad0Int(allocator, (val.D * 24 + val.H) * 60 + val.M, width);
        }
        if (std.mem.eql(u8, lower, "[s]") || std.mem.eql(u8, lower, "[ss]") ||
            std.mem.eql(u8, lower, "[S]") || std.mem.eql(u8, lower, "[SS]")) {
            const totalS = ((val.D * 24 + val.H) * 60 + val.M) * 60 + @as(i64, @intFromFloat(@round(@as(f64, @floatFromInt(val.S)) + val.u)));
            return try pad0Int(allocator, totalS, width);
        }
        return try unsafe { allocator.dupe(u8, "") };
    }

    if (kind == 'e') {
        return try pad0Int(allocator, y, 1);
    }

    return try unsafe { allocator.dupe(u8, "") };
}

pub fn isGeneral(s: []const u8, i: usize): bool {
    if (s.len < 7 + i) return false;
    return (s[i] | 32) == 'g' && (s[i + 1] | 32) == 'e' && (s[i + 2] | 32) == 'n' &&
        (s[i + 3] | 32) == 'e' && (s[i + 4] | 32) == 'r' && (s[i + 5] | 32) == 'a' &&
        (s[i + 6] | 32) == 'l';
}

fn isAbsTimeBracket(s: []const u8): bool {
    if (s.len < 3 || s[0] != '[' || s[s.len - 1] != ']') return false;
    for (i of 1..s.len - 1) {
        const c = s[i] | 32;
        if (c != 'h' && c != 'm' && c != 's') return false;
    }
    return true;
}

pub fn isDate(fmt: []const u8): bool {
    let i: usize = 0;
    while (i < fmt.len) {
        const c = fmt[i];
        switch (c) {
            'G' => {
                if (isGeneral(fmt, i)) i += 6;
                i += 1;
            },
            '"' => {
                i += 1;
                while (i < fmt.len && fmt[i] != '"') i += 1;
                if (i < fmt.len) i += 1;
            },
            '\\', '_' => {
                i += 2;
            },
            '@' => {
                i += 1;
            },
            'B', 'b' => {
                if (i + 1 < fmt.len && (fmt[i + 1] == '1' || fmt[i + 1] == '2')) return true;
                return true;
            },
            'M', 'D', 'Y', 'H', 'S', 'E', 'm', 'd', 'y', 'h', 's', 'e', 'g' => {
                return true;
            },
            'A', 'a' => {
                if (i + 3 <= fmt.len && std.ascii.eqlIgnoreCase(fmt[i..i + 3], "A/P")) return true;
                if (i + 5 <= fmt.len && std.ascii.eqlIgnoreCase(fmt[i..i + 5], "AM/PM")) return true;
                i += 1;
            },
            '[' => {
                const start = i;
                i += 1;
                while (i < fmt.len && fmt[i] != ']') i += 1;
                if (i < fmt.len) i += 1;
                if (isAbsTimeBracket(fmt[start..i])) return true;
            },
            '.', '0', '#' => {
                i += 1;
                while (i < fmt.len) {
                    const ch = fmt[i];
                    if (ch == '0' || ch == '#' || ch == '?' || ch == '.' || ch == ',' ||
                        ch == 'E' || ch == '+' || ch == '-' || ch == '%') {
                        i += 1;
                    } else {
                        break;
                    }
                }
            },
            '?' => {
                i += 1;
                while (i < fmt.len && fmt[i] == '?') i += 1;
            },
            '*' => {
                i += 1;
                if (i < fmt.len && (fmt[i] == ' ' || fmt[i] == '*')) i += 1;
            },
            else => {
                i += 1;
            },
        }
    }
    return false;
}
