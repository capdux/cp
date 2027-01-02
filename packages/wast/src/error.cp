// Source span, lex error, parse error, and rich diagnostic formatting for WAT/WAST.
// Ported from crates.io/wast@264.0.0 src/error.rs and Span in src/token.rs.

import { OwnedBytes, ManagedVec } from "cap:col";

const std = @import("std");

/// Error set returned by wast lexer, parser, resolver, and binary encoder.
pub err WastErr {
    LexError,
    ParseError,
    ResolveError,
    EncodeError,
    UnexpectedEof,
    UnexpectedToken,
    InvalidNumber,
    InvalidString,
    InvalidEscape,
    InvalidUnicode,
    InvalidUtf8,
    UnterminatedComment,
    UnterminatedString,
    TooDeep,
    DuplicateName,
    UnknownName,
    InvalidIndex,
    InvalidSectionOrder,
    BufferTooSmall,
    Overflow,
    OutOfMemory,
}

/// A 0-indexed line and column pair within a WAT/WAST source string.
pub struct LineCol {
    pub line: usize,
    pub col: usize,
}

/// A byte offset position in the original WAT/WAST source text.
pub struct Span {
    pub offset: usize,

    pub static fn fromOffset(offset: usize): Span {
        return Span { offset: offset };
    }

    pub static fn zero(): Span {
        return Span { offset: 0 };
    }

    /// Computes 0-indexed (line, col) for this span within `text`.
    pub fn linecolIn(text: []const u8): LineCol {
        let cur: usize = 0;
        let line_idx: usize = 0;
        let i: usize = 0;
        while (i < text.len) {
            if (text[i] == '\n') {
                if (i + 1 > _.offset) {
                    return LineCol { line: line_idx, col: _.offset - cur };
                }
                cur = i + 1;
                line_idx += 1;
            }
            i += 1;
        }
        if (_.offset >= cur) {
            const col = if (_.offset <= text.len) _.offset - cur else text.len - cur;
            return LineCol { line: line_idx, col: col };
        }
        return LineCol { line: line_idx, col: 0 };
    }

    /// Returns the source line slice containing this span.
    pub fn lineSliceIn(text: []const u8): []const u8 {
        let start: usize = 0;
        let i: usize = 0;
        let clamped = if (_.offset <= text.len) _.offset else text.len;
        while (i < clamped) {
            if (text[i] == '\n') {
                start = i + 1;
            }
            i += 1;
        }
        let end: usize = start;
        while (end < text.len && text[end] != '\n') {
            end += 1;
        }
        if (end > start && text[end - 1] == '\r') {
            end -= 1;
        }
        return text[start..end];
    }

    pub fn eql(other: Span): bool {
        return _.offset == other.offset;
    }

    pub fn cmp(other: Span): i32 {
        if (_.offset < other.offset) return -1;
        if (_.offset > other.offset) return 1;
        return 0;
    }
}

/// Detailed lexer error categories matching upstream `wast::lexer::LexError`.
pub enum LexErrorKind {
    DanglingBlockComment,
    UnexpectedChar,
    UnterminatedString,
    InvalidStringElement,
    InvalidHexEscape,
    InvalidUnicodeEscape,
    InvalidUnicodeValue,
    LoneLeadingSurrogateInHexEscape,
    InvalidUtf8,
    NeedWhitespace,
    ExpectedId,
    InvalidNumber,
    EmptyNumber,
    UnterminatedBlockComment,
    Custom,
}

/// Structured lexer error payload.
pub struct LexError {
    pub kind: LexErrorKind,
    pub ch: u32,
    pub detail: []const u8,

    pub static fn danglingBlockComment(): LexError {
        return LexError {
            kind: LexErrorKind.DanglingBlockComment,
            ch: 0,
            detail: "unterminated block comment",
        };
    }

    pub static fn unexpectedChar(ch: u32): LexError {
        return LexError {
            kind: LexErrorKind.UnexpectedChar,
            ch: ch,
            detail: "unexpected character",
        };
    }

    pub static fn unterminatedString(): LexError {
        return LexError {
            kind: LexErrorKind.UnterminatedString,
            ch: 0,
            detail: "unterminated string literal",
        };
    }

