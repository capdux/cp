// Origin: Ported from _ref/blood/pkg/ui/step.blood and _ref/blood/pkg/ui/overscroll.blood (MIT, anomalyco/blood, commit 302a713fa5f2)
// Complete Input, Fling/Overscroll, Effect, Shortcut, IME & Timer Dispatch State Machine:
// `RuntimeInput`, `InputMeta`, `Pump<Msg>`, `InputDriver`, `InputPlan<Msg>`, `InputAction<Msg>`,
// `runEffect`, `dispatchPrepare`/`dispatchEnqueue`/`dispatchNextPump`/`popNextSend`/`popDueTimer`,
// `onWheel`, `onPan`, `absorbFling` (`overscroll.blood`), `stepMomentum`, `consumeFlingCancelDown`,
// `boundOwnedKeySlot`, `boundScopeKeySlot`, `tabFocus`, `ownKey`, `ownEdit`, and Context Menu
// interception. 100% Pure Safe CP Strict-RAII.

import std from "std";
import { ManagedVec, RaiiColError } from "cap:col";
import {
    Id, NO_KEY, NO_NODE, Rect, absF32, isFiniteF32, nonnegF32,
} from "../gpu/abi.cp";
import { Overscroll, Transition } from "../style.cp";
import { Cause, FrameKind } from "../slab/slab.cp";
import { MotionPref, Prop, springFromSpec, specFromSpring } from "../motion/track.cp";
import {
    CaretUnit, EditKey, EditKeyKind, KeyIn, KeyKind, Mods, editKey,
} from "../text/editCore.cp";
import {
    Button, DragEvent, DragKind, FieldKind, Input, InputEvent, InputFlag, InputKind,
    InputMask, SceneInputKind,
} from "../view/events.cp";
import {
    Action, AuthorityRegistry, DragGrip, InputGrip, InputTarget, Lane, Membership, Owner,
    Pick, Target, admit, applyAuthorityChange, dragGripLive, inputGripLive, inputOwnerLive,
    inputOwnerWants,
} from "../routing/authority.cp";
import { DismissReason, Ephemera, InputClickTracker } from "../routing/ephemera.cp";
import { STRETCH_MIN_PULL_PX, RUBBER_BAND_SPRING } from "../routing/overscroll.cp";
import {
    ActionSlotKind, DisplayedKey, ScrollRange, encodeKeyCode, encodeModsBits,
    pickRightButtonBelow,
} from "../routing/routes.cp";
import { ScrollPhase } from "../window/coreEvents.cp";
import { Cmds, Effect, EffectKind, splitmixMix } from "./helpers.cp";
import { MenuNavKind, MenuNavOutcome } from "./menu.cp";
import {
    FlingKind, FlingState, HostClip, Later, Scene,
} from "./stepCore.cp";
import {
    FocusTiming, applyFocusEffect, clearPendingFocus, focusButton, validatePendingFocus,
} from "./stepLayout.cp";
import { shownPropPose } from "./stepPaint.cp";

// ============================================================================
// Runtime Input Vocabulary (`RuntimeInput`, `InputMeta`, `Pump<Msg>`)
// ============================================================================

/// Discriminant covering all 14 Blood `ui.Input` variants.
pub enum RuntimeInputKind: u8 {
    Move = 0,
    Down = 1,
    Up = 2,
    Wheel = 3,
    Pan = 4,
    Key = 5,
    Preedit = 6,
    Commit = 7,
    Cancel = 8,
    Focus = 9,
    Activate = 10,
    Voice = 11,
    Resize = 12,
    Tick = 13,
}

/// Complete host input payload matching Blood's `pub enum ui.Input`.
pub struct RuntimeInput {
    kind: RuntimeInputKind = RuntimeInputKind.Move,
    x: f32 = 0.0,
    y: f32 = 0.0,
    dx: f32 = 0.0,
    dy: f32 = 0.0,
    phase: ScrollPhase = ScrollPhase.None,
    momentum_phase: ScrollPhase = ScrollPhase.None,
    precise: bool = false,
    key: KeyIn = KeyIn{},
    mods: Mods = Mods{},
    text: []const u8 = "",
    cursor_start: u32 = 0,
    cursor_end: u32 = 0,
    composed: bool = false,
    id: Id = NO_KEY,
    width: f32 = 0.0,
    height: f32 = 0.0,
    now_ns: u64 = 0,
    button: Button = Button.Left,
    serial: u64 = 0,

    static fn moveEv(x: f32, y: f32): RuntimeInput {
        return RuntimeInput{ kind: RuntimeInputKind.Move, x: x, y: y };
    }
    static fn down(x: f32, y: f32, button: Button): RuntimeInput {
        return RuntimeInput{ kind: RuntimeInputKind.Down, x: x, y: y, button: button };
    }
    static fn up(x: f32, y: f32, button: Button): RuntimeInput {
        return RuntimeInput{ kind: RuntimeInputKind.Up, x: x, y: y, button: button };
    }
    static fn wheel(
        x: f32, y: f32, dx: f32, dy: f32,
        phase: ScrollPhase, momentum_phase: ScrollPhase, precise: bool,
    ): RuntimeInput {
        return RuntimeInput{
            kind: RuntimeInputKind.Wheel, x: x, y: y, dx: dx, dy: dy,
            phase: phase, momentum_phase: momentum_phase, precise: precise,
        };
    }
    static fn pan(x: f32, y: f32, dy: f32): RuntimeInput {
        return RuntimeInput{ kind: RuntimeInputKind.Pan, x: x, y: y, dy: dy, precise: true };
    }
    static fn keyEv(key: KeyIn, mods: Mods): RuntimeInput {
        return RuntimeInput{ kind: RuntimeInputKind.Key, key: key, mods: mods };
    }
    static fn preedit(text: []const u8, cursor_start: u32, cursor_end: u32): RuntimeInput {
        return RuntimeInput{
            kind: RuntimeInputKind.Preedit, text: text,
            cursor_start: cursor_start, cursor_end: cursor_end,
        };
    }
    static fn commit(text: []const u8, composed: bool): RuntimeInput {
        return RuntimeInput{ kind: RuntimeInputKind.Commit, text: text, composed: composed };
    }
    static fn cancel(): RuntimeInput { return RuntimeInput{ kind: RuntimeInputKind.Cancel }; }
    static fn focus(id: Id): RuntimeInput { return RuntimeInput{ kind: RuntimeInputKind.Focus, id: id }; }
    static fn activate(id: Id): RuntimeInput { return RuntimeInput{ kind: RuntimeInputKind.Activate, id: id }; }
    static fn voice(id: Id): RuntimeInput { return RuntimeInput{ kind: RuntimeInputKind.Voice, id: id }; }
    static fn resize(width: f32, height: f32): RuntimeInput {
        return RuntimeInput{ kind: RuntimeInputKind.Resize, width: width, height: height };
    }
    static fn tick(now_ns: u64): RuntimeInput {
        return RuntimeInput{ kind: RuntimeInputKind.Tick, now_ns: now_ns };
    }

