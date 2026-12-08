// lexer.cp — Pure CP Protobuf .proto lexer and string literal decoder
// Ported from crates.io/protobuf-parse@3.7.2 & protobuf-support lexer

const std = @import("std");

pub err LexerError {
    UnexpectedEof,
    UnterminatedString,
    UnterminatedBlockComment,
    InvalidEscapeSequence,
    InvalidNumberLiteral,
    IntegerOverflow,
    UnexpectedToken,
    UnexpectedChar,
    OutOfMemory,
}

/// 1-based source location (line and column) in a `.proto` file.
pub struct Loc {
    line: u32,
    col: u32,

    pub static fn start(): Loc {
        return Loc{ .line = 1, .col = 1 };
    }

    pub fn eql(_: Loc, other: Loc): bool {
        return _.line == other.line and _.col == other.col;
    }
}

pub enum TokenKind {
    Ident,
    Symbol,
    IntLit,
    FloatLit,
    StrLit,
    Eof,
}

/// Escaped protobuf string literal (without outer quotes).
pub struct StrLit {
    escaped: []const u8,

    pub static fn fromEscaped(allocator: std.mem.Allocator, s: []const u8): StrLit! {
        return StrLit{ .escaped = try allocator.dupe(u8, s) };
    }

    pub fn deinit(*_: StrLit, allocator: std.mem.Allocator) {
        allocator.free(_.escaped);
        _.escaped = "";
    }

    pub fn clone(_: StrLit, allocator: std.mem.Allocator): StrLit! {
        return StrLit{ .escaped = try allocator.dupe(u8, _.escaped) };
    }

    pub fn asEscaped(_: StrLit): []const u8 {
        return _.escaped;
    }

    pub fn eql(_: StrLit, other: StrLit): bool {
        return std.mem.eql(u8, _.escaped, other.escaped);
    }

    /// Formats the string literal wrapped in double quotes.
    pub fn quoted(_: StrLit, allocator: std.mem.Allocator): []u8! {
        let out = try allocator.alloc(u8, _.escaped.len + 2);
        out[0] = '"';
        @memcpy(out[1 .. _.escaped.len + 1], _.escaped);
        out[_.escaped.len + 1] = '"';
        return out;
    }

    /// Decodes C/Protobuf escape sequences into raw bytes.
    pub fn decodeBytes(_: StrLit, allocator: std.mem.Allocator): []u8! {
        let out = std.ArrayListUnmanaged(u8).empty;
        errdefer out.deinit(allocator);
        try out.ensureTotalCapacity(allocator, _.escaped.len);

        let i: usize = 0;
        const src = _.escaped;
        while (i < src.len) {
            const c = src[i];
            if (c != '\\') {
                try out.append(allocator, c);
                i += 1;
                continue;
            }
            i += 1;
            if (i >= src.len) return error.InvalidEscapeSequence;
            const esc = src[i];
            i += 1;
            switch (esc) {
                'a' => try out.append(allocator, 0x07),
                'b' => try out.append(allocator, 0x08),
                'f' => try out.append(allocator, 0x0C),
                'n' => try out.append(allocator, '\n'),
                'r' => try out.append(allocator, '\r'),
                't' => try out.append(allocator, '\t'),
                'v' => try out.append(allocator, 0x0B),
                '\\' => try out.append(allocator, '\\'),
                '\'' => try out.append(allocator, '\''),
                '"' => try out.append(allocator, '"'),
                '?' => try out.append(allocator, '?'),
                '0'...'7' => {
                    let val: u32 = @as(u32, esc - '0');
                    let digits: usize = 1;
                    while (digits < 3 and i < src.len and src[i] >= '0' and src[i] <= '7') {
                        val = val * 8 + @as(u32, src[i] - '0');
                        i += 1;
                        digits += 1;
                    }
                    try out.append(allocator, @as(u8, @truncate(val)));
                },
                'x', 'X' => {
                    if (i >= src.len) return error.InvalidEscapeSequence;
                    const h1 = hexDigitValue(src[i]) orelse return error.InvalidEscapeSequence;
                    i += 1;
                    let val: u8 = h1;
                    if (i < src.len) {
                        if (h2 := hexDigitValue(src[i])) {
                            val = (val << 4) | h2;
                            i += 1;
                        }
                    }
                    try out.append(allocator, val);
                },
                'u' => {
                    if (i + 4 > src.len) return error.InvalidEscapeSequence;
                    const cp = try parseHexU21(src[i .. i + 4]);
                    i += 4;
                    let utf8_buf: [4]u8 = undefined;
                    const n = std.unicode.utf8Encode(cp, &utf8_buf) catch return error.InvalidEscapeSequence;
                    try out.appendSlice(allocator, utf8_buf[0..n]);
                },
                'U' => {
                    if (i + 8 > src.len) return error.InvalidEscapeSequence;
                    const cp = try parseHexU21(src[i .. i + 8]);
                    i += 8;
                    let utf8_buf: [4]u8 = undefined;
                    const n = std.unicode.utf8Encode(cp, &utf8_buf) catch return error.InvalidEscapeSequence;
                    try out.appendSlice(allocator, utf8_buf[0..n]);
                },
                else => return error.InvalidEscapeSequence,
            }
        }
        return try out.toOwnedSlice(allocator);
    }

