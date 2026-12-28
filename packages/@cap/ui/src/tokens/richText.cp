// Origin: Ported from _ref/blood/pkg/ui/tokens/rich_text.blood (MIT, anomalyco/blood, commit 302a713fa5f2)
// Pure integer (`Pt64`, 1/64 logical point) rich-text layout kernel: styled UTF-8 spans,
// indivisible inline atoms, deterministic line breaking (`Words`, `NoWrap`, `Anywhere`),
// overflow clipping/ellipsis/fade (`Clip`, `EllipsisEnd`, `EllipsisStart`, `EllipsisMiddle`,
// `FadeEnd`), order-independent `.Baseline` alignment, UAX #9 BiDi RTL line reordering (reusing
// `types.cp` -> `field/offsets.cp` & `cap:unicode`), and zero-allocation warm relayouts.

import std from "std";
import { ManagedVec, OwnedBytes, RaiiColError } from "cap:col";
import { decodeUtf8Lossy } from "cap:unicode";
import {
    BIDI_AL, BIDI_CLASS_MASK, BIDI_CS, BIDI_ES, BIDI_L, BIDI_NONE, BIDI_ON, BIDI_R, BidiCluster,
    Pt64, bidiClass, bidiPackClass, bidiReorderByLevels, bidiResolveImplicitFrom, clusterEndBounded,
    isBreakWhitespace, reverseSlice, scalarCount,
} from "./types.cp";
import { FontSlot, TOK_INK_TEXT, TokColor } from "./theme.cp";

// ============================================================================
// Constants, Enums & Style/Metrics/Item Records
// ============================================================================

pub const TEXT_FLAG_NONE: u8 = 0;
pub const TEXT_FLAG_ITALIC: u8 = 1;
pub const TEXT_FLAG_UNDERLINE: u8 = 2;
pub const TEXT_FLAG_STRIKETHROUGH: u8 = 4;
pub const TEXT_FLAG_TABULAR_NUMS: u8 = 8;
pub const RICH_ELLIPSIS: string = "…";

pub enum TextOverflow {
    Clip,
    EllipsisEnd,
    EllipsisStart,
    EllipsisMiddle,
    FadeEnd: u32,

    static fn fadeEnd(width: u32): TextOverflow { return TextOverflow{ .FadeEnd = width }; }

    fn isClipOrFade(): bool {
        switch (_) {
            .Clip => return true,
            .FadeEnd _ => return true,
            else => return false,
        }
    }

    fn isEllipsisEnd(): bool {
        switch (_) {
            .EllipsisEnd => return true,
            else => return false,
        }
    }
}

pub enum TextDirection: u8 { Auto = 0, Ltr = 1, Rtl = 2 }
pub enum TextWrap: u8 { Words = 0, NoWrap = 1, Anywhere = 2 }
pub enum RichTextAlign: u8 { Start = 0, Center = 1, End = 2 }
pub enum AtomAlign: u8 { Baseline = 0, Center = 1, Top = 2, Bottom = 3 }

/// Style descriptor for a `RichDoc` span or paragraph (`doc.styles[0]` governs paragraph layout).
pub struct TextStyle {
    size: Pt64 = Pt64{ raw: 896 },
    line_height: Pt64 = Pt64{ raw: 0 },
    letter_spacing: Pt64 = Pt64{ raw: 0 },
    color: TokColor = TOK_INK_TEXT,
    font: FontSlot = FontSlot.Ui,
    max_lines: u16 = 0,
    weight: u16 = 400,
    overflow: TextOverflow = TextOverflow.Clip,
    wrap: TextWrap = TextWrap.Words,
    text_align: RichTextAlign = RichTextAlign.Start,
    direction: TextDirection = TextDirection.Ltr,
    flags: u8 = TEXT_FLAG_NONE,

    static fn defaultStyle(): TextStyle { return TextStyle{}; }
    fn hasFlag(flag: u8): bool { return (_.flags & flag) == flag; }
    fn isItalic(): bool { return (_.flags & TEXT_FLAG_ITALIC) != 0; }
    fn isUnderline(): bool { return (_.flags & TEXT_FLAG_UNDERLINE) != 0; }
    fn isStrikethrough(): bool { return (_.flags & TEXT_FLAG_STRIKETHROUGH) != 0; }
    fn isTabularNums(): bool { return (_.flags & TEXT_FLAG_TABULAR_NUMS) != 0; }
    fn withFlag(flag: u8): TextStyle {
        return TextStyle{
            size: _.size, line_height: _.line_height, letter_spacing: _.letter_spacing, color: _.color,
            font: _.font, max_lines: _.max_lines, weight: _.weight, overflow: _.overflow,
            wrap: _.wrap, text_align: _.text_align, direction: _.direction, flags: _.flags | flag,
        };
    }
}

/// Vertical font metrics in raw `Pt64` units (1/64 logical point).
pub struct RichFontMetrics {
    ascent: i64 = 0,
    descent: i64 = 0,
    leading: i64 = 0,
    cap_height: i64 = 0,
    x_height: i64 = 0,

    fn lineHeight(): i64 { return (clampNonneg(_.ascent) +| clampNonneg(_.descent)) +| clampNonneg(_.leading); }
    fn baseline(): i64 { return (clampNonneg(_.leading) / 2) +| clampNonneg(_.ascent); }
}

pub struct TextSpan {
    start: u32 = 0,
    len: u32 = 0,
    tag: u32 = 0,
    style_ix: u16 = 0,
}

pub struct InlineAtom {
    width: i64 = 0,
    height: i64 = 0,
    baseline: i64 = 0,
    id: u32 = 0,
    style_ix: u16 = 0,
    atom_align: AtomAlign = AtomAlign.Baseline,
}

pub enum RichItem {
    Text: TextSpan,
    Atom: InlineAtom,

    static fn text(span: TextSpan): RichItem { return RichItem{ .Text = span }; }
    static fn atom(a: InlineAtom): RichItem { return RichItem{ .Atom = a }; }
}

pub err RichError {
    OutOfMemory,
    SpanOutOfBounds,
    SpanNotCharBoundary,
    InvalidStyle,
    TextTooLong,
    TooManyStyles,
    TooManyItems,
}

/// One positioned output fragment in raw `Pt64` units.
pub struct PositionedRun {
    x: i64 = 0,
    y: i64 = 0,
    width: i64 = 0,
    line: u32 = 0,
    item_ix: u32 = 0,
    byte_start: u32 = 0,
    byte_len: u32 = 0,
    atom_id: u32 = 0,
    style_ix: u16 = 0,
    is_atom: bool = false,
    is_ellipsis: bool = false,
}

/// Metrics and run slice for one laid-out line in raw `Pt64` units.
pub struct RichLine {
    y: i64 = 0,
    baseline_y: i64 = 0,
    ascent: i64 = 0,
    descent: i64 = 0,
    height: i64 = 0,
    width: i64 = 0,
    run_start: u32 = 0,
    run_len: u32 = 0,
    fade_width: u32 = 0,
    truncated: bool = false,
    rtl: bool = false,
}

// ============================================================================
// RichDoc, RichLayout & Measurer Interface
// ============================================================================

