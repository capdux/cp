// Origin: Ported from _ref/blood/pkg/ui/terminal/cell_art.blood (MIT, anomalyco/blood, commit 302a713fa5f2)
// Pixel-snapped vector cell art in cell-local coordinates for Box Drawing (U+2500..U+257F),
// Block Elements (U+2580..U+259F), Shade Patterns, Braille Patterns (U+2800..U+28FF),
// Powerline Separators (U+E0B0..U+E0B7), and text underlines (Single, Double, Curly, Dotted,
// Dashed), plus direct GPU emission helpers into `@cap/ui/src/gpu` `FrameBuffers`.

import std from "std";
import { ManagedVec, RaiiColError } from "cap:col";
import {
    CAP_ROUND, Color, FrameBuffers, NO_CLIP, QUAD_RECT, Rect, STROKE_BEZIER, STROKE_LINE, StrokeInst,
    TRI_SHARP_AB, TRI_SHARP_CA, TriInst, clamp01, isFiniteF32, maxF32, minF32, quad, quadFlagsForBand,
    strokeInst, triSolid,
} from "../gpu/abi.cp";
import { Pt, quadLen } from "../canvas.cp";

// --- Constants & Primitive Types ---

pub const MAX_ART_LIST_PRIMS: usize = 12;
pub const MAX_UNDERLINE_COLS: u64 = 65535;
pub const MAX_CELL_DIM: f32 = 1_000_000.0;

const HALF_CIRCLE_SEGS: usize = 8;
const HALF_CIRCLE_COS: [9]f32 = [
    0.0, 0.38268343, 0.70710678, 0.92387953, 1.0,
    0.92387953, 0.70710678, 0.38268343, 0.0,
];
const HALF_CIRCLE_SIN: [9]f32 = [
    -1.0, -0.92387953, -0.70710678, -0.38268343, 0.0,
    0.38268343, 0.70710678, 0.92387953, 1.0,
];

/// Two bits per arm (up, right, down, left) for U+2500..=U+257F:
/// 0 = none, 1 = light, 2 = heavy, 3 = double.
/// Dashed, rounded-arc, and diagonal codepoints hold 0 and take explicit paths.
const BOX_ARMS_TABLE: [128]u8 = [
    0x44, 0x88, 0x11, 0x22, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x14, 0x18, 0x24, 0x28,
    0x50, 0x90, 0x60, 0xA0, 0x05, 0x09, 0x06, 0x0A,
    0x41, 0x81, 0x42, 0x82, 0x15, 0x19, 0x16, 0x25,
    0x26, 0x1A, 0x29, 0x2A, 0x51, 0x91, 0x52, 0x61,
    0x62, 0x92, 0xA1, 0xA2, 0x54, 0x94, 0x58, 0x98,
    0x64, 0xA4, 0x68, 0xA8, 0x45, 0x85, 0x49, 0x89,
    0x46, 0x86, 0x4A, 0x8A, 0x55, 0x95, 0x59, 0x99,
    0x56, 0x65, 0x66, 0x96, 0x5A, 0xA5, 0x69, 0x9A,
    0xA9, 0xA6, 0x6A, 0xAA, 0x00, 0x00, 0x00, 0x00,
    0xCC, 0x33, 0x1C, 0x34, 0x3C, 0xD0, 0x70, 0xF0,
    0x0D, 0x07, 0x0F, 0xC1, 0x43, 0xC3, 0x1D, 0x37,
    0x3F, 0xD1, 0x73, 0xF3, 0xDC, 0x74, 0xFC, 0xCD,
    0x47, 0xCF, 0xDD, 0x77, 0xFF, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x40, 0x01, 0x04, 0x10,
    0x80, 0x02, 0x08, 0x20, 0x48, 0x21, 0x84, 0x12,
];

/// Quadrant bitmasks for U+2596..=U+259F:
/// bit 0 = top-left, bit 1 = top-right, bit 2 = bottom-left, bit 3 = bottom-right.
const QUAD_MASKS: [10]u8 = [4, 8, 1, 13, 9, 7, 11, 2, 6, 14];

/// Braille 8-dot column and row coordinates (dots 1..8 -> 2 columns x 4 rows).
const DOT_COLS: [8]u8 = [0, 0, 0, 1, 1, 1, 0, 1];
const DOT_ROWS: [8]u8 = [0, 1, 2, 0, 1, 2, 3, 3];

pub struct ArtRect {
    x: f32 = 0.0,
    y: f32 = 0.0,
    w: f32 = 0.0,
    h: f32 = 0.0,
    alpha: f32 = 1.0,

