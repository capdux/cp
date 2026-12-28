// Origin: Ported from _ref/blood/pkg/ui/step.blood (MIT, anomalyco/blood, commit 302a713fa5f2)
// Phase 3 Paint, Motion Commit, Projection, O(1) Fast-Hover Pose Reuse (`canReuseShownPose`),
// GPU Frame Buffer Encoding (`EncodeScratch`, `copyShownToEncodeShown`, `applyLiveBoxesToBuffers`),
// `PresentPlan` Generation, and `HeadlessStepBackend`. 100% Pure Safe CP Strict-RAII.

import std from "std";
import { ManagedVec, RaiiColError } from "cap:col";
import { Pose } from "../../../motion/src/index.cp";
import {
    Color, FrameBuffers, Id, NO_KEY, NO_NODE, Rect, ThemeKind, clamp01, emptyClip, isFiniteF32,
    nonnegF32, premul, rect4,
} from "../gpu/abi.cp";
import { EncodeDecl, EncodeShown, MAX_CARDS } from "../gpu/encodePrimitives.cp";
import { encodeGpu, ensureFrameBuffersFor } from "../gpu/encode.cp";
import {
    Cause, Decl, FrameKind, FramePhase, NO_SLOT, Projected, Shown, surfacesDiffer,
} from "../slab/slab.cp";
import { Prop } from "../motion/track.cp";
import { Pick, Target, admit } from "../routing/authority.cp";
import {
    commit, refreshHoverSidecars, refreshLiveImageStamps, syncFocusShown, syncHoverEffects,
    syncHoverState,
} from "../routing/projection.cp";
import { ProjectionMode, projectFrame } from "../routing/projectionHit.cp";
import { A11yEphemera, markSignature } from "../a11yTree.cp";
import { ensureTrackCapacity } from "../window/reserve.cp";
import { LiveBox, LiveBoxTable } from "./helpers.cp";
import {
    FrameRate, Scene, StepCtx, syncDeclToA11y, syncShownToA11y,
} from "./stepCore.cp";
import { declStyleSig, resolvePendingFocus } from "./stepLayout.cp";

// ============================================================================
// GPU Frame Encoding Scratch (`EncodeScratch`) & Shown-to-EncodeShown Bridge
// ============================================================================

/// Reusable Phase 3 GPU encoding workspace (`EncodeDecl`, `EncodeShown`, `FrameBuffers`).
/// Retains all backing capacities across frames so warm encodes perform zero heap allocations.
pub struct EncodeScratch {
    alloc: std.mem.Allocator,
    decl: EncodeDecl,
    shown: EncodeShown,
    fb: FrameBuffers,
    theme: ThemeKind = ThemeKind.Dark,
    encode_count: u64 = 0,

    static fn init(alloc: std.mem.Allocator, theme: ThemeKind): EncodeScratch ! RaiiColError {
        let fb = FrameBuffers.init(alloc)?;
        let ok = false;
        defer if (!ok) fb.~init();
        ok = true;
        return EncodeScratch{
            alloc: alloc,
            decl: EncodeDecl.init(alloc),
            shown: EncodeShown.init(alloc),
            fb: move fb,
            theme: theme,
            encode_count: 0,
        };
    }

    fn setTheme(*_, theme: ThemeKind) { _.theme = theme; }

    fn clear(*_) {
        _.decl.clear();
        clearEncodeShown(*_.shown);
        _.fb.clear();
    }

    fn quadCount(): usize { return _.fb.quads.len; }
    fn runCount(): usize { return _.fb.runs.len; }
    fn clipCount(): usize { return _.fb.clips.len; }
    fn strokeCount(): usize { return _.fb.strokes.len; }
    fn triCount(): usize { return _.fb.tris.len; }

    fn deinit(*_) { _.~init(); }
    ~init() {
        _.decl.~init();
        _.shown.~init();
        _.fb.~init();
    }
}