/// Owned rich-text input document: UTF-8 backing buffer, style palette, and item list.
pub struct RichDoc {
    text: OwnedBytes,
    styles: ManagedVec<TextStyle>,
    items: ManagedVec<RichItem>,

    static fn init(alloc: std.mem.Allocator): RichDoc {
        return RichDoc{
            text: OwnedBytes.init(alloc),
            styles: ManagedVec<TextStyle>.init(alloc),
            items: ManagedVec<RichItem>.init(alloc),
        };
    }

    fn clear(*_) {
        _.text.clearRetainingCapacity();
        _.styles.clearRetainingCapacity();
        _.items.clearRetainingCapacity();
    }

    fn textSlice(): []const u8 { return _.text.asSlice(); }

    fn pushStyle(*_, style: TextStyle): u16 ! RichError {
        const n = _.styles.len;
        if (n > 65535) return RichError.TooManyStyles;
        _.styles.push(style) catch return RichError.OutOfMemory;
        return n as u16;
    }

    fn pushText(*_, s: []const u8, style_ix: u16): u32 ! RichError {
        return _.pushTextTagged(s, style_ix, 0);
    }

    fn pushTextTagged(*_, s: []const u8, style_ix: u16, tag: u32): u32 ! RichError {
        const item_n = _.items.len;
        if (item_n > 4294967295) return RichError.TooManyItems;
        if ((style_ix as usize) >= _.styles.len) return RichError.InvalidStyle;
        const cur_len = _.text.len;
        const max_u32: usize = 4294967295;
        if (s.len > max_u32 || cur_len > max_u32 - s.len) return RichError.TextTooLong;
        _.text.appendSlice(s) catch return RichError.OutOfMemory;
        _.items.push(RichItem.text(TextSpan{ start: cur_len as u32, len: s.len as u32, tag: tag, style_ix: style_ix })) catch return RichError.OutOfMemory;
        return item_n as u32;
    }

    fn pushAtom(*_, a: InlineAtom): u32 ! RichError {
        const item_n = _.items.len;
        if (item_n > 4294967295) return RichError.TooManyItems;
        if ((a.style_ix as usize) >= _.styles.len) return RichError.InvalidStyle;
        _.items.push(RichItem.atom(a)) catch return RichError.OutOfMemory;
        return item_n as u32;
    }

    fn deinit(*_) { _.text.~init(); _.styles.~init(); _.items.~init(); }
    ~init() { _.deinit(); }
}

/// Reusable layout output and internal scratch buffers for zero-allocation warm relayouts.
pub struct RichLayout {
    lines: ManagedVec<RichLine>,
    runs: ManagedVec<PositionedRun>,
    total_width: i64 = 0,
    total_height: i64 = 0,
    truncated: bool = false,
    scratch_ws: ManagedVec<PositionedRun>,
    scratch_word: ManagedVec<PositionedRun>,
    scratch_trunc: ManagedVec<PositionedRun>,
    scratch_bidi: ManagedVec<PositionedRun>,
    scratch_levels: ManagedVec<u8>,
    scratch_hard_break: ManagedVec<bool>,

    static fn init(alloc: std.mem.Allocator): RichLayout {
        return RichLayout{
            lines: ManagedVec<RichLine>.init(alloc),
            runs: ManagedVec<PositionedRun>.init(alloc),
            scratch_ws: ManagedVec<PositionedRun>.init(alloc),
            scratch_word: ManagedVec<PositionedRun>.init(alloc),
            scratch_trunc: ManagedVec<PositionedRun>.init(alloc),
            scratch_bidi: ManagedVec<PositionedRun>.init(alloc),
            scratch_levels: ManagedVec<u8>.init(alloc),
            scratch_hard_break: ManagedVec<bool>.init(alloc),
        };
    }

    fn clear(*_) {
        _.lines.clearRetainingCapacity();
        _.runs.clearRetainingCapacity();
        _.total_width = 0;
        _.total_height = 0;
        _.truncated = false;
        _.scratch_ws.clearRetainingCapacity();
        _.scratch_word.clearRetainingCapacity();
        _.scratch_trunc.clearRetainingCapacity();
        _.scratch_bidi.clearRetainingCapacity();
        _.scratch_levels.clearRetainingCapacity();
        _.scratch_hard_break.clearRetainingCapacity();
    }

    fn lineCount(): usize { return _.lines.len; }
    fn runCount(): usize { return _.runs.len; }

    /// Finds the line index whose vertical span `[y, y + height)` contains `py`.
    fn lineAtY(py: i64): usize? {
        if (_.lines.len == 0) return null;
        let i: usize = 0;
        while (i < _.lines.len) : (i += 1) {
            const l = _.lines.buf[i];
            if (py >= l.y && py < (l.y +| l.height)) return i;
        }
        return if (py < _.lines.buf[0].y) 0 else (_.lines.len - 1);
    }

    /// Finds the positioned run index at `(px, py)` (or nearest run on that line).
    fn hitTestRun(px: i64, py: i64): usize? {
        const li_opt = _.lineAtY(py);
        if (li_opt == null) return null;
        const line = _.lines.buf[li_opt.?];
        if (line.run_len == 0) return null;
        const rs: usize = line.run_start as usize;
        const re: usize = rs + (line.run_len as usize);
        let i = rs;
        while (i < re) : (i += 1) {
            const r = _.runs.buf[i];
            if (px >= r.x && px < (r.x +| r.width)) return i;
        }
        return if (px < _.runs.buf[rs].x) rs else (re - 1);
    }

    fn deinit(*_) {
        _.lines.~init(); _.runs.~init(); _.scratch_ws.~init(); _.scratch_word.~init();
        _.scratch_trunc.~init(); _.scratch_bidi.~init(); _.scratch_levels.~init(); _.scratch_hard_break.~init();
    }
    ~init() { _.deinit(); }
}

/// Deterministic fixed-width measurer for headless tests & monospace rendering (reuses `cap:unicode`).
pub struct FixedMeasurer {
    char_width: i64 = 512,
    font_metrics: RichFontMetrics = RichFontMetrics{ ascent: 768, descent: 192, leading: 64, cap_height: 640, x_height: 448 },

    static fn init(char_width: i64, fm: RichFontMetrics): FixedMeasurer {
        return FixedMeasurer{ char_width: char_width, font_metrics: fm };
    }

    fn measureText(text: []const u8, style: TextStyle): i64 {
        const count = scalarCount(text);
        if (count == 0) return 0;
        const cw = clampNonneg(_.char_width);
        const max_i64: usize = 9223372036854775807;
        const n: i64 = if (count > max_i64) 9223372036854775807 else (count as i64);
        const base: i64 = n *| cw;
        const track: i64 = (n - 1) *| style.letter_spacing.raw;
        return clampNonneg(base +| track);
    }

    fn metrics(style: TextStyle): RichFontMetrics {
        * = style;
        return _.font_metrics;
    }
}

// ============================================================================
// Internal Layout Helpers
// ============================================================================

enum BreakKind: u8 { Soft = 0, Hard = 1 }
enum FitSide: u8 { Prefix = 0, Suffix = 1 }

