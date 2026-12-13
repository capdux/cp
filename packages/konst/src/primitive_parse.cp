// konst/src/primitive_parse.cp — Const primitive integer & bool parsing (decimal + arbitrary radix 2..36).
// Ported 1:1 from crates.io/konst@0.4.3 (`src/primitive/parse.rs`, `src/parsing/primitive_parsing.rs`, `src/parsing/parse_errors.rs`).

import { eqBytes } from "./ordering.cp";

pub enum ParseDirection {
    FromStart,
    FromEnd,
}

pub enum ParseErrorKind {
    ParseInteger,
    ParseBool,
    DelimiterNotFound,
    Strip,
    SplitExhausted,
    InvalidRadix,
    EmptyInput,
    Overflow,
    InvalidDigit,
    Other,
}

pub struct ParseError {
    kind: ParseErrorKind = ParseErrorKind.Other;
    offset: usize = 0;
    direction: ParseDirection = ParseDirection.FromStart;
    message: []const u8 = "";

    pub static fn new(kind: ParseErrorKind, offset: usize, direction: ParseDirection, msg: []const u8): ParseError {
        return ParseError{ kind: kind, offset: offset, direction: direction, message: msg };
    }

    pub static fn parseInteger(offset: usize, msg: []const u8): ParseError {
        return ParseError{ kind: ParseErrorKind.ParseInteger, offset: offset, message: msg };
    }

    pub static fn parseBool(offset: usize): ParseError {
        return ParseError{ kind: ParseErrorKind.ParseBool, offset: offset, message: "invalid bool literal" };
    }

    pub static fn stripFailed(offset: usize, dir: ParseDirection): ParseError {
        return ParseError{ kind: ParseErrorKind.Strip, offset: offset, direction: dir, message: "pattern not found" };
    }

    pub static fn delimiterNotFound(offset: usize): ParseError {
        return ParseError{ kind: ParseErrorKind.DelimiterNotFound, offset: offset, message: "delimiter not found" };
    }

    pub static fn overflow(offset: usize): ParseError {
        return ParseError{ kind: ParseErrorKind.Overflow, offset: offset, message: "integer overflow" };
    }

    pub static fn emptyInput(offset: usize): ParseError {
        return ParseError{ kind: ParseErrorKind.EmptyInput, offset: offset, message: "cannot parse integer from empty string" };
    }

    pub fn errorOffset(): usize { return _.offset; }
    pub fn errorDirection(): ParseDirection { return _.direction; }
    pub fn errorKind(): ParseErrorKind { return _.kind; }
}

pub struct ParseResult<T> {
    ok: bool = false;
    value: T = undefined;
    err: ParseError = ParseError{};

    pub static fn success(v: T): ParseResult<T> {
        return ParseResult<T>{ ok: true, value: v, err: ParseError{} };
    }

    pub static fn fail(e: ParseError): ParseResult<T> {
        return ParseResult<T>{ ok: false, value: undefined, err: e };
    }

    pub fn isOk(): bool { return _.ok; }
    pub fn isErr(): bool { return !_.ok; }
    pub fn unwrapOr(fallback: T): T { return if (_.ok) _.value else fallback; }
}

pub fn digitValue(c: u8): u8? {
    if (c >= '0' && c <= '9') { return c - '0'; }
    if (c >= 'a' && c <= 'z') { return c - 'a' + 10; }
    if (c >= 'A' && c <= 'Z') { return c - 'A' + 10; }
    return null;
}

pub fn parseBool(s: []const u8): ParseResult<bool> {
    if (eqBytes(s, "true")) { return ParseResult<bool>.success(true); }
    if (eqBytes(s, "false")) { return ParseResult<bool>.success(false); }
    return ParseResult<bool>.fail(ParseError.parseBool(0));
}

