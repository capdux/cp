// Source: crates.io/toml (https://github.com/toml-rs/toml)
// Streaming TOML token/event utilities: comment extraction, document outline builder, line-ending normalization, and token stats.

const std = @import("std");
import { OwnedBytes, ManagedVec } from "cap:col";
import { TomlSpan, SpanLineCol } from "./spanned.cp";
import { Source, LineIndex } from "./source.cp";
import { VecErrorSink } from "./error.cp";
import { Token, TokenKind, Lexer } from "./lexer.cp";
import { TomlEvent, EventKind, VecEventReceiver, Parser } from "./parser.cp";

/// Compile-time feature gate for streaming TOML token & event utilities.
const FEATURE_TOML_STREAM: bool = true;

/// Extracted `# comment` record with source span and line/column metadata.
@[Copy, Clone, PartialEq, Eq, Debug]
pub struct TomlCommentRecord {
    /// Byte span covering `# ...` (excluding newline).
    pub span: TomlSpan = TomlSpan{},
    /// 1-based line number.
    pub line: usize = 1,
    /// 1-based column number.
    pub column: usize = 1,
    /// Raw comment slice including leading `#`.
    pub raw_text: []const u8 = "",
    /// Comment text with leading `#` and single leading space trimmed.
    pub body_text: []const u8 = "",
    /// `true` if the comment appeared on the same line after a non-whitespace token.
    pub is_inline: bool = false,
}

/// Extracts every `# comment` from `input` into `out` without allocating a full CST.
@cfg(FEATURE_TOML_STREAM)
pub fn extractComments(
    allocator: std.mem.Allocator,
    input: []const u8,
    out: *ManagedVec<TomlCommentRecord>,
): !void {
    let source = Source.new(input);
    let line_index = try LineIndex.build(allocator, input);
    defer line_index.deinit();

    let lex = Lexer.new(source);
    let saw_code_on_line = false;
    while (true) {
        let tok_opt = lex.nextToken();
        if (tok := tok_opt) {
            if (tok.kind == .Newline) {
                saw_code_on_line = false;
            } else if (tok.kind == .Comment) {
                let raw = tok.rawSlice(source);
                let body = raw;
                if (body.len > 0 and body[0] == '#') {
                    body = body[1..body.len];
                }
                if (body.len > 0 and (body[0] == ' ' or body[0] == '\t')) {
                    body = body[1..body.len];
                }
                let lc = line_index.resolve(input, tok.span.start);
                out.push(TomlCommentRecord{
                    span: tok.span.toTomlSpan(),
                    line: lc.line,
                    column: lc.column,
                    raw_text: raw,
                    body_text: body,
                    is_inline: saw_code_on_line,
                }) catch return error.OutOfMemory;
            } else if (tok.kind != .Whitespace) {
                saw_code_on_line = true;
            }
        } else {
            break;
        }
    }
}

/// Strips all `# comments` from `input` while preserving exact key-value lines and string literals.
@cfg(FEATURE_TOML_STREAM)
pub fn stripCommentsFromSource(allocator: std.mem.Allocator, input: []const u8): ![]u8 {
    let source = Source.new(input);
    let lex = Lexer.new(source);
    let out = OwnedBytes.init(allocator);
    errdefer out.deinit();

    let pending_ws: []const u8 = "";
    let line_has_code = false;
    while (true) {
        let tok_opt = lex.nextToken();
        if (tok := tok_opt) {
            if (tok.kind == .Whitespace) {
                pending_ws = tok.rawSlice(source);
            } else if (tok.kind == .Comment) {
                // Drop comment and any immediately preceding horizontal ws
                pending_ws = "";
            } else if (tok.kind == .Newline) {
                if (line_has_code) {
                    out.appendSlice(tok.rawSlice(source)) catch return error.OutOfMemory;
                }
                pending_ws = "";
                line_has_code = false;
            } else {
                if (pending_ws.len > 0) {
                    out.appendSlice(pending_ws) catch return error.OutOfMemory;
                    pending_ws = "";
                }
                out.appendSlice(tok.rawSlice(source)) catch return error.OutOfMemory;
                line_has_code = true;
            }
        } else {
            break;
        }
    }
    return out.toOwnedSlice() catch return error.OutOfMemory;
}

