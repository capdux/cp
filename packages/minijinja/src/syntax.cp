// Template syntax configuration, custom delimiters, and whitespace control for MiniJinja.
// Ported from `minijinja@3.1.0/src/syntax.rs`.

const std = @import("std");
import { bytesEq } from "cap:bin";
import { isSpace } from "cap:ascii";
import { MjError, ErrorKind, Result } from "./error.cp";

/// Controls how whitespace around template tags and trailing newlines are handled.
pub struct WhitespaceConfig {
    /// If `true`, a single trailing newline at the end of a template is preserved
    /// rather than stripped (default `false`, matching Jinja2).
    keep_trailing_newline: bool = false,
    /// If `true`, leading spaces/tabs before a block tag on a line are stripped.
    lstrip_blocks: bool = false,
    /// If `true`, the first newline immediately after a block tag is removed.
    trim_blocks: bool = false,

    /// Returns the default Jinja2/MiniJinja whitespace configuration.
    pub static fn default(): WhitespaceConfig {
        return WhitespaceConfig{
            keep_trailing_newline: false,
            lstrip_blocks: false,
            trim_blocks: false,
        };
    }

    /// Returns a configuration with `trim_blocks` and `lstrip_blocks` both enabled.
    pub static fn compact(): WhitespaceConfig {
        return WhitespaceConfig{
            keep_trailing_newline: false,
            lstrip_blocks: true,
            trim_blocks: true,
        };
    }

    /// Checks equality between two whitespace configs.
    pub fn eql(other: WhitespaceConfig): bool {
        return _.keep_trailing_newline == other.keep_trailing_newline &&
            _.lstrip_blocks == other.lstrip_blocks &&
            _.trim_blocks == other.trim_blocks;
    }
}

/// Whitespace trimming modifier attached to an opening or closing delimiter (`-` or `+`).
pub enum Whitespace {
    /// Default whitespace handling (respects `trim_blocks` / `lstrip_blocks`).
    Default,
    /// Explicitly preserve whitespace (`+` modifier, e.g. `{%+` or `+%}`).
    Preserve,
    /// Explicitly strip whitespace (`-` modifier, e.g. `{%-` or `-%}`).
    Remove,

    /// Parses an optional whitespace modifier byte (`'-'` or `'+'`).
    pub static fn fromByte(b: u8): Whitespace? {
        if (b == '-') return Whitespace.Remove;
        if (b == '+') return Whitespace.Preserve;
        return null;
    }

    /// Returns the marker character for this modifier, or `null` for `Default`.
    pub fn toByte(): u8? {
        switch (_) {
            .Default => return null,
            .Preserve => return '+',
            .Remove => return '-',
        }
    }
}

/// Identifies which kind of opening delimiter was matched in template data.
pub enum DelimiterKind {
    BlockStart,
    VariableStart,
    CommentStart,
    LineStatement,
    LineComment,
}

/// Result of scanning for the next delimiter in template text.
pub struct DelimiterMatch {
    kind: DelimiterKind = DelimiterKind.VariableStart,
    offset: usize = 0,
    len: usize = 0,
    /// Byte offset of the start of the line when `lstrip_blocks` or line statements apply.
    line_start: usize = 0,
}

/// Configures the delimiters used by the MiniJinja lexer.
/// Mirrors `minijinja::syntax::SyntaxConfig`.
pub struct SyntaxConfig {
    block_start: []const u8 = "{%",
    block_end: []const u8 = "%}",
    variable_start: []const u8 = "{{",
    variable_end: []const u8 = "}}",
    comment_start: []const u8 = "{#",
    comment_end: []const u8 = "#}",
    line_statement_prefix: ([]const u8)? = null,
    line_comment_prefix: ([]const u8)? = null,
    owned: bool = false,

    /// Returns the default Jinja2 syntax configuration (`{{ }}`, `{% %}`, `{# #}`).
    pub static fn default(): SyntaxConfig {
        return SyntaxConfig{
            block_start: "{%",
            block_end: "%}",
            variable_start: "{{",
            variable_end: "}}",
            comment_start: "{#",
            comment_end: "#}",
            line_statement_prefix: null,
            line_comment_prefix: null,
            owned: false,
        };
    }

