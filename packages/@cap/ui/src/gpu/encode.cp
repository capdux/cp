// Origin: Ported from _ref/blood/pkg/ui/gpu/encode.blood (MIT, anomalyco/blood, commit 302a713fa5f2)
// Complete 2-layer 6-band GPU frame encoder (`encodeGpu`, `encodeGpuFiltered`, `encodeGpuTraced`,
// `encodeGpuBands`), pre-sizing (`ensureFrameBuffersFor`), cached offscreen rotation/stretch/
// group_opacity cards, focus state layers, field paint marks, live-box bindings, and locale runs.

import std from "std";
import { ManagedVec, RaiiColError } from "cap:col";
import {
    Color, CornerShape, FrameBuffers, LiveAt, LiveTarget, MAX_CLIPS, MAX_DRAW_BAND, NO_CLIP,
    NO_NODE, PAINT_HALF_MAX, QUAD_DRAW_BAND_MASK, QUAD_DRAW_BAND_SHIFT, QUAD_OVERLAY, QUAD_RECT,
    QUAD_SQUIRCLE, QuadInst, RUN_ON_DARK, RUN_ON_LIGHT, RUN_TRIM_CAP, Rect, StrokeInst, TextRun,
    TextTrim, Theme, ThemeKind, TriInst, clamp01, clipRect, clipRectRounded, clipTo, finiteRect,
    hasClipRadii, isFiniteF32, isNoClip, maxClipRadius, nonnegF32, quad, quadFlagsForBand,
    singleLineFieldTextBand, textRun,
} from "./abi.cp";
import { Insets, Style } from "../style.cp";
import {
    ClipBox, PaintRect, clipRoundedTo, paintBoundsOk, resolveCornerRadii, resolveCorners, strokeIsOverlay,
    triIsOverlay,
} from "./paint.cp";
import {
    BandTrace, CARET_INK_ALPHA, CardBand, CardSlot, DrawBands, EncodeDecl, EncodeShown,
    FADE_TEXT_BACKDROP, FADE_TEXT_FIELD, FADE_TEXT_MULTILINE, FADE_TEXT_PLACEHOLDER,
    FOCUS_STATE_LAYER_ALPHA, FadeText, FieldMarkInfo, GhostTextCtx, LayerBand, MARK_LOCALE,
    MAX_CARDS, NodeKind, RANK_GLYPH, ROT_CARD_KIND, RUN_LOCALE_MAGIC, STRETCH_CARD_KIND, alignCode,
    applyQuadClip, applyRunClipAndBand, bandCurrent, bandPlaceRect, buttonTextRectIn,
    caretInkForLuma, colorToRgba, editorTextRectIn, effectiveFace, emitPaintRect, emitPaintTextsAt,
    emitSidecarsBefore, emitSurface, fieldMarkInfo, ghostByteSpanOk, hasGradientBorder,
    hasGradientShadow, insetRect, internFbClip, isButtonKind, isGlassStyle, isSurfaceKind,
    isTextKind, linY, paintState, quadBandFlags, resolveBackdropLinY, resolveInkColor,
    resolveInkWithLumaState, safeClip, sanitizeGroupAlpha, touchesClip, traceCard, tracePaintFrom,
    traceQuad, traceQuadFrom, traceText, unscaledOrigin,
} from "./encodePrimitives.cp";

// --- Capacity Pre-Sizing & Stable Base-Before-Overlay Partitioning ---

fn growVec(v: auto, need: usize): void ! RaiiColError {
    if (need > v.capacity()) v.reserve(need - v.len)?;
}

pub fn ensureFrameBuffersFor(fb: *FrameBuffers, decl: &EncodeDecl, shown: &EncodeShown): void ! RaiiColError {
    let rounded_clips: usize = 0;
    let ax_run_clips: usize = 0;
    let grad_borders: usize = 0;
    let grad_shadows: usize = 0;
    let i: usize = 0;
    while (i < shown.id.len) : (i += 1) {
        const has_rr = hasClipRadii(shown.clipRadiiAt(i));
        if (has_rr) rounded_clips += 1;
        if (!has_rr && i < shown.kind.len && i < shown.clip.len) {
            const k = shown.kind.asSlice()[i];
            if ((isTextKind(k) || isButtonKind(k)) && !isNoClip(shown.clip.asSlice()[i])) ax_run_clips += 1;
        }
        if (i < shown.style.len) {
            const st = shown.style.asSlice()[i];
            if (hasGradientBorder(st)) grad_borders += 1;
            if (hasGradientShadow(st)) grad_shadows += 1;
        }
    }
    growVec(*fb.quads, shown.id.len + grad_borders + grad_shadows + decl.paints.len + shown.field_paints.len + 2 + MAX_CARDS)?;
    growVec(*fb.live_targets, decl.live_boxes.len)?;
    const gt_from: usize = shown.ghost_texts_from as usize;
    const gi_from: usize = shown.ghost_icons_from as usize;
    const gim_from: usize = shown.ghost_images_from as usize;
    const gb_from: usize = shown.ghost_bytes_from as usize;
    const ghost_runs: usize = if (shown.fade_texts.len > gt_from) shown.fade_texts.len - gt_from else 0;
    const ghost_icons: usize = if (shown.fade_icons.len > gi_from) shown.fade_icons.len - gi_from else 0;
    const ghost_images: usize = if (shown.fade_images.len > gim_from) shown.fade_images.len - gim_from else 0;
    const ghost_bytes: usize = if (shown.fade_bytes.len > gb_from) shown.fade_bytes.len - gb_from else 0;
    let ml_fields: usize = 0;
    let locale_marks: usize = 0;
    const marks = decl.marks.asSlice();
    i = 0;
    while (i < marks.len) : (i += 1) {
        if (marks[i].multiline_field) ml_fields += 1;
        if (marks[i].extra == MARK_LOCALE && marks[i].value_len > 0) locale_marks += 1;
    }
    if (decl.bytes.len > 0 || shown.field_text.len > 0 || ghost_runs > 0 || decl.paint_texts.len > 0) {
        growVec(*fb.runs, decl.nodeCount() + decl.paint_texts.len + ghost_runs + locale_marks)?;
    }
    if (shown.field_text.len > 0 || ghost_bytes > 0) {
        const text_need = decl.bytes.len + shown.field_text.len + ghost_bytes;
        if (text_need > fb.text.capacity()) fb.text.reserve(text_need - fb.text.len)?;
    }
    growVec(*fb.icons, decl.icons.len + ghost_icons)?;
    growVec(*fb.tris, if (decl.tris_len_hint > shown.tris.len) decl.tris_len_hint else shown.tris.len)?;
    growVec(*fb.images, decl.images.len + ghost_images)?;
    growVec(*fb.strokes, if (decl.strokes_len_hint > shown.live.len) decl.strokes_len_hint else shown.live.len)?;
    let ghost_field_clips: usize = 0;
    if (ghost_runs > 0) {
        let gi = gt_from;
        while (gi < shown.fade_texts.len) : (gi += 1) {
            const ft = shown.fade_texts.asSlice()[gi];
            if (ft.node != NO_NODE && (ft.flags & FADE_TEXT_FIELD) != 0) ghost_field_clips += 1;
        }
    }
    const pt_clip_bound = if (decl.paint_texts.len < shown.id.len) decl.paint_texts.len else shown.id.len;
    let stretch_clip_n: usize = 0;
    let ck: usize = 0;
    while (ck < shown.cardCount()) : (ck += 1) { if (shown.card_slots[ck].isStretch()) stretch_clip_n += 1; }
    const total_clips = shown.clips.len + rounded_clips + ax_run_clips + shown.field_slides.len
        + ml_fields + ghost_field_clips + decl.paints.len + shown.field_paints.len + pt_clip_bound + stretch_clip_n;
    growVec(*fb.clips, if (total_clips < MAX_CLIPS) total_clips else MAX_CLIPS)?;
    fb.clip_index.ensure()?;
}

