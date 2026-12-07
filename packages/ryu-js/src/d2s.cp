// Ryū IEEE-754 double-precision (f64) to shortest decimal conversion.
// Ported 1:1 from `ryu-js@1.0.4/src/d2s.rs` (Ulf Adams, Apache-2.0 OR BSL-1.0).

const std = @import("std");
import { log10Pow2, log10Pow5, pow5bits } from "./common.cp";
import { DOUBLE_POW5_INV_SPLIT, DOUBLE_POW5_SPLIT } from "./d2s_full_table.cp";
import {
    div5,
    div10,
    div100,
    mulShiftAll64,
    multipleOfPowerOf2,
    multipleOfPowerOf5,
} from "./d2s_intrinsics.cp";

/// Number of explicit mantissa bits in IEEE-754 `f64`.
pub const DOUBLE_MANTISSA_BITS: u32 = 52;
/// Number of exponent bits in IEEE-754 `f64`.
pub const DOUBLE_EXPONENT_BITS: u32 = 11;
/// Exponent bias in IEEE-754 `f64`.
pub const DOUBLE_BIAS: i32 = 1023;
/// Precision bit count for `DOUBLE_POW5_INV_SPLIT`.
pub const DOUBLE_POW5_INV_BITCOUNT: i32 = 125;
/// Precision bit count for `DOUBLE_POW5_SPLIT`.
pub const DOUBLE_POW5_BITCOUNT: i32 = 125;

