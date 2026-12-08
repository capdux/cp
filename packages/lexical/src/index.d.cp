// Type definitions for CP

import {  } from "../../lexical-parse-float/src/index.cp";
import {  } from "../../lexical-write-float/src/index.cp";
export enum ErrorCode {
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
    InvalidSpecial
}

export class Error {
    code: ErrorCode,
    index: usize,
    fn init(code: ErrorCode, index: usize): Error;
    fn isOverflow(): bool;
    fn isUnderflow(): bool;
    fn isInvalidDigit(): bool;
    fn isEmpty(): bool;
    fn message(): &[]u8;
}

export fn ParseResult(comptime T: type): type;
export class NumberFormat {
    mantissa_radix: u8,
    exponent_base: u8,
    exponent_radix: u8,
    digit_separator: u8,
    required_integer_digits: bool,
    required_fraction_digits: bool,
    required_exponent_digits: bool,
    required_mantissa_digits: bool,
    no_positive_mantissa_sign: bool,
    required_mantissa_sign: bool,
    no_exponent_notation: bool,
    no_positive_exponent_sign: bool,
    required_exponent_sign: bool,
    no_exponent_without_fraction: bool,
    no_special: bool,
    case_sensitive_special: bool,
    no_integer_leading_zeros: bool,
    no_float_leading_zeros: bool,
    integer_internal_digit_separator: bool,
    fraction_internal_digit_separator: bool,
    exponent_internal_digit_separator: bool,
    trailing_digit_separator: bool,
    consecutive_digit_separator: bool,
    base_prefix: u8,
    base_suffix: u8,
    fn standard(): NumberFormat;
    fn json(): NumberFormat;
    fn rustLiteral(): NumberFormat;
    fn pythonLiteral(): NumberFormat;
    fn cxxLiteral(): NumberFormat;
    fn withRadix(radix: u8): NumberFormat;
    fn binary(): NumberFormat;
    fn octal(): NumberFormat;
    fn hex(): NumberFormat;
    fn isValid(): bool;
    fn validate(): ErrorCode?;
    fn hasDigitSeparator(): bool;
}

export class NumberFormatBuilder {
    fmt: NumberFormat,
    fn init(): NumberFormatBuilder;
    fn radix(r: u8): NumberFormatBuilder;
    fn digitSeparator(sep: u8): NumberFormatBuilder;
    fn requiredIntegerDigits(flag: bool): NumberFormatBuilder;
    fn requiredFractionDigits(flag: bool): NumberFormatBuilder;
    fn noPositiveMantissaSign(flag: bool): NumberFormatBuilder;
    fn noSpecial(flag: bool): NumberFormatBuilder;
    fn noLeadingZeros(flag: bool): NumberFormatBuilder;
    fn buildStrict(): !NumberFormat;
}

export class ParseFloatOptions {
    exponent: u8,
    decimal_point: u8,
    lossy: bool,
    nan_string: (&[]u8)?,
    inf_string: (&[]u8)?,
    infinity_string: (&[]u8)?,
    fn standard(): ParseFloatOptions;
    fn json(): ParseFloatOptions;
    fn withExponent(ch: u8): ParseFloatOptions;
    fn withDecimalPoint(ch: u8): ParseFloatOptions;
    fn isValid(): bool;
}

export class ParseIntegerOptions {
    allow_sign: bool,
    fn standard(): ParseIntegerOptions;
    fn isValid(): bool;
}

export class WriteFloatOptions {
    decimal_point: u8,
    exponent: u8,
    trim_floats: bool,
    nan_string: &[]u8,
    inf_string: &[]u8,
    negative_exponent_break: i32,
    positive_exponent_break: i32,
    max_significant_digits: usize?,
    min_significant_digits: usize?,
    fn standard(): WriteFloatOptions;
    fn json(): WriteFloatOptions;
    fn withTrimFloats(flag: bool): WriteFloatOptions;
    fn withDecimalPoint(ch: u8): WriteFloatOptions;
    fn withExponent(ch: u8): WriteFloatOptions;
    fn withNanString(s: &[]u8): WriteFloatOptions;
    fn withInfString(s: &[]u8): WriteFloatOptions;
}

export class WriteIntegerOptions {
    uppercase: bool,
    fn standard(): WriteIntegerOptions;
    fn withUppercase(flag: bool): WriteIntegerOptions;
}

export fn formatIsValid(fmt: NumberFormat): bool;
export fn formatError(fmt: NumberFormat): ErrorCode?;
export fn parseI64(bytes: &[]u8): ParseResult(i64);
export fn parseI64WithFormat(bytes: &[]u8, fmt: NumberFormat): ParseResult(i64);
export fn parseI64Partial(bytes: &[]u8): ParseResult(i64);
export fn parseI64PartialWithFormat(bytes: &[]u8, fmt: NumberFormat): ParseResult(i64);
export fn parseU64(bytes: &[]u8): ParseResult(u64);
export fn parseU64WithFormat(bytes: &[]u8, fmt: NumberFormat): ParseResult(u64);
export fn parseU64PartialWithFormat(bytes: &[]u8, fmt: NumberFormat): ParseResult(u64);
export fn parseIntFast(bytes: &[]u8, radix: u32): ParseResult(i64);
export fn parseF64(bytes: &[]u8): ParseResult(f64);
export fn parseF64Partial(bytes: &[]u8): ParseResult(f64);
export fn parseF64WithOptions(bytes: &[]u8, fmt: NumberFormat, opts: ParseFloatOptions): ParseResult(f64);
export fn parseF64PartialWithOptions(bytes: &[]u8, fmt: NumberFormat, opts: ParseFloatOptions): ParseResult(f64);
export fn i64ToString(allocator: std.mem.Allocator, value: i64): ![]u8;
export fn i64ToStringWithOptions(allocator: std.mem.Allocator, value: i64, fmt: NumberFormat, opts: WriteIntegerOptions): ![]u8;
export fn u64ToString(allocator: std.mem.Allocator, value: u64): ![]u8;
export fn u64ToStringWithOptions(allocator: std.mem.Allocator, value: u64, fmt: NumberFormat, opts: WriteIntegerOptions): ![]u8;
export fn f64ToString(allocator: std.mem.Allocator, value: f64): ![]u8;
export fn f64ToStringWithOptions(allocator: std.mem.Allocator, value: f64, opts: WriteFloatOptions): ![]u8;
export fn writeI64ToSlice(value: i64, radix: u32, buf: []u8): []u8;
export fn writeU64ToSlice(value: u64, radix: u32, buf: []u8): []u8;
export fn writeF64FixedToSlice(value: f64, decimals: u8, buf: []u8): []u8;
export fn digitValue(ch: u8, radix: u8): u8?;
export fn toAsciiLower(ch: u8): u8;
export fn toAsciiUpper(ch: u8): u8;
export fn matchSpecialPrefix(input: &[]u8, expected_opt: (&[]u8)?, case_sensitive: bool): usize?;
