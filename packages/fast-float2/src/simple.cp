// Exact decimal-to-binary fallback (Algorithm M / simple decimal shift) for hard cases.
// Ported 1:1 from crates.io/fast-float2@0.2.4 src/simple.rs.

import { AdjustedMantissa } from "./common.cp";
import { parseDecimal, DECIMAL_POINT_RANGE } from "./decimal.cp";
import { FloatSpec } from "./float.cp";

const MAX_SHIFT: usize = 60;
const NUM_POWERS: usize = 19;
const POWERS: [19]u8 = [
    0, 3, 6, 9, 13, 16, 19, 23, 26, 29, 33, 36, 39, 43, 46, 49, 53, 56, 59,
];

fn getShift(n: usize): usize {
    if (n < NUM_POWERS) {
        return @as(usize, POWERS[n]);
    }
    return MAX_SHIFT;
}

/// Exact fallback conversion for ambiguous or long-mantissa decimal inputs.
pub fn parseLongMantissa(spec: FloatSpec, s: []const u8): AdjustedMantissa {
    const am_zero = AdjustedMantissa.zeroPow2(0);
    const am_inf = AdjustedMantissa.zeroPow2(spec.infinite_power);

    let d = parseDecimal(s);

    if (d.num_digits == 0 || d.decimal_point < -324) {
        return am_zero;
    } else if (d.decimal_point >= 310) {
        return am_inf;
    }

    let exp2: i32 = 0;
    while (d.decimal_point > 0) {
        const n: usize = @intCast(d.decimal_point);
        const shift = getShift(n);
        d.rightShift(shift);
        if (d.decimal_point < -DECIMAL_POINT_RANGE) {
            return am_zero;
        }
        exp2 += @as(i32, @intCast(shift));
    }

    while (d.decimal_point <= 0) {
        let shift: usize = 0;
        if (d.decimal_point == 0) {
            const lead = d.digits[0];
            if (lead >= 5) {
                break;
            } else if (lead == 0 || lead == 1) {
                shift = 2;
            } else {
                shift = 1;
            }
        } else {
            shift = getShift(@intCast(-d.decimal_point));
        }
        d.leftShift(shift);
        if (d.decimal_point > DECIMAL_POINT_RANGE) {
            return am_inf;
        }
        exp2 -= @as(i32, @intCast(shift));
    }

    exp2 -= 1;
    while ((spec.minimum_exponent + 1) > exp2) {
        let n: usize = @intCast((spec.minimum_exponent + 1) - exp2);
        if (n > MAX_SHIFT) {
            n = MAX_SHIFT;
        }
        d.rightShift(n);
        exp2 += @as(i32, @intCast(n));
    }

    if ((exp2 - spec.minimum_exponent) >= spec.infinite_power) {
        return am_inf;
    }

    d.leftShift(spec.mantissa_explicit_bits + 1);
    let mantissa: u64 = d.round();
    const high_limit: u64 = @as(u64, 1) << @as(u6, @intCast(spec.mantissa_explicit_bits + 1));
    if (mantissa >= high_limit) {
        d.rightShift(1);
        exp2 += 1;
        mantissa = d.round();
        if ((exp2 - spec.minimum_exponent) >= spec.infinite_power) {
            return am_inf;
        }
    }

    let power2: i32 = exp2 - spec.minimum_exponent;
    const hidden_bit: u64 = @as(u64, 1) << @as(u6, @intCast(spec.mantissa_explicit_bits));
    if (mantissa < hidden_bit) {
        power2 -= 1;
    }
    mantissa &= (hidden_bit - 1);

    return AdjustedMantissa {
        mantissa: mantissa,
        power2: power2,
    };
}
