// Origin: Ported from _ref/blood/pkg/ui/canvas.blood (MIT, anomalyco/blood, commit 302a713fa5f2)
// 2D Vector Canvas over GPU `StrokeInst` & `TriInst`: stack-resident `CanvasCtx` (zero-alloc
// line, quadratic/cubic Bezier with De Casteljau quadratic lowering, arc, ring, pulse, Gouraud
// triangle, time-varying `CanvasDrift`, `CanvasTime`), plus Strict-RAII `PathBuilder` (move/line/
// quad/cubic/arc/rect/roundedRect/circle/polyline, flattening, convex fan & `cap:gfx.triangulate`
// ear-clip fills, and miter/bevel/round-joined stroked polylines).

import std from "std";
import { ManagedVec, RaiiColError } from "cap:col";
import { CubicBezier, Point2D, QuadBezier, TriangleIdx, Vec2, isConvex, signedArea, triangulate } from "cap:gfx";
import {
    CAP_DASH, CAP_ROUND, Color, FrameBuffers, NO_CLIP, PAINT_HALF_MAX, QUAD_OVERLAY, Rect,
    STROKE_ARC, STROKE_BEZIER, STROKE_LINE, STROKE_OVERLAY, StrokeInst, TriInst, absF32, clamp01,
    emptyClip, finiteRect, isFiniteF32, maxF32, minF32, nonnegF32, strokeInst, strokeZero,
    triInst, triSolid, triZero,
} from "./gpu/abi.cp";
import {
    BreatheSpec, CanvasDrift, CanvasRec, scaleHalf4, strokeBounds, strokeClipIx, strokeInClip,
    strokeIsOverlay, strokeScaleAlpha, strokeShifted, strokeStyled, triInClip, triIsOverlay,
    triShifted,
} from "./gpu/paint.cp";

export {
    STROKE_OVERLAY, CAP_ROUND, CAP_DASH, CanvasRec, CanvasDrift, BreatheSpec,
    strokeClipIx, strokeIsOverlay, strokeScaleAlpha, strokeStyled, strokeBounds, strokeInClip,
    strokeShifted, triIsOverlay, triShifted, triInClip,
};

const META_KIND: usize = 3;
const TAU_F64: f64 = 6.283185307179586;
const TAU_F32: f32 = 6.283185307179586;
const PI_F32: f32 = 3.141592653589793;
const TIME_NS_PER_SEC_F64: f64 = 1_000_000_000.0;
const TIME_NS_PER_MS_F64: f64 = 1_000_000.0;
const TIME_CYCLE_MAX_F32: f32 = 0.99999994;

pub const CTX_STROKES: usize = 256;
pub const CTX_TRIS: usize = 128;

// --- Point, Stroke Style & Monotonic Time ---

pub struct Pt {
    x: f32 = 0.0, y: f32 = 0.0,

    static fn init(x: f32, y: f32): Pt { return Pt{ x: x, y: y }; }
    static fn mid(a: Pt, b: Pt): Pt { return Pt{ x: (a.x + b.x) * 0.5, y: (a.y + b.y) * 0.5 }; }
    static fn dist(a: Pt, b: Pt): f32 { const dx = a.x - b.x; const dy = a.y - b.y; return std.math.sqrt(dx * dx + dy * dy); }
    fn eql(other: Pt): bool { return _.x == other.x && _.y == other.y; }
    fn isFinite(): bool { return isFiniteF32(_.x) && isFiniteF32(_.y); }
    fn toPoint2D(): Point2D { return Point2D{ x: _.x as f64, y: _.y as f64 }; }
    fn toVec2(): Vec2 { return Vec2{ x: _.x as f64, y: _.y as f64 }; }
    fn translate(dx: f32, dy: f32): Pt { return Pt{ x: _.x + dx, y: _.y + dy }; }
    fn scale(center: Pt, sx: f32, sy: f32): Pt { return Pt{ x: center.x + (_.x - center.x) * sx, y: center.y + (_.y - center.y) * sy }; }

    fn rotate(center: Pt, rad: f32): Pt {
        const dx = _.x - center.x; const dy = _.y - center.y;
        const c = std.math.cos(rad); const s = std.math.sin(rad);
        return Pt{ x: center.x + dx * c - dy * s, y: center.y + dx * s + dy * c };
    }
}

pub struct CanvasStrokeStyle {
    width: f32 = 1.0, ink: Color = Color{}, s0: f32 = 0.0, s1: f32 = 1.0,
    tail_feather_px: f32 = 0.0, dash_period: f32 = 0.0, dash_duty: f32 = 1.0,
    caps: u32 = 0, drift: CanvasDrift = CanvasDrift.Still,

    static fn plain(ink: Color): CanvasStrokeStyle { return CanvasStrokeStyle{ ink: ink }; }
    static fn widthInk(width: f32, ink: Color): CanvasStrokeStyle { return CanvasStrokeStyle{ width: width, ink: ink }; }
    fn sliced(s0: f32, s1: f32): CanvasStrokeStyle {
        return CanvasStrokeStyle{
            width: _.width, ink: _.ink, s0: s0, s1: s1, tail_feather_px: _.tail_feather_px,
            dash_period: _.dash_period, dash_duty: _.dash_duty, caps: _.caps, drift: _.drift,
        };
    }
    fn withCaps(caps: u32): CanvasStrokeStyle {
        return CanvasStrokeStyle{
            width: _.width, ink: _.ink, s0: _.s0, s1: _.s1, tail_feather_px: _.tail_feather_px,
            dash_period: _.dash_period, dash_duty: _.dash_duty, caps: caps, drift: _.drift,
        };
    }
    fn withDrift(drift: CanvasDrift): CanvasStrokeStyle {
        return CanvasStrokeStyle{
            width: _.width, ink: _.ink, s0: _.s0, s1: _.s1, tail_feather_px: _.tail_feather_px,
            dash_period: _.dash_period, dash_duty: _.dash_duty, caps: _.caps, drift: drift,
        };
    }
    fn withDash(period: f32, duty: f32): CanvasStrokeStyle {
        return CanvasStrokeStyle{
            width: _.width, ink: _.ink, s0: _.s0, s1: _.s1, tail_feather_px: _.tail_feather_px,
            dash_period: period, dash_duty: duty, caps: _.caps | CAP_DASH, drift: _.drift,
        };
    }
}

