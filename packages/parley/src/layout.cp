import { ManagedVec } from "cap:col";
// Source: /data/dev/capsurf/vendor/parley/parley/src/layout/{mod,layout,line,line_break,alignment,data}.rs, builder.rs, context.rs, parley_engine/src/glyph.rs
// Core inline text layout engine: LayoutContext, RangedBuilder, LineBreaker, and Layout.
// Aligned with crates.io:parley 0.11.0.

import {
    GenericFamily,
    FontFamily,
    FontStack,
    FontWeight,
    FontStyle,
    LineHeight,
    OverflowWrap,
    WordBreak,
    WhiteSpaceCollapse,
    TextWrapMode,
    BaseDirection,
    Alignment,
    AlignmentOptions,
    IndentOptions,
    VerticalAlign,
    TextBrush,
    TextStyle,
    InlineBoxKind,
    InlineBox,
} from "./style.cp";

import {
    FontMetrics,
    FontContext,
} from "./fontique.cp";

import {
    DecodedChar,
    isCjkBreakable,
    isWhitespace,
    resolveBidiParagraph,
    reorderVisualRuns,
} from "./bidi.cp";

/// Positioned glyph with an offset, advance, and source cluster byte span.
@[Copy, Clone, PartialEq, Eq, Debug, Hash, Default]
pub struct Glyph {
    /// Font-specific glyph identifier.
    id: u16 = 0;
    /// Horizontal position of the glyph in layout coordinates.
    x: f32 = 0.0;
    /// Vertical baseline position of the glyph in layout coordinates.
    y: f32 = 0.0;
    /// Horizontal advance of the glyph in layout units.
    advance: f32 = 0.0;
    /// Inclusive start byte offset of the source text cluster.
    cluster_byte_start: usize = 0;
    /// Exclusive end byte offset of the source text cluster.
    cluster_byte_end: usize = 0;
}

/// Sequence of fully positioned glyphs sharing the same font, size, direction, and style.
@[Copy, Clone, Debug, Default]
pub struct GlyphRun {
    /// Resolved font identifier in `FontContext`, or `null` for fallback metrics.
    font_id: u32? = null;
    /// Font size in layout units.
    font_size: f32 = 16.0;
    /// Scaled font metrics for this run.
    metrics: FontMetrics = FontMetrics.fallback(16.0);
    /// Horizontal offset to the first glyph along the baseline.
    offset: f32 = 0.0;
    /// Total horizontal advance of all glyphs in this run.
    advance: f32 = 0.0;
    /// Slice of positioned glyphs belonging to this run.
    glyphs: []Glyph = [];
    /// Resolved text style applied to this run.
    style: TextStyle = TextStyle.default();
    /// `true` if the run's visual direction is right-to-left (odd BiDi level).
    is_rtl: bool = false;
    /// Resolved UAX #9 BiDi embedding level for this run.
    bidi_level: u8 = 0;
}

/// The computed position of an inline box within a layout.
@[Copy, Clone, PartialEq, Eq, Debug, Hash, Default]
pub struct PositionedInlineBox {
    /// The `InlineBox.id` of this box.
    id: u64 = 0;
    /// Horizontal x-coordinate of the box's left edge.
    x: f32 = 0.0;
    /// Vertical y-coordinate of the box's top edge.
    y: f32 = 0.0;
    /// Width of the box in layout units.
    width: f32 = 0.0;
    /// Height of the box in layout units.
    height: f32 = 0.0;
    /// Byte offset in the source text where this inline box is anchored.
    index: usize = 0;
    /// Vertical alignment mode used to position this box within its line.
    vertical_align: VerticalAlign = .Baseline;
}

/// The computed result of an item (glyph run or inline box) within a laid-out line.
@[Copy, Clone, Debug]
pub enum PositionedLayoutItem {
    /// A positioned run of shaped glyphs.
    GlyphRun: GlyphRun,
    /// A positioned inline box.
    InlineBox: PositionedInlineBox,
}

/// The cause of a line break at the end of a `Line`.
@[Copy, Clone, PartialEq, Eq, Debug, Hash, Default]
pub enum BreakReason {
    /// No line break occurred (end of text).
    None,
    /// Standard soft line break at a legal break opportunity.
    Regular,
    /// Forced line break caused by an explicit newline / segment break.
    Explicit,
    /// Emergency break inside an unbreakable word due to `OverflowWrap`.
    Emergency,
}

/// Reason that the incremental `LineBreaker` has yielded control flow.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum YieldData {
    /// Control flow was yielded because a line break occurred; payload is the committed line index.
    LineBreak: usize,
    /// Control flow was yielded because content exceeded the configured `max_height`; payload is `current_y`.
    MaxHeightExceeded: f32,
    /// Control flow was yielded because an inline box overflowed the available line advance; payload is `InlineBox.id`.
    InlineBoxBreak: u64,
}

/// Lower and upper bounds on layout width based on its contents.
@[Copy, Clone, PartialEq, Eq, Debug, Hash, Default]
pub struct ContentWidths {
    /// The minimum content width (width if all soft line-breaking opportunities are taken).
    min: f32 = 0.0;
    /// The maximum content width (width if no soft line-breaking opportunities are taken).
    max: f32 = 0.0;
}

/// Metrics information for a single laid-out line.
@[Copy, Clone, PartialEq, Eq, Debug, Hash, Default]
pub struct LineMetrics {
    /// Maximum typographic ascent across items on the line.
    ascent: f32 = 0.0;
    /// Maximum typographic descent across items on the line.
    descent: f32 = 0.0;
    /// Maximum extra leading across items on the line.
    leading: f32 = 0.0;
    /// The absolute line height in layout units.
    line_height: f32 = 0.0;
    /// Vertical y-coordinate of the line's baseline within the layout.
    baseline: f32 = 0.0;
    /// Horizontal offset for alignment and text-indent.
    offset: f32 = 0.0;
    /// Horizontal advance of the line's visible content (excluding trailing whitespace).
    advance: f32 = 0.0;
    /// Horizontal advance of trailing whitespace hanging at the end of the line.
    trailing_whitespace: f32 = 0.0;
    /// Minimum inline-axis coordinate of the line.
    min_coord: f32 = 0.0;
    /// Maximum inline-axis coordinate of the line.
    max_coord: f32 = 0.0;

