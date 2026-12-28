// Origin: Ported from _ref/blood/pkg/ui/gpu/paint_rect.blood and _ref/blood/pkg/ui/gpu/paint_text.blood (MIT, anomalyco/blood, commit 302a713fa5f2)
// Retained-node-free paint decorations (`PaintRect`, `PaintAt`, `PaintTextAt`), rounded-clip
// geometry (`clipRoundedTo`, `innerClipBox`, `resolveCornerRadii`), and canvas stroke/triangle
// bounds, culling, shifting, and drift helpers.

import std from "std";
import {
    Color,
    CornerRadii,
    CornerShape,
    MAX_MATERIALS,
    NO_CLIP,
    PAINT_HALF_MAX,
    QUAD_MATERIAL_BASE,
    QUAD_OVERLAY,
    Rect,
    STROKE_ARC,
    STROKE_OVERLAY,
    StrokeInst,
    TriInst,
    absF32,
    clamp01,
    clipTo,
    emptyClip,
    finiteRect,
    half4,
    hasClipRadii,
    isFiniteF32,
    isNoClip,
    maxF32,
    minF32,
    nonnegF32,
} from "./abi.cp";
import { Style } from "../style.cp";

// ============================================================================
// PaintRect & Pin (ported from gpu/paint_rect.blood)
// ============================================================================

/// Anchor alignment of a `PaintRect` or `PaintTextAt` mark within its enclosing group.
pub enum Pin {
    Start,
    Center,
    End,

    fn offset(room: f32): f32 {
        switch (_) {
            .Start => return 0.0,
            .Center => return room / 2.0,
            .End => return room,
        }
    }

    static fn fromCode(code: u8): Pin {
        if (code == 1) return Pin.Center;
        if (code == 2) return Pin.End;
        return Pin.Start;
    }

    fn toCode(): u8 {
        switch (_) {
            .Start => return 0,
            .Center => return 1,
            .End => return 2,
        }
    }
}

/// Normalized border `(width, color)` pair.
pub struct BorderPair {
    width: f32 = 0.0,
    color: Color = Color{},
}

/// Flat decoration attached to a retained group. `at` is in local points; `material` selects
/// a registered custom fragment pipeline slot (`1..=MAX_MATERIALS`, `0` = plain `QUAD_RECT`).
pub struct PaintRect {
    at: Rect,
    fill: Color,
    radius: f32 = 0.0,
    pin_x: Pin = Pin.Start,
    pin_y: Pin = Pin.Start,
    border_w: f32 = 0.0,
    border_color: Color = Color{},
    material: u32 = 0,

    fn normalizedBorder(): BorderPair {
        const bw = nonnegF32(_.border_w);
        if (bw > 0.0 && _.border_color.a > 0.0) {
            return BorderPair{ width: bw, color: _.border_color };
        }
        return BorderPair{ width: 0.0, color: Color.clear() };
    }

    fn emits(border_w: f32): bool {
        return _.material <= MAX_MATERIALS && (_.fill.a > 0.0 || border_w > 0.0 || _.material > 0);
    }

    fn valid(): bool {
        return _.material <= MAX_MATERIALS
            && _.radius >= 0.0
            && _.radius <= PAINT_HALF_MAX
            && paintBoundsOk(_.at)
            && paintColorOk(_.fill, 1.0)
            && paintColorOk(_.border_color, 1.0);
    }
}

/// Node-indexed paint rect decoration (also used by `Shown.field_paints` for caret/selection).
pub struct PaintAt {
    node: u32,
    mark: PaintRect,
    caret_ink: bool = false,
}

/// Returns true when `r` has finite non-negative bounds and finite trailing edges.
@inline
pub fn paintBoundsOk(r: Rect): bool {
    return isFiniteF32(r.x) && isFiniteF32(r.y)
        && r.w >= 0.0 && r.h >= 0.0
        && isFiniteF32(r.right()) && isFiniteF32(r.bottom());
}

