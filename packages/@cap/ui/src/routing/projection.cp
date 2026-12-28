// Origin: Ported from _ref/blood/pkg/ui/routing/projection.blood (MIT, anomalyco/blood, commit 302a713fa5f2)
// Phase 3 Commit & Live Presentation Projection (`commit`, `paintLive`, `resolveTris`,
// `syncFocusShown`, `syncHoverEffects`, `refreshHoverSidecars`, `syncHoverState`, rotation &
// group-opacity card slot allocation, fade-exit content snapshots). Pure Safe CP Strict-RAII.

import std from "std";
import { ManagedVec, RaiiColError } from "cap:col";
import {
    CornerRadii, Id, ImageId, NO_CLIP, NO_KEY, NO_NODE, QUAD_OVERLAY, Rect, STROKE_ARC,
    StrokeInst, TriInst, absF32, clamp01, clipTo, emptyClip, finiteRect, hasClipRadii,
    isFiniteF32, isNoClip, minF32, nonnegF32,
} from "../gpu/abi.cp";
import {
    CanvasDrift, CanvasRec, ClipBox, clipRoundedTo, innerClipBox, scaleRectXy,
    strokeInClip, strokeScaleAlpha, strokeStyled, triInClip, triShifted,
} from "../gpu/paint.cp";
import {
    CardSlot, FADE_TEXT_BACKDROP, FADE_TEXT_FIELD, FADE_TEXT_MULTILINE, FADE_TEXT_PLACEHOLDER,
    FOCUS, FadeIcon, FadeImage, FadeText, HOVER, IconAt, ImageAt, MAX_CARDS, PRESS, TextSlide,
    linY, paintState,
} from "../gpu/encodePrimitives.cp";
import { IconKind, IconSpec, Overscroll, Style, Transition } from "../style.cp";
import {
    Cause, Decl, FrameKind, Laid, NodeKind, Projected, ScaleXy, Shown, collectSurfaces,
    isGhostableKind, nextImageStamp,
} from "../slab/slab.cp";
import { fieldMarkInfo } from "../slab/layout.cp";
import { Tracks, handOff, keepGhosts, startTracks } from "../slab/motion.cp";
import { MotionPref, Prop } from "../motion/track.cp";
import { ScrollEphemera, resumeRow } from "../motion/morph.cp";
import { Ephemera } from "./ephemera.cp";
import {
    RouteMeta, cardRectFits, hasAnyDisabled, isButtonKind, isClickableNode, isDisabledNode,
    isListKind, isQuadKind, isScrollKind, nodeFieldFlags, ringVisible,
} from "./projectionHit.cp";

// ============================================================================
// Parent Stack Cache, Rotation Card Picks & Helper Records
// ============================================================================

const PARENT_CACHE_CAP: usize = 32;

struct ParentCache {
    node: u32 = NO_NODE, end_row: u32 = 0, dx: f32 = 0.0, dy: f32 = 0.0, list_dy: f32 = 0.0, alpha: f32 = 1.0,
    clip: Rect = Rect{},
    radii: [4]f32 = [0.0, 0.0, 0.0, 0.0],
    stretch: f32 = 1.0, anchor_y: f32 = 0.0, stretch_x: f32 = 1.0, anchor_x: f32 = 0.0, child_sx: f32 = 1.0,
    child_sy: f32 = 1.0, child_ax: f32 = 0.0, child_ay: f32 = 0.0,
}

struct BackdropLuma { has_bg: bool = false, luma: f32 = 0.0, }
struct SlideTriple { dx: f32 = 0.0, dy: f32 = 0.0, fade_y: f32 = 0.0, }
struct HoverResolveResult { node_state: u8 = 0, alpha: f32 = 1.0, has_fx: bool = false, has_hop: bool = false, }

/// Up to `MAX_CARDS` disjoint live node indices that will claim a rotation card slot at `t_ns`.
struct RotationPicks {
    nodes: [4]usize = [0, 0, 0, 0],
    len: u8 = 0,
}

@inline
fn validRotation(angle: f32, anchor_x: f32, anchor_y: f32): bool {
    return angle != 0.0 && isFiniteF32(angle) && isFiniteF32(anchor_x) && isFiniteF32(anchor_y);
}

/// Collects up to `MAX_CARDS` disjoint live nodes with a claimable rotation at `t_ns`,
/// skipping descendants of each picked node so nested rotations are not double-counted.
fn collectRotations(decl: &Decl, motion: &Tracks, t_ns: u64): RotationPicks {
    let out = RotationPicks{};
    let has_style_rot = false; const sts = decl.styles.asSlice(); let k: usize = 0;
    while (k < sts.len) : (k += 1) {
        const a = sts[k].rotation;
        if (a != 0.0 && isFiniteF32(a)) { has_style_rot = true; break; } }
            let has_track_rot = false; const items = motion.items.asSlice();
    k = 0;
    while (k < items.len) : (k += 1) {
        if (items[k].prop == Prop.Rotation) { has_track_rot = true; break; } }
            if (!has_style_rot && !has_track_rot) return out;
    const n = decl.len(); let j: usize = 0;
    while (j < n && (out.len as usize) < MAX_CARDS) {
        const end_j: usize = decl.end_idx.buf[j] as usize;
        if (end_j > j && end_j <= n) {
            const si: usize = decl.style.buf[j] as usize;
            let angle = decl.styles.buf[si].rotation;
            if (has_track_rot) angle = motion.value(decl.id.buf[j], Prop.Rotation, angle, t_ns).x;
            if (validRotation(angle, decl.styles.buf[si].anchor_x, decl.styles.buf[si].anchor_y)) {
                const ix: usize = out.len as usize;
                out.nodes[ix] = j;
                out.len = (ix + 1) as u8;
                j = end_j;
                continue;
            }
        }
        j += 1;
    }
    return out;
}

@inline
fn yieldsToRotation(picks: RotationPicks, start_row: usize, end_row: usize, card_count: usize): bool {
    const n: usize = picks.len as usize;
    if (n == 0) return false;
    let after: usize = 0; let k: usize = 0;
    while (k < n) : (k += 1) {
        const r = picks.nodes[k];
        if (r >= start_row && r < end_row) return true;
        if (r >= end_row) after += 1;
    }
    return card_count + after >= MAX_CARDS;
}

// ============================================================================
// Fade Backdrop, Hover Resolution & Content Snapshot Helpers
// ============================================================================

fn resolveFadeBackdrop(decl: &Decl, shown: &Shown, i: usize, is_btn: bool): BackdropLuma {
    const n = shown.style.len;
    let cur: u32 = if (is_btn) (i as u32) else decl.parent.buf[i];
    let steps: usize = 0;
    while (cur != NO_NODE && steps < n) : (steps += 1) {
        const p: usize = cur as usize;
        if (p >= n || p >= decl.len()) break;
        const pk = shown.kind.buf[p];
        if (isQuadKind(pk)) {
            const pa = shown.alpha.buf[p]; const st = shown.style.buf[p];
            if (!st.vibrancy) {
                if (g := st.gradient) {
                    if (0.5 * (g.start_color.a + g.end_color.a) * pa >= 0.5) {
                        return BackdropLuma{ has_bg: true, luma: 0.5 * (linY(g.start_color) + linY(g.end_color)), };
                    }
                } else if (fc := st.bg) {
                    if (fc.a * pa >= 0.5) return BackdropLuma{ has_bg: true, luma: linY(fc) };
                } else if (isButtonKind(pk) && pa >= 0.5) {
                    return BackdropLuma{};
                }
            }
        }
        cur = decl.parent.buf[p];
    }
    return BackdropLuma{};
}

