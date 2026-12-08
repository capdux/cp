// Eisel-Lemire fast binary float computation using 128-bit power-of-5 tables.
// Ported 1:1 from crates.io/fast-float2@0.2.4 src/binary.rs.

import { AdjustedMantissa } from "./common.cp";
import { FloatSpec } from "./float.cp";
import { SMALLEST_POWER_OF_FIVE, POWER_OF_FIVE_128 } from "./table.cp";

pub struct Product128 {
    pub lo: u64,
    pub hi: u64,
}

/// Full 64x64 -> 128-bit unsigned multiplication returning (lo, hi).
pub fn fullMultiplication(a: u64, b: u64): Product128 {
    const r: u128 = @as(u128, a) * @as(u128, b);
    return Product128 {
        lo: @truncate(r),
        hi: @truncate(r >> 64),
    };
}

/// Approximate floor(q * log2(10)) + 63 using fixed-point arithmetic.
pub fn powerOf2(q: i32): i32 {
    const prod: i32 = q *% (152_170 + 65_536);
    return (prod >> 16) + 63;
}

/// Approximate w * 5^q returning a pair of 64-bit words (lo, hi).
pub fn computeProductApprox(q: i64, w: u64, precision: usize): Product128 {
    const mask: u64 = if (precision < 64)
        @as(u64, 0xFFFF_FFFF_FFFF_FFFF) >> @as(u6, @intCast(precision))
    else
        0xFFFF_FFFF_FFFF_FFFF;

    const index: usize = @intCast(q - @as(i64, SMALLEST_POWER_OF_FIVE));
    const entry = POWER_OF_FIVE_128[index];
    const lo5: u64 = entry.hi;
    const hi5: u64 = entry.lo;

    const first = fullMultiplication(w, lo5);
    let first_lo: u64 = first.lo;
    let first_hi: u64 = first.hi;

    if ((first_hi & mask) == mask) {
        const second = fullMultiplication(w, hi5);
        first_lo = first_lo +% second.hi;
        if (second.hi > first_lo) {
            first_hi += 1;
        }
    }

    return Product128 {
        lo: first_lo,
        hi: first_hi,
    };
}

/// Eisel-Lemire algorithm: compute IEEE-754 mantissa and biased power of 2 for w * 10^q.
/// Returns AdjustedMantissa with power2 == -1 if fallback to exact decimal arithmetic is needed.
pub fn computeFloat(spec: FloatSpec, q: i64, w_in: u64): AdjustedMantissa {
    const am_zero = AdjustedMantissa.zeroPow2(0);
    const am_inf = AdjustedMantissa.zeroPow2(spec.infinite_power);
    const am_error = AdjustedMantissa.zeroPow2(-1);

    if (w_in == 0 || q < @as(i64, spec.smallest_power_of_ten)) {
        return am_zero;
    } else if (q > @as(i64, spec.largest_power_of_ten)) {
        return am_inf;
    }

    const lz: u32 = @clz(w_in);
    const w: u64 = w_in << @as(u6, @intCast(lz));
    const prod = computeProductApprox(q, w, spec.mantissa_explicit_bits + 3);
    const lo: u64 = prod.lo;
    const hi: u64 = prod.hi;

    if (lo == 0xFFFF_FFFF_FFFF_FFFF) {
        const inside_safe_exponent = q >= -27 && q <= 55;
        if (!inside_safe_exponent) {
            return am_error;
        }
    }

    const upperbit: i32 = @intCast(hi >> 63);
    const shift_amt: i32 = upperbit + 64 - @as(i32, @intCast(spec.mantissa_explicit_bits)) - 3;
    const shift_u6: u6 = @intCast(shift_amt);
    let mantissa: u64 = hi >> shift_u6;
    let power2: i32 = powerOf2(@intCast(q)) + upperbit - @as(i32, @intCast(lz)) - spec.minimum_exponent;

    if (power2 <= 0) {
        if (-power2 + 1 >= 64) {
            return am_zero;
        }
        const sub_shift: u6 = @intCast(-power2 + 1);
        mantissa >>= sub_shift;
        mantissa += mantissa & 1;
        mantissa >>= 1;
        const hidden_bit: u64 = @as(u64, 1) << @as(u6, @intCast(spec.mantissa_explicit_bits));
        power2 = if (mantissa >= hidden_bit) 1 else 0;
        return AdjustedMantissa {
            mantissa: mantissa,
            power2: power2,
        };
    }

    if (lo <= 1
        && q >= @as(i64, spec.min_exponent_round_to_even)
        && q <= @as(i64, spec.max_exponent_round_to_even)
        && (mantissa & 3) == 1
        && (mantissa << shift_u6) == hi)
    {
        mantissa &= ~@as(u64, 1);
    }

    mantissa += mantissa & 1;
    mantissa >>= 1;

    const overflow_limit: u64 = @as(u64, 2) << @as(u6, @intCast(spec.mantissa_explicit_bits));
    const hidden_bit: u64 = @as(u64, 1) << @as(u6, @intCast(spec.mantissa_explicit_bits));

    if (mantissa >= overflow_limit) {
        mantissa = hidden_bit;
        power2 += 1;
    }

    mantissa &= ~hidden_bit;
    if (power2 >= spec.infinite_power) {
        return am_inf;
    }

    return AdjustedMantissa {
        mantissa: mantissa,
        power2: power2,
    };
}
