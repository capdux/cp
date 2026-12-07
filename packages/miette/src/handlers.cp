// Non-graphical report handlers: NarratableReportHandler, JSONReportHandler,
// and DebugReportHandler.
// Ported from crates.io/miette@7.6.0 (src/handlers/narratable.rs, json.rs, debug.rs).

const std = @import("std");
import { decodeCodepoint } from "cap:utf8";
import { Severity, SourceSpan, LabeledSpan, MietteSpanContents, charDisplayWidth } from "./protocol.cp";
import { SourceCode } from "./source.cp";
import { MietteDiagnostic } from "./diagnostic.cp";

// ============================================================================
// Internal helper types for NarratableReportHandler
// ============================================================================

struct NarratableLine {
    line_number: usize,
    offset: usize,
    text: []const u8,
    at_end_of_file: bool,
}

enum SpanAttachKind {
    Contained,
    Starts,
    Ends,
}

struct SpanAttach {
    kind: SpanAttachKind,
    col_start: usize,
    col_end: usize,
}

struct MergedContext {
    span: LabeledSpan,
    start_line: usize,
    line_count: usize,
}

/// Returns column at `byte_offset` in `text`, snapping safely if inside a multi-byte char.
fn safeGetColumn(text: []const u8, byte_offset: usize, is_start: bool): usize {
    const limit = if (byte_offset > text.len) text.len else byte_offset;
    let col: usize = 0;
    let pos: usize = 0;
    while (pos < limit) {
        const d = decodeCodepoint(text, pos);
        const step: usize = if (d.len > 0) d.len else 1;
        col += @as(usize, charDisplayWidth(d.codepoint));
        pos += step;
    }
    if (is_start) {
        col += 1;
    }
    return col;
}

fn lineSpanAttach(line: NarratableLine, span: SourceSpan): SpanAttach? {
    const span_off = span.offset();
    const span_end = span.end();
    const line_end = line.offset + line.text.len;

    const start_after = span_off >= line.offset;
    const end_before = line.at_end_of_file || span_end <= line_end;

    if (start_after && end_before) {
        const col_start = safeGetColumn(line.text, span_off - line.offset, true);
        const col_end = if (span.isEmpty()) col_start else safeGetColumn(line.text, span_end - line.offset, false);
        return SpanAttach {
            kind: SpanAttachKind.Contained,
            col_start: col_start,
            col_end: col_end,
        };
    }
    if (start_after && span_off <= line_end) {
        const col_start = safeGetColumn(line.text, span_off - line.offset, true);
        return SpanAttach {
            kind: SpanAttachKind.Starts,
            col_start: col_start,
            col_end: col_start,
        };
    }
    if (end_before && span_end >= line.offset) {
        const col_end = safeGetColumn(line.text, span_end - line.offset, false);
        return SpanAttach {
            kind: SpanAttachKind.Ends,
            col_start: col_end,
            col_end: col_end,
        };
    }
    return null;
}

fn appendUsize(alloc: std.mem.Allocator, out: *std.ArrayList(u8), val: usize): !void {
    let buf: [32]u8 = undefined;
    const s = std.fmt.bufPrint(&buf, "{d}", .{val}) catch return;
    try out.appendSlice(alloc, s);
}

// ============================================================================
// NarratableReportHandler (screen-reader & plain-text renderer)
// ============================================================================

/// Report handler that renders plain text without box-drawing graphics.
/// Optimized for screen readers, braille displays, and non-TTY environments.
pub struct NarratableReportHandler {
    pub context_lines: usize,
    pub include_cause_chain: bool,
    pub footer_text: ([]const u8)?,

    /// Create a new `NarratableReportHandler` with default settings.
    pub static fn new(): NarratableReportHandler {
        return NarratableReportHandler {
            context_lines: 1,
            include_cause_chain: true,
            footer_text: null,
        };
    }

    /// Include the cause chain of the top-level error in the report.
    pub fn withCauseChain(): NarratableReportHandler {
        let res = _.*;
        res.include_cause_chain = true;
        return res;
    }

    /// Omit the cause chain from the report.
    pub fn withoutCauseChain(): NarratableReportHandler {
        let res = _.*;
        res.include_cause_chain = false;
        return res;
    }

