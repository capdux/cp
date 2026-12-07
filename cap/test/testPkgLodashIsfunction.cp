// Tests for lodash.isfunction (npm/lodash.isfunction@3.0.9)
const std = @import("std");
import {
    ASYNC_TAG,
    FUNC_TAG,
    GEN_TAG,
    NULL_TAG,
    PROXY_TAG,
    UNDEFINED_TAG,
    OBJECT_TAG,
    JsValueKind,
    JsValue,
    intrinsicToStringTag,
    objectToString,
    getRawTag,
    baseGetTag,
    isObject,
    isFunctionTag,
    isFunction,
    isFnType,
} from "../../packages/lodash.isfunction/src/index.cp";

fn sampleCallback(x: i32): i32 {
    return x + 1;
}

fn main(): !void {
    // Function classifications -> true
    try std.testing.expect(isFunction(JsValue.func()));
    try std.testing.expect(isFunction(JsValue.asyncFunc()));
    try std.testing.expect(isFunction(JsValue.generatorFunc()));
    try std.testing.expect(isFunction(JsValue.proxy()));

    // Non-function values -> false
    try std.testing.expect(!isFunction(JsValue.undef()));
    try std.testing.expect(!isFunction(JsValue.nullVal()));
    try std.testing.expect(!isFunction(JsValue.boolean()));
    try std.testing.expect(!isFunction(JsValue.number()));
    try std.testing.expect(!isFunction(JsValue.str()));
    try std.testing.expect(!isFunction(JsValue.symbol()));
    try std.testing.expect(!isFunction(JsValue.object()));
    try std.testing.expect(!isFunction(JsValue.array()));
    try std.testing.expect(!isFunction(JsValue.regexp()));

    // isObject semantics
    try std.testing.expect(isObject(JsValue.object()));
    try std.testing.expect(isObject(JsValue.array()));
    try std.testing.expect(isObject(JsValue.func()));
    try std.testing.expect(!isObject(JsValue.nullVal()));
    try std.testing.expect(!isObject(JsValue.undef()));
    try std.testing.expect(!isObject(JsValue.number()));

    // baseGetTag / getRawTag unmasking custom Symbol.toStringTag
    try std.testing.expectEqualStrings(UNDEFINED_TAG, baseGetTag(JsValue.undef()));
    try std.testing.expectEqualStrings(NULL_TAG, baseGetTag(JsValue.nullVal()));
    try std.testing.expectEqualStrings(FUNC_TAG, baseGetTag(JsValue.func()));
    try std.testing.expectEqualStrings(ASYNC_TAG, baseGetTag(JsValue.asyncFunc()));
    try std.testing.expectEqualStrings(GEN_TAG, baseGetTag(JsValue.generatorFunc()));
    try std.testing.expectEqualStrings(PROXY_TAG, baseGetTag(JsValue.proxy()));

    // Spoofed Symbol.toStringTag on a plain object is unmasked by getRawTag -> still NOT a function
    let spoofed = JsValue.withToStringTag(JsValueKind.object_val, FUNC_TAG, true, false);
    try std.testing.expectEqualStrings(FUNC_TAG, objectToString(spoofed));
    try std.testing.expectEqualStrings(OBJECT_TAG, getRawTag(&spoofed));
    try std.testing.expectEqualStrings(FUNC_TAG, spoofed.custom_to_string_tag.?);
    try std.testing.expect(!isFunction(spoofed));

    // Function with custom tag still detected as function after unmasking
    const tagged_fn = JsValue.withToStringTag(JsValueKind.function_val, "[object Custom]", true, false);
    try std.testing.expect(isFunction(tagged_fn));

    // Tag helper and comptime function type check
    try std.testing.expect(isFunctionTag(FUNC_TAG));
    try std.testing.expect(!isFunctionTag(OBJECT_TAG));
    try std.testing.expectEqualStrings(FUNC_TAG, intrinsicToStringTag(JsValueKind.function_val));
    try std.testing.expect(isFnType(@TypeOf(sampleCallback)));
    try std.testing.expect(isFnType(@TypeOf(&sampleCallback)));
    try std.testing.expect(!isFnType(i32));
}