    fn eql(other: ArtRect): bool {
        return _.x == other.x && _.y == other.y && _.w == other.w && _.h == other.h && _.alpha == other.alpha;
    }
}

pub struct ArtLine {
    x0: f32 = 0.0,
    y0: f32 = 0.0,
    x1: f32 = 0.0,
    y1: f32 = 0.0,
    thickness: f32 = 1.0,

    fn eql(other: ArtLine): bool {
        return _.x0 == other.x0 && _.y0 == other.y0 && _.x1 == other.x1 && _.y1 == other.y1
            && _.thickness == other.thickness;
    }
}

pub struct ArtQuad {
    x0: f32 = 0.0,
    y0: f32 = 0.0,
    cx: f32 = 0.0,
    cy: f32 = 0.0,
    x1: f32 = 0.0,
    y1: f32 = 0.0,
    thickness: f32 = 1.0,

    fn eql(other: ArtQuad): bool {
        return _.x0 == other.x0 && _.y0 == other.y0 && _.cx == other.cx && _.cy == other.cy
            && _.x1 == other.x1 && _.y1 == other.y1 && _.thickness == other.thickness;
    }
}

pub struct ArtTri {
    x0: f32 = 0.0,
    y0: f32 = 0.0,
    x1: f32 = 0.0,
    y1: f32 = 0.0,
    x2: f32 = 0.0,
    y2: f32 = 0.0,
    flags: u32 = 0,

    fn eql(other: ArtTri): bool {
        return _.x0 == other.x0 && _.y0 == other.y0 && _.x1 == other.x1 && _.y1 == other.y1
            && _.x2 == other.x2 && _.y2 == other.y2 && _.flags == other.flags;
    }
}

/// One vector primitive in cell-local points. Coordinates are snapped to the cell dimensions;
/// alpha is clamped to `[0, 1]`.
pub enum ArtPrim {
    Rect: ArtRect,
    Line: ArtLine,
    Quad: ArtQuad,
    Tri: ArtTri,

    static fn rect(x: f32, y: f32, w: f32, h: f32, alpha: f32): ArtPrim {
        return ArtPrim{ .Rect = ArtRect{ x: x, y: y, w: w, h: h, alpha: alpha } };
    }

    static fn line(x0: f32, y0: f32, x1: f32, y1: f32, thickness: f32): ArtPrim {
        return ArtPrim{ .Line = ArtLine{ x0: x0, y0: y0, x1: x1, y1: y1, thickness: thickness } };
    }

    static fn quadBezier(x0: f32, y0: f32, cx: f32, cy: f32, x1: f32, y1: f32, thickness: f32): ArtPrim {
        return ArtPrim{ .Quad = ArtQuad{ x0: x0, y0: y0, cx: cx, cy: cy, x1: x1, y1: y1, thickness: thickness } };
    }

    static fn tri(x0: f32, y0: f32, x1: f32, y1: f32, x2: f32, y2: f32, flags: u32): ArtPrim {
        return ArtPrim{ .Tri = ArtTri{ x0: x0, y0: y0, x1: x1, y1: y1, x2: x2, y2: y2, flags: flags } };
    }

    fn isTri(): bool {
        switch (_) {
            .Tri _ => return true,
            else => return false,
        }
    }

    fn isRect(): bool {
        switch (_) {
            .Rect _ => return true,
            else => return false,
        }
    }

    fn eql(other: ArtPrim): bool {
        switch (_) {
            .Rect a => switch (other) { .Rect b => return a.eql(b), else => return false, },
            .Line a => switch (other) { .Line b => return a.eql(b), else => return false, },
            .Quad a => switch (other) { .Quad b => return a.eql(b), else => return false, },
            .Tri a => switch (other) { .Tri b => return a.eql(b), else => return false, },
        }
    }
}

fn zeroPrim(): ArtPrim { return ArtPrim.rect(0.0, 0.0, 0.0, 0.0, 0.0); }

/// Fixed inline stack list of up to 12 primitives: covers every box glyph (four double-weight
/// arms at two lines each = 8), all 8 Braille dots, and Powerline shapes without any heap work.
pub struct ArtList {
    prims: [12]ArtPrim,
    len_u8: u8 = 0,

    static fn empty(): ArtList {
        const z = zeroPrim();
        return ArtList{ prims: [z, z, z, z, z, z, z, z, z, z, z, z], len_u8: 0 };
    }

    fn push(*_, p: ArtPrim) {
        if (_.len_u8 < 12) {
            _.prims[_.len_u8 as usize] = p;
            _.len_u8 += 1;
        }
    }

    fn length(): usize { return _.len_u8 as usize; }