    pub static fn invalidStringElement(ch: u32): LexError {
        return LexError {
            kind: LexErrorKind.InvalidStringElement,
            ch: ch,
            detail: "invalid character in string literal",
        };
    }

    pub static fn invalidHexEscape(ch: u32): LexError {
        return LexError {
            kind: LexErrorKind.InvalidHexEscape,
            ch: ch,
            detail: "invalid hex escape in string literal",
        };
    }

    pub static fn invalidUnicodeEscape(ch: u32): LexError {
        return LexError {
            kind: LexErrorKind.InvalidUnicodeEscape,
            ch: ch,
            detail: "invalid unicode escape in string literal",
        };
    }

    pub static fn invalidUnicodeValue(val: u32): LexError {
        return LexError {
            kind: LexErrorKind.InvalidUnicodeValue,
            ch: val,
            detail: "invalid unicode scalar value in escape",
        };
    }

    pub static fn needWhitespace(): LexError {
        return LexError {
            kind: LexErrorKind.NeedWhitespace,
            ch: 0,
            detail: "expected whitespace or delimiter after token",
        };
    }

    pub static fn expectedId(): LexError {
        return LexError {
            kind: LexErrorKind.ExpectedId,
            ch: 0,
            detail: "expected valid identifier after '$'",
        };
    }

    pub static fn invalidNumber(detail: []const u8): LexError {
        return LexError {
            kind: LexErrorKind.InvalidNumber,
            ch: 0,
            detail: detail,
        };
    }

    pub static fn custom(detail: []const u8): LexError {
        return LexError {
            kind: LexErrorKind.Custom,
            ch: 0,
            detail: detail,
        };
    }

    pub fn message(): []const u8 {
        return _.detail;
    }
}

/// Discriminant for `Error`.
pub enum ErrorKind {
    Lex,
    Parse,
    Resolve,
    Encode,
    Custom,
}

/// Source text snippet extracted for human-readable error diagnostics.
pub struct ErrorText {
    pub line: usize,
    pub col: usize,
    pub snippet: []const u8,
}

/// Rich diagnostic error produced by WAT/WAST lexing, parsing, resolution, or encoding.
pub struct WastError {
    pub span: Span,
    pub kind: ErrorKind,
    pub message: []const u8,
    pub owned_message: bool,
    pub lex_error: LexError?,
    pub text: ErrorText?,
    pub file: ([]const u8)?,

    pub static fn init(span: Span, kind: ErrorKind, message: []const u8): WastError {
        return WastError {
            span: span,
            kind: kind,
            message: message,
            owned_message: false,
            lex_error: null,
            text: null,
            file: null,
        };
    }

    pub static fn newOwned(alloc: std.mem.Allocator, span: Span, kind: ErrorKind, msg: []const u8): !WastError {
        const dup = try unsafe { alloc.dupe(u8, msg) };
        return WastError {
            span: span,
            kind: kind,
            message: dup,
            owned_message: true,
            lex_error: null,
            text: null,
            file: null,
        };
    }

    pub static fn fromLex(span: Span, content: []const u8, lex_err: LexError): WastError {
        let err_val = WastError {
            span: span,
            kind: ErrorKind.Lex,
            message: lex_err.message(),
            owned_message: false,
            lex_error: lex_err,
            text: null,
            file: null,
        };
        err_val.setText(content);
        return err_val;
    }

    pub static fn parse(span: Span, content: []const u8, message: []const u8): WastError {
        let err_val = WastError {
            span: span,
            kind: ErrorKind.Parse,
            message: message,
            owned_message: false,
            lex_error: null,
            text: null,
            file: null,
        };
        err_val.setText(content);
        return err_val;
    }

    pub static fn resolve(span: Span, message: []const u8): WastError {
        return WastError {
            span: span,
            kind: ErrorKind.Resolve,
            message: message,
            owned_message: false,
            lex_error: null,
            text: null,
            file: null,
        };
    }

    pub static fn encode(span: Span, message: []const u8): WastError {
        return WastError {
            span: span,
            kind: ErrorKind.Encode,
            message: message,
            owned_message: false,
            lex_error: null,
            text: null,
            file: null,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.owned_message) {
            unsafe { alloc.free(_.message); }
            _.owned_message = false;
        }
    }