struct EffMetrics { asc: i64 = 0, desc: i64 = 0 }
struct FitResult { cut: usize = 0, width: i64 = 0 }
struct BreakScan { seg_end: usize = 0, next_pos: usize = 0, found: bool = false }
struct TruncEdgeResult { used: i64 = 0, stop_ix: usize = 0, stop_byte: usize? = null }

struct LayoutState {
    limit: i64 = 0,
    cur_w: i64 = 0,
    line_y: i64 = 0,
    line_run_start: usize = 0,
    max_lines: usize = 0,
    base_style: TextStyle = TextStyle{},
    empty_style_ix: u16 = 0,
    line_has_content: bool = false,
    pending_empty_line: bool = false,
    had_more_lines: bool = false,
}

@inline fn clampNonneg(x: i64): i64 { return if (x < 0) 0 else x; }
@inline fn maxI64(a: i64, b: i64): i64 { return if (a > b) a else b; }

fn isUtf8CharBoundary(bytes: []const u8, idx: usize): bool {
    if (idx == 0 || idx == bytes.len) return true;
    if (idx > bytes.len) return false;
    return (bytes[idx] & 0xC0) != 0x80;
}

fn floorCharBoundary(bytes: []const u8, idx: usize): usize {
    let p = if (idx > bytes.len) bytes.len else idx;
    while (p > 0 && (bytes[p] & 0xC0) == 0x80) { p -= 1; }
    return p;
}

fn nextScalarEnd(bytes: []const u8, at: usize, limit: usize): usize {
    if (at >= limit) return limit;
    const d = decodeUtf8Lossy(bytes[0..limit], at);
    const step: usize = d.len as usize;
    return if (step == 0 || step > limit - at) limit else (at + step);
}

fn effectiveTextMetrics(style: TextStyle, m: RichFontMetrics): EffMetrics {
    const raw_asc = clampNonneg(m.ascent);
    const raw_desc = clampNonneg(m.descent);
    const extra: i64 = if (style.line_height.raw > 0) (style.line_height.raw -| (raw_asc +| raw_desc)) else clampNonneg(m.leading);
    const half_top = @divTrunc(extra, 2);
    const half_bot = extra -| half_top;
    return EffMetrics{ asc: clampNonneg(raw_asc +| half_top), desc: clampNonneg(raw_desc +| half_bot) };
}

fn measureSlice(measurer: auto, text: []const u8, start: usize, end: usize, style: TextStyle): i64 {
    if (start >= end) return 0;
    return clampNonneg(measurer.measureText(text[start..end], style));
}

fn fitTextEdge(measurer: auto, text: []const u8, start: usize, end: usize, style: TextStyle, budget: i64, side: FitSide): FitResult {
    const is_prefix = side == FitSide.Prefix;
    if (start >= end) return FitResult{ cut: if (is_prefix) start else end, width: 0 };
    const full_w = measureSlice(measurer, text, start, end, style);
    if (full_w <= budget) return FitResult{ cut: if (is_prefix) end else start, width: full_w };
    let lo = start; let hi = end; let best_w: i64 = 0;
    while (lo < hi) {
        const mid_raw = lo + (hi - lo) / 2;
        let mid = floorCharBoundary(text, mid_raw);
        if (mid <= lo) {
            const next = nextScalarEnd(text, lo, hi);
            if (next >= hi) break;
            mid = next;
        }
        const s = if (is_prefix) start else mid;
        const e = if (is_prefix) mid else end;
        const w = measureSlice(measurer, text, s, e, style);
        if (w <= budget) {
            if (is_prefix) lo = mid else hi = mid;
            best_w = w;
        } else if (is_prefix) { hi = mid; } else { lo = mid; }
    }
    return FitResult{ cut: if (is_prefix) lo else hi, width: best_w };
}

fn nextLineBreak(text: []const u8, start_idx: usize, end: usize): BreakScan {
    let i = start_idx;
    while (i < end) : (i += 1) {
        const b = text[i];
        if (b == 10) return BreakScan{ seg_end: i, next_pos: i + 1, found: true };
        if (b == 13 && i + 1 < end && text[i + 1] == 10) return BreakScan{ seg_end: i, next_pos: i + 2, found: true };
    }
    return BreakScan{ seg_end: end, next_pos: end, found: false };
}

fn validateDoc(doc: &RichDoc): void ! RichError {
    const text = doc.textSlice();
    const style_n = doc.styles.len;
    let i: usize = 0;
    while (i < doc.items.len) : (i += 1) {
        switch (doc.items.buf[i]) {
            .Text sp => {
                if ((sp.style_ix as usize) >= style_n) return RichError.InvalidStyle;
                const s: usize = sp.start as usize;
                const l: usize = sp.len as usize;
                if (s > text.len || l > text.len - s) return RichError.SpanOutOfBounds;
                const e = s + l;
                if (!isUtf8CharBoundary(text, s) || !isUtf8CharBoundary(text, e)) return RichError.SpanNotCharBoundary;
            },
            .Atom a => {
                if ((a.style_ix as usize) >= style_n) return RichError.InvalidStyle;
            },
        }
    }
}

fn resolveFadeWidth(overflow: TextOverflow, clipped_horiz: bool, limit: i64): u32 {
    if (!clipped_horiz || limit <= 0) return 0;
    switch (overflow) {
        .FadeEnd w => return if ((w as i64) > limit) (limit as u32) else w,
        else => return 0,
    }
}

fn appendTextRun(
    doc: &RichDoc, measurer: auto, out: *RichLayout, st: *LayoutState,
    item_ix: u32, start: usize, end: usize, style_ix: u16, width: i64,
): void ! RichError {
    if (start >= end) return;
    const line_ix: u32 = out.lines.len as u32;
    const run_n = out.runs.len;
    if (run_n > st.line_run_start) {
        const last = out.runs.buf[run_n - 1];
        const last_end: usize = (last.byte_start as usize) + (last.byte_len as usize);
        if (!last.is_atom && !last.is_ellipsis && last.item_ix == item_ix && last.style_ix == style_ix && last_end == start) {
            const new_len = end - (last.byte_start as usize);
            const style = doc.styles.buf[style_ix as usize];
            const new_w = measureSlice(measurer, doc.textSlice(), last.byte_start as usize, end, style);
            st.cur_w = (st.cur_w -| last.width) +| new_w;
            out.runs.buf[run_n - 1].byte_len = new_len as u32;
            out.runs.buf[run_n - 1].width = new_w;
            st.line_has_content = true;
            st.pending_empty_line = false;
            return;
        }
    }
    const w = clampNonneg(width);
    out.runs.push(PositionedRun{
        width: w, line: line_ix, item_ix: item_ix,
        byte_start: start as u32, byte_len: (end - start) as u32, style_ix: style_ix,
    }) catch return RichError.OutOfMemory;
    st.cur_w = st.cur_w +| w;
    st.line_has_content = true;
    st.pending_empty_line = false;
}

fn appendAtomRun(out: *RichLayout, st: *LayoutState, item_ix: u32, a: InlineAtom): void ! RichError {
    const w = clampNonneg(a.width);
    out.runs.push(PositionedRun{
        width: w, line: out.lines.len as u32, item_ix: item_ix,
        atom_id: a.id, style_ix: a.style_ix, is_atom: true,
    }) catch return RichError.OutOfMemory;
    st.cur_w = st.cur_w +| w;
    st.line_has_content = true;
    st.pending_empty_line = false;
}

