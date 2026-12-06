// Source: npm/object-is@1.1.6 (https://github.com/es-shims/object-is, MIT) | Upstream LOC: 61 -> CP LOC: 182 (298.4%)

const std = @import("std");

/// Returns `true` if `value` is IEEE-754 `NaN` (`value !== value` in JS).
pub fn numberIsNaN(value: f64): bool {
    return std.math.isNan(value);
}

/// Single-precision variant of `numberIsNaN`.
pub fn numberIsNaN32(value: f32): bool {
    return std.math.isNan(value);
}

/// ES2015 `SameValue` comparison for 64-bit IEEE-754 floating-point numbers.
/// Differentiates between `+0.0` and `-0.0`, and considers `NaN` equal to `NaN`.
pub fn isF64(a: f64, b: f64): bool {
    if (a == 0.0 && b == 0.0) {
        // Equivalent to `1 / a === 1 / b`: compares sign bit of +0.0 vs -0.0.
        return @as(u64, @bitCast(a)) == @as(u64, @bitCast(b));
    }
    if (a == b) {
        return true;
    }
    if (numberIsNaN(a) && numberIsNaN(b)) {
        return true;
    }
    return false;
}

/// ES2015 `SameValue` comparison for 32-bit IEEE-754 floating-point numbers.
/// Differentiates between `+0.0` and `-0.0`, and considers `NaN` equal to `NaN`.
pub fn isF32(a: f32, b: f32): bool {
    if (a == 0.0 && b == 0.0) {
        return @as(u32, @bitCast(a)) == @as(u32, @bitCast(b));
    }
    if (a == b) {
        return true;
    }
    if (numberIsNaN32(a) && numberIsNaN32(b)) {
        return true;
    }
    return false;
}

/// Exact equality for signed 64-bit integers.
pub fn isI64(a: i64, b: i64): bool {
    return a == b;
}

/// Exact equality for booleans.
pub fn isBool(a: bool, b: bool): bool {
    return a == b;
}

/// Exact equality for UTF-8 byte strings.
pub fn isString(a: []const u8, b: []const u8): bool {
    return std.mem.eql(u8, a, b);
}

/// Dynamic JavaScript value representation for ES2015 `Object.is(a, b)` (`SameValue`).
pub const JsValue = union(enum) {
    undefined_val,
    null_val,
    bool_val: bool,
    number_val: f64,
    string_val: []const u8,
    bigint_val: i128,
    symbol_id: u64,
    object_id: u64,

    /// Constructs a `JsValue` wrapping `undefined`.
    pub static fn undef(): JsValue {
        return JsValue{ .undefined_val = {} };
    }

    /// Constructs a `JsValue` wrapping `null`.
    pub static fn nullVal(): JsValue {
        return JsValue{ .null_val = {} };
    }

    /// Constructs a `JsValue` wrapping a boolean.
    pub static fn fromBool(v: bool): JsValue {
        return JsValue{ .bool_val = v };
    }

    /// Constructs a `JsValue` wrapping an IEEE-754 number.
    pub static fn fromNumber(v: f64): JsValue {
        return JsValue{ .number_val = v };
    }

    /// Constructs a `JsValue` wrapping a string slice.
    pub static fn fromString(v: []const u8): JsValue {
        return JsValue{ .string_val = v };
    }

    /// Constructs a `JsValue` wrapping a BigInt.
    pub static fn fromBigInt(v: i128): JsValue {
        return JsValue{ .bigint_val = v };
    }

    /// Constructs a `JsValue` wrapping a unique Symbol identity.
    pub static fn fromSymbol(id: u64): JsValue {
        return JsValue{ .symbol_id = id };
    }

    /// Constructs a `JsValue` wrapping an Object reference identity.
    pub static fn fromObject(id: u64): JsValue {
        return JsValue{ .object_id = id };
    }
};

/// Core ES2015 `SameValue` implementation (`implementation.js`).
/// Returns `true` if `a` and `b` are the same value:
/// - `NaN` is the same as `NaN`
/// - `+0` is NOT the same as `-0`
/// - Distinct types are never equal (`null !== undefined`, `0 !== false`, etc.)
/// - Objects/Symbols are compared by identity
pub fn implementation(a: JsValue, b: JsValue): bool {
    const tagA = std.meta.activeTag(a);
    const tagB = std.meta.activeTag(b);
    if (tagA != tagB) {
        return false;
    }
    return switch (a) {
        .undefined_val => true,
        .null_val => true,
        .bool_val => |va| va == b.bool_val,
        .number_val => |va| isF64(va, b.number_val),
        .string_val => |va| std.mem.eql(u8, va, b.string_val),
        .bigint_val => |va| va == b.bigint_val,
        .symbol_id => |va| va == b.symbol_id,
        .object_id => |va| va == b.object_id,
    };
}

/// Primary `object-is` entry point (`index.js`): compares two `JsValue`s using `SameValue`.
pub fn is(a: JsValue, b: JsValue): bool {
    return implementation(a, b);
}

/// Function pointer type for the `Object.is` polyfill.
pub const ObjectIsFn = *const fn (JsValue, JsValue) bool;

/// Returns the ES2015 `Object.is` polyfill function (`polyfill.js`).
pub fn getPolyfill(): ObjectIsFn {
    return &implementation;
}

/// Installs/returns the ES2015 `Object.is` shim (`shim.js`).
pub fn shim(): ObjectIsFn {
    return getPolyfill();
}

/// Auto-shim entry point (`auto.js`): invokes `shim()` and returns the active function.
pub fn autoShim(): ObjectIsFn {
    return shim();
}

/// Namespace-style facade mirroring the CommonJS export object of `object-is`
/// (`is`, `is.implementation`, `is.getPolyfill`, `is.shim`).
pub struct ObjectIs {
    /// Invokes `Object.is(a, b)`.
    pub static fn call(a: JsValue, b: JsValue): bool {
        return is(a, b);
    }

    /// Direct reference to the spec implementation.
    pub static fn impl(a: JsValue, b: JsValue): bool {
        return implementation(a, b);
    }

    /// Returns the polyfill function pointer.
    pub static fn polyfill(): ObjectIsFn {
        return getPolyfill();
    }

    /// Installs and returns the shim function pointer.
    pub static fn installShim(): ObjectIsFn {
        return shim();
    }
}
