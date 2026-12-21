// Coercion and ensure functions for primitive/numeric/string/bigint/time types (npm/type@2.7.3).
import { strEq } from "cap:ascii";
import {
    JsKind,
    JsValue,
    OptString,
    EnsureOptions,
    EnsureResult,
    MAX_SAFE_INTEGER,
    MIN_SAFE_INTEGER,
    MAX_TIME_VALUE,
    resolveException,
    ensureMin,
    ensureMax,
    trimWhitespace,
} from "./value.cp";
const std = @import("std");

import { OwnedBytes } from "cap:col";

pub fn isValue(value: JsValue): bool {
    return value.kind != JsKind.Undefined && value.kind != JsKind.Null;
}

pub fn ensureValue(allocator: std.mem.Allocator, value: JsValue, options: EnsureOptions): EnsureResult ! anyerror {
    if (isValue(value)) return EnsureResult.success(value);
    let msg = if (options.name.len > 0)
        "Expected a value for %n, received %v"
    else
        "Cannot use %v";
    return try resolveException(allocator, value, msg, options);
}

pub fn isObject(value: JsValue): bool {
    switch (value.kind) {
        JsKind.Undefined, JsKind.Null, JsKind.Boolean, JsKind.Number, JsKind.BigInt, JsKind.String, JsKind.Symbol => return false,
        else => return true,
    }
}

pub fn coerceString(allocator: std.mem.Allocator, value: JsValue): OptString ! anyerror {
    if (!isValue(value)) return OptString.none();
    if (value.non_coercible) return OptString.none();
    if (value.kind == JsKind.Symbol) return OptString.none();
    if (value.kind == JsKind.String) {
        return OptString.some(try unsafe { allocator.dupe(u8, value.str_val) });
    }
    if (value.kind == JsKind.Boolean) {
        return OptString.some(try unsafe { allocator.dupe(u8, if (value.bool_val) "true" else "false") });
    }
    if (value.kind == JsKind.Number) {
        if (std.math.isNan(value.num_val)) return OptString.some(try unsafe { allocator.dupe(u8, "NaN") });
        if (std.math.isPositiveInf(value.num_val)) return OptString.some(try unsafe { allocator.dupe(u8, "Infinity") });
        if (std.math.isNegativeInf(value.num_val)) return OptString.some(try unsafe { allocator.dupe(u8, "-Infinity") });
        if (value.num_val == 0.0) return OptString.some(try unsafe { allocator.dupe(u8, "0") });
        let trunc = @trunc(value.num_val);
        if (trunc == value.num_val && @abs(value.num_val) < 1e15) {
            let iv: i64 = @intFromFloat(trunc);
            return OptString.some(try std.fmt.allocPrint(allocator, "{d}", .{iv}));
        }
        return OptString.some(try std.fmt.allocPrint(allocator, "{d}", .{value.num_val}));
    }
    if (value.kind == JsKind.BigInt) {
        return OptString.some(try std.fmt.allocPrint(allocator, "{d}", .{value.bigint_val}));
    }
    // Objects: reject default Object.prototype.toString coercion unless custom toString is provided
    if (isObject(value)) {
        if (value.has_custom_to_string) {
            return OptString.some(try unsafe { allocator.dupe(u8, value.custom_to_string) });
        }
        if (value.kind == JsKind.Date) {
            if (std.math.isNan(value.date_ms)) return OptString.some(try unsafe { allocator.dupe(u8, "Invalid Date") });
            let iv: i64 = @intFromFloat(@trunc(value.date_ms));
            return OptString.some(try std.fmt.allocPrint(allocator, "Date({d})", .{iv}));
        }
        if (value.kind == JsKind.RegExp) {
            return OptString.some(try std.fmt.allocPrint(allocator, "/{s}/{s}", .{ value.str_val, value.regex_flags }));
        }
        if (value.kind == JsKind.Error) {
            let ename = if (value.error_name.len > 0) value.error_name else "Error";
            if (value.str_val.len == 0) return OptString.some(try unsafe { allocator.dupe(u8, ename) });
            return OptString.some(try std.fmt.allocPrint(allocator, "{s}: {s}", .{ ename, value.str_val }));
        }
        if (value.kind == JsKind.Array) {
            let buf = OwnedBytes.init(allocator);
            let i: usize = 0;
            while (i < value.items.len) {
                if (i > 0) try buf.appendByte(',');
                let s_opt = try coerceString(allocator, value.items[i]);
                if (s_opt.has_value) {
                    defer { unsafe { allocator.free(s_opt.value); } }
                    try buf.appendSlice(s_opt.value);
                }
                i += 1;
            }
            return OptString.some(try buf.toOwnedSlice());
        }
        return OptString.none();
    }
    return OptString.none();
}