fn reverseTris(s: []TriInst, lo_in: usize, hi_in: usize) {
    let lo = lo_in;
    let hi = hi_in;
    while (lo + 1 < hi) { hi -= 1; const tmp = s[lo]; s[lo] = s[hi]; s[hi] = tmp; lo += 1; }
}

fn reverseStrokes(s: []StrokeInst, lo_in: usize, hi_in: usize) {
    let lo = lo_in;
    let hi = hi_in;
    while (lo + 1 < hi) { hi -= 1; const tmp = s[lo]; s[lo] = s[hi]; s[hi] = tmp; lo += 1; }
}

pub fn stablePartitionTrisBaseFirst(v: *ManagedVec<TriInst>) {
    const n = v.len;
    if (n <= 1) return;
    let s = v.asMutSlice();
    let width: usize = 1;
    while (width < n) {
        let lo: usize = 0;
        while (lo + width < n) {
            const mid = lo + width;
            const hi = if (mid + width < n) mid + width else n;
            let left_ov = lo;
            while (left_ov < mid && !triIsOverlay(s[left_ov])) : (left_ov += 1) {}
            let right_ov = mid;
            while (right_ov < hi && !triIsOverlay(s[right_ov])) : (right_ov += 1) {}
            if (left_ov < mid && mid < right_ov) {
                reverseTris(s, left_ov, mid);
                reverseTris(s, mid, right_ov);
                reverseTris(s, left_ov, right_ov);
            }
            lo = hi;
        }
        if (width > n / 2) break;
        width *= 2;
    }
}

pub fn stablePartitionStrokesBaseFirst(v: *ManagedVec<StrokeInst>) {
    const n = v.len;
    if (n <= 1) return;
    let s = v.asMutSlice();
    let width: usize = 1;
    while (width < n) {
        let lo: usize = 0;
        while (lo + width < n) {
            const mid = lo + width;
            const hi = if (mid + width < n) mid + width else n;
            let left_ov = lo;
            while (left_ov < mid && !strokeIsOverlay(s[left_ov])) : (left_ov += 1) {}
            let right_ov = mid;
            while (right_ov < hi && !strokeIsOverlay(s[right_ov])) : (right_ov += 1) {}
            if (left_ov < mid && mid < right_ov) {
                reverseStrokes(s, left_ov, mid);
                reverseStrokes(s, mid, right_ov);
                reverseStrokes(s, left_ov, right_ov);
            }
            lo = hi;
        }
        if (width > n / 2) break;
        width *= 2;
    }
}

// --- Offscreen Card Isolation (Rotation, Overscroll Stretch & Group Opacity) ---

pub fn cardMarkerWithKey(m: QuadInst, key_val: u64): QuadInst {
    return QuadInst{
        rect: m.rect, clip: m.clip, kind: m.kind, flags: m.flags,
        radii: [
            @floatCast((key_val & 2047) as f32), @floatCast(((key_val >> 11) & 2047) as f32),
            @floatCast(((key_val >> 22) & 2047) as f32), @floatCast(((key_val >> 33) & 2047) as f32),
        ],
        border: m.border, fill: m.fill, second_ink: m.second_ink,
        shadow: [
            @floatCast(((key_val >> 44) & 1023) as f32), @floatCast(((key_val >> 54) & 1023) as f32),
            @floatCast(0.0 as f32), @floatCast(0.0 as f32),
        ],
    };
}

pub fn decodeRotCardMarker(q: QuadInst): CardBand? {
    if (q.kind != ROT_CARD_KIND) return null;
    const last_f = q.clip[3];
    if (!(last_f >= 0.0 && last_f <= 255.0)) return null;
    const first = (q.flags & QUAD_DRAW_BAND_MASK) >> QUAD_DRAW_BAND_SHIFT;
    const last: u32 = last_f as u32;
    if (last < first) return null;
    const b0: f32 = @floatCast(q.border[0]);
    return CardBand{ overlay: (q.flags & QUAD_OVERLAY) != 0, first: first as u8, last: last as u8, alpha: clamp01(nonnegF32(b0)) };
}

fn cardIsOverlay(shown: &EncodeShown, c: CardSlot): bool {
    return if (c.isStretch()) c.stretch_overlay else shown.style.asSlice()[c.start_row].overlay;
}

fn hasCardBoundary(shown: &EncodeShown, i: usize): bool {
    let k: usize = 0;
    while (k < shown.cardCount()) : (k += 1) {
        if (i == shown.card_slots[k].start_row || i == shown.card_slots[k].end_row) return true;
    }
    return false;
}

fn cardStepBand(bands: *DrawBands, overlay: bool) {
    if (overlay) {
        if (bands.ov.reserved > 0) bands.ov.reserved -= 1;
        if (bands.ov.band < MAX_DRAW_BAND) { bands.ov.band += 1; bands.ov.count = 0; }
    } else {
        if (bands.base.reserved > 0) bands.base.reserved -= 1;
        if (bands.base.band < MAX_DRAW_BAND) { bands.base.band += 1; bands.base.count = 0; }
    }
}