    /// Returns a `SyntaxConfigBuilder` initialized with default delimiters.
    pub static fn builder(): SyntaxConfigBuilder {
        return SyntaxConfigBuilder.new();
    }

    /// Returns the block delimiter pair `[start, end]`.
    pub fn blockDelimiters(): [2][]const u8 {
        return [_.block_start, _.block_end];
    }

    /// Returns the variable delimiter pair `[start, end]`.
    pub fn variableDelimiters(): [2][]const u8 {
        return [_.variable_start, _.variable_end];
    }

    /// Returns the comment delimiter pair `[start, end]`.
    pub fn commentDelimiters(): [2][]const u8 {
        return [_.comment_start, _.comment_end];
    }

    /// Returns the optional line statement prefix (e.g. `"#"`).
    pub fn lineStatementPrefix(): ([]const u8)? {
        return _.line_statement_prefix;
    }

    /// Returns the optional line comment prefix (e.g. `"##"`).
    pub fn lineCommentPrefix(): ([]const u8)? {
        return _.line_comment_prefix;
    }

    /// Returns `true` if this syntax config uses the standard Jinja2 delimiters and no line prefixes.
    pub fn isDefault(): bool {
        return bytesEq(_.block_start, "{%") &&
            bytesEq(_.block_end, "%}") &&
            bytesEq(_.variable_start, "{{") &&
            bytesEq(_.variable_end, "}}") &&
            bytesEq(_.comment_start, "{#") &&
            bytesEq(_.comment_end, "#}") &&
            _.line_statement_prefix == null &&
            _.line_comment_prefix == null;
    }

    /// Validates that all delimiters are non-empty, contain no whitespace, and do not conflict.
    pub fn validate(): MjError? {
        if (!isValidDelimiter(_.block_start)) {
            return MjError.new(ErrorKind.InvalidDelimiter, "block_start delimiter cannot be empty or contain whitespace");
        }
        if (!isValidDelimiter(_.block_end)) {
            return MjError.new(ErrorKind.InvalidDelimiter, "block_end delimiter cannot be empty or contain whitespace");
        }
        if (!isValidDelimiter(_.variable_start)) {
            return MjError.new(ErrorKind.InvalidDelimiter, "variable_start delimiter cannot be empty or contain whitespace");
        }
        if (!isValidDelimiter(_.variable_end)) {
            return MjError.new(ErrorKind.InvalidDelimiter, "variable_end delimiter cannot be empty or contain whitespace");
        }
        if (!isValidDelimiter(_.comment_start)) {
            return MjError.new(ErrorKind.InvalidDelimiter, "comment_start delimiter cannot be empty or contain whitespace");
        }
        if (!isValidDelimiter(_.comment_end)) {
            return MjError.new(ErrorKind.InvalidDelimiter, "comment_end delimiter cannot be empty or contain whitespace");
        }
        if (bytesEq(_.block_start, _.variable_start) ||
            bytesEq(_.block_start, _.comment_start) ||
            bytesEq(_.variable_start, _.comment_start))
        {
            return MjError.new(ErrorKind.InvalidDelimiter, "opening delimiters must be distinct");
        }
        if (lsp := _.line_statement_prefix) {
            if (!isValidDelimiter(lsp)) {
                return MjError.new(ErrorKind.InvalidDelimiter, "line_statement_prefix cannot be empty or contain whitespace");
            }
            if (lcp := _.line_comment_prefix) {
                if (bytesEq(lsp, lcp)) {
                    return MjError.new(ErrorKind.InvalidDelimiter, "line_statement_prefix and line_comment_prefix must differ");
                }
            }
        }
        if (lcp := _.line_comment_prefix) {
            if (!isValidDelimiter(lcp)) {
                return MjError.new(ErrorKind.InvalidDelimiter, "line_comment_prefix cannot be empty or contain whitespace");
            }
        }
        return null;
    }

