// Arbitrary-precision base-10 decimal representation for exact fallback rounding.
// Ported 1:1 from crates.io/fast-float2@0.2.4 src/decimal.rs.

import {
    is8Digits,
    readU64Le,
    writeU64Le,
    checkFirst,
    checkFirst2,
    advanceSlice,
    skipChars,
} from "./common.cp";

pub const DECIMAL_MAX_DIGITS: usize = 768;
pub const DECIMAL_MAX_DIGITS_WITHOUT_OVERFLOW: usize = 19;
pub const DECIMAL_POINT_RANGE: i32 = 2047;

/// Arbitrary-precision decimal significand up to 768 digits with sticky truncation flag.
pub struct Decimal {
    pub num_digits: usize,
    pub decimal_point: i32,
    pub negative: bool,
    pub truncated: bool,
    pub digits: [768]u8,

    pub static fn init(): Decimal {
        return Decimal {
            num_digits: 0,
            decimal_point: 0,
            negative: false,
            truncated: false,
            digits: [0; 768],
        };
    }

    pub fn tryAddDigit(*_, digit: u8) {
        if (_.num_digits < DECIMAL_MAX_DIGITS) {
            _.digits[_.num_digits] = digit;
        }
        _.num_digits += 1;
    }

    pub fn trim(*_) {
        while (_.num_digits != 0 && _.digits[_.num_digits - 1] == 0) {
            _.num_digits -= 1;
        }
    }

    pub fn eql(other: Decimal): bool {
        if (_.num_digits != other.num_digits
            || _.decimal_point != other.decimal_point
            || _.negative != other.negative
            || _.truncated != other.truncated)
        {
            return false;
        }
        for (i of 0..DECIMAL_MAX_DIGITS) {
            if (_.digits[i] != other.digits[i]) {
                return false;
            }
        }
        return true;
    }

    /// Round decimal value to nearest integer (round-half-to-even).
    pub fn round(): u64 {
        if (_.num_digits == 0 || _.decimal_point < 0) {
            return 0;
        } else if (_.decimal_point > 18) {
            return 0xFFFF_FFFF_FFFF_FFFF;
        }

        const dp: usize = @intCast(_.decimal_point);
        let n: u64 = 0;
        for (i of 0..dp) {
            n *= 10;
            if (i < _.num_digits) {
                n += @as(u64, _.digits[i]);
            }
        }

        let round_up: bool = false;
        if (dp < _.num_digits) {
            round_up = _.digits[dp] >= 5;
            if (_.digits[dp] == 5 && dp + 1 == _.num_digits) {
                round_up = _.truncated || (dp != 0 && (1 & _.digits[dp - 1]) != 0);
            }
        }
        if (round_up) {
            n += 1;
        }
        return n;
    }

    /// Multiply decimal significand by 2^shift in-place.
    pub fn leftShift(*_, shift: usize) {
        if (_.num_digits == 0) {
            return;
        }
        const num_new_digits = numberOfDigitsDecimalLeftShift(_.*, shift);
        let read_index: usize = _.num_digits;
        let write_index: usize = _.num_digits + num_new_digits;
        let n: u64 = 0;
        const shift_u6: u6 = @intCast(shift);

        while (read_index != 0) {
            read_index -= 1;
            write_index -= 1;
            n += @as(u64, _.digits[read_index]) << shift_u6;
            const quotient = n / 10;
            const remainder = n - (10 * quotient);
            if (write_index < DECIMAL_MAX_DIGITS) {
                _.digits[write_index] = @truncate(remainder);
            } else if (remainder > 0) {
                _.truncated = true;
            }
            n = quotient;
        }

        while (n > 0) {
            write_index -= 1;
            const quotient = n / 10;
            const remainder = n - (10 * quotient);
            if (write_index < DECIMAL_MAX_DIGITS) {
                _.digits[write_index] = @truncate(remainder);
            } else if (remainder > 0) {
                _.truncated = true;
            }
            n = quotient;
        }

        _.num_digits += num_new_digits;
        if (_.num_digits > DECIMAL_MAX_DIGITS) {
            _.num_digits = DECIMAL_MAX_DIGITS;
        }
        _.decimal_point += @as(i32, @intCast(num_new_digits));
        _.trim();
    }