    fn isEmpty(): bool { return _.len_u8 == 0; }

    fn get(idx: usize): ArtPrim? {
        if (idx < (_.len_u8 as usize) && idx < MAX_ART_LIST_PRIMS) return _.prims[idx];
        return null;
    }

    fn asSlice(): []const ArtPrim { return _.prims[0..(_.len_u8 as usize)]; }
}

/// Underline treatments. Each maps to a distinct merged geometry across a run of cells.
pub enum UnderlineStyle: u8 {
    None = 0,
    Single = 1,
    Double = 2,
    Curly = 3,
    Dotted = 4,
    Dashed = 5,
}

// --- Scalar / Geometry Helpers ---

/// True for every codepoint this module can draw as cell art:
/// Box Drawing (`U+2500..=U+257F`), Block Elements (`U+2580..=U+259F`),
/// Braille Patterns (`U+2800..=U+28FF`), and Powerline separators (`U+E0B0..=U+E0B7`).
/// `U+2800` is the blank Braille cell and yields 0 primitives.
@inline
pub fn isCellArt(cp: u32): bool {
    return (cp >= 0x2500 && cp <= 0x259F)
        || (cp >= 0x2800 && cp <= 0x28FF)
        || (cp >= 0xE0B0 && cp <= 0xE0B7);
}

@inline
pub fn isPositiveFinite(v: f32): bool { return isFiniteF32(v) && v > 0.0; }

@inline
fn caNonneg(v: f32): f32 { return if (v < 0.0) 0.0 else v; }

fn caClampUlY(y: f32, cell_h: f32, top_pad: f32, bottom_pad: f32): f32 {
    const clamped = caNonneg(y);
    if (cell_h <= bottom_pad) return clamped;
    const max_y = cell_h - bottom_pad;
    if (clamped > max_y) return max_y;
    if (clamped < top_pad && top_pad <= max_y) return top_pad;
    return clamped;
}

/// Whole-pixel light stroke thickness snapped from `cell_h / 16` (at least `1.0`).
pub fn cellArtLightThickness(cell_h: f32): f32 {
    if (!isPositiveFinite(cell_h)) return 1.0;
    const raw: f32 = cell_h / 16.0 + 0.5;
    if (!isFiniteF32(raw) || raw >= 65535.0) return 65535.0;
    const snapped: f32 = (raw as u32) as f32;
    return if (snapped < 1.0) 1.0 else snapped;
}

fn pushRect(out: *ArtList, x: f32, y: f32, w: f32, h: f32, alpha: f32) {
    out.push(ArtPrim.rect(x, y, w, h, alpha));
}

// --- Pixel-Snapped Box Drawing Axis Engine ---

enum BoxDirection: u8 {
    Horizontal = 0,
    Vertical = 1,
}

struct F32Span {
    lo: f32 = 0.0,
    hi: f32 = 0.0,
}

struct BoxTrack {
    cross: f32 = 0.0,
    thickness: f32 = 0.0,
}

/// Whole-pixel stroke tracks along one cell axis of length `extent` for light thickness `unit`.
struct BoxAxis {
    extent: f32,
    unit: f32,
    light: f32,
    heavy: f32,
    rail_low: f32,
    rail_high: f32,
    mid: f32,

    static fn init(extent: f32, unit: f32): BoxAxis {
        const light = snapStrokeStart(extent, unit);
        const heavy = snapStrokeStart(extent, unit * 2.0);
        const rail_low = caNonneg(light - unit);
        const rail_high = light + unit;
        const half = @floor(extent * 0.5);
        const mid = if (half <= 0.0 || half >= extent) (extent * 0.5) else half;
        return BoxAxis{
            extent: extent,
            unit: unit,
            light: light,
            heavy: heavy,
            rail_low: rail_low,
            rail_high: rail_high,
            mid: mid,
        };
    }

    fn edges(weight: u8): F32Span {
        if (weight == 3) return F32Span{ lo: _.rail_low, hi: _.rail_high + _.unit };
        if (weight == 2) return F32Span{ lo: _.heavy, hi: _.heavy + _.unit * 2.0 };
        return F32Span{ lo: _.light, hi: _.light + _.unit };
    }

    fn joinBounds(first: u8, second: u8): F32Span {
        if (first == 0 && second == 0) return F32Span{ lo: _.mid, hi: _.mid };
        if (first == 0) return _.edges(second);
        if (second == 0) return _.edges(first);
        const s0 = _.edges(first);
        const s1 = _.edges(second);
        return F32Span{ lo: minF32(s0.lo, s1.lo), hi: maxF32(s0.hi, s1.hi) };
    }