fn findIconSpec(icons: []const IconAt, node: usize, cursor: *usize): IconSpec? {
    const n = icons.len;
    if (n == 0) return null;
    if (cursor.* > 0 && (cursor.* >= n || (icons[cursor.*].node as usize) > node)) cursor.* = 0;
    while (cursor.* < n && (icons[cursor.*].node as usize) < node) { cursor.* += 1; }
    if (cursor.* < n && (icons[cursor.*].node as usize) == node) return icons[cursor.*].spec;
    return null;
}

fn findImageId(images: []const ImageAt, node: usize, cursor: *usize): ImageId? {
    const n = images.len;
    while (cursor.* < n && (images[cursor.*].node as usize) < node) { cursor.* += 1; }
    if (cursor.* < n && (images[cursor.*].node as usize) == node) {
        const img = images[cursor.*].image;
        if (!img.isNone() && !img.isExternal()) return img;
    }
    return null;
}

fn findTextSlide(slides: []const TextSlide, node: usize, cursor: *usize): SlideTriple {
    const n = slides.len;
    if (n == 0) return SlideTriple{};
    if (cursor.* > 0 && (cursor.* >= n || (slides[cursor.*].node as usize) > node)) cursor.* = 0;
    while (cursor.* < n && (slides[cursor.*].node as usize) < node) { cursor.* += 1; }
    if (cursor.* < n && (slides[cursor.*].node as usize) == node) {
        const s = slides[cursor.*];
        return SlideTriple{ dx: s.dx, dy: s.dy, fade_y: s.fade_y };
    }
    return SlideTriple{};
}

fn snapshotFadeContent(
    decl: &Decl, i: usize, icon_ix: *usize, slide_ix: *usize, shown: *Shown,
): void ! RaiiColError {
    const tl = decl.text_len.buf[i]; const k = decl.kind.buf[i];
    const is_text_or_btn = switch (k) { .Text, .Button => true, else => false };
    if (is_text_or_btn) {
        const is_btn = isButtonKind(k); let flags: u8 = 0; let is_field = false;
        if (is_btn) {
            const info = fieldMarkInfo(decl, i);
            is_field = info.any;
            if (info.any) flags |= FADE_TEXT_FIELD;
            if (info.placeholder) flags |= FADE_TEXT_PLACEHOLDER;
            if (info.multiline) flags |= FADE_TEXT_MULTILINE;
        }
        if (tl == 0 && !is_field) return;
        let off: u32 = 0;
        if (tl > 0) {
            off = shown.pushFadeBytes(decl.bytes.asSlice(), decl.text_at.buf[i] as usize, tl as usize) ?? return;
        }
        const bg = resolveFadeBackdrop(decl, shown, i, is_btn);
        if (bg.has_bg) flags |= FADE_TEXT_BACKDROP;
        const sl = findTextSlide(decl.slides.asSlice(), i, slide_ix);
        shown.fade_texts.push(FadeText{
            node: i as u32, byte_off: off, byte_len: tl, font: decl.font.buf[i], flags: flags,
            backdrop_luma: bg.luma, slide_dx: sl.dx, slide_dy: sl.dy, slide_fade_y: sl.fade_y,
        })?;
    } else if (tl > 0 && (switch (k) { .Icon => true, else => false })) {
        const spec = findIconSpec(decl.icons.asSlice(), i, icon_ix) ?? return;
        if (spec.kind == IconKind.Prewarm) return;
        const off = shown.pushFadeBytes(decl.bytes.asSlice(), decl.text_at.buf[i] as usize, tl as usize) ?? return;
        shown.fade_icons.push(FadeIcon{ node: i as u32, byte_off: off, byte_len: tl, spec: spec })?;
    }
}

fn pickStateOpacity(st: Style, state: u8, base: f32): f32 {
    const is_pressed = (state & (PRESS | FOCUS)) != 0;
    const is_hovered = (state & HOVER) != 0;
    if (is_pressed) {
        if (po := st.pressed_opacity) return clamp01(po);
        if (ho := st.hover_opacity) return clamp01(ho);
    } else if (is_hovered) { if (ho := st.hover_opacity) return clamp01(ho); } return base;
}

fn hoverOwnerOf(decl: &Decl, meta: &RouteMeta, i: usize, n: usize): usize {
    const p0 = decl.parent.buf[i]; const p0_ix: usize = p0 as usize;
    if (p0 == NO_NODE || p0_ix >= i || p0_ix >= n) return n;
    let cur = p0_ix; let prev = i;
    while (cur < n && cur < prev) {
        if (isClickableNode(decl, meta, cur, decl.kind.buf[cur])) return cur;
        const next = decl.parent.buf[cur];
        if (next == NO_NODE) return p0_ix;
        prev = cur;
        cur = next as usize;
    }
    return p0_ix;
}

fn resolveIdIx(decl: &Decl, id: Id, n: usize): usize {
    if (id.isNone() || n == 0) return n;
    if (k := decl.find(id)) { const ku: usize = k as usize; return if (ku < n) ku else n; } return n;
}

fn inheritHoverBits(decl: &Decl, meta: &RouteMeta, i: usize, n: usize, hover_ix: usize, press_ix: usize): u8 {
    const owner = hoverOwnerOf(decl, meta, i, n);
    if (owner >= n) return 0;
    const raw_end: usize = decl.end_idx.buf[owner] as usize;
    const end_row: usize = if (raw_end < n) raw_end else n;
    let bits: u8 = 0;
    if (hover_ix >= owner && hover_ix < end_row) bits |= HOVER;
    if (press_ix >= owner && press_ix < end_row) bits |= PRESS;
    return bits;
}

fn subtreeSameLayer(decl: &Decl, i: usize, end_i: usize, root_ov: bool, any_overlay: bool): bool {
    if (root_ov || !any_overlay) return true;
    let j = i + 1;
    while (j < end_i) : (j += 1) { if (decl.isOverlay(j)) return false; } return true;
}

