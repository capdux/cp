// Origin: Ported from _ref/blood/pkg/ui/terminal/glyph_raster.blood (MIT, anomalyco/blood, commit 302a713fa5f2)
// Pure-CP TrueType simple-`glyf` outline rasterizer for custom terminal glyphs (`ESC _ 25a1`),
// 4x4 supersampled non-zero winding scanline coverage, horizontal RLE alpha span extraction,
// and 2D shelf-packed RGBA8 Glyph Atlas with bitmap/subpixel packing & LRU eviction.

import std from "std";
import { ManagedVec, OwnedBytes, RaiiColError } from "cap:col";
import { Color, GlyphInst, glyph, isFiniteF32, maxF32, minF32, absF32 } from "../gpu/abi.cp";
import { isPositiveFinite } from "./cellArt.cp";

// --- Constants & Self-Contained Glyph / Color / LineSize Types ---

/// Maximum device-pixel width or height produced by `glyphRasterDims` and `rasterizeCustomGlyph`.
pub const GLYPH_RASTER_MAX_DIM_PX: u32 = 512;

/// Default maximum width/height of a `GlyphAtlas` backing texture in pixels.
pub const GLYPH_ATLAS_DEFAULT_DIM: u32 = 1024;

/// Maximum number of shelves in a `GlyphAtlas`.
pub const GLYPH_ATLAS_MAX_SHELVES: usize = 512;

const GR_MAX_SEGMENTS: u64 = 16_384;
const GR_QUAD_MAX_DEPTH: u8 = 8;
const GR_QUAD_STACK_CAP: usize = 16;
const GR_QUAD_FLATNESS: f32 = 0.6;
const GR_DEFAULT_UPM: f32 = 1000.0;
const GR_SUBPIXELS: u32 = 4;
const GR_INIT_CROSSINGS_CAP: usize = 32;
const GR_INIT_SPANS_CAP: usize = 64;
const GR_MAX_RASTER_WORK: u64 = 4_000_000;

/// 24-bit sRGB color triplet used throughout terminal rendering, themes, and glyph rasterization.
pub struct TermRgb {
    r: u8 = 0,
    g: u8 = 0,
    b: u8 = 0,

    static fn init(r: u8, g: u8, b: u8): TermRgb { return TermRgb{ r: r, g: g, b: b }; }

    static fn fromHex(hex24: u32): TermRgb {
        return TermRgb{ r: ((hex24 >> 16) & 0xFF) as u8, g: ((hex24 >> 8) & 0xFF) as u8, b: (hex24 & 0xFF) as u8 };
    }

    fn packU32(): u32 { return ((_.r as u32) << 16) | ((_.g as u32) << 8) | (_.b as u32); }

    fn eql(other: TermRgb): bool { return _.r == other.r && _.g == other.g && _.b == other.b; }
}

/// DEC line size attribute (`DECSWL`, `DECDWL`, `DECDHL` top/bottom).
pub enum LineSize: u8 {
    Single = 0,
    DoubleWidth = 1,
    DoubleHeightTop = 2,
    DoubleHeightBottom = 3,

    fn toBits(): u8 { return _ as u8; }

    static fn fromBits(bits: u8): LineSize {
        if (bits == 1) return LineSize.DoubleWidth;
        if (bits == 2) return LineSize.DoubleHeightTop;
        if (bits == 3) return LineSize.DoubleHeightBottom;
        return LineSize.Single;
    }

    fn isDoubleWidth(): bool { return _ != LineSize.Single; }

    fn isDoubleHeight(): bool { return _ == LineSize.DoubleHeightTop || _ == LineSize.DoubleHeightBottom; }
}

/// Effective visible column count for a row under `line_size` (halved rounded up for double-width).
pub fn lineSizeEffectiveCols(cols: u64, line_size: LineSize): u64 {
    if (line_size == LineSize.Single) return cols;
    return (cols + 1) / 2;
}

/// True when `cp` falls in Unicode Private Use Areas (BMP PUA, Plane 15 PUA, Plane 16 PUA).
@inline
pub fn glyphIsPua(cp: u32): bool {
    return (cp >= 0xE000 && cp <= 0xF8FF)
        || (cp >= 0xF0000 && cp <= 0xFFFFD)
        || (cp >= 0x100000 && cp <= 0x10FFFD);
}

pub struct GlyphPoint {
    x: i32 = 0,
    y: i32 = 0,
    on_curve: bool = true,
}

pub struct GlyphPad {
    left: f32 = 0.0,
    right: f32 = 0.0,
    top: f32 = 0.0,
    bottom: f32 = 0.0,
}

pub enum GlyphSizeMode: u8 {
    Height = 0,
    Advance = 1,
    Contain = 2,
    Cover = 3,
    Stretch = 4,
}

pub enum GlyphAlign: u8 {
    Start = 0,
    Center = 1,
    End = 2,
    Baseline = 3,
}

/// Owned TrueType simple-`glyf` outline with RAII contour endpoints and control points.
pub struct GlyphOutline {
    x_min: i16 = 0,
    y_min: i16 = 0,
    x_max: i16 = 0,
    y_max: i16 = 0,
    contour_ends: ManagedVec<u16>,
    points: ManagedVec<GlyphPoint>,

    static fn init(alloc: std.mem.Allocator): GlyphOutline {
        return GlyphOutline{
            contour_ends: ManagedVec<u16>.init(alloc),
            points: ManagedVec<GlyphPoint>.init(alloc),
        };
    }

    fn clone(alloc: std.mem.Allocator): GlyphOutline ! RaiiColError {
        let out = GlyphOutline.init(alloc);
        out.x_min = _.x_min;
        out.y_min = _.y_min;
        out.x_max = _.x_max;
        out.y_max = _.y_max;
        out.contour_ends.appendSlice(_.contour_ends.asSlice())?;
        out.points.appendSlice(_.points.asSlice())?;
        return out;
    }

    fn deinit(*_) {
        _.contour_ends.deinit();
        _.points.deinit();
    }

    ~init() { _.deinit(); }
}

/// Registered custom terminal glyph definition (`ESC _ 25a1`).
pub struct GlyphEntry {
    cp: u32 = 0,
    format: u8 = 0,
    upm: u32 = 1000,
    advance_width: u32 = 1000,
    line_height: u32 = 1000,
    cell_width: u8 = 1,
    size_mode: GlyphSizeMode = GlyphSizeMode.Contain,
    align_x: GlyphAlign = GlyphAlign.Center,
    align_y: GlyphAlign = GlyphAlign.Center,
    pad: GlyphPad = GlyphPad{},
    outline: GlyphOutline,
    gen: u64 = 1,

