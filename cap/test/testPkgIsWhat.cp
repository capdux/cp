// Tests for is-what (npm/is-what@5.5.7)
const std = @import("std");
import { test, expect } from "cap:test";
import { JsonValue, JsonTag, JsonField } from "cap:json";
import {
    JsValue,
    JsProp,
    getType,
    isUndefined,
    isNull,
    isNullOrUndefined,
    isBoolean,
    isNumber,
    isNaNValue,
    isInteger,
    isPositiveNumber,
    isNegativeNumber,
    isPositiveInteger,
    isNegativeInteger,
    isBigInt,
    isString,
    isEmptyString,
    isFullString,
    isHexDecimal,
    isSymbol,
    isPrimitive,
    isArray,
    isEmptyArray,
    isFullArray,
    isPlainObject,
    isObject,
    isAnyObject,
    isObjectLike,
    isEmptyObject,
    isFullObject,
    isFunction,
    isDate,
    isRegExp,
    isMap,
    isSet,
    isWeakMap,
    isWeakSet,
    isPromise,
    isError,
    isBlob,
    isFile,
    isIterable,
    isType,
    isInstanceOf,
    isOneOf,
    getJsonType,
    isJsonPlainObject,
    isJsonEmptyObject,
    isJsonFullArray,
    isJsonEmptyString,
    isJsonPrimitive,
} from "is-what";

test("is-what: primitives, numbers, and strings", () => {
    expect(isUndefined(JsValue.undef())).toBe(true);
    expect(isNull(JsValue.nullVal())).toBe(true);
    expect(isNullOrUndefined(JsValue.undef())).toBe(true);
    expect(isNullOrUndefined(JsValue.nullVal())).toBe(true);
    expect(isNullOrUndefined(JsValue.boolean(false))).toBe(false);

    expect(isBoolean(JsValue.boolean(true))).toBe(true);
    expect(isNumber(JsValue.number(42.5))).toBe(true);
    expect(isNumber(JsValue.number(std.math.nan(f64)))).toBe(false);
    expect(isNaNValue(JsValue.number(std.math.nan(f64)))).toBe(true);
    expect(isInteger(JsValue.number(10.0))).toBe(true);
    expect(isInteger(JsValue.number(10.5))).toBe(false);
    expect(isPositiveNumber(JsValue.number(0.1))).toBe(true);
    expect(isNegativeNumber(JsValue.number(-3.5))).toBe(true);
    expect(isPositiveInteger(JsValue.number(7.0))).toBe(true);
    expect(isNegativeInteger(JsValue.number(-7.0))).toBe(true);
    expect(isBigInt(JsValue.bigInt(999))).toBe(true);

    expect(isString(JsValue.str("abc"))).toBe(true);
    expect(isEmptyString(JsValue.str(""))).toBe(true);
    expect(isFullString(JsValue.str("hi"))).toBe(true);
    expect(isHexDecimal(JsValue.str("deadBEEF09"))).toBe(true);
    expect(isHexDecimal(JsValue.str("xyz"))).toBe(false);
    expect(isSymbol(JsValue.symbol("id"))).toBe(true);
    expect(isPrimitive(JsValue.str("a"))).toBe(true);
    const empty_p0: [0]JsProp = [];
    expect(isPrimitive(JsValue.plainObject(&empty_p0))).toBe(false);
});

test("is-what: objects, collections, guards, and cap:json interop", () => {
    const empty_props: [0]JsProp = [];
    const one_prop: [1]JsProp = [JsProp { key: "a", value: JsValue.number(1.0) }];
    const empty_arr: [0]JsValue = [];
    const one_arr: [1]JsValue = [JsValue.str("x")];

    expect(isPlainObject(JsValue.plainObject(&empty_props))).toBe(true);
    expect(isObject(JsValue.plainObject(&empty_props))).toBe(true);
    expect(isEmptyObject(JsValue.plainObject(&empty_props))).toBe(true);
    expect(isFullObject(JsValue.plainObject(&one_prop))).toBe(true);
    expect(isPlainObject(JsValue.classObject("MyClass", &empty_props))).toBe(false);
    expect(isAnyObject(JsValue.classObject("MyClass", &empty_props))).toBe(true);
    expect(isInstanceOf(JsValue.classObject("MyClass", &empty_props), "MyClass")).toBe(true);

    expect(isArray(JsValue.array(&empty_arr))).toBe(true);
    expect(isEmptyArray(JsValue.array(&empty_arr))).toBe(true);
    expect(isFullArray(JsValue.array(&one_arr))).toBe(true);
    expect(isIterable(JsValue.array(&one_arr))).toBe(true);
    expect(isObjectLike(JsValue.array(&one_arr))).toBe(true);
    expect(isObjectLike(JsValue.func("f"))).toBe(false);

    expect(isFunction(JsValue.func("cb"))).toBe(true);
    expect(isDate(JsValue.date(1700000000000.0, true))).toBe(true);
    expect(isDate(JsValue.date(0.0, false))).toBe(false);
    expect(isRegExp(JsValue.regExp("^[a-z]+$"))).toBe(true);
    expect(isMap(JsValue.mapVal(&empty_props))).toBe(true);
    expect(isSet(JsValue.setVal(&empty_arr))).toBe(true);
    expect(isWeakMap(JsValue.weakMap())).toBe(true);
    expect(isWeakSet(JsValue.weakSet())).toBe(true);
    expect(isPromise(JsValue.promise())).toBe(true);
    expect(isError(JsValue.errVal("boom"))).toBe(true);
    expect(isBlob(JsValue.blob("raw"))).toBe(true);
    expect(isFile(JsValue.file("a.txt"))).toBe(true);
    expect(isBlob(JsValue.file("a.txt"))).toBe(true);

    expect(std.mem.eql(u8, getType(JsValue.regExp("a")), "RegExp")).toBe(true);
    expect(isType(JsValue.promise(), "Promise")).toBe(true);

    const allowed: [2][]const u8 = ["String", "Number"];
    expect(isOneOf(JsValue.number(5.0), &allowed)).toBe(true);
    expect(isOneOf(JsValue.boolean(true), &allowed)).toBe(false);

    const j_obj = JsonValue { tag: .Object };
    const j_str = JsonValue { tag: .String, str_val: "" };
    const j_num = JsonValue { tag: .Number, num_val: 3.14 };
    expect(std.mem.eql(u8, getJsonType(j_obj), "Object")).toBe(true);
    expect(isJsonPlainObject(j_obj)).toBe(true);
    expect(isJsonEmptyObject(j_obj)).toBe(true);
    expect(isJsonEmptyString(j_str)).toBe(true);
    expect(isJsonPrimitive(j_num)).toBe(true);
    expect(isJsonFullArray(j_obj)).toBe(false);
});