fn resolveHoverNode(
    decl: &Decl, meta: &RouteMeta, eph: &Ephemera,
    st: Style, i: usize, limit: usize, base_op: f32, p_alpha: f32, show_focus: bool,
    hover_ix: *usize, press_ix: *usize,
): HoverResolveResult {
    const inh = st.inherit_hover;
    const has_hop = st.hover_opacity != null || st.pressed_opacity != null;
    const has_fx = inh || has_hop;
    let node_state = eph.state(decl.id.buf[i]);
    let eff_op = base_op; const max_u = std.math.maxInt(usize);
    if (has_fx) {
        if (inh) {
            if (hover_ix.* == max_u) hover_ix.* = resolveIdIx(decl, eph.hover, limit);
            if (press_ix.* == max_u) press_ix.* = resolveIdIx(decl, eph.press, limit);
            node_state |= inheritHoverBits(decl, meta, i, limit, hover_ix.*, press_ix.*);
        }
        if (has_hop) { eff_op = pickStateOpacity(st, paintState(node_state, show_focus), base_op); } }
            return HoverResolveResult{
        node_state: node_state, alpha: p_alpha * st.opacity_window.apply(eff_op), has_fx: has_fx,
        has_hop: has_hop,
    };
}

/// True when `eph.focus` should display visible focus chrome (outset ring and focused fill):
/// always for keyboard/programmatic focus, and for pointer focus only on enabled editable fields.
pub fn focusIsVisible(decl: &Decl, meta: &RouteMeta, eph: &Ephemera): bool {
    if (eph.focus.isNone()) return false;
    if (!eph.pointer_focus) return true;
    const node = decl.find(eph.focus) ?? return false;
    const i: usize = node as usize;
    if (i >= decl.len() || !isButtonKind(decl.kind.buf[i])) return false;
    if (hasAnyDisabled(decl, meta) && isDisabledNode(decl, meta, i)) return false;
    const ff = nodeFieldFlags(decl, meta, i);
    if (ff.read_only) return false;
    return ff.is_field;
}

// ============================================================================
// Canvas Drift, Stroke Scaling, Live Canvas & Triangle Resolution (Phase 3b)
// ============================================================================

/// Evaluates `CanvasDrift` on stroke `st` at time `t_ns`.
pub fn driftedStroke(st: StrokeInst, drift: CanvasDrift, t_ns: u64): StrokeInst {
    switch (drift) {
        .Still => return st,
        .Slide period_ns => {
            if (period_ns == 0) return st;
            const phase: f32 = ((t_ns % period_ns) as f32) / (period_ns as f32);
            const a0: f32 = @floatCast(st.arc[0]);
            return StrokeInst{ ctrl: st.ctrl, end_w: st.end_w, arc: [@floatCast(a0 + phase), st.arc[1], st.arc[2], st.arc[3]], ink: st.ink, meta: st.meta };
        },
        .Fill period_ns => {
            if (period_ns == 0) return st;
            const phase: f32 = ((t_ns % period_ns) as f32) / (period_ns as f32);
            const a1: f32 = @floatCast(st.arc[1]);
            return StrokeInst{ ctrl: st.ctrl, end_w: st.end_w, arc: [st.arc[0], @floatCast(a1 * phase), st.arc[2], st.arc[3]], ink: st.ink, meta: st.meta };
        },
        .Spin rad_per_s => {
            if (!isFiniteF32(rad_per_s) || rad_per_s == 0.0) return st;
            const sec: f32 = ((t_ns % 60_000_000_000) as f32) / 1_000_000_000.0;
            const delta: f32 = rad_per_s * sec;
            const a0: f32 = @floatCast(st.arc[0]);
            return StrokeInst{ ctrl: st.ctrl, end_w: st.end_w, arc: [@floatCast(a0 + delta), st.arc[1], st.arc[2], st.arc[3]], ink: st.ink, meta: st.meta };
        },
        .Breathe spec => {
            if (spec.period_ns == 0) return st;
            const phase: f32 = ((t_ns % spec.period_ns) as f32) / (spec.period_ns as f32);
            const wave: f32 = 0.5 - 0.5 * @cos(phase * 6.2831855);
            const lo = clamp01(spec.low);
            return strokeScaleAlpha(st, lo + (1.0 - lo) * wave);
        },
    }
}

/// Scales a node-local `StrokeInst` by `(sx, sy)`.
pub fn scaleStroke(st: StrokeInst, sx: f32, sy: f32): StrokeInst {
    const s_avg: f32 = 0.5 * (absF32(sx) + absF32(sy));
    if (st.meta[3] == STROKE_ARC) {
        return StrokeInst{
            ctrl: [st.ctrl[0] * sx, st.ctrl[1] * sy, st.ctrl[2], st.ctrl[3]],
            end_w: [st.end_w[0] * s_avg, st.end_w[1], st.end_w[2] * s_avg, st.end_w[3]], arc: st.arc,
            ink: st.ink, meta: st.meta,
        };
    }
    return StrokeInst{
        ctrl: [st.ctrl[0] * sx, st.ctrl[1] * sy, st.ctrl[2] * sx, st.ctrl[3] * sy],
        end_w: [st.end_w[0] * sx, st.end_w[1] * sy, st.end_w[2] * s_avg, st.end_w[3]], arc: st.arc, ink: st.ink,
        meta: st.meta,
    };
}

fn sameClipPair(a_clip: Rect, a_radii: [4]f32, clip_r: Rect, radii: [4]f32): bool {
    const ax: u32 = @bitCast(a_clip.x); const bx: u32 = @bitCast(clip_r.x);
    const ay: u32 = @bitCast(a_clip.y); const by: u32 = @bitCast(clip_r.y);
    const aw: u32 = @bitCast(a_clip.w); const bw: u32 = @bitCast(clip_r.w);
    const ah: u32 = @bitCast(a_clip.h); const bh: u32 = @bitCast(clip_r.h);
    const ar0: u32 = @bitCast(a_radii[0]); const br0: u32 = @bitCast(radii[0]);
    const ar1: u32 = @bitCast(a_radii[1]); const br1: u32 = @bitCast(radii[1]);
    const ar2: u32 = @bitCast(a_radii[2]); const br2: u32 = @bitCast(radii[2]);
    const ar3: u32 = @bitCast(a_radii[3]); const br3: u32 = @bitCast(radii[3]);
    return ax == bx && ay == by && aw == bw && ah == bh && ar0 == br0 && ar1 == br1 && ar2 == br2 && ar3 == br3;
}

fn pushShownRoundedClip(shown: *Shown, clip_r: Rect, radii: [4]f32): u32 ! RaiiColError {
    if (isNoClip(clip_r)) return NO_CLIP;
    const n = shown.clips.len;
    const zero_r: [4]f32 = [0.0, 0.0, 0.0, 0.0];
    if (shown.clip_slot_radii.len > n) shown.clip_slot_radii.truncate(n);
    while (shown.clip_slot_radii.len < n) { shown.clip_slot_radii.push(zero_r)?; }
    if (n > 0) {
        const last = n - 1;
        if (sameClipPair(shown.clips.buf[last], shown.clip_slot_radii.buf[last], clip_r, radii)) return last as u32;
        let i: usize = 0;
        while (i < last) : (i += 1) {
            if (sameClipPair(shown.clips.buf[i], shown.clip_slot_radii.buf[i], clip_r, radii)) return i as u32;
        }
    }
    const ix: u32 = n as u32;
    shown.clips.push(clip_r)?; shown.clip_slot_radii.push(radii)?;
    return ix;
}

