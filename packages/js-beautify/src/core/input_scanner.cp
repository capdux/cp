// Core InputScanner for js-beautify
const std = @import("std");
import { isSpace, isAlpha, isDigit, isHexDigit, toLowerByte, eqIgnoreCase } from "cap:ascii";
import { decodeCodepoint, utf8SeqLen } from "cap:utf8";

pub struct InputScanner {
    pub input: []const u8,
    pub position: usize = 0,

    pub static fn init(input_string: []const u8): InputScanner {
        return InputScanner{
            input: input_string,
            position: 0,
        };
    }

    pub fn restart(*_) {
        _.position = 0;
    }

    pub fn back(*_) {
        if (_.position > 0) {
            _.position -= 1;
        }
    }

    pub fn backBy(*_, count: usize) {
        if (count >= _.position) {
            _.position = 0;
        } else {
            _.position -= count;
        }
    }

    pub fn hasNext(): bool {
        return _.position < _.input.len;
    }

    pub fn remaining(): []const u8 {
        if (_.position >= _.input.len) {
            return "";
        }
        return _.input[_.position..];
    }

    pub fn nextByte(*_): u8? {
        if (_.position < _.input.len) {
            const b = _.input[_.position];
            _.position += 1;
            return b;
        }
        return null;
    }

    pub fn peekByte(offset: isize): u8? {
        const pos_i: isize = @as(isize, @intCast(_.position)) + offset;
        if (pos_i < 0) {
            return null;
        }
        const idx: usize = @intCast(pos_i);
        if (idx < _.input.len) {
            return _.input[idx];
        }
        return null;
    }

    pub fn peek0(): u8? {
        if (_.position < _.input.len) {
            return _.input[_.position];
        }
        return null;
    }

    pub fn peek1(): u8? {
        if (_.position + 1 < _.input.len) {
            return _.input[_.position + 1];
        }
        return null;
    }

    pub fn peek2(): u8? {
        if (_.position + 2 < _.input.len) {
            return _.input[_.position + 2];
        }
        return null;
    }

    pub fn nextSlice(*_): []const u8 {
        if (_.position >= _.input.len) {
            return "";
        }
        const start = _.position;
        const b = _.input[start];
        const step = utf8CharLen(b);
        const end = if (start + step <= _.input.len) start + step else _.input.len;
        _.position = end;
        return _.input[start..end];
    }

    pub fn peekSlice(): []const u8 {
        if (_.position >= _.input.len) {
            return "";
        }
        const start = _.position;
        const step = utf8CharLen(_.input[start]);
        const end = if (start + step <= _.input.len) start + step else _.input.len;
        return _.input[start..end];
    }

    pub fn hasPrefix(lit: []const u8): bool {
        if (_.position + lit.len > _.input.len) {
            return false;
        }
        return std.mem.eql(u8, _.input[_.position .. _.position + lit.len], lit);
    }

    pub fn hasPrefixIgnoreCase(lit: []const u8): bool {
        if (_.position + lit.len > _.input.len) {
            return false;
        }
        return eqIgnoreCase(_.input[_.position .. _.position + lit.len], lit);
    }

    pub fn matchLiteral(*_, lit: []const u8): ([]const u8)? {
        if (_.hasPrefix(lit)) {
            const start = _.position;
            _.position += lit.len;
            return _.input[start.._.position];
        }
        return null;
    }

    pub fn readUntilLiteral(*_, lit: []const u8, until_after: bool): []const u8 {
        const start = _.position;
        if (lit.len == 0) {
            return "";
        }
        if (idx := std.mem.indexOfPos(u8, _.input, _.position, lit)) {
            const end = if (until_after) idx + lit.len else idx;
            _.position = end;
            return _.input[start..end];
        }
        _.position = _.input.len;
        return _.input[start.._.position];
    }

    pub fn readUntilLiteralIgnoreCase(*_, lit: []const u8, until_after: bool): []const u8 {
        const start = _.position;
        if (lit.len == 0) {
            return "";
        }
        let pos = _.position;
        while (pos + lit.len <= _.input.len) : (pos += 1) {
            if (eqIgnoreCase(_.input[pos .. pos + lit.len], lit)) {
                const end = if (until_after) pos + lit.len else pos;
                _.position = end;
                return _.input[start..end];
            }
        }
        _.position = _.input.len;
        return _.input[start.._.position];
    }

    pub fn readUntilAnyByte(*_, stop_bytes: []const u8, until_after: bool): []const u8 {
        const start = _.position;
        let pos = _.position;
        while (pos < _.input.len) : (pos += 1) {
            if (std.mem.indexOfScalar(u8, stop_bytes, _.input[pos]) != null) {
                const end = if (until_after) pos + 1 else pos;
                _.position = end;
                return _.input[start..end];
            }
        }
        _.position = _.input.len;
        return _.input[start.._.position];
    }

