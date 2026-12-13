// konst/src/parsing.cp — Const Parser state machine (strip, split, trim, skip, parse integers/bool/ident/quoted).
// Ported 1:1 from crates.io/konst@0.4.3 (`src/parsing.rs`, `src/parsing/non_parsing_methods.rs`, `src/parsing/get_parser.rs`).

import { Ordering, eqBytes, cmpBytes } from "./ordering.cp";
import {
    ParseDirection,
    ParseError,
    ParseErrorKind,
    ParseResult,
    digitValue,
    parseBool,
    parseU8 as prim_parseU8,
    parseU16 as prim_parseU16,
    parseU32 as prim_parseU32,
    parseU64 as prim_parseU64,
    parseUsize as prim_parseUsize,
    parseI8 as prim_parseI8,
    parseI16 as prim_parseI16,
    parseI32 as prim_parseI32,
    parseI64 as prim_parseI64,
    parseIsize as prim_parseIsize,
    parseU8Radix as prim_parseU8Radix,
    parseU16Radix as prim_parseU16Radix,
    parseU32Radix as prim_parseU32Radix,
    parseU64Radix as prim_parseU64Radix,
    parseUsizeRadix as prim_parseUsizeRadix,
    parseI8Radix as prim_parseI8Radix,
    parseI16Radix as prim_parseI16Radix,
    parseI32Radix as prim_parseI32Radix,
    parseI64Radix as prim_parseI64Radix,
    parseIsizeRadix as prim_parseIsizeRadix,
} from "./primitive_parse.cp";

fn isWsByte(c: u8): bool {
    return c == ' ' || c == '\t' || c == '\n' || c == '\r' || c == 0x0C;
}

pub struct Parser {
    str_data: []const u8 = "";
    parse_direction: ParseDirection = ParseDirection.FromStart;
    start_offset: usize = 0;

    pub static fn new(s: []const u8): Parser {
        return Parser{
            str_data: s,
            parse_direction: ParseDirection.FromStart,
            start_offset: 0,
        };
    }

    pub static fn fromStr(s: []const u8): Parser {
        return Parser.new(s);
    }

    pub fn copy(): Parser {
        return Parser{
            str_data: _.str_data,
            parse_direction: _.parse_direction,
            start_offset: _.start_offset,
        };
    }

    pub fn remainder(): []const u8 {
        return _.str_data;
    }

    pub fn len(): usize {
        return _.str_data.len;
    }

    pub fn isEmpty(): bool {
        return _.str_data.len == 0;
    }

    pub fn startOffset(): usize {
        return _.start_offset;
    }

    pub fn parseDirection(): ParseDirection {
        return _.parse_direction;
    }

    pub fn eq(other: Parser): bool {
        return eqBytes(_.str_data, other.str_data) && _.start_offset == other.start_offset;
    }

    pub fn cmp(other: Parser): Ordering {
        return cmpBytes(_.str_data, other.str_data);
    }

    pub fn skip(*_, byte_count: usize): *Parser {
        let n = byte_count;
        if (n > _.str_data.len) {
            n = _.str_data.len;
        }
        _.str_data = _.str_data[n .. _.str_data.len];
        _.start_offset += n;
        _.parse_direction = ParseDirection.FromStart;
        return _;
    }

    pub fn skipBack(*_, byte_count: usize): *Parser {
        let n = byte_count;
        if (n > _.str_data.len) {
            n = _.str_data.len;
        }
        _.str_data = _.str_data[0 .. _.str_data.len - n];
        _.parse_direction = ParseDirection.FromEnd;
        return _;
    }

    pub fn trim(*_): *Parser {
        * = _.trimStart();
        * = _.trimEnd();
        return _;
    }

    pub fn trimStart(*_): *Parser {
        let i: usize = 0;
        while (i < _.str_data.len && isWsByte(_.str_data[i])) {
            i += 1;
        }
        _.str_data = _.str_data[i .. _.str_data.len];
        _.start_offset += i;
        _.parse_direction = ParseDirection.FromStart;
        return _;
    }

    pub fn trimEnd(*_): *Parser {
        let end = _.str_data.len;
        while (end > 0 && isWsByte(_.str_data[end - 1])) {
            end -= 1;
        }
        _.str_data = _.str_data[0 .. end];
        _.parse_direction = ParseDirection.FromEnd;
        return _;
    }

    pub fn trimStartMatchesByte(*_, b: u8): *Parser {
        let i: usize = 0;
        while (i < _.str_data.len && _.str_data[i] == b) {
            i += 1;
        }
        _.str_data = _.str_data[i .. _.str_data.len];
        _.start_offset += i;
        _.parse_direction = ParseDirection.FromStart;
        return _;
    }