fn clipLocalScaled(parent: Rect, parent_r: [4]f32, raw: Rect, at: Rect, sx: f32, sy: f32): ClipBox {
    if (isNoClip(raw)) return ClipBox{ rect: parent, radii: parent_r };
    const local = scaleRectXy(raw, sx, sy).offset(at.x, at.y);
    return clipRoundedTo(parent, parent_r, local, [0.0, 0.0, 0.0, 0.0]);
}

fn emitCanvasRec(
    decl: &Decl,
    rec: CanvasRec, t_ns: u64, node_ov: bool, rec_ov: bool,
    shown: *Shown,
): void ! RaiiColError {
    const node: usize = rec.node as usize;
    if (node >= shown.presented.len) return;
    const at = shown.presented.buf[node]; const has_style = node < shown.style.len;
    const own_clip = decl.clipsChildren(node) || (has_style && shown.style.buf[node].clip_children);
    const base_r = shown.clipRadiiAt(node);
    let cb = ClipBox{ rect: shown.clip.buf[node], radii: base_r };
    if (own_clip) {
        if (has_style) {
            const inner_cb = innerClipBox(shown.style.buf[node], at);
            cb = clipRoundedTo(shown.clip.buf[node], base_r, inner_cb.rect, inner_cb.radii);
        } else { cb = clipRoundedTo(shown.clip.buf[node], base_r, at, [0.0, 0.0, 0.0, 0.0]); }
    }
    const alpha_v = clamp01(shown.alpha.buf[node]);
    const start_out: u32 = shown.live.len as u32;
    const scale = shown.scaleAt(node); const scale_y = shown.scaleYAt(node);
    const visible = alpha_v > 0.0
        && (isNoClip(cb.rect) || (cb.rect.w > 0.0 && cb.rect.h > 0.0))
        && isFiniteF32(scale) && isFiniteF32(scale_y);
    const clip_ix: u32 = if (visible) (pushShownRoundedClip(shown, cb.rect, cb.radii)?) else NO_CLIP;
    if (visible) {
        let i: usize = rec.start_idx as usize; const end_i: usize = rec.end_idx as usize;
        while (i < end_i && i < decl.strokes.len) : (i += 1) {
            let moved = if (rec.drifts && i < decl.drift.len) driftedStroke(decl.strokes.buf[i], decl.drift.buf[i], t_ns)
                else decl.strokes.buf[i];
            if (scale != 1.0 || scale_y != 1.0) moved = scaleStroke(moved, scale, scale_y);
            const raw_clip = if (i < decl.canvas_clip.len) decl.canvas_clip.buf[i] else Rect.zero();
            const no_local = isNoClip(raw_clip);
            const eff_cb = clipLocalScaled(cb.rect, cb.radii, raw_clip, at, scale, scale_y);
            if (strokeInClip(moved, at.x, at.y, eff_cb.rect)) {
                let ix: u32 = NO_CLIP;
                if (no_local) {
                    ix = clip_ix;
                } else if (isNoClip(eff_cb.rect) || (eff_cb.rect.w > 0.0 && eff_cb.rect.h > 0.0)) {
                    ix = pushShownRoundedClip(shown, eff_cb.rect, eff_cb.radii)?;
                }
                shown.live.push(strokeStyled(moved, ix, alpha_v, node_ov))?;
            }
        }
    }
    shown.lives.push(CanvasRec{
        node: rec.node, start_idx: start_out, end_idx: shown.live.len as u32, live: true, drifts: rec.drifts,
        clip: cb.rect, clip_ix: clip_ix, alpha: alpha_v, overlay: rec_ov, dropped: rec.dropped,
    })?;
}

/// Phase 3b: resolves declared canvases into `shown.live` / `shown.lives`, ordering base canvases
/// strictly before overlay canvases.
pub fn paintLive(decl: &Decl, t_ns: u64, shown: *Shown): void ! RaiiColError {
    if (decl.canvases.len == 0) return;
    let any_ov = false; const cs = decl.canvases.asSlice(); let i: usize = 0;
    while (i < cs.len) : (i += 1) {
        const rec = cs[i]; const node: usize = rec.node as usize;
        if (node < shown.presented.len) {
            const node_ov = shown.style.buf[node].overlay;
            const rec_ov = node_ov || rec.overlay;
            if (rec_ov) { any_ov = true; } else { emitCanvasRec(decl, rec, t_ns, false, false, shown)?; } } }
                if (any_ov) {
        i = 0;
        while (i < cs.len) : (i += 1) {
            const rec = cs[i]; const node: usize = rec.node as usize;
            if (node < shown.presented.len) {
                const node_ov = shown.style.buf[node].overlay;
                const rec_ov = node_ov || rec.overlay;
                if (rec_ov) emitCanvasRec(decl, rec, t_ns, node_ov, true, shown)?;
            }
        }
    }
}

/// Resolves declared local triangles into `shown.tris` / `shown.tri_nodes` clipped to node bounds.
pub fn resolveTris(decl: &Decl, shown: *Shown): void ! RaiiColError {
    if (decl.tris.len == 0) return;
    const ts = decl.tris.asSlice(); let i: usize = 0;
    while (i < ts.len) : (i += 1) {
        const ta = ts[i]; const node: usize = ta.node as usize;
        if (node >= shown.presented.len) continue;
        const alpha_v = clamp01(shown.alpha.buf[node]);
        if (!(alpha_v > 0.0)) continue;
        const at = shown.presented.buf[node]; const base_r = shown.clipRadiiAt(node);
        const eff_cb = clipLocalScaled(shown.clip.buf[node], base_r, ta.clip, at, shown.scaleAt(node), shown.scaleYAt(node));
        if (!triInClip(ta.tri, at.x, at.y, eff_cb.rect)) continue;
        const clip_ix = pushShownRoundedClip(shown, eff_cb.rect, eff_cb.radii)?;
        const node_ov = shown.style.buf[node].overlay;
        const flags: u32 = if (node_ov) (ta.tri.meta[1] | QUAD_OVERLAY) else ta.tri.meta[1];
        const out_tri = TriInst{
            a: ta.tri.a, b: ta.tri.b, c: ta.tri.c, ink_a: ta.tri.ink_a, ink_b: ta.tri.ink_b,
            ink_c: ta.tri.ink_c, meta: [clip_ix, flags, ta.tri.meta[2], ta.tri.meta[3]],
        };
        shown.tris.push(out_tri)?; shown.tri_nodes.push(ta.node)?;
    }
}

// ============================================================================
// Phase 3 Commit (`commit`)
// ============================================================================

