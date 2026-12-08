// GraphQL specification lexer and block-string dedent processor.
// Mirrors crates.io/async-graphql-parser grammar & parse/utils.rs.
const std = @import("std");
import { encodeCodepoint } from "cap:utf8";
import { Pos } from "./pos.cp";

pub enum TokenKind: u8 {
    Eof,
    Bang,
    Dollar,
    Amp,
    LParen,
    RParen,
    Spread,
    Colon,
    Equals,
    At,
    LBracket,
    RBracket,
    LBrace,
    Pipe,
    RBrace,
    Name,
    Int,
    Float,
    String,
    BlockString,
}

pub struct Token {
    kind: TokenKind,
    lexeme: []const u8,
    pos: Pos,
}

/// Strip common indentation and leading/trailing blank lines per GraphQL spec BlockStringValue().
pub fn blockStringValue(alloc: std.mem.Allocator, raw: []const u8): ![]u8 {
    let lines: std.ArrayListUnmanaged([]const u8) = .empty;
    defer lines.deinit(alloc);

    let start: usize = 0;
    let i: usize = 0;
    while (i < raw.len) {
        if (raw[i] == '\r') {
            try lines.append(alloc, raw[start..i]);
            if (i + 1 < raw.len && raw[i + 1] == '\n') i += 1;
            start = i + 1;
        } else if (raw[i] == '\n') {
            try lines.append(alloc, raw[start..i]);
            start = i + 1;
        }
        i += 1;
    }
    try lines.append(alloc, raw[start..raw.len]);

    let common_indent: usize? = null;
    let li: usize = 1;
    while (li < lines.items.len) {
        const line = lines.items[li];
        const indent = leadingWhitespace(line);
        if (indent < line.len) {
            if (ci := common_indent) {
                if (indent < ci) common_indent = indent;
            } else {
                common_indent = indent;
            }
        }
        li += 1;
    }

    if (ci := common_indent) {
        let j: usize = 1;
        while (j < lines.items.len) {
            const line = lines.items[j];
            if (line.len >= ci) {
                lines.items[j] = line[ci..];
            } else {
                lines.items[j] = "";
            }
            j += 1;
        }
    }

    let first_non_blank: usize = 0;
    while (first_non_blank < lines.items.len && isBlankLine(lines.items[first_non_blank])) {
        first_non_blank += 1;
    }
    let last_non_blank: usize = lines.items.len;
    while (last_non_blank > first_non_blank && isBlankLine(lines.items[last_non_blank - 1])) {
        last_non_blank -= 1;
    }

    let out: std.ArrayListUnmanaged(u8) = .empty;
    errdefer out.deinit(alloc);
    let k: usize = first_non_blank;
    while (k < last_non_blank) {
        if (k > first_non_blank) try out.append(alloc, '\n');
        try out.appendSlice(alloc, lines.items[k]);
        k += 1;
    }
    return try out.toOwnedSlice(alloc);
}

fn leadingWhitespace(s: []const u8): usize {
    let i: usize = 0;
    while (i < s.len && (s[i] == ' ' || s[i] == '\t')) i += 1;
    return i;
}

fn isBlankLine(s: []const u8): bool {
    return leadingWhitespace(s) == s.len;
}

/// Unescape a single-line GraphQL string literal (without outer quotes).
pub fn unescapeString(alloc: std.mem.Allocator, raw: []const u8): ![]u8 {
    let out: std.ArrayListUnmanaged(u8) = .empty;
    errdefer out.deinit(alloc);
    let i: usize = 0;
    while (i < raw.len) {
        const c = raw[i];
        i += 1;
        if (c == '\\') {
            if (i >= raw.len) return error.InvalidString;
            const esc = raw[i];
            i += 1;
            switch (esc) {
                '"' => try out.append(alloc, '"'),
                '\\' => try out.append(alloc, '\\'),
                '/' => try out.append(alloc, '/'),
                'b' => try out.append(alloc, 0x08),
                'f' => try out.append(alloc, 0x0c),
                'n' => try out.append(alloc, '\n'),
                'r' => try out.append(alloc, '\r'),
                't' => try out.append(alloc, '\t'),
                'u' => {
                    if (i < raw.len && raw[i] == '{') {
                        i += 1;
                        let cp: u32 = 0;
                        let digits: usize = 0;
                        while (i < raw.len && raw[i] != '}') {
                            const d = hexVal(raw[i]) orelse return error.InvalidString;
                            cp = (cp << 4) | u32(d);
                            digits += 1;
                            i += 1;
                        }
                        if (i >= raw.len || raw[i] != '}' || digits == 0) return error.InvalidString;
                        i += 1;
                        let ubuf: [4]u8 = undefined;
                        const n = encodeCodepoint(cp, &ubuf);
                        try out.appendSlice(alloc, ubuf[0..n]);
                    } else {
                        if (i + 4 > raw.len) return error.InvalidString;
                        let cp: u32 = 0;
                        let j: usize = 0;
                        while (j < 4) {
                            const d = hexVal(raw[i + j]) orelse return error.InvalidString;
                            cp = (cp << 4) | u32(d);
                            j += 1;
                        }
                        i += 4;
                        let ubuf: [4]u8 = undefined;
                        const n = encodeCodepoint(cp, &ubuf);
                        try out.appendSlice(alloc, ubuf[0..n]);
                    }
                },
                else => return error.InvalidString,
            }
        } else {
            try out.append(alloc, c);
        }
    }
    return try out.toOwnedSlice(alloc);
}

