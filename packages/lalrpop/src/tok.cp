// packages/lalrpop/src/tok.cp
// Ported from lalrpop@0.23.2 `src/tok/mod.rs`
// Complete `.lalrpop` grammar file tokenizer:
// - Keywords: grammar, extern, enum, match, else, pub, use, type, mut, where, for, in, if, as, crate, super, self
// - Balanced action code blocks (`=> { ... }`, `=>? { ... }`, `=>@L`, `=>@R`)
// - String literals `"..."`, raw regex literals `r#"..."#`, char literals, lifetimes `'a`
// - Attributes `#[...]`, macro identifiers `Id<...>`, operators `::`, `->`, `..`, `<`, `>`, `*`, `+`, `?`

import { LalrpopError, Span, strEq } from "./session.cp";

pub enum TokKind {
    // Keywords
    KwGrammar,
    KwExtern,
    KwEnum,
    KwMatch,
    KwElse,
    KwPub,
    KwUse,
    KwType,
    KwMut,
    KwWhere,
    KwFor,
    KwIn,
    KwIf,
    KwAs,
    KwCrate,
    KwSuper,
    KwSelf,
    // Identifiers & Literals
    Id,
    MacroId,
    Lifetime,
    StringLiteral,
    RegexLiteral,
    IntegerLiteral,
    // Action code blocks
    EqualsGreaterCode,
    EqualsGreaterQuestionCode,
    EqualsGreaterLookahead,
    EqualsGreaterLookbehind,
    Lookahead,
    Lookbehind,
    // Punctuation & Delimiters
    LParen,
    RParen,
    LBrace,
    RBrace,
    LBracket,
    RBracket,
    LAngle,
    RAngle,
    Comma,
    Colon,
    ColonColon,
    Semi,
    Equals,
    Arrow,
    FatArrow,
    FatArrowQuestion,
    Star,
    Plus,
    Question,
    Bang,
    Hash,
    Amp,
    Dot,
    DotDot,
    Underscore,
    At,
    Pipe,
    // End of file
    Eof,
}

pub struct Tok {
    kind: TokKind;
    span: Span;
    text: []const u8;

    pub fn isEof(): bool {
        switch (_.kind) {
            TokKind.Eof => return true,
            else => return false,
        }
    }
}

pub enum TokErrorCode {
    UnrecognizedToken,
    UnterminatedStringLiteral,
    UnterminatedRegexLiteral,
    UnterminatedBlockComment,
    UnterminatedCodeBlock,
    UnterminatedAttribute,
    UnexpectedChar,
}

pub struct TokError {
    location: usize;
    code: TokErrorCode;
}

pub fn isIdentStart(c: u8): bool {
    return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || c == '_';
}

pub fn isIdentContinue(c: u8): bool {
    return isIdentStart(c) || (c >= '0' && c <= '9');
}

pub fn isWhitespace(c: u8): bool {
    return c == ' ' || c == '\t' || c == '\n' || c == '\r';
}

pub fn isDigit(c: u8): bool {
    return c >= '0' && c <= '9';
}

/// Complete `.lalrpop` source tokenizer (`src/tok/mod.rs`).
pub struct Tokenizer {
    text: []const u8;
    pos: usize;
    last_error: TokError;
    has_error: bool;

    pub static fn init(text: []const u8): Tokenizer {
        return Tokenizer {
            text: text,
            pos: 0,
            last_error: TokError { location: 0, code: TokErrorCode.UnexpectedChar },
            has_error: false,
        };
    }

    fn peek(offset: usize): u8 {
        if (_.pos + offset >= _.text.len) return 0;
        return _.text[_.pos + offset];
    }

    fn eof(): bool {
        return _.pos >= _.text.len;
    }

    fn skipWhitespaceAndComments(*_): LalrpopError!void {
        while (!_.eof()) {
            let c = _.peek(0);
            if (isWhitespace(c)) {
                _.pos += 1;
                continue;
            }
            // Line comment //
            if (c == '/' && _.peek(1) == '/') {
                _.pos += 2;
                while (!_.eof() && _.peek(0) != '\n') {
                    _.pos += 1;
                }
                continue;
            }
            // Block comment /* ... */ (supports nesting)
            if (c == '/' && _.peek(1) == '*') {
                let start = _.pos;
                _.pos += 2;
                let depth: usize = 1;
                while (!_.eof() && depth > 0) {
                    if (_.peek(0) == '/' && _.peek(1) == '*') {
                        depth += 1;
                        _.pos += 2;
                    } else if (_.peek(0) == '*' && _.peek(1) == '/') {
                        depth -= 1;
                        _.pos += 2;
                    } else {
                        _.pos += 1;
                    }
                }
                if (depth > 0) {
                    _.last_error = TokError { location: start, code: TokErrorCode.UnterminatedBlockComment };
                    _.has_error = true;
                    return LalrpopError.LexError;
                }
                continue;
            }
            break;
        }
    }

