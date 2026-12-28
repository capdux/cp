// Origin: Ported from _ref/blood/pkg/ui/step.blood and _ref/blood/pkg/ui/step_host.blood (MIT, anomalyco/blood, commit 302a713fa5f2)
// Phase 4 Present, Route Latch Publish, Post-Present Hover/Leave/Focus Reconciliation, Motion
// Sweep, Unified 4-Phase `stepFrame` Pipeline (`build -> layout -> motion -> encode -> a11y
// diff -> route -> present plan`), `stepHostFrame`/`stepHostDeferred`/`stepOutlineFrame`,
// Multi-Turn Update Pump, and High-Level `RuntimeSession<Msg>`. 100% Pure Safe CP Strict-RAII.

import std from "std";
import { ManagedVec, OwnedBytes, RaiiColError } from "cap:col";
import { Id, NO_KEY, Rect, ThemeKind } from "../gpu/abi.cp";
import { Cause, FrameKind, FramePhase } from "../slab/slab.cp";
import { TaffyLayoutBridge, TextMeasurer } from "../slab/layout.cp";
import { InputFlag, InputMask } from "../view/events.cp";
import { View } from "../view/builder.cp";
import { inputOwnerWants } from "../routing/authority.cp";
import { A11yNode } from "../a11yTree.cp";
import { Cmds, Effect, LiveBox } from "./helpers.cp";
import { Menu, MenuDecodeError, MenuNavOutcome, MenuOpenSpec } from "./menu.cp";
import {
    HostClip, Scene, StepCtx, syncViewDeclInto,
} from "./stepCore.cp";
import {
    FocusTiming, HostStepContext, LayoutMode, LayoutOutcome, MAX_MEASURE_RETRY_PASSES,
    beginDraft, finishRefreshLive, runLayoutPhase, stepAbortDraw, stepBegin, stepEndDraw,
} from "./stepLayout.cp";
import {
    EncodeScratch, HeadlessStepBackend, PaintPhaseOutcome, PresentPlan, encodeFrameToScratch,
    runPaintPhase,
} from "./stepPaint.cp";
import {
    InputStepOutcome, RuntimeInput, RuntimeInputKind, dispatchEnqueue, dispatchPrepare,
    popDueTimer, popNextSend, runEffect, stepInputEvent,
} from "./stepInput.cp";

// ============================================================================
// Phase 4 Present & Post-Frame Reconciliation (`stepFinishPost`)
// ============================================================================

/// Options controlling one 4-phase frame step (`stepFrame`).
pub struct StepOptions {
    layout_mode: LayoutMode = LayoutMode.SlabWithMemo,
    projects_paint: bool = true,
    defer_encode: bool = false,
    encode_gpu: bool = true,

    static fn standard(): StepOptions { return StepOptions{}; }

    static fn deferred(): StepOptions {
        return StepOptions{ defer_encode: true, encode_gpu: false };
    }

    static fn headlessNoGpu(): StepOptions {
        return StepOptions{ encode_gpu: false, projects_paint: true };
    }
}

