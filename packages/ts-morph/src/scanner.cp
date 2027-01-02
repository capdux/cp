// TypeScript lexical scanner (tokenizer) and LineMap for fast offset <-> line/column mapping.
import { isAlpha, isDigit, isSpace } from "cap:ascii";
import { SyntaxKind, TokenFlags, keywordFromText } from "./syntax_kind.cp";
const std = @import("std");
import { ManagedVec } from "cap:col";

/// 1-based line and column coordinate matching ts-morph `LineAndColumn`.
pub struct LineAndColumn {
    line: usize = 1,
    column: usize = 1,
}

/// Comment range attached to source text (`// ...` or `/* ... */` or `/** ... */`).
pub struct CommentRange {
    pos: usize = 0,
    end: usize = 0,
    kind: SyntaxKind = .SingleLineCommentTrivia,
    has_trailing_newline: bool = false,
    is_jsdoc: bool = false,

    pub fn getText(source: string): string {
        if (_.pos >= source.len or _.end > source.len or _.pos > _.end) return "";
        return source[_.pos.._.end];
    }
}

/// Fast binary-searchable line start offset table for a source file.
pub struct LineMap {
    line_starts: ManagedVec<usize>,

    pub static fn build(alloc: std.mem.Allocator, text: string): LineMap! {
        let map = LineMap{ line_starts: ManagedVec<usize>.init(alloc) };
        errdefer map.deinit(alloc);
        try map.line_starts.push(0);
        let i: usize = 0;
        while (i < text.len) {
            const ch = text[i];
            if (ch == '\r') {
                if (i + 1 < text.len and text[i + 1] == '\n') {
                    i += 2;
                } else {
                    i += 1;
                }
                try map.line_starts.push(i);
            } else if (ch == '\n') {
                i += 1;
                try map.line_starts.push(i);
            } else {
                i += 1;
            }
        }
        return map;
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        * = alloc;
        _.line_starts.deinit();
    }

    pub fn getLineCount(): usize {
        return _.line_starts.items.len;
    }

    /// Convert a 0-based byte offset to a 1-based LineAndColumn.
    pub fn getLineAndColumnAtPos(pos: usize): LineAndColumn {
        const starts = _.line_starts.items;
        if (starts.len == 0) return LineAndColumn{ line: 1, column: 1 };

        let lo: usize = 0;
        let hi: usize = starts.len;
        while (lo + 1 < hi) {
            const mid = lo + (hi - lo) / 2;
            if (starts[mid] <= pos) {
                lo = mid;
            } else {
                hi = mid;
            }
        }
        const line_start = starts[lo];
        const col = if (pos >= line_start) (pos - line_start + 1) else 1;
        return LineAndColumn{
            line: lo + 1,
            column: col,
        };
    }

    /// Convert a 1-based line and 1-based column to a 0-based byte offset.
    pub fn getPosOfLineAndColumn(line: usize, column: usize, text_len: usize): usize {
        const starts = _.line_starts.items;
        if (starts.len == 0 or line == 0) return 0;
        const line_idx = if (line - 1 < starts.len) (line - 1) else (starts.len - 1);
        const col_offset = if (column > 0) (column - 1) else 0;
        const pos = starts[line_idx] + col_offset;
        return if (pos > text_len) text_len else pos;
    }

    /// Return the byte offset of the start of the line containing `pos`.
    pub fn getLineStartPos(pos: usize): usize {
        const starts = _.line_starts.items;
        if (starts.len == 0) return 0;
        const lc = _.getLineAndColumnAtPos(pos);
        return starts[lc.line - 1];
    }

    /// Return the 1-based line number at `pos`.
    pub fn getLineNumberAtPos(pos: usize): usize {
        return _.getLineAndColumnAtPos(pos).line;
    }