    pub fn peekUntilAfterAnyByte(*_, stop_bytes: []const u8): []const u8 {
        const saved = _.position;
        const res = _.readUntilAnyByte(stop_bytes, true);
        _.position = saved;
        return res;
    }

    pub fn readAsciiWhitespace(*_): []const u8 {
        const start = _.position;
        while (_.position < _.input.len and isSpace(_.input[_.position])) {
            _.position += 1;
        }
        return _.input[start.._.position];
    }

    pub fn readUntilNewline(*_): []const u8 {
        const start = _.position;
        while (_.position < _.input.len) {
            const b = _.input[_.position];
            if (b == '\n' or b == '\r') {
                break;
            }
            if (b == 0xE2 and _.position + 2 < _.input.len and _.input[_.position + 1] == 0x80 and
                (_.input[_.position + 2] == 0xA8 or _.input[_.position + 2] == 0xA9)) {
                break;
            }
            _.position += 1;
        }
        return _.input[start.._.position];
    }

    pub fn readUntilAfterNewline(*_): []const u8 {
        const start = _.position;
        * = _.readUntilNewline();
        if (_.position < _.input.len) {
            const b = _.input[_.position];
            if (b == '\r') {
                _.position += 1;
                if (_.position < _.input.len and _.input[_.position] == '\n') {
                    _.position += 1;
                }
            } else if (b == '\n') {
                _.position += 1;
            } else if (b == 0xE2 and _.position + 2 < _.input.len and _.input[_.position + 1] == 0x80 and
                (_.input[_.position + 2] == 0xA8 or _.input[_.position + 2] == 0xA9)) {
                _.position += 3;
            }
        }
        return _.input[start.._.position];
    }

    pub fn isAtNewline(): bool {
        if (_.position >= _.input.len) {
            return false;
        }
        const b = _.input[_.position];
        if (b == '\n' or b == '\r') {
            return true;
        }
        if (b == 0xE2 and _.position + 2 < _.input.len and _.input[_.position + 1] == 0x80 and
            (_.input[_.position + 2] == 0xA8 or _.input[_.position + 2] == 0xA9)) {
            return true;
        }
        return false;
    }

    pub fn lookBack(test_val: []const u8): bool {
        if (_.position == 0 or test_val.len == 0) {
            return false;
        }
        const start = _.position - 1;
        if (start < test_val.len) {
            return false;
        }
        const slice = _.input[start - test_val.len .. start];
        return eqIgnoreCase(slice, test_val);
    }

    pub fn peekCodepoint(): u32? {
        if (_.position >= _.input.len) {
            return null;
        }
        const res = decodeCodepoint(_.input, _.position);
        if (!res.valid) {
            return @as(u32, _.input[_.position]);
        }
        return res.codepoint;
    }

    pub fn peekCodepointLen(): usize {
        if (_.position >= _.input.len) {
            return 0;
        }
        const res = decodeCodepoint(_.input, _.position);
        return if (res.len > 0) res.len else 1;
    }
}

pub fn utf8CharLen(first_byte: u8): usize {
    const seq = utf8SeqLen(first_byte);
    return if (seq > 0) seq else 1;
}

pub fn isAsciiAlphaNum(b: u8): bool {
    return isAlpha(b) or isDigit(b);
}

pub fn isAsciiWordChar(b: u8): bool {
    return isAlpha(b) or isDigit(b) or b == '_';
}

pub fn isAsciiHex(b: u8): bool {
    return isHexDigit(b);
}

pub fn sliceContains(haystack: []const u8, needle: []const u8): bool {
    if (needle.len == 0) {
        return true;
    }
    return std.mem.indexOf(u8, haystack, needle) != null;
}

pub fn sliceInList(val: []const u8, list: []const []const u8): bool {
    for (item of list) {
        if (std.mem.eql(u8, val, item)) {
            return true;
        }
    }
    return false;
}

pub fn sliceInListIgnoreCase(val: []const u8, list: []const []const u8): bool {
    for (item of list) {
        if (eqIgnoreCase(val, item)) {
            return true;
        }
    }
    return false;
}

pub fn ltrimAscii(s: []const u8): []const u8 {
    let i: usize = 0;
    while (i < s.len and isSpace(s[i])) : (i += 1) {}
    return s[i..];
}

pub fn rtrimAscii(s: []const u8): []const u8 {
    let end: usize = s.len;
    while (end > 0 and isSpace(s[end - 1])) : (end -= 1) {}
    return s[0..end];
}

pub fn trimAscii(s: []const u8): []const u8 {
    return rtrimAscii(ltrimAscii(s));
}

pub fn leadingHorizontalWhitespace(s: []const u8): []const u8 {
    let i: usize = 0;
    while (i < s.len and (s[i] == ' ' or s[i] == '\t')) : (i += 1) {}
    return s[0..i];
}