    /// Set the footer displayed at the end of the report.
    pub fn withFooter(footer_str: []const u8): NarratableReportHandler {
        let res = _.*;
        res.footer_text = footer_str;
        return res;
    }

    /// Set the number of context lines to show around each error span.
    pub fn withContextLines(lines: usize): NarratableReportHandler {
        let res = _.*;
        res.context_lines = lines;
        return res;
    }

    /// Render a `MietteDiagnostic` into a newly allocated UTF-8 byte slice.
    pub fn renderReport(alloc: std.mem.Allocator, diag: *const MietteDiagnostic): ([]u8)! {
        let out: std.ArrayList(u8) = std.ArrayList(u8).empty;
        errdefer out.deinit(alloc);
        try _.renderReportTo(alloc, &out, diag);
        return out.toOwnedSlice(alloc);
    }

    /// Render a `MietteDiagnostic` by appending into `out`.
    pub fn renderReportTo(
        alloc: std.mem.Allocator,
        out: *std.ArrayList(u8),
        diag: *const MietteDiagnostic,
    ): !void {
        try _.renderHeader(alloc, out, diag);
        if (_.include_cause_chain) {
            try _.renderCauses(alloc, out, diag);
        }
        const src = diag.sourceCode();
        try _.renderSnippets(alloc, out, diag, src);
        try _.renderFooter(alloc, out, diag);
        try _.renderRelated(alloc, out, diag, src);
        if (ftr := _.footer_text) {
            try out.appendSlice(alloc, ftr);
            try out.append(alloc, '\n');
        }
    }

    fn renderHeader(alloc: std.mem.Allocator, out: *std.ArrayList(u8), diag: *const MietteDiagnostic): !void {
        try out.appendSlice(alloc, diag.message());
        try out.append(alloc, '\n');
        const sev_str = diag.effectiveSeverity().asLowerStr();
        try out.appendSlice(alloc, "    Diagnostic severity: ");
        try out.appendSlice(alloc, sev_str);
        try out.append(alloc, '\n');
    }

    fn renderCauses(alloc: std.mem.Allocator, out: *std.ArrayList(u8), diag: *const MietteDiagnostic): !void {
        let chain_it = diag.causes();
        while (entry := chain_it.next()) {
            try out.appendSlice(alloc, "    Caused by: ");
            try out.appendSlice(alloc, entry.message());
            try out.append(alloc, '\n');
        }
    }

    fn renderFooter(alloc: std.mem.Allocator, out: *std.ArrayList(u8), diag: *const MietteDiagnostic): !void {
        if (h := diag.help()) {
            try out.appendSlice(alloc, "diagnostic help: ");
            try out.appendSlice(alloc, h);
            try out.append(alloc, '\n');
        }
        if (c := diag.code()) {
            try out.appendSlice(alloc, "diagnostic code: ");
            try out.appendSlice(alloc, c);
            try out.append(alloc, '\n');
        }
        if (u := diag.url()) {
            try out.appendSlice(alloc, "For more details, see:\n");
            try out.appendSlice(alloc, u);
            try out.append(alloc, '\n');
        }
    }

    fn renderRelated(
        alloc: std.mem.Allocator,
        out: *std.ArrayList(u8),
        diag: *const MietteDiagnostic,
        parent_src: SourceCode?,
    ): !void {
        const rels = diag.related();
        if (rels.len == 0) return;
        try out.append(alloc, '\n');
        for (i of 0..rels.len) {
            const rel = &rels[i];
            try out.appendSlice(alloc, rel.effectiveSeverity().asTitleStr());
            try out.appendSlice(alloc, ": ");
            try _.renderHeader(alloc, out, rel);
            try out.append(alloc, '\n');
            try _.renderCauses(alloc, out, rel);
            const src = rel.sourceCode() orelse parent_src;
            try _.renderSnippets(alloc, out, rel, src);
            try _.renderFooter(alloc, out, rel);
            try _.renderRelated(alloc, out, rel, src);
        }
    }