/// Returns true when `c` premultiplied by `opacity` stays within binary16 finite bounds.
@inline
pub fn paintColorOk(c: Color, opacity: f32): bool {
    const a: f32 = c.a * opacity;
    return c.a >= 0.0 && c.a <= 1.0
        && absF32(c.r * a) <= PAINT_HALF_MAX
        && absF32(c.g * a) <= PAINT_HALF_MAX
        && absF32(c.b * a) <= PAINT_HALF_MAX;
}

/// Scales origin and size independently by `(kx, ky)`.
@inline
pub fn scaleRectXy(r: Rect, kx: f32, ky: f32): Rect {
    return Rect.init(r.x * kx, r.y * ky, r.w * kx, r.h * ky);
}

/// True when `kind` addresses a valid custom fragment material slot (`1..=MAX_MATERIALS`).
@inline
pub fn isMaterialKind(kind: u32): bool {
    return kind > QUAD_MATERIAL_BASE && kind <= QUAD_MATERIAL_BASE + MAX_MATERIALS;
}

/// Scales `p.at` by `(sx, sy)` and pins it inside `box_rect`.
@inline
pub fn resolvePaintRect(p: PaintRect, box_rect: Rect, sx: f32, sy: f32): Rect {
    const local = scaleRectXy(p.at, sx, sy);
    return local.offset(
        box_rect.x + p.pin_x.offset(box_rect.w - local.w),
        box_rect.y + p.pin_y.offset(box_rect.h - local.h),
    );
}

// ============================================================================
// PaintTextAt (ported from gpu/paint_text.blood)
// ============================================================================

/// Flag bit in `PaintTextAt.flags` requesting `RUN_TRIM_CAP` vertical cap-height centering.
pub const PT_FLAG_TRIM_CAP: u8 = 16;

/// Compact retained-node-free text mark stored in `Decl.paint_texts`.
pub struct PaintTextAt {
    node: u32 = 0,
    byte_off: u32 = 0,
    byte_len: u32 = 0,
    x: f32 = 0.0,
    y: f32 = 0.0,
    w: f32 = 0.0,
    h: f32 = 0.0,
    shift_x: f32 = 0.0,
    shift_y: f32 = 0.0,
    fade_y: f32 = 0.0,
    scale: f32 = 1.0,
    size_pt: f32 = 13.0,
    run_style: u32 = 0,
    color_a: f32 = 1.0,
    ink_lin: f32 = 0.0,
    rgb: [3]u8 = [255, 255, 255],
    face: u8 = 0,
    text_align: u8 = 0,
    flags: u8 = 0,

    fn pinX(): Pin {
        return Pin.fromCode(_.flags & 3);
    }

    fn pinY(): Pin {
        return Pin.fromCode((_.flags >> 2) & 3);
    }

    fn trimCap(): bool {
        return (_.flags & PT_FLAG_TRIM_CAP) != 0;
    }

    static fn packFlags(px: Pin, py: Pin, trim_cap: bool): u8 {
        const trim: u8 = if (trim_cap) PT_FLAG_TRIM_CAP else 0;
        return (px.toCode() & 3) | ((py.toCode() & 3) << 2) | trim;
    }
}

// ============================================================================
// Corner Resolution & Rounded Clip Geometry (ported from routing/projection.blood)
// ============================================================================

/// Combined `(rect, radii)` clip pair returned by `clipRoundedTo` and `innerClipBox`.
pub struct ClipBox {
    rect: Rect,
    radii: [4]f32,
}

/// Resolved `(radii, squircle)` pair for a styled node.
pub struct ResolvedCorners {
    radii: [4]f32,
    squircle: bool,
}

/// Half the shorter side of `at`, used for `CornerShape.Capsule` and `CornerShape.Circle`.
@inline
pub fn capsuleRadius(at: Rect): f32 {
    return minF32(nonnegF32(at.w), nonnegF32(at.h)) * 0.5;
}

