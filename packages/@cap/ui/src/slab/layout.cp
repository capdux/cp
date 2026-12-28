// Origin: Ported from _ref/blood/pkg/ui/slab/layout.blood (MIT, anomalyco/blood, commit 302a713fa5f2)
// Phase 2 Layout Engine & `packages/taffy` Flexbox/Grid Bridge:
// (1) Deterministic `OutlineText` / pluggable `TextMeasurer` with greedy scalar word breaking;
// (2) Faithful 2-pass slab layout kernel (`fitW`, `growW`, `fitH`, `growH`, water-filling,
//     baseline alignment, RTL mirroring, Scroll/List/Sticky placement, <= 2 text probes/node);
// (3) Real `TaffyLayoutBridge` reusing `packages/taffy` (`TaffyTree`) for CSS Flexbox & Grid
//     layout with dirty-bit incremental caching and `Fenwick`/`VList` virtual list integration.
// Pure Safe CP Strict-RAII.

import std from "std";
import { ManagedVec, RaiiColError } from "cap:col";
import * as taffy from "../../../../taffy/src/index.cp";
import {
    FACE_REGULAR, MAX_LAYOUT_F32, NO_NODE, RUN_WRAP_HEIGHT_RATIO, Rect, utf8IsLead,
} from "../gpu/abi.cp";
import {
    Align, Direction, Font, GlyphMetrics, GridTrack, Insets, Justify, Size, Sizing, Style,
    TextTrim, trackedAdvance, trackedSpanWidth,
} from "../style.cp";
import { ListAt, VList } from "./fenwick.cp";
import {
    BUTTON_PAD_X, BUTTON_PAD_Y, CELL_BUTTON_PAD_X, CELL_BUTTON_PAD_Y, Decl, FIELD_PAD_Y,
    HOST_MEMO_MAX_BYTES, Laid, LayoutSource, NodeKind, READ_ONLY,
} from "./slab.cp";
import { SizeInputs, Tracks } from "./motion.cp";

fn isFiniteF32(v: f32): bool { const b: u32 = @bitCast(v); return (b & 0x7F80_0000) != 0x7F80_0000; }
fn nonnegF32(v: f32): f32 { return if (!isFiniteF32(v) || !(v > 0.0)) 0.0 else if (v > MAX_LAYOUT_F32) MAX_LAYOUT_F32 else v; }
// Deterministic Text Measurement (`OutlineText` & Pluggable `TextMeasurer`)

/// Greedy word wrap counted in UTF-8 scalars (ported from `_ref/blood/pkg/ui/inspect/tape.blood`).
pub struct TextBreaker {
    fit: u64 = 1, cur: u64 = 0, lines: u64 = 1, widest: u64 = 0,

    fn takeSpaces(*_, spaces: u64, tail: u64) {
        if (spaces == 0) return;
        if (_.cur + spaces + tail <= _.fit) { _.cur += spaces; return; }
        let rem = spaces;
        while (rem > 0) {
            const room: u64 = if (_.fit > _.cur) (_.fit - _.cur) else 0;
            const fit_sp: u64 = if (room >= rem) rem else room;
            if (fit_sp > 0) { _.cur += fit_sp - 1; rem -= fit_sp; } else { rem -= 1; }
            if (_.cur > _.widest) _.widest = _.cur;
            _.lines += 1; _.cur = 0;
            if (rem == 0 || rem + tail <= _.fit) break;
        }
        _.cur = rem;
    }

    fn takeWord(*_, spaces: *u64, n: u64) {
        if (n == 0) return;
        _.takeSpaces(spaces.*, n); spaces.* = 0;
        if (_.cur + n > _.fit && _.cur > 0) {
            if (_.cur > _.widest) _.widest = _.cur;
            _.lines += 1; _.cur = 0;
        }
        if (_.cur > 0) { _.cur += n; return; }
        const more_lines = (n - 1) / _.fit;
        _.lines += more_lines;
        _.cur = n - more_lines * _.fit;
        if (more_lines > 0 && _.fit > _.widest) _.widest = _.fit;
    }

    fn finish(*_): u64 { if (_.cur > _.widest) _.widest = _.cur; return _.widest; }
}

struct SpanBounds { lo: usize = 0, hi: usize = 0 }

fn clampByteSpan(total: usize, at: u32, len: u32): SpanBounds {
    const raw_lo: usize = at as usize;
    const lo = if (raw_lo <= total) raw_lo else total;
    const rem = total - lo;
    const take = if ((len as usize) <= rem) (len as usize) else rem;
    return SpanBounds{ lo: lo, hi: lo + take };
}

/// Deterministic fixed-advance text system (`advance = 7.0`, `line = 16.0`, `ascent = 12.0`, `cap = 9.0`).
pub struct OutlineText {
    advance: f32 = 7.0, line: f32 = 16.0, ascent: f32 = 12.0, cap: f32 = 9.0,

    static fn body(): OutlineText { return OutlineText{}; }
    static fn terminal(): OutlineText { return OutlineText{ advance: 1.0, line: 1.0, ascent: 1.0, cap: 0.0 }; }
    fn layoutSource(): LayoutSource { return LayoutSource.outlineSignature(_.advance, _.line, _.ascent, _.cap); }

    fn measureEmpty(font: Font): GlyphMetrics {
        const sc = font.effectiveScale();
        return font.setLines(GlyphMetrics{ w: 0.0, h: _.line * sc, base: _.ascent * sc, cap: _.cap * sc }, 1);
    }

    fn measureLine(font: Font, bytes: []const u8, at: u32, len: u32): GlyphMetrics {
        let scalars: u64 = 0;
        const sp = clampByteSpan(bytes.len, at, len);
        let i: usize = sp.lo;
        while (i < sp.hi) : (i += 1) { if (utf8IsLead(bytes[i])) scalars += 1; }
        const sc = font.effectiveScale();
        const adv = trackedAdvance(_.advance * sc, font.letter_spacing);
        return font.setLines(GlyphMetrics{ w: trackedSpanWidth(adv, scalars), h: _.line * sc, base: _.ascent * sc, cap: _.cap * sc }, 1);
    }

    fn measureWrap(font: Font, bytes: []const u8, at: u32, len: u32, width: f32): GlyphMetrics {
        const sc = font.effectiveScale();
        const adv = trackedAdvance(_.advance * sc, font.letter_spacing);
        const sp = clampByteSpan(bytes.len, at, len);
        if (sp.lo == sp.hi) return _.measureEmpty(font);
        const safe_w = nonnegF32(width);
        let fit: u64 = 1;
        if (adv > 0.0 && safe_w >= adv) {
            const ratio: f64 = (safe_w as f64) / (adv as f64);
            fit = if (ratio >= 1.0e15) 1_000_000_000_000_000 else (ratio as u64);
            if (fit < 1) fit = 1;
        }
        let br = TextBreaker{ fit: fit };
        let spaces: u64 = 0; let word: u64 = 0; let i: usize = sp.lo;
        while (i < sp.hi) : (i += 1) {
            const b = bytes[i];
            if (!utf8IsLead(b)) continue;
            if (b == '\n') {
                br.takeWord(*spaces, word); word = 0; br.takeSpaces(spaces, 0); spaces = 0;
                if (br.cur > br.widest) br.widest = br.cur;
                br.lines += 1; br.cur = 0;
            } else if (b == ' ') {
                br.takeWord(*spaces, word); word = 0; spaces += 1;
            } else { word += 1; }
        }
        br.takeWord(*spaces, word); br.takeSpaces(spaces, 0);
        const w = trackedSpanWidth(adv, br.finish());
        return font.setLines(GlyphMetrics{ w: w, h: (_.line * sc) * (br.lines as f32), base: _.ascent * sc, cap: _.cap * sc }, br.lines);
    }
}

pub type LineMeasureCb = fn (user_data: usize, font: Font, bytes: []const u8, at: u32, len: u32) GlyphMetrics;
pub type WrapMeasureCb = fn (user_data: usize, font: Font, bytes: []const u8, at: u32, len: u32, width: f32) GlyphMetrics;
pub type EmptyMeasureCb = fn (user_data: usize, font: Font) GlyphMetrics;

/// Pluggable zero-allocation text metrics backend (`OutlineText` default or host callback).
pub struct TextMeasurer {
    outline: OutlineText = OutlineText{}, line_cb: LineMeasureCb? = null,
    wrap_cb: WrapMeasureCb? = null, empty_cb: EmptyMeasureCb? = null, user_data: usize = 0,

    static fn outlineDefault(): TextMeasurer { return TextMeasurer{ outline: OutlineText.body() }; }
    static fn fromOutline(o: OutlineText): TextMeasurer { return TextMeasurer{ outline: o }; }
    static fn terminal(): TextMeasurer { return TextMeasurer{ outline: OutlineText.terminal() }; }

    static fn custom(user_data: usize, line_cb: LineMeasureCb, wrap_cb: WrapMeasureCb, empty_cb: EmptyMeasureCb): TextMeasurer {
        return TextMeasurer{ outline: OutlineText.body(), line_cb: line_cb, wrap_cb: wrap_cb, empty_cb: empty_cb, user_data: user_data };
    }

    fn measureLine(font: Font, bytes: []const u8, at: u32, len: u32): GlyphMetrics {
        if (cb := _.line_cb) return cb(_.user_data, font, bytes, at, len);
        return _.outline.measureLine(font, bytes, at, len);
    }
    fn measureWrap(font: Font, bytes: []const u8, at: u32, len: u32, width: f32): GlyphMetrics {
        if (cb := _.wrap_cb) return cb(_.user_data, font, bytes, at, len, width);
        return _.outline.measureWrap(font, bytes, at, len, width);
    }
    fn measureEmpty(font: Font): GlyphMetrics {
        if (cb := _.empty_cb) return cb(_.user_data, font);
        return _.outline.measureEmpty(font);
    }
}

// ============================================================================
// Medium Detection, Padding, Field Marks & Axis Clamping Helpers
// ============================================================================

pub fn isCellMediumMetrics(ink: GlyphMetrics, font: Font): bool {
    const sc = font.effectiveScale();
    return (ink.h > 0.0 && ink.h <= 1.0 && ink.base == ink.h) || (sc > 0.0 && ink.h > 0.0 && ink.h / sc <= 2.0);
}

