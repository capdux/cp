// Copyright 2018 the SVG Types Authors
// SPDX-License-Identifier: Apache-2.0 OR MIT
// Ported 1:1 from crates.io/svgtypes@0.16.2 (`src/stream.rs` + `src/number.rs`).

const std = @import("std");
import { SvgError } from "./error.cp";

/// Checks if a byte is a numeric sign (`+` or `-`).
pub fn isSign(b: u8): bool {
    return b == '+' || b == '-';
}

/// Checks if a byte is an ASCII decimal digit (`0..=9`).
pub fn isDigit(b: u8): bool {
    return b >= '0' && b <= '9';
}

/// Checks if a byte is an ASCII hexadecimal digit (`0..=9`, `A..=F`, `a..=f`).
pub fn isHexDigit(b: u8): bool {
    return (b >= '0' && b <= '9') || (b >= 'A' && b <= 'F') || (b >= 'a' && b <= 'f');
}

/// Checks if a byte is an XML whitespace character (`' '`, `\t`, `\n`, `\r`).
pub fn isSpace(b: u8): bool {
    return b == ' ' || b == '\t' || b == '\n' || b == '\r';
}

/// Checks if a byte is an ASCII ident character (`0-9`, `A-Z`, `a-z`, `-`, `_`).
pub fn isAsciiIdent(b: u8): bool {
    return (b >= '0' && b <= '9') || (b >= 'A' && b <= 'Z') || (b >= 'a' && b <= 'z') || b == '-' || b == '_';
}

/// Checks if a Unicode code point is a CSS non-ASCII ident code point.
/// See https://www.w3.org/TR/css-syntax-3/#non-ascii-ident-code-point
pub fn isNonAsciiIdent(cp: u21): bool {
    if (cp == 0x00B7) { return true; }
    if (cp >= 0x00C0 && cp <= 0x00D6) { return true; }
    if (cp >= 0x00D8 && cp <= 0x00F6) { return true; }
    if (cp >= 0x00F8 && cp <= 0x037D) { return true; }
    if (cp >= 0x037F && cp <= 0x1FFF) { return true; }
    if (cp == 0x200C || cp == 0x200D || cp == 0x203F || cp == 0x2040) { return true; }
    if (cp >= 0x2070 && cp <= 0x218F) { return true; }
    if (cp >= 0x2C00 && cp <= 0x2FEF) { return true; }
    if (cp >= 0x3001 && cp <= 0xD7FF) { return true; }
    if (cp >= 0xF900 && cp <= 0xFDCF) { return true; }
    if (cp >= 0xFDF0 && cp <= 0xFFFD) { return true; }
    if (cp >= 0x10000) { return true; }
    return false;
}

/// Checks if a Unicode code point is a valid CSS ident start character.
pub fn isNameStart(cp: u21): bool {
    if (cp == '_' || (cp >= 'a' && cp <= 'z') || (cp >= 'A' && cp <= 'Z')) {
        return true;
    }
    return isNonAsciiIdent(cp);
}

/// Checks if a Unicode code point is a valid CSS ident continuation character.
pub fn isNameChar(cp: u21): bool {
    if (cp == '_' || cp == '-' || (cp >= 'a' && cp <= 'z') || (cp >= 'A' && cp <= 'Z') || (cp >= '0' && cp <= '9')) {
        return true;
    }
    return isNonAsciiIdent(cp);
}

/// Decodes the next UTF-8 code point starting at `text[pos]`, returning its value and byte length.
pub struct DecodedChar {
    cp: u21;
    len: usize;
}

/// Decodes one UTF-8 scalar from `text` starting at `pos`.
pub fn decodeUtf8At(text: []const u8, pos: usize): DecodedChar? {
    if (pos >= text.len) {
        return null;
    }
    const seq_len = std.unicode.utf8ByteSequenceLength(text[pos]) catch return null;
    if (pos + seq_len > text.len) {
        return null;
    }
    const cp = std.unicode.utf8Decode(text[pos .. pos + seq_len]) catch return null;
    return DecodedChar { cp: cp, len: seq_len };
}

/// A streaming text parsing interface matching `svgtypes::Stream`.
pub struct Stream {
    text: []const u8;
    cursor: usize;

    /// Creates a new `Stream` from a UTF-8 slice.
    pub static fn from(text: []const u8): Stream {
        return Stream {
            text: text,
            cursor: 0,
        };
    }

    /// Returns the current position in bytes.
    pub fn pos(): usize {
        return _.cursor;
    }

    /// Calculates the current 1-based position in Unicode scalar values.
    pub fn calcCharPos(): usize {
        return _.calcCharPosAt(_.cursor);
    }

    /// Calculates the 1-based position in Unicode scalar values for `byte_pos`.
    pub fn calcCharPosAt(byte_pos: usize): usize {
        let char_pos: usize = 1;
        let idx: usize = 0;
        while (idx < _.text.len && idx < byte_pos) {
            const seq_len = std.unicode.utf8ByteSequenceLength(_.text[idx]) catch 1;
            idx += seq_len;
            char_pos += 1;
        }
        return char_pos;
    }