/// Resolves a node's per-corner radii `[tl, tr, br, bl]` in points from `Style`.
pub fn resolveCornerRadii(st: Style, at: Rect): [4]f32 {
    switch (st.corners) {
        .Sharp => return [0.0, 0.0, 0.0, 0.0],
        .Capsule, .Circle => {
            const r = capsuleRadius(at);
            return [r, r, r, r];
        },
        .Rounded, .Squircle => {
            if (rs := st.radii) {
                return [
                    nonnegF32(rs.tl),
                    nonnegF32(rs.tr),
                    nonnegF32(rs.br),
                    nonnegF32(rs.bl),
                ];
            }
            const r = nonnegF32(st.radius);
            return [r, r, r, r];
        },
    }
}

/// Resolves both per-corner radii and continuous squircle flag for `st` on `at`.
pub fn resolveCorners(st: Style, at: Rect): ResolvedCorners {
    let squircle = false;
    switch (st.corners) {
        .Rounded => squircle = st.squircle,
        .Squircle => squircle = true,
        .Sharp, .Capsule, .Circle => squircle = false,
    }
    return ResolvedCorners{
        radii: resolveCornerRadii(st, at),
        squircle: squircle,
    };
}

/// Computes the effective residual radius of corner `r` after insetting by `(dx, dy)`.
pub fn cornerEffRadius(r: f32, dx: f32, dy: f32): f32 {
    if (!(r > 0.01 && r < 1.0e9) || dx >= r || dy >= r) return 0.0;
    const rx = r - dx;
    const ry = r - dy;
    if (rx * rx + ry * ry <= r * r) return 0.0;
    const d = if (dx > dy) dx else dy;
    return if (r > d) r - d else 0.0;
}

/// Clamps a container's own per-corner radii to `min(w, h) * 0.5` (matching `sdf_rrect`).
pub fn clampOwnRadii(r: [4]f32, w: f32, h: f32): [4]f32 {
    if (!(w > 0.0 && h > 0.0) || !isFiniteF32(w) || !isFiniteF32(h)) {
        return [0.0, 0.0, 0.0, 0.0];
    }
    const lim = minF32(w, h) * 0.5;
    return [
        minF32(nonnegF32(r[0]), lim),
        minF32(nonnegF32(r[1]), lim),
        minF32(nonnegF32(r[2]), lim),
        minF32(nonnegF32(r[3]), lim),
    ];
}

/// Projects `sr` from `src` onto the contained sub-rectangle `sub`.
pub fn radiiInSubrect(src: Rect, sr: [4]f32, sub: Rect): [4]f32 {
    if (!hasClipRadii(sr)) return [0.0, 0.0, 0.0, 0.0];
    const sx0: f64 = src.x as f64;
    const sy0: f64 = src.y as f64;
    const sx1: f64 = sx0 + (src.w as f64);
    const sy1: f64 = sy0 + (src.h as f64);
    const bx0: f64 = sub.x as f64;
    const by0: f64 = sub.y as f64;
    const bx1: f64 = bx0 + (sub.w as f64);
    const by1: f64 = by0 + (sub.h as f64);
    const dl: f32 = if (bx0 > sx0) @floatCast(bx0 - sx0) else 0.0;
    const dt: f32 = if (by0 > sy0) @floatCast(by0 - sy0) else 0.0;
    const dr: f32 = if (sx1 > bx1) @floatCast(sx1 - bx1) else 0.0;
    const db: f32 = if (sy1 > by1) @floatCast(sy1 - by1) else 0.0;
    return [
        cornerEffRadius(nonnegF32(sr[0]), dl, dt),
        cornerEffRadius(nonnegF32(sr[1]), dr, dt),
        cornerEffRadius(nonnegF32(sr[2]), dr, db),
        cornerEffRadius(nonnegF32(sr[3]), dl, db),
    ];
}