pub fn parseU8Radix(s: []const u8, radix: u32): ParseResult<u8> {
    if (radix < 2 || radix > 36) {
        return ParseResult<u8>.fail(ParseError.new(ParseErrorKind.InvalidRadix, 0, ParseDirection.FromStart, "radix must be in 2..=36"));
    }
    if (s.len == 0) { return ParseResult<u8>.fail(ParseError.emptyInput(0)); }
    let i: usize = 0;
    if (s[0] == '+') { i = 1; }
    if (i >= s.len) { return ParseResult<u8>.fail(ParseError.emptyInput(i)); }
    let acc: u64 = 0;
    const limit: u64 = 255;
    const rad: u64 = u64(radix);
    while (i < s.len) {
        const dv = digitValue(s[i]);
        if (d := dv) {
            if (u64(d) >= rad) {
                return ParseResult<u8>.fail(ParseError.parseInteger(i, "digit out of range for radix"));
            }
            if (acc > (limit - u64(d)) / rad) {
                return ParseResult<u8>.fail(ParseError.overflow(i));
            }
            acc = acc * rad + u64(d);
        } else {
            return ParseResult<u8>.fail(ParseError.parseInteger(i, "invalid digit"));
        }
        i += 1;
    }
    return ParseResult<u8>.success(u8(acc));
}
pub fn parseU8(s: []const u8): ParseResult<u8> { return parseU8Radix(s, 10); }
pub fn parseU8Hex(s: []const u8): ParseResult<u8> { return parseU8Radix(s, 16); }
pub fn parseU8Bin(s: []const u8): ParseResult<u8> { return parseU8Radix(s, 2); }
pub fn parseU8Oct(s: []const u8): ParseResult<u8> { return parseU8Radix(s, 8); }

pub fn parseU16Radix(s: []const u8, radix: u32): ParseResult<u16> {
    if (radix < 2 || radix > 36) {
        return ParseResult<u16>.fail(ParseError.new(ParseErrorKind.InvalidRadix, 0, ParseDirection.FromStart, "radix must be in 2..=36"));
    }
    if (s.len == 0) { return ParseResult<u16>.fail(ParseError.emptyInput(0)); }
    let i: usize = 0;
    if (s[0] == '+') { i = 1; }
    if (i >= s.len) { return ParseResult<u16>.fail(ParseError.emptyInput(i)); }
    let acc: u64 = 0;
    const limit: u64 = 65535;
    const rad: u64 = u64(radix);
    while (i < s.len) {
        const dv = digitValue(s[i]);
        if (d := dv) {
            if (u64(d) >= rad) {
                return ParseResult<u16>.fail(ParseError.parseInteger(i, "digit out of range for radix"));
            }
            if (acc > (limit - u64(d)) / rad) {
                return ParseResult<u16>.fail(ParseError.overflow(i));
            }
            acc = acc * rad + u64(d);
        } else {
            return ParseResult<u16>.fail(ParseError.parseInteger(i, "invalid digit"));
        }
        i += 1;
    }
    return ParseResult<u16>.success(u16(acc));
}
pub fn parseU16(s: []const u8): ParseResult<u16> { return parseU16Radix(s, 10); }
pub fn parseU16Hex(s: []const u8): ParseResult<u16> { return parseU16Radix(s, 16); }
pub fn parseU16Bin(s: []const u8): ParseResult<u16> { return parseU16Radix(s, 2); }
pub fn parseU16Oct(s: []const u8): ParseResult<u16> { return parseU16Radix(s, 8); }

pub fn parseU32Radix(s: []const u8, radix: u32): ParseResult<u32> {
    if (radix < 2 || radix > 36) {
        return ParseResult<u32>.fail(ParseError.new(ParseErrorKind.InvalidRadix, 0, ParseDirection.FromStart, "radix must be in 2..=36"));
    }
    if (s.len == 0) { return ParseResult<u32>.fail(ParseError.emptyInput(0)); }
    let i: usize = 0;
    if (s[0] == '+') { i = 1; }
    if (i >= s.len) { return ParseResult<u32>.fail(ParseError.emptyInput(i)); }
    let acc: u64 = 0;
    const limit: u64 = 4294967295;
    const rad: u64 = u64(radix);
    while (i < s.len) {
        const dv = digitValue(s[i]);
        if (d := dv) {
            if (u64(d) >= rad) {
                return ParseResult<u32>.fail(ParseError.parseInteger(i, "digit out of range for radix"));
            }
            if (acc > (limit - u64(d)) / rad) {
                return ParseResult<u32>.fail(ParseError.overflow(i));
            }
            acc = acc * rad + u64(d);
        } else {
            return ParseResult<u32>.fail(ParseError.parseInteger(i, "invalid digit"));
        }
        i += 1;
    }
    return ParseResult<u32>.success(u32(acc));
}
pub fn parseU32(s: []const u8): ParseResult<u32> { return parseU32Radix(s, 10); }
pub fn parseU32Hex(s: []const u8): ParseResult<u32> { return parseU32Radix(s, 16); }
pub fn parseU32Bin(s: []const u8): ParseResult<u32> { return parseU32Radix(s, 2); }
pub fn parseU32Oct(s: []const u8): ParseResult<u32> { return parseU32Radix(s, 8); }

