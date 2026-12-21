// packages/serde-aux/src/field_attributes.cp — Field-level serde-aux deserialization helpers
const std = @import("std");
import { OwnedBytes } from "cap:col";

import { JSON, JsonValue, JsonTag } from "cap:json";
import { eqIgnoreCase, trim } from "cap:ascii";
import { SerdeAuxError, AuxResult } from "./error.cp";
import { TimestampUtc, OwnedString } from "./defaults.cp";

const F64_EPSILON: f64 = 2.220446049250313e-16;

/// Parse a numeric type `T` (signed int, unsigned int, or float) from a string slice.
pub fn parseNumberStr(comptime T: type, raw: []const u8): AuxResult(T) {
    const s = trim(raw);
    if (s.len == 0) {
        return AuxResult(T).errVal(SerdeAuxError.invalidNumber("empty number string"));
    }
    const info = @typeInfo(T);
    switch (info) {
        .int => {
            const parsed = std.fmt.parseInt(T, s, 10) catch {
                return AuxResult(T).errVal(SerdeAuxError.invalidNumber("failed to parse integer from string"));
            };
            return AuxResult(T).okVal(parsed);
        },
        .float => {
            const parsed = std.fmt.parseFloat(T, s) catch {
                return AuxResult(T).errVal(SerdeAuxError.invalidNumber("failed to parse float from string"));
            };
            return AuxResult(T).okVal(parsed);
        },
        else => {
            return AuxResult(T).errVal(SerdeAuxError.invalidType("target type is not numeric"));
        },
    }
}

/// Convert an `f64` JSON number into a numeric target type `T` with range & integrality validation.
pub fn convertF64ToNumber(comptime T: type, num: f64): AuxResult(T) {
    if (std.math.isNan(num) or std.math.isInf(num)) {
        return AuxResult(T).errVal(SerdeAuxError.invalidNumber("non-finite number"));
    }
    const info = @typeInfo(T);
    switch (info) {
        .float => {
            return AuxResult(T).okVal(@floatCast(num));
        },
        .int => |int_info| {
            if (@trunc(num) != num) {
                return AuxResult(T).errVal(SerdeAuxError.invalidNumber("expected integer, found fractional float"));
            }
            if (int_info.signedness == .unsigned) {
                if (num < 0.0) {
                    return AuxResult(T).errVal(SerdeAuxError.overflow("negative number for unsigned integer"));
                }
                const max_f: f64 = @floatFromInt(std.math.maxInt(T));
                if (num > max_f) {
                    return AuxResult(T).errVal(SerdeAuxError.overflow("number exceeds unsigned integer max"));
                }
                return AuxResult(T).okVal(@intFromFloat(num));
            } else {
                const min_f: f64 = @floatFromInt(std.math.minInt(T));
                const max_f: f64 = @floatFromInt(std.math.maxInt(T));
                if (num < min_f or num > max_f) {
                    return AuxResult(T).errVal(SerdeAuxError.overflow("number out of signed integer range"));
                }
                return AuxResult(T).okVal(@intFromFloat(num));
            }
        },
        else => {
            return AuxResult(T).errVal(SerdeAuxError.invalidType("target type is not numeric"));
        },
    }
}

/// Deserializes a number from a JSON number OR a JSON string containing a number.
/// Matches `serde_aux::field_attributes::deserialize_number_from_string`.
pub fn deserializeNumberFromString(comptime T: type, val: JsonValue): AuxResult(T) {
    if (val.isNumber()) {
        return convertF64ToNumber(T, val.asNumber() ?? 0.0);
    }
    if (val.isString()) {
        return parseNumberStr(T, val.asString() ?? "");
    }
    return AuxResult(T).errVal(SerdeAuxError.invalidType("expected number or numeric string"));
}

/// Convenience wrapper that parses a JSON snippet via `cap:json` and deserializes a number from string/number.
pub fn deserializeNumberFromJson(comptime T: type, allocator: std.mem.Allocator, json_src: []const u8): AuxResult(T) {
    const val = JSON.parse(allocator, json_src) catch {
        return AuxResult(T).errVal(SerdeAuxError.parseJsonFailed("invalid JSON input"));
    };
    return deserializeNumberFromString(T, val);
}

