// Origin: Ported from _ref/blood/pkg/ui/step.blood and _ref/blood/pkg/ui/reserve.blood (MIT, anomalyco/blood, commit 302a713fa5f2)
// Core Scene Runtime Container (`Scene<Msg>`), Frame-Rate Hints, Fling Ownership State,
// Deferred Timers (`Later<Msg>`), Clipboard & Capacity Management (`open`, `openIn`, `reserve`,
// `trim`, `ensureCapacity`), Motion Clock Controls, Pose-Generation & Fast-Hover Tracking,
// ViewDecl-to-Slab Adaptation, and A11y Slab Synchronization. 100% Pure Safe CP Strict-RAII.

import std from "std";
import { ManagedVec, OwnedBytes, RaiiColError } from "cap:col";
import {
    Id, NO_KEY, NO_NODE, Rect, isFiniteF32, nonnegF32,
} from "../gpu/abi.cp";
import { Font, Size, Style, StyleId } from "../style.cp";
import {
    Cause, Decl, FrameKind, FramePhase, KeyBind, Laid, NO_SLOT, NodeKind, Projected, Shown, SlabFrame,
} from "../slab/slab.cp";
import { SizeInputs, Sprung, Tracks } from "../slab/motion.cp";
import { MemoBook } from "../slab/memo.cp";
import { Clock, MotionPref } from "../motion/track.cp";
import { FieldBinding, FieldKind, Input, InputFlag, InputMask } from "../view/events.cp";
import { DISABLED, ViewDecl, VIEW_READ_ONLY } from "../view/node.cp";
import { GlyphStop } from "../field/textField.cp";
import {
    Action, AuthorityRegistry, DisplayedLatch, DragGrip, EditorTarget, InputGrip, InputTarget,
    Lane, Membership, Owner, Pick, Target, admit, dragGripLive, inputGripLive, inputOwnerLive,
    inputOwnerWants,
} from "../routing/authority.cp";
import { Ephemera } from "../routing/ephemera.cp";
import { RouteMeta, RouteNodeMark, focusOccluded } from "../routing/projectionHit.cp";
import {
    Bindings, BindingsPool, FrameData, Routing, ScrollPickResult, ScrollRange,
    encodeKeyCode, encodeModsBits,
} from "../routing/routes.cp";
import {
    A11yDeclInput, A11yEphemera, A11yListMeta, A11yMark, A11yShownInput, Access,
} from "../a11yTree.cp";
import {
    FrameBudget, WindowSidecarCaps, ensureSidecars, ensureTrackCapacity, growVec,
    nextPow2From, reserveDecl, reserveFloor, reserveLaid, reserveShown, reserveSizes,
    reserveTracks, routingBackdropsCap, trimSidecars, trimTracks,
} from "../window/reserve.cp";
import { Cmds, Effect, LiveBoxTable, MemoDrawState, takeMemoBook } from "./helpers.cp";
import { ContextMenuState } from "./menu.cp";

// ============================================================================
// Constants, Timers, FrameRate, HostClip & Fling Ownership Vocabulary
// ============================================================================

/// Minimum concurrent `Cmds.after` timers pre-allocated at window open.
pub const LATER_RESERVE: usize = 32;
pub const DEFAULT_DISPLAY_HZ: f32 = 60.0;

pub const STEP_FLAG_HOVER_ONLY: u8 = 1;
pub const STEP_FLAG_FULLSCREEN: u8 = 2;
pub const STEP_FLAG_NEED_DRAW: u8 = 4;

/// A delayed message requested via `Cmds.after`, due at monotonic `due_ns`.
pub struct Later<Msg> {
    due_ns: u64 = 0,
    msg: Msg,
}

/// Per-event `WindowHost` clipboard coordination state.
pub enum HostClip: u8 {
    Local = 0,
    Deferred = 1,
    Wrote = 2,
    Read = 3,
    Rejected = 4,
}

/// Sticky refresh-rate hint while the scene is animating.
pub enum FrameRate {
    Auto,
    Fixed: f32,

    fn eql(other: FrameRate): bool {
        switch (_) {
            .Auto => switch (other) { .Auto => return true, else => return false },
            .Fixed a => switch (other) { .Fixed b => return a == b, else => return false },
        }
    }
}

/// Normalizes non-finite or non-positive `Fixed` frame-rate hints back to `.Auto`.
pub fn cleanFrameRate(rate: FrameRate): FrameRate {
    switch (rate) {
        .Auto => return FrameRate.Auto,
        .Fixed hz => {
            if (isFiniteF32(hz) && hz > 0.0) return FrameRate{ .Fixed = hz };
            return FrameRate.Auto;
        },
    }
}

/// Scroll container ownership kind for an active or just-cancelled momentum gesture.
pub enum FlingKind: u8 {
    Idle = 0,
    Direct = 1,
    Active = 2,
    Pinned = 3,
    Tentative = 4,
    Unanchored = 5,
    Dropped = 6,
    Cancelled = 7,
}

/// Scroll container ownership state for a momentum scroll gesture (matching `step.blood:FlingState`).
pub struct FlingState {
    kind: FlingKind = FlingKind.Idle,
    target: Target = Target{},
    time_ns: u64 = 0,

    static fn idle(): FlingState { return FlingState{ kind: FlingKind.Idle }; }
    static fn direct(t: Target): FlingState { return FlingState{ kind: FlingKind.Direct, target: t }; }
    static fn active(t: Target): FlingState { return FlingState{ kind: FlingKind.Active, target: t }; }
    static fn pinned(t: Target): FlingState { return FlingState{ kind: FlingKind.Pinned, target: t }; }
    static fn tentative(t: Target): FlingState { return FlingState{ kind: FlingKind.Tentative, target: t }; }
    static fn unanchored(): FlingState { return FlingState{ kind: FlingKind.Unanchored }; }
    static fn dropped(): FlingState { return FlingState{ kind: FlingKind.Dropped }; }
    static fn cancelled(t: Target, ns: u64): FlingState {
        return FlingState{ kind: FlingKind.Cancelled, target: t, time_ns: ns };
    }

    fn isIdle(): bool { return _.kind == FlingKind.Idle; }
    fn hasTarget(): bool {
        return _.kind == FlingKind.Direct
            || _.kind == FlingKind.Active
            || _.kind == FlingKind.Pinned
            || _.kind == FlingKind.Tentative
            || _.kind == FlingKind.Cancelled;
    }
}

