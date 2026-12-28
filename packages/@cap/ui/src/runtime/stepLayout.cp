// Origin: Ported from _ref/blood/pkg/ui/step.blood and _ref/blood/pkg/ui/step_host.blood (MIT, anomalyco/blood, commit 302a713fa5f2)
// Phase 1 (Build / Draft / Probe) & Phase 2 (Layout / Memo-Region / Taffy / Host-Measure Retry)
// Frame Step Engine: `stepBegin`, `prepareBuildView`, `finalizeBuildPhase`, `stepEndDraw`,
// `stepAbortDraw`, `beginDraft`, `finishRefreshLive`, `declStyleSig`, `membersFingerprint`,
// `listShiftTarget`, `shiftList`, `runLayoutPhase`, and host-measured retry loops
// (`HostMeasureContext`, `stepHostMeasureLoop`, `stepHostDeferred`). 100% Pure Safe CP Strict-RAII.

import std from "std";
import { ManagedVec, RaiiColError } from "cap:col";
import { Id, NO_KEY, NO_NODE, Rect, isFiniteF32, nonnegF32 } from "../gpu/abi.cp";
import { Justify } from "../style.cp";
import {
    Cause, Decl, FrameKind, FramePhase, Laid, NodeKind, Shown,
} from "../slab/slab.cp";
import {
    LayoutBridgeError, TaffyLayoutBridge, TextMeasurer, insetSpan, placeFrame,
} from "../slab/layout.cp";
import { MemoBook } from "../slab/memo.cp";
import { Tracks } from "../slab/motion.cp";
import { MotionPref, Prop } from "../motion/track.cp";
import { FieldBinding, FieldKind } from "../view/events.cp";
import { Action, AuthorityRegistry, Membership, Target } from "../routing/authority.cp";
import { Ephemera } from "../routing/ephemera.cp";
import { syncFocusShown } from "../routing/projection.cp";
import { ringVisible } from "../routing/projectionHit.cp";
import { WindowSidecarCaps, ensureSidecars, ensureTrackCapacity } from "../window/reserve.cp";
import {
    STEP_FLAG_FULLSCREEN, STEP_FLAG_HOVER_ONLY, STEP_FLAG_NEED_DRAW, Scene, StepCtx,
} from "./stepCore.cp";
import { splitmixMix, takeMemoBook } from "./helpers.cp";

// ============================================================================
// Constants & Hashing Fingerprints (1:1 parity with step.blood)
// ============================================================================

const FNV_BASIS_U64: u64 = 14695981039346656037;
const SPLITMIX_GAMMA_U64: u64 = 0x9E37_79B9_7F4A_7C15;
pub const MAX_MEASURE_RETRY_PASSES: u8 = 3;

@inline
fn mixDecl(h: u64, x: u64): u64 {
    return splitmixMix((h ^ x) +% SPLITMIX_GAMMA_U64);
}

@inline
fn justifyTag(j: Justify): u64 {
    switch (j) {
        .Start => return 0,
        .Center => return 1,
        .End => return 2,
        .SpaceBetween => return 3,
        .SpaceAround => return 4,
        .SpaceEvenly => return 5,
    }
}

@inline
fn f32BitsU64(v: f32): u64 {
    const b: u32 = @bitCast(v);
    return b as u64;
}

