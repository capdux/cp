// Built-in `SyntaxConfig` presets for common template dialects (Jinja2, LaTeX, Angular,
// ERB, SQL, Double-Angle, Comment-Safe), plus delimiter migration and template normalization.
// Complements `minijinja@3.1.0/src/syntax.rs`.

const std = @import("std");
import { bytesEq } from "cap:bin";
import { isSpace } from "cap:ascii";
import { MjError, ErrorKind, Result } from "./error.cp";
import { SyntaxConfig, SyntaxConfigBuilder, WhitespaceConfig, startsWithAt } from "./syntax.cp";

/// Named template syntax presets.
pub enum SyntaxPreset {
    /// Standard Jinja2: `{{ }}`, `{% %}`, `{# #}`
    Jinja2,
    /// LaTeX-friendly: `\var{ }`, `\block{ }`, `\comment{ }`
    LaTeX,
    /// Angular/Vue-safe (avoids `{{ }}` conflict): `[[ ]]`, `[% %]`, `[# #]`
    Brackets,
    /// ERB / EJS style: `<%= %>`, `<% %>`, `<%# %>`
    Erb,
    /// Double-angle style: `<< >>`, `<% %>`, `<# #>`
    DoubleAngle,
    /// SQL-safe style with line statements: `{{ }}`, `{% %}`, `{# #}`, line `--%`
    Sql,
    /// Pythonic line-statement Jinja2: `{{ }}`, `{% %}`, `{# #}`, `#` line statements, `##` line comments
    LineStatements,

    /// Builds the `SyntaxConfig` corresponding to this preset.
    pub fn toSyntaxConfig(): SyntaxConfig {
        switch (_) {
            .Jinja2 => return SyntaxConfig.default(),
            .LaTeX => return SyntaxConfig{
                block_start: "\\block{",
                block_end: "}",
                variable_start: "\\var{",
                variable_end: "}",
                comment_start: "\\comment{",
                comment_end: "}",
                line_statement_prefix: null,
                line_comment_prefix: null,
                owned: false,
            },
            .Brackets => return SyntaxConfig{
                block_start: "[%",
                block_end: "%]",
                variable_start: "[[",
                variable_end: "]]",
                comment_start: "[#",
                comment_end: "#]",
                line_statement_prefix: null,
                line_comment_prefix: null,
                owned: false,
            },
            .Erb => return SyntaxConfig{
                block_start: "<%",
                block_end: "%>",
                variable_start: "<%=",
                variable_end: "%>",
                comment_start: "<%#",
                comment_end: "%>",
                line_statement_prefix: null,
                line_comment_prefix: null,
                owned: false,
            },
            .DoubleAngle => return SyntaxConfig{
                block_start: "<%",
                block_end: "%>",
                variable_start: "<<",
                variable_end: ">>",
                comment_start: "<#",
                comment_end: "#>",
                line_statement_prefix: null,
                line_comment_prefix: null,
                owned: false,
            },
            .Sql => return SyntaxConfig{
                block_start: "{%",
                block_end: "%}",
                variable_start: "{{",
                variable_end: "}}",
                comment_start: "{#",
                comment_end: "#}",
                line_statement_prefix: "--%",
                line_comment_prefix: "--#",
                owned: false,
            },
            .LineStatements => return SyntaxConfig{
                block_start: "{%",
                block_end: "%}",
                variable_start: "{{",
                variable_end: "}}",
                comment_start: "{#",
                comment_end: "#}",
                line_statement_prefix: "#",
                line_comment_prefix: "##",
                owned: false,
            },
        }
    }

    /// Parses a preset name string (`"jinja2"`, `"latex"`, `"brackets"`, `"erb"`, `"sql"`, etc.).
    pub static fn fromName(preset_name: []const u8): SyntaxPreset? {
        if (bytesEq(preset_name, "jinja2") || bytesEq(preset_name, "default")) return SyntaxPreset.Jinja2;
        if (bytesEq(preset_name, "latex") || bytesEq(preset_name, "tex")) return SyntaxPreset.LaTeX;
        if (bytesEq(preset_name, "brackets") || bytesEq(preset_name, "angular") || bytesEq(preset_name, "vue")) return SyntaxPreset.Brackets;
        if (bytesEq(preset_name, "erb") || bytesEq(preset_name, "ejs")) return SyntaxPreset.Erb;
        if (bytesEq(preset_name, "angle") || bytesEq(preset_name, "double_angle")) return SyntaxPreset.DoubleAngle;
        if (bytesEq(preset_name, "sql")) return SyntaxPreset.Sql;
        if (bytesEq(preset_name, "line") || bytesEq(preset_name, "line_statements")) return SyntaxPreset.LineStatements;
        return null;
    }
}

