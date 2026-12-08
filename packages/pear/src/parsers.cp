// Primitive parsers for PearStr and PearBytes.
// Mirrors crates.io/pear src/parsers.rs.

const std = @import("std");
import { ParserInfo, Expected, PearErr } from "./error.cp";
import { PearStr, PearBytes } from "./pear.cp";

// --- String / UTF-8 character parsers ---

/// Eats the current character if it equals `expected`.
pub fn eat(input: *PearStr, expected: u21): !u21 {
    const info = ParserInfo.init("eat", true);
    input.enter(info);
    if (ch := input.cursor.eatChar(expected)) {
        input.exit(true);
        return ch;
    }
    const found = input.cursor.token();
    input.exit(false);
    return input.fail(info, Expected.tokenChar(expected, found), error.UnexpectedToken);
}

/// Eats the current character if `cond(ch)` returns true.
pub fn eatIf(input: *PearStr, cond: fn (u21) bool): !u21 {
    const info = ParserInfo.init("eat_if", true);
    input.enter(info);
    if (ch := input.cursor.eatCharIf(cond)) {
        input.exit(true);
        return ch;
    }
    const found = input.cursor.token();
    input.exit(false);
    return input.fail(info, Expected.tokenChar(null, found), error.UnexpectedToken);
}

/// Eats the current character unconditionally; fails at EOF.
pub fn eatAny(input: *PearStr): !u21 {
    const info = ParserInfo.init("eat_any", true);
    input.enter(info);
    if (ch := input.cursor.eatAnyChar()) {
        input.exit(true);
        return ch;
    }
    input.exit(false);
    return input.fail(info, Expected.tokenChar(null, null), error.UnexpectedEof);
}

/// Skips the current character unconditionally; fails at EOF.
pub fn skipAny(input: *PearStr): !void {
    * = try eatAny(input);
}

/// Eats the exact slice `expected` at the current cursor position.
pub fn eatSlice(input: *PearStr, expected: string): !string {
    const info = ParserInfo.init("eat_slice", true);
    input.enter(info);
    if (sl := input.cursor.eatExactSlice(expected)) {
        input.exit(true);
        return sl;
    }
    const found = input.cursor.slice(expected.len);
    input.exit(false);
    return input.fail(info, Expected.slice(expected, found), error.UnexpectedSlice);
}

/// Succeeds without consuming if the next character equals `expected`.
pub fn peek(input: *PearStr, expected: u21): !void {
    const info = ParserInfo.init("peek", true);
    if (ch := input.cursor.token()) {
        if (ch == expected) {
            return;
        }
        return input.fail(info, Expected.tokenChar(expected, ch), error.UnexpectedToken);
    }
    return input.fail(info, Expected.tokenChar(expected, null), error.UnexpectedEof);
}

/// Succeeds without consuming and returns the next character if `cond(ch)` holds.
pub fn peekIfCopy(input: *PearStr, cond: fn (u21) bool): !u21 {
    const info = ParserInfo.init("peek_if_copy", true);
    if (ch := input.cursor.token()) {
        if (cond(ch)) {
            return ch;
        }
        return input.fail(info, Expected.tokenChar(null, ch), error.UnexpectedToken);
    }
    return input.fail(info, Expected.tokenChar(null, null), error.UnexpectedEof);
}

/// Succeeds without consuming if `cond(ch)` holds for the next character.
pub fn peekIf(input: *PearStr, cond: fn (u21) bool): !void {
    * = try peekIfCopy(input, cond);
}

/// Succeeds without consuming if the next bytes equal `expected`.
pub fn peekSlice(input: *PearStr, expected: string): !void {
    const info = ParserInfo.init("peek_slice", true);
    if (sl := input.cursor.slice(expected.len)) {
        if (std.mem.eql(u8, sl, expected)) {
            return;
        }
        return input.fail(info, Expected.slice(expected, sl), error.UnexpectedSlice);
    }
    return input.fail(info, Expected.slice(expected, null), error.UnexpectedEof);
}