    /// Projects this `RuntimeInput` into `view/events.cp`'s compact `Input` for `Ephemera.followPointer`.
    fn toViewInput(time_ns: u64): Input {
        const sk: SceneInputKind = switch (_.kind) {
            .Move => SceneInputKind.Move,
            .Down => SceneInputKind.Down,
            .Up => SceneInputKind.Up,
            .Wheel, .Pan => SceneInputKind.Wheel,
            .Key => SceneInputKind.Key,
            .Preedit => SceneInputKind.Composing,
            .Commit => SceneInputKind.Text,
            .Cancel => SceneInputKind.Cancel,
            .Focus => SceneInputKind.Focus,
            else => SceneInputKind.Move,
        };
        return Input{
            kind: sk,
            x: _.x,
            y: _.y,
            dx: _.dx,
            dy: _.dy,
            button: _.button,
            key: _.key,
            mods: _.mods,
            text: _.text,
            caret: _.cursor_end as usize,
            precise: _.precise,
            time_ns: if (time_ns != 0) time_ns else _.now_ns,
        };
    }
}

/// Side-channel host metadata for `View.on_input` dispatch.
pub struct RuntimeInputMeta {
    button: Button = Button.Left,
    mods: Mods = Mods{},
    time_ns: u64 = 0,
    text_scalar: u32 = 0,
    repeat: bool = false,
    from_text: bool = false,

    static fn fromInput(ev: RuntimeInput, fallback_ns: u64): RuntimeInputMeta {
        const t = if (ev.kind == RuntimeInputKind.Tick) ev.now_ns else fallback_ns;
        return RuntimeInputMeta{
            button: ev.button,
            mods: ev.mods,
            time_ns: t,
        };
    }
}

/// Callback action yielded by `InputDriver` (keeping single-site draw/on pump loops).
pub enum PumpKind: u8 {
    Done = 0,
    Draw = 1,
    On = 2,
}

pub struct Pump<Msg> {
    kind: PumpKind = PumpKind.Done,
    msg: Msg? = null,

    static fn done(): Pump<Msg> { return Pump<Msg>{ kind: PumpKind.Done }; }
    static fn draw(): Pump<Msg> { return Pump<Msg>{ kind: PumpKind.Draw }; }
    static fn onMsg(move m: Msg): Pump<Msg> { return Pump<Msg>{ kind: PumpKind.On, msg: move m }; }
}

/// Structured outcome of a single `stepInputEvent` call.
pub struct InputStepOutcome<Msg> {
    need: FrameKind = FrameKind.Idle,
    dispatched_msg: Msg? = null,
    secondary_msg: Msg? = null,
    drag_event: DragEvent? = null,
    drag_key: u64 = 0,
    menu_outcome: MenuNavOutcome = MenuNavOutcome{},
    popup_dismissed: bool = false,
    key_handled: bool = false,
    fling_absorbed: bool = false,
    ime_updated: bool = false,
    ime_committed: bool = false,
    timers_due: usize = 0,
}

@inline
pub fn paintIf(moved: bool): FrameKind {
    return if (moved) FrameKind.Paint else FrameKind.Idle;
}

@inline
pub fn wheelEndsStretch(phase: ScrollPhase, momentum_phase: ScrollPhase): bool {
    const p_end = phase == ScrollPhase.Ended || phase == ScrollPhase.Cancelled;
    const m_end = phase == ScrollPhase.None
        && (momentum_phase == ScrollPhase.Ended || momentum_phase == ScrollPhase.Cancelled);
    return p_end || m_end;
}

// ============================================================================
// Effect Execution & Command Pump (`step.blood`)
// ============================================================================

/// Executes one non-`Send` `Effect<Msg>` against `w`.
pub fn runEffect(comptime Msg: type, w: *Scene<Msg>, move eff: Effect<Msg>, timing: FocusTiming): void ! RaiiColError {
    w.hover_only_paint = false;
    w.telemetry.effects_run += 1;
    switch (eff.kind) {
        .Send => {},
        .After => {
            if (m := eff.msg) {
                const due_ns = w.now_ns +| eff.delay_ns;
                w.later.push(Later<Msg>{ due_ns: due_ns, msg: m })?;
            }
        },
        .Focus => {
            if (applyFocusEffect(Msg, w, eff.focus_key, timing)) {
                w.pending = FrameKind.join(w.pending, FrameKind.Paint);
            }
        },
        .Animate => {
            const anim = eff.animate;
            const origin = if (w.motion.hasTrack(anim.key, anim.prop))
                w.motion.at(anim.key, anim.prop, w.now_ns)
            else
                shownPropPose(&w.slab.shown, anim.key, anim.prop);
            const spec = specFromSpring(anim.token.enter);
            w.motion.animate(anim.key, anim.prop, origin, anim.to, w.now_ns, Transition{ .Curve = spec })?;
            const is_size = anim.prop == Prop.Width || anim.prop == Prop.Height;
            w.pending = FrameKind.join(w.pending, if (is_size) FrameKind.Relayout else FrameKind.Paint);
        },
        .Quit => {
            w.quit = true;
            w.input_down_passed.clearRetainingCapacity();
        },
        .Fullscreen => {
            w.fullscreen = !w.fullscreen;
        },
        .Authority => {
            if (applyAuthorityChange(*w.authority, *w.members, w.routing.window, eff.authority)) {
                w.live_routes_hash = splitmixMix(w.live_routes_hash ^ 1);
            }
            validatePendingFocus(Msg, w);
        },
    }
}

/// Marks a rebuild and takes the reusable `Cmds<Msg>` sink before calling `App.on`.
pub fn dispatchPrepare(comptime Msg: type, w: *Scene<Msg>): Cmds<Msg> {
    w.hover_only_paint = false;
    w.pending = FrameKind.join(w.pending, FrameKind.rebuild(Cause.Msg));
    const sink = move w.cmd_buf;
    w.cmd_buf = Cmds<Msg>.init(w.alloc);
    return move sink;
}

/// Drains `sink`'s effects onto `w.cmd_pending` in FIFO-pop order and returns `sink` to `w`.
pub fn dispatchEnqueue(comptime Msg: type, w: *Scene<Msg>, move sink: Cmds<Msg>): void ! RaiiColError {
    let s = move sink;
    s.drainIntoStack(*w.cmd_pending)?;
    w.cmd_buf = move s;
}

/// Pops next `Send` message above `floor` without opening a draw, or returns `.Draw`.
pub fn dispatchNextPump(comptime Msg: type, w: *Scene<Msg>, floor: usize): Pump<Msg> {
    const n = w.cmd_pending.len;
    if (n > floor && w.cmd_pending.buf[n - 1].isSend()) {
        if (eff := w.cmd_pending.pop()) {
            if (m := eff.msg) {
                w.staged = false;
                w.staged_measure_dropped = false;
                w.hover_only_paint = false;
                return Pump<Msg>.onMsg(m);
            }
        }
    }
    return Pump<Msg>.draw();
}

/// Runs non-`Send` effects above `floor` and returns the next `Send` message (if any).
pub fn popNextSend(comptime Msg: type, w: *Scene<Msg>, floor: usize, timing: FocusTiming): Msg? ! RaiiColError {
    while (w.cmd_pending.len > floor) {
        const eff = w.cmd_pending.pop() ?? return null;
        if (eff.isSend()) {
            if (m := eff.msg) return m;
            continue;
        }
        runEffect(Msg, w, move eff, timing)?;
    }
    return null;
}

/// Removes and returns the next `Cmds.after` message due by `now_ns` in FIFO order within `rem`.
pub fn popDueTimer(comptime Msg: type, w: *Scene<Msg>, now_ns: u64, idx: *usize, rem: *usize): Msg? {
    while (idx.* < rem.* && idx.* < w.later.len) {
        if (w.later.buf[idx.*].due_ns <= now_ns) {
            const entry = w.later.buf[idx.*];
            // Shift left to preserve FIFO order across remaining timers.
            let k = idx.*;
            while (k + 1 < w.later.len) : (k += 1) {
                w.later.buf[k] = w.later.buf[k + 1];
            }
            w.later.truncate(w.later.len - 1);
            rem.* = rem.* - 1;
            return entry.msg;
        }
        idx.* += 1;
    }
    return null;
}