fn buttonPad(style_pad: Insets, ink: GlyphMetrics, font: Font): Insets {
    if (style_pad.specified) return style_pad;
    if (isCellMediumMetrics(ink, font)) return Insets.xy(CELL_BUTTON_PAD_X, CELL_BUTTON_PAD_Y);
    return Insets.xy(BUTTON_PAD_X, BUTTON_PAD_Y);
}

fn editorPad(style_pad: Insets, ink: GlyphMetrics, font: Font): Insets {
    if (style_pad.specified) return style_pad;
    if (isCellMediumMetrics(ink, font)) return Insets.xy(CELL_BUTTON_PAD_X, CELL_BUTTON_PAD_Y);
    return Insets.xy(BUTTON_PAD_X, FIELD_PAD_Y);
}

pub struct FieldMarkInfo {
    multiline: bool = false,
    any: bool = false,
    placeholder: bool = false,
}

pub fn fieldMarkInfo(decl: &Decl, i: usize): FieldMarkInfo {
    const n = decl.marks.len;
    if (!decl.has_routes || n == 0 || i > (std.math.maxInt(u32) as usize) || decl.msg.buf[i] != null) {
        return FieldMarkInfo{};
    }
    const target_node: u32 = i as u32;
    let info = FieldMarkInfo{};
    let saw_label = false;
    let q = decl.markLowerBound(target_node);
    while (q < n && decl.marks.buf[q].node == target_node) : (q += 1) {
        const mk = decl.marks.buf[q];
        if (mk.multiline_field) {
            info.multiline = true;
            info.any = true;
        }
        if (mk.has_field_label && !saw_label) {
            saw_label = true;
            info.any = true;
            info.placeholder = mk.value_len == 0 && (mk.flags & READ_ONLY) == 0;
        }
        if (info.multiline && saw_label) break;
    }
    return info;
}

pub fn isMultilineField(decl: &Decl, i: usize): bool {
    return fieldMarkInfo(decl, i).multiline;
}

@inline
pub fn padX(p: Insets): f32 { return nonnegF32(p.left) + nonnegF32(p.right); }

@inline
pub fn padY(p: Insets): f32 { return nonnegF32(p.top) + nonnegF32(p.bottom); }

@inline
fn borderWOf(decl: &Decl, i: usize): f32 { return nonnegF32(decl.styleOf(i).border_w); }

@inline
fn gapOf(decl: &Decl, i: usize): f32 { return nonnegF32(decl.gap.buf[i]); }

@inline
fn fixedOr(l: Sizing, content: f32): f32 {
    switch (l) {
        .Fixed pt => return nonnegF32(pt),
        else => return nonnegF32(content),
    }
}

@inline
fn moreF32(a: f32, b: f32): f32 {
    const sa = nonnegF32(a);
    const sb = nonnegF32(b);
    return if (sb > sa) sb else sa;
}

pub struct AxisBounds {
    lo: f32 = 0.0,
    hi: f32 = 0.0,
}

@inline
pub fn effectiveBoundsAxis(decl: &Decl, i: usize, horizontal: bool): AxisBounds {
    const lo = nonnegF32(if (horizontal) decl.min_w.buf[i] else decl.min_h.buf[i]);
    const hi = nonnegF32(if (horizontal) decl.max_w.buf[i] else decl.max_h.buf[i]);
    return AxisBounds{ lo: lo, hi: if (hi > 0.0 && lo > hi) lo else hi };
}

@inline
pub fn clampAxis(decl: &Decl, i: usize, val: f32, horizontal: bool): f32 {
    const v = nonnegF32(val);
    const b = effectiveBoundsAxis(decl, i, horizontal);
    const capped = if (b.hi > 0.0 && v > b.hi) b.hi else v;
    return if (b.lo > 0.0 && capped < b.lo) b.lo else capped;
}

@inline
pub fn clampW(decl: &Decl, i: usize, val: f32): f32 { return clampAxis(decl, i, val, true); }

@inline
pub fn clampH(decl: &Decl, i: usize, val: f32): f32 { return clampAxis(decl, i, val, false); }

fn textRectWithDefault(at: Rect, pad: Insets, def_x: f32, def_y: f32): Rect {
    if (!pad.specified) return at.insetXy(def_x, def_y);
    return Rect.init(
        at.x + nonnegF32(pad.left),
        at.y + nonnegF32(pad.top),
        nonnegF32(at.w - padX(pad)),
        nonnegF32(at.h - padY(pad)),
    );
}

pub fn buttonTextRectIn(at: Rect, pad: Insets, cell: bool): Rect {
    return if (cell) textRectWithDefault(at, pad, CELL_BUTTON_PAD_X, CELL_BUTTON_PAD_Y)
        else textRectWithDefault(at, pad, BUTTON_PAD_X, BUTTON_PAD_Y);
}

pub fn editorTextRectIn(at: Rect, pad: Insets, cell: bool): Rect {
    return if (cell) textRectWithDefault(at, pad, CELL_BUTTON_PAD_X, CELL_BUTTON_PAD_Y)
        else textRectWithDefault(at, pad, BUTTON_PAD_X, FIELD_PAD_Y);
}

pub fn buttonTextRect(at: Rect, pad: Insets): Rect { return buttonTextRectIn(at, pad, false); }
pub fn editorTextRect(at: Rect, pad: Insets): Rect { return editorTextRectIn(at, pad, false); }

pub struct SpanInset {
    start: f32 = 0.0,
    len: f32 = 0.0,
}

/// Span `(start, len)` inset inward by `bw` on both ends (`len == 0.0` when `2 * bw >= len`).
pub fn insetSpan(start: f32, len: f32, bw: f32): SpanInset {
    if (bw == 0.0) return SpanInset{ start: start, len: len };
    const bw64: f64 = bw as f64;
    const rem64: f64 = (len as f64) - (bw64 + bw64);
    const rem: f32 = if (rem64 > 0.0) nonnegF32(rem64 as f32) else 0.0;
    if (!(rem > 0.0)) return SpanInset{ start: start, len: 0.0 };
    const ns: f32 = ((start as f64) + bw64) as f32;
    return SpanInset{ start: if (isFiniteF32(ns)) ns else start, len: rem };
}

/// Inner vertical viewport height of a `Scroll`/`List` after its inward `border_w` strip.
pub fn scrollViewportH(decl: &Decl, i: usize, r: Rect): f32 {
    const bw = borderWOf(decl, i);
    const sy = insetSpan(r.y, r.h, bw);
    const sx = insetSpan(r.x, r.w, bw);
    return if (sx.len > 0.0 && sy.len > 0.0) sy.len else 0.0;
}

pub struct JustifyPair {
    lead: f64 = 0.0,
    extra_gap: f64 = 0.0,
}

/// Main-axis `(lead, extra_gap)` for `count` children given container `inner` and `used` spans.
pub fn justifyOffsets(justify: Justify, inner: f64, used: f64, count: u64): JustifyPair {
    if (count == 0 || !std.math.isFinite(inner) || !std.math.isFinite(used)) return JustifyPair{};
    const slack = inner - used;
    if (!std.math.isFinite(slack) || slack == 0.0) return JustifyPair{};
    switch (justify) {
        .Start => return JustifyPair{},
        .Center => return JustifyPair{ lead: slack * 0.5, extra_gap: 0.0 },
        .End => return JustifyPair{ lead: slack, extra_gap: 0.0 },
        .SpaceBetween => {
            if (slack > 0.0 && count > 1) return JustifyPair{ lead: 0.0, extra_gap: slack / ((count - 1) as f64) };
            return JustifyPair{};
        },
        .SpaceAround => {
            if (slack > 0.0) {
                const step = slack / (count as f64);
                return JustifyPair{ lead: step * 0.5, extra_gap: step };
            }
            return JustifyPair{};
        },
        .SpaceEvenly => {
            if (slack > 0.0) {
                const step = slack / ((count + 1) as f64);
                return JustifyPair{ lead: step, extra_gap: step };
            }
            return JustifyPair{};
        },
    }
}

enum WaterFillMode { RowFill, ColFill, RowHug }
struct SpanRange { lo: f32 = 0.0, hi: f32? = null }

fn waterFillBounds(decl: &Decl, laid: &Laid, size_dim: Sizing, j: usize, mode: WaterFillMode): SpanRange? {
    switch (mode) {
        .RowFill, .ColFill => {
            switch (size_dim) {
                .Fill => {
                    const b = effectiveBoundsAxis(decl, j, mode == WaterFillMode.RowFill);
                    return SpanRange{ lo: b.lo, hi: if (b.hi > 0.0) b.hi else null };
                },
                else => return null,
            }
        },
        .RowHug => {
            switch (size_dim) {
                .Hug => {
                    const b = effectiveBoundsAxis(decl, j, true); const want = laid.nat.buf[j].w;
                    return SpanRange{ lo: b.lo, hi: if (want < b.lo) b.lo else want };
                },
                else => return null,
            }
        },
    }
}

/// Zero-allocation water-filling target `t` for `Fill` or overflowing `Row` `Hug` children.
fn waterFillShare(
    decl: &Decl, sizes: []const Sizing, laid: &Laid, i: usize, end_i: usize,
    budget: f32, mode: WaterFillMode, count: u64,
): f32 {
    if (count == 0 || !(budget > 0.0)) return 0.0;
    if (count == 1) return budget;
    const budget64: f64 = budget as f64;
    let sum_lo: f64 = 0.0; let sum_hi: f64 = 0.0; let max_hi: f32 = 0.0; let any_unbounded = false;
    let j: usize = i + 1;
    while (j < end_i) {
        if (span := waterFillBounds(decl, laid, sizes[j], j, mode)) {
            sum_lo += span.lo as f64;
            if (hi := span.hi) { sum_hi += hi as f64; if (hi > max_hi) max_hi = hi; } else { any_unbounded = true; }
        }
        j = decl.end_idx.buf[j] as usize;
    }
    if (sum_lo >= budget64) return 0.0;
    if (!any_unbounded && sum_hi <= budget64) return max_hi;
    let t_lo: f64 = 0.0; let t_hi: f64 = budget64; let prev_span: f64 = t_hi - t_lo;
    let t: f64 = budget64 / (count as f64); let iter: usize = 0;
    while (iter < 128) : (iter += 1) {
        let fixed_sum: f64 = 0.0; let free_count: f64 = 0.0; j = i + 1;
        while (j < end_i) {
            if (span := waterFillBounds(decl, laid, sizes[j], j, mode)) {
                const lo64: f64 = span.lo as f64;
                if (span.lo > 0.0 && t < lo64) fixed_sum += lo64
                else if (span.hi != null && t > ((span.hi.?) as f64)) fixed_sum += (span.hi.?) as f64
                else free_count += 1.0;
            }
            j = decl.end_idx.buf[j] as usize;
        }
        const total = fixed_sum + free_count * t;
        if (total == budget64) return t as f32;
        if (total < budget64) t_lo = t else t_hi = t;
        const span = t_hi - t_lo; const mid = (t_lo + t_hi) * 0.5;
        if (mid == t_lo || mid == t_hi) return mid as f32;
        const use_newton = iter == 0 || span <= prev_span * 0.5; prev_span = span;
        let cand = mid;
        if (free_count > 0.0) {
            const next_t = (budget64 - fixed_sum) / free_count;
            if (next_t == t) return t as f32;
            if (use_newton && next_t > t_lo && next_t < t_hi) cand = next_t;
        }
        if (cand == t) return cand as f32;
        t = cand;
    }
    return ((t_lo + t_hi) * 0.5) as f32;
}

