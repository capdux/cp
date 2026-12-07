// Full 1:1 port of crates.io/protobuf-support@3.7.2 src/lexer/lexer_impl.rs
// Protobuf, TextFormat, and JSON lexer with line/col location tracking and string escape decoding.

const std = @import("std");
import { decodeCodepoint, encodeCodepoint, isValidUtf8 } from "cap:utf8";
import {
    Loc,
    FIRST_COL,
    ParserLanguage,
    StrLit,
    StrLitDecodeError,
    JsonNumberLit,
    Token,
    TokenWithLocation,
    LexerError,
    DecodedBytes,
    PROTOBUF_NAN,
    PROTOBUF_INF,
    parseProtobufFloat,
} from "./lexer_types.cp";

/// Returns true if `c` is an ASCII/Unicode alphabetic letter or underscore.
pub fn isLetter(c: u32): bool {
    if (c < 128) {
        const b: u8 = @intCast(c);
        return (b >= 'A' && b <= 'Z') || (b >= 'a' && b <= 'z') || b == '_';
    }
    return true;
}

/// Returns true if `c` is an ASCII alphanumeric character or underscore.
pub fn isIdentPart(c: u32): bool {
    if (c >= 128) return false;
    const b: u8 = @intCast(c);
    return (b >= 'A' && b <= 'Z') || (b >= 'a' && b <= 'z') || (b >= '0' && b <= '9') || b == '_';
}

/// Returns true if `c` is an ASCII whitespace character (or Unicode whitespace).
pub fn isWhitespace(c: u32): bool {
    return c == ' ' || c == '\t' || c == '\n' || c == '\r' || c == 0x0b || c == 0x0c || c == 0xA0 || c == 0xFEFF;
}

/// Returns true if `c` is an ASCII hex digit.
pub fn isAsciiHexDigit(c: u32): bool {
    return (c >= '0' && c <= '9') || (c >= 'a' && c <= 'f') || (c >= 'A' && c <= 'F');
}

/// Returns true if `c` is an ASCII decimal digit.
pub fn isAsciiDigit(c: u32): bool {
    return c >= '0' && c <= '9';
}

/// Returns true if `c` is an ASCII punctuation character.
pub fn isAsciiPunctuation(c: u32): bool {
    if (c >= 128) return false;
    const b: u8 = @intCast(c);
    return (b >= 0x21 && b <= 0x2f) ||
        (b >= 0x3a && b <= 0x40) ||
        (b >= 0x5b && b <= 0x60) ||
        (b >= 0x7b && b <= 0x7e);
}

/// Returns true if `c` is contained in the ASCII string `alphabet`.
fn charInAsciiStr(c: u32, alphabet: []const u8): bool {
    if (c >= 128) return false;
    const b: u8 = @intCast(c);
    for (ch of alphabet) {
        if (ch == b) return true;
    }
    return false;
}

/// Low-level protobuf / text-format / JSON lexer with 1-based line/column tracking.
pub struct Lexer {
    language: ParserLanguage,
    input: []const u8,
    pos: usize,
    loc: Loc,

    pub static fn init(input: []const u8, language: ParserLanguage): Lexer {
        return Lexer {
            language: language,
            input: input,
            pos: 0,
            loc: Loc.start(),
        };
    }

    /// Returns true when all bytes have been consumed.
    pub fn eof(): bool {
        return _.pos >= _.input.len;
    }

    /// Returns the remaining unconsumed slice.
    pub fn remChars(): []const u8 {
        return _.input[_.pos..];
    }

    /// Decodes and advances one Unicode scalar value, updating `loc`.
    pub fn nextCharOpt(*_): u32? {
        if (_.pos >= _.input.len) return null;
        const d = decodeCodepoint(_.input, _.pos);
        const step: usize = if (d.len > 0) d.len else 1;
        _.pos += step;
        if (d.codepoint == '\n') {
            _.loc.line += 1;
            _.loc.col = FIRST_COL;
        } else {
            _.loc.col += 1;
        }
        return d.codepoint;
    }

    /// Returns the next scalar value without advancing.
    pub fn lookaheadChar(): u32? {
        if (_.pos >= _.input.len) return null;
        const d = decodeCodepoint(_.input, _.pos);
        return d.codepoint;
    }

    /// Returns true if the next scalar value is in `alphabet`.
    pub fn lookaheadCharIsIn(alphabet: []const u8): bool {
        if (c := _.lookaheadChar()) {
            return charInAsciiStr(c, alphabet);
        }
        return false;
    }