/// Step state carried between `stepBegin` and `stepFinish`.
pub struct StepCtx {
    kind: FrameKind = FrameKind.Idle,
    flags: u8 = 0,

    fn isHoverOnly(): bool { return (_.flags & STEP_FLAG_HOVER_ONLY) != 0; }
    fn didFullscreen(): bool { return (_.flags & STEP_FLAG_FULLSCREEN) != 0; }
    fn needsDraw(): bool { return (_.flags & STEP_FLAG_NEED_DRAW) != 0; }
}

/// Cumulative runtime telemetry counters for diagnostics and zero-alloc verification.
pub struct RuntimeTelemetry {
    steps: u64 = 0,
    rebuilds: u64 = 0,
    relayouts: u64 = 0,
    paints: u64 = 0,
    idles: u64 = 0,
    hover_fast_hits: u64 = 0,
    warm_reuses: u64 = 0,
    a11y_diffs: u64 = 0,
    encode_calls: u64 = 0,
    input_events: u64 = 0,
    effects_run: u64 = 0,
    trims: u64 = 0,
}

// ============================================================================
// Pure Helpers: Capacity Doubling, A11y Input Sync & ViewDecl Adaptation
// ============================================================================

/// Doubles `max(cur, 16)` until it reaches at least `need`.
pub fn nextWindowCapacity(cur: usize, need: usize): usize {
    const floor: usize = if (cur < 16) 16 else cur;
    return nextPow2From(floor, need);
}

/// Copies `Decl` + `RouteMeta` into reusable `A11yDeclInput` retaining all capacities.
pub fn syncDeclToA11y(decl: &Decl, meta: &RouteMeta, dst: *A11yDeclInput): void ! RaiiColError {
    dst.clear();
    const n = decl.len();
    dst.has_overlay = decl.has_overlay;
    dst.has_routes = decl.has_routes;
    if (n == 0) return;
    dst.id.reserve(n)?;
    dst.kind.reserve(n)?;
    dst.parent.reserve(n)?;
    dst.end.reserve(n)?;
    dst.has_msg.reserve(n)?;
    dst.clips_child.reserve(n)?;
    dst.secondary_only.reserve(n)?;
    dst.modal_backdrop.reserve(n)?;
    dst.text_at.reserve(n)?;
    dst.text_len.reserve(n)?;
    if (decl.bytes.len > 0) dst.bytes.appendSlice(decl.bytes.asSlice())?;
    let i: usize = 0;
    while (i < n) : (i += 1) {
        const st = decl.styleOf(i);
        const has_primary = decl.msg.buf[i] != null;
        dst.id.push(decl.id.buf[i])?;
        dst.kind.push(decl.kind.buf[i])?;
        dst.parent.push(decl.parent.buf[i])?;
        dst.end.push(decl.end_idx.buf[i])?;
        dst.has_msg.push(has_primary)?;
        dst.clips_child.push(st.clip_children)?;
        dst.secondary_only.push(false)?;
        dst.modal_backdrop.push(st.overlay && st.blocks_input)?;
        dst.text_at.push(decl.text_at.buf[i])?;
        dst.text_len.push(decl.text_len.buf[i])?;
    }
    // Bridge slab `Mark` + `RouteMeta` entries into `A11yMark`.
    let mi: usize = 0;
    while (mi < decl.marks.len) : (mi += 1) {
        const mk = decl.marks.buf[mi];
        dst.marks.push(A11yMark{
            node: mk.node,
            flags: mk.flags,
            extra: mk.extra,
            multiline_field: mk.multiline_field,
            has_field_label: mk.has_field_label,
            value_at: mk.value_at,
            value_len: mk.value_len,
            draggable: false,
            input_mask: 0,
            is_heading: false,
            has_right_click: false,
        })?;
    }
    const rms = meta.marks.asSlice();
    let ri: usize = 0;
    while (ri < rms.len) : (ri += 1) {
        const rm = rms[ri];
        const idx: usize = rm.node as usize;
        if (idx < dst.secondary_only.len && rm.right_click != null && !dst.has_msg.buf[idx]) {
            dst.secondary_only.buf[idx] = true;
        }
        if ((rm.flags & DISABLED) != 0 || rm.draggable || rm.input_mask != 0 || rm.right_click != null) {
            dst.marks.push(A11yMark{
                node: rm.node,
                flags: rm.flags,
                draggable: rm.draggable,
                input_mask: rm.input_mask,
                has_right_click: rm.right_click != null,
            })?;
        }
    }
    let li: usize = 0;
    while (li < decl.lists.len) : (li += 1) {
        const l = decl.lists.buf[li];
        const has_sticky = l.sticky != null;
        dst.lists.push(A11yListMeta{
            first: l.first,
            end: l.end,
            count: l.count,
            has_sticky: has_sticky,
        })?;
    }
}

/// Copies `Shown` rows and viewport/motion flags into reusable `A11yShownInput`.
pub fn syncShownToA11y(shown: &Shown, vw: f32, vh: f32, dst: *A11yShownInput): void ! RaiiColError {
    dst.clear();
    const live = shown.liveRowLen();
    dst.viewport = Rect.init(0.0, 0.0, nonnegF32(vw), nonnegF32(vh));
    dst.moving = shown.moving;
    dst.scrolling = shown.scrolling;
    dst.bounds_settled = shown.bounds_settled;
    if (live == 0) return;
    dst.id.reserve(live)?;
    dst.presented.reserve(live)?;
    dst.clip.reserve(live)?;
    dst.alpha.reserve(live)?;
    dst.style.reserve(live)?;
    let i: usize = 0;
    while (i < live) : (i += 1) {
        dst.id.push(shown.id.buf[i])?;
        dst.presented.push(shown.presented.buf[i])?;
        dst.clip.push(shown.clip.buf[i])?;
        dst.alpha.push(shown.alpha.buf[i])?;
        dst.style.push(shown.style.buf[i])?;
    }
}

