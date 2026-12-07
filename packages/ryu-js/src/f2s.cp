// Ryū IEEE-754 single-precision (f32) to shortest decimal conversion.
// Ported 1:1 from `ryu-js@1.0.4/src/f2s.rs` (Ulf Adams, Apache-2.0 OR BSL-1.0).

import { log10Pow2, log10Pow5, pow5bits } from "./common.cp";
import {
    FLOAT_POW5_BITCOUNT,
    FLOAT_POW5_INV_BITCOUNT,
    mulPow5DivPow2,
    mulPow5InvDivPow2,
    multipleOfPowerOf2_32,
    multipleOfPowerOf5_32,
} from "./f2s_intrinsics.cp";

/// Number of explicit mantissa bits in IEEE-754 `f32`.
pub const FLOAT_MANTISSA_BITS: u32 = 23;
/// Number of exponent bits in IEEE-754 `f32`.
pub const FLOAT_EXPONENT_BITS: u32 = 8;
/// Exponent bias in IEEE-754 `f32`.
pub const FLOAT_BIAS: i32 = 127;

/// A floating decimal representing `mantissa * 10^exponent` for `f32`.
pub struct FloatingDecimal32 {
    pub mantissa: u32,
    /// Decimal exponent in the range `-45..=38`.
    pub exponent: i32,
}

/// Convert IEEE-754 `f32` `(ieee_mantissa, ieee_exponent)` to its shortest decimal representation.
pub fn f2d(ieee_mantissa: u32, ieee_exponent: u32): FloatingDecimal32 {
    let e2: i32 = 0;
    let m2: u32 = 0;
    if (ieee_exponent == 0) {
        // Subtract 2 so the bounds computation has 2 additional bits.
        e2 = 1 - FLOAT_BIAS - @as(i32, @intCast(FLOAT_MANTISSA_BITS)) - 2;
        m2 = ieee_mantissa;
    } else {
        e2 = @as(i32, @intCast(ieee_exponent)) - FLOAT_BIAS - @as(i32, @intCast(FLOAT_MANTISSA_BITS)) - 2;
        m2 = (@as(u32, 1) << 23) | ieee_mantissa;
    }
    const even = (m2 & 1) == 0;
    const accept_bounds = even;

    // Step 2: Determine the interval of valid decimal representations.
    const mv: u32 = 4 * m2;
    const mp: u32 = 4 * m2 + 2;
    const mm_shift: u32 = if (ieee_mantissa != 0 or ieee_exponent <= 1) 1 else 0;
    const mm: u32 = 4 * m2 - 1 - mm_shift;

    // Step 3: Convert to a decimal power base using 64-bit arithmetic.
    let vr: u32 = 0;
    let vp: u32 = 0;
    let vm: u32 = 0;
    let e10: i32 = 0;
    let vm_is_trailing_zeros = false;
    let vr_is_trailing_zeros = false;
    let last_removed_digit: u8 = 0;

    if (e2 >= 0) {
        const q = log10Pow2(e2);
        e10 = @as(i32, @intCast(q));
        const k = FLOAT_POW5_INV_BITCOUNT + pow5bits(@as(i32, @intCast(q))) - 1;
        const shift_i = -e2 + @as(i32, @intCast(q)) + k;
        vr = mulPow5InvDivPow2(mv, q, shift_i);
        vp = mulPow5InvDivPow2(mp, q, shift_i);
        vm = mulPow5InvDivPow2(mm, q, shift_i);
        if (q != 0 and (vp - 1) / 10 <= vm / 10) {
            const l = FLOAT_POW5_INV_BITCOUNT + pow5bits(@as(i32, @intCast(q)) - 1) - 1;
            last_removed_digit = @as(u8, @truncate(mulPow5InvDivPow2(mv, q - 1, -e2 + @as(i32, @intCast(q)) - 1 + l) % 10));
        }
        if (q <= 9) {
            if (mv % 5 == 0) {
                vr_is_trailing_zeros = multipleOfPowerOf5_32(mv, q);
            } else if (accept_bounds) {
                vm_is_trailing_zeros = multipleOfPowerOf5_32(mm, q);
            } else {
                if (multipleOfPowerOf5_32(mp, q)) {
                    vp -= 1;
                }
            }
        }
    } else {
        const q = log10Pow5(-e2);
        e10 = @as(i32, @intCast(q)) + e2;
        const idx_i = -e2 - @as(i32, @intCast(q));
        const k = pow5bits(idx_i) - FLOAT_POW5_BITCOUNT;
        let j = @as(i32, @intCast(q)) - k;
        vr = mulPow5DivPow2(mv, @as(u32, @intCast(idx_i)), j);
        vp = mulPow5DivPow2(mp, @as(u32, @intCast(idx_i)), j);
        vm = mulPow5DivPow2(mm, @as(u32, @intCast(idx_i)), j);
        if (q != 0 and (vp - 1) / 10 <= vm / 10) {
            j = @as(i32, @intCast(q)) - 1 - (pow5bits(idx_i + 1) - FLOAT_POW5_BITCOUNT);
            last_removed_digit = @as(u8, @truncate(mulPow5DivPow2(mv, @as(u32, @intCast(idx_i + 1)), j) % 10));
        }
        if (q <= 1) {
            vr_is_trailing_zeros = true;
            if (accept_bounds) {
                vm_is_trailing_zeros = mm_shift == 1;
            } else {
                vp -= 1;
            }
        } else if (q < 31) {
            vr_is_trailing_zeros = multipleOfPowerOf2_32(mv, q - 1);
        }
    }

    // Step 4: Find the shortest decimal representation in the interval of valid representations.
    let removed: i32 = 0;
    let output: u32 = 0;
    if (vm_is_trailing_zeros or vr_is_trailing_zeros) {
        while (vp / 10 > vm / 10) {
            vm_is_trailing_zeros = vm_is_trailing_zeros and ((vm - (vm / 10) * 10) == 0);
            vr_is_trailing_zeros = vr_is_trailing_zeros and (last_removed_digit == 0);
            last_removed_digit = @as(u8, @truncate(vr % 10));
            vr /= 10;
            vp /= 10;
            vm /= 10;
            removed += 1;
        }
        if (vm_is_trailing_zeros) {
            while (vm % 10 == 0) {
                vr_is_trailing_zeros = vr_is_trailing_zeros and (last_removed_digit == 0);
                last_removed_digit = @as(u8, @truncate(vr % 10));
                vr /= 10;
                vm /= 10;
                removed += 1;
            }
        }
        if (vr_is_trailing_zeros and last_removed_digit == 5 and vr % 2 == 0) {
            last_removed_digit = 4;
        }
        const need_inc = (vr == vm and (!accept_bounds or !vm_is_trailing_zeros)) or (last_removed_digit >= 5);
        output = vr + (if (need_inc) @as(u32, 1) else @as(u32, 0));
    } else {
        while (vp / 10 > vm / 10) {
            last_removed_digit = @as(u8, @truncate(vr % 10));
            vr /= 10;
            vp /= 10;
            vm /= 10;
            removed += 1;
        }
        output = vr + (if (vr == vm or last_removed_digit >= 5) @as(u32, 1) else @as(u32, 0));
    }

    return FloatingDecimal32 {
        mantissa: output,
        exponent: e10 + removed,
    };
}
