// Tests for is-nan (npm/is-nan@1.3.2)
const std = @import("std");
import { test, expect } from "cap:test";
import { JsonValue } from "cap:json";
import {
    JsValue,
    isNaN,
    isNaNF32,
    isNaNValue,
    isNaNJson,
    implementation,
    getPolyfill,
    shim,
} from "is-nan";

test("is-nan: ES6 Number.isNaN numeric edge cases", () => {
    const nan64 = std.math.nan(f64);
    const nan32 = std.math.nan(f32);
    const inf64 = std.math.inf(f64);

    expect(isNaN(nan64)).toBe(true);
    expect(isNaNF32(nan32)).toBe(true);
    expect(implementation(nan64)).toBe(true);

    expect(isNaN(0.0)).toBe(false);
    expect(isNaN(-0.0)).toBe(false);
    expect(isNaN(42.5)).toBe(false);
    expect(isNaN(inf64)).toBe(false);
    expect(isNaN(-inf64)).toBe(false);
});

test("is-nan: rejects non-number JS values (unlike global isNaN)", () => {
    const nan64 = std.math.nan(f64);
    expect(isNaNValue(JsValue { number: nan64 })).toBe(true);
    expect(isNaNValue(JsValue { number: 0.0 })).toBe(false);
    expect(isNaNValue(JsValue { string: "NaN" })).toBe(false);
    expect(isNaNValue(JsValue { string: "a" })).toBe(false);
    expect(isNaNValue(JsValue { boolean: true })).toBe(false);
    expect(isNaNValue(JsValue { null_val: {} })).toBe(false);
    expect(isNaNValue(JsValue { undefined_val: {} })).toBe(false);
    expect(isNaNValue(JsValue { object_val: {} })).toBe(false);

    expect(isNaNJson(JsonValue { tag: .Number, num_val: nan64 })).toBe(true);
    expect(isNaNJson(JsonValue { tag: .Number, num_val: 1.0 })).toBe(false);
    expect(isNaNJson(JsonValue { tag: .String, str_val: "NaN" })).toBe(false);
    expect(isNaNJson(JsonValue { tag: .Null })).toBe(false);
});

test("is-nan: polyfill and shim return working predicate", () => {
    const poly = getPolyfill();
    const shimmed = shim();
    expect(poly(std.math.nan(f64))).toBe(true);
    expect(poly(1.0)).toBe(false);
    expect(shimmed(std.math.nan(f64))).toBe(true);
    expect(shimmed(0.0)).toBe(false);
});