    fn solidTrack(weight: u8): BoxTrack {
        if (weight == 2) return BoxTrack{ cross: _.heavy, thickness: _.unit * 2.0 };
        return BoxTrack{ cross: _.light, thickness: _.unit };
    }

    fn emit(cross: BoxAxis, dir: BoxDirection, neg: u8, pos: u8, perp_low: u8, perp_high: u8, out: *ArtList) {
        const limit = _.extent;
        const inner_end = _.rail_low + _.unit;
        const inner_start = _.rail_high;
        const jb = _.joinBounds(perp_low, perp_high);
        const join_end = jb.hi;
        const join_start = jb.lo;
        const neg_solid = neg == 1 || neg == 2;
        const pos_solid = pos == 1 || pos == 2;
        if (neg_solid && neg == pos) {
            pushBoxSpan(dir, out, 0.0, limit, limit, cross.solidTrack(neg));
        } else {
            const seg_end = if (perp_low == 3 && perp_high == 3) inner_end else join_end;
            const seg_start = if (perp_low == 3 && perp_high == 3) inner_start else join_start;
            if (neg_solid) pushBoxSpan(dir, out, 0.0, seg_end, limit, cross.solidTrack(neg));
            if (pos_solid) pushBoxSpan(dir, out, seg_start, limit, limit, cross.solidTrack(pos));
        }
        if (neg != 3 && pos != 3) return;
        const rails: [2]f32 = [cross.rail_low, cross.rail_high];
        const adjs: [2]u8 = [perp_low, perp_high];
        let ri: usize = 0;
        while (ri < 2) : (ri += 1) {
            const track = BoxTrack{ cross: rails[ri], thickness: _.unit };
            const adj = adjs[ri];
            if (neg == 3 && pos == 3 && adj != 3) {
                pushBoxSpan(dir, out, 0.0, limit, limit, track);
                continue;
            }
            const seg_end = if (adj == 3) inner_end else join_end;
            const seg_start = if (adj == 3) inner_start else join_start;
            if (neg == 3) pushBoxSpan(dir, out, 0.0, seg_end, limit, track);
            if (pos == 3) pushBoxSpan(dir, out, seg_start, limit, limit, track);
        }
    }
}

/// Whole-pixel start of a `span`-wide stroke centered inside `extent`, clamped to `>= 0.0`.
fn snapStrokeStart(extent: f32, span: f32): f32 {
    const raw = (extent - span) * 0.5;
    return if (raw <= 0.0) 0.0 else @floor(raw);
}

fn pushBoxSpan(dir: BoxDirection, out: *ArtList, start: f32, raw_end: f32, limit: f32, track: BoxTrack) {
    const end = minF32(raw_end, limit);
    if (end <= start) return;
    const length = end - start;
    switch (dir) {
        .Horizontal => pushRect(out, start, track.cross, length, track.thickness, 1.0),
        .Vertical => pushRect(out, track.cross, start, track.thickness, length, 1.0),
    }
}

fn emitBoxArms(out: *ArtList, up: u8, rt: u8, dn: u8, lf: u8, cw: f32, ch: f32, t: f32) {
    const x_axis = BoxAxis.init(cw, t);
    const y_axis = BoxAxis.init(ch, t);
    x_axis.emit(y_axis, BoxDirection.Horizontal, lf, rt, up, dn, out);
    y_axis.emit(x_axis, BoxDirection.Vertical, up, dn, lf, rt, out);
}

fn emitDashH(out: *ArtList, count: u8, weight: u8, cw: f32, ch: f32, t: f32) {
    const th: f32 = if (weight == 2) (t * 2.0) else t;
    const y = snapStrokeStart(ch, th);
    const n: usize = count as usize;
    const slot: f32 = cw / (count as f32);
    const seg: f32 = slot * 0.62;
    const pad: f32 = (slot - seg) * 0.5;
    let i: usize = 0;
    while (i < n) : (i += 1) {
        const x: f32 = (i as f32) * slot + pad;
        pushRect(out, x, y, seg, th, 1.0);
    }
}

fn emitDashV(out: *ArtList, count: u8, weight: u8, cw: f32, ch: f32, t: f32) {
    const th: f32 = if (weight == 2) (t * 2.0) else t;
    const x = snapStrokeStart(cw, th);
    const n: usize = count as usize;
    const slot: f32 = ch / (count as f32);
    const seg: f32 = slot * 0.62;
    const pad: f32 = (slot - seg) * 0.5;
    let i: usize = 0;
    while (i < n) : (i += 1) {
        const y: f32 = (i as f32) * slot + pad;
        pushRect(out, x, y, th, seg, 1.0);
    }
}