/// Fingerprint of per-node style slots, `Box` layout columns, and `Decl` sidecar lengths.
/// Used by `canReuseShownPose` to validate quiescent hover-only `.Paint` reuse in O(N).
pub fn declStyleSig(d: &Decl): u64 {
    const n = d.len();
    let h = mixDecl(FNV_BASIS_U64, n as u64);
    h = mixDecl(h, d.styles.len as u64);
    h = mixDecl(h, d.bytes.len as u64);
    h = mixDecl(h, (d.shares.len as u64) ^ ((d.canvases.len as u64) << 32));
    h = mixDecl(h, (d.strokes.len as u64) ^ ((d.surfaces.len as u64) << 32));
    h = mixDecl(h, (d.tris.len as u64) ^ ((d.slides.len as u64) << 32));
    h = mixDecl(h, (d.live_boxes.len as u64) ^ ((d.paints.len as u64) << 32));
    h = mixDecl(h, d.paint_texts.len as u64);
    h = mixDecl(h, (d.images.len as u64) ^ ((d.icons.len as u64) << 32));
    if (d.style.len != n || d.justify.len != n || d.snap.len != n || d.pad.len != n
        || d.min_w.len != n || d.max_w.len != n || d.min_h.len != n || d.max_h.len != n) {
        h = mixDecl(h, (d.style.len as u64) ^ ((d.justify.len as u64) << 32));
        h = mixDecl(h, (d.snap.len as u64) ^ ((d.min_w.len as u64) << 32));
        h = mixDecl(h, (d.max_w.len as u64) ^ ((d.min_h.len as u64) << 32));
        return mixDecl(h, (d.max_h.len as u64) ^ ((d.pad.len as u64) << 32));
    }
    let i: usize = 0;
    while (i < n) : (i += 1) {
        const p = d.pad.buf[i];
        const flags: u64 = justifyTag(d.justify.buf[i])
            | (if (d.snap.buf[i]) @as(u64, 8) else 0)
            | (if (p.specified) @as(u64, 16) else 0);
        h = mixDecl(h, (d.style.buf[i] as u64) | (flags << 32));
        if (p.specified) {
            const ph = f32BitsU64(p.left) | (f32BitsU64(p.right) << 32);
            const pv = f32BitsU64(p.top) | (f32BitsU64(p.bottom) << 32);
            h = mixDecl(mixDecl(h, ph), pv);
        }
        const bw = f32BitsU64(d.min_w.buf[i]) | (f32BitsU64(d.max_w.buf[i]) << 32);
        const bh = f32BitsU64(d.min_h.buf[i]) | (f32BitsU64(d.max_h.buf[i]) << 32);
        if (bw != 0 || bh != 0) {
            h = mixDecl(mixDecl(h, bw), bh);
        }
    }
    return h;
}

/// Deterministic fingerprint of `Membership` + `FieldBinding`s for route-step change detection.
pub fn membersFingerprint(m: &Membership, fields: []const FieldBinding): u64 {
    let h = splitmixMix((m.live.len as u64) ^ ((m.shortcuts.len as u64) << 32) ^ ((fields.len as u64) << 48));
    let i: usize = 0;
    while (i < m.live.len) : (i += 1) {
        const item = m.live.buf[i];
        const flags: u64 = (if (item.disabled) @as(u64, 1) else 0)
            | (if (item.blocked) @as(u64, 2) else 0)
            | (if (item.draggable) @as(u64, 4) else 0)
            | (if (item.input_mask != 0) @as(u64, 8) else 0)
            | (if (item.right_click) @as(u64, 16) else 0);
        const pk: u64 = if (p := item.parent) (p.key ^ (p.gen << 1)) else 0;
        h = splitmixMix(h ^ item.owner.key);
        h = splitmixMix(h ^ item.owner.gen ^ ((item.action.toU32() as u64) << 48) ^ (flags << 56));
        h = splitmixMix(h ^ pk);
        h = splitmixMix(h ^ (item.input_mask as u64));
    }
    i = 0;
    while (i < m.shortcuts.len) : (i += 1) {
        const sc = m.shortcuts.buf[i];
        h = splitmixMix(h ^ sc.key ^ (sc.gen << 17));
    }
    i = 0;
    while (i < fields.len) : (i += 1) {
        const f = fields[i];
        const fk: u64 = if (f.kind == FieldKind.SingleLine) 1 else 2;
        const fr: u64 = if (f.read_only) 4 else 0;
        h = splitmixMix(h ^ f.id.bits ^ ((fk | fr) << 56));
    }
    return h;
}

// ============================================================================
// Residual List Shift (`listShiftTarget`, `shiftList`)
// ============================================================================