pub struct CanvasTime {
    ns: u64 = 0,

    static fn fromNs(ns: u64): CanvasTime { return CanvasTime{ ns: ns }; }
    fn seconds(): f64 { return (_.ns as f64) / TIME_NS_PER_SEC_F64; }
    fn millis(): f64 { return (_.ns as f64) / TIME_NS_PER_MS_F64; }
    fn cycleNs(period_ns: u64): f32 {
        if (period_ns == 0) return 0.0;
        const v: f32 = @floatCast(((_.ns % period_ns) as f64) / (period_ns as f64));
        return if (v >= 1.0) TIME_CYCLE_MAX_F32 else v;
    }
    fn cycleMs(period_ms: u64): f32 { return if (period_ms == 0) 0.0 else _.cycleNs(period_ms *| 1_000_000); }
}

// --- Sanitizers, Arc Length & GPU Transform Helpers ---

@inline fn dutyQ8(duty: f32): u32 { return (clamp01(duty) * 255.0 + 0.5) as u32; }
@inline fn halfNonneg(v: f32): f32 { const n = nonnegF32(v); return if (n > PAINT_HALF_MAX) PAINT_HALF_MAX else n; }

fn inkFiniteHalf(ink: Color, alpha_mul: f32): bool {
    if (!isFiniteF32(ink.r) || !isFiniteF32(ink.g) || !isFiniteF32(ink.b) || !isFiniteF32(ink.a)) return false;
    const a = ink.a * alpha_mul;
    return a > 0.0 && a <= PAINT_HALF_MAX && absF32(ink.r * a) <= PAINT_HALF_MAX
        && absF32(ink.g * a) <= PAINT_HALF_MAX && absF32(ink.b * a) <= PAINT_HALF_MAX;
}

pub fn quadLen(p0: Pt, ctrl: Pt, p1: Pt): f32 {
    let total: f32 = 0.0;
    let prev = p0;
    let i: u32 = 1;
    while (i <= 8) : (i += 1) {
        const t: f32 = (i as f32) / 8.0; const u: f32 = 1.0 - t;
        const at = Pt{ x: u * u * p0.x + 2.0 * u * t * ctrl.x + t * t * p1.x, y: u * u * p0.y + 2.0 * u * t * ctrl.y + t * t * p1.y };
        total += Pt.dist(prev, at);
        prev = at;
    }
    return total;
}

pub fn triScaleAlpha(t: TriInst, alpha: f32): TriInst {
    const k = clamp01(alpha);
    if (k >= 1.0) return t;
    return TriInst{ a: t.a, b: t.b, c: t.c, ink_a: scaleHalf4(t.ink_a, k), ink_b: scaleHalf4(t.ink_b, k), ink_c: scaleHalf4(t.ink_c, k), meta: t.meta };
}

pub fn triStyled(t: TriInst, clip_ix: u32, alpha: f32, overlay: bool): TriInst {
    const next_flags: u32 = if (overlay) (t.meta[1] | QUAD_OVERLAY) else t.meta[1];
    const next_meta: [4]u32 = if (clip_ix == t.meta[0] && next_flags == t.meta[1]) t.meta else [clip_ix, next_flags, t.meta[2], t.meta[3]];
    return triScaleAlpha(TriInst{ a: t.a, b: t.b, c: t.c, ink_a: t.ink_a, ink_b: t.ink_b, ink_c: t.ink_c, meta: next_meta }, alpha);
}

fn cyclePhase(t_ns: u64, period_ns: u64): f32 {
    return if (period_ns == 0) 0.0 else ((t_ns % period_ns) as f32) / (period_ns as f32);
}

fn withWindow(st: StrokeInst, s0: f32, s1: f32): StrokeInst {
    return StrokeInst{ ctrl: st.ctrl, end_w: st.end_w, arc: [@floatCast(s0), @floatCast(s1), st.arc[2], st.arc[3]], ink: st.ink, meta: st.meta };
}

pub fn drifted(st: StrokeInst, d: CanvasDrift, t_ns: u64): StrokeInst {
    const s0: f32 = @floatCast(st.arc[0]); const s1: f32 = @floatCast(st.arc[1]);
    switch (d) {
        .Still => return st,
        .Slide period_ns => {
            const w = nonnegF32(s1 - s0);
            const at = cyclePhase(t_ns, period_ns) * (1.0 + w) - w;
            return withWindow(st, clamp01(at), clamp01(at + w));
        },
        .Fill period_ns => return withWindow(st, s0, s0 + (s1 - s0) * cyclePhase(t_ns, period_ns)),
        .Spin rad_per_s => {
            const speed = absF32(rad_per_s);
            if (st.meta[META_KIND] != STROKE_ARC || !isFiniteF32(speed) || !(speed > 1.0e-9)) return st;
            const speed_d: f64 = speed as f64;
            const turn_d: f64 = (TAU_F64 / speed_d) * TIME_NS_PER_SEC_F64;
            let turned: f32 = 0.0;
            if (turn_d >= 1.0 && turn_d < 1.8e19) {
                turned = @floatCast(((t_ns % (turn_d as u64)) as f64) / turn_d * TAU_F64);
            } else {
                const turns: f64 = ((t_ns as f64) * 1.0e-9) * (speed_d / TAU_F64);
                turned = @floatCast((turns - @floor(turns)) * TAU_F64);
            }
            const by: f32 = if (rad_per_s < 0.0) -turned else turned;
            return StrokeInst{ ctrl: [st.ctrl[0], st.ctrl[1], st.ctrl[2] + by, st.ctrl[3] + by], end_w: st.end_w, arc: st.arc, ink: st.ink, meta: st.meta };
        },
        .Breathe spec => {
            const lo = clamp01(spec.low);
            const wave: f32 = 0.5 + 0.5 * std.math.cos(cyclePhase(t_ns, spec.period_ns) * TAU_F32);
            return strokeScaleAlpha(st, lo + (1.0 - lo) * wave);
        },
    }
}