pub fn parseU64Radix(s: []const u8, radix: u32): ParseResult<u64> {
    if (radix < 2 || radix > 36) {
        return ParseResult<u64>.fail(ParseError.new(ParseErrorKind.InvalidRadix, 0, ParseDirection.FromStart, "radix must be in 2..=36"));
    }
    if (s.len == 0) { return ParseResult<u64>.fail(ParseError.emptyInput(0)); }
    let i: usize = 0;
    if (s[0] == '+') { i = 1; }
    if (i >= s.len) { return ParseResult<u64>.fail(ParseError.emptyInput(i)); }
    let acc: u64 = 0;
    const limit: u64 = 18446744073709551615;
    const rad: u64 = u64(radix);
    while (i < s.len) {
        const dv = digitValue(s[i]);
        if (d := dv) {
            if (u64(d) >= rad) {
                return ParseResult<u64>.fail(ParseError.parseInteger(i, "digit out of range for radix"));
            }
            if (acc > (limit - u64(d)) / rad) {
                return ParseResult<u64>.fail(ParseError.overflow(i));
            }
            acc = acc * rad + u64(d);
        } else {
            return ParseResult<u64>.fail(ParseError.parseInteger(i, "invalid digit"));
        }
        i += 1;
    }
    return ParseResult<u64>.success(u64(acc));
}
pub fn parseU64(s: []const u8): ParseResult<u64> { return parseU64Radix(s, 10); }
pub fn parseU64Hex(s: []const u8): ParseResult<u64> { return parseU64Radix(s, 16); }
pub fn parseU64Bin(s: []const u8): ParseResult<u64> { return parseU64Radix(s, 2); }
pub fn parseU64Oct(s: []const u8): ParseResult<u64> { return parseU64Radix(s, 8); }

pub fn parseUsizeRadix(s: []const u8, radix: u32): ParseResult<usize> {
    if (radix < 2 || radix > 36) {
        return ParseResult<usize>.fail(ParseError.new(ParseErrorKind.InvalidRadix, 0, ParseDirection.FromStart, "radix must be in 2..=36"));
    }
    if (s.len == 0) { return ParseResult<usize>.fail(ParseError.emptyInput(0)); }
    let i: usize = 0;
    if (s[0] == '+') { i = 1; }
    if (i >= s.len) { return ParseResult<usize>.fail(ParseError.emptyInput(i)); }
    let acc: u64 = 0;
    const limit: u64 = 18446744073709551615;
    const rad: u64 = u64(radix);
    while (i < s.len) {
        const dv = digitValue(s[i]);
        if (d := dv) {
            if (u64(d) >= rad) {
                return ParseResult<usize>.fail(ParseError.parseInteger(i, "digit out of range for radix"));
            }
            if (acc > (limit - u64(d)) / rad) {
                return ParseResult<usize>.fail(ParseError.overflow(i));
            }
            acc = acc * rad + u64(d);
        } else {
            return ParseResult<usize>.fail(ParseError.parseInteger(i, "invalid digit"));
        }
        i += 1;
    }
    return ParseResult<usize>.success(usize(acc));
}
pub fn parseUsize(s: []const u8): ParseResult<usize> { return parseUsizeRadix(s, 10); }
pub fn parseUsizeHex(s: []const u8): ParseResult<usize> { return parseUsizeRadix(s, 16); }
pub fn parseUsizeBin(s: []const u8): ParseResult<usize> { return parseUsizeRadix(s, 2); }
pub fn parseUsizeOct(s: []const u8): ParseResult<usize> { return parseUsizeRadix(s, 8); }

pub fn parseI8Radix(s: []const u8, radix: u32): ParseResult<i8> {
    if (radix < 2 || radix > 36) {
        return ParseResult<i8>.fail(ParseError.new(ParseErrorKind.InvalidRadix, 0, ParseDirection.FromStart, "radix must be in 2..=36"));
    }
    if (s.len == 0) { return ParseResult<i8>.fail(ParseError.emptyInput(0)); }
    let i: usize = 0;
    let neg = false;
    if (s[0] == '-') {
        neg = true;
        i = 1;
    } else if (s[0] == '+') {
        i = 1;
    }
    if (i >= s.len) { return ParseResult<i8>.fail(ParseError.emptyInput(i)); }
    let acc: u64 = 0;
    const limit: u64 = if (neg) 128 else 127;
    const rad: u64 = u64(radix);
    while (i < s.len) {
        const dv = digitValue(s[i]);
        if (d := dv) {
            if (u64(d) >= rad) {
                return ParseResult<i8>.fail(ParseError.parseInteger(i, "digit out of range for radix"));
            }
            if (acc > (limit - u64(d)) / rad) {
                return ParseResult<i8>.fail(ParseError.overflow(i));
            }
            acc = acc * rad + u64(d);
        } else {
            return ParseResult<i8>.fail(ParseError.parseInteger(i, "invalid digit"));
        }
        i += 1;
    }
    if (neg) {
        if (acc == 128) { return ParseResult<i8>.success(-128); }
        return ParseResult<i8>.success(-i8(acc));
    }
    return ParseResult<i8>.success(i8(acc));
}
pub fn parseI8(s: []const u8): ParseResult<i8> { return parseI8Radix(s, 10); }
pub fn parseI8Hex(s: []const u8): ParseResult<i8> { return parseI8Radix(s, 16); }
pub fn parseI8Bin(s: []const u8): ParseResult<i8> { return parseI8Radix(s, 2); }
pub fn parseI8Oct(s: []const u8): ParseResult<i8> { return parseI8Radix(s, 8); }

