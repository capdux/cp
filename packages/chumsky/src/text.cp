// packages/chumsky/src/text.cp — Text, whitespace, identifier, keyword, digits, int & indentation parsers (chumsky::text)
// Faithful port of chumsky@0.14.2 src/text.rs reusing cap:ascii and cap:utf8.

const std = @import("std");
import { isSpace, isAlpha, isDigit, isAlnum, isHexDigit } from "cap:ascii";
import { decodeCodepoint, isValidUtf8 } from "cap:utf8";
import { RichPattern } from "./error.cp";
import { RepeatBounds } from "./container.cp";
import { InputRef } from "./input.cp";
import { ParseValue } from "./extra.cp";
import { ParserEngine, ParserNode, Parser, OptParseValue, isDigitInRadix } from "./parser_core.cp";

/// Expected text-class token descriptor (`chumsky::text::TextExpected`).
pub enum TextExpected {
    Whitespace,
    InlineWhitespace,
    Newline,
    Digit: u32,
    IdentifierPart,
    Identifier: string,
    Int,

    fn toRichPattern(): RichPattern {
        return switch (_) {
            .Whitespace => RichPattern.label("whitespace"),
            .InlineWhitespace => RichPattern.label("inline whitespace"),
            .Newline => RichPattern.label("newline"),
            .Digit => RichPattern.label("digit"),
            .IdentifierPart => RichPattern.label("identifier character"),
            .Identifier s => RichPattern.identifier(s),
            .Int => RichPattern.label("integer"),
        };
    }
}

/// Whitespace-padded parser wrapper (`chumsky::text::Padded`).
pub struct Padded {
    parser: Parser,

    static fn init(inner: Parser): Padded! {
        return Padded{ parser: try inner.padded() };
    }

    fn asParser(): Parser {
        return _.parser;
    }
}

/// Character classification helpers mirroring `chumsky::text::Char`.
pub struct CharClass {
    /// Returns true if `cp` is Unicode whitespace (ASCII whitespace + U+0085, U+00A0, U+2000..=U+200A, U+2028, U+2029, U+202F, U+205F, U+3000).
    static fn isWhitespace(cp: u32): bool {
        if (cp < 0x80) return isSpace(cp as u8);
        return cp == 0x0085 || cp == 0x00A0 || cp == 0x1680 ||
            (cp >= 0x2000 && cp <= 0x200A) ||
            cp == 0x2028 || cp == 0x2029 || cp == 0x202F || cp == 0x205F || cp == 0x3000;
    }

    /// Returns true if `cp` is inline (horizontal) whitespace (`' '`, `'\t'`, U+00A0, U+2000..=U+200A, U+3000).
    static fn isInlineWhitespace(cp: u32): bool {
        if (cp == ' ' || cp == '\t') return true;
        return cp == 0x00A0 || cp == 0x1680 || (cp >= 0x2000 && cp <= 0x200A) || cp == 0x202F || cp == 0x205F || cp == 0x3000;
    }

    /// Returns true if `cp` is a valid ASCII identifier start (`A-Z`, `a-z`, `_`).
    static fn isAsciiIdentStart(cp: u32): bool {
        if (cp >= 0x80) return false;
        const b = cp as u8;
        return isAlpha(b) || b == '_';
    }

    /// Returns true if `cp` is a valid ASCII identifier continuation (`A-Z`, `a-z`, `0-9`, `_`).
    static fn isAsciiIdentContinue(cp: u32): bool {
        if (cp >= 0x80) return false;
        const b = cp as u8;
        return isAlnum(b) || b == '_';
    }

    /// Returns true if `cp` is a valid Unicode identifier start (UAX #31 subset).
    static fn isUnicodeIdentStart(cp: u32): bool {
        if (cp < 0x80) return CharClass.isAsciiIdentStart(cp);
        if (CharClass.isWhitespace(cp) || cp == 0xFFFD) return false;
        return (cp >= 0x00C0 && cp <= 0x02FF) ||
            (cp >= 0x0370 && cp <= 0x1FFF) ||
            (cp >= 0x3040 && cp <= 0x9FFF) ||
            (cp >= 0xAC00 && cp <= 0xD7AF);
    }

    /// Returns true if `cp` is a valid Unicode identifier continuation.
    static fn isUnicodeIdentContinue(cp: u32): bool {
        if (cp < 0x80) return CharClass.isAsciiIdentContinue(cp);
        return CharClass.isUnicodeIdentStart(cp) || (cp >= 0x0300 && cp <= 0x036F);
    }

