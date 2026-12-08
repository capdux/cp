// packages/chumsky/src/diagnostic.cp — Rich Ariadne-style diagnostic renderer & closest-match suggestions
// Complements chumsky::error::Rich with multi-span source snippets, context chains, and fuzzy keyword hints.

const std = @import("std");
import { SimpleSpan, SourceMap, LineColSpan } from "./span.cp";
import { Rich, RichPattern } from "./error.cp";

/// Severity level for rendered diagnostics.
pub enum DiagnosticSeverity {
    Error,
    Warning,
    Note,
    Help,

    fn asStr(): string {
        return switch (_) {
            .Error => "error",
            .Warning => "warning",
            .Note => "note",
            .Help => "help",
        };
    }
}

/// A labelled source highlight span attached to a `DiagnosticReport`.
pub struct DiagnosticLabel {
    span: SimpleSpan,
    message: string,
    is_primary: bool = true,

    static fn primary(span: SimpleSpan, msg: string): DiagnosticLabel {
        return DiagnosticLabel{ span: span, message: msg, is_primary: true };
    }

    static fn secondary(span: SimpleSpan, msg: string): DiagnosticLabel {
        return DiagnosticLabel{ span: span, message: msg, is_primary: false };
    }
}

/// Structured diagnostic report built from one `chumsky::error::Rich` error.
pub struct DiagnosticReport {
    severity: DiagnosticSeverity = .Error,
    code: string = "",
    headline: string = "",
    primary_span: SimpleSpan = SimpleSpan{},
    labels: std.ArrayListUnmanaged(DiagnosticLabel) = .empty,
    notes: std.ArrayListUnmanaged(string) = .empty,
    help: string? = null,

    static fn init(severity: DiagnosticSeverity, headline: string, span: SimpleSpan): DiagnosticReport {
        return DiagnosticReport{
            severity: severity,
            headline: headline,
            primary_span: span,
        };
    }

    /// Construct a `DiagnosticReport` directly from a `chumsky::error::Rich` error.
    static fn fromRich(alloc: std.mem.Allocator, err_val: Rich): DiagnosticReport! {
        let rep = DiagnosticReport{
            severity: .Error,
            code: "E0001",
            headline: "syntax error",
            primary_span: err_val.span,
        };
        errdefer rep.deinit(alloc);
        try rep.labels.append(alloc, DiagnosticLabel.primary(err_val.span, "unexpected token here"));
        const ctxs = err_val.contextItems();
        let i: usize = 0;
        while (i < ctxs.len) : (i += 1) {
            const label_txt = switch (ctxs[i].label) {
                .Label s => s,
                .Token s => s,
                .Identifier s => s,
                else => "context",
            };
            try rep.labels.append(alloc, DiagnosticLabel.secondary(ctxs[i].span, label_txt));
        }
        return rep;
    }

    fn deinit(*_, alloc: std.mem.Allocator) {
        _.labels.deinit(alloc);
        _.notes.deinit(alloc);
    }

    fn withCode(c: string): DiagnosticReport {
        let copy = _.*;
        copy.code = c;
        return copy;
    }

    fn withHelp(h: string): DiagnosticReport {
        let copy = _.*;
        copy.help = h;
        return copy;
    }

    fn addLabel(*_, alloc: std.mem.Allocator, lbl: DiagnosticLabel)! {
        try _.labels.append(alloc, lbl);
    }

    fn addNote(*_, alloc: std.mem.Allocator, note: string)! {
        try _.notes.append(alloc, note);
    }
}

/// Configuration for rendering diagnostics to plain text or ANSI-colored terminal output.
pub struct RenderConfig {
    use_color: bool = false,
    show_line_numbers: bool = true,
    context_lines: usize = 1,
    tab_width: usize = 4,

    static fn plain(): RenderConfig {
        return RenderConfig{ use_color: false };
    }

    static fn colored(): RenderConfig {
        return RenderConfig{ use_color: true };
    }
}

/// Renders `Rich` errors and `DiagnosticReport`s against a `SourceMap`.
pub struct DiagnosticRenderer {
    config: RenderConfig = RenderConfig{},

    static fn init(cfg: RenderConfig): DiagnosticRenderer {
        return DiagnosticRenderer{ config: cfg };
    }

