// 64-bit / 128-bit arithmetic intrinsics for Ryū d2s and s2d.
// Ported 1:1 from `ryu-js@1.0.4/src/d2s_intrinsics.rs` (Ulf Adams, Apache-2.0 OR BSL-1.0).

const std = @import("std");
import { Pow5Pair } from "./d2s_full_table.cp";

/// Integer division by 5.
pub fn div5(x: u64): u64 {
    return x / 5;
}

/// Integer division by 10.
pub fn div10(x: u64): u64 {
    return x / 10;
}

/// Integer division by 100.
pub fn div100(x: u64): u64 {
    return x / 100;
}

/// Returns the largest `k` such that `5^k` divides `value` (`value != 0`).
pub fn pow5Factor(initial_value: u64): u32 {
    const M_INV_5: u64 = 14757395258967641293; // 5 * M_INV_5 = 1 (mod 2^64)
    const N_DIV_5: u64 = 3689348814741910323; // 2^64 / 5
    let value = initial_value;
    let count: u32 = 0;
    while (true) {
        std.debug.assert(value != 0);
        value = value *% M_INV_5;
        if (value > N_DIV_5) {
            break;
        }
        count += 1;
    }
    return count;
}

/// Returns `true` if `value` is divisible by `5^p`.
pub fn multipleOfPowerOf5(value: u64, p: u32): bool {
    return pow5Factor(value) >= p;
}

/// Returns `true` if `value` is divisible by `2^p` (`value != 0`, `p < 64`).
pub fn multipleOfPowerOf2(value: u64, p: u32): bool {
    std.debug.assert(value != 0);
    std.debug.assert(p < 64);
    const sh: u6 = @as(u6, @intCast(p));
    return (value & ((@as(u64, 1) << sh) - 1)) == 0;
}

/// Computes `floor((m * (mul.lo + mul.hi * 2^64)) / 2^j)` where `j >= 64`.
pub fn mulShift64(m: u64, mul: Pow5Pair, j: u32): u64 {
    const b0: u128 = @as(u128, m) * @as(u128, mul.lo);
    const b2: u128 = @as(u128, m) * @as(u128, mul.hi);
    const sh: u7 = @as(u7, @intCast(j - 64));
    return @as(u64, @truncate(((b0 >> 64) + b2) >> sh));
}

/// Computes `(vr, vp, vm)` simultaneously via `mulShift64` for `4*m`, `4*m + 2`, and `4*m - 1 - mm_shift`.
pub fn mulShiftAll64(
    m: u64,
    mul: Pow5Pair,
    j: u32,
    vp_out: *u64,
    vm_out: *u64,
    mm_shift: u32,
): u64 {
    vp_out.* = mulShift64(4 * m + 2, mul, j);
    vm_out.* = mulShift64(4 * m - 1 - @as(u64, mm_shift), mul, j);
    return mulShift64(4 * m, mul, j);
}
