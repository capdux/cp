// Source: npm/lodash.isarguments@3.1.0 (https://github.com/lodash/lodash, MIT) | Upstream LOC: 229 -> CP LOC: 237 (103.5%)
const std = @import("std");
import { strEq } from "cap:ascii";

/// Used as references for various `Number` constants.
pub const MAX_SAFE_INTEGER: f64 = 9007199254740991.0;
pub const MAX_SAFE_INTEGER_U64: u64 = 9007199254740991;

/// `Object#toString` result references matching lodash.isarguments@3.1.0.
pub const ARGS_TAG: []const u8 = "[object Arguments]";
pub const FUNC_TAG: []const u8 = "[object Function]";
pub const GEN_TAG: []const u8 = "[object GeneratorFunction]";
pub const OBJECT_TAG: []const u8 = "[object Object]";
pub const ARRAY_TAG: []const u8 = "[object Array]";
pub const STRING_TAG: []const u8 = "[object String]";
pub const NUMBER_TAG: []const u8 = "[object Number]";
pub const BOOLEAN_TAG: []const u8 = "[object Boolean]";
pub const REGEXP_TAG: []const u8 = "[object RegExp]";
pub const NULL_TAG: []const u8 = "[object Null]";
pub const UNDEFINED_TAG: []const u8 = "[object Undefined]";

/// ECMAScript language value categories modeled for `isArguments` and its lodash predicates.
pub enum JsValueKind {
    undefined_val,
    null_val,
    boolean_val,
    number_val,
    string_val,
    object_val,
    array_val,
    arguments_val,
    regexp_val,
    function_val,
    generator_function_val,
}

/// Dynamic JavaScript value descriptor capturing `typeof`, `length`, `callee` own/enumerable
/// descriptors, and `Object.prototype.toString` tag semantics from lodash.isarguments@3.1.0.
pub struct JsValue {
    pub kind: JsValueKind,
    pub length: f64? = null,
    pub has_own_callee: bool = false,
    pub callee_enumerable: bool = false,
    pub custom_tag: ([]const u8)? = null,

    pub static fn undef(): JsValue {
        return JsValue { kind: JsValueKind.undefined_val };
    }

    pub static fn nullVal(): JsValue {
        return JsValue { kind: JsValueKind.null_val };
    }

    pub static fn boolean(): JsValue {
        return JsValue { kind: JsValueKind.boolean_val };
    }

    pub static fn number(): JsValue {
        return JsValue { kind: JsValueKind.number_val };
    }

    pub static fn str(len: usize): JsValue {
        return JsValue {
            kind: JsValueKind.string_val,
            length: @floatFromInt(len),
        };
    }

    pub static fn object(): JsValue {
        return JsValue { kind: JsValueKind.object_val };
    }

    pub static fn array(len: usize): JsValue {
        return JsValue {
            kind: JsValueKind.array_val,
            length: @floatFromInt(len),
        };
    }

    /// Standard non-strict `arguments` object: own non-enumerable `callee`, `[object Arguments]`.
    pub static fn args(len: usize): JsValue {
        return JsValue {
            kind: JsValueKind.arguments_val,
            length: @floatFromInt(len),
            has_own_callee: true,
            callee_enumerable: false,
        };
    }

    /// Safari 8.1 strict-mode `arguments` object where `arguments.callee` is enumerable,
    /// handled by the `objectToString.call(value) == argsTag` fallback in lodash.isarguments@3.1.0.
    pub static fn strictSafariArgs(len: usize): JsValue {
        return JsValue {
            kind: JsValueKind.arguments_val,
            length: @floatFromInt(len),
            has_own_callee: true,
            callee_enumerable: true,
        };
    }

    /// Plain array-like object (e.g. `{ length: n }`) without `callee`.
    pub static fn arrayLikeObject(len: f64): JsValue {
        return JsValue {
            kind: JsValueKind.object_val,
            length: len,
        };
    }

    /// Plain object with custom `length`, `callee` descriptor, and optional `toStringTag`.
    pub static fn customObject(
        len: f64?,
        has_own_callee: bool,
        callee_enumerable: bool,
        custom_tag: ([]const u8)?,
    ): JsValue {
        return JsValue {
            kind: JsValueKind.object_val,
            length: len,
            has_own_callee: has_own_callee,
            callee_enumerable: callee_enumerable,
            custom_tag: custom_tag,
        };
    }

