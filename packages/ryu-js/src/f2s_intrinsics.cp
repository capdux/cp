// 32-bit / 64-bit arithmetic intrinsics for Ryū f2s and s2f.
// Ported 1:1 from `ryu-js@1.0.4/src/f2s_intrinsics.rs` (Ulf Adams, Apache-2.0 OR BSL-1.0).

const std = @import("std");
import { DOUBLE_POW5_INV_BITCOUNT, DOUBLE_POW5_BITCOUNT } from "./d2s.cp";
import { DOUBLE_POW5_INV_SPLIT, DOUBLE_POW5_SPLIT } from "./d2s_full_table.cp";

/// Precision bit count for inverse powers of 5 in 32-bit float conversion.
pub const FLOAT_POW5_INV_BITCOUNT: i32 = DOUBLE_POW5_INV_BITCOUNT - 64;
/// Precision bit count for forward powers of 5 in 32-bit float conversion.
pub const FLOAT_POW5_BITCOUNT: i32 = DOUBLE_POW5_BITCOUNT - 64;

/// Returns the largest `k` such that `5^k` divides `initial_value` (`initial_value != 0`).
fn pow5Factor32(initial_value: u32): u32 {
    let value = initial_value;
    let count: u32 = 0;
    while (true) {
        std.debug.assert(value != 0);
        const q = value / 5;
        const r = value % 5;
        if (r != 0) {
            break;
        }
        value = q;
        count += 1;
    }
    return count;
}

/// Returns `true` if `value` is divisible by `5^p`.
pub fn multipleOfPowerOf5_32(value: u32, p: u32): bool {
    return pow5Factor32(value) >= p;
}

/// Returns `true` if `value` is divisible by `2^p`.
pub fn multipleOfPowerOf2_32(value: u32, p: u32): bool {
    const sh: u5 = @as(u5, @intCast(p));
    return (value & ((@as(u32, 1) << sh) - 1)) == 0;
}

/// Computes `floor((m * factor) / 2^shift)` for 32-bit mantissa `m` and 64-bit `factor` (`shift > 32`).
fn mulShift32(m: u32, factor: u64, shift: i32): u32 {
    std.debug.assert(shift > 32);
    const factor_lo: u32 = @as(u32, @truncate(factor));
    const factor_hi: u32 = @as(u32, @truncate(factor >> 32));
    const bits0: u64 = @as(u64, m) * @as(u64, factor_lo);
    const bits1: u64 = @as(u64, m) * @as(u64, factor_hi);
    const sum: u64 = (bits0 >> 32) + bits1;
    const sh: u6 = @as(u6, @intCast(shift - 32));
    const shifted_sum: u64 = sum >> sh;
    std.debug.assert(shifted_sum <= 0xFFFF_FFFF);
    return @as(u32, @truncate(shifted_sum));
}

/// Multiply `m` by `5^-q` and divide by `2^j` using the upper 64 bits of `DOUBLE_POW5_INV_SPLIT`.
pub fn mulPow5InvDivPow2(m: u32, q: u32, j: i32): u32 {
    std.debug.assert(q < 342);
    return mulShift32(m, DOUBLE_POW5_INV_SPLIT[@as(usize, @intCast(q))].hi + 1, j);
}

/// Multiply `m` by `5^idx` and divide by `2^j` using the upper 64 bits of `DOUBLE_POW5_SPLIT`.
pub fn mulPow5DivPow2(m: u32, idx: u32, j: i32): u32 {
    std.debug.assert(idx < 326);
    return mulShift32(m, DOUBLE_POW5_SPLIT[@as(usize, @intCast(idx))].hi, j);
}
