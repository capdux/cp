// Origin: Ported from _ref/blood/pkg/ui/window/run.blood (MIT, anomalyco/blood, commit 302a713fa5f2)
// Ergonomic `WindowShell` presentation helpers (`presentWindow`, `presentWindowOffscreen`),
// deterministic `WakeupScheduler` (`every` / `at` / `frame` wakeups), and sans-I/O desktop event
// loop driver (`WindowRunner`, `runSimple`). Pure Safe CP Strict-RAII.

import std from "std";
import { ManagedVec, RaiiColError } from "cap:col";
import { HostEvent, Id, NO_KEY, ThemeKind } from "../gpu/abi.cp";
import { PRESENT_SYNC_TX, SurfaceMode } from "../host/fakeShell.cp";
import { FrameKind } from "../slab/slab.cp";
import {
    EV_COMMIT, EV_PREEDIT, EV_QUIT, EV_RESIZE, EV_TICK, RouteDriver, WindowInputTransition,
} from "./coreEvents.cp";
import { WindowShell } from "./shell.cp";

// ============================================================================
// Ergonomic Window Presentation Helpers (`run.blood`)
// ============================================================================

/// Submits `sh`'s encoded frame with automatic `PRESENT_SYNC_TX` lockstep whenever any native
/// `SurfacePlacement` appeared, disappeared, or moved > `SURFACE_DELTA_EPS` (`0.001` pt).
pub fn presentWithAnim(
    sh: *WindowShell,
    host: auto,
    text_bytes: []const u8,
    kind: FrameKind,
    active: bool,
    animating: bool,
    surfaces_changed: bool,
): u64 ! RaiiColError {
    const sync = (!kind.eql(FrameKind.Idle) && surfaces_changed)
        || (sh.core.pending_onscreen.pending && sh.core.pending_onscreen.sync_surfaces);
    const flags: u64 = if (sync) PRESENT_SYNC_TX else 0;
    return sh.flushWithAnim(host, text_bytes, kind, active, animating, flags);
}

/// Submits `sh`'s encoded onscreen frame (`animating == active`).
pub fn presentWindow(
    sh: *WindowShell,
    host: auto,
    text_bytes: []const u8,
    kind: FrameKind,
    active: bool,
    surfaces_changed: bool,
): u64 ! RaiiColError {
    return presentWithAnim(sh, host, text_bytes, kind, active, active, surfaces_changed);
}

/// Submits `sh`'s encoded frame offscreen (`PRESENT_OFFSCREEN`) without acquiring a swapchain
/// drawable or setting `PRESENT_SYNC_TX`, leaving any pending onscreen submission intact.
pub fn presentWindowOffscreen(
    sh: *WindowShell,
    host: auto,
    text_bytes: []const u8,
    kind: FrameKind,
    active: bool,
): u64 ! RaiiColError {
    return sh.flushOffscreen(host, text_bytes, kind, active);
}

// ============================================================================
// Wakeup Scheduler (`every` / `at` / `frame` Wakeups)
// ============================================================================

pub const NS_PER_MS: u64 = 1_000_000;

/// Kind of scheduled wakeup managed by `WakeupScheduler` / `WindowRunner`.
pub enum WakeupKind: u8 {
    /// Recurring periodic timer firing every `interval_ns`.
    Every = 0,
    /// One-shot timer firing at `deadline_ns`.
    At = 1,
    /// Next animation frame wakeup (coalesced; cleared after firing).
    Frame = 2,
}

/// One scheduled wakeup slot inside `WakeupScheduler`.
pub struct WakeupEntry {
    id: u32 = 0,
    kind: WakeupKind = WakeupKind.At,
    interval_ns: u64 = 0,
    next_fire_ns: u64 = 0,
    last_fire_ns: u64 = 0,
    active: bool = false,
    fired_count: u64 = 0,
}

/// Dispatched wakeup payload delivered to the application callback when due.
pub struct WakeupEvent {
    id: u32 = 0,
    kind: WakeupKind = WakeupKind.At,
    now_ns: u64 = 0,
    dt_ns: u64 = 0,
    frame_seq: u64 = 0,
}

/// Zero-leak wakeup scheduler supporting `every` (periodic), `at` (one-shot deadline), and
/// `frame` (next-frame animation tick) wakeups with exact poll-timeout calculation.
pub struct WakeupScheduler {
    entries: ManagedVec<WakeupEntry>,
    next_id: u32 = 1,
    frame_requested: bool = false,
    frame_wakeup_id: u32 = 0,

    static fn init(alloc: std.mem.Allocator): WakeupScheduler {
        return WakeupScheduler{
            entries: ManagedVec<WakeupEntry>.init(alloc),
        };
    }