/// Phase 3 seals `Shown` at present time `t_ns`. Propagates parent `(dx, dy, alpha)`, clip,
/// overscroll stretch, non-uniform scale_xy, rotation/group-opacity card slots, exit ghosts,
/// live canvases, surfaces, and triangles in one pre-order pass.
pub fn commit(
    decl: &Decl, laid: &Laid, meta: &RouteMeta, eph: &Ephemera, prev: &Shown, motion: *Tracks,
    kind: FrameKind, t_ns: u64,
    shown: *Shown,
): void ! RaiiColError {
    const n = decl.len();
    const instant = motion.pref == MotionPref.Instant
        && motion.items.len == 0
        && motion.handoffs.len == 0
        && (prev.exiting_from as usize) == prev.id.len;
    const animate = !instant && kind.isRebuildMsg();
    if (animate) {
        startTracks(decl, laid, prev, motion, t_ns)?;
    } else { motion.reviveReturning(decl, prev)?; }
    shown.clear();
    shown.viewport_w = laid.viewport_w; shown.viewport_h = laid.viewport_h; shown.cell_medium = laid.isCellMedium();
    if (fs := prev.field_scroll) {
        if (eph.focus.eql(fs.id)) {
            if (caret := eph.caret) { if (caret.field.eql(fs.id)) shown.field_scroll = prev.field_scroll; } } }
                const show_focus = focusIsVisible(decl, meta, eph);
    shown.focus_visible = show_focus;
    if (n > 0) shown.style.reserve(n)?;
    const restoring = motion.morph.pending && motion.pref != MotionPref.Instant;
    const tracked = motion.items.len != 0 || restoring;
    const any_overlay = decl.has_overlay; const any_scale_xy = eph.scale_xy_len > 0;
    let p_stack: [32]ParentCache = [ParentCache{}; 32];
    let p_sp: usize = 0; let fade_icon_ix: usize = 0; let fade_img_ix: usize = 0; let fade_img_stamp: u64 = 0;
    let fade_slide_ix: usize = 0;
    let hover_ix: usize = std.math.maxInt(usize);
    let press_ix: usize = std.math.maxInt(usize);
    let any_hover_fx = false; let any_state_opacity = false;
    const rot_picks = if (shown.rotation_supported) collectRotations(decl, motion, t_ns) else RotationPicks{};
    let i: usize = 0;
    while (i < n) : (i += 1) {
        const id = decl.id.buf[i]; const l = laid.target.buf[i]; const p_node = decl.parent.buf[i];
        while (p_sp > 0 && (p_stack[p_sp - 1].end_row as usize) <= i) { p_sp -= 1; }
        let p_dx: f32 = 0.0; let p_dy: f32 = 0.0; let p_list_dy: f32 = 0.0; let p_alpha: f32 = 1.0;
        let p_clip = Rect.zero();
        let p_clip_radii: [4]f32 = [0.0, 0.0, 0.0, 0.0];
        let p_stretch: f32 = 1.0; let p_anchor_y: f32 = 0.0; let p_stretch_x: f32 = 1.0; let p_anchor_x: f32 = 0.0;
        let p_child_sx: f32 = 1.0; let p_child_sy: f32 = 1.0; let p_child_ax: f32 = 0.0; let p_child_ay: f32 = 0.0;
        if (p_node != NO_NODE) {
            if (p_sp > 0 && p_stack[p_sp - 1].node == p_node) {
                const pc = p_stack[p_sp - 1];
                p_dx = pc.dx;
                p_dy = pc.dy;
                p_list_dy = pc.list_dy;
                p_alpha = pc.alpha;
                p_clip = pc.clip;
                p_clip_radii = pc.radii;
                p_stretch = pc.stretch;
                p_anchor_y = pc.anchor_y;
                p_stretch_x = pc.stretch_x;
                p_anchor_x = pc.anchor_x;
                p_child_sx = pc.child_sx;
                p_child_sy = pc.child_sy;
                p_child_ax = pc.child_ax;
                p_child_ay = pc.child_ay;
            } else {
                const p_ix: usize = p_node as usize; const p_pres = shown.presented.buf[p_ix];
                p_dx = p_pres.x - laid.target.buf[p_ix].x;
                p_dy = p_pres.y - laid.target.buf[p_ix].y;
                const prev_list_dy = laid.target.buf[p_ix].y - shown.laid.buf[p_ix].y;
                p_list_dy = if (isFiniteF32(prev_list_dy)) prev_list_dy else 0.0;
                const is_scroll = isScrollKind(decl.kind.buf[p_ix]);
                const is_list = isListKind(decl.kind.buf[p_ix]);
                let p_scroll_y: f32 = 0.0;
                if (is_scroll || is_list) {
                    p_scroll_y = eph.scrollAt(decl.id.buf[p_ix], t_ns).x;
                    p_dy = p_dy - p_scroll_y;
                    const p_scroll_x = eph.scrollAtX(decl.id.buf[p_ix], t_ns).x;
                    p_dx = p_dx - p_scroll_x;
                    if (is_list) p_list_dy = p_list_dy + p_scroll_y;
                }
                p_alpha = shown.alpha.buf[p_ix];
                const clips = decl.clipsChildren(p_ix) || is_scroll || is_list;
                let p_inner = p_pres;
                if (clips) {
                    const icb = innerClipBox(shown.style.buf[p_ix], p_pres);
                    p_inner = icb.rect;
                    const ncb = clipRoundedTo(shown.clip.buf[p_ix], shown.clipRadiiAt(p_ix), icb.rect, icb.radii);
                    p_clip = ncb.rect;
                    p_clip_radii = ncb.radii;
                } else { p_clip = shown.clip.buf[p_ix]; p_clip_radii = shown.clipRadiiAt(p_ix); }
                const wants_stretch = decl.overscroll(p_ix) == Overscroll.Stretch;
                const fade_cap: u8 = if (is_scroll) decl.scrollFadeTop(p_ix) else 0;
                if (wants_stretch || fade_cap > 0) {
                    const st: f32 = if (wants_stretch && (is_scroll || is_list)) eph.stretchAt(decl.id.buf[p_ix], t_ns) else 0.0;
                    const stx: f32 = if (wants_stretch && clips) eph.stretchXAt(decl.id.buf[p_ix], t_ns) else 0.0;
                    const fade_top: f32 = if (fade_cap > 0 && isFiniteF32(p_scroll_y) && p_scroll_y > 0.001)
                        minF32(p_scroll_y, fade_cap as f32) else 0.0;
                    let out_top: f32 = 0.0; let out_bot: f32 = 0.0;
                    if (st != 0.0) {
                        const o = eph.stretchOutsetAt(decl.id.buf[p_ix]);
                        out_top = if (fade_top > 0.0) 0.0 else o.top;
                        out_bot = o.bottom;
                    }
                    const base_bot = p_inner.y + p_inner.h;
                    let sr = p_inner; let sr_bot = base_bot;
                    if (out_top > 0.0 || out_bot > 0.0) {
                        const sy = p_inner.y - out_top; const sh = p_inner.h + out_top + out_bot;
                        const sb = base_bot + out_bot;
                        if (isFiniteF32(sy) && isFiniteF32(sh) && sh > 0.0 && isFiniteF32(sb) && isFiniteF32(sy + sh)) {
                            sr = Rect.init(p_inner.x, sy, p_inner.w, sh);
                            sr_bot = sb;
                        }
                    }
                    let use_card = false;
                    if (st != 0.0 || stx != 0.0 || fade_top > 0.0) {
                        const first_child = p_ix + 1;
                        const end_child: usize = decl.end_idx.buf[p_ix] as usize;
                        if (sk := shown.cardAtRoot(first_child)) {
                            if (shown.card_slots[sk].end_row == end_child && shown.card_slots[sk].isStretch()) {
                                use_card = true;
                            }
                        } else if (shown.rotation_supported && p_alpha > 0.0
                            && i == first_child && first_child < end_child && end_child <= n
                            && shown.cardCanClaim(first_child, end_child)
                            && !yieldsToRotation(rot_picks, first_child, end_child, shown.card_len as usize)
                            && p_inner.w > 0.0 && p_inner.h > 0.0 && p_clip.w > 0.0 && p_clip.h > 0.0
                            && isFiniteF32(st) && isFiniteF32(stx) && cardRectFits(sr, eph.pixel_scale)) {
                            use_card = shown.cardPush(CardSlot{
                                start_row: first_child, end_row: end_child, key: decl.id.buf[p_ix].bits,
                                stretch_x: stx, stretch_y: st, stretch_fade_top: fade_top,
                                stretch_overlay: shown.style.buf[p_ix].overlay, stretch_rect: sr,
                                stretch_clip: p_clip, stretch_clip_radii: p_clip_radii,
                            });
                        }
                    }
                    if (!use_card && wants_stretch) {
                        if (st > 0.0 && isFiniteF32(st)) {
                            p_stretch = 1.0 + st;
                            p_anchor_y = sr.y;
                        } else if (st < 0.0 && isFiniteF32(st)) { p_stretch = 1.0 - st; p_anchor_y = sr_bot; }
                        if (stx > 0.0 && isFiniteF32(stx)) {
                            p_stretch_x = 1.0 + stx;
                            p_anchor_x = p_inner.x;
                        } else if (stx < 0.0 && isFiniteF32(stx)) {
                            p_stretch_x = 1.0 - stx;
                            p_anchor_x = p_inner.x + p_inner.w;
                        }
                    }
                }
                if (any_scale_xy) {
                    if (psxy := eph.scaleXyAt(decl.id.buf[p_ix])) {
                        if (psxy.child_sx != 1.0) {
                            p_child_sx = psxy.child_sx;
                            p_child_ax = p_pres.x + p_pres.w * psxy.child_anchor_x;
                        }
                        if (psxy.child_sy != 1.0) {
                            p_child_sy = psxy.child_sy;
                            p_child_ay = p_pres.y + p_pres.h * psxy.child_anchor_y;
                        }
                    }
                }
                const p_end = decl.end_idx.buf[p_ix];
                if (p_sp < PARENT_CACHE_CAP && (p_end as usize) > i + 1) {
                    p_stack[p_sp] = ParentCache{
                        node: p_node, end_row: p_end, dx: p_dx, dy: p_dy, list_dy: p_list_dy, alpha: p_alpha,
                        clip: p_clip, radii: p_clip_radii, stretch: p_stretch, anchor_y: p_anchor_y,
                        stretch_x: p_stretch_x, anchor_x: p_anchor_x, child_sx: p_child_sx,
                        child_sy: p_child_sy, child_ax: p_child_ax, child_ay: p_child_ay,
                    };
                    p_sp += 1;
                }
            }
        }
        const dx: f32 = if (tracked) decl.styleOf(i).direction.horizontal(motion.at(id, Prop.X, t_ns).x) else 0.0;
        const dy: f32 = if (tracked) motion.at(id, Prop.Y, t_ns).x else 0.0;
        shown.id.push(id)?; shown.kind.push(decl.kind.buf[i])?;
        const shifted_y = l.y - p_list_dy;
        const shown_laid = if (p_list_dy != 0.0 && isFiniteF32(shifted_y)) Rect.init(l.x, shifted_y, l.w, l.h) else l;
        shown.laid.push(shown_laid)?;
        let r = Rect.init(l.x + p_dx + dx, l.y + p_dy + dy, l.w, l.h);
        if (motion.stretching) {
            r.w = nonnegF32(l.w + motion.at(id, Prop.OffsetW, t_ns).x);
            r.h = nonnegF32(l.h + motion.at(id, Prop.OffsetH, t_ns).x);
        }
        shown.style.push(decl.styleOf(i))?;
        let parent_scale: f32 = if (p_node == NO_NODE) 1.0 else shown.scaleAt(p_node as usize);
        let parent_scale_y: f32 = if (p_node == NO_NODE) 1.0 else shown.scaleYAt(p_node as usize);
        if (parent_scale != 1.0) { r.x += (r.x - shown.presented.buf[p_node as usize].x) * (parent_scale - 1.0); }
        if (parent_scale_y != 1.0) { r.y += (r.y - shown.presented.buf[p_node as usize].y) * (parent_scale_y - 1.0); }
        if (p_stretch_x != 1.0) {
            r.x = p_anchor_x + (r.x - p_anchor_x) * p_stretch_x;
            parent_scale *= p_stretch_x;
        }
        if (p_stretch != 1.0) {
            const dy_st = (r.y - p_anchor_y) * (p_stretch - 1.0);
            if (isFiniteF32(dy_st) && isFiniteF32(r.y + dy_st)) r.y += dy_st;
            parent_scale_y *= p_stretch;
        }
        if (p_child_sx != 1.0) { r.x = p_child_ax + (r.x - p_child_ax) * p_child_sx; parent_scale *= p_child_sx; }
        if (p_child_sy != 1.0) { r.y = p_child_ay + (r.y - p_child_ay) * p_child_sy; parent_scale_y *= p_child_sy; }
        if (shown.rotation_supported && (shown.card_len as usize) < MAX_CARDS) {
            let angle = shown.style.buf[i].rotation;
            if (tracked) angle = motion.value(id, Prop.Rotation, angle, t_ns).x;
            const end_i: usize = decl.end_idx.buf[i] as usize;
            if (validRotation(angle, shown.style.buf[i].anchor_x, shown.style.buf[i].anchor_y)
                && end_i <= n
                && shown.cardPush(CardSlot{ start_row: i, end_row: end_i, key: id.bits }))
            {
                shown.style.buf[i].rotation = angle;
            } else { shown.style.buf[i].rotation = 0.0; }
        } else { shown.style.buf[i].rotation = 0.0; }
        const local_scale = shown.style.buf[i].scale;
        const scale = if (tracked) nonnegF32(motion.value(id, Prop.Scale, local_scale, t_ns).x) else local_scale;
        let total = parent_scale * scale; let total_y = parent_scale_y * scale;
        if (scale != 1.0) {
            r.x += r.w * parent_scale * (1.0 - scale) * shown.style.buf[i].anchor_x;
            r.y += r.h * parent_scale_y * (1.0 - scale) * shown.style.buf[i].anchor_y;
        }
        if (any_scale_xy) {
            if (sxy := eph.scaleXyAt(id)) {
                if (sxy.sx != 1.0) { r.x += r.w * total * (1.0 - sxy.sx) * sxy.anchor_x; total *= sxy.sx; }
                if (sxy.sy != 1.0) { r.y += r.h * total_y * (1.0 - sxy.sy) * sxy.anchor_y; total_y *= sxy.sy; }
                shown.recordScaleOrigin(i as u32, scale, ScaleXy{
                    sx: sxy.sx, sy: sxy.sy, child_sx: sxy.child_sx, child_sy: sxy.child_sy,
                    anchor_x: sxy.anchor_x, anchor_y: sxy.anchor_y,
                });
            }
        }
        r.w *= total;
        r.h *= total_y;
        shown.scales.push(total)?; shown.scales_y.push(total_y)?; shown.presented.push(r)?; shown.clip.push(p_clip)?;
        shown.clip_radii.push(p_clip_radii)?;
        let op = shown.style.buf[i].opacity;
        const cur_fade = shown.style.buf[i].fade_exit;
        const own_tr = shown.style.buf[i].transition;
        const snap_fade = switch (own_tr) { .Snap => true, else => false };
        let inherit_ov = false;
        let next_fade = if (snap_fade) false else cur_fade;
        if (p_node != NO_NODE) {
            const p_ix: usize = p_node as usize;
            if (any_overlay && !shown.style.buf[i].overlay && shown.style.buf[p_ix].overlay) { inherit_ov = true; }
            if (!snap_fade && (cur_fade || shown.style.buf[p_ix].fade_exit)) {
                next_fade = !decl.snapsChildren(p_ix);
            }
        }
        let exit_tr = Transition.Inherit;
        if (next_fade) {
            exit_tr = own_tr;
            const is_inh = switch (own_tr) { .Inherit => true, else => false };
            if (is_inh && p_node != NO_NODE) exit_tr = shown.exit_transition.buf[p_node as usize];
        } else if (cur_fade && snap_fade) { exit_tr = Transition.Snap; } shown.exit_transition.push(exit_tr)?;
        const has_pad = decl.pad.buf[i].specified;
        if (tracked || motion.styling || inherit_ov || next_fade != cur_fade || has_pad
            || total != 1.0 || total_y != 1.0) {
            let st_mut = shown.style.buf[i];
            if (tracked) { op = motion.opacity(id, op, t_ns).x; st_mut.opacity = op; }
            if (has_pad) st_mut.pad = decl.pad.buf[i];
            if (motion.styling) motion.surfaceAt(id, *st_mut, t_ns);
            if (total != 1.0) {
                st_mut.shadow_blur *= total;
                st_mut.radius *= total;
                st_mut.border_w *= total;
                if (c := st_mut.radii) {
                    st_mut.radii = CornerRadii{ tl: c.tl * total, tr: c.tr * total, br: c.br * total, bl: c.bl * total };
                }
                st_mut.pad.left *= total;
                st_mut.pad.right *= total;
            }
            if (total_y != 1.0) {
                st_mut.shadow_dy *= total_y;
                st_mut.pad.top *= total_y;
                st_mut.pad.bottom *= total_y;
            }
            if (inherit_ov) { st_mut.overlay = true; st_mut.frost = 0.0; }
            if (next_fade != cur_fade) st_mut.fade_exit = next_fade;
            shown.style.buf[i] = st_mut;
        }
        const hr = resolveHoverNode(decl, meta, eph, shown.style.buf[i], i, n, op, p_alpha, show_focus, *hover_ix, *press_ix);
        if (hr.has_fx) any_hover_fx = true;
        if (hr.has_hop) any_state_opacity = true;
        let pushed_alpha = hr.alpha;
        if (shown.rotation_supported && shown.style.buf[i].group_opacity && hr.alpha > 0.001 && hr.alpha < 0.999) {
            const end_i: usize = decl.end_idx.buf[i] as usize;
            let share_k: usize? = null;
            if (ek := shown.cardAtRoot(i)) { if (!shown.card_slots[ek].isStretch()) share_k = ek; }
                const can_group = (share_k != null || (shown.cardCanClaim(i, end_i)
                && !yieldsToRotation(rot_picks, i, end_i, shown.card_len as usize))) && end_i > i + 1 && end_i <= n
                && cardRectFits(r, eph.pixel_scale) && isFiniteF32(shown.style.buf[i].anchor_x)
                && isFiniteF32(shown.style.buf[i].anchor_y)
                && (isNoClip(p_clip) || (p_clip.w > 0.0 && p_clip.h > 0.0))
                && subtreeSameLayer(decl, i, end_i, shown.style.buf[i].overlay, any_overlay);
            if (can_group) {
                if (ek := share_k) {
                    shown.cardSetGroupAlpha(ek, hr.alpha);
                    pushed_alpha = 1.0;
                } else if (shown.cardPush(CardSlot{ start_row: i, end_row: end_i, key: id.bits, group_alpha: hr.alpha })) {
                    pushed_alpha = 1.0;
                }
            }
        }
        shown.alpha.push(pushed_alpha)?; shown.state.push(hr.node_state)?;
        if (show_focus && hr.alpha > 0.0 && shown.style.buf[i].focus_for.eql(eph.focus)) {
            shown.focus_anchor = i as u32;
        }
        if (next_fade) {
            if (isGhostableKind(decl.kind.buf[i])) {
                shown.fade_exit_count += 1;
                snapshotFadeContent(decl, i, *fade_icon_ix, *fade_slide_ix, shown)?;
            } else if (switch (decl.kind.buf[i]) { .Spacer => true, else => false }) {
                if (image := findImageId(decl.images.asSlice(), i, *fade_img_ix)) {
                    if (fade_img_stamp == 0) fade_img_stamp = nextImageStamp();
                    shown.fade_exit_count += 1;
                    shown.fade_images.push(FadeImage{ node: i as u32, image: image, stamp: fade_img_stamp })?;
                }
            }
        }
    }
    shown.exiting_from = n as u32; shown.has_hover_effects = any_hover_fx;
    shown.has_state_opacity = any_state_opacity;
    shown.tags.appendSlice(decl.shares.asSlice())?;
    handOff(decl, motion, t_ns, shown);
    keepGhosts(decl, prev, motion, animate, t_ns, shown)?;
    motion.morph.pending = false;
    paintLive(decl, t_ns, shown)?;
    collectSurfaces(decl, shown)?;
    resolveTris(decl, shown)?;
    shown.cancel_ime = eph.cancel_ime; shown.scrolling = eph.scrollBusy(t_ns); shown.moving = shown.scrolling;
    const m_items = motion.items.asSlice();
    i = 0;
    while (i < m_items.len) : (i += 1) {
        const track = m_items[i];
        if (track.s.busy(t_ns)) {
            shown.moving = true;
        } else if (!track.pin.isSettled()) {
            const is_geom = switch (track.prop) {
                .X, .Y, .Shared, .Width, .Height, .OffsetW, .OffsetH, .Scale => true,
                else => false,
            };
            if (is_geom) shown.bounds_settled = true;
        }
    }
    if (shown.focus_anchor != NO_NODE && !ringVisible(decl, shown, meta, eph.focus)) { shown.focus_anchor = NO_NODE; }
}