/// Bridges a declarative `view/node.cp` `ViewDecl` into a 4-phase slab `Decl` and `RouteMeta`.
/// Preserves style palette indices, node spans, text bytes, key bindings, and interaction marks.
pub fn syncViewDeclInto(vd: &ViewDecl, dst_decl: *Decl, dst_meta: *RouteMeta): void ! RaiiColError {
    dst_decl.clear();
    dst_meta.clear();
    // Copy style palette (slot 0 is already `Style.plain()` in `Decl.clear()`).
    let si: usize = 1;
    while (si < vd.styles.len) : (si += 1) {
        * = dst_decl.internStyle(NO_SLOT, vd.styles.buf[si])?;
    }
    const n = vd.len();
    if (n > 0) {
        dst_decl.id.appendSlice(vd.id.asSlice())?;
        dst_decl.kind.appendSlice(vd.kind.asSlice())?;
        dst_decl.w.appendSlice(vd.w.asSlice())?;
        dst_decl.h.appendSlice(vd.h.asSlice())?;
        dst_decl.gap.appendSlice(vd.gap.asSlice())?;
        dst_decl.parent.appendSlice(vd.parent.asSlice())?;
        dst_decl.end_idx.appendSlice(vd.end_idx.asSlice())?;
        dst_decl.style.appendSlice(vd.style.asSlice())?;
        dst_decl.justify.appendSlice(vd.justify.asSlice())?;
        dst_decl.min_w.appendSlice(vd.min_w.asSlice())?;
        dst_decl.max_w.appendSlice(vd.max_w.asSlice())?;
        dst_decl.min_h.appendSlice(vd.min_h.asSlice())?;
        dst_decl.max_h.appendSlice(vd.max_h.asSlice())?;
        dst_decl.snap.appendSlice(vd.snap.asSlice())?;
        dst_decl.pad.appendSlice(vd.pad.asSlice())?;
        dst_decl.msg.appendSlice(vd.msg.asSlice())?;
        dst_decl.text_at.appendSlice(vd.text_at.asSlice())?;
        dst_decl.text_len.appendSlice(vd.text_len.asSlice())?;
        dst_decl.font.appendSlice(vd.font.asSlice())?;
    }
    if (vd.bytes.len > 0) dst_decl.bytes.appendSlice(vd.bytes.asSlice())?;
    if (vd.tracks.len > 0) dst_decl.tracks.appendSlice(vd.tracks.asSlice())?;
    if (vd.live_boxes.len > 0) dst_decl.live_boxes.appendSlice(vd.live_boxes.asSlice())?;
    if (vd.paints.len > 0) dst_decl.paints.appendSlice(vd.paints.asSlice())?;
    if (vd.paint_texts.len > 0) dst_decl.paint_texts.appendSlice(vd.paint_texts.asSlice())?;
    if (vd.images.len > 0) dst_decl.images.appendSlice(vd.images.asSlice())?;
    if (vd.icons.len > 0) dst_decl.icons.appendSlice(vd.icons.asSlice())?;
    if (vd.canvases.len > 0) dst_decl.canvases.appendSlice(vd.canvases.asSlice())?;
    if (vd.strokes.len > 0) dst_decl.strokes.appendSlice(vd.strokes.asSlice())?;
    if (vd.canvas_clip.len > 0) dst_decl.canvas_clip.appendSlice(vd.canvas_clip.asSlice())?;
    if (vd.drift.len > 0) dst_decl.drift.appendSlice(vd.drift.asSlice())?;
    if (vd.sprung.len > 0) dst_decl.sprung.appendSlice(vd.sprung.asSlice())?;
    dst_decl.has_routes = vd.has_routes;
    dst_decl.has_overlay = vd.has_overlay;
    dst_decl.focus_fade_scale = vd.focus_fade_scale;

    let ki: usize = 0;
    while (ki < vd.keys.len) : (ki += 1) {
        const vk = vd.keys.buf[ki];
        dst_decl.keys.push(KeyBind{
            key_code: encodeKeyCode(vk.key),
            mods: encodeModsBits(vk.mods),
            msg: vk.msg,
            id: vk.id,
            scope: vk.scope,
            owner: vk.owner,
        })?;
    }

    let mi: usize = 0;
    while (mi < vd.marks.len) : (mi += 1) {
        const vm = vd.marks.buf[mi];
        const is_f = vm.multiline_field || vm.has_field_label;
        const ro = (vm.flags & VIEW_READ_ONLY) != 0;
        if ((vm.flags & DISABLED) != 0 || vm.draggable || vm.input_mask != 0
            || vm.right_click != null || is_f || ro) {
            dst_meta.insertSorted(RouteNodeMark{
                node: vm.node,
                flags: vm.flags,
                draggable: vm.draggable,
                input_mask: vm.input_mask,
                right_click: vm.right_click,
                is_field: is_f,
                read_only: ro,
            })?;
        }
    }
}

// ============================================================================
// Core `Scene<Msg>` Runtime Container (1:1 parity with step.blood + reserve.blood)
// ============================================================================

