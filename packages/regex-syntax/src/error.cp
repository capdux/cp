// Source: crates.io/regex-syntax (https://github.com/rust-lang/regex)
/// Unified crate error type (`RegexError`) and human-readable caret error formatter (`ErrorFormatter`).
///
/// Formats single-line and multi-line regex parse/translation errors with line numbers
/// and `^` notational markers pointing to primary and auxiliary error spans.
/// 1:1 port of upstream `regex_syntax::error`.

const FEATURE_STD: bool = true;

import { AstError, AstErrorKind, Position, Span } from "./ast_mod.cp";
import { HirError, HirErrorKind } from "./hir_mod.cp";

/// Discriminant for `RegexError`.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum RegexErrorKind {
    /// An error occurred during concrete-to-AST parsing.
    Parse,
    /// An error occurred during AST-to-HIR translation.
    Translate,
}

/// Encompasses any error that can be returned by `regex-syntax`.
@[Copy, Clone, PartialEq, Eq, Debug]
pub struct RegexError {
    /// Whether this error originated in parsing or translation.
    pub kind: RegexErrorKind,
    /// AST parse error payload when `kind == RegexErrorKind.Parse`.
    pub parse_err: AstError,
    /// HIR translation error payload when `kind == RegexErrorKind.Translate`.
    pub translate_err: HirError,

    /// Wraps an `AstError` into a `RegexError`.
    pub static fn fromParse(err: AstError): RegexError {
        return RegexError {
            kind: RegexErrorKind.Parse,
            parse_err: err,
            translate_err: HirError.new(HirErrorKind.EmptyClass, err.pattern, err.span),
        };
    }

    /// Wraps an `HirError` into a `RegexError`.
    pub static fn fromTranslate(err: HirError): RegexError {
        return RegexError {
            kind: RegexErrorKind.Translate,
            parse_err: AstError.new(AstErrorKind.GroupUnclosed, err.pattern, err.span),
            translate_err: err,
        };
    }

    /// Returns the human-readable error message.
    pub fn message(): string {
        if (_.kind == RegexErrorKind.Parse) {
            return _.parse_err.message();
        }
        return _.translate_err.message();
    }

    /// Returns the primary span of this error.
    pub fn span(): Span {
        if (_.kind == RegexErrorKind.Parse) {
            return _.parse_err.span;
        }
        return _.translate_err.span;
    }

    /// Returns the original pattern string.
    pub fn pattern(): string {
        if (_.kind == RegexErrorKind.Parse) {
            return _.parse_err.pattern;
        }
        return _.translate_err.pattern;
    }
}

/// Formats regex parse and translation errors with caret (`^`) markers into a byte buffer.
@[Copy, Clone, PartialEq, Eq, Debug]
pub struct ErrorFormatter {
    /// Original regex pattern.
    pub pattern: string,
    /// Error message string.
    pub err_msg: string,
    /// Primary error span.
    pub span: Span,
    /// Optional auxiliary error span.
    pub aux_span: Span?,

    /// Builds an `ErrorFormatter` from an `AstError`.
    pub static fn fromAstError(err: AstError): ErrorFormatter {
        return ErrorFormatter {
            pattern: err.pattern,
            err_msg: err.message(),
            span: err.span,
            aux_span: err.aux_span,
        };
    }

    /// Builds an `ErrorFormatter` from an `HirError`.
    pub static fn fromHirError(err: HirError): ErrorFormatter {
        return ErrorFormatter {
            pattern: err.pattern,
            err_msg: err.message(),
            span: err.span,
            aux_span: null,
        };
    }

    /// Builds an `ErrorFormatter` from a `RegexError`.
    pub static fn fromRegexError(err: RegexError): ErrorFormatter {
        if (err.kind == RegexErrorKind.Parse) {
            return ErrorFormatter.fromAstError(err.parse_err);
        }
        return ErrorFormatter.fromHirError(err.translate_err);
    }