    pub fn trimEndMatchesByte(*_, b: u8): *Parser {
        let end = _.str_data.len;
        while (end > 0 && _.str_data[end - 1] == b) {
            end -= 1;
        }
        _.str_data = _.str_data[0 .. end];
        _.parse_direction = ParseDirection.FromEnd;
        return _;
    }

    pub fn stripPrefix(*_, prefix: []const u8): ParseResult<bool> {
        _.parse_direction = ParseDirection.FromStart;
        if (prefix.len <= _.str_data.len && eqBytes(_.str_data[0 .. prefix.len], prefix)) {
            _.str_data = _.str_data[prefix.len .. _.str_data.len];
            _.start_offset += prefix.len;
            return ParseResult<bool>.success(true);
        }
        return ParseResult<bool>.fail(ParseError.stripFailed(_.start_offset, ParseDirection.FromStart));
    }

    pub fn stripSuffix(*_, suffix: []const u8): ParseResult<bool> {
        _.parse_direction = ParseDirection.FromEnd;
        if (suffix.len <= _.str_data.len && eqBytes(_.str_data[_.str_data.len - suffix.len .. _.str_data.len], suffix)) {
            _.str_data = _.str_data[0 .. _.str_data.len - suffix.len];
            return ParseResult<bool>.success(true);
        }
        return ParseResult<bool>.fail(ParseError.stripFailed(_.start_offset + _.str_data.len, ParseDirection.FromEnd));
    }

    pub fn split(*_, delim: []const u8): ParseResult<[]const u8> {
        _.parse_direction = ParseDirection.FromStart;
        if (delim.len == 0) {
            return ParseResult<[]const u8>.success("");
        }
        let i: usize = 0;
        while (i + delim.len <= _.str_data.len) {
            if (eqBytes(_.str_data[i .. i + delim.len], delim)) {
                const before = _.str_data[0 .. i];
                _.str_data = _.str_data[i + delim.len .. _.str_data.len];
                _.start_offset += i + delim.len;
                return ParseResult<[]const u8>.success(before);
            }
            i += 1;
        }
        return ParseResult<[]const u8>.fail(ParseError.delimiterNotFound(_.start_offset));
    }

    pub fn splitLast(*_, delim: []const u8): ParseResult<[]const u8> {
        _.parse_direction = ParseDirection.FromEnd;
        if (delim.len == 0 || delim.len > _.str_data.len) {
            return ParseResult<[]const u8>.fail(ParseError.delimiterNotFound(_.start_offset));
        }
        let i = _.str_data.len - delim.len + 1;
        while (i > 0) {
            i -= 1;
            if (eqBytes(_.str_data[i .. i + delim.len], delim)) {
                const after = _.str_data[i + delim.len .. _.str_data.len];
                _.str_data = _.str_data[0 .. i];
                return ParseResult<[]const u8>.success(after);
            }
        }
        return ParseResult<[]const u8>.fail(ParseError.delimiterNotFound(_.start_offset));
    }

    pub fn splitKeep(*_, delim: []const u8): ParseResult<[]const u8> {
        _.parse_direction = ParseDirection.FromStart;
        if (delim.len == 0) {
            return ParseResult<[]const u8>.success("");
        }
        let i: usize = 0;
        while (i + delim.len <= _.str_data.len) {
            if (eqBytes(_.str_data[i .. i + delim.len], delim)) {
                const before = _.str_data[0 .. i];
                _.str_data = _.str_data[i .. _.str_data.len];
                _.start_offset += i;
                return ParseResult<[]const u8>.success(before);
            }
            i += 1;
        }
        return ParseResult<[]const u8>.fail(ParseError.delimiterNotFound(_.start_offset));
    }

    pub fn splitOrRemaining(*_, delim: []const u8): []const u8 {
        const res = _.split(delim);
        if (res.ok) {
            return res.value;
        }
        const rem = _.str_data;
        _.start_offset += _.str_data.len;
        _.str_data = "";
        return rem;
    }

    fn takeIntToken(*_, signed: bool, radix: u32): []const u8 {
        let i: usize = 0;
        if (i < _.str_data.len && (_.str_data[i] == '+' || (signed && _.str_data[i] == '-'))) {
            i = 1;
        }
        while (i < _.str_data.len) {
            if (d := digitValue(_.str_data[i])) {
                if (u32(d) < radix) {
                    i += 1;
                    continue;
                }
            }
            break;
        }
        const tok = _.str_data[0 .. i];
        _.str_data = _.str_data[i .. _.str_data.len];
        _.start_offset += i;
        return tok;
    }