fn hexVal(c: u8): u8? {
    if (c >= '0' && c <= '9') return c - '0';
    if (c >= 'a' && c <= 'f') return c - 'a' + 10;
    if (c >= 'A' && c <= 'F') return c - 'A' + 10;
    return null;
}

/// GraphQL source lexer with line/column tracking.
pub struct Lexer {
    src: []const u8,
    offset: usize,
    line: usize,
    column: usize,

    pub static fn init(src: []const u8): Lexer {
        let off: usize = 0;
        // Skip optional UTF-8 BOM
        if (src.len >= 3 && src[0] == 0xEF && src[1] == 0xBB && src[2] == 0xBF) {
            off = 3;
        }
        return Lexer { src: src, offset: off, line: 1, column: 1 };
    }

    pub fn currentPos(): Pos {
        return Pos.init(_.line, _.column);
    }

    fn advance(*_): u8 {
        const c = _.src[_.offset];
        _.offset += 1;
        if (c == '\n') {
            _.line += 1;
            _.column = 1;
        } else {
            _.column += 1;
        }
        return c;
    }

    fn skipIgnored(*_) {
        while (_.offset < _.src.len) {
            const c = _.src[_.offset];
            if (c == ' ' || c == '\t' || c == '\n' || c == '\r' || c == ',') {
                * = _.advance();
            } else if (c == '#') {
                while (_.offset < _.src.len && _.src[_.offset] != '\n' && _.src[_.offset] != '\r') {
                    * = _.advance();
                }
            } else {
                break;
            }
        }
    }

