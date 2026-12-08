// packages/chumsky/src/lex.cp — Chumsky-integrated lexer, indentation tokenizer & SpannedInput bridge
// Provides full two-stage lex -> parse pipelines with exact SimpleSpan tracking and error recovery.

const std = @import("std");
import { isSpace, isAlpha, isDigit, isAlnum, isHexDigit } from "cap:ascii";
import { bytesEq, startsWithBytes } from "cap:bin";
import { SimpleSpan } from "./span.cp";
import { Rich, RichPattern } from "./error.cp";
import { SpannedToken, Input } from "./input.cp";
import { Token, TokenKind, Stream } from "./stream.cp";

/// Built-in numeric tags for `SpannedToken.tag` emitted by `Lexer`.
pub const TOK_IDENT: u32 = 1;
pub const TOK_INT: u32 = 2;
pub const TOK_FLOAT: u32 = 3;
pub const TOK_STRING: u32 = 4;
pub const TOK_CHAR: u32 = 5;
pub const TOK_KEYWORD: u32 = 6;
pub const TOK_PUNCT: u32 = 7;
pub const TOK_NEWLINE: u32 = 8;
pub const TOK_INDENT: u32 = 9;
pub const TOK_DEDENT: u32 = 10;
pub const TOK_COMMENT: u32 = 11;
pub const TOK_ERROR: u32 = 12;

/// Keyword entry mapping an exact word to a custom token tag.
pub struct KeywordDef {
    word: string,
    tag: u32,

    static fn init(word: string, tag: u32): KeywordDef {
        return KeywordDef{ word: word, tag: tag };
    }
}

/// Multi-character operator/punctuation entry (matched longest-first).
pub struct OperatorDef {
    symbol: string,
    tag: u32,

    static fn init(symbol: string, tag: u32): OperatorDef {
        return OperatorDef{ symbol: symbol, tag: tag };
    }
}

/// Configuration for the chumsky `Lexer`.
pub struct LexerConfig {
    keywords: []const KeywordDef = [],
    operators: []const OperatorDef = [],
    skip_whitespace: bool = true,
    skip_comments: bool = true,
    emit_newlines: bool = false,
    track_indentation: bool = false,
    line_comment_prefix: string = "//",
    hash_comments: bool = false,
    block_comments: bool = true,
    context_id: usize = 0,

    static fn defaultConfig(): LexerConfig {
        return LexerConfig{};
    }

    static fn pythonStyle(): LexerConfig {
        return LexerConfig{
            skip_whitespace: true,
            skip_comments: true,
            emit_newlines: true,
            track_indentation: true,
            line_comment_prefix: "",
            hash_comments: true,
            block_comments: false,
        };
    }

    fn withKeywords(kws: []const KeywordDef): LexerConfig {
        let copy = _.*;
        copy.keywords = kws;
        return copy;
    }

    fn withOperators(ops: []const OperatorDef): LexerConfig {
        let copy = _.*;
        copy.operators = ops;
        return copy;
    }

    fn withEmitNewlines(emit: bool): LexerConfig {
        let copy = _.*;
        copy.emit_newlines = emit;
        return copy;
    }

    fn withTrackIndentation(track: bool): LexerConfig {
        let copy = _.*;
        copy.track_indentation = track;
        return copy;
    }

    fn withContextId(ctx_id: usize): LexerConfig {
        let copy = _.*;
        copy.context_id = ctx_id;
        return copy;
    }
}

/// Result of lexing a source string, carrying both the token stream and any recovered lex errors.
pub struct LexResult {
    tokens: std.ArrayListUnmanaged(Token) = .empty,
    spanned: std.ArrayListUnmanaged(SpannedToken) = .empty,
    errors: std.ArrayListUnmanaged(Rich) = .empty,
    eoi_span: SimpleSpan = SimpleSpan{},

    fn deinit(*_, alloc: std.mem.Allocator) {
        _.tokens.deinit(alloc);
        _.spanned.deinit(alloc);
        let i: usize = 0;
        while (i < _.errors.items.len) : (i += 1) {
            _.errors.items[i].deinit(alloc);
        }
        _.errors.deinit(alloc);
    }

