// Cursor inputs (StrCursor and ByteCursor) with mark/rewind and Extent tracking.
// Mirrors crates.io/pear src/input/cursor.rs, src/input/string.rs, and src/input/length.rs.

const std = @import("std");
import { SpanContext, ParserInfo } from "./error.cp";

/// A slice/range extent within a Cursor, recording start and end byte offsets.
pub struct Extent {
    pub start: usize;
    pub end: usize;

    pub static fn init(start: usize, end: usize): Extent {
        return Extent{ .start = start, .end = end };
    }

    pub fn length(): usize {
        if (_.end <= _.start) {
            return 0;
        }
        return _.end - _.start;
    }

    pub fn isEmpty(): bool {
        return _.end <= _.start;
    }

    pub fn sliceOf(source: string): string {
        const s = @min(_.start, source.len);
        const e = @min(_.end, source.len);
        if (e <= s) {
            return "";
        }
        return source[s..e];
    }

    pub fn bytesOf(source: []const u8): []const u8 {
        const s = @min(_.start, source.len);
        const e = @min(_.end, source.len);
        if (e <= s) {
            return source[0..0];
        }
        return source[s..e];
    }

    pub fn eql(other: Extent): bool {
        return _.start == other.start and _.end == other.end;
    }
}

/// Computes 1-based (line, col) for a byte offset inside `src`.
pub struct LineCol {
    pub line: usize;
    pub col: usize;

    pub static fn compute(src: string, offset: usize): LineCol {
        const limit = @min(offset, src.len);
        let line: usize = 1;
        let col: usize = 1;
        let i: usize = 0;
        while (i < limit) : (i += 1) {
            if (src[i] == '\n') {
                line += 1;
                col = 1;
            } else {
                col += 1;
            }
        }
        return LineCol{ .line = line, .col = col };
    }
}

/// UTF-8 string cursor supporting char-level and slice-level parsing with mark/rewind.
pub struct StrCursor {
    pub source: string;
    pub start: usize;
    pub end: usize;
    pub pos: usize;

    pub static fn init(source: string): StrCursor {
        return StrCursor{
            .source = source,
            .start = 0,
            .end = source.len,
            .pos = 0,
        };
    }

    pub static fn initRange(source: string, start: usize, end: usize): StrCursor {
        const s = @min(start, source.len);
        const e = @min(end, source.len);
        return StrCursor{
            .source = source,
            .start = s,
            .end = if (e < s) s else e,
            .pos = s,
        };
    }

    pub fn remaining(): string {
        if (_.pos >= _.end) {
            return "";
        }
        return _.source[_.pos.._.end];
    }

    pub fn remainingLen(): usize {
        if (_.pos >= _.end) {
            return 0;
        }
        return _.end - _.pos;
    }

    pub fn consumed(): string {
        if (_.pos <= _.start) {
            return "";
        }
        return _.source[_.start.._.pos];
    }

    pub fn isEmpty(): bool {
        return _.pos >= _.end;
    }

    pub fn offset(): usize {
        return _.pos;
    }

    pub fn mark(info: ParserInfo): usize {
        * = info;
        return _.pos;
    }

    pub fn rewindTo(*_, marker: usize) {
        if (marker < _.start) {
            _.pos = _.start;
        } else if (marker > _.end) {
            _.pos = _.end;
        } else {
            _.pos = marker;
        }
    }

    pub fn extentFrom(marker: usize): Extent {
        return Extent.init(marker, _.pos);
    }

    /// Returns the next UTF-8 codepoint without consuming it.
    pub fn token(): u21? {
        if (_.pos >= _.end) {
            return null;
        }
        const cpLen = std.unicode.utf8ByteSequenceLength(_.source[_.pos]) catch return @as(u21, _.source[_.pos]);
        if (_.pos + cpLen > _.end) {
            return @as(u21, _.source[_.pos]);
        }
        return std.unicode.utf8Decode(_.source[_.pos .. _.pos + cpLen]) catch @as(u21, _.source[_.pos]);
    }

    /// Returns the byte length of the next UTF-8 codepoint (0 if at EOF).
    pub fn nextCharByteLen(): usize {
        if (_.pos >= _.end) {
            return 0;
        }
        const cpLen = std.unicode.utf8ByteSequenceLength(_.source[_.pos]) catch return 1;
        if (_.pos + cpLen > _.end) {
            return 1;
        }
        return cpLen;
    }

    /// Returns a slice of up to `n` bytes starting at current position, or null if fewer than `n` bytes remain.
    pub fn slice(n: usize): string? {
        if (_.pos + n > _.end) {
            return null;
        }
        return _.source[_.pos .. _.pos + n];
    }

    /// Advances by `n` bytes, clamping to `_.end`.
    pub fn advance(*_, n: usize): string {
        const startPos = _.pos;
        const nextPos = @min(_.pos + n, _.end);
        _.pos = nextPos;
        return _.source[startPos..nextPos];
    }

    /// Consumes the next UTF-8 character if it satisfies `pred`.
    pub fn eatCharIf(*_, pred: fn (u21) bool): u21? {
        if (ch := _.token()) {
            if (pred(ch)) {
                const clen = _.nextCharByteLen();
                _.pos += clen;
                return ch;
            }
        }
        return null;
    }