pub fn scaleStroke(st: StrokeInst, kx: f32, ky: f32): StrokeInst {
    const is_arc = st.meta[META_KIND] == STROKE_ARC;
    const mx: f32 = if (is_arc) 1.0 else kx; const my: f32 = if (is_arc) 1.0 else ky; const ey: f32 = if (is_arc) kx else ky;
    const dash_f: f32 = @floatCast(st.arc[3]);
    return StrokeInst{
        ctrl: [st.ctrl[0] * kx, st.ctrl[1] * ky, st.ctrl[2] * mx, st.ctrl[3] * my],
        end_w: [st.end_w[0] * kx, st.end_w[1] * ey, st.end_w[2] * kx, st.end_w[3] * kx],
        arc: [st.arc[0], st.arc[1], st.arc[2], @floatCast(halfNonneg(dash_f * kx))],
        ink: st.ink, meta: st.meta,
    };
}

pub fn scaleTri(t: TriInst, kx: f32, ky: f32): TriInst {
    if (kx == 1.0 && ky == 1.0) return t;
    return TriInst{ a: [t.a[0] * kx, t.a[1] * ky], b: [t.b[0] * kx, t.b[1] * ky], c: [t.c[0] * kx, t.c[1] * ky], ink_a: t.ink_a, ink_b: t.ink_b, ink_c: t.ink_c, meta: t.meta };
}

// --- Stack-Resident Paint Context (`CanvasCtx`) ---

pub struct CanvasCtx {
    bounds: Rect = Rect{}, t_ns: u64 = 0, clip: Rect = Rect{},
    clips: [256]Rect = [Rect{}; 256], alpha: f32 = 1.0, overlay: bool = false,
    strokes: [256]StrokeInst = [strokeZero(); 256], drifts: [256]CanvasDrift = [CanvasDrift.Still; 256],
    n: usize = 0, dropped: usize = 0,
    tris: [128]TriInst = [triZero(); 128], tri_clips: [128]Rect = [Rect{}; 128], tri_n: usize = 0,

    static fn init(bounds: Rect, t_ns: u64): CanvasCtx { return CanvasCtx{ bounds: bounds, t_ns: t_ns }; }
    fn len(): usize { return _.n; }
    fn triLen(): usize { return _.tri_n; }
    fn droppedCount(): usize { return _.dropped; }
    fn strokeAt(idx: usize): StrokeInst { return _.strokes[idx]; }
    fn triAt(idx: usize): TriInst { return _.tris[idx]; }
    fn driftAt(idx: usize): CanvasDrift { return _.drifts[idx]; }
    fn clipAt(idx: usize): Rect { return _.clips[idx]; }
    fn triClipAt(idx: usize): Rect { return _.tri_clips[idx]; }

    fn begin(*_) { _.clip = Rect.zero(); _.alpha = 1.0; _.overlay = false; _.n = 0; _.dropped = 0; _.tri_n = 0; }
    fn setClip(*_, clip: Rect) { _.clip = if (finiteRect(clip) && clip.w > 0.0 && clip.h > 0.0) clip else emptyClip(); }
    fn clearClip(*_) { _.clip = Rect.zero(); }
    fn setAlpha(*_, alpha: f32) { _.alpha = clamp01(alpha); }
    fn setOverlay(*_, overlay: bool) { _.overlay = overlay; }

    fn putStroke(*_, p0: Pt, ctrl: Pt, p1: Pt, len_pt: f32, kind: u32, st: CanvasStrokeStyle) {
        const alpha_mul = clamp01(_.alpha);
        if (alpha_mul <= 0.0 || !inkFiniteHalf(st.ink, alpha_mul)) return;
        if (!p0.isFinite() || !ctrl.isFinite() || !p1.isFinite() || !isFiniteF32(st.s0) || !isFiniteF32(st.s1)) return;
        const caps: u32 = st.caps | (if (_.overlay) STROKE_OVERLAY else 0);
        const inst = strokeInst(
            p0.x, p0.y, ctrl.x, ctrl.y, p1.x, p1.y, nonnegF32(st.width) * 0.5, nonnegF32(len_pt),
            clamp01(st.s0), clamp01(st.s1), halfNonneg(st.tail_feather_px), halfNonneg(st.dash_period),
            dutyQ8(st.dash_duty), kind, caps, st.ink, alpha_mul, NO_CLIP,
        );
        if (!strokeInClip(inst, 0.0, 0.0, _.clip)) return;
        if (_.n >= CTX_STROKES) { _.dropped += 1; } else {
            _.strokes[_.n] = inst; _.clips[_.n] = _.clip; _.drifts[_.n] = st.drift; _.n += 1;
        }
    }

    fn putFiniteQuad(*_, p0: Pt, ctrl: Pt, p1: Pt, len_pt: f32, st: CanvasStrokeStyle) {
        if (p0.isFinite() && ctrl.isFinite() && p1.isFinite()) _.putStroke(p0, ctrl, p1, len_pt, STROKE_BEZIER, st);
    }

    fn tri(*_, a: Pt, b: Pt, p: Pt, ink_a: Color, ink_b: Color, ink_c: Color, flags: u32) {
        const alpha_mul = clamp01(_.alpha);
        if (alpha_mul <= 0.0) return;
        const inst = triInst(a.x, a.y, b.x, b.y, p.x, p.y, ink_a, ink_b, ink_c, alpha_mul, NO_CLIP, flags | (if (_.overlay) QUAD_OVERLAY else 0));
        if (!triInClip(inst, 0.0, 0.0, _.clip)) return;
        if (_.tri_n >= CTX_TRIS) { _.dropped += 1; return; }
        _.tris[_.tri_n] = inst; _.tri_clips[_.tri_n] = _.clip; _.tri_n += 1;
    }