/// Normalizes all line endings in `input` to either LF (`\n`) or CRLF (`\r\n`), leaving string interiors intact.
@cfg(FEATURE_TOML_STREAM)
pub fn normalizeLineEndings(allocator: std.mem.Allocator, input: []const u8, use_crlf: bool): ![]u8 {
    let source = Source.new(input);
    let lex = Lexer.new(source);
    let out = OwnedBytes.init(allocator);
    errdefer out.deinit();

    while (true) {
        let tok_opt = lex.nextToken();
        if (tok := tok_opt) {
            if (tok.kind == .Newline) {
                if (use_crlf) {
                    out.appendSlice("\r\n") catch return error.OutOfMemory;
                } else {
                    out.appendByte('\n') catch return error.OutOfMemory;
                }
            } else {
                out.appendSlice(tok.rawSlice(source)) catch return error.OutOfMemory;
            }
        } else {
            break;
        }
    }
    return out.toOwnedSlice() catch return error.OutOfMemory;
}

/// Outline symbol kind for IDE/LSP document symbol trees (`TomlOutlineItem`).
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum TomlOutlineKind: u8 {
    /// Standard `[table]` section header.
    TableHeader = 0,
    /// Array-of-tables `[[array.of.tables]]` section header.
    ArrayTableHeader = 1,
    /// Top-level or section key-value assignment.
    KeyValue = 2,
}

/// A lightweight document outline entry extracted from the parser event stream.
pub struct TomlOutlineItem {
    /// Symbol kind.
    pub kind: TomlOutlineKind = .KeyValue,
    /// Owned display name (e.g. `"package"`, `"dependencies.serde"`).
    pub name: []u8 = "",
    /// Byte span of the symbol header or key.
    pub span: TomlSpan = TomlSpan{},
    /// 1-based start line.
    pub line: usize = 1,
    /// 1-based start column.
    pub column: usize = 1,

    /// Releases the owned name slice.
    pub fn deinit(*_, allocator: std.mem.Allocator) {
        if (_.name.len > 0) {
            unsafe {
                allocator.free(_.name);
            }
        }
    }
}