// ============================================================================
// Post-Commit Focus & Fast-Hover Synchronization
// ============================================================================

/// Updates `shown.state` focus bits, `focus_visible`, `focus_anchor` (via `ringVisible`),
/// and `cancel_ime` together after post-commit focus resolution or occlusion release.
pub fn syncFocusShown(decl: &Decl, meta: &RouteMeta, eph: &Ephemera, shown: *Shown) {
    const keep_bits: u8 = @as(u8, 255) ^ FOCUS;
    const live_end = decl.len();
    const show_focus = focusIsVisible(decl, meta, eph);
    shown.focus_visible = show_focus; shown.focus_anchor = NO_NODE;
    if (shown.has_hover_effects) {
        let i = live_end;
        while (i < shown.state.len) : (i += 1) { shown.state.buf[i] &= keep_bits; }
        syncHoverEffects(decl, meta, eph, shown);
        shown.cancel_ime = shown.cancel_ime || eph.cancel_ime;
        return;
    }
    let i: usize = 0;
    while (i < shown.state.len) : (i += 1) {
        const is_focus = i < live_end && !eph.focus.isNone() && shown.id.buf[i].eql(eph.focus);
        shown.state.buf[i] = (shown.state.buf[i] & keep_bits) | (if (is_focus) FOCUS else 0);
        if (i < live_end && show_focus && shown.style.buf[i].focus_for.eql(eph.focus) && shown.alpha.buf[i] > 0.0) {
            shown.focus_anchor = i as u32;
        }
    }
    if (shown.focus_anchor != NO_NODE && !ringVisible(decl, shown, meta, eph.focus)) { shown.focus_anchor = NO_NODE; }
    shown.cancel_ime = shown.cancel_ime || eph.cancel_ime;
}