/// One window's complete 4-phase runtime: retained slab (`Decl`/`Laid`/`Shown`/`prev`/
/// `Projected`), draft declaration & double-buffered memo book, `Ephemera`, closed-form
/// `Tracks` & `SizeInputs`, `Clock`, `Access` a11y engine, `AuthorityRegistry` +
/// `DisplayedLatch` + `Routing` + `Membership` + `BindingsPool<Msg>`, `ContextMenuState`,
/// deferred timers, command sink, pose-generation cache, and fling/input state.
pub struct Scene<Msg> {
    alloc: std.mem.Allocator,
    window: u64 = 1,
    slab: SlabFrame,
    draft_decl: Decl,
    live_meta: RouteMeta,
    draft_meta: RouteMeta,
    live_msgs: ManagedVec<Msg>,
    draft_msgs: ManagedVec<Msg>,
    live_fields: ManagedVec<FieldBinding>,
    draft_fields: ManagedVec<FieldBinding>,
    live_field_stops: ManagedVec<GlyphStop>,
    draft_field_stops: ManagedVec<GlyphStop>,
    live_editors: ManagedVec<EditorTarget>,
    draft_editors: ManagedVec<EditorTarget>,
    live_memo_state: MemoDrawState = MemoDrawState{},
    draft_memo_state: MemoDrawState = MemoDrawState{},
    memo: MemoBook<Msg>,
    draft_memo: MemoBook<Msg>,
    live_boxes: LiveBoxTable,
    eph: Ephemera,
    motion: Tracks,
    sizes: SizeInputs,
    clock: Clock = Clock.init(0),
    a11y: Access,
    a11y_decl: A11yDeclInput,
    a11y_shown: A11yShownInput,
    authority: AuthorityRegistry,
    latch: DisplayedLatch,
    auto_confirm: bool = true,
    image_boundary: u64 = 0,
    routing: Routing,
    members: Membership,
    bindings: BindingsPool<Msg>,
    context_menu: ContextMenuState,
    staged: bool = false,
    pending: FrameKind = FrameKind.rebuild(Cause.Open),
    later: ManagedVec<Later<Msg> >,
    cmd_buf: Cmds<Msg>,
    cmd_pending: ManagedVec<Effect<Msg> >,
    now_ns: u64 = 0,
    shown_ns: u64 = 0,
    draft_now_ns: u64 = 0,
    frames: u64 = 0,
    quit: bool = false,
    key_handled: bool = false,
    escape_keeps_pointer_focus: bool = false,
    platform_editor_drawn: Id = NO_KEY,
    fullscreen: bool = false,
    clipboard: OwnedBytes,
    clipboard_dirty: bool = false,
    host_clip: HostClip = HostClip.Local,
    surfaces_dirty: bool = false,
    scroll_moved: bool = false,
    pending_focus: Target? = null,
    pending_focus_key: Id = NO_KEY,
    live_routes_hash: u64 = 0,
    sidecars: WindowSidecarCaps = WindowSidecarCaps{},
    budget: FrameBudget = FrameBudget.standard(),
    telemetry: RuntimeTelemetry = RuntimeTelemetry{},
    // Fast-hover & pose-generation invalidation tracking
    hover_only_paint: bool = false,
    shown_pose_gen: u64 = 0,
    prev_pose_gen: u64 = 0,
    last_commit_focus: Id = NO_KEY,
    last_commit_press: Id = NO_KEY,
    last_commit_pointer_focus: bool = false,
    last_projects_paint: bool = false,
    last_commit_auto_confirm: bool = true,
    last_commit_scroll_clock: u64 = 0,
    last_commit_pixel_scale: u32 = 0x3F80_0000,
    last_commit_sidecars: WindowSidecarCaps = WindowSidecarCaps{},
    last_step_frames: u64 = 0,
    last_commit_edit_gen: u64 = 0,
    last_commit_styles_len: usize = 0,
    last_commit_palette_gen: u64 = 0,
    last_commit_style_sig: u64 = 0,
    last_commit_had_tracks: bool = false,
    trim_gen: u64 = 0,
    last_commit_trim_gen: u64 = 0,
    hover_fast_hits: u64 = 0,
    last_probe_nodes: usize = 0,
    // Input probe & deferred leave state
    input_stashed: Input? = null,
    input_pending_msg: ManagedVec<Msg>,
    input_pending_grip: InputGrip? = null,
    input_down_passed: ManagedVec<InputTarget>,
    input_pending_leave: InputTarget? = null,
    has_staged_backup: bool = false,
    staged_measure_dropped: bool = false,
    drag_cleared_leave_target: InputTarget? = null,
    springs_moving: bool = false,
    draft_springs_moving: bool = false,
    springs_slides: bool = false,
    // Display refresh & momentum fling state
    display_hz_val: f32 = DEFAULT_DISPLAY_HZ,
    peak_display_hz_val: f32 = DEFAULT_DISPLAY_HZ,
    frame_rate_hint: FrameRate = FrameRate.Auto,
    fling: FlingState = FlingState.idle(),
    wheel_time_ns: u64 = 0,

    /// Opens a single-window scene with room for `cap` live nodes on viewport `(vw, vh)`.
    static fn open(alloc: std.mem.Allocator, cap: usize, vw: f32, vh: f32): Scene<Msg> ! RaiiColError {
        return Scene<Msg>.openIn(alloc, 1, cap, vw, vh);
    }

    /// Opens a scene bound to explicit `window` id, pre-reserving all 4-phase slabs.
    static fn openIn(alloc: std.mem.Allocator, window: u64, cap: usize, vw: f32, vh: f32): Scene<Msg> ! RaiiColError {
        const later_cap: usize = if (cap == 0) 0 else (if (LATER_RESERVE > cap / 2) LATER_RESERVE else (cap / 2));
        const auth_owners: usize = cap + (if (32 > cap) 32 else cap);
        let slab = SlabFrame.init(alloc, cap, vw, vh)?;
        let ok_slab = false; defer if (!ok_slab) slab.~init();
        let draft_decl = Decl.init(alloc, cap)?;
        let ok_dd = false; defer if (!ok_dd) draft_decl.~init();
        let live_meta = RouteMeta.withCapacity(alloc, cap)?;
        let ok_lm = false; defer if (!ok_lm) live_meta.~init();
        let draft_meta = RouteMeta.withCapacity(alloc, cap)?;
        let ok_dm = false; defer if (!ok_dm) draft_meta.~init();
        let eph = Ephemera.withCapacity(alloc, if (cap > 64) 64 else cap)?;
        let ok_eph = false; defer if (!ok_eph) eph.~init();
        let motion = Tracks.init(alloc, cap)?;
        let ok_mot = false; defer if (!ok_mot) motion.~init();
        let sizes = SizeInputs.init(alloc, cap)?;
        let ok_sz = false; defer if (!ok_sz) sizes.~init();
        let a11y = Access.init(alloc, cap)?;
        let ok_a11y = false; defer if (!ok_a11y) a11y.~init();
        let authority = AuthorityRegistry.init(alloc, auth_owners, later_cap)?;
        let ok_auth = false; defer if (!ok_auth) authority.~init();
        let latch = DisplayedLatch.init(alloc, window, cap * 2, cap * 8)?;
        let ok_latch = false; defer if (!ok_latch) latch.~init();
        let routing = Routing.init(alloc, window, cap)?;
        let ok_rt = false; defer if (!ok_rt) routing.~init();
        let members = Membership.init(alloc, cap)?;
        let ok_mem = false; defer if (!ok_mem) members.~init();
        let bindings = BindingsPool<Msg>.init(alloc, cap)?;
        let ok_bind = false; defer if (!ok_bind) bindings.~init();
        let memo = MemoBook<Msg>.init(alloc);
        let draft_memo = MemoBook<Msg>.init(alloc);

        let live_msgs = ManagedVec<Msg>.init(alloc);
        let draft_msgs = ManagedVec<Msg>.init(alloc);
        let later = ManagedVec<Later<Msg> >.init(alloc);
        let ok_vecs = false;
        defer if (!ok_vecs) { live_msgs.~init(); draft_msgs.~init(); later.~init(); }
        if (cap > 0) {
            live_msgs.reserve(cap)?;
            draft_msgs.reserve(cap)?;
        }
        if (later_cap > 0) later.reserve(later_cap)?;

        ok_slab = true; ok_dd = true; ok_lm = true; ok_dm = true;
        ok_eph = true; ok_mot = true; ok_sz = true; ok_a11y = true;
        ok_auth = true; ok_latch = true; ok_rt = true; ok_mem = true;
        ok_bind = true; ok_vecs = true;

        const safe_vw = nonnegF32(vw);
        const safe_vh = nonnegF32(vh);
        let sc = Scene<Msg>{
            alloc: alloc,
            window: window,
            slab: move slab,
            draft_decl: move draft_decl,
            live_meta: move live_meta,
            draft_meta: move draft_meta,
            live_msgs: move live_msgs,
            draft_msgs: move draft_msgs,
            live_fields: ManagedVec<FieldBinding>.init(alloc),
            draft_fields: ManagedVec<FieldBinding>.init(alloc),
            live_field_stops: ManagedVec<GlyphStop>.init(alloc),
            draft_field_stops: ManagedVec<GlyphStop>.init(alloc),
            live_editors: ManagedVec<EditorTarget>.init(alloc),
            draft_editors: ManagedVec<EditorTarget>.init(alloc),
            live_memo_state: MemoDrawState{ window: window, vw: safe_vw, vh: safe_vh },
            draft_memo_state: MemoDrawState{ window: window, vw: safe_vw, vh: safe_vh },
            memo: move memo,
            draft_memo: move draft_memo,
            live_boxes: LiveBoxTable.init(alloc),
            eph: move eph,
            motion: move motion,
            sizes: move sizes,
            clock: Clock.init(0),
            a11y: move a11y,
            a11y_decl: A11yDeclInput.init(alloc),
            a11y_shown: A11yShownInput.init(alloc),
            authority: move authority,
            latch: move latch,
            routing: move routing,
            members: move members,
            bindings: move bindings,
            context_menu: ContextMenuState.init(alloc),
            later: move later,
            cmd_buf: Cmds<Msg>.init(alloc),
            cmd_pending: ManagedVec<Effect<Msg> >.init(alloc),
            clipboard: OwnedBytes.init(alloc),
            sidecars: WindowSidecarCaps.forCap(cap),
            input_pending_msg: ManagedVec<Msg>.init(alloc),
            input_down_passed: ManagedVec<InputTarget>.init(alloc),
        };
        return move sc;
    }