@inline
fn acrossLen(l: Sizing, room: f32, nat: f32): f32 {
    switch (l) { .Fill => return room, .Fixed pt => return nonnegF32(pt), .Hug => return if (nat < room) nonnegF32(nat) else room }
}

@inline
fn gapsSpan(decl: &Decl, i: usize, count: u64): f32 { return if (count > 1) gapOf(decl, i) * ((count - 1) as f32) else 0.0; }

pub fn effectiveFace(f: Font): u8 { return if (f.explicit_face || f.face != 0) f.face else FACE_REGULAR; }

fn layoutFont(decl: &Decl, i: usize): Font {
    let f = decl.font.buf[i]; const face = effectiveFace(f);
    if (face != f.face) f.face = face;
    return f;
}

fn spanHasNewline(decl: &Decl, i: usize): bool {
    const start: usize = decl.text_at.buf[i] as usize;
    const end_b: usize = start + (decl.text_len.buf[i] as usize);
    if (end_b > decl.bytes.len) return false;
    const bs = decl.bytes.asSlice(); let k: usize = start;
    while (k < end_b) : (k += 1) { if (bs[k] == '\n') return true; }
    return false;
}

pub fn cacheableProbe(d: &Decl, i: usize): bool { return (d.text_len.buf[i] as usize) <= HOST_MEMO_MAX_BYTES; }

fn measureInk(decl: &Decl, i: usize, font: Font, measurer: &TextMeasurer, laid: *Laid, width: f32?): GlyphMetrics {
    laid.probes.buf[i] = laid.probes.buf[i] +| 1;
    const raw = if (w := width) measurer.measureWrap(font, decl.bytes.asSlice(), decl.text_at.buf[i], decl.text_len.buf[i], nonnegF32(w))
        else measurer.measureLine(font, decl.bytes.asSlice(), decl.text_at.buf[i], decl.text_len.buf[i]);
    return GlyphMetrics{ w: nonnegF32(raw.w), h: nonnegF32(raw.h), base: nonnegF32(raw.base), cap: nonnegF32(raw.cap) };
}

fn probeText(decl: &Decl, i: usize, measurer: &TextMeasurer, laid: *Laid, width: f32?): GlyphMetrics {
    const slot_idx = laid.memo.next; const blen: usize = decl.text_len.buf[i] as usize; const font = layoutFont(decl, i);
    if (slot_idx >= laid.memo.limit || !cacheableProbe(decl, i)) return measureInk(decl, i, font, measurer, laid, width);
    const start: usize = decl.text_at.buf[i] as usize;
    if (start + blen > decl.bytes.len) return measureInk(decl, i, font, measurer, laid, width);
    const bytes_slice = decl.bytes.asSlice()[start .. start + blen];
    laid.memo.next += 1;
    if (ink := laid.memo.find(slot_idx, bytes_slice, font, width)) return ink;
    const ink = measureInk(decl, i, font, measurer, laid, width);
    * = laid.memo.record(slot_idx, bytes_slice, font, width, ink) catch {};
    return ink;
}

fn lineInk(decl: &Decl, i: usize, measurer: &TextMeasurer, laid: *Laid): GlyphMetrics {
    if (decl.text_len.buf[i] != 0) return probeText(decl, i, measurer, laid, null);
    const raw = measurer.measureEmpty(layoutFont(decl, i));
    return GlyphMetrics{ w: 0.0, h: nonnegF32(raw.h), base: nonnegF32(raw.base), cap: nonnegF32(raw.cap) };
}

/// Content height of a column's children with gaps and vertical padding.
pub fn contentH(decl: &Decl, i: usize, nat: []const Size): f32 {
    const end_i: usize = decl.end_idx.buf[i] as usize;
    let total: f32 = 0.0; let count: u64 = 0; let j: usize = i + 1;
    while (j < end_i) { total += nat[j].h; count += 1; j = decl.end_idx.buf[j] as usize; }
    return total + gapsSpan(decl, i, count) + padY(decl.padOf(i));
}

/// Laid content height of a column's children using assigned target rects.
pub fn contentHLaid(decl: &Decl, i: usize, target_rects: []const Rect): f32 {
    const end_i: usize = decl.end_idx.buf[i] as usize;
    let total: f32 = 0.0; let count: u64 = 0; let j: usize = i + 1;
    while (j < end_i) { total += target_rects[j].h; count += 1; j = decl.end_idx.buf[j] as usize; }
    return total + gapsSpan(decl, i, count) + padY(decl.padOf(i));
}

fn widestChild(decl: &Decl, i: usize, laid: &Laid): f32 {
    const end_i: usize = decl.end_idx.buf[i] as usize;
    let w: f32 = 0.0; let j: usize = i + 1;
    while (j < end_i) { w = moreF32(w, laid.nat.buf[j].w); j = decl.end_idx.buf[j] as usize; }
    return w;
}

pub struct GridRow { h: f32 = 0.0, next: usize = 0 }

fn gridRow(decl: &Decl, j_start: usize, end_i: usize, cols: usize, laid: &Laid): GridRow {
    let h: f32 = 0.0; let k: usize = 0; let c: usize = j_start;
    while (c < end_i && k < cols) { h = moreF32(h, laid.nat.buf[c].h); k += 1; c = decl.end_idx.buf[c] as usize; }
    return GridRow{ h: h, next: c };
}

@inline
fn gridRowH(row: GridRow, first: usize, start: usize, end_i: usize, inner_h: f32): f32 {
    return if (start == first && row.next >= end_i) inner_h else row.h;
}

fn colFillShare(decl: &Decl, heights: []const Sizing, laid: &Laid, i: usize, room: f32): f32 {
    const end_i: usize = decl.end_idx.buf[i] as usize;
    let used: f32 = 0.0; let fills: u64 = 0; let fill_bounded = false; let count: u64 = 0;
    let j: usize = i + 1;
    while (j < end_i) {
        switch (heights[j]) {
            .Fill => {
                const b = effectiveBoundsAxis(decl, j, false);
                if (b.lo > 0.0 || b.hi > 0.0) fill_bounded = true;
                fills += 1;
            },
            else => { used += laid.nat.buf[j].h; },
        }
        count += 1; j = decl.end_idx.buf[j] as usize;
    }
    const left = room - used - gapsSpan(decl, i, count);
    if (fills > 0 && left > 0.0) {
        return if (fill_bounded) waterFillShare(decl, heights, laid, i, end_i, left, WaterFillMode.ColFill, fills) else left / (fills as f32);
    }
    return 0.0;
}

struct ColJustifyRes { lead: f32 = 0.0, extra_gap: f32 = 0.0 }

fn colJustify(decl: &Decl, heights: []const Sizing, laid: &Laid, i: usize, room: f32, justify: Justify): ColJustifyRes {
    const end_i: usize = decl.end_idx.buf[i] as usize;
    const share = colFillShare(decl, heights, laid, i, room);
    let used_children: f32 = 0.0; let count: u64 = 0; let j: usize = i + 1;
    while (j < end_i) {
        const is_fill = switch (heights[j]) { .Fill => true, else => false };
        used_children += clampH(decl, j, if (is_fill) share else laid.nat.buf[j].h);
        count += 1; j = decl.end_idx.buf[j] as usize;
    }
    const jp = justifyOffsets(justify, room as f64, (used_children + gapsSpan(decl, i, count)) as f64, count);
    return ColJustifyRes{ lead: jp.lead as f32, extra_gap: jp.extra_gap as f32 };
}

/// First baseline below the top of node `j` at height `h`, matching painted text runs.
pub fn resolvedBase(decl: &Decl, laid: &Laid, j: usize, h: f32): f32 {
    return resolvedBaseAt(decl, decl.h.asSlice(), laid, j, h, true);
}

