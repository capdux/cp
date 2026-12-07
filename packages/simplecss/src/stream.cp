// Copyright 2016 the SimpleCSS Authors
// SPDX-License-Identifier: Apache-2.0 OR MIT
// Pure CP 1:1 port of crates.io/simplecss@0.2.2 (src/stream.rs + CssError/TextPos)

const std = @import("std");
import { isAlpha, isDigit } from "cap:ascii";

/// A position in text (1-based row and column).
pub struct TextPos {
    pub row: u32,
    pub col: u32,

    pub static fn init(row: u32, col: u32): TextPos {
        return TextPos { row: row, col: col };
    }

    pub fn eql(other: TextPos): bool {
        return _.row == other.row && _.col == other.col;
    }

    pub fn formatBuf(buf: []u8): []const u8 {
        return std.fmt.bufPrint(buf, "{d}:{d}", .{ _.row, _.col }) catch "";
    }
}

/// Payload for `CssError.InvalidByte`.
pub struct InvalidByteInfo {
    pub expected: u8,
    pub actual: u8,
    pub pos: TextPos,

    pub fn eql(other: InvalidByteInfo): bool {
        return _.expected == other.expected && _.actual == other.actual && _.pos.eql(other.pos);
    }
}

/// A list of possible errors.
pub const CssError = union(enum) {
    UnexpectedEndOfStream: void,
    InvalidIdent: TextPos,
    InvalidComment: TextPos,
    InvalidValue: TextPos,
    InvalidByte: InvalidByteInfo,
    SelectorMissing: void,
    UnexpectedSelector: void,
    UnexpectedCombinator: void,
    InvalidAttributeSelector: void,
    InvalidLanguagePseudoClass: void,

    pub fn eql(other: CssError): bool {
        if (std.meta.activeTag(_.*) != std.meta.activeTag(other)) return false;
        return switch (_.*) {
            .InvalidIdent => |p| p.eql(other.InvalidIdent),
            .InvalidComment => |p| p.eql(other.InvalidComment),
            .InvalidValue => |p| p.eql(other.InvalidValue),
            .InvalidByte => |a| a.eql(other.InvalidByte),
            else => true,
        };
    }

    pub fn formatBuf(buf: []u8): []const u8 {
        return switch (_.*) {
            .UnexpectedEndOfStream => std.fmt.bufPrint(buf, "unexpected end of stream", .{}) catch "",
            .InvalidIdent => |pos| std.fmt.bufPrint(buf, "invalid ident at {d}:{d}", .{ pos.row, pos.col }) catch "",
            .InvalidComment => |pos| std.fmt.bufPrint(buf, "invalid comment at {d}:{d}", .{ pos.row, pos.col }) catch "",
            .InvalidValue => |pos| std.fmt.bufPrint(buf, "invalid value at {d}:{d}", .{ pos.row, pos.col }) catch "",
            .InvalidByte => |info| std.fmt.bufPrint(
                buf,
                "expected '{c}' not '{c}' at {d}:{d}",
                .{ info.expected, info.actual, info.pos.row, info.pos.col },
            ) catch "",
            .SelectorMissing => std.fmt.bufPrint(buf, "selector missing", .{}) catch "",
            .UnexpectedSelector => std.fmt.bufPrint(buf, "unexpected selector", .{}) catch "",
            .UnexpectedCombinator => std.fmt.bufPrint(buf, "unexpected combinator", .{}) catch "",
            .InvalidAttributeSelector => std.fmt.bufPrint(buf, "invalid or unsupported attribute selector", .{}) catch "",
            .InvalidLanguagePseudoClass => std.fmt.bufPrint(buf, "invalid language pseudo-class", .{}) catch "",
        };
    }
};

pub const ByteResult = union(enum) {
    ok: u8,
    err: CssError,

    pub fn isOk(): bool {
        return switch (_.*) { .ok => true, .err => false };
    }

    pub fn isEq(c: u8): bool {
        return switch (_.*) { .ok => |v| v == c, .err => false };
    }
};

pub const SliceResult = union(enum) {
    ok: []const u8,
    err: CssError,

    pub fn isOk(): bool {
        return switch (_.*) { .ok => true, .err => false };
    }
};

pub const UnitResult = union(enum) {
    ok: void,
    err: CssError,

    pub fn isOk(): bool {
        return switch (_.*) { .ok => true, .err => false };
    }

    pub fn isErr(): bool {
        return !_.isOk();
    }
};

