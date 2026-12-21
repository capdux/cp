// Lexer for the ISLE language.
// Ported from `crates.io/cranelift-isle@0.138.1/src/lexer.rs`.

const std = @import("std");
import { Pos, Files } from "./files.cp";
import { IsleError, Span } from "./error.cp";

/// Discriminant for an ISLE `Token`.
pub enum TokenKind {
    /// Left paren `(`.
    LParen,
    /// Right paren `)`.
    RParen,
    /// A symbol, e.g. `Foo`.
    Symbol,
    /// A 128-bit integer literal.
    Int,
    /// `@` binding operator.
    At,
}

/// A token of ISLE source.
pub struct Token {
    pub kind: TokenKind = TokenKind.LParen;
    /// Owned symbol text when `kind == .Symbol`.
    pub sym: ([]u8)? = null;
    /// Integer value when `kind == .Int`.
    pub int_val: i128 = 0;

    /// Construct an `LParen` token.
    pub static fn lparen(): Token {
        return Token { kind: TokenKind.LParen };
    }

    /// Construct an `RParen` token.
    pub static fn rparen(): Token {
        return Token { kind: TokenKind.RParen };
    }

    /// Construct an `At` token.
    pub static fn at(): Token {
        return Token { kind: TokenKind.At };
    }

    /// Construct a `Symbol` token owning a copy of `text`.
    pub static fn symbol(alloc: std.mem.Allocator, text: []const u8): !Token {
        return Token {
            kind: TokenKind.Symbol,
            sym: try unsafe { alloc.dupe(u8, text) },
        };
    }

    /// Construct an `Int` token.
    pub static fn intTok(val: i128): Token {
        return Token {
            kind: TokenKind.Int,
            int_val: val,
        };
    }

    /// Free any heap memory owned by this token.
    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (s := _.sym) {
            unsafe { alloc.free(s); }
            _.sym = null;
        }
    }

    /// Clone this token.
    pub fn clone(alloc: std.mem.Allocator): !Token {
        if (_.kind == .Symbol) {
            return Token.symbol(alloc, _.sym orelse "");
        }
        return Token {
            kind: _.kind,
            int_val: _.int_val,
        };
    }

    /// Return `true` if this is an `Int` token.
    pub fn isInt(): bool {
        return _.kind == .Int;
    }

    /// Return `true` if this is a `Symbol` token.
    pub fn isSym(): bool {
        return _.kind == .Symbol;
    }

    /// Return the symbol slice if this is a `Symbol` token, else `""`.
    pub fn symSlice(): []const u8 {
        return _.sym orelse "";
    }

    /// Check equality with another `Token`.
    pub fn eql(other: Token): bool {
        if (_.kind != other.kind) return false;
        switch (_.kind) {
            .LParen, .RParen, .At => return true,
            .Int => return _.int_val == other.int_val,
            .Symbol => return std.mem.eql(u8, _.sym orelse "", other.sym orelse ""),
        }
    }
}

/// A positioned token `(Pos, Token)`.
pub struct PositionedToken {
    pub pos: Pos = Pos.defaultPos();
    pub token: Token = Token {};

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.token.deinit(alloc);
    }
}

/// Result of a lexer operation that may fail with an ISLE `IsleError`.
pub struct LexResult {
    pub ok: bool = true;
    pub item: PositionedToken? = null;
    pub err: IsleError? = null;

    pub static fn some(pos: Pos, tok: Token): LexResult {
        return LexResult {
            ok: true,
            item: PositionedToken { pos: pos, token: tok },
        };
    }

    pub static fn none(): LexResult {
        return LexResult {
            ok: true,
            item: null,
        };
    }

    pub static fn fail(err: IsleError): LexResult {
        return LexResult {
            ok: false,
            err: err,
        };
    }
}

/// Result of creating a `Lexer`.
pub struct LexerInitResult {
    pub ok: bool = true;
    pub lexer: Lexer? = null;
    pub err: IsleError? = null;
}

fn isAsciiWhitespace(c: u8): bool {
    return c == ' ' or c == '\t' or c == '\n' or c == '\r' or c == 0x0c;
}

