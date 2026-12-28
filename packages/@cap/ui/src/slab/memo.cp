// Origin: Ported from _ref/blood/pkg/ui/slab/memo.blood and _ref/blood/pkg/ui/slab/memo_layout.blood (MIT, anomalyco/blood, commit 302a713fa5f2)
// Retained subtree memoization (`MemoBook<Msg>`, `MemoEntry<Msg>`) and layout reuse engine
// (`MemoLayout`, `LayoutSpan`, `AxisReuse`, exact 1/64-pt dyadic shift reuse, dirty-bit/stamp
// invalidation, zero-allocation warm replay). Pure Safe CP Strict-RAII.

import std from "std";
import { ManagedVec, OwnedBytes, RaiiColError } from "cap:col";
import { Id, NO_CLIP, NO_KEY, NO_NODE, Rect, absF32, isFiniteF32, nonnegF32 } from "../gpu/abi.cp";
import { CanvasRec, PaintAt, PaintTextAt } from "../gpu/paint.cp";
import { Align, Justify, Size, Style } from "../style.cp";
import {
    Decl, IconAt, ImageAt, KeyBind, Laid, LayoutSource, Mark, NO_SLOT, NodeKind, Share, SurfaceAt,
    TextSlide, TriAt, tableSize,
} from "./slab.cp";
import {
    TextMeasurer, cacheableProbe, detectCellMedium, fitH, fitW, growH, growW, initAxes, place,
    textProbesWrap, textSkipsMeasure,
} from "./layout.cp";

// ============================================================================
// Exact 1/64-pt Dyadic Shift Detection & `MemoLayout`
// ============================================================================

pub const EXACT_SCALE: f32 = 64.0;
pub const EXACT_LIMIT: f32 = 131072.0;

/// True when `v` is an exact multiple of 1/64 pt within `[-131072, 131072]`.
pub fn isExact64(v: f32): bool {
    if (!isFiniteF32(v) || v < -EXACT_LIMIT || v > EXACT_LIMIT) return false;
    const scaled = v * EXACT_SCALE;
    const truncated: i32 = scaled as i32;
    return (truncated as f32) == scaled;
}

/// Outcome of attempting to reuse a saved `MemoLayout` along one axis.
pub enum AxisReuse {
    Miss,
    Same,
    Shifted,
}

/// Saved Phase 2 layout columns for one memoized subtree, supporting exact `.Same` reuse
/// and exact 1/64-pt in-place `.Shifted` descendant translation.
pub struct MemoLayout {
    source: LayoutSource? = null,
    nat: ManagedVec<Size>,
    target: ManagedVec<Rect>,
    base: ManagedVec<f32>,
    line: ManagedVec<f32>,
    cap: ManagedVec<f32>,
    line_h: ManagedVec<f32>,
    lines: u64 = 0,
    wraps: u64 = 0,
    exact_x: bool = false,
    exact_y: bool = false,
    max_abs_x: f32 = 0.0,
    max_abs_y: f32 = 0.0,
    /// Monotonic save count across cleared sources.
    saves: u64 = 0,
    /// Monotonic per-axis `.Shifted` reuse count (diagonal shift adds 2).
    shifts: u64 = 0,

    static fn init(alloc: std.mem.Allocator): MemoLayout {
        return MemoLayout{
            nat: ManagedVec<Size>.init(alloc),
            target: ManagedVec<Rect>.init(alloc),
            base: ManagedVec<f32>.init(alloc),
            line: ManagedVec<f32>.init(alloc),
            cap: ManagedVec<f32>.init(alloc),
            line_h: ManagedVec<f32>.init(alloc),
        };
    }

    fn clearSource(*_) { _.source = null; }
    fn setSource(*_, src: LayoutSource) { _.source = src; }
    fn hasSource(src: LayoutSource): bool {
        if (s := _.source) return s.eql(src);
        return false;
    }

    fn deinit(*_) { _.~init(); }
    ~init() {
        _.nat.~init();
        _.target.~init();
        _.base.~init();
        _.line.~init();
        _.cap.~init();
        _.line_h.~init();
        _.source = null;
    }
}

/// One replayed memoized range `[first, end_idx)` in declaration order.
pub struct MemoRun {
    slot: usize = 0,
    first: usize = 0,
    end_idx: usize = 0,
}

/// One layout interval in declaration order (restored memo regions carry `slot`).
pub struct LayoutSpan {
    first: usize = 0,
    end_idx: usize = 0,
    slot: usize? = null,
    line_at: usize = 0,
}

// ============================================================================
// Memo Capture Watermarks, Invalidation Context & Entries
// ============================================================================

/// Starting column offsets captured when entering a memoized region.
pub struct MemoStart {
    nodes: usize = 0,
    bytes: usize = 0,
    msgs: usize = 0,
    tracks: usize = 0,
    lists: usize = 0,
    shares: usize = 0,
    marks: usize = 0,
    slides: usize = 0,
    live_boxes: usize = 0,
    paints: usize = 0,
    paint_texts: usize = 0,
    images: usize = 0,
    icons: usize = 0,
    surfaces: usize = 0,
    tris: usize = 0,
    keys: usize = 0,
    sprung: usize = 0,
    fields: usize = 0,
    canvases: usize = 0,
    strokes: usize = 0,
    start_ord: u32 = 0,

    static fn snapshot(d: &Decl, msg_len: usize, fields_len: usize, start_ord: u32): MemoStart {
        return MemoStart{
            nodes: d.len(),
            bytes: d.bytes.len,
            msgs: msg_len,
            tracks: d.tracks.len,
            lists: d.lists.len,
            shares: d.shares.len,
            marks: d.marks.len,
            slides: d.slides.len,
            live_boxes: d.live_boxes.len,
            paints: d.paints.len,
            paint_texts: d.paint_texts.len,
            images: d.images.len,
            icons: d.icons.len,
            surfaces: d.surfaces.len,
            tris: d.tris.len,
            keys: d.keys.len,
            sprung: d.sprung.len,
            fields: fields_len,
            canvases: d.canvases.len,
            strokes: d.strokes.len,
            start_ord: start_ord,
        };
    }
}

