// Lexer types, location tracking, float/int helpers, and token definitions
// Port of crates.io/protobuf-support@3.7.2 src/lexer/{loc,parser_language,num_lit,int,json_number_lit,float,str_lit,token}.rs

const std = @import("std");
import { encodeCodepoint } from "cap:utf8";

pub const FIRST_LINE: u32 = 1;
pub const FIRST_COL: u32 = 1;

/// 1-based location in a source file.
pub struct Loc {
    line: u32,
    col: u32,

    pub static fn start(): Loc {
        return Loc {
            line: FIRST_LINE,
            col: FIRST_COL,
        };
    }

    pub fn eql(other: Loc): bool {
        return _.line == other.line && _.col == other.col;
    }

    pub fn compare(other: Loc): i8 {
        if (_.line < other.line) return -1;
        if (_.line > other.line) return 1;
        if (_.col < other.col) return -1;
        if (_.col > other.col) return 1;
        return 0;
    }

    pub fn formatTo(alloc: std.mem.Allocator): ![]u8 {
        return std.fmt.allocPrint(alloc, "{d}:{d}", .{ _.line, _.col });
    }
}

/// Shared lexer/tokenizer language mode.
pub enum ParserLanguage {
    /// `.proto` files (C and C++ comments)
    Proto,
    /// Protobuf text format (`#` comments)
    TextFormat,
    /// JSON (no comments, JSON number rules)
    Json,
}

/// Numeric literal union returned by `Token.toNumLit`.
pub const NumLit = union(enum) {
    U64: u64,
    F64: f64,
};

/// Overflow error for `negU64`.
pub const OverflowError = error {
    Overflow,
};

/// Negate `u64` checking for signed `i64` overflow.
pub fn negU64(value: u64): !i64 {
    if (value <= 0x7fff_ffff_ffff_ffff) {
        return -@as(i64, @intCast(value));
    } else if (value == 0x8000_0000_0000_0000) {
        return std.math.minInt(i64);
    } else {
        return OverflowError.Overflow;
    }
}

/// Float parsing error for protobuf `.proto` format.
pub const ProtobufFloatParseError = error {
    EmptyString,
    CannotParseFloat,
};

pub const PROTOBUF_NAN: []const u8 = "nan";
pub const PROTOBUF_INF: []const u8 = "inf";

/// Format float as in protobuf `.proto` files.
pub fn formatProtobufFloat(alloc: std.mem.Allocator, f: f64): ![]u8 {
    if (std.math.isNan(f)) {
        return unsafe { alloc.dupe(u8, PROTOBUF_NAN) };
    } else if (std.math.isInf(f)) {
        if (f > 0.0) {
            return unsafe { alloc.dupe(u8, PROTOBUF_INF) };
        } else {
            return unsafe { alloc.dupe(u8, "-inf") };
        }
    } else {
        return std.fmt.allocPrint(alloc, "{d}", .{f});
    }
}

/// Parse float from `.proto` format (`nan`, `inf`, `+inf`, `-inf`, or standard float).
pub fn parseProtobufFloat(s: []const u8): !f64 {
    if (s.len == 0) {
        return ProtobufFloatParseError.EmptyString;
    }
    if (std.mem.eql(u8, s, PROTOBUF_NAN)) {
        return std.math.nan(f64);
    }
    if (std.mem.eql(u8, s, PROTOBUF_INF) || std.mem.eql(u8, s, "+inf")) {
        return std.math.inf(f64);
    }
    if (std.mem.eql(u8, s, "-inf")) {
        return -std.math.inf(f64);
    }
    return std.fmt.parseFloat(f64, s) catch return ProtobufFloatParseError.CannotParseFloat;
}

/// Raw JSON number literal string.
pub struct JsonNumberLit {
    raw: []const u8,

    pub static fn init(raw: []const u8): JsonNumberLit {
        return JsonNumberLit { raw: raw };
    }

    pub fn eql(other: JsonNumberLit): bool {
        return std.mem.eql(u8, _.raw, other.raw);
    }

    pub fn asStr(): []const u8 {
        return _.raw;
    }
}

/// Error returned when decoding a `StrLit`.
pub const StrLitDecodeError = error {
    InvalidUtf8,
    OtherError,
};

/// Escaped string literal content (without outer quotes).
pub struct StrLit {
    escaped: []const u8,

    pub static fn init(escaped: []const u8): StrLit {
        return StrLit { escaped: escaped };
    }

    pub fn eql(other: StrLit): bool {
        return std.mem.eql(u8, _.escaped, other.escaped);
    }

    /// Returns the string literal enclosed in double quotes.
    pub fn quoted(alloc: std.mem.Allocator): ![]u8 {
        return std.fmt.allocPrint(alloc, "\"{s}\"", .{_.escaped});
    }
}

/// Lexer error set matching upstream `LexerError`.
pub const LexerError = error {
    IncorrectInput,
    UnexpectedEof,
    ExpectChar,
    ParseIntError,
    ParseFloatError,
    IncorrectFloatLit,
    IncorrectJsonEscape,
    IncorrectJsonNumber,
    IncorrectUnicodeChar,
    ExpectHexDigit,
    ExpectOctDigit,
    ExpectDecDigit,
    StrLitDecodeError,
    ExpectedIdent,
};

