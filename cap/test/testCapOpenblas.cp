// End-to-end native C/Fortran engine smoke test for @cap/openblas (OpenBLAS v0.3.29)

const std = @import("std");
import { test, expect } from "cap:test";
import {
    BlasError,
    openblasGetConfig,
    sgemm,
    dgemm,
    sdot,
    ddot,
} from "@cap/openblas";

fn approxEqF64(actual: f64, expected: f64, eps: f64): bool {
    const diff = actual - expected;
    const abs_diff = if (diff < 0.0) -diff else diff;
    return abs_diff <= eps;
}

fn approxEqF32(actual: f32, expected: f32, eps: f32): bool {
    const diff = actual - expected;
    const abs_diff = if (diff < 0.0) -diff else diff;
    return abs_diff <= eps;
}

test("1. @cap/openblas — openblasGetConfig() reports OpenBLAS build config", () => {
    const cfg = openblasGetConfig();
    expect(cfg.len > 0).toBe(true);
    expect(std.mem.indexOf(u8, cfg, "OpenBLAS") != null).toBe(true);
});

test("2. @cap/openblas — dgemm 2x3 * 3x2 matrix multiplication with alpha and beta", () => {
    // A = [[1, 2, 3], [4, 5, 6]] (2x3)
    // B = [[7, 8], [9, 10], [11, 12]] (3x2)
    // A * B = [[58, 64], [139, 154]]
    const a: [6]f64 = [1.0, 2.0, 3.0, 4.0, 5.0, 6.0];
    const b: [6]f64 = [7.0, 8.0, 9.0, 10.0, 11.0, 12.0];
    let c: [4]f64 = [0.0, 0.0, 0.0, 0.0];

    dgemm(2, 2, 3, 1.0, a[0..6], b[0..6], 0.0, c[0..4])?;
    expect(approxEqF64(c[0], 58.0, 1e-5)).toBe(true);
    expect(approxEqF64(c[1], 64.0, 1e-5)).toBe(true);
    expect(approxEqF64(c[2], 139.0, 1e-5)).toBe(true);
    expect(approxEqF64(c[3], 154.0, 1e-5)).toBe(true);

    // C = 2.0 * (A * B) + 0.5 * C = 2.5 * [[58, 64], [139, 154]] = [[145, 160], [347.5, 385]]
    dgemm(2, 2, 3, 2.0, a[0..6], b[0..6], 0.5, c[0..4])?;
    expect(approxEqF64(c[0], 145.0, 1e-5)).toBe(true);
    expect(approxEqF64(c[1], 160.0, 1e-5)).toBe(true);
    expect(approxEqF64(c[2], 347.5, 1e-5)).toBe(true);
    expect(approxEqF64(c[3], 385.0, 1e-5)).toBe(true);
});

test("3. @cap/openblas — sgemm 2x2 single-precision matrix multiplication", () => {
    // A = [[1.5, -2.0], [0.5, 4.0]]
    // B = [[2.0, 3.0], [-1.0, 0.5]]
    // A * B = [[5.0, 3.5], [-3.0, 3.5]]
    const a: [4]f32 = [1.5, -2.0, 0.5, 4.0];
    const b: [4]f32 = [2.0, 3.0, -1.0, 0.5];
    let c: [4]f32 = [0.0, 0.0, 0.0, 0.0];

    sgemm(2, 2, 2, 1.0, a[0..4], b[0..4], 0.0, c[0..4])?;
    expect(approxEqF32(c[0], 5.0, 1e-5)).toBe(true);
    expect(approxEqF32(c[1], 3.5, 1e-5)).toBe(true);
    expect(approxEqF32(c[2], -3.0, 1e-5)).toBe(true);
    expect(approxEqF32(c[3], 3.5, 1e-5)).toBe(true);
});

test("4. @cap/openblas — ddot and sdot vector dot products", () => {
    const x64: [4]f64 = [1.0, 2.0, 3.0, 4.0];
    const y64: [4]f64 = [0.5, -1.0, 2.0, 1.5];
    // 1*0.5 + 2*(-1) + 3*2 + 4*1.5 = 0.5 - 2.0 + 6.0 + 6.0 = 10.5
    const dot64 = ddot(x64[0..4], y64[0..4])?;
    expect(approxEqF64(dot64, 10.5, 1e-5)).toBe(true);

    const x32: [3]f32 = [1.5, -2.5, 3.0];
    const y32: [3]f32 = [2.0, 4.0, -1.0];
    // 1.5*2 + (-2.5)*4 + 3*(-1) = 3.0 - 10.0 - 3.0 = -10.0
    const dot32 = sdot(x32[0..3], y32[0..3])?;
    expect(approxEqF32(dot32, -10.0, 1e-5)).toBe(true);
});

test("5. @cap/openblas — dimension and buffer size error validation", () => {
    const a: [4]f64 = [1.0, 2.0, 3.0, 4.0];
    const b: [4]f64 = [1.0, 0.0, 0.0, 1.0];
    let c: [4]f64 = [0.0, 0.0, 0.0, 0.0];

    let got_invalid_dim = false;
    dgemm(0, 2, 2, 1.0, a[0..4], b[0..4], 0.0, c[0..4]) catch |e| {
        if (std.mem.eql(u8, @errorName(e), "InvalidDimensions")) {
            got_invalid_dim = true;
        }
    };
    expect(got_invalid_dim).toBe(true);

    let small_c: [2]f64 = [0.0, 0.0];
    let got_buf_small = false;
    dgemm(2, 2, 2, 1.0, a[0..4], b[0..4], 0.0, small_c[0..2]) catch |e| {
        if (std.mem.eql(u8, @errorName(e), "BufferTooSmall")) {
            got_buf_small = true;
        }
    };
    expect(got_buf_small).toBe(true);

    const short_v: [2]f64 = [1.0, 2.0];
    let got_dot_mismatch = false;
    let _d = ddot(a[0..4], short_v[0..2]) catch |e| {
        if (std.mem.eql(u8, @errorName(e), "InvalidDimensions")) {
            got_dot_mismatch = true;
        }
        0.0
    };
    expect(got_dot_mismatch).toBe(true);
});
