// Full 1:1 port of crates.io/protobuf-support@3.7.2 src/lexer/tokenizer.rs
// Lookahead-buffered tokenizer over `Lexer` for `.proto`, TextFormat, and JSON parsers.

const std = @import("std");
import {
    Loc,
    ParserLanguage,
    StrLit,
    Token,
    TokenKind,
    TokenWithLocation,
} from "./lexer_types.cp";
import { Lexer } from "./lexer_impl.cp";

/// Error set returned by `Tokenizer` methods.
pub const TokenizerError = error {
    InternalError,
    IncorrectInput,
    NotAllowedInThisContext,
    UnexpectedEof,
    ExpectStrLit,
    ExpectIntLit,
    ExpectFloatLit,
    ExpectIdent,
    ExpectNamedIdent,
    ExpectChar,
    ExpectAnyChar,
};

/// Lookahead-1 tokenizer wrapping `Lexer`.
pub struct Tokenizer {
    lexer: Lexer,
    next_token: TokenWithLocation?,
    last_token_loc: Loc?,

    pub static fn init(input: []const u8, comment_style: ParserLanguage): Tokenizer {
        return Tokenizer {
            lexer: Lexer.init(input, comment_style),
            next_token: null,
            last_token_loc: null,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (tok := _.next_token) {
            tok.deinit(alloc);
            _.next_token = null;
        }
    }

    /// Returns the current location (lookahead token loc, or last consumed token loc, or lexer loc).
    pub fn loc(): Loc {
        if (tok := _.next_token) return tok.loc;
        if (last := _.last_token_loc) return last;
        return _.lexer.loc;
    }

    /// Peeks the next token (if any) and returns the resulting location.
    pub fn lookaheadLoc(*_, alloc: std.mem.Allocator): Loc {
        * = _.lookahead(alloc) catch null;
        return _.loc();
    }

    /// Fills the 1-token lookahead buffer if empty and returns a copy of the token if present.
    pub fn lookahead(*_, alloc: std.mem.Allocator): !Token? {
        if (tok := _.next_token) {
            return tok.token;
        }
        const fetched = try _.lexer.nextToken(alloc);
        _.next_token = fetched;
        if (f := fetched) {
            _.last_token_loc = f.loc;
            return f.token;
        }
        return null;
    }

    /// Peeks the next token or returns `TokenizerError.UnexpectedEof`.
    pub fn lookaheadSome(*_, alloc: std.mem.Allocator): !Token {
        if (tok := try _.lookahead(alloc)) {
            return tok;
        }
        return TokenizerError.UnexpectedEof;
    }

    /// Consumes and returns the next token, or `null` at EOF.
    pub fn next(*_, alloc: std.mem.Allocator): !Token? {
        * = try _.lookahead(alloc);
        if (tok := _.next_token) {
            _.next_token = null;
            return tok.token;
        }
        return null;
    }

    /// Consumes and returns the next token, or `TokenizerError.UnexpectedEof`.
    pub fn nextSome(*_, alloc: std.mem.Allocator): !Token {
        if (tok := try _.next(alloc)) {
            return tok;
        }
        return TokenizerError.UnexpectedEof;
    }

    /// Consumes the already-buffered lookahead token; returns `InternalError` if none buffered.
    pub fn advance(*_): !Token {
        if (tok := _.next_token) {
            _.next_token = null;
            return tok.token;
        }
        return TokenizerError.InternalError;
    }

    /// Returns true if no more tokens remain.
    pub fn syntaxEof(*_, alloc: std.mem.Allocator): !bool {
        return (try _.lookahead(alloc)) == null;
    }

    /// Consumes and returns the next identifier if it matches any name in `idents`.
    pub fn nextIdentIfIn(*_, alloc: std.mem.Allocator, idents: []const []const u8): !([]const u8)? {
        if (tok := try _.lookahead(alloc)) {
            if (tok.kind == .Ident) {
                for (candidate of idents) {
                    if (std.mem.eql(u8, tok.text, candidate)) {
                        const consumed = try _.advance();
                        return consumed.text;
                    }
                }
            }
        }
        return null;
    }

    /// Consumes the next identifier if it equals `word`, returning true on match.
    pub fn nextIdentIfEq(*_, alloc: std.mem.Allocator, word: []const u8): !bool {
        const list: [1][]const u8 = [word];
        if (matched := try _.nextIdentIfIn(alloc, &list)) {
            unsafe { alloc.free(matched); }
            return true;
        }
        return false;
    }

    /// Expects the next token to be the identifier `word`.
    pub fn nextIdentExpectEq(*_, alloc: std.mem.Allocator, word: []const u8): !void {
        if (try _.nextIdentIfEq(alloc, word)) {
            return;
        }
        return TokenizerError.ExpectNamedIdent;
    }

    /// Returns `NotAllowedInThisContext` if the lookahead token is the identifier `word`.
    pub fn nextIdentIfEqError(*_, alloc: std.mem.Allocator, word: []const u8): !void {
        if (try _.lookaheadIsIdent(alloc, word)) {
            return TokenizerError.NotAllowedInThisContext;
        }
    }

    /// Consumes the next token if it is a symbol contained in `symbols`.
    pub fn nextSymbolIfIn(*_, alloc: std.mem.Allocator, symbols: []const u32): !bool {
        if (tok := try _.lookahead(alloc)) {
            if (tok.kind == .Symbol) {
                for (s of symbols) {
                    if (tok.symbol == s) {
                        * = try _.advance();
                        return true;
                    }
                }
            }
        }
        return false;
    }

    /// Consumes the next token if it is the symbol `symbol`.
    pub fn nextSymbolIfEq(*_, alloc: std.mem.Allocator, symbol: u32): !bool {
        const list: [1]u32 = [symbol];
        return _.nextSymbolIfIn(alloc, &list);
    }

    /// Expects the next token to be `symbol` or returns `TokenizerError.ExpectChar`.
    pub fn nextSymbolExpectEq(*_, alloc: std.mem.Allocator, symbol: u32): !void {
        if (try _.lookaheadIsSymbol(alloc, symbol)) {
            * = try _.advance();
            return;
        }
        return TokenizerError.ExpectChar;
    }

    /// Expects the next token to be any symbol in `symbols` and returns it.
    pub fn nextSymbolExpectEqOneof(*_, alloc: std.mem.Allocator, symbols: []const u32): !u32 {
        for (s of symbols) {
            if (try _.lookaheadIsSymbol(alloc, s)) {
                * = try _.advance();
                return s;
            }
        }
        return TokenizerError.ExpectAnyChar;
    }

    /// Returns true if the next token is a string literal.
    pub fn lookaheadIsStrLit(*_, alloc: std.mem.Allocator): !bool {
        if (tok := try _.lookahead(alloc)) {
            return tok.kind == .StrLit;
        }
        return false;
    }

    /// Returns true if the next token is an integer literal.
    pub fn lookaheadIsIntLit(*_, alloc: std.mem.Allocator): !bool {
        if (tok := try _.lookahead(alloc)) {
            return tok.kind == .IntLit;
        }
        return false;
    }

    /// Returns true if the next token is a JSON number literal.
    pub fn lookaheadIsJsonNumber(*_, alloc: std.mem.Allocator): !bool {
        if (tok := try _.lookahead(alloc)) {
            return tok.kind == .JsonNumber;
        }
        return false;
    }

    /// Returns the symbol codepoint if the next token is a symbol.
    pub fn lookaheadIfSymbol(*_, alloc: std.mem.Allocator): !u32? {
        if (tok := try _.lookahead(alloc)) {
            if (tok.kind == .Symbol) return tok.symbol;
        }
        return null;
    }

    /// Returns true if the next token is the given symbol.
    pub fn lookaheadIsSymbol(*_, alloc: std.mem.Allocator, symbol: u32): !bool {
        if (s := try _.lookaheadIfSymbol(alloc)) {
            return s == symbol;
        }
        return false;
    }

    /// Returns true if the next token is the identifier `ident`.
    pub fn lookaheadIsIdent(*_, alloc: std.mem.Allocator, ident: []const u8): !bool {
        if (tok := try _.lookahead(alloc)) {
            return tok.kind == .Ident && std.mem.eql(u8, tok.text, ident);
        }
        return false;
    }

    /// Consumes and returns the next identifier token (caller owns returned slice).
    pub fn nextIdent(*_, alloc: std.mem.Allocator): ![]const u8 {
        const tok = try _.lookaheadSome(alloc);
        if (tok.kind != .Ident) return TokenizerError.ExpectIdent;
        const consumed = try _.advance();
        return consumed.text;
    }

    /// Consumes and returns the next string literal token (caller owns `escaped`).
    pub fn nextStrLit(*_, alloc: std.mem.Allocator): !StrLit {
        const tok = try _.lookaheadSome(alloc);
        if (tok.kind != .StrLit) return TokenizerError.ExpectStrLit;
        const consumed = try _.advance();
        return StrLit.init(consumed.text);
    }

    /// Consumes and returns the next integer literal value.
    pub fn nextIntLit(*_, alloc: std.mem.Allocator): !u64 {
        const tok = try _.lookaheadSome(alloc);
        if (tok.kind != .IntLit) return TokenizerError.ExpectIntLit;
        const consumed = try _.advance();
        return consumed.int_val;
    }

    /// Consumes and returns the next float literal value.
    pub fn nextFloatLit(*_, alloc: std.mem.Allocator): !f64 {
        const tok = try _.lookaheadSome(alloc);
        if (tok.kind != .FloatLit) return TokenizerError.ExpectFloatLit;
        const consumed = try _.advance();
        return consumed.float_val;
    }
}