    fn triSolid(*_, a: Pt, b: Pt, p: Pt, ink: Color, flags: u32) { _.tri(a, b, p, ink, ink, ink, flags); }
    fn line(*_, a: Pt, b: Pt, st: CanvasStrokeStyle) { _.putStroke(a, Pt.mid(a, b), b, Pt.dist(a, b), STROKE_LINE, st); }
    fn quadBezier(*_, p0: Pt, ctrl: Pt, p1: Pt, st: CanvasStrokeStyle) { _.putStroke(p0, ctrl, p1, quadLen(p0, ctrl, p1), STROKE_BEZIER, st); }

    /// Lowers a cubic Bezier into 1, 2, 4, 8, or 16 C1-continuous quadratic `STROKE_BEZIER` segments.
    fn cubicBezier(*_, p0: Pt, c1: Pt, c2: Pt, p1: Pt, st: CanvasStrokeStyle) {
        const alpha_mul = clamp01(_.alpha);
        if (alpha_mul <= 0.0 || !inkFiniteHalf(st.ink, alpha_mul)) return;
        if (!p0.isFinite() || !c1.isFinite() || !c2.isFinite() || !p1.isFinite()) return;
        const trim_s0 = clamp01(st.s0); const trim_s1 = clamp01(st.s1);
        if (!(trim_s1 > trim_s0)) return;
        const safe_st = CanvasStrokeStyle{
            width: st.width, ink: st.ink, s0: st.s0, s1: st.s1,
            tail_feather_px: halfNonneg(st.tail_feather_px), dash_period: halfNonneg(st.dash_period),
            dash_duty: st.dash_duty, caps: st.caps, drift: st.drift,
        };
        const full = trim_s0 == 0.0 && trim_s1 == 1.0;

        const ex: f32 = p1.x - 3.0 * c2.x + 3.0 * c1.x - p0.x;
        const ey: f32 = p1.y - 3.0 * c2.y + 3.0 * c1.y - p0.y;
        const err: f32 = std.math.sqrt(ex * ex + ey * ey);
        if (!isFiniteF32(err)) {
            const ctrl = Pt{ x: @floatCast(((c1.x as f64) + (c2.x as f64)) * 0.5), y: @floatCast(((c1.y as f64) + (c2.y as f64)) * 0.5) };
            _.putFiniteQuad(p0, ctrl, p1, quadLen(p0, ctrl, p1), safe_st.sliced(trim_s0, trim_s1));
            return;
        }
        if (err <= 5.0) {
            const ctrl = Pt{ x: (3.0 * (c1.x + c2.x) - (p0.x + p1.x)) * 0.25, y: (3.0 * (c1.y + c2.y) - (p0.y + p1.y)) * 0.25 };
            _.putFiniteQuad(p0, ctrl, p1, quadLen(p0, ctrl, p1), safe_st.sliced(trim_s0, trim_s1));
            return;
        }
        const pairs: usize = if (err <= 13.5) 1 else if (err <= 108.0) 2 else if (err <= 864.0) 4 else 8;
        let cp0: [8]Pt = [Pt{}; 8]; let cc1: [8]Pt = [Pt{}; 8]; let cc2: [8]Pt = [Pt{}; 8]; let cp1: [8]Pt = [Pt{}; 8];
        cp0[0] = p0; cc1[0] = c1; cc2[0] = c2; cp1[0] = p1;
        let cur: usize = 1;
        while (cur < pairs) {
            let i: usize = cur;
            while (i > 0) {
                i -= 1;
                const a = cp0[i]; const b = cc1[i]; const d = cc2[i]; const e = cp1[i];
                const ab = Pt.mid(a, b); const bc = Pt.mid(b, d); const cd = Pt.mid(d, e);
                const abc = Pt.mid(ab, bc); const bcd = Pt.mid(bc, cd); const mid = Pt.mid(abc, bcd);
                const dst = i * 2;
                cp0[dst] = a; cc1[dst] = ab; cc2[dst] = abc; cp1[dst] = mid;
                cp0[dst + 1] = mid; cc1[dst + 1] = bcd; cc2[dst + 1] = cd; cp1[dst + 1] = e;
            }
            cur *= 2;
        }
        const count: usize = pairs * 2;
        let q0: [16]Pt = [Pt{}; 16]; let qc: [16]Pt = [Pt{}; 16]; let q1: [16]Pt = [Pt{}; 16]; let lens: [16]f32 = [0.0; 16];
        let total: f32 = 0.0;
        let pi: usize = 0;
        while (pi < pairs) : (pi += 1) {
            const a = cp0[pi]; const b = cc1[pi]; const d = cc2[pi]; const e = cp1[pi];
            const ql = Pt{ x: (a.x + 3.0 * b.x) * 0.25, y: (a.y + 3.0 * b.y) * 0.25 };
            const qr = Pt{ x: (3.0 * d.x + e.x) * 0.25, y: (3.0 * d.y + e.y) * 0.25 };
            const mid = Pt.mid(ql, qr);
            const k = pi * 2;
            q0[k] = a; qc[k] = ql; q1[k] = mid; lens[k] = quadLen(a, ql, mid); total += lens[k];
            q0[k + 1] = mid; qc[k + 1] = qr; q1[k + 1] = e; lens[k + 1] = quadLen(mid, qr, e); total += lens[k + 1];
        }
        if (full || !(total > 0.0) || !isFiniteF32(total)) {
            const seg_st = safe_st.sliced(0.0, 1.0);
            let i: usize = 0;
            while (i < count) : (i += 1) { _.putFiniteQuad(q0[i], qc[i], q1[i], lens[i], seg_st); }
            return;
        }
        let acc: f32 = 0.0;
        let i: usize = 0;
        while (i < count) : (i += 1) {
            const seg_len = lens[i]; const next_acc = acc + seg_len;
            const seg0 = acc / total; const seg1: f32 = if (i + 1 == count) 1.0 else (next_acc / total);
            acc = next_acc;
            if (!(seg_len > 0.0) || seg1 <= trim_s0 || seg0 >= trim_s1) continue;
            const lo = maxF32(trim_s0, seg0); const hi = minF32(trim_s1, seg1); const span = seg1 - seg0;
            if (!(span > 0.0)) continue;
            const ls0: f32 = if (lo <= seg0) 0.0 else clamp01((lo - seg0) / span);
            const ls1: f32 = if (hi >= seg1) 1.0 else clamp01((hi - seg0) / span);
            if (ls1 > ls0) _.putFiniteQuad(q0[i], qc[i], q1[i], seg_len, safe_st.sliced(ls0, ls1));
        }
    }

