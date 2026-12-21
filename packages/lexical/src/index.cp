// Source: crates.io/lexical@7.0.5 (https://github.com/Alexhuszagh/rust-lexical, MIT OR Apache-2.0) | Upstream LOC: 928 -> CP LOC: 1051 (113.3%)
// High-level lexical number-to-string and string-to-number conversion facade backed by `packages/lexical-parse-float` and `packages/lexical-write-float`.

const std = @import("std");
import * as lparse from "../../lexical-parse-float/src/index.cp";
import * as lwrite from "../../lexical-write-float/src/index.cp";

/// Maximum buffer size guaranteed to hold any formatted number in decimal or radix-2 notation.
pub const BUFFER_SIZE: usize = 1200;

/// Maximum decimal formatted size for `u8`, `u16`, `u32`, `u64`, `u128`, `f32`, `f64`.
pub const FORMATTED_SIZE_I64: usize = 20;
pub const FORMATTED_SIZE_U64: usize = 20;
pub const FORMATTED_SIZE_I128: usize = 40;
pub const FORMATTED_SIZE_U128: usize = 39;
pub const FORMATTED_SIZE_F32: usize = 64;
pub const FORMATTED_SIZE_F64: usize = 128;

/// Error codes returned by `lexical` parsers and format validators.
pub enum ErrorCode {
    Overflow,
    Underflow,
    InvalidDigit,
    Empty,
    EmptyMantissa,
    EmptyExponent,
    EmptyInteger,
    EmptyFraction,
    InvalidPositiveMantissaSign,
    MissingMantissaSign,
    InvalidExponent,
    InvalidPositiveExponentSign,
    MissingExponentSign,
    ExponentWithoutFraction,
    InvalidLeadingZeros,
    InvalidRadix,
    InvalidBasePrefix,
    InvalidBaseSuffix,
    InvalidPunctuation,
    InvalidExponentSymbol,
    InvalidMantissaRadix,
    InvalidExponentBase,
    InvalidExponentRadix,
    InvalidDigitSeparator,
    InvalidDecimalPoint,
    InvalidNanString,
    InvalidInfString,
    InvalidInfinityString,
    InvalidSpecial,
}

/// Structured lexical error pairing an `ErrorCode` with the byte index where parsing stopped.
pub struct Error {
    pub code: ErrorCode,
    pub index: usize,

    pub static fn init(code: ErrorCode, index: usize): Error {
        return Error{ .code = code, .index = index };
    }

    pub fn isOverflow(): bool {
        return _.code == ErrorCode.Overflow;
    }

    pub fn isUnderflow(): bool {
        return _.code == ErrorCode.Underflow;
    }

    pub fn isInvalidDigit(): bool {
        return _.code == ErrorCode.InvalidDigit;
    }

    pub fn isEmpty(): bool {
        return _.code == ErrorCode.Empty or _.code == ErrorCode.EmptyMantissa or _.code == ErrorCode.EmptyExponent;
    }

    pub fn message(): []const u8 {
        return switch (_.code) {
            .Overflow => "numeric overflow occurred",
            .Underflow => "numeric underflow occurred",
            .InvalidDigit => "invalid digit found in string",
            .Empty => "cannot parse number from empty string",
            .EmptyMantissa => "missing mantissa digits",
            .EmptyExponent => "missing exponent digits",
            .EmptyInteger => "missing integer digits",
            .EmptyFraction => "missing fractional digits",
            .InvalidPositiveMantissaSign => "positive sign '+' is not allowed",
            .MissingMantissaSign => "explicit sign is required",
            .InvalidExponent => "exponent notation is not allowed",
            .InvalidPositiveExponentSign => "positive exponent sign '+' is not allowed",
            .MissingExponentSign => "explicit exponent sign is required",
            .ExponentWithoutFraction => "exponent requires fractional part",
            .InvalidLeadingZeros => "leading zeros are not allowed",
            .InvalidRadix => "radix must be in range 2..=36",
            .InvalidBasePrefix => "invalid base prefix character",
            .InvalidBaseSuffix => "invalid base suffix character",
            .InvalidPunctuation => "invalid punctuation character",
            .InvalidExponentSymbol => "invalid exponent character",
            .InvalidMantissaRadix => "invalid mantissa radix",
            .InvalidExponentBase => "invalid exponent base",
            .InvalidExponentRadix => "invalid exponent radix",
            .InvalidDigitSeparator => "invalid digit separator placement",
            .InvalidDecimalPoint => "invalid decimal point",
            .InvalidNanString => "invalid NaN string representation",
            .InvalidInfString => "invalid Inf string representation",
            .InvalidInfinityString => "invalid Infinity string representation",
            .InvalidSpecial => "special non-finite float values are disabled",
        };
    }
}

/// Result of a lexical parse operation (either `ok` with value + consumed byte count, or `err`).
pub fn ParseResult(comptime T: type): type {
    return struct {
        pub ok: bool,
        pub value: T,
        pub count: usize,
        pub err: Error?,

        pub static fn success(val: T, consumed: usize): @This() {
            return @This(){
                .ok = true,
                .value = val,
                .count = consumed,
                .err = null,
            };
        }

        pub static fn failure(code: ErrorCode, idx: usize): @This() {
            return @This(){
                .ok = false,
                .value = @as(T, 0),
                .count = idx,
                .err = Error.init(code, idx),
            };
        }

        pub fn unwrap(): !T {
            if (!_.ok) return error.LexicalParseFailed;
            return _.value;
        }
    };
}

