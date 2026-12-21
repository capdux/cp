import { strEq } from "cap:ascii";
import { JsonKind, JsonValue } from "./value.cp";
const std = @import("std");

pub enum RoundingMode {
    trunc,
    ceil,
    floor,
    round,
}

pub struct SerializerOptions {
    pub rounding: RoundingMode = RoundingMode.trunc,
    pub large_array_size: usize = 20000,
}

pub struct CivilDateTime {
    pub year: i64,
    pub month: u8,
    pub day: u8,
    pub hour: u8,
    pub minute: u8,
    pub second: u8,
    pub millis: u16,
}

pub fn epochMsToUtc(epoch_ms: i64): CivilDateTime {
    const ms_per_day: i64 = 86400000;
    const days = @divFloor(epoch_ms, ms_per_day);
    const rem_ms = @mod(epoch_ms, ms_per_day);
    const millis: u16 = @intCast(@mod(rem_ms, 1000));
    const total_secs = @divFloor(rem_ms, 1000);
    const second: u8 = @intCast(@mod(total_secs, 60));
    const total_mins = @divFloor(total_secs, 60);
    const minute: u8 = @intCast(@mod(total_mins, 60));
    const hour: u8 = @intCast(@divFloor(total_mins, 60));

    // Howard Hinnant's civil_from_days algorithm (exact Gregorian calendar)
    const z = days + 719468;
    const era = @divFloor(if (z >= 0) z else z - 146096, 146097);
    const doe = z - era * 146097;
    const yoe = @divFloor(doe - @divFloor(doe, 1460) + @divFloor(doe, 36524) - @divFloor(doe, 146096), 365);
    let y = yoe + era * 400;
    const doy = doe - (365 * yoe + @divFloor(yoe, 4) - @divFloor(yoe, 100));
    const mp = @divFloor(5 * doy + 2, 153);
    const d: u8 = @intCast(doy - @divFloor(153 * mp + 2, 5) + 1);
    const m: u8 = @intCast(if (mp < 10) mp + 3 else mp - 9);
    if (m <= 2) y += 1;

    return CivilDateTime{
        .year = y,
        .month = m,
        .day = d,
        .hour = hour,
        .minute = minute,
        .second = second,
        .millis = millis,
    };
}

const HEX_LOWER: []const u8 = "0123456789abcdef";

pub struct Serializer {
    pub rounding: RoundingMode = RoundingMode.trunc,

    pub static fn init(opts: SerializerOptions): Serializer {
        return Serializer{ .rounding = opts.rounding };
    }

    pub fn writeEscapedString(alloc: std.mem.Allocator, out: *std.ArrayList(u8), s: []const u8): !void {
        try out.append(alloc, '"');
        let last: usize = 0;
        let i: usize = 0;
        while (i < s.len) {
            const c = s[i];
            if (c < 0x20 or c == '"' or c == '\\') {
                if (i > last) try out.appendSlice(alloc, s[last..i]);
                switch (c) {
                    '"' => try out.appendSlice(alloc, "\\\""),
                    '\\' => try out.appendSlice(alloc, "\\\\"),
                    0x08 => try out.appendSlice(alloc, "\\b"),
                    0x0c => try out.appendSlice(alloc, "\\f"),
                    '\n' => try out.appendSlice(alloc, "\\n"),
                    '\r' => try out.appendSlice(alloc, "\\r"),
                    '\t' => try out.appendSlice(alloc, "\\t"),
                    else => {
                        try out.appendSlice(alloc, "\\u00");
                        try out.append(alloc, HEX_LOWER[(c >> 4) & 0x0f]);
                        try out.append(alloc, HEX_LOWER[c & 0x0f]);
                    },
                }
                last = i + 1;
            }
            i += 1;
        }
        if (last < s.len) try out.appendSlice(alloc, s[last..]);
        try out.append(alloc, '"');
    }

    pub fn writeUnsafeString(alloc: std.mem.Allocator, out: *std.ArrayList(u8), s: []const u8): !void {
        try out.append(alloc, '"');
        try out.appendSlice(alloc, s);
        try out.append(alloc, '"');
    }