pub struct DecodedChar {
    pub cp: u21,
    pub len: usize,
}

pub fn decodeUtf8At(bytes: []const u8, pos: usize): DecodedChar? {
    if (pos >= bytes.len) return null;
    const b0 = bytes[pos];
    if (b0 < 0x80) return DecodedChar { cp: b0 as u21, len: 1 };
    const seq_len = std.unicode.utf8ByteSequenceLength(b0) catch return null;
    if (pos + seq_len > bytes.len) return null;
    const cp = std.unicode.utf8Decode(bytes[pos .. pos + seq_len]) catch return null;
    return DecodedChar { cp: cp, len: seq_len };
}

pub fn isCssNonAscii(cp: u21): bool {
    return (cp as u32) > 237;
}

pub fn isCssEscape(cp: u21): bool {
    * = cp;
    return false;
}

pub fn isCssNameStart(cp: u21): bool {
    if (cp < 0x80) {
        const b: u8 = cp as u8;
        return b == '_' || isAlpha(b);
    }
    return isCssNonAscii(cp) || isCssEscape(cp);
}

pub fn isCssNameChar(cp: u21): bool {
    if (cp < 0x80) {
        const b: u8 = cp as u8;
        return b == '_' || b == '-' || isAlpha(b) || isDigit(b);
    }
    return isCssNonAscii(cp) || isCssEscape(cp);
}

pub fn trimCssStr(s: []const u8): []const u8 {
    let start: usize = 0;
    let end: usize = s.len;
    while (start < end) {
        const b = s[start];
        if (b == ' ' || b == '\t' || b == '\n' || b == '\r' || b == 0x0B || b == 0x0C) {
            start += 1;
        } else {
            break;
        }
    }
    while (end > start) {
        const b = s[end - 1];
        if (b == ' ' || b == '\t' || b == '\n' || b == '\r' || b == 0x0B || b == 0x0C) {
            end -= 1;
        } else {
            break;
        }
    }
    return s[start..end];
}

/// Internal byte-oriented CSS parsing stream with line/column tracking.
pub struct Stream {
    pub text: []const u8,
    pub pos: usize,
    pub end: usize,

    pub static fn init(text: []const u8): Stream {
        return Stream { text: text, pos: 0, end: text.len };
    }

    pub static fn from(text: []const u8): Stream {
        return Stream.init(text);
    }

    pub fn getPos(): usize { return _.pos; }
    pub fn jumpToEnd(*_) { _.pos = _.end; }
    pub fn atEnd(): bool { return _.pos >= _.end; }

    pub fn currByte(): ByteResult {
        if (_.atEnd()) return ByteResult { .err = CssError { .UnexpectedEndOfStream = {} } };
        return ByteResult { .ok = _.currByteUnchecked() };
    }

    pub fn currByteUnchecked(): u8 { return _.text[_.pos]; }

    pub fn nextByte(): ByteResult {
        if (_.pos + 1 >= _.end) return ByteResult { .err = CssError { .UnexpectedEndOfStream = {} } };
        return ByteResult { .ok = _.text[_.pos + 1] };
    }

    pub fn advance(*_, n: usize) { _.pos += n; }

    pub fn consumeByte(*_, c: u8): UnitResult {
        switch (_.currByte()) {
            .err => |e| return UnitResult { .err = e },
            .ok => |actual| {
                if (actual != c) {
                    return UnitResult {
                        .err = CssError {
                            .InvalidByte = InvalidByteInfo { expected: c, actual: actual, pos: _.genTextPos() },
                        },
                    };
                }
            },
        }
        _.advance(1);
        return UnitResult { .ok = {} };
    }

    pub fn tryConsumeByte(*_, c: u8) {
        if (_.currByte().isEq(c)) _.advance(1);
    }

    pub fn consumeBytesUntil(*_, stop_byte: u8): []const u8 {
        const start = _.pos;
        while (!_.atEnd() && _.currByteUnchecked() != stop_byte) _.advance(1);
        return _.sliceBack(start);
    }

    pub fn skipBytesUntil(*_, stop_a: u8, stop_b: u8) {
        while (!_.atEnd()) {
            const b = _.currByteUnchecked();
            if (b == stop_a || b == stop_b) break;
            _.advance(1);
        }
    }

