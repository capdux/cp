// Source: crates.io/toml (https://github.com/toml-rs/toml)
// 1:1 CP port of `toml_parser::decoder::scalar` (`ScalarKind`, `IntegerRadix`, `DecodedScalar`, `decodeScalar`).

const std = @import("std");
import { SourceSpan, Raw, Encoding } from "./source.cp";
import { ParseError, Expected, VecErrorSink } from "./error.cp";
import { Datetime } from "./datetime.cp";
import {
    BufferStringBuilder,
    decodeBasicString,
    decodeMlBasicString,
    decodeLiteralString,
    decodeMlLiteralString,
} from "./decoder_string.cp";

/// Compile-time feature gate for `toml_parser` scalar decoding.
const FEATURE_TOML_DECODER_SCALAR: bool = true;

/// Integer radix classification mirroring `toml_parser::decoder::IntegerRadix`.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum IntegerRadix: u8 {
    /// Base 10 (`42`, `-1_000`).
    Dec = 10,
    /// Base 16 (`0xdead_beef`).
    Hex = 16,
    /// Base 8 (`0o755`).
    Oct = 8,
    /// Base 2 (`0b1010_0101`).
    Bin = 2,

    /// Returns the numeric base (`10`, `16`, `8`, or `2`).
    pub fn value(): u32 {
        switch (_) {
            .Dec => return 10,
            .Hex => return 16,
            .Oct => return 8,
            .Bin => return 2,
        }
    }

    /// Returns a human-readable radix description.
    pub fn description(): []const u8 {
        switch (_) {
            .Dec => return "decimal integer",
            .Hex => return "hexadecimal integer",
            .Oct => return "octal integer",
            .Bin => return "binary integer",
        }
    }
}

/// Scalar value classification mirroring `toml_parser::decoder::ScalarKind`.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum ScalarKind: u8 {
    /// String scalar (basic, ml-basic, literal, or ml-literal).
    String = 0,
    /// Boolean scalar (`true` or `false`).
    Boolean = 1,
    /// RFC 3339 / TOML Datetime scalar.
    Datetime = 2,
    /// IEEE 754 64-bit floating-point scalar.
    Float = 3,
    /// Signed 64-bit decimal integer scalar.
    IntegerDec = 4,
    /// Hexadecimal integer scalar (`0x...`).
    IntegerHex = 5,
    /// Octal integer scalar (`0o...`).
    IntegerOct = 6,
    /// Binary integer scalar (`0b...`).
    IntegerBin = 7,

    /// Returns `true` if this scalar kind is any integer radix.
    pub fn isInteger(): bool {
        return _ == .IntegerDec or _ == .IntegerHex or _ == .IntegerOct or _ == .IntegerBin;
    }

    /// Returns the `IntegerRadix` for integer kinds, or `null` otherwise.
    pub fn radix(): IntegerRadix? {
        switch (_) {
            .IntegerDec => return IntegerRadix.Dec,
            .IntegerHex => return IntegerRadix.Hex,
            .IntegerOct => return IntegerRadix.Oct,
            .IntegerBin => return IntegerRadix.Bin,
            else => return null,
        }
    }

    /// Returns a human-readable description of this scalar kind.
    pub fn description(): []const u8 {
        switch (_) {
            .String => return "string",
            .Boolean => return "boolean",
            .Datetime => return "date-time",
            .Float => return "float",
            .IntegerDec => return "integer",
            .IntegerHex => return "hexadecimal integer",
            .IntegerOct => return "octal integer",
            .IntegerBin => return "binary integer",
        }
    }
}

/// Fully decoded TOML scalar value returned by `decodeScalar`.
@[Copy, Clone, Debug]
pub struct DecodedScalar {
    /// Classified scalar kind.
    pub kind: ScalarKind = .String,
    /// Decoded boolean value (valid when `kind == .Boolean`).
    pub bool_val: bool = false,
    /// Decoded signed 64-bit integer value (valid when `kind.isInteger()`).
    pub int_val: i64 = 0,
    /// Decoded 64-bit float value (valid when `kind == .Float`).
    pub float_val: f64 = 0.0,
    /// Decoded datetime value (valid when `kind == .Datetime`).
    pub datetime_val: Datetime = Datetime{},
    /// Decoded string slice (points into `BufferStringBuilder` when `kind == .String`).
    pub str_val: []const u8 = "",

