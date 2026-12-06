// Tests for object-is (npm object-is@1.1.6 1:1 port)

const std = @import("std");
import { test, expect } from "cap:test";
import {
    numberIsNaN,
    numberIsNaN32,
    isF64,
    isF32,
    isI64,
    isBool,
    isString,
    JsValue,
    implementation,
    is,
    getPolyfill,
    shim,
    autoShim,
    ObjectIs,
} from "../../packages/object-is/src/index.cp";

test("1. object-is — +0 vs -0 and NaN equality", () => {
    const posZero: f64 = 0.0;
    const negZero: f64 = -0.0;
    const nanVal: f64 = std.math.nan(f64);
    const posInf: f64 = std.math.inf(f64);
    const negInf: f64 = -std.math.inf(f64);

    expect(isF64(posZero, posZero)).toBe(true);
    expect(isF64(negZero, negZero)).toBe(true);
    expect(isF64(posZero, negZero)).toBe(false);
    expect(isF64(negZero, posZero)).toBe(false);

    expect(numberIsNaN(nanVal)).toBe(true);
    expect(numberIsNaN(42.0)).toBe(false);
    expect(isF64(nanVal, nanVal)).toBe(true);
    expect(isF64(nanVal, 0.0)).toBe(false);

    expect(isF64(posInf, posInf)).toBe(true);
    expect(isF64(negInf, negInf)).toBe(true);
    expect(isF64(posInf, negInf)).toBe(false);

    const posZero32: f32 = 0.0;
    const negZero32: f32 = -0.0;
    const nan32: f32 = std.math.nan(f32);
    expect(isF32(posZero32, negZero32)).toBe(false);
    expect(isF32(nan32, nan32)).toBe(true);
    expect(numberIsNaN32(nan32)).toBe(true);
});

test("2. object-is — JsValue primitives, strings, objects & symbols", () => {
    expect(is(JsValue.undef(), JsValue.undef())).toBe(true);
    expect(is(JsValue.nullVal(), JsValue.nullVal())).toBe(true);
    expect(is(JsValue.undef(), JsValue.nullVal())).toBe(false);

    expect(is(JsValue.fromBool(true), JsValue.fromBool(true))).toBe(true);
    expect(is(JsValue.fromBool(true), JsValue.fromBool(false))).toBe(false);
    expect(is(JsValue.fromBool(false), JsValue.fromNumber(0.0))).toBe(false);

    expect(is(JsValue.fromNumber(0.0), JsValue.fromNumber(-0.0))).toBe(false);
    expect(is(JsValue.fromNumber(std.math.nan(f64)), JsValue.fromNumber(std.math.nan(f64)))).toBe(true);
    expect(is(JsValue.fromNumber(42.0), JsValue.fromNumber(42.0))).toBe(true);

    expect(is(JsValue.fromString("abc"), JsValue.fromString("abc"))).toBe(true);
    expect(is(JsValue.fromString("abc"), JsValue.fromString("def"))).toBe(false);

    expect(is(JsValue.fromBigInt(123456), JsValue.fromBigInt(123456))).toBe(true);
    expect(is(JsValue.fromSymbol(1), JsValue.fromSymbol(1))).toBe(true);
    expect(is(JsValue.fromSymbol(1), JsValue.fromSymbol(2))).toBe(false);
    expect(is(JsValue.fromObject(10), JsValue.fromObject(10))).toBe(true);
    expect(is(JsValue.fromObject(10), JsValue.fromObject(11))).toBe(false);

    expect(isI64(7, 7)).toBe(true);
    expect(isBool(true, true)).toBe(true);
    expect(isString("ok", "ok")).toBe(true);
});

test("3. object-is — polyfill, shim, auto & ObjectIs facade", () => {
    const poly = getPolyfill();
    const shimmed = shim();
    const autoFn = autoShim();

    expect(poly(JsValue.fromNumber(-0.0), JsValue.fromNumber(0.0))).toBe(false);
    expect(shimmed(JsValue.fromNumber(std.math.nan(f64)), JsValue.fromNumber(std.math.nan(f64)))).toBe(true);
    expect(autoFn(JsValue.fromString("x"), JsValue.fromString("x"))).toBe(true);

    expect(ObjectIs.call(JsValue.fromNumber(1.0), JsValue.fromNumber(1.0))).toBe(true);
    expect(ObjectIs.impl(JsValue.fromNumber(0.0), JsValue.fromNumber(-0.0))).toBe(false);
    expect(ObjectIs.polyfill()(JsValue.undef(), JsValue.undef())).toBe(true);
    expect(ObjectIs.installShim()(JsValue.nullVal(), JsValue.nullVal())).toBe(true);
    expect(implementation(JsValue.fromBool(false), JsValue.fromBool(false))).toBe(true);
});
