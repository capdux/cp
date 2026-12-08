// Comprehensive test suite for packages/type (npm/type@2.7.3 pure CP migration).
import {
    JsKind, JsEntry, JsValue, EnsureOptions, EnsureResult, ValidationDatum,
    safeToString, toShortString, resolveErrorMessage,
    isValue, ensureValue, isObject, ensureObject,
    coerceString, ensureString, coerceNumber, ensureNumber,
    coerceFinite, ensureFinite, coerceInteger, ensureInteger,
    coerceSafeInteger, ensureSafeInteger, coerceNaturalNumber, ensureNaturalNumber,
    coerceArrayLength, ensureArrayLength, coerceBigInt, ensureBigInt,
    coerceTimeValue, ensureTimeValue,
    isPrototype, isPlainObject, ensurePlainObject,
    isArray, ensureArray, isArrayLike, ensureArrayLike,
    isIterable, ensureIterable, isFunction, ensureFunction,
    isPlainFunction, ensurePlainFunction, isConstructor, ensureConstructor,
    isDate, ensureDate, isError, ensureError, isRegExp, ensureRegExp,
    isMap, ensureMap, isSet, ensureSet, isPromise, ensurePromise,
    isThenable, ensureThenable, ensure,
} from "../../packages/type/src/index.cp";
import { strEq } from "cap:ascii";
const std = @import("std");

fn expect(cond: bool, msg: string)! {
    if (!cond) {
        std.debug.print("FAIL: {s}\n", .{msg});
        return err.TestAssertionFailed;
    }
}

fn containsSub(hay: string, needle: string): bool {
    return std.mem.indexOf(u8, hay, needle) != null;
}