pub struct Recording {
    slot: usize = 0,
    start: MemoStart = MemoStart{},
}

pub struct OpenMemo {
    serial: u64 = 0,
    parent: u32 = NO_NODE,
    read_before: bool = false,
    read_hover_before: bool = false,
    read_measure_before: bool = false,
    miss_measure_before: bool = false,
}

/// Environment & dirty-bit dependency stamp checked to validate a memo hit.
pub struct MemoContext {
    window: u64 = 0,
    stamp: u64 = 0,
    rtl: bool = false,
    width: f32 = 0.0,
    height: f32 = 0.0,
    hovered: Id = NO_KEY,
    in_overlay: bool = false,
    measure_font_epoch: u64 = 0,
    measure_fill_rev: u64 = 0,
    measure_drop_rev: u64 = 0,
}

/// One memoized declaration slice + cloned messages + optional cached `MemoLayout`.
pub struct MemoEntry<Msg> {
    scope: Id = NO_KEY,
    hash: u64 = 0,
    key: OwnedBytes,
    has_ix: bool = false,
    ix: u64 = 0,
    window: u64 = 0,
    stamp: u64 = 0,
    rtl: bool = false,
    width: f32 = 0.0,
    height: f32 = 0.0,
    reads_viewport: bool = false,
    reads_hover: bool = false,
    reads_measure: bool = false,
    measure_miss: bool = false,
    hovered: Id = NO_KEY,
    measure_font_epoch: u64 = 0,
    measure_fill_rev: u64 = 0,
    measure_drop_rev: u64 = 0,
    start_ord: u32 = 0,
    ord_delta: u32 = 0,
    seen: u64 = 0,
    ready: bool = false,
    decl: Decl,
    msgs: ManagedVec<Msg>,
    remap: ManagedVec<u32>,
    has_extras: bool = false,
    in_overlay: bool = false,
    has_indexed_kinds: bool = false,
    placeable: bool = false,
    layout: MemoLayout,

    static fn init(alloc: std.mem.Allocator, scope: Id, hash: u64, key_bytes: []const u8, has_ix: bool, ix: u64): MemoEntry<Msg> ! RaiiColError {
        let decl = Decl.init(alloc, 0)?;
        let ok_decl = false;
        defer if (!ok_decl) decl.~init();
        let key = OwnedBytes.init(alloc);
        let ok_key = false;
        defer if (!ok_key) key.~init();
        if (key_bytes.len > 0) key.appendSlice(key_bytes)?;
        let e = MemoEntry<Msg>{
            scope: scope,
            hash: hash,
            key: move key,
            has_ix: has_ix,
            ix: ix,
            decl: move decl,
            msgs: ManagedVec<Msg>.init(alloc),
            remap: ManagedVec<u32>.init(alloc),
            layout: MemoLayout.init(alloc),
        };
        ok_decl = true;
        ok_key = true;
        return e;
    }

    /// Checks whether this memo entry is valid for `env` (dirty-bit/stamp/viewport/hover/measure check).
    fn matchesContext(env: MemoContext): bool {
        if (!_.ready) return false;
        if (_.window != env.window || _.stamp != env.stamp || _.rtl != env.rtl || _.in_overlay != env.in_overlay) {
            return false;
        }
        if (_.reads_viewport && (_.width != env.width || _.height != env.height)) return false;
        if (_.reads_hover && !_.hovered.eql(env.hovered)) return false;
        if (_.reads_measure) {
            if (_.measure_miss) return false;
            if (_.measure_font_epoch != env.measure_font_epoch
                || _.measure_fill_rev != env.measure_fill_rev
                || _.measure_drop_rev != env.measure_drop_rev) {
                return false;
            }
        }
        return true;
    }

    fn applyContext(*_, env: MemoContext) {
        _.window = env.window;
        _.stamp = env.stamp;
        _.rtl = env.rtl;
        _.width = env.width;
        _.height = env.height;
        _.hovered = env.hovered;
        _.in_overlay = env.in_overlay;
        _.measure_font_epoch = env.measure_font_epoch;
        _.measure_fill_rev = env.measure_fill_rev;
        _.measure_drop_rev = env.measure_drop_rev;
    }

    fn deinit(*_) { _.~init(); }
    ~init() {
        _.key.~init();
        _.decl.~init();
        _.msgs.~init();
        _.remap.~init();
        _.layout.~init();
        _.ready = false;
    }
}

// ============================================================================
// Column Relocation & Closure Checks (ported from memo.blood)
// ============================================================================

@inline
pub fn shiftedIndex(i: u32, start_off: usize, base: usize): u32 {
    return (((i as usize) - start_off) + base) as u32;
}

fn hasExtras(src: &Decl, a: MemoStart): bool {
    return src.slides.len > a.slides
        || src.live_boxes.len > a.live_boxes
        || src.paints.len > a.paints
        || src.paint_texts.len > a.paint_texts
        || src.marks.len > a.marks
        || src.shares.len > a.shares
        || src.images.len > a.images
        || src.icons.len > a.icons
        || src.surfaces.len > a.surfaces
        || src.tris.len > a.tris
        || src.sprung.len > a.sprung
        || src.keys.len > a.keys
        || src.canvases.len > a.canvases
        || src.strokes.len > a.strokes;
}