/// Succeeds without consuming if `cond(slice)` holds for the next `n` bytes.
pub fn peekSliceIf(input: *PearStr, n: usize, cond: fn (string) bool): !string {
    const info = ParserInfo.init("peek_slice_if", true);
    if (sl := input.cursor.slice(n)) {
        if (cond(sl)) {
            return sl;
        }
        return input.fail(info, Expected.slice(null, sl), error.UnexpectedSlice);
    }
    return input.fail(info, Expected.slice(null, null), error.UnexpectedEof);
}

/// Peeks the next character without consuming; fails at EOF.
pub fn peekAny(input: *PearStr): !u21 {
    const info = ParserInfo.init("peek_any", true);
    if (ch := input.cursor.token()) {
        return ch;
    }
    return input.fail(info, Expected.tokenChar(null, null), error.UnexpectedEof);
}

/// Skips characters while `cond(ch)` holds and returns the count skipped.
pub fn skipWhile(input: *PearStr, cond: fn (u21) bool): usize {
    return input.cursor.skipWhileChars(cond);
}

/// Consumes 0 or more characters while `cond(ch)` holds.
pub fn takeWhile(input: *PearStr, cond: fn (u21) bool): string {
    return input.cursor.takeWhileChars(cond);
}

/// Consumes 0 characters and returns an empty slice.
pub fn none(input: *PearStr): string {
    const p = input.cursor.pos;
    return input.cursor.source[p..p];
}

/// Consumes 1 or more characters while `cond(ch)` holds; fails if none matched.
pub fn takeSomeWhile(input: *PearStr, cond: fn (u21) bool): !string {
    const info = ParserInfo.init("take_some_while", true);
    const res = input.cursor.takeWhileChars(cond);
    if (res.len == 0) {
        return input.fail(info, Expected.tokenChar(null, input.cursor.token()), error.UnexpectedToken);
    }
    return res;
}

/// Consumes characters while `cond(ch)` holds until `untilCh` is reached (does not consume `untilCh`).
pub fn takeWhileUntil(input: *PearStr, cond: fn (u21) bool, untilCh: u21): string {
    const startPos = input.cursor.pos;
    while (ch := input.cursor.token()) {
        if (ch == untilCh or !cond(ch)) {
            break;
        }
        input.cursor.pos += input.cursor.nextCharByteLen();
    }
    return input.cursor.source[startPos..input.cursor.pos];
}

/// Consumes at least 1 character while `cond(ch)` holds until `untilCh` is reached.
pub fn takeSomeWhileUntil(input: *PearStr, cond: fn (u21) bool, untilCh: u21): !string {
    const info = ParserInfo.init("take_some_while_until", true);
    const res = takeWhileUntil(input, cond, untilCh);
    if (res.len == 0) {
        return input.fail(info, Expected.tokenChar(null, input.cursor.token()), error.UnexpectedToken);
    }
    return res;
}

/// Consumes characters until `delim` slice is found (does not consume `delim`).
pub fn takeUntilSlice(input: *PearStr, delim: string): string {
    const startPos = input.cursor.pos;
    while (!input.cursor.isEmpty()) {
        if (sl := input.cursor.slice(delim.len)) {
            if (std.mem.eql(u8, sl, delim)) {
                break;
            }
        }
        input.cursor.pos += input.cursor.nextCharByteLen();
    }
    return input.cursor.source[startPos..input.cursor.pos];
}

/// Consumes characters while `cond(window)` holds on sliding windows of `n` bytes.
pub fn takeWhileWindow(input: *PearStr, n: usize, cond: fn (string) bool): string {
    const startPos = input.cursor.pos;
    while (sl := input.cursor.slice(n)) {
        if (!cond(sl)) {
            break;
        }
        input.cursor.pos += input.cursor.nextCharByteLen();
    }
    return input.cursor.source[startPos..input.cursor.pos];
}

