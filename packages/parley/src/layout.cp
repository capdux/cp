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

pub struct Glyph {
    id: u16 = 0;
    x: f32 = 0.0;
    y: f32 = 0.0;
    advance: f32 = 0.0;
    cluster_byte_start: usize = 0;
    cluster_byte_end: usize = 0;
}

pub struct GlyphRun {
    font_id: u32? = null;
    font_size: f32 = 16.0;
    metrics: FontMetrics = FontMetrics.fallback(16.0);
    offset: f32 = 0.0;
    advance: f32 = 0.0;
    glyphs: []Glyph = [];
    style: TextStyle = TextStyle.default();
    is_rtl: bool = false;
    bidi_level: u8 = 0;
}

pub struct PositionedInlineBox {
    id: u64 = 0;
    x: f32 = 0.0;
    y: f32 = 0.0;
    width: f32 = 0.0;
    height: f32 = 0.0;
    index: usize = 0;
    vertical_align: VerticalAlign = .Baseline;
}

pub enum PositionedLayoutItem {
    GlyphRun: GlyphRun,
    InlineBox: PositionedInlineBox,
}

pub enum BreakReason {
    None,
    Regular,
    Explicit,
    Emergency,
}

pub enum YieldData {
    LineBreak: usize,
    MaxHeightExceeded: f32,
    InlineBoxBreak: u64,
}

pub struct ContentWidths {
    min: f32 = 0.0;
    max: f32 = 0.0;
}

pub struct LineMetrics {
    ascent: f32 = 0.0;
    descent: f32 = 0.0;
    leading: f32 = 0.0;
    line_height: f32 = 0.0;
    baseline: f32 = 0.0;
    offset: f32 = 0.0;
    advance: f32 = 0.0;
    trailing_whitespace: f32 = 0.0;
    min_coord: f32 = 0.0;
    max_coord: f32 = 0.0;
}

pub struct Line {
    text_start: usize = 0;
    text_end: usize = 0;
    metrics: LineMetrics = LineMetrics{};
    items: []PositionedLayoutItem = [];
    break_reason: BreakReason = .None;
    is_first_line: bool = false;
    is_last_line: bool = false;
}

pub struct StyleRange {
    start: usize = 0;
    end: usize = 0;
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

pub struct Layout {
    alloc: std.mem.Allocator;
    text_buf: []u8 = [];
    default_style: TextStyle = TextStyle.default();
    base_direction: BaseDirection = .Ltr;
    base_level: u8 = 0;
    text_indent: f32 = 0.0;
    indent_options: IndentOptions = IndentOptions.default();
    atoms: std.ArrayListUnmanaged(ShapedAtom) = .empty;
    lines_list: std.ArrayListUnmanaged(Line) = .empty;
    layout_width: f32 = 0.0;
    full_width: f32 = 0.0;
    layout_height: f32 = 0.0;

    pub static fn init(alloc: std.mem.Allocator): Layout {
        return Layout{
            alloc: alloc,
            atoms: .empty,
            lines_list: .empty,
        };
    }

    pub fn clearLines(*_) {
        for (*ln of _.lines_list.items) {
            for (*it of ln.items) {
                switch (it) {
                    .GlyphRun => |*gr| {
                        if (gr.glyphs.len > 0) _.alloc.free(gr.glyphs);
                    },
                    .InlineBox => {},
                }
            }
            if (ln.items.len > 0) _.alloc.free(ln.items);
        }
        _.lines_list.clearRetainingCapacity();
        _.layout_width = 0.0;
        _.full_width = 0.0;
        _.layout_height = 0.0;
    }

    pub fn reset(*_) {
        _.clearLines();
        _.atoms.clearRetainingCapacity();
        if (_.text_buf.len > 0) {
            _.alloc.free(_.text_buf);
            _.text_buf = [];
        }
        _.base_level = 0;
    }

    pub fn deinit(*_) {
        _.reset();
        _.atoms.deinit(_.alloc);
        _.lines_list.deinit(_.alloc);
    }

    pub fn setTextIndent(*_, indent: f32, opts: IndentOptions) {
        _.text_indent = indent;
        _.indent_options = opts;
    }

    pub fn width(): f32 {
        return _.layout_width;
    }

    pub fn fullWidth(): f32 {
        return _.full_width;
    }

    pub fn height(): f32 {
        return _.layout_height;
    }

    pub fn lineCount(): usize {
        return _.lines_list.items.len;
    }

    pub fn lines(): []const Line {
        return _.lines_list.items;
    }

    pub fn baseLevel(): u8 {
        return _.base_level;
    }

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

    /// Creates an incremental LineBreaker supporting varying per-line available widths (e.g. CSS floats).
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

    // Also detect whitespace glyphs by checking if any space exists via cluster width heuristic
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

pub struct LineBreaker {
    layout: *Layout;
    cursor: usize = 0;
    current_y: f32 = 0.0;
    max_height: f32? = null;
    after_explicit_break: bool = false;
    done: bool = false;

