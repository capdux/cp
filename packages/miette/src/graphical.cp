// Fancy graphical diagnostic renderer: GraphicalReportHandler, ANSI-aware
// word wrapping, single-line & multi-line span underlines, connector arrows,
// overlapping/nested label layout, gutters, context lines, tab expansion,
// cause chains, and related diagnostics.
// Ported from crates.io/miette@7.6.0 (src/handlers/graphical.rs).

const std = @import("std");
import { decodeCodepoint, isCharBoundary } from "cap:utf8";
import { Severity, SourceSpan, LabeledSpan, MietteSpanContents, charDisplayWidth } from "./protocol.cp";
import { SourceCode } from "./source.cp";
import { MietteDiagnostic, CauseEntryKind } from "./diagnostic.cp";
import { GraphicalTheme, ThemeCharacters, ThemeStyles, Style } from "./theme.cp";
import { Highlighter, HighlighterState } from "./highlighter.cp";

/// Controls how diagnostic URLs are rendered in the header.
pub enum LinkStyle {
    /// Do not render URLs.
    None,
    /// Render clickable OSC-8 terminal hyperlinks (`\x1b]8;;url\x1b\\...`).
    Link,
    /// Render URLs as plain parenthesized text (`code (https://...)`).
    Text,
}

/// Strategy for separating words when wrapping long diagnostic text.
pub enum WordSeparator {
    /// Split words on ASCII whitespace characters (`' '`, `'\t'`).
    AsciiSpace,
    /// Split words on Unicode whitespace and CJK/punctuation boundaries.
    UnicodeBreakProperties,
}

/// Strategy for splitting long words that exceed the wrap width.
pub enum WordSplitter {
    /// Never split words (unless `break_words` forces character-level breaking).
    NoHyphenation,
    /// Allow splitting at existing ASCII hyphens (`-`).
    HyphenSplitter,
}

/// Configuration for ANSI-aware text wrapping and indentation.
pub struct WrapOptions {
    pub width: usize,
    pub initial_indent: []const u8,
    pub subsequent_indent: []const u8,
    pub break_words: bool,
    pub word_separator: WordSeparator,
    pub word_splitter: WordSplitter,

    pub static fn new(width: usize): WrapOptions {
        return WrapOptions {
            width: width,
            initial_indent: "",
            subsequent_indent: "",
            break_words: true,
            word_separator: WordSeparator.AsciiSpace,
            word_splitter: WordSplitter.HyphenSplitter,
        };
    }

    pub fn withInitialIndent(indent: []const u8): WrapOptions {
        let res = _.*;
        res.initial_indent = indent;
        return res;
    }

    pub fn withSubsequentIndent(indent: []const u8): WrapOptions {
        let res = _.*;
        res.subsequent_indent = indent;
        return res;
    }

    pub fn withBreakWords(flag: bool): WrapOptions {
        let res = _.*;
        res.break_words = flag;
        return res;
    }

    pub fn withWordSeparator(sep: WordSeparator): WrapOptions {
        let res = _.*;
        res.word_separator = sep;
        return res;
    }

    pub fn withWordSplitter(splitter: WordSplitter): WrapOptions {
        let res = _.*;
        res.word_splitter = splitter;
        return res;
    }
}

/// Rendering mode for single-line vs multi-line label text.
enum LabelRenderMode {
    SingleLine,
    MultiLineFirst,
    MultiLineRest,
}

/// A single source line inside a rendered snippet window.
struct SourceLine {
    line_number: usize,
    offset: usize,
    length: usize,
    text: []const u8,

    /// True if `span` begins and ends completely within this line.
    fn spanLineOnly(span: FancySpan): bool {
        return span.offset() >= _.offset && span.end() <= _.offset + _.length;
    }

    /// True if `span` should be visible on this line (either in gutter or under text).
    fn spanApplies(span: FancySpan): bool {
        const spanlen: usize = if (span.len() == 0) 1 else span.len();
        const s_off = span.offset();
        const s_end = s_off + spanlen;
        const l_end = _.offset + _.length;
        // Starts on this line
        if (s_off >= _.offset && s_off < l_end) return true;
        // Passes through this line
        if (s_off < _.offset && s_end > l_end) return true;
        // Ends on this line
        if (s_end > _.offset && s_end <= l_end) return true;
        return false;
    }

    /// True if `span` should appear in the multi-line gutter for this line.
    fn spanAppliesGutter(span: FancySpan): bool {
        if (!_.spanApplies(span)) return false;
        const spanlen: usize = if (span.len() == 0) 1 else span.len();
        const s_off = span.offset();
        const s_end = s_off + spanlen;
        const l_end = _.offset + _.length;
        const starts_here = s_off >= _.offset && s_off < l_end;
        const ends_here = s_end > _.offset && s_end <= l_end;
        return !(starts_here && ends_here);
    }

    /// True if `span` is a multi-line span passing straight through this line.
    fn spanFlyby(span: FancySpan): bool {
        return span.offset() < _.offset && span.end() > _.offset + _.length;
    }

    /// True if this line contains the start of `span`.
    fn spanStarts(span: FancySpan): bool {
        return span.offset() >= _.offset;
    }

    /// True if this line contains the end of `span`.
    fn spanEnds(span: FancySpan): bool {
        return span.end() >= _.offset && span.end() <= _.offset + _.length;
    }
}

/// Highlighted label span paired with its assigned theme `Style`.
struct FancySpan {
    raw_label: ([]const u8)?,
    span: SourceSpan,
    style: Style,
    id: usize,

    static fn new(raw_label: ([]const u8)?, span: SourceSpan, style: Style, id: usize): FancySpan {
        return FancySpan {
            raw_label: raw_label,
            span: span,
            style: style,
            id: id,
        };
    }

    fn offset(): usize {
        return _.span.offset();
    }

    fn len(): usize {
        return _.span.len();
    }

    fn end(): usize {
        return _.span.end();
    }

    fn hasLabel(): bool {
        return _.raw_label != null;
    }
}

/// Pair of a single-line highlight index and its visual connector vbar column.
struct VbarOffset {
    hl_idx: usize,
    vbar_col: usize,
}

/// Merged context window for adjacent/overlapping snippet labels.
struct GraphicalContext {
    span: LabeledSpan,
    start_line: usize,
    line_count: usize,
}

/// Fancy graphical report handler displaying diagnostics with box-drawing
/// characters, ANSI/RGB colors, syntax highlighting, single- and multi-line
/// underlines, connector arrows, cause trees, and related diagnostics.
pub struct GraphicalReportHandler {
    pub links: LinkStyle,
    pub termwidth: usize,
    pub theme: GraphicalTheme,
    pub footer: ([]const u8)?,
    pub context_lines: usize,
    pub tab_width_val: usize,
    pub include_cause_chain: bool,
    pub wrap_lines: bool,
    pub break_words: bool,
    pub include_primary_span_start: bool,
    pub word_separator: WordSeparator,
    pub word_splitter: WordSplitter,
    pub highlighter: Highlighter,
    pub link_display_text: ([]const u8)?,
    pub show_related_as_nested: bool,

    /// Create a new `GraphicalReportHandler` with the default `GraphicalTheme`.
    pub static fn new(): GraphicalReportHandler {
        return GraphicalReportHandler {
            links: LinkStyle.Link,
            termwidth: 200,
            theme: GraphicalTheme.defaultTheme(),
            footer: null,
            context_lines: 1,
            tab_width_val: 4,
            include_cause_chain: true,
            wrap_lines: true,
            break_words: true,
            include_primary_span_start: true,
            word_separator: WordSeparator.AsciiSpace,
            word_splitter: WordSplitter.HyphenSplitter,
            highlighter: Highlighter.blank(),
            link_display_text: null,
            show_related_as_nested: false,
        };
    }