    pub fn nextToken(*_): !Token {
        _.skipIgnored();
        const pos = _.currentPos();
        if (_.offset >= _.src.len) {
            return Token { kind: TokenKind.Eof, lexeme: "", pos: pos };
        }

        const start = _.offset;
        const c = _.src[_.offset];

        switch (c) {
            '!' => { * = _.advance(); return Token { kind: TokenKind.Bang, lexeme: _.src[start.._.offset], pos: pos }; },
            '$' => { * = _.advance(); return Token { kind: TokenKind.Dollar, lexeme: _.src[start.._.offset], pos: pos }; },
            '&' => { * = _.advance(); return Token { kind: TokenKind.Amp, lexeme: _.src[start.._.offset], pos: pos }; },
            '(' => { * = _.advance(); return Token { kind: TokenKind.LParen, lexeme: _.src[start.._.offset], pos: pos }; },
            ')' => { * = _.advance(); return Token { kind: TokenKind.RParen, lexeme: _.src[start.._.offset], pos: pos }; },
            ':' => { * = _.advance(); return Token { kind: TokenKind.Colon, lexeme: _.src[start.._.offset], pos: pos }; },
            '=' => { * = _.advance(); return Token { kind: TokenKind.Equals, lexeme: _.src[start.._.offset], pos: pos }; },
            '@' => { * = _.advance(); return Token { kind: TokenKind.At, lexeme: _.src[start.._.offset], pos: pos }; },
            '[' => { * = _.advance(); return Token { kind: TokenKind.LBracket, lexeme: _.src[start.._.offset], pos: pos }; },
            ']' => { * = _.advance(); return Token { kind: TokenKind.RBracket, lexeme: _.src[start.._.offset], pos: pos }; },
            '{' => { * = _.advance(); return Token { kind: TokenKind.LBrace, lexeme: _.src[start.._.offset], pos: pos }; },
            '|' => { * = _.advance(); return Token { kind: TokenKind.Pipe, lexeme: _.src[start.._.offset], pos: pos }; },
            '}' => { * = _.advance(); return Token { kind: TokenKind.RBrace, lexeme: _.src[start.._.offset], pos: pos }; },
            '.' => {
                if (_.offset + 2 < _.src.len && _.src[_.offset + 1] == '.' && _.src[_.offset + 2] == '.') {
                    * = _.advance();
                    * = _.advance();
                    * = _.advance();
                    return Token { kind: TokenKind.Spread, lexeme: _.src[start.._.offset], pos: pos };
                }
                return error.UnexpectedCharacter;
            },
            '"' => {
                if (_.offset + 2 < _.src.len && _.src[_.offset + 1] == '"' && _.src[_.offset + 2] == '"') {
                    * = _.advance();
                    * = _.advance();
                    * = _.advance();
                    const content_start = _.offset;
                    while (_.offset < _.src.len) {
                        if (_.src[_.offset] == '\\' && _.offset + 3 < _.src.len &&
                            _.src[_.offset + 1] == '"' && _.src[_.offset + 2] == '"' && _.src[_.offset + 3] == '"')
                        {
                            * = _.advance();
                            * = _.advance();
                            * = _.advance();
                            * = _.advance();
                            continue;
                        }
                        if (_.offset + 2 < _.src.len && _.src[_.offset] == '"' && _.src[_.offset + 1] == '"' && _.src[_.offset + 2] == '"') {
                            const content_end = _.offset;
                            * = _.advance();
                            * = _.advance();
                            * = _.advance();
                            return Token { kind: TokenKind.BlockString, lexeme: _.src[content_start..content_end], pos: pos };
                        }
                        * = _.advance();
                    }
                    return error.UnterminatedString;
                }
                * = _.advance();
                const content_start = _.offset;
                while (_.offset < _.src.len) {
                    const ch = _.src[_.offset];
                    if (ch == '\n' || ch == '\r') return error.UnterminatedString;
                    if (ch == '\\') {
                        * = _.advance();
                        if (_.offset < _.src.len) * = _.advance();
                        continue;
                    }
                    if (ch == '"') {
                        const content_end = _.offset;
                        * = _.advance();
                        return Token { kind: TokenKind.String, lexeme: _.src[content_start..content_end], pos: pos };
                    }
                    * = _.advance();
                }
                return error.UnterminatedString;
            },
            else => {},
        }

        if (c == '-' || (c >= '0' && c <= '9')) {
            if (c == '-') * = _.advance();
            if (_.offset >= _.src.len || _.src[_.offset] < '0' || _.src[_.offset] > '9') return error.InvalidNumber;
            while (_.offset < _.src.len && _.src[_.offset] >= '0' && _.src[_.offset] <= '9') * = _.advance();
            let is_float = false;
            if (_.offset < _.src.len && _.src[_.offset] == '.') {
                is_float = true;
                * = _.advance();
                if (_.offset >= _.src.len || _.src[_.offset] < '0' || _.src[_.offset] > '9') return error.InvalidNumber;
                while (_.offset < _.src.len && _.src[_.offset] >= '0' && _.src[_.offset] <= '9') * = _.advance();
            }
            if (_.offset < _.src.len && (_.src[_.offset] == 'e' || _.src[_.offset] == 'E')) {
                is_float = true;
                * = _.advance();
                if (_.offset < _.src.len && (_.src[_.offset] == '+' || _.src[_.offset] == '-')) * = _.advance();
                if (_.offset >= _.src.len || _.src[_.offset] < '0' || _.src[_.offset] > '9') return error.InvalidNumber;
                while (_.offset < _.src.len && _.src[_.offset] >= '0' && _.src[_.offset] <= '9') * = _.advance();
            }
            return Token {
                kind: if (is_float) TokenKind.Float else TokenKind.Int,
                lexeme: _.src[start.._.offset],
                pos: pos,
            };
        }

        if (c == '_' || std.ascii.isAlphabetic(c)) {
            while (_.offset < _.src.len) {
                const ch = _.src[_.offset];
                if (ch == '_' || std.ascii.isAlphabetic(ch) || std.ascii.isDigit(ch)) {
                    * = _.advance();
                } else {
                    break;
                }
            }
            return Token { kind: TokenKind.Name, lexeme: _.src[start.._.offset], pos: pos };
        }

        return error.UnexpectedCharacter;
    }
}