    static fn init(alloc: std.mem.Allocator, cp: u32): GlyphEntry {
        return GlyphEntry{ cp: cp, outline: GlyphOutline.init(alloc) };
    }

    fn clone(alloc: std.mem.Allocator): GlyphEntry ! RaiiColError {
        return GlyphEntry{
            cp: _.cp,
            format: _.format,
            upm: _.upm,
            advance_width: _.advance_width,
            line_height: _.line_height,
            cell_width: _.cell_width,
            size_mode: _.size_mode,
            align_x: _.align_x,
            align_y: _.align_y,
            pad: _.pad,
            outline: _.outline.clone(alloc)?,
            gen: _.gen,
        };
    }

    fn deinit(*_) { _.outline.deinit(); }

    ~init() { _.deinit(); }
}

/// Rasterized custom glyph bitmap stored as straight (non-premultiplied) RGBA8 pixels,
/// row-major top-to-bottom (`rgba.len == width * height * 4`).
pub struct RasterizedGlyph {
    width: u32 = 0,
    height: u32 = 0,
    rgba: OwnedBytes,

    static fn empty(alloc: std.mem.Allocator): RasterizedGlyph {
        return RasterizedGlyph{ width: 0, height: 0, rgba: OwnedBytes.init(alloc) };
    }

    fn takeRgba(*_): OwnedBytes {
        const out = OwnedBytes{ alloc: _.rgba.alloc, buf: _.rgba.buf, len: _.rgba.len, items: _.rgba.items };
        _.rgba.buf = &.{};
        _.rgba.len = 0;
        _.rgba.items = &.{};
        return out;
    }

    fn deinit(*_) { _.rgba.deinit(); }

    ~init() { _.deinit(); }
}

/// One horizontal run of identically quantized glyph coverage in logical points relative to the
/// glyph box origin (`x_pt`, `y_pt` top-left).
pub struct GlyphAlphaSpan {
    x_pt: f32 = 0.0,
    y_pt: f32 = 0.0,
    w_pt: f32 = 0.0,
    h_pt: f32 = 0.0,
    alpha: f32 = 0.0,

    fn eql(other: GlyphAlphaSpan): bool {
        return _.x_pt == other.x_pt && _.y_pt == other.y_pt
            && _.w_pt == other.w_pt && _.h_pt == other.h_pt
            && _.alpha == other.alpha;
    }
}

/// Device-pixel dimensions returned by `glyphRasterDims`.
pub struct GlyphDims {
    width: u32 = 0,
    height: u32 = 0,
}

// --- Internal Rasterizer Geometry & Edge State ---

struct GrPt {
    x: f32 = 0.0,
    y: f32 = 0.0,
}

struct GrBounds {
    min_x: f32 = 0.0,
    min_y: f32 = 0.0,
    max_x: f32 = 0.0,
    max_y: f32 = 0.0,
}

struct GrScale {
    sx: f32 = 0.0,
    sy: f32 = 0.0,
    rx0: f32 = 0.0,
    rw: f32 = 0.0,
}

struct GrTransform {
    sx: f32 = 0.0,
    sy: f32 = 0.0,
    ox: f32 = 0.0,
    oy: f32 = 0.0,
}

struct GrQuad {
    x0: f32 = 0.0,
    y0: f32 = 0.0,
    cx: f32 = 0.0,
    cy: f32 = 0.0,
    x1: f32 = 0.0,
    y1: f32 = 0.0,
    depth: u8 = 0,
}

struct GrEdge {
    ey0: f32 = 0.0,
    ey1: f32 = 0.0,
    x_at_y0: f32 = 0.0,
    inv_slope: f32 = 0.0,
    dir: i32 = 0,
}

struct GrEdgeState {
    seg_count: u64 = 0,
    min_ey: f32 = 0.0,
    max_ey: f32 = 0.0,
    max_y_f: f32 = 0.0,
}

struct GrDirtyRange {
    lo: usize = 0,
    hi: usize = 0,
}

@inline
fn grClamp01(v: f32): f32 {
    if (!isFiniteF32(v) || v <= 0.0) return 0.0;
    if (v >= 1.0) return 1.0;
    return v;
}

fn grDimPx(pt: f32, scale: f32): u32 {
    const raw: f32 = pt * scale;
    const max_f: f32 = GLYPH_RASTER_MAX_DIM_PX as f32;
    if (!isFiniteF32(raw) || raw >= max_f) return GLYPH_RASTER_MAX_DIM_PX;
    const rounded_f: f32 = @round(raw);
    if (rounded_f < 1.0) return 1;
    const rounded: u32 = rounded_f as u32;
    if (rounded < 1) return 1;
    if (rounded > GLYPH_RASTER_MAX_DIM_PX) return GLYPH_RASTER_MAX_DIM_PX;
    return rounded;
}

/// Compute clamped device-pixel dimensions `(width, height)` in `1..=GLYPH_RASTER_MAX_DIM_PX`.
/// Returns `(0, 0)` when `box_w_pt`, `box_h_pt`, or `scale_factor` is non-positive or non-finite.
pub fn glyphRasterDims(box_w_pt: f32, box_h_pt: f32, scale_factor: f32): GlyphDims {
    if (!isPositiveFinite(box_w_pt)
        || !isPositiveFinite(box_h_pt)
        || !isPositiveFinite(scale_factor)) {
        return GlyphDims{ width: 0, height: 0 };
    }
    return GlyphDims{ width: grDimPx(box_w_pt, scale_factor), height: grDimPx(box_h_pt, scale_factor) };
}

@inline
fn grMid(a: GrPt, b: GrPt): GrPt { return GrPt{ x: (a.x + b.x) * 0.5, y: (a.y + b.y) * 0.5 }; }

@inline
fn grMapPt(xf: GrTransform, p: GlyphPoint): GrPt {
    return GrPt{ x: xf.ox + (p.x as f32) * xf.sx, y: xf.oy - (p.y as f32) * xf.sy };
}