/// True when the captured region `[a..]` is self-contained (no live fields, no drifting canvases,
/// no sidecars pointing before `a.nodes`).
pub fn memoClosed(src: &Decl, fields_len: usize, a: MemoStart): bool {
    if (fields_len != a.fields) return false;
    const canvas_n = src.canvases.len;
    const stroke_n = src.strokes.len;
    if (canvas_n < a.canvases || stroke_n < a.strokes) return false;
    if (canvas_n == a.canvases) {
        if (stroke_n != a.strokes) return false;
    } else {
        if (src.canvas_clip.len != stroke_n || src.drift.len != stroke_n) return false;
        let i: usize = a.canvases;
        while (i < canvas_n) : (i += 1) {
            const r = src.canvases.buf[i];
            if (!r.pure || r.drifts || (r.node as usize) < a.nodes
                || (r.start_idx as usize) < a.strokes || r.end_idx < r.start_idx
                || (r.end_idx as usize) > stroke_n) {
                return false;
            }
        }
    }
    if (src.slides.len > a.slides && (src.slides.buf[a.slides].node as usize) < a.nodes) return false;
    if (src.live_boxes.len > a.live_boxes && (src.live_boxes.buf[a.live_boxes].node as usize) < a.nodes) return false;
    if (src.paints.len > a.paints && (src.paints.buf[a.paints].node as usize) < a.nodes) return false;
    if (src.paint_texts.len > a.paint_texts && (src.paint_texts.buf[a.paint_texts].node as usize) < a.nodes) return false;
    if (src.marks.len > a.marks && (src.marks.buf[a.marks].node as usize) < a.nodes) return false;
    if (src.shares.len > a.shares && (src.shares.buf[a.shares].node as usize) < a.nodes) return false;
    if (src.sprung.len > a.sprung && (src.sprung.buf[a.sprung] as usize) < a.nodes) return false;
    if (src.surfaces.len > a.surfaces && (src.surfaces.buf[a.surfaces].node as usize) < a.nodes) return false;
    if (src.tris.len > a.tris && (src.tris.buf[a.tris].node as usize) < a.nodes) return false;
    return true;
}

fn appendNodesWith(
    src: &Decl, a: MemoStart, parent_node: u32, msgs_base: usize,
    styles_remap: []const u32, bulk_kind: bool, dst: *Decl,
): bool ! RaiiColError {
    const base = dst.len();
    const bytes_base = dst.bytes.len;
    const n_nodes = src.len() - a.nodes;
    if (n_nodes > 0) {
        dst.id.appendSlice(src.id.asSlice()[a.nodes..])?;
        dst.w.appendSlice(src.w.asSlice()[a.nodes..])?;
        dst.h.appendSlice(src.h.asSlice()[a.nodes..])?;
        dst.gap.appendSlice(src.gap.asSlice()[a.nodes..])?;
        dst.font.appendSlice(src.font.asSlice()[a.nodes..])?;
        dst.text_len.appendSlice(src.text_len.asSlice()[a.nodes..])?;
        dst.justify.appendSlice(src.justify.asSlice()[a.nodes..])?;
        dst.min_w.appendSlice(src.min_w.asSlice()[a.nodes..])?;
        dst.max_w.appendSlice(src.max_w.asSlice()[a.nodes..])?;
        dst.min_h.appendSlice(src.min_h.asSlice()[a.nodes..])?;
        dst.max_h.appendSlice(src.max_h.asSlice()[a.nodes..])?;
        dst.snap.appendSlice(src.snap.asSlice()[a.nodes..])?;
        dst.pad.appendSlice(src.pad.asSlice()[a.nodes..])?;
    }
    if (src.bytes.len > a.bytes) {
        dst.bytes.appendSlice(src.bytes.asSlice()[a.bytes..])?;
    }
    let indexed = false;
    if (bulk_kind && src.tracks.len == a.tracks && src.lists.len == a.lists) {
        if (n_nodes > 0) dst.kind.appendSlice(src.kind.asSlice()[a.nodes..])?;
        if (src.has_routes) dst.has_routes = true;
    } else {
        const tracks_base = dst.tracks.len;
        const lists_base = dst.lists.len;
        if (src.tracks.len > a.tracks) dst.tracks.appendSlice(src.tracks.asSlice()[a.tracks..])?;
        if (src.lists.len > a.lists) dst.lists.appendSlice(src.lists.asSlice()[a.lists..])?;
        if (n_nodes > 0) dst.kind.reserve(n_nodes)?;
        let i: usize = a.nodes;
        while (i < src.len()) : (i += 1) {
            const k = src.kind.buf[i];
            const is_route = switch (k) { .Button, .Scroll => true, else => false };
            if (is_route || src.msg.buf[i] != null) dst.has_routes = true;
            switch (k) {
                .Grid gd => {
                    indexed = true;
                    let ng = gd;
                    ng.at = shiftedIndex(gd.at, a.tracks, tracks_base);
                    dst.kind.appendAssumeCapacity(NodeKind{ .Grid = ng });
                },
                .List at_idx => {
                    indexed = true;
                    dst.kind.appendAssumeCapacity(NodeKind{ .List = shiftedIndex(at_idx, a.lists, lists_base) });
                },
                else => { dst.kind.appendAssumeCapacity(k); },
            }
        }
    }
    if (n_nodes > 0) {
        dst.parent.reserve(n_nodes)?;
        dst.end_idx.reserve(n_nodes)?;
        dst.text_at.reserve(n_nodes)?;
        dst.msg.reserve(n_nodes)?;
        dst.style.reserve(n_nodes)?;
    }
    let i: usize = a.nodes;
    while (i < src.len()) : (i += 1) {
        const p = src.parent.buf[i];
        const new_p: u32 = if (p == NO_NODE || (p as usize) < a.nodes) parent_node else shiftedIndex(p, a.nodes, base);
        dst.parent.appendAssumeCapacity(new_p);
        dst.end_idx.appendAssumeCapacity(shiftedIndex(src.end_idx.buf[i], a.nodes, base));
        dst.text_at.appendAssumeCapacity(shiftedIndex(src.text_at.buf[i], a.bytes, bytes_base));
        if (mk := src.msg.buf[i]) {
            dst.msg.appendAssumeCapacity(shiftedIndex(mk, a.msgs, msgs_base));
        } else {
            dst.msg.appendAssumeCapacity(null);
        }
        const old_s: usize = src.style.buf[i] as usize;
        let slot_val: u32 = 0;
        if (old_s == 0) {
            slot_val = 0;
        } else if (styles_remap.len > 0) {
            slot_val = styles_remap[old_s];
        } else {
            slot_val = dst.internStyle((base + i - a.nodes) as u32, src.styles.buf[old_s])?;
        }
        dst.style.appendAssumeCapacity(slot_val);
    }
    return indexed;
}