fn appendScratchRun(doc: &RichDoc, measurer: auto, out: *RichLayout, st: *LayoutState, r: PositionedRun): void ! RichError {
    if (r.is_atom) {
        const w = clampNonneg(r.width);
        const nr = PositionedRun{
            x: r.x, y: r.y, width: w, line: out.lines.len as u32, item_ix: r.item_ix,
            byte_start: r.byte_start, byte_len: r.byte_len, atom_id: r.atom_id,
            style_ix: r.style_ix, is_atom: r.is_atom, is_ellipsis: r.is_ellipsis,
        };
        out.runs.push(nr) catch return RichError.OutOfMemory;
        st.cur_w = st.cur_w +| w;
        st.line_has_content = true;
        st.pending_empty_line = false;
    } else {
        const s: usize = r.byte_start as usize;
        appendTextRun(doc, measurer, out, st, r.item_ix, s, s + (r.byte_len as usize), r.style_ix, r.width)?;
    }
}

fn previewPendingWidth(
    doc: &RichDoc, measurer: auto, out: &RichLayout, st: &LayoutState,
    include_word: bool, extra_atom_w: i64, has_extra_atom: bool,
): i64 {
    let total = st.cur_w;
    let has_last = false; let sim_item: u32 = 0; let sim_style: u16 = 0;
    let sim_start: usize = 0; let sim_end: usize = 0; let sim_w: i64 = 0;
    if (out.runs.len > st.line_run_start) {
        const last = out.runs.buf[out.runs.len - 1];
        if (!last.is_atom && !last.is_ellipsis) {
            has_last = true; sim_item = last.item_ix; sim_style = last.style_ix;
            sim_start = last.byte_start as usize; sim_end = sim_start + (last.byte_len as usize); sim_w = last.width;
        }
    }
    const ws_n = out.scratch_ws.len;
    const wd_n: usize = if (include_word) out.scratch_word.len else 0;
    const text = doc.textSlice();
    let i: usize = 0;
    while (i < ws_n + wd_n) : (i += 1) {
        const r = if (i < ws_n) out.scratch_ws.buf[i] else out.scratch_word.buf[i - ws_n];
        const rs: usize = r.byte_start as usize;
        const re = rs + (r.byte_len as usize);
        if (!r.is_atom && has_last && sim_item == r.item_ix && sim_style == r.style_ix && sim_end == rs) {
            const nw = measureSlice(measurer, text, sim_start, re, doc.styles.buf[sim_style as usize]);
            total = (total -| sim_w) +| nw;
            sim_end = re; sim_w = nw;
        } else {
            const rw = clampNonneg(r.width);
            total = total +| rw;
            if (!r.is_atom) {
                has_last = true; sim_item = r.item_ix; sim_style = r.style_ix;
                sim_start = rs; sim_end = re; sim_w = rw;
            } else { has_last = false; }
        }
    }
    if (has_extra_atom) total = total +| clampNonneg(extra_atom_w);
    return total;
}

fn positionLine(
    doc: &RichDoc, measurer: auto, out: *RichLayout, line_ix: u32,
    run_start: usize, run_end: usize, line_y: i64, limit: i64,
    text_align: RichTextAlign, empty_style_ix: u16, truncated: bool, fade_width: u32,
): RichLine {
    let base_asc: i64 = 0; let base_desc: i64 = 0; let max_box_h: i64 = 0; let line_w: i64 = 0;
    if (run_start == run_end) {
        const style = doc.styles.buf[empty_style_ix as usize];
        const em = effectiveTextMetrics(style, measurer.metrics(style));
        base_asc = em.asc; base_desc = em.desc;
    } else {
        let i = run_start;
        while (i < run_end) : (i += 1) {
            const r = out.runs.buf[i];
            line_w = line_w +| clampNonneg(r.width);
            if (r.is_atom) {
                switch (doc.items.buf[r.item_ix as usize]) {
                    .Atom a => {
                        const h = clampNonneg(a.height);
                        const b_raw = clampNonneg(a.baseline);
                        const b = if (b_raw > h) h else b_raw;
                        if (a.atom_align == AtomAlign.Baseline) {
                            base_asc = maxI64(base_asc, b);
                            base_desc = maxI64(base_desc, h -| b);
                        } else {
                            max_box_h = maxI64(max_box_h, h);
                        }
                    },
                    .Text _ => {},
                }
            } else {
                const style = doc.styles.buf[r.style_ix as usize];
                const em = effectiveTextMetrics(style, measurer.metrics(style));
                base_asc = maxI64(base_asc, em.asc);
                base_desc = maxI64(base_desc, em.desc);
            }
        }
    }
    const base_h = base_asc +| base_desc;
    const surplus: i64 = if (max_box_h > base_h) (max_box_h -| base_h) else 0;
    const pad_top = @divTrunc(surplus, 2);
    const pad_bot = surplus -| pad_top;
    const line_asc = base_asc +| pad_top;
    const line_desc = base_desc +| pad_bot;
    const line_h = line_asc +| line_desc;
    const baseline_y = line_y +| line_asc;

    const slack: i64 = if (limit > line_w) (limit -| line_w) else 0;
    let cx: i64 = 0;
    switch (text_align) {
        .Start => cx = 0,
        .Center => cx = @divTrunc(slack, 2),
        .End => cx = slack,
    }
    let i = run_start;
    while (i < run_end) : (i += 1) {
        const r = out.runs.buf[i];
        let ry = baseline_y;
        if (r.is_atom) {
            switch (doc.items.buf[r.item_ix as usize]) {
                .Atom a => {
                    const h = clampNonneg(a.height);
                    const b_raw = clampNonneg(a.baseline);
                    const b = if (b_raw > h) h else b_raw;
                    switch (a.atom_align) {
                        .Baseline => ry = baseline_y -| b,
                        .Center => ry = line_y +| @divTrunc(line_h -| h, 2),
                        .Top => ry = line_y,
                        .Bottom => ry = line_y +| (line_h -| h),
                    }
                },
                .Text _ => {},
            }
        } else {
            const style = doc.styles.buf[r.style_ix as usize];
            const em = effectiveTextMetrics(style, measurer.metrics(style));
            ry = baseline_y -| em.asc;
        }
        out.runs.buf[i].x = cx;
        out.runs.buf[i].y = ry;
        out.runs.buf[i].line = line_ix;
        cx = cx +| clampNonneg(r.width);
    }
    return RichLine{
        y: line_y, baseline_y: baseline_y, ascent: line_asc, descent: line_desc,
        height: line_h, width: line_w, run_start: run_start as u32,
        run_len: (run_end - run_start) as u32, fade_width: fade_width,
        truncated: truncated, rtl: false,
    };
}

