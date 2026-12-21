// Source: crates.io/toml (https://github.com/toml-rs/toml)
// LSP intelligence for TOML: semantic tokens, folding ranges, cursor completion context, hover info, and table navigation.

const std = @import("std");
import { ManagedVec } from "cap:col";
import { TomlSpan, SpanLineCol } from "./spanned.cp";
import { Source, LineIndex } from "./source.cp";
import { VecErrorSink } from "./error.cp";
import { Token, TokenKind, Lexer } from "./lexer.cp";
import { TomlEvent, EventKind, VecEventReceiver, Parser } from "./parser.cp";

/// Compile-time feature gate for TOML LSP semantic tokens, folding, and completion context.
const FEATURE_TOML_LSP: bool = true;

/// LSP semantic token type classification for TOML syntax highlighting.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum SemanticTokenKind: u8 {
    /// `[table]` or `[[array.of.tables]]` header key.
    TableHeader = 0,
    /// Regular `key` on the left-hand side of `=`.
    PropertyKey = 1,
    /// Quoted string scalar.
    StringLiteral = 2,
    /// Integer or float scalar.
    NumberLiteral = 3,
    /// Boolean scalar (`true` / `false`).
    BooleanLiteral = 4,
    /// RFC 3339 datetime scalar.
    DatetimeLiteral = 5,
    /// `# comment`.
    Comment = 6,
    /// Punctuation / operator (`=`, `.`, `,`, `[`, `]`, `{`, `}`).
    Operator = 7,
}

/// A single LSP semantic token with 1-based line/column and byte length.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct SemanticToken {
    /// Semantic token classification.
    pub kind: SemanticTokenKind = .Operator,
    /// 1-based line number.
    pub line: usize = 1,
    /// 1-based start column.
    pub column: usize = 1,
    /// Token length in bytes.
    pub length: usize = 0,
    /// Source byte span.
    pub span: TomlSpan = TomlSpan{},
}

/// Encodes all semantic tokens for `input` into `out` using the lossless parser event stream.
@cfg(FEATURE_TOML_LSP)
pub fn computeSemanticTokens(
    allocator: std.mem.Allocator,
    input: []const u8,
    out: *ManagedVec<SemanticToken>,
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
    let in_header = false;
    let i: usize = 0;

    while (i < evs.len) {
        let ev = evs[i];
        if (ev.kind == .StdTableOpen or ev.kind == .ArrayTableOpen) {
            in_header = true;
            try pushSemToken(allocator, input, &line_index, .Operator, ev.span.toTomlSpan(), out);
        } else if (ev.kind == .StdTableClose or ev.kind == .ArrayTableClose) {
            in_header = false;
            try pushSemToken(allocator, input, &line_index, .Operator, ev.span.toTomlSpan(), out);
        } else if (ev.kind == .SimpleKey) {
            let k: SemanticTokenKind = if (in_header) { .TableHeader } else { .PropertyKey };
            try pushSemToken(allocator, input, &line_index, k, ev.span.toTomlSpan(), out);
        } else if (ev.kind == .Comment) {
            try pushSemToken(allocator, input, &line_index, .Comment, ev.span.toTomlSpan(), out);
        } else if (ev.kind == .Scalar) {
            let sk: SemanticTokenKind = classifyScalarSemantic(source, ev);
            try pushSemToken(allocator, input, &line_index, sk, ev.span.toTomlSpan(), out);
        } else if (ev.kind == .KeyValSep or ev.kind == .KeySep or ev.kind == .ValueSep
            or ev.kind == .ArrayOpen or ev.kind == .ArrayClose
            or ev.kind == .InlineTableOpen or ev.kind == .InlineTableClose) {
            try pushSemToken(allocator, input, &line_index, .Operator, ev.span.toTomlSpan(), out);
        }
        i += 1;
    }
}