    /// Checks whether `input[pos..]` starts with `block_start`.
    pub fn matchesBlockStart(input: []const u8, pos: usize): bool {
        return startsWithAt(input, pos, _.block_start);
    }

    /// Checks whether `input[pos..]` starts with `block_end`.
    pub fn matchesBlockEnd(input: []const u8, pos: usize): bool {
        return startsWithAt(input, pos, _.block_end);
    }

    /// Checks whether `input[pos..]` starts with `variable_start`.
    pub fn matchesVariableStart(input: []const u8, pos: usize): bool {
        return startsWithAt(input, pos, _.variable_start);
    }

    /// Checks whether `input[pos..]` starts with `variable_end`.
    pub fn matchesVariableEnd(input: []const u8, pos: usize): bool {
        return startsWithAt(input, pos, _.variable_end);
    }

    /// Checks whether `input[pos..]` starts with `comment_start`.
    pub fn matchesCommentStart(input: []const u8, pos: usize): bool {
        return startsWithAt(input, pos, _.comment_start);
    }

    /// Checks whether `input[pos..]` starts with `comment_end`.
    pub fn matchesCommentEnd(input: []const u8, pos: usize): bool {
        return startsWithAt(input, pos, _.comment_end);
    }

    /// Scans `input` starting at `start_pos` for the earliest opening delimiter
    /// (block, variable, comment, line statement, or line comment).
    /// Prefers longer matches when two delimiters share a prefix at the same offset.
    pub fn findNextStart(input: []const u8, start_pos: usize, at_line_start: bool): DelimiterMatch? {
        let i = start_pos;
        let line_start_flag = at_line_start;
        let cur_line_start = start_pos;

        while (i < input.len) {
            // Check line statement / line comment prefixes when at line start (ignoring leading spaces/tabs)
            if (line_start_flag && (_.line_statement_prefix != null || _.line_comment_prefix != null)) {
                let ws = i;
                while (ws < input.len && (input[ws] == ' ' || input[ws] == '\t')) : (ws += 1) {}
                // Line comment prefix takes precedence if longer than line statement prefix
                let matched_lc = false;
                let lc_len: usize = 0;
                if (lcp := _.line_comment_prefix) {
                    if (startsWithAt(input, ws, lcp)) {
                        matched_lc = true;
                        lc_len = lcp.len;
                    }
                }
                let matched_ls = false;
                let ls_len: usize = 0;
                if (lsp := _.line_statement_prefix) {
                    if (startsWithAt(input, ws, lsp)) {
                        matched_ls = true;
                        ls_len = lsp.len;
                    }
                }
                if (matched_lc && (!matched_ls || lc_len >= ls_len)) {
                    return DelimiterMatch{
                        kind: DelimiterKind.LineComment,
                        offset: ws,
                        len: lc_len,
                        line_start: cur_line_start,
                    };
                }
                if (matched_ls) {
                    return DelimiterMatch{
                        kind: DelimiterKind.LineStatement,
                        offset: ws,
                        len: ls_len,
                        line_start: cur_line_start,
                    };
                }
                line_start_flag = false;
            }

            // Check inline line comment prefix anywhere on line (if configured)
            let best_kind: DelimiterKind? = null;
            let best_len: usize = 0;

            if (startsWithAt(input, i, _.block_start) && _.block_start.len > best_len) {
                best_kind = DelimiterKind.BlockStart;
                best_len = _.block_start.len;
            }
            if (startsWithAt(input, i, _.variable_start) && _.variable_start.len > best_len) {
                best_kind = DelimiterKind.VariableStart;
                best_len = _.variable_start.len;
            }
            if (startsWithAt(input, i, _.comment_start) && _.comment_start.len > best_len) {
                best_kind = DelimiterKind.CommentStart;
                best_len = _.comment_start.len;
            }
            if (lcp := _.line_comment_prefix) {
                if (startsWithAt(input, i, lcp) && lcp.len > best_len) {
                    best_kind = DelimiterKind.LineComment;
                    best_len = lcp.len;
                }
            }

            if (k := best_kind) {
                return DelimiterMatch{
                    kind: k,
                    offset: i,
                    len: best_len,
                    line_start: cur_line_start,
                };
            }

            if (input[i] == '\n') {
                line_start_flag = true;
                cur_line_start = i + 1;
            }
            i += 1;
        }
        return null;
    }