/// Intersects `(parent, parent_radii)` with `(area, area_radii)` preserving unshrunk parent arcs.
pub fn clipRoundedTo(parent: Rect, parent_radii: [4]f32, area: Rect, area_radii: [4]f32): ClipBox {
    const rect = clipTo(parent, area);
    if (!(rect.w > 0.0 && rect.h > 0.0)) {
        return ClipBox{ rect: rect, radii: [0.0, 0.0, 0.0, 0.0] };
    }
    const own = clampOwnRadii(area_radii, area.w, area.h);
    if (isNoClip(parent)) {
        return ClipBox{ rect: rect, radii: own };
    }
    if (!hasClipRadii(parent_radii) && !hasClipRadii(own)) {
        return ClipBox{ rect: rect, radii: [0.0, 0.0, 0.0, 0.0] };
    }
    const rp = radiiInSubrect(parent, parent_radii, rect);
    const ra = radiiInSubrect(area, own, rect);
    return ClipBox{
        rect: rect,
        radii: [
            maxF32(rp[0], ra[0]),
            maxF32(rp[1], ra[1]),
            maxF32(rp[2], ra[2]),
            maxF32(rp[3], ra[3]),
        ],
    };
}

/// Insets `rect` and `style`'s resolved corner radii strictly inward by `style.border_w` for
/// concentric inner clipping.
pub fn innerClipBox(style: Style, rect: Rect): ClipBox {
    const bw = nonnegF32(style.border_w);
    if (bw == 0.0) {
        return ClipBox{ rect: rect, radii: resolveCornerRadii(style, rect) };
    }
    if (!finiteRect(rect) || !(rect.w > 0.0 && rect.h > 0.0)) {
        return ClipBox{ rect: emptyClip(), radii: [0.0, 0.0, 0.0, 0.0] };
    }
    const bw64: f64 = bw as f64;
    const two_bw: f64 = bw64 + bw64;
    const w64: f64 = (rect.w as f64) - two_bw;
    const h64: f64 = (rect.h as f64) - two_bw;
    if (!(w64 > 0.0 && h64 > 0.0)) {
        return ClipBox{ rect: emptyClip(), radii: [0.0, 0.0, 0.0, 0.0] };
    }
    const inner = Rect{
        x: @floatCast((rect.x as f64) + bw64),
        y: @floatCast((rect.y as f64) + bw64),
        w: @floatCast(w64),
        h: @floatCast(h64),
    };
    if (!finiteRect(inner) || !(inner.w > 0.0 && inner.h > 0.0)) {
        return ClipBox{ rect: emptyClip(), radii: [0.0, 0.0, 0.0, 0.0] };
    }
    const own_r = clampOwnRadii(resolveCornerRadii(style, rect), rect.w, rect.h);
    return ClipBox{
        rect: inner,
        radii: [
            nonnegF32(own_r[0] - bw),
            nonnegF32(own_r[1] - bw),
            nonnegF32(own_r[2] - bw),
            nonnegF32(own_r[3] - bw),
        ],
    };
}

// ============================================================================
// Canvas Stroke & Triangle Geometry Helpers (for encode_gpu primitive interleaving)
// ============================================================================

/// Axis-aligned bounding box `(x0, y0, x1, y1)` used for stroke/tri culling & draw-band tracking.
pub struct Aabb {
    x0: f32 = 0.0,
    y0: f32 = 0.0,
    x1: f32 = 0.0,
    y1: f32 = 0.0,
}

/// One canvas box slice record in a frame (`ui.canvas.Rec`).
pub struct CanvasRec {
    node: u32 = 0,
    start_idx: u32 = 0,
    end_idx: u32 = 0,
    live: bool = false,
    drifts: bool = false,
    clip: Rect = Rect{},
    clip_ix: u32 = NO_CLIP,
    alpha: f32 = 1.0,
    overlay: bool = false,
    pure: bool = false,
    dropped: u32 = 0,
}

/// Time-varying stroke animation descriptor (`ui.canvas.Drift`).
pub enum CanvasDrift {
    Still,
    Slide: u64,
    Fill: u64,
    Spin: f32,
    Breathe: BreatheSpec,
}

