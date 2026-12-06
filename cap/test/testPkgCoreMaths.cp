// cap/test/testPkgCoreMaths.cp — Comprehensive unit tests for core-maths package
import { test, expect } from "cap:test";
import {
    PI,
    FRAC_PI_2,
    FRAC_PI_4,
    E,
    CoreF32,
    CoreF64,
    floor,
    ceil,
    round,
    trunc,
    fract,
    abs,
    signum,
    copysign,
    mulAdd,
    divEuclid,
    remEuclid,
    powi,
    powf,
    sqrt,
    cbrt,
    hypot,
    exp,
    exp2,
    expM1,
    ln,
    ln1p,
    log,
    log2,
    log10,
    sin,
    cos,
    sinCos,
    tan,
    asin,
    acos,
    atan,
    atan2,
    sinh,
    cosh,
    tanh,
    asinh,
    acosh,
    atanh,
    isNan64,
    floor32,
    sqrt32,
    sin32,
    cos32,
    powi32,
} from "core-maths";

fn approxEq(a: f64, b: f64, tol: f64): bool {
    return abs(a - b) < tol;
}

test("core-maths: rounding, truncation, fract, abs, signum, copysign", () => {
    expect(floor(3.7) == 3.0).toBe(true);
    expect(floor(-3.7) == -4.0).toBe(true);
    expect(ceil(3.01) == 4.0).toBe(true);
    expect(ceil(-3.7) == -3.0).toBe(true);
    expect(round(3.3) == 3.0).toBe(true);
    expect(round(3.5) == 4.0).toBe(true);
    expect(round(-3.5) == -4.0).toBe(true);
    expect(trunc(3.7) == 3.0).toBe(true);
    expect(trunc(-3.7) == -3.0).toBe(true);
    expect(approxEq(fract(3.6), 0.6, 1e-10)).toBe(true);
    expect(abs(-3.5) == 3.5).toBe(true);
    expect(signum(3.5) == 1.0).toBe(true);
    expect(signum(-3.5) == -1.0).toBe(true);
    expect(copysign(3.5, -0.42) == -3.5).toBe(true);
    expect(copysign(-3.5, 0.42) == 3.5).toBe(true);
    expect(approxEq(mulAdd(10.0, 4.0, 60.0), 100.0, 1e-10)).toBe(true);
});

test("core-maths: euclidean div/rem, powi, powf, sqrt, cbrt, hypot", () => {
    expect(divEuclid(7.0, 4.0) == 1.0).toBe(true);
    expect(divEuclid(-7.0, 4.0) == -2.0).toBe(true);
    expect(remEuclid(7.0, 4.0) == 3.0).toBe(true);
    expect(remEuclid(-7.0, 4.0) == 1.0).toBe(true);
    expect(approxEq(powi(2.0, 10), 1024.0, 1e-10)).toBe(true);
    expect(approxEq(powi(2.0, -2), 0.25, 1e-10)).toBe(true);
    expect(approxEq(powf(2.0, 3.0), 8.0, 1e-10)).toBe(true);
    expect(approxEq(sqrt(4.0), 2.0, 1e-10)).toBe(true);
    expect(isNan64(sqrt(-4.0))).toBe(true);
    expect(approxEq(cbrt(8.0), 2.0, 1e-10)).toBe(true);
    expect(approxEq(cbrt(-27.0), -3.0, 1e-10)).toBe(true);
    expect(approxEq(hypot(3.0, 4.0), 5.0, 1e-10)).toBe(true);
});

test("core-maths: exp, exp2, expM1, ln, ln1p, log, log2, log10", () => {
    expect(approxEq(exp(1.0), E, 1e-10)).toBe(true);
    expect(approxEq(exp2(3.0), 8.0, 1e-10)).toBe(true);
    expect(approxEq(expM1(1e-8), 1e-8 + 0.5e-16, 1e-15)).toBe(true);
    expect(approxEq(ln(E), 1.0, 1e-10)).toBe(true);
    expect(approxEq(ln1p(1e-8), 1e-8 - 0.5e-16, 1e-15)).toBe(true);
    expect(approxEq(log(25.0, 5.0), 2.0, 1e-10)).toBe(true);
    expect(approxEq(log2(8.0), 3.0, 1e-10)).toBe(true);
    expect(approxEq(log10(1000.0), 3.0, 1e-10)).toBe(true);
});

test("core-maths: trig and hyperbolic functions", () => {
    expect(approxEq(sin(FRAC_PI_2), 1.0, 1e-10)).toBe(true);
    expect(approxEq(cos(PI), -1.0, 1e-10)).toBe(true);
    expect(approxEq(tan(FRAC_PI_4), 1.0, 1e-10)).toBe(true);
    const sc = sinCos(FRAC_PI_4);
    expect(approxEq(sc.sin_val, sc.cos_val, 1e-10)).toBe(true);
    expect(approxEq(asin(sin(FRAC_PI_2)), FRAC_PI_2, 1e-9)).toBe(true);
    expect(approxEq(acos(cos(FRAC_PI_4)), FRAC_PI_4, 1e-9)).toBe(true);
    expect(approxEq(atan(tan(1.0)), 1.0, 1e-9)).toBe(true);
    expect(approxEq(atan2(-3.0, 3.0), -FRAC_PI_4, 1e-9)).toBe(true);
    expect(approxEq(asinh(sinh(1.0)), 1.0, 1e-9)).toBe(true);
    expect(approxEq(acosh(cosh(1.5)), 1.5, 1e-9)).toBe(true);
    expect(approxEq(atanh(tanh(0.75)), 0.75, 1e-9)).toBe(true);
});

test("core-maths: CoreF32 and CoreF64 trait wrappers", () => {
    const a = CoreF64.init(9.0);
    expect(approxEq(a.sqrt().value, 3.0, 1e-10)).toBe(true);
    const b = CoreF32.init(3.7);
    expect(b.floor().value == 3.0).toBe(true);
    expect(floor32(3.9) == 3.0).toBe(true);
    expect(abs((sqrt32(16.0) as f64) - 4.0) < 1e-5).toBe(true);
    expect(abs((sin32(0.0) as f64)) < 1e-5).toBe(true);
    expect(abs((cos32(0.0) as f64) - 1.0) < 1e-5).toBe(true);
    expect(abs((powi32(2.0, 4) as f64) - 16.0) < 1e-5).toBe(true);
});