    /// Returns the next scalar value or `LexerError.UnexpectedEof`.
    pub fn nextChar(*_): !u32 {
        if (c := _.nextCharOpt()) {
            return c;
        }
        return LexerError.UnexpectedEof;
    }

    /// Advances while predicate `pred` matches and returns the matched slice.
    pub fn takeWhile(*_, pred: *const fn (u32) bool): []const u8 {
        const start = _.pos;
        while (c := _.lookaheadChar()) {
            if (!pred(c)) break;
            * = _.nextCharOpt();
        }
        return _.input[start.._.pos];
    }

    /// Skips consecutive whitespace characters.
    pub fn skipWhitespaces(*_) {
        while (c := _.lookaheadChar()) {
            if (!isWhitespace(c)) break;
            * = _.nextCharOpt();
        }
    }

    /// Returns true if the remaining input starts with `s`.
    pub fn lookaheadIsStr(s: []const u8): bool {
        return std.mem.startsWith(u8, _.remChars(), s);
    }

    /// Advances to byte offset `new_pos`, updating line and column accurately.
    pub fn skipToPos(*_, new_pos: usize): []const u8 {
        const start = _.pos;
        while (_.pos < new_pos && _.pos < _.input.len) {
            * = _.nextCharOpt();
        }
        return _.input[start.._.pos];
    }

    /// If remaining input starts with `s`, consumes it and returns true.
    pub fn skipIfLookaheadIsStr(*_, s: []const u8): bool {
        if (_.lookaheadIsStr(s)) {
            * = _.skipToPos(_.pos + s.len);
            return true;
        }
        return false;
    }

    /// Skips a C-style `/* ... */` block comment.
    fn skipCComment(*_): !void {
        if (_.skipIfLookaheadIsStr("/*")) {
            const end_marker = "*/";
            if (idx := std.mem.indexOf(u8, _.remChars(), end_marker)) {
                * = _.skipToPos(_.pos + idx + end_marker.len);
                return;
            }
            return LexerError.UnexpectedEof;
        }
    }

    /// Skips a C++-style `// ...` line comment.
    fn skipCppComment(*_) {
        if (_.skipIfLookaheadIsStr("//")) {
            while (c := _.nextCharOpt()) {
                if (c == '\n') break;
            }
        }
    }

    /// Skips a shell-style `# ...` line comment.
    fn skipShComment(*_) {
        if (_.skipIfLookaheadIsStr("#")) {
            while (c := _.nextCharOpt()) {
                if (c == '\n') break;
            }
        }
    }

    /// Skips a comment according to the active `ParserLanguage`.
    fn skipComment(*_): !void {
        switch (_.language) {
            .Proto => {
                try _.skipCComment();
                _.skipCppComment();
            },
            .TextFormat => {
                _.skipShComment();
            },
            .Json => {},
        }
    }

    /// Skips all interleaved whitespace and comments.
    pub fn skipWs(*_): !void {
        while (true) {
            const prev_pos = _.pos;
            _.skipWhitespaces();
            try _.skipComment();
            if (prev_pos == _.pos) {
                return;
            }
        }
    }

    /// Consumes the next char if it equals `expect`.
    pub fn nextCharIfEq(*_, expect_ch: u32): bool {
        if (c := _.lookaheadChar()) {
            if (c == expect_ch) {
                * = _.nextCharOpt();
                return true;
            }
        }
        return false;
    }

    /// Consumes the next char if it is in `alphabet`.
    pub fn nextCharIfIn(*_, alphabet: []const u8): u32? {
        if (c := _.lookaheadChar()) {
            if (charInAsciiStr(c, alphabet)) {
                return _.nextCharOpt();
            }
        }
        return null;
    }

    /// Expects the next char to equal `expect_ch` or returns `LexerError.ExpectChar`.
    pub fn nextCharExpectEq(*_, expect_ch: u32): !void {
        if (_.nextCharIfEq(expect_ch)) return;
        return LexerError.ExpectChar;
    }

    /// Parses an identifier: `letter { letter | decimalDigit | "_" }`.
    pub fn nextIdentOpt(*_, alloc: std.mem.Allocator): !([]const u8)? {
        if (first := _.lookaheadChar()) {
            if (!isLetter(first)) return null;
            const start = _.pos;
            * = _.nextCharOpt();
            while (c := _.lookaheadChar()) {
                if (!isIdentPart(c)) break;
                * = _.nextCharOpt();
            }
            return try alloc.dupe(u8, _.input[start.._.pos]);
        }
        return null;
    }