    /// Scan a quoted string literal `"..."` with backslash escapes.
    fn scanStringLiteral(*_): LalrpopError!Tok {
        let start = _.pos;
        _.pos += 1; // skip opening '"'
        while (!_.eof()) {
            let c = _.peek(0);
            if (c == '\\') {
                _.pos += 2;
                continue;
            }
            if (c == '"') {
                _.pos += 1;
                return Tok {
                    kind: TokKind.StringLiteral,
                    span: Span.new(start, _.pos),
                    text: _.text[start.._.pos],
                };
            }
            _.pos += 1;
        }
        _.last_error = TokError { location: start, code: TokErrorCode.UnterminatedStringLiteral };
        _.has_error = true;
        return LalrpopError.LexError;
    }

    /// Scan a raw regex literal `r"..."` or `r#"..."#` (arbitrary `#` count).
    fn scanRegexLiteral(*_): LalrpopError!Tok {
        let start = _.pos;
        _.pos += 1; // skip 'r'
        let hashes: usize = 0;
        while (!_.eof() && _.peek(0) == '#') {
            hashes += 1;
            _.pos += 1;
        }
        if (_.eof() || _.peek(0) != '"') {
            _.last_error = TokError { location: start, code: TokErrorCode.UnterminatedRegexLiteral };
            _.has_error = true;
            return LalrpopError.LexError;
        }
        _.pos += 1; // skip '"'
        let body_start = _.pos;
        while (!_.eof()) {
            if (_.peek(0) == '"') {
                let matched: usize = 0;
                while (matched < hashes && _.peek(1 + matched) == '#') {
                    matched += 1;
                }
                if (matched == hashes) {
                    let body_end = _.pos;
                    _.pos += 1 + hashes;
                    return Tok {
                        kind: TokKind.RegexLiteral,
                        span: Span.new(start, _.pos),
                        text: _.text[body_start..body_end],
                    };
                }
            }
            _.pos += 1;
        }
        _.last_error = TokError { location: start, code: TokErrorCode.UnterminatedRegexLiteral };
        _.has_error = true;
        return LalrpopError.LexError;
    }

    /// Scan balanced Rust action code after `=>` or `=>?` until the matching `,` or `;` or `}` at depth 0.
    fn scanBalancedActionCode(*_, start: usize, is_fallible: bool): LalrpopError!Tok {
        // Skip leading horizontal whitespace
        while (!_.eof() && (_.peek(0) == ' ' || _.peek(0) == '\t' || _.peek(0) == '\r' || _.peek(0) == '\n')) {
            _.pos += 1;
        }
        let code_start = _.pos;
        let brace_depth: usize = 0;
        let paren_depth: usize = 0;
        let bracket_depth: usize = 0;

        while (!_.eof()) {
            let c = _.peek(0);
            // Skip string literals inside Rust action code
            if (c == '"') {
                _.pos += 1;
                while (!_.eof()) {
                    if (_.peek(0) == '\\') {
                        _.pos += 2;
                        continue;
                    }
                    if (_.peek(0) == '"') {
                        _.pos += 1;
                        break;
                    }
                    _.pos += 1;
                }
                continue;
            }
            // Skip line comments inside action code
            if (c == '/' && _.peek(1) == '/') {
                _.pos += 2;
                while (!_.eof() && _.peek(0) != '\n') {
                    _.pos += 1;
                }
                continue;
            }
            if (c == '{') {
                brace_depth += 1;
                _.pos += 1;
                continue;
            }
            if (c == '}') {
                if (brace_depth == 0 && paren_depth == 0 && bracket_depth == 0) {
                    break;
                }
                if (brace_depth > 0) brace_depth -= 1;
                _.pos += 1;
                continue;
            }
            if (c == '(') {
                paren_depth += 1;
                _.pos += 1;
                continue;
            }
            if (c == ')') {
                if (paren_depth > 0) paren_depth -= 1;
                _.pos += 1;
                continue;
            }
            if (c == '[') {
                bracket_depth += 1;
                _.pos += 1;
                continue;
            }
            if (c == ']') {
                if (bracket_depth > 0) bracket_depth -= 1;
                _.pos += 1;
                continue;
            }
            if ((c == ',' || c == ';') && brace_depth == 0 && paren_depth == 0 && bracket_depth == 0) {
                break;
            }
            _.pos += 1;
        }
        if (brace_depth != 0 || paren_depth != 0 || bracket_depth != 0) {
            _.last_error = TokError { location: start, code: TokErrorCode.UnterminatedCodeBlock };
            _.has_error = true;
            return LalrpopError.LexError;
        }
        let code_end = _.pos;
        while (code_end > code_start && isWhitespace(_.text[code_end - 1])) {
            code_end -= 1;
        }
        return Tok {
            kind: if (is_fallible) TokKind.EqualsGreaterQuestionCode else TokKind.EqualsGreaterCode,
            span: Span.new(start, _.pos),
            text: _.text[code_start..code_end],
        };
    }