fn cardOpenSlot(shown: &EncodeShown, k: usize, bands: *DrawBands, fb: &FrameBuffers) {
    if (shown.card_slots[k].start_row >= shown.style.len) return;
    const overlay = cardIsOverlay(shown, shown.card_slots[k]);
    const band = bandCurrent(bands, overlay);
    if (band >= MAX_DRAW_BAND) return;
    bands.card_open = k;
    bands.rotation_first = band + 1;
    bands.rotation_run = fb.runs.len;
    cardStepBand(bands, overlay);
}

fn cardCloseSlot(shown: &EncodeShown, k: usize, bands: *DrawBands, fb: *FrameBuffers, trace: *BandTrace) {
    const first = bands.rotation_first;
    bands.card_open = MAX_CARDS;
    bands.rotation_first = 0;
    const slot = shown.card_slots[k];
    if (slot.start_row >= shown.style.len) return;
    const is_stretch = slot.isStretch();
    const st = shown.style.asSlice()[slot.start_row];
    const overlay = if (is_stretch) slot.stretch_overlay else st.overlay;
    const band = bandCurrent(bands, overlay);
    if (first > 0 && band >= first) {
        const at = if (is_stretch) slot.stretch_rect else shown.presented.asSlice()[slot.start_row];
        let stretch_cix: u32 = NO_CLIP;
        let emit_marker = true;
        if (is_stretch) {
            const sc = slot.stretch_clip;
            const scr = slot.stretch_clip_radii;
            if (!finiteRect(sc) || !(sc.w > 0.0 && sc.h > 0.0)) {
                emit_marker = false;
            } else if (!sc.eql(at) || hasClipRadii(scr)) {
                const cix = internFbClip(fb, sc, scr);
                if ((cix as usize) < MAX_CLIPS) stretch_cix = cix else emit_marker = false;
            }
        }
        if (emit_marker) {
            let runs_mut = fb.runs.asMutSlice();
            let j = bands.rotation_run;
            while (j < runs_mut.len) : (j += 1) {
                if (runs_mut[j].size_milli == 0) continue;
                const r = runs_mut[j].rect;
                const by = runs_mut[j].shift;
                runs_mut[j].rect[0] = r[0] - at.x;
                runs_mut[j].rect[1] = r[1] - at.y;
                runs_mut[j].shift[0] = by[0] + at.x;
                runs_mut[j].shift[1] = by[1] + at.y;
            }
            const flags = quadFlagsForBand(first, overlay);
            if (is_stretch) {
                const data = Rect.init(slot.stretch_x, slot.stretch_y, slot.stretch_fade_top, band as f32);
                let m = cardMarkerWithKey(quad(at, data, STRETCH_CARD_KIND, flags, 0.0, 0.0, Color.clear(), Color.clear(), 0.0, 0.0, 0.0, 0.0), slot.key);
                if (stretch_cix != NO_CLIP) m = m.withClipIx(stretch_cix);
                fb.quads.push(m) catch {};
            } else {
                const data = Rect.init(st.rotation, st.anchor_x, st.anchor_y, band as f32);
                const ga = sanitizeGroupAlpha(slot.group_alpha);
                fb.quads.push(cardMarkerWithKey(quad(at, data, ROT_CARD_KIND, flags, 0.0, ga, Color.clear(), Color.clear(), 0.0, 0.0, 0.0, 0.0), slot.key)) catch {};
                traceCard(trace, overlay, first, band, ga);
            }
        }
    }
    cardStepBand(bands, overlay);
}

// --- Focus State Layers, Field Paints, Locale Markers & Live Box Validation ---

fn focusLayerEnd(decl: &EncodeDecl, shown: &EncodeShown, anchor: u32, weight: f32): usize {
    if (!shown.focus_state_layer || anchor == NO_NODE || !(weight > 0.0)) return 0;
    const i: usize = anchor as usize;
    if (i >= decl.nodeCount() || i >= shown.presented.len || i >= (shown.exiting_from as usize)) return 0;
    if (!isSurfaceKind(shown.kind.asSlice()[i])) return 0;
    const end_row: usize = decl.end_idx.asSlice()[i] as usize;
    if (end_row <= i) return i + 1;
    return if (end_row > shown.id.len) shown.id.len else end_row;
}

fn emitFocusLayerFor(shown: &EncodeShown, theme: ThemeKind, i: usize, weight: f32, bands: *DrawBands, fb: *FrameBuffers) {
    const at = shown.presented.asSlice()[i];
    if (!(at.w > 0.0 && at.h > 0.0)) return;
    const clip = safeClip(shown.clip.asSlice()[i]);
    if (!touchesClip(at, clip, 0.0)) return;
    const alpha = shown.alpha.asSlice()[i];
    const layer_a = FOCUS_STATE_LAYER_ALPHA * clamp01(weight);
    if (!(alpha > 0.0) || !(layer_a > 0.0)) return;
    const st = shown.style.asSlice()[i];
    const clip_r = shown.clipRadiiAt(i);
    const rc = resolveCorners(st, at);
    const eff_r = rc.radii;
    const flags = (if (rc.squircle) QUAD_SQUIRCLE else 0) | quadBandFlags(bands, st.overlay, at, clip, true);
    let base_ink = Theme.forKind(theme).text;
    if (c := st.color) { if (c.a > 0.0) base_ink = c; }
    const fq = quad(at, clip, QUAD_RECT, flags, eff_r[0], 0.0, base_ink.withAlpha(layer_a), Color.clear(), 0.0, 0.0, 0.0, alpha);
    fb.quads.push(applyQuadClip(if (st.radii != null) fq.withRadii(eff_r[0], eff_r[1], eff_r[2], eff_r[3]) else fq, clip, clip_r, fb)) catch {};
}