    /// Create a new `GraphicalReportHandler` with a custom `GraphicalTheme`.
    pub static fn newThemed(theme_val: GraphicalTheme): GraphicalReportHandler {
        let h = GraphicalReportHandler.new();
        h.theme = theme_val;
        return h;
    }

    /// Set the displayed tab width in spaces (clamped to >= 1).
    pub fn tabWidth(width: usize): GraphicalReportHandler {
        let res = _.*;
        res.tab_width_val = if (width == 0) 1 else width;
        return res;
    }

    /// Enable or disable OSC-8 terminal linkification for diagnostic URLs.
    pub fn withLinks(enable_links: bool): GraphicalReportHandler {
        let res = _.*;
        res.links = if (enable_links) LinkStyle.Link else LinkStyle.Text;
        return res;
    }

    /// Include the cause chain of the top-level error in graphical output.
    pub fn withCauseChain(): GraphicalReportHandler {
        let res = _.*;
        res.include_cause_chain = true;
        return res;
    }

    /// Do not include the cause chain of the top-level error.
    pub fn withoutCauseChain(): GraphicalReportHandler {
        let res = _.*;
        res.include_cause_chain = false;
        return res;
    }

    /// Include line:column of the primary span start in snippet headers.
    pub fn withPrimarySpanStart(): GraphicalReportHandler {
        let res = _.*;
        res.include_primary_span_start = true;
        return res;
    }

    /// Omit line:column of the primary span start in snippet headers.
    pub fn withoutPrimarySpanStart(): GraphicalReportHandler {
        let res = _.*;
        res.include_primary_span_start = false;
        return res;
    }

    /// Control whether `Diagnostic.url()` is included in the rendered header.
    pub fn withUrls(enable_urls: bool): GraphicalReportHandler {
        let res = _.*;
        if (!enable_urls) {
            res.links = LinkStyle.None;
        } else if (res.links == LinkStyle.None) {
            res.links = LinkStyle.Link;
        }
        return res;
    }

    /// Set the `GraphicalTheme`.
    pub fn withTheme(theme_val: GraphicalTheme): GraphicalReportHandler {
        let res = _.*;
        res.theme = theme_val;
        return res;
    }

    /// Set the terminal wrap width in columns.
    pub fn withWidth(width: usize): GraphicalReportHandler {
        let res = _.*;
        res.termwidth = width;
        return res;
    }

    /// Enable or disable line wrapping.
    pub fn withWrapLines(flag: bool): GraphicalReportHandler {
        let res = _.*;
        res.wrap_lines = flag;
        return res;
    }

    /// Enable or disable breaking long words when wrapping.
    pub fn withBreakWords(flag: bool): GraphicalReportHandler {
        let res = _.*;
        res.break_words = flag;
        return res;
    }

    /// Set the word separator used during wrapping.
    pub fn withWordSeparator(sep: WordSeparator): GraphicalReportHandler {
        let res = _.*;
        res.word_separator = sep;
        return res;
    }

    /// Set the word splitter used during wrapping.
    pub fn withWordSplitter(splitter: WordSplitter): GraphicalReportHandler {
        let res = _.*;
        res.word_splitter = splitter;
        return res;
    }

    /// Set a global footer displayed at the bottom of the report.
    pub fn withFooter(footer_str: []const u8): GraphicalReportHandler {
        let res = _.*;
        res.footer = footer_str;
        return res;
    }

    /// Set the number of context lines before and after each highlighted span.
    pub fn withContextLines(lines: usize): GraphicalReportHandler {
        let res = _.*;
        res.context_lines = lines;
        return res;
    }

    /// Control whether related diagnostics are rendered as nested tree branches.
    pub fn withShowRelatedAsNested(nested: bool): GraphicalReportHandler {
        let res = _.*;
        res.show_related_as_nested = nested;
        return res;
    }

    /// Enable syntax highlighting using the given `Highlighter`.
    pub fn withSyntaxHighlighting(hl: Highlighter): GraphicalReportHandler {
        let res = _.*;
        res.highlighter = hl;
        return res;
    }

    /// Disable syntax highlighting (uses `Highlighter.blank()`).
    pub fn withoutSyntaxHighlighting(): GraphicalReportHandler {
        let res = _.*;
        res.highlighter = Highlighter.blank();
        return res;
    }

    /// Set custom display text for clickable links (defaults to `"(link)"`).
    pub fn withLinkDisplayText(text: []const u8): GraphicalReportHandler {
        let res = _.*;
        res.link_display_text = text;
        return res;
    }

    /// Create an owned value copy of this `GraphicalReportHandler`.
    fn copyHandler(): GraphicalReportHandler {
        return GraphicalReportHandler {
            links: _.links,
            termwidth: _.termwidth,
            theme: _.theme,
            footer: _.footer,
            context_lines: _.context_lines,
            tab_width_val: _.tab_width_val,
            include_cause_chain: _.include_cause_chain,
            wrap_lines: _.wrap_lines,
            break_words: _.break_words,
            include_primary_span_start: _.include_primary_span_start,
            word_separator: _.word_separator,
            word_splitter: _.word_splitter,
            highlighter: _.highlighter,
            link_display_text: _.link_display_text,
            show_related_as_nested: _.show_related_as_nested,
        };
    }

    // =========================================================================
    // Public rendering entry points
    // =========================================================================

    /// Render a `MietteDiagnostic` into a newly allocated UTF-8 string.
    pub fn renderReport(alloc: std.mem.Allocator, diag: *const MietteDiagnostic): ([]u8)! {
        let out: std.ArrayList(u8) = std.ArrayList(u8).empty;
        errdefer out.deinit(alloc);
        try _.renderReportTo(alloc, &out, diag);
        return out.toOwnedSlice(alloc);
    }

    /// Render a `MietteDiagnostic` by appending to `out`.
    pub fn renderReportTo(
        alloc: std.mem.Allocator,
        out: *std.ArrayList(u8),
        diag: *const MietteDiagnostic,
    ): !void {
        try _.renderReportInner(alloc, out, diag, diag.sourceCode());
    }

    fn renderReportInner(
        alloc: std.mem.Allocator,
        out: *std.ArrayList(u8),
        diag: *const MietteDiagnostic,
        parent_src: SourceCode?,
    ): !void {
        const src = diag.sourceCode() orelse parent_src;
        try _.renderHeader(alloc, out, diag, false);
        try _.renderCauses(alloc, out, diag, src);
        try _.renderSnippets(alloc, out, diag, src);
        try _.renderFooter(alloc, out, diag);
        try _.renderRelated(alloc, out, diag, src);
        if (ftr := _.footer) {
            try out.append(alloc, '\n');
            const width: usize = if (_.termwidth > 2) _.termwidth - 2 else 0;
            const opts = WrapOptions.new(width)
                .withInitialIndent("  ")
                .withSubsequentIndent("  ")
                .withBreakWords(_.break_words)
                .withWordSeparator(_.word_separator)
                .withWordSplitter(_.word_splitter);
            try _.appendWrapped(alloc, out, ftr, opts);
            try out.append(alloc, '\n');
        }
    }

    // =========================================================================
    // Header rendering (error code + OSC-8 hyperlink or text URL)
    // =========================================================================