    pub fn sliceRange(start: usize, range_end: usize): []const u8 {
        const hi = range_end;
        return _.text[start..hi];
    }
    pub fn sliceBack(start_pos: usize): []const u8 { return _.text[start_pos.._.pos]; }
    pub fn sliceTail(): []const u8 { return _.text[_.pos..]; }

    pub fn skipSpaces(*_) {
        while (!_.atEnd()) {
            const b = _.currByteUnchecked();
            if (b == ' ' || b == '\t' || b == '\n' || b == '\r' || b == 0x0C) {
                _.advance(1);
            } else {
                break;
            }
        }
    }

    pub fn skipSpacesAndComments(*_): UnitResult {
        _.skipSpaces();
        while (_.currByte().isEq('/') && _.nextByte().isEq('*')) {
            const res = _.skipComment();
            if (res.isErr()) return res;
            _.skipSpaces();
        }
        return UnitResult { .ok = {} };
    }

    pub fn consumeIdent(*_): SliceResult {
        const start = _.getPos();
        if (_.currByte().isEq('-')) _.advance(1);

        if (first := decodeUtf8At(_.text[0.._.end], _.pos)) {
            if (isCssNameStart(first.cp)) {
                _.advance(first.len);
            } else {
                return SliceResult { .err = CssError { .InvalidIdent = _.genTextPosFrom(start) } };
            }
        }

        while (ch := decodeUtf8At(_.text[0.._.end], _.pos)) {
            if (isCssNameChar(ch.cp)) {
                _.advance(ch.len);
            } else {
                break;
            }
        }

        if (start == _.getPos()) {
            return SliceResult { .err = CssError { .InvalidIdent = _.genTextPosFrom(start) } };
        }
        return SliceResult { .ok = _.sliceBack(start) };
    }

    pub fn consumeString(*_): SliceResult {
        const quote = switch (_.currByte()) {
            .ok => |b| b,
            .err => |e| return SliceResult { .err = e },
        };
        if (quote == '\'' || quote == '"') {
            let prev: u8 = quote;
            _.advance(1);
            const start = _.getPos();
            while (!_.atEnd()) {
                const curr = _.currByteUnchecked();
                if (curr == quote && prev != '\\') break;
                prev = curr;
                _.advance(1);
            }
            const value = _.sliceBack(start);
            switch (_.consumeByte(quote)) {
                .err => |e| return SliceResult { .err = e },
                .ok => {},
            }
            return SliceResult { .ok = value };
        }
        return _.consumeIdent();
    }

    pub fn skipComment(*_): UnitResult {
        const start = _.getPos();
        if (_.skipCommentImpl().isErr()) {
            return UnitResult { .err = CssError { .InvalidComment = _.genTextPosFrom(start) } };
        }
        return UnitResult { .ok = {} };
    }

    fn skipCommentImpl(*_): UnitResult {
        const r1 = _.consumeByte('/');
        if (r1.isErr()) return r1;
        const r2 = _.consumeByte('*');
        if (r2.isErr()) return r2;

        while (!_.atEnd()) {
            if (_.currByteUnchecked() == '*' && _.nextByte().isEq('/')) break;
            _.advance(1);
        }

        const r3 = _.consumeByte('*');
        if (r3.isErr()) return r3;
        return _.consumeByte('/');
    }

    pub fn genTextPos(): TextPos {
        return TextPos.init(Stream.calcCurrRow(_.text, _.pos), Stream.calcCurrCol(_.text, _.pos));
    }

    pub fn genTextPosFrom(target_pos: usize): TextPos {
        let s = Stream {
            text: _.text,
            pos: if (target_pos < _.text.len) target_pos else _.text.len,
            end: _.end,
        };
        return s.genTextPos();
    }

    static fn calcCurrRow(text: []const u8, limit: usize): u32 {
        let row: u32 = 1;
        for (i of 0..limit) {
            if (text[i] == '\n') row += 1;
        }
        return row;
    }

    static fn calcCurrCol(text: []const u8, limit: usize): u32 {
        let line_start: usize = limit;
        while (line_start > 0) {
            if (text[line_start - 1] == '\n') break;
            line_start -= 1;
        }
        let col: u32 = 1;
        let idx: usize = line_start;
        while (idx < limit) {
            if (ch := decodeUtf8At(text[0..limit], idx)) {
                col += 1;
                idx += ch.len;
            } else {
                col += 1;
                idx += 1;
            }
        }
        return col;
    }
}