    /// Render a `Rich` error with full source context, caret underlines, and context stack.
    fn renderRich(alloc: std.mem.Allocator, err_val: Rich, source_map: SourceMap): ([]u8)! {
        let out: std.ArrayListUnmanaged(u8) = .empty;
        errdefer out.deinit(alloc);

        const msg = try err_val.format(alloc);
        defer alloc.free(msg);

        const lc = source_map.spanToLineCol(err_val.span);
        if (_.config.use_color) {
            try out.print(alloc, "\x1b[1;31merror\x1b[0m: {s}\n", .{msg});
        } else {
            try out.print(alloc, "error: {s}\n", .{msg});
        }
        try out.print(alloc, "  --> {s}:{d}:{d}\n", .{ source_map.name, lc.start.line, lc.start.col });
        try out.appendSlice(alloc, "   |\n");

        // Optional previous context line
        if (_.config.context_lines > 0 && lc.start.line > 1) {
            if (prev := source_map.lineText(lc.start.line - 1)) {
                try out.print(alloc, "{d: >2} | {s}\n", .{ lc.start.line - 1, prev });
            }
        }

        // Primary offending line
        if (line := source_map.lineText(lc.start.line)) {
            try out.print(alloc, "{d: >2} | {s}\n", .{ lc.start.line, line });
            try out.appendSlice(alloc, "   | ");
            let c: usize = 1;
            while (c < lc.start.col) : (c += 1) {
                try out.append(alloc, ' ');
            }
            const caret_len = if (lc.isSingleLine() && lc.end.col > lc.start.col) lc.end.col - lc.start.col else 1;
            if (_.config.use_color) try out.appendSlice(alloc, "\x1b[1;31m");
            let w: usize = 0;
            while (w < caret_len) : (w += 1) {
                try out.append(alloc, '^');
            }
            if (_.config.use_color) try out.appendSlice(alloc, "\x1b[0m");
            try out.append(alloc, '\n');
        }

        // Context chain notes
        const ctxs = err_val.contextItems();
        let i: usize = 0;
        while (i < ctxs.len) : (i += 1) {
            const clc = source_map.lineCol(ctxs[i].span.start);
            try out.appendSlice(alloc, "   = note: while parsing ");
            try ctxs[i].label.writeTo(alloc, *out);
            try out.print(alloc, " starting at {d}:{d}\n", .{ clc.line, clc.col });
        }

        return out.toOwnedSlice(alloc);
    }

    /// Render a `DiagnosticReport` with all labels, notes, and help lines.
    fn renderReport(alloc: std.mem.Allocator, report: DiagnosticReport, source_map: SourceMap): ([]u8)! {
        let out: std.ArrayListUnmanaged(u8) = .empty;
        errdefer out.deinit(alloc);

        if (report.code.len > 0) {
            try out.print(alloc, "{s}[{s}]: {s}\n", .{ report.severity.asStr(), report.code, report.headline });
        } else {
            try out.print(alloc, "{s}: {s}\n", .{ report.severity.asStr(), report.headline });
        }

        const lc = source_map.spanToLineCol(report.primary_span);
        try out.print(alloc, "  --> {s}:{d}:{d}\n", .{ source_map.name, lc.start.line, lc.start.col });

        let i: usize = 0;
        while (i < report.labels.items.len) : (i += 1) {
            const lbl = report.labels.items[i];
            const llc = source_map.spanToLineCol(lbl.span);
            if (line := source_map.lineText(llc.start.line)) {
                try out.print(alloc, "{d: >2} | {s}\n", .{ llc.start.line, line });
                try out.appendSlice(alloc, "   | ");
                let c: usize = 1;
                while (c < llc.start.col) : (c += 1) {
                    try out.append(alloc, ' ');
                }
                const ch: u8 = if (lbl.is_primary) '^' else '-';
                const width = if (llc.isSingleLine() && llc.end.col > llc.start.col) llc.end.col - llc.start.col else 1;
                let w: usize = 0;
                while (w < width) : (w += 1) {
                    try out.append(alloc, ch);
                }
                if (lbl.message.len > 0) {
                    try out.print(alloc, " {s}", .{lbl.message});
                }
                try out.append(alloc, '\n');
            }
        }

        let ni: usize = 0;
        while (ni < report.notes.items.len) : (ni += 1) {
            try out.print(alloc, "   = note: {s}\n", .{report.notes.items[ni]});
        }
        if (h := report.help) {
            try out.print(alloc, "   = help: {s}\n", .{h});
        }
        return out.toOwnedSlice(alloc);
    }
}

/// Compute Levenshtein edit distance between two short strings (used for "did you mean ...?" hints).
pub fn editDistance(a: string, b: string): usize {
    if (a.len == 0) return b.len;
    if (b.len == 0) return a.len;
    if (a.len > 64 || b.len > 64) {
        return if (a.len > b.len) a.len - b.len else b.len - a.len;
    }
    let prev: [65]usize = [0; 65];
    let curr: [65]usize = [0; 65];
    let j: usize = 0;
    while (j <= b.len) : (j += 1) {
        prev[j] = j;
    }
    let i: usize = 1;
    while (i <= a.len) : (i += 1) {
        curr[0] = i;
        j = 1;
        while (j <= b.len) : (j += 1) {
            const cost: usize = if (a[i - 1] == b[j - 1]) 0 else 1;
            const del_c = prev[j] + 1;
            const ins_c = curr[j - 1] + 1;
            const sub_c = prev[j - 1] + cost;
            let best = if (del_c < ins_c) del_c else ins_c;
            if (sub_c < best) best = sub_c;
            curr[j] = best;
        }
        j = 0;
        while (j <= b.len) : (j += 1) {
            prev[j] = curr[j];
        }
    }
    return prev[b.len];
}

/// Suggest the closest candidate keyword/identifier within `max_dist` edits, or `null`.
pub fn suggestClosest(found: string, candidates: []const string, max_dist: usize): string? {
    let best: string? = null;
    let best_d: usize = max_dist + 1;
    let i: usize = 0;
    while (i < candidates.len) : (i += 1) {
        const d = editDistance(found, candidates[i]);
        if (d < best_d) {
            best_d = d;
            best = candidates[i];
        }
    }
    return best;
}