/// Packed syntax configuration controlling digit separators, signs, radixes, and leading zeros.
pub struct NumberFormat {
    pub mantissa_radix: u8,
    pub exponent_base: u8,
    pub exponent_radix: u8,
    pub digit_separator: u8,
    pub required_integer_digits: bool,
    pub required_fraction_digits: bool,
    pub required_exponent_digits: bool,
    pub required_mantissa_digits: bool,
    pub no_positive_mantissa_sign: bool,
    pub required_mantissa_sign: bool,
    pub no_exponent_notation: bool,
    pub no_positive_exponent_sign: bool,
    pub required_exponent_sign: bool,
    pub no_exponent_without_fraction: bool,
    pub no_special: bool,
    pub case_sensitive_special: bool,
    pub no_integer_leading_zeros: bool,
    pub no_float_leading_zeros: bool,
    pub integer_internal_digit_separator: bool,
    pub fraction_internal_digit_separator: bool,
    pub exponent_internal_digit_separator: bool,
    pub trailing_digit_separator: bool,
    pub consecutive_digit_separator: bool,
    pub base_prefix: u8,
    pub base_suffix: u8,

    pub static fn standard(): NumberFormat {
        return NumberFormat{
            .mantissa_radix = 10,
            .exponent_base = 10,
            .exponent_radix = 10,
            .digit_separator = 0,
            .required_integer_digits = false,
            .required_fraction_digits = false,
            .required_exponent_digits = true,
            .required_mantissa_digits = true,
            .no_positive_mantissa_sign = false,
            .required_mantissa_sign = false,
            .no_exponent_notation = false,
            .no_positive_exponent_sign = false,
            .required_exponent_sign = false,
            .no_exponent_without_fraction = false,
            .no_special = false,
            .case_sensitive_special = false,
            .no_integer_leading_zeros = false,
            .no_float_leading_zeros = false,
            .integer_internal_digit_separator = false,
            .fraction_internal_digit_separator = false,
            .exponent_internal_digit_separator = false,
            .trailing_digit_separator = false,
            .consecutive_digit_separator = false,
            .base_prefix = 0,
            .base_suffix = 0,
        };
    }

    pub static fn json(): NumberFormat {
        let f = NumberFormat.standard();
        f.required_integer_digits = true;
        f.required_fraction_digits = true;
        f.no_positive_mantissa_sign = true;
        f.no_special = true;
        f.no_integer_leading_zeros = true;
        f.no_float_leading_zeros = true;
        return f;
    }

    pub static fn rustLiteral(): NumberFormat {
        let f = NumberFormat.standard();
        f.digit_separator = '_';
        f.integer_internal_digit_separator = true;
        f.fraction_internal_digit_separator = true;
        f.exponent_internal_digit_separator = true;
        f.trailing_digit_separator = true;
        f.consecutive_digit_separator = true;
        f.no_special = true;
        return f;
    }

    pub static fn pythonLiteral(): NumberFormat {
        let f = NumberFormat.standard();
        f.digit_separator = '_';
        f.integer_internal_digit_separator = true;
        f.fraction_internal_digit_separator = true;
        f.exponent_internal_digit_separator = true;
        f.no_special = true;
        return f;
    }

    pub static fn cxxLiteral(): NumberFormat {
        let f = NumberFormat.standard();
        f.digit_separator = '\'';
        f.integer_internal_digit_separator = true;
        f.fraction_internal_digit_separator = true;
        f.exponent_internal_digit_separator = true;
        f.no_special = true;
        return f;
    }

    pub static fn withRadix(radix: u8): NumberFormat {
        let f = NumberFormat.standard();
        f.mantissa_radix = radix;
        f.exponent_base = radix;
        f.exponent_radix = radix;
        return f;
    }

    pub static fn binary(): NumberFormat {
        return NumberFormat.withRadix(2);
    }

    pub static fn octal(): NumberFormat {
        return NumberFormat.withRadix(8);
    }

    pub static fn hex(): NumberFormat {
        return NumberFormat.withRadix(16);
    }

    pub fn isValid(): bool {
        return _.validate() == null;
    }

    pub fn validate(): ErrorCode? {
        if (_.mantissa_radix < 2 or _.mantissa_radix > 36) return ErrorCode.InvalidMantissaRadix;
        if (_.exponent_base < 2 or _.exponent_base > 36) return ErrorCode.InvalidExponentBase;
        if (_.exponent_radix < 2 or _.exponent_radix > 36) return ErrorCode.InvalidExponentRadix;
        if (_.digit_separator != 0) {
            const ds = _.digit_separator;
            if ((ds >= '0' and ds <= '9') or (ds >= 'a' and ds <= 'z') or (ds >= 'A' and ds <= 'Z') or ds == '+' or ds == '-' or ds == '.') {
                return ErrorCode.InvalidDigitSeparator;
            }
        }
        return null;
    }

    pub fn hasDigitSeparator(): bool {
        return _.digit_separator != 0 and (_.integer_internal_digit_separator or _.fraction_internal_digit_separator or _.exponent_internal_digit_separator);
    }
}