    /// Creates a string `DecodedScalar`.
    pub static fn fromString(s: []const u8): DecodedScalar {
        return DecodedScalar{ kind: .String, str_val: s };
    }

    /// Creates a boolean `DecodedScalar`.
    pub static fn fromBool(v: bool): DecodedScalar {
        return DecodedScalar{ kind: .Boolean, bool_val: v };
    }

    /// Creates an integer `DecodedScalar`.
    pub static fn fromInt(v: i64, radix: IntegerRadix): DecodedScalar {
        let k: ScalarKind = .IntegerDec;
        if (radix == .Hex) {
            k = .IntegerHex;
        } else if (radix == .Oct) {
            k = .IntegerOct;
        } else if (radix == .Bin) {
            k = .IntegerBin;
        }
        return DecodedScalar{ kind: k, int_val: v };
    }

    /// Creates a float `DecodedScalar`.
    pub static fn fromFloat(v: f64): DecodedScalar {
        return DecodedScalar{ kind: .Float, float_val: v };
    }

    /// Creates a datetime `DecodedScalar`.
    pub static fn fromDatetime(dt: Datetime): DecodedScalar {
        return DecodedScalar{ kind: .Datetime, datetime_val: dt };
    }
}

/// Checks if byte `b` is a valid digit in `radix`.
fn isDigitInRadix(b: u8, radix: IntegerRadix): bool {
    switch (radix) {
        .Bin => return b == '0' or b == '1',
        .Oct => return b >= '0' and b <= '7',
        .Dec => return b >= '0' and b <= '9',
        .Hex => return (b >= '0' and b <= '9') or (b >= 'a' and b <= 'f') or (b >= 'A' and b <= 'F'),
    }
}

/// Converts a valid digit byte in `radix` to its numeric value `0..=15`.
fn digitValue(b: u8): u64 {
    if (b >= '0' and b <= '9') {
        return (b - '0') as u64;
    }
    if (b >= 'a' and b <= 'f') {
        return ((b - 'a') + 10) as u64;
    }
    return ((b - 'A') + 10) as u64;
}

/// Strips valid TOML underscores from a numeric digit run into `out`, reporting malformed underscore positions.
fn stripAndValidateUnderscores(
    digits: []const u8,
    radix: IntegerRadix,
    base_offset: usize,
    ctx: SourceSpan,
    out: *BufferStringBuilder,
    errors: *VecErrorSink,
): bool {
    out.clear();
    if (digits.len == 0) {
        errors.push(ParseError.new("empty numeric literal")
            .withContext(ctx)
            .withUnexpected(SourceSpan.new(base_offset, base_offset)));
        return false;
    }
    let ok = true;
    let prev_underscore = false;
    let i: usize = 0;
    while (i < digits.len) {
        let b = digits[i];
        if (b == '_') {
            if (i == 0 or i + 1 == digits.len or prev_underscore) {
                errors.push(ParseError.new("underscore must be surrounded by digits")
                    .withContext(ctx)
                    .withUnexpected(SourceSpan.new(base_offset + i, base_offset + i + 1)));
                ok = false;
            }
            prev_underscore = true;
        } else if (isDigitInRadix(b, radix)) {
            * = out.pushByte(b);
            prev_underscore = false;
        } else {
            errors.push(ParseError.new("invalid digit in numeric literal")
                .withContext(ctx)
                .withUnexpected(SourceSpan.new(base_offset + i, base_offset + i + 1)));
            ok = false;
            prev_underscore = false;
        }
        i += 1;
    }
    return ok and !out.isEmpty();
}

