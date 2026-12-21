// packages/wezterm-dynamic/src/fromdynamic.cp
// FromDynamic conversion functions from Value to native CP types

import { Value, Object, Array } from "./value.cp";
import { DynamicError, FromDynamicOptions } from "./error.cp";
import { decodeCodepoint } from "cap:utf8";
const std = @import("std");

pub fn fromDynamicUnit(val: *const Value, _opts: FromDynamicOptions): void ! DynamicError {
    * = _opts;
    return switch (val.*) {
        Value.Null => {},
        else => error.NoConversion,
    };
}

pub fn fromDynamicBool(val: *const Value, _opts: FromDynamicOptions): bool ! DynamicError {
    * = _opts;
    return switch (val.*) {
        Value.Bool => |b| b,
        else => error.NoConversion,
    };
}

pub fn fromDynamicString(alloc: std.mem.Allocator, val: *const Value, _opts: FromDynamicOptions): ([]u8) ! DynamicError {
    * = _opts;
    return switch (val.*) {
        Value.String => |s| unsafe { alloc.dupe(u8, s) } catch return error.OutOfMemory,
        else => error.NoConversion,
    };
}

pub fn fromDynamicStr(val: *const Value, _opts: FromDynamicOptions): ([]const u8) ! DynamicError {
    * = _opts;
    return switch (val.*) {
        Value.String => |s| s,
        else => error.NoConversion,
    };
}

pub fn fromDynamicChar(val: *const Value, _opts: FromDynamicOptions): u21 ! DynamicError {
    * = _opts;
    switch (val.*) {
        Value.String => |s| {
            if (s.len == 0) return error.CharFromWrongSizedString;
            const decoded = decodeCodepoint(s, 0);
            if (!decoded.valid || decoded.len == 0 || decoded.len != s.len) return error.CharFromWrongSizedString;
            return @intCast(decoded.codepoint);
        },
        else => return error.NoConversion,
    }
}

pub fn fromDynamicU8(val: *const Value, _opts: FromDynamicOptions): u8 ! DynamicError {
    * = _opts;
    if (u := val.coerceUnsigned()) {
        if (u <= 255) return @intCast(u);
    }
    return error.NoConversion;
}

pub fn fromDynamicU16(val: *const Value, _opts: FromDynamicOptions): u16 ! DynamicError {
    * = _opts;
    if (u := val.coerceUnsigned()) {
        if (u <= 65535) return @intCast(u);
    }
    return error.NoConversion;
}

pub fn fromDynamicU32(val: *const Value, _opts: FromDynamicOptions): u32 ! DynamicError {
    * = _opts;
    if (u := val.coerceUnsigned()) {
        if (u <= 4294967295) return @intCast(u);
    }
    return error.NoConversion;
}

pub fn fromDynamicU64(val: *const Value, _opts: FromDynamicOptions): u64 ! DynamicError {
    * = _opts;
    if (u := val.coerceUnsigned()) return u;
    return error.NoConversion;
}

pub fn fromDynamicUsize(val: *const Value, _opts: FromDynamicOptions): usize ! DynamicError {
    * = _opts;
    if (u := val.coerceUnsigned()) return @intCast(u);
    return error.NoConversion;
}

pub fn fromDynamicI8(val: *const Value, _opts: FromDynamicOptions): i8 ! DynamicError {
    * = _opts;
    if (i := val.coerceSigned()) {
        if (i >= -128 && i <= 127) return @intCast(i);
    }
    return error.NoConversion;
}

pub fn fromDynamicI16(val: *const Value, _opts: FromDynamicOptions): i16 ! DynamicError {
    * = _opts;
    if (i := val.coerceSigned()) {
        if (i >= -32768 && i <= 32767) return @intCast(i);
    }
    return error.NoConversion;
}

pub fn fromDynamicI32(val: *const Value, _opts: FromDynamicOptions): i32 ! DynamicError {
    * = _opts;
    if (i := val.coerceSigned()) {
        if (i >= -2147483648 && i <= 2147483647) return @intCast(i);
    }
    return error.NoConversion;
}

pub fn fromDynamicI64(val: *const Value, _opts: FromDynamicOptions): i64 ! DynamicError {
    * = _opts;
    if (i := val.coerceSigned()) return i;
    return error.NoConversion;
}

pub fn fromDynamicIsize(val: *const Value, _opts: FromDynamicOptions): isize ! DynamicError {
    * = _opts;
    if (i := val.coerceSigned()) return @intCast(i);
    return error.NoConversion;
}

pub fn fromDynamicF32(val: *const Value, _opts: FromDynamicOptions): f32 ! DynamicError {
    * = _opts;
    if (f := val.coerceFloat()) return @floatCast(f);
    return error.NoConversion;
}

pub fn fromDynamicF64(val: *const Value, _opts: FromDynamicOptions): f64 ! DynamicError {
    * = _opts;
    if (f := val.coerceFloat()) return f;
    return error.NoConversion;
}

pub fn fromDynamicNotNanF64(val: *const Value, opts: FromDynamicOptions): f64 ! DynamicError {
    const f = try fromDynamicF64(val, opts);
    if (std.math.isNan(f)) return error.Message;
    return f;
}

/// Converts a float seconds Value into nanoseconds (u64), matching Duration::from_secs_f64.
pub fn fromDynamicDurationNs(val: *const Value, opts: FromDynamicOptions): u64 ! DynamicError {
    const secs = try fromDynamicF64(val, opts);
    if (std.math.isNan(secs) || std.math.isInf(secs) || secs < 0.0) return error.NoConversion;
    return @intFromFloat(secs * 1_000_000_000.0);
}

/// Converts a Value::Array (or empty Value::Object for Lua compatibility) into a Value slice.
pub fn fromDynamicArray(val: *const Value, _opts: FromDynamicOptions): ([]const Value) ! DynamicError {
    * = _opts;
    return switch (val.*) {
        Value.Array => |a| a.items(),
        Value.Object => |o| if (o.isEmpty()) @as([]const Value, &.{}) else error.NoConversion,
        else => error.NoConversion,
    };
}