fn appendExtras(src: &Decl, a: MemoStart, msgs_base: usize, dst: *Decl): void ! RaiiColError {
    const base = dst.len();
    const bytes_base = dst.bytes.len;
    let i: usize = a.slides;
    while (i < src.slides.len) : (i += 1) {
        let item = src.slides.buf[i];
        item.node = shiftedIndex(item.node, a.nodes, base);
        dst.slides.push(item)?;
    }
    i = a.live_boxes;
    while (i < src.live_boxes.len) : (i += 1) {
        let item = src.live_boxes.buf[i];
        item.node = shiftedIndex(item.node, a.nodes, base);
        dst.live_boxes.push(item)?;
    }
    i = a.paints;
    while (i < src.paints.len) : (i += 1) {
        let item = src.paints.buf[i];
        item.node = shiftedIndex(item.node, a.nodes, base);
        dst.paints.push(item)?;
    }
    i = a.paint_texts;
    while (i < src.paint_texts.len) : (i += 1) {
        let item = src.paint_texts.buf[i];
        item.node = shiftedIndex(item.node, a.nodes, base);
        item.byte_off = shiftedIndex(item.byte_off, a.bytes, bytes_base);
        dst.paint_texts.push(item)?;
    }
    i = a.marks;
    while (i < src.marks.len) : (i += 1) {
        let m = src.marks.buf[i];
        m.node = shiftedIndex(m.node, a.nodes, base);
        if (m.value_len != 0) m.value_at = shiftedIndex(m.value_at, a.bytes, bytes_base);
        dst.marks.push(m)?;
    }
    i = a.shares;
    while (i < src.shares.len) : (i += 1) {
        let s = src.shares.buf[i];
        s.node = shiftedIndex(s.node, a.nodes, base);
        dst.shares.push(s)?;
    }
    i = a.images;
    while (i < src.images.len) : (i += 1) {
        let s = src.images.buf[i];
        s.node = shiftedIndex(s.node, a.nodes, base);
        dst.images.push(s)?;
    }
    i = a.icons;
    while (i < src.icons.len) : (i += 1) {
        let s = src.icons.buf[i];
        s.node = shiftedIndex(s.node, a.nodes, base);
        dst.icons.push(s)?;
    }
    i = a.surfaces;
    while (i < src.surfaces.len) : (i += 1) {
        let s = src.surfaces.buf[i];
        s.node = shiftedIndex(s.node, a.nodes, base);
        dst.surfaces.push(s)?;
    }
    i = a.tris;
    while (i < src.tris.len) : (i += 1) {
        let t = src.tris.buf[i];
        t.node = shiftedIndex(t.node, a.nodes, base);
        dst.tris.push(t)?;
    }
    i = a.sprung;
    while (i < src.sprung.len) : (i += 1) {
        dst.sprung.push(shiftedIndex(src.sprung.buf[i], a.nodes, base))?;
    }
    i = a.keys;
    while (i < src.keys.len) : (i += 1) {
        let kb = src.keys.buf[i];
        dst.has_routes = true;
        kb.msg = shiftedIndex(kb.msg, a.msgs, msgs_base);
        dst.keys.push(kb)?;
    }
    const stroke_base = dst.strokes.len;
    if (src.strokes.len > a.strokes) {
        dst.strokes.appendSlice(src.strokes.asSlice()[a.strokes..])?;
        dst.canvas_clip.appendSlice(src.canvas_clip.asSlice()[a.strokes..])?;
        dst.drift.appendSlice(src.drift.asSlice()[a.strokes..])?;
    }
    i = a.canvases;
    while (i < src.canvases.len) : (i += 1) {
        let rec = src.canvases.buf[i];
        rec.node = shiftedIndex(rec.node, a.nodes, base);
        rec.start_idx = shiftedIndex(rec.start_idx, a.strokes, stroke_base);
        rec.end_idx = shiftedIndex(rec.end_idx, a.strokes, stroke_base);
        rec.clip_ix = NO_CLIP;
        dst.canvases.push(rec)?;
    }
}

// ============================================================================
// Memo Layout Reuse Helpers (ported from memo_layout.blood)
// ============================================================================

/// True when `d` qualifies for saved-layout reuse (`>= 8` nodes, no grid tracks, cacheable text).
pub fn savesLayout(d: &Decl): bool {
    if (d.len() < 8 || d.tracks.len != 0) return false;
    let i: usize = 0;
    while (i < d.len()) : (i += 1) {
        const is_tb = switch (d.kind.buf[i]) { .Text, .Button => true, else => false };
        if (is_tb && !cacheableProbe(d, i)) return false;
    }
    return true;
}

