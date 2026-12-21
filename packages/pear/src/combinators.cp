// Higher-order parser combinators and common character predicates.
// Mirrors crates.io/pear src/combinators.rs.

const std = @import("std");
import { ParserInfo, Expected } from "./error.cp";
import { PearStr } from "./pear.cp";
import { eat, skipWhile, eof } from "./parsers.cp";

// --- Common character predicates ---

pub fn isAsciiAlpha(ch: u21): bool {
    return (ch >= 'a' and ch <= 'z') or (ch >= 'A' and ch <= 'Z');
}

pub fn isAsciiDigit(ch: u21): bool {
    return ch >= '0' and ch <= '9';
}

pub fn isAsciiAlnum(ch: u21): bool {
    return isAsciiAlpha(ch) or isAsciiDigit(ch);
}

pub fn isAsciiHex(ch: u21): bool {
    return isAsciiDigit(ch) or (ch >= 'a' and ch <= 'f') or (ch >= 'A' and ch <= 'F');
}

pub fn isAsciiWhitespace(ch: u21): bool {
    return ch == ' ' or ch == '\t' or ch == '\r' or ch == '\n';
}

pub fn isInlineWhitespace(ch: u21): bool {
    return ch == ' ' or ch == '\t';
}

pub fn isNewline(ch: u21): bool {
    return ch == '\n' or ch == '\r';
}

pub fn isIdentStart(ch: u21): bool {
    return isAsciiAlpha(ch) or ch == '_';
}

pub fn isIdentContinue(ch: u21): bool {
    return isAsciiAlnum(ch) or ch == '_';
}

pub fn isAnyChar(ch: u21): bool {
    * = ch;
    return true;
}

pub fn isNotNewline(ch: u21): bool {
    return ch != '\n' and ch != '\r';
}

// --- Combinators ---

/// Runs parser `p`, returning `T?` and suppressing error emission on failure.
pub fn ok(comptime T: type, input: *PearStr, p: fn (*PearStr) anyerror!T): T? {
    const save = input.emitError;
    input.emitError = false;
    const res = p(input) catch {
        input.emitError = save;
        return null;
    };
    input.emitError = save;
    return res;
}

/// Runs parser `p`, returning `true` if it succeeded and `false` otherwise.
pub fn succeeds(comptime T: type, input: *PearStr, p: fn (*PearStr) anyerror!T): bool {
    return ok(T, input, p) != null;
}

/// Runs parser `p` with automatic rewind on failure; returns `T?`.
pub fn optional(comptime T: type, input: *PearStr, p: fn (*PearStr) anyerror!T): T? {
    const m = input.mark(ParserInfo.init("optional", true));
    if (val := ok(T, input, p)) {
        return val;
    }
    input.rewindTo(m);
    return null;
}

/// Skips characters matching `pred` before and after running `p`.
pub fn surrounded(comptime T: type, input: *PearStr, p: fn (*PearStr) anyerror!T, pred: fn (u21) bool): !T {
    * = skipWhile(input, pred);
    const out = try p(input);
    * = skipWhile(input, pred);
    return out;
}

/// Runs `p` repeatedly until EOF, returning the last parsed value.
pub fn lastOfMany(comptime T: type, input: *PearStr, p: fn (*PearStr) anyerror!T): !T {
    while (true) {
        const out = try p(input);
        if (input.isEmpty()) {
            return out;
        }
    }
}

/// Collects 0 or more results of `p` until EOF into an owned slice.
pub fn collect(comptime T: type, allocator: std.mem.Allocator, input: *PearStr, p: fn (*PearStr) anyerror!T): ![]T {
    let items = std.ArrayListUnmanaged(T).empty;
    errdefer items.deinit(allocator);
    while (!input.isEmpty()) {
        const val = try p(input);
        try items.append(allocator, val);
    }
    return items.toOwnedSlice(allocator);
}

/// Collects 1 or more results of `p` until EOF; fails if input is empty or `p` fails.
pub fn collectSome(comptime T: type, allocator: std.mem.Allocator, input: *PearStr, p: fn (*PearStr) anyerror!T): ![]T {
    let items = std.ArrayListUnmanaged(T).empty;
    errdefer items.deinit(allocator);
    while (true) {
        const val = try p(input);
        try items.append(allocator, val);
        if (input.isEmpty()) {
            break;
        }
    }
    return items.toOwnedSlice(allocator);
}

