// ECMAScript `Number.prototype.toFixed(fractionDigits)` formatting for `f64`.
// Ported 1:1 from `ryu-js@1.0.4/src/pretty/to_fixed/mod.rs`.

const std = @import("std");
import { decimalLength9, log10Pow2 } from "./common.cp";
import { DOUBLE_BIAS, DOUBLE_EXPONENT_BITS, DOUBLE_MANTISSA_BITS } from "./d2s.cp";
import { DIGIT_TABLE } from "./digit_table.cp";
import { format64 } from "./pretty.cp";
import {
    ADDITIONAL_BITS_2,
    MIN_BLOCK_2,
    POW10_OFFSET,
    POW10_OFFSET_2,
    POW10_SPLIT,
    POW10_SPLIT_2,
} from "./d2fixed_full_table.cp";

/// Max bytes required for `toFixed` representation of an `f64` value:
/// - 1 byte for sign (`-`)
/// - 22 bytes for whole part (`< 1e21`)
/// - 1 byte for dot (`.`)
/// - 108 (`9 * 12`) bytes for fraction part (`fraction_digits <= 100`)
/// Total: `132` bytes.
pub const MAX_BUFFER_SIZE: usize = 132;

/// Bounds-checked byte cursor over an output formatting buffer.
pub struct Cursor {
    buffer: []u8,
    pos: usize,

    /// Construct a `Cursor` at offset 0 of `buf`.
    pub static fn new(buf: []u8): Cursor {
        return Cursor {
            buffer: buf,
            pos: 0,
        };
    }

    /// Return the number of bytes written so far.
    pub fn index(): usize {
        return _.pos;
    }

    /// Append a single byte `c`.
    pub fn appendByte(*_, c: u8) {
        std.debug.assert(_.pos < _.buffer.len);
        _.buffer[_.pos] = c;
        _.pos += 1;
    }

    /// Append `count` copies of byte `c`.
    pub fn appendBytes(*_, c: u8, count: usize) {
        std.debug.assert(_.pos + count <= _.buffer.len);
        let i: usize = 0;
        while (i < count) {
            _.buffer[_.pos + i] = c;
            i += 1;
        }
        _.pos += count;
    }

    /// Convert `initial_digits` to decimal and write the last 9 digits (zero-padded on the left).
    pub fn appendNineDigits(*_, initial_digits: u32) {
        std.debug.assert(_.pos + 9 <= _.buffer.len);
        let digits = initial_digits;
        if (digits == 0) {
            _.appendBytes('0', 9);
            return;
        }
        const base = _.pos;
        const offsets: [2]usize = [0, 4];
        let idx: usize = 0;
        while (idx < 2) {
            const off = offsets[idx];
            const c = digits % 10000;
            digits /= 10000;
            const c0 = @as(usize, @intCast((c % 100) << 1));
            const c1 = @as(usize, @intCast((c / 100) << 1));
            _.buffer[base + 7 - off] = DIGIT_TABLE[c0];
            _.buffer[base + 8 - off] = DIGIT_TABLE[c0 + 1];
            _.buffer[base + 5 - off] = DIGIT_TABLE[c1];
            _.buffer[base + 6 - off] = DIGIT_TABLE[c1 + 1];
            idx += 1;
        }
        _.buffer[base] = '0' + @as(u8, @truncate(digits));
        _.pos += 9;
    }

    /// Convert `initial_digits` to decimal without leading zeros and append to buffer.
    pub fn appendNDigits(*_, initial_digits: u32) {
        let digits = initial_digits;
        const olength: usize = @as(usize, @intCast(decimalLength9(digits)));
        std.debug.assert(_.pos + olength <= _.buffer.len);
        const base = _.pos;
        let i: usize = 0;
        while (digits >= 10000) {
            const c = digits % 10000;
            digits /= 10000;
            const c0 = @as(usize, @intCast((c % 100) << 1));
            const c1 = @as(usize, @intCast((c / 100) << 1));
            _.buffer[base + olength - i - 2] = DIGIT_TABLE[c0];
            _.buffer[base + olength - i - 1] = DIGIT_TABLE[c0 + 1];
            _.buffer[base + olength - i - 4] = DIGIT_TABLE[c1];
            _.buffer[base + olength - i - 3] = DIGIT_TABLE[c1 + 1];
            i += 4;
        }
        if (digits >= 100) {
            const c = @as(usize, @intCast((digits % 100) << 1));
            digits /= 100;
            _.buffer[base + olength - i - 2] = DIGIT_TABLE[c];
            _.buffer[base + olength - i - 1] = DIGIT_TABLE[c + 1];
            i += 2;
        }
        if (digits >= 10) {
            const c = @as(usize, @intCast(digits << 1));
            _.buffer[base + olength - i - 2] = DIGIT_TABLE[c];
            _.buffer[base + olength - i - 1] = DIGIT_TABLE[c + 1];
        } else {
            _.buffer[base] = '0' + @as(u8, @truncate(digits));
        }
        _.pos += olength;
    }