    /// Reserves room for at least `new_cap` live nodes while preserving springs, timers,
    /// authority rights, focus, and accessibility state.
    fn reserve(*_, new_cap: usize): void ! RaiiColError {
        const old_cap = _.slab.shown.ghost_cap;
        if (new_cap <= old_cap) return;
        const later_cap = reserveFloor(new_cap, LATER_RESERVE, new_cap / 2);
        reserveDecl(*_.slab.decl, new_cap)?;
        reserveDecl(*_.draft_decl, new_cap)?;
        growVec(*_.live_msgs, new_cap)?;
        growVec(*_.draft_msgs, new_cap)?;
        growVec(*_.live_fields, reserveFloor(new_cap, 8, new_cap))?;
        growVec(*_.draft_fields, reserveFloor(new_cap, 8, new_cap))?;
        growVec(*_.live_field_stops, new_cap * 8)?;
        growVec(*_.draft_field_stops, new_cap * 8)?;
        reserveLaid(*_.slab.laid, new_cap)?;
        reserveSizes(*_.sizes, new_cap)?;
        reserveShown(*_.slab.shown, new_cap)?;
        reserveShown(*_.slab.prev, new_cap)?;
        growVec(*_.slab.projected.hits, new_cap)?;
        growVec(*_.slab.projected.quads, new_cap * 2)?;
        growVec(*_.slab.projected.runs, new_cap)?;
        reserveTracks(_.alloc, *_.motion, new_cap)?;
        _.authority.reserveCaps(new_cap + reserveFloor(new_cap, 32, new_cap), later_cap)?;
        let bi: usize = 0;
        while (bi < 4) : (bi += 1) {
            const b = _.bindings.atMut(bi);
            growVec(*b.msgs, new_cap)?;
            growVec(*b.actions, new_cap)?;
            growVec(*b.keys, reserveFloor(new_cap, 32, new_cap))?;
        }
        growVec(*_.later, later_cap)?;
        growVec(*_.routing.overlays, new_cap * 2)?;
        growVec(*_.routing.backdrops, routingBackdropsCap(new_cap))?;
        _.routing.scratch.reserveCaps(new_cap * 2, new_cap * 8)?;
        _.latch.reserveCaps(new_cap * 2, new_cap * 8)?;
        _.sidecars.recordShownReserve(new_cap);
    }

    /// Explicitly shrinks unused `Tracks`, `MemoBook`, and lazy sidecar capacities back toward
    /// what the active frame (and any staged draft) needs. Never runs automatically inside `step`.
    fn trim(*_): void ! RaiiColError {
        const ghost_cap = _.slab.shown.ghost_cap;
        trimTracks(_.alloc, *_.motion, ghost_cap == 0)?;
        _.memo.trim(false)?;
        _.draft_memo.trim(_.staged)?;
        trimSidecars(
            _.alloc,
            *_.slab.decl,
            *_.draft_decl,
            _.staged,
            *_.slab.shown,
            *_.slab.prev,
            ghost_cap,
            *_.sidecars,
        )?;
        _.noteTrim();
        _.budget.noteTrim();
        _.telemetry.trims += 1;
    }

    /// Grows capacity by doubling (starting from 16) when `need` exceeds current reservation.
    fn ensureCapacity(*_, need: usize): void ! RaiiColError {
        const cur = _.slab.shown.ghost_cap;
        if (need <= cur) return;
        _.reserve(nextWindowCapacity(cur, need))?;
    }

    /// Grows only `authority` during live refresh so borrowed messages in `bindings`/`later`
    /// remain stable.
    fn ensureMembershipCapacity(*_, need: usize): void ! RaiiColError {
        const cur = _.slab.shown.ghost_cap;
        if (need <= cur) return;
        const next = nextWindowCapacity(cur, need);
        const later_cap = reserveFloor(next, LATER_RESERVE, next / 2);
        _.authority.reserveCaps(next + reserveFloor(next, 32, next), later_cap)?;
    }

    /// Idempotent close hook matching Blood `Scene.close`.
    fn close(*_) {
        * = _.staged;
    }