    /// Return the slice of text on the given 1-based line (without trailing newline).
    pub fn getLineText(text: string, line: usize): string {
        const starts = _.line_starts.items;
        if (line == 0 or line > starts.len) return "";
        const start = starts[line - 1];
        let end = if (line < starts.len) starts[line] else text.len;
        if (end > start and text[end - 1] == '\n') end -= 1;
        if (end > start and text[end - 1] == '\r') end -= 1;
        return text[start..end];
    }
}

/// Single token produced by the TypeScript Scanner.
pub struct Token {
    kind: SyntaxKind = .Unknown,
    /// Full start position including leading trivia.
    full_start: usize = 0,
    /// Start position of the token text (excluding leading trivia).
    start: usize = 0,
    /// Exclusive end position of the token text.
    end: usize = 0,
    /// 1-based line number of token start.
    line: u32 = 1,
    /// 1-based column number of token start.
    column: u32 = 1,
    /// Bitmask of TokenFlags.
    flags: u32 = TokenFlags.None,

    pub fn getText(source: string): string {
        if (_.start >= source.len or _.end > source.len or _.start > _.end) return "";
        return source[_.start.._.end];
    }

    pub fn getFullText(source: string): string {
        if (_.full_start >= source.len or _.end > source.len or _.full_start > _.end) return "";
        return source[_.full_start.._.end];
    }

    pub fn hasPrecedingLineBreak(): bool {
        return (_.flags & TokenFlags.PrecedingLineBreak) != 0;
    }

    pub fn hasPrecedingJsDoc(): bool {
        return (_.flags & TokenFlags.PrecedingJSDocComment) != 0;
    }

    pub fn isUnterminated(): bool {
        return (_.flags & TokenFlags.Unterminated) != 0;
    }
}

/// Output of scanning an entire TypeScript source file.
pub struct ScanResult {
    tokens: ManagedVec<Token>,
    comments: ManagedVec<CommentRange>,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        * = alloc;
        _.tokens.deinit();
        _.comments.deinit();
    }
}

fn isIdentStart(ch: u8): bool {
    return isAlpha(ch) or ch == '_' or ch == '$' or ch >= 0x80;
}

fn isIdentPart(ch: u8): bool {
    return isAlpha(ch) or isDigit(ch) or ch == '_' or ch == '$' or ch >= 0x80;
}

fn isHexDigit(ch: u8): bool {
    return isDigit(ch) or (ch >= 'a' and ch <= 'f') or (ch >= 'A' and ch <= 'F');
}

fn isOctalDigit(ch: u8): bool {
    return ch >= '0' and ch <= '7';
}

fn isBinaryDigit(ch: u8): bool {
    return ch == '0' or ch == '1';
}

/// Stateful TypeScript lexical scanner supporting full TS 6.x token grammar.
pub struct Scanner {
    text: string,
    pos: usize = 0,
    line: u32 = 1,
    line_start: usize = 0,
    template_brace_stack: [64]u32 = std.mem.zeroes([64]u32),
    template_depth: usize = 0,

    pub static fn init(text: string): Scanner {
        return Scanner{
            text: text,
            pos: 0,
            line: 1,
            line_start: 0,
        };
    }

    fn peek(offset: usize): u8 {
        const idx = _.pos + offset;
        if (idx >= _.text.len) return 0;
        return _.text[idx];
    }

    fn advance(*_): u8 {
        if (_.pos >= _.text.len) return 0;
        const ch = _.text[_.pos];
        _.pos += 1;
        if (ch == '\n') {
            _.line += 1;
            _.line_start = _.pos;
        } else if (ch == '\r') {
            if (_.pos < _.text.len and _.text[_.pos] == '\n') {
                _.pos += 1;
            }
            _.line += 1;
            _.line_start = _.pos;
        }
        return ch;
    }

    fn currentColumn(): u32 {
        return @intCast(_.pos - _.line_start + 1);
    }