/// Deserializes an optional number from a JSON number, numeric string, empty string (=> null), or null (=> null).
/// Matches `serde_aux::field_attributes::deserialize_option_number_from_string`.
pub fn deserializeOptionNumberFromString(comptime T: type, val: JsonValue): AuxResult(T?) {
    if (val.isNull()) {
        return AuxResult(T?).okVal(null);
    }
    if (val.isString()) {
        const s = trim(val.asString() ?? "");
        if (s.len == 0) {
            return AuxResult(T?).okVal(null);
        }
        const parsed = parseNumberStr(T, s);
        if (parsed.isErr()) return AuxResult(T?).errVal(parsed.err);
        return AuxResult(T?).okVal(parsed.value);
    }
    if (val.isNumber()) {
        const conv = convertF64ToNumber(T, val.asNumber() ?? 0.0);
        if (conv.isErr()) return AuxResult(T?).errVal(conv.err);
        return AuxResult(T?).okVal(conv.value);
    }
    return AuxResult(T?).errVal(SerdeAuxError.invalidType("expected null, number, or numeric string"));
}

/// Deserializes a `bool` from bool, integer (0/1), float (0.0/1.0), or string ("true"/"false"/"1"/"0"/"1.0"/"0.0").
/// Matches `serde_aux::field_attributes::deserialize_bool_from_anything`.
pub fn deserializeBoolFromAnything(val: JsonValue): AuxResult(bool) {
    if (val.isBool()) {
        return AuxResult(bool).okVal(val.asBool() ?? false);
    }
    if (val.isNumber()) {
        const f = val.asNumber() ?? 0.0;
        if (@abs(f - 1.0) < F64_EPSILON) {
            return AuxResult(bool).okVal(true);
        }
        if (f == 0.0) {
            return AuxResult(bool).okVal(false);
        }
        return AuxResult(bool).errVal(SerdeAuxError.invalidBool("The number is neither 1 nor 0"));
    }
    if (val.isString()) {
        const s = trim(val.asString() ?? "");
        if (eqIgnoreCase(s, "true")) {
            return AuxResult(bool).okVal(true);
        }
        if (eqIgnoreCase(s, "false")) {
            return AuxResult(bool).okVal(false);
        }
        const int_res = parseNumberStr(i64, s);
        if (int_res.isOk()) {
            if (int_res.value == 1) return AuxResult(bool).okVal(true);
            if (int_res.value == 0) return AuxResult(bool).okVal(false);
            return AuxResult(bool).errVal(SerdeAuxError.invalidBool("The number is neither 1 nor 0"));
        }
        const flt_res = parseNumberStr(f64, s);
        if (flt_res.isOk()) {
            const f = flt_res.value;
            if (@abs(f - 1.0) < F64_EPSILON) return AuxResult(bool).okVal(true);
            if (f == 0.0) return AuxResult(bool).okVal(false);
            return AuxResult(bool).errVal(SerdeAuxError.invalidBool("The number is neither 1.0 nor 0.0"));
        }
        return AuxResult(bool).errVal(SerdeAuxError.invalidBool("Could not parse boolean from string"));
    }
    return AuxResult(bool).errVal(SerdeAuxError.invalidBool("Unsupported JSON value for bool"));
}

/// Convenience wrapper parsing JSON via `cap:json` and applying `deserializeBoolFromAnything`.
pub fn deserializeBoolFromJson(allocator: std.mem.Allocator, json_src: []const u8): AuxResult(bool) {
    const val = JSON.parse(allocator, json_src) catch {
        return AuxResult(bool).errVal(SerdeAuxError.parseJsonFailed("invalid JSON input"));
    };
    return deserializeBoolFromAnything(val);
}

/// Format an `f64` into an `OwnedString` without trailing `.0` when exact integer.
pub fn formatNumberToString(allocator: std.mem.Allocator, num: f64): AuxResult(OwnedString) {
    let buf = OwnedBytes.init(allocator);
    let tmp: [64]u8 = undefined;
    let formatted: []const u8 = "";
    if (!std.math.isNan(num) and !std.math.isInf(num) and @trunc(num) == num and num >= -9007199254740992.0 and num <= 9007199254740992.0) {
        const iv: i64 = @intFromFloat(num);
        formatted = std.fmt.bufPrint(tmp[0..64], "{d}", .{iv}) catch {
            return AuxResult(OwnedString).errVal(SerdeAuxError.invalidNumber("failed to format int"));
        };
    } else {
        formatted = std.fmt.bufPrint(tmp[0..64], "{d}", .{num}) catch {
            return AuxResult(OwnedString).errVal(SerdeAuxError.invalidNumber("failed to format float"));
        };
    }
    buf.appendSlice(formatted) catch {
        return AuxResult(OwnedString).errVal(SerdeAuxError.outOfMemory());
    };
    return AuxResult(OwnedString).okVal(OwnedString.fromOwned(allocator, buf));
}