pub fn main()! {
    let arena = std.heap.ArenaAllocator.init(std.heap.page_allocator);
    defer arena.deinit();
    let alloc = arena.allocator();

    // 1. value & short string & resolveErrorMessage
    try expect(!isValue(JsValue.undefinedVal()), "undefined is not value");
    try expect(!isValue(JsValue.nullVal()), "null is not value");
    try expect(isValue(JsValue.fromInt(0)), "0 is value");

    let short_nl = try toShortString(alloc, JsValue.fromString("a\nb\rc"));
    try expect(strEq(short_nl, "a\\nb\\rc"), "toShortString escapes newlines");

    let short_nc = try toShortString(alloc, JsValue.nonCoercibleObject());
    try expect(strEq(short_nc, "<Non-coercible to string value>"), "non-coercible short string");

    let msg1 = try resolveErrorMessage(alloc, "Expected %n, received %v", JsValue.fromInt(42), EnsureOptions{ name: "age" });
    try expect(strEq(msg1, "Expected age, received 42"), "resolveErrorMessage %n and %v");

    let msg2 = try resolveErrorMessage(alloc, "%v invalid for %n", JsValue.fromString("bad"), EnsureOptions{ name: "port" });
    try expect(strEq(msg2, "bad invalid for port"), "resolveErrorMessage %v before %n");

    // 2. optional & default handling
    let opt_res = try ensureString(alloc, JsValue.undefinedVal(), EnsureOptions{ is_optional: true });
    try expect(opt_res.ok && opt_res.value.kind == JsKind.Null, "optional undefined returns null");

    let def_res = try ensureNumber(alloc, JsValue.nullVal(), EnsureOptions{ has_default: true, default_val: JsValue.fromInt(7) });
    try expect(def_res.ok && def_res.value.num_val == 7.0, "default value on null");

    // 3. string coercion & ensure
    let s1 = try coerceString(alloc, JsValue.fromInt(123));
    try expect(s1.has_value && strEq(s1.value, "123"), "coerceString int");
    let s2 = try coerceString(alloc, JsValue.fromPlainObject(&.{}));
    try expect(!s2.has_value, "coerceString rejects plain object without custom toString");
    let s3 = try coerceString(alloc, JsValue.fromPlainObject(&.{}).withCustomToString("custom"));
    try expect(s3.has_value && strEq(s3.value, "custom"), "coerceString accepts custom toString");
    let s_fail = try ensureString(alloc, JsValue.fromSymbol("x"), EnsureOptions{ name: "label", error_code: "ERR_STR" });
    try expect(!s_fail.ok && strEq(s_fail.err_detail.code, "ERR_STR") && containsSub(s_fail.err_detail.message, "label"), "ensureString fails on symbol");

    // 4. number / finite / integer / safe-integer / natural-number / array-length / bigint / time-value
    try expect(coerceNumber(JsValue.fromString(" 3.5 ")) != null && coerceNumber(JsValue.fromString(" 3.5 ")).? == 3.5, "coerceNumber float string");
    try expect(coerceNumber(JsValue.fromString("0xff")).? == 255.0, "coerceNumber hex");
    try expect(coerceNumber(JsValue.fromString("abc")) == null, "coerceNumber invalid");
    try expect(coerceFinite(JsValue.fromNumber(std.math.inf(f64))) == null, "coerceFinite rejects Inf");
    try expect(coerceInteger(JsValue.fromNumber(-3.9)).? == -3.0, "coerceInteger truncates toward zero");
    try expect(coerceSafeInteger(JsValue.fromInt(9007199254740991)).? == 9007199254740991, "coerceSafeInteger max");
    try expect(coerceNaturalNumber(JsValue.fromNumber(-1.0)) == null, "coerceNaturalNumber rejects negative");
    try expect(coerceNaturalNumber(JsValue.fromNumber(5.8)).? == 5.0, "coerceNaturalNumber floors positive");
    try expect(coerceArrayLength(JsValue.fromInt(10)).? == 10, "coerceArrayLength");
    try expect(coerceArrayLength(JsValue.fromInt(-1)) == null, "coerceArrayLength negative");
    try expect(coerceBigInt(JsValue.fromString("0x10")).? == 16, "coerceBigInt hex");
    try expect(coerceBigInt(JsValue.fromNumber(1.5)) == null, "coerceBigInt rejects non-integer");
    try expect(coerceTimeValue(JsValue.fromInt(8640000000000000)) != null, "coerceTimeValue max");
    try expect(coerceTimeValue(JsValue.fromNumber(9e15)) == null, "coerceTimeValue overflow");

    let min_fail = try ensureNaturalNumber(alloc, JsValue.fromInt(2), EnsureOptions{ name: "count", has_min: true, min_val: 5.0 });
    try expect(!min_fail.ok && containsSub(min_fail.err_detail.message, "count"), "ensureNaturalNumber min");

    // 5. predicates & collection ensurers
    try expect(isObject(JsValue.fromPlainObject(&.{})), "isObject true");
    try expect(!isObject(JsValue.fromString("hi")), "isObject false on string");
    try expect(isPrototype(JsValue.fromPrototype()), "isPrototype");
    try expect(isPlainObject(JsValue.fromPlainObject(&.{})), "isPlainObject");
    try expect(!isPlainObject(JsValue.fromDate(1000.0)), "Date is not plain object");

    const entries: [2]JsEntry = [
        JsEntry{ key: "a", value: JsValue.fromString("10") },
        JsEntry{ key: "b", value: JsValue.fromString("20") },
    ];
    const allowed: [2]string = ["a", "b"];
    let po_ok = try ensurePlainObject(alloc, JsValue.fromPlainObject(&entries), EnsureOptions{
        has_allowed_keys: true,
        allowed_keys: &allowed,
        ensure_property_value: ensureInteger,
    });
    try expect(po_ok.ok && po_ok.value.entries.len == 2 && po_ok.value.entries[0].value.num_val == 10.0, "ensurePlainObject coerced props");

    const allowed_one: [1]string = ["a"];
    let po_bad_key = try ensurePlainObject(alloc, JsValue.fromPlainObject(&entries), EnsureOptions{
        has_allowed_keys: true,
        allowed_keys: &allowed_one,
    });
    try expect(!po_bad_key.ok && containsSub(po_bad_key.err_detail.message, "Following keys are unexpected"), "ensurePlainObject unexpected key");

    const arr_items: [3]JsValue = [JsValue.fromString("1"), JsValue.fromString("2"), JsValue.fromString("3")];
    let arr_ok = try ensureArray(alloc, JsValue.fromArray(&arr_items), EnsureOptions{ ensure_item: ensureInteger });
    try expect(arr_ok.ok && arr_ok.value.items.len == 3 && arr_ok.value.items[2].num_val == 3.0, "ensureArray coerced items");

    const bad_items: [2]JsValue = [JsValue.fromString("1"), JsValue.fromString("nope")];
    let arr_bad = try ensureArray(alloc, JsValue.fromArray(&bad_items), EnsureOptions{ ensure_item: ensureInteger });
    try expect(!arr_bad.ok && containsSub(arr_bad.err_detail.message, "Following items are invalid"), "ensureArray invalid items");

    try expect(!isArrayLike(JsValue.fromString("abc"), EnsureOptions{}), "string not arrayLike by default");
    try expect(isArrayLike(JsValue.fromString("abc"), EnsureOptions{ allow_string: true }), "string arrayLike when allowed");
    try expect(isIterable(JsValue.fromArray(&arr_items), EnsureOptions{ deny_empty: true }), "non-empty array iterable");
    try expect(!isIterable(JsValue.fromArray(&.{}), EnsureOptions{ deny_empty: true }), "empty array denied");

    // 6. functions, constructors, dates, errors, regex, map, set, promise, thenable
    try expect(isFunction(JsValue.fromFunction("() => {}")), "isFunction");
    try expect(isPlainFunction(JsValue.fromFunction("function foo() {}")), "isPlainFunction");
    try expect(!isPlainFunction(JsValue.fromConstructor("class Foo {}")), "class not plain function");
    try expect(isConstructor(JsValue.fromConstructor("class Foo {}")), "class is constructor");
    try expect(isConstructor(JsValue.fromFunction("function Foo() {}")), "function is constructor");
    try expect(!isConstructor(JsValue.fromFunction("() => {}")), "arrow not constructor");
    try expect(isDate(JsValue.fromDate(1700000000000.0)), "valid date");
    try expect(!isDate(JsValue.fromDate(std.math.nan(f64))), "NaN date invalid");
    try expect(isError(JsValue.fromError("RangeError", "boom")), "isError");
    try expect(isRegExp(JsValue.fromRegExp("[a-z]+", "gi")), "isRegExp");
    try expect(isMap(JsValue.fromMap(&entries)), "isMap");
    try expect(isSet(JsValue.fromSet(&arr_items)), "isSet");
    try expect(isPromise(JsValue.fromPromise()), "isPromise");
    try expect(isThenable(JsValue.fromPromise()), "promise isThenable");
    try expect(isThenable(JsValue.fromThenable()), "thenable isThenable");

    // 7. batch ensure()
    const good_batch: [2]ValidationDatum = [
        ValidationDatum{ name: "host", value: JsValue.fromString("localhost"), validator: ensureString },
        ValidationDatum{ name: "port", value: JsValue.fromString("8080"), validator: ensureNaturalNumber },
    ];
    let batch_ok = try ensure(alloc, &good_batch, null);
    try expect(batch_ok.ok && batch_ok.values.len == 2 && batch_ok.values[1].num_val == 8080.0, "batch ensure ok");

    const bad_batch: [2]ValidationDatum = [
        ValidationDatum{ name: "host", value: JsValue.nullVal(), validator: ensureString },
        ValidationDatum{ name: "port", value: JsValue.fromString("abc"), validator: ensureNaturalNumber },
    ];
    let batch_err = try ensure(alloc, &bad_batch, null);
    try expect(!batch_err.ok && containsSub(batch_err.err_detail.message, "Approached following errors:"), "batch ensure aggregates multiple errors");

    std.debug.print("ALL testPkgType PASSED!\n", .{});
}
