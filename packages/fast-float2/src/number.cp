// Decimal number tokenization, SWAR 8-digit parsing, Clinger fast path, and Inf/NaN parsing.
// Ported 1:1 from crates.io/fast-float2@0.2.4 src/number.rs.

import { AsciiStr, is8Digits, eqIgnoreCase, advanceSlice } from "./common.cp";
import {
    FloatSpec,
    F32_SPEC,
    F64_SPEC,
    f32FromU64,
    f64FromU64,
    pow10FastPathF32,
    pow10FastPathF64,
    f32Infinity,
    f32NegInfinity,
    f32Nan,
    f32NegNan,
    f64Infinity,
    f64NegInfinity,
    f64Nan,
    f64NegNan,
} from "./float.cp";

const MIN_19DIGIT_INT: u64 = 100_0000_0000_0000_0000;

/// Exact integer powers of 10 from 10^0 to 10^15.
pub const INT_POW10: [16]u64 = [
    1,
    10,
    100,
    1000,
    10000,
    100000,
    1000000,
    10000000,
    100000000,
    1000000000,
    10000000000,
    100000000000,
    1000000000000,
    10000000000000,
    100000000000000,
    1000000000000000,
];

/// Parsed intermediate decimal number representation.
pub struct Number {
    pub exponent: i64,
    pub mantissa: u64,
    pub negative: bool,
    pub many_digits: bool,

    pub fn isFastPath(spec: FloatSpec): bool {
        return spec.min_exponent_fast_path <= _.exponent
            && _.exponent <= spec.max_exponent_disguised_fast_path
            && _.mantissa <= spec.max_mantissa_fast_path
            && !_.many_digits;
    }

    /// Attempt Clinger's fast path for f32 (including disguised fast path).
    pub fn tryFastPathF32(): f32? {
        if (!_.isFastPath(F32_SPEC)) {
            return null;
        }
        let value: f32 = 0.0;
        if (_.exponent <= F32_SPEC.max_exponent_fast_path) {
            const base = f32FromU64(_.mantissa);
            if (_.exponent < 0) {
                value = base / pow10FastPathF32(@intCast(-_.exponent));
            } else {
                value = base * pow10FastPathF32(@intCast(_.exponent));
            }
        } else {
            const shift: usize = @intCast(_.exponent - F32_SPEC.max_exponent_fast_path);
            const mul_res = @mulWithOverflow(_.mantissa, INT_POW10[shift]);
            if (mul_res[1] != 0) {
                return null;
            }
            const mant = mul_res[0];
            if (mant > F32_SPEC.max_mantissa_fast_path) {
                return null;
            }
            value = f32FromU64(mant) * pow10FastPathF32(@intCast(F32_SPEC.max_exponent_fast_path));
        }
        if (_.negative) {
            value = -value;
        }
        return value;
    }

    /// Attempt Clinger's fast path for f64 (including disguised fast path).
    pub fn tryFastPathF64(): f64? {
        if (!_.isFastPath(F64_SPEC)) {
            return null;
        }
        let value: f64 = 0.0;
        if (_.exponent <= F64_SPEC.max_exponent_fast_path) {
            const base = f64FromU64(_.mantissa);
            if (_.exponent < 0) {
                value = base / pow10FastPathF64(@intCast(-_.exponent));
            } else {
                value = base * pow10FastPathF64(@intCast(_.exponent));
            }
        } else {
            const shift: usize = @intCast(_.exponent - F64_SPEC.max_exponent_fast_path);
            const mul_res = @mulWithOverflow(_.mantissa, INT_POW10[shift]);
            if (mul_res[1] != 0) {
                return null;
            }
            const mant = mul_res[0];
            if (mant > F64_SPEC.max_mantissa_fast_path) {
                return null;
            }
            value = f64FromU64(mant) * pow10FastPathF64(@intCast(F64_SPEC.max_exponent_fast_path));
        }
        if (_.negative) {
            value = -value;
        }
        return value;
    }
}

/// Parsed `Number` along with the number of bytes consumed.
pub struct ParsedNumber {
    pub number: Number,
    pub consumed: usize,
}