fn clearEncodeShown(dst: *EncodeShown) {
    dst.id.clearRetainingCapacity();
    dst.kind.clearRetainingCapacity();
    dst.presented.clearRetainingCapacity();
    dst.scales.clearRetainingCapacity();
    dst.scales_y.clearRetainingCapacity();
    dst.clip.clearRetainingCapacity();
    dst.clip_radii.clearRetainingCapacity();
    dst.alpha.clearRetainingCapacity();
    dst.state.clearRetainingCapacity();
    dst.style.clearRetainingCapacity();
    dst.clips.clearRetainingCapacity();
    dst.clip_slot_radii.clearRetainingCapacity();
    dst.live.clearRetainingCapacity();
    dst.lives.clearRetainingCapacity();
    dst.tris.clearRetainingCapacity();
    dst.tri_nodes.clearRetainingCapacity();
    dst.field_slides.clearRetainingCapacity();
    dst.field_paints.clearRetainingCapacity();
    dst.field_text.clearRetainingCapacity();
    dst.fade_texts.clearRetainingCapacity();
    dst.fade_icons.clearRetainingCapacity();
    dst.fade_images.clearRetainingCapacity();
    dst.fade_bytes.clearRetainingCapacity();
    dst.ghost_payload.clearRetainingCapacity();
    dst.card_len = 0;
    dst.scale_origin_len = 0;
    dst.scale_origin_overflow = false;
    dst.exiting_from = 0;
    dst.focus_visible = false;
    dst.focus_anchor = NO_NODE;
    dst.focus_layer_alpha = 1.0;
    dst.focus_fade_anchor = NO_NODE;
    dst.focus_fade_alpha = 0.0;
    dst.field_preedit_node = NO_NODE;
}

/// Copies the subset of `Shown` columns required by `gpu/encode.cp`'s `EncodeShown`,
/// retaining all destination buffer capacities.
pub fn copyShownToEncodeShown(src: &Shown, dst: *EncodeShown): void ! RaiiColError {
    clearEncodeShown(dst);
    dst.id.appendSlice(src.id.asSlice())?;
    dst.kind.appendSlice(src.kind.asSlice())?;
    dst.presented.appendSlice(src.presented.asSlice())?;
    dst.scales.appendSlice(src.scales.asSlice())?;
    dst.scales_y.appendSlice(src.scales_y.asSlice())?;
    dst.clip.appendSlice(src.clip.asSlice())?;
    dst.clip_radii.appendSlice(src.clip_radii.asSlice())?;
    dst.alpha.appendSlice(src.alpha.asSlice())?;
    dst.state.appendSlice(src.state.asSlice())?;
    dst.style.appendSlice(src.style.asSlice())?;
    dst.clips.appendSlice(src.clips.asSlice())?;
    dst.clip_slot_radii.appendSlice(src.clip_slot_radii.asSlice())?;
    dst.live.appendSlice(src.live.asSlice())?;
    dst.lives.appendSlice(src.lives.asSlice())?;
    dst.tris.appendSlice(src.tris.asSlice())?;
    dst.tri_nodes.appendSlice(src.tri_nodes.asSlice())?;
    dst.field_slides.appendSlice(src.field_slides.asSlice())?;
    dst.field_paints.appendSlice(src.field_paints.asSlice())?;
    if (src.field_text.len > 0) dst.field_text.appendSlice(src.field_text.asSlice())?;
    dst.fade_texts.appendSlice(src.fade_texts.asSlice())?;
    dst.fade_icons.appendSlice(src.fade_icons.asSlice())?;
    dst.fade_images.appendSlice(src.fade_images.asSlice())?;
    if (src.fade_bytes.len > 0) dst.fade_bytes.appendSlice(src.fade_bytes.asSlice())?;
    dst.ghost_payload.appendSlice(src.ghost_payload.asSlice())?;
    dst.exiting_from = src.exiting_from;
    dst.focus_visible = src.focus_visible;
    dst.focus_anchor = src.focus_anchor;
    dst.focus_layer_alpha = src.focus_layer_alpha;
    dst.focus_fade_anchor = src.focus_fade_anchor;
    dst.focus_fade_alpha = src.focus_fade_alpha;
    dst.cell_medium = src.cell_medium;
    dst.card_len = src.card_len;
    let ci: usize = 0;
    while (ci < MAX_CARDS) : (ci += 1) {
        dst.card_slots[ci] = src.card_slots[ci];
    }
    dst.scale_origin_len = src.scale_origin_len;
    dst.scale_origin_overflow = src.scale_origin_overflow;
    let si: usize = 0;
    while (si < src.scale_origin_len) : (si += 1) {
        dst.scale_origins[si] = src.scale_origins[si];
    }
}