fn emitBoxArt(cp: u32, cw: f32, ch: f32, t: f32, out: *ArtList) {
    if (cp == 0x2504) { emitDashH(out, 3, 1, cw, ch, t); return; }
    if (cp == 0x2505) { emitDashH(out, 3, 2, cw, ch, t); return; }
    if (cp == 0x2506) { emitDashV(out, 3, 1, cw, ch, t); return; }
    if (cp == 0x2507) { emitDashV(out, 3, 2, cw, ch, t); return; }
    if (cp == 0x2508) { emitDashH(out, 4, 1, cw, ch, t); return; }
    if (cp == 0x2509) { emitDashH(out, 4, 2, cw, ch, t); return; }
    if (cp == 0x250A) { emitDashV(out, 4, 1, cw, ch, t); return; }
    if (cp == 0x250B) { emitDashV(out, 4, 2, cw, ch, t); return; }
    if (cp == 0x254C) { emitDashH(out, 2, 1, cw, ch, t); return; }
    if (cp == 0x254D) { emitDashH(out, 2, 2, cw, ch, t); return; }
    if (cp == 0x254E) { emitDashV(out, 2, 1, cw, ch, t); return; }
    if (cp == 0x254F) { emitDashV(out, 2, 2, cw, ch, t); return; }
    const cx = if (cw < t) (cw * 0.5) else (snapStrokeStart(cw, t) + t * 0.5);
    const cy = if (ch < t) (ch * 0.5) else (snapStrokeStart(ch, t) + t * 0.5);
    if (cp == 0x256D) {
        out.push(ArtPrim.quadBezier(cx, ch, cx, cy, cw, cy, t));
        return;
    }
    if (cp == 0x256E) {
        out.push(ArtPrim.quadBezier(cx, ch, cx, cy, 0.0, cy, t));
        return;
    }
    if (cp == 0x256F) {
        out.push(ArtPrim.quadBezier(cx, 0.0, cx, cy, 0.0, cy, t));
        return;
    }
    if (cp == 0x2570) {
        out.push(ArtPrim.quadBezier(cx, 0.0, cx, cy, cw, cy, t));
        return;
    }
    if (cp == 0x2571) {
        out.push(ArtPrim.line(cw, 0.0, 0.0, ch, t));
        return;
    }
    if (cp == 0x2572) {
        out.push(ArtPrim.line(0.0, 0.0, cw, ch, t));
        return;
    }
    if (cp == 0x2573) {
        out.push(ArtPrim.line(cw, 0.0, 0.0, ch, t));
        out.push(ArtPrim.line(0.0, 0.0, cw, ch, t));
        return;
    }
    const bits: u32 = BOX_ARMS_TABLE[(cp - 0x2500) as usize] as u32;
    const up: u8 = (bits & 3) as u8;
    const rt: u8 = ((bits >> 2) & 3) as u8;
    const dn: u8 = ((bits >> 4) & 3) as u8;
    const lf: u8 = ((bits >> 6) & 3) as u8;
    emitBoxArms(out, up, rt, dn, lf, cw, ch, t);
}

// --- Block Elements, Shades, Quadrants, Braille & Powerline ---

fn emitBlockArt(cp: u32, cw: f32, ch: f32, out: *ArtList) {
    if (cp == 0x2580) {
        pushRect(out, 0.0, 0.0, cw, ch * 0.5, 1.0);
        return;
    }
    if (cp >= 0x2581 && cp <= 0x2587) {
        const n: u32 = cp - 0x2580;
        const h: f32 = ch * ((n as f32) / 8.0);
        pushRect(out, 0.0, ch - h, cw, h, 1.0);
        return;
    }
    if (cp == 0x2588) {
        pushRect(out, 0.0, 0.0, cw, ch, 1.0);
        return;
    }
    if (cp >= 0x2589 && cp <= 0x258F) {
        const n: u32 = 0x2590 - cp;
        const w: f32 = cw * ((n as f32) / 8.0);
        pushRect(out, 0.0, 0.0, w, ch, 1.0);
        return;
    }
    if (cp == 0x2590) {
        pushRect(out, cw * 0.5, 0.0, cw * 0.5, ch, 1.0);
        return;
    }
    if (cp >= 0x2591 && cp <= 0x2593) {
        const n: u32 = cp - 0x2590;
        const a: f32 = (n as f32) * 0.25;
        pushRect(out, 0.0, 0.0, cw, ch, a);
        return;
    }
    if (cp == 0x2594) {
        pushRect(out, 0.0, 0.0, cw, ch * 0.125, 1.0);
        return;
    }
    if (cp == 0x2595) {
        pushRect(out, cw * 0.875, 0.0, cw * 0.125, ch, 1.0);
        return;
    }
    if (cp >= 0x2596 && cp <= 0x259F) {
        const mask: u8 = QUAD_MASKS[(cp - 0x2596) as usize];
        const hw: f32 = cw * 0.5;
        const hh: f32 = ch * 0.5;
        if ((mask & 1) != 0) pushRect(out, 0.0, 0.0, hw, hh, 1.0);
        if ((mask & 2) != 0) pushRect(out, hw, 0.0, hw, hh, 1.0);
        if ((mask & 4) != 0) pushRect(out, 0.0, hh, hw, hh, 1.0);
        if ((mask & 8) != 0) pushRect(out, hw, hh, hw, hh, 1.0);
    }
}