fn isSymFirstChar(c: u8): bool {
    if (c == '-' or c == '(' or c == ')' or c == ';') return false;
    if (c >= '0' and c <= '9') return false;
    if (isAsciiWhitespace(c)) return false;
    return true;
}

fn isSymOtherChar(c: u8): bool {
    if (c == '(' or c == ')' or c == ';' or c == '@') return false;
    if (isAsciiWhitespace(c)) return false;
    return true;
}

fn parseRadixU128(s: []const u8, radix: u8): u128? {
    if (s.len == 0) return null;
    let acc: u128 = 0;
    let saw_digit = false;
    for (c of s) {
        if (c == '_') continue;
        let digit: u8 = 0;
        if (c >= '0' and c <= '9') {
            digit = c - '0';
        } else if (c >= 'a' and c <= 'f') {
            digit = @as(u8, 10) + (c - 'a');
        } else if (c >= 'A' and c <= 'F') {
            digit = @as(u8, 10) + (c - 'A');
        } else {
            return null;
        }
        if (digit >= radix) return null;
        saw_digit = true;
        const mul_res = @mulWithOverflow(acc, @as(u128, radix));
        if (mul_res[1] != 0) return null;
        const add_res = @addWithOverflow(mul_res[0], @as(u128, digit));
        if (add_res[1] != 0) return null;
        acc = add_res[0];
    }
    if (!saw_digit) return null;
    return acc;
}

/// The ISLE lexer: breaks source text into a stream of `(Pos, Token)` pairs.
pub struct Lexer {
    pub src: []const u8 = "",
    pub cur_pos: Pos = Pos.defaultPos();
    pub lookahead: PositionedToken? = null;

    /// Create a new lexer for the given file index and source contents.
    pub static fn init(alloc: std.mem.Allocator, file: usize, src: []const u8): !LexerInitResult {
        let l = Lexer {
            src: src,
            cur_pos: Pos.new(file, 0),
            lookahead: null,
        };
        const reload_err = try l.reload(alloc);
        if (err := reload_err) {
            return LexerInitResult {
                ok: false,
                lexer: null,
                err: err,
            };
        }
        return LexerInitResult {
            ok: true,
            lexer: l,
            err: null,
        };
    }