/// Applies `LiveBoxTable` paint-only overrides directly to encoded GPU quads whose
/// `Decl.live_boxes` slot has an active `LiveBox` entry.
pub fn applyLiveBoxesToBuffers(decl: &Decl, live_boxes: &LiveBoxTable, fb: *FrameBuffers): usize {
    if (decl.live_boxes.len == 0 || live_boxes.len() == 0) return 0;
    let applied: usize = 0;
    // Prefer recorded `fb.live_targets` when available (exact encoded quad index + alpha).
    if (fb.live_targets.len > 0) {
        let ti: usize = 0;
        while (ti < fb.live_targets.len) : (ti += 1) {
            const t = fb.live_targets.buf[ti];
            const val_opt = live_boxes.get(t.slot);
            if (val_opt == null) continue;
            const val = val_opt.?;
            const qi: usize = t.quad_idx as usize;
            if (qi >= fb.quads.len) continue;
            const at = if (r := val.rect) r.offset(t.at.x, t.at.y) else t.at;
            const hidden = !(at.w > 0.0 && at.h > 0.0);
            let q = *fb.quads.buf[qi];
            q.rect = rect4(at);
            q.clip = rect4(if (hidden) emptyClip() else t.clip);
            q.fill = premul(val.fill, t.alpha);
            applied += 1;
        }
        return applied;
    }
    let i: usize = 0;
    while (i < decl.live_boxes.len) : (i += 1) {
        const lb = decl.live_boxes.buf[i];
        const val_opt = live_boxes.get(lb.slot);
        if (val_opt == null) continue;
        const val = val_opt.?;
        const node_i: usize = lb.node as usize;
        if (node_i >= fb.quads.len) continue;
        let q = *fb.quads.buf[node_i];
        q.fill = premul(val.fill, 1.0);
        if (r := val.rect) {
            if (!(r.w > 0.0 && r.h > 0.0)) {
                q.clip = rect4(emptyClip());
            } else {
                q.rect = rect4(Rect.init(q.rect[0] + r.x, q.rect[1] + r.y, r.w, r.h));
            }
        }
        applied += 1;
    }
    return applied;
}

/// Runs GPU frame encoding from `(decl, shown)` into `scratch.fb` and applies `LiveBox` overrides.
pub fn encodeFrameToScratch(
    decl: &Decl,
    shown: &Shown,
    live_boxes: &LiveBoxTable,
    scratch: *EncodeScratch,
): usize ! RaiiColError {
    decl.copyToEncodeDecl(*scratch.decl)?;
    copyShownToEncodeShown(shown, *scratch.shown)?;
    ensureFrameBuffersFor(*scratch.fb, &scratch.decl, &scratch.shown)?;
    encodeGpu(scratch.alloc, &scratch.decl, &scratch.shown, scratch.theme, *scratch.fb);
    const live_applied = applyLiveBoxesToBuffers(decl, live_boxes, *scratch.fb);
    scratch.encode_count += 1;
    return live_applied;
}

// ============================================================================
// Initial Property Pose & Fast-Hover Quiescence Verification (`step.blood`)
// ============================================================================

