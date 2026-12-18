// packages/askama-parser/src/span.cp — Span, ParseError, Whitespace, Syntax/SyntaxBuilder, ASCII & Rust keyword utilities
const std = @import("std");

/// Byte span in the template source text (`start..end`).
/// Mirrors `askama_parser::Span`.
pub struct Span {
    pub start: usize,
    pub end: usize,

    pub static fn init(start: usize, end: usize): Span {
        return Span { start: start, end: end };
    }

    pub static fn empty(pos: usize): Span {
        return Span { start: pos, end: pos };
    }

    pub static fn noSpan(): Span {
        return Span { start: 0, end: 0 };
    }

    pub fn len(): usize {
        if (_.end <= _.start) return 0;
        return _.end - _.start;
    }

    pub fn isEmpty(): bool {
        return _.end <= _.start;
    }

    /// Extract the slice of `source` covered by this span.
    pub fn asSlice(source: []const u8): []const u8 {
        if (_.start >= source.len or _.end <= _.start) return "";
        const hi = if (_.end <= source.len) _.end else source.len;
        return source[_.start..hi];
    }

    /// Merge two spans into the smallest enclosing span.
    pub fn merge(other: Span): Span {
        const lo = if (_.start < other.start) _.start else other.start;
        const hi = if (_.end > other.end) _.end else other.end;
        return Span { start: lo, end: hi };
    }

    pub fn equals(other: Span): bool {
        return _.start == other.start and _.end == other.end;
    }
}

/// 1-based line and column location computed from a byte offset.
pub struct LineCol {
    pub line: usize,
    pub col: usize,
}

/// Compute 1-based `(line, col)` for `offset` inside `source`.
pub fn lineColAt(source: []const u8, offset: usize): LineCol {
    const limit = if (offset <= source.len) offset else source.len;
    let line: usize = 1;
    let col: usize = 1;
    let i: usize = 0;
    while (i < limit) {
        if (source[i] == '\n') {
            line += 1;
            col = 1;
        } else {
            col += 1;
        }
        i += 1;
    }
    return LineCol { line: line, col: col };
}

/// Classification of Askama template parse errors.
pub enum ParseErrorKind {
    UnexpectedEof,
    UnexpectedToken,
    UnclosedComment,
    UnclosedBlock,
    UnclosedExpr,
    UnclosedRaw,
    UnclosedTag,
    MismatchedClosingTag,
    InvalidSyntaxConfig,
    InvalidLiteral,
    InvalidIdentifier,
    InvalidExpression,
    InvalidTarget,
    MaxRecursionDepth,
    OutOfMemory,
}

/// Structured parse error with span, line/col, and diagnostic message.
/// Mirrors `askama_parser::ParseError`.
pub struct ParseError {
    pub kind: ParseErrorKind,
    pub message: []const u8,
    pub span: Span,
    pub line: usize,
    pub col: usize,

    pub static fn init(kind: ParseErrorKind, message: []const u8, source: []const u8, span: Span): ParseError {
        const lc = lineColAt(source, span.start);
        return ParseError {
            kind: kind,
            message: message,
            span: span,
            line: lc.line,
            col: lc.col,
        };
    }

    pub static fn atOffset(kind: ParseErrorKind, message: []const u8, source: []const u8, offset: usize): ParseError {
        return ParseError.init(kind, message, source, Span.empty(offset));
    }

    pub fn isKind(k: ParseErrorKind): bool {
        return _.kind == k;
    }
}

/// Whitespace control mode on template tag delimiters (`-`, `+`, `~`).
/// Mirrors `askama_parser::node::Whitespace`.
pub enum Whitespace {
    /// `+`: Preserve all surrounding whitespace.
    Preserve,
    /// `-`: Strip all surrounding whitespace.
    Suppress,
    /// `~`: Collapse surrounding whitespace into a single space/newline.
    Minimize,

    /// Parse a single whitespace modifier byte (`-`, `+`, `~`).
    pub static fn fromByte(b: u8): Whitespace? {
        return switch (b) {
            '-' => .Suppress,
            '+' => .Preserve,
            '~' => .Minimize,
            else => null,
        };
    }

    pub fn asChar(): u8 {
        return switch (_) {
            .Suppress => '-',
            .Preserve => '+',
            .Minimize => '~',
        };
    }
}