/// Recomputes `shown.state`, `shown.alpha`, and `shown.focus_anchor` for live nodes when
/// `shown.has_hover_effects` is true.
pub fn syncHoverEffects(decl: &Decl, meta: &RouteMeta, eph: &Ephemera, shown: *Shown) {
    if (!shown.has_hover_effects) return;
    const n = decl.len(); const show_focus = shown.focus_visible;
    let hover_ix: usize = std.math.maxInt(usize);
    let press_ix: usize = std.math.maxInt(usize);
    shown.focus_anchor = NO_NODE;
    let limit = n;
    if (shown.state.len < limit) limit = shown.state.len;
    if (shown.alpha.len < limit) limit = shown.alpha.len;
    if (shown.style.len < limit) limit = shown.style.len;
    let i: usize = 0;
    while (i < limit) : (i += 1) {
        const p_node = decl.parent.buf[i];
        const p_alpha: f32 = if (p_node != NO_NODE && (p_node as usize) < i) shown.alpha.buf[p_node as usize] else 1.0;
        const hr = resolveHoverNode(decl, meta, eph, shown.style.buf[i], i, limit, shown.style.buf[i].opacity, p_alpha, show_focus, *hover_ix, *press_ix);
        shown.state.buf[i] = hr.node_state;
        if (ck := shown.cardAtRoot(i)) {
            if (shown.card_slots[ck].group_alpha < 1.0 && !shown.card_slots[ck].isStretch()) {
                if (hr.alpha > 0.001 && hr.alpha < 0.999) {
                    shown.cardSetGroupAlpha(ck, hr.alpha);
                    shown.alpha.buf[i] = 1.0;
                } else { shown.cardSetGroupAlpha(ck, 1.0); shown.alpha.buf[i] = hr.alpha; }
            } else { shown.alpha.buf[i] = hr.alpha; }
        } else { shown.alpha.buf[i] = hr.alpha; }
        if (show_focus && hr.alpha > 0.0 && shown.style.buf[i].focus_for.eql(eph.focus)) {
            shown.focus_anchor = i as u32;
        }
    }
    if (shown.focus_anchor != NO_NODE && !ringVisible(decl, shown, meta, eph.focus)) { shown.focus_anchor = NO_NODE; }
}