fn rememberLayoutSource(saved: *MemoLayout, src: LayoutSource, d: &Decl, run: MemoRun, l: &Laid): void ! RaiiColError {
    saved.nat.clearRetainingCapacity();
    saved.target.clearRetainingCapacity();
    saved.base.clearRetainingCapacity();
    saved.line.clearRetainingCapacity();
    saved.cap.clearRetainingCapacity();
    saved.line_h.clearRetainingCapacity();
    saved.nat.appendSlice(l.nat.asSlice()[run.first..run.end_idx])?;
    saved.target.appendSlice(l.target.asSlice()[run.first..run.end_idx])?;
    saved.base.appendSlice(l.base.asSlice()[run.first..run.end_idx])?;
    saved.line.appendSlice(l.line.asSlice()[run.first..run.end_idx])?;
    saved.cap.appendSlice(l.cap.asSlice()[run.first..run.end_idx])?;
    saved.line_h.appendSlice(l.line_h.asSlice()[run.first..run.end_idx])?;
    saved.lines = 0;
    saved.wraps = 0;
    saved.saves = saved.saves +% 1;
    let ex = true;
    let ey = true;
    let mx: f32 = 0.0;
    let my: f32 = 0.0;
    let i: usize = run.first;
    while (i < run.end_idx) : (i += 1) {
        const k = d.kind.buf[i];
        const is_text = switch (k) { .Text => true, else => false };
        const is_tb = switch (k) { .Text, .Button => true, else => false };
        if (d.text_len.buf[i] > 0 && is_tb) {
            if (!(is_text && textSkipsMeasure(d, d.w.buf[i], d.h.buf[i], i))) saved.lines += 1;
            if (is_text && textProbesWrap(d, d.w.buf[i], d.h.buf[i], l, i, l.target.buf[i].w)) saved.wraps += 1;
        }
        const r = l.target.buf[i];
        const pad = d.padOf(i);
        const gap_v = nonnegF32(d.gap.buf[i]);
        const bw = nonnegF32(d.styleOf(i).border_w);
        const pl = nonnegF32(pad.left);
        const pt = nonnegF32(pad.top);
        const pr = nonnegF32(pad.right);
        const pb = nonnegF32(pad.bottom);
        const is_row = switch (k) { .Row _ => true, else => false };
        const is_col = switch (k) { .Col _ => true, else => false };
        const is_grid = switch (k) { .Grid _ => true, else => false };
        const is_list = switch (k) { .List _ => true, else => false };
        const is_row_base = switch (k) { .Row a => a == Align.Baseline, else => false };
        if (!isExact64(r.x) || !isExact64(r.w) || !isExact64(l.nat.buf[i].w)
            || !isExact64(pl) || !isExact64(pr) || !isExact64(gap_v)
            || (is_row && d.justify.buf[i] != Justify.Start) || is_grid) {
            ex = false;
        } else {
            const bound_x = absF32(r.x) + absF32(r.w) + pl + gap_v;
            if (bound_x > EXACT_LIMIT) ex = false else if (bound_x > mx) mx = bound_x;
        }
        if (!isExact64(r.y) || !isExact64(r.h) || !isExact64(l.nat.buf[i].h)
            || !isExact64(pt) || !isExact64(pb) || !isExact64(gap_v) || !isExact64(bw)
            || (is_col && d.justify.buf[i] != Justify.Start) || is_row_base || is_list || is_grid) {
            ey = false;
        } else {
            const bound_y = absF32(r.y) + absF32(r.h) + pt + bw + gap_v;
            if (bound_y > EXACT_LIMIT) ey = false else if (bound_y > my) my = bound_y;
        }
    }
    saved.exact_x = ex;
    saved.exact_y = ey;
    saved.max_abs_x = mx;
    saved.max_abs_y = my;
    saved.setSource(src);
}

fn restoreLayout(saved: &MemoLayout, d: &Decl, run: MemoRun, l: *Laid) {
    const at = run.first;
    const n = saved.target.len;
    let k: usize = 0;
    while (k < n) : (k += 1) {
        l.nat.buf[at + k] = saved.nat.buf[k];
        l.target.buf[at + k] = saved.target.buf[k];
        l.base.buf[at + k] = saved.base.buf[k];
        l.line.buf[at + k] = saved.line.buf[k];
        l.cap.buf[at + k] = saved.cap.buf[k];
        l.line_h.buf[at + k] = saved.line_h.buf[k];
    }
    let i: usize = at;
    while (i < run.end_idx) {
        l.target.buf[i] = Rect.zero();
        i = d.end_idx.buf[i] as usize;
    }
}

/// Checks whether a restored memo span can reuse its saved axis placement directly (`.Same`)
/// or via an exact 1/64-pt translation of descendants in place (`.Shifted`).
pub fn reuseAxis(d: &Decl, span: LayoutSpan, saved: &MemoLayout, horizontal: bool, l: *Laid): AxisReuse {
    if (span.end_idx < span.first || span.end_idx - span.first != saved.target.len) return AxisReuse.Miss;
    let moved = false;
    let i: usize = span.first;
    while (i < span.end_idx) {
        const rel = i - span.first;
        const a = l.target.buf[i];
        const b = saved.target.buf[rel];
        if (horizontal) {
            if (a.w != b.w) return AxisReuse.Miss;
            if (a.x != b.x) {
                moved = true;
                if (!saved.exact_x || !isExact64(a.x) || !isExact64(b.x)) return AxisReuse.Miss;
                const dx = a.x - b.x;
                if (!isExact64(dx) || absF32(dx) + saved.max_abs_x > EXACT_LIMIT) return AxisReuse.Miss;
            }
        } else {
            if (a.h != b.h) return AxisReuse.Miss;
            if (a.y != b.y) {
                moved = true;
                if (!saved.exact_y || !isExact64(a.y) || !isExact64(b.y)) return AxisReuse.Miss;
                const dy = a.y - b.y;
                if (!isExact64(dy) || absF32(dy) + saved.max_abs_y > EXACT_LIMIT) return AxisReuse.Miss;
            }
        }
        i = d.end_idx.buf[i] as usize;
    }
    if (!moved) return AxisReuse.Same;
    i = span.first;
    while (i < span.end_idx) {
        const rel = i - span.first;
        const a = l.target.buf[i];
        const b = saved.target.buf[rel];
        const delta = if (horizontal) (a.x - b.x) else (a.y - b.y);
        if (delta != 0.0) {
            const end_i: usize = d.end_idx.buf[i] as usize;
            let j: usize = i + 1;
            while (j < end_i) : (j += 1) {
                if (horizontal) l.target.buf[j].x += delta else l.target.buf[j].y += delta;
            }
        }
        i = d.end_idx.buf[i] as usize;
    }
    return AxisReuse.Shifted;
}