    /// Convert `initial_digits` to decimal and write the last `count` digits.
    pub fn appendCDigits(*_, count: u32, initial_digits: u32) {
        const count_u = @as(usize, @intCast(count));
        std.debug.assert(_.pos + count_u <= _.buffer.len);
        let digits = initial_digits;
        const base = _.pos;
        let i: usize = 0;
        while (i + 1 < count_u) {
            const c = @as(usize, @intCast((digits % 100) << 1));
            digits /= 100;
            _.buffer[base + count_u - i - 2] = DIGIT_TABLE[c];
            _.buffer[base + count_u - i - 1] = DIGIT_TABLE[c + 1];
            i += 2;
        }
        if (i < count_u) {
            _.buffer[base + count_u - i - 1] = '0' + @as(u8, @truncate(digits % 10));
        }
        _.pos += count_u;
    }

    /// Read byte at index `i`.
    pub fn get(i: usize): u8 {
        std.debug.assert(i < _.buffer.len);
        return _.buffer[i];
    }

    /// Write byte `c` at index `i`.
    pub fn set(*_, i: usize, c: u8) {
        std.debug.assert(i < _.buffer.len);
        _.buffer[i] = c;
    }
}

const MAX_EXPONENT: u32 = 0b100_0100_0100; // 1092
const MIN_EXPONENT: u16 = 0b010_1001_0011; // 659
const MAX_E2: i32 = @as(i32, @intCast(MAX_EXPONENT)) - DOUBLE_BIAS - @as(i32, @intCast(DOUBLE_MANTISSA_BITS));
const MIN_E2: i32 = @as(i32, @intCast(MIN_EXPONENT)) - DOUBLE_BIAS - @as(i32, @intCast(DOUBLE_MANTISSA_BITS));
const MAX_POW10_SPLIT_2_INX: i32 = @divTrunc(-MIN_E2, 16);
const POW10_ADDITIONAL_BITS: u32 = 120;

fn indexForExponent(e: u32): u32 {
    std.debug.assert(e <= @as(u32, @intCast(MAX_E2)));
    const res = (e + 15) / 16;
    std.debug.assert(res <= 2);
    return res;
}

fn pow10BitsForIndex(idx: u32): u32 {
    return 16 * idx + POW10_ADDITIONAL_BITS;
}

fn lengthForIndex(idx: u32): u32 {
    return (log10Pow2(16 * @as(i32, @intCast(idx))) + 1 + 16 + 8) / 9;
}

struct Umul256Result {
    pub hi: u128,
    pub lo: u128,
}

fn umul256(a: u128, b_hi: u64, b_lo: u64): Umul256Result {
    const a_lo: u64 = @as(u64, @truncate(a));
    const a_hi: u64 = @as(u64, @truncate(a >> 64));

    const b00: u128 = @as(u128, a_lo) * @as(u128, b_lo);
    const b01: u128 = @as(u128, a_lo) * @as(u128, b_hi);
    const b10: u128 = @as(u128, a_hi) * @as(u128, b_lo);
    const b11: u128 = @as(u128, a_hi) * @as(u128, b_hi);

    const b00_lo: u64 = @as(u64, @truncate(b00));
    const b00_hi: u64 = @as(u64, @truncate(b00 >> 64));

    const mid1: u128 = b10 + @as(u128, b00_hi);
    const mid1_lo: u64 = @as(u64, @truncate(mid1));
    const mid1_hi: u64 = @as(u64, @truncate(mid1 >> 64));

    const mid2: u128 = b01 + @as(u128, mid1_lo);
    const mid2_lo: u64 = @as(u64, @truncate(mid2));
    const mid2_hi: u64 = @as(u64, @truncate(mid2 >> 64));

    const p_hi: u128 = b11 + @as(u128, mid1_hi) + @as(u128, mid2_hi);
    const p_lo: u128 = (@as(u128, mid2_lo) << 64) | @as(u128, b00_lo);
    return Umul256Result { hi: p_hi, lo: p_lo };
}