    /// Free any buffered lookahead token owned by this lexer.
    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.lookahead != null) {
            _.lookahead.?.deinit(alloc);
            _.lookahead = null;
        }
    }

    /// Get the lexer's current source position.
    pub fn pos(): Pos {
        return _.cur_pos;
    }

    fn advancePos(*_) {
        _.cur_pos.offset += 1;
    }

    fn advanceBy(*_, n: usize) {
        _.cur_pos.offset += n;
    }

    fn peekByte(): u8? {
        return _.lookaheadByte(0);
    }

    fn lookaheadByte(n: usize): u8? {
        const idx = _.cur_pos.offset + n;
        if (idx < _.src.len) {
            return _.src[idx];
        }
        return null;
    }

    fn makeError(alloc: std.mem.Allocator, p: Pos, msg: []const u8): !IsleError {
        return IsleError.parseError(alloc, msg, Span.newSingle(p));
    }

    fn nextToken(*_, alloc: std.mem.Allocator): !LexResult {
        // Skip whitespace and line/block comments.
        while (c := _.peekByte()) {
            if (c == ' ' or c == '\t' or c == '\n' or c == '\r') {
                _.advancePos();
            } else if (c == ';') {
                while (sc := _.peekByte()) {
                    if (sc == '\n' or sc == '\r') break;
                    _.advancePos();
                }
            } else if (c == '(' and (_.lookaheadByte(1) orelse 0) == ';') {
                const start_pos = _.pos();
                _.advanceBy(2);
                let depth: usize = 1;
                while (true) {
                    const bc = _.peekByte() orelse {
                        return LexResult.fail(try _.makeError(alloc, start_pos, "unterminated block comment"));
                    };
                    if (bc == '(' and (_.lookaheadByte(1) orelse 0) == ';') {
                        _.advanceBy(2);
                        depth += 1;
                    } else if (bc == ';' and (_.lookaheadByte(1) orelse 0) == ')') {
                        _.advanceBy(2);
                        depth -= 1;
                        if (depth == 0) break;
                    } else {
                        _.advancePos();
                    }
                }
            } else {
                break;
            }
        }

        const c = _.peekByte() orelse return LexResult.none();
        const char_pos = _.pos();

        if (c == '(') {
            _.advancePos();
            return LexResult.some(char_pos, Token.lparen());
        }
        if (c == ')') {
            _.advancePos();
            return LexResult.some(char_pos, Token.rparen());
        }
        if (c == '@') {
            _.advancePos();
            return LexResult.some(char_pos, Token.at());
        }

        if (isSymFirstChar(c)) {
            const start = _.cur_pos.offset;
            const start_pos = _.pos();
            while (sc := _.peekByte()) {
                if (isSymOtherChar(sc)) {
                    _.advancePos();
                } else {
                    break;
                }
            }
            const end = _.cur_pos.offset;
            const s = _.src[start..end];
            return LexResult.some(start_pos, try Token.symbol(alloc, s));
        }

        if ((c >= '0' and c <= '9') or c == '-') {
            const start_pos = _.pos();
            let neg = false;
            if (c == '-') {
                _.advancePos();
                neg = true;
            }

            let radix: u8 = 10;
            const b0 = _.peekByte() orelse 0;
            const b1 = _.lookaheadByte(1) orelse 0;
            if (b0 == '0' and (b1 == 'x' or b1 == 'X')) {
                _.advanceBy(2);
                radix = 16;
            } else if (b0 == '0' and (b1 == 'o' or b1 == 'O')) {
                _.advanceBy(2);
                radix = 8;
            } else if (b0 == '0' and (b1 == 'b' or b1 == 'B')) {
                _.advanceBy(2);
                radix = 2;
            }

            const start = _.cur_pos.offset;
            while (dc := _.peekByte()) {
                if ((dc >= '0' and dc <= '9') or
                    (dc >= 'a' and dc <= 'f') or
                    (dc >= 'A' and dc <= 'F') or
                    dc == '_')
                {
                    _.advancePos();
                } else {
                    break;
                }
            }
            const end = _.cur_pos.offset;
            const s = _.src[start..end];

            const num = parseRadixU128(s, radix) orelse {
                return LexResult.fail(try _.makeError(alloc, start_pos, "invalid integer literal"));
            };

            const min_abs: u128 = @as(u128, 1) << 127;
            let val_i128: i128 = 0;
            if (neg) {
                if (num >= min_abs) {
                    return LexResult.fail(try _.makeError(alloc, start_pos, "integer literal cannot fit in i128"));
                }
                val_i128 = -@as(i128, @bitCast(num));
            } else {
                val_i128 = @bitCast(num);
            }
            return LexResult.some(start_pos, Token.intTok(val_i128));
        }

        const msg = try std.fmt.allocPrint(alloc, "Unexpected character '{d}'", .{c});
        defer { unsafe { alloc.free(msg); } }
        return LexResult.fail(try _.makeError(alloc, _.cur_pos, msg));
    }

    fn reload(*_, alloc: std.mem.Allocator): !IsleError? {
        if (_.lookahead == null and _.cur_pos.offset < _.src.len) {
            const res = try _.nextToken(alloc);
            if (!res.ok) {
                return res.err;
            }
            _.lookahead = res.item;
        }
        return null;
    }

    /// Get the next token from this lexer's token stream, if any.
    pub fn next(*_, alloc: std.mem.Allocator): !LexResult {
        let tok = _.lookahead;
        _.lookahead = null;
        const reload_err = try _.reload(alloc);
        if (err := reload_err) {
            if (tok != null) {
                tok.?.deinit(alloc);
            }
            return LexResult.fail(err);
        }
        return LexResult {
            ok: true,
            item: tok,
            err: null,
        };
    }

    /// Peek ahead at the next positioned token.
    pub fn peek(*_): (*const PositionedToken)? {
        if (_.lookahead != null) {
            return &_.lookahead.?;
        }
        return null;
    }

    /// Are we at the end of the source input?
    pub fn eof(): bool {
        return _.lookahead == null;
    }
}