fn grComputeBbox(outline: &GlyphOutline): GrBounds {
    const hx0: i32 = outline.x_min as i32;
    const hy0: i32 = outline.y_min as i32;
    const hx1: i32 = outline.x_max as i32;
    const hy1: i32 = outline.y_max as i32;
    if (hx1 > hx0 && hy1 > hy0) {
        return GrBounds{ min_x: hx0 as f32, min_y: hy0 as f32, max_x: hx1 as f32, max_y: hy1 as f32 };
    }
    const pts = outline.points.asSlice();
    if (pts.len == 0) return GrBounds{};
    let min_x: i32 = pts[0].x;
    let min_y: i32 = pts[0].y;
    let max_x: i32 = pts[0].x;
    let max_y: i32 = pts[0].y;
    let i: usize = 1;
    while (i < pts.len) : (i += 1) {
        const p = pts[i];
        if (p.x < min_x) min_x = p.x;
        if (p.y < min_y) min_y = p.y;
        if (p.x > max_x) max_x = p.x;
        if (p.y > max_y) max_y = p.y;
    }
    return GrBounds{ min_x: min_x as f32, min_y: min_y as f32, max_x: max_x as f32, max_y: max_y as f32 };
}

fn grComputeScale(
    mode: GlyphSizeMode, inner_w: f32, inner_h: f32, upm: f32, adv: f32, lh: f32, bb: GrBounds
): GrScale {
    const bw: f32 = bb.max_x - bb.min_x;
    const bh: f32 = bb.max_y - bb.min_y;
    switch (mode) {
        .Height => {
            const s: f32 = inner_h / lh;
            return GrScale{ sx: s, sy: s, rx0: bb.min_x, rw: bw * s };
        },
        .Advance => {
            const s: f32 = inner_w / adv;
            return GrScale{ sx: s, sy: s, rx0: 0.0, rw: adv * s };
        },
        .Contain => {
            const s: f32 = if (bw > 0.0 && bh > 0.0) minF32(inner_w / bw, inner_h / bh) else (inner_h / upm);
            return GrScale{ sx: s, sy: s, rx0: bb.min_x, rw: bw * s };
        },
        .Cover => {
            const s: f32 = if (bw > 0.0 && bh > 0.0) maxF32(inner_w / bw, inner_h / bh) else (inner_h / upm);
            return GrScale{ sx: s, sy: s, rx0: bb.min_x, rw: bw * s };
        },
        .Stretch => {
            const sx: f32 = if (bw > 0.0) (inner_w / bw) else (inner_w / upm);
            const sy: f32 = if (bh > 0.0) (inner_h / bh) else (inner_h / upm);
            return GrScale{ sx: sx, sy: sy, rx0: bb.min_x, rw: bw * sx };
        },
    }
}

fn grBuildTransform(
    entry: &GlyphEntry, w_px: u32, h_px: u32, box_h_pt: f32, ascent_pt: f32, line_size: LineSize
): GrTransform? {
    const w_f: f32 = w_px as f32;
    const h_f: f32 = h_px as f32;
    let virt_h_px: f32 = h_f;
    let slice_y_px: f32 = 0.0;
    if (line_size == LineSize.DoubleHeightTop) {
        virt_h_px = (h_px * 2) as f32;
        slice_y_px = 0.0;
    } else if (line_size == LineSize.DoubleHeightBottom) {
        virt_h_px = (h_px * 2) as f32;
        slice_y_px = h_f;
    }
    const pad_l: f32 = grClamp01(entry.pad.left) * w_f;
    const pad_r: f32 = grClamp01(entry.pad.right) * w_f;
    const pad_t: f32 = grClamp01(entry.pad.top) * virt_h_px;
    const pad_b: f32 = grClamp01(entry.pad.bottom) * virt_h_px;
    const inner_w: f32 = w_f - pad_l - pad_r;
    const inner_h: f32 = virt_h_px - pad_t - pad_b;
    if (!(inner_w > 0.0) || !(inner_h > 0.0)) return null;
    const upm: f32 = if (entry.upm > 0) (entry.upm as f32) else GR_DEFAULT_UPM;
    const adv: f32 = if (entry.advance_width > 0) (entry.advance_width as f32) else upm;
    const lh: f32 = if (entry.line_height > 0) (entry.line_height as f32) else upm;
    const bb = grComputeBbox(&entry.outline);
    const sc = grComputeScale(entry.size_mode, inner_w, inner_h, upm, adv, lh, bb);
    if (!isPositiveFinite(sc.sx) || !isPositiveFinite(sc.sy) || !isFiniteF32(sc.rw)) return null;
    let ox: f32 = 0.0;
    switch (entry.align_x) {
        .Start => { ox = pad_l - sc.rx0 * sc.sx; },
        .Center, .Baseline => { ox = pad_l + (inner_w - sc.rw) * 0.5 - sc.rx0 * sc.sx; },
        .End => { ox = pad_l + (inner_w - sc.rw) - sc.rx0 * sc.sx; },
    }
    let oy_virt: f32 = 0.0;
    switch (entry.align_y) {
        .Baseline => { oy_virt = pad_t + grClamp01(ascent_pt / box_h_pt) * inner_h; },
        .Start => { oy_virt = pad_t + bb.max_y * sc.sy; },
        .Center => { oy_virt = pad_t + (inner_h + (bb.min_y + bb.max_y) * sc.sy) * 0.5; },
        .End => { oy_virt = pad_t + inner_h + bb.min_y * sc.sy; },
    }
    const oy: f32 = oy_virt - slice_y_px;
    if (!isFiniteF32(ox) || !isFiniteF32(oy)) return null;
    return GrTransform{ sx: sc.sx, sy: sc.sy, ox: ox, oy: oy };
}

fn grPushSegment(a: GrPt, b: GrPt, edges: *ManagedVec<GrEdge>, state: *GrEdgeState): void ! RaiiColError {
    if (state.seg_count >= GR_MAX_SEGMENTS) return;
    state.seg_count += 1;
    if (!isFiniteF32(a.x) || !isFiniteF32(a.y) || !isFiniteF32(b.x) || !isFiniteF32(b.y)) return;
    if (a.y == b.y) return;
    let edge = GrEdge{};
    if (b.y > a.y) {
        edge = GrEdge{ ey0: a.y, ey1: b.y, x_at_y0: a.x, inv_slope: (b.x - a.x) / (b.y - a.y), dir: 1 };
    } else {
        edge = GrEdge{ ey0: b.y, ey1: a.y, x_at_y0: b.x, inv_slope: (a.x - b.x) / (a.y - b.y), dir: -1 };
    }
    if (edge.ey1 <= 0.0 || edge.ey0 >= state.max_y_f || !isFiniteF32(edge.inv_slope)) return;
    if (edge.ey0 < state.min_ey) state.min_ey = edge.ey0;
    if (edge.ey1 > state.max_ey) state.max_ey = edge.ey1;
    edges.push(edge)?;
}