    fn renderHeader(
        alloc: std.mem.Allocator,
        out: *std.ArrayList(u8),
        diag: *const MietteDiagnostic,
        is_nested: bool,
    ): !void {
        const sev_style = _.theme.styles.forSeverity(diag.severity());
        let need_newline = is_nested;

        if (_.links == LinkStyle.Link && diag.url() != null) {
            const url_str = diag.url().?;
            const display_text = _.link_display_text orelse "(link)";

            // Build styled inner label: `<code> <display_text>`
            let label_buf: std.ArrayList(u8) = std.ArrayList(u8).empty;
            defer label_buf.deinit(alloc);
            if (code_str := diag.code()) {
                let code_with_space: std.ArrayList(u8) = std.ArrayList(u8).empty;
                defer code_with_space.deinit(alloc);
                try code_with_space.appendSlice(alloc, code_str);
                try code_with_space.append(alloc, ' ');
                try sev_style.appendStyled(alloc, &label_buf, code_with_space.items);
            }
            try _.theme.styles.link.appendStyled(alloc, &label_buf, display_text);

            // Emit OSC-8 terminal hyperlink (`\x1b]8;;<url>\x1b\\<label>\x1b]8;;\x1b\\`)
            try out.appendSlice(alloc, "\x1b]8;;");
            try out.appendSlice(alloc, url_str);
            try out.appendSlice(alloc, "\x1b\\");
            try out.appendSlice(alloc, label_buf.items);
            try out.appendSlice(alloc, "\x1b]8;;\x1b\\");
            try out.append(alloc, '\n');
            need_newline = true;
        } else if (code_str := diag.code()) {
            try sev_style.appendStyled(alloc, out, code_str);
            if (_.links == LinkStyle.Text) {
                if (url_str := diag.url()) {
                    try out.appendSlice(alloc, " (");
                    try _.theme.styles.link.appendStyled(alloc, out, url_str);
                    try out.append(alloc, ')');
                }
            }
            try out.append(alloc, '\n');
            need_newline = true;
        }

        if (need_newline) {
            try out.append(alloc, '\n');
        }
    }

    // =========================================================================
    // Message & cause chain tree rendering
    // =========================================================================

    fn renderCauses(
        alloc: std.mem.Allocator,
        out: *std.ArrayList(u8),
        diag: *const MietteDiagnostic,
        parent_src: SourceCode?,
    ): !void {
        const src = diag.sourceCode() orelse parent_src;
        const sev_style = _.theme.styles.forSeverity(diag.severity());
        const sev_icon = _.theme.characters.iconForSeverity(diag.severity());

        let initial_indent: std.ArrayList(u8) = std.ArrayList(u8).empty;
        defer initial_indent.deinit(alloc);
        try initial_indent.appendSlice(alloc, "  ");
        try sev_style.appendStyled(alloc, &initial_indent, sev_icon);
        try initial_indent.append(alloc, ' ');

        let rest_indent: std.ArrayList(u8) = std.ArrayList(u8).empty;
        defer rest_indent.deinit(alloc);
        try rest_indent.appendSlice(alloc, "  ");
        try sev_style.appendStyled(alloc, &rest_indent, _.theme.characters.vbar);
        try rest_indent.append(alloc, ' ');

        const width: usize = if (_.termwidth > 2) _.termwidth - 2 else 0;
        const opts = WrapOptions.new(width)
            .withInitialIndent(initial_indent.items)
            .withSubsequentIndent(rest_indent.items)
            .withBreakWords(_.break_words)
            .withWordSeparator(_.word_separator)
            .withWordSplitter(_.word_splitter);

        try _.appendWrapped(alloc, out, diag.message(), opts);
        try out.append(alloc, '\n');

        if (!_.include_cause_chain) return;

        let cause_it = diag.causes();
        while (entry := cause_it.next()) {
            const is_last = cause_it.peek() == null;
            const branch_char = if (!is_last) _.theme.characters.lcross else _.theme.characters.lbot;

            let raw_init: std.ArrayList(u8) = std.ArrayList(u8).empty;
            defer raw_init.deinit(alloc);
            try raw_init.appendSlice(alloc, "  ");
            try raw_init.appendSlice(alloc, branch_char);
            try raw_init.appendSlice(alloc, _.theme.characters.hbar);
            try raw_init.appendSlice(alloc, _.theme.characters.rarrow);
            try raw_init.append(alloc, ' ');

            let cause_init: std.ArrayList(u8) = std.ArrayList(u8).empty;
            defer cause_init.deinit(alloc);
            try sev_style.appendStyled(alloc, &cause_init, raw_init.items);

            let raw_rest: std.ArrayList(u8) = std.ArrayList(u8).empty;
            defer raw_rest.deinit(alloc);
            try raw_rest.appendSlice(alloc, "  ");
            try raw_rest.appendSlice(alloc, if (is_last) " " else _.theme.characters.vbar);
            try raw_rest.appendSlice(alloc, "   ");

            let cause_rest: std.ArrayList(u8) = std.ArrayList(u8).empty;
            defer cause_rest.deinit(alloc);
            try sev_style.appendStyled(alloc, &cause_rest, raw_rest.items);

            const cause_opts = WrapOptions.new(width)
                .withInitialIndent(cause_init.items)
                .withSubsequentIndent(cause_rest.items)
                .withBreakWords(_.break_words)
                .withWordSeparator(_.word_separator)
                .withWordSplitter(_.word_splitter);

            if (nested_diag := entry.asDiagnostic()) {
                let inner_buf: std.ArrayList(u8) = std.ArrayList(u8).empty;
                defer inner_buf.deinit(alloc);

                let inner_renderer = _.copyHandler();
                inner_renderer.footer = null;
                inner_renderer.include_cause_chain = false;
                const indent_w = visibleDisplayWidth(cause_rest.items);
                inner_renderer.termwidth = if (inner_renderer.termwidth > indent_w) inner_renderer.termwidth - indent_w else 20;

                try inner_renderer.renderReportInner(alloc, &inner_buf, nested_diag, src);
                const trimmed = std.mem.trimStart(u8, inner_buf.items, "\n");
                try _.appendWrapped(alloc, out, trimmed, cause_opts);
                try out.append(alloc, '\n');
            } else {
                try _.appendWrapped(alloc, out, entry.message(), cause_opts);
                try out.append(alloc, '\n');
            }
        }
    }

    // =========================================================================
    // Footer (`help: ...`) rendering
    // =========================================================================

    fn renderFooter(
        alloc: std.mem.Allocator,
        out: *std.ArrayList(u8),
        diag: *const MietteDiagnostic,
    ): !void {
        if (help_str := diag.help()) {
            const width: usize = if (_.termwidth > 2) _.termwidth - 2 else 0;
            let init_indent: std.ArrayList(u8) = std.ArrayList(u8).empty;
            defer init_indent.deinit(alloc);
            try _.theme.styles.help.appendStyled(alloc, &init_indent, "  help: ");

            const opts = WrapOptions.new(width)
                .withInitialIndent(init_indent.items)
                .withSubsequentIndent("        ")
                .withBreakWords(_.break_words)
                .withWordSeparator(_.word_separator)
                .withWordSplitter(_.word_splitter);

            try _.appendWrapped(alloc, out, help_str, opts);
            try out.append(alloc, '\n');
        }
    }

    // =========================================================================
    // Related diagnostics rendering (sibling or nested tree mode)
    // =========================================================================