fn resolvedBaseAt(decl: &Decl, heights: []const Sizing, laid: &Laid, j: usize, h: f32, cached: bool): f32 {
    const kind = decl.kind.buf[j];
    const is_text_or_btn = switch (kind) { .Text, .Button => true, else => false };
    if (is_text_or_btn) {
        const cap_v = laid.cap.buf[j];
        const lh = laid.line_h.buf[j];
        if (cap_v == 0.0 && lh == 0.0) return laid.base.buf[j];
        const pad = decl.padOf(j);
        const text_trim = decl.styleOf(j).text_trim;
        const is_btn = switch (kind) { .Button => true, else => false };
        const tr = if (is_btn)
            buttonTextRectIn(Rect.init(0.0, 0.0, 0.0, h), pad, laid.cell_medium)
        else
            Rect.init(0.0, nonnegF32(pad.top), 0.0, nonnegF32(h - padY(pad)));
        if (cap_v > 0.0) return tr.y + (tr.h + cap_v) * 0.5;
        const size_pt = decl.font.buf[j].effectivePt();
        const fi = if (is_btn) fieldMarkInfo(decl, j) else FieldMarkInfo{};
        const single = (fi.any && !fi.multiline)
            || (size_pt > 0.0 && tr.h <= size_pt * RUN_WRAP_HEIGHT_RATIO)
            || (text_trim == TextTrim.Cap && !fi.any);
        return if (single) laid.base.buf[j] + (tr.h - lh) * 0.5 else laid.base.buf[j];
    }
    const end_j: usize = decl.end_idx.buf[j] as usize;
    if ((cached && h == laid.nat.buf[j].h) || end_j <= j + 1) return laid.base.buf[j];
    const pad = decl.padOf(j);
    const pt = nonnegF32(pad.top);
    const inner = nonnegF32(h - padY(pad));
    const c0 = j + 1;
    switch (kind) {
        .Row align_mode => {
            if (align_mode == Align.Baseline) {
                let u: f32 = 0.0;
                let d_val: f32 = 0.0;
                let c: usize = c0;
                while (c < end_j) {
                    const ch = clampH(decl, c, acrossLen(heights[c], inner, laid.nat.buf[c].h));
                    const cb = resolvedBaseAt(decl, heights, laid, c, ch, true);
                    u = moreF32(u, cb);
                    d_val = moreF32(d_val, ch - cb);
                    c = decl.end_idx.buf[c] as usize;
                }
                const group = u + d_val;
                const is_fixed = switch (heights[j]) { .Fixed _ => true, else => false };
                const extra: f32 = if (group < inner && is_fixed) (inner - group) * 0.5 else 0.0;
                return pt + u + extra;
            }
            const ch = clampH(decl, c0, acrossLen(heights[c0], inner, laid.nat.buf[c0].h));
            let off: f32 = 0.0;
            if (align_mode == Align.Center) off = (inner - ch) / 2.0
            else if (align_mode == Align.End) off = inner - ch;
            return resolvedBaseAt(decl, heights, laid, c0, ch, true) + pt + off;
        },
        .Stack => {
            const ch = clampH(decl, c0, acrossLen(heights[c0], inner, laid.nat.buf[c0].h));
            return pt + resolvedBaseAt(decl, heights, laid, c0, ch, true);
        },
        .Col _ => {
            const is_fill = switch (heights[c0]) { .Fill => true, else => false };
            const ch = clampH(decl, c0, if (is_fill) colFillShare(decl, heights, laid, j, inner) else laid.nat.buf[c0].h);
            const justify = decl.justify.buf[j];
            const lead: f32 = if (justify == Justify.Start) 0.0 else colJustify(decl, heights, laid, j, inner, justify).lead;
            return pt + lead + resolvedBaseAt(decl, heights, laid, c0, ch, true);
        },
        .Scroll => {
            const ins = insetSpan(0.0, h, borderWOf(decl, j));
            const s_inner = nonnegF32(ins.len - padY(pad));
            const is_fill = switch (heights[c0]) { .Fill => true, else => false };
            const ch = clampH(decl, c0, if (is_fill) colFillShare(decl, heights, laid, j, s_inner) else laid.nat.buf[c0].h);
            return ins.start + pt + resolvedBaseAt(decl, heights, laid, c0, ch, true);
        },
        .Grid gd => {
            const n: usize = gd.cols as usize;
            const is_fill = switch (heights[c0]) { .Fill => true, else => false };
            const ch = clampH(decl, c0, if (n > 0 && is_fill)
                gridRowH(gridRow(decl, c0, end_j, n, laid), c0, c0, end_j, inner)
            else
                laid.nat.buf[c0].h);
            return pt + resolvedBaseAt(decl, heights, laid, c0, ch, true);
        },
        .List _ => {
            const ins = insetSpan(0.0, h, borderWOf(decl, j));
            return ins.start + pt + resolvedBaseAt(decl, heights, laid, c0, laid.nat.buf[c0].h, true);
        },
        else => return laid.base.buf[j],
    }
}

// ============================================================================
// 2-Pass Slab Layout Kernel (`fitW`, `growW`, `fitH`, `growH`, `place`)
// ============================================================================

@inline
fn unnarrowedW(width: Sizing, assigned_w: f32, nat_w: f32, max_w: f32): bool {
    const is_fixed = switch (width) { .Fixed _ => true, else => false };
    return !is_fixed && nat_w < MAX_LAYOUT_F32 && !(max_w > 0.0 && nat_w >= max_w) && assigned_w >= nat_w;
}

@inline
pub fn textSkipsMeasure(decl: &Decl, w: Sizing, h: Sizing, i: usize): bool {
    const wf = switch (w) { .Fixed _ => true, else => false };
    const hf = switch (h) { .Fixed _ => true, else => false };
    return decl.styleOf(i).skip_text_measure && wf && hf;
}

@inline
pub fn textWraps(decl: &Decl, width: Sizing, laid: &Laid, i: usize, assigned_w: f32): bool {
    const b = effectiveBoundsAxis(decl, i, true);
    return decl.styleOf(i).text_trim != TextTrim.Cap
        && !unnarrowedW(width, assigned_w, laid.nat.buf[i].w, b.hi)
        && nonnegF32(assigned_w - padX(decl.padOf(i))) < laid.line.buf[i];
}

@inline
pub fn textProbesWrap(decl: &Decl, w: Sizing, h: Sizing, laid: &Laid, i: usize, assigned_w: f32): bool {
    const hf = switch (h) { .Fixed _ => true, else => false };
    return !hf && textWraps(decl, w, laid, i, assigned_w);
}

fn fitTracks(decl: &Decl, i: usize, at: usize, cols: usize, laid: *Laid): f32 {
    let c: usize = 0;
    while (c < cols) : (c += 1) {
        laid.track_w.buf[at + c] = switch (decl.tracks.buf[at + c]) { .Fixed pt => nonnegF32(pt), else => 0.0 };
    }
    if (cols > 0) {
        const end_i: usize = decl.end_idx.buf[i] as usize;
        let k: usize = 0; let j: usize = i + 1;
        while (j < end_i) {
            const col_i = at + (k % cols);
            const is_fixed = switch (decl.tracks.buf[col_i]) { .Fixed _ => true, else => false };
            if (!is_fixed) laid.track_w.buf[col_i] = moreF32(laid.track_w.buf[col_i], laid.nat.buf[j].w);
            k += 1; j = decl.end_idx.buf[j] as usize;
        }
    }
    let raw_total: f32 = 0.0; let fixed_total: f64 = 0.0; let frs: f64 = 0.0; let frs32: f32 = 0.0; let max_unit: f64 = 0.0;
    c = 0;
    while (c < cols) : (c += 1) {
        const tw = laid.track_w.buf[at + c]; raw_total += tw;
        switch (decl.tracks.buf[at + c]) {
            .Fr weight => {
                const w = nonnegF32(weight); frs32 += w;
                if (w > 0.0) {
                    const w64: f64 = w as f64; frs += w64;
                    const unit = (tw as f64) / w64;
                    if (unit > max_unit) max_unit = unit;
                }
            },
            else => { fixed_total += tw as f64; },
        }
    }
    const gap_total = gapsSpan(decl, i, cols as u64);
    if (frs > 0.0 && isFiniteF32(frs32)) {
        const total64 = fixed_total + max_unit * frs + (gap_total as f64);
        return if (total64 >= (MAX_LAYOUT_F32 as f64)) MAX_LAYOUT_F32 else nonnegF32(total64 as f32);
    }
    return raw_total + gap_total;
}

/// Pass 1 up: computes node `i`'s natural width (and leaf natural height/baseline).
pub fn fitW(decl: &Decl, widths: []const Sizing, heights: []const Sizing, i: usize, measurer: &TextMeasurer, laid: *Laid) {
    const end_i: usize = decl.end_idx.buf[i] as usize;
    const pad = decl.padOf(i); const px = padX(pad);
    let content: f32 = 0.0;
    switch (decl.kind.buf[i]) {
        .Text => {
            const text_trim = decl.styleOf(i).text_trim;
            const multi = text_trim != TextTrim.Cap && decl.text_len.buf[i] != 0 && spanHasNewline(decl, i);
            let ink = GlyphMetrics{};
            if (textSkipsMeasure(decl, widths[i], heights[i], i)) {
                const raw = measurer.measureEmpty(layoutFont(decl, i));
                ink = GlyphMetrics{ w: 0.0, h: nonnegF32(raw.h), base: nonnegF32(raw.base), cap: nonnegF32(raw.cap) };
            } else if (multi) { ink = probeText(decl, i, measurer, laid, 1.0e9); }
            else { ink = lineInk(decl, i, measurer, laid); }
            laid.line.buf[i] = ink.w;
            const nat_h = clampH(decl, i, fixedOr(heights[i], ink.h + padY(pad)));
            laid.nat.buf[i].h = nat_h;
            const cap_v: f32 = if (text_trim == TextTrim.Cap && ink.cap > 0.0) ink.cap else 0.0;
            laid.cap.buf[i] = cap_v;
            laid.line_h.buf[i] = if (cap_v == 0.0 && !multi && !isCellMediumMetrics(ink, decl.font.buf[i])) ink.h else 0.0;
            laid.base.buf[i] = nonnegF32(pad.top) + (if (cap_v > 0.0) (nonnegF32(nat_h - padY(pad)) + cap_v) * 0.5 else ink.base);
            content = ink.w + px;
        },
        .Button => {
            const ink = lineInk(decl, i, measurer, laid); laid.line.buf[i] = ink.w;
            const text_trim = decl.styleOf(i).text_trim; const fi = fieldMarkInfo(decl, i);
            const cell = isCellMediumMetrics(ink, decl.font.buf[i]);
            const bp = if (fi.multiline) editorPad(pad, ink, decl.font.buf[i]) else buttonPad(pad, ink, decl.font.buf[i]);
            const pt = nonnegF32(bp.top); const pb = nonnegF32(bp.bottom);
            const nat_h = clampH(decl, i, fixedOr(heights[i], ink.h + pt + pb));
            laid.nat.buf[i].h = nat_h;
            const cap_v: f32 = if (text_trim == TextTrim.Cap && ink.cap > 0.0 && !cell && !fi.any) ink.cap else 0.0;
            laid.cap.buf[i] = cap_v;
            laid.line_h.buf[i] = if (cap_v == 0.0 && !fi.multiline && !cell) ink.h else 0.0;
            laid.base.buf[i] = pt + (if (cap_v > 0.0) (nonnegF32(nat_h - pt - pb) + cap_v) * 0.5 else ink.base);
            content = ink.w + nonnegF32(bp.left) + nonnegF32(bp.right);
        },
        .Spacer, .Icon => { laid.nat.buf[i].h = clampH(decl, i, fixedOr(heights[i], 0.0)); laid.base.buf[i] = laid.nat.buf[i].h; },
        .Surface _ => { laid.nat.buf[i].h = clampH(decl, i, fixedOr(heights[i], 0.0)); laid.base.buf[i] = laid.nat.buf[i].h; },
        .Row _ => {
            let sum: f32 = 0.0; let count: u64 = 0; let j: usize = i + 1;
            while (j < end_i) { sum += laid.nat.buf[j].w; count += 1; j = decl.end_idx.buf[j] as usize; }
            content = sum + gapsSpan(decl, i, count) + px;
        },
        .Grid gd => { content = fitTracks(decl, i, gd.at as usize, gd.cols as usize, laid) + px; },
        .Col _ => { content = widestChild(decl, i, laid) + px; },
        .List _ => { content = widestChild(decl, i, laid) + px; },
        .Scroll, .Stack => { content = widestChild(decl, i, laid) + px; },
    }
    laid.nat.buf[i].w = clampW(decl, i, fixedOr(widths[i], content));
}