/// Fluent builder for `NumberFormat` matching upstream `NumberFormatBuilder`.
pub struct NumberFormatBuilder {
    pub fmt: NumberFormat,

    pub static fn init(): NumberFormatBuilder {
        return NumberFormatBuilder{ .fmt = NumberFormat.standard() };
    }

    pub fn radix(r: u8): NumberFormatBuilder {
        let f = _.fmt;
        f.mantissa_radix = r;
        f.exponent_base = r;
        f.exponent_radix = r;
        return NumberFormatBuilder{ .fmt = f };
    }

    pub fn digitSeparator(sep: u8): NumberFormatBuilder {
        let f = _.fmt;
        f.digit_separator = sep;
        f.integer_internal_digit_separator = sep != 0;
        f.fraction_internal_digit_separator = sep != 0;
        f.exponent_internal_digit_separator = sep != 0;
        return NumberFormatBuilder{ .fmt = f };
    }

    pub fn requiredIntegerDigits(flag: bool): NumberFormatBuilder {
        let f = _.fmt;
        f.required_integer_digits = flag;
        return NumberFormatBuilder{ .fmt = f };
    }

    pub fn requiredFractionDigits(flag: bool): NumberFormatBuilder {
        let f = _.fmt;
        f.required_fraction_digits = flag;
        return NumberFormatBuilder{ .fmt = f };
    }

    pub fn noPositiveMantissaSign(flag: bool): NumberFormatBuilder {
        let f = _.fmt;
        f.no_positive_mantissa_sign = flag;
        return NumberFormatBuilder{ .fmt = f };
    }

    pub fn noSpecial(flag: bool): NumberFormatBuilder {
        let f = _.fmt;
        f.no_special = flag;
        return NumberFormatBuilder{ .fmt = f };
    }

    pub fn noLeadingZeros(flag: bool): NumberFormatBuilder {
        let f = _.fmt;
        f.no_integer_leading_zeros = flag;
        f.no_float_leading_zeros = flag;
        return NumberFormatBuilder{ .fmt = f };
    }

    pub fn buildStrict(): !NumberFormat {
        if (!_.fmt.isValid()) return error.InvalidNumberFormat;
        return _.fmt;
    }
}

/// Options for parsing floating-point numbers (`ParseFloatOptions`).
pub struct ParseFloatOptions {
    pub exponent: u8,
    pub decimal_point: u8,
    pub lossy: bool,
    pub nan_string: ([]const u8)?,
    pub inf_string: ([]const u8)?,
    pub infinity_string: ([]const u8)?,

    pub static fn standard(): ParseFloatOptions {
        return ParseFloatOptions{
            .exponent = 'e',
            .decimal_point = '.',
            .lossy = false,
            .nan_string = "NaN",
            .inf_string = "inf",
            .infinity_string = "infinity",
        };
    }

    pub static fn json(): ParseFloatOptions {
        return ParseFloatOptions{
            .exponent = 'e',
            .decimal_point = '.',
            .lossy = false,
            .nan_string = null,
            .inf_string = null,
            .infinity_string = null,
        };
    }

    pub fn withExponent(ch: u8): ParseFloatOptions {
        return ParseFloatOptions{
            .exponent = ch,
            .decimal_point = _.decimal_point,
            .lossy = _.lossy,
            .nan_string = _.nan_string,
            .inf_string = _.inf_string,
            .infinity_string = _.infinity_string,
        };
    }

    pub fn withDecimalPoint(ch: u8): ParseFloatOptions {
        return ParseFloatOptions{
            .exponent = _.exponent,
            .decimal_point = ch,
            .lossy = _.lossy,
            .nan_string = _.nan_string,
            .inf_string = _.inf_string,
            .infinity_string = _.infinity_string,
        };
    }

    pub fn isValid(): bool {
        return _.exponent != _.decimal_point and _.decimal_point != 0;
    }
}

/// Options for parsing integers (`ParseIntegerOptions`).
pub struct ParseIntegerOptions {
    pub allow_sign: bool,

    pub static fn standard(): ParseIntegerOptions {
        return ParseIntegerOptions{ .allow_sign = true };
    }

    pub fn isValid(): bool {
        return true;
    }
}

/// Options for writing floating-point numbers (`WriteFloatOptions`).
pub struct WriteFloatOptions {
    pub decimal_point: u8,
    pub exponent: u8,
    pub trim_floats: bool,
    pub nan_string: []const u8,
    pub inf_string: []const u8,
    pub negative_exponent_break: i32,
    pub positive_exponent_break: i32,
    pub max_significant_digits: usize?,
    pub min_significant_digits: usize?,

    pub static fn standard(): WriteFloatOptions {
        return WriteFloatOptions{
            .decimal_point = '.',
            .exponent = 'e',
            .trim_floats = false,
            .nan_string = "NaN",
            .inf_string = "inf",
            .negative_exponent_break = -5,
            .positive_exponent_break = 9,
            .max_significant_digits = null,
            .min_significant_digits = null,
        };
    }