    /// Sets motion preference (`Full`, `Reduced`, `Instant`) from the next frame on.
    fn prefer(*_, pref: MotionPref) {
        _.hover_only_paint = false;
        if (pref.eql(_.motion.pref)) return;
        if (_.motion.items.len > 0) {
            _.pending = FrameKind.join(_.pending, if (_.motion.sizing) FrameKind.Relayout else FrameKind.Paint);
        }
        if (_.springing()) {
            _.pending = FrameKind.join(_.pending, FrameKind.rebuild(Cause.Motion));
        }
        if (pref == MotionPref.Instant && _.eph.scrollBusy(_.shown_ns)) {
            let i: usize = 0;
            while (i < _.eph.scroll.len) : (i += 1) {
                _.eph.scroll.buf[i].y = Sprung.rest(_.eph.scroll.buf[i].y.seg.target);
            }
            _.pending = FrameKind.join(_.pending, FrameKind.Paint);
        }
        if (pref != MotionPref.Full && _.eph.stretchFinishAll(_.now_ns)) {
            _.scroll_moved = true;
            _.pending = FrameKind.join(_.pending, FrameKind.Paint);
        }
        _.motion.restrict(pref);
    }

    /// Sets backing display pixel scale (`physical px / logical pt`).
    fn setPixelScale(*_, scale: f32) {
        if (!isFiniteF32(scale) || !(scale > 0.0)) return;
        const new_bits: u32 = @bitCast(scale);
        const cur_bits: u32 = @bitCast(_.eph.pixel_scale);
        if (new_bits != cur_bits) {
            _.eph.pixel_scale = scale;
            if (_.slab.shown.rotation_supported || _.slab.prev.rotation_supported) {
                _.eph.scroll_clock = _.eph.scroll_clock +% 1;
            }
        }
    }

    /// Records the display's current and peak refresh rates in Hz (without invalidating).
    fn setDisplayHz(*_, current_hz: f32, peak_hz: f32) {
        const cur: f32 = if (isFiniteF32(current_hz) && current_hz > 0.0) current_hz else DEFAULT_DISPLAY_HZ;
        const raw_peak: f32 = if (isFiniteF32(peak_hz) && peak_hz > 0.0) peak_hz else DEFAULT_DISPLAY_HZ;
        _.display_hz_val = cur;
        _.peak_display_hz_val = if (raw_peak < cur) cur else raw_peak;
    }

    fn displayHz(): f32 { return _.display_hz_val; }
    fn peakDisplayHz(): f32 { return _.peak_display_hz_val; }
    fn setFrameRate(*_, rate: FrameRate) { _.frame_rate_hint = cleanFrameRate(rate); }
    fn frameRate(): FrameRate { return _.frame_rate_hint; }

    // --- Motion Clock Controls ---
    fn clockCopy(): Clock { return _.clock; }
    fn pauseMotion(*_) { _.clock.pause(); }
    fn resumeMotion(*_) { _.clock.resumeClock(); }
    fn toggleMotion(*_) { _.clock.toggle(); }
    fn setMotionScale(*_, scale_milli: u32) { _.clock.setScale(scale_milli); }
    fn stepMotion(*_, dt_ns: u64): u64 { return _.clock.step(dt_ns); }

    /// Anchors timers and springs started at `now_ns == 0` onto the first host timestamp.
    fn rebaseClock(*_, now_ns: u64) {
        _.hover_only_paint = false;
        if (_.now_ns != 0 || now_ns == 0) return;
        let i: usize = 0;
        while (i < _.later.len) : (i += 1) {
            _.later.buf[i].due_ns = _.later.buf[i].due_ns +| now_ns;
        }
        i = 0;
        while (i < _.motion.items.len) : (i += 1) {
            if (_.motion.items.buf[i].s.start_ns == 0
                && _.motion.items.buf[i].s.end_ns > 0
                && !_.motion.items.buf[i].pin.isSettled()) {
                _.motion.items.buf[i].s.start_ns = now_ns;
                _.motion.items.buf[i].s.end_ns = _.motion.items.buf[i].s.end_ns +| now_ns;
            }
        }
        i = 0;
        while (i < _.eph.scroll.len) : (i += 1) {
            if (_.eph.scroll.buf[i].y.start_ns == 0 && _.eph.scroll.buf[i].y.end_ns > 0) {
                _.eph.scroll.buf[i].y.start_ns = now_ns;
                _.eph.scroll.buf[i].y.end_ns = _.eph.scroll.buf[i].y.end_ns +| now_ns;
            }
            if (_.eph.scroll.buf[i].stretch.top.isActive() && _.eph.scroll.buf[i].stretch.top.last_ns == 0) {
                _.eph.scroll.buf[i].stretch.top.last_ns = now_ns;
            }
            if (_.eph.scroll.buf[i].stretch.bottom.isActive() && _.eph.scroll.buf[i].stretch.bottom.last_ns == 0) {
                _.eph.scroll.buf[i].stretch.bottom.last_ns = now_ns;
            }
            if (_.eph.scroll.buf[i].stretch_x.top.isActive() && _.eph.scroll.buf[i].stretch_x.top.last_ns == 0) {
                _.eph.scroll.buf[i].stretch_x.top.last_ns = now_ns;
            }
            if (_.eph.scroll.buf[i].stretch_x.bottom.isActive() && _.eph.scroll.buf[i].stretch_x.bottom.last_ns == 0) {
                _.eph.scroll.buf[i].stretch_x.bottom.last_ns = now_ns;
            }
        }
        _.now_ns = now_ns;
        const was_paused = _.clock.isPaused();
        _.clock.pause();
        * = _.clock.advance(now_ns);
        if (!was_paused) _.clock.resumeClock();
        if (_.shown_ns == 0) _.shown_ns = now_ns;
        if (_.staged && _.draft_now_ns == 0) _.draft_now_ns = now_ns;
    }

    // --- Scheduling, Dirty Queries & Inspection ---
    fn springing(): bool { return _.springs_moving || _.draft_springs_moving; }

    fn hoverCause(): Cause {
        return if (_.springs_slides) Cause.Motion else Cause.Msg;
    }

    fn pixelScaleDirty(): bool {
        const cur_bits: u32 = @bitCast(_.eph.pixel_scale);
        return (_.slab.shown.rotation_supported || _.slab.prev.rotation_supported)
            && cur_bits != _.last_commit_pixel_scale;
    }