fn stretchW(decl: &Decl, widths: []const Sizing, i: usize, x0: f32, room: f32, align_mode: Align, laid: *Laid) {
    const end_i: usize = decl.end_idx.buf[i] as usize;
    let j: usize = i + 1;
    while (j < end_i) {
        const cw = clampW(decl, j, acrossLen(widths[j], room, laid.nat.buf[j].w));
        let off: f32 = 0.0;
        if (align_mode == Align.Center) off = (room - cw) / 2.0 else if (align_mode == Align.End) off = room - cw;
        laid.target.buf[j].x = x0 + off; laid.target.buf[j].w = cw;
        j = decl.end_idx.buf[j] as usize;
    }
}

/// Pass 1 down: distributes assigned width to children and wraps constrained text (probe 2).
pub fn growW(decl: &Decl, widths: []const Sizing, heights: []const Sizing, i: usize, measurer: &TextMeasurer, laid: *Laid) {
    if (i == 0) laid.target.buf[0].w = clampW(decl, 0, laid.target.buf[0].w);
    const r = laid.target.buf[i]; const end_i: usize = decl.end_idx.buf[i] as usize;
    const pad = decl.padOf(i); const px = padX(pad);
    const inner_w = nonnegF32(r.w - px); const x0 = r.x + nonnegF32(pad.left);
    const unnarrowed = unnarrowedW(widths[i], r.w, laid.nat.buf[i].w, effectiveBoundsAxis(decl, i, true).hi);
    switch (decl.kind.buf[i]) {
        .Text => {
            if (textProbesWrap(decl, widths[i], heights[i], laid, i, r.w)) {
                const ink = probeText(decl, i, measurer, laid, inner_w);
                laid.nat.buf[i].h = clampH(decl, i, fixedOr(heights[i], ink.h + padY(pad)));
            }
        },
        .Row _ => {
            let fixed_total: f32 = 0.0; let hug_wanted: f32 = 0.0; let hug_min_total: f64 = 0.0;
            let fill_nat: f32 = 0.0; let fills_equal = true; let fill_bounded = false;
            let hugs: u64 = 0; let fills: u64 = 0; let count: u64 = 0;
            let j: usize = i + 1;
            while (j < end_i) {
                switch (widths[j]) {
                    .Fill => {
                        const nw = laid.nat.buf[j].w;
                        if (fills == 0) fill_nat = nw else if (nw != fill_nat) fills_equal = false;
                        const jb = effectiveBoundsAxis(decl, j, true);
                        if (jb.lo > 0.0 || jb.hi > 0.0) fill_bounded = true;
                        fills += 1;
                    },
                    .Fixed pt => { fixed_total += clampW(decl, j, pt); },
                    .Hug => {
                        hug_wanted += laid.nat.buf[j].w;
                        const jb = effectiveBoundsAxis(decl, j, true);
                        if (jb.lo > 0.0) hug_min_total += jb.lo as f64;
                        hugs += 1;
                    },
                }
                count += 1; j = decl.end_idx.buf[j] as usize;
            }
            const gap_v = gapOf(decl, i);
            const available = nonnegF32(inner_w - fixed_total - gapsSpan(decl, i, count));
            const hugs_fit = unnarrowed || hug_wanted <= available;
            const hug_total = if (hug_wanted < available) hug_wanted else available;
            const hug_cap = if (!hugs_fit && hugs > 1) waterFillShare(decl, widths, laid, i, end_i, hug_total, WaterFillMode.RowHug, hugs) else hug_total;
            const left_for_fills = nonnegF32(available - hug_total);
            let share: f32 = 0.0;
            if (fills > 0) {
                const raw = if (fill_bounded) waterFillShare(decl, widths, laid, i, end_i, left_for_fills, WaterFillMode.RowFill, fills) else left_for_fills / (fills as f32);
                share = if (unnarrowed && fills_equal) moreF32(raw, fill_nat) else raw;
            }
            const base_slack: f64 = if ((hug_total as f64) > hug_min_total) ((hug_total as f64) - hug_min_total) else 0.0;
            let compact_extra: f64 = 0.0;
            if (!hugs_fit && hugs > 1 && hug_cap > 0.0) {
                j = i + 1;
                while (j < end_i) {
                    const is_hug = switch (widths[j]) { .Hug => true, else => false };
                    if (is_hug && laid.nat.buf[j].w < hug_cap) {
                        const jb = effectiveBoundsAxis(decl, j, true);
                        compact_extra += (clampW(decl, j, laid.nat.buf[j].w) as f64) - (jb.lo as f64);
                    }
                    j = decl.end_idx.buf[j] as usize;
                }
            }
            const reserve_compact = compact_extra > 0.0 && compact_extra <= base_slack;
            let hug_slack = if (reserve_compact) (base_slack - compact_extra) else base_slack;
            let x: f64 = x0 as f64; let used_children: f64 = 0.0;
            j = i + 1;
            while (j < end_i) {
                let w: f32 = 0.0;
                switch (widths[j]) {
                    .Fill => { w = clampW(decl, j, share); },
                    .Fixed pt => { w = clampW(decl, j, pt); },
                    .Hug => {
                        const want = laid.nat.buf[j].w;
                        if (hugs_fit) { w = want; } else {
                            const jb = effectiveBoundsAxis(decl, j, true);
                            const base_v = if (reserve_compact && want < hug_cap) clampW(decl, j, want) else jb.lo;
                            const base64: f64 = base_v as f64; const rem64 = base64 + hug_slack;
                            let room = nonnegF32(rem64 as f32); const room64: f64 = room as f64;
                            if (room > 0.0 && (room64 > rem64 || room64 - base64 > hug_slack)) {
                                const bits: u32 = @bitCast(room); room = @bitCast(bits - 1);
                            }
                            const capped = if (want < hug_cap) want else hug_cap;
                            const got = clampW(decl, j, if (capped < room) capped else room);
                            const spent = (got as f64) - base64;
                            hug_slack = if (hug_slack > spent) (hug_slack - spent) else 0.0;
                            w = got;
                        }
                    },
                }
                laid.target.buf[j].x = x as f32; laid.target.buf[j].w = w;
                used_children += w as f64; x += (w as f64) + (gap_v as f64);
                j = decl.end_idx.buf[j] as usize;
            }
            const justify = decl.justify.buf[i];
            if (justify != Justify.Start && count > 0) {
                const jp = justifyOffsets(justify, inner_w as f64, used_children + ((count - 1) as f64) * (gap_v as f64), count);
                if (jp.lead != 0.0 || jp.extra_gap > 0.0) {
                    const step_gap = (gap_v as f64) + jp.extra_gap;
                    let jx: f64 = (x0 as f64) + jp.lead;
                    j = i + 1;
                    while (j < end_i) {
                        laid.target.buf[j].x = jx as f32;
                        jx += (laid.target.buf[j].w as f64) + step_gap;
                        j = decl.end_idx.buf[j] as usize;
                    }
                }
            }
        },
        .Grid gd => {
            const a: usize = gd.at as usize; const n: usize = gd.cols as usize;
            let fixed_sum: f32 = 0.0; let frs: f32 = 0.0; let c: usize = 0;
            while (c < n) : (c += 1) {
                switch (decl.tracks.buf[a + c]) {
                    .Fr weight => { const w = nonnegF32(weight); if (w - w == 0.0) frs += w; },
                    else => { fixed_sum += laid.track_w.buf[a + c]; },
                }
            }
            const left = nonnegF32(inner_w - fixed_sum - gapsSpan(decl, i, n as u64));
            if (frs > 0.0 && frs - frs == 0.0) {
                c = 0;
                while (c < n) : (c += 1) {
                    switch (decl.tracks.buf[a + c]) {
                        .Fr weight => {
                            const w = nonnegF32(weight); const raw = left * (w / frs);
                            laid.track_w.buf[a + c] = if (unnarrowed && w > 0.0) moreF32(raw, laid.track_w.buf[a + c]) else raw;
                        },
                        else => {},
                    }
                }
            }
            if (n > 0) {
                let k: usize = 0; let x = x0; let j: usize = i + 1;
                while (j < end_i) {
                    const col_i = k % n; if (col_i == 0) x = x0;
                    const tw = laid.track_w.buf[a + col_i];
                    laid.target.buf[j].x = x; laid.target.buf[j].w = clampW(decl, j, acrossLen(widths[j], tw, laid.nat.buf[j].w));
                    x += tw + gapOf(decl, i); k += 1; j = decl.end_idx.buf[j] as usize;
                }
            }
        },
        .Col align_mode => {
            const room = if (unnarrowed && px > 0.0) moreF32(inner_w, widestChild(decl, i, laid)) else inner_w;
            stretchW(decl, widths, i, x0, room, align_mode, laid);
        },
        .Scroll, .Stack => {
            const room = if (unnarrowed && px > 0.0) moreF32(inner_w, widestChild(decl, i, laid)) else inner_w;
            stretchW(decl, widths, i, x0, room, Align.Start, laid);
        },
        .List _ => {
            const room = if (unnarrowed && px > 0.0) moreF32(inner_w, widestChild(decl, i, laid)) else inner_w;
            stretchW(decl, widths, i, x0, room, Align.Start, laid);
        },
        .Button => {
            const hf = switch (heights[i]) { .Fixed _ => true, else => false };
            if (!hf && decl.text_len.buf[i] != 0 && isMultilineField(decl, i)) {
                const ep = editorPad(pad, GlyphMetrics{ w: laid.line.buf[i], h: laid.nat.buf[i].h, base: laid.base.buf[i] }, decl.font.buf[i]);
                const text_w = nonnegF32(r.w - padX(ep));
                if ((!unnarrowed && text_w < laid.line.buf[i]) || spanHasNewline(decl, i)) {
                    const ink = probeText(decl, i, measurer, laid, text_w);
                    laid.nat.buf[i].h = clampH(decl, i, fixedOr(heights[i], ink.h + padY(ep)));
                }
            }
        },
        .Spacer, .Icon => {},
        .Surface _ => {},
    }
    if (decl.styleOf(i).direction == Direction.RightToLeft) {
        let j: usize = i + 1;
        while (j < end_i) {
            const child = laid.target.buf[j];
            laid.target.buf[j].x = r.x + (r.w - child.w) - (child.x - r.x);
            j = decl.end_idx.buf[j] as usize;
        }
    }
}