/// Parses an integer token (decimal, `0x`, `0o`, or `0b`) into a `DecodedScalar`.
pub fn decodeInteger(
    raw: []const u8,
    base_offset: usize,
    scratch: *BufferStringBuilder,
    errors: *VecErrorSink,
): DecodedScalar {
    let ctx = SourceSpan.new(base_offset, base_offset + raw.len);
    let pos: usize = 0;
    let negative = false;
    let has_sign = false;
    if (pos < raw.len and (raw[pos] == '+' or raw[pos] == '-')) {
        has_sign = true;
        negative = raw[pos] == '-';
        pos += 1;
    }

    let radix: IntegerRadix = .Dec;
    if (pos + 2 <= raw.len and raw[pos] == '0') {
        let p = raw[pos + 1];
        if (p == 'x' or p == 'o' or p == 'b') {
            if (has_sign) {
                errors.push(ParseError.new("non-decimal integers cannot have a leading sign")
                    .withContext(ctx)
                    .withUnexpected(SourceSpan.new(base_offset, base_offset + 1)));
            }
            if (p == 'x') {
                radix = .Hex;
            } else if (p == 'o') {
                radix = .Oct;
            } else {
                radix = .Bin;
            }
            pos += 2;
        }
    }

    let digits = raw[pos..raw.len];
    if (radix == .Dec and digits.len > 1 and digits[0] == '0') {
        errors.push(ParseError.new("leading zeros are not allowed in decimal integers")
            .withContext(ctx)
            .withUnexpected(SourceSpan.new(base_offset + pos, base_offset + pos + 1)));
    }

    let valid = stripAndValidateUnderscores(digits, radix, base_offset + pos, ctx, scratch, errors);
    if (!valid) {
        return DecodedScalar.fromInt(0, radix);
    }

    let clean = scratch.asStr();
    let base: u64 = radix.value() as u64;
    let max_u64: u64 = if (negative) { 9223372036854775808 } else { 9223372036854775807 };
    let acc: u64 = 0;
    let overflow = false;
    let i: usize = 0;
    while (i < clean.len) {
        let d = digitValue(clean[i]);
        if (acc > (max_u64 - d) / base) {
            overflow = true;
            break;
        }
        acc = acc * base + d;
        i += 1;
    }
    if (overflow) {
        errors.push(ParseError.new("integer literal out of 64-bit signed range")
            .withContext(ctx)
            .withUnexpected(ctx));
        return DecodedScalar.fromInt(0, radix);
    }
    if (negative) {
        if (acc == 9223372036854775808) {
            return DecodedScalar.fromInt(std.math.minInt(i64), radix);
        }
        return DecodedScalar.fromInt(-(acc as i64), radix);
    }
    return DecodedScalar.fromInt(acc as i64, radix);
}