/// Runs Phase 4 (`Present` + latch publish + post-present hover/leave/focus reconciliation +
/// motion sweep + `PresentPlan` assembly) after Phase 3 (`runPaintPhase`).
pub fn finishPresentPhase(
    comptime Msg: type,
    w: *Scene<Msg>,
    kind: FrameKind,
    ctx: StepCtx,
    layout_out: LayoutOutcome,
    paint_out: PaintPhaseOutcome,
    backend: *HeadlessStepBackend,
): PresentPlan ! RaiiColError {
    if (ctx.didFullscreen()) {
        backend.onFullscreen();
    }

    if (paint_out.ran) {
        w.eph.cancel_ime = false;
        if (w.auto_confirm) {
            const prev_stamp = w.latch.visible.stamp;
            w.routing.publish(*w.latch);
            const drag_leave_target = w.drag_cleared_leave_target;
            w.drag_cleared_leave_target = null;
            const stamp_changed = !w.latch.visible.stamp.eql(prev_stamp);
            let drag_leave_matches = false;
            if (dt := drag_leave_target) {
                if (ih := w.eph.input_hover) {
                    if (ih.eql(dt)) drag_leave_matches = true;
                }
            }
            if ((w.eph.pointer.isHovers() && stamp_changed)
                || (w.eph.drag == null && drag_leave_matches && !w.eph.pointer.isTouches())) {
                w.refreshPendingInputLeave();
            }
            w.refreshInputFocusedRect(stamp_changed && !w.staged);
            if (!paint_out.fast_hover && !w.eph.hover.isNone() && stamp_changed && w.control(w.eph.hover) == null) {
                if (w.eph.hoverTo(NO_KEY)) {
                    const was_idle = switch (w.pending) { .Idle => true, else => false };
                    w.pending = FrameKind.join(w.pending, FrameKind.Paint);
                    if (was_idle) w.hover_only_paint = true;
                    w.noteHoverChanged();
                }
            }
        } else {
            w.drag_cleared_leave_target = null;
        }

        if (pl := w.input_pending_leave) {
            if (!w.eph.tracksInput(pl)
                || !inputOwnerWants(&w.authority, &w.members, pl, InputMask.of(InputFlag.Leave))) {
                w.refreshPendingInputLeave();
            }
        }

        w.slab.recordPhase(FramePhase.Present)?;
        w.motion.sweep(w.now_ns);
        w.shown_ns = w.now_ns;
    }

    w.frames = w.frames + 1;
    w.last_step_frames = w.frames;
    w.telemetry.steps += 1;
    switch (kind) {
        .Idle => { w.telemetry.idles += 1; },
        .Paint => { w.telemetry.paints += 1; },
        .Relayout => { w.telemetry.relayouts += 1; },
        .Rebuild _ => { w.telemetry.rebuilds += 1; },
    }

    const live_n = w.slab.shown.liveRowLen();
    const total_shown = w.slab.shown.id.len;
    const ghost_n: usize = if (total_shown > live_n) (total_shown - live_n) else 0;
    * = w.budget.noteFrame(w.slab.decl.len(), w.motion.items.len, w.sidecars, false);

    const plan = PresentPlan{
        kind: kind,
        frame_seq: w.frames,
        shown_ns: w.shown_ns,
        painted: paint_out.ran,
        layout_ran: layout_out.ran,
        reused_memo_layout: layout_out.reused_memo_regions,
        hover_fast_hit: paint_out.fast_hover,
        surfaces_dirty: w.surfaces_dirty,
        encoded_gpu: paint_out.encoded_gpu,
        live_nodes: live_n,
        ghost_nodes: ghost_n,
        hit_count: paint_out.hit_count,
        quad_count: paint_out.quad_count,
        run_count: paint_out.run_count,
        clip_count: paint_out.clip_count,
        stroke_count: paint_out.stroke_count,
        tri_count: paint_out.tri_count,
        card_count: w.slab.shown.card_len as usize,
        a11y_changed: paint_out.a11y_changed,
        a11y_node_count: w.a11y.curr.nodes.len,
        a11y_update_size: paint_out.a11y_update_size,
        did_fullscreen: ctx.didFullscreen(),
        wants_frame_now: w.wantsFrameNow(),
        wants_frame: w.wantsFrame(),
        next_deadline_ns: w.nextDeadlineNs(),
        frame_rate: w.frame_rate_hint,
        should_quit: w.quit,
        phases_ran: w.slab.ran.len as u8,
    };

    if (paint_out.ran) {
        backend.onPresent(plan)?;
    }
    return plan;
}

// ============================================================================
// Unified 4-Phase Frame Step Orchestrators (`stepFrame`, `stepFrameWithView`,
// `stepHostFrame`, `stepHostDeferred`, `stepOutlineFrame`)
// ============================================================================

/// Complete 4-phase frame step pipeline:
/// `stepBegin` -> optional `draw_fn(app, w)` + `stepEndDraw` -> `runLayoutPhase` (Phase 2) ->
/// `runPaintPhase` (Phase 3: commit + project + route prepare + a11y diff + optional GPU encode)
/// -> `finishPresentPhase` (Phase 4: latch publish + post-frame reconcile + motion sweep + PresentPlan).
pub fn stepFrame(
    comptime App: type,
    comptime Msg: type,
    w: *Scene<Msg>,
    app: &App,
    draw_fn: fn (&App, *Scene<Msg>) void ! RaiiColError,
    measurer: &TextMeasurer,
    opts: StepOptions,
    scratch: *EncodeScratch,
    backend: *HeadlessStepBackend,
): PresentPlan ! RaiiColError {
    const ctx = stepBegin(Msg, w)?;
    if (ctx.needsDraw()) {
        let drawn = false;
        defer if (!drawn) stepAbortDraw(Msg, w, ctx.kind);
        draw_fn(app, w)?;
        drawn = true;
        stepEndDraw(Msg, w, ctx.kind)?;
    }
    const layout_out = runLayoutPhase(Msg, w, ctx.kind, measurer, opts.layout_mode)?;
    const is_build = switch (ctx.kind) { .Rebuild _ => true, else => false };
    const encode_enabled = opts.encode_gpu && !opts.defer_encode;
    const paint_out = runPaintPhase(
        Msg,
        w,
        ctx.kind,
        ctx,
        is_build,
        layout_out.ran,
        false,
        opts.projects_paint,
        !encode_enabled,
        scratch,
    )?;
    return finishPresentPhase(Msg, w, ctx.kind, ctx, layout_out, paint_out, backend)?;
}