fn collectTruncEdge(
    doc: &RichDoc, measurer: auto, out: *RichLayout,
    run_start: usize, run_end: usize, budget: i64, side: FitSide,
): TruncEdgeResult ! RichError {
    let used: i64 = 0;
    let stop_ix: usize = if (side == FitSide.Prefix) run_start else run_end;
    const count = run_end - run_start;
    const text = doc.textSlice();
    let step: usize = 0;
    while (step < count) : (step += 1) {
        const i = if (side == FitSide.Prefix) (run_start + step) else (run_end - 1 - step);
        const r = out.runs.buf[i];
        const rw = clampNonneg(r.width);
        if ((used +| rw) <= budget) {
            out.scratch_trunc.push(r) catch return RichError.OutOfMemory;
            used = used +| rw;
            stop_ix = if (side == FitSide.Prefix) (i + 1) else i;
        } else if (!r.is_atom && !r.is_ellipsis) {
            const rs: usize = r.byte_start as usize;
            const re = rs + (r.byte_len as usize);
            const st_r = doc.styles.buf[r.style_ix as usize];
            const fit = fitTextEdge(measurer, text, rs, re, st_r, budget -| used, side);
            if (side == FitSide.Prefix && fit.cut > rs) {
                const nr = PositionedRun{
                    x: r.x, y: r.y, width: fit.width, line: r.line, item_ix: r.item_ix,
                    byte_start: rs as u32, byte_len: (fit.cut - rs) as u32, atom_id: r.atom_id,
                    style_ix: r.style_ix, is_atom: r.is_atom, is_ellipsis: r.is_ellipsis,
                };
                out.scratch_trunc.push(nr) catch return RichError.OutOfMemory;
                used = used +| fit.width;
            } else if (side == FitSide.Suffix && fit.cut < re) {
                const nr = PositionedRun{
                    x: r.x, y: r.y, width: fit.width, line: r.line, item_ix: r.item_ix,
                    byte_start: fit.cut as u32, byte_len: (re - fit.cut) as u32, atom_id: r.atom_id,
                    style_ix: r.style_ix, is_atom: r.is_atom, is_ellipsis: r.is_ellipsis,
                };
                out.scratch_trunc.push(nr) catch return RichError.OutOfMemory;
                used = used +| fit.width;
            }
            return TruncEdgeResult{ used: used, stop_ix: i, stop_byte: fit.cut };
        } else { break; }
    }
    return TruncEdgeResult{ used: used, stop_ix: stop_ix, stop_byte: null };
}

fn truncateTailRuns(
    doc: &RichDoc, measurer: auto, out: *RichLayout, line_ix: u32,
    run_start: usize, line_w: i64, limit: i64, base_style: TextStyle, force_ellipsis: bool,
): bool ! RichError {
    if (!force_ellipsis && line_w <= limit) return false;
    const run_end = out.runs.len;
    out.scratch_trunc.clearRetainingCapacity();
    const needs_el = !base_style.overflow.isClipOrFade();
    const el_w: i64 = if (needs_el) clampNonneg(measurer.measureText(RICH_ELLIPSIS, base_style)) else 0;
    const ellipsis = PositionedRun{ width: el_w, line: line_ix, style_ix: 0, is_ellipsis: true };
    const text = doc.textSlice();
    switch (base_style.overflow) {
        .Clip, .FadeEnd _, .EllipsisEnd => {
            const add_el = base_style.overflow.isEllipsisEnd();
            if (!add_el && line_w <= limit) return true;
            if (!add_el || el_w <= limit) {
                const avail: i64 = if (add_el) (limit -| el_w) else limit;
                * = collectTruncEdge(doc, measurer, out, run_start, run_end, avail, FitSide.Prefix)?;
                if (add_el) out.scratch_trunc.push(ellipsis) catch return RichError.OutOfMemory;
            }
        },
        .EllipsisStart => {
            if (el_w <= limit) {
                const avail = limit -| el_w;
                * = collectTruncEdge(doc, measurer, out, run_start, run_end, avail, FitSide.Suffix)?;
                out.scratch_trunc.push(ellipsis) catch return RichError.OutOfMemory;
                reverseSlice(out.scratch_trunc.asMutSlice(), 0, out.scratch_trunc.len);
            }
        },
        .EllipsisMiddle => {
            if (el_w <= limit) {
                const avail = limit -| el_w;
                if (line_w <= avail) {
                    let i = run_start;
                    while (i < run_end) : (i += 1) { out.scratch_trunc.push(out.runs.buf[i]) catch return RichError.OutOfMemory; }
                    out.scratch_trunc.push(ellipsis) catch return RichError.OutOfMemory;
                } else {
                    const tail_budget = @divTrunc(avail, 2);
                    const tr = collectTruncEdge(doc, measurer, out, run_start, run_end, tail_budget, FitSide.Suffix)?;
                    out.scratch_trunc.push(ellipsis) catch return RichError.OutOfMemory;
                    const head_start = out.scratch_trunc.len;
                    const head_budget = avail -| tr.used;
                    let used_h: i64 = 0;
                    let i = run_start;
                    while (i < run_end) : (i += 1) {
                        if (i > tr.stop_ix) break;
                        if (i == tr.stop_ix && tr.stop_byte == null) break;
                        const r = out.runs.buf[i];
                        const rw = clampNonneg(r.width);
                        if (!r.is_atom && !r.is_ellipsis) {
                            const rs: usize = r.byte_start as usize;
                            const raw_end = rs + (r.byte_len as usize);
                            let max_byte = raw_end;
                            if (i == tr.stop_ix) {
                                if (sb := tr.stop_byte) { if (sb < raw_end) max_byte = sb; }
                            }
                            if (rs >= max_byte) break;
                            const style = doc.styles.buf[r.style_ix as usize];
                            const seg_w = if (max_byte == raw_end) rw else measureSlice(measurer, text, rs, max_byte, style);
                            if ((used_h +| seg_w) <= head_budget) {
                                const nr = PositionedRun{
                                    x: r.x, y: r.y, width: seg_w, line: r.line, item_ix: r.item_ix,
                                    byte_start: r.byte_start, byte_len: (max_byte - rs) as u32, atom_id: r.atom_id,
                                    style_ix: r.style_ix, is_atom: r.is_atom, is_ellipsis: r.is_ellipsis,
                                };
                                out.scratch_trunc.push(nr) catch return RichError.OutOfMemory;
                                used_h = used_h +| seg_w;
                            } else {
                                const fit = fitTextEdge(measurer, text, rs, max_byte, style, head_budget -| used_h, FitSide.Prefix);
                                if (fit.cut > rs) {
                                    const nr = PositionedRun{
                                        x: r.x, y: r.y, width: fit.width, line: r.line, item_ix: r.item_ix,
                                        byte_start: r.byte_start, byte_len: (fit.cut - rs) as u32, atom_id: r.atom_id,
                                        style_ix: r.style_ix, is_atom: r.is_atom, is_ellipsis: r.is_ellipsis,
                                    };
                                    out.scratch_trunc.push(nr) catch return RichError.OutOfMemory;
                                }
                                break;
                            }
                        } else if ((used_h +| rw) <= head_budget) {
                            out.scratch_trunc.push(r) catch return RichError.OutOfMemory;
                            used_h = used_h +| rw;
                        } else { break; }
                    }
                    const total_n = out.scratch_trunc.len;
                    reverseSlice(out.scratch_trunc.asMutSlice(), head_start, total_n);
                    reverseSlice(out.scratch_trunc.asMutSlice(), 0, total_n);
                }
            }
        },
    }
    out.runs.truncate(run_start);
    let i: usize = 0;
    while (i < out.scratch_trunc.len) : (i += 1) {
        out.runs.push(out.scratch_trunc.buf[i]) catch return RichError.OutOfMemory;
    }
    return true;
}