    /// Decodes escape sequences and validates UTF-8.
    pub fn decodeUtf8(_: StrLit, allocator: std.mem.Allocator): []u8! {
        const bytes = try _.decodeBytes(allocator);
        if (!std.unicode.utf8ValidateSlice(bytes)) {
            allocator.free(bytes);
            return error.InvalidEscapeSequence;
        }
        return bytes;
    }
}

fn hexDigitValue(c: u8): u8? {
    if (c >= '0' and c <= '9') return c - '0';
    if (c >= 'a' and c <= 'f') return c - 'a' + 10;
    if (c >= 'A' and c <= 'F') return c - 'A' + 10;
    return null;
}

fn parseHexU21(hex: []const u8): u21! {
    let acc: u32 = 0;
    for (c of hex) {
        const d = hexDigitValue(c) orelse return error.InvalidEscapeSequence;
        acc = (acc << 4) | @as(u32, d);
    }
    if (acc > 0x10FFFF) return error.InvalidEscapeSequence;
    return @as(u21, @intCast(acc));
}

/// Formats a floating point value in protobuf style (`inf`, `-inf`, `nan`, or decimal).
pub fn formatProtobufFloat(allocator: std.mem.Allocator, v: f64): []u8! {
    if (std.math.isNan(v)) {
        return try allocator.dupe(u8, "nan");
    }
    if (std.math.isPositiveInf(v)) {
        return try allocator.dupe(u8, "inf");
    }
    if (std.math.isNegativeInf(v)) {
        return try allocator.dupe(u8, "-inf");
    }
    return try std.fmt.allocPrint(allocator, "{d}", .{v});
}

/// A single lexical token from a `.proto` source buffer.
pub struct Token {
    kind: TokenKind,
    loc: Loc,
    text: []const u8,
    symbol: u8,
    int_val: u64,
    float_val: f64,

    pub static fn eof(loc: Loc): Token {
        return Token{
            .kind = TokenKind.Eof,
            .loc = loc,
            .text = "",
            .symbol = 0,
            .int_val = 0,
            .float_val = 0.0,
        };
    }

    pub fn isEof(_: Token): bool {
        return _.kind == TokenKind.Eof;
    }

    pub fn isIdent(_: Token, s: []const u8): bool {
        return _.kind == TokenKind.Ident and std.mem.eql(u8, _.text, s);
    }

    pub fn isSymbol(_: Token, sym: u8): bool {
        return _.kind == TokenKind.Symbol and _.symbol == sym;
    }
}

/// Streaming Protobuf tokenizer with 1-token lookahead and line/column tracking.
pub struct Tokenizer {
    input: []const u8,
    pos: usize,
    line: u32,
    col: u32,
    peeked: Token?,

