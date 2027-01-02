// Token definitions for the MiniJinja lexer and parser.
// Ported from `minijinja@3.1.0/src/compiler/tokens.rs`.

const std = @import("std");
import { ManagedVec } from "cap:col";
import { Span } from "../error.cp";

/// Discriminant for all Jinja2/MiniJinja lexical tokens.
/// Mirrors `minijinja::compiler::tokens::Token`.
pub enum TokenKind {
    /// Raw template text outside tags (`hello world`).
    TemplateData,
    /// Opening variable delimiter (`{{`).
    VariableStart,
    /// Closing variable delimiter (`}}`).
    VariableEnd,
    /// Opening block delimiter (`{%`).
    BlockStart,
    /// Closing block delimiter (`%}`).
    BlockEnd,
    /// Identifier or keyword (`foo`, `if`, `for`, `in`, `and`, `or`, `not`, `is`, ...).
    Ident,
    /// String literal (already unescaped when owned or borrowed).
    Str,
    /// Integer literal (`42`, `0xff`, `0b1010`, `1_000`).
    Int,
    /// Floating-point literal (`3.14`, `1e-5`).
    Float,
    /// `+`
    Plus,
    /// `-`
    Minus,
    /// `*`
    Mul,
    /// `/`
    Div,
    /// `//`
    FloorDiv,
    /// `%`
    Mod,
    /// `**`
    Pow,
    /// `~` (string concatenation)
    Tilde,
    /// `==`
    Eq,
    /// `!=`
    Ne,
    /// `<`
    Lt,
    /// `<=`
    Le,
    /// `>`
    Gt,
    /// `>=`
    Ge,
    /// `=`
    Assign,
    /// `.`
    Dot,
    /// `,`
    Comma,
    /// `:`
    Colon,
    /// `|`
    Pipe,
    /// `(`
    ParenOpen,
    /// `)`
    ParenClose,
    /// `[`
    BracketOpen,
    /// `]`
    BracketClose,
    /// `{`
    BraceOpen,
    /// `}`
    BraceClose,
    /// End of input stream.
    Eof,

    /// Returns a human-readable description of this token kind for syntax error messages.
    pub fn description(): []const u8 {
        switch (_) {
            .TemplateData => return "template data",
            .VariableStart => return "variable start '{{'",
            .VariableEnd => return "variable end '}}'",
            .BlockStart => return "block start '{%'",
            .BlockEnd => return "block end '%}'",
            .Ident => return "identifier",
            .Str => return "string",
            .Int => return "integer",
            .Float => return "float",
            .Plus => return "'+'",
            .Minus => return "'-'",
            .Mul => return "'*'",
            .Div => return "'/'",
            .FloorDiv => return "'//'",
            .Mod => return "'%'",
            .Pow => return "'**'",
            .Tilde => return "'~'",
            .Eq => return "'=='",
            .Ne => return "'!='",
            .Lt => return "'<'",
            .Le => return "'<='",
            .Gt => return "'>'",
            .Ge => return "'>='",
            .Assign => return "'='",
            .Dot => return "'.'",
            .Comma => return "','",
            .Colon => return "':'",
            .Pipe => return "'|'",
            .ParenOpen => return "'('",
            .ParenClose => return "')'",
            .BracketOpen => return "'['",
            .BracketClose => return "']'",
            .BraceOpen => return "'{'",
            .BraceClose => return "'}'",
            .Eof => return "end of input",
        }
    }
}

/// A single lexical token with its source `Span` and payload.
pub struct Token {
    kind: TokenKind = TokenKind.Eof,
    span: Span = Span.zero(),
    /// Text slice for `TemplateData`, `Ident`, and `Str`.
    text: []const u8 = "",
    /// Whether `text` was heap-allocated (e.g. unescaped string literal) and must be freed.
    text_owned: bool = false,
    /// Integer value for `TokenKind.Int`.
    int_val: i64 = 0,
    /// Float value for `TokenKind.Float`.
    float_val: f64 = 0.0,

    pub static fn simple(tok_kind: TokenKind, tok_span: Span): Token {
        return Token{ kind: tok_kind, span: tok_span };
    }

    pub static fn templateData(data: []const u8, tok_span: Span): Token {
        return Token{
            kind: TokenKind.TemplateData,
            span: tok_span,
            text: data,
            text_owned: false,
        };
    }

    pub static fn ident(name: []const u8, tok_span: Span): Token {
        return Token{
            kind: TokenKind.Ident,
            span: tok_span,
            text: name,
            text_owned: false,
        };
    }

    pub static fn strBorrowed(s: []const u8, tok_span: Span): Token {
        return Token{
            kind: TokenKind.Str,
            span: tok_span,
            text: s,
            text_owned: false,
        };
    }

    pub static fn strOwned(s: []u8, tok_span: Span): Token {
        return Token{
            kind: TokenKind.Str,
            span: tok_span,
            text: s,
            text_owned: true,
        };
    }

    pub static fn intTok(v: i64, tok_span: Span): Token {
        return Token{
            kind: TokenKind.Int,
            span: tok_span,
            int_val: v,
        };
    }

    pub static fn floatTok(v: f64, tok_span: Span): Token {
        return Token{
            kind: TokenKind.Float,
            span: tok_span,
            float_val: v,
        };
    }

    pub fn isIdent(expected: []const u8): bool {
        return _.kind == TokenKind.Ident && std.mem.eql(u8, _.text, expected);
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.text_owned && _.text.len > 0) {
            unsafe { alloc.free(_.text); }
        }
        _.text = "";
        _.text_owned = false;
    }
}

/// Owned list of tokens produced by the lexer.
pub struct TokenStream {
    tokens: ManagedVec<Token>,

    pub static fn init(): TokenStream {
        return TokenStream{ tokens: ManagedVec<Token>.init(std.heap.page_allocator) };
    }

    pub static fn initAlloc(alloc: std.mem.Allocator): TokenStream {
        return TokenStream{ tokens: ManagedVec<Token>.init(alloc) };
    }

    pub fn push(*_, alloc: std.mem.Allocator, tok: Token)! {
        if (_.tokens.buf.len == 0) _.tokens.alloc = alloc;
        _.tokens.push(tok)?;
    }

    pub fn items(): []const Token {
        return _.tokens.items;
    }

    pub fn len(): usize {
        return _.tokens.items.len;
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        let i: usize = 0;
        while (i < _.tokens.items.len) : (i += 1) {
            _.tokens.items[i].deinit(alloc);
        }
        _.tokens.deinit();
    }
}