    fn pulse(*_, p0: Pt, ctrl: Pt, p1: Pt, s0: f32, s1: f32, feather_px: f32, st: CanvasStrokeStyle) {
        const lit = CanvasStrokeStyle{
            width: st.width, ink: st.ink, s0: s0, s1: s1, tail_feather_px: feather_px,
            dash_period: st.dash_period, dash_duty: st.dash_duty, caps: st.caps, drift: st.drift,
        };
        _.putStroke(p0, ctrl, p1, quadLen(p0, ctrl, p1), STROKE_BEZIER, lit);
    }

    fn arc(*_, center: Pt, radius: f32, a0_rad: f32, a1_rad: f32, st: CanvasStrokeStyle) {
        if (!isFiniteF32(a0_rad) || !isFiniteF32(a1_rad)) return;
        const span = absF32(a1_rad - a0_rad);
        if (!isFiniteF32(span) || !(span > 0.0)) return;
        const r = nonnegF32(radius);
        _.putStroke(center, Pt.init(a0_rad, a1_rad), Pt.init(r, 0.0), r * span, STROKE_ARC, st);
    }

    fn ring(*_, center: Pt, radius: f32, a0_rad: f32, a1_rad: f32, level: f32, st: CanvasStrokeStyle) {
        _.arc(center, radius, a0_rad, a1_rad, st.sliced(0.0, clamp01(level)));
    }

    fn flushToFrameBuffers(ox: f32, oy: f32, t_ns: u64, clip_ix: u32, fb: *FrameBuffers): void ! RaiiColError {
        let i: usize = 0;
        while (i < _.n) : (i += 1) {
            fb.strokes.push(strokeStyled(strokeShifted(drifted(_.strokes[i], _.drifts[i], t_ns), ox, oy), clip_ix, 1.0, false))?;
        }
        let ti: usize = 0;
        while (ti < _.tri_n) : (ti += 1) {
            fb.tris.push(triStyled(triShifted(_.tris[ti], ox, oy), clip_ix, 1.0, false))?;
        }
    }
}

// --- 2D Vector PathBuilder (Flattening, Triangulation via `cap:gfx`, Joins & Caps) ---

pub enum LineCap: u8 { Butt = 0, Round = 1, Square = 2 }
pub enum LineJoin: u8 { Miter = 0, Bevel = 1, Round = 2 }
pub enum PathCmdKind: u8 { MoveTo = 0, LineTo = 1, QuadTo = 2, CubicTo = 3, Close = 4 }
pub struct PathCmd { kind: PathCmdKind = PathCmdKind.MoveTo, p0: Pt = Pt{}, p1: Pt = Pt{}, p2: Pt = Pt{} }

pub struct PolyStrokeOpts {
    width: f32 = 1.0, join: LineJoin = LineJoin.Miter, cap: LineCap = LineCap.Butt,
    miter_limit: f32 = 4.0, tolerance: f32 = 0.5, color: Color = Color{},
    alpha_mul: f32 = 1.0, clip_ix: u32 = NO_CLIP, flags: u32 = 0,
}

pub struct PathBuilder {
    cmds: ManagedVec<PathCmd>, cur: Pt = Pt{}, start: Pt = Pt{}, has_cur: bool = false,

    static fn init(alloc: std.mem.Allocator): PathBuilder { return PathBuilder{ cmds: ManagedVec<PathCmd>.init(alloc) }; }
    fn clear(*_) { _.cmds.clearRetainingCapacity(); _.cur = Pt{}; _.start = Pt{}; _.has_cur = false; }
    fn cmdCount(): usize { return _.cmds.len; }

    fn moveTo(*_, x: f32, y: f32): void ! RaiiColError {
        const p = Pt.init(x, y);
        _.cmds.push(PathCmd{ kind: PathCmdKind.MoveTo, p0: p })?;
        _.cur = p; _.start = p; _.has_cur = true;
    }

    fn lineTo(*_, x: f32, y: f32): void ! RaiiColError {
        if (!_.has_cur) { _.moveTo(x, y)?; return; }
        const p = Pt.init(x, y);
        _.cmds.push(PathCmd{ kind: PathCmdKind.LineTo, p0: p })?;
        _.cur = p;
    }

    fn quadTo(*_, cx: f32, cy: f32, x: f32, y: f32): void ! RaiiColError {
        if (!_.has_cur) _.moveTo(cx, cy)?;
        const p = Pt.init(x, y);
        _.cmds.push(PathCmd{ kind: PathCmdKind.QuadTo, p0: Pt.init(cx, cy), p1: p })?;
        _.cur = p;
    }

    fn cubicTo(*_, c1x: f32, c1y: f32, c2x: f32, c2y: f32, x: f32, y: f32): void ! RaiiColError {
        if (!_.has_cur) _.moveTo(c1x, c1y)?;
        const p = Pt.init(x, y);
        _.cmds.push(PathCmd{ kind: PathCmdKind.CubicTo, p0: Pt.init(c1x, c1y), p1: Pt.init(c2x, c2y), p2: p })?;
        _.cur = p;
    }

    fn close(*_): void ! RaiiColError {
        if (!_.has_cur) return;
        _.cmds.push(PathCmd{ kind: PathCmdKind.Close })?;
        _.cur = _.start;
    }

