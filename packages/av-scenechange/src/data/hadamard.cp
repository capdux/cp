// 2D Walsh-Hadamard transforms (4x4, 8x8, 16x16) for SATD and intra/inter cost estimation.
const std = @import("std");

pub const ButterflyPair = struct {
    sum: i32,
    diff: i32,
};

/// 2-point Walsh-Hadamard butterfly: `(a + b, a - b)`.
pub fn butterfly(a: i32, b: i32): ButterflyPair {
    return ButterflyPair {
        sum: a + b,
        diff: a - b,
    };
}

fn hadamard4_1d(
    comptime LEN: usize,
    comptime N: usize,
    comptime STRIDE0: usize,
    comptime STRIDE1: usize,
    data: *[LEN]i32,
) {
    let i: usize = 0;
    while (i < N) {
        const base = i * STRIDE0;
        const a01 = butterfly(data[base + 0 * STRIDE1], data[base + 1 * STRIDE1]);
        const a23 = butterfly(data[base + 2 * STRIDE1], data[base + 3 * STRIDE1]);
        const b02 = butterfly(a01.sum, a23.sum);
        const b13 = butterfly(a01.diff, a23.diff);
        data[base + 0 * STRIDE1] = b02.sum;
        data[base + 1 * STRIDE1] = b13.sum;
        data[base + 2 * STRIDE1] = b02.diff;
        data[base + 3 * STRIDE1] = b13.diff;
        i += 1;
    }
}

fn hadamard8_1d(
    comptime LEN: usize,
    comptime N: usize,
    comptime STRIDE0: usize,
    comptime STRIDE1: usize,
    data: *[LEN]i32,
) {
    let i: usize = 0;
    while (i < N) {
        const base = i * STRIDE0;
        const a01 = butterfly(data[base + 0 * STRIDE1], data[base + 1 * STRIDE1]);
        const a23 = butterfly(data[base + 2 * STRIDE1], data[base + 3 * STRIDE1]);
        const a45 = butterfly(data[base + 4 * STRIDE1], data[base + 5 * STRIDE1]);
        const a67 = butterfly(data[base + 6 * STRIDE1], data[base + 7 * STRIDE1]);

        const b02 = butterfly(a01.sum, a23.sum);
        const b13 = butterfly(a01.diff, a23.diff);
        const b46 = butterfly(a45.sum, a67.sum);
        const b57 = butterfly(a45.diff, a67.diff);

        const c04 = butterfly(b02.sum, b46.sum);
        const c15 = butterfly(b13.sum, b57.sum);
        const c26 = butterfly(b02.diff, b46.diff);
        const c37 = butterfly(b13.diff, b57.diff);

        data[base + 0 * STRIDE1] = c04.sum;
        data[base + 1 * STRIDE1] = c15.sum;
        data[base + 2 * STRIDE1] = c26.sum;
        data[base + 3 * STRIDE1] = c37.sum;
        data[base + 4 * STRIDE1] = c04.diff;
        data[base + 5 * STRIDE1] = c15.diff;
        data[base + 6 * STRIDE1] = c26.diff;
        data[base + 7 * STRIDE1] = c37.diff;
        i += 1;
    }
}

/// Performs an in-place 2D 4x4 Walsh-Hadamard transform.
pub fn hadamard4x4(data: *[16]i32) {
    // Vertical 4-point transform across 4 columns
    hadamard4_1d(16, 4, 1, 4, data);
    // Horizontal 4-point transform across 4 rows
    hadamard4_1d(16, 4, 4, 1, data);
}

/// Performs an in-place 2D 8x8 Walsh-Hadamard transform.
pub fn hadamard8x8(data: *[64]i32) {
    // Vertical 8-point transform across 8 columns
    hadamard8_1d(64, 8, 1, 8, data);
    // Horizontal 8-point transform across 8 rows
    hadamard8_1d(64, 8, 8, 1, data);
}

/// Performs an in-place 2D 4x8 Walsh-Hadamard transform (width=4, height=8).
pub fn hadamard4x8(data: *[32]i32) {
    hadamard8_1d(32, 4, 1, 4, data);
    hadamard4_1d(32, 8, 4, 1, data);
}

/// Performs an in-place 2D 8x4 Walsh-Hadamard transform (width=8, height=4).
pub fn hadamard8x4(data: *[32]i32) {
    hadamard4_1d(32, 8, 1, 8, data);
    hadamard8_1d(32, 4, 8, 1, data);
}

/// Computes the normalized 4x4 Hadamard SATD sum `(sum(|H|) + 1) >> 1`.
pub fn hadamardCost4x4(data: *[16]i32): u32 {
    hadamard4x4(data);
    let total: u64 = 0;
    for (v in data.*) {
        total += @as(u64, @abs(v));
    }
    return @intCast((total + 1) >> 1);
}

/// Computes the normalized 8x8 Hadamard SATD sum `(sum(|H|) + 2) >> 2`.
pub fn hadamardCost8x8(data: *[64]i32): u32 {
    hadamard8x8(data);
    let total: u64 = 0;
    for (v in data.*) {
        total += @as(u64, @abs(v));
    }
    return @intCast((total + 2) >> 2);
}

/// Computes total AC + DC energy (`sum(H[i]^2)`) of an 8x8 transformed block.
pub fn hadamardEnergy8x8(data: *const [64]i32): u64 {
    let energy: u64 = 0;
    for (v in data.*) {
        const x: i64 = @intCast(v);
        energy += @as(u64, @intCast(x * x));
    }
    return energy;
}