/// Validates whether a live, non-sticky `Kind.List` can shift by `dy` as a `.Paint`-only
/// residual offset because the already-laid-out overscan rows still cover its viewport.
pub fn listShiftTarget(
    decl: &Decl, laid: &Laid, shown: &Shown, id: Id, cur: f32, dy: f32,
): f32? {
    const ix = decl.find(id) ?? return null;
    const u: usize = ix as usize;
    const n = decl.len();
    if (u >= n || u >= laid.target.len || u >= shown.id.len) return null;
    if (!shown.id.buf[u].eql(id)) return null;
    let at_u: usize = 0;
    switch (decl.kind.buf[u]) {
        .List at => { at_u = at as usize; },
        else => return null,
    }
    if (at_u >= decl.lists.len) return null;
    const la = decl.lists.buf[at_u];
    const has_sticky = la.sticky != null;
    if (has_sticky) return null;
    if (dy == 0.0) return cur;
    const next = cur + dy;
    if (!isFiniteF32(next)) return null;
    const r = laid.target.buf[u];
    const bw = nonnegF32(decl.styleOf(u).border_w);
    const sp = insetSpan(r.y, r.h, bw);
    const inner_top = sp.pos;
    const inner_bottom = sp.pos + sp.len;
    if (!isFiniteF32(inner_top) || !isFiniteF32(inner_bottom)) return null;
    const end: usize = decl.end_idx.buf[u] as usize;
    if (end > n || end > laid.target.len) return null;
    const first_child = u + 1;
    if (first_child >= end) {
        if (la.count > 0) return null;
        return next;
    }
    let last_child = first_child;
    let j = first_child;
    while (j < end) {
        last_child = j;
        const next_j: usize = decl.end_idx.buf[j] as usize;
        if (next_j <= j) return null;
        j = next_j;
    }
    if (la.first > 0) {
        const first_y = laid.target.buf[first_child].y;
        if (!isFiniteF32(first_y) || first_y - next > inner_top) return null;
    }
    if (la.end < la.count) {
        const lr = laid.target.buf[last_child];
        const last_bottom = lr.y + lr.h;
        if (!isFiniteF32(last_bottom) || last_bottom - next < inner_bottom) return null;
    }
    return next;
}

/// Shifts a live, non-sticky `Kind.List` by `dy` logical points as a `.Paint`-only update.
pub fn shiftList(comptime Msg: type, w: *Scene<Msg>, id: Id, dy: f32): bool {
    if (id.isNone() || !isFiniteF32(dy) || w.staged) return false;
    switch (w.pending) {
        .Rebuild _, .Relayout => return false,
        else => {},
    }
    const cur = w.eph.scrollOf(id);
    const next = listShiftTarget(&w.slab.decl, &w.slab.laid, &w.slab.shown, id, cur, dy) ?? return false;
    if (next == cur) return true;
    if (!w.eph.setListScroll(id, next, w.now_ns)) return false;
    w.scroll_moved = true;
    w.hover_only_paint = false;
    w.pending = FrameKind.join(w.pending, FrameKind.Paint);
    return true;
}

// ============================================================================
// Focus Resolution, Authority Admission & Alpha-Entering Helpers
// ============================================================================

/// True when `t` is still enabled and matches its live authority entry.
pub fn targetLiveAdmitted(a: &AuthorityRegistry, t: Target): bool {
    if (r := a.right(t.owner.key)) return r.enabled && r.target.eql(t);
    return false;
}

/// Giving a button keyboard focus ends text editing, even if pointer focus named the same control.
pub fn focusButton(eph: *Ephemera, id: Id): bool {
    const editing = eph.caret != null || eph.selection != null;
    if (editing) {
        eph.caret = null;
        eph.selection = null;
    }
    const moved = eph.focusTo(id);
    return editing || moved;
}

pub fn clearPendingFocus(comptime Msg: type, w: *Scene<Msg>) {
    w.hover_only_paint = false;
    w.pending_focus = null;
    w.pending_focus_key = NO_KEY;
    w.routing.clearProvisionalFocus();
}

pub fn validatePendingFocus(comptime Msg: type, w: *Scene<Msg>) {
    w.hover_only_paint = false;
    if (pf := w.pending_focus) {
        if (!targetLiveAdmitted(&w.authority, pf)) w.pending_focus = null;
    }
}

/// True when `id` has an active enter-fade (`Prop.Alpha`) track targeting > 0.
pub fn alphaEntering(m: &Tracks, id: Id, now_ns: u64): bool {
    if (m.pref == MotionPref.Instant) return false;
    let i: usize = 0;
    while (i < m.items.len) : (i += 1) {
        const it = m.items.buf[i];
        if (it.id.eql(id) && it.prop == Prop.Alpha && it.s.busy(now_ns) && it.s.seg.target > 0.0) {
            return true;
        }
    }
    return false;
}