/// Period & minimum alpha floor for `CanvasDrift.Breathe`.
pub struct BreatheSpec {
    period_ns: u64 = 0,
    low: f32 = 0.0,
}

/// Returns the GPU clip index in `st.meta[0]` (`NO_CLIP` when unclipped).
@inline
pub fn strokeClipIx(st: StrokeInst): u32 {
    return st.meta[0];
}

/// True when `st` carries `STROKE_OVERLAY` in `st.meta[2]`.
@inline
pub fn strokeIsOverlay(st: StrokeInst): bool {
    return (st.meta[2] & STROKE_OVERLAY) != 0;
}

/// Scales a 4-lane `f16` premultiplied color by `k`.
@inline
pub fn scaleHalf4(v: [4]f16, k: f32): [4]f16 {
    const c0: f32 = @floatCast(v[0]);
    const c1: f32 = @floatCast(v[1]);
    const c2: f32 = @floatCast(v[2]);
    const c3: f32 = @floatCast(v[3]);
    return half4(c0 * k, c1 * k, c2 * k, c3 * k);
}

/// Scales `st.ink` by `alpha` clamped to `[0, 1]`.
pub fn strokeScaleAlpha(st: StrokeInst, alpha: f32): StrokeInst {
    const k = clamp01(alpha);
    if (k >= 1.0) return st;
    return StrokeInst{ ctrl: st.ctrl, end_w: st.end_w, arc: st.arc, ink: scaleHalf4(st.ink, k), meta: st.meta };
}

/// Stamps resolved clip index, alpha multiplier, and overlay bit onto `st`.
pub fn strokeStyled(st: StrokeInst, clip_ix: u32, alpha: f32, overlay: bool): StrokeInst {
    const next_caps: u32 = if (overlay) (st.meta[2] | STROKE_OVERLAY) else st.meta[2];
    const next_meta: [4]u32 = if (clip_ix != st.meta[0] || next_caps != st.meta[2]) [clip_ix, st.meta[1], next_caps, st.meta[3]] else st.meta;
    return strokeScaleAlpha(StrokeInst{ ctrl: st.ctrl, end_w: st.end_w, arc: st.arc, ink: st.ink, meta: next_meta }, alpha);
}

/// Shifts `st` from node-local coordinates into window coordinates by `(dx, dy)`.
pub fn strokeShifted(st: StrokeInst, dx: f32, dy: f32): StrokeInst {
    if (st.meta[3] == STROKE_ARC) {
        return StrokeInst{ ctrl: [st.ctrl[0] + dx, st.ctrl[1] + dy, st.ctrl[2], st.ctrl[3]], end_w: st.end_w, arc: st.arc, ink: st.ink, meta: st.meta };
    }
    return StrokeInst{
        ctrl: [st.ctrl[0] + dx, st.ctrl[1] + dy, st.ctrl[2] + dx, st.ctrl[3] + dy],
        end_w: [st.end_w[0] + dx, st.end_w[1] + dy, st.end_w[2], st.end_w[3]],
        arc: st.arc, ink: st.ink, meta: st.meta,
    };
}

/// Padded axis-aligned bounding box of `st` shifted by `(dx, dy)`.
pub fn strokeBounds(st: StrokeInst, dx: f32, dy: f32): Aabb {
    const kind = st.meta[3];
    const pad: f32 = nonnegF32(st.end_w[2]) + 2.0;
    if (kind == STROKE_ARC) {
        const cx = st.ctrl[0] + dx;
        const cy = st.ctrl[1] + dy;
        const r = nonnegF32(st.end_w[0]) + pad;
        return Aabb{ x0: cx - r, y0: cy - r, x1: cx + r, y1: cy + r };
    }
    const x0 = st.ctrl[0] + dx;
    const y0 = st.ctrl[1] + dy;
    const x1 = st.ctrl[2] + dx;
    const y1 = st.ctrl[3] + dy;
    const x2 = st.end_w[0] + dx;
    const y2 = st.end_w[1] + dy;
    return Aabb{
        x0: minF32(x0, minF32(x1, x2)) - pad,
        y0: minF32(y0, minF32(y1, y2)) - pad,
        x1: maxF32(x0, maxF32(x1, x2)) + pad,
        y1: maxF32(y0, maxF32(y1, y2)) + pad,
    };
}