    fn len(): usize {
        return _.tokens.items.len;
    }

    fn isEmpty(): bool {
        return _.tokens.items.len == 0;
    }

    fn hasErrors(): bool {
        return _.errors.items.len > 0;
    }

    fn errorCount(): usize {
        return _.errors.items.len;
    }

    /// Expose the lexed tokens directly as a `chumsky::Input` (`SpannedInput`) for stage-2 parsing.
    fn asInput(): Input {
        return Input.fromTokens(_.spanned.items, _.eoi_span);
    }

    /// Convert into a `chumsky::Stream`.
    fn toStream(alloc: std.mem.Allocator): Stream! {
        return Stream.fromSlice(alloc, _.spanned.items, _.eoi_span);
    }
}

/// Configurable, zero-copy lexer with error recovery and optional semantic indentation (`INDENT`/`DEDENT`).
pub struct Lexer {
    config: LexerConfig = LexerConfig{},

    static fn init(cfg: LexerConfig): Lexer {
        return Lexer{ config: cfg };
    }

    static fn defaultLexer(): Lexer {
        return Lexer{ config: LexerConfig.defaultConfig() };
    }

    /// Tokenize `source` into a `LexResult` ready to feed into any `chumsky::Parser`.
    fn tokenize(alloc: std.mem.Allocator, source: string): LexResult! {
        let res = LexResult{
            tokens: .empty,
            spanned: .empty,
            errors: .empty,
            eoi_span: SimpleSpan.splatWithContext(_.config.context_id, source.len),
        };
        errdefer res.deinit(alloc);

        let indent_stack: std.ArrayListUnmanaged(usize) = .empty;
        defer indent_stack.deinit(alloc);
        try indent_stack.append(alloc, 0);

        let pos: usize = 0;
        let at_line_start = true;

        while (pos < source.len) {
            // Indentation handling at line start
            if (at_line_start && _.config.track_indentation) {
                let col: usize = 0;
                const indent_start = pos;
                while (pos < source.len && (source[pos] == ' ' || source[pos] == '\t')) {
                    col += if (source[pos] == '\t') usize(4) else usize(1);
                    pos += 1;
                }
                // Ignore blank lines or comment-only lines
                const is_blank = (pos >= source.len) || source[pos] == '\n' || source[pos] == '\r' ||
                    (_.config.hash_comments && source[pos] == '#');
                if (!is_blank) {
                    const top = indent_stack.items[indent_stack.items.len - 1];
                    const sp = SimpleSpan.init(_.config.context_id, indent_start, pos);
                    if (col > top) {
                        try indent_stack.append(alloc, col);
                        try emitTok(alloc, *res, .Whitespace, TOK_INDENT, source[indent_start..pos], sp);
                    } else {
                        while (indent_stack.items.len > 1 && col < indent_stack.items[indent_stack.items.len - 1]) {
                            * = indent_stack.pop();
                            try emitTok(alloc, *res, .Whitespace, TOK_DEDENT, "", sp);
                        }
                        if (col != indent_stack.items[indent_stack.items.len - 1]) {
                            try res.errors.append(alloc, Rich.custom(sp, "inconsistent indentation"));
                        }
                    }
                    at_line_start = false;
                } else {
                    // Advance past blank line newline
                    if (pos < source.len && source[pos] == '\r') pos += 1;
                    if (pos < source.len && source[pos] == '\n') pos += 1;
                    continue;
                }
            }

            if (pos >= source.len) break;
            const ch = source[pos];

            // Newlines
            if (ch == '\n' || ch == '\r') {
                const start = pos;
                if (ch == '\r') {
                    pos += 1;
                    if (pos < source.len && source[pos] == '\n') pos += 1;
                } else {
                    pos += 1;
                }
                at_line_start = true;
                if (_.config.emit_newlines) {
                    const sp = SimpleSpan.init(_.config.context_id, start, pos);
                    try emitTok(alloc, *res, .Newline, TOK_NEWLINE, source[start..pos], sp);
                }
                continue;
            }

            // Horizontal whitespace
            if (ch == ' ' || ch == '\t' || ch == 0x0B || ch == 0x0C) {
                const start = pos;
                while (pos < source.len && (source[pos] == ' ' || source[pos] == '\t' || source[pos] == 0x0B || source[pos] == 0x0C)) {
                    pos += 1;
                }
                if (!_.config.skip_whitespace) {
                    const sp = SimpleSpan.init(_.config.context_id, start, pos);
                    try emitTok(alloc, *res, .Whitespace, 0, source[start..pos], sp);
                }
                continue;
            }

            at_line_start = false;

            // Line comments (`//` or `#`)
            if (_.config.line_comment_prefix.len > 0 && startsWithBytes(source[pos..], _.config.line_comment_prefix)) {
                const start = pos;
                pos += _.config.line_comment_prefix.len;
                while (pos < source.len && source[pos] != '\n' && source[pos] != '\r') {
                    pos += 1;
                }
                if (!_.config.skip_comments) {
                    const sp = SimpleSpan.init(_.config.context_id, start, pos);
                    try emitTok(alloc, *res, .Comment, TOK_COMMENT, source[start..pos], sp);
                }
                continue;
            }
            if (_.config.hash_comments && ch == '#') {
                const start = pos;
                while (pos < source.len && source[pos] != '\n' && source[pos] != '\r') {
                    pos += 1;
                }
                if (!_.config.skip_comments) {
                    const sp = SimpleSpan.init(_.config.context_id, start, pos);
                    try emitTok(alloc, *res, .Comment, TOK_COMMENT, source[start..pos], sp);
                }
                continue;
            }

            // Block comments (`/* ... */`)
            if (_.config.block_comments && pos + 1 < source.len && ch == '/' && source[pos + 1] == '*') {
                const start = pos;
                pos += 2;
                let closed = false;
                while (pos + 1 < source.len) {
                    if (source[pos] == '*' && source[pos + 1] == '/') {
                        pos += 2;
                        closed = true;
                        break;
                    }
                    pos += 1;
                }
                if (!closed) {
                    pos = source.len;
                    const sp = SimpleSpan.init(_.config.context_id, start, pos);
                    try res.errors.append(alloc, Rich.custom(sp, "unterminated block comment"));
                } else if (!_.config.skip_comments) {
                    const sp = SimpleSpan.init(_.config.context_id, start, pos);
                    try emitTok(alloc, *res, .Comment, TOK_COMMENT, source[start..pos], sp);
                }
                continue;
            }

            // String literals `"..."`
            if (ch == '"') {
                const start = pos;
                pos += 1;
                let closed = false;
                while (pos < source.len) {
                    if (source[pos] == '\\' && pos + 1 < source.len) {
                        pos += 2;
                        continue;
                    }
                    if (source[pos] == '"') {
                        pos += 1;
                        closed = true;
                        break;
                    }
                    pos += 1;
                }
                const sp = SimpleSpan.init(_.config.context_id, start, pos);
                if (!closed) {
                    try res.errors.append(alloc, Rich.custom(sp, "unterminated string literal"));
                }
                try emitTok(alloc, *res, .Str, TOK_STRING, source[start..pos], sp);
                continue;
            }

            // Character literals `'...'`
            if (ch == '\'') {
                const start = pos;
                pos += 1;
                if (pos < source.len && source[pos] == '\\' && pos + 1 < source.len) {
                    pos += 2;
                } else if (pos < source.len) {
                    pos += 1;
                }
                if (pos < source.len && source[pos] == '\'') {
                    pos += 1;
                    const sp = SimpleSpan.init(_.config.context_id, start, pos);
                    try emitTok(alloc, *res, .Char, TOK_CHAR, source[start..pos], sp);
                } else {
                    const sp = SimpleSpan.init(_.config.context_id, start, pos);
                    try res.errors.append(alloc, Rich.custom(sp, "unterminated character literal"));
                    try emitTok(alloc, *res, .Char, TOK_CHAR, source[start..pos], sp);
                }
                continue;
            }

            // Numbers (hex `0x...`, decimal ints, floats)
            if (isDigit(ch)) {
                const start = pos;
                let is_float = false;
                if (ch == '0' && pos + 1 < source.len && (source[pos + 1] == 'x' || source[pos + 1] == 'X')) {
                    pos += 2;
                    while (pos < source.len && (isHexDigit(source[pos]) || source[pos] == '_')) {
                        pos += 1;
                    }
                } else {
                    while (pos < source.len && (isDigit(source[pos]) || source[pos] == '_')) {
                        pos += 1;
                    }
                    if (pos + 1 < source.len && source[pos] == '.' && isDigit(source[pos + 1])) {
                        is_float = true;
                        pos += 1;
                        while (pos < source.len && (isDigit(source[pos]) || source[pos] == '_')) {
                            pos += 1;
                        }
                    }
                    if (pos < source.len && (source[pos] == 'e' || source[pos] == 'E')) {
                        is_float = true;
                        pos += 1;
                        if (pos < source.len && (source[pos] == '+' || source[pos] == '-')) pos += 1;
                        while (pos < source.len && isDigit(source[pos])) pos += 1;
                    }
                }
                const sp = SimpleSpan.init(_.config.context_id, start, pos);
                if (is_float) {
                    try emitTok(alloc, *res, .Float, TOK_FLOAT, source[start..pos], sp);
                } else {
                    try emitTok(alloc, *res, .Int, TOK_INT, source[start..pos], sp);
                }
                continue;
            }

            // Identifiers & keywords
            if (isAlpha(ch) || ch == '_') {
                const start = pos;
                pos += 1;
                while (pos < source.len && (isAlnum(source[pos]) || source[pos] == '_')) {
                    pos += 1;
                }
                const lexeme = source[start..pos];
                const sp = SimpleSpan.init(_.config.context_id, start, pos);
                let kw_tag: u32? = null;
                let k: usize = 0;
                while (k < _.config.keywords.len) : (k += 1) {
                    if (bytesEq(lexeme, _.config.keywords[k].word)) {
                        kw_tag = _.config.keywords[k].tag;
                        break;
                    }
                }
                if (kt := kw_tag) {
                    try emitTok(alloc, *res, .Keyword, kt, lexeme, sp);
                } else {
                    try emitTok(alloc, *res, .Ident, TOK_IDENT, lexeme, sp);
                }
                continue;
            }

            // Configured multi-char operators (longest match first)
            let best_len: usize = 0;
            let best_tag: u32 = TOK_PUNCT;
            let oi: usize = 0;
            while (oi < _.config.operators.len) : (oi += 1) {
                const sym = _.config.operators[oi].symbol;
                if (sym.len > best_len && startsWithBytes(source[pos..], sym)) {
                    best_len = sym.len;
                    best_tag = _.config.operators[oi].tag;
                }
            }
            if (best_len > 0) {
                const start = pos;
                pos += best_len;
                const sp = SimpleSpan.init(_.config.context_id, start, pos);
                try emitTok(alloc, *res, .Punct, best_tag, source[start..pos], sp);
                continue;
            }

            // Single-char punctuation
            const start = pos;
            pos += 1;
            const sp = SimpleSpan.init(_.config.context_id, start, pos);
            try emitTok(alloc, *res, .Punct, TOK_PUNCT, source[start..pos], sp);
        }

        // Flush remaining DEDENT tokens at EOF
        if (_.config.track_indentation) {
            while (indent_stack.items.len > 1) {
                * = indent_stack.pop();
                try emitTok(alloc, *res, .Whitespace, TOK_DEDENT, "", res.eoi_span);
            }
        }

        return res;
    }
}

fn emitTok(alloc: std.mem.Allocator, res: *LexResult, kind: TokenKind, tag: u32, lexeme: string, sp: SimpleSpan)! {
    const t = Token.withTag(kind, tag, lexeme, sp);
    try res.tokens.append(alloc, t);
    try res.spanned.append(alloc, t.toSpannedToken());
}