    /// Consumes the next UTF-8 character if it equals `expected`.
    pub fn eatChar(*_, expected: u21): u21? {
        if (ch := _.token()) {
            if (ch == expected) {
                const clen = _.nextCharByteLen();
                _.pos += clen;
                return ch;
            }
        }
        return null;
    }

    /// Consumes the next UTF-8 character unconditionally.
    pub fn eatAnyChar(*_): u21? {
        if (ch := _.token()) {
            const clen = _.nextCharByteLen();
            _.pos += clen;
            return ch;
        }
        return null;
    }

    /// Consumes exact prefix `s` if it matches at the current position.
    pub fn eatExactSlice(*_, s: string): string? {
        if (sl := _.slice(s.len)) {
            if (std.mem.eql(u8, sl, s)) {
                _.pos += s.len;
                return sl;
            }
        }
        return null;
    }

    /// Consumes characters while `pred(ch)` holds and returns the matched slice.
    pub fn takeWhileChars(*_, pred: fn (u21) bool): string {
        const startPos = _.pos;
        while (ch := _.token()) {
            if (!pred(ch)) {
                break;
            }
            _.pos += _.nextCharByteLen();
        }
        return _.source[startPos.._.pos];
    }

    /// Skips characters while `pred(ch)` holds and returns the number of characters skipped.
    pub fn skipWhileChars(*_, pred: fn (u21) bool): usize {
        let count: usize = 0;
        while (ch := _.token()) {
            if (!pred(ch)) {
                break;
            }
            _.pos += _.nextCharByteLen();
            count += 1;
        }
        return count;
    }

    /// Builds a SpanContext at a marker offset.
    pub fn context(marker: usize): SpanContext {
        const lc = LineCol.compute(_.source, marker);
        const snipEnd = @min(marker + 16, _.end);
        const snipStart = @min(marker, _.end);
        return SpanContext.at(marker, lc.line, lc.col, _.source[snipStart..snipEnd]);
    }
}

/// Byte-slice cursor supporting binary parsing with mark/rewind.
pub struct ByteCursor {
    pub data: []const u8;
    pub start: usize;
    pub end: usize;
    pub pos: usize;

    pub static fn init(data: []const u8): ByteCursor {
        return ByteCursor{
            .data = data,
            .start = 0,
            .end = data.len,
            .pos = 0,
        };
    }

    pub static fn initRange(data: []const u8, start: usize, end: usize): ByteCursor {
        const s = @min(start, data.len);
        const e = @min(end, data.len);
        return ByteCursor{
            .data = data,
            .start = s,
            .end = if (e < s) s else e,
            .pos = s,
        };
    }

    pub fn remaining(): []const u8 {
        if (_.pos >= _.end) {
            return _.data[0..0];
        }
        return _.data[_.pos.._.end];
    }

    pub fn remainingLen(): usize {
        if (_.pos >= _.end) {
            return 0;
        }
        return _.end - _.pos;
    }

    pub fn isEmpty(): bool {
        return _.pos >= _.end;
    }

    pub fn offset(): usize {
        return _.pos;
    }

    pub fn mark(info: ParserInfo): usize {
        * = info;
        return _.pos;
    }

    pub fn rewindTo(*_, marker: usize) {
        if (marker < _.start) {
            _.pos = _.start;
        } else if (marker > _.end) {
            _.pos = _.end;
        } else {
            _.pos = marker;
        }
    }

    pub fn token(): u8? {
        if (_.pos >= _.end) {
            return null;
        }
        return _.data[_.pos];
    }

    pub fn slice(n: usize): ([]const u8)? {
        if (_.pos + n > _.end) {
            return null;
        }
        return _.data[_.pos .. _.pos + n];
    }

    pub fn advance(*_, n: usize): []const u8 {
        const startPos = _.pos;
        const nextPos = @min(_.pos + n, _.end);
        _.pos = nextPos;
        return _.data[startPos..nextPos];
    }

    pub fn eatByte(*_, expected: u8): u8? {
        if (b := _.token()) {
            if (b == expected) {
                _.pos += 1;
                return b;
            }
        }
        return null;
    }

    pub fn eatByteIf(*_, pred: fn (u8) bool): u8? {
        if (b := _.token()) {
            if (pred(b)) {
                _.pos += 1;
                return b;
            }
        }
        return null;
    }

    pub fn eatAnyByte(*_): u8? {
        if (b := _.token()) {
            _.pos += 1;
            return b;
        }
        return null;
    }

    pub fn eatExactBytes(*_, expected: []const u8): ([]const u8)? {
        if (sl := _.slice(expected.len)) {
            if (std.mem.eql(u8, sl, expected)) {
                _.pos += expected.len;
                return sl;
            }
        }
        return null;
    }

    pub fn takeWhileBytes(*_, pred: fn (u8) bool): []const u8 {
        const startPos = _.pos;
        while (_.pos < _.end and pred(_.data[_.pos])) {
            _.pos += 1;
        }
        return _.data[startPos.._.pos];
    }

    pub fn skipWhileBytes(*_, pred: fn (u8) bool): usize {
        let count: usize = 0;
        while (_.pos < _.end and pred(_.data[_.pos])) {
            _.pos += 1;
            count += 1;
        }
        return count;
    }

    pub fn context(marker: usize): SpanContext {
        return SpanContext.at(marker, 1, marker + 1, "");
    }
}