    pub static fn init(input: []const u8): Tokenizer {
        return Tokenizer{
            .input = input,
            .pos = 0,
            .line = 1,
            .col = 1,
            .peeked = null,
        };
    }

    pub fn loc(_: Tokenizer): Loc {
        if (tok := _.peeked) {
            return tok.loc;
        }
        return Loc{ .line = _.line, .col = _.col };
    }

    fn currentByte(_: Tokenizer): u8? {
        if (_.pos >= _.input.len) return null;
        return _.input[_.pos];
    }

    fn peekByteAt(_: Tokenizer, offset: usize): u8? {
        if (_.pos + offset >= _.input.len) return null;
        return _.input[_.pos + offset];
    }

    fn advanceByte(*_: Tokenizer): u8? {
        if (_.pos >= _.input.len) return null;
        const c = _.input[_.pos];
        _.pos += 1;
        if (c == '\n') {
            _.line += 1;
            _.col = 1;
        } else {
            _.col += 1;
        }
        return c;
    }

    /// Skips whitespace, `//` line comments, and `/* ... */` block comments.
    pub fn skipWsAndComments(*_: Tokenizer): void! {
        while (_.pos < _.input.len) {
            const c = _.input[_.pos];
            if (c == ' ' or c == '\t' or c == '\r' or c == '\n' or c == 0x0B or c == 0x0C) {
                * = _.advanceByte();
                continue;
            }
            if (c == '/' and _.pos + 1 < _.input.len) {
                const next_ch = _.input[_.pos + 1];
                if (next_ch == '/') {
                    * = _.advanceByte();
                    * = _.advanceByte();
                    while (ch := _.advanceByte()) {
                        if (ch == '\n') break;
                    }
                    continue;
                }
                if (next_ch == '*') {
                    * = _.advanceByte();
                    * = _.advanceByte();
                    let closed: bool = false;
                    while (_.pos < _.input.len) {
                        const b = _.advanceByte() orelse break;
                        if (b == '*' and (_.currentByte() orelse 0) == '/') {
                            * = _.advanceByte();
                            closed = true;
                            break;
                        }
                    }
                    if (!closed) return error.UnterminatedBlockComment;
                    continue;
                }
            }
            break;
        }
    }

    /// Returns the next token without consuming it.
    pub fn peek(*_: Tokenizer): Token! {
        if (tok := _.peeked) {
            return tok;
        }
        const tok = try _.scanNextToken();
        _.peeked = tok;
        return tok;
    }

    /// Consumes and returns the next token.
    pub fn next(*_: Tokenizer): Token! {
        if (tok := _.peeked) {
            _.peeked = null;
            return tok;
        }
        return _.scanNextToken();
    }

    pub fn isEof(*_: Tokenizer): bool! {
        const tok = try _.peek();
        return tok.kind == TokenKind.Eof;
    }

    pub fn lookaheadIsSymbol(*_: Tokenizer, sym: u8): bool! {
        const tok = try _.peek();
        return tok.isSymbol(sym);
    }

    pub fn lookaheadIsIdent(*_: Tokenizer, ident: []const u8): bool! {
        const tok = try _.peek();
        return tok.isIdent(ident);
    }

    pub fn lookaheadIsAnyIdent(*_: Tokenizer): bool! {
        const tok = try _.peek();
        return tok.kind == TokenKind.Ident;
    }

    pub fn lookaheadIsStrLit(*_: Tokenizer): bool! {
        const tok = try _.peek();
        return tok.kind == TokenKind.StrLit;
    }

    pub fn lookaheadIsIntLit(*_: Tokenizer): bool! {
        const tok = try _.peek();
        return tok.kind == TokenKind.IntLit;
    }

    pub fn nextSymbolIfEq(*_: Tokenizer, sym: u8): bool! {
        if (try _.lookaheadIsSymbol(sym)) {
            * = try _.next();
            return true;
        }
        return false;
    }