    fn arc(*_, cx: f32, cy: f32, radius: f32, a0_rad: f32, a1_rad: f32): void ! RaiiColError {
        const r = nonnegF32(radius);
        const total = a1_rad - a0_rad;
        if (!(r > 0.0) || !isFiniteF32(total) || absF32(total) <= 1.0e-6) return;
        let segs_f: f32 = @ceil(absF32(total) / (PI_F32 * 0.5));
        if (segs_f < 1.0) segs_f = 1.0 else if (segs_f > 32.0) segs_f = 32.0;
        const segs: usize = segs_f as usize;
        const step: f32 = total / (segs as f32);
        const k: f32 = (4.0 / 3.0) * std.math.tan(step * 0.25);
        const sx = cx + r * std.math.cos(a0_rad); const sy = cy + r * std.math.sin(a0_rad);
        if (!_.has_cur) _.moveTo(sx, sy)? else _.lineTo(sx, sy)?;
        let i: usize = 0;
        while (i < segs) : (i += 1) {
            const t0 = a0_rad + step * (i as f32); const t1 = t0 + step;
            const c0 = std.math.cos(t0); const s0 = std.math.sin(t0);
            const c1 = std.math.cos(t1); const s1 = std.math.sin(t1);
            const x0 = cx + r * c0; const y0 = cy + r * s0;
            const x1 = cx + r * c1; const y1 = cy + r * s1;
            _.cubicTo(x0 - k * r * s0, y0 + k * r * c0, x1 + k * r * s1, y1 - k * r * c1, x1, y1)?;
        }
    }

    fn rect(*_, x: f32, y: f32, w: f32, h: f32): void ! RaiiColError {
        if (!(w > 0.0 && h > 0.0)) return;
        _.moveTo(x, y)?; _.lineTo(x + w, y)?; _.lineTo(x + w, y + h)?; _.lineTo(x, y + h)?; _.close()?;
    }

    fn roundedRect(*_, x: f32, y: f32, w: f32, h: f32, radius: f32): void ! RaiiColError {
        if (!(w > 0.0 && h > 0.0)) return;
        const r = minF32(nonnegF32(radius), minF32(w * 0.5, h * 0.5));
        if (!(r > 1.0e-4)) { _.rect(x, y, w, h)?; return; }
        const k: f32 = 0.55228475 * r;
        _.moveTo(x + r, y)?; _.lineTo(x + w - r, y)?;
        _.cubicTo(x + w - r + k, y, x + w, y + r - k, x + w, y + r)?; _.lineTo(x + w, y + h - r)?;
        _.cubicTo(x + w, y + h - r + k, x + w - r + k, y + h, x + w - r, y + h)?; _.lineTo(x + r, y + h)?;
        _.cubicTo(x + r - k, y + h, x, y + h - r + k, x, y + h - r)?; _.lineTo(x, y + r)?;
        _.cubicTo(x, y + r - k, x + r - k, y, x + r, y)?; _.close()?;
    }

    fn circle(*_, cx: f32, cy: f32, radius: f32): void ! RaiiColError {
        const r = nonnegF32(radius);
        if (!(r > 0.0)) return;
        const k: f32 = 0.55228475 * r;
        _.moveTo(cx + r, cy)?;
        _.cubicTo(cx + r, cy + k, cx + k, cy + r, cx, cy + r)?;
        _.cubicTo(cx - k, cy + r, cx - r, cy + k, cx - r, cy)?;
        _.cubicTo(cx - r, cy - k, cx - k, cy - r, cx, cy - r)?;
        _.cubicTo(cx + k, cy - r, cx + r, cy - k, cx + r, cy)?;
        _.close()?;
    }

    fn polyline(*_, pts: []const Pt, closed: bool): void ! RaiiColError {
        if (pts.len == 0) return;
        _.moveTo(pts[0].x, pts[0].y)?;
        let i: usize = 1;
        while (i < pts.len) : (i += 1) { _.lineTo(pts[i].x, pts[i].y)?; }
        if (closed) _.close()?;
    }

    fn strokeToCtx(canvas: *CanvasCtx, st: CanvasStrokeStyle) {
        let cur = Pt{}; let start = Pt{}; let has = false;
        let i: usize = 0;
        while (i < _.cmds.len) : (i += 1) {
            const cmd = _.cmds.buf[i];
            switch (cmd.kind) {
                .MoveTo => { cur = cmd.p0; start = cmd.p0; has = true; },
                .LineTo => { if (has) canvas.line(cur, cmd.p0, st); cur = cmd.p0; },
                .QuadTo => { if (has) canvas.quadBezier(cur, cmd.p0, cmd.p1, st); cur = cmd.p1; },
                .CubicTo => { if (has) canvas.cubicBezier(cur, cmd.p0, cmd.p1, cmd.p2, st); cur = cmd.p2; },
                .Close => { if (has && !cur.eql(start)) canvas.line(cur, start, st); cur = start; },
            }
        }
    }

    fn flattenSubpath(cmd_start: usize, tolerance: f32, out_pts: *ManagedVec<Pt>, next_cmd: *usize): bool ! RaiiColError {
        out_pts.clearRetainingCapacity();
        const tol: f64 = if (tolerance > 0.05) (tolerance as f64) else 0.05;
        let cur = Pt{}; let start = Pt{}; let has = false; let closed = false;
        let i = cmd_start;
        while (i < _.cmds.len) : (i += 1) {
            const cmd = _.cmds.buf[i];
            if (cmd.kind == PathCmdKind.MoveTo && has) break;
            switch (cmd.kind) {
                .MoveTo => { cur = cmd.p0; start = cmd.p0; has = true; out_pts.push(cur)?; },
                .LineTo => {
                    if (!has) { cur = cmd.p0; start = cmd.p0; has = true; }
                    if (out_pts.len == 0 || !out_pts.buf[out_pts.len - 1].eql(cmd.p0)) out_pts.push(cmd.p0)?;
                    cur = cmd.p0;
                },
                .QuadTo => {
                    const qb = QuadBezier{ p0: cur.toVec2(), p1: cmd.p0.toVec2(), p2: cmd.p1.toVec2() };
                    let steps_f = @ceil(qb.arcLength() / (tol * 4.0));
                    if (steps_f < 4.0) steps_f = 4.0 else if (steps_f > 64.0) steps_f = 64.0;
                    const steps: usize = steps_f as usize;
                    let s: usize = 1;
                    while (s <= steps) : (s += 1) {
                        const v = qb.eval((s as f64) / (steps as f64));
                        out_pts.push(Pt.init(@floatCast(v.x), @floatCast(v.y)))?;
                    }
                    cur = cmd.p1;
                },
                .CubicTo => {
                    const cb = CubicBezier{ p0: cur.toVec2(), p1: cmd.p0.toVec2(), p2: cmd.p1.toVec2(), p3: cmd.p2.toVec2() };
                    let steps_f = @ceil(cb.arcLength() / (tol * 4.0));
                    if (steps_f < 6.0) steps_f = 6.0 else if (steps_f > 64.0) steps_f = 64.0;
                    const steps: usize = steps_f as usize;
                    let s: usize = 1;
                    while (s <= steps) : (s += 1) {
                        const v = cb.eval((s as f64) / (steps as f64));
                        out_pts.push(Pt.init(@floatCast(v.x), @floatCast(v.y)))?;
                    }
                    cur = cmd.p2;
                },
                .Close => { closed = true; cur = start; i += 1; break; },
            }
        }
        next_cmd.* = i;
        if (closed && out_pts.len > 1 && out_pts.buf[out_pts.len - 1].eql(out_pts.buf[0])) out_pts.truncate(out_pts.len - 1);
        return closed;
    }