/// Parsed special float (Inf/NaN) for f32 along with bytes consumed.
pub struct SpecialF32 {
    pub value: f32,
    pub consumed: usize,
}

/// Parsed special float (Inf/NaN) for f64 along with bytes consumed.
pub struct SpecialF64 {
    pub value: f64,
    pub consumed: usize,
}

/// SWAR conversion of 8 ASCII digits packed in a little-endian u64 into an integer.
pub fn parse8Digits(v_in: u64): u64 {
    const MASK: u64 = 0x0000_00FF_0000_00FF;
    const MUL1: u64 = 0x000F_4240_0000_0064;
    const MUL2: u64 = 0x0000_2710_0000_0001;
    let v: u64 = v_in -% 0x3030_3030_3030_3030;
    v = (v * 10) + (v >> 8);
    const v1: u64 = (v & MASK) *% MUL1;
    const v2: u64 = ((v >> 16) & MASK) *% MUL2;
    const res32: u32 = @truncate((v1 +% v2) >> 32);
    return @as(u64, res32);
}

fn tryParseDigits(s: *AsciiStr, x: *u64) {
    while (digit := s.tryReadDigit()) {
        x.* = (x.* *% 10) +% @as(u64, digit);
    }
}

fn tryParse19Digits(s: *AsciiStr, x: *u64) {
    while (x.* < MIN_19DIGIT_INT) {
        if (digit := s.tryReadDigit()) {
            x.* = (x.* * 10) + @as(u64, digit);
        } else {
            break;
        }
    }
}

fn tryParse8Digits(s: *AsciiStr, x: *u64) {
    if (v := s.tryReadU64()) {
        if (is8Digits(v)) {
            x.* = (x.* *% 1_0000_0000) +% parse8Digits(v);
            s.stepBy(8);
            if (v2 := s.tryReadU64()) {
                if (is8Digits(v2)) {
                    x.* = (x.* *% 1_0000_0000) +% parse8Digits(v2);
                    s.stepBy(8);
                }
            }
        }
    }
}

fn parseScientific(s: *AsciiStr): i64 {
    if (!s.firstIs2('e', 'E')) {
        return 0;
    }

    const start = s.*;
    s.step();
    let exp_num: i64 = 0;
    let neg_exp: bool = false;
    if (s.firstIs2('-', '+')) {
        neg_exp = s.firstIs('-');
        s.step();
    }
    if (s.firstIsDigit()) {
        while (digit := s.tryReadDigit()) {
            if (exp_num < 0x10000) {
                exp_num = 10 * exp_num + @as(i64, digit);
            }
        }
        return if (neg_exp) -exp_num else exp_num;
    } else {
        s.* = start;
        return 0;
    }
}

/// Tokenize an ASCII decimal number (sign, integer, optional fraction, optional exponent).
pub fn parseNumber(s_in: []const u8): ParsedNumber? {
    if (s_in.len == 0) {
        return null;
    }

    let s = AsciiStr.init(s_in);
    const start = s;

    let negative: bool = false;
    if (s.stepIf('-')) {
        negative = true;
        if (s.isEmpty()) {
            return null;
        }
    } else if (s.stepIf('+')) {
        if (s.isEmpty()) {
            return null;
        }
    }

    let mantissa: u64 = 0;
    const digits_start = s;
    tryParseDigits(&s, &mantissa);
    let n_digits: isize = @intCast(s.offsetFrom(digits_start));

    let n_after_dot: isize = 0;
    let exponent: i64 = 0;
    const int_end = s;
    if (s.stepIf('.')) {
        const before = s;
        tryParse8Digits(&s, &mantissa);
        tryParseDigits(&s, &mantissa);
        n_after_dot = @intCast(s.offsetFrom(before));
        exponent = -@as(i64, n_after_dot);
    }

    n_digits += n_after_dot;
    if (n_digits == 0) {
        return null;
    }

    const exp_number = parseScientific(&s);
    exponent += exp_number;

    const consumed: usize = s.offsetFrom(start);

    if (n_digits <= 19) {
        return ParsedNumber {
            number: Number {
                exponent: exponent,
                mantissa: mantissa,
                negative: negative,
                many_digits: false,
            },
            consumed: consumed,
        };
    }

    n_digits -= 19;
    let many_digits: bool = false;
    let p = digits_start;
    while (p.firstIs2('0', '.')) {
        const byte = p.firstUnchecked();
        const sub: isize = if (byte >= '0' - 1) @as(isize, byte - ('0' - 1)) else 0;
        n_digits -= sub;
        p.step();
    }

    if (n_digits > 0) {
        many_digits = true;
        mantissa = 0;
        let scan = digits_start;
        tryParse19Digits(&scan, &mantissa);
        if (mantissa >= MIN_19DIGIT_INT) {
            exponent = @as(i64, @intCast(int_end.pos)) - @as(i64, @intCast(scan.pos));
        } else {
            scan.step();
            const before = scan;
            tryParse19Digits(&scan, &mantissa);
            exponent = -@as(i64, @intCast(scan.offsetFrom(before)));
        }
        exponent += exp_number;
    }

    return ParsedNumber {
        number: Number {
            exponent: exponent,
            mantissa: mantissa,
            negative: negative,
            many_digits: many_digits,
        },
        consumed: consumed,
    };
}