/// True when `st` shifted by `(dx, dy)` may touch `clip` (`Rect.zero()` is unclipped).
pub fn strokeInClip(st: StrokeInst, dx: f32, dy: f32, clip: Rect): bool {
    if (!isFiniteF32(st.ctrl[0]) || !isFiniteF32(st.ctrl[1])
        || !isFiniteF32(st.ctrl[2]) || !isFiniteF32(st.ctrl[3])
        || !isFiniteF32(st.end_w[0]) || !isFiniteF32(st.end_w[1])
        || !isFiniteF32(st.end_w[2]) || !isFiniteF32(st.end_w[3])) {
        return false;
    }
    const b = strokeBounds(st, dx, dy);
    if (!isFiniteF32(b.x0) || !isFiniteF32(b.y0) || !isFiniteF32(b.x1) || !isFiniteF32(b.y1)) {
        return false;
    }
    if (isNoClip(clip)) return true;
    if (!finiteRect(clip) || !(clip.w > 0.0 && clip.h > 0.0)) return false;
    return (b.x1 as f64) > (clip.x as f64)
        && (b.x0 as f64) < (clip.x as f64) + (clip.w as f64)
        && (b.y1 as f64) > (clip.y as f64)
        && (b.y0 as f64) < (clip.y as f64) + (clip.h as f64);
}

/// True when `t` carries `QUAD_OVERLAY` in `t.meta[1]`.
@inline
pub fn triIsOverlay(t: TriInst): bool {
    return (t.meta[1] & QUAD_OVERLAY) != 0;
}

/// Shifts `t` by `(dx, dy)` from node-local to window coordinates.
pub fn triShifted(t: TriInst, dx: f32, dy: f32): TriInst {
    return TriInst{
        a: [t.a[0] + dx, t.a[1] + dy], b: [t.b[0] + dx, t.b[1] + dy], c: [t.c[0] + dx, t.c[1] + dy],
        ink_a: t.ink_a, ink_b: t.ink_b, ink_c: t.ink_c, meta: t.meta,
    };
}

/// True when `t` shifted by `(dx, dy)` may touch `clip` (`Rect.zero()` is unclipped).
pub fn triInClip(t: TriInst, dx: f32, dy: f32, clip: Rect): bool {
    const ax = t.a[0] + dx;
    const ay = t.a[1] + dy;
    const bx = t.b[0] + dx;
    const by = t.b[1] + dy;
    const cx = t.c[0] + dx;
    const cy = t.c[1] + dy;
    if (!isFiniteF32(ax) || !isFiniteF32(ay)
        || !isFiniteF32(bx) || !isFiniteF32(by)
        || !isFiniteF32(cx) || !isFiniteF32(cy)) {
        return false;
    }
    if (isNoClip(clip)) return true;
    if (!finiteRect(clip) || !(clip.w > 0.0 && clip.h > 0.0)) return false;
    const lo_x = minF32(ax, minF32(bx, cx)) - 1.5;
    const lo_y = minF32(ay, minF32(by, cy)) - 1.5;
    const hi_x = maxF32(ax, maxF32(bx, cx)) + 1.5;
    const hi_y = maxF32(ay, maxF32(by, cy)) + 1.5;
    return (hi_x as f64) > (clip.x as f64)
        && (lo_x as f64) < (clip.x as f64) + (clip.w as f64)
        && (hi_y as f64) > (clip.y as f64)
        && (lo_y as f64) < (clip.y as f64) + (clip.h as f64);
}