/// Parses a TOML floating-point token (`inf`, `nan`, decimal fraction, and/or scientific exponent).
pub fn decodeFloat(
    raw: []const u8,
    base_offset: usize,
    scratch: *BufferStringBuilder,
    errors: *VecErrorSink,
): DecodedScalar {
    let ctx = SourceSpan.new(base_offset, base_offset + raw.len);
    if (std.mem.eql(u8, raw, "inf") or std.mem.eql(u8, raw, "+inf")) {
        return DecodedScalar.fromFloat(std.math.inf(f64));
    }
    if (std.mem.eql(u8, raw, "-inf")) {
        return DecodedScalar.fromFloat(-std.math.inf(f64));
    }
    if (std.mem.eql(u8, raw, "nan") or std.mem.eql(u8, raw, "+nan")) {
        return DecodedScalar.fromFloat(std.math.nan(f64));
    }
    if (std.mem.eql(u8, raw, "-nan")) {
        return DecodedScalar.fromFloat(-std.math.nan(f64));
    }

    scratch.clear();
    let pos: usize = 0;
    if (pos < raw.len and (raw[pos] == '+' or raw[pos] == '-')) {
        if (raw[pos] == '-') {
            * = scratch.pushByte('-');
        }
        pos += 1;
    }

    // Integer part before '.' or 'e'/'E'
    let int_start = pos;
    let prev_us = false;
    while (pos < raw.len and raw[pos] != '.' and raw[pos] != 'e' and raw[pos] != 'E') {
        let b = raw[pos];
        if (b == '_') {
            if (pos == int_start or prev_us) {
                errors.push(ParseError.new("invalid underscore in float integer part")
                    .withContext(ctx)
                    .withUnexpected(SourceSpan.new(base_offset + pos, base_offset + pos + 1)));
            }
            prev_us = true;
        } else if (b >= '0' and b <= '9') {
            * = scratch.pushByte(b);
            prev_us = false;
        } else {
            errors.push(ParseError.new("invalid character in float literal")
                .withContext(ctx)
                .withUnexpected(SourceSpan.new(base_offset + pos, base_offset + pos + 1)));
        }
        pos += 1;
    }
    if (pos == int_start or prev_us) {
        errors.push(ParseError.new("invalid float integer part")
            .withContext(ctx)
            .withUnexpected(SourceSpan.new(base_offset + int_start, base_offset + pos)));
    } else if ((pos - int_start) > 1 and raw[int_start] == '0') {
        errors.push(ParseError.new("leading zeros are not allowed in float literals")
            .withContext(ctx)
            .withUnexpected(SourceSpan.new(base_offset + int_start, base_offset + int_start + 1)));
    }

    // Optional fractional part `.ddd`
    if (pos < raw.len and raw[pos] == '.') {
        * = scratch.pushByte('.');
        pos += 1;
        let frac_start = pos;
        let frac_us = false;
        while (pos < raw.len and raw[pos] != 'e' and raw[pos] != 'E') {
            let b = raw[pos];
            if (b == '_') {
                if (pos == frac_start or frac_us) {
                    errors.push(ParseError.new("invalid underscore in float fractional part")
                        .withContext(ctx)
                        .withUnexpected(SourceSpan.new(base_offset + pos, base_offset + pos + 1)));
                }
                frac_us = true;
            } else if (b >= '0' and b <= '9') {
                * = scratch.pushByte(b);
                frac_us = false;
            } else {
                errors.push(ParseError.new("invalid character in float fractional part")
                    .withContext(ctx)
                    .withUnexpected(SourceSpan.new(base_offset + pos, base_offset + pos + 1)));
            }
            pos += 1;
        }
        if (pos == frac_start or frac_us) {
            errors.push(ParseError.new("expected digits after decimal point")
                .withContext(ctx)
                .withUnexpected(SourceSpan.new(base_offset + frac_start, base_offset + pos)));
        }
    }

    // Optional exponent part `e[+-]ddd`
    if (pos < raw.len and (raw[pos] == 'e' or raw[pos] == 'E')) {
        * = scratch.pushByte('e');
        pos += 1;
        if (pos < raw.len and (raw[pos] == '+' or raw[pos] == '-')) {
            * = scratch.pushByte(raw[pos]);
            pos += 1;
        }
        let exp_start = pos;
        let exp_us = false;
        while (pos < raw.len) {
            let b = raw[pos];
            if (b == '_') {
                if (pos == exp_start or exp_us) {
                    errors.push(ParseError.new("invalid underscore in float exponent")
                        .withContext(ctx)
                        .withUnexpected(SourceSpan.new(base_offset + pos, base_offset + pos + 1)));
                }
                exp_us = true;
            } else if (b >= '0' and b <= '9') {
                * = scratch.pushByte(b);
                exp_us = false;
            } else {
                errors.push(ParseError.new("invalid character in float exponent")
                    .withContext(ctx)
                    .withUnexpected(SourceSpan.new(base_offset + pos, base_offset + pos + 1)));
            }
            pos += 1;
        }
        if (pos == exp_start or exp_us) {
            errors.push(ParseError.new("expected digits in float exponent")
                .withContext(ctx)
                .withUnexpected(SourceSpan.new(base_offset + exp_start, base_offset + pos)));
        }
    }

    let parsed = std.fmt.parseFloat(f64, scratch.asStr()) catch {
        errors.push(ParseError.new("invalid floating-point number")
            .withContext(ctx)
            .withUnexpected(ctx));
        return DecodedScalar.fromFloat(0.0);
    };
    return DecodedScalar.fromFloat(parsed);
}

