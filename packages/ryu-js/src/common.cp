// Common bit-length and logarithm approximations for the Ryū algorithm.
// Ported 1:1 from `ryu-js@1.0.4/src/common.rs` (Ulf Adams, Apache-2.0 OR BSL-1.0).

const std = @import("std");

/// Returns the number of decimal digits in `v`, which must contain at most 9 digits (`v < 1_000_000_000`).
pub fn decimalLength9(v: u32): u32 {
    std.debug.assert(v < 1000000000);
    if (v >= 100000000) {
        return 9;
    } else if (v >= 10000000) {
        return 8;
    } else if (v >= 1000000) {
        return 7;
    } else if (v >= 100000) {
        return 6;
    } else if (v >= 10000) {
        return 5;
    } else if (v >= 1000) {
        return 4;
    } else if (v >= 100) {
        return 3;
    } else if (v >= 10) {
        return 2;
    } else {
        return 1;
    }
}

/// Returns `e == 0 ? 1 : floor(log_2(5^e))`; requires `0 <= e <= 3528`.
pub fn log2Pow5(e: i32): i32 {
    // Approximation valid up to e = 3528 (overflows at e = 3529).
    std.debug.assert(e >= 0);
    std.debug.assert(e <= 3528);
    const eu: u32 = @as(u32, @intCast(e));
    return @as(i32, @intCast((eu * 1217359) >> 19));
}

/// Returns `e == 0 ? 1 : ceil(log_2(5^e))`; requires `0 <= e <= 3528`.
pub fn pow5bits(e: i32): i32 {
    std.debug.assert(e >= 0);
    std.debug.assert(e <= 3528);
    const eu: u32 = @as(u32, @intCast(e));
    return @as(i32, @intCast(((eu * 1217359) >> 19) + 1));
}

/// Returns `ceil(log_2(5^e))`; requires `0 <= e <= 3528`.
pub fn ceilLog2Pow5(e: i32): i32 {
    return log2Pow5(e) + 1;
}

/// Returns `floor(log_10(2^e))`; requires `0 <= e <= 1650`.
pub fn log10Pow2(e: i32): u32 {
    // First value this approximation fails for is 2^1651 (> 10^297).
    std.debug.assert(e >= 0);
    std.debug.assert(e <= 1650);
    const eu: u32 = @as(u32, @intCast(e));
    return (eu * 78913) >> 18;
}

/// Returns `floor(log_10(5^e))`; requires `0 <= e <= 2620`.
pub fn log10Pow5(e: i32): u32 {
    // First value this approximation fails for is 5^2621 (> 10^1832).
    std.debug.assert(e >= 0);
    std.debug.assert(e <= 2620);
    const eu: u32 = @as(u32, @intCast(e));
    return (eu * 732923) >> 20;
}