/// Returns the number of decimal digits in `v` (`v < 10^17`).
pub fn decimalLength17(v: u64): u32 {
    std.debug.assert(v < 100000000000000000);
    if (v >= 10000000000000000) {
        return 17;
    } else if (v >= 1000000000000000) {
        return 16;
    } else if (v >= 100000000000000) {
        return 15;
    } else if (v >= 10000000000000) {
        return 14;
    } else if (v >= 1000000000000) {
        return 13;
    } else if (v >= 100000000000) {
        return 12;
    } else if (v >= 10000000000) {
        return 11;
    } else if (v >= 1000000000) {
        return 10;
    } else if (v >= 100000000) {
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

/// A floating decimal representing `mantissa * 10^exponent` for `f64`.
pub struct FloatingDecimal64 {
    pub mantissa: u64,
    /// Decimal exponent in the range `-324..=308`.
    pub exponent: i32,
}

/// Convert IEEE-754 `f64` `(ieee_mantissa, ieee_exponent)` to its shortest decimal representation.
pub fn d2d(ieee_mantissa: u64, ieee_exponent: u32): FloatingDecimal64 {
    let e2: i32 = 0;
    let m2: u64 = 0;
    if (ieee_exponent == 0) {
        // Subtract 2 so the bounds computation has 2 additional bits.
        e2 = 1 - DOUBLE_BIAS - @as(i32, @intCast(DOUBLE_MANTISSA_BITS)) - 2;
        m2 = ieee_mantissa;
    } else {
        e2 = @as(i32, @intCast(ieee_exponent)) - DOUBLE_BIAS - @as(i32, @intCast(DOUBLE_MANTISSA_BITS)) - 2;
        m2 = (@as(u64, 1) << 52) | ieee_mantissa;
    }
    const even = (m2 & 1) == 0;
    const accept_bounds = even;

    // Step 2: Determine the interval of valid decimal representations.
    const mv: u64 = 4 * m2;
    const mm_shift: u32 = if (ieee_mantissa != 0 or ieee_exponent <= 1) 1 else 0;

    // Step 3: Convert to a decimal power base using 128-bit arithmetic.
    let vr: u64 = 0;
    let vp: u64 = 0;
    let vm: u64 = 0;
    let e10: i32 = 0;
    let vm_is_trailing_zeros = false;
    let vr_is_trailing_zeros = false;

    if (e2 >= 0) {
        const q = log10Pow2(e2) - (if (e2 > 3) @as(u32, 1) else @as(u32, 0));
        e10 = @as(i32, @intCast(q));
        const k = DOUBLE_POW5_INV_BITCOUNT + pow5bits(@as(i32, @intCast(q))) - 1;
        const shift_i = -e2 + @as(i32, @intCast(q)) + k;
        std.debug.assert(q < 342);
        vr = mulShiftAll64(
            m2,
            DOUBLE_POW5_INV_SPLIT[@as(usize, @intCast(q))],
            @as(u32, @intCast(shift_i)),
            &vp,
            &vm,
            mm_shift,
        );
        if (q <= 21) {
            const mv_mod5 = @as(u32, @truncate(mv)) -% (5 *% @as(u32, @truncate(div5(mv))));
            if (mv_mod5 == 0) {
                vr_is_trailing_zeros = multipleOfPowerOf5(mv, q);
            } else if (accept_bounds) {
                vm_is_trailing_zeros = multipleOfPowerOf5(mv - 1 - @as(u64, mm_shift), q);
            } else {
                if (multipleOfPowerOf5(mv + 2, q)) {
                    vp -= 1;
                }
            }
        }
    } else {
        const q = log10Pow5(-e2) - (if (-e2 > 1) @as(u32, 1) else @as(u32, 0));
        e10 = @as(i32, @intCast(q)) + e2;
        const idx_i = -e2 - @as(i32, @intCast(q));
        const k = pow5bits(idx_i) - DOUBLE_POW5_BITCOUNT;
        const j = @as(i32, @intCast(q)) - k;
        std.debug.assert(idx_i >= 0 and idx_i < 326);
        vr = mulShiftAll64(
            m2,
            DOUBLE_POW5_SPLIT[@as(usize, @intCast(idx_i))],
            @as(u32, @intCast(j)),
            &vp,
            &vm,
            mm_shift,
        );
        if (q <= 1) {
            vr_is_trailing_zeros = true;
            if (accept_bounds) {
                vm_is_trailing_zeros = mm_shift == 1;
            } else {
                vp -= 1;
            }
        } else if (q < 63) {
            vr_is_trailing_zeros = multipleOfPowerOf2(mv, q);
        }
    }

    // Step 4: Find the shortest decimal representation in the interval of valid representations.
    let removed: i32 = 0;
    let last_removed_digit: u8 = 0;
    let output: u64 = 0;

    if (vm_is_trailing_zeros or vr_is_trailing_zeros) {
        // General case (~0.7%).
        while (true) {
            const vp_div10 = div10(vp);
            const vm_div10 = div10(vm);
            if (vp_div10 <= vm_div10) {
                break;
            }
            const vm_mod10 = @as(u32, @truncate(vm)) -% (10 *% @as(u32, @truncate(vm_div10)));
            const vr_div10 = div10(vr);
            const vr_mod10 = @as(u32, @truncate(vr)) -% (10 *% @as(u32, @truncate(vr_div10)));
            vm_is_trailing_zeros = vm_is_trailing_zeros and (vm_mod10 == 0);
            vr_is_trailing_zeros = vr_is_trailing_zeros and (last_removed_digit == 0);
            last_removed_digit = @as(u8, @truncate(vr_mod10));
            vr = vr_div10;
            vp = vp_div10;
            vm = vm_div10;
            removed += 1;
        }
        if (vm_is_trailing_zeros) {
            while (true) {
                const vm_div10 = div10(vm);
                const vm_mod10 = @as(u32, @truncate(vm)) -% (10 *% @as(u32, @truncate(vm_div10)));
                if (vm_mod10 != 0) {
                    break;
                }
                const vp_div10 = div10(vp);
                const vr_div10 = div10(vr);
                const vr_mod10 = @as(u32, @truncate(vr)) -% (10 *% @as(u32, @truncate(vr_div10)));
                vr_is_trailing_zeros = vr_is_trailing_zeros and (last_removed_digit == 0);
                last_removed_digit = @as(u8, @truncate(vr_mod10));
                vr = vr_div10;
                vp = vp_div10;
                vm = vm_div10;
                removed += 1;
            }
        }
        if (vr_is_trailing_zeros and last_removed_digit == 5 and vr % 2 == 0) {
            // Round even if the exact number is .....50..0.
            last_removed_digit = 4;
        }
        const need_inc = (vr == vm and (!accept_bounds or !vm_is_trailing_zeros)) or (last_removed_digit >= 5);
        output = vr + (if (need_inc) @as(u64, 1) else @as(u64, 0));
    } else {
        // Common case (~99.3%).
        let round_up = false;
        const vp_div100 = div100(vp);
        const vm_div100 = div100(vm);
        if (vp_div100 > vm_div100) {
            const vr_div100 = div100(vr);
            const vr_mod100 = @as(u32, @truncate(vr)) -% (100 *% @as(u32, @truncate(vr_div100)));
            round_up = vr_mod100 >= 50;
            vr = vr_div100;
            vp = vp_div100;
            vm = vm_div100;
            removed += 2;
        }
        while (true) {
            const vp_div10 = div10(vp);
            const vm_div10 = div10(vm);
            if (vp_div10 <= vm_div10) {
                break;
            }
            const vr_div10 = div10(vr);
            const vr_mod10 = @as(u32, @truncate(vr)) -% (10 *% @as(u32, @truncate(vr_div10)));
            round_up = vr_mod10 >= 5;
            vr = vr_div10;
            vp = vp_div10;
            vm = vm_div10;
            removed += 1;
        }
        output = vr + (if (vr == vm or round_up) @as(u64, 1) else @as(u64, 0));
    }

    return FloatingDecimal64 {
        mantissa: output,
        exponent: e10 + removed,
    };
}