    /// Convert a digit byte to its numeric value in `radix`, or `null`.
    static fn toDigit(b: u8, radix: u32): u32? {
        if (!isDigitInRadix(b, radix)) return null;
        if (b >= '0' && b <= '9') return u32(b - '0');
        if (b >= 'a' && b <= 'z') return u32(b - 'a') + 10;
        if (b >= 'A' && b <= 'Z') return u32(b - 'A') + 10;
        return null;
    }
}

/// Configuration for `semantic_indentation` parsing (`chumsky::text::semantic_indentation`).
pub struct IndentConfig {
    min_indent: usize = 0,
    tab_width: usize = 4,
    allow_tabs: bool = true,

    static fn init(min_indent: usize): IndentConfig {
        return IndentConfig{
            min_indent: min_indent,
            tab_width: 4,
            allow_tabs: true,
        };
    }

    fn withTabWidth(width: usize): IndentConfig {
        let copy = _.*;
        copy.tab_width = width;
        return copy;
    }

    fn withAllowTabs(allow: bool): IndentConfig {
        let copy = _.*;
        copy.allow_tabs = allow;
        return copy;
    }
}

// --- Top-level chumsky::text parser constructors ---

/// Zero or more whitespace characters (`chumsky::text::whitespace`).
pub fn whitespace(engine: *ParserEngine): Parser! {
    const id = try engine.addNode(ParserNode{
        kind: .Whitespace,
        name: "whitespace",
    });
    return engine.parserOf(id);
}

/// Zero or more inline (horizontal) whitespace characters (`chumsky::text::inline_whitespace`).
pub fn inlineWhitespace(engine: *ParserEngine): Parser! {
    const id = try engine.addNode(ParserNode{
        kind: .InlineWhitespace,
        name: "inline_whitespace",
    });
    return engine.parserOf(id);
}

/// Match a single newline (`\n`, `\r\n`, or `\r`) (`chumsky::text::newline`).
pub fn newline(engine: *ParserEngine): Parser! {
    const id = try engine.addNode(ParserNode{
        kind: .Newline,
        name: "newline",
    });
    return engine.parserOf(id);
}

/// Match one or more digits in `radix` (`chumsky::text::digits`).
pub fn digits(engine: *ParserEngine, radix: u32): Parser! {
    const id = try engine.addNode(ParserNode{
        kind: .Digits,
        name: "digits",
        radix: radix,
        bounds: RepeatBounds.oneOrMore(),
    });
    return engine.parserOf(id);
}

/// Match digits in `radix` with explicit `RepeatBounds` (e.g. `exactly(4)` for `\uXXXX`).
pub fn digitsBounded(engine: *ParserEngine, radix: u32, bounds: RepeatBounds): Parser! {
    const id = try engine.addNode(ParserNode{
        kind: .Digits,
        name: "digits",
        radix: radix,
        bounds: bounds,
    });
    return engine.parserOf(id);
}

/// Match a non-negative integer literal without leading zeros in `radix` (`chumsky::text::int`).
pub fn int(engine: *ParserEngine, radix: u32): Parser! {
    const id = try engine.addNode(ParserNode{
        kind: .IntLiteral,
        name: "int",
        radix: radix,
    });
    return engine.parserOf(id);
}

/// Match an ASCII identifier `[A-Za-z_][A-Za-z0-9_]*` (`chumsky::text::ascii::ident`).
pub fn asciiIdent(engine: *ParserEngine): Parser! {
    const id = try engine.addNode(ParserNode{
        kind: .AsciiIdent,
        name: "ident",
    });
    return engine.parserOf(id);
}

/// Match a Unicode identifier (`chumsky::text::unicode::ident`).
pub fn unicodeIdent(engine: *ParserEngine): Parser! {
    const id = try engine.addNode(ParserNode{
        kind: .UnicodeIdent,
        name: "unicode_ident",
    });
    return engine.parserOf(id);
}

/// Default identifier parser (alias for `asciiIdent`, mirroring `chumsky::text::ident`).
pub fn ident(engine: *ParserEngine): Parser! {
    return asciiIdent(engine);
}

/// Match an exact keyword bounded by identifier boundaries (`chumsky::text::keyword`).
pub fn keyword(engine: *ParserEngine, kw: string): Parser! {
    const id = try engine.addNode(ParserNode{
        kind: .Keyword,
        name: kw,
        text: kw,
    });
    return engine.parserOf(id);
}