/// 4-phase frame step using `view/builder.cp`'s `View<Msg>` directly:
/// invokes `draw_view_fn(app, *view)` when a Rebuild is needed, bridges `view.decl` + `view.msgs`
/// + `view.fields` into `Scene<Msg>`, and executes Layout -> Paint/Encode -> A11y Diff -> Present.
pub fn stepFrameWithView(
    comptime App: type,
    comptime Msg: type,
    w: *Scene<Msg>,
    app: &App,
    view: *View<Msg>,
    draw_view_fn: fn (&App, *View<Msg>) void ! RaiiColError,
    measurer: &TextMeasurer,
    opts: StepOptions,
    scratch: *EncodeScratch,
    backend: *HeadlessStepBackend,
): PresentPlan ! RaiiColError {
    const ctx = stepBegin(Msg, w)?;
    if (ctx.needsDraw()) {
        let drawn = false;
        defer if (!drawn) stepAbortDraw(Msg, w, ctx.kind);
        view.window = w.routing.window;
        view.vw = w.slab.viewport_w;
        view.vh = w.slab.viewport_h;
        view.now_ns = w.now_ns;
        view.beginWithHover(w.eph.hover)?;
        draw_view_fn(app, view)?;
        syncViewDeclInto(&view.decl, *w.slab.decl, *w.live_meta)?;
        w.live_msgs.clearRetainingCapacity();
        if (view.msgs.len > 0) w.live_msgs.appendSlice(view.msgs.asSlice())?;
        w.live_fields.clearRetainingCapacity();
        if (view.fields.len > 0) w.live_fields.appendSlice(view.fields.asSlice())?;
        w.live_field_stops.clearRetainingCapacity();
        if (view.field_stops.len > 0) w.live_field_stops.appendSlice(view.field_stops.asSlice())?;
        w.live_memo_state.reads_viewport = view.reads_viewport;
        w.live_memo_state.reads_hover = view.reads_hover;
        w.live_memo_state.hovered = view.hovered;
        w.live_memo_state.edit_gen = view.edit_gen;
        drawn = true;
        stepEndDraw(Msg, w, ctx.kind)?;
    }
    const layout_out = runLayoutPhase(Msg, w, ctx.kind, measurer, opts.layout_mode)?;
    const is_build = switch (ctx.kind) { .Rebuild _ => true, else => false };
    const encode_enabled = opts.encode_gpu && !opts.defer_encode;
    const paint_out = runPaintPhase(
        Msg,
        w,
        ctx.kind,
        ctx,
        is_build,
        layout_out.ran,
        false,
        opts.projects_paint,
        !encode_enabled,
        scratch,
    )?;
    return finishPresentPhase(Msg, w, ctx.kind, ctx, layout_out, paint_out, backend)?;
}

/// Host-measured frame step with up to `MAX_MEASURE_RETRY_PASSES` draw retries
/// (ported from `_ref/blood/pkg/ui/step_host.blood:Scene.step_host_with`).
pub fn stepHostFrame(
    comptime App: type,
    comptime Msg: type,
    w: *Scene<Msg>,
    app: &App,
    host_ctx: *HostStepContext,
    draw_fn: fn (&App, *Scene<Msg>) void ! RaiiColError,
    measurer: &TextMeasurer,
    opts: StepOptions,
    scratch: *EncodeScratch,
    backend: *HeadlessStepBackend,
): PresentPlan ! RaiiColError {
    host_ctx.prepareHostMeasure(Msg, w);
    const ctx = stepBegin(Msg, w)?;
    if (ctx.needsDraw()) {
        let drawn = false;
        let pass: u8 = 0;
        defer if (!drawn) stepAbortDraw(Msg, w, ctx.kind);
        while (true) {
            draw_fn(app, w)?;
            if (!host_ctx.shouldRetryMeasurePass(Msg, w, pass)) break;
            pass += 1;
        }
        drawn = true;
        stepEndDraw(Msg, w, ctx.kind)?;
    }
    const layout_out = runLayoutPhase(Msg, w, ctx.kind, measurer, opts.layout_mode)?;
    const is_build = switch (ctx.kind) { .Rebuild _ => true, else => false };
    const defer_enc = opts.defer_encode || host_ctx.defer_encode;
    const paint_out = runPaintPhase(
        Msg,
        w,
        ctx.kind,
        ctx,
        is_build,
        layout_out.ran,
        false,
        opts.projects_paint,
        defer_enc || !opts.encode_gpu,
        scratch,
    )?;
    return finishPresentPhase(Msg, w, ctx.kind, ctx, layout_out, paint_out, backend)?;
}

