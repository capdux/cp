// Math utility helpers ported from utila/lib/math/{clamp,numberIsInt,valueIsInt}.js
const std = @import("std");
import { JsonValue } from "cap:json";

pub fn clamp(value: f64, min_val: f64, max_val: f64): f64 {
    if (value < min_val) return min_val;
    if (value > max_val) return max_val;
    return value;
}

pub fn clampInt(value: i64, min_val: i64, max_val: i64): i64 {
    if (value < min_val) return min_val;
    if (value > max_val) return max_val;
    return value;
}

/// Checks whether a finite float has a non-zero fractional part (mirrors utila/lib/math/numberIsInt.js)
pub fn isFractional(n: f64): bool {
    if (std.math.isNan(n) || std.math.isInf(n)) return true;
    return @rem(n, 1.0) != 0.0;
}

/// Checks whether a finite float is an exact integer (n % 1 === 0)
pub fn numberIsInt(n: f64): bool {
    if (std.math.isNan(n) || std.math.isInf(n)) return false;
    return @rem(n, 1.0) == 0.0;
}

/// Checks whether a JsonValue is a numeric integer
pub fn valueIsInt(val: JsonValue): bool {
    const n = val.asNumber() ?? return false;
    return numberIsInt(n);
}