fn grFlattenQuad(a: GrPt, c: GrPt, b: GrPt, edges: *ManagedVec<GrEdge>, state: *GrEdgeState): void ! RaiiColError {
    if (state.seg_count >= GR_MAX_SEGMENTS) return;
    let stack: [16]GrQuad = [GrQuad{}; 16];
    stack[0] = GrQuad{ x0: a.x, y0: a.y, cx: c.x, cy: c.y, x1: b.x, y1: b.y, depth: 0 };
    let top: usize = 1;
    while (top > 0 && state.seg_count < GR_MAX_SEGMENTS) {
        top -= 1;
        const q = stack[top];
        const dx: f32 = q.x0 - 2.0 * q.cx + q.x1;
        const dy: f32 = q.y0 - 2.0 * q.cy + q.y1;
        const flat: f32 = absF32(dx) + absF32(dy);
        if (q.depth >= GR_QUAD_MAX_DEPTH
            || !isFiniteF32(flat)
            || flat <= GR_QUAD_FLATNESS
            || top + 2 > GR_QUAD_STACK_CAP) {
            grPushSegment(GrPt{ x: q.x0, y: q.y0 }, GrPt{ x: q.x1, y: q.y1 }, edges, state)?;
        } else {
            const m01x: f32 = (q.x0 + q.cx) * 0.5;
            const m01y: f32 = (q.y0 + q.cy) * 0.5;
            const m12x: f32 = (q.cx + q.x1) * 0.5;
            const m12y: f32 = (q.cy + q.y1) * 0.5;
            const mx: f32 = (m01x + m12x) * 0.5;
            const my: f32 = (m01y + m12y) * 0.5;
            const next_depth: u8 = q.depth + 1;
            stack[top] = GrQuad{ x0: mx, y0: my, cx: m12x, cy: m12y, x1: q.x1, y1: q.y1, depth: next_depth };
            stack[top + 1] = GrQuad{ x0: q.x0, y0: q.y0, cx: m01x, cy: m01y, x1: mx, y1: my, depth: next_depth };
            top += 2;
        }
    }
}

fn grDecodeContour(
    points: []const GlyphPoint, start: usize, end: usize, xf: GrTransform, edges: *ManagedVec<GrEdge>,
    state: *GrEdgeState
): void ! RaiiColError {
    const first = points[start];
    const last = points[end];
    const p_first = grMapPt(xf, first);
    const p_last = grMapPt(xf, last);
    let start_pt = p_first;
    let iter_start: usize = start + 1;
    let iter_end: usize = end;
    if (!first.on_curve) {
        if (last.on_curve) {
            start_pt = p_last;
            iter_start = start;
            iter_end = end - 1;
        } else {
            start_pt = grMid(p_last, p_first);
            iter_start = start;
            iter_end = end;
        }
    }
    let cur = start_pt;
    let ctrl = start_pt;
    let has_ctrl = false;
    let i: usize = iter_start;
    while (i <= iter_end && state.seg_count < GR_MAX_SEGMENTS) : (i += 1) {
        const raw = points[i];
        const pt = grMapPt(xf, raw);
        if (raw.on_curve) {
            if (has_ctrl) {
                grFlattenQuad(cur, ctrl, pt, edges, state)?;
                has_ctrl = false;
            } else { grPushSegment(cur, pt, edges, state)?; }
            cur = pt;
        } else if (has_ctrl) {
            const m = grMid(ctrl, pt);
            grFlattenQuad(cur, ctrl, m, edges, state)?;
            cur = m;
            ctrl = pt;
        } else {
            ctrl = pt;
            has_ctrl = true;
        }
    }
    if (state.seg_count < GR_MAX_SEGMENTS) {
        if (has_ctrl) {
            grFlattenQuad(cur, ctrl, start_pt, edges, state)?;
        } else { grPushSegment(cur, start_pt, edges, state)?; }
    }
}

fn grSiftDown(xs: []f32, dirs: []i32, start: usize, end: usize) {
    let root = start;
    while (root * 2 + 1 < end) {
        const child = root * 2 + 1;
        let pick = if (xs[root] < xs[child]) child else root;
        if (child + 1 < end && xs[pick] < xs[child + 1]) pick = child + 1;
        if (pick == root) return;
        const tx = xs[root];
        xs[root] = xs[pick];
        xs[pick] = tx;
        const td = dirs[root];
        dirs[root] = dirs[pick];
        dirs[pick] = td;
        root = pick;
    }
}

/// In-place O(n log n) heapsort over `(xs, dirs)` so reversed zigzag outlines cannot stall.
fn grSortCrossings(xs: []f32, dirs: []i32) {
    const n = xs.len;
    if (n < 2) return;
    let start: usize = n / 2;
    while (start > 0) {
        start -= 1;
        grSiftDown(xs, dirs, start, n);
    }
    let end: usize = n;
    while (end > 1) {
        end -= 1;
        const tx = xs[0];
        xs[0] = xs[end];
        xs[end] = tx;
        const td = dirs[0];
        dirs[0] = dirs[end];
        dirs[end] = td;
        grSiftDown(xs, dirs, 0, end);
    }
}

@inline
fn grSubpixelCeil(v: f32, max_k: usize): usize {
    if (!isFiniteF32(v) || v <= 0.0) return 0;
    const cf = @ceil(v);
    if (cf >= (max_k as f32)) return max_k;
    return cf as usize;
}

fn grFillSubrowSpan(cov: []u8, w_usize: usize, x_lo: f32, x_hi: f32, dirty: *GrDirtyRange) {
    const w_f: f32 = w_usize as f32;
    if (x_hi <= 0.0 || x_lo >= w_f || x_hi <= x_lo) return;
    const cl: f32 = if (x_lo < 0.0) 0.0 else x_lo;
    const cr: f32 = if (x_hi > w_f) w_f else x_hi;
    const max_k: usize = w_usize * (GR_SUBPIXELS as usize);
    const k_start: usize = grSubpixelCeil(cl * 4.0 - 0.5, max_k);
    const k_end: usize = grSubpixelCeil(cr * 4.0 - 0.5, max_k);
    if (k_start >= k_end) return;
    const p0: usize = k_start >> 2;
    const r0: usize = k_start & 3;
    const p1: usize = k_end >> 2;
    const r1: usize = k_end & 3;
    if (p0 == p1) {
        cov[p0] = cov[p0] + ((k_end - k_start) as u8);
    } else {
        let mid: usize = p0;
        if (r0 > 0) {
            cov[p0] = cov[p0] + ((4 - r0) as u8);
            mid = p0 + 1;
        }
        let px: usize = mid;
        while (px < p1) : (px += 1) { cov[px] = cov[px] + 4; }
        if (r1 > 0) cov[p1] = cov[p1] + (r1 as u8);
    }
    if (p0 < dirty.lo) dirty.lo = p0;
    const span_hi: usize = if (r1 > 0) (p1 + 1) else p1;
    if (span_hi > dirty.hi) dirty.hi = span_hi;
}