    /// Returns the block-axis size (height) of the line.
    pub fn size(): f32 {
        return _.line_height;
    }
}

/// A single broken and visually ordered line in a `Layout`.
@[Copy, Clone, Debug, Default]
pub struct Line {
    /// Inclusive start byte offset in the source text covered by this line.
    text_start: usize = 0;
    /// Exclusive end byte offset in the source text covered by this line.
    text_end: usize = 0;
    /// Vertical and horizontal metrics for this line.
    metrics: LineMetrics = LineMetrics{};
    /// Visually ordered slice of glyph runs and inline boxes on this line.
    items: []PositionedLayoutItem = [];
    /// The cause of the line break terminating this line.
    break_reason: BreakReason = .None;
    /// `true` if this is the first line in the layout.
    is_first_line: bool = false;
    /// `true` if this is the last line in the layout.
    is_last_line: bool = false;

    /// Returns the number of positioned items in this line.
    pub fn itemCount(): usize {
        return _.items.len;
    }

    /// Returns `true` if this line contains no positioned items.
    pub fn isEmpty(): bool {
        return _.items.len == 0;
    }
}

/// Text style override applied over a half-open byte range `[start, end)` in `RangedBuilder`.
@[Copy, Clone, PartialEq, Eq, Debug, Hash, Default]
pub struct StyleRange {
    /// Inclusive start byte offset.
    start: usize = 0;
    /// Exclusive end byte offset.
    end: usize = 0;
    /// Style applied over `[start, end)`.
    style: TextStyle = TextStyle.default();
}

struct ShapedAtom {
    is_inline_box: bool = false;
    inline_box: InlineBox = InlineBox{};
    glyph: Glyph = Glyph{};
    font_id: u32? = null;
    font_size: f32 = 16.0;
    metrics: FontMetrics = FontMetrics.fallback(16.0);
    style: TextStyle = TextStyle.default();
    codepoint: u32 = 0;
    bidi_level: u8 = 0;
    is_whitespace: bool = false;
    is_newline: bool = false;
    is_cjk_breakable: bool = false;
    advance: f32 = 0.0;
    byte_start: usize = 0;
    byte_end: usize = 0;
}

fn isMonospaceStack(stack: FontStack): bool {
    const fams = stack.slice();
    if (fams.len == 0) return false;
    return switch (fams[0]) {
        .Generic => |g| g == .Monospace,
        .Named => false,
    };
}

fn computeIndentForLine(indent: f32, opts: IndentOptions, is_first: bool, after_explicit_break: bool): f32 {
    if (indent == 0.0) return 0.0;
    const is_indent_line = is_first || (opts.each_line && after_explicit_break);
    if (opts.hanging) {
        return if (is_indent_line) 0.0 else indent;
    }
    return if (is_indent_line) indent else 0.0;
}

fn computeInlineBoxY(
    va: VerticalAlign,
    box_height: f32,
    line_top: f32,
    line_bottom: f32,
    baseline: f32,
    line_ascent: f32,
    line_descent: f32
): f32 {
    return switch (va) {
        .Baseline => baseline - box_height,
        .Top => line_top,
        .Bottom => line_bottom - box_height,
        .Middle => baseline - (line_ascent * 0.5) - (box_height * 0.5),
        .TextTop => baseline - line_ascent,
        .TextBottom => baseline + line_descent - box_height,
        .Sub => baseline + (line_descent * 0.5) - box_height,
        .Super => baseline - (line_ascent * 0.5) - box_height,
        .Offset => |off| baseline - box_height - off,
    };
}

fn canMergeIntoRun(prev: *const GlyphRun, atom: *const ShapedAtom): bool {
    let same_font = false;
    if (a := prev.font_id) {
        if (b := atom.font_id) {
            same_font = (a == b);
        }
    } else {
        same_font = (atom.font_id == null);
    }
    return same_font
        && prev.font_size == atom.font_size
        && prev.bidi_level == atom.bidi_level
        && prev.style.brush.eql(atom.style.brush)
        && prev.style.underline == atom.style.underline
        && prev.style.strikethrough == atom.style.strikethrough;
}

/// Complete shaped and broken text layout holding lines, glyph runs, and inline boxes.
pub struct Layout {
    /// Allocator owning `text_buf`, `atoms`, `lines_list`, and per-line item/glyph slices.
    alloc: std.mem.Allocator;
    /// Copy of the source UTF-8 text buffer.
    text_buf: []u8 = [];
    /// Default text style used as the root strut for empty lines.
    default_style: TextStyle = TextStyle.default();
    /// Requested paragraph base direction.
    base_direction: BaseDirection = .Ltr;
    /// Resolved UAX #9 paragraph base embedding level (`0` = LTR, `1` = RTL).
    base_level: u8 = 0;
    /// First-line (or hanging/each-line) text indentation in layout units.
    text_indent: f32 = 0.0;
    /// Options controlling which lines receive `text_indent`.
    indent_options: IndentOptions = IndentOptions.default();
    /// Shaped atoms (glyphs, newlines, and inline boxes) in logical order.
    atoms: ManagedVec<ShapedAtom> = ManagedVec<ShapedAtom>.init(std.heap.page_allocator);
    /// Broken lines in visual block order.
    lines_list: ManagedVec<Line> = ManagedVec<Line>.init(std.heap.page_allocator);
    /// Computed layout width excluding trailing hanging whitespace.
    layout_width: f32 = 0.0;
    /// Computed layout width including trailing whitespace.
    full_width: f32 = 0.0;
    /// Total height of all broken lines.
    layout_height: f32 = 0.0;