/// Initial pose for an `Effect.Animate` track with no prior motion track: reads the node's
/// current displayed value from `shown` so springs depart smoothly from screen state.
pub fn shownPropPose(shown: &Shown, id: Id, prop: Prop): Pose {
    let x: f32 = prop.rest();
    if (row := shown.find(id)) {
        switch (prop) {
            .Width => { x = shown.presented.buf[row].w; },
            .Height => { x = shown.presented.buf[row].h; },
            .Rotation => { x = shown.style.buf[row].rotation; },
            .Alpha => { x = clamp01(shown.style.buf[row].opacity); },
            .Radius => { x = nonnegF32(shown.style.buf[row].radius); },
            .Border => { x = nonnegF32(shown.style.buf[row].border_w); },
            .Red => { x = if (bg := shown.style.buf[row].bg) bg.r else 0.0; },
            .Green => { x = if (bg := shown.style.buf[row].bg) bg.g else 0.0; },
            .Blue => { x = if (bg := shown.style.buf[row].bg) bg.b else 0.0; },
            .FillAlpha => { x = if (bg := shown.style.buf[row].bg) bg.a else 0.0; },
            else => { x = prop.rest(); },
        }
    }
    return Pose{ x: x, v: 0.0 };
}

/// True when a hover-only `.Paint` frame sees the exact same quiescent inputs as `slab.shown`
/// (1:1 port of Blood `can_reuse_shown_pose`), enabling O(1) rotated-buffer hover update.
pub fn canReuseShownPose(
    comptime Msg: type,
    w: &Scene<Msg>,
    kind: FrameKind,
    is_build: bool,
    is_layout: bool,
    flushed_deferred_selection: bool,
    did_fullscreen: bool,
): bool {
    const n = w.slab.decl.len();
    if (w.shown_pose_gen == 0 || !kind.eql(FrameKind.Paint)) return false;
    if (is_build || is_layout || flushed_deferred_selection || did_fullscreen) return false;
    if (n == 0 || w.slab.shown.id.len != n || (w.slab.shown.exiting_from as usize) != n) return false;
    if (w.slab.shown.cancel_ime || w.slab.shown.scrolling || w.slab.shown.moving || w.slab.shown.bounds_settled) return false;
    if (w.slab.shown.has_state_opacity) return false;
    if (w.motion.items.len != 0 || w.motion.handoffs.len != 0) return false;
    if (w.motion.morph.pending || w.motion.sizing || w.motion.stretching || w.motion.styling) return false;
    if (w.scroll_moved || w.eph.scrollBusy(w.now_ns)) return false;
    if (w.eph.scroll_clock != w.last_commit_scroll_clock || w.pixelScaleDirty()) return false;
    if (w.pending_focus != null || !w.pending_focus_key.isNone()) return false;
    if (!w.auto_confirm && w.routing.staged.focus != null) return false;
    if (w.auto_confirm != w.last_commit_auto_confirm) return false;
    if (!w.eph.focus.eql(w.last_commit_focus) || !w.eph.press.eql(w.last_commit_press)) return false;
    if (w.eph.pointer_focus != w.last_commit_pointer_focus) return false;
    if (w.live_memo_state.reads_hover && !w.eph.hover.eql(w.live_memo_state.hovered)) return false;
    if (w.eph.cancel_ime || w.eph.caret != null || w.eph.selection != null || w.eph.preedit != null) return false;
    if (w.slab.decl.canvases.len > 0 && w.slab.decl.drifting()) return false;
    if (w.last_commit_had_tracks || w.trim_gen != w.last_commit_trim_gen) return false;
    if (!w.sidecars.eql(w.last_commit_sidecars)) return false;
    if (w.live_memo_state.edit_gen != w.last_commit_edit_gen) return false;
    if (w.slab.decl.styles.len != w.last_commit_styles_len) return false;
    if (w.slab.decl.palette_gen != w.last_commit_palette_gen) return false;
    if (w.a11y.diffs == 0) return false;
    if (declStyleSig(&w.slab.decl) != w.last_commit_style_sig) return false;
    if (markSignature(&w.a11y_decl) != w.a11y.marks_sig) return false;
    return true;
}