    fn renderSnippets(
        alloc: std.mem.Allocator,
        out: *std.ArrayList(u8),
        diag: *const MietteDiagnostic,
        opt_source: SourceCode?,
    ): !void {
        const source = opt_source orelse return;
        const raw_labels = diag.labels();
        if (raw_labels.len == 0) return;

        // Sort a copy of labels by starting offset.
        let sorted: std.ArrayList(LabeledSpan) = std.ArrayList(LabeledSpan).empty;
        defer sorted.deinit(alloc);
        for (i of 0..raw_labels.len) {
            try sorted.append(alloc, raw_labels[i]);
        }
        sortLabeledSpans(sorted.items);

        // Merge overlapping/adjacent snippet contexts.
        let contexts: std.ArrayList(MergedContext) = std.ArrayList(MergedContext).empty;
        defer contexts.deinit(alloc);

        for (i of 0..sorted.items.len) {
            const right = sorted.items[i];
            const right_conts = source.readSpanWithContext(right.inner(), _.context_lines, _.context_lines) catch continue;
            if (contexts.items.len == 0) {
                try contexts.append(alloc, MergedContext {
                    span: right,
                    start_line: right_conts.line(),
                    line_count: right_conts.lineCount(),
                });
            } else {
                const last_idx = contexts.items.len - 1;
                const left_ctx = contexts.items[last_idx];
                const left = left_ctx.span;
                const left_end = left.end();
                const right_end = right.end();
                if (left_ctx.start_line + left_ctx.line_count >= right_conts.line()) {
                    const new_end = if (right_end >= left_end) right_end else left_end;
                    const new_len = if (new_end >= left.offset()) new_end - left.offset() else left.len();
                    const new_span = LabeledSpan.new(left.label(), left.offset(), new_len);
                    if (new_conts := source.readSpanWithContext(new_span.inner(), _.context_lines, _.context_lines) catch null) {
                        contexts.items[last_idx] = MergedContext {
                            span: new_span,
                            start_line: new_conts.line(),
                            line_count: new_conts.lineCount(),
                        };
                    } else {
                        try contexts.append(alloc, MergedContext {
                            span: right,
                            start_line: right_conts.line(),
                            line_count: right_conts.lineCount(),
                        });
                    }
                } else {
                    try contexts.append(alloc, MergedContext {
                        span: right,
                        start_line: right_conts.line(),
                        line_count: right_conts.lineCount(),
                    });
                }
            }
        }

        for (i of 0..contexts.items.len) {
            try _.renderContext(alloc, out, source, contexts.items[i].span, sorted.items);
        }
    }

    fn renderContext(
        alloc: std.mem.Allocator,
        out: *std.ArrayList(u8),
        source: SourceCode,
        context_span: LabeledSpan,
        labels: []const LabeledSpan,
    ): !void {
        const contents = source.readSpanWithContext(context_span.inner(), _.context_lines, _.context_lines) catch return;
        let lines = try splitNarratableLines(alloc, contents);
        defer lines.deinit(alloc);

        try out.appendSlice(alloc, "Begin snippet");
        if (fname := contents.name()) {
            try out.appendSlice(alloc, " for ");
            try out.appendSlice(alloc, fname);
        }
        try out.appendSlice(alloc, " starting at line ");
        try appendUsize(alloc, out, contents.line() + 1);
        try out.appendSlice(alloc, ", column ");
        try appendUsize(alloc, out, contents.column() + 1);
        try out.appendSlice(alloc, "\n\n");

        for (i of 0..lines.items.len) {
            const line = lines.items[i];
            try out.appendSlice(alloc, "snippet line ");
            try appendUsize(alloc, out, line.line_number);
            try out.appendSlice(alloc, ": ");
            try out.appendSlice(alloc, line.text);
            try out.append(alloc, '\n');

            for (j of 0..labels.len) {
                const lbl = labels[j];
                if (attach := lineSpanAttach(line, lbl.inner())) {
                    switch (attach.kind) {
                        .Contained => {
                            if (attach.col_start == attach.col_end) {
                                try out.appendSlice(alloc, "    label at line ");
                                try appendUsize(alloc, out, line.line_number);
                                try out.appendSlice(alloc, ", column ");
                                try appendUsize(alloc, out, attach.col_start);
                            } else {
                                try out.appendSlice(alloc, "    label at line ");
                                try appendUsize(alloc, out, line.line_number);
                                try out.appendSlice(alloc, ", columns ");
                                try appendUsize(alloc, out, attach.col_start);
                                try out.appendSlice(alloc, " to ");
                                try appendUsize(alloc, out, attach.col_end);
                            }
                        },
                        .Starts => {
                            try out.appendSlice(alloc, "    label starting at line ");
                            try appendUsize(alloc, out, line.line_number);
                            try out.appendSlice(alloc, ", column ");
                            try appendUsize(alloc, out, attach.col_start);
                        },
                        .Ends => {
                            try out.appendSlice(alloc, "    label ending at line ");
                            try appendUsize(alloc, out, line.line_number);
                            try out.appendSlice(alloc, ", column ");
                            try appendUsize(alloc, out, attach.col_end);
                        },
                    }
                    if (text := lbl.label()) {
                        try out.appendSlice(alloc, ": ");
                        try out.appendSlice(alloc, text);
                    }
                    try out.append(alloc, '\n');
                }
            }
        }
    }
}