    fn fillToTris(
        alloc: std.mem.Allocator, tolerance: f32, color: Color, alpha_mul: f32,
        clip_ix: u32, flags: u32, out_tris: *ManagedVec<TriInst>,
    ): void ! RaiiColError {
        let flat = ManagedVec<Pt>.init(alloc); defer flat.~init();
        let pts2d = ManagedVec<Point2D>.init(alloc); defer pts2d.~init();
        let idx_tris = ManagedVec<TriangleIdx>.init(alloc); defer idx_tris.~init();
        let scratch = ManagedVec<usize>.init(alloc); defer scratch.~init();
        let cmd_i: usize = 0;
        while (cmd_i < _.cmds.len) {
            let next_i: usize = cmd_i;
            * = _.flattenSubpath(cmd_i, tolerance, *flat, *next_i)?;
            cmd_i = next_i;
            if (flat.len < 3) continue;
            pts2d.clearRetainingCapacity(); pts2d.reserve(flat.len)?;
            let pi: usize = 0;
            while (pi < flat.len) : (pi += 1) { pts2d.appendAssumeCapacity(flat.buf[pi].toPoint2D()); }
            const poly = pts2d.asSlice();
            if (isConvex(poly) && @abs(signedArea(poly)) > 1.0e-9) {
                const p0 = flat.buf[0];
                let k: usize = 1;
                while (k + 1 < flat.len) : (k += 1) {
                    const pa = flat.buf[k]; const pb = flat.buf[k + 1];
                    out_tris.push(triSolid(p0.x, p0.y, pa.x, pa.y, pb.x, pb.y, color, alpha_mul, clip_ix, flags))?;
                }
            } else {
                const max_tris = flat.len - 2;
                idx_tris.clearRetainingCapacity(); idx_tris.reserve(max_tris)?;
                let ti: usize = 0;
                while (ti < max_tris) : (ti += 1) { idx_tris.appendAssumeCapacity(TriangleIdx{ a: 0, b: 0, c: 0 }); }
                scratch.clearRetainingCapacity(); scratch.reserve(flat.len)?;
                let si: usize = 0;
                while (si < flat.len) : (si += 1) { scratch.appendAssumeCapacity(0); }
                if (count := triangulate(poly, idx_tris.asMutSlice(), scratch.asMutSlice())) {
                    let k: usize = 0;
                    while (k < count) : (k += 1) {
                        const tr = idx_tris.buf[k];
                        const pa = flat.buf[tr.a]; const pb = flat.buf[tr.b]; const pc = flat.buf[tr.c];
                        out_tris.push(triSolid(pa.x, pa.y, pb.x, pb.y, pc.x, pc.y, color, alpha_mul, clip_ix, flags))?;
                    }
                }
            }
        }
    }

    fn fillToCtx(alloc: std.mem.Allocator, canvas: *CanvasCtx, tolerance: f32, color: Color, flags: u32): void ! RaiiColError {
        let tris = ManagedVec<TriInst>.init(alloc); defer tris.~init();
        _.fillToTris(alloc, tolerance, color, 1.0, NO_CLIP, flags, *tris)?;
        let i: usize = 0;
        while (i < tris.len) : (i += 1) {
            const t = tris.buf[i];
            canvas.triSolid(Pt.init(t.a[0], t.a[1]), Pt.init(t.b[0], t.b[1]), Pt.init(t.c[0], t.c[1]), color, flags);
        }
    }

    fn strokeToTris(alloc: std.mem.Allocator, opts: PolyStrokeOpts, out_tris: *ManagedVec<TriInst>): void ! RaiiColError {
        let flat = ManagedVec<Pt>.init(alloc); defer flat.~init();
        let cmd_i: usize = 0;
        while (cmd_i < _.cmds.len) {
            let next_i: usize = cmd_i;
            const closed = _.flattenSubpath(cmd_i, opts.tolerance, *flat, *next_i)?;
            cmd_i = next_i;
            if (flat.len >= 2) strokePolylineToTris(flat.asSlice(), closed, opts, out_tris)?;
        }
    }

    fn deinit(*_) { _.cmds.~init(); }
    ~init() { _.deinit(); }
}

// --- Stroked Polyline Tessellation (Miter / Bevel / Round Joins & Caps) ---

fn emitQuadTris(a: Pt, b: Pt, c: Pt, d: Pt, opts: PolyStrokeOpts, out: *ManagedVec<TriInst>): void ! RaiiColError {
    out.push(triSolid(a.x, a.y, b.x, b.y, c.x, c.y, opts.color, opts.alpha_mul, opts.clip_ix, opts.flags))?;
    out.push(triSolid(a.x, a.y, c.x, c.y, d.x, d.y, opts.color, opts.alpha_mul, opts.clip_ix, opts.flags))?;
}

fn emitArcFan(center: Pt, r: f32, a0: f32, a1: f32, steps: usize, opts: PolyStrokeOpts, out: *ManagedVec<TriInst>): void ! RaiiColError {
    const n: usize = if (steps < 2) 2 else steps;
    let prev = Pt.init(center.x + r * std.math.cos(a0), center.y + r * std.math.sin(a0));
    let i: usize = 1;
    while (i <= n) : (i += 1) {
        const ang = a0 + (a1 - a0) * ((i as f32) / (n as f32));
        const cur = Pt.init(center.x + r * std.math.cos(ang), center.y + r * std.math.sin(ang));
        out.push(triSolid(center.x, center.y, prev.x, prev.y, cur.x, cur.y, opts.color, opts.alpha_mul, opts.clip_ix, opts.flags))?;
        prev = cur;
    }
}