/// Deserializes a string from either a JSON string or a JSON number.
/// Matches `serde_aux::field_attributes::deserialize_string_from_number`.
pub fn deserializeStringFromNumber(allocator: std.mem.Allocator, val: JsonValue): AuxResult(OwnedString) {
    if (val.isString()) {
        return AuxResult(OwnedString).okVal(OwnedString.borrowed(val.asString() ?? ""));
    }
    if (val.isNumber()) {
        return formatNumberToString(allocator, val.asNumber() ?? 0.0);
    }
    return AuxResult(OwnedString).errVal(SerdeAuxError.invalidType("expected string or number"));
}

/// Deserializes a `TimestampUtc` from a Unix timestamp in milliseconds (number or numeric string).
/// Matches `serde_aux::field_attributes::deserialize_datetime_utc_from_milliseconds`.
pub fn deserializeDatetimeUtcFromMilliseconds(val: JsonValue): AuxResult(TimestampUtc) {
    if (val.isNumber()) {
        const f = val.asNumber() ?? 0.0;
        if (std.math.isNan(f) or std.math.isInf(f)) {
            return AuxResult(TimestampUtc).errVal(SerdeAuxError.invalidTimestamp("non-finite timestamp"));
        }
        if (@trunc(f) == f and f >= -9007199254740992.0 and f <= 9007199254740992.0) {
            return AuxResult(TimestampUtc).okVal(TimestampUtc.fromMillisI64(@intFromFloat(f)));
        }
        return AuxResult(TimestampUtc).okVal(TimestampUtc.fromMillisF64(f));
    }
    if (val.isString()) {
        const s = trim(val.asString() ?? "");
        const iv = parseNumberStr(i64, s);
        if (iv.isOk()) {
            return AuxResult(TimestampUtc).okVal(TimestampUtc.fromMillisI64(iv.value));
        }
        const fv = parseNumberStr(f64, s);
        if (fv.isOk()) {
            return AuxResult(TimestampUtc).okVal(TimestampUtc.fromMillisF64(fv.value));
        }
        return AuxResult(TimestampUtc).errVal(SerdeAuxError.invalidTimestamp("invalid millisecond timestamp string"));
    }
    return AuxResult(TimestampUtc).errVal(SerdeAuxError.invalidTimestamp("expected number or string for timestamp"));
}

/// Deserializes a `TimestampUtc` from a Unix timestamp in seconds (integer, float, or numeric string).
/// Matches `serde_aux::field_attributes::deserialize_datetime_utc_from_seconds`.
pub fn deserializeDatetimeUtcFromSeconds(val: JsonValue): AuxResult(TimestampUtc) {
    if (val.isNumber()) {
        const f = val.asNumber() ?? 0.0;
        if (std.math.isNan(f) or std.math.isInf(f)) {
            return AuxResult(TimestampUtc).errVal(SerdeAuxError.invalidTimestamp("non-finite timestamp"));
        }
        return AuxResult(TimestampUtc).okVal(TimestampUtc.fromSecondsF64(f));
    }
    if (val.isString()) {
        const s = trim(val.asString() ?? "");
        const iv = parseNumberStr(i64, s);
        if (iv.isOk()) {
            return AuxResult(TimestampUtc).okVal(TimestampUtc.fromTimestamp(iv.value, 0));
        }
        const fv = parseNumberStr(f64, s);
        if (fv.isOk()) {
            return AuxResult(TimestampUtc).okVal(TimestampUtc.fromSecondsF64(fv.value));
        }
        return AuxResult(TimestampUtc).errVal(SerdeAuxError.invalidTimestamp("invalid second timestamp string"));
    }
    return AuxResult(TimestampUtc).errVal(SerdeAuxError.invalidTimestamp("expected number or string for timestamp"));
}

/// Core primitive JSON value deserializer supporting ints, floats, bool, and `[]const u8`.
pub fn deserializeJsonPrimitive(comptime T: type, val: JsonValue): AuxResult(T) {
    if (T == bool) {
        if (val.isBool()) return AuxResult(T).okVal(val.asBool() ?? false);
        return AuxResult(T).errVal(SerdeAuxError.invalidType("expected bool"));
    }
    if (T == []const u8) {
        if (val.isString()) return AuxResult(T).okVal(val.asString() ?? "");
        return AuxResult(T).errVal(SerdeAuxError.invalidType("expected string"));
    }
    const info = @typeInfo(T);
    switch (info) {
        .int, .float => {
            if (val.isNumber()) return convertF64ToNumber(T, val.asNumber() ?? 0.0);
            return AuxResult(T).errVal(SerdeAuxError.invalidType("expected number"));
        },
        else => {
            return AuxResult(T).errVal(SerdeAuxError.invalidType("unsupported primitive type"));
        },
    }
}