/// Deferred-encode twin of `stepHostFrame` (1:1 port of `step_host.blood:step_host_deferred`),
/// always restoring `host_ctx.defer_encode` on return so callers can inspect layout or patch
/// `Shown` before explicitly calling `encodeFrameToScratch`.
pub fn stepHostDeferred(
    comptime App: type,
    comptime Msg: type,
    w: *Scene<Msg>,
    app: &App,
    host_ctx: *HostStepContext,
    draw_fn: fn (&App, *Scene<Msg>) void ! RaiiColError,
    measurer: &TextMeasurer,
    opts: StepOptions,
    scratch: *EncodeScratch,
    backend: *HeadlessStepBackend,
): PresentPlan ! RaiiColError {
    const prev = host_ctx.swapDeferEncode(true);
    defer * = host_ctx.swapDeferEncode(prev);
    return stepHostFrame(App, Msg, w, app, host_ctx, draw_fn, measurer, opts, scratch, backend)?;
}

/// Deterministic `OutlineText` frame step reusing memoized subtree layouts without host probes
/// (1:1 port of `step_host.blood:Scene.step_outline_with`).
pub fn stepOutlineFrame(
    comptime App: type,
    comptime Msg: type,
    w: *Scene<Msg>,
    app: &App,
    draw_fn: fn (&App, *Scene<Msg>) void ! RaiiColError,
    measurer: &TextMeasurer,
    opts: StepOptions,
    scratch: *EncodeScratch,
    backend: *HeadlessStepBackend,
): PresentPlan ! RaiiColError {
    let host_ctx = HostStepContext.headless();
    host_ctx.prepareHeadlessMeasure(Msg, w);
    return stepFrame(App, Msg, w, app, draw_fn, measurer, opts, scratch, backend)?;
}

// ============================================================================
// Multi-Turn Update & Timer Dispatch Pump (`pumpMessage`, `pumpDueTimers`, `pumpInput`)
// ============================================================================

/// Summary of one full update turn (including chained `Cmds.send` messages and effects).
pub struct UpdatePumpSummary {
    messages_handled: usize = 0,
    drafts_refreshed: usize = 0,
    timers_scheduled: usize = 0,
    quit_requested: bool = false,
}

/// Delivers `initial_msg` to `on_fn(app, msg, *cmds)`, drains chained `Cmds.send` effects
/// depth-first and executes non-`Send` effects (`After`, `Focus`, `Animate`, `Quit`,
/// `Fullscreen`, `Authority`), staging a fresh draft declaration when `refresh_draw_fn` is run.
pub fn pumpMessage(
    comptime App: type,
    comptime Msg: type,
    w: *Scene<Msg>,
    app: *App,
    initial_msg: Msg,
    on_fn: fn (*App, Msg, *Cmds<Msg>) void ! RaiiColError,
    refresh_draw_fn: (fn (&App, *Scene<Msg>) void ! RaiiColError)?,
): UpdatePumpSummary ! RaiiColError {
    const floor = w.cmd_pending.len;
    const timers_before = w.later.len;
    let summary = UpdatePumpSummary{};
    let cur_msg: Msg? = initial_msg;

    while (m := cur_msg) {
        let sink = dispatchPrepare(Msg, w);
        on_fn(app, m, *sink)?;
        summary.messages_handled += 1;
        dispatchEnqueue(Msg, w, move sink)?;

        // Coalesce consecutive `Send` effects before refreshing draft (matching Blood `dispatch_next_pump`).
        if (w.cmd_pending.len > floor && w.cmd_pending.buf[w.cmd_pending.len - 1].isSend()) {
            if (eff := w.cmd_pending.pop()) {
                cur_msg = eff.msg;
                continue;
            }
        }

        // Refresh draft declaration if caller supplied a draft-draw callback.
        if (draw_draft := refresh_draw_fn) {
            beginDraft(Msg, w)?;
            w.swapDrawTarget();
            draw_draft(app, w)?;
            w.swapDrawTarget();
            finishRefreshLive(Msg, w)?;
            summary.drafts_refreshed += 1;
        }

        // Execute non-`Send` effects up to the next `Send` (if any).
        cur_msg = popNextSend(Msg, w, floor, if (refresh_draw_fn != null) FocusTiming.AfterDraw else FocusTiming.BeforeDraw)?;
    }

    if (w.later.len > timers_before) summary.timers_scheduled = w.later.len - timers_before;
    summary.quit_requested = w.quit;
    return summary;
}