    pub fn writeInteger(alloc: std.mem.Allocator, out: *std.ArrayList(u8), val: JsonValue): !void {
        switch (val.kind) {
            .int_val => {
                const s = try std.fmt.allocPrint(alloc, "{d}", .{val.int_v});
                defer { unsafe { alloc.free(s); } }
                try out.appendSlice(alloc, s);
            },
            .float_val => {
                if (std.math.isNan(val.float_v) or std.math.isInf(val.float_v)) {
                    try out.appendSlice(alloc, "null");
                    return;
                }
                const rounded: f64 = switch (_.rounding) {
                    .trunc => @trunc(val.float_v),
                    .ceil => @ceil(val.float_v),
                    .floor => @floor(val.float_v),
                    .round => @round(val.float_v),
                };
                const iv: i64 = @intFromFloat(rounded);
                const s = try std.fmt.allocPrint(alloc, "{d}", .{iv});
                defer { unsafe { alloc.free(s); } }
                try out.appendSlice(alloc, s);
            },
            .bool_val => try out.append(alloc, if (val.bool_v) '1' else '0'),
            .null_val, .undef_val => try out.append(alloc, '0'),
            .str_val => {
                if (val.str_v.len == 0) {
                    try out.append(alloc, '0');
                    return;
                }
                const parsed = std.fmt.parseFloat(f64, val.str_v) catch return error.InvalidInteger;
                if (std.math.isNan(parsed) or std.math.isInf(parsed)) return error.InvalidInteger;
                const iv: i64 = @intFromFloat(@trunc(parsed));
                const s = try std.fmt.allocPrint(alloc, "{d}", .{iv});
                defer { unsafe { alloc.free(s); } }
                try out.appendSlice(alloc, s);
            },
            .date_val => {
                const s = try std.fmt.allocPrint(alloc, "{d}", .{val.date_ms});
                defer { unsafe { alloc.free(s); } }
                try out.appendSlice(alloc, s);
            },
            else => return error.InvalidInteger,
        }
    }

    pub fn writeNumber(alloc: std.mem.Allocator, out: *std.ArrayList(u8), val: JsonValue): !void {
        switch (val.kind) {
            .int_val => {
                const s = try std.fmt.allocPrint(alloc, "{d}", .{val.int_v});
                defer { unsafe { alloc.free(s); } }
                try out.appendSlice(alloc, s);
            },
            .float_val => {
                if (std.math.isNan(val.float_v) or std.math.isInf(val.float_v)) {
                    try out.appendSlice(alloc, "null");
                    return;
                }
                if (val.float_v == @trunc(val.float_v) and @abs(val.float_v) < 1e15) {
                    const iv: i64 = @intFromFloat(val.float_v);
                    const s = try std.fmt.allocPrint(alloc, "{d}", .{iv});
                    defer { unsafe { alloc.free(s); } }
                    try out.appendSlice(alloc, s);
                } else {
                    const s = try std.fmt.allocPrint(alloc, "{d}", .{val.float_v});
                    defer { unsafe { alloc.free(s); } }
                    try out.appendSlice(alloc, s);
                }
            },
            .bool_val => try out.append(alloc, if (val.bool_v) '1' else '0'),
            .null_val, .undef_val => try out.append(alloc, '0'),
            .str_val => {
                if (val.str_v.len == 0) {
                    try out.append(alloc, '0');
                    return;
                }
                const parsed = std.fmt.parseFloat(f64, val.str_v) catch return error.InvalidNumber;
                if (std.math.isNan(parsed) or std.math.isInf(parsed)) {
                    try out.appendSlice(alloc, "null");
                    return;
                }
                const s = try std.fmt.allocPrint(alloc, "{d}", .{parsed});
                defer { unsafe { alloc.free(s); } }
                try out.appendSlice(alloc, s);
            },
            else => return error.InvalidNumber,
        }
    }

    pub fn writeBoolean(alloc: std.mem.Allocator, out: *std.ArrayList(u8), val: JsonValue): !void {
        const truthy = switch (val.kind) {
            .bool_val => val.bool_v,
            .int_val => val.int_v != 0,
            .float_val => val.float_v != 0.0 and !std.math.isNan(val.float_v),
            .str_val => val.str_v.len > 0 and !strEq(val.str_v, "false") and !strEq(val.str_v, "0"),
            .null_val, .undef_val => false,
            else => true,
        };
        try out.appendSlice(alloc, if (truthy) "true" else "false");
    }

    pub fn writeDateTime(alloc: std.mem.Allocator, out: *std.ArrayList(u8), val: JsonValue): !void {
        if (val.kind == JsonKind.str_val) {
            try _.writeEscapedString(alloc, out, val.str_v);
            return;
        }
        if (val.kind == JsonKind.null_val or val.kind == JsonKind.undef_val) {
            try out.appendSlice(alloc, "\"\"");
            return;
        }
        const ms = if (val.kind == JsonKind.date_val) val.date_ms else if (val.kind == JsonKind.int_val) val.int_v else 0;
        const dt = epochMsToUtc(ms);
        const s = try std.fmt.allocPrint(
            alloc,
            "\"{d:0>4}-{d:0>2}-{d:0>2}T{d:0>2}:{d:0>2}:{d:0>2}.{d:0>3}Z\"",
            .{ @as(u64, @intCast(@max(dt.year, 0))), dt.month, dt.day, dt.hour, dt.minute, dt.second, dt.millis },
        );
        defer { unsafe { alloc.free(s); } }
        try out.appendSlice(alloc, s);
    }