    /// Sets current position equal to the end of the stream.
    pub fn jumpToEnd(*_) {
        _.cursor = _.text.len;
    }

    /// Checks if the stream has reached the end.
    pub fn atEnd(): bool {
        return _.cursor >= _.text.len;
    }

    /// Returns the byte at the current stream position, or `UnexpectedEndOfStream`.
    pub fn currByte(): u8! {
        if (_.atEnd()) {
            return SvgError.UnexpectedEndOfStream;
        }
        return _.text[_.cursor];
    }

    /// Returns the byte at the current stream position without bounds checking.
    pub fn currByteUnchecked(): u8 {
        return _.text[_.cursor];
    }

    /// Checks that the current byte equals `c`, returning `false` at end of stream.
    pub fn isCurrByteEq(c: u8): bool {
        if (!_.atEnd()) {
            return _.text[_.cursor] == c;
        }
        return false;
    }

    /// Returns the byte immediately following the current position, or `UnexpectedEndOfStream`.
    pub fn nextByte(): u8! {
        if (_.cursor + 1 >= _.text.len) {
            return SvgError.UnexpectedEndOfStream;
        }
        return _.text[_.cursor + 1];
    }

    /// Advances the stream position by `n` bytes.
    pub fn advance(*_, n: usize) {
        if (_.cursor + n <= _.text.len) {
            _.cursor += n;
        } else {
            _.cursor = _.text.len;
        }
    }

    /// Skips XML whitespace characters (`' '`, `\n`, `\r`, `\t`).
    pub fn skipSpaces(*_) {
        while (!_.atEnd() && isSpace(_.currByteUnchecked())) {
            _.advance(1);
        }
    }

    /// Checks whether the remaining stream starts with `prefix`.
    pub fn startsWith(prefix: []const u8): bool {
        return std.mem.startsWith(u8, _.text[_.cursor..], prefix);
    }

    /// Consumes the current byte if it equals `c`, otherwise returns `InvalidChar` or `UnexpectedEndOfStream`.
    pub fn consumeByte(*_, c: u8)! {
        const b = try _.currByte();
        if (b != c) {
            return SvgError.InvalidChar;
        }
        _.advance(1);
    }

    /// Parses a single CSS `<ident-token>`.
    pub fn parseIdent(*_): ([]const u8)! {
        const start = _.cursor;
        if (!_.atEnd() && _.currByteUnchecked() == '-') {
            _.advance(1);
        }
        if (first := decodeUtf8At(_.text, _.cursor)) {
            if (isNameStart(first.cp)) {
                _.advance(first.len);
            } else {
                return SvgError.InvalidIdent;
            }
        }
        while (ch := decodeUtf8At(_.text, _.cursor)) {
            if (isNameChar(ch.cp)) {
                _.advance(ch.len);
            } else {
                break;
            }
        }
        if (start == _.cursor) {
            return SvgError.InvalidIdent;
        }
        return _.sliceBack(start);
    }

    /// Consumes a single ident consisting of ASCII ident characters, if available.
    pub fn consumeAsciiIdent(*_): []const u8 {
        const start = _.cursor;
        while (!_.atEnd() && isAsciiIdent(_.currByteUnchecked())) {
            _.advance(1);
        }
        return _.sliceBack(start);
    }

    /// Parses a single CSS quoted string (`'...'` or `"..."`), supporting `\`-escaped quotes.
    pub fn parseQuotedString(*_): ([]const u8)! {
        const quote = try _.currByte();
        if (quote != '\'' && quote != '"') {
            return SvgError.InvalidValue;
        }
        let prev = quote;
        _.advance(1);
        const start = _.cursor;
        while (!_.atEnd()) {
            const curr = _.currByteUnchecked();
            if (curr == quote && prev != '\\') {
                break;
            }
            prev = curr;
            _.advance(1);
        }
        const value = _.sliceBack(start);
        try _.consumeByte(quote);
        return value;
    }

    /// Consumes the exact byte sequence `expected`, or returns an error.
    pub fn consumeString(*_, expected: []const u8)! {
        if (_.atEnd()) {
            return SvgError.UnexpectedEndOfStream;
        }
        if (!std.mem.startsWith(u8, _.sliceTail(), expected)) {
            return SvgError.InvalidString;
        }
        _.advance(expected.len);
    }

    /// Consumes consecutive bytes while `pred(byte)` returns `true` and returns the slice.
    pub fn consumeBytesWhile(*_, pred: fn (u8) bool): []const u8 {
        const start = _.cursor;
        while (!_.atEnd() && pred(_.currByteUnchecked())) {
            _.advance(1);
        }
        return _.sliceBack(start);
    }

    /// Consumes bytes until reaching `stop_byte` or end of stream.
    pub fn consumeUntilByte(*_, stop_byte: u8): []const u8 {
        const start = _.cursor;
        while (!_.atEnd() && _.currByteUnchecked() != stop_byte) {
            _.advance(1);
        }
        return _.sliceBack(start);
    }