    pub static fn json(): WriteFloatOptions {
        return WriteFloatOptions{
            .decimal_point = '.',
            .exponent = 'e',
            .trim_floats = false,
            .nan_string = "null",
            .inf_string = "null",
            .negative_exponent_break = -5,
            .positive_exponent_break = 9,
            .max_significant_digits = null,
            .min_significant_digits = null,
        };
    }

    pub fn withTrimFloats(flag: bool): WriteFloatOptions {
        return WriteFloatOptions{
            .decimal_point = _.decimal_point,
            .exponent = _.exponent,
            .trim_floats = flag,
            .nan_string = _.nan_string,
            .inf_string = _.inf_string,
            .negative_exponent_break = _.negative_exponent_break,
            .positive_exponent_break = _.positive_exponent_break,
            .max_significant_digits = _.max_significant_digits,
            .min_significant_digits = _.min_significant_digits,
        };
    }

    pub fn withDecimalPoint(ch: u8): WriteFloatOptions {
        return WriteFloatOptions{
            .decimal_point = ch,
            .exponent = _.exponent,
            .trim_floats = _.trim_floats,
            .nan_string = _.nan_string,
            .inf_string = _.inf_string,
            .negative_exponent_break = _.negative_exponent_break,
            .positive_exponent_break = _.positive_exponent_break,
            .max_significant_digits = _.max_significant_digits,
            .min_significant_digits = _.min_significant_digits,
        };
    }

    pub fn withExponent(ch: u8): WriteFloatOptions {
        return WriteFloatOptions{
            .decimal_point = _.decimal_point,
            .exponent = ch,
            .trim_floats = _.trim_floats,
            .nan_string = _.nan_string,
            .inf_string = _.inf_string,
            .negative_exponent_break = _.negative_exponent_break,
            .positive_exponent_break = _.positive_exponent_break,
            .max_significant_digits = _.max_significant_digits,
            .min_significant_digits = _.min_significant_digits,
        };
    }

    pub fn withNanString(s: []const u8): WriteFloatOptions {
        return WriteFloatOptions{
            .decimal_point = _.decimal_point,
            .exponent = _.exponent,
            .trim_floats = _.trim_floats,
            .nan_string = s,
            .inf_string = _.inf_string,
            .negative_exponent_break = _.negative_exponent_break,
            .positive_exponent_break = _.positive_exponent_break,
            .max_significant_digits = _.max_significant_digits,
            .min_significant_digits = _.min_significant_digits,
        };
    }

    pub fn withInfString(s: []const u8): WriteFloatOptions {
        return WriteFloatOptions{
            .decimal_point = _.decimal_point,
            .exponent = _.exponent,
            .trim_floats = _.trim_floats,
            .nan_string = _.nan_string,
            .inf_string = s,
            .negative_exponent_break = _.negative_exponent_break,
            .positive_exponent_break = _.positive_exponent_break,
            .max_significant_digits = _.max_significant_digits,
            .min_significant_digits = _.min_significant_digits,
        };
    }
}

/// Options for writing integers (`WriteIntegerOptions`).
pub struct WriteIntegerOptions {
    pub uppercase: bool,

    pub static fn standard(): WriteIntegerOptions {
        return WriteIntegerOptions{ .uppercase = false };
    }

    pub fn withUppercase(flag: bool): WriteIntegerOptions {
        return WriteIntegerOptions{ .uppercase = flag };
    }
}

/// Convenience format preset constants mirroring `lexical::format`.
pub const FORMAT_STANDARD = NumberFormat.standard();
pub const FORMAT_JSON = NumberFormat.json();
pub const FORMAT_RUST = NumberFormat.rustLiteral();
pub const FORMAT_PYTHON = NumberFormat.pythonLiteral();
pub const FORMAT_CXX = NumberFormat.cxxLiteral();
pub const FORMAT_BINARY = NumberFormat.binary();
pub const FORMAT_OCTAL = NumberFormat.octal();
pub const FORMAT_HEX = NumberFormat.hex();

/// Check whether a `NumberFormat` is valid (`lexical::format_is_valid`).
pub fn formatIsValid(fmt: NumberFormat): bool {
    return fmt.isValid();
}

/// Return the validation `ErrorCode` for a `NumberFormat`, if invalid (`lexical::format_error`).
pub fn formatError(fmt: NumberFormat): ErrorCode? {
    return fmt.validate();
}

// ============================================================================
// Integer Parsing & Writing (backed by `packages/lexical-parse-float` & `packages/lexical-write-float`)
// ============================================================================

/// Parse a complete signed 64-bit integer from decimal ASCII bytes.
pub fn parseI64(bytes: []const u8): ParseResult(i64) {
    return parseI64WithFormat(bytes, FORMAT_STANDARD);
}

/// Parse a complete signed 64-bit integer using a custom `NumberFormat`.
pub fn parseI64WithFormat(bytes: []const u8, fmt: NumberFormat): ParseResult(i64) {
    if (bytes.len == 0) return ParseResult(i64).failure(ErrorCode.Empty, 0);
    if (!fmt.isValid()) return ParseResult(i64).failure(ErrorCode.InvalidRadix, 0);
    const res = parseI64PartialWithFormat(bytes, fmt);
    if (!res.ok) return res;
    if (res.count != bytes.len) {
        return ParseResult(i64).failure(ErrorCode.InvalidDigit, res.count);
    }
    return res;
}