/// Computes the pending `FrameKind` after an `Input.Tick` with no due timers.
pub fn inputTickNeed(comptime Msg: type, w: &Scene<Msg>): FrameKind {
    if (w.springing()) return FrameKind.rebuild(Cause.Motion);
    if (w.motion.sizingBusy(w.shown_ns)) return FrameKind.Relayout;
    return paintIf(w.isMoving());
}

// ============================================================================
// Confirmed Pick Message Lookup, Tab Focus & Modal-Aware Shortcut Matching
// ============================================================================

/// Looks up a confirmed declaration's action message (`Primary` or `Secondary`) after live admission.
pub fn takePickMsg(comptime Msg: type, w: *Scene<Msg>, p: Pick, kind: ActionSlotKind): Msg? {
    w.hover_only_paint = false;
    const is_frozen = w.routing.pointer_frozen && w.routing.pointer_routes.stamp.eql(p.stamp);
    if (!is_frozen && !w.latch.visible.stamp.eql(p.stamp)) return null;
    const t = admit(&w.authority, p) ?? return null;
    const b_opt = if (is_frozen) w.routing.pointer_frame.block else w.routing.displayed.block;
    const b = b_opt ?? return null;
    if (b >= 4) return null;
    const blk = w.bindings.atMut(b);
    const slot = blk.findActionMsg(t.owner.key, kind) ?? return null;
    const idx: usize = slot as usize;
    if (idx >= blk.msgs.len) return null;
    return blk.msgs.buf[idx];
}

/// Cycles confirmed, still-admitted tab controls, wrapping in either direction.
pub fn tabFocus(comptime Msg: type, w: &Scene<Msg>, reverse: bool): Id {
    const stamp = w.latch.visible.stamp;
    const n = w.routing.displayed.tabs.len;
    let first: Id = NO_KEY;
    let seen = w.eph.focus.isNone();
    let k: usize = 0;
    while (k < n) : (k += 1) {
        const i = if (reverse) (n - k - 1) else k;
        const target = w.routing.displayed.tabs.buf[i];
        const p = Pick{ stamp: stamp, target: target };
        if (admit(&w.authority, p) == null) continue;
        const id = Id{ bits: target.owner.key };
        if (first.isNone()) first = id;
        if (seen) return id;
        if (id.eql(w.eph.focus)) seen = true;
    }
    return first;
}

/// Reports whether a displayed node layer sits behind an active full-viewport modal backdrop.
pub fn isBehindModal(top_modal: u32?, layer: DisplayedKey): bool {
    if (modal_node := top_modal) {
        return layer.node == NO_NODE || !layer.overlay || layer.node < modal_node;
    }
    return false;
}

/// AppKit function-key private-use scalars (such as unmapped F13+) are never typed text.
@inline
pub fn isFunctionKeyScalar(scalar: u32): bool {
    return scalar >= 0xF700 && scalar <= 0xF8FF;
}

/// Pair of `(bindings_block_index, msg_slot)` returned by key slot lookups.
pub struct BoundKeyHit {
    block: usize = 0,
    msg_slot: u32 = 0,
}

/// Matches focus-owned `View.onKey` bindings in the confirmed frame.
pub fn boundOwnedKeySlot(comptime Msg: type, w: *Scene<Msg>, key: KeyIn, mods: Mods): BoundKeyHit? {
    const b = w.routing.displayed.block ?? return null;
    if (b >= 4) return null;
    const top_modal = w.routing.displayed.top_modal;
    const layers = w.routing.displayed.keys.asSlice();
    const blk = w.bindings.atMut(b);
    const entries = blk.keys.asSlice();
    if (layers.len != entries.len) return null;
    const focus = w.eph.focus;
    const focus_occluded = !focus.isNone() && w.routing.displayed.isOccluded(focus);
    const stamp = w.latch.visible.stamp;
    const want_code = encodeKeyCode(key);
    const want_mods = encodeModsBits(mods);
    let i: usize = 0;
    while (i < entries.len) : (i += 1) {
        const k = entries[i];
        if (k.binding.key_code != want_code || k.binding.mods != want_mods) continue;
        const target = k.target ?? continue;
        const layer = layers[i];
        if (k.binding.owner.isNone()) continue;
        if (!k.binding.owner.eql(focus) || focus_occluded || layer.node == NO_NODE || isBehindModal(top_modal, layer)) continue;
        if (admit(&w.authority, Pick{ stamp: stamp, target: target }) != null) {
            return BoundKeyHit{ block: b, msg_slot: k.binding.msg };
        }
    }
    return null;
}

/// Matches window/scope `View.key` bindings (topmost overlay wins over base).
pub fn boundScopeKeySlot(comptime Msg: type, w: *Scene<Msg>, key: KeyIn, mods: Mods): BoundKeyHit? {
    const b = w.routing.displayed.block ?? return null;
    if (b >= 4) return null;
    const top_modal = w.routing.displayed.top_modal;
    const layers = w.routing.displayed.keys.asSlice();
    const blk = w.bindings.atMut(b);
    const entries = blk.keys.asSlice();
    if (layers.len != entries.len) return null;
    const stamp = w.latch.visible.stamp;
    const want_code = encodeKeyCode(key);
    const want_mods = encodeModsBits(mods);
    let best_ov_node: u32 = 0;
    let best_ov_msg: u32? = null;
    let best_base_msg: u32? = null;
    let i: usize = 0;
    while (i < entries.len) : (i += 1) {
        const k = entries[i];
        if (k.binding.key_code != want_code || k.binding.mods != want_mods) continue;
        const target = k.target ?? continue;
        const layer = layers[i];
        if (!k.binding.owner.isNone()) continue;
        if (isBehindModal(top_modal, layer) || layer.occluded) continue;
        if (admit(&w.authority, Pick{ stamp: stamp, target: target }) == null) continue;
        if (layer.overlay && layer.node != NO_NODE) {
            if (best_ov_msg == null || layer.node > best_ov_node) {
                best_ov_node = layer.node;
                best_ov_msg = k.binding.msg;
            }
        } else if (best_base_msg == null) {
            best_base_msg = k.binding.msg;
        }
    }
    if (ov_m := best_ov_msg) return BoundKeyHit{ block: b, msg_slot: ov_m };
    if (base_m := best_base_msg) return BoundKeyHit{ block: b, msg_slot: base_m };
    return null;
}

pub fn boundKeySlot(comptime Msg: type, w: *Scene<Msg>, key: KeyIn, mods: Mods): BoundKeyHit? {
    if (owned := boundOwnedKeySlot(Msg, w, key, mods)) return owned;
    return boundScopeKeySlot(Msg, w, key, mods);
}

// ============================================================================
// Momentum Fling State Machine, Wheel/Pan Routing & `absorbFling` (`overscroll.blood`)
// ============================================================================

/// Live `Target` of an enabled scroll container key, if still registered.
pub fn liveScrollTarget(auth: &AuthorityRegistry, key_val: u64): Target? {
    const right = auth.right(key_val) ?? return null;
    if (right.enabled && right.target.action == Action.Scroll.toU32()) return right.target;
    return null;
}