    /// Deep-clones this `SyntaxConfig` with owned copies of all delimiter slices.
    pub fn clone(alloc: std.mem.Allocator): SyntaxConfig! {
        let out = SyntaxConfig{
            block_start: unsafe { alloc.dupe(u8, _.block_start) }?,
            block_end: unsafe { alloc.dupe(u8, _.block_end) }?,
            variable_start: unsafe { alloc.dupe(u8, _.variable_start) }?,
            variable_end: unsafe { alloc.dupe(u8, _.variable_end) }?,
            comment_start: unsafe { alloc.dupe(u8, _.comment_start) }?,
            comment_end: unsafe { alloc.dupe(u8, _.comment_end) }?,
            line_statement_prefix: null,
            line_comment_prefix: null,
            owned: true,
        };
        if (lsp := _.line_statement_prefix) {
            out.line_statement_prefix = unsafe { alloc.dupe(u8, lsp) }?;
        }
        if (lcp := _.line_comment_prefix) {
            out.line_comment_prefix = unsafe { alloc.dupe(u8, lcp) }?;
        }
        return out;
    }

    /// Frees heap-owned delimiter strings if `owned == true`.
    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (!_.owned) return;
        unsafe { alloc.free(_.block_start); }
        unsafe { alloc.free(_.block_end); }
        unsafe { alloc.free(_.variable_start); }
        unsafe { alloc.free(_.variable_end); }
        unsafe { alloc.free(_.comment_start); }
        unsafe { alloc.free(_.comment_end); }
        if (lsp := _.line_statement_prefix) {
            unsafe { alloc.free(lsp); }
        }
        if (lcp := _.line_comment_prefix) {
            unsafe { alloc.free(lcp); }
        }
        _.owned = false;
    }

    /// Checks equality between two syntax configurations.
    pub fn eql(other: SyntaxConfig): bool {
        if (!bytesEq(_.block_start, other.block_start)) return false;
        if (!bytesEq(_.block_end, other.block_end)) return false;
        if (!bytesEq(_.variable_start, other.variable_start)) return false;
        if (!bytesEq(_.variable_end, other.variable_end)) return false;
        if (!bytesEq(_.comment_start, other.comment_start)) return false;
        if (!bytesEq(_.comment_end, other.comment_end)) return false;
        if (!optStrEq(_.line_statement_prefix, other.line_statement_prefix)) return false;
        if (!optStrEq(_.line_comment_prefix, other.line_comment_prefix)) return false;
        return true;
    }
}

/// Builder for constructing validated custom `SyntaxConfig` instances.
/// Mirrors `minijinja::syntax::SyntaxConfigBuilder`.
pub struct SyntaxConfigBuilder {
    config: SyntaxConfig = SyntaxConfig.default(),

    /// Creates a new `SyntaxConfigBuilder` with default Jinja2 delimiters.
    pub static fn new(): SyntaxConfigBuilder {
        return SyntaxConfigBuilder{ config: SyntaxConfig.default() };
    }

    /// Sets the block delimiters (default `"{%"`, `"%}"`).
    pub fn blockDelimiters(*_, start: []const u8, end: []const u8): *SyntaxConfigBuilder {
        _.config.block_start = start;
        _.config.block_end = end;
        return _;
    }

    /// Sets the variable delimiters (default `"{{"`, `"}}"`).
    pub fn variableDelimiters(*_, start: []const u8, end: []const u8): *SyntaxConfigBuilder {
        _.config.variable_start = start;
        _.config.variable_end = end;
        return _;
    }

    /// Sets the comment delimiters (default `"{#"`, `"#}"`).
    pub fn commentDelimiters(*_, start: []const u8, end: []const u8): *SyntaxConfigBuilder {
        _.config.comment_start = start;
        _.config.comment_end = end;
        return _;
    }