/// Rasterize a TrueType simple-glyph `GlyphEntry` into straight (non-premultiplied) RGBA8
/// `(fg.r, fg.g, fg.b, alpha_u8)` using 4x4 supersampled non-zero winding scanline rasterization.
/// Returns `null` when dimensions are invalid, the outline has no segments, or no pixel is lit.
pub fn rasterizeCustomGlyph(
    alloc: std.mem.Allocator, entry: &GlyphEntry, fg: TermRgb, box_w_pt: f32, box_h_pt: f32, ascent_pt: f32,
    scale_factor: f32, line_size: LineSize
): (RasterizedGlyph?) ! RaiiColError {
    const dims = glyphRasterDims(box_w_pt, box_h_pt, scale_factor);
    if (dims.width == 0 || dims.height == 0) return null;
    const w_px = dims.width;
    const h_px = dims.height;
    const pts = entry.outline.points.asSlice();
    const ends = entry.outline.contour_ends.asSlice();
    if (pts.len < 2 || ends.len == 0) return null;
    const xf = grBuildTransform(entry, w_px, h_px, box_h_pt, ascent_pt, line_size) ?? return null;
    const h_f: f32 = h_px as f32;
    const est_pts: usize = if ((pts.len as u64) > GR_MAX_SEGMENTS) (GR_MAX_SEGMENTS as usize) else pts.len;
    const edge_cap: usize = if (est_pts * 2 > (GR_MAX_SEGMENTS as usize)) (GR_MAX_SEGMENTS as usize) else (est_pts * 2);
    let edges = ManagedVec<GrEdge>.init(alloc);
    edges.reserve(edge_cap)?;
    let state = GrEdgeState{ seg_count: 0, min_ey: h_f, max_ey: 0.0, max_y_f: h_f };
    let start: usize = 0;
    let ci: usize = 0;
    while (ci < ends.len && state.seg_count < GR_MAX_SEGMENTS) : (ci += 1) {
        const end_u: usize = ends[ci] as usize;
        if (end_u >= start && end_u < pts.len) {
            const count = end_u - start + 1;
            if (count >= 2) grDecodeContour(pts, start, end_u, xf, *edges, *state)?;
            start = end_u + 1;
        }
    }
    const n_edges = edges.len;
    if (n_edges == 0) return null;
    let row_start: u32 = 0;
    if (state.min_ey > 0.0) {
        const fl: u32 = @floor(state.min_ey) as u32;
        row_start = if (fl < h_px) fl else h_px;
    }
    let row_end: u32 = h_px;
    if (state.max_ey < h_f) {
        const cl: u32 = @ceil(state.max_ey) as u32;
        row_end = if (cl < h_px) cl else h_px;
    }
    if (row_start >= row_end) return null;
    const subrows: u64 = ((row_end - row_start) as u64) *| (GR_SUBPIXELS as u64);
    if ((n_edges as u64) *| subrows > GR_MAX_RASTER_WORK) return null;
    const w_usize: usize = w_px as usize;
    const total_bytes: usize = w_usize * (h_px as usize) * 4;
    let rgba = OwnedBytes.init(alloc);
    rgba.reserve(total_bytes)?;
    rgba.len = total_bytes;
    rgba.items = rgba.buf[0..total_bytes];
    @memset(rgba.items, 0);
    let cov_buf = OwnedBytes.init(alloc);
    cov_buf.reserve(w_usize)?;
    cov_buf.len = w_usize;
    cov_buf.items = cov_buf.buf[0..w_usize];
    @memset(cov_buf.items, 0);
    let cross_x = ManagedVec<f32>.init(alloc);
    cross_x.reserve(GR_INIT_CROSSINGS_CAP)?;
    let cross_dir = ManagedVec<i32>.init(alloc);
    cross_dir.reserve(GR_INIT_CROSSINGS_CAP)?;
    const edges_slice = edges.asSlice();
    let rgba_mut = rgba.asMutSlice();
    let cov_mut = cov_buf.asMutSlice();
    let any_lit = false;
    let py: u32 = row_start;
    while (py < row_end) : (py += 1) {
        let dirty = GrDirtyRange{ lo: w_usize, hi: 0 };
        let sy: u32 = 0;
        while (sy < GR_SUBPIXELS) : (sy += 1) {
            const sample_y: f32 = (py as f32) + ((sy as f32) + 0.5) * 0.25;
            cross_x.clearRetainingCapacity();
            cross_dir.clearRetainingCapacity();
            let ei: usize = 0;
            while (ei < n_edges) : (ei += 1) {
                const e = edges_slice[ei];
                if (e.ey0 <= sample_y && sample_y < e.ey1) {
                    const ix: f32 = e.x_at_y0 + (sample_y - e.ey0) * e.inv_slope;
                    if (isFiniteF32(ix)) {
                        cross_x.push(ix)?;
                        cross_dir.push(e.dir)?;
                    }
                }
            }
            const nc = cross_x.len;
            if (nc >= 2) {
                grSortCrossings(cross_x.asMutSlice(), cross_dir.asMutSlice());
                const xs_s = cross_x.asSlice();
                const ds_s = cross_dir.asSlice();
                let winding: i32 = 0;
                let span_start: f32 = 0.0;
                let xi: usize = 0;
                while (xi < nc) : (xi += 1) {
                    const prev_w = winding;
                    winding += ds_s[xi];
                    if (prev_w == 0 && winding != 0) {
                        span_start = xs_s[xi];
                    } else if (prev_w != 0 && winding == 0) {
                        grFillSubrowSpan(cov_mut, w_usize, span_start, xs_s[xi], *dirty);
                    }
                }
            }
        }
        if (dirty.lo < dirty.hi) {
            const row_base: usize = (py as usize) * w_usize * 4;
            let px: usize = dirty.lo;
            while (px < dirty.hi) : (px += 1) {
                const c = cov_mut[px];
                if (c > 0) {
                    cov_mut[px] = 0;
                    const alpha: u8 = (((c as u32) * 255 + 8) / 16) as u8;
                    if (alpha > 0) {
                        const off = row_base + px * 4;
                        rgba_mut[off] = fg.r;
                        rgba_mut[off + 1] = fg.g;
                        rgba_mut[off + 2] = fg.b;
                        rgba_mut[off + 3] = alpha;
                        any_lit = true;
                    }
                }
            }
        }
    }
    if (!any_lit) return null;
    return RasterizedGlyph{ width: w_px, height: h_px, rgba: move rgba };
}