fn measureSpan(d: &Decl, span: LayoutSpan, measurer: &TextMeasurer, l: *Laid) {
    const count = span.end_idx - span.first;
    let i: usize = 0;
    while (i < count) : (i += 1) {
        fitW(d, d.w.asSlice(), d.h.asSlice(), span.end_idx - 1 - i, measurer, l);
    }
}

// ============================================================================
// Retained Subtree & Layout Memo Registry (`MemoBook<Msg>`)
// ============================================================================

/// Open-addressed cache of memoized declaration subtrees & saved layouts (`MemoBook<Msg>`).
/// Properly releases every owned `MemoEntry<Msg>` on compaction, eviction, reset, and `~init()`.
pub struct MemoBook<Msg> {
    alloc: std.mem.Allocator,
    entries: ManagedVec<MemoEntry<Msg> >,
    buckets: ManagedVec<u32>,
    draw: u64 = 1,
    active: usize = 0,
    recording: Recording? = null,
    stack: ManagedVec<OpenMemo>,
    runs: ManagedVec<MemoRun>,
    spans: ManagedVec<LayoutSpan>,
    entries_cap: usize = 0,
    buckets_cap: usize = 0,
    runs_cap: usize = 0,
    serial: u64 = 0,
    hits: u64 = 0,
    misses: u64 = 0,

    static fn init(alloc: std.mem.Allocator): MemoBook<Msg> {
        return MemoBook<Msg>{
            alloc: alloc,
            entries: ManagedVec<MemoEntry<Msg> >.init(alloc),
            buckets: ManagedVec<u32>.init(alloc),
            stack: ManagedVec<OpenMemo>.init(alloc),
            runs: ManagedVec<MemoRun>.init(alloc),
            spans: ManagedVec<LayoutSpan>.init(alloc),
        };
    }

    fn insertBucket(*_, hash: u64, slot_val: u32) {
        const mask = _.buckets.len - 1;
        let b: usize = (hash as usize) & mask;
        while (_.buckets.buf[b] != NO_SLOT) { b = (b + 1) & mask; }
        _.buckets.buf[b] = slot_val;
    }

    fn reindexBuckets(*_) {
        let i: usize = 0;
        while (i < _.buckets.len) : (i += 1) { _.buckets.buf[i] = NO_SLOT; }
        i = 0;
        while (i < _.entries.len) : (i += 1) {
            _.insertBucket(_.entries.buf[i].hash, i as u32);
        }
    }

    fn releaseAllEntries(*_) {
        let i: usize = 0;
        while (i < _.entries.len) : (i += 1) {
            _.entries.buf[i].~init();
        }
        _.entries.clearRetainingCapacity();
    }

    /// Drops all cached memos and resets buckets while preserving `serial`.
    fn releaseMemos(*_) {
        _.releaseAllEntries();
        _.buckets.clearRetainingCapacity();
        _.runs.clearRetainingCapacity();
        _.spans.clearRetainingCapacity();
        _.stack.clearRetainingCapacity();
        _.recording = null;
        _.active = 0;
        _.entries_cap = 0;
        _.buckets_cap = 0;
        _.runs_cap = 0;
    }

    /// Compacts unseen entries after a draw completes, freeing evicted `MemoEntry`s deterministically.
    fn advance(*_): void ! RaiiColError {
        if (_.entries.len == 0) return;
        if (_.active == 0) {
            _.releaseMemos();
            return;
        }
        _.runs.clearRetainingCapacity();
        _.spans.clearRetainingCapacity();
        if (_.active < _.entries.len) {
            const cur_draw = _.draw;
            let kept: usize = 0;
            let i: usize = 0;
            while (i < _.entries.len) : (i += 1) {
                if (_.entries.buf[i].seen == cur_draw) {
                    if (kept != i) _.entries.buf[kept] = _.entries.buf[i];
                    kept += 1;
                } else {
                    _.entries.buf[i].~init();
                }
            }
            _.entries.truncate(kept);
            const new_size = tableSize(_.entries.len);
            if (_.buckets.len > new_size) _.buckets.truncate(new_size);
            _.reindexBuckets();
        }
        _.draw += 1;
        _.active = 0;
    }

    /// Trims unused entries and scratch buffers when no memo is open.
    fn trim(*_, keep_runs: bool): void ! RaiiColError {
        if (_.stack.len > 0) return;
        _.spans.clearRetainingCapacity();
        if (_.entries.len == 0 || (_.active == 0 && (!keep_runs || _.runs.len == 0))) {
            _.releaseMemos();
            return;
        }
        if (!keep_runs) {
            _.runs.clearRetainingCapacity();
            _.runs_cap = 0;
            if (_.active < _.entries.len) {
                const cur_draw = _.draw;
                let kept: usize = 0;
                let i: usize = 0;
                while (i < _.entries.len) : (i += 1) {
                    if (_.entries.buf[i].seen == cur_draw) {
                        if (kept != i) _.entries.buf[kept] = _.entries.buf[i];
                        kept += 1;
                    } else {
                        _.entries.buf[i].~init();
                    }
                }
                _.entries.truncate(kept);
                if (_.entries.len == 0) {
                    _.releaseMemos();
                    return;
                }
                const b_len = tableSize(_.entries.len);
                _.buckets.clearRetainingCapacity();
                _.buckets.reserve(b_len)?;
                let k: usize = 0;
                while (k < b_len) : (k += 1) { _.buckets.appendAssumeCapacity(NO_SLOT); }
                _.buckets_cap = b_len;
                _.reindexBuckets();
            }
        }
    }