fn flushFocusLayers(
    decl: &EncodeDecl, shown: &EncodeShown, theme: ThemeKind, gctx: GhostTextCtx,
    at_row: usize, min_anchor: usize, bands: *DrawBands, fb: *FrameBuffers, trace: *BandTrace,
) {
    const do_fade = bands.focus_fade_end > 0 && bands.focus_fade_end <= at_row && (shown.focus_fade_anchor as usize) >= min_anchor;
    const do_cur = bands.focus_end > 0 && bands.focus_end <= at_row && (shown.focus_anchor as usize) >= min_anchor;
    if (!do_fade && !do_cur) return;
    emitSidecarsBefore(decl, shown, theme, gctx, at_row, bands, fb, trace);
    const cur_first = do_fade && do_cur && shown.focus_anchor > shown.focus_fade_anchor;
    if (cur_first) { bands.focus_end = 0; emitFocusLayerFor(shown, theme, shown.focus_anchor as usize, shown.focus_layer_alpha, bands, fb); }
    if (do_fade) { bands.focus_fade_end = 0; emitFocusLayerFor(shown, theme, shown.focus_fade_anchor as usize, shown.focus_fade_alpha, bands, fb); }
    if (do_cur && !cur_first) { bands.focus_end = 0; emitFocusLayerFor(shown, theme, shown.focus_anchor as usize, shown.focus_layer_alpha, bands, fb); }
}

fn emitFieldPaintsAt(
    decl: &EncodeDecl, shown: &EncodeShown, theme: ThemeKind, target: usize,
    start: usize, bands: *DrawBands, fb: *FrameBuffers,
): usize {
    const fps = shown.field_paints.asSlice();
    let fi = start;
    while (fi < fps.len && (fps[fi].node as usize) < target) : (fi += 1) {}
    if (target >= shown.id.len || target >= (shown.exiting_from as usize) || !decl.id.asSlice()[target].eql(shown.id.asSlice()[target])) {
        while (fi < fps.len && (fps[fi].node as usize) == target) : (fi += 1) {}
        return fi;
    }
    while (fi < fps.len && (fps[fi].node as usize) == target) {
        const item = fps[fi];
        fi += 1;
        let mark = PaintRect{
            at: item.mark.at, fill: item.mark.fill, radius: item.mark.radius,
            pin_x: item.mark.pin_x, pin_y: item.mark.pin_y,
            border_w: item.mark.border_w, border_color: item.mark.border_color, material: item.mark.material,
        };
        if (item.caret_ink && target < shown.style.len && target < shown.state.len && shown.style.asSlice()[target].caret_ink == null) {
            const state = paintState(shown.state.asSlice()[target], shown.focus_visible);
            let fill = caretInkForLuma(resolveBackdropLinY(decl, shown, theme, target, true));
            if (c := resolveInkColor(shown.style.asSlice()[target], state)) fill = c.withAlpha(CARET_INK_ALPHA);
            mark.fill = fill;
        }
        emitPaintRect(mark, target, shown, true, bands, fb);
    }
    return fi;
}

pub fn localeMarkerRun(text_at: u32, text_len: u32, loc_at: u32, loc_len: u32): TextRun {
    const m0: f32 = @bitCast(RUN_LOCALE_MAGIC);
    const m1: f32 = @bitCast(text_at);
    const m2: f32 = @bitCast(text_len);
    return TextRun{
        rect: [0.0, 0.0, 0.0, 0.0], clip: [m0, m1, m2, 0.0], byte_off: loc_at, byte_len: loc_len,
        size_milli: 0, face: 0, align_bits: 0, rgba: [0, 0, 0, 0], shift: [0.0, 0.0], loose: 0.0, fade_y: 0.0,
    };
}

struct MultilineSlideResult { ml_top: f32, run_h: f32 }

fn multilineFieldSlide(tr_h: f32, top_inset: f32, dy: f32, zoom_y: f32): MultilineSlideResult {
    if (!(zoom_y > 0.0) || !isFiniteF32(zoom_y)) return MultilineSlideResult{ ml_top: 0.0, run_h: tr_h };
    const scaled_top = top_inset * zoom_y;
    const ml_top: f32 = if (scaled_top > 0.0 && isFiniteF32(scaled_top)) scaled_top else 0.0;
    let run_h = tr_h;
    if (dy < 0.0) { const eh = tr_h - dy * zoom_y; if (isFiniteF32(eh)) run_h = eh; }
    return MultilineSlideResult{ ml_top: ml_top, run_h: run_h };
}

fn fieldRunClip(clip: Rect, clip_r: [4]f32, at: Rect, st: Style, tr: Rect, ml_top: f32): ClipBox {
    if (ml_top > 0.0) return clipRoundedTo(clip, clip_r, Rect.init(tr.x, tr.y - ml_top, tr.w, tr.h + ml_top), [0.0, 0.0, 0.0, 0.0]);
    const own = clipRoundedTo(clip, clip_r, at, resolveCornerRadii(st, at));
    return clipRoundedTo(own.rect, own.radii, tr, [0.0, 0.0, 0.0, 0.0]);
}

pub fn liveGroup(k: NodeKind): bool { switch (k) { .Row => return true, .Col => return true, .Stack => return true, else => return false, } }

fn sameNodeKind(a: NodeKind, b: NodeKind): bool {
    switch (a) {
        .Row x => switch (b) { .Row y => return x == y, else => return false, },
        .Col x => switch (b) { .Col y => return x == y, else => return false, },
        .Stack => switch (b) { .Stack => return true, else => return false, },
        .Grid x => switch (b) { .Grid y => return x.at == y.at && x.cols == y.cols, else => return false, },
        .Scroll => switch (b) { .Scroll => return true, else => return false, },
        .List x => switch (b) { .List y => return x == y, else => return false, },
        .Text => switch (b) { .Text => return true, else => return false, },
        .Button => switch (b) { .Button => return true, else => return false, },
        .Spacer => switch (b) { .Spacer => return true, else => return false, },
        .Icon => switch (b) { .Icon => return true, else => return false, },
        .Surface x => switch (b) { .Surface y => return x == y, else => return false, },
    }
}

pub fn liveBindingsOk(d: &EncodeDecl, s: &EncodeShown): bool {
    let next: usize = 0;
    const boxes = d.live_boxes.asSlice();
    let idx: usize = 0;
    while (idx < boxes.len) : (idx += 1) {
        const item = boxes[idx];
        const i: usize = item.node as usize;
        if (i < next || i >= d.nodeCount() || i >= s.id.len || item.node >= s.exiting_from) return false;
        if (!d.id.asSlice()[i].eql(s.id.asSlice()[i]) || !sameNodeKind(d.kind.asSlice()[i], s.kind.asSlice()[i]) || !liveGroup(s.kind.asSlice()[i])) return false;
        const st = s.style.asSlice()[i];
        if (st.vibrancy || st.gradient != null || isGlassStyle(st) || st.frost != 0.0) return false;
        const pres = s.presented.asSlice()[i];
        const cl = s.clip.asSlice()[i];
        const al = s.alpha.asSlice()[i];
        if (!paintBoundsOk(pres) || !paintBoundsOk(cl) || !(al >= 0.0 && al <= 1.0)) return false;
        if (maxClipRadius(resolveCorners(st, pres).radii) > PAINT_HALF_MAX) return false;
        next = i + 1;
    }
    return true;
}