/// Checks the second-half rotated-buffer precondition for O(1) fast-hover reuse.
fn canRotatePrevForFastHover(
    comptime Msg: type,
    w: &Scene<Msg>,
    projects_paint: bool,
): bool {
    if (w.prev_pose_gen != w.shown_pose_gen) return false;
    if (w.slab.prev.id.len != w.slab.shown.id.len) return false;
    if ((w.slab.prev.exiting_from as usize) != w.slab.prev.id.len) return false;
    if (w.slab.prev.scrolling || w.slab.prev.moving || w.slab.prev.bounds_settled || w.slab.prev.cancel_ime) return false;
    if (w.slab.prev.focus_layer_alpha != 1.0 || w.slab.prev.focus_fade_anchor != NO_NODE) return false;
    const prev_fade_bits: u32 = @bitCast(w.slab.prev.focus_fade_alpha);
    if (prev_fade_bits != 0) return false;
    if (w.slab.prev.has_hover_effects != w.slab.shown.has_hover_effects || w.slab.prev.has_state_opacity) return false;
    if (w.last_projects_paint != projects_paint) return false;
    if (!w.eph.voice.eql(w.a11y.voice) || !w.eph.focus.eql(w.a11y.focus)) return false;
    if (w.a11y.scroll_clock != w.eph.scroll_clock || w.a11y.moving || w.a11y.scrolling) return false;
    return true;
}

/// Refreshes alpha-dependent hover sidecars (`clips`/`live`/`tris`/`surfaces`) and `surfaces_dirty`.
pub fn syncSceneHoverSidecars(comptime Msg: type, w: *Scene<Msg>): void ! RaiiColError {
    refreshHoverSidecars(&w.slab.decl, w.now_ns, *w.slab.shown)?;
    if (w.slab.decl.surfaces.len > 0) {
        w.surfaces_dirty = surfacesDiffer(w.slab.prev.surfaces.asSlice(), w.slab.shown.surfaces.asSlice());
    }
}

// ============================================================================
// Phase 3 Paint & Encode Execution + `PresentPlan` & `HeadlessStepBackend`
// ============================================================================

/// Structured output of Phase 3 (`Paint` + `Encode` + `A11y Diff`).
pub struct PaintPhaseOutcome {
    ran: bool = false,
    fast_hover: bool = false,
    repicked_hover: bool = false,
    encoded_gpu: bool = false,
    live_boxes_applied: usize = 0,
    a11y_changed: bool = false,
    a11y_update_size: usize = 0,
    quad_count: usize = 0,
    run_count: usize = 0,
    clip_count: usize = 0,
    stroke_count: usize = 0,
    tri_count: usize = 0,
    hit_count: usize = 0,
}

/// Complete Phase 4 Present plan handed to the host / backend after `stepFrame`.
pub struct PresentPlan {
    kind: FrameKind = FrameKind.Idle,
    frame_seq: u64 = 0,
    shown_ns: u64 = 0,
    painted: bool = false,
    layout_ran: bool = false,
    reused_memo_layout: bool = false,
    hover_fast_hit: bool = false,
    surfaces_dirty: bool = false,
    encoded_gpu: bool = false,
    live_nodes: usize = 0,
    ghost_nodes: usize = 0,
    hit_count: usize = 0,
    quad_count: usize = 0,
    run_count: usize = 0,
    clip_count: usize = 0,
    stroke_count: usize = 0,
    tri_count: usize = 0,
    card_count: usize = 0,
    a11y_changed: bool = false,
    a11y_node_count: usize = 0,
    a11y_update_size: usize = 0,
    did_fullscreen: bool = false,
    wants_frame_now: bool = false,
    wants_frame: bool = false,
    next_deadline_ns: u64? = null,
    frame_rate: FrameRate = FrameRate.Auto,
    should_quit: bool = false,
    phases_ran: u8 = 0,
}