    pub static fn regexp(): JsValue {
        return JsValue { kind: JsValueKind.regexp_val };
    }

    pub static fn func(arity: usize): JsValue {
        return JsValue {
            kind: JsValueKind.function_val,
            length: @floatFromInt(arity),
        };
    }

    pub static fn generatorFunc(arity: usize): JsValue {
        return JsValue {
            kind: JsValueKind.generator_function_val,
            length: @floatFromInt(arity),
        };
    }
}

/// Resolves `Object.prototype.toString.call(value)`.
pub fn objectToString(value: JsValue): []const u8 {
    if (tag := value.custom_tag) {
        return tag;
    }
    return switch (value.kind) {
        .undefined_val => UNDEFINED_TAG,
        .null_val => NULL_TAG,
        .boolean_val => BOOLEAN_TAG,
        .number_val => NUMBER_TAG,
        .string_val => STRING_TAG,
        .object_val => OBJECT_TAG,
        .array_val => ARRAY_TAG,
        .arguments_val => ARGS_TAG,
        .regexp_val => REGEXP_TAG,
        .function_val => FUNC_TAG,
        .generator_function_val => GEN_TAG,
    };
}

/// Equivalent to `hasOwnProperty.call(value, 'callee')`.
pub fn hasOwnCallee(value: JsValue): bool {
    return value.has_own_callee;
}

/// Equivalent to `propertyIsEnumerable.call(value, 'callee')`.
pub fn propertyIsEnumerableCallee(value: JsValue): bool {
    return value.has_own_callee && value.callee_enumerable;
}

/// Checks if `value` is the language type of `Object` (objects, arrays, functions, regexps).
pub fn isObject(value: JsValue): bool {
    return switch (value.kind) {
        .object_val,
        .array_val,
        .arguments_val,
        .regexp_val,
        .function_val,
        .generator_function_val,
        => true,
        else => false,
    };
}

/// Checks if `value` is object-like (not null/undefined and `typeof value == 'object'`).
pub fn isObjectLike(value: JsValue): bool {
    return switch (value.kind) {
        .object_val,
        .array_val,
        .arguments_val,
        .regexp_val,
        => true,
        else => false,
    };
}

/// Checks if `value` is classified as a `Function` or `GeneratorFunction` object.
pub fn isFunction(value: JsValue): bool {
    const tag = if (isObject(value)) objectToString(value) else "";
    return strEq(tag, FUNC_TAG) || strEq(tag, GEN_TAG);
}

/// Checks if `value` is a valid array-like length (`0 <= value <= MAX_SAFE_INTEGER` and integer).
pub fn isLength(value: f64?): bool {
    const n = value orelse return false;
    if (std.math.isNan(n) || std.math.isInf(n)) return false;
    return n > -1.0 && @rem(n, 1.0) == 0.0 && n <= MAX_SAFE_INTEGER;
}

/// Integer convenience overload for `isLength`.
pub fn isLengthInt(value: i64): bool {
    return value >= 0 && @as(u64, @intCast(value)) <= MAX_SAFE_INTEGER_U64;
}

/// Checks if `value` is array-like (`value != null && isLength(value.length) && !isFunction(value)`).
pub fn isArrayLike(value: JsValue): bool {
    if (value.kind == JsValueKind.null_val || value.kind == JsValueKind.undefined_val) {
        return false;
    }
    return isLength(value.length) && !isFunction(value);
}

/// Checks if `value` is an array-like object (`isObjectLike(value) && isArrayLike(value)`).
pub fn isArrayLikeObject(value: JsValue): bool {
    return isObjectLike(value) && isArrayLike(value);
}

/// Checks if `value` is likely an `arguments` object.
/// Matches lodash.isarguments@3.1.0 including the Safari 8.1 strict-mode `callee` fallback.
pub fn isArguments(value: JsValue): bool {
    return isArrayLikeObject(value) &&
        hasOwnCallee(value) &&
        (!propertyIsEnumerableCallee(value) || strEq(objectToString(value), ARGS_TAG));
}