/// Pair of optional left and right whitespace controls on a tag (`Ws(left, right)`).
/// Mirrors `askama_parser::node::Ws`.
pub struct Ws {
    pub left: Whitespace?,
    pub right: Whitespace?,

    pub static fn none(): Ws {
        return Ws { left: null, right: null };
    }

    pub static fn init(left: Whitespace?, right: Whitespace?): Ws {
        return Ws { left: left, right: right };
    }

    pub fn hasLeft(): bool {
        return _.left != null;
    }

    pub fn hasRight(): bool {
        return _.right != null;
    }

    pub fn equals(other: Ws): bool {
        return _.left == other.left and _.right == other.right;
    }
}

/// Template delimiter syntax configuration (defaults to Jinja2/Askama `{%`, `%}`, `{{`, `}}`, `{#`, `#}`).
/// Mirrors `askama_parser::Syntax` / `InnerSyntax`.
pub struct Syntax {
    pub blockStart: []const u8,
    pub blockEnd: []const u8,
    pub exprStart: []const u8,
    pub exprEnd: []const u8,
    pub commentStart: []const u8,
    pub commentEnd: []const u8,

    /// Default Jinja2 / Askama delimiter syntax.
    pub static fn defaultSyntax(): Syntax {
        return Syntax {
            blockStart: "{%",
            blockEnd: "%}",
            exprStart: "{{",
            exprEnd: "}}",
            commentStart: "{#",
            commentEnd: "#}",
        };
    }

    /// Validate that all delimiters are non-empty, ASCII, at least 2 bytes, and distinct for starts.
    pub fn validate(): ([]const u8)? {
        if (_.blockStart.len < 2 or _.blockEnd.len < 2) {
            return "block delimiters must be at least 2 characters";
        }
        if (_.exprStart.len < 2 or _.exprEnd.len < 2) {
            return "expression delimiters must be at least 2 characters";
        }
        if (_.commentStart.len < 2 or _.commentEnd.len < 2) {
            return "comment delimiters must be at least 2 characters";
        }
        if (std.mem.eql(u8, _.blockStart, _.exprStart)
            or std.mem.eql(u8, _.blockStart, _.commentStart)
            or std.mem.eql(u8, _.exprStart, _.commentStart))
        {
            return "opening delimiters must be distinct";
        }
        return null;
    }

    /// Check if `src[pos..]` starts with `blockStart`.
    pub fn matchesBlockStart(src: []const u8, pos: usize): bool {
        return startsWithAt(src, pos, _.blockStart);
    }

    /// Check if `src[pos..]` starts with `exprStart`.
    pub fn matchesExprStart(src: []const u8, pos: usize): bool {
        return startsWithAt(src, pos, _.exprStart);
    }

    /// Check if `src[pos..]` starts with `commentStart`.
    pub fn matchesCommentStart(src: []const u8, pos: usize): bool {
        return startsWithAt(src, pos, _.commentStart);
    }
}

/// Builder for custom `Syntax` definitions (mirrors `askama_parser::SyntaxBuilder`).
pub struct SyntaxBuilder {
    pub name: []const u8,
    pub blockStart: ([]const u8)?,
    pub blockEnd: ([]const u8)?,
    pub exprStart: ([]const u8)?,
    pub exprEnd: ([]const u8)?,
    pub commentStart: ([]const u8)?,
    pub commentEnd: ([]const u8)?,

    pub static fn init(name: []const u8): SyntaxBuilder {
        return SyntaxBuilder {
            name: name,
            blockStart: null,
            blockEnd: null,
            exprStart: null,
            exprEnd: null,
            commentStart: null,
            commentEnd: null,
        };
    }

    pub fn build(): Syntax? {
        const def = Syntax.defaultSyntax();
        const syn = Syntax {
            blockStart: _.blockStart orelse def.blockStart,
            blockEnd: _.blockEnd orelse def.blockEnd,
            exprStart: _.exprStart orelse def.exprStart,
            exprEnd: _.exprEnd orelse def.exprEnd,
            commentStart: _.commentStart orelse def.commentStart,
            commentEnd: _.commentEnd orelse def.commentEnd,
        };
        if (syn.validate() != null) return null;
        return syn;
    }
}