fn splitNarratableLines(alloc: std.mem.Allocator, contents: MietteSpanContents): std.ArrayList(NarratableLine)! {
    let lines: std.ArrayList(NarratableLine) = std.ArrayList(NarratableLine).empty;
    const data = contents.data();
    let line_num = contents.line() + 1;
    let base_offset = contents.span().offset();
    let pos: usize = 0;

    while (pos < data.len) {
        const line_start = pos;
        while (pos < data.len && data[pos] != '\n' && data[pos] != '\r') {
            pos += 1;
        }
        const text_end = pos;
        if (pos < data.len) {
            if (data[pos] == '\r' && pos + 1 < data.len && data[pos + 1] == '\n') {
                pos += 2;
            } else {
                pos += 1;
            }
        }
        const at_eof = pos >= data.len;
        try lines.append(alloc, NarratableLine {
            line_number: line_num,
            offset: base_offset + line_start,
            text: data[line_start..text_end],
            at_end_of_file: at_eof,
        });
        line_num += 1;
    }
    return lines;
}

fn sortLabeledSpans(items: []LabeledSpan) {
    // Insertion sort (stable, zero allocation, fast for diagnostic label counts).
    let i: usize = 1;
    while (i < items.len) : (i += 1) {
        const key = items[i];
        let j = i;
        while (j > 0 && items[j - 1].offset() > key.offset()) {
            items[j] = items[j - 1];
            j -= 1;
        }
        items[j] = key;
    }
}

// ============================================================================
// JSONReportHandler (machine-readable structured JSON output)
// ============================================================================

/// Escape a UTF-8 string for JSON output (handles quotes, backslashes, and control characters).
pub fn appendJsonEscaped(alloc: std.mem.Allocator, out: *std.ArrayList(u8), input: []const u8): !void {
    const hex_digits: [16]u8 = [
        '0', '1', '2', '3', '4', '5', '6', '7',
        '8', '9', 'a', 'b', 'c', 'd', 'e', 'f',
    ];
    for (i of 0..input.len) {
        const b = input[i];
        switch (b) {
            '\\' => try out.appendSlice(alloc, "\\\\"),
            '"' => try out.appendSlice(alloc, "\\\""),
            '\r' => try out.appendSlice(alloc, "\\r"),
            '\n' => try out.appendSlice(alloc, "\\n"),
            '\t' => try out.appendSlice(alloc, "\\t"),
            0x08 => try out.appendSlice(alloc, "\\b"),
            0x0C => try out.appendSlice(alloc, "\\f"),
            else => {
                if (b < 0x20) {
                    try out.appendSlice(alloc, "\\u00");
                    try out.append(alloc, hex_digits[@as(usize, (b >> 4) & 0x0F)]);
                    try out.append(alloc, hex_digits[@as(usize, b & 0x0F)]);
                } else {
                    try out.append(alloc, b);
                }
            },
        }
    }
}

/// Report handler that renders diagnostics as machine-readable JSON.
/// Ported from `miette::JSONReportHandler`.
pub struct JSONReportHandler {
    pub pretty: bool,

    /// Create a new `JSONReportHandler` (compact JSON matching upstream miette).
    pub static fn new(): JSONReportHandler {
        return JSONReportHandler { pretty: false };
    }