    /// Sets the line statement prefix (e.g. `"#"`).
    pub fn lineStatementPrefix(*_, prefix: []const u8): *SyntaxConfigBuilder {
        _.config.line_statement_prefix = if (prefix.len > 0) prefix else null;
        return _;
    }

    /// Sets the line comment prefix (e.g. `"##"`).
    pub fn lineCommentPrefix(*_, prefix: []const u8): *SyntaxConfigBuilder {
        _.config.line_comment_prefix = if (prefix.len > 0) prefix else null;
        return _;
    }

    /// Validates and builds the `SyntaxConfig`.
    pub fn build(): Result(SyntaxConfig) {
        if (err := _.config.validate()) {
            return Result(SyntaxConfig){ .Err = err };
        }
        return Result(SyntaxConfig){ .Ok = _.config };
    }

    /// Validates and builds an owned `SyntaxConfig` using `alloc`.
    pub fn buildOwned(alloc: std.mem.Allocator): Result(SyntaxConfig) {
        if (err := _.config.validate()) {
            return Result(SyntaxConfig){ .Err = err };
        }
        const cloned = _.config.clone(alloc) catch {
            return Result(SyntaxConfig){ .Err = MjError.new(ErrorKind.InternalError, "out of memory cloning syntax config") };
        };
        return Result(SyntaxConfig){ .Ok = cloned };
    }
}

/// Returns `true` if `delim` is non-empty and contains no ASCII whitespace.
pub fn isValidDelimiter(delim: []const u8): bool {
    if (delim.len == 0) return false;
    let i: usize = 0;
    while (i < delim.len) : (i += 1) {
        if (isSpace(delim[i])) return false;
    }
    return true;
}

/// Returns `true` if `haystack[pos..]` begins with `needle`.
pub fn startsWithAt(haystack: []const u8, pos: usize, needle: []const u8): bool {
    if (needle.len == 0 || pos + needle.len > haystack.len) return false;
    return bytesEq(haystack[pos .. pos + needle.len], needle);
}

/// Checks equality between two optional byte slices.
fn optStrEq(a: ([]const u8)?, b: ([]const u8)?): bool {
    if (av := a) {
        if (bv := b) {
            return bytesEq(av, bv);
        }
        return false;
    }
    return b == null;
}

/// Strips a single trailing `\r\n` or `\n` from `source` when `keep_trailing_newline` is false.
pub fn stripTrailingNewline(source: []const u8, keep_trailing_newline: bool): []const u8 {
    if (keep_trailing_newline || source.len == 0) return source;
    if (source[source.len - 1] == '\n') {
        if (source.len >= 2 && source[source.len - 2] == '\r') {
            return source[0 .. source.len - 2];
        }
        return source[0 .. source.len - 1];
    }
    return source;
}

/// Strips trailing ASCII whitespace from a template data slice (used for `{{-` / `{%-`).
pub fn trimEndWhitespace(s: []const u8): []const u8 {
    let end = s.len;
    while (end > 0 && isSpace(s[end - 1])) : (end -= 1) {}
    return s[0..end];
}

/// Strips leading ASCII whitespace from a template data slice (used for `-}}` / `-%}`).
pub fn trimStartWhitespace(s: []const u8): []const u8 {
    let start: usize = 0;
    while (start < s.len && isSpace(s[start])) : (start += 1) {}
    return s[start..];
}

/// Strips trailing horizontal whitespace (`' '` and `'\t'`) on the last line of `s`
/// if that line contains only horizontal whitespace (used for `lstrip_blocks`).
pub fn lstripBlockLine(s: []const u8): []const u8 {
    let i = s.len;
    while (i > 0 && (s[i - 1] == ' ' || s[i - 1] == '\t')) : (i -= 1) {}
    if (i == 0 || s[i - 1] == '\n') {
        return s[0..i];
    }
    return s;
}

/// Strips a single leading newline (`\r\n` or `\n`) from `s` (used for `trim_blocks`).
pub fn trimSingleLeadingNewline(s: []const u8): []const u8 {
    if (s.len >= 2 && s[0] == '\r' && s[1] == '\n') return s[2..];
    if (s.len >= 1 && s[0] == '\n') return s[1..];
    return s;
}