// ============================================================================
// ASCII, identifier, whitespace & path utilities
// ============================================================================

/// Returns true if `src[pos..]` begins with `needle`.
pub fn startsWithAt(src: []const u8, pos: usize, needle: []const u8): bool {
    if (pos + needle.len > src.len) return false;
    return std.mem.eql(u8, src[pos..pos + needle.len], needle);
}

/// Returns true if `b` is ASCII whitespace (` `, `\t`, `\r`, `\n`, `\x0C`).
pub fn isAsciiWhitespace(b: u8): bool {
    return b == ' ' or b == '\t' or b == '\r' or b == '\n' or b == 0x0C;
}

/// Returns true if `b` can start an ASCII identifier (`a-z`, `A-Z`, `_`, or non-ASCII UTF-8 lead).
pub fn isIdentStart(b: u8): bool {
    return (b >= 'a' and b <= 'z') or (b >= 'A' and b <= 'Z') or b == '_' or b >= 0x80;
}

/// Returns true if `b` can continue an identifier (`a-z`, `A-Z`, `0-9`, `_`, or non-ASCII UTF-8).
pub fn isIdentContinue(b: u8): bool {
    return isIdentStart(b) or (b >= '0' and b <= '9');
}

/// Returns true if `b` is an ASCII decimal digit.
pub fn isAsciiDigit(b: u8): bool {
    return b >= '0' and b <= '9';
}

/// Returns true if `b` is an ASCII hexadecimal digit.
pub fn isAsciiHexDigit(b: u8): bool {
    return (b >= '0' and b <= '9') or (b >= 'a' and b <= 'f') or (b >= 'A' and b <= 'F');
}

/// Skip ASCII whitespace starting at `pos`, returning the new index.
pub fn skipWhitespace(src: []const u8, pos: usize): usize {
    let i = pos;
    while (i < src.len and isAsciiWhitespace(src[i])) {
        i += 1;
    }
    return i;
}

/// Returns true if `ident` is a reserved Rust keyword (mirrors `askama_parser::is_rust_keyword`).
pub fn isRustKeyword(ident: []const u8): bool {
    const keywords: [53][]const u8 = [
        "as", "async", "await", "break", "const", "continue", "crate", "dyn",
        "else", "enum", "extern", "false", "fn", "for", "if", "impl", "in",
        "let", "loop", "match", "mod", "move", "mut", "pub", "ref", "return",
        "self", "Self", "static", "struct", "super", "trait", "true", "type",
        "unsafe", "use", "where", "while", "abstract", "become", "box", "do",
        "final", "macro", "override", "priv", "try", "typeof", "unsized",
        "virtual", "yield", "gen", "macro_rules",
    ];
    let i: usize = 0;
    while (i < keywords.len) {
        if (std.mem.eql(u8, ident, keywords[i])) return true;
        i += 1;
    }
    return false;
}

/// Strip common leading path components between `base` and `path` (mirrors `askama_parser::strip_common`).
pub fn stripCommonPath(base: []const u8, target: []const u8): []const u8 {
    let i: usize = 0;
    let lastSlash: usize = 0;
    const minLen = if (base.len < target.len) base.len else target.len;
    while (i < minLen and base[i] == target[i]) {
        if (base[i] == '/') {
            lastSlash = i + 1;
        }
        i += 1;
    }
    if (i == base.len and i < target.len and target[i] == '/') {
        return target[i + 1..];
    }
    return target[lastSlash..];
}

/// Trim leading ASCII whitespace from `s`.
pub fn trimLeadingWs(s: []const u8): []const u8 {
    let i: usize = 0;
    while (i < s.len and isAsciiWhitespace(s[i])) {
        i += 1;
    }
    return s[i..];
}

/// Trim trailing ASCII whitespace from `s`.
pub fn trimTrailingWs(s: []const u8): []const u8 {
    let end = s.len;
    while (end > 0 and isAsciiWhitespace(s[end - 1])) {
        end -= 1;
    }
    return s[0..end];
}

/// Trim both leading and trailing ASCII whitespace from `s`.
pub fn trimWs(s: []const u8): []const u8 {
    return trimTrailingWs(trimLeadingWs(s));
}