    /// Parses a hexadecimal integer literal: `0x...` or `0X...`.
    fn nextHexLitOpt(*_): !u64? {
        if (_.skipIfLookaheadIsStr("0x") || _.skipIfLookaheadIsStr("0X")) {
            const start = _.pos;
            while (c := _.lookaheadChar()) {
                if (!isAsciiHexDigit(c)) break;
                * = _.nextCharOpt();
            }
            const s = _.input[start.._.pos];
            if (s.len == 0) return LexerError.ParseIntError;
            return std.fmt.parseInt(u64, s, 16) catch return LexerError.ParseIntError;
        }
        return null;
    }

    /// Parses a decimal or octal integer literal (matches upstream radix-10 behavior).
    fn nextDecimalOctalLitOpt(*_): !u64? {
        let saved = _.*;
        const start = saved.pos;
        if (c := saved.lookaheadChar()) {
            if (isAsciiDigit(c)) {
                * = saved.nextCharOpt();
                while (d := saved.lookaheadChar()) {
                    if (!isAsciiDigit(d)) break;
                    * = saved.nextCharOpt();
                }
                const s = saved.input[start..saved.pos];
                const val = std.fmt.parseInt(u64, s, 10) catch return LexerError.ParseIntError;
                _.* = saved;
                return val;
            }
        }
        return null;
    }

    /// Parses a single hex digit (`0-9`, `A-F`, `a-f`).
    pub fn nextHexDigit(*_): !u32 {
        let saved = _.*;
        const c = try saved.nextChar();
        const r: u32 = if (c >= '0' && c <= '9')
            c - '0'
        else if (c >= 'A' && c <= 'F')
            c - 'A' + 10
        else if (c >= 'a' && c <= 'f')
            c - 'a' + 10
        else
            return LexerError.ExpectHexDigit;
        _.* = saved;
        return r;
    }

    /// Parses a single octal digit (`0-7` / upstream checks `0-9`).
    fn nextOctalDigit(*_): !u32 {
        if (c := _.lookaheadChar()) {
            if (c >= '0' && c <= '7') {
                * = _.nextCharOpt();
                return c - '0';
            }
        }
        return LexerError.ExpectOctDigit;
    }

    /// Parses a single decimal digit (`0-9`).
    fn nextDecimalDigit(*_): !u32 {
        if (c := _.lookaheadChar()) {
            if (c >= '0' && c <= '9') {
                * = _.nextCharOpt();
                return c - '0';
            }
        }
        return LexerError.ExpectDecDigit;
    }

    /// Parses one or more decimal digits.
    fn nextDecimalDigits(*_): !void {
        * = try _.nextDecimalDigit();
        while (c := _.lookaheadChar()) {
            if (!isAsciiDigit(c)) break;
            * = _.nextCharOpt();
        }
    }

    /// Parses a protobuf integer literal (`decimalLit | octalLit | hexLit`).
    pub fn nextIntLitOpt(*_): !u64? {
        try _.skipWs();
        if (h := try _.nextHexLitOpt()) {
            return h;
        }
        if (d := try _.nextDecimalOctalLitOpt()) {
            return d;
        }
        return null;
    }

    /// Parses an optional floating-point exponent: `( "e" | "E" ) [ "+" | "-" ] decimals`.
    fn nextExponentOpt(*_): !bool {
        if (_.nextCharIfIn("eE") != null) {
            * = _.nextCharIfIn("+-");
            try _.nextDecimalDigits();
            return true;
        }
        return false;
    }

    /// Recognizes a protobuf float literal (excluding `inf`/`nan` which are idents).
    fn nextFloatLit(*_): !void {
        if (_.nextCharIfEq('.')) {
            try _.nextDecimalDigits();
            * = try _.nextExponentOpt();
        } else {
            try _.nextDecimalDigits();
            if (_.nextCharIfEq('.')) {
                try _.nextDecimalDigits();
                * = try _.nextExponentOpt();
            } else {
                const has_exp = try _.nextExponentOpt();
                if (!has_exp) {
                    return LexerError.IncorrectFloatLit;
                }
            }
        }
    }