    fn isMoving(): bool {
        return _.springing()
            || _.motion.busy(_.shown_ns)
            || _.eph.scrollBusy(_.shown_ns)
            || _.eph.scroll_clock != _.last_commit_scroll_clock
            || _.pixelScaleDirty()
            || _.slab.decl.drifting();
    }

    fn wantsFrameNow(): bool {
        const not_idle = switch (_.pending) { .Idle => false, else => true };
        return not_idle
            || _.isMoving()
            || (!_.quit && _.eph.input_grip == null && _.eph.drag == null && _.input_pending_leave != null);
    }

    fn nextDeadlineNs(): u64? {
        if (_.later.len == 0) return null;
        let best = _.later.buf[0].due_ns;
        let i: usize = 1;
        while (i < _.later.len) : (i += 1) {
            if (_.later.buf[i].due_ns < best) best = _.later.buf[i].due_ns;
        }
        return best;
    }

    fn wantsFrame(): bool {
        return _.wantsFrameNow() || _.later.len > 0;
    }

    fn invalidate(*_) {
        _.hover_only_paint = false;
        _.staged = false;
        _.pending = FrameKind.join(_.pending, FrameKind.rebuild(Cause.Msg));
    }

    fn noteTrim(*_) {
        _.hover_only_paint = false;
        _.trim_gen = _.trim_gen +% 1;
    }

    fn noteMeasureStale(*_) {
        _.hover_only_paint = false;
        _.pending = FrameKind.join(_.pending, FrameKind.rebuild(Cause.Msg));
    }

    fn readsHover(): bool {
        return if (_.staged) _.draft_memo_state.reads_hover else _.live_memo_state.reads_hover;
    }

    fn noteHoverChanged(*_) {
        if (_.readsHover()) {
            _.hover_only_paint = false;
            _.pending = FrameKind.join(_.pending, FrameKind.rebuild(_.hoverCause()));
        }
    }

    fn internStyle(*_, s: Style): StyleId ! RaiiColError {
        _.hover_only_paint = false;
        const slot = _.slab.decl.internStyle(NO_SLOT, s)?;
        return StyleId{ index: slot };
    }

    fn lookupStyle(id: StyleId): Style {
        const idx: usize = id.index as usize;
        return if (idx < _.slab.decl.styles.len) _.slab.decl.styles.buf[idx] else Style.plain();
    }

    fn rectOf(id: Id): Rect? {
        if (id.isNone()) return null;
        const ix = _.slab.decl.find(id) ?? return null;
        const u: usize = ix as usize;
        if (u >= _.slab.shown.presented.len || u >= _.slab.shown.id.len) return null;
        if (!_.slab.shown.id.buf[u].eql(id)) return null;
        return _.slab.shown.presented.buf[u];
    }

    fn scrollOf(id: Id): f32 { return _.eph.scrollOf(id); }
    fn vp(): Size { return Size{ w: _.slab.viewport_w, h: _.slab.viewport_h }; }
    fn nodeCount(): usize { return _.slab.decl.len(); }
    fn hovered(): Id { return _.eph.hover; }
    fn focused(): Id { return _.eph.focus; }
    fn pressed(): Id { return _.eph.press; }
    fn a11yCount(): usize { return _.a11y.curr.nodes.len; }
    fn isDragging(): bool { return _.eph.drag != null; }
    fn hasPointerCapture(): bool { return _.eph.drag != null || _.eph.input_grip != null; }

    fn dragId(): Id {
        if (dg := _.eph.drag) return Id{ bits: dg.owner.key };
        return NO_KEY;
    }

    fn focusVisible(): bool {
        if (_.eph.focus.isNone()) return false;
        if (!_.eph.pointer_focus) return true;
        const active_decl = if (_.staged) &_.draft_decl else &_.slab.decl;
        const active_meta = if (_.staged) &_.draft_meta else &_.live_meta;
        if (ix := active_decl.find(_.eph.focus)) {
            const u: usize = ix as usize;
            const ms = active_meta.marks.asSlice();
            let i: usize = 0;
            while (i < ms.len) : (i += 1) {
                if ((ms[i].node as usize) == u && ms[i].is_field && !ms[i].read_only) return true;
            }
        }
        return false;
    }

    fn needsRoutesStep(): bool {
        const dirty = (switch (_.pending) { .Idle => false, else => true }) || _.staged;
        if (!_.pending_focus_key.isNone() && dirty) return true;
        if (pf := _.pending_focus) {
            if (r := _.authority.right(pf.owner.key)) {
                if (r.enabled && r.target.eql(pf)) {
                    if (dirty || _.now_ns > _.shown_ns) return true;
                }
            }
        }
        return dirty && _.live_routes_hash != _.routing.routes_hash;
    }

    // --- O(1) Draw-Target & Message-Block Swapping ---

    /// Swaps live declaration buffers with draft buffers in O(1) without reallocation.
    fn swapDrawTarget(*_) {
        const tmp_d = move _.slab.decl; _.slab.decl = move _.draft_decl; _.draft_decl = move tmp_d;
        const tmp_m = move _.live_meta; _.live_meta = move _.draft_meta; _.draft_meta = move tmp_m;
        const tmp_msgs = move _.live_msgs; _.live_msgs = move _.draft_msgs; _.draft_msgs = move tmp_msgs;
        const tmp_f = move _.live_fields; _.live_fields = move _.draft_fields; _.draft_fields = move tmp_f;
        const tmp_s = move _.live_field_stops; _.live_field_stops = move _.draft_field_stops; _.draft_field_stops = move tmp_s;
        const tmp_e = move _.live_editors; _.live_editors = move _.draft_editors; _.draft_editors = move tmp_e;
        const tmp_ms = _.live_memo_state; _.live_memo_state = _.draft_memo_state; _.draft_memo_state = tmp_ms;
        const tmp_mb = move _.memo; _.memo = move _.draft_memo; _.draft_memo = move tmp_mb;
    }

    /// Captures `live_msgs`, action slots, and shortcut bindings into a free `BindingsPool` slot.
    fn bindMessages(*_): void ! RaiiColError {
        const disp_b = _.routing.displayed.block;
        const sub_b = _.routing.submitted.block;
        const ptr_b = if (_.routing.pointer_frozen) _.routing.pointer_frame.block else null;
        let chosen: usize = 0;
        let slot_i: usize = 0;
        while (slot_i < 4) : (slot_i += 1) {
            let used_d = false;
            if (d := disp_b) { used_d = (d == slot_i); }
            let used_s = false;
            if (s := sub_b) { used_s = (s == slot_i); }
            let used_p = false;
            if (p := ptr_b) { used_p = (p == slot_i); }
            if (!used_d && !used_s && !used_p) {
                chosen = slot_i;
                break;
            }
        }
        const blk = _.bindings.atMut(chosen);
        blk.captureFromDecl(*_.live_msgs, &_.slab.decl, &_.live_meta, &_.authority, true)?;
        _.routing.current = chosen;
    }