/// Fires all `Cmds.after` timers due at or before `now_ns` in FIFO order through `pumpMessage`.
pub fn pumpDueTimers(
    comptime App: type,
    comptime Msg: type,
    w: *Scene<Msg>,
    app: *App,
    now_ns: u64,
    on_fn: fn (*App, Msg, *Cmds<Msg>) void ! RaiiColError,
    refresh_draw_fn: (fn (&App, *Scene<Msg>) void ! RaiiColError)?,
): UpdatePumpSummary ! RaiiColError {
    let total = UpdatePumpSummary{};
    let idx: usize = 0;
    let rem = w.later.len;
    while (msg := popDueTimer(Msg, w, now_ns, *idx, *rem)) {
        const sub = pumpMessage(App, Msg, w, app, msg, on_fn, refresh_draw_fn)?;
        total.messages_handled += sub.messages_handled;
        total.drafts_refreshed += sub.drafts_refreshed;
        total.timers_scheduled += sub.timers_scheduled;
        if (sub.quit_requested) total.quit_requested = true;
    }
    return total;
}

/// Routes a `RuntimeInput`, fires any dispatched primary/secondary message or due tick timers
/// through `on_fn`, and returns both the input outcome and update summary.
pub struct InputPumpResult<Msg> {
    input: InputStepOutcome<Msg> = InputStepOutcome<Msg>{},
    updates: UpdatePumpSummary = UpdatePumpSummary{},
}

pub fn pumpInput(
    comptime App: type,
    comptime Msg: type,
    w: *Scene<Msg>,
    app: *App,
    ev: RuntimeInput,
    on_fn: fn (*App, Msg, *Cmds<Msg>) void ! RaiiColError,
    refresh_draw_fn: (fn (&App, *Scene<Msg>) void ! RaiiColError)?,
): InputPumpResult<Msg> ! RaiiColError {
    const inp = stepInputEvent(Msg, w, ev)?;
    let updates = UpdatePumpSummary{};
    if (msg := inp.dispatched_msg) {
        updates = pumpMessage(App, Msg, w, app, msg, on_fn, refresh_draw_fn)?;
    } else if (smsg := inp.secondary_msg) {
        updates = pumpMessage(App, Msg, w, app, smsg, on_fn, refresh_draw_fn)?;
    } else if (ev.kind == RuntimeInputKind.Tick && inp.timers_due > 0) {
        updates = pumpDueTimers(App, Msg, w, app, ev.now_ns, on_fn, refresh_draw_fn)?;
    }
    return InputPumpResult<Msg>{ input: inp, updates: updates };
}

// ============================================================================
// High-Level `RuntimeSession<Msg>` Driver (Scene + EncodeScratch + Backend + A11y Pack)
// ============================================================================

/// Packaged A11y tree update snapshot exported after a frame step.
pub struct PackedA11ySnapshot {
    nodes: ManagedVec<A11yNode>,
    removed: ManagedVec<u64>,
    bytes: OwnedBytes,
    focus: Id? = null,

    static fn init(alloc: std.mem.Allocator): PackedA11ySnapshot {
        return PackedA11ySnapshot{
            nodes: ManagedVec<A11yNode>.init(alloc),
            removed: ManagedVec<u64>.init(alloc),
            bytes: OwnedBytes.init(alloc),
            focus: null,
        };
    }

    fn nodeCount(): usize { return _.nodes.len; }
    fn removedCount(): usize { return _.removed.len; }

    fn deinit(*_) { _.~init(); }
    ~init() {
        _.nodes.~init();
        _.removed.~init();
        _.bytes.~init();
    }
}