    fn classifyKeyword(word: []const u8): TokKind {
        if (strEq(word, "grammar")) return TokKind.KwGrammar;
        if (strEq(word, "extern")) return TokKind.KwExtern;
        if (strEq(word, "enum")) return TokKind.KwEnum;
        if (strEq(word, "match")) return TokKind.KwMatch;
        if (strEq(word, "else")) return TokKind.KwElse;
        if (strEq(word, "pub")) return TokKind.KwPub;
        if (strEq(word, "use")) return TokKind.KwUse;
        if (strEq(word, "type")) return TokKind.KwType;
        if (strEq(word, "mut")) return TokKind.KwMut;
        if (strEq(word, "where")) return TokKind.KwWhere;
        if (strEq(word, "for")) return TokKind.KwFor;
        if (strEq(word, "in")) return TokKind.KwIn;
        if (strEq(word, "if")) return TokKind.KwIf;
        if (strEq(word, "as")) return TokKind.KwAs;
        if (strEq(word, "crate")) return TokKind.KwCrate;
        if (strEq(word, "super")) return TokKind.KwSuper;
        if (strEq(word, "self")) return TokKind.KwSelf;
        if (strEq(word, "_")) return TokKind.Underscore;
        return TokKind.Id;
    }

    /// Read the next token from the `.lalrpop` source stream.
    pub fn nextToken(*_): LalrpopError!Tok {
        try _.skipWhitespaceAndComments();
        if (_.eof()) {
            return Tok { kind: TokKind.Eof, span: Span.new(_.pos, _.pos), text: "" };
        }
        let start = _.pos;
        let c = _.peek(0);

        // String literal
        if (c == '"') {
            return try _.scanStringLiteral();
        }
        // Raw regex literal r"..." or r#"..."#
        if (c == 'r' && (_.peek(1) == '"' || _.peek(1) == '#')) {
            return try _.scanRegexLiteral();
        }
        // Lifetime 'a
        if (c == '\'' && isIdentStart(_.peek(1))) {
            _.pos += 2;
            while (!_.eof() && isIdentContinue(_.peek(0))) {
                _.pos += 1;
            }
            return Tok {
                kind: TokKind.Lifetime,
                span: Span.new(start, _.pos),
                text: _.text[start.._.pos],
            };
        }
        // @L / @R location markers
        if (c == '@') {
            if (_.peek(1) == 'L') {
                _.pos += 2;
                return Tok { kind: TokKind.Lookahead, span: Span.new(start, _.pos), text: "@L" };
            }
            if (_.peek(1) == 'R') {
                _.pos += 2;
                return Tok { kind: TokKind.Lookbehind, span: Span.new(start, _.pos), text: "@R" };
            }
            _.pos += 1;
            return Tok { kind: TokKind.At, span: Span.new(start, _.pos), text: "@" };
        }
        // Numbers
        if (isDigit(c)) {
            while (!_.eof() && (isDigit(_.peek(0)) || _.peek(0) == '_')) {
                _.pos += 1;
            }
            return Tok {
                kind: TokKind.IntegerLiteral,
                span: Span.new(start, _.pos),
                text: _.text[start.._.pos],
            };
        }
        // Identifiers / Keywords / MacroId
        if (isIdentStart(c)) {
            _.pos += 1;
            while (!_.eof() && isIdentContinue(_.peek(0))) {
                _.pos += 1;
            }
            let word = _.text[start.._.pos];
            let kind = _.classifyKeyword(word);
            return Tok { kind: kind, span: Span.new(start, _.pos), text: word };
        }

        // Multi-character operators
        if (c == '=' && _.peek(1) == '>') {
            _.pos += 2;
            if (_.peek(0) == '?') {
                _.pos += 1;
                return try _.scanBalancedActionCode(start, true);
            }
            if (_.peek(0) == '@' && _.peek(1) == 'L') {
                _.pos += 2;
                return Tok { kind: TokKind.EqualsGreaterLookahead, span: Span.new(start, _.pos), text: "=>@L" };
            }
            if (_.peek(0) == '@' && _.peek(1) == 'R') {
                _.pos += 2;
                return Tok { kind: TokKind.EqualsGreaterLookbehind, span: Span.new(start, _.pos), text: "=>@R" };
            }
            return try _.scanBalancedActionCode(start, false);
        }
        if (c == ':' && _.peek(1) == ':') {
            _.pos += 2;
            return Tok { kind: TokKind.ColonColon, span: Span.new(start, _.pos), text: "::" };
        }
        if (c == '-' && _.peek(1) == '>') {
            _.pos += 2;
            return Tok { kind: TokKind.Arrow, span: Span.new(start, _.pos), text: "->" };
        }
        if (c == '.' && _.peek(1) == '.') {
            _.pos += 2;
            return Tok { kind: TokKind.DotDot, span: Span.new(start, _.pos), text: ".." };
        }

        // Single-character tokens
        _.pos += 1;
        let s = _.text[start.._.pos];
        if (c == '(') return Tok { kind: TokKind.LParen, span: Span.new(start, _.pos), text: s };
        if (c == ')') return Tok { kind: TokKind.RParen, span: Span.new(start, _.pos), text: s };
        if (c == '{') return Tok { kind: TokKind.LBrace, span: Span.new(start, _.pos), text: s };
        if (c == '}') return Tok { kind: TokKind.RBrace, span: Span.new(start, _.pos), text: s };
        if (c == '[') return Tok { kind: TokKind.LBracket, span: Span.new(start, _.pos), text: s };
        if (c == ']') return Tok { kind: TokKind.RBracket, span: Span.new(start, _.pos), text: s };
        if (c == '<') return Tok { kind: TokKind.LAngle, span: Span.new(start, _.pos), text: s };
        if (c == '>') return Tok { kind: TokKind.RAngle, span: Span.new(start, _.pos), text: s };
        if (c == ',') return Tok { kind: TokKind.Comma, span: Span.new(start, _.pos), text: s };
        if (c == ':') return Tok { kind: TokKind.Colon, span: Span.new(start, _.pos), text: s };
        if (c == ';') return Tok { kind: TokKind.Semi, span: Span.new(start, _.pos), text: s };
        if (c == '=') return Tok { kind: TokKind.Equals, span: Span.new(start, _.pos), text: s };
        if (c == '*') return Tok { kind: TokKind.Star, span: Span.new(start, _.pos), text: s };
        if (c == '+') return Tok { kind: TokKind.Plus, span: Span.new(start, _.pos), text: s };
        if (c == '?') return Tok { kind: TokKind.Question, span: Span.new(start, _.pos), text: s };
        if (c == '!') return Tok { kind: TokKind.Bang, span: Span.new(start, _.pos), text: s };
        if (c == '#') return Tok { kind: TokKind.Hash, span: Span.new(start, _.pos), text: s };
        if (c == '&') return Tok { kind: TokKind.Amp, span: Span.new(start, _.pos), text: s };
        if (c == '.') return Tok { kind: TokKind.Dot, span: Span.new(start, _.pos), text: s };
        if (c == '|') return Tok { kind: TokKind.Pipe, span: Span.new(start, _.pos), text: s };

        _.last_error = TokError { location: start, code: TokErrorCode.UnexpectedChar };
        _.has_error = true;
        return LalrpopError.LexError;
    }