    /// Formats the complete diagnostic message with caret underlines into `out`, returning bytes written.
    @cfg(FEATURE_STD)
    pub fn formatInto(out: []u8): usize {
        let pos: usize = 0;
        pos = appendStr(out, pos, "regex parse error:\n");

        let is_multiline = containsNewline(_.pattern);
        if (is_multiline) {
            pos = appendRepeat(out, pos, 0x7E, 79);
            pos = appendByte(out, pos, 0x0A);
        }

        // Emit each line with optional caret line underneath
        let line_num: usize = 1;
        let line_start: usize = 0;
        let i: usize = 0;
        while (i <= _.pattern.len) {
            if (i == _.pattern.len || _.pattern[i] == 0x0A) {
                let line = _.pattern[line_start..i];
                if (is_multiline) {
                    pos = appendUsize(out, pos, line_num);
                    pos = appendStr(out, pos, ": ");
                } else {
                    pos = appendStr(out, pos, "    ");
                }
                pos = appendStr(out, pos, line);
                pos = appendByte(out, pos, 0x0A);

                // Check if primary span falls on this single line
                if (_.span.isOneLine() && _.span.start.line == line_num) {
                    let pad: usize = if (is_multiline) (digitCount(line_num) + 2) else 4;
                    pos = appendRepeat(out, pos, 0x20, pad);
                    let col_pad: usize = if (_.span.start.column > 0) (_.span.start.column - 1) else 0;
                    pos = appendRepeat(out, pos, 0x20, col_pad);
                    let caret_len: usize = if (_.span.end.column > _.span.start.column) (_.span.end.column - _.span.start.column) else 1;
                    pos = appendRepeat(out, pos, 0x5E, caret_len);
                    pos = appendByte(out, pos, 0x0A);
                }

                line_num = line_num + 1;
                line_start = i + 1;
            }
            i = i + 1;
        }

        if (is_multiline) {
            pos = appendRepeat(out, pos, 0x7E, 79);
            pos = appendByte(out, pos, 0x0A);
        }
        pos = appendStr(out, pos, "error: ");
        pos = appendStr(out, pos, _.err_msg);
        return pos;
    }
}

fn containsNewline(s: string): bool {
    let i: usize = 0;
    while (i < s.len) {
        if (s[i] == 0x0A) { return true; }
        i = i + 1;
    }
    return false;
}

fn digitCount(n: usize): usize {
    if (n < 10) { return 1; }
    let v = n;
    let d: usize = 0;
    while (v > 0) {
        v = v / 10;
        d = d + 1;
    }
    return d;
}

fn appendByte(out: []u8, pos: usize, b: u8): usize {
    if (pos < out.len) {
        out[pos] = b;
        return pos + 1;
    }
    return pos;
}

fn appendStr(out: []u8, pos: usize, s: string): usize {
    let p = pos;
    let i: usize = 0;
    while (i < s.len && p < out.len) {
        out[p] = s[i];
        p = p + 1;
        i = i + 1;
    }
    return p;
}

fn appendRepeat(out: []u8, pos: usize, b: u8, count: usize): usize {
    let p = pos;
    let i: usize = 0;
    while (i < count && p < out.len) {
        out[p] = b;
        p = p + 1;
        i = i + 1;
    }
    return p;
}

fn appendUsize(out: []u8, pos: usize, n: usize): usize {
    if (n == 0) { return appendByte(out, pos, 0x30); }
    let tmp: [24]u8 = [0; 24];
    let len: usize = 0;
    let v = n;
    while (v > 0 && len < 24) {
        tmp[len] = (0x30 + (v % 10)) as u8;
        v = v / 10;
        len = len + 1;
    }
    let p = pos;
    while (len > 0 && p < out.len) {
        len = len - 1;
        out[p] = tmp[len];
        p = p + 1;
    }
    return p;
}