pub fn ensureString(allocator: std.mem.Allocator, value: JsValue, options: EnsureOptions): EnsureResult ! anyerror {
    let coerced = try coerceString(allocator, value);
    if (coerced.has_value) {
        return EnsureResult.success(JsValue.fromString(coerced.value));
    }
    let msg = if (options.name.len > 0)
        "Expected a string for %n, received %v"
    else
        "%v is not a string";
    return try resolveException(allocator, value, msg, options);
}

fn parseJsNumberString(raw: string): f64? {
    let s = trimWhitespace(raw);
    if (s.len == 0) return 0.0;
    if (strEq(s, "Infinity") || strEq(s, "+Infinity")) return std.math.inf(f64);
    if (strEq(s, "-Infinity")) return -std.math.inf(f64);
    if (s.len >= 3 && s[0] == '0' && (s[1] == 'x' || s[1] == 'X')) {
        let parsed = std.fmt.parseInt(u64, s[2..], 16) catch return null;
        return @floatFromInt(parsed);
    }
    if (s.len >= 3 && s[0] == '0' && (s[1] == 'b' || s[1] == 'B')) {
        let parsed = std.fmt.parseInt(u64, s[2..], 2) catch return null;
        return @floatFromInt(parsed);
    }
    if (s.len >= 3 && s[0] == '0' && (s[1] == 'o' || s[1] == 'O')) {
        let parsed = std.fmt.parseInt(u64, s[2..], 8) catch return null;
        return @floatFromInt(parsed);
    }
    let f = std.fmt.parseFloat(f64, s) catch return null;
    if (std.math.isNan(f)) return null;
    return f;
}

pub fn coerceNumber(value: JsValue): f64? {
    if (!isValue(value)) return null;
    if (value.non_coercible) return null;
    switch (value.kind) {
        JsKind.Number => {
            if (std.math.isNan(value.num_val)) return null;
            return value.num_val;
        },
        JsKind.Boolean => return if (value.bool_val) 1.0 else 0.0,
        JsKind.String => return parseJsNumberString(value.str_val),
        JsKind.Date => {
            if (std.math.isNan(value.date_ms)) return null;
            return value.date_ms;
        },
        JsKind.Array => {
            if (value.items.len == 0) return 0.0;
            if (value.items.len == 1) return coerceNumber(value.items[0]);
            return null;
        },
        else => {
            if (value.has_custom_to_string) {
                return parseJsNumberString(value.custom_to_string);
            }
            return null;
        },
    }
}

pub fn ensureNumber(allocator: std.mem.Allocator, value: JsValue, options: EnsureOptions): EnsureResult ! anyerror {
    let coerced = coerceNumber(value);
    if (n := coerced) {
        let min_res = try ensureMin(allocator, value, n, options);
        if (!min_res.ok) return min_res;
        let max_res = try ensureMax(allocator, value, n, options);
        if (!max_res.ok) return max_res;
        return EnsureResult.success(JsValue.fromNumber(n));
    }
    let msg = if (options.name.len > 0)
        "Expected a number for %n, received %v"
    else
        "%v is not a number";
    return try resolveException(allocator, value, msg, options);
}

pub fn coerceFinite(value: JsValue): f64? {
    let n = coerceNumber(value) orelse return null;
    if (!std.math.isFinite(n)) return null;
    return n;
}

pub fn ensureFinite(allocator: std.mem.Allocator, value: JsValue, options: EnsureOptions): EnsureResult ! anyerror {
    let coerced = coerceFinite(value);
    if (n := coerced) {
        let min_res = try ensureMin(allocator, value, n, options);
        if (!min_res.ok) return min_res;
        let max_res = try ensureMax(allocator, value, n, options);
        if (!max_res.ok) return max_res;
        return EnsureResult.success(JsValue.fromNumber(n));
    }
    let msg = if (options.name.len > 0)
        "Expected a finite number for %n, received %v"
    else
        "%v is not a finite number";
    return try resolveException(allocator, value, msg, options);
}

pub fn coerceInteger(value: JsValue): f64? {
    let n = coerceFinite(value) orelse return null;
    if (n == 0.0) return 0.0;
    let sign: f64 = if (n > 0.0) 1.0 else -1.0;
    return sign * @floor(@abs(n));
}

pub fn ensureInteger(allocator: std.mem.Allocator, value: JsValue, options: EnsureOptions): EnsureResult ! anyerror {
    let coerced = coerceInteger(value);
    if (n := coerced) {
        let min_res = try ensureMin(allocator, value, n, options);
        if (!min_res.ok) return min_res;
        let max_res = try ensureMax(allocator, value, n, options);
        if (!max_res.ok) return max_res;
        return EnsureResult.success(JsValue.fromNumber(n));
    }
    let msg = if (options.name.len > 0)
        "Expected an integer for %n, received %v"
    else
        "%v is not an integer";
    return try resolveException(allocator, value, msg, options);
}