/// True when node `i` or any ancestor is currently fading in.
pub fn focusEntering(d: &Decl, m: &Tracks, i: usize, now_ns: u64): bool {
    const bound = d.len();
    let cur = i;
    let steps: usize = 0;
    while (steps < bound && cur < d.id.len && cur < d.parent.len) : (steps += 1) {
        if (alphaEntering(m, d.id.buf[cur], now_ns)) return true;
        const p = d.parent.buf[cur];
        if (p == NO_NODE) return false;
        cur = p as usize;
    }
    return false;
}

/// Returns the node index of `id` if it is currently mounted at zero alpha (waiting to fade in).
pub fn focusZeroAlphaNode(d: &Decl, shown: &Shown, id: Id): usize? {
    const ix = d.find(id) ?? return null;
    const u: usize = ix as usize;
    if (u >= shown.liveRowLen() || !shown.id.buf[u].eql(id)) return null;
    if (shown.alpha.buf[u] <= 0.0) return u;
    return null;
}

pub enum FocusTiming: u8 {
    AfterDraw = 0,
    BeforeDraw = 1,
}

/// Applies `Effect.Focus` against the current scene and authority registry.
pub fn applyFocusEffect(comptime Msg: type, w: *Scene<Msg>, key_id: Id, timing: FocusTiming): bool {
    clearPendingFocus(Msg, w);
    if (key_id.isNone()) {
        return focusButton(*w.eph, NO_KEY);
    }
    if (pick := w.control(key_id)) {
        const moved = focusButton(*w.eph, key_id);
        w.eph.focus_owner = pick.target.owner;
        return moved;
    }
    const moved = focusButton(*w.eph, NO_KEY);
    if (r := w.authority.right(key_id.bits)) {
        if (r.enabled && r.target.window == w.routing.window
            && (r.target.action == Action.Press.toU32()
                || r.target.action == Action.Field.toU32())) {
            w.pending_focus = r.target;
            return true;
        }
    }
    if (timing == FocusTiming.BeforeDraw) {
        w.pending_focus_key = key_id;
        w.pending = FrameKind.join(w.pending, FrameKind.rebuild(Cause.Msg));
        return false;
    }
    return moved;
}

pub fn resolvePendingFocusKey(comptime Msg: type, w: *Scene<Msg>): bool {
    const key_id = w.pending_focus_key;
    if (key_id.isNone()) return false;
    w.pending_focus_key = NO_KEY;
    return applyFocusEffect(Msg, w, key_id, FocusTiming.AfterDraw);
}

pub fn activateConfirmedFocus(comptime Msg: type, w: *Scene<Msg>, target: Target): bool {
    w.hover_only_paint = false;
    if (!targetLiveAdmitted(&w.authority, target)) return false;
    const id = Id{ bits: target.owner.key };
    const pick = w.control(id) ?? return false;
    if (!pick.target.eql(target)) return false;
    if (!w.eph.focus.isNone() && !w.eph.focus.eql(id)) return false;
    const moved = focusButton(*w.eph, id);
    w.eph.focus_owner = target.owner;
    return moved;
}

/// Resolves deferred `pending_focus` once the target becomes visible in `shown`.
pub fn resolvePendingFocus(comptime Msg: type, w: *Scene<Msg>): Target? {
    let candidate: Target? = w.pending_focus;
    if (candidate == null && !w.auto_confirm) candidate = w.routing.staged.focus;
    w.pending_focus = null;
    const target = candidate ?? return null;
    if (!targetLiveAdmitted(&w.authority, target)) return null;
    const id = Id{ bits: target.owner.key };
    if (ringVisible(&w.slab.decl, &w.slab.shown, &w.live_meta, id)) {
        if (w.auto_confirm) {
            if (!w.eph.focus.isNone() && !w.eph.focus.eql(id)) return null;
            * = focusButton(*w.eph, id);
            w.eph.focus_owner = target.owner;
            syncFocusShown(&w.slab.decl, &w.live_meta, &w.eph, *w.slab.shown);
            return null;
        }
        return target;
    }
    if (node := focusZeroAlphaNode(&w.slab.decl, &w.slab.shown, id)) {
        if (focusEntering(&w.slab.decl, &w.motion, node, w.now_ns)) {
            w.pending_focus = target;
        }
    }
    return null;
}

// ============================================================================
// Phase 1 Build Lifecycle: `stepBegin`, `prepareBuildView`, `stepEndDraw`,
// `beginDraft`, `finishRefreshLive`, `stepAbortDraw`
// ============================================================================