fn emitBrailleArt(cp: u32, cw: f32, ch: f32, out: *ArtList) {
    const mask: u32 = cp - 0x2800;
    const sub_w: f32 = cw * 0.5;
    const sub_h: f32 = ch * 0.25;
    const base: f32 = if (sub_w < sub_h) sub_w else sub_h;
    const d: f32 = base * 0.7;
    const half: f32 = d * 0.5;
    let i: usize = 0;
    while (i < 8) : (i += 1) {
        if ((mask & ((1 as u32) << (i as u5))) != 0) {
            const col: f32 = DOT_COLS[i] as f32;
            const row: f32 = DOT_ROWS[i] as f32;
            const px: f32 = (col + 0.5) * sub_w;
            const py: f32 = (row + 0.5) * sub_h;
            pushRect(out, px - half, py - half, d, d, 1.0);
        }
    }
}

fn emitHalfCircle(out: *ArtList, cw: f32, ch: f32, faces_right: bool) {
    const cy: f32 = ch * 0.5;
    const center_x: f32 = if (faces_right) 0.0 else cw;
    const spoke_flags: u32 = TRI_SHARP_AB | TRI_SHARP_CA;
    let i: usize = 0;
    while (i < HALF_CIRCLE_SEGS) : (i += 1) {
        const c0 = HALF_CIRCLE_COS[i];
        const s0 = HALF_CIRCLE_SIN[i];
        const c1 = HALF_CIRCLE_COS[i + 1];
        const s1 = HALF_CIRCLE_SIN[i + 1];
        const x1: f32 = if (faces_right) (cw * c0) else (cw - cw * c0);
        const y1: f32 = cy + cy * s0;
        const x2: f32 = if (faces_right) (cw * c1) else (cw - cw * c1);
        const y2: f32 = cy + cy * s1;
        out.push(ArtPrim.tri(center_x, cy, x1, y1, x2, y2, spoke_flags));
    }
}

fn emitPowerlineArt(cp: u32, cw: f32, ch: f32, t: f32, out: *ArtList) {
    const cy: f32 = ch * 0.5;
    if (cp == 0xE0B0) {
        out.push(ArtPrim.tri(0.0, 0.0, 0.0, ch, cw, cy, 0));
        return;
    }
    if (cp == 0xE0B1) {
        out.push(ArtPrim.line(0.0, 0.0, cw, cy, t));
        out.push(ArtPrim.line(cw, cy, 0.0, ch, t));
        return;
    }
    if (cp == 0xE0B2) {
        out.push(ArtPrim.tri(cw, 0.0, cw, ch, 0.0, cy, 0));
        return;
    }
    if (cp == 0xE0B3) {
        out.push(ArtPrim.line(cw, 0.0, 0.0, cy, t));
        out.push(ArtPrim.line(0.0, cy, cw, ch, t));
        return;
    }
    if (cp == 0xE0B4) {
        emitHalfCircle(out, cw, ch, true);
        return;
    }
    if (cp == 0xE0B5) {
        out.push(ArtPrim.quadBezier(0.0, 0.0, cw, 0.0, cw, cy, t));
        out.push(ArtPrim.quadBezier(0.0, ch, cw, ch, cw, cy, t));
        return;
    }
    if (cp == 0xE0B6) {
        emitHalfCircle(out, cw, ch, false);
        return;
    }
    if (cp == 0xE0B7) {
        out.push(ArtPrim.quadBezier(cw, 0.0, 0.0, 0.0, 0.0, cy, t));
        out.push(ArtPrim.quadBezier(cw, ch, 0.0, ch, 0.0, cy, t));
    }
}