    /// Creates an empty layout backed by `alloc`.
    pub static fn init(alloc: std.mem.Allocator): Layout {
        return Layout{
            alloc: alloc,
            atoms: ManagedVec<ShapedAtom>.init(alloc),
            lines_list: ManagedVec<Line>.init(alloc),
        };
    }

    /// Frees all broken lines and resets aggregate width/height metrics while retaining shaped atoms.
    pub fn clearLines(*_) {
        for (*ln of _.lines_list.items) {
            for (*it of ln.items) {
                switch (it) {
                    .GlyphRun => |*gr| {
                        if (gr.glyphs.len > 0) unsafe { _.alloc.free(gr.glyphs); }
                    },
                    .InlineBox => {},
                }
            }
            if (ln.items.len > 0) unsafe { _.alloc.free(ln.items); }
        }
        _.lines_list.clearRetainingCapacity();
        _.layout_width = 0.0;
        _.full_width = 0.0;
        _.layout_height = 0.0;
    }

    /// Clears lines, shaped atoms, and source text while retaining list capacity for reuse.
    pub fn reset(*_) {
        _.clearLines();
        _.atoms.clearRetainingCapacity();
        if (_.text_buf.len > 0) {
            unsafe { _.alloc.free(_.text_buf); }
            _.text_buf = [];
        }
        _.base_level = 0;
    }

    /// Releases all memory owned by this layout.
    pub fn deinit(*_) {
        _.reset();
        _.atoms.deinit();
        _.lines_list.deinit();
    }

    /// Sets the text-indent for the layout.
    ///
    /// Must be called before `breakAllLines` or `breakLines`.
    pub fn setTextIndent(*_, indent: f32, opts: IndentOptions) {
        _.text_indent = indent;
        _.indent_options = opts;
    }

    /// Returns the computed width of the layout excluding hanging trailing whitespace.
    pub fn width(): f32 {
        return _.layout_width;
    }

    /// Returns the computed width of the layout including trailing whitespace.
    pub fn fullWidth(): f32 {
        return _.full_width;
    }

    /// Returns the total height of the layout.
    pub fn height(): f32 {
        return _.layout_height;
    }

    /// Returns the number of broken lines in the layout.
    pub fn lineCount(): usize {
        return _.lines_list.items.len;
    }

    /// Returns `true` if the layout contains no broken lines.
    pub fn isEmpty(): bool {
        return _.lines_list.items.len == 0;
    }

    /// Returns the byte length of the source text stored in this layout.
    pub fn textLen(): usize {
        return _.text_buf.len;
    }

    /// Returns a read-only slice of all broken lines in the layout.
    pub fn lines(): []const Line {
        return _.lines_list.items;
    }

    /// Returns the line at `index`, or `null` if out of bounds.
    pub fn getLine(index: usize): Line? {
        if (index >= _.lines_list.items.len) return null;
        return _.lines_list.items[index];
    }

    /// Returns the y-offset of the baseline of the first line, or `null` if empty.
    pub fn firstBaseline(): f32? {
        if (_.lines_list.items.len == 0) return null;
        return _.lines_list.items[0].metrics.baseline;
    }

    /// Returns the y-offset of the baseline of the last line, or `null` if empty.
    pub fn lastBaseline(): f32? {
        const n = _.lines_list.items.len;
        if (n == 0) return null;
        return _.lines_list.items[n - 1].metrics.baseline;
    }

    /// Returns the resolved UAX #9 paragraph base embedding level.
    pub fn baseLevel(): u8 {
        return _.base_level;
    }

    /// Returns `true` if the dominant direction of the layout is right-to-left.
    pub fn isRtl(): bool {
        return (_.base_level & 1) == 1;
    }