    /// Scan all tokens and comments in the source text.
    pub fn scanAll(*_, alloc: std.mem.Allocator): ScanResult! {
        let res = ScanResult{
            tokens: ManagedVec<Token>.init(alloc),
            comments: ManagedVec<CommentRange>.init(alloc),
        };
        errdefer res.deinit(alloc);

        // Handle leading shebang `#!...`
        if (_.pos == 0 and _.text.len >= 2 and _.text[0] == '#' and _.text[1] == '!') {
            while (_.pos < _.text.len and _.text[_.pos] != '\n' and _.text[_.pos] != '\r') {
                _.pos += 1;
            }
        }

        while (true) {
            const tok = try _.nextToken(alloc, &res.comments);
            try res.tokens.push(tok);
            if (tok.kind == .EndOfFileToken) break;
        }
        return res;
    }

    /// Scan the next non-trivia token, recording any skipped comments in `comments`.
    pub fn nextToken(*_, alloc: std.mem.Allocator, comments: *ManagedVec<CommentRange>): Token! {
        * = alloc;
        const full_start = _.pos;
        let flags: u32 = TokenFlags.None;

        // Skip whitespace, newlines, and comments
        while (_.pos < _.text.len) {
            const ch = _.text[_.pos];
            if (ch == ' ' or ch == '\t' or ch == 0x0B or ch == 0x0C) {
                _.pos += 1;
                continue;
            }
            if (ch == '\n' or ch == '\r') {
                flags |= TokenFlags.PrecedingLineBreak;
                * = _.advance();
                continue;
            }
            // Single-line comment `// ...`
            if (ch == '/' and _.peek(1) == '/') {
                const c_start = _.pos;
                _.pos += 2;
                while (_.pos < _.text.len and _.text[_.pos] != '\n' and _.text[_.pos] != '\r') {
                    _.pos += 1;
                }
                const c_end = _.pos;
                const has_nl = _.pos < _.text.len and (_.text[_.pos] == '\n' or _.text[_.pos] == '\r');
                try comments.push(CommentRange{
                    pos: c_start,
                    end: c_end,
                    kind: .SingleLineCommentTrivia,
                    has_trailing_newline: has_nl,
                    is_jsdoc: false,
                });
                continue;
            }
            // Multi-line comment `/* ... */` or JSDoc `/** ... */`
            if (ch == '/' and _.peek(1) == '*') {
                const c_start = _.pos;
                const is_jsdoc = _.pos + 2 < _.text.len and _.text[_.pos + 2] == '*' and
                    !(_.pos + 3 < _.text.len and _.text[_.pos + 3] == '/');
                _.pos += 2;
                let closed = false;
                while (_.pos < _.text.len) {
                    if (_.text[_.pos] == '*' and _.peek(1) == '/') {
                        _.pos += 2;
                        closed = true;
                        break;
                    }
                    if (_.text[_.pos] == '\n' or _.text[_.pos] == '\r') {
                        flags |= TokenFlags.PrecedingLineBreak;
                    }
                    * = _.advance();
                }
                * = closed;
                const c_end = _.pos;
                if (is_jsdoc) {
                    flags |= TokenFlags.PrecedingJSDocComment;
                }
                try comments.push(CommentRange{
                    pos: c_start,
                    end: c_end,
                    kind: .MultiLineCommentTrivia,
                    has_trailing_newline: false,
                    is_jsdoc: is_jsdoc,
                });
                continue;
            }
            break;
        }

        const tok_start = _.pos;
        const tok_line = _.line;
        const tok_col = _.currentColumn();

        if (_.pos >= _.text.len) {
            return Token{
                kind: .EndOfFileToken,
                full_start: full_start,
                start: tok_start,
                end: tok_start,
                line: tok_line,
                column: tok_col,
                flags: flags,
            };
        }

        const ch = _.text[_.pos];

        // Template literal continuation when closing `}` inside `${ ... }`
        if (ch == '}' and _.template_depth > 0) {
            if (_.template_brace_stack[_.template_depth - 1] == 0) {
                _.template_depth -= 1;
                return _.scanTemplateContinuation(full_start, tok_start, tok_line, tok_col, flags);
            } else {
                _.template_brace_stack[_.template_depth - 1] -= 1;
            }
        }
        if (ch == '{' and _.template_depth > 0) {
            _.template_brace_stack[_.template_depth - 1] += 1;
        }

        // String literals `'...'` or `"..."`
        if (ch == '\'' or ch == '"') {
            return _.scanStringLiteral(ch, full_start, tok_start, tok_line, tok_col, flags);
        }

        // Template literals `` `...` ``
        if (ch == '`') {
            return _.scanTemplateLiteral(full_start, tok_start, tok_line, tok_col, flags);
        }

        // Numeric literals (including `.5` decimal shorthand)
        if (isDigit(ch) or (ch == '.' and isDigit(_.peek(1)))) {
            return _.scanNumberLiteral(full_start, tok_start, tok_line, tok_col, flags);
        }

        // Private identifiers `#foo`
        if (ch == '#' and isIdentStart(_.peek(1))) {
            _.pos += 1;
            while (_.pos < _.text.len and isIdentPart(_.text[_.pos])) {
                _.pos += 1;
            }
            return Token{
                kind: .PrivateIdentifier,
                full_start: full_start,
                start: tok_start,
                end: _.pos,
                line: tok_line,
                column: tok_col,
                flags: flags,
            };
        }

        // Identifiers & Keywords
        if (isIdentStart(ch)) {
            while (_.pos < _.text.len and isIdentPart(_.text[_.pos])) {
                _.pos += 1;
            }
            const word = _.text[tok_start.._.pos];
            const kind = keywordFromText(word) orelse SyntaxKind.Identifier;
            return Token{
                kind: kind,
                full_start: full_start,
                start: tok_start,
                end: _.pos,
                line: tok_line,
                column: tok_col,
                flags: flags,
            };
        }

        // Punctuation & Operators
        return _.scanPunctuation(full_start, tok_start, tok_line, tok_col, flags);
    }