    pub fn parseU8(*_): ParseResult<u8> { return prim_parseU8(_.takeIntToken(false, 10)); }
    pub fn parseU16(*_): ParseResult<u16> { return prim_parseU16(_.takeIntToken(false, 10)); }
    pub fn parseU32(*_): ParseResult<u32> { return prim_parseU32(_.takeIntToken(false, 10)); }
    pub fn parseU64(*_): ParseResult<u64> { return prim_parseU64(_.takeIntToken(false, 10)); }
    pub fn parseUsize(*_): ParseResult<usize> { return prim_parseUsize(_.takeIntToken(false, 10)); }
    pub fn parseI8(*_): ParseResult<i8> { return prim_parseI8(_.takeIntToken(true, 10)); }
    pub fn parseI16(*_): ParseResult<i16> { return prim_parseI16(_.takeIntToken(true, 10)); }
    pub fn parseI32(*_): ParseResult<i32> { return prim_parseI32(_.takeIntToken(true, 10)); }
    pub fn parseI64(*_): ParseResult<i64> { return prim_parseI64(_.takeIntToken(true, 10)); }
    pub fn parseIsize(*_): ParseResult<isize> { return prim_parseIsize(_.takeIntToken(true, 10)); }

    pub fn parseU8Radix(*_, radix: u32): ParseResult<u8> { return prim_parseU8Radix(_.takeIntToken(false, radix), radix); }
    pub fn parseU16Radix(*_, radix: u32): ParseResult<u16> { return prim_parseU16Radix(_.takeIntToken(false, radix), radix); }
    pub fn parseU32Radix(*_, radix: u32): ParseResult<u32> { return prim_parseU32Radix(_.takeIntToken(false, radix), radix); }
    pub fn parseU64Radix(*_, radix: u32): ParseResult<u64> { return prim_parseU64Radix(_.takeIntToken(false, radix), radix); }
    pub fn parseUsizeRadix(*_, radix: u32): ParseResult<usize> { return prim_parseUsizeRadix(_.takeIntToken(false, radix), radix); }
    pub fn parseI8Radix(*_, radix: u32): ParseResult<i8> { return prim_parseI8Radix(_.takeIntToken(true, radix), radix); }
    pub fn parseI16Radix(*_, radix: u32): ParseResult<i16> { return prim_parseI16Radix(_.takeIntToken(true, radix), radix); }
    pub fn parseI32Radix(*_, radix: u32): ParseResult<i32> { return prim_parseI32Radix(_.takeIntToken(true, radix), radix); }
    pub fn parseI64Radix(*_, radix: u32): ParseResult<i64> { return prim_parseI64Radix(_.takeIntToken(true, radix), radix); }
    pub fn parseIsizeRadix(*_, radix: u32): ParseResult<isize> { return prim_parseIsizeRadix(_.takeIntToken(true, radix), radix); }

    pub fn parseBool(*_): ParseResult<bool> {
        if (_.str_data.len >= 4 && eqBytes(_.str_data[0 .. 4], "true")) {
            _.str_data = _.str_data[4 .. _.str_data.len];
            _.start_offset += 4;
            return ParseResult<bool>.success(true);
        }
        if (_.str_data.len >= 5 && eqBytes(_.str_data[0 .. 5], "false")) {
            _.str_data = _.str_data[5 .. _.str_data.len];
            _.start_offset += 5;
            return ParseResult<bool>.success(false);
        }
        return ParseResult<bool>.fail(ParseError.parseBool(_.start_offset));
    }

    pub fn parseIdent(*_): ParseResult<[]const u8> {
        if (_.str_data.len == 0) {
            return ParseResult<[]const u8>.fail(ParseError.emptyInput(_.start_offset));
        }
        const c0 = _.str_data[0];
        if (!((c0 >= 'a' && c0 <= 'z') || (c0 >= 'A' && c0 <= 'Z') || c0 == '_')) {
            return ParseResult<[]const u8>.fail(ParseError.new(ParseErrorKind.Other, _.start_offset, ParseDirection.FromStart, "expected identifier"));
        }
        let i: usize = 1;
        while (i < _.str_data.len) {
            const c = _.str_data[i];
            if ((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '_') {
                i += 1;
            } else {
                break;
            }
        }
        const id = _.str_data[0 .. i];
        _.str_data = _.str_data[i .. _.str_data.len];
        _.start_offset += i;
        return ParseResult<[]const u8>.success(id);
    }
}