    /// Divide decimal significand by 2^shift in-place.
    pub fn rightShift(*_, shift: usize) {
        let read_index: usize = 0;
        let write_index: usize = 0;
        let n: u64 = 0;
        const shift_u6: u6 = @intCast(shift);

        while ((n >> shift_u6) == 0) {
            if (read_index < _.num_digits) {
                n = (10 * n) + @as(u64, _.digits[read_index]);
                read_index += 1;
            } else if (n == 0) {
                return;
            } else {
                while ((n >> shift_u6) == 0) {
                    n *= 10;
                    read_index += 1;
                }
                break;
            }
        }

        _.decimal_point -= @as(i32, @intCast(read_index)) - 1;
        if (_.decimal_point < -DECIMAL_POINT_RANGE) {
            _.num_digits = 0;
            _.decimal_point = 0;
            _.negative = false;
            _.truncated = false;
            return;
        }

        const mask: u64 = (@as(u64, 1) << shift_u6) - 1;
        while (read_index < _.num_digits) {
            const new_digit: u8 = @truncate(n >> shift_u6);
            n = (10 * (n & mask)) + @as(u64, _.digits[read_index]);
            read_index += 1;
            _.digits[write_index] = new_digit;
            write_index += 1;
        }

        while (n > 0) {
            const new_digit: u8 = @truncate(n >> shift_u6);
            n = 10 * (n & mask);
            if (write_index < DECIMAL_MAX_DIGITS) {
                _.digits[write_index] = new_digit;
                write_index += 1;
            } else if (new_digit > 0) {
                _.truncated = true;
            }
        }

        _.num_digits = write_index;
        _.trim();
    }
}

/// Parse an ASCII decimal number into an exact `Decimal` representation.
pub fn parseDecimal(s_in: []const u8): Decimal {
    let s: []const u8 = s_in;
    let d = Decimal.init();
    if (s.len == 0) {
        return d;
    }

    const start = s;
    const c = s[0];
    d.negative = (c == '-');
    if (c == '-' || c == '+') {
        s = advanceSlice(s, 1);
    }

    s = skipChars(s, '0');
    while (s.len > 0) {
        const digit = s[0] -% '0';
        if (digit < 10) {
            d.tryAddDigit(digit);
            s = advanceSlice(s, 1);
        } else {
            break;
        }
    }

    if (checkFirst(s, '.')) {
        s = advanceSlice(s, 1);
        const first = s;
        if (d.num_digits == 0) {
            s = skipChars(s, '0');
        }
        while (s.len >= 8 && d.num_digits + 8 < DECIMAL_MAX_DIGITS) {
            const v = readU64Le(s);
            if (!is8Digits(v)) {
                break;
            }
            writeU64Le(d.digits[d.num_digits .. d.num_digits + 8], v -% 0x3030_3030_3030_3030);
            d.num_digits += 8;
            s = advanceSlice(s, 8);
        }
        while (s.len > 0) {
            const digit = s[0] -% '0';
            if (digit < 10) {
                d.tryAddDigit(digit);
                s = advanceSlice(s, 1);
            } else {
                break;
            }
        }
        d.decimal_point = @as(i32, @intCast(s.len)) - @as(i32, @intCast(first.len));
    }

    if (d.num_digits != 0) {
        let n_trailing_zeros: usize = 0;
        let scan_len: usize = start.len - s.len;
        while (scan_len > 0) {
            scan_len -= 1;
            const ch = start[scan_len];
            if (ch == '0') {
                n_trailing_zeros += 1;
            } else if (ch != '.') {
                break;
            }
        }
        d.decimal_point += @as(i32, @intCast(n_trailing_zeros));
        d.num_digits -= n_trailing_zeros;
        d.decimal_point += @as(i32, @intCast(d.num_digits));
        if (d.num_digits > DECIMAL_MAX_DIGITS) {
            d.truncated = true;
            d.num_digits = DECIMAL_MAX_DIGITS;
        }
    }

    if (checkFirst2(s, 'e', 'E')) {
        s = advanceSlice(s, 1);
        let neg_exp: bool = false;
        if (checkFirst(s, '-')) {
            neg_exp = true;
            s = advanceSlice(s, 1);
        } else if (checkFirst(s, '+')) {
            s = advanceSlice(s, 1);
        }
        let exp_num: i32 = 0;
        while (s.len > 0) {
            const digit = s[0] -% '0';
            if (digit < 10) {
                if (exp_num < 0x10000) {
                    exp_num = 10 * exp_num + @as(i32, digit);
                }
                s = advanceSlice(s, 1);
            } else {
                break;
            }
        }
        d.decimal_point += if (neg_exp) -exp_num else exp_num;
    }

    let z: usize = d.num_digits;
    while (z < DECIMAL_MAX_DIGITS_WITHOUT_OVERFLOW) {
        d.digits[z] = 0;
        z += 1;
    }

    return d;
}