/// Reuses a matching staged draft declaration in O(1), or prepares `w.slab.decl` for a fresh
/// `draw` call (returning `true` when the caller must draw then call `stepEndDraw`).
pub fn prepareBuildView(comptime Msg: type, w: *Scene<Msg>): bool ! RaiiColError {
    const measure_dropped = w.staged_measure_dropped;
    w.staged_measure_dropped = false;
    const draft_hover_ok = !w.draft_memo_state.reads_hover || w.draft_memo_state.hovered.eql(w.eph.hover);
    const can_reuse = w.staged
        && !measure_dropped
        && w.pending_focus_key.isNone()
        && w.draft_now_ns == w.now_ns
        && w.draft_memo_state.vw == w.slab.viewport_w
        && w.draft_memo_state.vh == w.slab.viewport_h
        && draft_hover_ok;
    if (can_reuse) {
        w.swapDrawTarget();
        w.staged = false;
        const need = w.slab.decl.len();
        if (need > w.slab.shown.ghost_cap) w.ensureCapacity(need)?;
        ensureSidecars(*w.slab.decl, *w.draft_decl, *w.slab.shown, *w.slab.prev, *w.sidecars)?;
        w.members.applyBlocks(*w.slab.decl)?;
        w.bindMessages()?;
        w.telemetry.warm_reuses += 1;
        return false;
    }
    takeMemoBook(Msg, *w.memo, *w.draft_memo);
    w.slab.decl.clear();
    w.live_meta.clear();
    w.live_msgs.clearRetainingCapacity();
    w.live_fields.clearRetainingCapacity();
    w.live_field_stops.clearRetainingCapacity();
    w.live_editors.clearRetainingCapacity();
    w.memo.advance()?;
    w.live_memo_state.beginFrame(w.routing.window, w.slab.viewport_w, w.slab.viewport_h, w.eph.hover);
    return true;
}

/// Starts size springs (if any) and records `FramePhase.Build`.
pub fn finalizeBuildPhase(comptime Msg: type, w: *Scene<Msg>, kind: FrameKind): void ! RaiiColError {
    * = ensureTrackCapacity(w.alloc, *w.motion, &w.slab.decl, &w.slab.shown, kind)?;
    w.motion.startSizes(&w.slab.decl, &w.slab.shown, w.now_ns, kind, *w.sizes)?;
    w.slab.recordPhase(FramePhase.Build)?;
}

/// Finishes Phase 1 (`Build`) after the caller populated `w.slab.decl` / `w.live_meta` / `w.live_msgs`.
pub fn stepEndDraw(comptime Msg: type, w: *Scene<Msg>, kind: FrameKind): void ! RaiiColError {
    const need = w.slab.decl.len();
    if (need > w.slab.shown.ghost_cap) w.ensureCapacity(need)?;
    ensureSidecars(*w.slab.decl, *w.draft_decl, *w.slab.shown, *w.slab.prev, *w.sidecars)?;
    w.members.sync(
        *w.authority,
        w.routing.window,
        &w.slab.decl,
        &w.live_meta,
        w.live_editors.asSlice(),
    )?;
    w.staged = false;
    w.staged_measure_dropped = false;
    const had_drag = w.eph.drag != null;
    * = w.releaseUnmounted();
    if (had_drag && w.eph.drag == null) {
        w.refreshPendingInputLeave();
        w.drag_cleared_leave_target = if (w.eph.pointer.isTouches()) null else w.eph.input_hover;
    }
    if (w.live_memo_state.reads_hover && !w.eph.hover.eql(w.live_memo_state.hovered)) {
        w.pending = FrameKind.join(w.pending, FrameKind.rebuild(w.hoverCause()));
    }
    * = resolvePendingFocusKey(Msg, w);
    validatePendingFocus(Msg, w);
    w.live_routes_hash = membersFingerprint(&w.members, w.live_fields.asSlice());
    w.members.applyBlocks(*w.slab.decl)?;
    w.bindMessages()?;
    finalizeBuildPhase(Msg, w, kind)?;
}