/// Partially parse a signed 64-bit integer from decimal ASCII bytes, returning `(value, consumed)`.
pub fn parseI64Partial(bytes: []const u8): ParseResult(i64) {
    return parseI64PartialWithFormat(bytes, FORMAT_STANDARD);
}

/// Partially parse a signed 64-bit integer with custom `NumberFormat` (radix, separators, signs).
pub fn parseI64PartialWithFormat(bytes: []const u8, fmt: NumberFormat): ParseResult(i64) {
    if (bytes.len == 0) return ParseResult(i64).failure(ErrorCode.Empty, 0);
    const radix: u64 = fmt.mantissa_radix;
    if (radix < 2 or radix > 36) return ParseResult(i64).failure(ErrorCode.InvalidRadix, 0);

    let idx: usize = 0;
    let negative = false;
    if (bytes[idx] == '-') {
        negative = true;
        idx += 1;
    } else if (bytes[idx] == '+') {
        if (fmt.no_positive_mantissa_sign) {
            return ParseResult(i64).failure(ErrorCode.InvalidPositiveMantissaSign, 0);
        }
        idx += 1;
    } else if (fmt.required_mantissa_sign) {
        return ParseResult(i64).failure(ErrorCode.MissingMantissaSign, 0);
    }

    if (idx >= bytes.len) return ParseResult(i64).failure(ErrorCode.Empty, idx);
    if (fmt.no_integer_leading_zeros and bytes[idx] == '0' and idx + 1 < bytes.len) {
        if (digitValue(bytes[idx + 1], @intCast(radix)) != null) {
            return ParseResult(i64).failure(ErrorCode.InvalidLeadingZeros, idx);
        }
    }

    let acc: u64 = 0;
    let digits: usize = 0;
    let prev_sep = false;
    const limit: u64 = if (negative) 9223372036854775808 else 9223372036854775807;

    while (idx < bytes.len) {
        const ch = bytes[idx];
        if (fmt.digit_separator != 0 and fmt.integer_internal_digit_separator and ch == fmt.digit_separator) {
            if (digits == 0) return ParseResult(i64).failure(ErrorCode.InvalidDigitSeparator, idx);
            if (prev_sep and !fmt.consecutive_digit_separator) {
                return ParseResult(i64).failure(ErrorCode.InvalidDigitSeparator, idx);
            }
            prev_sep = true;
            idx += 1;
            continue;
        }
        const dv_opt = digitValue(ch, @intCast(radix));
        if (dv_opt == null) break;
        const dv: u64 = dv_opt.?;
        prev_sep = false;
        if (acc > (limit - dv) / radix) {
            return ParseResult(i64).failure(if (negative) ErrorCode.Underflow else ErrorCode.Overflow, idx);
        }
        acc = acc * radix + dv;
        digits += 1;
        idx += 1;
    }

    if (digits == 0) return ParseResult(i64).failure(ErrorCode.InvalidDigit, idx);
    if (prev_sep and !fmt.trailing_digit_separator) {
        return ParseResult(i64).failure(ErrorCode.InvalidDigitSeparator, idx - 1);
    }

    if (negative) {
        if (acc == 9223372036854775808) {
            return ParseResult(i64).success(std.math.minInt(i64), idx);
        }
        return ParseResult(i64).success(-@as(i64, @intCast(acc)), idx);
    }
    return ParseResult(i64).success(@intCast(acc), idx);
}

/// Parse a complete unsigned 64-bit integer from decimal ASCII bytes.
pub fn parseU64(bytes: []const u8): ParseResult(u64) {
    return parseU64WithFormat(bytes, FORMAT_STANDARD);
}

/// Parse a complete unsigned 64-bit integer with custom `NumberFormat`.
pub fn parseU64WithFormat(bytes: []const u8, fmt: NumberFormat): ParseResult(u64) {
    if (bytes.len == 0) return ParseResult(u64).failure(ErrorCode.Empty, 0);
    const res = parseU64PartialWithFormat(bytes, fmt);
    if (!res.ok) return res;
    if (res.count != bytes.len) return ParseResult(u64).failure(ErrorCode.InvalidDigit, res.count);
    return res;
}

/// Partially parse an unsigned 64-bit integer with custom `NumberFormat`.
pub fn parseU64PartialWithFormat(bytes: []const u8, fmt: NumberFormat): ParseResult(u64) {
    if (bytes.len == 0) return ParseResult(u64).failure(ErrorCode.Empty, 0);
    const radix: u64 = fmt.mantissa_radix;
    if (radix < 2 or radix > 36) return ParseResult(u64).failure(ErrorCode.InvalidRadix, 0);

    let idx: usize = 0;
    if (bytes[idx] == '+') {
        if (fmt.no_positive_mantissa_sign) {
            return ParseResult(u64).failure(ErrorCode.InvalidPositiveMantissaSign, 0);
        }
        idx += 1;
    } else if (bytes[idx] == '-') {
        return ParseResult(u64).failure(ErrorCode.InvalidDigit, 0);
    }

    let acc: u64 = 0;
    let digits: usize = 0;
    const max_u64: u64 = std.math.maxInt(u64);
    while (idx < bytes.len) {
        const ch = bytes[idx];
        if (fmt.digit_separator != 0 and fmt.integer_internal_digit_separator and ch == fmt.digit_separator) {
            if (digits == 0) return ParseResult(u64).failure(ErrorCode.InvalidDigitSeparator, idx);
            idx += 1;
            continue;
        }
        const dv_opt = digitValue(ch, @intCast(radix));
        if (dv_opt == null) break;
        const dv: u64 = dv_opt.?;
        if (acc > (max_u64 - dv) / radix) {
            return ParseResult(u64).failure(ErrorCode.Overflow, idx);
        }
        acc = acc * radix + dv;
        digits += 1;
        idx += 1;
    }
    if (digits == 0) return ParseResult(u64).failure(ErrorCode.InvalidDigit, idx);
    return ParseResult(u64).success(acc, idx);
}