/// Executes Phase 3 (`Paint`: commit -> focus/occlusion -> project -> route prepare -> hover
/// repick -> a11y diff -> pose cache update -> optional GPU encode) for `w`.
pub fn runPaintPhase(
    comptime Msg: type,
    w: *Scene<Msg>,
    kind: FrameKind,
    ctx: StepCtx,
    is_build: bool,
    is_layout: bool,
    flushed_deferred_selection: bool,
    projects_paint: bool,
    defer_encode: bool,
    scratch: *EncodeScratch,
): PaintPhaseOutcome ! RaiiColError {
    w.surfaces_dirty = false;
    const do_paint = switch (kind) { .Idle => false, else => true };
    if (!do_paint) return PaintPhaseOutcome{ ran: false };

    let out = PaintPhaseOutcome{ ran: true };
    if (w.eph.advanceStretches(w.now_ns)) w.scroll_moved = true;

    const hover_only = ctx.isHoverOnly();
    const did_fullscreen = ctx.didFullscreen();
    const quiescent_same_pose = hover_only
        && canReuseShownPose(Msg, w, kind, is_build, is_layout, flushed_deferred_selection, did_fullscreen);
    const fast_hover = quiescent_same_pose && canRotatePrevForFastHover(Msg, w, projects_paint);

    if (fast_hover) {
        out.fast_hover = true;
        w.hover_fast_hits = w.hover_fast_hits +% 1;
        w.telemetry.hover_fast_hits += 1;
        w.slab.swapShown();
        refreshLiveImageStamps(*w.slab.shown);
        syncHoverState(&w.slab.decl, &w.live_meta, *w.slab.shown, *w.slab.projected, projects_paint, w.eph.hover);
        * = w.routing.prepareAt(
            *w.latch,
            &w.members,
            &w.slab.decl,
            &w.slab.laid,
            &w.slab.shown,
            &w.live_meta,
            w.slab.projected.hits.asSlice(),
            w.live_fields.asSlice(),
            w.live_editors.asSlice(),
            w.live_field_stops.asSlice(),
            false,
            w.eph.pointer_x,
            w.eph.pointer_y,
            w.eph.focus,
            !w.staged && w.slab.decl.has_routes,
        )?;
        if (w.routing.prepared != null) {
            w.routing.routes_hash = w.live_routes_hash;
        }
    } else {
        const old_shown_gen = w.shown_pose_gen;
        if (!is_build && w.motion.morph.pending) {
            * = ensureTrackCapacity(w.alloc, *w.motion, &w.slab.decl, &w.slab.shown, kind)?;
        }
        w.slab.swapShown();
        w.prev_pose_gen = old_shown_gen;
        commit(
            &w.slab.decl,
            &w.slab.laid,
            &w.live_meta,
            &w.eph,
            &w.slab.prev,
            *w.motion,
            kind,
            w.now_ns,
            *w.slab.shown,
        )?;
        w.surfaces_dirty = surfacesDiffer(w.slab.prev.surfaces.asSlice(), w.slab.shown.surfaces.asSlice());

        const focus_before = w.eph.focus;
        const vis_before = w.slab.shown.focus_visible;
        const released_occluded = w.auto_confirm && w.releaseOccluded();
        if (released_occluded) {
            syncFocusShown(&w.slab.decl, &w.live_meta, &w.eph, *w.slab.shown);
        }
        const staged_focus = resolvePendingFocus(Msg, w);
        const focus_changed = released_occluded
            || !w.eph.focus.eql(focus_before)
            || w.slab.shown.focus_visible != vis_before;
        if (w.slab.shown.has_hover_effects && focus_changed) {
            syncSceneHoverSidecars(Msg, w)?;
        }

        const scrolled = w.scroll_moved || w.slab.shown.scrolling || w.slab.prev.scrolling;
        w.scroll_moved = false;
        const slid = w.springs_slides;
        w.springs_slides = false;
        const repick = (scrolled || slid) && w.eph.pointer.isHovers()
            && w.eph.pointer_x >= 0.0 && w.eph.pointer_y >= 0.0;

        const proj_mode = if (projects_paint) ProjectionMode.Paint else ProjectionMode.Input;
        projectFrame(&w.slab.decl, &w.slab.shown, &w.live_meta, proj_mode, *w.slab.projected)?;
        const picked_hover = w.routing.prepareAt(
            *w.latch,
            &w.members,
            &w.slab.decl,
            &w.slab.laid,
            &w.slab.shown,
            &w.live_meta,
            w.slab.projected.hits.asSlice(),
            w.live_fields.asSlice(),
            w.live_editors.asSlice(),
            w.live_field_stops.asSlice(),
            repick,
            w.eph.pointer_x,
            w.eph.pointer_y,
            w.eph.focus,
            !w.staged && w.slab.decl.has_routes,
        )?;
        if (w.routing.prepared != null) {
            w.routing.routes_hash = w.live_routes_hash;
            if (sf := staged_focus) {
                if (w.routing.stagedHasTab(sf)) w.routing.staged.focus = sf;
            }
        }

        // Post-scroll / post-motion hover repick loop (matching step.blood).
        if (repick && w.routing.prepared != null) {
            let next_hover: Id = NO_KEY;
            if (p := picked_hover) {
                if (admit(&w.authority, p) != null) next_hover = Id{ bits: p.target.owner.key };
            }
            if (w.eph.hoverTo(next_hover)) {
                out.repicked_hover = true;
                if (w.slab.shown.has_state_opacity) {
                    syncHoverEffects(&w.slab.decl, &w.live_meta, &w.eph, *w.slab.shown);
                    syncSceneHoverSidecars(Msg, w)?;
                    projectFrame(&w.slab.decl, &w.slab.shown, &w.live_meta, proj_mode, *w.slab.projected)?;
                    if (w.auto_confirm && w.slab.decl.has_overlay && w.releaseOccluded()) {
                        syncFocusShown(&w.slab.decl, &w.live_meta, &w.eph, *w.slab.shown);
                        syncSceneHoverSidecars(Msg, w)?;
                        projectFrame(&w.slab.decl, &w.slab.shown, &w.live_meta, proj_mode, *w.slab.projected)?;
                    }
                    * = w.routing.prepareAt(
                        *w.latch,
                        &w.members,
                        &w.slab.decl,
                        &w.slab.laid,
                        &w.slab.shown,
                        &w.live_meta,
                        w.slab.projected.hits.asSlice(),
                        w.live_fields.asSlice(),
                        w.live_editors.asSlice(),
                        w.live_field_stops.asSlice(),
                        false,
                        w.eph.pointer_x,
                        w.eph.pointer_y,
                        w.eph.focus,
                        !w.staged && w.slab.decl.has_routes,
                    )?;
                    if (w.routing.prepared != null) {
                        w.routing.routes_hash = w.live_routes_hash;
                        if (sf := staged_focus) {
                            if (w.routing.stagedHasTab(sf)) w.routing.staged.focus = sf;
                        }
                    }
                } else {
                    syncHoverState(&w.slab.decl, &w.live_meta, *w.slab.shown, *w.slab.projected, projects_paint, next_hover);
                }
                if (w.live_memo_state.reads_hover) {
                    w.pending = FrameKind.join(w.pending, FrameKind.rebuild(w.hoverCause()));
                }
            }
        }

        // Accessibility semantic tree synchronization & incremental diff.
        syncDeclToA11y(&w.slab.decl, &w.live_meta, *w.a11y_decl)?;
        syncShownToA11y(&w.slab.shown, w.slab.viewport_w, w.slab.viewport_h, *w.a11y_shown)?;
        const a11y_eph = A11yEphemera{
            focus: w.eph.focus,
            voice: w.eph.voice,
            scroll_clock: w.eph.scroll_clock,
        };
        const diffs_before = w.a11y.diffs;
        w.a11y.sync(&w.a11y_decl, &w.a11y_shown, a11y_eph, is_layout)?;
        if (w.a11y.diffs != diffs_before) w.telemetry.a11y_diffs += 1;

        const preserved_pose = quiescent_same_pose
            && !w.surfaces_dirty
            && !released_occluded
            && staged_focus == null
            && !repick
            && !w.slab.shown.moving
            && !w.slab.shown.scrolling
            && !w.slab.shown.bounds_settled
            && !w.slab.shown.cancel_ime
            && w.slab.shown.id.len == w.slab.decl.len()
            && (w.slab.shown.exiting_from as usize) == w.slab.shown.id.len
            && w.slab.shown.id.len > 0;
        if (preserved_pose) {
            w.shown_pose_gen = old_shown_gen;
        } else {
            const next_gen = old_shown_gen +% 1;
            w.shown_pose_gen = if (next_gen == 0) 1 else next_gen;
        }

        w.last_commit_focus = w.eph.focus;
        w.last_commit_press = w.eph.press;
        w.last_commit_pointer_focus = w.eph.pointer_focus;
        w.last_commit_auto_confirm = w.auto_confirm;
        w.last_commit_scroll_clock = w.eph.scroll_clock;
        const scale_bits: u32 = @bitCast(w.eph.pixel_scale);
        w.last_commit_pixel_scale = scale_bits;
        w.last_commit_sidecars = w.sidecars;
        w.last_commit_edit_gen = w.live_memo_state.edit_gen;
        w.last_commit_styles_len = w.slab.decl.styles.len;
        w.last_commit_palette_gen = w.slab.decl.palette_gen;
        w.last_commit_style_sig = declStyleSig(&w.slab.decl);
        w.last_commit_had_tracks = w.motion.items.len != 0 || w.motion.handoffs.len != 0;
        w.last_commit_trim_gen = w.trim_gen;
        w.last_projects_paint = projects_paint;
    }

    w.slab.recordPhase(FramePhase.Paint)?;

    // Optional Phase 3 GPU FrameBuffers encoding (skipped when `defer_encode` is true).
    if (!defer_encode) {
        out.live_boxes_applied = encodeFrameToScratch(&w.slab.decl, &w.slab.shown, &w.live_boxes, scratch)?;
        out.encoded_gpu = true;
        out.quad_count = scratch.quadCount();
        out.run_count = scratch.runCount();
        out.clip_count = scratch.clipCount();
        out.stroke_count = scratch.strokeCount();
        out.tri_count = scratch.triCount();
        w.telemetry.encode_calls += 1;
    }
    if (!out.encoded_gpu) {
        out.quad_count = w.slab.projected.quads.len;
        out.run_count = w.slab.projected.runs.len;
    }
    out.hit_count = w.slab.projected.hits.len;
    out.a11y_changed = !w.a11y.update.isEmpty();
    out.a11y_update_size = w.a11y.update.size();
    return out;
}