/// Opens a fresh draft declaration pass (`w.draft_decl`) without disturbing the visible frame.
pub fn beginDraft(comptime Msg: type, w: *Scene<Msg>): void ! RaiiColError {
    w.hover_only_paint = false;
    w.staged = false;
    w.staged_measure_dropped = false;
    takeMemoBook(Msg, *w.draft_memo, *w.memo);
    w.draft_decl.clear();
    w.draft_meta.clear();
    w.draft_msgs.clearRetainingCapacity();
    w.draft_fields.clearRetainingCapacity();
    w.draft_field_stops.clearRetainingCapacity();
    w.draft_editors.clearRetainingCapacity();
    w.draft_memo.advance()?;
    w.draft_memo_state.beginFrame(w.routing.window, w.slab.viewport_w, w.slab.viewport_h, w.eph.hover);
    w.draft_now_ns = w.now_ns;
}

/// Finishes staging `w.draft_decl` after an update-turn draw without touching visible routes.
pub fn finishRefreshLive(comptime Msg: type, w: *Scene<Msg>): void ! RaiiColError {
    const need = w.draft_decl.len();
    if (need > w.slab.shown.ghost_cap) w.ensureMembershipCapacity(need)?;
    ensureSidecars(*w.draft_decl, *w.slab.decl, *w.slab.shown, *w.slab.prev, *w.sidecars)?;
    w.members.sync(
        *w.authority,
        w.routing.window,
        &w.draft_decl,
        &w.draft_meta,
        w.draft_editors.asSlice(),
    )?;
    w.staged = true;
    w.staged_measure_dropped = false;
    const had_drag = w.eph.drag != null;
    * = w.releaseUnmounted();
    if (had_drag && w.eph.drag == null) {
        w.drag_cleared_leave_target = if (w.eph.pointer.isTouches()) null else w.eph.input_hover;
    }
    if (resolvePendingFocusKey(Msg, w)) {
        w.pending = FrameKind.join(w.pending, FrameKind.Paint);
    }
    validatePendingFocus(Msg, w);
    w.live_routes_hash = membersFingerprint(&w.members, w.draft_fields.asSlice());
}

/// Rolls back partial build state when a caller's draw callback aborts mid-step.
pub fn stepAbortDraw(comptime Msg: type, w: *Scene<Msg>, kind: FrameKind) {
    w.slab.decl.clear();
    w.live_meta.clear();
    w.live_msgs.clearRetainingCapacity();
    w.memo.stack.clearRetainingCapacity();
    w.memo.recording = null;
    w.draft_memo.stack.clearRetainingCapacity();
    w.draft_memo.recording = null;
    w.staged = false;
    w.staged_measure_dropped = false;
    w.hover_only_paint = false;
    w.sidecars = WindowSidecarCaps{};
    w.pending = FrameKind.join(w.pending, kind);
}

/// Pre-draw prologue of a frame step (1:1 port of Blood `step_begin`):
/// reconciles pending kind, scroll clock, pixel-scale changes, hover staleness, fullscreen
/// toggle, and Phase 1 build preparation.
pub fn stepBegin(comptime Msg: type, w: *Scene<Msg>): StepCtx ! RaiiColError {
    if (!w.routing.preserve_pointer) {
        w.routing.pointer_frozen = false;
        w.routing.pointer_frame.block = null;
    }
    const external_step = w.frames != w.last_step_frames;
    if (external_step) {
        w.shown_pose_gen = 0;
        w.prev_pose_gen = 0;
    }
    let hover_only = w.hover_only_paint && !external_step;
    w.hover_only_paint = false;
    let kind = w.pending;
    w.pending = FrameKind.Idle;
    if (pf := w.pending_focus) {
        if (targetLiveAdmitted(&w.authority, pf) && w.now_ns > w.shown_ns) {
            kind = FrameKind.join(kind, FrameKind.Paint);
            hover_only = false;
        }
    }
    if (w.pixelScaleDirty() && w.eph.scroll_clock == w.last_commit_scroll_clock) {
        w.eph.scroll_clock = w.eph.scroll_clock +% 1;
    }
    if (w.eph.scroll_clock != w.last_commit_scroll_clock) {
        kind = FrameKind.join(kind, FrameKind.Paint);
        hover_only = false;
        w.scroll_moved = true;
    }
    const hover_stale = if (w.staged)
        (w.draft_memo_state.reads_hover && !w.eph.hover.eql(w.draft_memo_state.hovered))
    else
        (w.live_memo_state.reads_hover && !w.eph.hover.eql(w.live_memo_state.hovered));
    if (hover_stale) {
        kind = FrameKind.join(kind, FrameKind.rebuild(w.hoverCause()));
        hover_only = false;
    }
    w.slab.beginTurn();
    w.a11y.begin();
    const is_build = switch (kind) { .Rebuild _ => true, else => false };
    const did_fullscreen = w.fullscreen;
    if (did_fullscreen) w.fullscreen = false;
    let need_draw = false;
    if (is_build) {
        if (prepareBuildView(Msg, w)?) {
            need_draw = true;
        } else {
            finalizeBuildPhase(Msg, w, kind)?;
        }
    }
    const flags: u8 = (if (hover_only) STEP_FLAG_HOVER_ONLY else 0)
        | (if (did_fullscreen) STEP_FLAG_FULLSCREEN else 0)
        | (if (need_draw) STEP_FLAG_NEED_DRAW else 0);
    return StepCtx{ kind: kind, flags: flags };
}

