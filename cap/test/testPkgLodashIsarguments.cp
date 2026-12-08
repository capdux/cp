// Tests for lodash.isarguments (npm/lodash.isarguments@3.1.0)
const std = @import("std");
import {
    MAX_SAFE_INTEGER,
    ARGS_TAG,
    FUNC_TAG,
    GEN_TAG,
    JsValueKind,
    JsValue,
    objectToString,
    isObject,
    isObjectLike,
    isFunction,
    isLength,
    isLengthInt,
    isArrayLike,
    isArrayLikeObject,
    isArguments,
} from "../../packages/lodash.isarguments/src/index.cp";

fn main(): !void {
    // Standard and Safari 8.1 strict-mode arguments objects -> true
    try std.testing.expect(isArguments(JsValue.args(0)));
    try std.testing.expect(isArguments(JsValue.args(3)));
    try std.testing.expect(isArguments(JsValue.strictSafariArgs(2)));

    // Fake arguments-like object with non-enumerable own callee -> true (lodash 3.1.0 behavior)
    const legacy_args = JsValue.customObject(2.0, true, false, null);
    try std.testing.expect(isArguments(legacy_args));

    // Plain object with enumerable callee and non-Arguments tag -> false
    const plain_with_enum_callee = JsValue.customObject(2.0, true, true, null);
    try std.testing.expect(!isArguments(plain_with_enum_callee));

    // Plain object with enumerable callee AND [object Arguments] tag -> true
    const tagged_args = JsValue.customObject(2.0, true, true, ARGS_TAG);
    try std.testing.expect(isArguments(tagged_args));

    // Non-arguments values -> false
    try std.testing.expect(!isArguments(JsValue.array(3)));
    try std.testing.expect(!isArguments(JsValue.arrayLikeObject(3.0)));
    try std.testing.expect(!isArguments(JsValue.str(3)));
    try std.testing.expect(!isArguments(JsValue.func(2)));
    try std.testing.expect(!isArguments(JsValue.generatorFunc(1)));
    try std.testing.expect(!isArguments(JsValue.object()));
    try std.testing.expect(!isArguments(JsValue.regexp()));
    try std.testing.expect(!isArguments(JsValue.nullVal()));
    try std.testing.expect(!isArguments(JsValue.undef()));
    try std.testing.expect(!isArguments(JsValue.boolean()));
    try std.testing.expect(!isArguments(JsValue.number()));

    // isLength edge cases
    try std.testing.expect(isLength(0.0));
    try std.testing.expect(isLength(3.0));
    try std.testing.expect(isLength(MAX_SAFE_INTEGER));
    try std.testing.expect(!isLength(-1.0));
    try std.testing.expect(!isLength(1.5));
    try std.testing.expect(!isLength(std.math.inf(f64)));
    try std.testing.expect(!isLength(std.math.nan(f64)));
    try std.testing.expect(!isLength(null));
    try std.testing.expect(isLengthInt(0));
    try std.testing.expect(!isLengthInt(-5));

    // isArrayLike / isArrayLikeObject / isFunction / isObject / isObjectLike
    try std.testing.expect(isArrayLike(JsValue.array(3)));
    try std.testing.expect(isArrayLike(JsValue.str(3)));
    try std.testing.expect(!isArrayLike(JsValue.func(2)));
    try std.testing.expect(isArrayLikeObject(JsValue.array(3)));
    try std.testing.expect(!isArrayLikeObject(JsValue.str(3)));
    try std.testing.expect(isFunction(JsValue.func(0)));
    try std.testing.expect(isFunction(JsValue.generatorFunc(0)));
    try std.testing.expect(!isFunction(JsValue.regexp()));
    try std.testing.expect(isObject(JsValue.func(0)));
    try std.testing.expect(!isObjectLike(JsValue.func(0)));
    try std.testing.expect(isObjectLike(JsValue.object()));
    try std.testing.expectEqualStrings(FUNC_TAG, objectToString(JsValue.func(0)));
    try std.testing.expectEqualStrings(GEN_TAG, objectToString(JsValue.generatorFunc(0)));
}