fn finishLine(
    doc: &RichDoc, measurer: auto, out: *RichLayout, st: *LayoutState, clip_overflow: bool, brk: BreakKind,
): void ! RichError {
    const line_ix: u32 = out.lines.len as u32;
    const trunc = if (clip_overflow) truncateTailRuns(doc, measurer, out, line_ix, st.line_run_start, st.cur_w, st.limit, st.base_style, false)? else false;
    const fade_w = resolveFadeWidth(st.base_style.overflow, trunc && st.cur_w > st.limit, st.limit);
    const run_end = out.runs.len;
    const line = positionLine(
        doc, measurer, out, line_ix, st.line_run_start, run_end, st.line_y,
        st.limit, st.base_style.text_align, st.empty_style_ix, trunc, fade_w,
    );
    out.lines.push(line) catch return RichError.OutOfMemory;
    out.scratch_hard_break.push(brk == BreakKind.Hard) catch return RichError.OutOfMemory;
    if (trunc) out.truncated = true;
    out.total_width = maxI64(out.total_width, line.width);
    out.total_height = out.total_height +| line.height;
    st.line_y = st.line_y +| line.height;
    st.line_run_start = run_end;
    st.cur_w = 0;
    st.line_has_content = false;
    st.pending_empty_line = false;
}

@inline fn reachedLineCap(out: &RichLayout, st: *LayoutState): bool {
    if (st.max_lines > 0 && out.lines.len >= st.max_lines) { st.had_more_lines = true; return true; }
    return false;
}

fn placeTextAnywhere(
    doc: &RichDoc, measurer: auto, out: *RichLayout, st: *LayoutState,
    item_ix: u32, start_idx: usize, end: usize, style_ix: u16,
): void ! RichError {
    const style = doc.styles.buf[style_ix as usize];
    const text = doc.textSlice();
    let pos = start_idx;
    while (pos < end) {
        if (st.had_more_lines) return;
        if (!st.line_has_content && reachedLineCap(out, st)) return;
        const rem = st.limit -| st.cur_w;
        let fit = FitResult{};
        if (out.runs.len > st.line_run_start) {
            const last = out.runs.buf[out.runs.len - 1];
            const last_end: usize = (last.byte_start as usize) + (last.byte_len as usize);
            if (!last.is_atom && !last.is_ellipsis && last.item_ix == item_ix && last.style_ix == style_ix && last_end == pos) {
                const ls: usize = last.byte_start as usize;
                const jfit = fitTextEdge(measurer, text, ls, end, style, last.width +| rem, FitSide.Prefix);
                fit = if (jfit.cut > pos) FitResult{ cut: jfit.cut, width: jfit.width -| last.width } else FitResult{ cut: pos, width: 0 };
            } else {
                fit = fitTextEdge(measurer, text, pos, end, style, rem, FitSide.Prefix);
            }
        } else {
            fit = fitTextEdge(measurer, text, pos, end, style, rem, FitSide.Prefix);
        }
        if (fit.cut > pos) {
            appendTextRun(doc, measurer, out, st, item_ix, pos, fit.cut, style_ix, fit.width)?;
            pos = fit.cut;
            if (pos < end) finishLine(doc, measurer, out, st, false, BreakKind.Soft)?;
        } else if (st.line_has_content) {
            finishLine(doc, measurer, out, st, false, BreakKind.Soft)?;
        } else {
            const one_end = nextScalarEnd(text, pos, end);
            const one_w = measureSlice(measurer, text, pos, one_end, style);
            appendTextRun(doc, measurer, out, st, item_ix, pos, one_end, style_ix, one_w)?;
            pos = one_end;
            if (pos < end) finishLine(doc, measurer, out, st, false, BreakKind.Soft)?;
        }
    }
}

fn emitPendingWs(doc: &RichDoc, measurer: auto, out: *RichLayout, st: *LayoutState): void ! RichError {
    let i: usize = 0;
    while (i < out.scratch_ws.len) : (i += 1) {
        appendScratchRun(doc, measurer, out, st, out.scratch_ws.buf[i])?;
    }
    out.scratch_ws.clearRetainingCapacity();
}

fn flushWord(doc: &RichDoc, measurer: auto, out: *RichLayout, st: *LayoutState): void ! RichError {
    if (out.scratch_word.len == 0) return;
    if (st.had_more_lines) {
        out.scratch_ws.clearRetainingCapacity();
        out.scratch_word.clearRetainingCapacity();
        return;
    }
    const fitted = previewPendingWidth(doc, measurer, out, st, true, 0, false);
    if ((st.line_has_content || out.scratch_ws.len > 0) && fitted <= st.limit) {
        if (!st.line_has_content && reachedLineCap(out, st)) {
            out.scratch_ws.clearRetainingCapacity();
            out.scratch_word.clearRetainingCapacity();
            return;
        }
        emitPendingWs(doc, measurer, out, st)?;
        let i: usize = 0;
        while (i < out.scratch_word.len) : (i += 1) {
            appendScratchRun(doc, measurer, out, st, out.scratch_word.buf[i])?;
        }
        out.scratch_word.clearRetainingCapacity();
        return;
    }
    out.scratch_ws.clearRetainingCapacity();
    if (st.line_has_content) finishLine(doc, measurer, out, st, false, BreakKind.Soft)?;
    if (reachedLineCap(out, st)) { out.scratch_word.clearRetainingCapacity(); return; }
    let i: usize = 0;
    while (i < out.scratch_word.len) : (i += 1) {
        if (st.had_more_lines) break;
        const r = out.scratch_word.buf[i];
        const rs: usize = r.byte_start as usize;
        placeTextAnywhere(doc, measurer, out, st, r.item_ix, rs, rs + (r.byte_len as usize), r.style_ix)?;
    }
    out.scratch_word.clearRetainingCapacity();
}

fn applyFinalLineOverflow(doc: &RichDoc, measurer: auto, out: *RichLayout, limit: i64, base_style: TextStyle): void ! RichError {
    const ln = out.lines.len;
    if (ln == 0) { out.truncated = true; return; }
    const last_ix = ln - 1;
    const last = out.lines.buf[last_ix];
    if (last.truncated) { out.truncated = true; return; }
    const rs: usize = last.run_start as usize;
    const fade_w = resolveFadeWidth(base_style.overflow, last.width > limit, limit);
    * = truncateTailRuns(doc, measurer, out, last_ix as u32, rs, last.width, limit, base_style, true)?;
    out.lines.buf[last_ix] = positionLine(
        doc, measurer, out, last_ix as u32, rs, out.runs.len, last.y,
        limit, base_style.text_align, 0, true, fade_w,
    );
    out.truncated = true;
    let tw: i64 = 0; let th: i64 = 0;
    let i: usize = 0;
    while (i < ln) : (i += 1) {
        tw = maxI64(tw, out.lines.buf[i].width);
        th = th +| out.lines.buf[i].height;
    }
    out.total_width = tw;
    out.total_height = th;
}