/// Greedily collects 0 or more results of `p`, rewinding and stopping when `p` fails.
pub fn tryCollect(comptime T: type, allocator: std.mem.Allocator, input: *PearStr, p: fn (*PearStr) anyerror!T): ![]T {
    let items = std.ArrayListUnmanaged(T).empty;
    errdefer items.deinit(allocator);
    while (!input.isEmpty()) {
        const m = input.mark(ParserInfo.init("try_collect", true));
        if (val := ok(T, input, p)) {
            try items.append(allocator, val);
        } else {
            input.rewindTo(m);
            break;
        }
    }
    return items.toOwnedSlice(allocator);
}

/// Parses a `sep`-separated series of `p` items (0 or more).
pub fn series(comptime T: type, allocator: std.mem.Allocator, input: *PearStr, p: fn (*PearStr) anyerror!T, sep: u21): ![]T {
    let items = std.ArrayListUnmanaged(T).empty;
    errdefer items.deinit(allocator);

    const firstMark = input.mark(ParserInfo.init("series", true));
    if (first := ok(T, input, p)) {
        try items.append(allocator, first);
    } else {
        input.rewindTo(firstMark);
        return items.toOwnedSlice(allocator);
    }

    while (true) {
        const m = input.mark(ParserInfo.init("series_sep", true));
        * = eat(input, sep) catch {
            input.rewindTo(m);
            break;
        };
        const nextVal = try p(input);
        try items.append(allocator, nextVal);
    }
    return items.toOwnedSlice(allocator);
}

/// Parses a `sep`-separated series of `p` items allowing an optional trailing `sep`.
pub fn trailingSeries(comptime T: type, allocator: std.mem.Allocator, input: *PearStr, p: fn (*PearStr) anyerror!T, sep: u21): ![]T {
    let items = std.ArrayListUnmanaged(T).empty;
    errdefer items.deinit(allocator);

    while (true) {
        const m = input.mark(ParserInfo.init("trailing_series", true));
        if (val := ok(T, input, p)) {
            try items.append(allocator, val);
        } else {
            input.rewindTo(m);
            break;
        }
        const sepMark = input.mark(ParserInfo.init("trailing_series_sep", true));
        * = eat(input, sep) catch {
            input.rewindTo(sepMark);
            break;
        };
    }
    return items.toOwnedSlice(allocator);
}

/// Parses `startCh`, then `sep`-separated `p` items (optional trailing sep), then `endCh`.
pub fn delimitedCollect(
    comptime T: type,
    allocator: std.mem.Allocator,
    input: *PearStr,
    startCh: u21,
    p: fn (*PearStr) anyerror!T,
    sep: u21,
    endCh: u21,
): ![]T {
    const m = input.mark(ParserInfo.init("delimited_collect", true));
    errdefer input.rewindTo(m);
    * = try eat(input, startCh);
    const items = try trailingSeries(T, allocator, input, p, sep);
    errdefer { unsafe { allocator.free(items); } }
    * = try eat(input, endCh);
    return items;
}

/// Tries `p1`, and if it fails rewinds and tries `p2`.
pub fn alt2(comptime T: type, input: *PearStr, p1: fn (*PearStr) anyerror!T, p2: fn (*PearStr) anyerror!T): !T {
    const m = input.mark(ParserInfo.init("alt2", true));
    if (v1 := ok(T, input, p1)) {
        return v1;
    }
    input.rewindTo(m);
    return p2(input);
}

/// Parses a signed base-10 integer from `PearStr`.
pub fn parseInt(input: *PearStr): !i64 {
    const info = ParserInfo.init("parse_int", false);
    input.enter(info);
    const m = input.mark(info);
    let neg = false;
    if (ch := input.cursor.token()) {
        if (ch == '-') {
            neg = true;
            * = input.cursor.eatAnyChar();
        } else if (ch == '+') {
            * = input.cursor.eatAnyChar();
        }
    }
    const digits = input.cursor.takeWhileChars(isAsciiDigit);
    if (digits.len == 0) {
        input.rewindTo(m);
        input.exit(false);
        return input.fail(info, Expected.other("expected integer digits"), error.ParseFailed);
    }
    const raw = std.fmt.parseInt(i64, digits, 10) catch {
        input.rewindTo(m);
        input.exit(false);
        return input.fail(info, Expected.other("integer overflow"), error.ParseFailed);
    };
    input.exit(true);
    return if (neg) -raw else raw;
}

/// Parses an identifier (`[A-Za-z_][A-Za-z0-9_]*`).
pub fn parseIdent(input: *PearStr): !string {
    const info = ParserInfo.init("parse_ident", false);
    input.enter(info);
    const m = input.mark(info);
    if (input.cursor.eatCharIf(isIdentStart) == null) {
        input.rewindTo(m);
        input.exit(false);
        return input.fail(info, Expected.other("expected identifier"), error.ParseFailed);
    }
    * = input.cursor.takeWhileChars(isIdentContinue);
    input.exit(true);
    return input.cursor.source[m..input.cursor.pos];
}