fn recordLive(fb: *FrameBuffers, item: LiveAt, s: &EncodeShown) {
    if (fb.quads.len == 0) return;
    const i: usize = item.node as usize;
    const q = fb.quads.len - 1;
    const st = s.style.asSlice()[i];
    const qinst = fb.quads.asSlice()[q];
    fb.live_targets.push(LiveTarget{
        slot: item.slot, quad_idx: q as u32, at: s.presented.asSlice()[i], alpha: s.alpha.asSlice()[i],
        clip: s.clip.asSlice()[i], flags: qinst.flags,
        capsule: st.corners == CornerShape.Capsule || st.corners == CornerShape.Circle, expected: qinst,
    }) catch {};
}

// --- Core Row Loop & Top-Level GPU Frame Encoders ---

struct EncodeAt { row: usize = 0, binding: usize = 0, slide: usize = 0, field_slide: usize = 0, field_paint: usize = 0 }

fn encodeRows(
    decl: &EncodeDecl, shown: &EncodeShown, theme: ThemeKind, gctx: GhostTextCtx,
    first: usize, end_row: usize, cur: *EncodeAt, bands: *DrawBands, fb: *FrameBuffers, trace: *BandTrace,
) {
    const n = decl.nodeCount();
    const card_n = shown.cardCount();
    let i = first;
    while (i < end_row) : (i += 1) {
        const at_card_end = bands.card_open < card_n && shown.card_slots[bands.card_open].end_row == i;
        if (bands.focus_end > 0 || bands.focus_fade_end > 0) {
            flushFocusLayers(decl, shown, theme, gctx, i, if (at_card_end) shown.card_slots[bands.card_open].start_row else 0, bands, fb, trace);
        }
        if (card_n > 0 && hasCardBoundary(shown, i)) {
            emitSidecarsBefore(decl, shown, theme, gctx, i, bands, fb, trace);
            if (at_card_end) {
                cardCloseSlot(shown, bands.card_open, bands, fb, trace);
                if (bands.focus_end > 0 || bands.focus_fade_end > 0) flushFocusLayers(decl, shown, theme, gctx, i, 0, bands, fb, trace);
            }
            let k: usize = 0;
            while (k < card_n) : (k += 1) { if (shown.card_slots[k].start_row == i) { cardOpenSlot(shown, k, bands, fb); break; } }
        }
        const live = i < n;
        const k = shown.kind.asSlice()[i];
        const is_btn = isButtonKind(k);
        const field_live = if (live && is_btn && decl.msg.asSlice()[i] == null) fieldMarkInfo(decl, i) else FieldMarkInfo{};
        const has_surface = isSurfaceKind(k);
        const has_preedit = live && (shown.field_preedit_node as usize) == i && shown.field_text.len > 0;
        let ghost_ft = FadeText{};
        let has_ghost_run = false;
        if (!live && gctx.can_splice && (isTextKind(k) || is_btn) && i >= gctx.exiting_from) {
            const slot = i - gctx.exiting_from;
            if (slot < shown.ghost_payload.len) {
                const p = shown.ghost_payload.asSlice()[slot];
                if (p != NO_NODE && (p as usize) < shown.fade_texts.len) {
                    const cand = shown.fade_texts.asSlice()[p as usize];
                    if ((cand.node as usize) == i && ghostByteSpanOk(gctx, cand.byte_off, cand.byte_len)) { ghost_ft = cand; has_ghost_run = true; }
                }
            }
        }
        const is_run = (live && (isTextKind(k) || is_btn) && (decl.text_len.asSlice()[i] > 0 || has_preedit)) || has_ghost_run;
        if (!has_surface && !is_run) {
            if (live && trace.active) {
                emitSidecarsBefore(decl, shown, theme, gctx, i, bands, fb, trace);
                traceQuad(trace, i, bandCurrent(bands, shown.style.asSlice()[i].overlay));
            }
            continue;
        }
        const state: u8 = if (live) paintState(shown.state.asSlice()[i], shown.focus_visible) else 0;
        emitSidecarsBefore(decl, shown, theme, gctx, i, bands, fb, trace);
        const at = shown.presented.asSlice()[i];
        const clip = safeClip(shown.clip.asSlice()[i]);
        const clip_r = shown.clipRadiiAt(i);
        const alpha = shown.alpha.asSlice()[i];
        const st = shown.style.asSlice()[i];
        if (has_surface) {
            const q0 = fb.quads.len;
            * = emitSurface(shown, theme, i, is_btn, false, at, clip, clip_r, alpha, bands, fb, state);
            if (live) traceQuadFrom(trace, i, fb.quads.asSlice(), q0, bandCurrent(bands, st.overlay));
        } else if (live) {
            traceQuad(trace, i, bandCurrent(bands, st.overlay));
        }
        if (live && cur.field_paint < shown.field_paints.len && (shown.field_paints.asSlice()[cur.field_paint].node as usize) <= i) {
            cur.field_paint = emitFieldPaintsAt(decl, shown, theme, i, cur.field_paint, bands, fb);
        }
        if (is_run) {
            const f = if (live) decl.font.asSlice()[i] else ghost_ft.font;
            const size_pt = f.effectivePt();
            if (!(size_pt > 0.0) || !isFiniteF32(size_pt)) continue;
            const is_ml_field = if (live) field_live.multiline else (is_btn && (ghost_ft.flags & FADE_TEXT_MULTILINE) != 0);
            const pad = st.pad;
            const tr = if (is_btn) (if (is_ml_field) editorTextRectIn(at, pad, shown.cell_medium) else buttonTextRectIn(at, pad, shown.cell_medium)) else insetRect(at, pad);
            if (!touchesClip(if (is_btn) at else tr, clip, 16.0 * f.effectiveScale())) continue;
            const overlay = st.overlay;
            fb.glyph_layers |= if (overlay) 2 else 1;
            const use_muted_hint = if (live) (field_live.placeholder && !has_preedit && resolveInkColor(st, state) == null)
                else (is_btn && (ghost_ft.flags & FADE_TEXT_PLACEHOLDER) != 0 && resolveInkColor(st, state) == null);
            let rgba: [4]u8 = [0, 0, 0, 0];
            let ink_lin: f32 = 0.0;
            if (use_muted_hint) {
                const m = Theme.forKind(theme).muted;
                rgba = colorToRgba(m, alpha);
                ink_lin = linY(m);
            } else {
                const iwl = resolveInkWithLumaState(st, state, theme, alpha);
                rgba = iwl.rgba;
                ink_lin = iwl.luma;
            }
            const face = effectiveFace(f);
            const al_enum = st.text_align ?? f.text_align;
            let has_field = false;
            let wide_field = false;
            let ml_top: f32 = 0.0;
            let run_tr = Rect.init(tr.x, tr.y, tr.w, tr.h);
            const zoom = shown.scaleAt(i);
            const zoom_y = shown.scaleYAt(i);
            if (live) {
                const fslides = shown.field_slides.asSlice();
                while (cur.field_slide < fslides.len && (fslides[cur.field_slide].node as usize) < i) : (cur.field_slide += 1) {}
                has_field = cur.field_slide < fslides.len && (fslides[cur.field_slide].node as usize) == i;
                wide_field = has_field && fslides[cur.field_slide].min_w > tr.w;
                if (wide_field) run_tr.w = fslides[cur.field_slide].min_w;
                if (has_field && is_ml_field) {
                    const fs = fslides[cur.field_slide];
                    const ml = multilineFieldSlide(tr.h, fs.top_inset, fs.dy, zoom_y);
                    ml_top = ml.ml_top;
                    run_tr.h = ml.run_h;
                }
            } else if ((ghost_ft.flags & FADE_TEXT_FIELD) != 0) {
                wide_field = ghost_ft.min_w > tr.w;
                if (wide_field) run_tr.w = ghost_ft.min_w;
                if (is_ml_field) {
                    const ml = multilineFieldSlide(tr.h, ghost_ft.top_inset, ghost_ft.slide_dy, zoom_y);
                    ml_top = ml.ml_top;
                    run_tr.h = ml.run_h;
                }
            }
            const was_field = !live && (ghost_ft.flags & FADE_TEXT_FIELD) != 0;
            if ((has_field || was_field) && !is_ml_field) run_tr = singleLineFieldTextBand(run_tr, size_pt, zoom, zoom_y);
            let run_clip = clip;
            let run_r = clip_r;
            if (has_field || is_ml_field || was_field) {
                const fc = fieldRunClip(clip, clip_r, at, st, tr, ml_top);
                run_clip = fc.rect;
                run_r = fc.radii;
            }
            const bg_lin: f32 = if (live) resolveBackdropLinY(decl, shown, theme, i, is_btn)
                else if ((ghost_ft.flags & FADE_TEXT_BACKDROP) != 0) ghost_ft.backdrop_luma
                else linY(Theme.forKind(theme).bg);
            const ov_bit: u8 = if (overlay) 128 else 0;
            const align_bits: u8 = (if (wide_field) 0 else alignCode(al_enum))
                | (if (!has_field && !is_ml_field && !was_field && st.text_trim == TextTrim.Cap) RUN_TRIM_CAP else 0)
                | (if (ink_lin < bg_lin) RUN_ON_LIGHT else RUN_ON_DARK)
                | ov_bit;
            const run_at: u32 = if (live) (if (has_preedit) (decl.bytes.len as u32) else decl.text_at.asSlice()[i]) else gctx.base + (ghost_ft.byte_off - gctx.bytes_from);
            const run_len: u32 = if (live) (if (has_preedit) (shown.field_text.len as u32) else decl.text_len.asSlice()[i]) else ghost_ft.byte_len;
            let run = textRun(run_tr, run_clip, run_at, run_len, size_pt, face, align_bits, rgba[0], rgba[1], rgba[2], rgba[3]);
            if (live) {
                const slides = decl.slides.asSlice();
                while (cur.slide < slides.len && (slides[cur.slide].node as usize) < i) : (cur.slide += 1) {}
                if (cur.slide < slides.len && (slides[cur.slide].node as usize) == i) {
                    const t = slides[cur.slide];
                    run = run.shifted(t.dx, t.dy, 0.0);
                    run.fade_y = t.fade_y;
                    cur.slide += 1;
                }
                if (has_field) {
                    const t = shown.field_slides.asSlice()[cur.field_slide];
                    run = run.shifted(t.dx, t.dy, 0.0);
                    if (t.fade_y != 0.0) run.fade_y = t.fade_y;
                    cur.field_slide += 1;
                }
            } else {
                if (ghost_ft.slide_dx != 0.0 || ghost_ft.slide_dy != 0.0) run = run.shifted(ghost_ft.slide_dx, ghost_ft.slide_dy, 0.0);
                if (ghost_ft.slide_fade_y != 0.0) run.fade_y = ghost_ft.slide_fade_y;
            }
            if (zoom != 1.0 || zoom_y != 1.0) {
                run.shift[0] = run.shift[0] * zoom;
                run.shift[1] = run.shift[1] * zoom_y;
                run.fade_y *= zoom_y;
            }
            const shifted_tr = Rect.init(run_tr.x + run.shift[0], run_tr.y + run.shift[1], run_tr.w, run_tr.h);
            if (zoom != 1.0 || zoom_y != 1.0) {
                let snapped = false;
                if (shown.snap_scaled_text_origin && live && zoom == zoom_y) {
                    if (uo := unscaledOrigin(decl, shown, i)) {
                        const rw = at.w / zoom; const rh = at.h / zoom;
                        const pl = pad.left / zoom; const pt = pad.top / zoom; const pr = pad.right / zoom; const pb = pad.bottom / zoom;
                        if (isFiniteF32(rw) && isFiniteF32(rh) && ((is_btn && !pad.specified) || (isFiniteF32(pl) && isFiniteF32(pt) && isFiniteF32(pr) && isFiniteF32(pb)))) {
                            const rest_at = Rect.init(uo.x, uo.y, rw, rh);
                            const rest_pad = if (is_btn && !pad.specified) pad else Insets{ left: pl, top: pt, right: pr, bottom: pb, specified: pad.specified };
                            let rest_tr = if (is_btn) (if (is_ml_field) editorTextRectIn(rest_at, rest_pad, shown.cell_medium) else buttonTextRectIn(rest_at, rest_pad, shown.cell_medium)) else insetRect(rest_at, rest_pad);
                            if (has_field && !is_ml_field) rest_tr = singleLineFieldTextBand(rest_tr, size_pt, 1.0, 1.0);
                            const sx = run_tr.x - rest_tr.x + run.shift[0];
                            const sy = run_tr.y - rest_tr.y + run.shift[1];
                            if (isFiniteF32(rest_tr.x) && isFiniteF32(rest_tr.y) && isFiniteF32(sx) && isFiniteF32(sy)) {
                                run.rect[0] = rest_tr.x;
                                run.rect[1] = rest_tr.y;
                                run.rect[2] = run_tr.w;
                                run.rect[3] = run_tr.h;
                                run.shift[0] = sx;
                                run.shift[1] = sy;
                                snapped = true;
                            }
                        }
                    }
                }
                if (!snapped) run.loose = 1.0;
            }
            const run_band: u32 = if (rgba[3] > 0 && shifted_tr.w > 0.0 && shifted_tr.h > 0.0) bandPlaceRect(bands, overlay, RANK_GLYPH, shifted_tr, run_clip) else bandCurrent(bands, overlay);
            if (live && trace.active) traceText(trace, i, run_band, if (isNoClip(run_clip)) shifted_tr else clipTo(run_clip, shifted_tr), use_muted_hint);
            if (live && decl.marks.len > 0 && rgba[3] > 0 && run_len > 0) {
                const marks = decl.marks.asSlice();
                while (bands.mark_cur < marks.len && (marks[bands.mark_cur].node as usize) < i) : (bands.mark_cur += 1) {}
                let loc_at: u32 = 0; let loc_len: u32 = 0;
                while (bands.mark_cur < marks.len && (marks[bands.mark_cur].node as usize) == i) : (bands.mark_cur += 1) {
                    const mk = marks[bands.mark_cur];
                    if (mk.extra == MARK_LOCALE && mk.value_len > 0) { loc_at = mk.value_at; loc_len = mk.value_len; }
                }
                if (loc_len > 0) fb.runs.push(localeMarkerRun(run_at, run_len, loc_at, loc_len)) catch {};
            }
            fb.runs.push(applyRunClipAndBand(run, run_clip, run_r, run_band, fb, zoom, f.runStyle(), zoom_y)) catch {};
        }
    }
}