fn pushSemToken(
    allocator: std.mem.Allocator,
    input: []const u8,
    line_index: *const LineIndex,
    kind: SemanticTokenKind,
    span: TomlSpan,
    out: *ManagedVec<SemanticToken>,
): !void {
    if (span.isEmpty()) {
        return;
    }
    let lc = line_index.resolve(input, span.start);
    out.push(SemanticToken{
        kind: kind,
        line: lc.line,
        column: lc.column,
        length: span.len(),
        span: span,
    }) catch return error.OutOfMemory;
}

fn classifyScalarSemantic(source: Source, ev: TomlEvent): SemanticTokenKind {
    if (ev.encoding != null) {
        return .StringLiteral;
    }
    if (raw := source.getSpan(ev.span)) {
        let s = raw.asStr();
        if (std.mem.eql(u8, s, "true") or std.mem.eql(u8, s, "false")) {
            return .BooleanLiteral;
        }
        let k: usize = 0;
        while (k < s.len) {
            if (s[k] == ':' or (s[k] == '-' and k > 0 and s[k - 1] != 'e' and s[k - 1] != 'E')) {
                return .DatetimeLiteral;
            }
            k += 1;
        }
    }
    return .NumberLiteral;
}

/// Kind of collapsible code region for LSP folding ranges.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum FoldingRangeKind: u8 {
    /// A `[table]` or `[[array.of.tables]]` section.
    TableSection = 0,
    /// A multiline `[ ... ]` array.
    MultilineArray = 1,
    /// A multiline `{ ... }` inline table (TOML 1.1).
    MultilineInlineTable = 2,
    /// A contiguous block of `# comment` lines.
    CommentBlock = 3,
}

/// A 1-based line folding range (`start_line..=end_line`).
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct FoldingRange {
    /// Kind of foldable region.
    pub kind: FoldingRangeKind = .TableSection,
    /// 1-based inclusive start line.
    pub start_line: usize = 1,
    /// 1-based inclusive end line.
    pub end_line: usize = 1,
}

/// Computes all LSP folding ranges (table sections, multiline arrays/inline tables, comment blocks) for `input`.
@cfg(FEATURE_TOML_LSP)
pub fn computeFoldingRanges(
    allocator: std.mem.Allocator,
    input: []const u8,
    out: *ManagedVec<FoldingRange>,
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

    let array_stack = ManagedVec<usize>.init(allocator);
    defer array_stack.deinit();
    let inline_stack = ManagedVec<usize>.init(allocator);
    defer inline_stack.deinit();

    let active_section_start: usize? = null;
    let last_code_line: usize = 1;
    let i: usize = 0;

    while (i < evs.len) {
        let ev = evs[i];
        let lc = line_index.resolve(input, ev.span.start);
        if (!ev.kind.isTrivia()) {
            last_code_line = lc.line;
        }
        if (ev.kind == .StdTableOpen or ev.kind == .ArrayTableOpen) {
            if (prev_start := active_section_start) {
                let end_l = if (lc.line > 1) { lc.line - 1 } else { prev_start };
                if (end_l > prev_start) {
                    out.push(FoldingRange{
                        kind: .TableSection,
                        start_line: prev_start,
                        end_line: end_l,
                    }) catch return error.OutOfMemory;
                }
            }
            active_section_start = lc.line;
        } else if (ev.kind == .ArrayOpen) {
            array_stack.push(lc.line) catch return error.OutOfMemory;
        } else if (ev.kind == .ArrayClose) {
            if (array_stack.items.len > 0) {
                let start_l = array_stack.items[array_stack.items.len - 1];
                * = array_stack.pop();
                if (lc.line > start_l) {
                    out.push(FoldingRange{
                        kind: .MultilineArray,
                        start_line: start_l,
                        end_line: lc.line,
                    }) catch return error.OutOfMemory;
                }
            }
        } else if (ev.kind == .InlineTableOpen) {
            inline_stack.push(lc.line) catch return error.OutOfMemory;
        } else if (ev.kind == .InlineTableClose) {
            if (inline_stack.items.len > 0) {
                let start_l = inline_stack.items[inline_stack.items.len - 1];
                * = inline_stack.pop();
                if (lc.line > start_l) {
                    out.push(FoldingRange{
                        kind: .MultilineInlineTable,
                        start_line: start_l,
                        end_line: lc.line,
                    }) catch return error.OutOfMemory;
                }
            }
        }
        i += 1;
    }

    if (prev_start := active_section_start) {
        if (last_code_line > prev_start) {
            out.push(FoldingRange{
                kind: .TableSection,
                start_line: prev_start,
                end_line: last_code_line,
            }) catch return error.OutOfMemory;
        }
    }
}

