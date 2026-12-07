// ECMAScript Number::toString formatting for finite `f64` and `f32`.
// Ported 1:1 from `ryu-js@1.0.4/src/pretty/mod.rs`.

const std = @import("std");
import { decimalLength9 } from "./common.cp";
import { d2d, decimalLength17, DOUBLE_EXPONENT_BITS, DOUBLE_MANTISSA_BITS } from "./d2s.cp";
import { f2d, FLOAT_EXPONENT_BITS, FLOAT_MANTISSA_BITS } from "./f2s.cp";
import { writeExponent2, writeExponent3 } from "./pretty_exponent.cp";
import { writeMantissa, writeMantissaLong } from "./pretty_mantissa.cp";

/// Print a finite `f64` into `result` (must have length >= 25) and return the number of bytes written.
///
/// Follows ECMAScript `Number::toString`:
/// - `0.0` and `-0.0` both format as `"0"`.
/// - Integers up to `10^21 - 1` print without scientific notation.
/// - Small decimals down to `10^-6` print as `0.00000...` without scientific notation.
/// - Larger/smaller values use scientific notation with explicit `+`/`-` exponent sign (`1e+21`, `1e-7`).
///
/// Does not check for `NaN` or `Infinity`; use `Buffer.formatF64` for arbitrary floats.
pub fn format64(f: f64, result: []u8): usize {
    std.debug.assert(result.len >= 25);

    const bits: u64 = @as(u64, @bitCast(f));
    const sign = ((bits >> 63) & 1) != 0;
    const ieee_mantissa: u64 = bits & ((@as(u64, 1) << 52) - 1);
    const ieee_exponent: u32 = @as(u32, @truncate(bits >> 52)) & ((@as(u32, 1) << 11) - 1);

    if (ieee_exponent == 0 and ieee_mantissa == 0) {
        result[0] = '0';
        return 1;
    }

    let idx: usize = 0;
    if (sign) {
        result[0] = '-';
        idx = 1;
    }

    const v = d2d(ieee_mantissa, ieee_exponent);
    const length: i64 = @as(i64, @intCast(decimalLength17(v.mantissa)));
    const k: i64 = @as(i64, @intCast(v.exponent));
    const kk: i64 = length + k; // 10^(kk-1) <= v < 10^kk
    std.debug.assert(k >= -324);

    if (0 <= k and kk <= 21) {
        // 1234e7 -> 12340000000
        const len_u = @as(usize, @intCast(length));
        const kk_u = @as(usize, @intCast(kk));
        writeMantissaLong(v.mantissa, result, idx + len_u);
        let i: usize = len_u;
        while (i < kk_u) {
            result[idx + i] = '0';
            i += 1;
        }
        return idx + kk_u;
    } else if (0 < kk and kk <= 21) {
        // 1234e-2 -> 12.34
        const len_u = @as(usize, @intCast(length));
        const kk_u = @as(usize, @intCast(kk));
        writeMantissaLong(v.mantissa, result, idx + len_u + 1);
        let i: usize = 0;
        while (i < kk_u) {
            result[idx + i] = result[idx + 1 + i];
            i += 1;
        }
        result[idx + kk_u] = '.';
        return idx + len_u + 1;
    } else if (-6 < kk and kk <= 0) {
        // 1234e-6 -> 0.001234
        const len_u = @as(usize, @intCast(length));
        result[idx] = '0';
        result[idx + 1] = '.';
        const offset_u = @as(usize, @intCast(2 - kk));
        let i: usize = 2;
        while (i < offset_u) {
            result[idx + i] = '0';
            i += 1;
        }
        writeMantissaLong(v.mantissa, result, idx + len_u + offset_u);
        return idx + len_u + offset_u;
    } else if (length == 1) {
        // 1e+30
        result[idx] = '0' + @as(u8, @truncate(v.mantissa));
        result[idx + 1] = 'e';
        return idx + 2 + writeExponent3(kk - 1, result, idx + 2);
    } else {
        // 1234e30 -> 1.234e+33
        const len_u = @as(usize, @intCast(length));
        writeMantissaLong(v.mantissa, result, idx + len_u + 1);
        result[idx] = result[idx + 1];
        result[idx + 1] = '.';
        result[idx + len_u + 1] = 'e';
        return idx + len_u + 2 + writeExponent3(kk - 1, result, idx + len_u + 2);
    }
}

/// Print a finite `f32` into `result` (must have length >= 22) and return the number of bytes written.
///
/// Does not check for `NaN` or `Infinity`; use `Buffer.formatF32` for arbitrary floats.
pub fn format32(f: f32, result: []u8): usize {
    std.debug.assert(result.len >= 22);

    const bits: u32 = @as(u32, @bitCast(f));
    const sign = ((bits >> 31) & 1) != 0;
    const ieee_mantissa: u32 = bits & ((@as(u32, 1) << 23) - 1);
    const ieee_exponent: u32 = (bits >> 23) & ((@as(u32, 1) << 8) - 1);

    if (ieee_exponent == 0 and ieee_mantissa == 0) {
        result[0] = '0';
        return 1;
    }

    let idx: usize = 0;
    if (sign) {
        result[0] = '-';
        idx = 1;
    }

    const v = f2d(ieee_mantissa, ieee_exponent);
    const length: i64 = @as(i64, @intCast(decimalLength9(v.mantissa)));
    const k: i64 = @as(i64, @intCast(v.exponent));
    const kk: i64 = length + k;
    std.debug.assert(k >= -45);

    if (0 <= k and kk <= 21) {
        const len_u = @as(usize, @intCast(length));
        const kk_u = @as(usize, @intCast(kk));
        writeMantissa(v.mantissa, result, idx + len_u);
        let i: usize = len_u;
        while (i < kk_u) {
            result[idx + i] = '0';
            i += 1;
        }
        return idx + kk_u;
    } else if (0 < kk and kk <= 21) {
        const len_u = @as(usize, @intCast(length));
        const kk_u = @as(usize, @intCast(kk));
        writeMantissa(v.mantissa, result, idx + len_u + 1);
        let i: usize = 0;
        while (i < kk_u) {
            result[idx + i] = result[idx + 1 + i];
            i += 1;
        }
        result[idx + kk_u] = '.';
        return idx + len_u + 1;
    } else if (-6 < kk and kk <= 0) {
        const len_u = @as(usize, @intCast(length));
        result[idx] = '0';
        result[idx + 1] = '.';
        const offset_u = @as(usize, @intCast(2 - kk));
        let i: usize = 2;
        while (i < offset_u) {
            result[idx + i] = '0';
            i += 1;
        }
        writeMantissa(v.mantissa, result, idx + len_u + offset_u);
        return idx + len_u + offset_u;
    } else if (length == 1) {
        result[idx] = '0' + @as(u8, @truncate(v.mantissa));
        result[idx + 1] = 'e';
        return idx + 2 + writeExponent2(kk - 1, result, idx + 2);
    } else {
        const len_u = @as(usize, @intCast(length));
        writeMantissa(v.mantissa, result, idx + len_u + 1);
        result[idx] = result[idx + 1];
        result[idx + 1] = '.';
        result[idx + len_u + 1] = 'e';
        return idx + len_u + 2 + writeExponent2(kk - 1, result, idx + len_u + 2);
    }
}