/// Primitives for one cell-art glyph, snapped to the cell dimensions (zero heap allocation).
/// Returns an empty list for non-art codepoints, `U+2800` (blank Braille), and non-finite or
/// non-positive dimensions.
pub fn cellArtPrims(cp: u32, cell_w: f32, cell_h: f32): ArtList {
    let out = ArtList.empty();
    if (!isPositiveFinite(cell_w)
        || !isPositiveFinite(cell_h)
        || cell_w > MAX_CELL_DIM
        || cell_h > MAX_CELL_DIM) {
        return out;
    }
    const t = cellArtLightThickness(cell_h);
    if (cp >= 0x2500 && cp <= 0x257F) {
        emitBoxArt(cp, cell_w, cell_h, t, *out);
    } else if (cp >= 0x2580 && cp <= 0x259F) {
        emitBlockArt(cp, cell_w, cell_h, *out);
    } else if (cp >= 0x2800 && cp <= 0x28FF) {
        emitBrailleArt(cp, cell_w, cell_h, *out);
    } else if (cp >= 0xE0B0 && cp <= 0xE0B7) {
        emitPowerlineArt(cp, cell_w, cell_h, t, *out);
    }
    return out;
}

// --- Text Underlines (Single, Double, Curly, Dotted, Dashed) ---

/// Appends underline primitives spanning `cols` cells into `out`.
/// `baseline_y` is the normalized baseline within the cell (`0` top, `1` bottom).
/// Single and Double emit merged rects per line; Dotted and Dashed emit per-cell segments;
/// Curly emits two continuous alternating quad Beziers per cell meeting smoothly at the baseline.
pub fn underlinePrims(
    style: UnderlineStyle, cols: u64, cell_w: f32, cell_h: f32, baseline_y: f32, out: *ManagedVec<ArtPrim>
): void ! RaiiColError {
    if (style == UnderlineStyle.None || cols == 0 || cols > MAX_UNDERLINE_COLS) return;
    if (!isPositiveFinite(cell_w)
        || !isPositiveFinite(cell_h)
        || !isPositiveFinite(baseline_y)) {
        return;
    }
    if (cell_w > MAX_CELL_DIM || cell_h > MAX_CELL_DIM) return;
    const width: f32 = (cols as f32) * cell_w;
    const y: f32 = baseline_y * cell_h;
    if (!isFiniteF32(width) || !isFiniteF32(y)) return;
    const t = cellArtLightThickness(cell_h);
    const sy = caClampUlY(y, cell_h, 0.0, t * 0.5 + 0.5);
    if (style == UnderlineStyle.Single) {
        out.push(ArtPrim.rect(0.0, caNonneg(sy - t * 0.5), width, t, 1.0))?;
        return;
    }
    if (style == UnderlineStyle.Double) {
        const dy = caClampUlY(y, cell_h, t * 1.5, t * 1.5 + 0.5);
        const lower_y: f32 = caNonneg(dy + t * 0.5);
        if (!isFiniteF32(lower_y)) return;
        out.push(ArtPrim.rect(0.0, caNonneg(dy - t * 1.5), width, t, 1.0))?;
        out.push(ArtPrim.rect(0.0, lower_y, width, t, 1.0))?;
        return;
    }
    if (style == UnderlineStyle.Dotted) {
        const total: u64 = cols * 2;
        const slot: f32 = cell_w * 0.5;
        const pad: f32 = caNonneg((slot - t) * 0.5);
        let i: u64 = 0;
        while (i < total) : (i += 1) {
            const x: f32 = (i as f32) * slot + pad;
            out.push(ArtPrim.rect(x, caNonneg(sy - t * 0.5), t, t, 1.0))?;
        }
        return;
    }
    if (style == UnderlineStyle.Dashed) {
        const seg_w: f32 = cell_w * 0.6;
        const pad: f32 = cell_w * 0.2;
        let c: u64 = 0;
        while (c < cols) : (c += 1) {
            const x: f32 = (c as f32) * cell_w + pad;
            out.push(ArtPrim.rect(x, caNonneg(sy - t * 0.5), seg_w, t, 1.0))?;
        }
        return;
    }

    // Curly underline: alternating quadratic Beziers meeting smoothly at `cy`.
    const amp: f32 = if (cell_h * 0.08 < cell_w * 0.2) (cell_h * 0.08) else (cell_w * 0.2);
    const margin: f32 = if (t * 0.5 > 0.5) (t * 0.5) else 0.5;
    const max_span = amp * 2.0;
    const cy = caClampUlY(y, cell_h, max_span, amp + margin);
    const ctrl_span = if (cy < max_span) cy else max_span;
    if (!isFiniteF32(cy + ctrl_span)) return;
    const half_slot: f32 = cell_w * 0.5;
    const total: u64 = cols * 2;
    let i: u64 = 0;
    while (i < total) : (i += 1) {
        const x0: f32 = (i as f32) * half_slot;
        const x1: f32 = x0 + half_slot;
        const ctrl_x: f32 = (x0 + x1) * 0.5;
        const dir: f32 = if ((i & 1) == 0) -1.0 else 1.0;
        const ctrl_y = caNonneg(cy + dir * ctrl_span);
        if (!isFiniteF32(ctrl_x) || !isFiniteF32(ctrl_y)) return;
        out.push(ArtPrim.quadBezier(x0, cy, ctrl_x, ctrl_y, x1, cy, t))?;
    }
}