    // --- Confirmed Route Queries ---

    fn pointerRoutesLen(*_): usize {
        return _.routing.pointerRoutesLen(&_.latch);
    }

    fn control(*_, id: Id): Pick? {
        return _.routing.control(&_.latch, &_.authority, id);
    }

    fn pick(*_, lane: Lane, x: f32, y: f32): Pick? {
        return _.routing.pickAt(&_.latch, &_.authority, lane, x, y);
    }

    fn scrollRangeBelow(*_, x: f32, y: f32, before: usize): ScrollPickResult? {
        return _.routing.scrollRangeBelow(&_.latch, &_.authority, x, y, before);
    }

    fn dragRectFor(key_val: u64): Rect? { return _.routing.dragRectFor(key_val); }
    fn inputRectFor(key_val: u64): Rect? { return _.routing.inputRectFor(key_val); }
    fn displayedInputRectFor(key_val: u64): Rect? { return _.routing.displayedInputRectFor(key_val); }

    fn hasInputHandlers(): bool { return _.members.has_input_handlers; }

    fn captureHoverPath(*_, x: f32, y: f32): void ! RaiiColError {
        _.routing.captureHoverPath(&_.latch, &_.authority, &_.members, x, y)?;
    }

    /// Releases hover, press, drag, focus, and input captures whose owners were retired or unmounted.
    fn releaseUnmounted(*_): bool {
        let changed = false;
        if (dg := _.eph.drag) {
            if (!dragGripLive(&_.authority, &_.members, dg)) {
                _.eph.drag = null;
                changed = true;
            }
        }
        if (ig := _.eph.input_grip) {
            if (!inputGripLive(&_.authority, &_.members, ig)) {
                _.eph.input_grip = null;
                _.input_down_passed.clearRetainingCapacity();
                changed = true;
            }
        }
        if (ih := _.eph.input_hover) {
            if (!inputOwnerLive(&_.authority, &_.members, ih)) {
                _.eph.input_hover = null;
                changed = true;
            }
        }
        if (!_.eph.press.isNone()) {
            const ok = if (r := _.authority.right(_.eph.press.bits)) r.enabled else false;
            if (!ok) {
                if (_.eph.pressTo(NO_KEY)) changed = true;
            }
        }
        if (!_.eph.focus.isNone()) {
            const ok = if (r := _.authority.right(_.eph.focus.bits)) r.enabled else false;
            if (!ok) {
                if (_.eph.focusTo(NO_KEY)) changed = true;
            }
        }
        return changed;
    }

    /// Releases focus/press if occluded by an active modal backdrop in the committed `shown` frame.
    fn releaseOccluded(*_): bool {
        if (!_.slab.decl.has_overlay) return false;
        let changed = false;
        if (!_.eph.focus.isNone() && focusOccluded(&_.slab.decl, &_.slab.shown, _.eph.focus)) {
            if (_.eph.focusTo(NO_KEY)) changed = true;
            _.eph.caret = null;
            _.eph.selection = null;
        }
        if (!_.eph.press.isNone() && focusOccluded(&_.slab.decl, &_.slab.shown, _.eph.press)) {
            if (_.eph.pressTo(NO_KEY)) changed = true;
        }
        return changed;
    }

    fn publishedPathContains(target: InputTarget): bool {
        const ps = _.routing.published_path.asSlice();
        let i: usize = 0;
        while (i < ps.len) : (i += 1) {
            if (ps[i].eql(target)) return true;
        }
        return false;
    }

    fn refreshPendingInputLeave(*_) {
        if (_.eph.input_grip != null || _.eph.drag != null) return;
        _.input_pending_leave = null;
        if (prev := _.eph.input_hover) {
            if (!_.publishedPathContains(prev)) {
                if (inputOwnerWants(&_.authority, &_.members, prev, InputMask.of(InputFlag.Leave))) {
                    _.input_pending_leave = prev;
                    return;
                }
                if (!_.routing.pointer_frozen) _.eph.input_hover = null;
            }
        }
        let i: usize = 0;
        while (i < _.eph.input_ancestors.len) {
            const t = _.eph.input_ancestors.buf[i];
            if (!_.publishedPathContains(t)) {
                if (inputOwnerWants(&_.authority, &_.members, t, InputMask.of(InputFlag.Leave))) {
                    _.input_pending_leave = t;
                    return;
                }
                if (!_.routing.pointer_frozen) {
                    * = _.eph.forgetAncestor(t);
                    continue;
                }
            }
            i += 1;
        }
    }

    fn refreshInputFocusedRect(*_, stamp_changed: bool) {
        if (fi := _.eph.input_focused) {
            if (r := _.displayedInputRectFor(fi.owner.key)) {
                _.eph.input_focused_rect = r;
            } else if (stamp_changed) {
                if (off := _.routing.displayed.focused_input) {
                    if (off.target.owner.eql(fi.owner)) _.eph.input_focused_rect = off.rect;
                }
            }
        }
    }

    fn deinit(*_) { _.~init(); }
    ~init() {
        _.slab.~init();
        _.draft_decl.~init();
        _.live_meta.~init();
        _.draft_meta.~init();
        _.live_msgs.~init();
        _.draft_msgs.~init();
        _.live_fields.~init();
        _.draft_fields.~init();
        _.live_field_stops.~init();
        _.draft_field_stops.~init();
        _.live_editors.~init();
        _.draft_editors.~init();
        _.memo.~init();
        _.draft_memo.~init();
        _.live_boxes.~init();
        _.eph.~init();
        _.motion.~init();
        _.sizes.~init();
        _.a11y.~init();
        _.a11y_decl.~init();
        _.a11y_shown.~init();
        _.authority.~init();
        _.latch.~init();
        _.routing.~init();
        _.members.~init();
        _.bindings.~init();
        _.context_menu.~init();
        _.later.~init();
        _.cmd_buf.~init();
        _.cmd_pending.~init();
        _.clipboard.~init();
        _.input_pending_msg.~init();
        _.input_down_passed.~init();
    }
}