    /// Return a copy configured for indented/pretty JSON output.
    pub fn withPretty(is_pretty: bool): JSONReportHandler {
        let res = _.*;
        res.pretty = is_pretty;
        return res;
    }

    /// Render a `MietteDiagnostic` as a JSON string.
    pub fn renderReport(alloc: std.mem.Allocator, diag: *const MietteDiagnostic): ([]u8)! {
        let out: std.ArrayList(u8) = std.ArrayList(u8).empty;
        errdefer out.deinit(alloc);
        try _.renderReportTo(alloc, &out, diag);
        return out.toOwnedSlice(alloc);
    }

    /// Render a `MietteDiagnostic` as JSON into `out`.
    pub fn renderReportTo(
        alloc: std.mem.Allocator,
        out: *std.ArrayList(u8),
        diag: *const MietteDiagnostic,
    ): !void {
        try _.renderReportInner(alloc, out, diag, null);
    }

    fn renderReportInner(
        alloc: std.mem.Allocator,
        out: *std.ArrayList(u8),
        diag: *const MietteDiagnostic,
        parent_src: SourceCode?,
    ): !void {
        try out.appendSlice(alloc, "{\"message\": \"");
        try appendJsonEscaped(alloc, out, diag.message());
        try out.appendSlice(alloc, "\",");

        if (c := diag.code()) {
            try out.appendSlice(alloc, "\"code\": \"");
            try appendJsonEscaped(alloc, out, c);
            try out.appendSlice(alloc, "\",");
        }

        const sev_str = diag.effectiveSeverity().asLowerStr();
        try out.appendSlice(alloc, "\"severity\": \"");
        try out.appendSlice(alloc, sev_str);
        try out.appendSlice(alloc, "\",");

        // Causes
        try out.appendSlice(alloc, "\"causes\": [");
        let cause_it = diag.causes();
        let add_comma = false;
        while (entry := cause_it.next()) {
            if (add_comma) {
                try out.append(alloc, ',');
            } else {
                add_comma = true;
            }
            try out.append(alloc, '"');
            try appendJsonEscaped(alloc, out, entry.message());
            try out.append(alloc, '"');
        }
        try out.appendSlice(alloc, "],");

        if (u := diag.url()) {
            try out.appendSlice(alloc, "\"url\": \"");
            try appendJsonEscaped(alloc, out, u);
            try out.appendSlice(alloc, "\",");
        }

        if (h := diag.help()) {
            try out.appendSlice(alloc, "\"help\": \"");
            try appendJsonEscaped(alloc, out, h);
            try out.appendSlice(alloc, "\",");
        }

        const src = diag.sourceCode() orelse parent_src;
        if (s := src) {
            try _.renderFilename(alloc, out, diag, s);
        }

        // Labels
        try out.appendSlice(alloc, "\"labels\": [");
        const lbls = diag.labels();
        for (i of 0..lbls.len) {
            if (i > 0) try out.append(alloc, ',');
            const lbl = lbls[i];
            try out.append(alloc, '{');
            if (lbl_name := lbl.label()) {
                try out.appendSlice(alloc, "\"label\": \"");
                try appendJsonEscaped(alloc, out, lbl_name);
                try out.appendSlice(alloc, "\",");
            }
            try out.appendSlice(alloc, "\"span\": {\"offset\": ");
            try appendUsize(alloc, out, lbl.offset());
            try out.appendSlice(alloc, ",\"length\": ");
            try appendUsize(alloc, out, lbl.len());
            try out.appendSlice(alloc, "}}");
        }
        try out.appendSlice(alloc, "],");

        // Related diagnostics
        try out.appendSlice(alloc, "\"related\": [");
        const rels = diag.related();
        for (i of 0..rels.len) {
            if (i > 0) try out.append(alloc, ',');
            try _.renderReportInner(alloc, out, &rels[i], src);
        }
        try out.appendSlice(alloc, "]}");
    }