    /// Decodes a single character or escape sequence inside a protobuf string literal.
    pub fn nextStrLitBytes(*_): !DecodedBytes {
        const c = try _.nextChar();
        if (c == '\\') {
            const esc = try _.nextChar();
            switch (esc) {
                '\'' => return DecodedBytes.byte('\''),
                '"' => return DecodedBytes.byte('"'),
                '\\' => return DecodedBytes.byte('\\'),
                'a' => return DecodedBytes.byte(0x07),
                'b' => return DecodedBytes.byte(0x08),
                'f' => return DecodedBytes.byte(0x0c),
                'n' => return DecodedBytes.byte('\n'),
                'r' => return DecodedBytes.byte('\r'),
                't' => return DecodedBytes.byte('\t'),
                'v' => return DecodedBytes.byte(0x0b),
                'x', 'X' => {
                    const d1: u8 = @intCast(try _.nextHexDigit());
                    const d2: u8 = @intCast(try _.nextHexDigit());
                    return DecodedBytes.byte((d1 << 4) | d2);
                },
                else => {
                    if (esc >= '0' && esc <= '7') {
                        let r: u8 = @intCast(esc - '0');
                        for (_i of 0..2) {
                            const oct = _.nextOctalDigit() catch break;
                            r = (r << 3) + @as(u8, @intCast(oct));
                        }
                        return DecodedBytes.byte(r);
                    }
                    return DecodedBytes.fromChar(esc);
                },
            }
        }
        if (c == '\n' || c == 0) {
            return LexerError.IncorrectInput;
        }
        return DecodedBytes.fromChar(c);
    }

    /// Decodes a single character or JSON escape sequence (`\"`, `\\`, `\/`, `\b`, `\f`, `\n`, `\r`, `\t`, `\uXXXX`).
    pub fn nextJsonCharValue(*_): !u32 {
        const c = try _.nextChar();
        if (c == '\\') {
            const esc = try _.nextChar();
            switch (esc) {
                '"' => return '"',
                '\'' => return '\'',
                '\\' => return '\\',
                '/' => return '/',
                'b' => return 0x08,
                'f' => return 0x0c,
                'n' => return '\n',
                'r' => return '\r',
                't' => return '\t',
                'u' => {
                    let v: u32 = 0;
                    for (_i of 0..4) {
                        const digit = try _.nextHexDigit();
                        v = v * 16 + digit;
                    }
                    if (v > 0x10FFFF || (v >= 0xD800 && v <= 0xDFFF)) {
                        return LexerError.IncorrectUnicodeChar;
                    }
                    return v;
                },
                else => return LexerError.IncorrectJsonEscape,
            }
        }
        return c;
    }

    /// Parses one or more adjacent quoted string literals, concatenating their raw escaped content.
    fn nextStrLitRaw(*_, alloc: std.mem.Allocator): ![]const u8 {
        let raw: std.ArrayList(u8) = .empty;
        errdefer raw.deinit(alloc);

        let first = true;
        while (true) {
            if (!first) {
                try _.skipWs();
            }
            const start = _.pos;
            const q_opt = _.nextCharIfIn("'\"");
            if (q_opt == null) {
                if (!first) break;
                return LexerError.IncorrectInput;
            }
            const q = q_opt.?;
            first = false;
            while (true) {
                if (la := _.lookaheadChar()) {
                    if (la == q) break;
                }
                * = try _.nextStrLitBytes();
            }
            try _.nextCharExpectEq(q);
            try raw.appendSlice(alloc, _.input[start + 1 .. _.pos - 1]);
        }
        return try raw.toOwnedSlice(alloc);
    }

    /// Parses an optional quoted string literal.
    fn nextStrLitRawOpt(*_, alloc: std.mem.Allocator): !([]const u8)? {
        if (_.lookaheadCharIsIn("'\"")) {
            return try _.nextStrLitRaw(alloc);
        }
        return null;
    }