// ============================================================================
// Phase 2 Layout Engine Orchestration & Host Measurement Retries (`step_host.blood`)
// ============================================================================

/// Layout engine strategy for Phase 2 (`Layout`).
pub enum LayoutMode: u8 {
    /// Default 2-pass slab layout with `MemoBook` subtree layout reuse when eligible.
    SlabWithMemo = 0,
    /// Direct 2-pass slab layout (`placeFrame`) without memo layout reuse.
    SlabDirect = 1,
    /// CSS Flexbox/Grid layout via `packages/taffy` (`TaffyLayoutBridge`).
    TaffyBridge = 2,
}

/// Result metrics returned by Phase 2 (`runLayoutPhase`).
pub struct LayoutOutcome {
    ran: bool = false,
    reused_memo_regions: bool = false,
    used_taffy: bool = false,
    scrolls_fitted: bool = false,
    layout_rev: u64 = 0,
}

/// Runs Phase 2 (`Layout`) for `w` when `kind` is `Rebuild` or `Relayout`:
/// attempts `MemoBook` region layout reuse on clean builds, falls back to `placeFrame`,
/// clears list residual scrolls on build, fits scroll bounds, and records `FramePhase.Layout`.
pub fn runLayoutPhase(
    comptime Msg: type,
    w: *Scene<Msg>,
    kind: FrameKind,
    measurer: &TextMeasurer,
    mode: LayoutMode,
): LayoutOutcome ! RaiiColError {
    const is_build = switch (kind) { .Rebuild _ => true, else => false };
    const do_layout = is_build || kind.eql(FrameKind.Relayout);
    if (!do_layout) return LayoutOutcome{ ran: false, layout_rev: w.slab.laid.layout_rev };

    let reused_memo = false;

    if (mode == LayoutMode.SlabWithMemo && is_build && !w.motion.sizing && w.memo.runs.len > 0) {
        reused_memo = w.memo.solveRegionsIfReady(
            &w.slab.decl,
            w.slab.viewport_w,
            w.slab.viewport_h,
            measurer,
            *w.slab.laid,
        )?;
    }
    if (!reused_memo) {
        placeFrame(
            &w.slab.decl,
            w.slab.viewport_w,
            w.slab.viewport_h,
            measurer,
            &w.motion,
            w.now_ns,
            *w.sizes,
            *w.slab.laid,
        )?;
    }

    let scrolls_fitted = false;
    if (is_build && w.eph.clearListScrolls(&w.slab.decl, w.now_ns)) {
        w.scroll_moved = true;
        scrolls_fitted = true;
    }
    if (w.eph.fitScrolls(&w.slab.decl, &w.slab.laid, w.now_ns)) {
        w.scroll_moved = true;
        scrolls_fitted = true;
    }
    w.slab.recordPhase(FramePhase.Layout)?;

    return LayoutOutcome{
        ran: true,
        reused_memo_regions: reused_memo,
        used_taffy: false,
        scrolls_fitted: scrolls_fitted,
        layout_rev: w.slab.laid.layout_rev,
    };
}