fn encodeThrough(
    decl: &EncodeDecl, shown: &EncodeShown, theme: ThemeKind, gctx: GhostTextCtx,
    end_row: usize, cur: *EncodeAt, bands: *DrawBands, fb: *FrameBuffers, trace: *BandTrace,
) {
    if (fb.live_valid) {
        const boxes = decl.live_boxes.asSlice();
        let j = cur.binding;
        while (j < boxes.len) : (j += 1) {
            const item = boxes[j];
            const i: usize = item.node as usize;
            if (i >= end_row) break;
            if (cur.row < i) encodeRows(decl, shown, theme, gctx, cur.row, i, cur, bands, fb, trace);
            if (bands.focus_end > 0 || bands.focus_fade_end > 0) flushFocusLayers(decl, shown, theme, gctx, i, 0, bands, fb, trace);
            const at = shown.presented.asSlice()[i];
            emitSidecarsBefore(decl, shown, theme, gctx, i, bands, fb, trace);
            const q0 = fb.quads.len;
            const st = shown.style.asSlice()[i];
            if (at.w > 0.0 && at.h > 0.0 && emitSurface(shown, theme, i, false, true, at, safeClip(shown.clip.asSlice()[i]), shown.clipRadiiAt(i), shown.alpha.asSlice()[i], bands, fb, paintState(shown.state.asSlice()[i], shown.focus_visible))) {
                recordLive(fb, item, shown);
            }
            if (i < decl.nodeCount()) traceQuadFrom(trace, i, fb.quads.asSlice(), q0, bandCurrent(bands, st.overlay));
            if (i < decl.nodeCount() && cur.field_paint < shown.field_paints.len && (shown.field_paints.asSlice()[cur.field_paint].node as usize) <= i) {
                cur.field_paint = emitFieldPaintsAt(decl, shown, theme, i, cur.field_paint, bands, fb);
            }
            cur.row = i + 1;
            cur.binding = j + 1;
        }
    }
    if (cur.row < end_row) encodeRows(decl, shown, theme, gctx, cur.row, end_row, cur, bands, fb, trace);
    cur.row = end_row;
}