/// Heuristic classifier determining whether an unquoted scalar atom looks like a datetime, float, bool, or integer.
pub fn classifyAtomScalar(raw: []const u8): ScalarKind {
    if (std.mem.eql(u8, raw, "true") or std.mem.eql(u8, raw, "false")) {
        return .Boolean;
    }
    if (std.mem.eql(u8, raw, "inf") or std.mem.eql(u8, raw, "+inf") or std.mem.eql(u8, raw, "-inf")
        or std.mem.eql(u8, raw, "nan") or std.mem.eql(u8, raw, "+nan") or std.mem.eql(u8, raw, "-nan")) {
        return .Float;
    }
    // Datetime heuristic: contains ':' (local time or datetime) or '-' after index 0 (local date)
    let has_colon = false;
    let has_internal_dash = false;
    let has_dot = false;
    let has_exp = false;
    let is_prefixed_int = raw.len >= 2 and raw[0] == '0' and (raw[1] == 'x' or raw[1] == 'o' or raw[1] == 'b');
    if (is_prefixed_int) {
        if (raw[1] == 'x') {
            return .IntegerHex;
        }
        if (raw[1] == 'o') {
            return .IntegerOct;
        }
        return .IntegerBin;
    }
    let i: usize = 0;
    while (i < raw.len) {
        let b = raw[i];
        if (b == ':') {
            has_colon = true;
        } else if (b == '-' and i > 0 and raw[i - 1] != 'e' and raw[i - 1] != 'E') {
            has_internal_dash = true;
        } else if (b == '.') {
            has_dot = true;
        } else if (b == 'e' or b == 'E') {
            has_exp = true;
        }
        i += 1;
    }
    if (has_colon or has_internal_dash) {
        return .Datetime;
    }
    if (has_dot or has_exp) {
        return .Float;
    }
    return .IntegerDec;
}

/// Decodes any TOML scalar (`Raw` with optional `Encoding`) into a `DecodedScalar`.
pub fn decodeScalar(
    raw: Raw,
    base_offset: usize,
    out: *BufferStringBuilder,
    errors: *VecErrorSink,
): DecodedScalar {
    if (enc := raw.encoding) {
        switch (enc) {
            .LiteralString => decodeLiteralString(raw.raw, base_offset, out, errors),
            .MlLiteralString => decodeMlLiteralString(raw.raw, base_offset, out, errors),
            .BasicString => decodeBasicString(raw.raw, base_offset, out, errors),
            .MlBasicString => decodeMlBasicString(raw.raw, base_offset, out, errors),
        }
        return DecodedScalar.fromString(out.asStr());
    }

    let kind = classifyAtomScalar(raw.raw);
    if (kind == .Boolean) {
        return DecodedScalar.fromBool(std.mem.eql(u8, raw.raw, "true"));
    }
    if (kind == .Datetime) {
        let dt_res = Datetime.fromStr(raw.raw);
        if (dt_res.is_ok) {
            return DecodedScalar.fromDatetime(dt_res.value);
        }
        errors.push(ParseError.new(dt_res.error_info.message)
            .withContext(SourceSpan.new(base_offset, base_offset + raw.raw.len))
            .withUnexpected(SourceSpan.new(
                base_offset + dt_res.error_info.position,
                base_offset + raw.raw.len,
            ))
            .withExpected(Expected.description("RFC 3339 date-time")));
        return DecodedScalar.fromDatetime(Datetime{});
    }
    if (kind == .Float) {
        return decodeFloat(raw.raw, base_offset, out, errors);
    }
    return decodeInteger(raw.raw, base_offset, out, errors);
}