fn umul256Hi(a: u128, b_hi: u64, b_lo: u64): u128 {
    return umul256(a, b_hi, b_lo).hi;
}

fn uint128Mod1e9(v: u128): u32 {
    const multiplied: u64 = @as(u64, @truncate(umul256Hi(v, 0x89705F4136B4A597, 0x31680A88F8953031)));
    const shifted: u32 = @as(u32, @truncate(multiplied >> 29));
    return @as(u32, @truncate(v)) -% (1000000000 *% shifted);
}

fn mulShiftMod1e9(m: u64, mul: [3]u64, j: i32): u32 {
    const b0: u128 = @as(u128, m) * @as(u128, mul[0]);
    const b1: u128 = @as(u128, m) * @as(u128, mul[1]);
    const b2: u128 = @as(u128, m) * @as(u128, mul[2]);
    std.debug.assert(j >= 128 and j <= 180);
    const mid: u128 = b1 + @as(u128, @as(u64, @truncate(b0 >> 64)));
    const s1: u128 = b2 + @as(u128, @as(u64, @truncate(mid >> 64)));
    const sh: u7 = @as(u7, @intCast(j - 128));
    return uint128Mod1e9(s1 >> sh);
}

/// Print a finite `f64` into `out_buf` (must have length >= `MAX_BUFFER_SIZE` = 132)
/// using ECMAScript `Number.prototype.toFixed(fraction_digits)` notation (`0 <= fraction_digits <= 100`).
///
/// Returns the number of bytes written.
pub fn format64ToFixed(f: f64, fraction_digits: u8, out_buf: []u8): usize {
    std.debug.assert(fraction_digits <= 100);
    std.debug.assert(out_buf.len >= MAX_BUFFER_SIZE);

    // If |f| >= 1e21, ECMAScript toFixed falls back to Number::toString (`format64`).
    const f_abs = if (f < 0.0) -f else f;
    if (f_abs >= 1e21) {
        return format64(f, out_buf);
    }

    let cursor = Cursor.new(out_buf);
    const bits: u64 = @as(u64, @bitCast(f));
    const sign = ((bits >> 63) & 1) != 0;
    const ieee_mantissa: u64 = bits & ((@as(u64, 1) << 52) - 1);
    const ieee_exponent: u32 = @as(u32, @truncate(bits >> 52)) & ((@as(u32, 1) << 11) - 1);

    // Special case: +0.0 and -0.0 format identically as "0" or "0.000...".
    if (ieee_exponent == 0 and ieee_mantissa == 0) {
        cursor.appendByte('0');
        if (fraction_digits == 0) {
            return cursor.index();
        }
        cursor.appendByte('.');
        cursor.appendBytes('0', @as(usize, @intCast(fraction_digits)));
        return cursor.index();
    }

    std.debug.assert(ieee_exponent <= MAX_EXPONENT);

    if (sign) {
        cursor.appendByte('-');
    }

    let e2: i32 = 0;
    let m2: u64 = 0;
    if (ieee_exponent == 0) {
        e2 = 1 - DOUBLE_BIAS - @as(i32, @intCast(DOUBLE_MANTISSA_BITS));
        m2 = ieee_mantissa;
    } else {
        e2 = @as(i32, @intCast(ieee_exponent)) - DOUBLE_BIAS - @as(i32, @intCast(DOUBLE_MANTISSA_BITS));
        m2 = (@as(u64, 1) << 52) | ieee_mantissa;
    }
    std.debug.assert(e2 <= MAX_E2);

    let nonzero = false;

    // Write the integral part.
    if (e2 >= -@as(i32, @intCast(DOUBLE_MANTISSA_BITS))) {
        const idx: u32 = if (e2 < 0) 0 else indexForExponent(@as(u32, @intCast(e2)));
        const p10bits = pow10BitsForIndex(idx);
        const block_len: usize = @as(usize, @intCast(lengthForIndex(idx)));

        let i: usize = block_len;
        while (i > 0) {
            i -= 1;
            const j: i32 = @as(i32, @intCast(p10bits)) - e2;
            const split_idx: usize = @as(usize, @intCast(POW10_OFFSET[@as(usize, @intCast(idx))]));
            const mul = POW10_SPLIT[split_idx + i];
            const digits = mulShiftMod1e9(m2 << 8, mul, j + 8);
            if (nonzero) {
                cursor.appendNineDigits(digits);
            } else if (digits != 0) {
                cursor.appendNDigits(digits);
                nonzero = true;
            }
        }
    }

    if (!nonzero) {
        cursor.appendByte('0');
    }

    if (fraction_digits != 0) {
        cursor.appendByte('.');
    }

    if (e2 >= 0) {
        cursor.appendBytes('0', @as(usize, @intCast(fraction_digits)));
        return cursor.index();
    }

    // Write the fractional part.
    const frac_u32: u32 = @as(u32, @intCast(fraction_digits));
    const raw_idx: i32 = @divTrunc(-e2, 16);
    const clamped_idx: i32 = if (raw_idx < MAX_POW10_SPLIT_2_INX) raw_idx else MAX_POW10_SPLIT_2_INX;
    const idx_u: usize = @as(usize, @intCast(clamped_idx));
    const min_block: u32 = @as(u32, @intCast(MIN_BLOCK_2[idx_u]));
    const blocks: u32 = frac_u32 / 9 + 1;

    if (blocks <= min_block) {
        cursor.appendBytes('0', @as(usize, @intCast(fraction_digits)));
        return cursor.index();
    }

    std.debug.assert(idx_u <= 25);

    let round_up = false;
    cursor.appendBytes('0', 9 * @as(usize, @intCast(min_block)));

    let blk: u32 = min_block;
    while (blk < blocks) {
        const p_i64: i64 = @as(i64, @intCast(POW10_OFFSET_2[idx_u])) + @as(i64, @intCast(blk)) - @as(i64, @intCast(min_block));
        std.debug.assert(p_i64 >= 0);
        const p_u: usize = @as(usize, @intCast(p_i64));

        if (p_u >= @as(usize, @intCast(POW10_OFFSET_2[idx_u + 1]))) {
            const fill = @as(usize, @intCast(frac_u32)) - 9 * @as(usize, @intCast(blk));
            cursor.appendBytes('0', fill);
            break;
        }

        std.debug.assert(p_u <= 480);
        const j_i32: i32 = @as(i32, @intCast(ADDITIONAL_BITS_2)) + (-e2 - 16 * @as(i32, @intCast(idx_u)));
        let digits: u32 = mulShiftMod1e9(m2 << 8, POW10_SPLIT_2[p_u], j_i32 + 8);

        if (blk < blocks - 1) {
            cursor.appendNineDigits(digits);
        } else {
            const maximum: u32 = frac_u32 - 9 * blk;
            let last_digit: u32 = 0;
            let k_iter: u32 = 0;
            const drop_count: u32 = 9 - maximum;
            while (k_iter < drop_count) {
                last_digit = digits % 10;
                digits /= 10;
                k_iter += 1;
            }
            round_up = last_digit >= 5;
            if (maximum != 0) {
                cursor.appendCDigits(maximum, digits);
            }
            break;
        }
        blk += 1;
    }

    // Propagate rounding carry if needed.
    if (round_up) {
        let round_index = cursor.index();
        let dot_index: usize = 0;
        while (true) {
            if (round_index == 0 or cursor.get(round_index - 1) == '-') {
                cursor.set(round_index, '1');
                if (dot_index > 0) {
                    cursor.set(dot_index, '0');
                    cursor.set(dot_index + 1, '.');
                }
                cursor.appendByte('0');
                break;
            }
            round_index -= 1;
            const c = cursor.get(round_index);
            if (c == '.') {
                dot_index = round_index;
                continue;
            } else if (c == '9') {
                cursor.set(round_index, '0');
                continue;
            }
            cursor.set(round_index, c + 1);
            break;
        }
    }

    return cursor.index();
}