/// Complete high-level runtime session owning `Scene<Msg>`, `EncodeScratch`, `HeadlessStepBackend`,
/// `HostStepContext`, `TextMeasurer`, and reusable wire scratch for context menus.
pub struct RuntimeSession<Msg> {
    scene: Scene<Msg>,
    scratch: EncodeScratch,
    backend: HeadlessStepBackend,
    host_ctx: HostStepContext = HostStepContext.headless(),
    measurer: TextMeasurer = TextMeasurer.outlineDefault(),
    menu_wire_scratch: OwnedBytes,
    opts: StepOptions = StepOptions.standard(),

    static fn open(alloc: std.mem.Allocator, cap: usize, vw: f32, vh: f32, theme: ThemeKind): RuntimeSession<Msg> ! RaiiColError {
        let scene = Scene<Msg>.open(alloc, cap, vw, vh)?;
        let ok_sc = false;
        defer if (!ok_sc) scene.~init();
        let scratch = EncodeScratch.init(alloc, theme)?;
        let ok_enc = false;
        defer if (!ok_enc) scratch.~init();
        ok_sc = true;
        ok_enc = true;
        return RuntimeSession<Msg>{
            scene: move scene,
            scratch: move scratch,
            backend: HeadlessStepBackend.init(alloc, true),
            host_ctx: HostStepContext.headless(),
            measurer: TextMeasurer.outlineDefault(),
            menu_wire_scratch: OwnedBytes.init(alloc),
            opts: StepOptions.standard(),
        };
    }

    /// Runs one complete 4-phase frame step (`build -> layout -> motion/encode -> a11y -> present`).
    fn step(
        *_,
        comptime App: type,
        app: &App,
        draw_fn: fn (&App, *Scene<Msg>) void ! RaiiColError,
    ): PresentPlan ! RaiiColError {
        return stepFrame(
            App, Msg, *_.scene, app, draw_fn, &_.measurer, _.opts,
            *_.scratch, *_.backend,
        )?;
    }

    /// Runs a host-measured deferred-encode frame step; caller later invokes `encodeNow()`.
    fn stepDeferred(
        *_,
        comptime App: type,
        app: &App,
        draw_fn: fn (&App, *Scene<Msg>) void ! RaiiColError,
    ): PresentPlan ! RaiiColError {
        return stepHostDeferred(
            App, Msg, *_.scene, app, *_.host_ctx, draw_fn, &_.measurer, _.opts,
            *_.scratch, *_.backend,
        )?;
    }

    /// Explicitly runs GPU encoding after a deferred step (or after patching `LiveBoxTable`).
    fn encodeNow(*_): usize ! RaiiColError {
        const applied = encodeFrameToScratch(&_.scene.slab.decl, &_.scene.slab.shown, &_.scene.live_boxes, *_.scratch)?;
        _.scene.telemetry.encode_calls += 1;
        return applied;
    }

    /// Opens a context menu on this session's `Scene` from a declarative `Menu<Msg>`.
    fn openContextMenu(*_, menu: &Menu<Msg>, spec: MenuOpenSpec): bool ! MenuDecodeError {
        const opened = _.scene.context_menu.openFromMenu(Msg, menu, spec, *_.menu_wire_scratch)?;
        if (opened) {
            * = _.scene.context_menu.syncPopupLayer(*_.scene.eph);
            _.scene.pending = FrameKind.join(_.scene.pending, FrameKind.Paint);
        }
        return opened;
    }

    /// Packs the latest incremental accessibility update into `out`.
    fn packA11yUpdate(*_, out: *PackedA11ySnapshot): void ! RaiiColError {
        out.focus = _.scene.a11y.packUpdate(*out.nodes, *out.removed, *out.bytes)?;
    }

    /// Packs the full current accessibility tree into `out`.
    fn packA11yFull(*_, out: *PackedA11ySnapshot): void ! RaiiColError {
        out.focus = _.scene.a11y.packFull(*out.nodes, *out.removed, *out.bytes)?;
    }

    /// Updates a `LiveBox` slot for paint-only background overrides.
    fn setLiveBox(*_, slot: u32, box_val: LiveBox): void ! RaiiColError {
        _.scene.live_boxes.set(slot, box_val)?;
        _.scene.pending = FrameKind.join(_.scene.pending, FrameKind.Paint);
    }

    fn deinit(*_) { _.~init(); }
    ~init() {
        _.scene.~init();
        _.scratch.~init();
        _.backend.~init();
        _.menu_wire_scratch.~init();
    }
}
