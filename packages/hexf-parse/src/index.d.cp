// Type definitions for CP

export error ParseHexfError { Empty, Invalid, Inexact }

export enum ParseHexfErrorKind {
    Empty,
    Invalid,
    Inexact
}

export class ParseHexfErrorInfo {
    kind: ParseHexfErrorKind,
    fn fromError(err: ParseHexfError): ParseHexfErrorInfo;
    fn text(): &[]u8;
    fn description(): &[]u8;
    fn eql(other: ParseHexfErrorInfo): bool;
}

export fn errorText(err: ParseHexfError): &[]u8;
export class ParsedHexf {
    negative: bool,
    mantissa: u64,
    exponent: isize,
}

export fn hexDigit(c: u8): u8?;
export fn checkedAddIsize(a: isize, b: isize): isize?;
export fn checkedSubIsize(a: isize, b: isize): isize?;
export fn checkedMulIsize(a: isize, b: isize): isize?;
export fn parse(input: &[]u8, allow_underscore: bool): ParsedHexf ! ParseHexfError;
export fn convertHexf(comptime F: type, comptime min_exp: isize, comptime max_exp: isize, comptime mantissa_digits: isize, negative: bool, raw_mantissa: u64, raw_exponent: isize): F ! ParseHexfError;
export fn convertHexf32(negative: bool, mantissa: u64, exponent: isize): f32 ! ParseHexfError;
export fn convertHexf64(negative: bool, mantissa: u64, exponent: isize): f64 ! ParseHexfError;
export fn parseHexf32(s: &[]u8, allow_underscore: bool): f32 ! ParseHexfError;
export fn parseHexf64(s: &[]u8, allow_underscore: bool): f64 ! ParseHexfError;
export fn parse_hexf32(s: &[]u8, allow_underscore: bool): f32 ! ParseHexfError;
export fn parse_hexf64(s: &[]u8, allow_underscore: bool): f64 ! ParseHexfError;
