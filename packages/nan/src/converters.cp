// nan::converters — Nan::To<T> type conversions, equality semantics, and coercion rules
const std = @import("std");
import {
    NanMaybeBool,
    NanMaybeF64,
    NanMaybeI32,
    NanMaybeI64,
    NanMaybeLocal,
    NanMaybeU32,
    NanValue,
} from "./value.cp";

/// Convert any `NanValue` to `NanMaybeBool` (`Nan::To<bool>`).
pub fn nanToBool(val: NanValue): NanMaybeBool {
    return switch (val.kind) {
        .undefined_val, .null_val => NanMaybeBool.just(false),
        .boolean_val => NanMaybeBool.just(val.bool_val),
        .int32_val => NanMaybeBool.just(val.i32_val != 0),
        .uint32_val => NanMaybeBool.just(val.u32_val != 0),
        .number_val => NanMaybeBool.just(!std.math.isNan(val.f64_val) and val.f64_val != 0.0),
        .string_val => NanMaybeBool.just(val.str_val.len > 0),
        else => NanMaybeBool.just(true),
    };
}

/// Convert any `NanValue` to `NanMaybeF64` (`Nan::To<double>`).
pub fn nanToNumber(val: NanValue): NanMaybeF64 {
    return switch (val.kind) {
        .undefined_val => NanMaybeF64.just(std.math.nan(f64)),
        .null_val => NanMaybeF64.just(0.0),
        .boolean_val => NanMaybeF64.just(if (val.bool_val) 1.0 else 0.0),
        .int32_val => NanMaybeF64.just(@floatFromInt(val.i32_val)),
        .uint32_val => NanMaybeF64.just(@floatFromInt(val.u32_val)),
        .number_val => NanMaybeF64.just(val.f64_val),
        .date_val => NanMaybeF64.just(val.f64_val),
        .string_val => blk: {
            let trimmed = std.mem.trim(u8, val.str_val, " \t\r\n");
            if (trimmed.len == 0) break :blk NanMaybeF64.just(0.0);
            let parsed = std.fmt.parseFloat(f64, trimmed) catch break :blk NanMaybeF64.just(std.math.nan(f64));
            break :blk NanMaybeF64.just(parsed);
        },
        .symbol_val => NanMaybeF64.nothing(),
        else => NanMaybeF64.just(std.math.nan(f64)),
    };
}

/// Convert any `NanValue` to `NanMaybeI32` (`Nan::To<int32_t>`).
pub fn nanToInt32(val: NanValue): NanMaybeI32 {
    if (val.kind == .int32_val) return NanMaybeI32.just(val.i32_val);
    if (val.kind == .symbol_val) return NanMaybeI32.nothing();
    let num = nanToNumber(val);
    if (num.isNothing()) return NanMaybeI32.nothing();
    let f = num.value;
    if (!std.math.isFinite(f) or f == 0.0) return NanMaybeI32.just(0);
    let truncated = @trunc(f);
    let rem = @mod(truncated, 4294967296.0);
    let u: u32 = @intFromFloat(if (rem < 0.0) rem + 4294967296.0 else rem);
    return NanMaybeI32.just(@bitCast(u));
}

/// Convert any `NanValue` to `NanMaybeU32` (`Nan::To<uint32_t>`).
pub fn nanToUint32(val: NanValue): NanMaybeU32 {
    if (val.kind == .uint32_val) return NanMaybeU32.just(val.u32_val);
    let i = nanToInt32(val);
    if (i.isNothing()) return NanMaybeU32.nothing();
    return NanMaybeU32.just(@bitCast(i.value));
}

/// Convert any `NanValue` to `NanMaybeI64` (`Nan::To<int64_t>`).
pub fn nanToInteger(val: NanValue): NanMaybeI64 {
    if (val.kind == .int32_val) return NanMaybeI64.just(@as(i64, val.i32_val));
    if (val.kind == .uint32_val) return NanMaybeI64.just(@as(i64, val.u32_val));
    if (val.kind == .symbol_val) return NanMaybeI64.nothing();
    let num = nanToNumber(val);
    if (num.isNothing()) return NanMaybeI64.nothing();
    let f = num.value;
    if (std.math.isNan(f) or f == 0.0) return NanMaybeI64.just(0);
    if (std.math.isPositiveInf(f)) return NanMaybeI64.just(std.math.maxInt(i64));
    if (std.math.isNegativeInf(f)) return NanMaybeI64.just(std.math.minInt(i64));
    if (f >= 9223372036854774784.0) return NanMaybeI64.just(std.math.maxInt(i64));
    if (f <= -9223372036854775808.0) return NanMaybeI64.just(std.math.minInt(i64));
    return NanMaybeI64.just(@intFromFloat(@trunc(f)));
}

