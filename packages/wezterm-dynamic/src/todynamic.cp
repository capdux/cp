// packages/wezterm-dynamic/src/todynamic.cp
// ToDynamic and PlaceDynamic conversion helpers from native CP types to Value

import { Value, Array, Object, OrderedFloat } from "./value.cp";
import { encodeCodepoint } from "cap:utf8";
const std = @import("std");

pub fn toDynamicNull(): Value {
    return Value.Null;
}

pub fn toDynamicBool(b: bool): Value {
    return Value { Bool: b };
}

pub fn toDynamicString(alloc: std.mem.Allocator, s: []const u8): !Value {
    return Value.fromStr(alloc, s);
}

pub fn toDynamicChar(alloc: std.mem.Allocator, cp: u21): !Value {
    let buf: [4]u8 = undefined;
    const n = encodeCodepoint(@as(u32, cp), &buf);
    return Value.fromStr(alloc, buf[0..n]);
}

pub fn toDynamicU8(v: u8): Value { return Value { U64: @as(u64, v) }; }
pub fn toDynamicU16(v: u16): Value { return Value { U64: @as(u64, v) }; }
pub fn toDynamicU32(v: u32): Value { return Value { U64: @as(u64, v) }; }
pub fn toDynamicU64(v: u64): Value { return Value { U64: v }; }
pub fn toDynamicUsize(v: usize): Value { return Value { U64: @intCast(v) }; }

pub fn toDynamicI8(v: i8): Value { return Value { I64: @as(i64, v) }; }
pub fn toDynamicI16(v: i16): Value { return Value { I64: @as(i64, v) }; }
pub fn toDynamicI32(v: i32): Value { return Value { I64: @as(i64, v) }; }
pub fn toDynamicI64(v: i64): Value { return Value { I64: v }; }
pub fn toDynamicIsize(v: isize): Value { return Value { I64: @intCast(v) }; }

pub fn toDynamicF32(v: f32): Value { return Value { F64: OrderedFloat.init(@floatCast(v)) }; }
pub fn toDynamicF64(v: f64): Value { return Value { F64: OrderedFloat.init(v) }; }

/// Converts nanoseconds (u64) into a seconds float Value, matching ToDynamic for Duration.
pub fn toDynamicDurationNs(ns: u64): Value {
    const secs: f64 = @as(f64, @floatFromInt(ns)) / 1_000_000_000.0;
    return Value { F64: OrderedFloat.init(secs) };
}

pub fn toDynamicStringSlice(alloc: std.mem.Allocator, items: []const []const u8): !Value {
    let arr = Array.init();
    errdefer arr.deinit(alloc);
    for (s of items) {
        const v = try Value.fromStr(alloc, s);
        try arr.push(alloc, v);
    }
    return Value { Array: arr };
}

/// PlaceDynamic helper: inserts a key-value field into a target Object.
pub fn placeDynamicField(alloc: std.mem.Allocator, target: *Object, field_name: []const u8, val: Value): !void {
    if (old := try target.insertStr(alloc, field_name, val)) {
        let drop_old = old;
        drop_old.deinit(alloc);
    }
}
