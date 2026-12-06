// Source: npm/is-typedarray@1.0.0 (https://github.com/hughsk/is-typedarray, MIT) | Upstream LOC: 41 -> CP LOC: 130 (317.1%)

const std = @import("std");

/// The 9 ECMAScript TypedArray `Object.prototype.toString` tags recognized by `is-typedarray@1.0.0`.
pub const TYPED_ARRAY_NAMES: [9][]const u8 = .{
    "[object Int8Array]",
    "[object Int16Array]",
    "[object Int32Array]",
    "[object Uint8Array]",
    "[object Uint8ClampedArray]",
    "[object Uint16Array]",
    "[object Uint32Array]",
    "[object Float32Array]",
    "[object Float64Array]",
};

/// Runtime TypedArray constructor kind (for strict `instanceof` checks).
pub enum TypedArrayKind {
    Int8Array,
    Int16Array,
    Int32Array,
    Uint8Array,
    Uint8ClampedArray,
    Uint16Array,
    Uint32Array,
    Float32Array,
    Float64Array,
    Other,
}

/// Runtime value descriptor supporting both strict (`instanceof`) and loose (`toString`) checks.
pub struct JsValue {
    pub kind: TypedArrayKind,
    pub to_string_tag: ([]const u8)?,

    /// Construct a `JsValue` with a concrete `TypedArrayKind`.
    pub static fn ofKind(kind: TypedArrayKind) -> JsValue {
        return JsValue{
            .kind = kind,
            .to_string_tag = null,
        };
    }

    /// Construct a cross-realm / custom-tagged `JsValue` (strict returns false, loose checks tag).
    pub static fn fromTag(tag: []const u8) -> JsValue {
        return JsValue{
            .kind = .Other,
            .to_string_tag = tag,
        };
    }

    /// Construct a non-TypedArray `JsValue`.
    pub static fn other() -> JsValue {
        return JsValue{
            .kind = .Other,
            .to_string_tag = "[object Object]",
        };
    }

    /// Return the `Object.prototype.toString.call(arr)` tag string.
    pub fn objectToString() -> []const u8 {
        if (_.to_string_tag != null) {
            return _.to_string_tag.?;
        }
        return switch (_.kind) {
            .Int8Array => "[object Int8Array]",
            .Int16Array => "[object Int16Array]",
            .Int32Array => "[object Int32Array]",
            .Uint8Array => "[object Uint8Array]",
            .Uint8ClampedArray => "[object Uint8ClampedArray]",
            .Uint16Array => "[object Uint16Array]",
            .Uint32Array => "[object Uint32Array]",
            .Float32Array => "[object Float32Array]",
            .Float64Array => "[object Float64Array]",
            .Other => "[object Object]",
        };
    }
}

/// Check whether a `toString` tag matches any of the 9 upstream `names` entries.
pub fn isTypedArrayTag(tag: []const u8) -> bool {
    let i: usize = 0;
    while (i < TYPED_ARRAY_NAMES.len) {
        if (std.mem.eql(u8, tag, TYPED_ARRAY_NAMES[i])) {
            return true;
        }
        i += 1;
    }
    return false;
}

/// Strict TypedArray check (`instanceof Int8Array || ... || instanceof Float64Array`).
/// Mirrors `isStrictTypedArray(arr)` / `isTypedArray.strict(arr)` in `npm/is-typedarray@1.0.0`.
pub fn isStrictTypedArray(arr: JsValue) -> bool {
    return switch (arr.kind) {
        .Int8Array,
        .Int16Array,
        .Int32Array,
        .Uint8Array,
        .Uint8ClampedArray,
        .Uint16Array,
        .Uint32Array,
        .Float32Array,
        .Float64Array => true,
        .Other => false,
    };
}

/// Loose TypedArray check (`names[Object.prototype.toString.call(arr)]`).
/// Mirrors `isLooseTypedArray(arr)` / `isTypedArray.loose(arr)` in `npm/is-typedarray@1.0.0`.
pub fn isLooseTypedArray(arr: JsValue) -> bool {
    return isTypedArrayTag(arr.objectToString());
}

/// Detect whether `arr` is a TypedArray (strict OR loose).
/// Mirrors `module.exports = isTypedArray` in `npm/is-typedarray@1.0.0`.
pub fn isTypedArray(arr: JsValue) -> bool {
    return isStrictTypedArray(arr) or isLooseTypedArray(arr);
}

/// Alias for `isStrictTypedArray`, matching `isTypedArray.strict`.
pub fn strict(arr: JsValue) -> bool {
    return isStrictTypedArray(arr);
}

/// Alias for `isLooseTypedArray`, matching `isTypedArray.loose`.
pub fn loose(arr: JsValue) -> bool {
    return isLooseTypedArray(arr);
}