pub fn parseI16Radix(s: []const u8, radix: u32): ParseResult<i16> {
    if (radix < 2 || radix > 36) {
        return ParseResult<i16>.fail(ParseError.new(ParseErrorKind.InvalidRadix, 0, ParseDirection.FromStart, "radix must be in 2..=36"));
    }
    if (s.len == 0) { return ParseResult<i16>.fail(ParseError.emptyInput(0)); }
    let i: usize = 0;
    let neg = false;
    if (s[0] == '-') {
        neg = true;
        i = 1;
    } else if (s[0] == '+') {
        i = 1;
    }
    if (i >= s.len) { return ParseResult<i16>.fail(ParseError.emptyInput(i)); }
    let acc: u64 = 0;
    const limit: u64 = if (neg) 32768 else 32767;
    const rad: u64 = u64(radix);
    while (i < s.len) {
        const dv = digitValue(s[i]);
        if (d := dv) {
            if (u64(d) >= rad) {
                return ParseResult<i16>.fail(ParseError.parseInteger(i, "digit out of range for radix"));
            }
            if (acc > (limit - u64(d)) / rad) {
                return ParseResult<i16>.fail(ParseError.overflow(i));
            }
            acc = acc * rad + u64(d);
        } else {
            return ParseResult<i16>.fail(ParseError.parseInteger(i, "invalid digit"));
        }
        i += 1;
    }
    if (neg) {
        if (acc == 32768) { return ParseResult<i16>.success(-32768); }
        return ParseResult<i16>.success(-i16(acc));
    }
    return ParseResult<i16>.success(i16(acc));
}
pub fn parseI16(s: []const u8): ParseResult<i16> { return parseI16Radix(s, 10); }
pub fn parseI16Hex(s: []const u8): ParseResult<i16> { return parseI16Radix(s, 16); }
pub fn parseI16Bin(s: []const u8): ParseResult<i16> { return parseI16Radix(s, 2); }
pub fn parseI16Oct(s: []const u8): ParseResult<i16> { return parseI16Radix(s, 8); }

pub fn parseI32Radix(s: []const u8, radix: u32): ParseResult<i32> {
    if (radix < 2 || radix > 36) {
        return ParseResult<i32>.fail(ParseError.new(ParseErrorKind.InvalidRadix, 0, ParseDirection.FromStart, "radix must be in 2..=36"));
    }
    if (s.len == 0) { return ParseResult<i32>.fail(ParseError.emptyInput(0)); }
    let i: usize = 0;
    let neg = false;
    if (s[0] == '-') {
        neg = true;
        i = 1;
    } else if (s[0] == '+') {
        i = 1;
    }
    if (i >= s.len) { return ParseResult<i32>.fail(ParseError.emptyInput(i)); }
    let acc: u64 = 0;
    const limit: u64 = if (neg) 2147483648 else 2147483647;
    const rad: u64 = u64(radix);
    while (i < s.len) {
        const dv = digitValue(s[i]);
        if (d := dv) {
            if (u64(d) >= rad) {
                return ParseResult<i32>.fail(ParseError.parseInteger(i, "digit out of range for radix"));
            }
            if (acc > (limit - u64(d)) / rad) {
                return ParseResult<i32>.fail(ParseError.overflow(i));
            }
            acc = acc * rad + u64(d);
        } else {
            return ParseResult<i32>.fail(ParseError.parseInteger(i, "invalid digit"));
        }
        i += 1;
    }
    if (neg) {
        if (acc == 2147483648) { return ParseResult<i32>.success(-2147483648); }
        return ParseResult<i32>.success(-i32(acc));
    }
    return ParseResult<i32>.success(i32(acc));
}
pub fn parseI32(s: []const u8): ParseResult<i32> { return parseI32Radix(s, 10); }
pub fn parseI32Hex(s: []const u8): ParseResult<i32> { return parseI32Radix(s, 16); }
pub fn parseI32Bin(s: []const u8): ParseResult<i32> { return parseI32Radix(s, 2); }
pub fn parseI32Oct(s: []const u8): ParseResult<i32> { return parseI32Radix(s, 8); }