// --- Horizontal RLE Alpha Span Fallback Extraction ---

@inline
fn grQuantizeAlpha(alpha: u8): u32 {
    const q: u32 = ((alpha as u32) + 8) / 17;
    if (q < 1) return 1;
    if (q > 15) return 15;
    return q;
}

/// Collapse `rg`'s alpha channel into horizontal RLE rectangles in logical points (merging
/// adjacent pixels with identical quantized coverage `(alpha + 8) / 17` when `alpha > 0`),
/// capped at `max_spans`.
pub fn rasterizedGlyphSpans(
    alloc: std.mem.Allocator, rg: &RasterizedGlyph, box_w_pt: f32, box_h_pt: f32, max_spans: usize
): ManagedVec<GlyphAlphaSpan> ! RaiiColError {
    let out = ManagedVec<GlyphAlphaSpan>.init(alloc);
    if (max_spans == 0 || rg.width == 0 || rg.height == 0) return out;
    if (!isPositiveFinite(box_w_pt) || !isPositiveFinite(box_h_pt)) return out;
    const w_usize: usize = rg.width as usize;
    const h_usize: usize = rg.height as usize;
    const px_count: usize = w_usize * h_usize;
    const rgba = rg.rgba.asSlice();
    if (px_count > rgba.len / 4) return out;
    const cell_px_w: f32 = box_w_pt / (rg.width as f32);
    const cell_px_h: f32 = box_h_pt / (rg.height as f32);
    if (!isPositiveFinite(cell_px_w) || !isPositiveFinite(cell_px_h)) return out;
    const cap = if (max_spans < GR_INIT_SPANS_CAP) max_spans else GR_INIT_SPANS_CAP;
    out.reserve(cap)?;
    let py: usize = 0;
    while (py < h_usize && out.len < max_spans) : (py += 1) {
        const row_base = py * w_usize * 4;
        const y_pt: f32 = (py as f32) * cell_px_h;
        let px: usize = 0;
        while (px < w_usize && out.len < max_spans) {
            const a0 = rgba[row_base + px * 4 + 3];
            if (a0 == 0) {
                px += 1;
            } else {
                const q0 = grQuantizeAlpha(a0);
                const run_x = px;
                px += 1;
                while (px < w_usize) {
                    const a = rgba[row_base + px * 4 + 3];
                    if (a == 0 || grQuantizeAlpha(a) != q0) break;
                    px += 1;
                }
                const run_len = px - run_x;
                out.push(GlyphAlphaSpan{
                    x_pt: (run_x as f32) * cell_px_w,
                    y_pt: y_pt,
                    w_pt: (run_len as f32) * cell_px_w,
                    h_pt: cell_px_h,
                    alpha: ((q0 as f32) * 17.0) / 255.0,
                })?;
            }
        }
    }
    return out;
}

// --- 2D Shelf-Packed RGBA8 / Subpixel Glyph Raster Atlas with LRU Eviction ---

/// Pixel packing mode for entries placed inside `GlyphAtlas`.
pub enum GlyphPackFormat: u8 {
    Alpha8 = 0,
    SubpixelRgb = 1,
    Rgba8 = 2,
}

/// Content-addressed key for an entry in `GlyphAtlas`.
pub struct GlyphAtlasKey {
    cp: u32 = 0,
    fg_rgb: u32 = 0,
    w_px: u16 = 0,
    h_px: u16 = 0,
    line_bits: u8 = 0,
    pack_fmt: GlyphPackFormat = GlyphPackFormat.Rgba8,
    gen: u64 = 0,

    fn eql(other: GlyphAtlasKey): bool {
        return _.cp == other.cp && _.fg_rgb == other.fg_rgb
            && _.w_px == other.w_px && _.h_px == other.h_px
            && _.line_bits == other.line_bits && _.pack_fmt == other.pack_fmt
            && _.gen == other.gen;
    }
}

/// Packed atlas placement record with pixel rect, normalized UVs, and LRU timestamp.
pub struct GlyphAtlasEntry {
    key: GlyphAtlasKey = GlyphAtlasKey{},
    x: u32 = 0,
    y: u32 = 0,
    w: u32 = 0,
    h: u32 = 0,
    shelf_idx: u16 = 0,
    last_used: u64 = 0,
    occupied: bool = false,

    /// Computes GPU `GlyphInst` at `(px, py)` in points with normalized atlas UVs.
    fn toGlyphInst(
        atlas_w: u32, atlas_h: u32, px: f32, py: f32, w_pt: f32, h_pt: f32, tint: Color, clip_ix: u32
    ): GlyphInst {
        const aw: f32 = if (atlas_w > 0) (atlas_w as f32) else 1.0;
        const ah: f32 = if (atlas_h > 0) (atlas_h as f32) else 1.0;
        return glyph(
            px,
            py,
            w_pt,
            h_pt,
            (_.x as f32) / aw,
            (_.y as f32) / ah,
            (_.w as f32) / aw,
            (_.h as f32) / ah,
            tint,
            clip_ix,
        );
    }
}

/// One horizontal shelf inside `GlyphAtlas`.
pub struct GlyphAtlasShelf {
    y: u32 = 0,
    height: u32 = 0,
    cursor_x: u32 = 0,
    live_entries: u32 = 0,
    oldest_tick: u64 = 0,
}

/// Self-contained 2D shelf-packed RGBA8/subpixel GPU glyph raster atlas with LRU eviction.
/// Uses Strict-RAII `OwnedBytes` for the RGBA8 pixel sheet and `ManagedVec` for shelves & entries.
pub struct GlyphAtlas {
    width: u32,
    height: u32,
    padding: u32 = 1,
    next_y: u32 = 0,
    tick: u64 = 0,
    dirty: bool = false,
    evictions: u64 = 0,
    pixels: OwnedBytes,
    shelves: ManagedVec<GlyphAtlasShelf>,
    entries: ManagedVec<GlyphAtlasEntry>,