/// Consumes at least 1 character while `cond(window)` holds on sliding windows of `n` bytes.
pub fn takeSomeWhileWindow(input: *PearStr, n: usize, cond: fn (string) bool): !string {
    const info = ParserInfo.init("take_some_while_window", true);
    const res = takeWhileWindow(input, n, cond);
    if (res.len == 0) {
        return input.fail(info, Expected.slice(null, input.cursor.slice(n)), error.UnexpectedSlice);
    }
    return res;
}

/// Consumes at most `n` characters (exact count required if `exact == true`).
pub fn takeN(input: *PearStr, n: usize): !string {
    const info = ParserInfo.init("take_n", true);
    const startPos = input.cursor.pos;
    let taken: usize = 0;
    while (taken < n) : (taken += 1) {
        if (input.cursor.eatAnyChar() == null) {
            input.cursor.pos = startPos;
            return input.fail(info, Expected.other("expected more tokens for take_n"), error.UnexpectedEof);
        }
    }
    return input.cursor.source[startPos..input.cursor.pos];
}

/// Consumes up to `n` characters while `cond(ch)` holds.
pub fn takeNWhile(input: *PearStr, n: usize, cond: fn (u21) bool): string {
    const startPos = input.cursor.pos;
    let taken: usize = 0;
    while (taken < n) : (taken += 1) {
        if (input.cursor.eatCharIf(cond) == null) {
            break;
        }
    }
    return input.cursor.source[startPos..input.cursor.pos];
}

/// Consumes exactly `n` characters and validates the resulting slice with `cond`.
pub fn takeNIf(input: *PearStr, n: usize, cond: fn (string) bool): !string {
    const info = ParserInfo.init("take_n_if", true);
    const startPos = input.cursor.pos;
    const res = try takeN(input, n);
    if (!cond(res)) {
        input.cursor.pos = startPos;
        return input.fail(info, Expected.slice(null, res), error.UnexpectedSlice);
    }
    return res;
}

/// Consumes `startCh`, then 0+ chars matching `cond`, then `endCh`; returns inner slice.
pub fn delimited(input: *PearStr, startCh: u21, cond: fn (u21) bool, endCh: u21): !string {
    const m = input.mark(ParserInfo.init("delimited", true));
    errdefer input.rewindTo(m);
    * = try eat(input, startCh);
    const inner = takeWhile(input, cond);
    * = try eat(input, endCh);
    return inner;
}

/// Consumes `startCh`, then 1+ chars matching `cond`, then `endCh`; returns inner slice.
pub fn delimitedSome(input: *PearStr, startCh: u21, cond: fn (u21) bool, endCh: u21): !string {
    const m = input.mark(ParserInfo.init("delimited_some", true));
    errdefer input.rewindTo(m);
    * = try eat(input, startCh);
    const inner = try takeSomeWhile(input, cond);
    * = try eat(input, endCh);
    return inner;
}

/// Consumes `startCh`, then chars matching `cond` until `endCh` (supports nested delimiters if `startCh != endCh`).
pub fn enclosed(input: *PearStr, startCh: u21, cond: fn (u21) bool, endCh: u21): !string {
    const info = ParserInfo.init("enclosed", true);
    const m = input.mark(info);
    errdefer input.rewindTo(m);
    * = try eat(input, startCh);
    const innerStart = input.cursor.pos;
    let depth: usize = 1;
    while (ch := input.cursor.token()) {
        if (ch == endCh) {
            depth -= 1;
            if (depth == 0) {
                const innerEnd = input.cursor.pos;
                input.cursor.pos += input.cursor.nextCharByteLen();
                return input.cursor.source[innerStart..innerEnd];
            }
            input.cursor.pos += input.cursor.nextCharByteLen();
        } else if (startCh != endCh and ch == startCh) {
            depth += 1;
            input.cursor.pos += input.cursor.nextCharByteLen();
        } else if (cond(ch)) {
            input.cursor.pos += input.cursor.nextCharByteLen();
        } else {
            input.rewindTo(m);
            return input.fail(info, Expected.tokenChar(endCh, ch), error.UnexpectedToken);
        }
    }
    input.rewindTo(m);
    return input.fail(info, Expected.tokenChar(endCh, null), error.UnexpectedEof);
}

