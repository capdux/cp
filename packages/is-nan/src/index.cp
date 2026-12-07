// Source: npm/is-nan@1.3.2 (https://github.com/es-shims/is-nan, MIT) | Upstream LOC: 56 -> CP LOC: 57 (101.8%)
import { JsonValue } from "cap:json";

pub const IsNaNFn = *const fn (f64) bool;

pub union(enum) JsValue {
    number: f64,
    string: []const u8,
    boolean: bool,
    null_val: void,
    undefined_val: void,
    object_val: void,
}

/// ES6 Number.isNaN spec-compliant predicate for f64:
/// returns true if and only if value is IEEE-754 NaN (value != value).
pub fn isNaN(value: f64): bool {
    return value != value;
}

/// ES6 Number.isNaN predicate for f32.
pub fn isNaNF32(value: f32): bool {
    return value != value;
}

/// ES6 Number.isNaN predicate over a dynamically typed JS value.
/// Unlike global isNaN, non-number values (strings like "NaN", undefined,
/// objects, booleans, null) strictly return false.
pub fn isNaNValue(value: JsValue): bool {
    return switch (value) {
        .number => |n| n != n,
        else => false,
    };
}

/// ES6 Number.isNaN predicate over a `cap:json` JsonValue.
pub fn isNaNJson(value: JsonValue): bool {
    if (n := value.asNumber()) {
        return n != n;
    }
    return false;
}

/// Direct reference to the ES6 Number.isNaN implementation.
pub fn implementation(value: f64): bool {
    return isNaN(value);
}

/// Returns the ES6-compliant Number.isNaN polyfill function pointer.
pub fn getPolyfill(): IsNaNFn {
    return &isNaN;
}

/// Installs/returns the ES6-compliant Number.isNaN shim.
pub fn shim(): IsNaNFn {
    return getPolyfill();
}