/// True when `target` is still an enabled, matching-epoch scroll right in `auth`.
pub fn scrollTargetLive(auth: &AuthorityRegistry, target: Target): bool {
    if (live := liveScrollTarget(auth, target.owner.key)) return live.eql(target);
    return false;
}

/// Innermost live scrollable container (`most > 0.0`) under `(x, y)`.
pub fn pickFlingOwner(comptime Msg: type, w: *Scene<Msg>, x: f32, y: f32): Target? {
    let cursor = w.pointerRoutesLen();
    while (true) {
        const hit = w.scrollRangeBelow(x, y, cursor) ?? return null;
        if (hit.range.most > 0.0) {
            if (target := liveScrollTarget(&w.authority, hit.range.key)) return target;
        }
        cursor = hit.row_idx;
    }
}

/// Finds `scrollRangeBelow` cursor (`idx + 1`) for `target` at `(x, y)` when still live & scrollable.
pub fn findFlingCursor(comptime Msg: type, w: *Scene<Msg>, x: f32, y: f32, target: Target): usize? {
    if (!scrollTargetLive(&w.authority, target)) return null;
    let cursor = w.pointerRoutesLen();
    while (true) {
        const hit = w.scrollRangeBelow(x, y, cursor) ?? return null;
        if (hit.range.key == target.owner.key && hit.range.most > 0.0) return hit.row_idx + 1;
        cursor = hit.row_idx;
    }
}

/// True when a momentum-time `absorbFling` call may inspect the scroll chain.
pub fn flingCanAbsorb(comptime Msg: type, w: &Scene<Msg>): bool {
    switch (w.fling.kind) {
        .Dropped, .Unanchored => return false,
        .Active, .Pinned, .Tentative, .Direct => return scrollTargetLive(&w.authority, w.fling.target),
        .Idle, .Cancelled => return true,
    }
}

/// True when a left `Down` at `(x, y, time_ns)` should be absorbed because it stopped an active fling.
pub fn isFlingCancelDown(comptime Msg: type, w: *Scene<Msg>, x: f32, y: f32, time_ns: u64): bool {
    if (w.fling.kind != FlingKind.Cancelled) return false;
    if (time_ns != w.fling.time_ns) return false;
    if (w.eph.drag != null || w.eph.input_grip != null || !w.eph.press.isNone()) return false;
    const target = w.fling.target;
    if (findFlingCursor(Msg, w, x, y, target) == null) return false;
    if (p := w.pick(Lane.Control, x, y)) {
        const hit = p.target.owner;
        return w.members.inSubtree(hit, target.owner) || w.members.inSubtree(target.owner, hit);
    }
    return true;
}

/// Consumes a pending cancelled-fling latch and records `Wheel` timestamps before routing.
pub fn consumeFlingCancelDown(
    comptime Msg: type, w: *Scene<Msg>, ev: RuntimeInput, meta: RuntimeInputMeta,
): bool {
    if (ev.kind == RuntimeInputKind.Tick) return false;
    if (ev.kind == RuntimeInputKind.Wheel) w.wheel_time_ns = meta.time_ns;
    if (w.fling.kind == FlingKind.Cancelled) {
        const absorb = ev.kind == RuntimeInputKind.Down
            && meta.button == Button.Left
            && isFlingCancelDown(Msg, w, ev.x, ev.y, meta.time_ns);
        w.fling = FlingState.idle();
        if (absorb) {
            if (isFiniteF32(ev.x) && isFiniteF32(ev.y)) {
                w.eph.pointer_x = ev.x;
                w.eph.pointer_y = ev.y;
            }
            w.eph.input_clicks.reset();
            return true;
        }
        return false;
    }
    if (w.fling.kind == FlingKind.Direct) {
        if (ev.kind == RuntimeInputKind.Down || ev.kind == RuntimeInputKind.Cancel) {
            w.fling = FlingState.idle();
        }
    }
    return false;
}

/// Updates `w.fling` when a wheel gesture ends, cancels, or hands off to momentum.
pub fn finishFlingWheel(
    comptime Msg: type, w: *Scene<Msg>, phase: ScrollPhase, momentum_phase: ScrollPhase, time_ns: u64,
) {
    if (momentum_phase == ScrollPhase.Cancelled) {
        if (w.fling.kind == FlingKind.Active || w.fling.kind == FlingKind.Tentative) {
            w.fling = FlingState.cancelled(w.fling.target, time_ns);
        } else {
            w.fling = FlingState.idle();
        }
    } else if (momentum_phase == ScrollPhase.Ended || phase == ScrollPhase.Cancelled) {
        w.fling = FlingState.idle();
    } else if (momentum_phase == ScrollPhase.Began
        || momentum_phase == ScrollPhase.Changed
        || momentum_phase == ScrollPhase.Stationary) {
        if (w.fling.kind == FlingKind.Direct) {
            w.fling = if (scrollTargetLive(&w.authority, w.fling.target))
                FlingState.active(w.fling.target)
            else
                FlingState.dropped();
        }
    }
}

@inline
pub fn hasWheelDelta(dx: f32, dy: f32): bool {
    return (isFiniteF32(dx) && dx != 0.0) || (isFiniteF32(dy) && dy != 0.0);
}

/// Updates `w.fling` when an `on_input` handler consumes a `Wheel` event before `onWheel`.
pub fn finishHandledWheel(
    comptime Msg: type, w: *Scene<Msg>,
    phase: ScrollPhase, momentum_phase: ScrollPhase, dx: f32, dy: f32, time_ns: u64,
) {
    if (momentum_phase == ScrollPhase.None) {
        if (phase != ScrollPhase.Ended || w.fling.kind != FlingKind.Direct) {
            w.fling = FlingState.idle();
        }
        return;
    }
    if ((momentum_phase == ScrollPhase.Began && w.fling.kind != FlingKind.Direct)
        || (momentum_phase == ScrollPhase.Changed && w.fling.kind == FlingKind.Tentative)) {
        w.fling = FlingState.unanchored();
    }
    finishFlingWheel(Msg, w, phase, momentum_phase, time_ns);
    if ((momentum_phase == ScrollPhase.Began
        || momentum_phase == ScrollPhase.Changed
        || momentum_phase == ScrollPhase.Stationary)
        && hasWheelDelta(dx, dy)
        && w.fling.kind == FlingKind.Active) {
        w.fling = FlingState.pinned(w.fling.target);
    }
}

/// True when `key_val` is the anchored fling scroll or one of its mounted ancestors.
pub fn flingAllowsScroll(comptime Msg: type, w: &Scene<Msg>, key_val: u64): bool {
    switch (w.fling.kind) {
        .Active, .Pinned, .Tentative, .Direct => {
            if (cand := liveScrollTarget(&w.authority, key_val)) {
                return w.members.inSubtree(w.fling.target.owner, cand.owner);
            }
            return false;
        },
        .Idle, .Cancelled => return true,
        .Dropped, .Unanchored => return false,
    }
}

/// True when a wheel event with `momentum_phase` may probe `on_input` owner `hit`.
pub fn momentumAllowsInput(
    comptime Msg: type, w: &Scene<Msg>, momentum_phase: ScrollPhase, hit: Owner,
): bool {
    if (momentum_phase == ScrollPhase.None) return true;
    if (momentum_phase == ScrollPhase.Began) {
        if (w.fling.kind != FlingKind.Direct) return true;
    }
    switch (w.fling.kind) {
        .Active, .Pinned, .Direct => {
            if (!scrollTargetLive(&w.authority, w.fling.target)) return false;
            return w.members.inSubtree(hit, w.fling.target.owner)
                || w.members.inSubtree(w.fling.target.owner, hit);
        },
        .Tentative => return scrollTargetLive(&w.authority, w.fling.target),
        .Dropped => return false,
        .Idle, .Unanchored, .Cancelled => return true,
    }
}