/// Succeeds only if the input is at EOF.
pub fn eof(input: *PearStr): !void {
    const info = ParserInfo.init("eof", true);
    if (input.cursor.isEmpty()) {
        return;
    }
    if (ch := input.cursor.token()) {
        let tmp: [8]u8 = undefined;
        const n = std.unicode.utf8Encode(ch, &tmp) catch 0;
        return input.fail(info, Expected.eof(tmp[0..n]), error.ExpectedEof);
    }
    return input.fail(info, Expected.eof(null), error.ExpectedEof);
}

// --- Byte-slice primitive parsers ---

pub fn eatByte(input: *PearBytes, expected: u8): !u8 {
    const info = ParserInfo.init("eat_byte", true);
    if (b := input.cursor.eatByte(expected)) {
        return b;
    }
    return input.fail(info, Expected.tokenByte(expected, input.cursor.token()), error.UnexpectedToken);
}

pub fn eatByteIf(input: *PearBytes, cond: fn (u8) bool): !u8 {
    const info = ParserInfo.init("eat_byte_if", true);
    if (b := input.cursor.eatByteIf(cond)) {
        return b;
    }
    return input.fail(info, Expected.tokenByte(null, input.cursor.token()), error.UnexpectedToken);
}

pub fn eatAnyByte(input: *PearBytes): !u8 {
    const info = ParserInfo.init("eat_any_byte", true);
    if (b := input.cursor.eatAnyByte()) {
        return b;
    }
    return input.fail(info, Expected.tokenByte(null, null), error.UnexpectedEof);
}

pub fn eatBytes(input: *PearBytes, expected: []const u8): ![]const u8 {
    const info = ParserInfo.init("eat_bytes", true);
    if (sl := input.cursor.eatExactBytes(expected)) {
        return sl;
    }
    return input.fail(info, Expected.other("expected matching byte slice"), error.UnexpectedSlice);
}

pub fn takeWhileBytes(input: *PearBytes, cond: fn (u8) bool): []const u8 {
    return input.cursor.takeWhileBytes(cond);
}

pub fn takeSomeWhileBytes(input: *PearBytes, cond: fn (u8) bool): ![]const u8 {
    const info = ParserInfo.init("take_some_while_bytes", true);
    const res = input.cursor.takeWhileBytes(cond);
    if (res.len == 0) {
        return input.fail(info, Expected.tokenByte(null, input.cursor.token()), error.UnexpectedToken);
    }
    return res;
}

pub fn takeNBytes(input: *PearBytes, n: usize): ![]const u8 {
    const info = ParserInfo.init("take_n_bytes", true);
    if (input.cursor.remainingLen() < n) {
        return input.fail(info, Expected.other("not enough bytes remaining"), error.UnexpectedEof);
    }
    return input.cursor.advance(n);
}

pub fn eofBytes(input: *PearBytes): !void {
    const info = ParserInfo.init("eof_bytes", true);
    if (input.cursor.isEmpty()) {
        return;
    }
    return input.fail(info, Expected.eof(null), error.ExpectedEof);
}

/// Consumes bytes until `delim` is found (does not consume `delim`).
pub fn takeUntilBytes(input: *PearBytes, delim: []const u8): []const u8 {
    const startPos = input.cursor.pos;
    while (!input.cursor.isEmpty()) {
        if (sl := input.cursor.slice(delim.len)) {
            if (std.mem.eql(u8, sl, delim)) {
                break;
            }
        }
        input.cursor.pos += 1;
    }
    return input.cursor.data[startPos..input.cursor.pos];
}

/// Reads a big-endian u16 from `PearBytes`.
pub fn readU16Be(input: *PearBytes): !u16 {
    const bytes = try takeNBytes(input, 2);
    return std.mem.readInt(u16, bytes[0..2], .big);
}

