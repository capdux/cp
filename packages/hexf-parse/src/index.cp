// Source: crates.io/hexf-parse@0.2.1 (https://github.com/lifthrasiir/hexf, CC0-1.0) | Upstream LOC: 285 -> CP LOC: 315 (110.5%)
//
// Parses hexadecimal float literals into `f32` and `f64` with exact
// representation checking (no rounding).
//
// Provides `parseHexf32` / `parse_hexf32` and `parseHexf64` / `parse_hexf64`,
// plus an optional `allow_underscore` flag for Rust-style `_` digit separators.

const std = @import("std");

/// Error set returned by `parseHexf32` and `parseHexf64`.
pub error ParseHexfError {
    Empty,
    Invalid,
    Inexact,
}

/// Discriminant enum mirroring Rust's internal `ParseHexfErrorKind`.
pub enum ParseHexfErrorKind {
    Empty,
    Invalid,
    Inexact,
}

/// Rich error descriptor wrapping `ParseHexfErrorKind` with display helpers.
pub struct ParseHexfErrorInfo {
    pub kind: ParseHexfErrorKind,

    pub static fn fromError(err: ParseHexfError): ParseHexfErrorInfo {
        switch (err) {
            ParseHexfError.Empty => return ParseHexfErrorInfo { kind: ParseHexfErrorKind.Empty },
            ParseHexfError.Invalid => return ParseHexfErrorInfo { kind: ParseHexfErrorKind.Invalid },
            ParseHexfError.Inexact => return ParseHexfErrorInfo { kind: ParseHexfErrorKind.Inexact },
        }
    }

    pub fn text(): []const u8 {
        switch (_.kind) {
            ParseHexfErrorKind.Empty => return "cannot parse float from empty string",
            ParseHexfErrorKind.Invalid => return "invalid hexadecimal float literal",
            ParseHexfErrorKind.Inexact => return "cannot exactly represent float in target type",
        }
    }

    pub fn description(): []const u8 {
        return _.text();
    }

    pub fn eql(other: ParseHexfErrorInfo): bool {
        return _.kind == other.kind;
    }
}

/// Returns the human-readable error message for a `ParseHexfError`.
pub fn errorText(err: ParseHexfError): []const u8 {
    const info = ParseHexfErrorInfo.fromError(err);
    return info.text();
}

/// Intermediate parsed representation of a hexadecimal float literal:
/// `(-1)^negative * mantissa * 2^exponent`.
pub struct ParsedHexf {
    pub negative: bool,
    pub mantissa: u64,
    pub exponent: isize,
}

fn hexDigit(c: u8): u8? {
    if (c >= '0' && c <= '9') {
        return c - '0';
    }
    if (c >= 'a' && c <= 'f') {
        return c - 'a' + 10;
    }
    if (c >= 'A' && c <= 'F') {
        return c - 'A' + 10;
    }
    return null;
}

fn checkedAddIsize(a: isize, b: isize): isize? {
    const res = @addWithOverflow(a, b);
    if (res[1] != 0) {
        return null;
    }
    return res[0];
}

fn checkedSubIsize(a: isize, b: isize): isize? {
    const res = @subWithOverflow(a, b);
    if (res[1] != 0) {
        return null;
    }
    return res[0];
}

fn checkedMulIsize(a: isize, b: isize): isize? {
    const res = @mulWithOverflow(a, b);
    if (res[1] != 0) {
        return null;
    }
    return res[0];
}