    /// Calculates CSS min-content and max-content intrinsic widths.
    pub fn calculateContentWidths(indent_opts: IndentOptions): ContentWidths {
        let min_w: f32 = 0.0;
        let max_w: f32 = 0.0;

        let cur_word: f32 = 0.0;
        let cur_line: f32 = 0.0;
        let cur_line_trailing_ws: f32 = 0.0;
        let is_first_line = true;
        let after_explicit = false;
        let is_first_word_in_line = true;

        const n = _.atoms.items.len;
        let i: usize = 0;
        while (i < n) : (i += 1) {
            const atom = &_.atoms.items[i];
            if (atom.is_newline) {
                const line_indent = computeIndentForLine(_.text_indent, indent_opts, is_first_line, after_explicit);
                const eff_line = (cur_line - cur_line_trailing_ws) + line_indent;
                if (eff_line > max_w) max_w = eff_line;

                const word_indent = if (is_first_word_in_line) line_indent else 0.0;
                if (cur_word + word_indent > min_w) min_w = cur_word + word_indent;

                cur_word = 0.0;
                cur_line = 0.0;
                cur_line_trailing_ws = 0.0;
                is_first_line = false;
                after_explicit = true;
                is_first_word_in_line = true;
                continue;
            }

            if (atom.is_inline_box) {
                const line_indent = computeIndentForLine(_.text_indent, indent_opts, is_first_line, after_explicit);
                const word_indent = if (is_first_word_in_line) line_indent else 0.0;
                if (cur_word + word_indent > min_w) min_w = cur_word + word_indent;
                if (cur_word > 0.0) is_first_word_in_line = false;
                cur_word = 0.0;

                const box_indent = if (is_first_word_in_line) line_indent else 0.0;
                if (atom.advance + box_indent > min_w) min_w = atom.advance + box_indent;
                is_first_word_in_line = false;

                cur_line += atom.advance;
                cur_line_trailing_ws = 0.0;
                continue;
            }

            if (atom.is_whitespace) {
                const line_indent = computeIndentForLine(_.text_indent, indent_opts, is_first_line, after_explicit);
                const word_indent = if (is_first_word_in_line) line_indent else 0.0;
                if (cur_word + word_indent > min_w) min_w = cur_word + word_indent;
                if (cur_word > 0.0) is_first_word_in_line = false;
                cur_word = 0.0;

                cur_line += atom.advance;
                cur_line_trailing_ws += atom.advance;
                continue;
            }

            const break_every_char = atom.style.word_break == .BreakAll
                || atom.style.overflow_wrap == .Anywhere
                || (atom.is_cjk_breakable && atom.style.word_break != .KeepAll);

            if (break_every_char) {
                const line_indent = computeIndentForLine(_.text_indent, indent_opts, is_first_line, after_explicit);
                const word_indent = if (is_first_word_in_line) line_indent else 0.0;
                if (cur_word + word_indent > min_w) min_w = cur_word + word_indent;
                if (cur_word > 0.0) is_first_word_in_line = false;
                cur_word = 0.0;

                const char_indent = if (is_first_word_in_line) line_indent else 0.0;
                if (atom.advance + char_indent > min_w) min_w = atom.advance + char_indent;
                is_first_word_in_line = false;
            } else {
                cur_word += atom.advance;
            }

            cur_line += atom.advance;
            cur_line_trailing_ws = 0.0;
        }

        // Flush final word & line
        const final_indent = computeIndentForLine(_.text_indent, indent_opts, is_first_line, after_explicit);
        const eff_final_line = (cur_line - cur_line_trailing_ws) + final_indent;
        if (eff_final_line > max_w) max_w = eff_final_line;
        const final_word_indent = if (is_first_word_in_line) final_indent else 0.0;
        if (cur_word + final_word_indent > min_w) min_w = cur_word + final_word_indent;

        if (min_w > max_w) min_w = max_w;
        return ContentWidths{ min: min_w, max: max_w };
    }

    /// Creates an incremental `LineBreaker` supporting varying per-line available widths (e.g. CSS floats).
    pub fn breakLines(*_): LineBreaker {
        _.clearLines();
        return LineBreaker{
            layout: _,
            cursor: 0,
            current_y: 0.0,
            max_height: null,
            after_explicit_break: false,
            done: false,
        };
    }

    /// Breaks all lines with an optional uniform maximum line advance.
    pub fn breakAllLines(*_, max_advance: f32?): void! {
        let breaker = _.breakLines();
        while (true) {
            const yielded = try breaker.breakNext(max_advance);
            if (yielded == null) break;
        }
        breaker.finish();
    }

    /// Aligns all broken lines within `container_width` (or `layout.width()` if null).
    pub fn alignLines(*_, container_width: f32?, alignment: Alignment, opts: AlignmentOptions) {
        const target_w = container_width ?? _.layout_width;
        const is_rtl = _.isRtl();

        let prev_explicit = false;
        let li: usize = 0;
        while (li < _.lines_list.items.len) : (li += 1) {
            let line = &_.lines_list.items[li];
            const line_indent = computeIndentForLine(_.text_indent, _.indent_options, li == 0, prev_explicit);
            prev_explicit = line.break_reason == .Explicit;

            const eff_adv = line.metrics.advance;
            const total_used = eff_adv + line_indent;
            const remaining = target_w - total_used;

            // Resolve Start/End according to paragraph BiDi direction
            let resolved_align = alignment;
            if (alignment == .Start) {
                resolved_align = if (is_rtl) .Right else .Left;
            } else if (alignment == .End) {
                resolved_align = if (is_rtl) .Left else .Right;
            }

            if (!opts.align_when_overflowing && remaining < 0.0) {
                resolved_align = if (is_rtl) .Right else .Left;
            }

            if (resolved_align == .Justify) {
                const can_justify = !line.is_last_line
                    && line.break_reason != .Explicit
                    && remaining > 0.001;
                if (can_justify) {
                    if (justifyLine(line, line_indent, remaining)) {
                        line.metrics.offset = line_indent;
                        line.metrics.advance = eff_adv + remaining;
                        line.metrics.min_coord = line.metrics.offset;
                        line.metrics.max_coord = line.metrics.offset + line.metrics.advance;
                        continue;
                    }
                }
                resolved_align = if (is_rtl) .Right else .Left;
            }

            let new_offset: f32 = line_indent;
            switch (resolved_align) {
                .Left => {
                    new_offset = if (is_rtl) 0.0 else line_indent;
                },
                .Right => {
                    const right_indent = if (is_rtl) line_indent else 0.0;
                    new_offset = target_w - eff_adv - right_indent;
                },
                .Center => {
                    new_offset = (target_w - eff_adv) * 0.5;
                },
                else => {
                    new_offset = line_indent;
                },
            }

            const delta = new_offset - line.metrics.offset;
            if (delta != 0.0) {
                shiftLineItemsX(line, delta);
                line.metrics.offset = new_offset;
                line.metrics.min_coord = new_offset;
                line.metrics.max_coord = new_offset + eff_adv;
            }
        }
    }
}

fn shiftLineItemsX(line: *Line, delta: f32) {
    for (*item of line.items) {
        switch (item) {
            .GlyphRun => |*gr| {
                gr.offset += delta;
                for (*g of gr.glyphs) {
                    g.x += delta;
                }
            },
            .InlineBox => |*ib| {
                ib.x += delta;
            },
        }
    }
}