/// Advances `w.fling` for a momentum wheel event and returns `true` when the scroll chain may run.
pub fn stepMomentum(
    comptime Msg: type, w: *Scene<Msg>, x: f32, y: f32, momentum_phase: ScrollPhase,
): bool {
    if (momentum_phase == ScrollPhase.Cancelled || momentum_phase == ScrollPhase.None) return false;
    let has_anchored = false;
    let anchored_target = Target{};
    let next_kind = FlingKind.Idle;
    if (momentum_phase == ScrollPhase.Began) {
        if (w.fling.kind == FlingKind.Direct) {
            has_anchored = true;
            anchored_target = w.fling.target;
            next_kind = FlingKind.Active;
        }
    } else {
        switch (w.fling.kind) {
            .Active, .Direct => {
                has_anchored = true; anchored_target = w.fling.target; next_kind = FlingKind.Active;
            },
            .Pinned => {
                has_anchored = true; anchored_target = w.fling.target; next_kind = FlingKind.Pinned;
            },
            .Tentative => {
                has_anchored = true; anchored_target = w.fling.target; next_kind = FlingKind.Tentative;
            },
            .Dropped, .Unanchored => return false,
            .Idle, .Cancelled => {},
        }
    }
    if (has_anchored) {
        if (!scrollTargetLive(&w.authority, anchored_target)) {
            w.fling = FlingState.dropped();
            return false;
        }
        w.fling = FlingState{ kind: next_kind, target: anchored_target };
        return true;
    }
    if (target := pickFlingOwner(Msg, w, x, y)) {
        w.fling = FlingState.tentative(target);
        return true;
    }
    if (momentum_phase == ScrollPhase.Began) w.fling = FlingState.unanchored();
    return false;
}

/// Complete wheel/trackpad scroll & stretch-overscroll chain (1:1 port of Blood `on_wheel`).
pub fn onWheel(
    comptime Msg: type, w: *Scene<Msg>,
    x: f32, y: f32, dx: f32, dy: f32,
    phase: ScrollPhase, momentum_phase: ScrollPhase, precise: bool,
): FrameKind {
    w.hover_only_paint = false;
    w.eph.pointer_x = x;
    w.eph.pointer_y = y;
    const is_end = wheelEndsStretch(phase, momentum_phase);
    const is_direct = precise
        && (phase == ScrollPhase.Began || phase == ScrollPhase.Changed || phase == ScrollPhase.Stationary)
        && momentum_phase == ScrollPhase.None;
    const is_fling = momentum_phase != ScrollPhase.None;
    const allow_stretch = w.motion.pref == MotionPref.Full;
    const has_dy = isFiniteF32(dy) && dy != 0.0;

    let can_scroll = true;
    if (is_fling) {
        can_scroll = stepMomentum(Msg, w, x, y, momentum_phase);
    } else if (is_direct) {
        if (phase == ScrollPhase.Began || w.fling.kind != FlingKind.Direct) {
            if (target := pickFlingOwner(Msg, w, x, y)) {
                w.fling = FlingState.direct(target);
            } else {
                w.fling = FlingState.idle();
            }
        }
    } else if (phase == ScrollPhase.None || phase == ScrollPhase.Cancelled || phase == ScrollPhase.MayBegin) {
        w.fling = FlingState.idle();
    }

    let moved = false;
    if ((has_dy || (is_direct && phase == ScrollPhase.Began)) && can_scroll) {
        let rem: f32 = if (has_dy) dy else 0.0;
        let cursor = w.pointerRoutesLen();
        let stretch_target: ScrollRange? = null;
        while (true) {
            const hit = w.scrollRangeBelow(x, y, cursor) ?? break;
            const s = hit.range;
            if (is_fling && !flingAllowsScroll(Msg, w, s.key)) {
                cursor = hit.row_idx;
                continue;
            }
            const id = Id{ bits: s.key };
            const can_stretch = s.overscroll == Overscroll.Stretch && s.height > 0.0;
            if (can_stretch && allow_stretch && is_direct && phase == ScrollPhase.Began) {
                if (w.eph.stretchCatch(id, s.height, w.now_ns)) moved = true;
            }
            if (can_stretch && rem != 0.0) {
                const rr = w.eph.stretchRelax(id, rem, s.height, is_fling, w.now_ns, is_direct);
                if (rr.changed) moved = true;
                rem = rem - rr.consumed;
            }
            if (rem != 0.0 && s.most > 0.0) {
                const before = w.eph.scrollAt(id, w.now_ns).x;
                if (w.eph.scrollBy(id, rem, s.most, w.now_ns)) {
                    moved = true;
                    if (is_direct || is_fling) {
                        if (t := liveScrollTarget(&w.authority, s.key)) {
                            w.fling = if (is_fling) FlingState.active(t) else FlingState.direct(t);
                        }
                    }
                    const after = w.eph.scrollAt(id, w.now_ns).x;
                    const used = after - before;
                    if (can_stretch && w.eph.stretchActive(id)) {
                        * = w.eph.stretchRelease(id, w.now_ns);
                    }
                    if (s.overscroll != Overscroll.Stretch) {
                        rem = 0.0;
                        break;
                    }
                    const left = rem - used;
                    const clamped = (rem > 0.0 && before + rem > s.most && after >= s.most && left > 0.0)
                        || (rem < 0.0 && before + rem < 0.0 && after <= 0.0 && left < 0.0);
                    rem = if (clamped) left else 0.0;
                } else if ((rem > 0.0 && before < s.most) || (rem < 0.0 && before > 0.0)) {
                    rem = 0.0;
                }
            }
            if (can_stretch && s.most > 0.0 && stretch_target == null) {
                stretch_target = s;
            }
            if (rem == 0.0 && !(is_direct && phase == ScrollPhase.Began)) break;
            cursor = hit.row_idx;
        }
        if (is_direct && allow_stretch && absF32(rem) * w.eph.pixel_scale > STRETCH_MIN_PULL_PX) {
            if (st := stretch_target) {
                if (w.eph.stretchPull(Id{ bits: st.key }, rem, st.height, w.now_ns)) moved = true;
            }
        }
    }
    if (is_fling && can_scroll && hasWheelDelta(dx, dy) && !moved) {
        if (w.fling.kind == FlingKind.Active || w.fling.kind == FlingKind.Tentative) {
            w.fling = FlingState.pinned(w.fling.target);
        }
    }
    if (is_end && w.eph.stretchReleaseAll(w.now_ns)) moved = true;
    finishFlingWheel(Msg, w, phase, momentum_phase, w.wheel_time_ns);
    if (moved) w.scroll_moved = true;
    return paintIf(moved);
}

/// Rubber-band spring pan scroll on the topmost scroll container under `(x, y)`.
pub fn onPan(comptime Msg: type, w: *Scene<Msg>, x: f32, y: f32, dy: f32): FrameKind {
    w.hover_only_paint = false;
    w.eph.pointer_x = x;
    w.eph.pointer_y = y;
    const hit = w.scrollRangeBelow(x, y, w.pointerRoutesLen()) ?? return FrameKind.Idle;
    const s = hit.range;
    const sp = if (w.motion.pref == MotionPref.Instant) null else RUBBER_BAND_SPRING;
    const moved = w.eph.pan(Id{ bits: s.key }, dy, s.most, s.height, w.now_ns, sp);
    if (moved) w.scroll_moved = true;
    return paintIf(moved);
}