/// Match leading indentation of at least `min_indent` columns (`chumsky::text::semantic_indentation`).
pub fn semanticIndentation(engine: *ParserEngine, min_indent: usize): Parser! {
    const id = try engine.addNode(ParserNode{
        kind: .SemanticIndent,
        name: "semantic_indentation",
        min_indent: min_indent,
    });
    return engine.parserOf(id);
}

/// Parse a double-quoted string literal with backslash escapes (`\"`, `\\`, `\n`, `\r`, `\t`).
pub fn quotedString(engine: *ParserEngine): Parser! {
    const id = try engine.addNode(ParserNode{
        kind: .Custom,
        name: "quoted_string",
        custom_cb: evalQuotedString,
    });
    return engine.parserOf(id);
}

fn evalQuotedString(inp: *InputRef): OptParseValue ! anyerror {
    const cp = try inp.save();
    const open_b = inp.peekByte();
    if (open_b == null || open_b.? != '"') {
        try inp.addExpectedError(RichPattern.byte('"'));
        return OptParseValue.none();
    }
    * = try inp.nextByte();
    let out: std.ArrayListUnmanaged(u8) = .empty;
    errdefer out.deinit(inp.alloc);
    while (b := inp.peekByte()) {
        * = try inp.nextByte();
        if (b == '"') {
            const owned = try out.toOwnedSlice(inp.alloc);
            return OptParseValue.some(.OwnedStr(owned));
        }
        if (b == '\\') {
            if (esc := try inp.nextByte()) {
                const decoded_b: u8 = switch (esc) {
                    'n' => '\n',
                    'r' => '\r',
                    't' => '\t',
                    '\\' => '\\',
                    '"' => '"',
                    '0' => 0,
                    else => esc,
                };
                try out.append(inp.alloc, decoded_b);
            } else {
                out.deinit(inp.alloc);
                try inp.rewind(cp);
                try inp.addExpectedError(RichPattern.label("escape sequence"));
                return OptParseValue.none();
            }
        } else {
            try out.append(inp.alloc, b);
        }
    }
    out.deinit(inp.alloc);
    try inp.rewind(cp);
    try inp.addExpectedError(RichPattern.byte('"'));
    return OptParseValue.none();
}

/// Parse a single-line `// ...` comment (stopping before `\n` or EOF).
pub fn lineComment(engine: *ParserEngine): Parser! {
    const id = try engine.addNode(ParserNode{
        kind: .Custom,
        name: "line_comment",
        custom_cb: evalLineComment,
    });
    return engine.parserOf(id);
}

fn evalLineComment(inp: *InputRef): OptParseValue ! anyerror {
    const rem = inp.remaining();
    if (rem.len < 2 || rem[0] != '/' || rem[1] != '/') {
        try inp.addExpectedError(RichPattern.token("//"));
        return OptParseValue.none();
    }
    const start_c = inp.cursor;
    inp.skip(2);
    while (b := inp.peekByte()) {
        if (b == '\n' || b == '\r') break;
        * = try inp.nextByte();
    }
    return OptParseValue.some(if (inp.mode == .Check) .Unit else .Str(inp.sliceSince(start_c)));
}

/// Parse a `/* ... */` block comment.
pub fn blockComment(engine: *ParserEngine): Parser! {
    const id = try engine.addNode(ParserNode{
        kind: .Custom,
        name: "block_comment",
        custom_cb: evalBlockComment,
    });
    return engine.parserOf(id);
}

fn evalBlockComment(inp: *InputRef): OptParseValue ! anyerror {
    const rem = inp.remaining();
    if (rem.len < 2 || rem[0] != '/' || rem[1] != '*') {
        try inp.addExpectedError(RichPattern.token("/*"));
        return OptParseValue.none();
    }
    const cp = try inp.save();
    const start_c = inp.cursor;
    inp.skip(2);
    while (inp.remainingLen() >= 2) {
        const cur = inp.remaining();
        if (cur[0] == '*' && cur[1] == '/') {
            inp.skip(2);
            return OptParseValue.some(if (inp.mode == .Check) .Unit else .Str(inp.sliceSince(start_c)));
        }
        inp.skip(1);
    }
    try inp.rewind(cp);
    try inp.addExpectedError(RichPattern.token("*/"));
    return OptParseValue.none();
}