    fn findSlot(hash: u64, scope: Id, key_bytes: []const u8, ix: u64?): usize? {
        if (_.buckets.len == 0) return null;
        const mask = _.buckets.len - 1;
        let b: usize = (hash as usize) & mask;
        while (_.buckets.buf[b] != NO_SLOT) {
            const i: usize = _.buckets.buf[b] as usize;
            const e = _.entries.buf[i];
            if (e.hash == hash && e.scope.eql(scope)) {
                let ix_ok = false;
                if (want := ix) { ix_ok = e.has_ix && e.ix == want; } else { ix_ok = !e.has_ix; }
                if (ix_ok && std.mem.eql(u8, e.key.asSlice(), key_bytes)) return i;
            }
            b = (b + 1) & mask;
        }
        return null;
    }

    fn claimRaw(*_, scope: Id, hash: u64, key_bytes: []const u8, ix: u64?): usize ! RaiiColError {
        if (found := _.findSlot(hash, scope, key_bytes, ix)) return found;
        const slot_idx = _.entries.len;
        if ((slot_idx + 1) * 2 > _.buckets.len) {
            const b_len = tableSize(slot_idx + 1);
            _.buckets.clearRetainingCapacity();
            _.buckets.reserve(b_len)?;
            let k: usize = 0;
            while (k < b_len) : (k += 1) { _.buckets.appendAssumeCapacity(NO_SLOT); }
            _.buckets_cap = b_len;
            _.reindexBuckets();
        }
        let has_ix = false;
        let entry_ix: u64 = 0;
        if (v := ix) { has_ix = true; entry_ix = v; }
        const entry = MemoEntry<Msg>.init(_.alloc, scope, hash, key_bytes, has_ix, entry_ix)?;
        _.entries.push(move entry)?;
        if (_.entries.len > _.entries_cap) _.entries_cap = _.entries.len;
        _.insertBucket(hash, slot_idx as u32);
        return slot_idx;
    }

    fn claim(*_, scope: Id, key_str: string): usize ! RaiiColError {
        return _.claimRaw(scope, scope.child(key_str).bits, key_str, null);
    }

    fn claimBytes(*_, scope: Id, key_bytes: []const u8): usize ! RaiiColError {
        return _.claimRaw(scope, scope.childBytes(key_bytes).bits, key_bytes, null);
    }

    fn claimPrefixed(*_, scope: Id, prefix: string, ix: u64): usize ! RaiiColError {
        return _.claimRaw(scope, scope.child(prefix).index(ix).bits, prefix, ix);
    }

    fn noteRun(*_, slot_idx: usize, first: usize, end_idx: usize): void ! RaiiColError {
        if (_.entries.buf[slot_idx].placeable) {
            _.runs.push(MemoRun{ slot: slot_idx, first: first, end_idx: end_idx })?;
            if (_.runs.len > _.runs_cap) _.runs_cap = _.runs.len;
        }
    }

    /// Captures `src[start..]` and `msgs[start.msgs..]` into slot `slot_idx`.
    fn captureSlot(
        *_, slot_idx: usize, env: MemoContext, src: &Decl, msgs: []const Msg, start: MemoStart,
    ): void ! RaiiColError {
        let entry = *_.entries.buf[slot_idx];
        entry.decl.clear();
        entry.msgs.clearRetainingCapacity();
        const extras = hasExtras(src, start);
        if (extras) appendExtras(src, start, 0, *entry.decl)?;
        const empty_remap: []const u32 = [];
        entry.has_indexed_kinds = appendNodesWith(src, start, NO_NODE, 0, empty_remap, false, *entry.decl)?;
        if (msgs.len > start.msgs) {
            entry.msgs.appendSlice(msgs[start.msgs..])?;
        }
        entry.remap.clearRetainingCapacity();
        entry.remap.reserve(entry.decl.styles.len)?;
        entry.has_extras = extras;
        entry.placeable = savesLayout(&entry.decl);
        entry.layout.clearSource();
        entry.applyContext(env);
        entry.ready = true;
        if (entry.seen != _.draw) {
            entry.seen = _.draw;
            _.active += 1;
        }
        _.misses += 1;
    }

    /// Attempts to replay memo slot `slot_idx` if its dirty-bit/stamp context matches `env`.
    /// Returns `true` on cache hit (appending nodes/messages & noting layout run), `false` on miss.
    fn tryReplaySlot(
        *_, slot_idx: usize, env: MemoContext, parent_node: u32,
        dst: *Decl, dst_msgs: *ManagedVec<Msg>,
    ): bool ! RaiiColError {
        if (!_.entries.buf[slot_idx].matchesContext(env)) return false;
        const first = dst.len();
        let entry = *_.entries.buf[slot_idx];
        entry.remap.clearRetainingCapacity();
        entry.remap.push(0)?;
        const tail = entry.decl.palette.tail_node;
        let i: usize = 1;
        while (i < entry.decl.styles.len) : (i += 1) {
            const private_tail = (i + 1 == entry.decl.styles.len) && tail != NO_SLOT;
            const node_id: u32 = if (private_tail) ((dst.len() as u32) + tail) else NO_SLOT;
            const s_slot = dst.internStyle(node_id, entry.decl.styles.buf[i])?;
            entry.remap.push(s_slot)?;
        }
        const zero_start = MemoStart{};
        if (entry.has_extras) appendExtras(&entry.decl, zero_start, dst_msgs.len, dst)?;
        * = appendNodesWith(&entry.decl, zero_start, parent_node, dst_msgs.len, entry.remap.asSlice(), !entry.has_indexed_kinds, dst)?;
        if (entry.msgs.len > 0) dst_msgs.appendSlice(entry.msgs.asSlice())?;
        const end_idx = dst.len();
        if (entry.seen != _.draw) {
            entry.seen = _.draw;
            _.active += 1;
        }
        _.noteRun(slot_idx, first, end_idx)?;
        _.hits += 1;
        return true;
    }

