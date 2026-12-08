const std = @import("std");
import { startsWith } from "cap:ascii";

pub struct DateTime {
    pub year: i32,
    pub month: u8,
    pub day: u8,
    pub hour: u8,
    pub minute: u8,
    pub second: u8,
    pub millis: u16,
    pub tz_offset_minutes: i32 = 0,

    // Howard Hinnant's civil-from-days algorithm for UTC epoch milliseconds.
    pub static fn fromEpochMillis(epoch_ms: i64): DateTime {
        const ms_rem = @mod(epoch_ms, 1000);
        const total_secs = @divFloor(epoch_ms, 1000);
        const sec_of_day = @mod(total_secs, 86400);
        const days = @divFloor(total_secs, 86400);

        const z = days + 719468;
        const era = @divFloor(if (z >= 0) z else z - 146096, 146097);
        const doe: u64 = @intCast(z - era * 146097);
        const yoe: u64 = (doe - doe / 1460 + doe / 36524 - doe / 146096) / 365;
        let y: i64 = @as(i64, @intCast(yoe)) + era * 400;
        const doy: u64 = doe - (365 * yoe + yoe / 4 - yoe / 100);
        const mp: u64 = (5 * doy + 2) / 153;
        const d: u8 = @intCast(doy - (153 * mp + 2) / 5 + 1);
        const m: u8 = @intCast(if (mp < 10) mp + 3 else mp - 9);
        if (m <= 2) y += 1;

        const sod: u64 = @intCast(sec_of_day);
        const hour: u8 = @intCast(sod / 3600);
        const minute: u8 = @intCast((sod % 3600) / 60);
        const second: u8 = @intCast(sod % 60);

        return DateTime{
            year: @intCast(y),
            month: m,
            day: d,
            hour: hour,
            minute: minute,
            second: second,
            millis: @intCast(ms_rem),
        };
    }
}

fn appendPadded(out: *std.ArrayList(u8), allocator: std.mem.Allocator, val: u32, width: usize): !void {
    let tmp: [16]u8 = undefined;
    const s = std.fmt.bufPrint(&tmp, "{d}", .{val}) catch return error.OutOfMemory;
    if (s.len < width) {
        let pad = width - s.len;
        while (pad > 0) {
            try out.append(allocator, '0');
            pad -= 1;
        }
    }
    try out.appendSlice(allocator, s);
}

fn appendTzOffset(out: *std.ArrayList(u8), allocator: std.mem.Allocator, offset_min: i32, colon: bool, z_for_utc: bool): !void {
    if (z_for_utc && offset_min == 0) {
        try out.append(allocator, 'Z');
        return;
    }
    const sign: u8 = if (offset_min >= 0) '+' else '-';
    const abs_min: u32 = @intCast(if (offset_min >= 0) offset_min else -offset_min);
    const hrs = abs_min / 60;
    const mins = abs_min % 60;
    try out.append(allocator, sign);
    try appendPadded(out, allocator, hrs, 2);
    if (colon) try out.append(allocator, ':');
    try appendPadded(out, allocator, mins, 2);
}

pub struct DateFormatter {
    pub format_str: []const u8,

    pub static fn init(format_str: []const u8): DateFormatter {
        return DateFormatter{ format_str: format_str };
    }

    pub fn format(allocator: std.mem.Allocator, dt: DateTime): ![]u8 {
        let out: std.ArrayList(u8) = .empty;
        errdefer out.deinit(allocator);

        const f = _.format_str;
        let i: usize = 0;
        while (i < f.len) {
            const c = f[i];
            // Single-quoted literal text ('' -> ')
            if (c == '\'') {
                if (i + 1 < f.len && f[i + 1] == '\'') {
                    try out.append(allocator, '\'');
                    i += 2;
                    continue;
                }
                i += 1;
                while (i < f.len) {
                    if (f[i] == '\'') {
                        if (i + 1 < f.len && f[i + 1] == '\'') {
                            try out.append(allocator, '\'');
                            i += 2;
                            continue;
                        }
                        i += 1;
                        break;
                    }
                    try out.append(allocator, f[i]);
                    i += 1;
                }
                continue;
            }

            // Count consecutive identical token characters
            let run_end = i + 1;
            while (run_end < f.len && f[run_end] == c) run_end += 1;
            const run_len = run_end - i;

            const y_abs: u32 = @intCast(if (dt.year >= 0) dt.year else -dt.year);
            const h12: u32 = if (dt.hour % 12 == 0) 12 else @as(u32, dt.hour % 12);

            switch (c) {
                'y' => {
                    if (run_len == 2) {
                        try appendPadded(*out, allocator, y_abs % 100, 2);
                    } else {
                        try appendPadded(*out, allocator, y_abs, run_len);
                    }
                    i = run_end;
                },
                'M' => {
                    try appendPadded(*out, allocator, dt.month, if (run_len >= 2) 2 else 1);
                    i = run_end;
                },
                'd' => {
                    try appendPadded(*out, allocator, dt.day, if (run_len >= 2) 2 else 1);
                    i = run_end;
                },
                'H' => {
                    try appendPadded(*out, allocator, dt.hour, if (run_len >= 2) 2 else 1);
                    i = run_end;
                },
                'h' => {
                    try appendPadded(*out, allocator, h12, if (run_len >= 2) 2 else 1);
                    i = run_end;
                },
                'm' => {
                    try appendPadded(*out, allocator, dt.minute, if (run_len >= 2) 2 else 1);
                    i = run_end;
                },
                's' => {
                    try appendPadded(*out, allocator, dt.second, if (run_len >= 2) 2 else 1);
                    i = run_end;
                },
                'S' => {
                    if (run_len == 1) {
                        try appendPadded(*out, allocator, dt.millis / 100, 1);
                    } else if (run_len == 2) {
                        try appendPadded(*out, allocator, dt.millis / 10, 2);
                    } else {
                        try appendPadded(*out, allocator, dt.millis, 3);
                    }
                    i = run_end;
                },
                'a' => {
                    try out.appendSlice(allocator, if (dt.hour < 12) "AM" else "PM");
                    i = run_end;
                },
                'Z' => {
                    try appendTzOffset(*out, allocator, dt.tz_offset_minutes, run_len >= 2, false);
                    i = run_end;
                },
                'X' => {
                    try appendTzOffset(*out, allocator, dt.tz_offset_minutes, run_len >= 2, true);
                    i = run_end;
                },
                else => {
                    try out.append(allocator, c);
                    i += 1;
                },
            }
        }
        return try out.toOwnedSlice(allocator);
    }
}