    pub fn nextSymbolExpectEq(*_: Tokenizer, sym: u8): void! {
        const tok = try _.next();
        if (!tok.isSymbol(sym)) return error.UnexpectedToken;
    }

    pub fn nextIdentIfEq(*_: Tokenizer, ident: []const u8): bool! {
        if (try _.lookaheadIsIdent(ident)) {
            * = try _.next();
            return true;
        }
        return false;
    }

    pub fn nextIdentExpectEq(*_: Tokenizer, ident: []const u8): void! {
        const tok = try _.next();
        if (!tok.isIdent(ident)) return error.UnexpectedToken;
    }

    pub fn nextIdent(*_: Tokenizer): []const u8! {
        const tok = try _.next();
        if (tok.kind != TokenKind.Ident) return error.UnexpectedToken;
        return tok.text;
    }

    pub fn nextIntLit(*_: Tokenizer): u64! {
        const tok = try _.next();
        if (tok.kind != TokenKind.IntLit) return error.UnexpectedToken;
        return tok.int_val;
    }

    /// Reads one or more adjacent string literals and concatenates their escaped contents.
    pub fn nextStrLit(*_: Tokenizer, allocator: std.mem.Allocator): StrLit! {
        const first = try _.next();
        if (first.kind != TokenKind.StrLit) return error.UnexpectedToken;
        let buf = std.ArrayListUnmanaged(u8).empty;
        errdefer buf.deinit(allocator);
        try buf.appendSlice(allocator, first.text);
        while (try _.lookaheadIsStrLit()) {
            const more = try _.next();
            try buf.appendSlice(allocator, more.text);
        }
        return StrLit{ .escaped = try buf.toOwnedSlice(allocator) };
    }

    /// Reads one or more adjacent string literals and returns their decoded UTF-8 text.
    pub fn nextStrLitDecoded(*_: Tokenizer, allocator: std.mem.Allocator): []u8! {
        let lit = try _.nextStrLit(allocator);
        defer lit.deinit(allocator);
        return lit.decodeUtf8(allocator);
    }

    fn scanNextToken(*_: Tokenizer): Token! {
        try _.skipWsAndComments();
        const start_loc = Loc{ .line = _.line, .col = _.col };
        const c = _.currentByte() orelse return Token.eof(start_loc);

        // Identifier: [A-Za-z_][A-Za-z0-9_]*
        if ((c >= 'a' and c <= 'z') or (c >= 'A' and c <= 'Z') or c == '_') {
            const start = _.pos;
            while (ch := _.currentByte()) {
                if ((ch >= 'a' and ch <= 'z') or (ch >= 'A' and ch <= 'Z') or (ch >= '0' and ch <= '9') or ch == '_') {
                    * = _.advanceByte();
                } else {
                    break;
                }
            }
            return Token{
                .kind = TokenKind.Ident,
                .loc = start_loc,
                .text = _.input[start.._.pos],
                .symbol = 0,
                .int_val = 0,
                .float_val = 0.0,
            };
        }

        // String literal: '...' or "..."
        if (c == '"' or c == '\'') {
            const quote = c;
            * = _.advanceByte();
            const content_start = _.pos;
            let closed: bool = false;
            while (ch := _.currentByte()) {
                if (ch == '\n' or ch == '\r') {
                    return error.UnterminatedString;
                }
                if (ch == '\\') {
                    * = _.advanceByte();
                    if (_.currentByte() == null) return error.UnterminatedString;
                    * = _.advanceByte();
                    continue;
                }
                if (ch == quote) {
                    const content_end = _.pos;
                    * = _.advanceByte();
                    closed = true;
                    return Token{
                        .kind = TokenKind.StrLit,
                        .loc = start_loc,
                        .text = _.input[content_start..content_end],
                        .symbol = 0,
                        .int_val = 0,
                        .float_val = 0.0,
                    };
                }
                * = _.advanceByte();
            }
            if (!closed) return error.UnterminatedString;
        }

        // Number literal: digits or `.digit`
        const is_dot_float = (c == '.') and (_.peekByteAt(1) != null) and (_.peekByteAt(1).? >= '0' and _.peekByteAt(1).? <= '9');
        if ((c >= '0' and c <= '9') or is_dot_float) {
            return _.scanNumber(start_loc);
        }

        // Single-character punctuation/symbol
        if (isProtoSymbol(c)) {
            const start = _.pos;
            * = _.advanceByte();
            return Token{
                .kind = TokenKind.Symbol,
                .loc = start_loc,
                .text = _.input[start.._.pos],
                .symbol = c,
                .int_val = 0,
                .float_val = 0.0,
            };
        }

        return error.UnexpectedChar;
    }