fn justifyLine(line: *Line, base_offset: f32, extra_space: f32): bool {
    // Count interior whitespace glyph gaps (or inter-glyph gaps if no spaces)
    let space_gaps: usize = 0;
    let total_glyphs: usize = 0;
    for (*item of line.items) {
        switch (item) {
            .GlyphRun => |*gr| {
                for (g of gr.glyphs) {
                    total_glyphs += 1;
                    if (g.id == 0x20 || (g.advance > 0.0 && g.cluster_byte_end == g.cluster_byte_start + 1 && g.id == 32)) {
                        space_gaps += 1;
                    }
                }
            },
            .InlineBox => {},
        }
    }

    // Distribute extra space evenly across whitespace gaps, falling back to inter-glyph gaps
    const use_spaces = space_gaps > 0;
    const gap_count = if (use_spaces) space_gaps else (if (total_glyphs > 1) total_glyphs - 1 else 0);
    if (gap_count == 0) return false;

    const per_gap = extra_space / (gap_count as f32);
    let pen_x = base_offset;
    let seen_glyphs: usize = 0;

    for (*item of line.items) {
        switch (item) {
            .GlyphRun => |*gr| {
                gr.offset = pen_x;
                const run_start_x = pen_x;
                for (*g of gr.glyphs) {
                    g.x = pen_x;
                    seen_glyphs += 1;
                    if (use_spaces) {
                        if (g.id == 0x20 || (g.advance > 0.0 && g.cluster_byte_end == g.cluster_byte_start + 1 && g.id == 32)) {
                            g.advance += per_gap;
                        }
                    } else if (seen_glyphs < total_glyphs) {
                        g.advance += per_gap;
                    }
                    pen_x += g.advance;
                }
                gr.advance = pen_x - run_start_x;
            },
            .InlineBox => |*ib| {
                ib.x = pen_x;
                pen_x += ib.width;
            },
        }
    }
    return true;
}

/// Incremental greedy line breaker over a shaped `Layout`.
pub struct LineBreaker {
    /// Target layout receiving broken lines.
    layout: *Layout;
    /// Current atom cursor index in `layout.atoms`.
    cursor: usize = 0;
    /// Accumulated vertical block-axis y-offset for the next line.
    current_y: f32 = 0.0;
    /// Optional maximum layout height before yielding `YieldData.MaxHeightExceeded`.
    max_height: f32? = null;
    /// `true` if the previous line ended with an explicit newline break.
    after_explicit_break: bool = false;
    /// `true` once all atoms have been consumed or `finish` has been called.
    done: bool = false;

    /// Configures an optional maximum cumulative height for subsequent `breakNext` calls.
    pub fn setMaxHeight(*_, h: f32?) {
        _.max_height = h;
    }

    /// Returns `true` if line breaking has completed.
    pub fn isDone(): bool {
        return _.done;
    }

    /// Breaks the next line with the given `max_advance` (null = unbounded).
    pub fn breakNext(*_, max_advance: f32?): YieldData?! {
        const atoms = _.layout.atoms.items;
        const n = atoms.len;

        if (_.done) return null;
        if (n == 0) {
            _.done = true;
            return null;
        }
        if (_.cursor >= n) {
            _.done = true;
            return null;
        }

        const is_first = _.layout.lines_list.items.len == 0;
        const line_indent = computeIndentForLine(
            _.layout.text_indent,
            _.layout.indent_options,
            is_first,
            _.after_explicit_break
        );

        const start_idx = _.cursor;
        let idx = start_idx;
        let cur_adv: f32 = 0.0;
        let last_break_idx: usize? = null;
        let break_reason: BreakReason = .None;
        let inline_box_overflow_id: u64? = null;

        while (idx < n) {
            const atom = &atoms[idx];
            if (atom.is_newline) {
                break_reason = .Explicit;
                idx += 1;
                break;
            }

            const no_wrap = atom.style.text_wrap_mode == .NoWrap;
            const limit: f32? = if (no_wrap) null else max_advance;

            // Check overflow before adding this atom (unless whitespace at end of line)
            if (lim := limit) {
                const eff_limit = lim - line_indent;
                if (!atom.is_whitespace && idx > start_idx && (cur_adv + atom.advance) > eff_limit + 0.0001) {
                    if (brk := last_break_idx) {
                        idx = brk;
                        break_reason = .Regular;
                        break;
                    }
                    // No regular break opportunity: check OverflowWrap
                    if (atom.style.overflow_wrap == .Anywhere || atom.style.overflow_wrap == .BreakWord) {
                        break_reason = .Emergency;
                        break;
                    }
                    // If current atom is an inline box, break right before it
                    if (atom.is_inline_box) {
                        inline_box_overflow_id = atom.inline_box.id;
                        break_reason = .Regular;
                        break;
                    }
                }
            }

            cur_adv += atom.advance;
            idx += 1;

            // Record legal break opportunities AFTER consuming atom
            if (atom.is_whitespace) {
                last_break_idx = idx;
            } else if (atom.is_inline_box) {
                last_break_idx = idx;
            } else if (atom.style.word_break == .BreakAll) {
                last_break_idx = idx;
            } else if (atom.is_cjk_breakable && atom.style.word_break != .KeepAll) {
                last_break_idx = idx;
            }
        }

        // Advance cursor
        _.cursor = idx;
        _.after_explicit_break = break_reason == .Explicit;

        // Exclude trailing explicit newline atom from visual items
        let vis_end = idx;
        if (break_reason == .Explicit && vis_end > start_idx && atoms[vis_end - 1].is_newline) {
            vis_end -= 1;
        }

        const line = try _.buildLine(start_idx, vis_end, line_indent, break_reason, is_first);

        // Check max_height limit
        if (mh := _.max_height) {
            if (_.current_y + line.metrics.line_height > mh && _.layout.lines_list.items.len > 0) {
                // Free line items and yield MaxHeightExceeded
                for (*it of line.items) {
                    switch (it) {
                        .GlyphRun => |*gr| {
                            if (gr.glyphs.len > 0) unsafe { _.layout.alloc.free(gr.glyphs); }
                        },
                        .InlineBox => {},
                    }
                }
                if (line.items.len > 0) unsafe { _.layout.alloc.free(line.items); }
                _.done = true;
                return YieldData{ MaxHeightExceeded: _.current_y };
            }
        }

        const line_idx = _.layout.lines_list.items.len;
        _.current_y += line.metrics.line_height;
        try _.layout.lines_list.push(line);

        if (_.cursor >= n) {
            _.done = true;
        }

        if (ib_id := inline_box_overflow_id) {
            return YieldData{ InlineBoxBreak: ib_id };
        }
        return YieldData{ LineBreak: line_idx };
    }