/// Absorbs a vertical fling velocity (`vy_px_s`: `+` down, `-` up) into the `Overscroll.Stretch`
/// container chain under `(x, y)` (1:1 port of `_ref/blood/pkg/ui/overscroll.blood:Scene.absorb_fling`).
pub fn absorbFling(
    comptime Msg: type, w: *Scene<Msg>, x: f32, y: f32, vy_px_s: f32, pre_fling: bool,
): bool {
    if (w.motion.pref != MotionPref.Full || !isFiniteF32(vy_px_s) || @round(vy_px_s) == 0.0) {
        return false;
    }
    if (!pre_fling && !flingCanAbsorb(Msg, w)) return false;
    const edge_eps: f32 = 0.01;
    let cursor = w.pointerRoutesLen();
    let stretch_target: ScrollRange? = null;
    let has_room = false;
    while (true) {
        const hit = w.scrollRangeBelow(x, y, cursor) ?? break;
        const s = hit.range;
        if (!pre_fling && !flingAllowsScroll(Msg, w, s.key)) {
            cursor = hit.row_idx;
            continue;
        }
        const id = Id{ bits: s.key };
        const can_stretch = s.overscroll == Overscroll.Stretch && s.height > 0.0 && s.most > 0.0;
        if (pre_fling && can_stretch) {
            if (w.eph.stretchAbsorbToRelax(id, vy_px_s, s.height, w.now_ns)) {
                w.scroll_moved = true;
                w.pending = FrameKind.join(w.pending, FrameKind.Paint);
                return true;
            }
        }
        if (s.most > 0.0) {
            const cur_y = w.eph.scrollAt(id, w.now_ns).x;
            if ((vy_px_s > 0.0 && cur_y + edge_eps < s.most) || (vy_px_s < 0.0 && cur_y > edge_eps)) {
                has_room = true;
            }
        }
        if (can_stretch && stretch_target == null) stretch_target = s;
        cursor = hit.row_idx;
    }
    if (has_room) return false;
    const st = stretch_target ?? return false;
    if (w.eph.stretchAbsorb(Id{ bits: st.key }, vy_px_s, st.height, w.now_ns)) {
        w.scroll_moved = true;
        w.pending = FrameKind.join(w.pending, FrameKind.Paint);
        return true;
    }
    return false;
}

// ============================================================================
// Cancel Teardown & Unified Event Routing (`stepInputEvent`, `InputDriver`)
// ============================================================================

/// Releases capture, hover, stretch, and input-tracking state for `Input.Cancel`.
pub fn releaseStashedCancel(comptime Msg: type, w: *Scene<Msg>): FrameKind {
    w.eph.drag = null;
    const released = w.eph.pressTo(NO_KEY);
    const left = w.eph.hoverTo(NO_KEY);
    const unstretched = w.eph.stretchReleaseAll(w.now_ns);
    if (unstretched) w.scroll_moved = true;
    w.eph.input_hover = null;
    w.eph.input_ancestors.clearRetainingCapacity();
    w.input_pending_leave = null;
    w.eph.input_clicks.reset();
    if (left && w.readsHover()) return FrameKind.rebuild(Cause.Msg);
    return paintIf(released || left || unstretched);
}

fn pickHoverId(comptime Msg: type, w: *Scene<Msg>, x: f32, y: f32): Id {
    if (w.eph.pointer.isHovers()) {
        if (hp := w.pick(Lane.Control, x, y)) return Id{ bits: hp.target.owner.key };
    }
    return NO_KEY;
}

fn finiteDragPt(x: f32, y: f32, fb_x: f32, fb_y: f32, dg: DragGrip): [2]f32 {
    if (isFiniteF32(x) && isFiniteF32(y)) return [x, y];
    if (isFiniteF32(fb_x) && isFiniteF32(fb_y)) return [fb_x, fb_y];
    return [dg.start_x, dg.start_y];
}

/// Phase state of `InputDriver` for multi-turn draw/on event pumping.
pub enum InputPhase: u8 {
    Done = 0,
    AfterDraw = 1,
    AfterEditDraw = 2,
    AfterCommitDraw = 3,
    AfterUpDraw = 4,
    AfterTickDraw = 5,
    AfterRefreshDraw = 6,
    AfterDragDraw = 7,
    AfterInputProbe = 8,
    AwaitKeyClipboard = 9,
}

/// Zero-allocation state machine coordinating `dispatch`, `dispatchPick`, and `stepInputEvent`
/// across nested `Cmds.send` effects and due timers.
pub struct InputDriver {
    phase: InputPhase = InputPhase.Done,
    floor: usize = 0,
    need: FrameKind = FrameKind.Idle,
    tick_now: u64 = 0,
    tick_idx: usize = 0,
    tick_rem: usize = 0,
    serial: u64 = 0,
    meta: RuntimeInputMeta = RuntimeInputMeta{},

    static fn idle(): InputDriver { return InputDriver{}; }
    static fn forDispatch(floor: usize): InputDriver {
        return InputDriver{ phase: InputPhase.AfterDraw, floor: floor };
    }

    fn isDone(): bool { return _.phase == InputPhase.Done; }

    fn abort(*_, comptime Msg: type, w: *Scene<Msg>) {
        if (w.cmd_pending.len > _.floor) w.cmd_pending.truncate(_.floor);
        w.staged = false;
        w.staged_measure_dropped = false;
        w.hover_only_paint = false;
        w.input_stashed = null;
        w.input_pending_msg.clearRetainingCapacity();
        w.input_pending_grip = null;
        w.host_clip = HostClip.Local;
        w.pending = FrameKind.join(w.pending, _.need);
        _.phase = InputPhase.Done;
    }
}