    pub fn setMaxHeight(*_, h: f32?) {
        _.max_height = h;
    }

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
                            if (gr.glyphs.len > 0) _.layout.alloc.free(gr.glyphs);
                        },
                        .InlineBox => {},
                    }
                }
                if (line.items.len > 0) _.layout.alloc.free(line.items);
                _.done = true;
                return YieldData{ MaxHeightExceeded: _.current_y };
            }
        }

        const line_idx = _.layout.lines_list.items.len;
        _.current_y += line.metrics.line_height;
        try _.layout.lines_list.append(_.layout.alloc, line);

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
        let items_list: std.ArrayListUnmanaged(PositionedLayoutItem) = .empty;
        errdefer items_list.deinit(alloc);

        let pen_x = line_indent;

        if (vis_count > 0) {
            let line_levels = try alloc.alloc(u8, vis_count);
            defer alloc.free(line_levels);
            let li: usize = 0;
            while (li < vis_count) : (li += 1) {
                line_levels[li] = atoms[start_idx + li].bidi_level;
            }

            const vis_order = try reorderVisualRuns(alloc, line_levels);
            defer alloc.free(vis_order);

            // Build merged GlyphRuns and PositionedInlineBoxes in visual order
            let glyph_buf: std.ArrayListUnmanaged(Glyph) = .empty;
            defer glyph_buf.deinit(alloc);
            let active_run: GlyphRun? = null;

            let vi: usize = 0;
            while (vi < vis_count) : (vi += 1) {
                const a = &atoms[start_idx + vis_order[vi]];
                if (a.is_inline_box) {
                    // Flush pending GlyphRun
                    if (ar := active_run) {
                        let finished = ar;
                        const gslice = try alloc.alloc(Glyph, glyph_buf.items.len);
                        @memcpy(gslice, glyph_buf.items);
                        finished.glyphs = gslice;
                        try items_list.append(alloc, PositionedLayoutItem{ GlyphRun: finished });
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
                    try items_list.append(alloc, PositionedLayoutItem{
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
                            const gslice = try alloc.alloc(Glyph, glyph_buf.items.len);
                            @memcpy(gslice, glyph_buf.items);
                            finished.glyphs = gslice;
                            try items_list.append(alloc, PositionedLayoutItem{ GlyphRun: finished });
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
                    try glyph_buf.append(alloc, g);
                    pen_x += a.advance;
                    active_run.?.advance += a.advance;
                }
            }

            if (ar := active_run) {
                let finished = ar;
                const gslice = try alloc.alloc(Glyph, glyph_buf.items.len);
                @memcpy(gslice, glyph_buf.items);
                finished.glyphs = gslice;
                try items_list.append(alloc, PositionedLayoutItem{ GlyphRun: finished });
                glyph_buf.clearRetainingCapacity();
            }
        }

        const eff_advance = pen_x - line_indent;
        const items_slice = try alloc.alloc(PositionedLayoutItem, items_list.items.len);
        if (items_list.items.len > 0) {
            @memcpy(items_slice, items_list.items);
        }
        items_list.deinit(alloc);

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

pub struct RangedBuilder {
    alloc: std.mem.Allocator;
    base_direction: BaseDirection = .Ltr;
    default_style: TextStyle = TextStyle.default();
    style_ranges: std.ArrayListUnmanaged(StyleRange) = .empty;
    inline_boxes: std.ArrayListUnmanaged(InlineBox) = .empty;

    pub fn deinit(*_) {
        _.style_ranges.deinit(_.alloc);
        _.inline_boxes.deinit(_.alloc);
    }

    pub fn setBaseDirection(*_, dir: BaseDirection) {
        _.base_direction = dir;
    }

    pub fn pushDefaultStyle(*_, style: TextStyle) {
        _.default_style = style;
    }

    pub fn pushStyleRange(*_, start: usize, end: usize, style: TextStyle): void! {
        if (start >= end) return;
        try _.style_ranges.append(_.alloc, StyleRange{
            start: start,
            end: end,
            style: style,
        });
    }

    pub fn pushInlineBox(*_, ibox: InlineBox): void! {
        try _.inline_boxes.append(_.alloc, ibox);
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
            const copy = try layout.alloc.alloc(u8, text.len);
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
                try layout.atoms.append(layout.alloc, ShapedAtom{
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
                        try layout.atoms.append(layout.alloc, ShapedAtom{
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

            try layout.atoms.append(layout.alloc, ShapedAtom{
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
            try layout.atoms.append(layout.alloc, ShapedAtom{
                is_inline_box: true,
                inline_box: ib,
                bidi_level: layout.base_level,
                advance: ib.width,
                byte_start: ib.index,
                byte_end: ib.index,
            });
        }
    }
}

pub struct LayoutContext {
    alloc: std.mem.Allocator;

    pub static fn init(alloc: std.mem.Allocator): LayoutContext {
        return LayoutContext{ alloc: alloc };
    }

    pub fn deinit(*_) {}

    pub fn rangedBuilder(base_dir: BaseDirection): RangedBuilder {
        return RangedBuilder{
            alloc: _.alloc,
            base_direction: base_dir,
            default_style: TextStyle.default(),
            style_ranges: .empty,
            inline_boxes: .empty,
        };
    }
}