fn emitEndCap(endpoint: Pt, dir_x: f32, dir_y: f32, hw: f32, opts: PolyStrokeOpts, out: *ManagedVec<TriInst>): void ! RaiiColError {
    const nx = -dir_y * hw; const ny = dir_x * hw;
    switch (opts.cap) {
        .Butt => { return; },
        .Square => {
            const ex = dir_x * hw; const ey = dir_y * hw;
            emitQuadTris(
                Pt.init(endpoint.x + nx, endpoint.y + ny), Pt.init(endpoint.x - nx, endpoint.y - ny),
                Pt.init(endpoint.x - nx + ex, endpoint.y - ny + ey), Pt.init(endpoint.x + nx + ex, endpoint.y + ny + ey),
                opts, out,
            )?;
        },
        .Round => {
            const a0 = std.math.atan2(ny, nx);
            emitArcFan(endpoint, hw, a0, a0 - PI_F32, 6, opts, out)?;
        },
    }
}

fn emitJoin(p: Pt, n0x: f32, n0y: f32, n1x: f32, n1y: f32, hw: f32, opts: PolyStrokeOpts, out: *ManagedVec<TriInst>): void ! RaiiColError {
    const cross = n0x * n1y - n0y * n1x;
    if (absF32(cross) <= 1.0e-5) return;
    const sign: f32 = if (cross > 0.0) -1.0 else 1.0;
    const ox0 = n0x * sign; const oy0 = n0y * sign; const ox1 = n1x * sign; const oy1 = n1y * sign;
    const q0 = Pt.init(p.x + ox0 * hw, p.y + oy0 * hw);
    const q1 = Pt.init(p.x + ox1 * hw, p.y + oy1 * hw);
    switch (opts.join) {
        .Bevel => out.push(triSolid(p.x, p.y, q0.x, q0.y, q1.x, q1.y, opts.color, opts.alpha_mul, opts.clip_ix, opts.flags))?,
        .Miter => {
            const bx = ox0 + ox1; const by = oy0 + oy1;
            const blen = std.math.sqrt(bx * bx + by * by);
            if (blen > 1.0e-5) {
                const mx = bx / blen; const my = by / blen;
                const denom = mx * ox0 + my * oy0;
                const miter_len: f32 = if (denom > 1.0e-4) (hw / denom) else (hw * opts.miter_limit + 1.0);
                if (miter_len <= hw * opts.miter_limit) {
                    const tip = Pt.init(p.x + mx * miter_len, p.y + my * miter_len);
                    out.push(triSolid(p.x, p.y, q0.x, q0.y, tip.x, tip.y, opts.color, opts.alpha_mul, opts.clip_ix, opts.flags))?;
                    out.push(triSolid(p.x, p.y, tip.x, tip.y, q1.x, q1.y, opts.color, opts.alpha_mul, opts.clip_ix, opts.flags))?;
                    return;
                }
            }
            out.push(triSolid(p.x, p.y, q0.x, q0.y, q1.x, q1.y, opts.color, opts.alpha_mul, opts.clip_ix, opts.flags))?;
        },
        .Round => {
            const a0 = std.math.atan2(oy0, ox0);
            let da = std.math.atan2(oy1, ox1) - a0;
            while (da > PI_F32) { da -= TAU_F32; }
            while (da < -PI_F32) { da += TAU_F32; }
            emitArcFan(p, hw, a0, a0 + da, 5, opts, out)?;
        },
    }
}

pub fn strokePolylineToTris(pts: []const Pt, closed: bool, opts: PolyStrokeOpts, out_tris: *ManagedVec<TriInst>): void ! RaiiColError {
    if (pts.len < 2 || !(opts.width > 0.0)) return;
    const hw = opts.width * 0.5;
    const seg_count: usize = if (closed) pts.len else (pts.len - 1);
    let prev_nx: f32 = 0.0; let prev_ny: f32 = 0.0; let has_prev = false;
    let first_nx: f32 = 0.0; let first_ny: f32 = 0.0; let first_dx: f32 = 0.0; let first_dy: f32 = 0.0; let has_first = false;
    let last_dx: f32 = 0.0; let last_dy: f32 = 0.0; let last_end = pts[pts.len - 1];
    let i: usize = 0;
    while (i < seg_count) : (i += 1) {
        const a = pts[i]; const b = pts[(i + 1) % pts.len];
        const dx = b.x - a.x; const dy = b.y - a.y;
        const seg_len = std.math.sqrt(dx * dx + dy * dy);
        if (!(seg_len > 1.0e-6)) continue;
        const ux = dx / seg_len; const uy = dy / seg_len; const nx = -uy; const ny = ux;
        emitQuadTris(
            Pt.init(a.x + nx * hw, a.y + ny * hw), Pt.init(b.x + nx * hw, b.y + ny * hw),
            Pt.init(b.x - nx * hw, b.y - ny * hw), Pt.init(a.x - nx * hw, a.y - ny * hw),
            opts, out_tris,
        )?;
        if (has_prev) emitJoin(a, prev_nx, prev_ny, nx, ny, hw, opts, out_tris)?;
        if (!has_first) { first_nx = nx; first_ny = ny; first_dx = ux; first_dy = uy; has_first = true; }
        prev_nx = nx; prev_ny = ny; has_prev = true; last_dx = ux; last_dy = uy; last_end = b;
    }
    if (!has_first) return;
    if (closed) emitJoin(pts[0], prev_nx, prev_ny, first_nx, first_ny, hw, opts, out_tris)?
    else {
        emitEndCap(pts[0], -first_dx, -first_dy, hw, opts, out_tris)?;
        emitEndCap(last_end, last_dx, last_dy, hw, opts, out_tris)?;
    }
}