fn parseInfRest(s: []const u8): usize {
    if (s.len >= 8 && eqIgnoreCase(s[3..], "inity")) {
        return 8;
    }
    return 3;
}

/// Parse case-insensitive `inf`, `infinity`, `nan` with optional `+`/`-` sign into f32.
pub fn parseInfNanF32(s: []const u8): SpecialF32? {
    if (s.len >= 3) {
        if (eqIgnoreCase(s, "nan")) {
            return SpecialF32 { value: f32Nan(), consumed: 3 };
        } else if (eqIgnoreCase(s, "inf")) {
            return SpecialF32 { value: f32Infinity(), consumed: parseInfRest(s) };
        } else if (s.len >= 4) {
            if (s[0] == '+') {
                const rest = advanceSlice(s, 1);
                if (eqIgnoreCase(rest, "nan")) {
                    return SpecialF32 { value: f32Nan(), consumed: 4 };
                } else if (eqIgnoreCase(rest, "inf")) {
                    return SpecialF32 { value: f32Infinity(), consumed: 1 + parseInfRest(rest) };
                }
            } else if (s[0] == '-') {
                const rest = advanceSlice(s, 1);
                if (eqIgnoreCase(rest, "nan")) {
                    return SpecialF32 { value: f32NegNan(), consumed: 4 };
                } else if (eqIgnoreCase(rest, "inf")) {
                    return SpecialF32 { value: f32NegInfinity(), consumed: 1 + parseInfRest(rest) };
                }
            }
        }
    }
    return null;
}

/// Parse case-insensitive `inf`, `infinity`, `nan` with optional `+`/`-` sign into f64.
pub fn parseInfNanF64(s: []const u8): SpecialF64? {
    if (s.len >= 3) {
        if (eqIgnoreCase(s, "nan")) {
            return SpecialF64 { value: f64Nan(), consumed: 3 };
        } else if (eqIgnoreCase(s, "inf")) {
            return SpecialF64 { value: f64Infinity(), consumed: parseInfRest(s) };
        } else if (s.len >= 4) {
            if (s[0] == '+') {
                const rest = advanceSlice(s, 1);
                if (eqIgnoreCase(rest, "nan")) {
                    return SpecialF64 { value: f64Nan(), consumed: 4 };
                } else if (eqIgnoreCase(rest, "inf")) {
                    return SpecialF64 { value: f64Infinity(), consumed: 1 + parseInfRest(rest) };
                }
            } else if (s[0] == '-') {
                const rest = advanceSlice(s, 1);
                if (eqIgnoreCase(rest, "nan")) {
                    return SpecialF64 { value: f64NegNan(), consumed: 4 };
                } else if (eqIgnoreCase(rest, "inf")) {
                    return SpecialF64 { value: f64NegInfinity(), consumed: 1 + parseInfRest(rest) };
                }
            }
        }
    }
    return null;
}