    fn renderRelated(
        alloc: std.mem.Allocator,
        out: *std.ArrayList(u8),
        diag: *const MietteDiagnostic,
        parent_src: SourceCode?,
    ): !void {
        const rels = diag.related();
        if (rels.len == 0) return;

        const src = diag.sourceCode() orelse parent_src;
        const sev_style = _.theme.styles.forSeverity(diag.severity());

        if (_.show_related_as_nested) {
            const width: usize = if (_.termwidth > 2) _.termwidth - 2 else 0;
            for (i of 0..rels.len) {
                const is_last = (i + 1 == rels.len);
                const branch_char = if (!is_last) _.theme.characters.lcross else _.theme.characters.lbot;

                let raw_init: std.ArrayList(u8) = std.ArrayList(u8).empty;
                defer raw_init.deinit(alloc);
                try raw_init.appendSlice(alloc, "  ");
                try raw_init.appendSlice(alloc, branch_char);
                try raw_init.appendSlice(alloc, _.theme.characters.hbar);
                try raw_init.appendSlice(alloc, _.theme.characters.rarrow);
                try raw_init.append(alloc, ' ');

                let rel_init: std.ArrayList(u8) = std.ArrayList(u8).empty;
                defer rel_init.deinit(alloc);
                try sev_style.appendStyled(alloc, &rel_init, raw_init.items);

                let raw_rest: std.ArrayList(u8) = std.ArrayList(u8).empty;
                defer raw_rest.deinit(alloc);
                try raw_rest.appendSlice(alloc, "  ");
                try raw_rest.appendSlice(alloc, if (is_last) " " else _.theme.characters.vbar);
                try raw_rest.appendSlice(alloc, "   ");

                let rel_rest: std.ArrayList(u8) = std.ArrayList(u8).empty;
                defer rel_rest.deinit(alloc);
                try sev_style.appendStyled(alloc, &rel_rest, raw_rest.items);

                const opts = WrapOptions.new(width)
                    .withInitialIndent(rel_init.items)
                    .withSubsequentIndent(rel_rest.items)
                    .withBreakWords(_.break_words)
                    .withWordSeparator(_.word_separator)
                    .withWordSplitter(_.word_splitter);

                let inner_buf: std.ArrayList(u8) = std.ArrayList(u8).empty;
                defer inner_buf.deinit(alloc);

                let inner_renderer = _.copyHandler();
                inner_renderer.footer = null;
                inner_renderer.include_cause_chain = false;
                const indent_w = visibleDisplayWidth(rel_rest.items);
                inner_renderer.termwidth = if (inner_renderer.termwidth > indent_w) inner_renderer.termwidth - indent_w else 20;

                try inner_renderer.renderReportInner(alloc, &inner_buf, &rels[i], src);
                const trimmed = std.mem.trim(u8, inner_buf.items, "\n");
                try _.appendWrapped(alloc, out, trimmed, opts);
                try out.append(alloc, '\n');
            }
        } else {
            let inner_renderer = _.copyHandler();
            inner_renderer.include_cause_chain = true;
            for (i of 0..rels.len) {
                const rel = &rels[i];
                try out.append(alloc, '\n');
                try out.appendSlice(alloc, rel.effectiveSeverity().asTitleStr());
                try out.appendSlice(alloc, ": ");
                try inner_renderer.renderHeader(alloc, out, rel, true);
                const rel_src = rel.sourceCode() orelse parent_src;
                try inner_renderer.renderCauses(alloc, out, rel, rel_src);
                try inner_renderer.renderSnippets(alloc, out, rel, rel_src);
                try inner_renderer.renderFooter(alloc, out, rel);
                try inner_renderer.renderRelated(alloc, out, rel, rel_src);
            }
        }
    }

    // =========================================================================
    // Snippet window grouping & rendering
    // =========================================================================