/// Pass 2 up: computes natural height & first baseline after text wrapping.
pub fn fitH(decl: &Decl, heights: []const Sizing, i: usize, laid: *Laid) {
    const end_i: usize = decl.end_idx.buf[i] as usize;
    const pad = decl.padOf(i);
    const py = padY(pad);
    let natural: f32 = 0.0;
    switch (decl.kind.buf[i]) {
        .Text, .Button, .Spacer, .Icon => { return; },
        .Surface _ => { return; },
        .Row align_mode => {
            let up: f32 = 0.0;
            let down: f32 = 0.0;
            let tall: f32 = 0.0;
            let j: usize = i + 1;
            while (j < end_i) {
                const jb = if (align_mode == Align.Baseline)
                    resolvedBaseAt(decl, heights, laid, j, laid.nat.buf[j].h, true)
                else
                    laid.base.buf[j];
                up = moreF32(up, jb);
                down = moreF32(down, laid.nat.buf[j].h - jb);
                tall = moreF32(tall, laid.nat.buf[j].h);
                j = decl.end_idx.buf[j] as usize;
            }
            natural = (if (align_mode == Align.Baseline) (up + down) else tall) + py;
        },
        .Grid gd => {
            const n: usize = gd.cols as usize;
            let total: f32 = 0.0;
            let rows: u64 = 0;
            if (n > 0) {
                let j: usize = i + 1;
                while (j < end_i) {
                    const row = gridRow(decl, j, end_i, n, laid);
                    total += row.h;
                    rows += 1;
                    j = row.next;
                }
            }
            natural = total + gapsSpan(decl, i, rows) + py;
        },
        .Stack => {
            let tall: f32 = 0.0;
            let j: usize = i + 1;
            while (j < end_i) {
                tall = moreF32(tall, laid.nat.buf[j].h);
                j = decl.end_idx.buf[j] as usize;
            }
            natural = tall + py;
        },
        .Col _ => { natural = contentH(decl, i, laid.nat.asSlice()); },
        .Scroll => { natural = contentH(decl, i, laid.nat.asSlice()); },
        .List _ => { natural = contentH(decl, i, laid.nat.asSlice()); },
    }
    const h = clampH(decl, i, fixedOr(heights[i], natural));
    laid.nat.buf[i].h = h;
    laid.base.buf[i] = if (end_i > i + 1) resolvedBaseAt(decl, heights, laid, i, h, false) else nonnegF32(pad.top);
}

fn stackH(decl: &Decl, heights: []const Sizing, i: usize, laid: *Laid, top: f32, room: f32, allow_fill: bool, justify: Justify) {
    const end_i: usize = decl.end_idx.buf[i] as usize;
    const gap_v = gapOf(decl, i);
    const share: f32 = if (allow_fill) colFillShare(decl, heights, laid, i, room) else 0.0;
    let y = top;
    let used_children: f32 = 0.0;
    let count: u64 = 0;
    let j: usize = i + 1;
    while (j < end_i) {
        const is_fill = switch (heights[j]) { .Fill => true, else => false };
        const h = clampH(decl, j, if (allow_fill && is_fill) share else laid.nat.buf[j].h);
        laid.target.buf[j].y = y;
        laid.target.buf[j].h = h;
        used_children += h;
        count += 1;
        y += h + gap_v;
        j = decl.end_idx.buf[j] as usize;
    }
    if (justify != Justify.Start && count > 0) {
        const used: f64 = (used_children + gapsSpan(decl, i, count)) as f64;
        const jp = justifyOffsets(justify, room as f64, used, count);
        const lead: f32 = jp.lead as f32;
        const extra_gap: f32 = jp.extra_gap as f32;
        if (lead != 0.0 || extra_gap > 0.0) {
            const step_gap = gap_v + extra_gap;
            let jy = top + lead;
            j = i + 1;
            while (j < end_i) {
                laid.target.buf[j].y = jy;
                jy += laid.target.buf[j].h + step_gap;
                j = decl.end_idx.buf[j] as usize;
            }
        }
    }
}

/// Positions realized rows and sticky header of a `NodeKind.List` container.
pub fn layoutListChildren(decl: &Decl, heights: []const Sizing, i: usize, list_at_idx: u32, laid: *Laid) {
    const r = laid.target.buf[i];
    const end_i: usize = decl.end_idx.buf[i] as usize;
    const pad = decl.padOf(i);
    const ins = insetSpan(r.y, r.h, borderWOf(decl, i));
    const ly0 = ins.start + nonnegF32(pad.top);
    const l_inner_h = nonnegF32(ins.len - padY(pad));
    const la = decl.lists.buf[list_at_idx as usize];
    let above: f32 = 0.0;
    let k: u64 = 0;
    let j: usize = i + 1;
    while (j < end_i && la.first < la.anchor && k < la.anchor - la.first) {
        above += laid.nat.buf[j].h;
        k += 1;
        j = decl.end_idx.buf[j] as usize;
    }
    stackH(decl, heights, i, laid, ly0 + la.top - above, l_inner_h, false, Justify.Start);
    if (st := la.sticky) {
        let count: u64 = 0;
        let last: usize = end_i;
        let dup: usize = end_i;
        const has_dup = la.first <= st.row && st.row < la.end;
        const dup_k: u64 = if (has_dup) (st.row - la.first) else 0;
        j = i + 1;
        while (j < end_i) {
            if (has_dup && count == dup_k) dup = j;
            last = j;
            count += 1;
            j = decl.end_idx.buf[j] as usize;
        }
        const realized: u64 = if (la.end > la.first) (la.end - la.first) else 0;
        if (last < end_i) laid.target.buf[last].y = ly0 + st.y;
        if (count > realized && dup < last) {
            const hide_y = r.y - nonnegF32(laid.target.buf[dup].h);
            if (laid.target.buf[dup].y > hide_y) laid.target.buf[dup].y = hide_y;
        }
    }
}

/// Pass 2 down: distributes heights and y positions to direct children.
pub fn growH(decl: &Decl, heights: []const Sizing, i: usize, laid: *Laid) {
    if (i == 0) laid.target.buf[0].h = clampH(decl, 0, laid.target.buf[0].h);
    const r = laid.target.buf[i];
    const end_i: usize = decl.end_idx.buf[i] as usize;
    const pad = decl.padOf(i);
    const inner_h = nonnegF32(r.h - padY(pad));
    const y0 = r.y + nonnegF32(pad.top);
    switch (decl.kind.buf[i]) {
        .Col _ => { stackH(decl, heights, i, laid, y0, inner_h, true, decl.justify.buf[i]); },
        .Scroll => {
            const ins = insetSpan(r.y, r.h, borderWOf(decl, i));
            stackH(decl, heights, i, laid, ins.start + nonnegF32(pad.top), nonnegF32(ins.len - padY(pad)), true, Justify.Start);
        },
        .List at_idx => { layoutListChildren(decl, heights, i, at_idx, laid); },
        .Row align_mode => {
            const row_base: f32 = if (align_mode == Align.Baseline) resolvedBaseAt(decl, heights, laid, i, r.h, false) else 0.0;
            let j: usize = i + 1;
            while (j < end_i) {
                const h = clampH(decl, j, acrossLen(heights[j], inner_h, laid.nat.buf[j].h));
                laid.target.buf[j].h = h;
                switch (align_mode) {
                    .Start => { laid.target.buf[j].y = y0; },
                    .Center => { laid.target.buf[j].y = y0 + (inner_h - h) / 2.0; },
                    .End => { laid.target.buf[j].y = y0 + inner_h - h; },
                    .Baseline => { laid.target.buf[j].y = r.y + row_base - resolvedBaseAt(decl, heights, laid, j, h, true); },
                }
                j = decl.end_idx.buf[j] as usize;
            }
        },
        .Stack => {
            let j: usize = i + 1;
            while (j < end_i) {
                laid.target.buf[j].y = y0;
                laid.target.buf[j].h = clampH(decl, j, acrossLen(heights[j], inner_h, laid.nat.buf[j].h));
                j = decl.end_idx.buf[j] as usize;
            }
        },
        .Grid gd => {
            const n: usize = gd.cols as usize;
            if (n > 0) {
                let y = y0;
                let j: usize = i + 1;
                while (j < end_i) {
                    const row = gridRow(decl, j, end_i, n, laid);
                    const row_h = gridRowH(row, i + 1, j, end_i, inner_h);
                    let c: usize = j;
                    while (c < row.next) {
                        laid.target.buf[c].y = y;
                        const is_fill = switch (heights[c]) { .Fill => true, else => false };
                        laid.target.buf[c].h = clampH(decl, c, if (is_fill) row_h else laid.nat.buf[c].h);
                        c = decl.end_idx.buf[c] as usize;
                    }
                    y += row_h + gapOf(decl, i);
                    j = row.next;
                }
            }
        },
        .Text, .Button, .Spacer, .Icon => {},
        .Surface _ => {},
    }
}