/// Fast-path integer parsing delegating directly to `packages/lexical-parse-float`.
pub fn parseIntFast(bytes: []const u8, radix: u32): ParseResult(i64) {
    const r = lparse.parseIntRadix(bytes, radix);
    if (!r.ok) return ParseResult(i64).failure(ErrorCode.InvalidDigit, r.consumed);
    return ParseResult(i64).success(r.value, r.consumed);
}

// ============================================================================
// Floating-Point Parsing & Writing
// ============================================================================

/// Parse a complete `f64` from decimal ASCII bytes (`lexical::parse::<f64, _>`).
pub fn parseF64(bytes: []const u8): ParseResult(f64) {
    return parseF64WithOptions(bytes, FORMAT_STANDARD, ParseFloatOptions.standard());
}

/// Partially parse an `f64` from decimal ASCII bytes (`lexical::parse_partial::<f64, _>`).
pub fn parseF64Partial(bytes: []const u8): ParseResult(f64) {
    return parseF64PartialWithOptions(bytes, FORMAT_STANDARD, ParseFloatOptions.standard());
}

/// Parse a complete `f64` with custom `NumberFormat` and `ParseFloatOptions`.
pub fn parseF64WithOptions(bytes: []const u8, fmt: NumberFormat, opts: ParseFloatOptions): ParseResult(f64) {
    if (bytes.len == 0) return ParseResult(f64).failure(ErrorCode.Empty, 0);
    const res = parseF64PartialWithOptions(bytes, fmt, opts);
    if (!res.ok) return res;
    if (res.count != bytes.len) {
        return ParseResult(f64).failure(ErrorCode.InvalidDigit, res.count);
    }
    return res;
}