/// Low-level parser returning `(negative, mantissa, exponent)`.
pub fn parse(input: []const u8, allow_underscore: bool): ParseHexfError!ParsedHexf {
    // ^[+-]?
    if (input.len == 0) {
        return ParseHexfError.Empty;
    }
    let s: []const u8 = input;
    let negative = false;
    if (s[0] == '+') {
        s = s[1..];
    } else if (s[0] == '-') {
        negative = true;
        s = s[1..];
    }

    // 0[xX]
    if (s.len < 2 || s[0] != '0' || (s[1] != 'x' && s[1] != 'X')) {
        return ParseHexfError.Invalid;
    }

    // ([0-9a-fA-F][0-9a-fA-F_]*)?
    s = s[2..];
    let acc: u64 = 0;
    let digit_seen = false;
    while (s.len > 0) {
        const c = s[0];
        if (digit := hexDigit(c)) {
            s = s[1..];
            digit_seen = true;
            // If `acc << 4` overflows, mantissa definitely exceeds 64 bits.
            if ((acc >> 60) != 0) {
                return ParseHexfError.Inexact;
            }
            acc = (acc << 4) | @as(u64, digit);
        } else if (c == '_' && allow_underscore && digit_seen) {
            s = s[1..];
        } else {
            break;
        }
    }

    // (\.[0-9a-fA-F][0-9a-fA-F_]*)?
    // Separately count trailing zeroes and flush on non-zero digits to avoid premature overflow.
    let nfracs: isize = 0;
    let nzeroes: isize = 0;
    let frac_digit_seen = false;
    if (s.len > 0 && s[0] == '.') {
        s = s[1..];
        while (s.len > 0) {
            const c = s[0];
            if (digit := hexDigit(c)) {
                s = s[1..];
                frac_digit_seen = true;

                if (digit == 0) {
                    nzeroes = checkedAddIsize(nzeroes, 1) ?? return ParseHexfError.Inexact;
                } else {
                    const nnewdigits = checkedAddIsize(nzeroes, 1) ?? return ParseHexfError.Inexact;
                    nfracs = checkedAddIsize(nfracs, nnewdigits) ?? return ParseHexfError.Inexact;
                    nzeroes = 0;

                    if (acc != 0) {
                        if (nnewdigits >= 16) {
                            return ParseHexfError.Inexact;
                        }
                        const shift: u6 = @intCast(nnewdigits * 4);
                        const rem_shift: u6 = @intCast(64 - nnewdigits * 4);
                        if ((acc >> rem_shift) != 0) {
                            return ParseHexfError.Inexact;
                        }
                        acc = acc << shift;
                    }
                    acc |= @as(u64, digit);
                }
            } else if (c == '_' && allow_underscore && frac_digit_seen) {
                s = s[1..];
            } else {
                break;
            }
        }
    }

    // At least one significand digit must be present.
    if (!(digit_seen || frac_digit_seen)) {
        return ParseHexfError.Invalid;
    }

    // [pP]
    if (s.len == 0 || (s[0] != 'p' && s[0] != 'P')) {
        return ParseHexfError.Invalid;
    }
    s = s[1..];

    // [+-]?
    if (s.len == 0) {
        return ParseHexfError.Invalid;
    }
    let negative_exponent = false;
    if (s[0] == '+') {
        s = s[1..];
    } else if (s[0] == '-') {
        negative_exponent = true;
        s = s[1..];
    }

    // [0-9_]*[0-9][0-9_]*$
    let exp_digit_seen = false;
    let exponent: isize = 0;
    while (s.len > 0) {
        const c = s[0];
        if (c >= '0' && c <= '9') {
            const digit: isize = @intCast(c - '0');
            s = s[1..];
            exp_digit_seen = true;
            if (acc != 0) {
                const scaled = checkedMulIsize(exponent, 10) ?? return ParseHexfError.Inexact;
                exponent = checkedAddIsize(scaled, digit) ?? return ParseHexfError.Inexact;
            }
        } else if (c == '_' && allow_underscore) {
            s = s[1..];
        } else {
            return ParseHexfError.Invalid;
        }
    }
    if (!exp_digit_seen) {
        return ParseHexfError.Invalid;
    }
    if (negative_exponent) {
        exponent = -exponent;
    }

    if (acc == 0) {
        return ParsedHexf { negative: negative, mantissa: 0, exponent: 0 };
    }

    const bias = checkedMulIsize(nfracs, 4) ?? return ParseHexfError.Inexact;
    const final_exp = checkedSubIsize(exponent, bias) ?? return ParseHexfError.Inexact;
    return ParsedHexf { negative: negative, mantissa: acc, exponent: final_exp };
}

fn convertHexf(comptime F: type, comptime min_exp: isize, comptime max_exp: isize, comptime mantissa_digits: isize, negative: bool, raw_mantissa: u64, raw_exponent: isize): ParseHexfError!F {
    // Guard the exponent with a definitely safe range before exact bounding.
    if (raw_exponent < -0xffff || raw_exponent > 0xffff) {
        return ParseHexfError.Inexact;
    }

    // Strip trailing zeroes in mantissa and adjust exponent.
    const trailing: u6 = @intCast(@ctz(raw_mantissa) & 63);
    const mantissa: u64 = raw_mantissa >> trailing;
    const exponent: isize = raw_exponent + @as(isize, trailing);

    // Normalize exponent to (1.xxxx * 2^normalexp) and validate range.
    const leading: isize = @intCast(@clz(mantissa));
    const normalexp: isize = exponent + (63 - leading);
    let mantissasize: isize = 0;
    if (normalexp < min_exp - mantissa_digits) {
        return ParseHexfError.Inexact;
    } else if (normalexp < min_exp - 1) {
        // Subnormal: # of mantissa bits in [1, mantissa_digits - 1].
        mantissasize = mantissa_digits - min_exp + normalexp + 1;
    } else if (normalexp < max_exp) {
        // Normal: full mantissa precision.
        mantissasize = mantissa_digits;
    } else {
        return ParseHexfError.Inexact;
    }

    const mshift: u6 = @intCast(mantissasize);
    if ((mantissa >> mshift) == 0) {
        let mf: F = @floatFromInt(mantissa);
        if (negative) {
            mf = -mf;
        }
        return std.math.ldexp(mf, @intCast(exponent));
    }
    return ParseHexfError.Inexact;
}

/// Converts parsed components into an exact `f32`.
pub fn convertHexf32(negative: bool, mantissa: u64, exponent: isize): ParseHexfError!f32 {
    return convertHexf(f32, -125, 128, 24, negative, mantissa, exponent);
}

/// Converts parsed components into an exact `f64`.
pub fn convertHexf64(negative: bool, mantissa: u64, exponent: isize): ParseHexfError!f64 {
    return convertHexf(f64, -1021, 1024, 53, negative, mantissa, exponent);
}

/// Tries to parse a hexadecimal float literal to `f32`.
/// Underscores are allowed only when `allow_underscore` is true.
pub fn parseHexf32(s: []const u8, allow_underscore: bool): ParseHexfError!f32 {
    const parsed = try parse(s, allow_underscore);
    return convertHexf32(parsed.negative, parsed.mantissa, parsed.exponent);
}

/// Tries to parse a hexadecimal float literal to `f64`.
/// Underscores are allowed only when `allow_underscore` is true.
pub fn parseHexf64(s: []const u8, allow_underscore: bool): ParseHexfError!f64 {
    const parsed = try parse(s, allow_underscore);
    return convertHexf64(parsed.negative, parsed.mantissa, parsed.exponent);
}

/// Rust-style snake_case alias for `parseHexf32`.
pub fn parse_hexf32(s: []const u8, allow_underscore: bool): ParseHexfError!f32 {
    return parseHexf32(s, allow_underscore);
}

/// Rust-style snake_case alias for `parseHexf64`.
pub fn parse_hexf64(s: []const u8, allow_underscore: bool): ParseHexfError!f64 {
    return parseHexf64(s, allow_underscore);
}