    /// Populates line/column and source line snippet from full source contents.
    pub fn setText(*_, contents: []const u8) {
        if (_.text != null) return;
        const lc = _.span.linecolIn(contents);
        const snippet = _.span.lineSliceIn(contents);
        _.text = ErrorText {
            line: lc.line,
            col: lc.col,
            snippet: snippet,
        };
    }

    /// Associates a filename path with this error for display rendering.
    pub fn setPath(*_, path: []const u8) {
        if (_.file != null) return;
        _.file = path;
    }

    /// Returns the underlying `LexError` if this error originated in the lexer.
    pub fn lexError(): LexError? {
        return _.lex_error;
    }

    /// Formats the error with rustc-style location, snippet, and caret pointer.
    pub fn format(alloc: std.mem.Allocator): []u8! {
        let out = OwnedBytes.init(alloc);
        errdefer out.deinit();

        try out.appendSlice(_.message);
        if (txt := _.text) {
            const file_name = _.file ?? "<anon>";
            try out.appendSlice("\n     --> ");
            try out.appendSlice(file_name);
            try out.appendByte(':');
            try appendUsize(&out, txt.line + 1);
            try out.appendByte(':');
            try appendUsize(&out, txt.col + 1);
            try out.appendSlice("\n      |\n ");
            let line_buf: [24]u8 = undefined;
            const line_str = formatUsizeBuf(&line_buf, txt.line + 1);
            if (line_str.len < 4) {
                let pad: usize = 4 - line_str.len;
                while (pad > 0) {
                    try out.appendByte(' ');
                    pad -= 1;
                }
            }
            try out.appendSlice(line_str);
            try out.appendSlice(" | ");
            try out.appendSlice(txt.snippet);
            try out.appendSlice("\n      | ");
            let c: usize = 0;
            while (c < txt.col) {
                if (c < txt.snippet.len && txt.snippet[c] == '\t') {
                    try out.appendByte('\t');
                } else {
                    try out.appendByte(' ');
                }
                c += 1;
            }
            try out.appendByte('^');
        }
        return out.toOwnedSlice();
    }
}

/// Diagnostic collector used during parsing, resolution, and encoding.
pub struct DiagnosticSink {
    pub last_error: WastError?,
    pub errors: ManagedVec<WastError>?,

    pub static fn init(): DiagnosticSink {
        return DiagnosticSink {
            last_error: null,
            errors: null,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.errors != null) {
            let i: usize = 0;
            while (i < _.errors.?.items.len) {
                _.errors.?.items[i].deinit(alloc);
                i += 1;
            }
            _.errors.?.deinit();
            _.errors = null;
        }
        if (_.last_error != null) {
            _.last_error.?.deinit(alloc);
            _.last_error = null;
        }
    }

    pub fn record(*_, alloc: std.mem.Allocator, err_val: WastError): void! {
        if (_.errors == null) {
            _.errors = ManagedVec<WastError>.init(alloc);
        }
        try _.errors.?.push(err_val);
        _.last_error = err_val;
    }

    pub fn setLast(*_, err_val: WastError) {
        _.last_error = err_val;
    }

    pub fn hasErrors(): bool {
        const has_list = if (errs := _.errors) errs.items.len > 0 else false;
        return has_list || _.last_error != null;
    }

    pub fn count(): usize {
        if (errs := _.errors) return errs.items.len;
        return 0;
    }
}

fn formatUsizeBuf(buf: *[24]u8, value: usize): []const u8 {
    if (value == 0) {
        buf[0] = '0';
        return buf[0..1];
    }
    let v = value;
    let pos: usize = 24;
    while (v > 0) {
        pos -= 1;
        buf[pos] = @as(u8, @intCast('0' + (v % 10)));
        v /= 10;
    }
    return buf[pos..24];
}

fn appendUsize(out: *OwnedBytes, value: usize): void! {
    let buf: [24]u8 = undefined;
    const s = formatUsizeBuf(&buf, value);
    try out.appendSlice(s);
}
