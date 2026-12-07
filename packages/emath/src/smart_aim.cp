// packages/emath/src/smart_aim.cp — Find the "simplest" decimal number in a range (emath::smart_aim)
const std = @import("std");
import { fastMidpointF64 } from "./math_ext.cp";

const NUM_DECIMALS: usize = 16;

fn isIntegerF64(f: f64): bool {
    return @trunc(f) == f;
}

fn toDecimalDigits(val_in: u64): [NUM_DECIMALS]u8 {
    let digits: [NUM_DECIMALS]u8 = [0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0];
    let v = val_in;
    let i: usize = NUM_DECIMALS;
    while (i > 0) {
        i -= 1;
        digits[i] = @intCast(v % 10);
        v /= 10;
    }
    return digits;
}

fn fromDecimalDigits(digits: [NUM_DECIMALS]u8): u64 {
    let acc: u64 = 0;
    let i: usize = 0;
    while (i < NUM_DECIMALS) {
        acc = acc * 10 + @as(u64, digits[i]);
        i += 1;
    }
    return acc;
}

/// Find the "simplest" number in a closed range `[min_v, max_v]`, i.e. the one with fewest decimal digits.
/// For `[0.83, 1.354]` returns `1.0`; for `[0.37, 0.48]` returns `0.4`.
/// Matches `emath::smart_aim::best_in_range_f64`.
pub fn bestInRangeF64(min_v: f64, max_v: f64): f64 {
    if (std.math.isNan(min_v)) return max_v;
    if (std.math.isNan(max_v)) return min_v;
    if (max_v < min_v) return bestInRangeF64(max_v, min_v);
    if (min_v == max_v) return min_v;
    if (min_v <= 0.0 and 0.0 <= max_v) return 0.0;
    if (min_v < 0.0) return -bestInRangeF64(-max_v, -min_v);
    if (!std.math.isFinite(max_v)) return min_v;

    const min_exp = std.math.log10(min_v);
    const max_exp = std.math.log10(max_v);

    if (@floor(min_exp) != @floor(max_exp)) {
        const exp = fastMidpointF64(min_exp, max_exp);
        return std.math.pow(f64, 10.0, @round(exp));
    }

    if (isIntegerF64(min_exp)) {
        return std.math.pow(f64, 10.0, min_exp);
    }
    if (isIntegerF64(max_exp)) {
        return std.math.pow(f64, 10.0, max_exp);
    }

    const scale: f64 = @as(f64, @floatFromInt(NUM_DECIMALS)) - @floor(max_exp) - 1.0;
    const scale_factor = std.math.pow(f64, 10.0, scale);

    const min_digits = toDecimalDigits(@intFromFloat(@round(min_v * scale_factor)));
    const max_digits = toDecimalDigits(@intFromFloat(@round(max_v * scale_factor)));

    let ret_digits: [NUM_DECIMALS]u8 = [0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0];

    let i: usize = 0;
    while (i < NUM_DECIMALS) {
        if (min_digits[i] == max_digits[i]) {
            ret_digits[i] = min_digits[i];
        } else {
            let d_min = min_digits[i];
            const d_max = max_digits[i];

            let rest_zero = true;
            let j = i + 1;
            while (j < NUM_DECIMALS) {
                if (min_digits[j] != 0) {
                    rest_zero = false;
                    break;
                }
                j += 1;
            }
            if (!rest_zero) {
                d_min += 1;
            }

            let deciding: u8 = 0;
            if (d_min == 0) {
                deciding = 0;
            } else if (d_min <= 5 and 5 <= d_max) {
                deciding = 5;
            } else {
                deciding = (d_min + d_max) / 2;
            }

            ret_digits[i] = deciding;
            return @as(f64, @floatFromInt(fromDecimalDigits(ret_digits))) / scale_factor;
        }
        i += 1;
    }

    return min_v;
}

/// `f32` convenience wrapper around `bestInRangeF64`.
pub fn bestInRangeF32(min_v: f32, max_v: f32): f32 {
    return @floatCast(bestInRangeF64(@floatCast(min_v), @floatCast(max_v)));
}