/// Convert any `NanValue` to a newly allocated JS string representation (`Nan::To<v8::String>`).
pub fn nanToString(allocator: std.mem.Allocator, val: NanValue): ![]u8 {
    return switch (val.kind) {
        .undefined_val => try unsafe { allocator.dupe(u8, "undefined") },
        .null_val => try unsafe { allocator.dupe(u8, "null") },
        .boolean_val => try unsafe { allocator.dupe(u8, if (val.bool_val) "true" else "false") },
        .int32_val => try std.fmt.allocPrint(allocator, "{d}", .{val.i32_val}),
        .uint32_val => try std.fmt.allocPrint(allocator, "{d}", .{val.u32_val}),
        .number_val => blk: {
            if (std.math.isNan(val.f64_val)) break :blk try unsafe { allocator.dupe(u8, "NaN") };
            if (std.math.isPositiveInf(val.f64_val)) break :blk try unsafe { allocator.dupe(u8, "Infinity") };
            if (std.math.isNegativeInf(val.f64_val)) break :blk try unsafe { allocator.dupe(u8, "-Infinity") };
            break :blk try std.fmt.allocPrint(allocator, "{d}", .{val.f64_val});
        },
        .string_val => try unsafe { allocator.dupe(u8, val.str_val) },
        .array_val => try unsafe { allocator.dupe(u8, "[Array]") },
        .function_val => try unsafe { allocator.dupe(u8, "[Function]") },
        .buffer_val => try unsafe { allocator.dupe(u8, "[Buffer]") },
        .date_val => try std.fmt.allocPrint(allocator, "Date({d})", .{val.f64_val}),
        .regexp_val => try unsafe { allocator.dupe(u8, val.str_val) },
        .symbol_val => try std.fmt.allocPrint(allocator, "Symbol({s})", .{val.str_val}),
        .error_val => try unsafe { allocator.dupe(u8, val.str_val) },
        else => try unsafe { allocator.dupe(u8, "[object Object]") },
    };
}

/// `Nan::ToDetailString` (never throws on Symbols).
pub fn nanToDetailString(allocator: std.mem.Allocator, val: NanValue): ![]u8 {
    return try nanToString(allocator, val);
}

/// Strict JavaScript equality (`===`, `v8::Value::StrictEquals`).
pub fn nanStrictEquals(a: NanValue, b: NanValue): bool {
    if (a.isNumber() and b.isNumber()) {
        let fa = nanToNumber(a).fromMaybe(std.math.nan(f64));
        let fb = nanToNumber(b).fromMaybe(std.math.nan(f64));
        return fa == fb;
    }
    if (a.kind != b.kind) return false;
    return switch (a.kind) {
        .undefined_val, .null_val => true,
        .boolean_val => a.bool_val == b.bool_val,
        .string_val => std.mem.eql(u8, a.str_val, b.str_val),
        .external_val => a.ext_ptr == b.ext_ptr,
        .date_val => a.f64_val == b.f64_val,
        else => a.obj_id == b.obj_id,
    };
}

/// Abstract JavaScript equality (`==`, `Nan::Equals`).
pub fn nanEquals(a: NanValue, b: NanValue): NanMaybeBool {
    if (a.isNullOrUndefined() and b.isNullOrUndefined()) return NanMaybeBool.just(true);
    if (a.isNullOrUndefined() or b.isNullOrUndefined()) return NanMaybeBool.just(false);
    if (a.kind == b.kind) return NanMaybeBool.just(nanStrictEquals(a, b));
    if (a.isNumber() or b.isNumber() or a.isBoolean() or b.isBoolean()) {
        let na = nanToNumber(a);
        let nb = nanToNumber(b);
        if (na.isNothing() or nb.isNothing()) return NanMaybeBool.nothing();
        return NanMaybeBool.just(na.value == nb.value);
    }
    return NanMaybeBool.just(false);
}

/// ECMAScript `SameValue` (`Object.is`, `v8::Value::SameValue`).
pub fn nanSameValue(a: NanValue, b: NanValue): bool {
    if (a.isNumber() and b.isNumber()) {
        let fa = nanToNumber(a).fromMaybe(std.math.nan(f64));
        let fb = nanToNumber(b).fromMaybe(std.math.nan(f64));
        if (std.math.isNan(fa) and std.math.isNan(fb)) return true;
        if (fa == 0.0 and fb == 0.0) {
            return std.math.signbit(fa) == std.math.signbit(fb);
        }
        return fa == fb;
    }
    return nanStrictEquals(a, b);
}

/// `Nan::To<v8::Object>` — rejects `null` and `undefined`.
pub fn nanToObject(val: NanValue): NanMaybeLocal {
    if (val.isNullOrUndefined()) return NanMaybeLocal.empty();
    return NanMaybeLocal.of(val);
}