// ============================================================================
// UAX #9 BiDi RTL Line Reordering (Reusing `types.cp` -> `field/offsets.cp`)
// ============================================================================

fn docIsRtl(doc: &RichDoc, dir: TextDirection): bool {
    if (dir == TextDirection.Ltr) return false;
    if (dir == TextDirection.Rtl) return true;
    const bytes = doc.textSlice();
    let i: usize = 0;
    while (i < doc.items.len) : (i += 1) {
        switch (doc.items.buf[i]) {
            .Text sp => {
                let pos: usize = sp.start as usize;
                const end = pos + (sp.len as usize);
                while (pos < end) {
                    const ch = bytes[pos];
                    if (ch < 0x80) {
                        if ((ch >= 65 && ch <= 90) || (ch >= 97 && ch <= 122)) return false;
                        pos += 1;
                    } else {
                        const d = decodeUtf8Lossy(bytes[0..end], pos);
                        if (d.len == 0) break;
                        const bc = bidiClass(d.codepoint);
                        if (bc == BIDI_R || bc == BIDI_AL) return true;
                        if (bc == BIDI_L) return false;
                        pos += d.len as usize;
                    }
                }
            },
            .Atom _ => {},
        }
    }
    return false;
}

fn clusterPackedBidi(text: []const u8, start_idx: usize, to: usize): u8 {
    let cl = BidiCluster.init();
    let pos = start_idx;
    while (pos < to) {
        if (text[pos] < 0x80) { cl.push(text[pos] as u32); pos += 1; }
        else {
            const d = decodeUtf8Lossy(text[0..to], pos);
            cl.push(d.codepoint);
            const step: usize = d.len as usize;
            pos += if (step == 0 || step > to - pos) 1 else step;
        }
    }
    return cl.finish();
}

fn reorderAllLinesRtl(
    doc: &RichDoc, measurer: auto, out: *RichLayout, limit: i64, text_align: RichTextAlign,
): void ! RichError {
    const bytes = doc.textSlice();
    const line_n = out.lines.len;
    out.scratch_bidi.clearRetainingCapacity();
    let total_w: i64 = 0;
    let prev_strong: u8 = BIDI_R;
    let li: usize = 0;
    while (li < line_n) : (li += 1) {
        const line = out.lines.buf[li];
        const old_start: usize = line.run_start as usize;
        const old_end = old_start + (line.run_len as usize);
        if (li > 0 && out.scratch_hard_break.buf[li - 1]) prev_strong = BIDI_R;
        const new_start = out.scratch_bidi.len;
        out.scratch_levels.clearRetainingCapacity();
        let ri = old_start;
        while (ri < old_end) : (ri += 1) {
            const r = out.runs.buf[ri];
            if (r.is_atom || r.is_ellipsis || r.byte_len == 0) {
                out.scratch_bidi.push(r) catch return RichError.OutOfMemory;
                out.scratch_levels.push(BIDI_ON) catch return RichError.OutOfMemory;
                continue;
            }
            const rs: usize = r.byte_start as usize;
            const re = rs + (r.byte_len as usize);
            const style = doc.styles.buf[r.style_ix as usize];
            let seg_start = rs;
            let seg_packed: u8 = BIDI_NONE;
            let pos = rs;
            while (pos < re) {
                const ch = bytes[pos];
                const cl_end_raw = clusterEndBounded(bytes, pos, re);
                const cl_end = if (cl_end_raw > pos) cl_end_raw else (pos + 1);
                const packed: u8 = if (cl_end == pos + 1 && ch < 0x80) bidiPackClass(bidiClass(ch as u32), false) else clusterPackedBidi(bytes, pos, cl_end);
                const raw_cls = packed & BIDI_CLASS_MASK;
                const is_sep = raw_cls == BIDI_ES || raw_cls == BIDI_CS;
                if (seg_packed != BIDI_NONE && (packed != seg_packed || is_sep)) {
                    const sw = measureSlice(measurer, bytes, seg_start, pos, style);
                    const nr = PositionedRun{
                        x: r.x, y: r.y, width: sw, line: r.line, item_ix: r.item_ix,
                        byte_start: seg_start as u32, byte_len: (pos - seg_start) as u32, atom_id: r.atom_id,
                        style_ix: r.style_ix, is_atom: r.is_atom, is_ellipsis: r.is_ellipsis,
                    };
                    out.scratch_bidi.push(nr) catch return RichError.OutOfMemory;
                    out.scratch_levels.push(seg_packed) catch return RichError.OutOfMemory;
                    seg_start = pos;
                }
                seg_packed = packed;
                pos = cl_end;
            }
            if (seg_start < re) {
                const sw = if (seg_start == rs) r.width else measureSlice(measurer, bytes, seg_start, re, style);
                const nr = PositionedRun{
                    x: r.x, y: r.y, width: sw, line: r.line, item_ix: r.item_ix,
                    byte_start: seg_start as u32, byte_len: (re - seg_start) as u32, atom_id: r.atom_id,
                    style_ix: r.style_ix, is_atom: r.is_atom, is_ellipsis: r.is_ellipsis,
                };
                out.scratch_bidi.push(nr) catch return RichError.OutOfMemory;
                out.scratch_levels.push(seg_packed) catch return RichError.OutOfMemory;
            }
        }
        const new_end = out.scratch_bidi.len;
        const len = new_end - new_start;
        prev_strong = bidiResolveImplicitFrom(out.scratch_levels.asMutSlice(), true, prev_strong);
        bidiReorderByLevels(out.scratch_bidi.asMutSlice(), new_start, out.scratch_levels.asMutSlice());
        let line_w: i64 = 0;
        let wi = new_start;
        while (wi < new_end) : (wi += 1) { line_w = line_w +| clampNonneg(out.scratch_bidi.buf[wi].width); }
        const slack: i64 = if (limit > line_w) (limit -| line_w) else 0;
        let cx: i64 = 0;
        switch (text_align) {
            .Start => cx = slack,
            .Center => cx = @divTrunc(slack, 2),
            .End => cx = 0,
        }
        let xi = new_start;
        while (xi < new_end) : (xi += 1) {
            out.scratch_bidi.buf[xi].x = cx;
            cx = cx +| clampNonneg(out.scratch_bidi.buf[xi].width);
        }
        out.lines.buf[li].width = line_w;
        out.lines.buf[li].run_start = new_start as u32;
        out.lines.buf[li].run_len = len as u32;
        out.lines.buf[li].rtl = true;
        total_w = maxI64(total_w, line_w);
    }
    const tmp = move out.runs;
    out.runs = move out.scratch_bidi;
    out.scratch_bidi = move tmp;
    out.total_width = total_w;
}

// ============================================================================
// Top-Level Rich-Text Layout Entry Point (`layoutRich`)
// ============================================================================

