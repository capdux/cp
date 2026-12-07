// Source: npm/lodash.isfunction@3.0.9 (https://github.com/lodash/lodash, MIT) | Upstream LOC: 155 -> CP LOC: 174 (112.3%)
const std = @import("std");
import { strEq } from "cap:ascii";

/// `Object#toString` result references matching lodash.isfunction@3.0.9.
pub const ASYNC_TAG: []const u8 = "[object AsyncFunction]";
pub const FUNC_TAG: []const u8 = "[object Function]";
pub const GEN_TAG: []const u8 = "[object GeneratorFunction]";
pub const NULL_TAG: []const u8 = "[object Null]";
pub const PROXY_TAG: []const u8 = "[object Proxy]";
pub const UNDEFINED_TAG: []const u8 = "[object Undefined]";

/// Additional standard ECMAScript `Object#toString` tags for non-function values.
pub const OBJECT_TAG: []const u8 = "[object Object]";
pub const ARRAY_TAG: []const u8 = "[object Array]";
pub const REGEXP_TAG: []const u8 = "[object RegExp]";
pub const STRING_TAG: []const u8 = "[object String]";
pub const NUMBER_TAG: []const u8 = "[object Number]";
pub const BOOLEAN_TAG: []const u8 = "[object Boolean]";
pub const SYMBOL_TAG: []const u8 = "[object Symbol]";

/// ECMAScript language value categories modeled for `isFunction` / `isObject` / `baseGetTag`.
pub enum JsValueKind {
    undefined_val,
    null_val,
    boolean_val,
    number_val,
    string_val,
    symbol_val,
    object_val,
    array_val,
    regexp_val,
    function_val,
    async_function_val,
    generator_function_val,
    proxy_val,
}

/// Dynamic JavaScript value descriptor supporting `Symbol.toStringTag` masking and unmasking.
pub struct JsValue {
    pub kind: JsValueKind,
    pub custom_to_string_tag: ([]const u8)? = null,
    pub has_own_tag: bool = false,
    pub frozen_tag: bool = false,

    pub static fn undef(): JsValue { return JsValue { kind: JsValueKind.undefined_val }; }
    pub static fn nullVal(): JsValue { return JsValue { kind: JsValueKind.null_val }; }
    pub static fn boolean(): JsValue { return JsValue { kind: JsValueKind.boolean_val }; }
    pub static fn number(): JsValue { return JsValue { kind: JsValueKind.number_val }; }
    pub static fn str(): JsValue { return JsValue { kind: JsValueKind.string_val }; }
    pub static fn symbol(): JsValue { return JsValue { kind: JsValueKind.symbol_val }; }
    pub static fn object(): JsValue { return JsValue { kind: JsValueKind.object_val }; }
    pub static fn array(): JsValue { return JsValue { kind: JsValueKind.array_val }; }
    pub static fn regexp(): JsValue { return JsValue { kind: JsValueKind.regexp_val }; }
    pub static fn func(): JsValue { return JsValue { kind: JsValueKind.function_val }; }
    pub static fn asyncFunc(): JsValue { return JsValue { kind: JsValueKind.async_function_val }; }
    pub static fn generatorFunc(): JsValue { return JsValue { kind: JsValueKind.generator_function_val }; }
    pub static fn proxy(): JsValue { return JsValue { kind: JsValueKind.proxy_val }; }

    pub static fn withToStringTag(kind: JsValueKind, tag: []const u8, has_own: bool, frozen: bool): JsValue {
        return JsValue {
            kind: kind,
            custom_to_string_tag: tag,
            has_own_tag: has_own,
            frozen_tag: frozen,
        };
    }
}

/// Converts `value` to its intrinsic `Object.prototype.toString` tag, ignoring custom `Symbol.toStringTag`.
pub fn intrinsicToStringTag(kind: JsValueKind): []const u8 {
    return switch (kind) {
        .undefined_val => UNDEFINED_TAG,
        .null_val => NULL_TAG,
        .boolean_val => BOOLEAN_TAG,
        .number_val => NUMBER_TAG,
        .string_val => STRING_TAG,
        .symbol_val => SYMBOL_TAG,
        .object_val => OBJECT_TAG,
        .array_val => ARRAY_TAG,
        .regexp_val => REGEXP_TAG,
        .function_val => FUNC_TAG,
        .async_function_val => ASYNC_TAG,
        .generator_function_val => GEN_TAG,
        .proxy_val => PROXY_TAG,
    };
}

/// Converts `value` to a string using `Object.prototype.toString` (respecting `Symbol.toStringTag`).
pub fn objectToString(value: JsValue): []const u8 {
    if (custom := value.custom_to_string_tag) {
        return custom;
    }
    return intrinsicToStringTag(value.kind);
}

/// A specialized version of `baseGetTag` which ignores `Symbol.toStringTag` values when mutable,
/// matching lodash's `getRawTag` unmask/restore algorithm.
pub fn getRawTag(value: *JsValue): []const u8 {
    const is_own = value.has_own_tag;
    const saved_tag = value.custom_to_string_tag;
    let unmasked = false;

    if (!value.frozen_tag) {
        value.custom_to_string_tag = null;
        unmasked = true;
    }

    const result = objectToString(value.*);

    if (unmasked) {
        if (is_own) {
            value.custom_to_string_tag = saved_tag;
        } else {
            value.custom_to_string_tag = null;
            value.has_own_tag = false;
        }
    }
    return result;
}

/// The base implementation of `getTag` without fallbacks for buggy environments.
pub fn baseGetTag(value: JsValue): []const u8 {
    if (value.kind == JsValueKind.undefined_val) return UNDEFINED_TAG;
    if (value.kind == JsValueKind.null_val) return NULL_TAG;
    if (value.custom_to_string_tag != null) {
        let copy = value;
        return getRawTag(&copy);
    }
    return objectToString(value);
}

/// Checks if `value` is the ECMAScript language type of `Object`
/// (e.g. arrays, functions, objects, regexes, proxies).
pub fn isObject(value: JsValue): bool {
    return switch (value.kind) {
        .object_val,
        .array_val,
        .regexp_val,
        .function_val,
        .async_function_val,
        .generator_function_val,
        .proxy_val,
        => true,
        else => false,
    };
}

/// Returns true if an `Object#toString` tag represents a callable/function classification.
pub fn isFunctionTag(tag: []const u8): bool {
    return strEq(tag, FUNC_TAG) ||
        strEq(tag, GEN_TAG) ||
        strEq(tag, ASYNC_TAG) ||
        strEq(tag, PROXY_TAG);
}

/// Checks if `value` is classified as a `Function` object.
/// Matches `_.isFunction` semantics: `Function`, `GeneratorFunction`, `AsyncFunction`, `Proxy`.
pub fn isFunction(value: JsValue): bool {
    if (!isObject(value)) {
        return false;
    }
    const tag = baseGetTag(value);
    return isFunctionTag(tag);
}

/// Compile-time helper checking whether a Zig/CP type `T` is a function or function pointer type.
pub fn isFnType(comptime T: type): bool {
    return switch (@typeInfo(T)) {
        .@"fn" => true,
        .pointer => |p| @typeInfo(p.child) == .@"fn",
        else => false,
    };
}