/// If `val` is JSON `null`, returns `default_val`; otherwise deserializes `T`.
/// Matches `serde_aux::field_attributes::deserialize_default_from_null`.
pub fn deserializeDefaultFromNull(comptime T: type, val: JsonValue, default_val: T): AuxResult(T) {
    if (val.isNull()) {
        return AuxResult(T).okVal(default_val);
    }
    return deserializeJsonPrimitive(T, val);
}

/// If `val` is an empty JSON object `{}` (or null), returns `default_val`; otherwise deserializes `T`.
/// Matches `serde_aux::field_attributes::deserialize_default_from_empty_object`.
pub fn deserializeDefaultFromEmptyObject(comptime T: type, val: JsonValue, default_val: T): AuxResult(T) {
    if (val.isObject() and val.len() == 0) {
        return AuxResult(T).okVal(default_val);
    }
    if (val.isNull()) {
        return AuxResult(T).okVal(default_val);
    }
    return deserializeJsonPrimitive(T, val);
}

/// Attempts to deserialize `T`, invoking `fallback_fn()` if deserialization fails.
/// Matches `serde_aux::field_attributes::deserialize_to_type_or_fallback`.
pub fn deserializeToTypeOrFallback(comptime T: type, val: JsonValue, fallback_fn: *const fn (): T): T {
    const res = deserializeJsonPrimitive(T, val);
    if (res.isOk()) return res.value;
    return fallback_fn();
}

/// Attempts to deserialize `T`, returning `null` if deserialization fails.
/// Matches `serde_aux::field_attributes::deserialize_to_type_or_none`.
pub fn deserializeToTypeOrNone(comptime T: type, val: JsonValue): T? {
    const res = deserializeJsonPrimitive(T, val);
    if (res.isOk()) return res.value;
    return null;
}

/// Result of `deserializeToTypeOrStringLossy`: either a typed value `T` or a lossy string fallback.
pub fn TypeOrLossyString(comptime T: type): type {
    return struct {
        const Self = @This();
        pub is_typed: bool = false,
        pub typed: T = undefined,
        pub lossy: OwnedString = OwnedString.borrowed(""),

        pub fn deinit(*_) {
            _.lossy.deinit();
        }

        pub fn isTyped(): bool { return _.is_typed; }
        pub fn isLossy(): bool { return !_.is_typed; }
        pub fn lossyStr(): []const u8 { return _.lossy.asSlice(); }
    };
}

/// Attempts to deserialize `T`; on failure, converts the JSON value lossily into a string representation.
/// Matches `serde_aux::field_attributes::deserialize_to_type_or_string_lossy`.
pub fn deserializeToTypeOrStringLossy(
    comptime T: type,
    allocator: std.mem.Allocator,
    val: JsonValue,
): TypeOrLossyString(T) {
    const res = deserializeJsonPrimitive(T, val);
    if (res.isOk()) {
        return TypeOrLossyString(T){
            .is_typed = true,
            .typed = res.value,
            .lossy = OwnedString.borrowed(""),
        };
    }
    if (val.isString()) {
        return TypeOrLossyString(T){
            .is_typed = false,
            .lossy = OwnedString.borrowed(val.asString() ?? ""),
        };
    }
    if (val.isBool()) {
        const s: []const u8 = if (val.asBool() ?? false) "true" else "false";
        return TypeOrLossyString(T){
            .is_typed = false,
            .lossy = OwnedString.borrowed(s),
        };
    }
    if (val.isNull()) {
        return TypeOrLossyString(T){
            .is_typed = false,
            .lossy = OwnedString.borrowed("null"),
        };
    }
    if (val.isNumber()) {
        const fmt_res = formatNumberToString(allocator, val.asNumber() ?? 0.0);
        if (fmt_res.isOk()) {
            return TypeOrLossyString(T){
                .is_typed = false,
                .lossy = fmt_res.value,
            };
        }
    }
    return TypeOrLossyString(T){
        .is_typed = false,
        .lossy = OwnedString.borrowed(""),
    };
}