pub fn coerceSafeInteger(value: JsValue): i64? {
    let n = coerceInteger(value) orelse return null;
    let max_f: f64 = @floatFromInt(MAX_SAFE_INTEGER);
    let min_f: f64 = @floatFromInt(MIN_SAFE_INTEGER);
    if (n > max_f || n < min_f) return null;
    return @intFromFloat(n);
}

pub fn ensureSafeInteger(allocator: std.mem.Allocator, value: JsValue, options: EnsureOptions): EnsureResult ! anyerror {
    let coerced = coerceSafeInteger(value);
    if (n := coerced) {
        let nf: f64 = @floatFromInt(n);
        let min_res = try ensureMin(allocator, value, nf, options);
        if (!min_res.ok) return min_res;
        let max_res = try ensureMax(allocator, value, nf, options);
        if (!max_res.ok) return max_res;
        return EnsureResult.success(JsValue.fromInt(n));
    }
    let msg = if (options.name.len > 0)
        "Expected a safe integer for %n, received %v"
    else
        "%v is not a safe integer";
    return try resolveException(allocator, value, msg, options);
}

pub fn coerceNaturalNumber(value: JsValue): f64? {
    let n = coerceInteger(value) orelse return null;
    if (n < 0.0) return null;
    return n;
}

pub fn ensureNaturalNumber(allocator: std.mem.Allocator, value: JsValue, options: EnsureOptions): EnsureResult ! anyerror {
    let coerced = coerceNaturalNumber(value);
    if (n := coerced) {
        let min_res = try ensureMin(allocator, value, n, options);
        if (!min_res.ok) return min_res;
        let max_res = try ensureMax(allocator, value, n, options);
        if (!max_res.ok) return max_res;
        return EnsureResult.success(JsValue.fromNumber(n));
    }
    let msg = if (options.name.len > 0)
        "Expected a natural number for %n, received %v"
    else
        "%v is not a natural number";
    return try resolveException(allocator, value, msg, options);
}

pub fn coerceArrayLength(value: JsValue): u64? {
    let n = coerceSafeInteger(value) orelse return null;
    if (n < 0) return null;
    return @intCast(n);
}

pub fn ensureArrayLength(allocator: std.mem.Allocator, value: JsValue, options: EnsureOptions): EnsureResult ! anyerror {
    let coerced = coerceArrayLength(value);
    if (n := coerced) {
        return EnsureResult.success(JsValue.fromInt(@intCast(n)));
    }
    let msg = if (options.name.len > 0)
        "Expected an array length for %n, received %v"
    else
        "%v is not an array length";
    return try resolveException(allocator, value, msg, options);
}

pub fn coerceBigInt(value: JsValue): i128? {
    if (!isValue(value)) return null;
    switch (value.kind) {
        JsKind.BigInt => return value.bigint_val,
        JsKind.Boolean => return if (value.bool_val) 1 else 0,
        JsKind.Number => {
            if (!std.math.isFinite(value.num_val)) return null;
            if (@trunc(value.num_val) != value.num_val) return null;
            return @intFromFloat(value.num_val);
        },
        JsKind.String => {
            let s = trimWhitespace(value.str_val);
            if (s.len == 0) return 0;
            if (s.len >= 3 && s[0] == '0' && (s[1] == 'x' || s[1] == 'X')) {
                return std.fmt.parseInt(i128, s[2..], 16) catch return null;
            }
            if (s.len >= 3 && s[0] == '0' && (s[1] == 'b' || s[1] == 'B')) {
                return std.fmt.parseInt(i128, s[2..], 2) catch return null;
            }
            if (s.len >= 3 && s[0] == '0' && (s[1] == 'o' || s[1] == 'O')) {
                return std.fmt.parseInt(i128, s[2..], 8) catch return null;
            }
            return std.fmt.parseInt(i128, s, 10) catch return null;
        },
        else => return null,
    }
}

pub fn ensureBigInt(allocator: std.mem.Allocator, value: JsValue, options: EnsureOptions): EnsureResult ! anyerror {
    let coerced = coerceBigInt(value);
    if (b := coerced) {
        return EnsureResult.success(JsValue.fromBigInt(b));
    }
    let msg = if (options.name.len > 0)
        "Expected bigint for %n, received %v"
    else
        "%v is not a bigint";
    return try resolveException(allocator, value, msg, options);
}

pub fn coerceTimeValue(value: JsValue): i64? {
    let n = coerceInteger(value) orelse return null;
    let max_t: f64 = @floatFromInt(MAX_TIME_VALUE);
    if (@abs(n) > max_t) return null;
    return @intFromFloat(n);
}

pub fn ensureTimeValue(allocator: std.mem.Allocator, value: JsValue, options: EnsureOptions): EnsureResult ! anyerror {
    let coerced = coerceTimeValue(value);
    if (t := coerced) {
        return EnsureResult.success(JsValue.fromInt(t));
    }
    let msg = if (options.name.len > 0)
        "Expected a time value for %n, received %v"
    else
        "%v is not a time value";
    return try resolveException(allocator, value, msg, options);
}