    /// Schedules a recurring wakeup every `interval_ns` starting from `now_ns + interval_ns`.
    fn scheduleEvery(*_, interval_ns: u64, now_ns: u64): u32 ! RaiiColError {
        const step: u64 = if (interval_ns > 0) interval_ns else NS_PER_MS;
        const id = _.next_id;
        _.next_id += 1;
        _.entries.push(WakeupEntry{
            id: id,
            kind: WakeupKind.Every,
            interval_ns: step,
            next_fire_ns: now_ns +| step,
            last_fire_ns: now_ns,
            active: true,
        })?;
        return id;
    }

    /// Schedules a one-shot wakeup at `deadline_ns`.
    fn scheduleAt(*_, deadline_ns: u64, now_ns: u64): u32 ! RaiiColError {
        const id = _.next_id;
        _.next_id += 1;
        _.entries.push(WakeupEntry{
            id: id,
            kind: WakeupKind.At,
            interval_ns: 0,
            next_fire_ns: deadline_ns,
            last_fire_ns: now_ns,
            active: true,
        })?;
        return id;
    }

    /// Requests a coalesced next-frame animation wakeup; returns the active frame wakeup ID.
    fn requestFrame(*_): u32 {
        if (!_.frame_requested) {
            _.frame_requested = true;
            _.frame_wakeup_id = _.next_id;
            _.next_id += 1;
        }
        return _.frame_wakeup_id;
    }

    /// Cancels a scheduled `every`, `at`, or `frame` wakeup by ID.
    fn cancel(*_, id: u32): bool {
        if (_.frame_requested && _.frame_wakeup_id == id) {
            _.frame_requested = false;
            _.frame_wakeup_id = 0;
            return true;
        }
        let es = _.entries.asMutSlice();
        let i: usize = 0;
        while (i < es.len) : (i += 1) {
            if (es[i].id == id && es[i].active) {
                es[i].active = false;
                return true;
            }
        }
        return false;
    }

    fn cancelAll(*_) {
        _.entries.clearRetainingCapacity();
        _.frame_requested = false;
        _.frame_wakeup_id = 0;
    }

    fn wantsFrame(): bool { return _.frame_requested; }

    fn hasPendingTimers(): bool {
        const es = _.entries.asSlice();
        let i: usize = 0;
        while (i < es.len) : (i += 1) {
            if (es[i].active) return true;
        }
        return false;
    }

    fn activeCount(): usize {
        let count: usize = if (_.frame_requested) 1 else 0;
        const es = _.entries.asSlice();
        let i: usize = 0;
        while (i < es.len) : (i += 1) {
            if (es[i].active) count += 1;
        }
        return count;
    }

    /// Computes the optimal poll timeout in milliseconds given `now_ns`, `max_wait_ms`, and
    /// whether continuous animation frames are requested (`0` when a frame or timer is due now).
    fn nextWaitMs(now_ns: u64, max_wait_ms: u64, animating: bool): u64 {
        if (_.frame_requested || animating) return 0;
        let wait_ms = max_wait_ms;
        const es = _.entries.asSlice();
        let i: usize = 0;
        while (i < es.len) : (i += 1) {
            if (!es[i].active) continue;
            if (es[i].next_fire_ns <= now_ns) return 0;
            const rem_ns = es[i].next_fire_ns - now_ns;
            const rem_ms = (rem_ns + NS_PER_MS - 1) / NS_PER_MS;
            if (rem_ms < wait_ms) wait_ms = rem_ms;
        }
        return wait_ms;
    }

    /// Fires all due `Frame`, `At`, and `Every` wakeups at `now_ns`, appending them into `out`.
    fn collectDue(*_, now_ns: u64, frame_seq: u64, out: *ManagedVec<WakeupEvent>): usize ! RaiiColError {
        const start = out.len;
        if (_.frame_requested) {
            const fid = _.frame_wakeup_id;
            _.frame_requested = false;
            _.frame_wakeup_id = 0;
            out.push(WakeupEvent{
                id: fid,
                kind: WakeupKind.Frame,
                now_ns: now_ns,
                dt_ns: 0,
                frame_seq: frame_seq,
            })?;
        }
        let es = _.entries.asMutSlice();
        let i: usize = 0;
        while (i < es.len) : (i += 1) {
            if (!es[i].active) continue;
            if (now_ns < es[i].next_fire_ns) continue;
            const dt = if (now_ns >= es[i].last_fire_ns) (now_ns - es[i].last_fire_ns) else 0;
            es[i].last_fire_ns = now_ns;
            es[i].fired_count += 1;
            out.push(WakeupEvent{
                id: es[i].id,
                kind: es[i].kind,
                now_ns: now_ns,
                dt_ns: dt,
                frame_seq: frame_seq,
            })?;
            if (es[i].kind == WakeupKind.At) {
                es[i].active = false;
            } else if (es[i].kind == WakeupKind.Every) {
                const step = if (es[i].interval_ns > 0) es[i].interval_ns else NS_PER_MS;
                let next_t = es[i].next_fire_ns +| step;
                if (next_t <= now_ns) next_t = now_ns +| step;
                es[i].next_fire_ns = next_t;
            }
        }
        return out.len - start;
    }