/// Reads a little-endian u16 from `PearBytes`.
pub fn readU16Le(input: *PearBytes): !u16 {
    const bytes = try takeNBytes(input, 2);
    return std.mem.readInt(u16, bytes[0..2], .little);
}

/// Reads a big-endian u32 from `PearBytes`.
pub fn readU32Be(input: *PearBytes): !u32 {
    const bytes = try takeNBytes(input, 4);
    return std.mem.readInt(u32, bytes[0..4], .big);
}

/// Reads a little-endian u32 from `PearBytes`.
pub fn readU32Le(input: *PearBytes): !u32 {
    const bytes = try takeNBytes(input, 4);
    return std.mem.readInt(u32, bytes[0..4], .little);
}

/// Reads a big-endian u64 from `PearBytes`.
pub fn readU64Be(input: *PearBytes): !u64 {
    const bytes = try takeNBytes(input, 8);
    return std.mem.readInt(u64, bytes[0..8], .big);
}

/// Reads a little-endian u64 from `PearBytes`.
pub fn readU64Le(input: *PearBytes): !u64 {
    const bytes = try takeNBytes(input, 8);
    return std.mem.readInt(u64, bytes[0..8], .little);
}

/// Parses a length-prefixed byte slice (u16 big-endian length header).
pub fn readLenPrefixedBytes16(input: *PearBytes): ![]const u8 {
    const m = input.mark(ParserInfo.init("read_len_prefixed_16", true));
    errdefer input.rewindTo(m);
    const n = try readU16Be(input);
    return takeNBytes(input, @as(usize, n));
}

/// Parses a double-quoted string with backslash escapes into an allocated buffer.
pub fn parseEscapedString(allocator: std.mem.Allocator, input: *PearStr): ![]u8 {
    const info = ParserInfo.init("parse_escaped_string", false);
    input.enter(info);
    const m = input.mark(info);
    errdefer {
        input.rewindTo(m);
        input.exit(false);
    }
    * = try eat(input, '"');
    let out = std.ArrayListUnmanaged(u8).empty;
    errdefer out.deinit(allocator);
    while (ch := input.cursor.eatAnyChar()) {
        if (ch == '"') {
            input.exit(true);
            return out.toOwnedSlice(allocator);
        }
        if (ch == '\\') {
            const esc = input.cursor.eatAnyChar() orelse return input.fail(info, Expected.other("unterminated escape sequence"), error.UnexpectedEof);
            const byte: u8 = switch (esc) {
                'n' => '\n',
                'r' => '\r',
                't' => '\t',
                '\\' => '\\',
                '"' => '"',
                '0' => 0,
                else => return input.fail(info, Expected.other("unknown escape sequence"), error.UnexpectedToken),
            };
            try out.append(allocator, byte);
        } else {
            let tmp: [4]u8 = undefined;
            const n = std.unicode.utf8Encode(ch, &tmp) catch 0;
            try out.appendSlice(allocator, tmp[0..n]);
        }
    }
    return input.fail(info, Expected.tokenChar('"', null), error.UnexpectedEof);
}

/// Parses a single line up to `\n` or `\r\n` (consuming the line terminator if present).
pub fn parseLine(input: *PearStr): !string {
    const info = ParserInfo.init("parse_line", false);
    if (input.isEmpty()) {
        return input.fail(info, Expected.other("expected line"), error.UnexpectedEof);
    }
    const startPos = input.cursor.pos;
    while (ch := input.cursor.token()) {
        if (ch == '\n' or ch == '\r') {
            break;
        }
        input.cursor.pos += input.cursor.nextCharByteLen();
    }
    const lineEnd = input.cursor.pos;
    if (ch := input.cursor.token()) {
        if (ch == '\r') {
            * = input.cursor.eatAnyChar();
            if (next := input.cursor.token()) {
                if (next == '\n') {
                    * = input.cursor.eatAnyChar();
                }
            }
        } else if (ch == '\n') {
            * = input.cursor.eatAnyChar();
        }
    }
    return input.cursor.source[startPos..lineEnd];
}