/// Clears and resizes `laid` columns to match `decl.len()` and `decl.tracks.len()`.
pub fn initAxes(decl: &Decl, laid: *Laid): void ! RaiiColError {
    const n = decl.len();
    laid.clear();
    if (n > 0) {
        laid.nat.reserve(n)?; laid.target.reserve(n)?; laid.base.reserve(n)?; laid.line.reserve(n)?;
        laid.probes.reserve(n)?; laid.cap.reserve(n)?; laid.line_h.reserve(n)?;
        let i: usize = 0;
        while (i < n) : (i += 1) {
            laid.nat.appendAssumeCapacity(Size{ w: 0.0, h: 0.0 }); laid.target.appendAssumeCapacity(Rect.zero());
            laid.base.appendAssumeCapacity(0.0); laid.line.appendAssumeCapacity(0.0);
            laid.probes.appendAssumeCapacity(0); laid.cap.appendAssumeCapacity(0.0); laid.line_h.appendAssumeCapacity(0.0);
        }
    }
    if (decl.tracks.len > 0) {
        laid.track_w.reserve(decl.tracks.len)?;
        let c: usize = 0; while (c < decl.tracks.len) : (c += 1) { laid.track_w.appendAssumeCapacity(0.0); }
    }
}

pub fn detectCellMedium(measurer: &TextMeasurer): bool {
    const body = Font.body();
    return isCellMediumMetrics(measurer.measureEmpty(body), body);
}

/// Runs the 2-pass slab layout kernel using explicit `widths` and `heights` columns.
pub fn placeAxes(
    decl: &Decl, widths: []const Sizing, heights: []const Sizing,
    vw: f32, vh: f32, measurer: &TextMeasurer, laid: *Laid,
): void ! RaiiColError {
    const n = decl.len();
    initAxes(decl, laid)?;
    let k: usize = 0; while (k < n) : (k += 1) { fitW(decl, widths, heights, n - 1 - k, measurer, laid); }
    if (n > 0) {
        laid.cell_medium = detectCellMedium(measurer);
        const safe_vw = nonnegF32(vw); const safe_vh = nonnegF32(vh);
        laid.viewport_w = safe_vw; laid.viewport_h = safe_vh;
        laid.target.buf[0] = Rect.init(0.0, 0.0, safe_vw, safe_vh);
        let i: usize = 0; while (i < n) : (i += 1) { growW(decl, widths, heights, i, measurer, laid); }
        k = 0; while (k < n) : (k += 1) { fitH(decl, heights, n - 1 - k, laid); }
        i = 0; while (i < n) : (i += 1) { growH(decl, heights, i, laid); }
    }
    laid.layout_rev += 1;
}

/// Phase 2 entry point: runs 2-pass layout on `decl` from viewport `(vw, vh)`.
pub fn place(decl: &Decl, vw: f32, vh: f32, measurer: &TextMeasurer, laid: *Laid): void ! RaiiColError {
    placeAxes(decl, decl.w.asSlice(), decl.h.asSlice(), vw, vh, measurer, laid)?;
}

/// Scheduler entry point: samples active size springs before layout when `motion.sizing` is active.
pub fn placeFrame(
    decl: &Decl, vw: f32, vh: f32, measurer: &TextMeasurer,
    motion_tracks: &Tracks, now_ns: u64, sizes: *SizeInputs, laid: *Laid,
): void ! RaiiColError {
    if (motion_tracks.sizing && sizes.active.len > 0) {
        motion_tracks.sampleSizes(now_ns, sizes);
        placeAxes(decl, sizes.widths.asSlice(), sizes.heights.asSlice(), vw, vh, measurer, laid)?;
    } else {
        place(decl, vw, vh, measurer, laid)?;
    }
}

// ============================================================================
// Real `packages/taffy` CSS Flexbox & Grid Layout Bridge (`TaffyLayoutBridge`)
// ============================================================================

pub err LayoutBridgeError { OutOfMemory, TaffyFailed }

fn mapAlignItems(a: Align): taffy.AlignItems {
    switch (a) {
        .Start => return taffy.AlignItems.FlexStart, .Center => return taffy.AlignItems.Center,
        .End => return taffy.AlignItems.FlexEnd, .Baseline => return taffy.AlignItems.Baseline,
    }
}

fn mapJustifyContent(j: Justify): taffy.JustifyContent {
    switch (j) {
        .Start => return taffy.JustifyContent.FlexStart, .Center => return taffy.JustifyContent.Center,
        .End => return taffy.JustifyContent.FlexEnd, .SpaceBetween => return taffy.JustifyContent.SpaceBetween,
        .SpaceAround => return taffy.JustifyContent.SpaceAround, .SpaceEvenly => return taffy.JustifyContent.SpaceEvenly,
    }
}

fn mapSizingDim(s: Sizing, fallback_nat: f32, is_leaf: bool): taffy.Dimension {
    switch (s) {
        .Fixed pt => return taffy.length(nonnegF32(pt)),
        .Fill => return taffy.auto(),
        .Hug => return if (is_leaf && fallback_nat > 0.0) taffy.length(fallback_nat) else taffy.auto(),
    }
}

fn mapGridTrack(gt: GridTrack): taffy.TrackSizingFunction {
    switch (gt) {
        .Fixed pt => return taffy.trackLength(nonnegF32(pt)),
        .Fr w => return taffy.fr(nonnegF32(w)),
        .Auto => return taffy.trackAuto(),
    }
}

fn configureScrollTaffyStyle(ts: *taffy.Style, gap_v: f32, bw: f32) {
    ts.display = taffy.Display.Flex;
    ts.flex_direction = taffy.FlexDirection.Column;
    ts.overflow = taffy.Point<taffy.Overflow>{ x: taffy.Overflow.Clip, y: taffy.Overflow.Scroll };
    ts.align_items = taffy.AlignItems.FlexStart;
    ts.gap = taffy.Size<taffy.LengthPercentage>{ width: taffy.lpLength(0.0), height: taffy.lpLength(gap_v) };
    if (bw > 0.0) {
        ts.border = taffy.Rect<taffy.LengthPercentage>{
            left: taffy.lpLength(bw), right: taffy.lpLength(bw), top: taffy.lpLength(bw), bottom: taffy.lpLength(bw),
        };
    }
}

fn buildTaffyNodeStyle(
    decl: &Decl, i: usize, widths: []const Sizing, heights: []const Sizing,
    laid: &Laid, track_scratch: *ManagedVec<taffy.TrackSizingFunction>,
): taffy.Style ! RaiiColError {
    let ts = taffy.Style.default();
    const st = decl.styleOf(i); const pad = decl.padOf(i); const gap_v = gapOf(decl, i);
    const k = decl.kind.buf[i]; const is_leaf = ((decl.end_idx.buf[i] as usize) <= i + 1);
    const parent_idx = decl.parent.buf[i];
    let parent_is_row = false; let parent_is_col = false; let parent_is_stack = false; let parent_is_grid = false;
    if (parent_idx != NO_NODE && (parent_idx as usize) < decl.len()) {
        switch (decl.kind.buf[parent_idx as usize]) {
            .Row _ => { parent_is_row = true; },
            .Col _ => { parent_is_col = true; }, .Scroll => { parent_is_col = true; }, .List _ => { parent_is_col = true; },
            .Stack => { parent_is_stack = true; }, .Grid _ => { parent_is_grid = true; },
            else => {},
        }
    }
    ts.box_sizing = taffy.BoxSizing.BorderBox;
    ts.direction = if (st.direction == Direction.RightToLeft) taffy.Direction.Rtl else taffy.Direction.Ltr;
    ts.padding = taffy.Rect<taffy.LengthPercentage>{
        left: taffy.lpLength(nonnegF32(pad.left)), right: taffy.lpLength(nonnegF32(pad.right)),
        top: taffy.lpLength(nonnegF32(pad.top)), bottom: taffy.lpLength(nonnegF32(pad.bottom)),
    };
    if (parent_is_stack) {
        ts.position = taffy.Position.Absolute;
        ts.inset = taffy.Rect<taffy.LengthPercentageAuto>{
            left: taffy.lpaLength(0.0), top: taffy.lpaLength(0.0), right: taffy.lpaAuto(), bottom: taffy.lpaAuto(),
        };
    }
    const bw = borderWOf(decl, i);
    switch (k) {
        .Row align_mode => {
            ts.display = taffy.Display.Flex; ts.flex_direction = taffy.FlexDirection.Row;
            ts.align_items = mapAlignItems(align_mode); ts.justify_content = mapJustifyContent(decl.justify.buf[i]);
            ts.gap = taffy.Size<taffy.LengthPercentage>{ width: taffy.lpLength(gap_v), height: taffy.lpLength(0.0) };
        },
        .Col align_mode => {
            ts.display = taffy.Display.Flex; ts.flex_direction = taffy.FlexDirection.Column;
            ts.align_items = mapAlignItems(align_mode); ts.justify_content = mapJustifyContent(decl.justify.buf[i]);
            ts.gap = taffy.Size<taffy.LengthPercentage>{ width: taffy.lpLength(0.0), height: taffy.lpLength(gap_v) };
        },
        .Scroll => { configureScrollTaffyStyle(*ts, gap_v, bw); },
        .List _ => { configureScrollTaffyStyle(*ts, gap_v, bw); },
        .Stack => { ts.display = taffy.Display.Flex; ts.flex_direction = taffy.FlexDirection.Column; },
        .Grid gd => {
            ts.display = taffy.Display.Grid;
            ts.gap = taffy.Size<taffy.LengthPercentage>{ width: taffy.lpLength(gap_v), height: taffy.lpLength(gap_v) };
            track_scratch.clearRetainingCapacity();
            const a: usize = gd.at as usize; const n: usize = gd.cols as usize;
            let c: usize = 0; while (c < n && a + c < decl.tracks.len) : (c += 1) {
                track_scratch.push(mapGridTrack(decl.tracks.buf[a + c]))?;
            }
            ts.grid_template_columns = track_scratch.asSlice();
        },
        .Text, .Button, .Spacer, .Icon => { ts.display = taffy.Display.Block; },
        .Surface _ => { ts.display = taffy.Display.Block; },
    }
    const w_is_fill = switch (widths[i]) { .Fill => true, else => false };
    const h_is_fill = switch (heights[i]) { .Fill => true, else => false };
    ts.size = taffy.Size<taffy.Dimension>{
        width: mapSizingDim(widths[i], laid.nat.buf[i].w, is_leaf),
        height: mapSizingDim(heights[i], laid.nat.buf[i].h, is_leaf),
    };
    if (parent_is_grid) {
        if (w_is_fill) ts.justify_self = taffy.AlignSelf.Stretch;
        if (h_is_fill) ts.align_self = taffy.AlignSelf.Stretch;
    } else if (i == 0 || parent_is_stack || (!parent_is_row && !parent_is_col)) {
        if (w_is_fill) ts.size.width = taffy.percent(1.0);
        if (h_is_fill) ts.size.height = taffy.percent(1.0);
    } else if (parent_is_row) {
        if (w_is_fill) { ts.flex_grow = 1.0; ts.flex_shrink = 1.0; ts.flex_basis = taffy.length(0.0); } else { ts.flex_shrink = 0.0; }
        if (h_is_fill) ts.align_self = taffy.AlignSelf.Stretch;
    } else if (parent_is_col) {
        if (h_is_fill) { ts.flex_grow = 1.0; ts.flex_shrink = 1.0; ts.flex_basis = taffy.length(0.0); } else { ts.flex_shrink = 0.0; }
        if (w_is_fill) ts.align_self = taffy.AlignSelf.Stretch;
    }
    const bw_bounds = effectiveBoundsAxis(decl, i, true); const bh_bounds = effectiveBoundsAxis(decl, i, false);
    if (bw_bounds.lo > 0.0) ts.min_size.width = taffy.length(bw_bounds.lo);
    if (bw_bounds.hi > 0.0) ts.max_size.width = taffy.length(bw_bounds.hi);
    if (bh_bounds.lo > 0.0) ts.min_size.height = taffy.length(bh_bounds.lo);
    if (bh_bounds.hi > 0.0) ts.max_size.height = taffy.length(bh_bounds.hi);
    return ts;
}