    fn buildLine(
        *_,
        start_idx: usize,
        end_idx: usize,
        line_indent: f32,
        break_reason: BreakReason,
        is_first: bool
    ): Line! {
        const alloc = _.layout.alloc;
        const atoms = _.layout.atoms.items;
        const count = end_idx - start_idx;

        // Compute trailing whitespace advance
        let trimmed_end = end_idx;
        let trailing_ws: f32 = 0.0;
        while (trimmed_end > start_idx && atoms[trimmed_end - 1].is_whitespace) {
            trimmed_end -= 1;
            trailing_ws += atoms[trimmed_end].advance;
        }

        // Compute vertical line metrics across all atoms on this line
        let max_ascent: f32 = 0.0;
        let max_descent: f32 = 0.0;
        let max_leading: f32 = 0.0;
        let max_line_height: f32 = 0.0;

        let text_start: usize = if (count > 0) atoms[start_idx].byte_start else 0;
        let text_end: usize = if (count > 0) atoms[end_idx - 1].byte_end else text_start;

        let k = start_idx;
        while (k < end_idx) : (k += 1) {
            const a = &atoms[k];
            if (a.is_inline_box) {
                if (a.inline_box.height > max_ascent) {
                    max_ascent = a.inline_box.height;
                }
                if (a.inline_box.height > max_line_height) {
                    max_line_height = a.inline_box.height;
                }
            } else {
                const m = a.metrics;
                const lh = a.style.line_height.resolve(a.font_size, m.line_height);
                const extra_lead = if (lh > (m.ascent + m.descent)) (lh - m.ascent - m.descent) else 0.0;
                if (m.ascent > max_ascent) max_ascent = m.ascent;
                if (m.descent > max_descent) max_descent = m.descent;
                if (extra_lead > max_leading) max_leading = extra_lead;
                if (lh > max_line_height) max_line_height = lh;
            }
        }

        if (max_line_height == 0.0) {
            const fm = FontMetrics.fallback(_.layout.default_style.font_size);
            max_ascent = fm.ascent;
            max_descent = fm.descent;
            max_leading = fm.leading;
            max_line_height = _.layout.default_style.line_height.resolve(_.layout.default_style.font_size, fm.line_height);
        }
        const natural_lh = max_ascent + max_descent + max_leading;
        if (natural_lh > max_line_height) max_line_height = natural_lh;

        const line_top = _.current_y;
        const line_bottom = line_top + max_line_height;
        const half_leading = (max_line_height - (max_ascent + max_descent)) * 0.5;
        const baseline = line_top + (if (half_leading > 0.0) half_leading else 0.0) + max_ascent;

        // Visual BiDi reordering (UAX #9 L2) over non-trailing-whitespace atoms
        const vis_count = trimmed_end - start_idx;
        let items_list = ManagedVec<PositionedLayoutItem>.init(alloc);

        let pen_x = line_indent;

        if (vis_count > 0) {
            let line_levels = try unsafe { alloc.alloc(u8, vis_count) };
            defer { unsafe { alloc.free(line_levels); } }
            let li: usize = 0;
            while (li < vis_count) : (li += 1) {
                line_levels[li] = atoms[start_idx + li].bidi_level;
            }

            const vis_order = try reorderVisualRuns(alloc, line_levels);
            defer { unsafe { alloc.free(vis_order); } }

            // Build merged GlyphRuns and PositionedInlineBoxes in visual order
            let glyph_buf = ManagedVec<Glyph>.init(alloc);
            let active_run: GlyphRun? = null;

            let vi: usize = 0;
            while (vi < vis_count) : (vi += 1) {
                const a = &atoms[start_idx + vis_order[vi]];
                if (a.is_inline_box) {
                    // Flush pending GlyphRun
                    if (ar := active_run) {
                        let finished = ar;
                        const gslice = try unsafe { alloc.alloc(Glyph, glyph_buf.items.len) };
                        @memcpy(gslice, glyph_buf.items);
                        finished.glyphs = gslice;
                        try items_list.push(PositionedLayoutItem{ GlyphRun: finished });
                        glyph_buf.clearRetainingCapacity();
                        active_run = null;
                    }
                    const ib_y = computeInlineBoxY(
                        a.inline_box.vertical_align,
                        a.inline_box.height,
                        line_top,
                        line_bottom,
                        baseline,
                        max_ascent,
                        max_descent
                    );
                    try items_list.push(PositionedLayoutItem{
                        InlineBox: PositionedInlineBox{
                            id: a.inline_box.id,
                            x: pen_x,
                            y: ib_y,
                            width: a.inline_box.width,
                            height: a.inline_box.height,
                            index: a.inline_box.index,
                            vertical_align: a.inline_box.vertical_align,
                        },
                    });
                    pen_x += a.inline_box.width;
                } else {
                    if (ar := active_run) {
                        if (!canMergeIntoRun(&ar, a)) {
                            let finished = ar;
                            const gslice = try unsafe { alloc.alloc(Glyph, glyph_buf.items.len) };
                            @memcpy(gslice, glyph_buf.items);
                            finished.glyphs = gslice;
                            try items_list.push(PositionedLayoutItem{ GlyphRun: finished });
                            glyph_buf.clearRetainingCapacity();
                            active_run = null;
                        }
                    }
                    if (active_run == null) {
                        active_run = GlyphRun{
                            font_id: a.font_id,
                            font_size: a.font_size,
                            metrics: a.metrics,
                            offset: pen_x,
                            advance: 0.0,
                            glyphs: [],
                            style: a.style,
                            is_rtl: (a.bidi_level & 1) == 1,
                            bidi_level: a.bidi_level,
                        };
                    }
                    let g = a.glyph;
                    g.x = pen_x;
                    g.y = baseline;
                    g.advance = a.advance;
                    try glyph_buf.push(g);
                    pen_x += a.advance;
                    active_run.?.advance += a.advance;
                }
            }

            if (ar := active_run) {
                let finished = ar;
                const gslice = try unsafe { alloc.alloc(Glyph, glyph_buf.items.len) };
                @memcpy(gslice, glyph_buf.items);
                finished.glyphs = gslice;
                try items_list.push(PositionedLayoutItem{ GlyphRun: finished });
                glyph_buf.clearRetainingCapacity();
            }
        }

        const eff_advance = pen_x - line_indent;
        const items_slice = try unsafe { alloc.alloc(PositionedLayoutItem, items_list.items.len) };
        if (items_list.items.len > 0) {
            @memcpy(items_slice, items_list.items);
        }
        items_list.deinit();

        return Line{
            text_start: text_start,
            text_end: text_end,
            metrics: LineMetrics{
                ascent: max_ascent,
                descent: max_descent,
                leading: max_leading,
                line_height: max_line_height,
                baseline: baseline,
                offset: line_indent,
                advance: eff_advance,
                trailing_whitespace: trailing_ws,
                min_coord: line_indent,
                max_coord: line_indent + eff_advance,
            },
            items: items_slice,
            break_reason: break_reason,
            is_first_line: is_first,
            is_last_line: false,
        };
    }