/// Raw bytes for a single Unicode scalar or escape sequence in a string literal.
pub struct DecodedBytes {
    buf: [4]u8,
    len: usize,

    pub static fn byte(b: u8): DecodedBytes {
        return DecodedBytes {
            buf: [b, 0, 0, 0],
            len: 1,
        };
    }

    pub static fn fromChar(cp: u32): DecodedBytes {
        let out: [4]u8 = [0, 0, 0, 0];
        const n = encodeCodepoint(cp, &out);
        return DecodedBytes {
            buf: out,
            len: n,
        };
    }

    pub fn bytes(): []const u8 {
        return _.buf[0.._.len];
    }
}

/// Token kind discriminant.
pub enum TokenKind {
    Ident,
    Symbol,
    IntLit,
    FloatLit,
    JsonNumber,
    StrLit,
}

/// Token emitted by `Lexer` and consumed by `Tokenizer`.
pub struct Token {
    kind: TokenKind,
    text: []const u8 = "",
    symbol: u32 = 0,
    int_val: u64 = 0,
    float_val: f64 = 0.0,

    pub static fn makeIdent(s: []const u8): Token {
        return Token { kind: .Ident, text: s };
    }

    pub static fn makeSymbol(c: u32): Token {
        return Token { kind: .Symbol, symbol: c };
    }

    pub static fn makeIntLit(v: u64): Token {
        return Token { kind: .IntLit, int_val: v };
    }

    pub static fn makeFloatLit(v: f64): Token {
        return Token { kind: .FloatLit, float_val: v };
    }

    pub static fn makeJsonNumber(raw: []const u8): Token {
        return Token { kind: .JsonNumber, text: raw };
    }

    pub static fn makeStrLit(escaped: []const u8): Token {
        return Token { kind: .StrLit, text: escaped };
    }

    /// Formats the token back to its source representation.
    pub fn formatToken(alloc: std.mem.Allocator): ![]u8 {
        switch (_.kind) {
            .Ident => return unsafe { alloc.dupe(u8, _.text) },
            .Symbol => {
                let b: [4]u8 = [0, 0, 0, 0];
                const n = encodeCodepoint(_.symbol, &b);
                return unsafe { alloc.dupe(u8, b[0..n]) };
            },
            .IntLit => return std.fmt.allocPrint(alloc, "{d}", .{_.int_val}),
            .StrLit => {
                const s = StrLit.init(_.text);
                return s.quoted(alloc);
            },
            .FloatLit => return formatProtobufFloat(alloc, _.float_val),
            .JsonNumber => return unsafe { alloc.dupe(u8, _.text) },
        }
    }

    /// Converts an `IntLit` or `FloatLit` token to `NumLit`.
    pub fn toNumLit(): !NumLit {
        switch (_.kind) {
            .IntLit => return NumLit { U64: _.int_val },
            .FloatLit => return NumLit { F64: _.float_val },
            else => return LexerError.IncorrectInput,
        }
    }

    /// Returns a `StrLit` view if this token is `StrLit`.
    pub fn asStrLit(): StrLit? {
        if (_.kind == .StrLit) return StrLit.init(_.text);
        return null;
    }

    /// Returns a `JsonNumberLit` view if this token is `JsonNumber`.
    pub fn asJsonNumber(): JsonNumberLit? {
        if (_.kind == .JsonNumber) return JsonNumberLit.init(_.text);
        return null;
    }

    /// Frees any heap memory owned by this token if allocated with `alloc`.
    pub fn deinit(alloc: std.mem.Allocator) {
        switch (_.kind) {
            .Ident, .JsonNumber, .StrLit => {
                if (_.text.len > 0) unsafe { alloc.free(_.text); }
            },
            else => {},
        }
    }

    /// Clones this token using `alloc`.
    pub fn clone(alloc: std.mem.Allocator): !Token {
        switch (_.kind) {
            .Ident => return Token.makeIdent(if (_.text.len > 0) try unsafe { alloc.dupe(u8, _.text) } else ""),
            .Symbol => return Token.makeSymbol(_.symbol),
            .IntLit => return Token.makeIntLit(_.int_val),
            .FloatLit => return Token.makeFloatLit(_.float_val),
            .JsonNumber => return Token.makeJsonNumber(if (_.text.len > 0) try unsafe { alloc.dupe(u8, _.text) } else ""),
            .StrLit => return Token.makeStrLit(if (_.text.len > 0) try unsafe { alloc.dupe(u8, _.text) } else ""),
        }
    }
}

/// A token paired with its 1-based start location in the source input.
pub struct TokenWithLocation {
    token: Token,
    loc: Loc,

    pub fn deinit(alloc: std.mem.Allocator) {
        _.token.deinit(alloc);
    }

    pub fn clone(alloc: std.mem.Allocator): !TokenWithLocation {
        return TokenWithLocation {
            token: try _.token.clone(alloc),
            loc: _.loc,
        };
    }
}