/// Parses a complete input using `p` and verifies EOF is reached.
pub fn parseAll(comptime T: type, input: *PearStr, p: fn (*PearStr) anyerror!T): !T {
    const val = try p(input);
    try eof(input);
    return val;
}

/// Parses an unsigned base-10 integer from `PearStr`.
pub fn parseU64(input: *PearStr): !u64 {
    const info = ParserInfo.init("parse_u64", false);
    input.enter(info);
    const m = input.mark(info);
    const digits = input.cursor.takeWhileChars(isAsciiDigit);
    if (digits.len == 0) {
        input.rewindTo(m);
        input.exit(false);
        return input.fail(info, Expected.other("expected unsigned digits"), error.ParseFailed);
    }
    const val = std.fmt.parseInt(u64, digits, 10) catch {
        input.rewindTo(m);
        input.exit(false);
        return input.fail(info, Expected.other("unsigned integer overflow"), error.ParseFailed);
    };
    input.exit(true);
    return val;
}

/// Parses a hexadecimal u64 (with optional `0x`/`0X` prefix).
pub fn parseHexU64(input: *PearStr): !u64 {
    const info = ParserInfo.init("parse_hex_u64", false);
    input.enter(info);
    const m = input.mark(info);
    if (sl := input.cursor.slice(2)) {
        if (std.mem.eql(u8, sl, "0x") or std.mem.eql(u8, sl, "0X")) {
            * = input.cursor.advance(2);
        }
    }
    const digits = input.cursor.takeWhileChars(isAsciiHex);
    if (digits.len == 0) {
        input.rewindTo(m);
        input.exit(false);
        return input.fail(info, Expected.other("expected hex digits"), error.ParseFailed);
    }
    const val = std.fmt.parseInt(u64, digits, 16) catch {
        input.rewindTo(m);
        input.exit(false);
        return input.fail(info, Expected.other("hex integer overflow"), error.ParseFailed);
    };
    input.exit(true);
    return val;
}

/// Parses a boolean literal (`true` or `false`).
pub fn parseBool(input: *PearStr): !bool {
    const info = ParserInfo.init("parse_bool", false);
    input.enter(info);
    if (input.cursor.eatExactSlice("true") != null) {
        input.exit(true);
        return true;
    }
    if (input.cursor.eatExactSlice("false") != null) {
        input.exit(true);
        return false;
    }
    input.exit(false);
    return input.fail(info, Expected.other("expected 'true' or 'false'"), error.ParseFailed);
}

/// Parses a floating-point number from `PearStr`.
pub fn parseFloat(input: *PearStr): !f64 {
    const info = ParserInfo.init("parse_float", false);
    input.enter(info);
    const m = input.mark(info);
    if (ch := input.cursor.token()) {
        if (ch == '-' or ch == '+') {
            * = input.cursor.eatAnyChar();
        }
    }
    const intPart = input.cursor.takeWhileChars(isAsciiDigit);
    let fracPart: string = "";
    if (ch := input.cursor.token()) {
        if (ch == '.') {
            * = input.cursor.eatAnyChar();
            fracPart = input.cursor.takeWhileChars(isAsciiDigit);
        }
    }
    if (intPart.len == 0 and fracPart.len == 0) {
        input.rewindTo(m);
        input.exit(false);
        return input.fail(info, Expected.other("expected float literal"), error.ParseFailed);
    }
    if (ch := input.cursor.token()) {
        if (ch == 'e' or ch == 'E') {
            * = input.cursor.eatAnyChar();
            if (sgn := input.cursor.token()) {
                if (sgn == '+' or sgn == '-') {
                    * = input.cursor.eatAnyChar();
                }
            }
            const expPart = input.cursor.takeWhileChars(isAsciiDigit);
            if (expPart.len == 0) {
                input.rewindTo(m);
                input.exit(false);
                return input.fail(info, Expected.other("expected float exponent"), error.ParseFailed);
            }
        }
    }
    const slice = input.cursor.source[m..input.cursor.pos];
    const val = std.fmt.parseFloat(f64, slice) catch {
        input.rewindTo(m);
        input.exit(false);
        return input.fail(info, Expected.other("invalid float"), error.ParseFailed);
    };
    input.exit(true);
    return val;
}

/// Skips all ASCII whitespace characters and returns the count skipped.
pub fn skipWhitespace(input: *PearStr): usize {
    return skipWhile(input, isAsciiWhitespace);
}

/// Parses `p` surrounded by optional ASCII whitespace.
pub fn wsSurrounded(comptime T: type, input: *PearStr, p: fn (*PearStr) anyerror!T): !T {
    return surrounded(T, input, p, isAsciiWhitespace);
}