    /// Finalizes line breaking and updates aggregate Layout width/fullWidth/height metrics.
    pub fn finish(*_) {
        const lines = _.layout.lines_list.items;
        let max_w: f32 = 0.0;
        let max_full_w: f32 = 0.0;
        let total_h: f32 = 0.0;

        let i: usize = 0;
        while (i < lines.len) : (i += 1) {
            let ln = &lines[i];
            if (i + 1 == lines.len) {
                ln.is_last_line = true;
            }
            const w = ln.metrics.offset + ln.metrics.advance;
            const fw = w + ln.metrics.trailing_whitespace;
            if (w > max_w) max_w = w;
            if (fw > max_full_w) max_full_w = fw;
            total_h += ln.metrics.line_height;
        }
        _.layout.layout_width = max_w;
        _.layout.full_width = max_full_w;
        _.layout.layout_height = total_h;
        _.done = true;
    }
}

/// Builder for constructing a text `Layout` with ranged style attributes and inline boxes.
pub struct RangedBuilder {
    /// Allocator owning `style_ranges` and `inline_boxes`.
    alloc: std.mem.Allocator;
    /// Paragraph base direction used for UAX #9 BiDi resolution.
    base_direction: BaseDirection = .Ltr;
    /// Default text style applied where no style range overrides it.
    default_style: TextStyle = TextStyle.default();
    /// Queued ranged style overrides applied in push order.
    style_ranges: ManagedVec<StyleRange> = ManagedVec<StyleRange>.init(std.heap.page_allocator);
    /// Queued inline boxes anchored by byte offset.
    inline_boxes: ManagedVec<InlineBox> = ManagedVec<InlineBox>.init(std.heap.page_allocator);

    /// Releases memory owned by this builder.
    pub fn deinit(*_) {
        _.style_ranges.deinit();
        _.inline_boxes.deinit();
    }

    /// Sets the paragraph's base direction.
    pub fn setBaseDirection(*_, dir: BaseDirection) {
        _.base_direction = dir;
    }

    /// Sets the default text style covering the full text range.
    pub fn pushDefaultStyle(*_, style: TextStyle) {
        _.default_style = style;
    }

    /// Pushes a style override for the half-open byte range `[start, end)`.
    pub fn pushStyleRange(*_, start: usize, end: usize, style: TextStyle): void! {
        if (start >= end) return;
        try _.style_ranges.push(StyleRange{
            start: start,
            end: end,
            style: style,
        });
    }

    /// Adds an inline box anchored at `ibox.index`.
    pub fn pushInlineBox(*_, ibox: InlineBox): void! {
        try _.inline_boxes.push(ibox);
    }

    fn resolveStyleAt(byte_pos: usize): TextStyle {
        let resolved = _.default_style;
        for (sr of _.style_ranges.items) {
            if (byte_pos >= sr.start && byte_pos < sr.end) {
                resolved = sr.style;
            }
        }
        return resolved;
    }