const LEFT_SHIFT_TABLE: [65]u16 = [
    0x0000, 0x0800, 0x0801, 0x0803, 0x1006, 0x1009, 0x100D, 0x1812, 0x1817, 0x181D, 0x2024,
    0x202B, 0x2033, 0x203C, 0x2846, 0x2850, 0x285B, 0x3067, 0x3073, 0x3080, 0x388E, 0x389C,
    0x38AB, 0x38BB, 0x40CC, 0x40DD, 0x40EF, 0x4902, 0x4915, 0x4929, 0x513E, 0x5153, 0x5169,
    0x5180, 0x5998, 0x59B0, 0x59C9, 0x61E3, 0x61FD, 0x6218, 0x6A34, 0x6A50, 0x6A6D, 0x6A8B,
    0x72AA, 0x72C9, 0x72E9, 0x7B0A, 0x7B2B, 0x7B4D, 0x8370, 0x8393, 0x83B7, 0x83DC, 0x8C02,
    0x8C28, 0x8C4F, 0x9477, 0x949F, 0x94C8, 0x9CF2, 0x051C, 0x051C, 0x051C, 0x051C,
];

const LEFT_SHIFT_TABLE_POW5: [0x051C]u8 = [
    5, 2, 5, 1, 2, 5, 6, 2, 5, 3, 1, 2, 5, 1, 5, 6, 2, 5, 7, 8, 1, 2, 5, 3, 9, 0, 6, 2, 5, 1,
    9, 5, 3, 1, 2, 5, 9, 7, 6, 5, 6, 2, 5, 4, 8, 8, 2, 8, 1, 2, 5, 2, 4, 4, 1, 4, 0, 6, 2, 5,
    1, 2, 2, 0, 7, 0, 3, 1, 2, 5, 6, 1, 0, 3, 5, 1, 5, 6, 2, 5, 3, 0, 5, 1, 7, 5, 7, 8, 1, 2,
    5, 1, 5, 2, 5, 8, 7, 8, 9, 0, 6, 2, 5, 7, 6, 2, 9, 3, 9, 4, 5, 3, 1, 2, 5, 3, 8, 1, 4, 6,
    9, 7, 2, 6, 5, 6, 2, 5, 1, 9, 0, 7, 3, 4, 8, 6, 3, 2, 8, 1, 2, 5, 9, 5, 3, 6, 7, 4, 3, 1,
    6, 4, 0, 6, 2, 5, 4, 7, 6, 8, 3, 7, 1, 5, 8, 2, 0, 3, 1, 2, 5, 2, 3, 8, 4, 1, 8, 5, 7, 9,
    1, 0, 1, 5, 6, 2, 5, 1, 1, 9, 2, 0, 9, 2, 8, 9, 5, 5, 0, 7, 8, 1, 2, 5, 5, 9, 6, 0, 4, 6,
    4, 4, 7, 7, 5, 3, 9, 0, 6, 2, 5, 2, 9, 8, 0, 2, 3, 2, 2, 3, 8, 7, 6, 9, 5, 3, 1, 2, 5, 1,
    4, 9, 0, 1, 1, 6, 1, 1, 9, 3, 8, 4, 7, 6, 5, 6, 2, 5, 7, 4, 5, 0, 5, 8, 0, 5, 9, 6, 9, 2,
    3, 8, 2, 8, 1, 2, 5, 3, 7, 2, 5, 2, 9, 0, 2, 9, 8, 4, 6, 1, 9, 1, 4, 0, 6, 2, 5, 1, 8, 6,
    2, 6, 4, 5, 1, 4, 9, 2, 3, 0, 9, 5, 7, 0, 3, 1, 2, 5, 9, 3, 1, 3, 2, 2, 5, 7, 4, 6, 1, 5,
    4, 7, 8, 5, 1, 5, 6, 2, 5, 4, 6, 5, 6, 6, 1, 2, 8, 7, 3, 0, 7, 7, 3, 9, 2, 5, 7, 8, 1, 2,
    5, 2, 3, 2, 8, 3, 0, 6, 4, 3, 6, 5, 3, 8, 6, 9, 6, 2, 8, 9, 0, 6, 2, 5, 1, 1, 6, 4, 1, 5,
    3, 2, 1, 8, 2, 6, 9, 3, 4, 8, 1, 4, 4, 5, 3, 1, 2, 5, 5, 8, 2, 0, 7, 6, 6, 0, 9, 1, 3, 4,
    6, 7, 4, 0, 7, 2, 2, 6, 5, 6, 2, 5, 2, 9, 1, 0, 3, 8, 3, 0, 4, 5, 6, 7, 3, 3, 7, 0, 3, 6,
    1, 3, 2, 8, 1, 2, 5, 1, 4, 5, 5, 1, 9, 1, 5, 2, 2, 8, 3, 6, 6, 8, 5, 1, 8, 0, 6, 6, 4, 0,
    6, 2, 5, 7, 2, 7, 5, 9, 5, 7, 6, 1, 4, 1, 8, 3, 4, 2, 5, 9, 0, 3, 3, 2, 0, 3, 1, 2, 5, 3,
    6, 3, 7, 9, 7, 8, 8, 0, 7, 0, 9, 1, 7, 1, 2, 9, 5, 1, 6, 6, 0, 1, 5, 6, 2, 5, 1, 8, 1, 8,
    9, 8, 9, 4, 0, 3, 5, 4, 5, 8, 5, 6, 4, 7, 5, 8, 3, 0, 0, 7, 8, 1, 2, 5, 9, 0, 9, 4, 9, 4,
    7, 0, 1, 7, 7, 2, 9, 2, 8, 2, 3, 7, 9, 1, 5, 0, 3, 9, 0, 6, 2, 5, 4, 5, 4, 7, 4, 7, 3, 5,
    0, 8, 8, 6, 4, 6, 4, 1, 1, 8, 9, 5, 7, 5, 1, 9, 5, 3, 1, 2, 5, 2, 2, 7, 3, 7, 3, 6, 7, 5,
    4, 4, 3, 2, 3, 2, 0, 5, 9, 4, 7, 8, 7, 5, 9, 7, 6, 5, 6, 2, 5, 1, 1, 3, 6, 8, 6, 8, 3, 7,
    7, 2, 1, 6, 1, 6, 0, 2, 9, 7, 3, 9, 3, 7, 9, 8, 8, 2, 8, 1, 2, 5, 5, 6, 8, 4, 3, 4, 1, 8,
    8, 6, 0, 8, 0, 8, 0, 1, 4, 8, 6, 9, 6, 8, 9, 9, 4, 1, 4, 0, 6, 2, 5, 2, 8, 4, 2, 1, 7, 0,
    9, 4, 3, 0, 4, 0, 4, 0, 0, 7, 4, 3, 4, 8, 4, 4, 9, 7, 0, 7, 0, 3, 1, 2, 5, 1, 4, 2, 1, 0,
    8, 5, 4, 7, 1, 5, 2, 0, 2, 0, 0, 3, 7, 1, 7, 4, 2, 2, 4, 8, 5, 3, 5, 1, 5, 6, 2, 5, 7, 1,
    0, 5, 4, 2, 7, 3, 5, 7, 6, 0, 1, 0, 0, 1, 8, 5, 8, 7, 1, 1, 2, 4, 2, 6, 7, 5, 7, 8, 1, 2,
    5, 3, 5, 5, 2, 7, 1, 3, 6, 7, 8, 8, 0, 0, 5, 0, 0, 9, 2, 9, 3, 5, 5, 6, 2, 1, 3, 3, 7, 8,
    9, 0, 6, 2, 5, 1, 7, 7, 6, 3, 5, 6, 8, 3, 9, 4, 0, 0, 2, 5, 0, 4, 6, 4, 6, 7, 7, 8, 1, 0,
    6, 6, 8, 9, 4, 5, 3, 1, 2, 5, 8, 8, 8, 1, 7, 8, 4, 1, 9, 7, 0, 0, 1, 2, 5, 2, 3, 2, 3, 3,
    8, 9, 0, 5, 3, 3, 4, 4, 7, 2, 6, 5, 6, 2, 5, 4, 4, 4, 0, 8, 9, 2, 0, 9, 8, 5, 0, 0, 6, 2,
    6, 1, 6, 1, 6, 9, 4, 5, 2, 6, 6, 7, 2, 3, 6, 3, 2, 8, 1, 2, 5, 2, 2, 2, 0, 4, 4, 6, 0, 4,
    9, 2, 5, 0, 3, 1, 3, 0, 8, 0, 8, 4, 7, 2, 6, 3, 3, 3, 6, 1, 8, 1, 6, 4, 0, 6, 2, 5, 1, 1,
    1, 0, 2, 2, 3, 0, 2, 4, 6, 2, 5, 1, 5, 6, 5, 4, 0, 4, 2, 3, 6, 3, 1, 6, 6, 8, 0, 9, 0, 8,
    2, 0, 3, 1, 2, 5, 5, 5, 5, 1, 1, 1, 5, 1, 2, 3, 1, 2, 5, 7, 8, 2, 7, 0, 2, 1, 1, 8, 1, 5,
    8, 3, 4, 0, 4, 5, 4, 1, 0, 1, 5, 6, 2, 5, 2, 7, 7, 5, 5, 5, 7, 5, 6, 1, 5, 6, 2, 8, 9, 1,
    3, 5, 1, 0, 5, 9, 0, 7, 9, 1, 7, 0, 2, 2, 7, 0, 5, 0, 7, 8, 1, 2, 5, 1, 3, 8, 7, 7, 7, 8,
    7, 8, 0, 7, 8, 1, 4, 4, 5, 6, 7, 5, 5, 2, 9, 5, 3, 9, 5, 8, 5, 1, 1, 3, 5, 2, 5, 3, 9, 0,
    6, 2, 5, 6, 9, 3, 8, 8, 9, 3, 9, 0, 3, 9, 0, 7, 2, 2, 8, 3, 7, 7, 6, 4, 7, 6, 9, 7, 9, 2,
    5, 5, 6, 7, 6, 2, 6, 9, 5, 3, 1, 2, 5, 3, 4, 6, 9, 4, 4, 6, 9, 5, 1, 9, 5, 3, 6, 1, 4, 1,
    8, 8, 8, 2, 3, 8, 4, 8, 9, 6, 2, 7, 8, 3, 8, 1, 3, 4, 7, 6, 5, 6, 2, 5, 1, 7, 3, 4, 7, 2,
    3, 4, 7, 5, 9, 7, 6, 8, 0, 7, 0, 9, 4, 4, 1, 1, 9, 2, 4, 4, 8, 1, 3, 9, 1, 9, 0, 6, 7, 3,
    8, 2, 8, 1, 2, 5, 8, 6, 7, 3, 6, 1, 7, 3, 7, 9, 8, 8, 4, 0, 3, 5, 4, 7, 2, 0, 5, 9, 6, 2,
    2, 4, 0, 6, 9, 5, 9, 5, 3, 3, 6, 9, 1, 4, 0, 6, 2, 5,
];

fn numberOfDigitsDecimalLeftShift(d: Decimal, shift_in: usize): usize {
    const shift = shift_in & 63;
    const x_a = LEFT_SHIFT_TABLE[shift];
    const x_b = LEFT_SHIFT_TABLE[shift + 1];
    const num_new_digits: usize = @intCast(x_a >> 11);
    const pow5_a: usize = @intCast(0x7FF & x_a);
    const pow5_b: usize = @intCast(0x7FF & x_b);
    const count = pow5_b - pow5_a;

    let i: usize = 0;
    while (i < count) {
        const p5 = LEFT_SHIFT_TABLE_POW5[pow5_a + i];
        if (i >= d.num_digits) {
            return num_new_digits - 1;
        } else if (d.digits[i] == p5) {
            // continue comparing
        } else if (d.digits[i] < p5) {
            return num_new_digits - 1;
        } else {
            return num_new_digits;
        }
        i += 1;
    }
    return num_new_digits;
}