/// Partially parse an `f64` with custom `NumberFormat` and `ParseFloatOptions`.
pub fn parseF64PartialWithOptions(bytes: []const u8, fmt: NumberFormat, opts: ParseFloatOptions): ParseResult(f64) {
    if (bytes.len == 0) return ParseResult(f64).failure(ErrorCode.Empty, 0);
    if (!fmt.isValid()) return ParseResult(f64).failure(ErrorCode.InvalidRadix, 0);
    if (!opts.isValid()) return ParseResult(f64).failure(ErrorCode.InvalidDecimalPoint, 0);

    // Check sign constraints first.
    let idx: usize = 0;
    let neg = false;
    if (bytes[idx] == '-') {
        neg = true;
        idx += 1;
    } else if (bytes[idx] == '+') {
        if (fmt.no_positive_mantissa_sign) {
            return ParseResult(f64).failure(ErrorCode.InvalidPositiveMantissaSign, 0);
        }
        idx += 1;
    } else if (fmt.required_mantissa_sign) {
        return ParseResult(f64).failure(ErrorCode.MissingMantissaSign, 0);
    }

    if (idx >= bytes.len) return ParseResult(f64).failure(ErrorCode.Empty, idx);

    // Handle special non-finite values (NaN / inf / infinity).
    const rem = bytes[idx..];
    if (nlen := matchSpecialPrefix(rem, opts.nan_string, fmt.case_sensitive_special)) {
        if (fmt.no_special) return ParseResult(f64).failure(ErrorCode.InvalidSpecial, idx);
        return ParseResult(f64).success(std.math.nan(f64), idx + nlen);
    }
    if (ilen := matchSpecialPrefix(rem, opts.infinity_string, fmt.case_sensitive_special)) {
        if (fmt.no_special) return ParseResult(f64).failure(ErrorCode.InvalidSpecial, idx);
        return ParseResult(f64).success(if (neg) -std.math.inf(f64) else std.math.inf(f64), idx + ilen);
    }
    if (ilen := matchSpecialPrefix(rem, opts.inf_string, fmt.case_sensitive_special)) {
        if (fmt.no_special) return ParseResult(f64).failure(ErrorCode.InvalidSpecial, idx);
        return ParseResult(f64).success(if (neg) -std.math.inf(f64) else std.math.inf(f64), idx + ilen);
    }

    // Normalize custom decimal point, exponent char, and digit separators into a stack buffer for `lexical-parse-float`.
    let norm_buf: [256]u8 = undefined;
    let nlen: usize = 0;
    if (neg) {
        norm_buf[nlen] = '-';
        nlen += 1;
    }

    // Integer part
    let int_digits: usize = 0;
    const int_start = idx;
    while (idx < bytes.len and nlen < norm_buf.len) {
        const ch = bytes[idx];
        if (ch >= '0' and ch <= '9') {
            norm_buf[nlen] = ch;
            nlen += 1;
            int_digits += 1;
            idx += 1;
        } else if (fmt.digit_separator != 0 and fmt.integer_internal_digit_separator and ch == fmt.digit_separator and int_digits > 0) {
            idx += 1;
        } else {
            break;
        }
    }
    if (fmt.required_integer_digits and int_digits == 0) {
        return ParseResult(f64).failure(ErrorCode.EmptyInteger, int_start);
    }
    if (fmt.no_float_leading_zeros and int_digits > 1 and bytes[int_start] == '0') {
        return ParseResult(f64).failure(ErrorCode.InvalidLeadingZeros, int_start);
    }

    // Fractional part
    let frac_digits: usize = 0;
    let has_dot = false;
    if (idx < bytes.len and bytes[idx] == opts.decimal_point and nlen < norm_buf.len) {
        has_dot = true;
        norm_buf[nlen] = '.';
        nlen += 1;
        idx += 1;
        while (idx < bytes.len and nlen < norm_buf.len) {
            const ch = bytes[idx];
            if (ch >= '0' and ch <= '9') {
                norm_buf[nlen] = ch;
                nlen += 1;
                frac_digits += 1;
                idx += 1;
            } else if (fmt.digit_separator != 0 and fmt.fraction_internal_digit_separator and ch == fmt.digit_separator and frac_digits > 0) {
                idx += 1;
            } else {
                break;
            }
        }
        if (fmt.required_fraction_digits and frac_digits == 0) {
            return ParseResult(f64).failure(ErrorCode.EmptyFraction, idx);
        }
    }

    if (int_digits == 0 and frac_digits == 0) {
        return ParseResult(f64).failure(ErrorCode.EmptyMantissa, idx);
    }

    // Exponent part
    const exp_lower = toAsciiLower(opts.exponent);
    const exp_upper = toAsciiUpper(opts.exponent);
    if (idx < bytes.len and (bytes[idx] == exp_lower or bytes[idx] == exp_upper)) {
        if (fmt.no_exponent_notation) {
            return ParseResult(f64).failure(ErrorCode.InvalidExponent, idx);
        }
        if (fmt.no_exponent_without_fraction and !has_dot) {
            return ParseResult(f64).failure(ErrorCode.ExponentWithoutFraction, idx);
        }
        const saved_idx = idx;
        const saved_nlen = nlen;
        if (nlen < norm_buf.len) {
            norm_buf[nlen] = 'e';
            nlen += 1;
        }
        idx += 1;
        if (idx < bytes.len and (bytes[idx] == '+' or bytes[idx] == '-')) {
            if (bytes[idx] == '+' and fmt.no_positive_exponent_sign) {
                return ParseResult(f64).failure(ErrorCode.InvalidPositiveExponentSign, idx);
            }
            if (nlen < norm_buf.len) {
                norm_buf[nlen] = bytes[idx];
                nlen += 1;
            }
            idx += 1;
        } else if (fmt.required_exponent_sign) {
            return ParseResult(f64).failure(ErrorCode.MissingExponentSign, idx);
        }
        let exp_digits: usize = 0;
        while (idx < bytes.len and nlen < norm_buf.len) {
            const ch = bytes[idx];
            if (ch >= '0' and ch <= '9') {
                norm_buf[nlen] = ch;
                nlen += 1;
                exp_digits += 1;
                idx += 1;
            } else if (fmt.digit_separator != 0 and fmt.exponent_internal_digit_separator and ch == fmt.digit_separator and exp_digits > 0) {
                idx += 1;
            } else {
                break;
            }
        }
        if (exp_digits == 0) {
            if (fmt.required_exponent_digits) {
                return ParseResult(f64).failure(ErrorCode.EmptyExponent, saved_idx);
            }
            idx = saved_idx;
            nlen = saved_nlen;
        }
    }

    const parsed = lparse.parseFloat(norm_buf[0..nlen]);
    if (!parsed.ok) {
        return ParseResult(f64).failure(ErrorCode.InvalidDigit, idx);
    }
    return ParseResult(f64).success(parsed.value, idx);
}

/// Format an `i64` to a newly allocated decimal string (`lexical::to_string`).
pub fn i64ToString(allocator: std.mem.Allocator, value: i64): ![]u8 {
    return i64ToStringWithOptions(allocator, value, FORMAT_STANDARD, WriteIntegerOptions.standard());
}

/// Format an `i64` to a newly allocated string using custom `NumberFormat` radix and `WriteIntegerOptions`.
pub fn i64ToStringWithOptions(
    allocator: std.mem.Allocator,
    value: i64,
    fmt: NumberFormat,
    opts: WriteIntegerOptions,
): ![]u8 {
    let buf: [128]u8 = undefined;
    const n = lwrite.writeIntRadix(value, fmt.mantissa_radix, opts.uppercase, &buf);
    return unsafe { allocator.dupe(u8, buf[0..n]) };
}

/// Format a `u64` to a newly allocated decimal string (`lexical::to_string`).
pub fn u64ToString(allocator: std.mem.Allocator, value: u64): ![]u8 {
    return u64ToStringWithOptions(allocator, value, FORMAT_STANDARD, WriteIntegerOptions.standard());
}