    /// Shapes text and inline boxes into `layout` using `font_ctx`.
    pub fn buildInto(*_, font_ctx: *const FontContext, text: []const u8, layout: *Layout): void! {
        layout.reset();
        layout.default_style = _.default_style;
        layout.base_direction = _.base_direction;

        if (text.len > 0) {
            const copy = try unsafe { layout.alloc.alloc(u8, text.len) };
            @memcpy(copy, text);
            layout.text_buf = copy;
        }

        let bidi = try resolveBidiParagraph(layout.alloc, text, _.base_direction);
        defer bidi.deinit();
        layout.base_level = bidi.base_level;

        // Sort inline boxes by index (insertion sort)
        let boxes = _.inline_boxes.items;
        let bi: usize = 1;
        while (bi < boxes.len) : (bi += 1) {
            const key = boxes[bi];
            let j = bi;
            while (j > 0 && boxes[j - 1].index > key.index) : (j -= 1) {
                boxes[j] = boxes[j - 1];
            }
            boxes[j] = key;
        }

        let next_box_idx: usize = 0;
        let prev_was_ws = false;
        let prev_font_id: u32? = null;
        let prev_glyph_id: u16 = 0;

        let ci: usize = 0;
        while (ci < bidi.chars.len) : (ci += 1) {
            const dc = bidi.chars[ci];
            const lvl = bidi.levels[ci];

            // Insert any inline boxes anchored at or before dc.byte_start
            while (next_box_idx < boxes.len && boxes[next_box_idx].index <= dc.byte_start) {
                const ib = boxes[next_box_idx];
                try layout.atoms.push(ShapedAtom{
                    is_inline_box: true,
                    inline_box: ib,
                    bidi_level: layout.base_level,
                    advance: ib.width,
                    byte_start: ib.index,
                    byte_end: ib.index,
                });
                next_box_idx += 1;
                prev_was_ws = false;
                prev_glyph_id = 0;
            }

            const style = _.resolveStyleAt(dc.byte_start);
            let cp = dc.cp;
            const is_nl = (cp == 0x0A || cp == 0x0D);
            const is_ws_raw = isWhitespace(cp);

            // Handle WhiteSpaceCollapse
            if (is_nl) {
                if (cp == 0x0D) continue;
                switch (style.white_space_collapse) {
                    .Collapse => {
                        if (prev_was_ws) continue;
                        cp = 0x20;
                    },
                    .Preserve, .PreserveBreaks => {
                        try layout.atoms.push(ShapedAtom{
                            is_inline_box: false,
                            style: style,
                            codepoint: 0x0A,
                            bidi_level: lvl,
                            is_newline: true,
                            advance: 0.0,
                            byte_start: dc.byte_start,
                            byte_end: dc.byte_end,
                        });
                        prev_was_ws = false;
                        prev_glyph_id = 0;
                        continue;
                    },
                }
            }

            const is_ws = isWhitespace(cp);
            if (is_ws) {
                if (style.white_space_collapse == .Collapse || style.white_space_collapse == .PreserveBreaks) {
                    if (prev_was_ws) continue;
                    cp = 0x20;
                }
                prev_was_ws = true;
            } else {
                prev_was_ws = false;
            }

            const fid = font_ctx.resolveFont(style.font_stack, style.font_weight, style.font_style, cp);
            const metrics = font_ctx.scaledMetrics(fid, style.font_size);
            const gm = font_ctx.measureGlyph(fid, style.font_size, cp, isMonospaceStack(style.font_stack));

            let kern: f32 = 0.0;
            if (prev_glyph_id != 0 && fid != null && prev_font_id != null && fid.? == prev_font_id.?) {
                kern = font_ctx.measureKerning(fid, style.font_size, prev_glyph_id, gm.glyph_id);
            }

            let adv = gm.advance + kern + style.letter_spacing;
            if (is_ws) adv += style.word_spacing;
            if (adv < 0.0) adv = 0.0;

            try layout.atoms.push(ShapedAtom{
                is_inline_box: false,
                glyph: Glyph{
                    id: if (is_ws && gm.is_fallback) 0x20 else gm.glyph_id,
                    x: 0.0,
                    y: 0.0,
                    advance: adv,
                    cluster_byte_start: dc.byte_start,
                    cluster_byte_end: dc.byte_end,
                },
                font_id: fid,
                font_size: style.font_size,
                metrics: metrics,
                style: style,
                codepoint: cp,
                bidi_level: lvl,
                is_whitespace: is_ws,
                is_newline: false,
                is_cjk_breakable: isCjkBreakable(cp),
                advance: adv,
                byte_start: dc.byte_start,
                byte_end: dc.byte_end,
            });

            prev_font_id = fid;
            prev_glyph_id = gm.glyph_id;
        }

        // Flush remaining trailing inline boxes
        while (next_box_idx < boxes.len) : (next_box_idx += 1) {
            const ib = boxes[next_box_idx];
            try layout.atoms.push(ShapedAtom{
                is_inline_box: true,
                inline_box: ib,
                bidi_level: layout.base_level,
                advance: ib.width,
                byte_start: ib.index,
                byte_end: ib.index,
            });
        }
    }

    /// Allocates a new `Layout`, shapes `text` into it using `font_ctx`, and returns it.
    pub fn build(*_, font_ctx: *const FontContext, text: []const u8): Layout! {
        let layout = Layout.init(_.alloc);
        errdefer layout.deinit();
        try _.buildInto(font_ctx, text, &layout);
        return layout;
    }
}

/// Shared context used when constructing text layouts.
///
/// Designed to be reused across layouts to create `RangedBuilder` instances.
pub struct LayoutContext {
    /// Allocator passed to created layout builders.
    alloc: std.mem.Allocator;

    /// Initializes a `LayoutContext` with `alloc`.
    pub static fn init(alloc: std.mem.Allocator): LayoutContext {
        return LayoutContext{ alloc: alloc };
    }

    /// Releases resources associated with this context.
    pub fn deinit(*_) {}

    /// Creates a ranged style layout builder with the given paragraph `base_dir`.
    pub fn rangedBuilder(base_dir: BaseDirection): RangedBuilder {
        return RangedBuilder{
            alloc: _.alloc,
            base_direction: base_dir,
            default_style: TextStyle.default(),
            style_ranges: ManagedVec<StyleRange>.init(_.alloc),
            inline_boxes: ManagedVec<InlineBox>.init(_.alloc),
        };
    }
}