    /// Runs incremental span-based layout reusing cached `MemoLayout` entries (`.Same` / `.Shifted`).
    fn placeSpans(*_, d: &Decl, vw: f32, vh: f32, measurer: &TextMeasurer, l: *Laid) {
        const n = _.spans.len;
        let off: usize = 0;
        while (off < n) : (off += 1) {
            const i = n - 1 - off;
            const span = _.spans.buf[i];
            if (k := span.slot) {
                _.spans.buf[i].line_at = l.memo.next;
                const adv = l.memo.next + (_.entries.buf[k].layout.lines as usize);
                l.memo.next = if (adv < l.memo.limit) adv else l.memo.limit;
            } else {
                measureSpan(d, span, measurer, l);
            }
        }
        l.target.buf[0] = Rect.init(0.0, 0.0, nonnegF32(vw), nonnegF32(vh));
        let i: usize = 0;
        while (i < n) : (i += 1) {
            const span = _.spans.buf[i];
            if (k := span.slot) {
                const res = reuseAxis(d, span, &_.entries.buf[k].layout, true, l);
                switch (res) {
                    .Same => {
                        const adv = l.memo.next + (_.entries.buf[k].layout.wraps as usize);
                        l.memo.next = if (adv < l.memo.limit) adv else l.memo.limit;
                        continue;
                    },
                    .Shifted => {
                        _.entries.buf[k].layout.shifts = _.entries.buf[k].layout.shifts +% 1;
                        const adv = l.memo.next + (_.entries.buf[k].layout.wraps as usize);
                        l.memo.next = if (adv < l.memo.limit) adv else l.memo.limit;
                        continue;
                    },
                    .Miss => {},
                }
                const cursor = l.memo.next;
                l.memo.next = span.line_at;
                measureSpan(d, span, measurer, l);
                l.memo.next = cursor;
                _.spans.buf[i].slot = null;
                _.entries.buf[k].layout.clearSource();
            }
            let j: usize = span.first;
            while (j < span.end_idx) : (j += 1) {
                growW(d, d.w.asSlice(), d.h.asSlice(), j, measurer, l);
            }
        }
        off = 0;
        while (off < n) : (off += 1) {
            const span = _.spans.buf[n - 1 - off];
            if (span.slot != null) continue;
            const count = span.end_idx - span.first;
            let idx: usize = 0;
            while (idx < count) : (idx += 1) {
                fitH(d, d.h.asSlice(), span.end_idx - 1 - idx, l);
            }
        }
        i = 0;
        while (i < n) : (i += 1) {
            const span = _.spans.buf[i];
            if (k := span.slot) {
                const res = reuseAxis(d, span, &_.entries.buf[k].layout, false, l);
                switch (res) {
                    .Same => continue,
                    .Shifted => {
                        _.entries.buf[k].layout.shifts = _.entries.buf[k].layout.shifts +% 1;
                        continue;
                    },
                    .Miss => {},
                }
                _.entries.buf[k].layout.clearSource();
            }
            let j: usize = span.first;
            while (j < span.end_idx) : (j += 1) {
                growH(d, d.h.asSlice(), j, l);
            }
        }
    }

    fn solveRegionsSource(
        *_, src: LayoutSource, d: &Decl, vw: f32, vh: f32, measurer: &TextMeasurer, l: *Laid,
    ): void ! RaiiColError {
        _.spans.clearRetainingCapacity();
        _.spans.reserve(_.runs.len * 2 + 1)?;
        let first: usize = 0;
        let ri: usize = 0;
        while (ri < _.runs.len) : (ri += 1) {
            const run = _.runs.buf[ri];
            if (!_.entries.buf[run.slot].layout.hasSource(src)) continue;
            if (first == 0) initAxes(d, l)?;
            restoreLayout(&_.entries.buf[run.slot].layout, d, run, l);
            if (first < run.first) {
                _.spans.push(LayoutSpan{ first: first, end_idx: run.first, slot: null, line_at: 0 })?;
            }
            _.spans.push(LayoutSpan{ first: run.first, end_idx: run.end_idx, slot: run.slot, line_at: 0 })?;
            first = run.end_idx;
        }
        if (first == 0) {
            place(d, vw, vh, measurer, l)?;
        } else {
            if (first < d.len()) {
                _.spans.push(LayoutSpan{ first: first, end_idx: d.len(), slot: null, line_at: 0 })?;
            }
            l.cell_medium = detectCellMedium(measurer);
            l.viewport_w = nonnegF32(vw);
            l.viewport_h = nonnegF32(vh);
            _.placeSpans(d, vw, vh, measurer, l);
            l.layout_rev += 1;
        }
        ri = 0;
        while (ri < _.runs.len) : (ri += 1) {
            const run = _.runs.buf[ri];
            if (!_.entries.buf[run.slot].layout.hasSource(src)) {
                rememberLayoutSource(*_.entries.buf[run.slot].layout, src, d, run, l)?;
            }
        }
    }

    /// Attempts layout reuse for all replayed memo runs when `l.memo` has an active deterministic
    /// `LayoutSource` (`Host` or `Outline`). Returns `true` when it solved layout, `false` otherwise.
    fn solveRegionsIfReady(*_, d: &Decl, vw: f32, vh: f32, measurer: &TextMeasurer, l: *Laid): bool ! RaiiColError {
        const src = l.memo.activeSource() ?? return false;
        switch (src) {
            .Outline _ => { l.memo.next = l.memo.limit; },
            .Host _ => {
                if (l.memo.next != 0 || l.memo.limit == 0) return false;
            },
        }
        if (_.runs.len == 0) return false;
        _.solveRegionsSource(src, d, vw, vh, measurer, l)?;
        return true;
    }

    fn deinit(*_) { _.~init(); }
    ~init() {
        _.releaseAllEntries();
        _.entries.~init();
        _.buckets.~init();
        _.stack.~init();
        _.runs.~init();
        _.spans.~init();
    }
}