pub fn encodeGpuTraced(
    decl: &EncodeDecl, shown: &EncodeShown, theme: ThemeKind,
    invalid_images: []const u64, invalid_overflow: u64, fb: *FrameBuffers, trace: *BandTrace,
) {
    fb.clear();
    fb.clip_index.reset();
    const clip_n = if (shown.clips.len < MAX_CLIPS) shown.clips.len else MAX_CLIPS;
    let ci: usize = 0;
    while (ci < clip_n) : (ci += 1) {
        const sc = safeClip(shown.clips.asSlice()[ci]);
        const sr = shown.clipSlotRadiiAt(ci);
        fb.clips.push(if (hasClipRadii(sr) && sc.w > 0.0 && sc.h > 0.0) clipRectRounded(sc, sr[0], sr[1], sr[2], sr[3]) else clipRect(sc)) catch {};
        fb.clip_index.seed(fb.clips.asSlice(), ci);
    }
    const gb_from: usize = shown.ghost_bytes_from as usize;
    const gb_len: usize = if (shown.fade_bytes.len > gb_from) shown.fade_bytes.len - gb_from else 0;
    const live_text_len: usize = decl.bytes.len + shown.field_text.len;
    const max_u32: usize = 0xFFFF_FFFF;
    const can_splice_ghost = gb_len > 0 && live_text_len <= max_u32 && gb_len <= max_u32 - live_text_len;
    const gctx = GhostTextCtx{
        can_splice: can_splice_ghost, base: if (can_splice_ghost) (live_text_len as u32) else 0,
        bytes_from: shown.ghost_bytes_from, bytes_len: gb_len, exiting_from: shown.exiting_from as usize,
        invalid_images: invalid_images, invalid_img_overflow: invalid_overflow,
    };
    if (shown.field_text.len > 0 || can_splice_ghost) {
        fb.text.appendSlice(decl.bytes.asSlice()) catch {};
        if (shown.field_text.len > 0) fb.text.appendSlice(shown.field_text.asSlice()) catch {};
        if (can_splice_ghost) fb.text.appendSlice(shown.fade_bytes.asSlice()[gb_from..shown.fade_bytes.len]) catch {};
    }
    const n = decl.nodeCount();
    let cur = EncodeAt{};
    let ov_t_start: usize = 0;
    while (ov_t_start < shown.tris.len && !triIsOverlay(shown.tris.asSlice()[ov_t_start])) : (ov_t_start += 1) {}
    let ov_s_start: usize = 0;
    while (ov_s_start < shown.lives.len && !shown.lives.asSlice()[ov_s_start].overlay) : (ov_s_start += 1) {}
    const focus_end = focusLayerEnd(decl, shown, shown.focus_anchor, shown.focus_layer_alpha);
    const focus_fade_end = if (shown.focus_fade_anchor != shown.focus_anchor) focusLayerEnd(decl, shown, shown.focus_fade_anchor, shown.focus_fade_alpha) else 0;
    let base_res: u32 = 0; let ov_res: u32 = 0;
    const card_n = shown.cardCount();
    let ck: usize = 0;
    while (ck < card_n) : (ck += 1) {
        if (shown.card_slots[ck].start_row < shown.style.len) {
            if (cardIsOverlay(shown, shown.card_slots[ck])) ov_res += 2 else base_res += 2;
        }
    }
    let bands = DrawBands{
        base: LayerBand{ reserved: base_res }, ov: LayerBand{ reserved: ov_res },
        ghost_icon_cur: if (shown.ghost_payload.len > 0) 0 else (shown.ghost_icons_from as usize),
        ov_tri_start: ov_t_start, ov_tri_cur: ov_t_start, ov_stroke_start: ov_s_start, ov_stroke_cur: ov_s_start,
        clip_n: clip_n, focus_end: focus_end, focus_fade_end: focus_fade_end,
    };
    fb.live_valid = card_n == 0 && liveBindingsOk(decl, shown);
    let pi: usize = 0; let ti: usize = 0;
    const paints = decl.paints.asSlice();
    const ptexts = decl.paint_texts.asSlice();
    const max_usize: usize = 0xFFFF_FFFF_FFFF_FFFF;
    while (pi < paints.len || ti < ptexts.len) {
        const pn: usize = if (pi < paints.len) (paints[pi].node as usize) else max_usize;
        const tn: usize = if (ti < ptexts.len) (ptexts[ti].node as usize) else max_usize;
        const target = if (pn < tn) pn else tn;
        if (target >= n || target >= shown.id.len || target >= (shown.exiting_from as usize)
            || target + 1 < cur.row || !decl.id.asSlice()[target].eql(shown.id.asSlice()[target])) {
            while (pi < paints.len && (paints[pi].node as usize) == target) : (pi += 1) {}
            while (ti < ptexts.len && (ptexts[ti].node as usize) == target) : (ti += 1) {}
            continue;
        }
        if (cur.row <= target) encodeThrough(decl, shown, theme, gctx, target + 1, *cur, *bands, fb, trace);
        emitSidecarsBefore(decl, shown, theme, gctx, target, *bands, fb, trace);
        while (pi < paints.len && (paints[pi].node as usize) == target) {
            const q0 = fb.quads.len;
            emitPaintRect(paints[pi].mark, target, shown, false, *bands, fb);
            tracePaintFrom(trace, pi, fb.quads.asSlice(), q0, bandCurrent(&bands, shown.style.asSlice()[target].overlay));
            pi += 1;
        }
        if (ti < ptexts.len && (ptexts[ti].node as usize) == target) {
            ti = emitPaintTextsAt(decl, shown, theme, target, ti, *bands, fb);
        }
    }
    encodeThrough(decl, shown, theme, gctx, shown.id.len, *cur, *bands, fb, trace);
    emitSidecarsBefore(decl, shown, theme, gctx, max_usize, *bands, fb, trace);
    const tail_card_end = bands.card_open < card_n && shown.card_slots[bands.card_open].end_row >= shown.id.len;
    if (bands.focus_end > 0 || bands.focus_fade_end > 0) {
        flushFocusLayers(decl, shown, theme, gctx, max_usize, if (tail_card_end) shown.card_slots[bands.card_open].start_row else 0, *bands, fb, trace);
    }
    if (tail_card_end) {
        cardCloseSlot(shown, bands.card_open, *bands, fb, trace);
        if (bands.focus_end > 0 || bands.focus_fade_end > 0) flushFocusLayers(decl, shown, theme, gctx, max_usize, 0, *bands, fb, trace);
    }
    if (bands.tris_mixed) stablePartitionTrisBaseFirst(*fb.tris);
    if (bands.strokes_mixed) stablePartitionStrokesBaseFirst(*fb.strokes);
}