    fn scanNumber(*_: Tokenizer, start_loc: Loc): Token! {
        const start = _.pos;
        const first = _.currentByte() orelse return error.InvalidNumberLiteral;

        // Hex literal: 0x... or 0X...
        if (first == '0') {
            const second = _.peekByteAt(1) orelse 0;
            if (second == 'x' or second == 'X') {
                * = _.advanceByte();
                * = _.advanceByte();
                const digits_start = _.pos;
                while (ch := _.currentByte()) {
                    if (hexDigitValue(ch) != null) {
                        * = _.advanceByte();
                    } else {
                        break;
                    }
                }
                if (_.pos == digits_start) return error.InvalidNumberLiteral;
                const val = std.fmt.parseInt(u64, _.input[digits_start.._.pos], 16) catch return error.IntegerOverflow;
                return Token{
                    .kind = TokenKind.IntLit,
                    .loc = start_loc,
                    .text = _.input[start.._.pos],
                    .symbol = 0,
                    .int_val = val,
                    .float_val = 0.0,
                };
            }
        }

        // Scan decimal / octal / float
        let is_float: bool = false;
        while (ch := _.currentByte()) {
            if (ch >= '0' and ch <= '9') {
                * = _.advanceByte();
            } else if (ch == '.' and !is_float) {
                is_float = true;
                * = _.advanceByte();
            } else {
                break;
            }
        }

        // Optional exponent: e/E [+-]? digits
        if (ch := _.currentByte()) {
            if (ch == 'e' or ch == 'E') {
                is_float = true;
                * = _.advanceByte();
                if (sign := _.currentByte()) {
                    if (sign == '+' or sign == '-') {
                        * = _.advanceByte();
                    }
                }
                let exp_digits: usize = 0;
                while (d := _.currentByte()) {
                    if (d >= '0' and d <= '9') {
                        * = _.advanceByte();
                        exp_digits += 1;
                    } else {
                        break;
                    }
                }
                if (exp_digits == 0) return error.InvalidNumberLiteral;
            }
        }

        const slice = _.input[start.._.pos];
        if (is_float) {
            const fval = std.fmt.parseFloat(f64, slice) catch return error.InvalidNumberLiteral;
            return Token{
                .kind = TokenKind.FloatLit,
                .loc = start_loc,
                .text = slice,
                .symbol = 0,
                .int_val = 0,
                .float_val = fval,
            };
        }

        // Octal if starts with '0' and len > 1
        if (slice.len > 1 and slice[0] == '0') {
            const val = std.fmt.parseInt(u64, slice[1..], 8) catch return error.InvalidNumberLiteral;
            return Token{
                .kind = TokenKind.IntLit,
                .loc = start_loc,
                .text = slice,
                .symbol = 0,
                .int_val = val,
                .float_val = 0.0,
            };
        }

        const val = std.fmt.parseInt(u64, slice, 10) catch return error.IntegerOverflow;
        return Token{
            .kind = TokenKind.IntLit,
            .loc = start_loc,
            .text = slice,
            .symbol = 0,
            .int_val = val,
            .float_val = 0.0,
        };
    }
}

fn isProtoSymbol(c: u8): bool {
    return switch (c) {
        ';', ',', '.', ':', '=', '{', '}', '(', ')', '[', ']', '<', '>', '+', '-', '/' => true,
        else => false,
    };
}