    static fn init(alloc: std.mem.Allocator, width: u32, height: u32): GlyphAtlas ! RaiiColError {
        const w = if (width == 0) GLYPH_ATLAS_DEFAULT_DIM else width;
        const h = if (height == 0) GLYPH_ATLAS_DEFAULT_DIM else height;
        const total = (w as usize) * (h as usize) * 4;
        let px = OwnedBytes.init(alloc);
        px.reserve(total)?;
        px.len = total;
        px.items = px.buf[0..total];
        @memset(px.items, 0);
        return GlyphAtlas{
            width: w,
            height: h,
            padding: 1,
            next_y: 0,
            tick: 0,
            dirty: false,
            evictions: 0,
            pixels: move px,
            shelves: ManagedVec<GlyphAtlasShelf>.init(alloc),
            entries: ManagedVec<GlyphAtlasEntry>.init(alloc),
        };
    }

    fn count(): usize {
        let live: usize = 0;
        const s = _.entries.asSlice();
        let i: usize = 0;
        while (i < s.len) : (i += 1) { if (s[i].occupied) live += 1; }
        return live;
    }

    fn shelfCount(): usize { return _.shelves.len; }

    fn isDirty(): bool { return _.dirty; }

    fn clearDirty(*_) { _.dirty = false; }

    fn advanceTick(*_): u64 {
        _.tick +%= 1;
        if (_.tick == 0) {
            let ents = _.entries.asMutSlice();
            let i: usize = 0;
            while (i < ents.len) : (i += 1) { ents[i].last_used = 0; }
            let sh = _.shelves.asMutSlice();
            let si: usize = 0;
            while (si < sh.len) : (si += 1) { sh[si].oldest_tick = 0; }
            _.tick = 1;
        }
        return _.tick;
    }

    /// Look up `key` in the atlas and touch its LRU timestamp if present.
    fn lookup(*_, key: GlyphAtlasKey): GlyphAtlasEntry? {
        const now = _.advanceTick();
        let ents = _.entries.asMutSlice();
        let i: usize = 0;
        while (i < ents.len) : (i += 1) {
            if (ents[i].occupied && ents[i].key.eql(key)) {
                ents[i].last_used = now;
                return ents[i];
            }
        }
        return null;
    }

    /// Blits straight RGBA8 pixels (`w * h * 4`) into `(dst_x, dst_y)` inside the atlas sheet.
    fn blitRgba(*_, dst_x: u32, dst_y: u32, w: u32, h: u32, rgba: []const u8) {
        const dst = _.pixels.asMutSlice();
        const stride = (_.width as usize) * 4;
        const row_bytes = (w as usize) * 4;
        let row: usize = 0;
        while (row < (h as usize)) : (row += 1) {
            const src_off = row * row_bytes;
            const dst_off = ((dst_y as usize) + row) * stride + (dst_x as usize) * 4;
            if (src_off + row_bytes <= rgba.len && dst_off + row_bytes <= dst.len) {
                @memcpy(dst[dst_off .. dst_off + row_bytes], rgba[src_off .. src_off + row_bytes]);
            }
        }
        _.dirty = true;
    }

    /// Packs 1-byte-per-pixel coverage bitmap into RGBA8 `(255, 255, 255, cov)` inside the atlas.
    fn blitAlpha8(*_, dst_x: u32, dst_y: u32, w: u32, h: u32, alpha: []const u8) {
        let dst = _.pixels.asMutSlice();
        const stride = (_.width as usize) * 4;
        let row: usize = 0;
        while (row < (h as usize)) : (row += 1) {
            const src_row = row * (w as usize);
            const dst_row = ((dst_y as usize) + row) * stride + (dst_x as usize) * 4;
            let col: usize = 0;
            while (col < (w as usize)) : (col += 1) {
                if (src_row + col < alpha.len && dst_row + col * 4 + 3 < dst.len) {
                    const a = alpha[src_row + col];
                    dst[dst_row + col * 4] = 255;
                    dst[dst_row + col * 4 + 1] = 255;
                    dst[dst_row + col * 4 + 2] = 255;
                    dst[dst_row + col * 4 + 3] = a;
                }
            }
        }
        _.dirty = true;
    }

    /// Packs 3-byte-per-pixel LCD subpixel RGB coverage into RGBA8 `(r, g, b, max(r,g,b))`.
    fn blitSubpixelRgb(*_, dst_x: u32, dst_y: u32, w: u32, h: u32, rgb: []const u8) {
        let dst = _.pixels.asMutSlice();
        const stride = (_.width as usize) * 4;
        let row: usize = 0;
        while (row < (h as usize)) : (row += 1) {
            const src_row = row * (w as usize) * 3;
            const dst_row = ((dst_y as usize) + row) * stride + (dst_x as usize) * 4;
            let col: usize = 0;
            while (col < (w as usize)) : (col += 1) {
                const so = src_row + col * 3;
                const doff = dst_row + col * 4;
                if (so + 2 < rgb.len && doff + 3 < dst.len) {
                    const r = rgb[so];
                    const g = rgb[so + 1];
                    const b = rgb[so + 2];
                    let a = if (r > g) r else g;
                    if (b > a) a = b;
                    dst[doff] = r;
                    dst[doff + 1] = g;
                    dst[doff + 2] = b;
                    dst[doff + 3] = a;
                }
            }
        }
        _.dirty = true;
    }

    fn clearShelfPixels(*_, shelf_y: u32, shelf_h: u32) {
        const dst = _.pixels.asMutSlice();
        const stride = (_.width as usize) * 4;
        let row: usize = 0;
        while (row < (shelf_h as usize)) : (row += 1) {
            const off = ((shelf_y as usize) + row) * stride;
            if (off + stride <= dst.len) @memset(dst[off .. off + stride], 0);
        }
        _.dirty = true;
    }

    /// Evicts the least-recently-used shelf tall enough to hold `need_h` (or resets the oldest
    /// shelf if none matches `need_h`), reclaiming its horizontal span for reuse.
    fn evictLruShelf(*_, need_h: u32, now_tick: u64): usize? {
        const sh_slice = _.shelves.asSlice();
        const ents = _.entries.asSlice();
        if (sh_slice.len == 0) return null;
        let best_idx: usize? = null;
        let best_tick: u64 = 0xFFFF_FFFF_FFFF_FFFF;
        let si: usize = 0;
        while (si < sh_slice.len) : (si += 1) {
            const sh = sh_slice[si];
            if (sh.height < need_h) continue;
            // Compute the most-recent touch among live entries on this shelf.
            let shelf_recent: u64 = 0;
            let ei: usize = 0;
            while (ei < ents.len) : (ei += 1) {
                if (ents[ei].occupied && (ents[ei].shelf_idx as usize) == si) {
                    if (ents[ei].last_used > shelf_recent) shelf_recent = ents[ei].last_used;
                }
            }
            if (shelf_recent == now_tick) continue;
            if (best_idx == null || shelf_recent < best_tick) {
                best_tick = shelf_recent;
                best_idx = si;
            }
        }
        if (vi := best_idx) {
            let ents_mut = _.entries.asMutSlice();
            let ei: usize = 0;
            while (ei < ents_mut.len) : (ei += 1) {
                if (ents_mut[ei].occupied && (ents_mut[ei].shelf_idx as usize) == vi) {
                    ents_mut[ei].occupied = false;
                    _.evictions += 1;
                }
            }
            let sh_mut = _.shelves.asMutSlice();
            _.clearShelfPixels(sh_mut[vi].y, sh_mut[vi].height);
            sh_mut[vi].cursor_x = 0;
            sh_mut[vi].live_entries = 0;
            sh_mut[vi].oldest_tick = now_tick;
            return vi;
        }
        return null;
    }