pub fn encodeGpu(alloc: std.mem.Allocator, decl: &EncodeDecl, shown: &EncodeShown, theme: ThemeKind, fb: *FrameBuffers) {
    let trace = BandTrace.off(alloc);
    const none: [0]u64 = [];
    encodeGpuTraced(decl, shown, theme, none[0..0], 0, fb, *trace);
}

pub fn encodeGpuFiltered(
    alloc: std.mem.Allocator, decl: &EncodeDecl, shown: &EncodeShown, theme: ThemeKind,
    invalid_images: []const u64, invalid_overflow: u64, fb: *FrameBuffers,
) {
    let trace = BandTrace.off(alloc);
    encodeGpuTraced(decl, shown, theme, invalid_images, invalid_overflow, fb, *trace);
}

pub fn encodeGpuBands(
    alloc: std.mem.Allocator, decl: &EncodeDecl, shown: &EncodeShown, theme: ThemeKind, fb: *FrameBuffers,
): BandTrace ! RaiiColError {
    let trace = BandTrace.initActive(alloc, decl.nodeCount(), decl.images.len, decl.icons.len, decl.paints.len)?;
    ensureFrameBuffersFor(fb, decl, shown)?;
    const none: [0]u64 = [];
    encodeGpuTraced(decl, shown, theme, none[0..0], 0, fb, *trace);
    return trace;
}