/// Format a `u64` to a newly allocated string using custom `NumberFormat` radix and `WriteIntegerOptions`.
pub fn u64ToStringWithOptions(
    allocator: std.mem.Allocator,
    value: u64,
    fmt: NumberFormat,
    opts: WriteIntegerOptions,
): ![]u8 {
    let buf: [128]u8 = undefined;
    const n = lwrite.writeUintRadix(value, fmt.mantissa_radix, opts.uppercase, &buf);
    return unsafe { allocator.dupe(u8, buf[0..n]) };
}

/// Format an `f64` to a newly allocated shortest decimal string (`lexical::to_string`).
pub fn f64ToString(allocator: std.mem.Allocator, value: f64): ![]u8 {
    return f64ToStringWithOptions(allocator, value, WriteFloatOptions.standard());
}

/// Format an `f64` to a newly allocated string with custom `WriteFloatOptions` (trim floats, NaN/Inf, decimal point, exponent).
pub fn f64ToStringWithOptions(allocator: std.mem.Allocator, value: f64, opts: WriteFloatOptions): ![]u8 {
    if (std.math.isNan(value)) {
        return unsafe { allocator.dupe(u8, opts.nan_string) };
    }
    if (std.math.isInf(value)) {
        if (value < 0.0 and !std.mem.eql(u8, opts.inf_string, "null")) {
            return std.fmt.allocPrint(allocator, "-{s}", .{opts.inf_string});
        }
        return unsafe { allocator.dupe(u8, opts.inf_string) };
    }

    let raw = try std.fmt.allocPrint(allocator, "{d}", .{value});
    errdefer { unsafe { allocator.free(raw); } }

    // Ensure non-trimmed whole floats end with `.0` like Rust `lexical::to_string(0.0) == "0.0"`.
    let has_dot = std.mem.indexOfScalar(u8, raw, '.') != null;
    let has_exp = std.mem.indexOfScalar(u8, raw, 'e') != null or std.mem.indexOfScalar(u8, raw, 'E') != null;
    if (!opts.trim_floats and !has_dot and !has_exp) {
        const with_zero = try std.fmt.allocPrint(allocator, "{s}.0", .{raw});
        unsafe { allocator.free(raw); }
        raw = with_zero;
        has_dot = true;
    } else if (opts.trim_floats and has_dot and !has_exp) {
        let end = raw.len;
        while (end > 0 and raw[end - 1] == '0') {
            end -= 1;
        }
        if (end > 0 and raw[end - 1] == '.') {
            end -= 1;
        }
        if (end != raw.len) {
            const trimmed = try unsafe { allocator.dupe(u8, raw[0..end]) };
            unsafe { allocator.free(raw); }
            raw = trimmed;
        }
    }

    if (opts.decimal_point != '.' or opts.exponent != 'e') {
        let i: usize = 0;
        while (i < raw.len) {
            if (raw[i] == '.') raw[i] = opts.decimal_point;
            if (raw[i] == 'e' or raw[i] == 'E') raw[i] = opts.exponent;
            i += 1;
        }
    }

    return raw;
}

/// Write an `i64` directly into a caller-supplied byte slice, returning the written subslice.
pub fn writeI64ToSlice(value: i64, radix: u32, buf: []u8): []u8 {
    const n = lwrite.writeIntRadix(value, radix, false, buf);
    return buf[0..n];
}

/// Write a `u64` directly into a caller-supplied byte slice, returning the written subslice.
pub fn writeU64ToSlice(value: u64, radix: u32, buf: []u8): []u8 {
    const n = lwrite.writeUintRadix(value, radix, false, buf);
    return buf[0..n];
}

/// Write an `f64` with fixed decimal places directly into `buf`, backed by `packages/lexical-write-float`.
pub fn writeF64FixedToSlice(value: f64, decimals: u8, buf: []u8): []u8 {
    const n = lwrite.writeFloatFixed(value, decimals, buf);
    return buf[0..n];
}

// ============================================================================
// Internal ASCII Helpers
// ============================================================================

fn digitValue(ch: u8, radix: u8): u8? {
    let v: u8 = 255;
    if (ch >= '0' and ch <= '9') {
        v = ch - '0';
    } else if (ch >= 'a' and ch <= 'z') {
        v = ch - 'a' + 10;
    } else if (ch >= 'A' and ch <= 'Z') {
        v = ch - 'A' + 10;
    }
    if (v < radix) return v;
    return null;
}

fn toAsciiLower(ch: u8): u8 {
    if (ch >= 'A' and ch <= 'Z') return ch + 32;
    return ch;
}

fn toAsciiUpper(ch: u8): u8 {
    if (ch >= 'a' and ch <= 'z') return ch - 32;
    return ch;
}

fn matchSpecialPrefix(input: []const u8, expected_opt: ([]const u8)?, case_sensitive: bool): usize? {
    const expected = expected_opt orelse return null;
    if (expected.len == 0 or input.len < expected.len) return null;
    let i: usize = 0;
    while (i < expected.len) {
        if (case_sensitive) {
            if (input[i] != expected[i]) return null;
        } else {
            if (toAsciiLower(input[i]) != toAsciiLower(expected[i])) return null;
        }
        i += 1;
    }
    return expected.len;
}