// ============================================================================
// Headless Deterministic Backend (`HeadlessStepBackend`)
// ============================================================================

/// Deterministic headless backend implementing the Blood `ui.engine.Backend` contract:
/// records every presented frame, fullscreen toggle, accessibility update count, and optional
/// encoded GPU `FrameBuffers` without touching any OS windowing API.
pub struct HeadlessStepBackend {
    projects_paint: bool = true,
    presents: u64 = 0,
    a11y_pushes: u64 = 0,
    fullscreen_toggles: u64 = 0,
    last_kind: FrameKind = FrameKind.Idle,
    last_plan: PresentPlan = PresentPlan{},
    history: ManagedVec<PresentPlan>,
    max_history: usize = 64,

    static fn init(alloc: std.mem.Allocator, projects_paint: bool): HeadlessStepBackend {
        return HeadlessStepBackend{
            projects_paint: projects_paint,
            history: ManagedVec<PresentPlan>.init(alloc),
        };
    }

    fn onFullscreen(*_) { _.fullscreen_toggles += 1; }

    fn onPresent(*_, plan: PresentPlan): void ! RaiiColError {
        _.presents += 1;
        _.last_kind = plan.kind;
        _.last_plan = plan;
        if (plan.a11y_changed) _.a11y_pushes += 1;
        if (_.history.len < _.max_history) {
            _.history.push(plan)?;
        }
    }

    fn reset(*_) {
        _.presents = 0;
        _.a11y_pushes = 0;
        _.fullscreen_toggles = 0;
        _.last_kind = FrameKind.Idle;
        _.last_plan = PresentPlan{};
        _.history.clearRetainingCapacity();
    }

    fn deinit(*_) { _.~init(); }
    ~init() { _.history.~init(); }
}
