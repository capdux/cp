// Tests for float-next-after (crates.io/float_next_after@2.0.0)
const std = @import("std");
import { test, expect } from "cap:test";
import {
    F64_SMALLEST_POS,
    F64_LARGEST_NEG,
    F64_LARGEST_SUBNORMAL_BITS,
    F32_SMALLEST_POS,
    F32_LARGEST_NEG,
    F32_LARGEST_SUBNORMAL_BITS,
    copySignF64,
    copySignF32,
    nextAfterF64,
    nextAfterF32,
    nextUpF64,
    nextDownF64,
    nextUpF32,
    nextDownF32,
    NextAfterF64,
    NextAfterF32,
} from "float-next-after";

fn f64Bits(x: f64): u64 {
    return @bitCast(x);
}

fn f32Bits(x: f32): u32 {
    return @bitCast(x);
}

test("float-next-after: copySignF64 and copySignF32", () => {
    const pz64: f64 = 0.0;
    const nz64: f64 = -0.0;
    expect(copySignF64(1.0, pz64) == 1.0).toBe(true);
    expect(copySignF64(-1.0, pz64) == 1.0).toBe(true);
    expect(copySignF64(1.0, nz64) == -1.0).toBe(true);
    expect(copySignF64(-1.0, nz64) == -1.0).toBe(true);

    const pz32: f32 = 0.0;
    const nz32: f32 = -0.0;
    expect(copySignF32(1.0, pz32) == 1.0).toBe(true);
    expect(copySignF32(-1.0, nz32) == -1.0).toBe(true);
});

test("float-next-after: f64 zeros, subnormals, 1.0, infinity, NaN", () => {
    const pos_inf = std.math.inf(f64);
    const neg_inf = -std.math.inf(f64);
    const nan_val = std.math.nan(f64);
    const max_f64 = std.math.floatMax(f64);
    const min_f64 = -std.math.floatMax(f64);
    const eps64 = std.math.floatEps(f64);
    const pz: f64 = 0.0;
    const nz: f64 = -0.0;

    // Equal and signed zeros
    expect(f64Bits(nextAfterF64(pz, nz)) == f64Bits(nz)).toBe(true);
    expect(f64Bits(nextAfterF64(nz, pz)) == f64Bits(pz)).toBe(true);
    expect(nextAfterF64(1.0, 1.0) == 1.0).toBe(true);

    // Zero stepping to subnormals
    expect(nextAfterF64(pz, pos_inf) == F64_SMALLEST_POS).toBe(true);
    expect(nextAfterF64(nz, pos_inf) == F64_SMALLEST_POS).toBe(true);
    expect(nextAfterF64(pz, neg_inf) == F64_LARGEST_NEG).toBe(true);
    expect(nextAfterF64(nz, neg_inf) == F64_LARGEST_NEG).toBe(true);

    // Subnormal stepping back to zero preserves sign of x
    expect(f64Bits(nextAfterF64(F64_SMALLEST_POS, neg_inf)) == f64Bits(pz)).toBe(true);
    expect(f64Bits(nextAfterF64(F64_LARGEST_NEG, pos_inf)) == f64Bits(nz)).toBe(true);

    // Normal/subnormal boundary
    const largest_sub: f64 = @bitCast(F64_LARGEST_SUBNORMAL_BITS);
    const min_normal = std.math.floatMin(f64);
    expect(nextAfterF64(largest_sub, pos_inf) == min_normal).toBe(true);
    expect(nextAfterF64(min_normal, neg_inf) == largest_sub).toBe(true);

    // Around 1.0
    expect(nextAfterF64(1.0, pos_inf) == 1.0 + eps64).toBe(true);
    expect(nextUpF64(1.0) == 1.0 + eps64).toBe(true);
    expect(nextDownF64(1.0 + eps64) == 1.0).toBe(true);

    // Infinity transitions
    expect(nextAfterF64(max_f64, pos_inf) == pos_inf).toBe(true);
    expect(nextAfterF64(min_f64, neg_inf) == neg_inf).toBe(true);
    expect(nextAfterF64(pos_inf, neg_inf) == max_f64).toBe(true);
    expect(nextAfterF64(neg_inf, pos_inf) == min_f64).toBe(true);
    expect(nextAfterF64(pos_inf, pos_inf) == pos_inf).toBe(true);
    expect(nextAfterF64(neg_inf, neg_inf) == neg_inf).toBe(true);

    // NaN propagation
    expect(std.math.isNan(nextAfterF64(nan_val, 1.0))).toBe(true);
    expect(std.math.isNan(nextAfterF64(1.0, nan_val))).toBe(true);
    expect(std.math.isNan(nextAfterF64(nan_val, nan_val))).toBe(true);

    // Wrapper API
    expect(NextAfterF64.of(1.0).nextAfter(pos_inf) == 1.0 + eps64).toBe(true);
});

test("float-next-after: f32 zeros, subnormals, 1.0, infinity, NaN", () => {
    const pos_inf = std.math.inf(f32);
    const neg_inf = -std.math.inf(f32);
    const nan_val = std.math.nan(f32);
    const max_f32 = std.math.floatMax(f32);
    const min_f32 = -std.math.floatMax(f32);
    const eps32 = std.math.floatEps(f32);
    const pz: f32 = 0.0;
    const nz: f32 = -0.0;

    expect(f32Bits(nextAfterF32(pz, nz)) == f32Bits(nz)).toBe(true);
    expect(f32Bits(nextAfterF32(nz, pz)) == f32Bits(pz)).toBe(true);
    expect(nextAfterF32(pz, pos_inf) == F32_SMALLEST_POS).toBe(true);
    expect(nextAfterF32(pz, neg_inf) == F32_LARGEST_NEG).toBe(true);
    expect(f32Bits(nextAfterF32(F32_SMALLEST_POS, neg_inf)) == f32Bits(pz)).toBe(true);
    expect(f32Bits(nextAfterF32(F32_LARGEST_NEG, pos_inf)) == f32Bits(nz)).toBe(true);

    const largest_sub: f32 = @bitCast(F32_LARGEST_SUBNORMAL_BITS);
    const min_normal = std.math.floatMin(f32);
    expect(nextAfterF32(largest_sub, pos_inf) == min_normal).toBe(true);
    expect(nextAfterF32(min_normal, neg_inf) == largest_sub).toBe(true);

    expect(nextUpF32(1.0) == 1.0 + eps32).toBe(true);
    expect(nextDownF32(1.0 + eps32) == 1.0).toBe(true);
    expect(nextAfterF32(pos_inf, neg_inf) == max_f32).toBe(true);
    expect(nextAfterF32(neg_inf, pos_inf) == min_f32).toBe(true);
    expect(std.math.isNan(nextAfterF32(nan_val, 0.0))).toBe(true);
    expect(NextAfterF32.of(1.0).nextAfter(pos_inf) == 1.0 + eps32).toBe(true);
});