    fn scanStringLiteral(*_, quote: u8, full_start: usize, tok_start: usize, tok_line: u32, tok_col: u32, base_flags: u32): Token {
        let flags = base_flags;
        if (quote == '\'') flags |= TokenFlags.SingleQuote;
        _.pos += 1; // skip opening quote
        let terminated = false;
        while (_.pos < _.text.len) {
            const c = _.text[_.pos];
            if (c == '\\') {
                _.pos += 1;
                if (_.pos < _.text.len) {
                    * = _.advance();
                }
                continue;
            }
            if (c == quote) {
                _.pos += 1;
                terminated = true;
                break;
            }
            if (c == '\n' or c == '\r') {
                break;
            }
            _.pos += 1;
        }
        if (!terminated) flags |= TokenFlags.Unterminated;
        return Token{
            kind: .StringLiteral,
            full_start: full_start,
            start: tok_start,
            end: _.pos,
            line: tok_line,
            column: tok_col,
            flags: flags,
        };
    }

    fn scanTemplateLiteral(*_, full_start: usize, tok_start: usize, tok_line: u32, tok_col: u32, base_flags: u32): Token {
        let flags = base_flags;
        _.pos += 1; // skip opening `
        while (_.pos < _.text.len) {
            const c = _.text[_.pos];
            if (c == '\\') {
                _.pos += 1;
                if (_.pos < _.text.len) * = _.advance();
                continue;
            }
            if (c == '`') {
                _.pos += 1;
                return Token{
                    kind: .NoSubstitutionTemplateLiteral,
                    full_start: full_start,
                    start: tok_start,
                    end: _.pos,
                    line: tok_line,
                    column: tok_col,
                    flags: flags,
                };
            }
            if (c == '$' and _.peek(1) == '{') {
                _.pos += 2;
                if (_.template_depth < 64) {
                    _.template_brace_stack[_.template_depth] = 0;
                    _.template_depth += 1;
                }
                return Token{
                    kind: .TemplateHead,
                    full_start: full_start,
                    start: tok_start,
                    end: _.pos,
                    line: tok_line,
                    column: tok_col,
                    flags: flags,
                };
            }
            * = _.advance();
        }
        flags |= TokenFlags.Unterminated;
        return Token{
            kind: .NoSubstitutionTemplateLiteral,
            full_start: full_start,
            start: tok_start,
            end: _.pos,
            line: tok_line,
            column: tok_col,
            flags: flags,
        };
    }