    fn renderFilename(
        alloc: std.mem.Allocator,
        out: *std.ArrayList(u8),
        diag: *const MietteDiagnostic,
        source: SourceCode,
    ): !void {
        const lbls = diag.labels();
        if (lbls.len > 0) {
            if (conts := source.readSpan(lbls[0].inner(), 0, 0) catch null) {
                const fname = conts.name() orelse "";
                try out.appendSlice(alloc, "\"filename\": \"");
                try appendJsonEscaped(alloc, out, fname);
                try out.appendSlice(alloc, "\",");
                return;
            }
        }
        const fallback_name = source.name() orelse "";
        try out.appendSlice(alloc, "\"filename\": \"");
        try appendJsonEscaped(alloc, out, fallback_name);
        try out.appendSlice(alloc, "\",");
    }
}

// ============================================================================
// DebugReportHandler (Rust-like Debug struct output)
// ============================================================================

/// Report handler that renders a structured debug representation of a `MietteDiagnostic`.
/// Ported from `miette::DebugReportHandler`.
pub struct DebugReportHandler {
    pub include_note: bool,

    /// Create a new `DebugReportHandler`.
    pub static fn new(): DebugReportHandler {
        return DebugReportHandler { include_note: true };
    }

    /// Configure whether to append the trailing fancy-feature note.
    pub fn withNote(show_note: bool): DebugReportHandler {
        let res = _.*;
        res.include_note = show_note;
        return res;
    }

    /// Render a `MietteDiagnostic` into a newly allocated UTF-8 byte slice.
    pub fn renderReport(alloc: std.mem.Allocator, diag: *const MietteDiagnostic): ([]u8)! {
        let out: std.ArrayList(u8) = std.ArrayList(u8).empty;
        errdefer out.deinit(alloc);
        try _.renderReportTo(alloc, &out, diag);
        return out.toOwnedSlice(alloc);
    }

    /// Render a `MietteDiagnostic` in Rust Debug struct style into `out`.
    pub fn renderReportTo(
        alloc: std.mem.Allocator,
        out: *std.ArrayList(u8),
        diag: *const MietteDiagnostic,
    ): !void {
        try out.appendSlice(alloc, "Diagnostic { message: \"");
        try appendJsonEscaped(alloc, out, diag.message());
        try out.append(alloc, '"');

        if (c := diag.code()) {
            try out.appendSlice(alloc, ", code: \"");
            try appendJsonEscaped(alloc, out, c);
            try out.append(alloc, '"');
        }
        if (sev := diag.severity()) {
            try out.appendSlice(alloc, ", severity: \"");
            try out.appendSlice(alloc, sev.asTitleStr());
            try out.append(alloc, '"');
        }
        if (u := diag.url()) {
            try out.appendSlice(alloc, ", url: \"");
            try appendJsonEscaped(alloc, out, u);
            try out.append(alloc, '"');
        }
        if (h := diag.help()) {
            try out.appendSlice(alloc, ", help: \"");
            try appendJsonEscaped(alloc, out, h);
            try out.append(alloc, '"');
        }
        const lbls = diag.labels();
        if (lbls.len > 0) {
            try out.appendSlice(alloc, ", labels: [");
            for (i of 0..lbls.len) {
                if (i > 0) try out.appendSlice(alloc, ", ");
                try out.appendSlice(alloc, "LabeledSpan { label: ");
                if (t := lbls[i].label()) {
                    try out.appendSlice(alloc, "Some(\"");
                    try appendJsonEscaped(alloc, out, t);
                    try out.appendSlice(alloc, "\")");
                } else {
                    try out.appendSlice(alloc, "None");
                }
                try out.appendSlice(alloc, ", span: SourceSpan { offset: ");
                try appendUsize(alloc, out, lbls[i].offset());
                try out.appendSlice(alloc, ", length: ");
                try appendUsize(alloc, out, lbls[i].len());
                try out.appendSlice(alloc, " }, primary: ");
                try out.appendSlice(alloc, if (lbls[i].primary()) "true" else "false");
                try out.appendSlice(alloc, " }");
            }
            try out.append(alloc, ']');
        }
        if (cause := diag.diagnosticSource()) {
            try out.appendSlice(alloc, ", caused by: \"");
            try appendJsonEscaped(alloc, out, cause.message());
            try out.append(alloc, '"');
        }
        try out.appendSlice(alloc, " }\n");
        if (_.include_note) {
            try out.appendSlice(alloc, "NOTE: If you're looking for the fancy error reports, install miette with the `fancy` feature, or write your own and hook it up with miette::set_hook().\n");
        }
    }
}
