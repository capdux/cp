// Ported 1:1 from tiny-skia@0.12.0 `src/path64/mod.rs`
// Copyright 2012 Google Inc.
// Copyright 2020 Yevhenii Reizner
// Use of this source code is governed by a BSD-style license.

const std = @import("std");
import { SCALAR_MAX, almostDequalUlps } from "tiny-skia-path";

const F64_EPSILON: f64 = 2.220446049250313e-16;
const F32_EPSILON_64: f64 = 1.1920928955078125e-7;
const DBL_EPSILON_ERR: f64 = F64_EPSILON * 4.0;
const FLT_EPSILON_HALF: f64 = F32_EPSILON_64 / 2.0;
const FLT_EPSILON_CUBED: f64 = F32_EPSILON_64 * F32_EPSILON_64 * F32_EPSILON_64;
const FLT_EPSILON_INVERSE: f64 = 1.0 / F32_EPSILON_64;

/// Clamps `v` to `[min_v, max_v]`, returning `max_v` for NaN/inf.
pub fn bound64(v: f64, min_v: f64, max_v: f64): f64 {
    const t: f64 = if (v < max_v) v else max_v;
    return if (t > min_v) t else min_v;
}

/// Returns true if `(a <= v <= b) || (a >= v >= b)`.
pub fn between64(v: f64, a: f64, b: f64): bool {
    return (a - v) * (b - v) <= 0.0;
}

pub fn preciselyZero(v: f64): bool {
    return @abs(v) < DBL_EPSILON_ERR;
}

pub fn approximatelyZeroOrMore(v: f64): bool {
    return v > -F64_EPSILON;
}

pub fn approximatelyOneOrLess(v: f64): bool {
    return v < 1.0 + F64_EPSILON;
}

pub fn approximatelyZero(v: f64): bool {
    return @abs(v) < F64_EPSILON;
}

pub fn approximatelyZeroInverse(v: f64): bool {
    return @abs(v) > FLT_EPSILON_INVERSE;
}

pub fn approximatelyZeroCubed(v: f64): bool {
    return @abs(v) < FLT_EPSILON_CUBED;
}

pub fn approximatelyZeroHalf(v: f64): bool {
    return v < FLT_EPSILON_HALF;
}

pub fn approximatelyZeroWhenComparedTo(v: f64, other: f64): bool {
    return v == 0.0 || @abs(v) < @abs(other * F32_EPSILON_64);
}

pub fn approximatelyEqual(v: f64, other: f64): bool {
    return approximatelyZero(v - other);
}

pub fn approximatelyEqualHalf(v: f64, other: f64): bool {
    return approximatelyZeroHalf(v - other);
}

pub fn almostDequalUlps64(v: f64, other: f64): bool {
    const smax: f64 = @floatCast(SCALAR_MAX);
    if (@abs(v) < smax && @abs(other) < smax) {
        return almostDequalUlps(@floatCast(v), @floatCast(other));
    } else {
        const denom: f64 = if (@abs(v) > @abs(other)) @abs(v) else @abs(other);
        return @abs(v - other) / denom < F32_EPSILON_64 * 16.0;
    }
}

pub fn cubeRoot(x: f64): f64 {
    if (approximatelyZeroCubed(x)) {
        return 0.0;
    }
    const result = halleyCbrt3d(@abs(x));
    return if (x < 0.0) -result else result;
}

fn halleyCbrt3d(d: f64): f64 {
    let a = cbrt5d(d);
    a = cbrtaHalleyd(a, d);
    a = cbrtaHalleyd(a, d);
    return cbrtaHalleyd(a, d);
}

fn cbrt5d(d: f64): f64 {
    const b1: u32 = 715094163;
    const bits: u64 = @bitCast(d);
    const hi: u32 = @truncate(bits >> 32);
    const new_hi: u32 = hi / 3 + b1;
    const new_bits: u64 = @as(u64, new_hi) << 32;
    return @bitCast(new_bits);
}

fn cbrtaHalleyd(a: f64, r: f64): f64 {
    const a3 = a * a * a;
    return a * (a3 + r + r) / (a3 + a3 + r);
}

pub fn interp64(a: f64, b: f64, t: f64): f64 {
    return a + (b - a) * t;
}