/// Retained `packages/taffy` layout solver bridge with incremental dirty-bit caching,
/// Flexbox/Grid solving via `TaffyTree`, and `VList` Fenwick row/sticky placement.
pub struct TaffyLayoutBridge {
    tree: taffy.TaffyTree, node_map: ManagedVec<taffy.NodeId>, dirty: ManagedVec<u8>,
    child_scratch: ManagedVec<taffy.NodeId>, track_scratch: ManagedVec<taffy.TrackSizingFunction>,
    cached_ids: ManagedVec<u64>, cached_parents: ManagedVec<u32>,
    cached_count: usize = 0, solve_count: u64 = 0, incremental_solves: u64 = 0,

    static fn init(alloc: std.mem.Allocator, cap: usize): TaffyLayoutBridge ! RaiiColError {
        let b = TaffyLayoutBridge{
            tree: taffy.TaffyTree.initWithAllocator(alloc), node_map: ManagedVec<taffy.NodeId>.init(alloc),
            dirty: ManagedVec<u8>.init(alloc), child_scratch: ManagedVec<taffy.NodeId>.init(alloc),
            track_scratch: ManagedVec<taffy.TrackSizingFunction>.init(alloc),
            cached_ids: ManagedVec<u64>.init(alloc), cached_parents: ManagedVec<u32>.init(alloc),
        };
        let ok = false; defer if (!ok) b.~init();
        if (cap > 0) {
            b.node_map.reserve(cap)?; b.dirty.reserve(cap)?; b.child_scratch.reserve(cap)?;
            b.track_scratch.reserve(16)?; b.cached_ids.reserve(cap)?; b.cached_parents.reserve(cap)?;
        }
        ok = true;
        return b;
    }

    /// Marks slab node `idx` dirty so only its affected subtree is re-solved by `TaffyTree`.
    fn markDirty(*_, idx: usize) {
        if (idx >= _.dirty.len) return;
        _.dirty.buf[idx] = 1;
        if (idx < _.node_map.len) { * = _.tree.markDirty(_.node_map.buf[idx]) catch {}; }
    }

    fn topologyMatches(decl: &Decl): bool {
        const n = decl.len();
        if (n == 0 || n != _.cached_count || n != _.node_map.len) return false;
        let i: usize = 0;
        while (i < n) : (i += 1) {
            if (_.cached_ids.buf[i] != decl.id.buf[i].bits || _.cached_parents.buf[i] != decl.parent.buf[i]) return false;
        }
        return true;
    }

    fn rebuildTree(*_, decl: &Decl, widths: []const Sizing, heights: []const Sizing, laid: &Laid): void ! LayoutBridgeError {
        const n = decl.len();
        _.tree.clear(); _.node_map.clearRetainingCapacity(); _.dirty.clearRetainingCapacity();
        _.cached_ids.clearRetainingCapacity(); _.cached_parents.clearRetainingCapacity();
        _.node_map.reserve(n) catch return LayoutBridgeError.OutOfMemory;
        _.dirty.reserve(n) catch return LayoutBridgeError.OutOfMemory;
        _.cached_ids.reserve(n) catch return LayoutBridgeError.OutOfMemory;
        _.cached_parents.reserve(n) catch return LayoutBridgeError.OutOfMemory;
        let i: usize = 0;
        while (i < n) : (i += 1) {
            const ts = buildTaffyNodeStyle(decl, i, widths, heights, laid, *_.track_scratch) catch return LayoutBridgeError.OutOfMemory;
            const tid = _.tree.newLeaf(ts) catch return LayoutBridgeError.TaffyFailed;
            _.node_map.appendAssumeCapacity(tid); _.dirty.appendAssumeCapacity(0);
            _.cached_ids.appendAssumeCapacity(decl.id.buf[i].bits); _.cached_parents.appendAssumeCapacity(decl.parent.buf[i]);
        }
        i = 0;
        while (i < n) : (i += 1) {
            const end_i: usize = decl.end_idx.buf[i] as usize;
            if (end_i <= i + 1) continue;
            _.child_scratch.clearRetainingCapacity();
            let j: usize = i + 1;
            while (j < end_i) {
                _.child_scratch.push(_.node_map.buf[j]) catch return LayoutBridgeError.OutOfMemory;
                j = decl.end_idx.buf[j] as usize;
            }
            if (_.child_scratch.len > 0) {
                _.tree.setChildren(_.node_map.buf[i], _.child_scratch.asSlice()) catch return LayoutBridgeError.TaffyFailed;
            }
        }
        _.cached_count = n;
    }

    fn updateDirtyNodes(*_, decl: &Decl, widths: []const Sizing, heights: []const Sizing, laid: &Laid): void ! LayoutBridgeError {
        const n = decl.len();
        let i: usize = 0;
        while (i < n) : (i += 1) {
            if (_.dirty.buf[i] != 0) {
                const ts = buildTaffyNodeStyle(decl, i, widths, heights, laid, *_.track_scratch) catch return LayoutBridgeError.OutOfMemory;
                _.tree.setStyle(_.node_map.buf[i], ts) catch return LayoutBridgeError.TaffyFailed;
                _.dirty.buf[i] = 0;
            }
        }
    }

    /// Solves `decl` using `packages/taffy`'s `TaffyTree` (Flexbox + Grid + Block) and writes
    /// window-space rectangles into `laid.target`, preserving `VList` sticky & scroll placement.
    fn solveLayout(
        *_, decl: &Decl, widths: []const Sizing, heights: []const Sizing,
        vw: f32, vh: f32, measurer: &TextMeasurer, laid: *Laid,
    ): void ! LayoutBridgeError {
        const n = decl.len();
        initAxes(decl, laid) catch return LayoutBridgeError.OutOfMemory;
        if (n == 0) return;
        let k: usize = 0; while (k < n) : (k += 1) { fitW(decl, widths, heights, n - 1 - k, measurer, laid); }
        laid.cell_medium = detectCellMedium(measurer);
        const safe_vw = nonnegF32(vw); const safe_vh = nonnegF32(vh);
        laid.viewport_w = safe_vw; laid.viewport_h = safe_vh;
        if (_.topologyMatches(decl)) { _.updateDirtyNodes(decl, widths, heights, laid)?; _.incremental_solves += 1; }
        else { _.rebuildTree(decl, widths, heights, laid)?; }
        const avail = taffy.Size<taffy.AvailableSpace>{
            width: taffy.AvailableSpace.definite(safe_vw), height: taffy.AvailableSpace.definite(safe_vh),
        };
        _.tree.computeLayout(_.node_map.buf[0], avail) catch return LayoutBridgeError.TaffyFailed;
        let i: usize = 0;
        while (i < n) : (i += 1) {
            const tl = _.tree.layout(_.node_map.buf[i]) catch return LayoutBridgeError.TaffyFailed;
            let px: f32 = 0.0; let py: f32 = 0.0;
            const p = decl.parent.buf[i];
            if (p != NO_NODE && (p as usize) < i) { px = laid.target.buf[p as usize].x; py = laid.target.buf[p as usize].y; }
            laid.target.buf[i] = Rect.init(px + tl.location.x, py + tl.location.y, nonnegF32(tl.size.width), nonnegF32(tl.size.height));
        }
        i = 0;
        while (i < n) : (i += 1) {
            switch (decl.kind.buf[i]) { .List at_idx => { layoutListChildren(decl, heights, i, at_idx, laid); }, else => {} }
        }
        _.solve_count += 1; laid.layout_rev += 1;
    }

    /// Feeds measured realized row heights of a `NodeKind.List` container back into `VList`.
    fn syncVListHeights(
        decl: &Decl, list_node: usize, laid: &Laid, vlist: *VList, scratch: *ManagedVec<f32>,
    ): bool ! RaiiColError {
        if (list_node >= decl.len()) return false;
        const at_idx: u32 = switch (decl.kind.buf[list_node]) { .List idx => idx, else => return false };
        const la = decl.lists.buf[at_idx as usize];
        const end_i: usize = decl.end_idx.buf[list_node] as usize;
        const realized: usize = if (la.end > la.first) ((la.end - la.first) as usize) else 0;
        scratch.clearRetainingCapacity();
        let sticky_h: f32? = null; let count: usize = 0; let j: usize = list_node + 1;
        while (j < end_i) {
            const h = laid.target.buf[j].h;
            if (count < realized) scratch.push(h)? else sticky_h = h;
            count += 1; j = decl.end_idx.buf[j] as usize;
        }
        return vlist.applyMeasured(la, scratch.asSlice(), sticky_h);
    }

    fn cacheHits(): u64 { return _.tree.cacheHits(); }
    fn cacheMisses(): u64 { return _.tree.cacheMisses(); }
    fn resetCacheStats(*_) { _.tree.resetCacheStats(); }
    fn deinit(*_) { _.~init(); }
    ~init() {
        _.tree.deinit(); _.node_map.~init(); _.dirty.~init(); _.child_scratch.~init();
        _.track_scratch.~init(); _.cached_ids.~init(); _.cached_parents.~init();
    }
}