/// Converts a template source string from `from_syntax` delimiters to `to_syntax` delimiters.
/// Preserves string literals inside tags so delimiters inside `"..."` or `'...'` are untouched.
pub fn migrateTemplateSyntax(
    alloc: std.mem.Allocator,
    source: []const u8,
    from_syntax: SyntaxConfig,
    to_syntax: SyntaxConfig,
): Result([]u8) {
    if (err := from_syntax.validate()) return Result([]u8){ .Err = err };
    if (err := to_syntax.validate()) return Result([]u8){ .Err = err };

    let out: std.ArrayListUnmanaged(u8) = .empty;
    let pos: usize = 0;

    while (pos < source.len) {
        // Match longest opening delimiter at `pos`
        let open_kind: u8 = 0; // 1=block, 2=var, 3=comment
        let open_len: usize = 0;

        if (startsWithAt(source, pos, from_syntax.block_start) && from_syntax.block_start.len > open_len) {
            open_kind = 1;
            open_len = from_syntax.block_start.len;
        }
        if (startsWithAt(source, pos, from_syntax.variable_start) && from_syntax.variable_start.len > open_len) {
            open_kind = 2;
            open_len = from_syntax.variable_start.len;
        }
        if (startsWithAt(source, pos, from_syntax.comment_start) && from_syntax.comment_start.len > open_len) {
            open_kind = 3;
            open_len = from_syntax.comment_start.len;
        }

        if (open_kind == 0) {
            out.append(alloc, source[pos]) catch {
                out.deinit(alloc);
                return Result([]u8){ .Err = MjError.new(ErrorKind.InternalError, "out of memory") };
            };
            pos += 1;
            continue;
        }

        const new_open = if (open_kind == 1) to_syntax.block_start
            else if (open_kind == 2) to_syntax.variable_start
            else to_syntax.comment_start;
        const old_close = if (open_kind == 1) from_syntax.block_end
            else if (open_kind == 2) from_syntax.variable_end
            else from_syntax.comment_end;
        const new_close = if (open_kind == 1) to_syntax.block_end
            else if (open_kind == 2) to_syntax.variable_end
            else to_syntax.comment_end;

        out.appendSlice(alloc, new_open) catch {
            out.deinit(alloc);
            return Result([]u8){ .Err = MjError.new(ErrorKind.InternalError, "out of memory") };
        };
        pos += open_len;

        // Copy body until matching `old_close`, respecting string literals in code tags
        let in_quote: u8 = 0;
        let closed = false;
        while (pos < source.len) {
            if (in_quote != 0) {
                const c = source[pos];
                out.append(alloc, c) catch {
                    out.deinit(alloc);
                    return Result([]u8){ .Err = MjError.new(ErrorKind.InternalError, "out of memory") };
                };
                pos += 1;
                if (c == '\\' && pos < source.len) {
                    out.append(alloc, source[pos]) catch {
                        out.deinit(alloc);
                        return Result([]u8){ .Err = MjError.new(ErrorKind.InternalError, "out of memory") };
                    };
                    pos += 1;
                } else if (c == in_quote) {
                    in_quote = 0;
                }
                continue;
            }
            if (startsWithAt(source, pos, old_close)) {
                out.appendSlice(alloc, new_close) catch {
                    out.deinit(alloc);
                    return Result([]u8){ .Err = MjError.new(ErrorKind.InternalError, "out of memory") };
                };
                pos += old_close.len;
                closed = true;
                break;
            }
            const c = source[pos];
            if (open_kind != 3 && (c == '"' || c == '\'')) {
                in_quote = c;
            }
            out.append(alloc, c) catch {
                out.deinit(alloc);
                return Result([]u8){ .Err = MjError.new(ErrorKind.InternalError, "out of memory") };
            };
            pos += 1;
        }
        if (!closed) {
            out.deinit(alloc);
            return Result([]u8){ .Err = MjError.new(ErrorKind.SyntaxError, "unclosed tag during syntax migration") };
        }
    }

    const owned = out.toOwnedSlice(alloc) catch {
        out.deinit(alloc);
        return Result([]u8){ .Err = MjError.new(ErrorKind.InternalError, "out of memory") };
    };
    return Result([]u8){ .Ok = owned };
}

/// Normalizes line endings (`\r\n` -> `\n`) and optionally strips trailing horizontal whitespace per line.
pub fn normalizeTemplateWhitespace(
    alloc: std.mem.Allocator,
    source: []const u8,
    strip_trailing_spaces: bool,
): ([]u8)! {
    let out: std.ArrayListUnmanaged(u8) = .empty;
    errdefer out.deinit(alloc);

    let pos: usize = 0;
    while (pos < source.len) {
        let end = pos;
        while (end < source.len && source[end] != '\n') : (end += 1) {}
        let content_end = end;
        if (content_end > pos && source[content_end - 1] == '\r') {
            content_end -= 1;
        }
        if (strip_trailing_spaces) {
            while (content_end > pos && (source[content_end - 1] == ' ' || source[content_end - 1] == '\t')) : (content_end -= 1) {}
        }
        out.appendSlice(alloc, source[pos..content_end])?;
        if (end < source.len && source[end] == '\n') {
            out.append(alloc, '\n')?;
            pos = end + 1;
        } else {
            break;
        }
    }
    return out.toOwnedSlice(alloc);
}

/// Counts occurrences of variable tags, block tags, and comment tags in a raw template string.
pub struct TagCounts {
    variables: usize = 0,
    blocks: usize = 0,
    comments: usize = 0,

    pub static fn scan(source: []const u8, syntax: SyntaxConfig): TagCounts {
        let counts = TagCounts{};
        let pos: usize = 0;
        while (pos < source.len) {
            if (startsWithAt(source, pos, syntax.comment_start)) {
                counts.comments += 1;
                pos += syntax.comment_start.len;
            } else if (startsWithAt(source, pos, syntax.block_start)) {
                counts.blocks += 1;
                pos += syntax.block_start.len;
            } else if (startsWithAt(source, pos, syntax.variable_start)) {
                counts.variables += 1;
                pos += syntax.variable_start.len;
            } else {
                pos += 1;
            }
        }
        return counts;
    }
}