/// Lays out `doc` into `out` within `max_width` raw `Pt64` units using `measurer`.
/// Always clears `out` first (retaining capacity for zero-alloc warm relayouts).
pub fn layoutRich(doc: &RichDoc, max_width: i64, measurer: auto, out: *RichLayout): void ! RichError {
    out.clear();
    validateDoc(doc)?;
    const item_n = doc.items.len;
    if (item_n == 0) return;
    const base_style = doc.styles.buf[0];
    let st = LayoutState{
        limit: clampNonneg(max_width),
        max_lines: base_style.max_lines as usize,
        base_style: base_style,
    };
    const text = doc.textSlice();
    if (base_style.wrap == TextWrap.NoWrap || base_style.wrap == TextWrap.Anywhere) {
        const wrap = base_style.wrap == TextWrap.Anywhere;
        let i: usize = 0;
        while (i < item_n) : (i += 1) {
            if (st.had_more_lines) break;
            switch (doc.items.buf[i]) {
                .Atom a => {
                    const w = clampNonneg(a.width);
                    if (wrap && st.line_has_content && (st.cur_w +| w) > st.limit) {
                        finishLine(doc, measurer, out, *st, false, BreakKind.Soft)?;
                    }
                    if (!st.line_has_content && reachedLineCap(out, *st)) break;
                    appendAtomRun(out, *st, i as u32, a)?;
                },
                .Text sp => {
                    let pos: usize = sp.start as usize;
                    const end = pos + (sp.len as usize);
                    while (pos < end) {
                        const brk = nextLineBreak(text, pos, end);
                        if (brk.seg_end > pos) {
                            if (wrap) {
                                placeTextAnywhere(doc, measurer, out, *st, i as u32, pos, brk.seg_end, sp.style_ix)?;
                                if (st.had_more_lines) break;
                            } else {
                                if (!st.line_has_content && reachedLineCap(out, *st)) break;
                                const style = doc.styles.buf[sp.style_ix as usize];
                                const w = measureSlice(measurer, text, pos, brk.seg_end, style);
                                appendTextRun(doc, measurer, out, *st, i as u32, pos, brk.seg_end, sp.style_ix, w)?;
                            }
                        }
                        if (brk.found) {
                            st.empty_style_ix = sp.style_ix;
                            if (!st.line_has_content && reachedLineCap(out, *st)) break;
                            finishLine(doc, measurer, out, *st, !wrap, BreakKind.Hard)?;
                            st.pending_empty_line = true;
                            st.empty_style_ix = sp.style_ix;
                            if (reachedLineCap(out, *st)) break;
                        }
                        pos = brk.next_pos;
                    }
                },
            }
        }
        if (!st.had_more_lines && (st.line_has_content || st.pending_empty_line)) {
            finishLine(doc, measurer, out, *st, !wrap, BreakKind.Hard)?;
        }
    } else {
        let i: usize = 0;
        while (i < item_n) : (i += 1) {
            if (st.had_more_lines) break;
            switch (doc.items.buf[i]) {
                .Atom a => {
                    flushWord(doc, measurer, out, *st)?;
                    if (st.had_more_lines) break;
                    const w = clampNonneg(a.width);
                    const fitted = previewPendingWidth(doc, measurer, out, &st, false, w, true);
                    if ((!st.line_has_content && out.scratch_ws.len == 0) || fitted <= st.limit) {
                        if (!st.line_has_content && reachedLineCap(out, *st)) break;
                        emitPendingWs(doc, measurer, out, *st)?;
                        appendAtomRun(out, *st, i as u32, a)?;
                    } else {
                        out.scratch_ws.clearRetainingCapacity();
                        if (st.line_has_content) finishLine(doc, measurer, out, *st, false, BreakKind.Soft)?;
                        if (reachedLineCap(out, *st)) break;
                        appendAtomRun(out, *st, i as u32, a)?;
                    }
                },
                .Text sp => {
                    const style = doc.styles.buf[sp.style_ix as usize];
                    let pos: usize = sp.start as usize;
                    const end = pos + (sp.len as usize);
                    while (pos < end) {
                        const brk = nextLineBreak(text, pos, end);
                        let cur = pos;
                        while (cur < brk.seg_end && !st.had_more_lines) {
                            const d0 = decodeUtf8Lossy(text[0..brk.seg_end], cur);
                            if (d0.len == 0) break;
                            const want_ws = isBreakWhitespace(d0.codepoint);
                            let tok_end = cur + (d0.len as usize);
                            while (tok_end < brk.seg_end) {
                                const dn = decodeUtf8Lossy(text[0..brk.seg_end], tok_end);
                                if (dn.len == 0 || isBreakWhitespace(dn.codepoint) != want_ws) break;
                                tok_end += dn.len as usize;
                            }
                            const tw = measureSlice(measurer, text, cur, tok_end, style);
                            const piece = PositionedRun{
                                width: tw, item_ix: i as u32,
                                byte_start: cur as u32, byte_len: (tok_end - cur) as u32, style_ix: sp.style_ix,
                            };
                            if (want_ws) {
                                flushWord(doc, measurer, out, *st)?;
                                if (st.had_more_lines) break;
                                out.scratch_ws.push(piece) catch return RichError.OutOfMemory;
                            } else {
                                out.scratch_word.push(piece) catch return RichError.OutOfMemory;
                            }
                            cur = tok_end;
                        }
                        if (st.had_more_lines) break;
                        if (brk.found) {
                            flushWord(doc, measurer, out, *st)?;
                            if (st.had_more_lines) break;
                            if (out.scratch_ws.len > 0) {
                                const w_ws = previewPendingWidth(doc, measurer, out, &st, false, 0, false);
                                if (w_ws <= st.limit) {
                                    if (!st.line_has_content && reachedLineCap(out, *st)) break;
                                    emitPendingWs(doc, measurer, out, *st)?;
                                } else { out.scratch_ws.clearRetainingCapacity(); }
                            }
                            st.empty_style_ix = sp.style_ix;
                            if (!st.line_has_content && reachedLineCap(out, *st)) break;
                            finishLine(doc, measurer, out, *st, false, BreakKind.Hard)?;
                            st.pending_empty_line = true;
                            st.empty_style_ix = sp.style_ix;
                            if (reachedLineCap(out, *st)) break;
                        }
                        pos = brk.next_pos;
                    }
                },
            }
        }
        if (!st.had_more_lines) flushWord(doc, measurer, out, *st)?;
        if (!st.had_more_lines && out.scratch_ws.len > 0) {
            const w_ws = previewPendingWidth(doc, measurer, out, &st, false, 0, false);
            if (w_ws <= st.limit) {
                if (!st.line_has_content && reachedLineCap(out, *st)) out.scratch_ws.clearRetainingCapacity()
                else emitPendingWs(doc, measurer, out, *st)?;
            } else { out.scratch_ws.clearRetainingCapacity(); }
        }
        if (!st.had_more_lines && (st.line_has_content || st.pending_empty_line)) {
            finishLine(doc, measurer, out, *st, false, BreakKind.Hard)?;
        }
    }
    if (st.had_more_lines) applyFinalLineOverflow(doc, measurer, out, st.limit, base_style)?;
    if (docIsRtl(doc, base_style.direction)) reorderAllLinesRtl(doc, measurer, out, st.limit, base_style.text_align)?;
}