    /// Parses the next token as a RFC 8259 JSON number.
    fn nextJsonNumberOpt(*_, alloc: std.mem.Allocator): !JsonNumberLit? {
        if (!_.lookaheadCharIsIn("-0123456789")) {
            return null;
        }
        let s: std.ArrayList(u8) = .empty;
        errdefer s.deinit(alloc);

        if (_.nextCharIfEq('-')) {
            try s.append(alloc, '-');
        }
        if (_.nextCharIfEq('0')) {
            try s.append(alloc, '0');
        } else {
            const first_d = _.lookaheadChar() ?? return LexerError.IncorrectJsonNumber;
            if (first_d < '1' || first_d > '9') return LexerError.IncorrectJsonNumber;
            * = _.nextCharOpt();
            try s.append(alloc, @intCast(first_d));
            while (d := _.lookaheadChar()) {
                if (!isAsciiDigit(d)) break;
                * = _.nextCharOpt();
                try s.append(alloc, @intCast(d));
            }
        }

        if (_.nextCharIfEq('.')) {
            try s.append(alloc, '.');
            const frac_d = _.lookaheadChar() ?? return LexerError.IncorrectJsonNumber;
            if (!isAsciiDigit(frac_d)) return LexerError.IncorrectJsonNumber;
            * = _.nextCharOpt();
            try s.append(alloc, @intCast(frac_d));
            while (d := _.lookaheadChar()) {
                if (!isAsciiDigit(d)) break;
                * = _.nextCharOpt();
                try s.append(alloc, @intCast(d));
            }
        }

        if (exp_c := _.nextCharIfIn("eE")) {
            try s.append(alloc, @intCast(exp_c));
            if (sign_c := _.nextCharIfIn("+-")) {
                try s.append(alloc, @intCast(sign_c));
            }
            const exp_d = _.lookaheadChar() ?? return LexerError.IncorrectJsonNumber;
            if (!isAsciiDigit(exp_d)) return LexerError.IncorrectJsonNumber;
            * = _.nextCharOpt();
            try s.append(alloc, @intCast(exp_d));
            while (d := _.lookaheadChar()) {
                if (!isAsciiDigit(d)) break;
                * = _.nextCharOpt();
                try s.append(alloc, @intCast(d));
            }
        }

        return JsonNumberLit.init(try s.toOwnedSlice(alloc));
    }

    fn nextTokenInner(*_, alloc: std.mem.Allocator): !Token {
        if (_.language == .Json) {
            if (v := try _.nextJsonNumberOpt(alloc)) {
                return Token.makeJsonNumber(v.raw);
            }
        }

        if (ident := try _.nextIdentOpt(alloc)) {
            if (_.language != .Json && std.mem.eql(u8, ident, PROTOBUF_NAN)) {
                alloc.free(ident);
                return Token.makeFloatLit(std.math.nan(f64));
            }
            if (_.language != .Json && std.mem.eql(u8, ident, PROTOBUF_INF)) {
                alloc.free(ident);
                return Token.makeFloatLit(std.math.inf(f64));
            }
            return Token.makeIdent(ident);
        }

        if (_.language != .Json) {
            let saved = _.*;
            const start = saved.pos;
            let is_float = true;
            saved.nextFloatLit() catch {
                is_float = false;
            };
            if (is_float) {
                const f = parseProtobufFloat(_.input[start..saved.pos]) catch return LexerError.IncorrectFloatLit;
                _.* = saved;
                return Token.makeFloatLit(f);
            }

            if (lit := try _.nextIntLitOpt()) {
                return Token.makeIntLit(lit);
            }
        }

        if (escaped := try _.nextStrLitRawOpt(alloc)) {
            return Token.makeStrLit(escaped);
        }

        if (c := _.lookaheadChar()) {
            if (isAsciiPunctuation(c)) {
                * = _.nextCharOpt();
                return Token.makeSymbol(c);
            }
        }

        if (ident := try _.nextIdentOpt(alloc)) {
            return Token.makeIdent(ident);
        }

        return LexerError.IncorrectInput;
    }

    /// Reads the next token with its start location, or `null` at EOF.
    pub fn nextToken(*_, alloc: std.mem.Allocator): !TokenWithLocation? {
        try _.skipWs();
        const start_loc = _.loc;
        if (_.eof()) {
            return null;
        }
        const tok = try _.nextTokenInner(alloc);
        try _.skipWs();
        return TokenWithLocation {
            token: tok,
            loc: start_loc,
        };
    }
}

/// Decodes a `StrLit`'s escaped bytes into raw `[]u8`.
pub fn decodeStrLitBytes(alloc: std.mem.Allocator, lit: StrLit): ![]u8 {
    let lexer = Lexer.init(lit.escaped, .Json);
    let out: std.ArrayList(u8) = .empty;
    errdefer out.deinit(alloc);
    while (!lexer.eof()) {
        const db = lexer.nextStrLitBytes() catch return StrLitDecodeError.OtherError;
        try out.appendSlice(alloc, db.bytes());
    }
    return try out.toOwnedSlice(alloc);
}

/// Decodes a `StrLit`'s escaped bytes and validates UTF-8 via `cap:utf8`.
pub fn decodeStrLitUtf8(alloc: std.mem.Allocator, lit: StrLit): ![]u8 {
    const raw = try decodeStrLitBytes(alloc, lit);
    if (!isValidUtf8(raw)) {
        alloc.free(raw);
        return StrLitDecodeError.InvalidUtf8;
    }
    return raw;
}