    /// Consumes bytes until reaching space or `)` or end of stream.
    pub fn consumeUntilSpaceOrRParen(*_): []const u8 {
        const start = _.cursor;
        while (!_.atEnd()) {
            const c = _.currByteUnchecked();
            if (c == ' ' || c == ')') {
                break;
            }
            _.advance(1);
        }
        return _.sliceBack(start);
    }

    /// Slices data from `start_pos` to the current cursor position.
    pub fn sliceBack(start_pos: usize): []const u8 {
        return _.text[start_pos.._.cursor];
    }

    /// Slices data from the current cursor position to the end of the text.
    pub fn sliceTail(): []const u8 {
        return _.text[_.cursor..];
    }

    /// Skips consecutive ASCII digits (`0..=9`).
    pub fn skipDigits(*_) {
        while (!_.atEnd() && isDigit(_.currByteUnchecked())) {
            _.advance(1);
        }
    }

    /// Consumes an optional `,` list separator.
    pub fn parseListSeparator(*_) {
        if (_.isCurrByteEq(',')) {
            _.advance(1);
        }
    }

    /// Parses an SVG `<number>` from the stream.
    /// Rejects non-finite values (`inf`, `nan`) and handles `em`/`ex` unit disambiguation.
    pub fn parseNumber(*_): f64! {
        _.skipSpaces();
        if (_.atEnd()) {
            return SvgError.InvalidNumber;
        }
        return _.parseNumberImpl() catch return SvgError.InvalidNumber;
    }

    fn parseNumberImpl(*_): f64! {
        const start = _.cursor;
        let c = try _.currByte();

        // Consume optional sign.
        if (isSign(c)) {
            _.advance(1);
            c = try _.currByte();
        }

        // Consume integer part.
        if (isDigit(c)) {
            _.skipDigits();
        } else if (c == '.') {
            // Leading dot, fraction follows.
        } else {
            return SvgError.InvalidNumber;
        }

        // Consume optional fractional part.
        if (!_.atEnd() && _.currByteUnchecked() == '.') {
            _.advance(1);
            _.skipDigits();
        }

        // Consume optional exponent (taking care not to eat `em` or `ex`).
        if (!_.atEnd()) {
            const exp_ch = _.currByteUnchecked();
            if (exp_ch == 'e' || exp_ch == 'E') {
                const c2 = try _.nextByte();
                if (c2 != 'm' && c2 != 'x') {
                    _.advance(1);
                    const next_c = try _.currByte();
                    if (next_c == '+' || next_c == '-') {
                        _.advance(1);
                        _.skipDigits();
                    } else if (isDigit(next_c)) {
                        _.skipDigits();
                    } else {
                        return SvgError.InvalidNumber;
                    }
                }
            }
        }

        const num_str = _.sliceBack(start);
        const n = std.fmt.parseFloat(f64, num_str) catch return SvgError.InvalidNumber;
        if (!std.math.isFinite(n)) {
            return SvgError.InvalidNumber;
        }
        return n;
    }

    /// Parses a number from a list of numbers, consuming trailing spaces and optional comma.
    pub fn parseListNumber(*_): f64! {
        if (_.atEnd()) {
            return SvgError.UnexpectedEndOfStream;
        }
        const n = try _.parseNumber();
        _.skipSpaces();
        _.parseListSeparator();
        return n;
    }

    /// Parses a number or percentage from the stream (normalizing percentages by `/ 100.0`).
    pub fn parseNumberOrPercent(*_): f64! {
        _.skipSpaces();
        const n = try _.parseNumber();
        if (std.mem.startsWith(u8, _.sliceTail(), "%")) {
            _.advance(1);
            return n / 100.0;
        }
        return n;
    }

    /// Parses a number or percentage from a list of numbers/percentages.
    pub fn parseListNumberOrPercent(*_): f64! {
        if (_.atEnd()) {
            return SvgError.UnexpectedEndOfStream;
        }
        const l = try _.parseNumberOrPercent();
        _.skipSpaces();
        _.parseListSeparator();
        return l;
    }
}

/// An SVG `<number>` wrapper matching `svgtypes::Number`.
pub struct Number {
    value: f64;

    /// Parses a single SVG `<number>` from `text`.
    pub static fn fromStr(text: []const u8): Number! {
        let s = Stream.from(text);
        const n = try s.parseNumber();
        s.skipSpaces();
        if (!s.atEnd()) {
            return SvgError.UnexpectedData;
        }
        return Number { value: n };
    }
}

/// A pull-based `<list-of-numbers>` parser matching `svgtypes::NumberListParser`.
pub struct NumberListParser {
    stream: Stream;

    /// Creates a new `NumberListParser` from `text`.
    pub static fn from(text: []const u8): NumberListParser {
        return NumberListParser {
            stream: Stream.from(text),
        };
    }

    /// Returns the next parsed number, or `null` when the stream is exhausted.
    /// On parse error, jumps to the end of the stream and propagates the error.
    pub fn next(*_): (f64?)! {
        if (_.stream.atEnd()) {
            return null;
        }
        const v = _.stream.parseListNumber() catch |e| {
            _.stream.jumpToEnd();
            return e;
        };
        return v;
    }
}