/// Runs Phase 2 (`Layout`) via `packages/taffy` (`TaffyLayoutBridge`), falling back to
/// `placeFrame` if `w.motion.sizing` is active or Taffy reports an error.
pub fn runLayoutPhaseWithTaffy(
    comptime Msg: type,
    w: *Scene<Msg>,
    kind: FrameKind,
    measurer: &TextMeasurer,
    bridge: *TaffyLayoutBridge,
): LayoutOutcome ! RaiiColError {
    const is_build = switch (kind) { .Rebuild _ => true, else => false };
    const do_layout = is_build || kind.eql(FrameKind.Relayout);
    if (!do_layout) return LayoutOutcome{ ran: false, layout_rev: w.slab.laid.layout_rev };

    let used_taffy = false;
    if (!w.motion.sizing) {
        const taffy_ok = blk: {
            bridge.layoutDecl(&w.slab.decl, w.slab.viewport_w, w.slab.viewport_h, measurer, *w.slab.laid) catch |e| {
                * = e;
                break :blk false;
            };
            break :blk true;
        };
        used_taffy = taffy_ok;
    }
    if (!used_taffy) {
        placeFrame(
            &w.slab.decl,
            w.slab.viewport_w,
            w.slab.viewport_h,
            measurer,
            &w.motion,
            w.now_ns,
            *w.sizes,
            *w.slab.laid,
        )?;
    }
    let scrolls_fitted = false;
    if (is_build && w.eph.clearListScrolls(&w.slab.decl, w.now_ns)) {
        w.scroll_moved = true;
        scrolls_fitted = true;
    }
    if (w.eph.fitScrolls(&w.slab.decl, &w.slab.laid, w.now_ns)) {
        w.scroll_moved = true;
        scrolls_fitted = true;
    }
    w.slab.recordPhase(FramePhase.Layout)?;
    return LayoutOutcome{
        ran: true,
        reused_memo_regions: false,
        used_taffy: used_taffy,
        scrolls_fitted: scrolls_fitted,
        layout_rev: w.slab.laid.layout_rev,
    };
}

// ============================================================================
// Host Measurement & Deferred-Encode Step Context (ported from step_host.blood)
// ============================================================================

/// Tracks host-scoped text measurement retry passes and deferred GPU encoding state
/// (mirroring `step_host.blood`: `step_host`, `step_host_deferred`, `step_outline`).
pub struct HostStepContext {
    host_handle: u64 = 0,
    font_epoch: u64 = 0,
    defer_encode: bool = false,
    measure_misses: u32 = 0,
    retry_passes: u8 = 0,
    clipboard_synced_out: bool = false,

    static fn headless(): HostStepContext {
        return HostStepContext{};
    }

    static fn forHost(host_handle: u64, font_epoch: u64): HostStepContext {
        return HostStepContext{ host_handle: host_handle, font_epoch: font_epoch };
    }

    /// Swaps `defer_encode` and returns the prior state (matching `Window.swap_defer_encode`).
    fn swapDeferEncode(*_, next: bool): bool {
        const prev = _.defer_encode;
        _.defer_encode = next;
        return prev;
    }

    /// Prepares a host measurement window before `stepBegin`, syncing font epoch & clipboard flag.
    fn prepareHostMeasure(*_, comptime Msg: type, w: *Scene<Msg>) {
        if (w.clipboard_dirty && _.host_handle != 0) {
            w.clipboard_dirty = false;
            _.clipboard_synced_out = true;
        }
        w.live_memo_state.measure_font_epoch = _.font_epoch;
        w.draft_memo_state.measure_font_epoch = _.font_epoch;
        _.measure_misses = 0;
        _.retry_passes = 0;
    }

    /// Prepares a deterministic headless (`OutlineText`) measurement step.
    fn prepareHeadlessMeasure(*_, comptime Msg: type, w: *Scene<Msg>) {
        _.measure_misses = 0;
        _.retry_passes = 0;
        w.live_memo_state.measure_miss = false;
        w.draft_memo_state.measure_miss = false;
    }

    /// Records a cache miss during a draw pass; returns `true` when another retry pass should run.
    fn shouldRetryMeasurePass(*_, comptime Msg: type, w: *Scene<Msg>, pass: u8): bool {
        if (!w.live_memo_state.measure_miss && _.measure_misses == 0) return false;
        if (pass + 1 >= MAX_MEASURE_RETRY_PASSES) return false;
        _.retry_passes = pass + 1;
        _.measure_misses = 0;
        w.live_memo_state.measure_miss = false;
        w.live_memo_state.measure_fill_rev +%= 1;
        w.slab.decl.clear();
        w.live_meta.clear();
        w.live_msgs.clearRetainingCapacity();
        return true;
    }
}