/// Extracts an LSP-ready outline of all `[table]`, `[[array]]`, and `key = ...` declarations in `input`.
@cfg(FEATURE_TOML_STREAM)
pub fn buildDocumentOutline(
    allocator: std.mem.Allocator,
    input: []const u8,
    out: *ManagedVec<TomlOutlineItem>,
): !void {
    let source = Source.new(input);
    let line_index = try LineIndex.build(allocator, input);
    defer line_index.deinit();

    let events = VecEventReceiver.init(allocator);
    defer events.deinit();
    let errors = VecErrorSink.init(allocator);
    defer errors.deinit();

    try Parser.parseDocument(allocator, source, &events, &errors);
    let evs = events.items();
    let i: usize = 0;
    let inline_depth: usize = 0;

    while (i < evs.len) {
        let ev = evs[i];
        if (ev.kind == .InlineTableOpen or ev.kind == .ArrayOpen) {
            inline_depth += 1;
            i += 1;
            continue;
        }
        if (ev.kind == .InlineTableClose or ev.kind == .ArrayClose) {
            if (inline_depth > 0) {
                inline_depth -= 1;
            }
            i += 1;
            continue;
        }
        if (inline_depth > 0) {
            i += 1;
            continue;
        }

        if (ev.kind == .StdTableOpen or ev.kind == .ArrayTableOpen) {
            let kind: TomlOutlineKind = if (ev.kind == .ArrayTableOpen) { .ArrayTableHeader } else { .TableHeader };
            let start_pos = ev.span.start;
            let end_pos = ev.span.end;
            let name_buf = OwnedBytes.init(allocator);
            errdefer name_buf.deinit();
            i += 1;
            while (i < evs.len) {
                let cur = evs[i];
                if (cur.kind == .StdTableClose or cur.kind == .ArrayTableClose) {
                    end_pos = cur.span.end;
                    i += 1;
                    break;
                }
                if (cur.kind == .SimpleKey) {
                    if (name_buf.items.len > 0) {
                        name_buf.appendByte('.') catch return error.OutOfMemory;
                    }
                    if (raw := source.getSpan(cur.span)) {
                        name_buf.appendSlice(raw.asStr()) catch return error.OutOfMemory;
                    }
                }
                i += 1;
            }
            let lc = line_index.resolve(input, start_pos);
            let owned = name_buf.toOwnedSlice() catch return error.OutOfMemory;
            out.push(TomlOutlineItem{
                kind: kind,
                name: owned,
                span: TomlSpan.new(start_pos, end_pos),
                line: lc.line,
                column: lc.column,
            }) catch return error.OutOfMemory;
            continue;
        }

        if (ev.kind == .SimpleKey) {
            let start_pos = ev.span.start;
            let end_pos = ev.span.end;
            let name_buf = OwnedBytes.init(allocator);
            errdefer name_buf.deinit();
            while (i < evs.len) {
                let cur = evs[i];
                if (cur.kind == .SimpleKey) {
                    if (name_buf.items.len > 0) {
                        name_buf.appendByte('.') catch return error.OutOfMemory;
                    }
                    if (raw := source.getSpan(cur.span)) {
                        name_buf.appendSlice(raw.asStr()) catch return error.OutOfMemory;
                    }
                    end_pos = cur.span.end;
                    i += 1;
                    continue;
                }
                if (cur.kind == .KeySep or cur.kind == .Whitespace) {
                    i += 1;
                    continue;
                }
                break;
            }
            let lc = line_index.resolve(input, start_pos);
            let owned = name_buf.toOwnedSlice() catch return error.OutOfMemory;
            out.push(TomlOutlineItem{
                kind: .KeyValue,
                name: owned,
                span: TomlSpan.new(start_pos, end_pos),
                line: lc.line,
                column: lc.column,
            }) catch return error.OutOfMemory;
            continue;
        }
        i += 1;
    }
}

/// Token frequency breakdown returned by `collectTokenStats`.
@[Copy, Clone, PartialEq, Eq, Debug]
pub struct TomlTokenStats {
    /// Total tokens lexed.
    pub total_tokens: usize = 0,
    /// Number of comment tokens.
    pub comments: usize = 0,
    /// Number of newline tokens.
    pub newlines: usize = 0,
    /// Number of whitespace tokens.
    pub whitespaces: usize = 0,
    /// Number of quoted string tokens (basic + ml-basic + literal + ml-literal).
    pub strings: usize = 0,
    /// Number of unquoted atom tokens.
    pub atoms: usize = 0,
    /// Number of punctuation tokens (`.`, `=`, `,`, `[`, `]`, `{`, `}`).
    pub punctuation: usize = 0,

    /// Scans `input` and computes lexical token statistics.
    pub static fn analyze(input: []const u8): TomlTokenStats {
        let stats = TomlTokenStats{};
        let lex = Lexer.fromSlice(input);
        while (true) {
            let tok_opt = lex.nextToken();
            if (tok := tok_opt) {
                stats.total_tokens += 1;
                if (tok.kind == .Comment) {
                    stats.comments += 1;
                } else if (tok.kind == .Newline) {
                    stats.newlines += 1;
                } else if (tok.kind == .Whitespace) {
                    stats.whitespaces += 1;
                } else if (tok.kind.isString()) {
                    stats.strings += 1;
                } else if (tok.kind == .Atom) {
                    stats.atoms += 1;
                } else {
                    stats.punctuation += 1;
                }
            } else {
                break;
            }
        }
        return stats;
    }
}