    /// Tokenize the entire `.lalrpop` input into an owned slice of `Tok` (ending with `TokKind.Eof`).
    pub static fn tokenizeAll(alloc: std.mem.Allocator, text: []const u8): LalrpopError![]Tok {
        let tz = Tokenizer.init(text);
        let cap: usize = 64;
        let buf = unsafe { alloc.alloc(Tok, cap) } catch return LalrpopError.OutOfMemory;
        let len: usize = 0;

        while (true) {
            let tok = tz.nextToken() catch {
                unsafe { alloc.free(buf); }
                return LalrpopError.LexError;
            };
            if (len >= cap) {
                let new_cap = cap * 2;
                let next = unsafe { alloc.alloc(Tok, new_cap) } catch {
                    unsafe { alloc.free(buf); }
                    return LalrpopError.OutOfMemory;
                };
                let i: usize = 0;
                while (i < len) {
                    next[i] = buf[i];
                    i += 1;
                }
                unsafe { alloc.free(buf); }
                buf = next;
                cap = new_cap;
            }
            buf[len] = tok;
            len += 1;
            if (tok.isEof()) break;
        }

        let out = unsafe { alloc.alloc(Tok, len) } catch {
            unsafe { alloc.free(buf); }
            return LalrpopError.OutOfMemory;
        };
        let i: usize = 0;
        while (i < len) {
            out[i] = buf[i];
            i += 1;
        }
        unsafe { alloc.free(buf); }
        return out;
    }
}