/// Routes one `RuntimeInput` through `Scene<Msg>` (including open `ContextMenuState`
/// interception, popup click-outside/Escape dismissal, fling cancellation, pointer hover/press/
/// drag/right-click, wheel/pan/overscroll, keyboard shortcuts/Tab/Enter/Space, IME preedit/
/// commit, resize, and monotonic tick timer firing), updating `w.pending` and returning
/// `InputStepOutcome<Msg>`.
pub fn stepInputEvent(
    comptime Msg: type,
    w: *Scene<Msg>,
    ev: RuntimeInput,
): InputStepOutcome<Msg> ! RaiiColError {
    w.telemetry.input_events += 1;
    let out = InputStepOutcome<Msg>{};
    const meta = RuntimeInputMeta.fromInput(ev, w.now_ns);
    if (ev.kind == RuntimeInputKind.Key) w.key_handled = false;

    // 1. Cancelled-fling stop-tap absorption.
    if (consumeFlingCancelDown(Msg, w, ev, meta)) {
        out.fling_absorbed = true;
        return out;
    }

    // 2. Active Context Menu interception (Key / PointerMove / PointerDown / Cancel).
    if (w.context_menu.isOpen()) {
        switch (ev.kind) {
            .Key => {
                const mo = w.context_menu.onKey(ev.key, ev.mods);
                * = w.context_menu.syncPopupLayer(*w.eph);
                out.menu_outcome = mo;
                out.key_handled = mo.consumed;
                w.key_handled = mo.consumed;
                if (mo.kind != MenuNavKind.None) {
                    out.need = FrameKind.Paint;
                    w.pending = FrameKind.join(w.pending, FrameKind.Paint);
                }
                return out;
            },
            .Move => {
                w.eph.pointer_x = ev.x;
                w.eph.pointer_y = ev.y;
                const mo = w.context_menu.onPointerMove(ev.x, ev.y);
                * = w.context_menu.syncPopupLayer(*w.eph);
                out.menu_outcome = mo;
                if (mo.kind != MenuNavKind.None) {
                    out.need = FrameKind.Paint;
                    w.pending = FrameKind.join(w.pending, FrameKind.Paint);
                }
                if (mo.consumed) return out;
            },
            .Down => {
                w.eph.pointer_x = ev.x;
                w.eph.pointer_y = ev.y;
                const mo = w.context_menu.onPointerDown(ev.x, ev.y);
                * = w.context_menu.syncPopupLayer(*w.eph);
                out.menu_outcome = mo;
                out.popup_dismissed = mo.kind == MenuNavKind.Dismissed;
                if (mo.kind != MenuNavKind.None) {
                    out.need = FrameKind.Paint;
                    w.pending = FrameKind.join(w.pending, FrameKind.Paint);
                }
                return out;
            },
            .Cancel => {
                const mo = w.context_menu.dismiss(DismissReason.Explicit);
                * = w.context_menu.syncPopupLayer(*w.eph);
                out.menu_outcome = mo;
                out.popup_dismissed = true;
                out.need = FrameKind.Paint;
                w.pending = FrameKind.join(w.pending, FrameKind.Paint);
                return out;
            },
            else => {},
        }
    }

    // 3. Pointer modality tracking.
    const view_ev = ev.toViewInput(meta.time_ns);
    const pointer_lifted = w.eph.followPointer(view_ev, ev.serial);
    if (pointer_lifted && w.eph.hoverTo(NO_KEY)) {
        w.hover_only_paint = false;
        out.need = FrameKind.join(out.need, if (w.readsHover()) FrameKind.rebuild(Cause.Msg) else FrameKind.Paint);
    }

    const prev_hover_only = w.hover_only_paint;
    const was_idle = switch (w.pending) { .Idle => true, else => false };
    w.hover_only_paint = false;

    // 4. Primary 14-variant event dispatch (1:1 port of Blood `input_begin`).
    switch (ev.kind) {
        .Move => {
            if (w.eph.drag != null && (!isFiniteF32(ev.x) || !isFiniteF32(ev.y))) {
                return out;
            }
            w.eph.pointer_x = ev.x;
            w.eph.pointer_y = ev.y;
            const moved = w.eph.hoverTo(pickHoverId(Msg, w, ev.x, ev.y));
            const hover_need = if (moved && w.readsHover())
                FrameKind.rebuild(Cause.Msg)
            else blk: {
                const already_hover_paint = w.pending.eql(FrameKind.Paint) && prev_hover_only;
                if (already_hover_paint || (moved && was_idle)) w.hover_only_paint = true;
                break :blk paintIf(moved);
            };
            out.need = FrameKind.join(out.need, hover_need);
            if (dg := w.eph.drag) {
                if (dragGripLive(&w.authority, &w.members, dg)) {
                    out.drag_key = dg.owner.key;
                    out.drag_event = DragEvent.init(DragKind.Move, ev.x, ev.y, dg.start_x, dg.start_y, dg.rect);
                    w.hover_only_paint = false;
                } else {
                    w.eph.drag = null;
                    if (w.eph.pressTo(NO_KEY)) {
                        w.hover_only_paint = false;
                        out.need = FrameKind.join(out.need, FrameKind.Paint);
                    }
                }
            }
        },
        .Down => {
            // Popup stack click-outside dismissal before dispatching behind popups.
            if (w.eph.popupCount() > 0) {
                const dismiss = w.eph.dismissOnOutsidePointer(ev.x, ev.y);
                if (dismiss.dismissed_count > 0 || dismiss.consumed_event) {
                    out.popup_dismissed = dismiss.dismissed_count > 0;
                    out.need = FrameKind.join(out.need, FrameKind.Paint);
                    w.pending = FrameKind.join(w.pending, out.need);
                    return out;
                }
            }
            if (ev.button == Button.Right) {
                w.eph.pointer_x = ev.x;
                w.eph.pointer_y = ev.y;
                if (w.members.has_right_click) {
                    if (sh := pickRightButtonBelow(Msg, &w.routing, &w.latch, &w.authority, &w.members, w.bindings.asSlice(), ev.x, ev.y, w.pointerRoutesLen())) {
                        switch (sh) {
                            .Action rc_pick => {
                                out.secondary_msg = takePickMsg(Msg, w, rc_pick, ActionSlotKind.Secondary);
                                if (out.secondary_msg != null) out.need = FrameKind.join(out.need, FrameKind.Paint);
                            },
                            .Input _ => {},
                        }
                    }
                }
                w.pending = FrameKind.join(w.pending, out.need);
                return out;
            }
            if (ev.button != Button.Left) {
                w.eph.pointer_x = ev.x;
                w.eph.pointer_y = ev.y;
                return out;
            }
            clearPendingFocus(Msg, w);
            const prev_drag = w.eph.drag;
            const prev_x = w.eph.pointer_x;
            const prev_y = w.eph.pointer_y;
            w.eph.pointer_x = ev.x;
            w.eph.pointer_y = ev.y;
            const picked = w.pick(Lane.Control, ev.x, ev.y);
            const id: Id = if (p := picked) Id{ bits: p.target.owner.key } else NO_KEY;
            w.eph.grip = picked;
            w.eph.grip_serial = ev.serial;
            const pressed = w.eph.pressTo(id);
            const was_ptr = w.eph.pointer_focus;
            const focused = focusButton(*w.eph, id);
            w.eph.pointer_focus = !id.isNone();
            const modality = w.eph.pointer_focus != was_ptr;
            out.need = FrameKind.join(out.need, paintIf(pressed || focused || modality));
            let next_grip: DragGrip? = null;
            if (p := picked) {
                if (isFiniteF32(ev.x) && isFiniteF32(ev.y)) {
                    if (rect := w.dragRectFor(id.bits)) {
                        const cand = DragGrip{
                            owner: p.target.owner, window: p.target.window, epoch: p.target.epoch,
                            rect: rect, start_x: ev.x, start_y: ev.y,
                        };
                        if (dragGripLive(&w.authority, &w.members, cand)) next_grip = cand;
                    }
                }
            }
            if (prev := prev_drag) {
                if (dragGripLive(&w.authority, &w.members, prev)) {
                    w.eph.drag = null;
                    const pt = finiteDragPt(prev_x, prev_y, prev.start_x, prev.start_y, prev);
                    out.drag_key = prev.owner.key;
                    out.drag_event = DragEvent.init(DragKind.Cancel, pt[0], pt[1], prev.start_x, prev.start_y, prev.rect);
                    w.pending = FrameKind.join(w.pending, out.need);
                    return out;
                }
            }
            if (ng := next_grip) {
                w.eph.drag = ng;
                out.drag_key = ng.owner.key;
                out.drag_event = DragEvent.init(DragKind.Start, ev.x, ev.y, ev.x, ev.y, ng.rect);
            } else {
                w.eph.drag = null;
            }
        },
        .Up => {
            if (ev.serial != w.eph.grip_serial) return out;
            const prev_x = w.eph.pointer_x;
            const prev_y = w.eph.pointer_y;
            w.eph.pointer_x = ev.x;
            w.eph.pointer_y = ev.y;
            const held = w.eph.grip;
            const active_drag = w.eph.drag;
            w.eph.drag = null;
            const released = w.eph.pressTo(NO_KEY);
            out.need = FrameKind.join(out.need, paintIf(released));
            if (dg := active_drag) {
                if (dragGripLive(&w.authority, &w.members, dg)) {
                    const pt = finiteDragPt(ev.x, ev.y, prev_x, prev_y, dg);
                    out.drag_key = dg.owner.key;
                    out.drag_event = DragEvent.init(DragKind.End, pt[0], pt[1], dg.start_x, dg.start_y, dg.rect);
                }
                w.pending = FrameKind.join(w.pending, out.need);
                return out;
            }
            if (down := held) {
                if (up := w.pick(Lane.Control, ev.x, ev.y)) {
                    if (down.target.eql(up.target)) {
                        if (msg := takePickMsg(Msg, w, up, ActionSlotKind.Primary)) {
                            * = w.eph.pressTo(NO_KEY);
                            out.dispatched_msg = msg;
                            out.need = FrameKind.join(out.need, FrameKind.rebuild(Cause.Msg));
                        }
                    }
                }
            }
        },
        .Cancel => {
            const active_drag = w.eph.drag;
            out.need = FrameKind.join(out.need, releaseStashedCancel(Msg, w));
            if (dg := active_drag) {
                if (dragGripLive(&w.authority, &w.members, dg)) {
                    const pt = finiteDragPt(w.eph.pointer_x, w.eph.pointer_y, dg.start_x, dg.start_y, dg);
                    out.drag_key = dg.owner.key;
                    out.drag_event = DragEvent.init(DragKind.Cancel, pt[0], pt[1], dg.start_x, dg.start_y, dg.rect);
                }
            }
        },
        .Wheel => {
            out.need = FrameKind.join(out.need, onWheel(Msg, w, ev.x, ev.y, ev.dx, ev.dy, ev.phase, ev.momentum_phase, ev.precise));
        },
        .Pan => {
            out.need = FrameKind.join(out.need, onPan(Msg, w, ev.x, ev.y, ev.dy));
        },
        .Key => {
            // Escape dismisses topmost ephemera popup first.
            if (ev.key.kind == KeyKind.Escape && w.eph.popupCount() > 0) {
                const dismiss = w.eph.dismissOnEscape();
                if (dismiss.dismissed_count > 0 || dismiss.consumed_event) {
                    out.popup_dismissed = dismiss.dismissed_count > 0;
                    out.key_handled = true;
                    w.key_handled = true;
                    out.need = FrameKind.join(out.need, FrameKind.Paint);
                    w.pending = FrameKind.join(w.pending, out.need);
                    return out;
                }
            }
            const is_escape = w.escape_keeps_pointer_focus && ev.key.kind == KeyKind.Escape;
            const reveal = !is_escape && w.eph.pointer_focus;
            if (!is_escape) w.eph.pointer_focus = false;
            let handled = false;
            if (hit := boundKeySlot(Msg, w, ev.key, ev.mods)) {
                const blk = w.bindings.atMut(hit.block);
                const idx: usize = hit.msg_slot as usize;
                if (idx < blk.msgs.len) {
                    out.dispatched_msg = blk.msgs.buf[idx];
                    out.need = FrameKind.join(out.need, FrameKind.rebuild(Cause.Msg));
                    handled = true;
                }
            } else if (ev.key.kind == KeyKind.Tab && !ev.mods.cmd && !ev.mods.ctrl && !ev.mods.opt) {
                clearPendingFocus(Msg, w);
                const target = tabFocus(Msg, w, ev.mods.shift);
                if (focusButton(*w.eph, target)) {
                    out.need = FrameKind.join(out.need, FrameKind.Paint);
                    handled = true;
                }
            } else if ((ev.key.kind == KeyKind.Enter || ev.key.kind == KeyKind.Space)
                && !ev.mods.cmd && !ev.mods.ctrl && !ev.mods.opt && !ev.mods.shift) {
                if (p := w.control(w.eph.focus)) {
                    if (msg := takePickMsg(Msg, w, p, ActionSlotKind.Primary)) {
                        * = w.eph.pressTo(NO_KEY);
                        out.dispatched_msg = msg;
                        out.need = FrameKind.join(out.need, FrameKind.rebuild(Cause.Msg));
                        handled = true;
                    }
                }
            } else if (ev.key.kind == KeyKind.Escape) {
                if (w.eph.selection != null) {
                    w.eph.selection = null;
                    out.need = FrameKind.join(out.need, FrameKind.Paint);
                    handled = true;
                }
            } else {
                const ek = editKey(ev.key, ev.mods);
                if (ek.kind != EditKeyKind.Pass && !w.eph.focus.isNone()) {
                    out.need = FrameKind.join(out.need, FrameKind.Paint);
                    handled = true;
                }
            }
            w.key_handled = handled;
            out.key_handled = handled;
            out.need = FrameKind.join(out.need, paintIf(reveal));
        },
        .Preedit => {
            if (!w.eph.focus.isNone()) {
                const changed = w.eph.setPreedit(w.eph.focus, ev.text, ev.cursor_start, ev.cursor_end)?;
                out.ime_updated = changed;
                out.need = FrameKind.join(out.need, paintIf(changed));
            }
        },
        .Commit => {
            if (!w.eph.focus.isNone()) {
                const res = w.eph.takeCommitPreedit(w.eph.focus);
                out.ime_committed = res.had_active || ev.text.len > 0;
                if (out.ime_committed) out.need = FrameKind.join(out.need, FrameKind.Paint);
            }
        },
        .Focus => {
            if (ev.id.isNone()) {
                clearPendingFocus(Msg, w);
                out.need = FrameKind.join(out.need, paintIf(focusButton(*w.eph, NO_KEY)));
            } else if (pick := w.control(ev.id)) {
                clearPendingFocus(Msg, w);
                const moved = focusButton(*w.eph, ev.id);
                w.eph.focus_owner = pick.target.owner;
                out.need = FrameKind.join(out.need, paintIf(moved));
            }
        },
        .Activate => {
            if (p := w.control(ev.id)) {
                if (msg := takePickMsg(Msg, w, p, ActionSlotKind.Primary)) {
                    * = w.eph.pressTo(NO_KEY);
                    out.dispatched_msg = msg;
                    out.need = FrameKind.join(out.need, FrameKind.rebuild(Cause.Msg));
                }
            }
        },
        .Voice => {
            out.need = FrameKind.join(out.need, paintIf(w.eph.voiceTo(ev.id)));
        },
        .Resize => {
            w.slab.viewport_w = nonnegF32(ev.width);
            w.slab.viewport_h = nonnegF32(ev.height);
            const r_need = if (w.live_memo_state.reads_viewport)
                FrameKind.rebuild(Cause.Viewport)
            else
                FrameKind.Relayout;
            out.need = FrameKind.join(out.need, r_need);
        },
        .Tick => {
            w.now_ns = ev.now_ns;
            * = w.clock.advance(ev.now_ns);
            let due_count: usize = 0;
            let i: usize = 0;
            while (i < w.later.len) : (i += 1) {
                if (w.later.buf[i].due_ns <= ev.now_ns) due_count += 1;
            }
            out.timers_due = due_count;
            if (due_count == 0) {
                out.need = FrameKind.join(out.need, inputTickNeed(Msg, w));
            } else {
                out.need = FrameKind.join(out.need, FrameKind.rebuild(Cause.Msg));
            }
        },
    }

    w.host_clip = HostClip.Local;
    w.pending = FrameKind.join(w.pending, out.need);
    return out;
}