    fn deinit(*_) { _.entries.deinit(); }
    ~init() { _.deinit(); }
}

// ============================================================================
// Desktop Event Loop Driver (`RunStage`, `RunStats`, `WindowRunner`)
// ============================================================================

pub enum RunStage: u8 {
    Done = 0,
    StepDraw = 1,
    RouteEvent = 2,
    WakeupDispatch = 3,
}

/// Telemetry counters recorded by `WindowRunner` across a session.
pub struct RunStats {
    iterations: u64 = 0,
    frames_presented: u64 = 0,
    events_routed: u64 = 0,
    wakeups_fired: u64 = 0,
    resizes_handled: u64 = 0,
    idle_polls: u64 = 0,
    exit_code: u8 = 0,
}

/// Frame step outcome returned by the application's draw hook inside `WindowRunner`.
pub struct RunnerDrawOutcome {
    kind: FrameKind = FrameKind.Idle,
    animating: bool = false,
    surfaces_changed: bool = false,
}

/// Standard desktop event loop (`step -> present -> compute wakeup wait -> poll -> route -> wakeups`)
/// ported from `RunDriver` / `Window.run_with` / `ui.run` in `window/run.blood`.
pub struct WindowRunner {
    ev_buf: [32]HostEvent = [HostEvent{ kind: 0, mods: 0, a: 0, b: 0, t_ns: 0 }; 32],
    ime_buf: [512]u8 = [0; 512],
    route: RouteDriver = RouteDriver{},
    scheduler: WakeupScheduler,
    due_wakeups: ManagedVec<WakeupEvent>,
    stage: RunStage = RunStage.Done,
    now_ns: u64 = 0,
    frame_seq: u64 = 0,
    default_wait_ms: u64 = 16,
    step_clock_ns: u64 = 16_000_000,
    max_iterations: u64 = 0,
    quit: bool = false,
    mac_platform: bool = false,
    stats: RunStats = RunStats{},

    static fn init(alloc: std.mem.Allocator, wait_ms: u64): WindowRunner {
        return WindowRunner{
            scheduler: WakeupScheduler.init(alloc),
            due_wakeups: ManagedVec<WakeupEvent>.init(alloc),
            default_wait_ms: wait_ms,
        };
    }

    fn every(*_, interval_ns: u64): u32 ! RaiiColError { return _.scheduler.scheduleEvery(interval_ns, _.now_ns); }
    fn at(*_, deadline_ns: u64): u32 ! RaiiColError { return _.scheduler.scheduleAt(deadline_ns, _.now_ns); }
    fn frame(*_): u32 { return _.scheduler.requestFrame(); }
    fn cancelWakeup(*_, id: u32): bool { return _.scheduler.cancel(id); }
    fn requestQuit(*_) { _.quit = true; }
    fn advanceClock(*_, delta_ns: u64) { _.now_ns +%= delta_ns; }