    fn scanTemplateContinuation(*_, full_start: usize, tok_start: usize, tok_line: u32, tok_col: u32, base_flags: u32): Token {
        let flags = base_flags;
        _.pos += 1; // skip closing `}`
        while (_.pos < _.text.len) {
            const c = _.text[_.pos];
            if (c == '\\') {
                _.pos += 1;
                if (_.pos < _.text.len) * = _.advance();
                continue;
            }
            if (c == '`') {
                _.pos += 1;
                return Token{
                    kind: .TemplateTail,
                    full_start: full_start,
                    start: tok_start,
                    end: _.pos,
                    line: tok_line,
                    column: tok_col,
                    flags: flags,
                };
            }
            if (c == '$' and _.peek(1) == '{') {
                _.pos += 2;
                if (_.template_depth < 64) {
                    _.template_brace_stack[_.template_depth] = 0;
                    _.template_depth += 1;
                }
                return Token{
                    kind: .TemplateMiddle,
                    full_start: full_start,
                    start: tok_start,
                    end: _.pos,
                    line: tok_line,
                    column: tok_col,
                    flags: flags,
                };
            }
            * = _.advance();
        }
        flags |= TokenFlags.Unterminated;
        return Token{
            kind: .TemplateTail,
            full_start: full_start,
            start: tok_start,
            end: _.pos,
            line: tok_line,
            column: tok_col,
            flags: flags,
        };
    }

    fn scanNumberLiteral(*_, full_start: usize, tok_start: usize, tok_line: u32, tok_col: u32, base_flags: u32): Token {
        let flags = base_flags;
        let kind: SyntaxKind = .NumericLiteral;

        if (_.text[_.pos] == '0' and _.pos + 1 < _.text.len) {
            const next = _.text[_.pos + 1];
            if (next == 'x' or next == 'X') {
                flags |= TokenFlags.HexSpecifier;
                _.pos += 2;
                while (_.pos < _.text.len and (isHexDigit(_.text[_.pos]) or _.text[_.pos] == '_')) {
                    if (_.text[_.pos] == '_') flags |= TokenFlags.ContainsSeparator;
                    _.pos += 1;
                }
                if (_.pos < _.text.len and _.text[_.pos] == 'n') {
                    _.pos += 1;
                    kind = .BigIntLiteral;
                }
                return Token{ kind: kind, full_start: full_start, start: tok_start, end: _.pos, line: tok_line, column: tok_col, flags: flags };
            }
            if (next == 'b' or next == 'B') {
                flags |= TokenFlags.BinarySpecifier;
                _.pos += 2;
                while (_.pos < _.text.len and (isBinaryDigit(_.text[_.pos]) or _.text[_.pos] == '_')) {
                    if (_.text[_.pos] == '_') flags |= TokenFlags.ContainsSeparator;
                    _.pos += 1;
                }
                if (_.pos < _.text.len and _.text[_.pos] == 'n') {
                    _.pos += 1;
                    kind = .BigIntLiteral;
                }
                return Token{ kind: kind, full_start: full_start, start: tok_start, end: _.pos, line: tok_line, column: tok_col, flags: flags };
            }
            if (next == 'o' or next == 'O') {
                flags |= TokenFlags.OctalSpecifier;
                _.pos += 2;
                while (_.pos < _.text.len and (isOctalDigit(_.text[_.pos]) or _.text[_.pos] == '_')) {
                    if (_.text[_.pos] == '_') flags |= TokenFlags.ContainsSeparator;
                    _.pos += 1;
                }
                if (_.pos < _.text.len and _.text[_.pos] == 'n') {
                    _.pos += 1;
                    kind = .BigIntLiteral;
                }
                return Token{ kind: kind, full_start: full_start, start: tok_start, end: _.pos, line: tok_line, column: tok_col, flags: flags };
            }
        }

        while (_.pos < _.text.len and (isDigit(_.text[_.pos]) or _.text[_.pos] == '_')) {
            if (_.text[_.pos] == '_') flags |= TokenFlags.ContainsSeparator;
            _.pos += 1;
        }
        let has_dot = false;
        if (_.pos < _.text.len and _.text[_.pos] == '.' and _.peek(1) != '.') {
            has_dot = true;
            _.pos += 1;
            while (_.pos < _.text.len and (isDigit(_.text[_.pos]) or _.text[_.pos] == '_')) {
                if (_.text[_.pos] == '_') flags |= TokenFlags.ContainsSeparator;
                _.pos += 1;
            }
        }
        if (_.pos < _.text.len and (_.text[_.pos] == 'e' or _.text[_.pos] == 'E')) {
            flags |= TokenFlags.Scientific;
            _.pos += 1;
            if (_.pos < _.text.len and (_.text[_.pos] == '+' or _.text[_.pos] == '-')) {
                _.pos += 1;
            }
            while (_.pos < _.text.len and (isDigit(_.text[_.pos]) or _.text[_.pos] == '_')) {
                if (_.text[_.pos] == '_') flags |= TokenFlags.ContainsSeparator;
                _.pos += 1;
            }
        } else if (!has_dot and _.pos < _.text.len and _.text[_.pos] == 'n') {
            _.pos += 1;
            kind = .BigIntLiteral;
        }

        return Token{
            kind: kind,
            full_start: full_start,
            start: tok_start,
            end: _.pos,
            line: tok_line,
            column: tok_col,
            flags: flags,
        };
    }