/// Rebuilds alpha-dependent `shown` sidecars (`clips`, `live`, `tris`, `surfaces`) after
/// post-commit hover/focus updates modify `shown.alpha`.
pub fn refreshHoverSidecars(decl: &Decl, now_ns: u64, shown: *Shown): void ! RaiiColError {
    if (decl.canvases.len > 0 || decl.tris.len > 0) {
        shown.clips.clearRetainingCapacity(); shown.clip_slot_radii.clearRetainingCapacity();
        shown.live.clearRetainingCapacity(); shown.lives.clearRetainingCapacity();
        shown.tris.clearRetainingCapacity(); shown.tri_nodes.clearRetainingCapacity();
        paintLive(decl, now_ns, shown)?;
        resolveTris(decl, shown)?;
    }
    if (decl.surfaces.len > 0) { shown.surfaces.clearRetainingCapacity(); collectSurfaces(decl, shown)?; }
}

/// Refreshes live image snapshot stamps on a rotated-in fast-hover `shown` buffer.
pub fn refreshLiveImageStamps(shown: *Shown) {
    const g_from: usize = shown.ghost_images_from as usize;
    const limit: usize = if (g_from < shown.fade_images.len) g_from else shown.fade_images.len;
    if (limit == 0) return;
    const stamp = nextImageStamp(); let i: usize = 0;
    while (i < limit) : (i += 1) { shown.fade_images.buf[i].stamp = stamp; }
}

/// Fast-hover update: rewrites only the `HOVER` bit on `shown.state` (preserving `PRESS` and `FOCUS`)
/// and mirrors it into `out.quads` when `paint` is true.
pub fn syncHoverState(
    decl: &Decl, meta: &RouteMeta, shown: *Shown, out: *Projected,
    paint: bool, hover: Id,
) {
    const clear_hover: u8 = @as(u8, 255) ^ HOVER;
    const live_end: usize = shown.exiting_from as usize;
    let inherit_limit: usize = 0;
    if (shown.has_hover_effects && !hover.isNone()) {
        inherit_limit = live_end;
        if (decl.len() < inherit_limit) inherit_limit = decl.len();
        if (shown.style.len < inherit_limit) inherit_limit = shown.style.len;
    }
    const hover_ix: usize = if (inherit_limit > 0) resolveIdIx(decl, hover, inherit_limit) else 0;
    const inherit = hover_ix < inherit_limit;
    let qi: usize = 0; let i: usize = 0;
    while (i < shown.id.len) : (i += 1) {
        const is_hover = !hover.isNone() && i < live_end && shown.id.buf[i].eql(hover);
        let hover_bit: u8 = 0;
        if (is_hover) {
            hover_bit = HOVER;
        } else if (inherit && i < inherit_limit && shown.style.buf[i].inherit_hover) {
            hover_bit = inheritHoverBits(decl, meta, i, inherit_limit, hover_ix, inherit_limit);
        }
        const st = (shown.state.buf[i] & clear_hover) | hover_bit;
        shown.state.buf[i] = st;
        if (paint && isQuadKind(shown.kind.buf[i])) {
            if (qi < out.quads.len) out.quads.buf[qi].state = st;
            qi += 1;
        }
    }
}