// --- Direct GPU FrameBuffers Emission Helpers (`QuadInst`, `StrokeInst`, `TriInst`) ---

/// Emits one `ArtPrim` positioned at `(origin_x, origin_y)` directly into `@cap/ui/src/gpu`
/// `FrameBuffers` (`quads` for Rect, `strokes` for Line/Quad, `tris` for Tri).
pub fn emitArtPrimToFrame(
    fb: *FrameBuffers, prim: ArtPrim, origin_x: f32, origin_y: f32, ink: Color, clip_rect: Rect,
    clip_ix: u32, band: u32, overlay: bool
): void ! RaiiColError {
    switch (prim) {
        .Rect r => {
            if (!(r.w > 0.0 && r.h > 0.0)) return;
            const a = clamp01(r.alpha);
            if (!(a > 0.0)) return;
            const q_flags = quadFlagsForBand(band, overlay);
            let inst = quad(
                Rect.init(origin_x + r.x, origin_y + r.y, r.w, r.h),
                clip_rect,
                QUAD_RECT,
                q_flags,
                0.0,
                0.0,
                ink.scaleAlpha(a),
                Color.clear(),
                0.0,
                0.0,
                0.0,
                1.0,
            );
            if (clip_ix != NO_CLIP) inst = inst.withClipIx(clip_ix);
            fb.quads.push(inst)?;
        },
        .Line l => {
            const x0 = origin_x + l.x0;
            const y0 = origin_y + l.y0;
            const x1 = origin_x + l.x1;
            const y1 = origin_y + l.y1;
            const dx = x1 - x0;
            const dy = y1 - y0;
            const seg_len = @sqrt(dx * dx + dy * dy);
            if (!isFiniteF32(seg_len) || !(seg_len > 0.0)) return;
            const half_w = maxF32(0.5, l.thickness * 0.5);
            const st = strokeInst(
                x0, y0, (x0 + x1) * 0.5, (y0 + y1) * 0.5, x1, y1,
                half_w, seg_len, 0.0, 1.0, 0.0, 0.0, 0,
                STROKE_LINE, 0, ink, 1.0, clip_ix,
            ).withBand(band);
            fb.strokes.push(st)?;
        },
        .Quad q => {
            const p0 = Pt.init(origin_x + q.x0, origin_y + q.y0);
            const ctrl = Pt.init(origin_x + q.cx, origin_y + q.cy);
            const p1 = Pt.init(origin_x + q.x1, origin_y + q.y1);
            const curve_len = quadLen(p0, ctrl, p1);
            if (!isFiniteF32(curve_len) || !(curve_len > 0.0)) return;
            const half_w = maxF32(0.5, q.thickness * 0.5);
            const st = strokeInst(
                p0.x, p0.y, ctrl.x, ctrl.y, p1.x, p1.y,
                half_w, curve_len, 0.0, 1.0, 0.0, 0.0, 0,
                STROKE_BEZIER, CAP_ROUND, ink, 1.0, clip_ix,
            ).withBand(band);
            fb.strokes.push(st)?;
        },
        .Tri t => {
            const tri = triSolid(
                origin_x + t.x0, origin_y + t.y0,
                origin_x + t.x1, origin_y + t.y1,
                origin_x + t.x2, origin_y + t.y2,
                ink, 1.0, clip_ix, t.flags,
            ).withBand(band);
            fb.tris.push(tri)?;
        },
    }
}

/// Emits all primitives in an `ArtList` into `FrameBuffers`.
pub fn emitArtListToFrame(
    fb: *FrameBuffers, list: ArtList, origin_x: f32, origin_y: f32, ink: Color, clip_rect: Rect,
    clip_ix: u32, band: u32, overlay: bool
): void ! RaiiColError {
    const n = list.length();
    let i: usize = 0;
    while (i < n) : (i += 1) {
        if (prim := list.get(i)) {
            emitArtPrimToFrame(fb, prim, origin_x, origin_y, ink, clip_rect, clip_ix, band, overlay)?;
        }
    }
}