    /// Runs one deterministic iteration of the desktop event loop:
    /// 1. Invokes `on_draw` and presents if non-idle, pending submit, or display-link disarm needed.
    /// 2. Computes exact poll timeout from `WakeupScheduler` (`every`/`at`/`frame`).
    /// 3. Polls up to 32 `HostEvent`s from `host` and routes each through `WindowCore` + `on_event`.
    /// 4. Dispatches all due `WakeupEvent`s through `on_wakeup`.
    /// Returns `true` to keep running, or `false` on quit / closed window / iteration cap.
    fn stepOnce(
        *_,
        sh: *WindowShell,
        host: auto,
        state: auto,
        on_draw: auto,
        on_event: auto,
        on_wakeup: auto,
    ): bool ! RaiiColError {
        if (!sh.isOpen() || _.quit) {
            _.stage = RunStage.Done;
            return false;
        }
        _.stats.iterations += 1;

        // Phase 1: Draw & Present
        _.stage = RunStage.StepDraw;
        const outcome: RunnerDrawOutcome = on_draw(state, sh, _.now_ns);
        const active = outcome.animating || _.scheduler.wantsFrame() || _.scheduler.hasPendingTimers();
        if (!outcome.kind.eql(FrameKind.Idle) || sh.hasPendingSubmit() || sh.needsActiveDisarm(active)) {
            * = presentWithAnim(sh, host, "", outcome.kind, active, outcome.animating, outcome.surfaces_changed)?;
            _.stats.frames_presented += 1;
            _.frame_seq += 1;
        }
        if (_.quit || !sh.isOpen()) {
            _.stage = RunStage.Done;
            return false;
        }

        // Phase 2: Poll Host Events with Wakeup-Aware Timeout
        const wait_ms = _.scheduler.nextWaitMs(_.now_ns, _.default_wait_ms, outcome.animating);
        const poll_n = sh.poll(host, wait_ms, _.ev_buf[0..32]);
        if (poll_n == 0) {
            _.stats.idle_polls += 1;
            if (_.step_clock_ns > 0) _.now_ns +%= _.step_clock_ns;
        }

        // Phase 3: Route Polled Events
        _.stage = RunStage.RouteEvent;
        let i: usize = 0;
        while (i < poll_n) : (i += 1) {
            const ev = _.ev_buf[i];
            if (ev.t_ns > _.now_ns) _.now_ns = ev.t_ns;
            if (ev.kind == EV_QUIT) {
                _.quit = true;
                _.stage = RunStage.Done;
                return false;
            }
            let ime_slice: []const u8 = "";
            if (ev.kind == EV_PREEDIT) {
                const n = sh.imePreedit(host, _.ime_buf[0..512]);
                const take: usize = if (n > 512) 512 else (n as usize);
                ime_slice = _.ime_buf[0..take];
            } else if (ev.kind == EV_COMMIT) {
                const n = sh.imeCommit(host, _.ime_buf[0..512]);
                const take: usize = if (n > 512) 512 else (n as usize);
                ime_slice = _.ime_buf[0..take];
            }
            const tr = sh.core.feedEvent(ev, NO_KEY, ime_slice, _.mac_platform)?;
            _.stats.events_routed += 1;
            if (tr.resize_fired) _.stats.resizes_handled += 1;
            on_event(state, sh, ev, tr);
            if (tr.quit_requested || _.quit || !sh.isOpen()) {
                _.quit = true;
                _.stage = RunStage.Done;
                return false;
            }
        }

        // Phase 4: Fire Due `every` / `at` / `frame` Wakeups
        _.stage = RunStage.WakeupDispatch;
        _.due_wakeups.clearRetainingCapacity();
        const due_n = _.scheduler.collectDue(_.now_ns, _.frame_seq, *_.due_wakeups)?;
        let wi: usize = 0;
        while (wi < due_n) : (wi += 1) {
            const wev = _.due_wakeups.buf[wi];
            _.stats.wakeups_fired += 1;
            on_wakeup(state, sh, wev);
            if (_.quit || !sh.isOpen()) {
                _.stage = RunStage.Done;
                return false;
            }
        }

        if (_.max_iterations > 0 && _.stats.iterations >= _.max_iterations) {
            _.stage = RunStage.Done;
            return false;
        }
        return true;
    }

    /// Runs the standard desktop event loop until quit, window close, or `max_iterations` reached.
    fn run(
        *_,
        sh: *WindowShell,
        host: auto,
        state: auto,
        on_draw: auto,
        on_event: auto,
        on_wakeup: auto,
    ): RunStats ! RaiiColError {
        if (!sh.isOpen()) {
            _.stats.exit_code = 2;
            return _.stats;
        }
        while (_.stepOnce(sh, host, state, on_draw, on_event, on_wakeup)?) {}
        _.stats.exit_code = 0;
        return _.stats;
    }

    fn abort(*_) {
        _.route.abort();
        _.stage = RunStage.Done;
    }

    fn deinit(*_) {
        _.scheduler.deinit();
        _.due_wakeups.deinit();
    }
    ~init() { _.deinit(); }
}

/// Opens a dark `SurfaceMode.Standard` window titled `title` (`w` x `h` logical points), runs the
/// event loop via `WindowRunner` (16 ms default poll wait), closes the window on exit, and returns
/// `0` (`2` if the window could not be opened), matching Blood's `ui.run(...)`.
pub fn runSimple(
    alloc: std.mem.Allocator,
    host: auto,
    title: []const u8,
    w: f32,
    h: f32,
    max_iterations: u64,
    state: auto,
    on_draw: auto,
    on_event: auto,
    on_wakeup: auto,
): u8 ! RaiiColError {
    let sh = WindowShell.open(alloc, host, w, h, title, ThemeKind.Dark, SurfaceMode.standard())?;
    if (!sh.isOpen()) return 2;
    defer * = sh.close(host);
    let runner = WindowRunner.init(alloc, 16);
    runner.max_iterations = max_iterations;
    const stats = runner.run(*sh, host, state, on_draw, on_event, on_wakeup)?;
    return stats.exit_code;
}