    fn scanPunctuation(*_, full_start: usize, tok_start: usize, tok_line: u32, tok_col: u32, flags: u32): Token {
        const ch = _.text[_.pos];
        const next = _.peek(1);
        const next2 = _.peek(2);
        const next3 = _.peek(3);

        let kind: SyntaxKind = .Unknown;
        let len: usize = 1;

        switch (ch) {
            '{' => kind = .OpenBraceToken,
            '}' => kind = .CloseBraceToken,
            '(' => kind = .OpenParenToken,
            ')' => kind = .CloseParenToken,
            '[' => kind = .OpenBracketToken,
            ']' => kind = .CloseBracketToken,
            ';' => kind = .SemicolonToken,
            ',' => kind = .CommaToken,
            ':' => kind = .ColonToken,
            '~' => kind = .TildeToken,
            '@' => kind = .AtToken,
            '#' => kind = .HashToken,
            '.' => {
                if (next == '.' and next2 == '.') {
                    kind = .DotDotDotToken;
                    len = 3;
                } else {
                    kind = .DotToken;
                }
            },
            '?' => {
                if (next == '.' and !isDigit(next2)) {
                    kind = .QuestionDotToken;
                    len = 2;
                } else if (next == '?') {
                    if (next2 == '=') {
                        kind = .QuestionQuestionEqualsToken;
                        len = 3;
                    } else {
                        kind = .QuestionQuestionToken;
                        len = 2;
                    }
                } else {
                    kind = .QuestionToken;
                }
            },
            '<' => {
                if (next == '<') {
                    if (next2 == '=') {
                        kind = .LessThanLessThanEqualsToken;
                        len = 3;
                    } else {
                        kind = .LessThanLessThanToken;
                        len = 2;
                    }
                } else if (next == '=') {
                    kind = .LessThanEqualsToken;
                    len = 2;
                } else if (next == '/') {
                    kind = .LessThanSlashToken;
                    len = 2;
                } else {
                    kind = .LessThanToken;
                }
            },
            '>' => {
                if (next == '>') {
                    if (next2 == '>') {
                        if (next3 == '=') {
                            kind = .GreaterThanGreaterThanGreaterThanEqualsToken;
                            len = 4;
                        } else {
                            kind = .GreaterThanGreaterThanGreaterThanToken;
                            len = 3;
                        }
                    } else if (next2 == '=') {
                        kind = .GreaterThanGreaterThanEqualsToken;
                        len = 3;
                    } else {
                        kind = .GreaterThanGreaterThanToken;
                        len = 2;
                    }
                } else if (next == '=') {
                    kind = .GreaterThanEqualsToken;
                    len = 2;
                } else {
                    kind = .GreaterThanToken;
                }
            },
            '=' => {
                if (next == '=') {
                    if (next2 == '=') {
                        kind = .EqualsEqualsEqualsToken;
                        len = 3;
                    } else {
                        kind = .EqualsEqualsToken;
                        len = 2;
                    }
                } else if (next == '>') {
                    kind = .EqualsGreaterThanToken;
                    len = 2;
                } else {
                    kind = .EqualsToken;
                }
            },
            '!' => {
                if (next == '=') {
                    if (next2 == '=') {
                        kind = .ExclamationEqualsEqualsToken;
                        len = 3;
                    } else {
                        kind = .ExclamationEqualsToken;
                        len = 2;
                    }
                } else {
                    kind = .ExclamationToken;
                }
            },
            '+' => {
                if (next == '+') {
                    kind = .PlusPlusToken;
                    len = 2;
                } else if (next == '=') {
                    kind = .PlusEqualsToken;
                    len = 2;
                } else {
                    kind = .PlusToken;
                }
            },
            '-' => {
                if (next == '-') {
                    kind = .MinusMinusToken;
                    len = 2;
                } else if (next == '=') {
                    kind = .MinusEqualsToken;
                    len = 2;
                } else {
                    kind = .MinusToken;
                }
            },
            '*' => {
                if (next == '*') {
                    if (next2 == '=') {
                        kind = .AsteriskAsteriskEqualsToken;
                        len = 3;
                    } else {
                        kind = .AsteriskAsteriskToken;
                        len = 2;
                    }
                } else if (next == '=') {
                    kind = .AsteriskEqualsToken;
                    len = 2;
                } else {
                    kind = .AsteriskToken;
                }
            },
            '/' => {
                if (next == '=') {
                    kind = .SlashEqualsToken;
                    len = 2;
                } else {
                    kind = .SlashToken;
                }
            },
            '%' => {
                if (next == '=') {
                    kind = .PercentEqualsToken;
                    len = 2;
                } else {
                    kind = .PercentToken;
                }
            },
            '&' => {
                if (next == '&') {
                    if (next2 == '=') {
                        kind = .AmpersandAmpersandEqualsToken;
                        len = 3;
                    } else {
                        kind = .AmpersandAmpersandToken;
                        len = 2;
                    }
                } else if (next == '=') {
                    kind = .AmpersandEqualsToken;
                    len = 2;
                } else {
                    kind = .AmpersandToken;
                }
            },
            '|' => {
                if (next == '|') {
                    if (next2 == '=') {
                        kind = .BarBarEqualsToken;
                        len = 3;
                    } else {
                        kind = .BarBarToken;
                        len = 2;
                    }
                } else if (next == '=') {
                    kind = .BarEqualsToken;
                    len = 2;
                } else {
                    kind = .BarToken;
                }
            },
            '^' => {
                if (next == '=') {
                    kind = .CaretEqualsToken;
                    len = 2;
                } else {
                    kind = .CaretToken;
                }
            },
            else => {
                kind = .Unknown;
            },
        }

        _.pos += len;
        return Token{
            kind: kind,
            full_start: full_start,
            start: tok_start,
            end: _.pos,
            line: tok_line,
            column: tok_col,
            flags: flags,
        };
    }
}