/// Cursor completion context classified at a given byte offset.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum CompletionContextKind: u8 {
    /// Cursor is at a top-level or table key position.
    TableKey = 0,
    /// Cursor is inside a `[table]` or `[[array]]` header.
    TableHeader = 1,
    /// Cursor is on the right-hand side of `=` (expecting a value).
    ValuePosition = 2,
    /// Cursor is inside an `[ ... ]` array.
    ArrayItem = 3,
    /// Cursor is inside an `{ ... }` inline table.
    InlineTable = 4,
    /// Cursor is inside a `# comment`.
    Comment = 5,
    /// Cursor is inside a quoted string literal.
    StringLiteral = 6,
}

/// Detailed completion context at a byte offset in a TOML document.
@[Copy, Clone, PartialEq, Eq, Debug]
pub struct CompletionContext {
    /// Syntactic context at the cursor.
    pub kind: CompletionContextKind = .TableKey,
    /// Byte offset queried.
    pub offset: usize = 0,
    /// Token under or immediately preceding the cursor, if any.
    pub token_span: TomlSpan = TomlSpan{},
}

/// Determines the `CompletionContext` at `byte_offset` in `input`.
@cfg(FEATURE_TOML_LSP)
pub fn classifyCompletionContext(input: []const u8, byte_offset: usize): CompletionContext {
    let lex = Lexer.fromSlice(input);
    let ctx = CompletionContext{
        kind: .TableKey,
        offset: byte_offset,
        token_span: TomlSpan.empty(byte_offset),
    };

    let in_header = false;
    let after_equals = false;
    let array_depth: usize = 0;
    let inline_depth: usize = 0;

    while (true) {
        let tok_opt = lex.nextToken();
        if (tok := tok_opt) {
            if (tok.span.start > byte_offset) {
                break;
            }
            if (byte_offset >= tok.span.start and byte_offset <= tok.span.end) {
                ctx.token_span = tok.span.toTomlSpan();
                if (tok.kind == .Comment) {
                    ctx.kind = .Comment;
                    return ctx;
                }
                if (tok.kind.isString() and byte_offset > tok.span.start and byte_offset < tok.span.end) {
                    ctx.kind = .StringLiteral;
                    return ctx;
                }
            }
            if (tok.kind == .Newline) {
                in_header = false;
                if (array_depth == 0 and inline_depth == 0) {
                    after_equals = false;
                }
            } else if (tok.kind == .LeftSquareBracket) {
                if (after_equals or array_depth > 0) {
                    array_depth += 1;
                } else {
                    in_header = true;
                }
            } else if (tok.kind == .RightSquareBracket) {
                if (array_depth > 0) {
                    array_depth -= 1;
                } else {
                    in_header = false;
                }
            } else if (tok.kind == .LeftCurlyBracket) {
                inline_depth += 1;
            } else if (tok.kind == .RightCurlyBracket) {
                if (inline_depth > 0) {
                    inline_depth -= 1;
                }
            } else if (tok.kind == .Equals) {
                after_equals = true;
            }
        } else {
            break;
        }
    }

    if (in_header) {
        ctx.kind = .TableHeader;
    } else if (inline_depth > 0) {
        ctx.kind = .InlineTable;
    } else if (array_depth > 0) {
        ctx.kind = .ArrayItem;
    } else if (after_equals) {
        ctx.kind = .ValuePosition;
    } else {
        ctx.kind = .TableKey;
    }
    return ctx;
}