    fn renderSnippets(
        alloc: std.mem.Allocator,
        out: *std.ArrayList(u8),
        diag: *const MietteDiagnostic,
        opt_source: SourceCode?,
    ): !void {
        const source = opt_source orelse return;
        const raw_labels = diag.labels();
        if (raw_labels.len == 0) return;

        // Sort labels by starting byte offset.
        let sorted: std.ArrayList(LabeledSpan) = std.ArrayList(LabeledSpan).empty;
        defer sorted.deinit(alloc);
        for (i of 0..raw_labels.len) {
            try sorted.append(alloc, raw_labels[i]);
        }
        sortGraphicalLabels(sorted.items);

        let contexts: std.ArrayList(GraphicalContext) = std.ArrayList(GraphicalContext).empty;
        defer contexts.deinit(alloc);

        for (i of 0..sorted.items.len) {
            const right = sorted.items[i];
            const right_conts = source.readSpanWithContext(right.inner(), _.context_lines, _.context_lines) catch {
                try out.appendSlice(alloc, "  [");
                try _.theme.styles.error_style.appendStyled(alloc, out, "Failed to read contents for label");
                try out.appendSlice(alloc, " `");
                try _.theme.styles.link.appendStyled(alloc, out, right.label() orelse "<none>");
                try out.appendSlice(alloc, "` (offset: ");
                try appendUsizeStyled(alloc, out, right.offset(), _.theme.styles.link);
                try out.appendSlice(alloc, ", length: ");
                try appendUsizeStyled(alloc, out, right.len(), _.theme.styles.link);
                try out.appendSlice(alloc, "): ");
                try _.theme.styles.warning.appendStyled(alloc, out, "OutOfBounds");
                try out.appendSlice(alloc, "]\n");
                return;
            };

            if (contexts.items.len == 0) {
                try contexts.append(alloc, GraphicalContext {
                    span: right,
                    start_line: right_conts.line(),
                    line_count: right_conts.lineCount(),
                });
                continue;
            }

            const last_idx = contexts.items.len - 1;
            const left_ctx = contexts.items[last_idx];
            if (left_ctx.start_line + left_ctx.line_count >= right_conts.line()) {
                const left = left_ctx.span;
                const left_end = left.end();
                const right_end = right.end();
                const new_end = if (right_end > left_end) right_end else left_end;
                const new_len = if (new_end >= left.offset()) new_end - left.offset() else left.len();
                const new_span = LabeledSpan.new(left.label(), left.offset(), new_len);

                if (new_conts := source.readSpanWithContext(new_span.inner(), _.context_lines, _.context_lines) catch null) {
                    contexts.items[last_idx] = GraphicalContext {
                        span: new_span,
                        start_line: new_conts.line(),
                        line_count: new_conts.lineCount(),
                    };
                    continue;
                }
            }

            try contexts.append(alloc, GraphicalContext {
                span: right,
                start_line: right_conts.line(),
                line_count: right_conts.lineCount(),
            });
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
        raw_labels: []const LabeledSpan,
    ): !void {
        const contents = source.readSpanWithContext(context_span.inner(), _.context_lines, _.context_lines) catch return;
        let lines = try splitSourceLines(alloc, contents);
        defer lines.deinit(alloc);

        // Identify primary label within this context window (prefer explicit primary, else first).
        let primary_label: LabeledSpan? = null;
        let first_in_ctx: LabeledSpan? = null;
        for (i of 0..raw_labels.len) {
            const lbl = raw_labels[i];
            if (context_span.offset() <= lbl.offset() && lbl.end() <= context_span.end()) {
                if (first_in_ctx == null) first_in_ctx = lbl;
                if (lbl.primary() && primary_label == null) {
                    primary_label = lbl;
                }
            }
        }
        if (primary_label == null) {
            primary_label = first_in_ctx;
        }

        // Assign cycling highlight styles to every label.
        let labels: std.ArrayList(FancySpan) = std.ArrayList(FancySpan).empty;
        defer labels.deinit(alloc);
        for (i of 0..raw_labels.len) {
            const idx: usize = @intCast(i);
            const lbl = raw_labels[idx];
            const st = _.theme.styles.highlightAt(idx);
            try labels.append(alloc, FancySpan.new(lbl.label(), lbl.inner(), st, idx));
        }

        let hl_state = _.highlighter.startState(contents);

        // Compute max active multi-line gutter depth across all lines in this window.
        let max_gutter: usize = 0;
        for (i of 0..lines.items.len) {
            const line = lines.items[i];
            let num_highlights: usize = 0;
            for (j of 0..labels.items.len) {
                const hl = labels.items[j];
                if (!line.spanLineOnly(hl) && line.spanAppliesGutter(hl)) {
                    num_highlights += 1;
                }
            }
            if (num_highlights > max_gutter) max_gutter = num_highlights;
        }

        // Compute line number gutter width.
        const max_linum: usize = if (lines.items.len > 0) lines.items[lines.items.len - 1].line_number else 0;
        const linum_width = digitCount(max_linum);

        // Snippet box top border: `   ╭─[file:line:col]`
        try appendSpaces(alloc, out, linum_width + 2);
        try out.appendSlice(alloc, _.theme.characters.ltop);
        try out.appendSlice(alloc, _.theme.characters.hbar);

        const primary_contents = if (pl := primary_label) (source.readSpan(pl.inner(), 0, 0) catch contents) else contents;
        if (source_name := primary_contents.name()) {
            try out.appendSlice(alloc, _.theme.characters.lbox);
            let loc_buf: std.ArrayList(u8) = std.ArrayList(u8).empty;
            defer loc_buf.deinit(alloc);
            try loc_buf.appendSlice(alloc, source_name);
            if (_.include_primary_span_start) {
                try loc_buf.append(alloc, ':');
                try appendUsizeRaw(alloc, &loc_buf, primary_contents.line() + 1);
                try loc_buf.append(alloc, ':');
                try appendUsizeRaw(alloc, &loc_buf, primary_contents.column() + 1);
            }
            try _.theme.styles.link.appendStyled(alloc, out, loc_buf.items);
            try out.appendSlice(alloc, _.theme.characters.rbox);
            try out.append(alloc, '\n');
        } else if (_.include_primary_span_start && lines.items.len > 1) {
            try out.appendSlice(alloc, _.theme.characters.lbox);
            try appendUsizeRaw(alloc, out, primary_contents.line() + 1);
            try out.append(alloc, ':');
            try appendUsizeRaw(alloc, out, primary_contents.column() + 1);
            try out.appendSlice(alloc, _.theme.characters.rbox);
            try out.append(alloc, '\n');
        } else {
            try appendRepeatedStr(alloc, out, _.theme.characters.hbar, 3);
            try out.append(alloc, '\n');
        }

        // Render each source line, its single-line highlights, and any multi-line end labels.
        for (i of 0..lines.items.len) {
            const line = lines.items[i];
            try _.writeLinum(alloc, out, linum_width, line.line_number);
            try _.renderLineGutter(alloc, out, max_gutter, line, labels.items);

            // Syntax-highlight line text and expand tabs.
            let styled_line: std.ArrayList(u8) = std.ArrayList(u8).empty;
            defer styled_line.deinit(alloc);
            try hl_state.renderLineTo(alloc, &styled_line, line.text);
            try _.renderLineText(alloc, out, styled_line.items);

            // Partition applicable labels on this line into single-line vs multi-line.
            let single_line: std.ArrayList(usize) = std.ArrayList(usize).empty;
            defer single_line.deinit(alloc);
            let multi_line: std.ArrayList(usize) = std.ArrayList(usize).empty;
            defer multi_line.deinit(alloc);

            for (j of 0..labels.items.len) {
                const j_idx: usize = @intCast(j);
                const hl = labels.items[j_idx];
                if (line.spanApplies(hl)) {
                    if (line.spanLineOnly(hl)) {
                        try single_line.append(alloc, j_idx);
                    } else {
                        try multi_line.append(alloc, j_idx);
                    }
                }
            }

            if (single_line.items.len > 0) {
                try _.writeNoLinum(alloc, out, linum_width);
                try _.renderHighlightGutter(alloc, out, max_gutter, line, labels.items, LabelRenderMode.SingleLine);
                try _.renderSingleLineHighlights(
                    alloc,
                    out,
                    line,
                    linum_width,
                    max_gutter,
                    single_line.items,
                    labels.items,
                );
            }

            for (m of 0..multi_line.items.len) {
                const hl = labels.items[multi_line.items[m]];
                if (hl.hasLabel() && line.spanEnds(hl) && !line.spanStarts(hl)) {
                    try _.renderMultiLineEnd(alloc, out, labels.items, max_gutter, linum_width, line, hl);
                }
            }
        }

        // Closing box border: `   ╰────`
        try appendSpaces(alloc, out, linum_width + 2);
        try out.appendSlice(alloc, _.theme.characters.lbot);
        try appendRepeatedStr(alloc, out, _.theme.characters.hbar, 4);
        try out.append(alloc, '\n');
    }

    // =========================================================================
    // Gutter & line number rendering
    // =========================================================================

    fn writeLinum(alloc: std.mem.Allocator, out: *std.ArrayList(u8), width: usize, linum: usize): !void {
        try out.append(alloc, ' ');
        const digits = digitCount(linum);
        if (width > digits) {
            try appendSpaces(alloc, out, width - digits);
        }
        try appendUsizeStyled(alloc, out, linum, _.theme.styles.linum);
        try out.append(alloc, ' ');
        try out.appendSlice(alloc, _.theme.characters.vbar);
        try out.append(alloc, ' ');
    }

    fn writeNoLinum(alloc: std.mem.Allocator, out: *std.ArrayList(u8), width: usize): !void {
        try out.append(alloc, ' ');
        try appendSpaces(alloc, out, width);
        try out.append(alloc, ' ');
        try out.appendSlice(alloc, _.theme.characters.vbar_break);
        try out.append(alloc, ' ');
    }

    fn renderLineGutter(
        alloc: std.mem.Allocator,
        out: *std.ArrayList(u8),
        max_gutter: usize,
        line: SourceLine,
        highlights: []const FancySpan,
    ): !void {
        if (max_gutter == 0) return;
        const chars = _.theme.characters;
        let gutter: std.ArrayList(u8) = std.ArrayList(u8).empty;
        defer gutter.deinit(alloc);

        let gutter_cols: usize = 0;
        let arrow = false;
        let active_idx: usize = 0;

        for (j of 0..highlights.len) {
            const hl = highlights[j];
            if (!line.spanAppliesGutter(hl)) continue;
            const i = active_idx;
            active_idx += 1;

            if (line.spanStarts(hl)) {
                try hl.style.appendStyled(alloc, &gutter, chars.ltop);
                const hbar_cnt = if (max_gutter > i) max_gutter - i else 0;
                try hl.style.appendRepeated(alloc, &gutter, chars.hbar, hbar_cnt);
                try hl.style.appendStyled(alloc, &gutter, chars.rarrow);
                gutter_cols += 2 + hbar_cnt;
                arrow = true;
                break;
            } else if (line.spanEnds(hl)) {
                if (hl.hasLabel()) {
                    try hl.style.appendStyled(alloc, &gutter, chars.lcross);
                } else {
                    try hl.style.appendStyled(alloc, &gutter, chars.lbot);
                }
                const hbar_cnt = if (max_gutter > i) max_gutter - i else 0;
                try hl.style.appendRepeated(alloc, &gutter, chars.hbar, hbar_cnt);
                try hl.style.appendStyled(alloc, &gutter, chars.rarrow);
                gutter_cols += 2 + hbar_cnt;
                arrow = true;
                break;
            } else if (line.spanFlyby(hl)) {
                try hl.style.appendStyled(alloc, &gutter, chars.vbar);
                gutter_cols += 1;
            } else {
                try gutter.append(alloc, ' ');
                gutter_cols += 1;
            }
        }

        try out.appendSlice(alloc, gutter.items);
        const pad_base: usize = if (arrow) 1 else 3;
        const extra: usize = if (max_gutter > gutter_cols) max_gutter - gutter_cols else 0;
        try appendSpaces(alloc, out, pad_base + extra);
    }

    fn renderHighlightGutter(
        alloc: std.mem.Allocator,
        out: *std.ArrayList(u8),
        max_gutter: usize,
        line: SourceLine,
        highlights: []const FancySpan,
        render_mode: LabelRenderMode,
    ): !void {
        if (max_gutter == 0) return;
        const chars = _.theme.characters;
        let gutter: std.ArrayList(u8) = std.ArrayList(u8).empty;
        defer gutter.deinit(alloc);

        let gutter_cols: usize = 0;
        let active_idx: usize = 0;

        for (j of 0..highlights.len) {
            const hl = highlights[j];
            if (!line.spanAppliesGutter(hl)) continue;
            const i = active_idx;
            active_idx += 1;

            if (!line.spanLineOnly(hl) && line.spanEnds(hl)) {
                if (render_mode == LabelRenderMode.MultiLineRest) {
                    const horizontal_space = (if (max_gutter > i) max_gutter - i else 0) + 2;
                    try appendSpaces(alloc, &gutter, horizontal_space);
                    gutter_cols += horizontal_space + 1;
                } else {
                    const num_repeat = (if (max_gutter > i) max_gutter - i else 0) + 2;
                    try hl.style.appendStyled(alloc, &gutter, chars.lbot);
                    const sub: usize = if (render_mode == LabelRenderMode.MultiLineFirst) 1 else 0;
                    const actual_rep = if (num_repeat > sub) num_repeat - sub else 0;
                    try hl.style.appendRepeated(alloc, &gutter, chars.hbar, actual_rep);
                    gutter_cols += num_repeat + 1;
                }
                break;
            } else {
                try hl.style.appendStyled(alloc, &gutter, chars.vbar);
                gutter_cols += 1;
            }
        }

        try out.appendSlice(alloc, gutter.items);
        const target = max_gutter + 3;
        const num_spaces = if (target > gutter_cols) target - gutter_cols else 0;
        try appendSpaces(alloc, out, num_spaces);
    }

    // =========================================================================
    // Single-line underlines & stacked connector arrows
    // =========================================================================

    fn renderSingleLineHighlights(
        alloc: std.mem.Allocator,
        out: *std.ArrayList(u8),
        line: SourceLine,
        linum_width: usize,
        max_gutter: usize,
        single_indices: []const usize,
        all_highlights: []const FancySpan,
    ): !void {
        let underlines: std.ArrayList(u8) = std.ArrayList(u8).empty;
        defer underlines.deinit(alloc);
        let vbar_offsets: std.ArrayList(VbarOffset) = std.ArrayList(VbarOffset).empty;
        defer vbar_offsets.deinit(alloc);

        const chars = _.theme.characters;
        let highest: usize = 0;

        for (k of 0..single_indices.len) {
            const hl_idx = single_indices[k];
            const hl = all_highlights[hl_idx];
            const byte_start = hl.offset();
            const byte_end = hl.end();

            const raw_start = _.visualOffset(line, byte_start, true);
            const start = if (raw_start > highest) raw_start else highest;
            const end = if (hl.len() == 0) start + 1 else blk: {
                const raw_end = _.visualOffset(line, byte_end, false);
                break :blk if (raw_end > start + 1) raw_end else start + 1;
            };

            const vbar_col = (start + end) / 2;
            const num_left = if (vbar_col >= start) vbar_col - start else 0;
            const num_right = if (end > vbar_col + 1) end - vbar_col - 1 else 0;
            const pad_width = if (start > highest) start - highest else 0;

            try appendSpaces(alloc, &underlines, pad_width);

            let piece: std.ArrayList(u8) = std.ArrayList(u8).empty;
            defer piece.deinit(alloc);
            try appendRepeatedStr(alloc, &piece, chars.underline, num_left);
            if (hl.len() == 0) {
                try piece.appendSlice(alloc, chars.uarrow);
            } else if (hl.hasLabel()) {
                try piece.appendSlice(alloc, chars.underbar);
            } else {
                try piece.appendSlice(alloc, chars.underline);
            }
            try appendRepeatedStr(alloc, &piece, chars.underline, num_right);
            try hl.style.appendStyled(alloc, &underlines, piece.items);

            if (end > highest) highest = end;
            try vbar_offsets.append(alloc, VbarOffset { hl_idx: hl_idx, vbar_col: vbar_col });
        }

        try out.appendSlice(alloc, underlines.items);
        try out.append(alloc, '\n');

        // Emit label lines in reverse order (rightmost label closest to underline).
        let rev = single_indices.len;
        while (rev > 0) {
            rev -= 1;
            const hl_idx = single_indices[rev];
            const hl = all_highlights[hl_idx];
            if (raw_lbl := hl.raw_label) {
                let parts = try splitLabelLines(alloc, raw_lbl);
                defer parts.deinit(alloc);
                if (parts.items.len == 1) {
                    try _.writeLabelText(
                        alloc,
                        out,
                        line,
                        linum_width,
                        max_gutter,
                        all_highlights,
                        vbar_offsets.items,
                        hl_idx,
                        parts.items[0],
                        LabelRenderMode.SingleLine,
                    );
                } else {
                    for (p of 0..parts.items.len) {
                        const mode = if (p == 0) LabelRenderMode.MultiLineFirst else LabelRenderMode.MultiLineRest;
                        try _.writeLabelText(
                            alloc,
                            out,
                            line,
                            linum_width,
                            max_gutter,
                            all_highlights,
                            vbar_offsets.items,
                            hl_idx,
                            parts.items[p],
                            mode,
                        );
                    }
                }
            }
        }
    }

    fn writeLabelText(
        alloc: std.mem.Allocator,
        out: *std.ArrayList(u8),
        line: SourceLine,
        linum_width: usize,
        max_gutter: usize,
        all_highlights: []const FancySpan,
        vbar_offsets: []const VbarOffset,
        target_hl_idx: usize,
        label_line: []const u8,
        render_mode: LabelRenderMode,
    ): !void {
        const chars = _.theme.characters;
        try _.writeNoLinum(alloc, out, linum_width);
        try _.renderHighlightGutter(alloc, out, max_gutter, line, all_highlights, LabelRenderMode.SingleLine);

        let curr_offset: usize = 1;
        for (i of 0..vbar_offsets.len) {
            const vo = vbar_offsets[i];
            while (curr_offset < vo.vbar_col + 1) {
                try out.append(alloc, ' ');
                curr_offset += 1;
            }
            if (vo.hl_idx != target_hl_idx) {
                const other_hl = all_highlights[vo.hl_idx];
                try other_hl.style.appendStyled(alloc, out, chars.vbar);
                curr_offset += 1;
            } else {
                const hl = all_highlights[target_hl_idx];
                let line_buf: std.ArrayList(u8) = std.ArrayList(u8).empty;
                defer line_buf.deinit(alloc);
                switch (render_mode) {
                    .SingleLine => {
                        try line_buf.appendSlice(alloc, chars.lbot);
                        try line_buf.appendSlice(alloc, chars.hbar);
                        try line_buf.appendSlice(alloc, chars.hbar);
                        try line_buf.append(alloc, ' ');
                        try line_buf.appendSlice(alloc, label_line);
                    },
                    .MultiLineFirst => {
                        try line_buf.appendSlice(alloc, chars.lbot);
                        try line_buf.appendSlice(alloc, chars.hbar);
                        try line_buf.appendSlice(alloc, chars.rcross);
                        try line_buf.append(alloc, ' ');
                        try line_buf.appendSlice(alloc, label_line);
                    },
                    .MultiLineRest => {
                        try line_buf.appendSlice(alloc, "  ");
                        try line_buf.appendSlice(alloc, chars.vbar);
                        try line_buf.append(alloc, ' ');
                        try line_buf.appendSlice(alloc, label_line);
                    },
                }
                try hl.style.appendStyled(alloc, out, line_buf.items);
                try out.append(alloc, '\n');
                break;
            }
        }
    }

    // =========================================================================
    // Multi-line span end labels
    // =========================================================================

    fn renderMultiLineEnd(
        alloc: std.mem.Allocator,
        out: *std.ArrayList(u8),
        labels: []const FancySpan,
        max_gutter: usize,
        linum_width: usize,
        line: SourceLine,
        label_span: FancySpan,
    ): !void {
        try _.writeNoLinum(alloc, out, linum_width);
        if (raw_lbl := label_span.raw_label) {
            let parts = try splitLabelLines(alloc, raw_lbl);
            defer parts.deinit(alloc);
            if (parts.items.len <= 1) {
                const first_part = if (parts.items.len == 1) parts.items[0] else "";
                try _.renderHighlightGutter(alloc, out, max_gutter, line, labels, LabelRenderMode.SingleLine);
                try _.renderMultiLineEndSingle(alloc, out, first_part, label_span.style, LabelRenderMode.SingleLine);
            } else {
                try _.renderHighlightGutter(alloc, out, max_gutter, line, labels, LabelRenderMode.MultiLineFirst);
                try _.renderMultiLineEndSingle(alloc, out, parts.items[0], label_span.style, LabelRenderMode.MultiLineFirst);
                for (p of 1..parts.items.len) {
                    try _.writeNoLinum(alloc, out, linum_width);
                    try _.renderHighlightGutter(alloc, out, max_gutter, line, labels, LabelRenderMode.MultiLineRest);
                    try _.renderMultiLineEndSingle(alloc, out, parts.items[p], label_span.style, LabelRenderMode.MultiLineRest);
                }
            }
        } else {
            try _.renderHighlightGutter(alloc, out, max_gutter, line, labels, LabelRenderMode.SingleLine);
            try label_span.style.appendStyled(alloc, out, _.theme.characters.hbar);
            try out.append(alloc, '\n');
        }
    }

    fn renderMultiLineEndSingle(
        alloc: std.mem.Allocator,
        out: *std.ArrayList(u8),
        label_line: []const u8,
        st: Style,
        render_mode: LabelRenderMode,
    ): !void {
        const glyph = switch (render_mode) {
            .SingleLine => _.theme.characters.hbar,
            .MultiLineFirst => _.theme.characters.rcross,
            .MultiLineRest => _.theme.characters.vbar,
        };
        try st.appendStyled(alloc, out, glyph);
        try out.append(alloc, ' ');
        try st.appendStyled(alloc, out, label_line);
        try out.append(alloc, '\n');
    }

    // =========================================================================
    // Visual column width, tab expansion & ANSI-aware word wrapping
    // =========================================================================

    /// Compute the visual display column width of `text` respecting tab stops,
    /// ANSI escape sequences, and Unicode character widths (`wcwidth`).
    pub fn lineVisualWidth(text: []const u8): usize {
        const tw = if (_.tab_width_val == 0) 4 else _.tab_width_val;
        let col: usize = 0;
        let escaped = false;
        let pos: usize = 0;
        while (pos < text.len) {
            const b = text[pos];
            if (escaped) {
                if (b == 'm') escaped = false;
                pos += 1;
                continue;
            }
            if (b == 0x1B) {
                escaped = true;
                pos += 1;
                continue;
            }
            if (b == '\t') {
                col += tw - (col % tw);
                pos += 1;
                continue;
            }
            const d = decodeCodepoint(text, pos);
            const step: usize = if (d.len > 0) d.len else 1;
            col += @as(usize, charDisplayWidth(d.codepoint));
            pos += step;
        }
        return col;
    }

    /// Return visual column position of a byte offset on `line`.
    fn visualOffset(line: SourceLine, byte_offset: usize, is_start: bool): usize {
        if (byte_offset < line.offset) return 0;
        let text_index = byte_offset - line.offset;
        while (text_index <= line.text.len && !isCharBoundary(line.text, text_index)) {
            if (is_start) {
                if (text_index == 0) break;
                text_index -= 1;
            } else {
                text_index += 1;
            }
        }
        const slice_end = if (text_index < line.text.len) text_index else line.text.len;
        const text_width = _.lineVisualWidth(line.text[0..slice_end]);
        if (text_index > line.text.len) {
            return text_width + 1;
        }
        return text_width;
    }

    /// Render a source line into `out`, expanding tabs to spaces according to `tab_width_val`.
    fn renderLineText(alloc: std.mem.Allocator, out: *std.ArrayList(u8), text: []const u8): !void {
        const tw = if (_.tab_width_val == 0) 4 else _.tab_width_val;
        let col: usize = 0;
        let escaped = false;
        let pos: usize = 0;
        while (pos < text.len) {
            const b = text[pos];
            if (escaped) {
                try out.append(alloc, b);
                if (b == 'm') escaped = false;
                pos += 1;
                continue;
            }
            if (b == 0x1B) {
                escaped = true;
                try out.append(alloc, b);
                pos += 1;
                continue;
            }
            if (b == '\t') {
                const spaces = tw - (col % tw);
                try appendSpaces(alloc, out, spaces);
                col += spaces;
                pos += 1;
                continue;
            }
            const d = decodeCodepoint(text, pos);
            const step: usize = if (d.len > 0) d.len else 1;
            const end = if (pos + step <= text.len) pos + step else text.len;
            try out.appendSlice(alloc, text[pos..end]);
            col += @as(usize, charDisplayWidth(d.codepoint));
            pos = end;
        }
        try out.append(alloc, '\n');
    }

    /// Wrap or indent `text` according to `_.wrap_lines` and `opts`, appending to `out`.
    fn appendWrapped(
        alloc: std.mem.Allocator,
        out: *std.ArrayList(u8),
        text: []const u8,
        opts: WrapOptions,
    ): !void {
        if (!_.wrap_lines || opts.width == 0) {
            try appendIndentedNoWrap(alloc, out, text, opts);
            return;
        }
        try appendWrappedText(alloc, out, text, opts);
    }
}

// ============================================================================
// Standalone ANSI-aware wrapping & helper routines
// ============================================================================

/// Visible display width of a string that may contain ANSI SGR/OSC escape sequences.
pub fn visibleDisplayWidth(text: []const u8): usize {
    let col: usize = 0;
    let pos: usize = 0;
    while (pos < text.len) {
        const b = text[pos];
        if (b == 0x1B && pos + 1 < text.len) {
            if (text[pos + 1] == '[') {
                pos += 2;
                while (pos < text.len && !(text[pos] >= 0x40 && text[pos] <= 0x7E)) {
                    pos += 1;
                }
                if (pos < text.len) pos += 1;
                continue;
            }
            if (text[pos + 1] == ']') {
                pos += 2;
                while (pos < text.len) {
                    if (text[pos] == 0x07) {
                        pos += 1;
                        break;
                    }
                    if (text[pos] == 0x1B && pos + 1 < text.len && text[pos + 1] == '\\') {
                        pos += 2;
                        break;
                    }
                    pos += 1;
                }
                continue;
            }
        }
        const d = decodeCodepoint(text, pos);
        const step: usize = if (d.len > 0) d.len else 1;
        col += @as(usize, charDisplayWidth(d.codepoint));
        pos += step;
    }
    return col;
}

fn appendIndentedNoWrap(
    alloc: std.mem.Allocator,
    out: *std.ArrayList(u8),
    text: []const u8,
    opts: WrapOptions,
): !void {
    const trimmed_sub = std.mem.trimEnd(u8, opts.subsequent_indent, " \t");
    const trimmed_init = std.mem.trimEnd(u8, opts.initial_indent, " \t");
    const has_trailing_nl = text.len > 0 && text[text.len - 1] == '\n';
    const body = if (has_trailing_nl) text[0 .. text.len - 1] else text;

    let pos: usize = 0;
    let line_idx: usize = 0;
    while (true) {
        if (line_idx > 0) try out.append(alloc, '\n');
        let line_end = pos;
        while (line_end < body.len && body[line_end] != '\n') {
            line_end += 1;
        }
        const line_slice = body[pos..line_end];
        const is_blank = std.mem.trim(u8, line_slice, " \t\r").len == 0;
        if (line_idx == 0) {
            try out.appendSlice(alloc, if (is_blank) trimmed_init else opts.initial_indent);
        } else {
            try out.appendSlice(alloc, if (is_blank) trimmed_sub else opts.subsequent_indent);
        }
        try out.appendSlice(alloc, line_slice);
        line_idx += 1;
        if (line_end >= body.len) break;
        pos = line_end + 1;
    }
    if (has_trailing_nl) {
        try out.append(alloc, '\n');
    }
}

fn appendWrappedText(
    alloc: std.mem.Allocator,
    out: *std.ArrayList(u8),
    text: []const u8,
    opts: WrapOptions,
): !void {
    const init_w = visibleDisplayWidth(opts.initial_indent);
    const sub_w = visibleDisplayWidth(opts.subsequent_indent);
    const has_trailing_nl = text.len > 0 && text[text.len - 1] == '\n';
    const body = if (has_trailing_nl) text[0 .. text.len - 1] else text;

    let first_output_line = true;
    let pos: usize = 0;
    while (true) {
        let para_end = pos;
        while (para_end < body.len && body[para_end] != '\n') {
            para_end += 1;
        }
        const para = body[pos..para_end];

        if (!first_output_line) {
            try out.append(alloc, '\n');
        }

        const indent = if (first_output_line) opts.initial_indent else opts.subsequent_indent;
        const indent_w = if (first_output_line) init_w else sub_w;
        const avail: usize = if (opts.width > indent_w) opts.width - indent_w else 1;

        if (para.len == 0) {
            try out.appendSlice(alloc, std.mem.trimEnd(u8, indent, " \t"));
            first_output_line = false;
        } else if (visibleDisplayWidth(para) <= avail) {
            try out.appendSlice(alloc, indent);
            try out.appendSlice(alloc, para);
            first_output_line = false;
        } else {
            // Greedy word wrapping within `avail` columns.
            try out.appendSlice(alloc, indent);
            first_output_line = false;
            let cur_w: usize = 0;
            let cur_avail = avail;
            let wp: usize = 0;
            while (wp < para.len) {
                // Skip leading spaces after a wrap
                if (cur_w == 0) {
                    while (wp < para.len && para[wp] == ' ') wp += 1;
                    if (wp >= para.len) break;
                }
                const word_start = wp;
                while (wp < para.len && para[wp] != ' ') wp += 1;
                const word = para[word_start..wp];
                const word_w = visibleDisplayWidth(word);
                const space_w: usize = if (cur_w > 0) 1 else 0;

                if (cur_w > 0 && cur_w + space_w + word_w > cur_avail) {
                    try out.append(alloc, '\n');
                    try out.appendSlice(alloc, opts.subsequent_indent);
                    cur_w = 0;
                    cur_avail = if (opts.width > sub_w) opts.width - sub_w else 1;
                }
                if (cur_w > 0) {
                    try out.append(alloc, ' ');
                    cur_w += 1;
                }
                if (opts.break_words && word_w > cur_avail && cur_w == 0) {
                    // Break long word by codepoint
                    let cp_pos: usize = 0;
                    while (cp_pos < word.len) {
                        const d = decodeCodepoint(word, cp_pos);
                        const step: usize = if (d.len > 0) d.len else 1;
                        const cw: usize = @as(usize, charDisplayWidth(d.codepoint));
                        if (cur_w > 0 && cur_w + cw > cur_avail) {
                            try out.append(alloc, '\n');
                            try out.appendSlice(alloc, opts.subsequent_indent);
                            cur_w = 0;
                            cur_avail = if (opts.width > sub_w) opts.width - sub_w else 1;
                        }
                        const end_c = if (cp_pos + step <= word.len) cp_pos + step else word.len;
                        try out.appendSlice(alloc, word[cp_pos..end_c]);
                        cur_w += cw;
                        cp_pos = end_c;
                    }
                } else {
                    try out.appendSlice(alloc, word);
                    cur_w += word_w;
                }

                // Consume single space separator
                if (wp < para.len && para[wp] == ' ') wp += 1;
            }
        }

        if (para_end >= body.len) break;
        pos = para_end + 1;
    }

    if (has_trailing_nl) {
        try out.append(alloc, '\n');
    }
}

fn splitSourceLines(alloc: std.mem.Allocator, contents: MietteSpanContents): std.ArrayList(SourceLine)! {
    let lines: std.ArrayList(SourceLine) = std.ArrayList(SourceLine).empty;
    const data = contents.data();
    let line_num = contents.line() + 1;
    const base_offset = contents.span().offset();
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
        try lines.append(alloc, SourceLine {
            line_number: line_num,
            offset: base_offset + line_start,
            length: pos - line_start,
            text: data[line_start..text_end],
        });
        line_num += 1;
    }
    return lines;
}