    /// Finds an existing shelf or allocates a new shelf (with LRU eviction fallback) for `w x h`.
    fn allocSlot(*_, w: u32, h: u32, now_tick: u64): (GlyphAtlasEntry?) ! RaiiColError {
        if (w == 0 || h == 0 || w > _.width || h > _.height) return null;
        const pad = _.padding;
        const padded_w = w + pad;
        const padded_h = h + pad;

        // 1. Best-fit existing shelf with height in `[h, h * 2]` and horizontal room.
        let best_shelf: usize? = null;
        let best_waste: u32 = 0xFFFF_FFFF;
        const sh_slice = _.shelves.asSlice();
        let si: usize = 0;
        while (si < sh_slice.len) : (si += 1) {
            const sh = sh_slice[si];
            if (sh.height >= h && sh.height <= h * 2 + 8 && sh.cursor_x + w <= _.width) {
                const waste = sh.height - h;
                if (best_shelf == null || waste < best_waste) {
                    best_waste = waste;
                    best_shelf = si;
                }
            }
        }
        if (idx := best_shelf) {
            let sh_mut = _.shelves.asMutSlice();
            const x = sh_mut[idx].cursor_x;
            const y = sh_mut[idx].y;
            sh_mut[idx].cursor_x = if (x + padded_w <= _.width) (x + padded_w) else _.width;
            sh_mut[idx].live_entries += 1;
            return GlyphAtlasEntry{ x: x, y: y, w: w, h: h, shelf_idx: idx as u16, last_used: now_tick, occupied: true };
        }

        // 2. Open a fresh shelf if vertical space remains.
        if (_.next_y + h <= _.height && _.shelves.len < GLYPH_ATLAS_MAX_SHELVES) {
            const idx = _.shelves.len;
            const y = _.next_y;
            _.next_y = if (y + padded_h <= _.height) (y + padded_h) else _.height;
            const next_x = if (padded_w <= _.width) padded_w else _.width;
            _.shelves.push(GlyphAtlasShelf{
                y: y,
                height: h,
                cursor_x: next_x,
                live_entries: 1,
                oldest_tick: now_tick,
            })?;
            return GlyphAtlasEntry{ x: 0, y: y, w: w, h: h, shelf_idx: idx as u16, last_used: now_tick, occupied: true };
        }

        // 3. Evict the least-recently-used shelf tall enough for `h`.
        if (vi := _.evictLruShelf(h, now_tick)) {
            let sh_mut = _.shelves.asMutSlice();
            const y = sh_mut[vi].y;
            sh_mut[vi].cursor_x = if (padded_w <= _.width) padded_w else _.width;
            sh_mut[vi].live_entries = 1;
            return GlyphAtlasEntry{ x: 0, y: y, w: w, h: h, shelf_idx: vi as u16, last_used: now_tick, occupied: true };
        }

        // 4. Last resort: clear the entire atlas if every shelf was shorter than `h`.
        _.reset();
        const next_x = if (padded_w <= _.width) padded_w else _.width;
        _.next_y = if (padded_h <= _.height) padded_h else _.height;
        _.shelves.push(GlyphAtlasShelf{
            y: 0,
            height: h,
            cursor_x: next_x,
            live_entries: 1,
            oldest_tick: now_tick,
        })?;
        return GlyphAtlasEntry{ x: 0, y: 0, w: w, h: h, shelf_idx: 0, last_used: now_tick, occupied: true };
    }

    fn insertEntry(*_, entry: GlyphAtlasEntry): void ! RaiiColError {
        let ents = _.entries.asMutSlice();
        let i: usize = 0;
        while (i < ents.len) : (i += 1) {
            if (!ents[i].occupied) {
                ents[i] = entry;
                return;
            }
        }
        _.entries.push(entry)?;
    }

    /// Inserts or updates a glyph bitmap (`Rgba8`, `Alpha8`, or `SubpixelRgb`) in the atlas.
    fn pack(*_, key: GlyphAtlasKey, w: u32, h: u32, data: []const u8): (GlyphAtlasEntry?) ! RaiiColError {
        if (hit := _.lookup(key)) return hit;
        const now = _.tick;
        let slot = (_.allocSlot(w, h, now)?) ?? return null;
        slot.key = key;
        switch (key.pack_fmt) {
            .Rgba8 => _.blitRgba(slot.x, slot.y, w, h, data),
            .Alpha8 => _.blitAlpha8(slot.x, slot.y, w, h, data),
            .SubpixelRgb => _.blitSubpixelRgb(slot.x, slot.y, w, h, data),
        }
        _.insertEntry(slot)?;
        return slot;
    }

    /// Packs a `RasterizedGlyph` directly into the atlas.
    fn packRasterized(*_, key: GlyphAtlasKey, rg: &RasterizedGlyph): (GlyphAtlasEntry?) ! RaiiColError {
        const k = GlyphAtlasKey{
            cp: key.cp,
            fg_rgb: key.fg_rgb,
            w_px: rg.width as u16,
            h_px: rg.height as u16,
            line_bits: key.line_bits,
            pack_fmt: GlyphPackFormat.Rgba8,
            gen: key.gen,
        };
        return _.pack(k, rg.width, rg.height, rg.rgba.asSlice());
    }

    /// Clears all shelves, entries, and RGBA8 backing pixels (counting live entries as evicted).
    fn reset(*_) {
        const live = _.count();
        _.evictions += live as u64;
        _.shelves.clearRetainingCapacity();
        _.entries.clearRetainingCapacity();
        _.next_y = 0;
        @memset(_.pixels.asMutSlice(), 0);
        _.dirty = true;
    }

    fn deinit(*_) {
        _.pixels.deinit();
        _.shelves.deinit();
        _.entries.deinit();
    }

    ~init() { _.deinit(); }
}