pub fn parseI64Radix(s: []const u8, radix: u32): ParseResult<i64> {
    if (radix < 2 || radix > 36) {
        return ParseResult<i64>.fail(ParseError.new(ParseErrorKind.InvalidRadix, 0, ParseDirection.FromStart, "radix must be in 2..=36"));
    }
    if (s.len == 0) { return ParseResult<i64>.fail(ParseError.emptyInput(0)); }
    let i: usize = 0;
    let neg = false;
    if (s[0] == '-') {
        neg = true;
        i = 1;
    } else if (s[0] == '+') {
        i = 1;
    }
    if (i >= s.len) { return ParseResult<i64>.fail(ParseError.emptyInput(i)); }
    let acc: u64 = 0;
    const limit: u64 = if (neg) 9223372036854775808 else 9223372036854775807;
    const rad: u64 = u64(radix);
    while (i < s.len) {
        const dv = digitValue(s[i]);
        if (d := dv) {
            if (u64(d) >= rad) {
                return ParseResult<i64>.fail(ParseError.parseInteger(i, "digit out of range for radix"));
            }
            if (acc > (limit - u64(d)) / rad) {
                return ParseResult<i64>.fail(ParseError.overflow(i));
            }
            acc = acc * rad + u64(d);
        } else {
            return ParseResult<i64>.fail(ParseError.parseInteger(i, "invalid digit"));
        }
        i += 1;
    }
    if (neg) {
        if (acc == 9223372036854775808) { return ParseResult<i64>.success(-9223372036854775808); }
        return ParseResult<i64>.success(-i64(acc));
    }
    return ParseResult<i64>.success(i64(acc));
}
pub fn parseI64(s: []const u8): ParseResult<i64> { return parseI64Radix(s, 10); }
pub fn parseI64Hex(s: []const u8): ParseResult<i64> { return parseI64Radix(s, 16); }
pub fn parseI64Bin(s: []const u8): ParseResult<i64> { return parseI64Radix(s, 2); }
pub fn parseI64Oct(s: []const u8): ParseResult<i64> { return parseI64Radix(s, 8); }

pub fn parseIsizeRadix(s: []const u8, radix: u32): ParseResult<isize> {
    if (radix < 2 || radix > 36) {
        return ParseResult<isize>.fail(ParseError.new(ParseErrorKind.InvalidRadix, 0, ParseDirection.FromStart, "radix must be in 2..=36"));
    }
    if (s.len == 0) { return ParseResult<isize>.fail(ParseError.emptyInput(0)); }
    let i: usize = 0;
    let neg = false;
    if (s[0] == '-') {
        neg = true;
        i = 1;
    } else if (s[0] == '+') {
        i = 1;
    }
    if (i >= s.len) { return ParseResult<isize>.fail(ParseError.emptyInput(i)); }
    let acc: u64 = 0;
    const limit: u64 = if (neg) 9223372036854775808 else 9223372036854775807;
    const rad: u64 = u64(radix);
    while (i < s.len) {
        const dv = digitValue(s[i]);
        if (d := dv) {
            if (u64(d) >= rad) {
                return ParseResult<isize>.fail(ParseError.parseInteger(i, "digit out of range for radix"));
            }
            if (acc > (limit - u64(d)) / rad) {
                return ParseResult<isize>.fail(ParseError.overflow(i));
            }
            acc = acc * rad + u64(d);
        } else {
            return ParseResult<isize>.fail(ParseError.parseInteger(i, "invalid digit"));
        }
        i += 1;
    }
    if (neg) {
        if (acc == 9223372036854775808) { return ParseResult<isize>.success(-9223372036854775808); }
        return ParseResult<isize>.success(-isize(acc));
    }
    return ParseResult<isize>.success(isize(acc));
}
pub fn parseIsize(s: []const u8): ParseResult<isize> { return parseIsizeRadix(s, 10); }
pub fn parseIsizeHex(s: []const u8): ParseResult<isize> { return parseIsizeRadix(s, 16); }
pub fn parseIsizeBin(s: []const u8): ParseResult<isize> { return parseIsizeRadix(s, 2); }
pub fn parseIsizeOct(s: []const u8): ParseResult<isize> { return parseIsizeRadix(s, 8); }