fn splitLabelLines(alloc: std.mem.Allocator, raw: []const u8): std.ArrayList([]const u8)! {
    let parts: std.ArrayList([]const u8) = std.ArrayList([]const u8).empty;
    let pos: usize = 0;
    while (true) {
        let end = pos;
        while (end < raw.len && raw[end] != '\n') end += 1;
        try parts.append(alloc, raw[pos..end]);
        if (end >= raw.len) break;
        pos = end + 1;
    }
    return parts;
}

fn sortGraphicalLabels(items: []LabeledSpan) {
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

fn digitCount(n: usize): usize {
    if (n == 0) return 1;
    let v = n;
    let c: usize = 0;
    while (v > 0) : (v /= 10) {
        c += 1;
    }
    return c;
}

fn appendSpaces(alloc: std.mem.Allocator, out: *std.ArrayList(u8), count: usize): !void {
    for (i of 0..count) {
        * = i;
        try out.append(alloc, ' ');
    }
}

fn appendRepeatedStr(alloc: std.mem.Allocator, out: *std.ArrayList(u8), piece: []const u8, count: usize): !void {
    for (i of 0..count) {
        * = i;
        try out.appendSlice(alloc, piece);
    }
}

fn appendUsizeRaw(alloc: std.mem.Allocator, out: *std.ArrayList(u8), val: usize): !void {
    let buf: [32]u8 = undefined;
    const s = std.fmt.bufPrint(&buf, "{d}", .{val}) catch return;
    try out.appendSlice(alloc, s);
}

fn appendUsizeStyled(alloc: std.mem.Allocator, out: *std.ArrayList(u8), val: usize, st: Style): !void {
    let buf: [32]u8 = undefined;
    const s = std.fmt.bufPrint(&buf, "{d}", .{val}) catch return;
    try st.appendStyled(alloc, out, s);
}