    pub fn writeDate(alloc: std.mem.Allocator, out: *std.ArrayList(u8), val: JsonValue): !void {
        if (val.kind == JsonKind.str_val) {
            try _.writeEscapedString(alloc, out, val.str_v);
            return;
        }
        if (val.kind == JsonKind.null_val or val.kind == JsonKind.undef_val) {
            try out.appendSlice(alloc, "\"\"");
            return;
        }
        const ms = if (val.kind == JsonKind.date_val) val.date_ms else if (val.kind == JsonKind.int_val) val.int_v else 0;
        const dt = epochMsToUtc(ms);
        const s = try std.fmt.allocPrint(
            alloc,
            "\"{d:0>4}-{d:0>2}-{d:0>2}\"",
            .{ @as(u64, @intCast(@max(dt.year, 0))), dt.month, dt.day },
        );
        defer { unsafe { alloc.free(s); } }
        try out.appendSlice(alloc, s);
    }

    pub fn writeTime(alloc: std.mem.Allocator, out: *std.ArrayList(u8), val: JsonValue): !void {
        if (val.kind == JsonKind.str_val) {
            try _.writeEscapedString(alloc, out, val.str_v);
            return;
        }
        if (val.kind == JsonKind.null_val or val.kind == JsonKind.undef_val) {
            try out.appendSlice(alloc, "\"\"");
            return;
        }
        const ms = if (val.kind == JsonKind.date_val) val.date_ms else if (val.kind == JsonKind.int_val) val.int_v else 0;
        const dt = epochMsToUtc(ms);
        const s = try std.fmt.allocPrint(
            alloc,
            "\"{d:0>2}:{d:0>2}:{d:0>2}Z\"",
            .{ dt.hour, dt.minute, dt.second },
        );
        defer { unsafe { alloc.free(s); } }
        try out.appendSlice(alloc, s);
    }

    pub fn writeString(alloc: std.mem.Allocator, out: *std.ArrayList(u8), val: JsonValue): !void {
        switch (val.kind) {
            .str_val => try _.writeEscapedString(alloc, out, val.str_v),
            .null_val, .undef_val => try out.appendSlice(alloc, "\"\""),
            .bool_val => try out.appendSlice(alloc, if (val.bool_v) "\"true\"" else "\"false\""),
            .int_val => {
                const s = try std.fmt.allocPrint(alloc, "\"{d}\"", .{val.int_v});
                defer { unsafe { alloc.free(s); } }
                try out.appendSlice(alloc, s);
            },
            .float_val => {
                const s = try std.fmt.allocPrint(alloc, "\"{d}\"", .{val.float_v});
                defer { unsafe { alloc.free(s); } }
                try out.appendSlice(alloc, s);
            },
            .date_val => try _.writeDateTime(alloc, out, val),
            else => try out.appendSlice(alloc, "\"\""),
        }
    }

    pub fn writeGenericValue(alloc: std.mem.Allocator, out: *std.ArrayList(u8), val: JsonValue): !void {
        switch (val.kind) {
            .undef_val, .null_val => try out.appendSlice(alloc, "null"),
            .bool_val => try out.appendSlice(alloc, if (val.bool_v) "true" else "false"),
            .int_val => try _.writeInteger(alloc, out, val),
            .float_val => try _.writeNumber(alloc, out, val),
            .str_val => try _.writeEscapedString(alloc, out, val.str_v),
            .date_val => try _.writeDateTime(alloc, out, val),
            .array_val => {
                try out.append(alloc, '[');
                for (i of 0..val.arr_v.len) {
                    const ui: usize = @intCast(i);
                    if (ui > 0) try out.append(alloc, ',');
                    try _.writeGenericValue(alloc, out, val.arr_v[ui]);
                }
                try out.append(alloc, ']');
            },
            .object_val => {
                try out.append(alloc, '{');
                let first = true;
                for (e of val.obj_v) {
                    if (e.value.kind == JsonKind.undef_val) continue;
                    if (!first) try out.append(alloc, ',');
                    first = false;
                    try _.writeEscapedString(alloc, out, e.key);
                    try out.append(alloc, ':');
                    try _.writeGenericValue(alloc, out, e.value);
                }
                try out.append(alloc, '}');
            },
        }
    }
}
