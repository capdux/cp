// Origin: Ported from _ref/blood/pkg/ui/app/runner.blood (MIT, anomalyco/blood, commit 302a713fa5f2)
// Multi-window desktop `AppRunner<WinId, Msg>` coordinator, `WindowSlot<WinId, Msg>`,
// lifecycle management (open/diff/focus/hide/close/reopen/quit-policy/hotkey routing),
// cross-thread `ChannelWakeQueue`, and integrated `CrossWindowHandoff`. Pure Safe CP Strict-RAII.
import std from "std";
import { ManagedVec, OwnedBytes, RaiiColError } from "cap:col";
import { HostEvent, Id, NO_KEY, ThemeKind, isFiniteF32 } from "../gpu/abi.cp";
import { PRESENT_SYNC_TX, BackingScale, WindowLevel } from "../host/fakeShell.cp";
import { FrameKind } from "../slab/slab.cp";
import { Mods } from "../text/editCore.cp";
import { RouteDriver } from "../window/coreEvents.cp";
import { WindowInfo } from "../window/core.cp";
import { FdWake, LiveRelayoutPool, WindowShell } from "../window/shell.cp";
import {
    ACTIVE_WAIT_MS, AppPoint, AppSpec, CHANNEL_WAKE_EVENT_KIND, ClosePolicy,
    DEFAULT_IDLE_WAIT_MS, DEGRADED_FD_WAIT_MS, FD_WAKE_EVENT_KIND, FontSet, Main,
    OpenError, PER_WINDOW_EVENT_CAP, QUIT_APP, QuitPolicy, WindowKind, WindowSpec,
    clampLogicalPt, clampOpenDimApp, kindClosePolicy, kindInitialSize, kindLevel,
    kindMinSize, kindOrigin, kindSidebarW, kindVisible, themeEq,
} from "./spec.cp";
import { Cmds, CrossWindowHandoff, Effect, FrameRate, Session, Wakeup } from "./session.cp";
import { Shell, winIdEql } from "./sinks.cp";

// Runner Records & State Machine Vocabulary (`runner.blood`)

pub enum HostVisibility: u8 { Hidden = 0, Visible = 1, Unknown = 2 }
/// One live multi-window slot owning a `WindowShell` and `Session<Msg>`.
pub struct WindowSlot<WinId, Msg> {
    id: WinId,
    seq: u64 = 0,
    sh: WindowShell,
    session: Session<Msg>,
    spec: WindowSpec = WindowSpec{},
    title_bytes: OwnedBytes,
    pending_reveal: bool = false,
    host_vis: HostVisibility = HostVisibility.Hidden,
    opened_this_turn: bool = false,
    focused: bool = false,
    has_change: bool = false,
    last_info: WindowInfo? = null,
    hidden_by_user: bool = false,
    applied_origin: AppPoint? = null,
    fn titleSlice(): []const u8 { return _.title_bytes.asSlice(); }
    fn isOpen(): bool { return _.sh.isOpen(); }
    fn hostHandle(): u64 { return _.sh.hostHandle(); }
    fn wantsDisplayLink(): bool { return _.session.scene.wantsFrameNow(); }
    fn needsDisarm(): bool { return _.sh.needsActiveDisarm(_.wantsDisplayLink()); }
    /// Presents this slot's frame and clears `pending_reveal` once painted.
    fn present(*_, host: auto, kind: FrameKind): u64 ! RaiiColError {
        const active = _.wantsDisplayLink();
        let presented: u64 = 0;
        if (!kind.eql(FrameKind.Idle) || _.sh.hasPendingSubmit() || _.sh.needsActiveDisarm(active)) {
            const sync = (!kind.eql(FrameKind.Idle) && _.session.scene.surfacesChanged())
                || (_.sh.core.pending_onscreen.pending && _.sh.core.pending_onscreen.sync_surfaces);
            const flags: u64 = if (sync) PRESENT_SYNC_TX else 0;
            presented = _.sh.flushWithAnim(host, "", kind, active, active, flags)?;
        }
        if (_.pending_reveal && kindVisible(_.spec.kind) && !_.sh.hasPendingSubmit()) {
            _.sh.setVisible(host, true);
            _.pending_reveal = false;
            _.host_vis = HostVisibility.Visible;
        }
        return presented;
    }
    fn applyOrigin(*_, host: auto, pt: AppPoint) {
        if (prev := _.applied_origin) { if (prev.eql(pt)) return; }
        _.applied_origin = if (_.sh.setPanelOrigin(host, pt.x, pt.y)) pt else null;
    }
    fn applyInitialProps(*_, host: auto, fonts: &FontSet) {
        _.session.setMotion(_.spec.motion);
        _.sh.core.sidebar_w = kindSidebarW(_.spec.kind);
        if (_.spec.screen_share_private) { * = _.sh.setScreenSharePrivate(host, true); }
        if (lvl := kindLevel(_.spec.kind)) { * = _.sh.setWindowLevel(host, lvl); }
        if (pt := kindOrigin(_.spec.kind)) { _.applyOrigin(host, pt); } let i: usize = 0;
        while (i < fonts.len()) : (i += 1) {
            if (f := fonts.entryAt(i)) { * = _.sh.font(host, f.face, fonts.specAt(i), f.weight); }
        }
    }
    /// Diffs declarative `title` and `spec` onto this live window slot (`runner.blood`).
    fn diffProps(*_, host: auto, title: []const u8, spec: WindowSpec, on_macos: bool, on_linux: bool, headless: bool): void ! RaiiColError {
        if (!std.mem.eql(u8, _.titleSlice(), title)) {
            * = _.sh.setTitle(host, title);
            _.title_bytes.clearRetainingCapacity();
            if (title.len > 0) _.title_bytes.appendSlice(title)?;
        }
        if (!themeEq(_.spec.theme, spec.theme)) {
            * = _.sh.setTheme(host, spec.theme);
            _.session.invalidate();
        }
        if (_.spec.motion != spec.motion) _.session.setMotion(spec.motion);
        const old_sb = kindSidebarW(_.spec.kind);
        const new_sb = kindSidebarW(spec.kind);
        if (old_sb != new_sb) {
            _.sh.core.sidebar_w = new_sb;
            _.session.invalidate();
        }
        const new_vis = kindVisible(spec.kind);
        if (!new_vis) {
            _.hidden_by_user = false;
            _.pending_reveal = false;
            if (_.host_vis != HostVisibility.Hidden) {
                _.sh.setVisible(host, false);
                _.host_vis = HostVisibility.Hidden;
            }
        }
        const prev_vw = _.session.scene.vw;
        const prev_vh = _.session.scene.vh;
        const old_min = kindMinSize(_.spec.kind);
        const new_min = kindMinSize(spec.kind);
        const min_changed = old_min.w != new_min.w || old_min.h != new_min.h;
        const min_ok = if (min_changed) _.sh.setMinSize(host, new_min.w, new_min.h) else false;
        const min_w_pt: f32 = clampOpenDimApp(0.0, new_min.w) as f32;
        const min_h_pt: f32 = clampOpenDimApp(0.0, new_min.h) as f32;
        if (_.spec.screen_share_private != spec.screen_share_private) {
            * = _.sh.setScreenSharePrivate(host, spec.screen_share_private);
        }
        if (nl := kindLevel(spec.kind)) {
            let changed = true;
            if (ol := kindLevel(_.spec.kind)) { changed = ol != nl; } if (changed) * = _.sh.setWindowLevel(host, nl);
        }
        if (spec.kind.isStandard()) {
            if (min_ok && !on_linux) {
                const tw = if (min_w_pt > prev_vw) min_w_pt else prev_vw;
                const th = if (min_h_pt > prev_vh) min_h_pt else prev_vh;
                if (tw != prev_vw || th != prev_vh) _.session.applyViewport(tw, th);
            }
        } else {
            const old_sz = kindInitialSize(_.spec.kind);
            const new_sz = kindInitialSize(spec.kind);
            let height_changed = false;
            if (!old_sz.eql(new_sz) || min_changed) {
                const wp = clampLogicalPt(new_sz.w, new_min.w);
                const hp = clampLogicalPt(new_sz.h, new_min.h);
                if (wp >= 10 && hp >= 10) {
                    const wf: f32 = wp as f32;
                    const hf: f32 = hp as f32;
                    if (wf != prev_vw || hf != prev_vh) {
                        height_changed = hf != prev_vh;
                        _.sh.setLogicalSize(host, wp, hp);
                        _.session.applyViewport(wf, hf);
                    }
                } else if (min_ok && !on_linux) {
                    const tw = if (min_w_pt > prev_vw) min_w_pt else prev_vw;
                    const th = if (min_h_pt > prev_vh) min_h_pt else prev_vh;
                    if (tw != prev_vw || th != prev_vh) {
                        height_changed = th != prev_vh;
                        _.session.applyViewport(tw, th);
                    }
                }
            }
            if (height_changed) _.applied_origin = null;
            if (np := kindOrigin(spec.kind)) { _.applyOrigin(host, np); } else { _.applied_origin = null; }
        }
        if (new_vis && _.host_vis != HostVisibility.Visible && !_.pending_reveal && !_.hidden_by_user) {
            _.session.invalidate();
            if (on_macos && !headless) {
                _.pending_reveal = true;
            } else {
                _.sh.setVisible(host, true);
                _.host_vis = HostVisibility.Visible;
            }
        }
        _.spec = spec;
    }
    fn deinit(*_) { _.sh.deinit(); _.session.deinit(); _.title_bytes.deinit(); }
}

pub struct LiveFd { fd: i32 = -1, host_seq: u64 = 0, watch: FdWake? = null, fired_last: bool = false }
pub struct LiveHotkey { hotkey_id: u32 = 0, key_code: u32 = 0, mods: Mods = Mods{}, host_seq: u64 = 0 }
pub struct CarriedWake { fd: i32 = -1, fn eql(other: CarriedWake): bool { return _.fd == other.fd; } }
pub struct CarriedChange { seq: u64 = 0, info: WindowInfo = WindowInfo{}, fn eql(other: CarriedChange): bool { return _.seq == other.seq && _.info.eql(other.info); } }
pub struct WindowlessLater<Msg> { id: u64 = 0, due_ns: u64 = 0, msg: Msg }
pub struct LiveEvery { name: OwnedBytes, interval_ns: u64 = 1, next_due_ns: u64 = 0, fn deinit(*_) { _.name.deinit(); } }
pub struct LiveAt { name: OwnedBytes, deadline_ns: u64 = 0, fired: bool = false, fn deinit(*_) { _.name.deinit(); } }

pub enum ShellCommitTag: u8 { None = 0, Change = 1, Close = 2, Quit = 3, Every = 4, At = 5, Fd = 6, Channel = 7, Hotkey = 8, WindowlessLater = 9 }

pub struct ShellCommit {
    tag: ShellCommitTag = ShellCommitTag.None,
    seq: u64 = 0,
    info: WindowInfo = WindowInfo{},
    idx: usize = 0,
    time_ns: u64 = 0,
    fd: i32 = -1,
    id_u32: u32 = 0,
    later_id: u64 = 0,
    static fn none(): ShellCommit { return ShellCommit{}; }
    static fn change(seq: u64, info: WindowInfo): ShellCommit { return ShellCommit{ tag: ShellCommitTag.Change, seq: seq, info: info }; }
    static fn close(seq: u64): ShellCommit { return ShellCommit{ tag: ShellCommitTag.Close, seq: seq }; }
    static fn quit(): ShellCommit { return ShellCommit{ tag: ShellCommitTag.Quit }; }
    static fn every(idx: usize, new_due_ns: u64): ShellCommit { return ShellCommit{ tag: ShellCommitTag.Every, idx: idx, time_ns: new_due_ns }; }
    static fn at(idx: usize, deadline_ns: u64): ShellCommit { return ShellCommit{ tag: ShellCommitTag.At, idx: idx, time_ns: deadline_ns }; }
    static fn fdCommit(fd_num: i32): ShellCommit { return ShellCommit{ tag: ShellCommitTag.Fd, fd: fd_num }; }
    static fn channelCommit(ch_id: u32): ShellCommit { return ShellCommit{ tag: ShellCommitTag.Channel, id_u32: ch_id }; }
    static fn hotkeyCommit(hk_id: u32): ShellCommit { return ShellCommit{ tag: ShellCommitTag.Hotkey, id_u32: hk_id }; }
    static fn windowlessLater(id: u64): ShellCommit { return ShellCommit{ tag: ShellCommitTag.WindowlessLater, later_id: id }; }
    fn matchesKey(other: ShellCommit): bool {
        if (_.tag != other.tag) return false;
        switch (_.tag) {
            .Fd => return _.fd == other.fd,
            .Every, .At => return _.idx == other.idx,
            .Close => return _.seq == other.seq,
            .Channel, .Hotkey => return _.id_u32 == other.id_u32,
            .WindowlessLater => return _.later_id == other.later_id,
            .Quit => return true,
            else => return false,
        }
    }
}

pub enum PendingShellTag: u8 { Change = 0, Msg = 1 }

pub struct PendingShell<Msg> {
    tag: PendingShellTag = PendingShellTag.Msg,
    seq: u64 = 0,
    info: WindowInfo = WindowInfo{},
    commit: ShellCommit = ShellCommit{},
    msg: Msg? = null,
    static fn changeItem(seq: u64, info: WindowInfo): PendingShell<Msg> { return PendingShell<Msg>{ tag: PendingShellTag.Change, seq: seq, info: info }; }
    static fn msgItem(seq: u64, commit: ShellCommit, msg: Msg): PendingShell<Msg> { return PendingShell<Msg>{ tag: PendingShellTag.Msg, seq: seq, commit: commit, msg: msg }; }
}

pub enum StepPhase: u8 { Idle = 0, Shell = 1, ShellDraw = 2, ShellProbe = 3, Stepping = 4, StepDraw = 5, Routing = 6, RouteEvent = 7 }
pub enum AppQuitState: u8 { Idle = 0, Queued = 1, Carried = 2 }
pub enum QuitSource: u8 { LastWindow = 0, SoleAsk = 1, App = 2 }
pub enum TurnPumpTag: u8 { Done = 0, Draw = 1, On = 2, ShellChange = 3 }

pub struct TurnPump<Msg> {
    tag: TurnPumpTag = TurnPumpTag.Done,
    slot: usize? = null,
    msg: Msg? = null,
    info: WindowInfo = WindowInfo{},
    static fn done(): TurnPump<Msg> { return TurnPump<Msg>{ tag: TurnPumpTag.Done }; }
    static fn draw(slot: usize): TurnPump<Msg> { return TurnPump<Msg>{ tag: TurnPumpTag.Draw, slot: slot }; }
    static fn on(slot: usize?, msg: Msg): TurnPump<Msg> { return TurnPump<Msg>{ tag: TurnPumpTag.On, slot: slot, msg: msg }; }
    static fn shellChange(slot: usize, info: WindowInfo): TurnPump<Msg> { return TurnPump<Msg>{ tag: TurnPumpTag.ShellChange, slot: slot, info: info }; }
    fn isDone(): bool { return _.tag == TurnPumpTag.Done; }
}

// Cross-Thread Channel Wakeup Queue & Runner Telemetry

pub struct ChannelWakeEvent { channel_id: u32 = 0, payload_u64: u64 = 0, timestamp_ns: u64 = 0 }

pub struct ChannelWakeQueue {
    events: ManagedVec<ChannelWakeEvent>,
    total_posted: u64 = 0,
    total_drained: u64 = 0,
    static fn init(alloc: std.mem.Allocator): ChannelWakeQueue { return ChannelWakeQueue{ events: ManagedVec<ChannelWakeEvent>.init(alloc) }; }
    fn post(*_, channel_id: u32, payload_u64: u64, now_ns: u64): void ! RaiiColError {
        _.events.push(ChannelWakeEvent{ channel_id: channel_id, payload_u64: payload_u64, timestamp_ns: now_ns })?;
        _.total_posted += 1;
    }
    fn pendingCount(): usize { return _.events.len; }
    fn isEmpty(): bool { return _.events.len == 0; }
    fn popFront(*_): ChannelWakeEvent? {
        if (_.events.len == 0) return null;
        _.total_drained += 1;
        return _.events.orderedRemove(0);
    }
    fn clear(*_) { _.events.clearRetainingCapacity(); }
    fn deinit(*_) { _.events.deinit(); }
    ~init() { _.deinit(); }
}

pub struct AppRunnerStats {
    turns: u64 = 0,
    windows_opened: u64 = 0,
    windows_closed: u64 = 0,
    frames_presented: u64 = 0,
    events_routed: u64 = 0,
    timers_fired: u64 = 0,
    fds_fired: u64 = 0,
    channels_fired: u64 = 0,
    hotkeys_routed: u64 = 0,
    changes_delivered: u64 = 0,
}

pub fn backingScaleF32(s: BackingScale): f32 { return if (s == BackingScale.Retina2x) 2.0 else 1.0; }
pub fn slotEffectiveNowNs(win_now: u64, host_clock_ns: u64, is_open: bool): u64 { return if (is_open && host_clock_ns > win_now) host_clock_ns else win_now; }

// Multi-Window `AppRunner<WinId, Msg>` (`runner.blood`)
/// Single-threaded UI-thread desktop coordinator driving one or more `WindowShell` + `Session<Msg>`
/// instances across explicit pull-yield turns, with full `ClosePolicy`/`QuitPolicy`, timer/FD/
/// channel/hotkey sinks, and `CrossWindowHandoff` support. Pure Safe CP Strict-RAII.
pub struct AppRunner<WinId, Msg> {
    alloc: std.mem.Allocator,
    sh: Shell<WinId, Msg>,
    live: ManagedVec<WindowSlot<WinId, Msg> >,
    fds: ManagedVec<LiveFd>,
    hotkeys: ManagedVec<LiveHotkey>,
    fonts: FontSet,
    channel_queue: ChannelWakeQueue,
    handoff: CrossWindowHandoff,
    fired_fds: ManagedVec<i32>,
    fired_channels: ManagedVec<u32>,
    everies: ManagedVec<LiveEvery>,
    ats: ManagedVec<LiveAt>,
    pending_shell: ManagedVec<PendingShell<Msg> >,
    shell_eff_q: ManagedVec<Effect<Msg> >,
    shell_commit: ShellCommit = ShellCommit{},
    shell_on_window: bool = false,
    quit_queued: bool = false,
    carried_closes: ManagedVec<u64>,
    carried_quit_seq: u64 = 0,
    app_quit: AppQuitState = AppQuitState.Idle,
    carried_changes: ManagedVec<CarriedChange>,
    shell_probe_change: CarriedChange? = null,
    windowless_later: ManagedVec<WindowlessLater<Msg> >,
    windowless_later_floor: usize = 0,
    next_later_id: u64 = 1,
    route_ev_kind: u32 = 0,
    closed_by_user: ManagedVec<WinId>,
    shell_cmd_buf: Cmds<Msg>,
    shell_cmd_floor: usize = 0,
    shell_dirty: bool = false,
    post_route: bool = false,
    quit_fired: bool = false,
    shell_then_step: bool = false,
    open_errs: ManagedVec<OpenError<WinId> >,
    quit_policy: QuitPolicy = QuitPolicy.LastWindowClosed,
    idle_wait_ms: u64 = DEFAULT_IDLE_WAIT_MS,
    next_win_seq: u64 = 1,
    last_now_ns: u64 = 0,
    host_clock_ns: u64 = 0,
    headless: bool = false,
    headless_scale: BackingScale = BackingScale.Retina2x,
    quit_flag: bool = false,
    quit_req: bool = false,
    wake_now_flag: bool = false,
    had_any_window: bool = false,
    degraded_fd: bool = false,
    phase: StepPhase = StepPhase.Idle,
    cur_slot: usize = 0,
    route: RouteDriver = RouteDriver{},
    ev_buf: ManagedVec<HostEvent>,
    ev_win: ManagedVec<u64>,
    carried_wakes: ManagedVec<CarriedWake>,
    ev_i: usize = 0,
    ev_n: usize = 0,
    live_pool: LiveRelayoutPool,
    live_handles: ManagedVec<u64>,
    live_parked: ManagedVec<usize>,
    stats: AppRunnerStats = AppRunnerStats{},
    static fn initWithSpec(alloc: std.mem.Allocator, spec: AppSpec): AppRunner<WinId, Msg> {
        return AppRunner<WinId, Msg>{
            alloc: alloc,
            sh: Shell<WinId, Msg>.init(alloc),
            live: ManagedVec<WindowSlot<WinId, Msg> >.init(alloc),
            fds: ManagedVec<LiveFd>.init(alloc),
            hotkeys: ManagedVec<LiveHotkey>.init(alloc),
            fonts: FontSet.init(alloc),
            channel_queue: ChannelWakeQueue.init(alloc),
            handoff: CrossWindowHandoff.init(alloc),
            fired_fds: ManagedVec<i32>.init(alloc),
            fired_channels: ManagedVec<u32>.init(alloc),
            everies: ManagedVec<LiveEvery>.init(alloc),
            ats: ManagedVec<LiveAt>.init(alloc),
            pending_shell: ManagedVec<PendingShell<Msg> >.init(alloc),
            shell_eff_q: ManagedVec<Effect<Msg> >.init(alloc),
            carried_closes: ManagedVec<u64>.init(alloc),
            carried_changes: ManagedVec<CarriedChange>.init(alloc),
            windowless_later: ManagedVec<WindowlessLater<Msg> >.init(alloc),
            closed_by_user: ManagedVec<WinId>.init(alloc),
            shell_cmd_buf: Cmds<Msg>.init(alloc),
            open_errs: ManagedVec<OpenError<WinId> >.init(alloc),
            quit_policy: spec.quit_policy,
            idle_wait_ms: spec.idle_wait_ms,
            headless: spec.headless,
            headless_scale: spec.headless_scale,
            ev_buf: ManagedVec<HostEvent>.init(alloc),
            ev_win: ManagedVec<u64>.init(alloc),
            carried_wakes: ManagedVec<CarriedWake>.init(alloc),
            live_pool: LiveRelayoutPool.init(alloc),
            live_handles: ManagedVec<u64>.init(alloc),
            live_parked: ManagedVec<usize>.init(alloc),
        };
    }
    static fn open(alloc: std.mem.Allocator): AppRunner<WinId, Msg> { return AppRunner<WinId, Msg>.initWithSpec(alloc, AppSpec.desktop()); }
    static fn openHeadless(alloc: std.mem.Allocator, scale: BackingScale): AppRunner<WinId, Msg> { return AppRunner<WinId, Msg>.initWithSpec(alloc, AppSpec.headlessSpec(scale)); }
    fn setQuitPolicy(*_, policy: QuitPolicy) { _.quit_policy = policy; }
    fn setIdleWaitMs(*_, ms: u64) { _.idle_wait_ms = ms; }
    fn wakeNow(*_) { _.wake_now_flag = true; }
    fn requestQuit(*_) { _.quit_flag = true; }
    fn quitRequested(): bool { return _.quit_req; }
    fn shouldExit(): bool { return _.quit_flag; }
    fn openCount(): usize { return _.live.len; }
    fn openErrorCount(): usize { return _.open_errs.len; }
    fn handoffMut(*_): *CrossWindowHandoff { return *_.handoff; }
    fn shellMut(*_): *Shell<WinId, Msg> { return *_.sh; }
    fn runnerStats(): AppRunnerStats { return _.stats; }
    fn hasOpenHost(): bool {
        let i: usize = 0;
        while (i < _.live.len) : (i += 1) { if (_.live.buf[i].isOpen()) return true; } return false;
    }
    fn noteHostNow(*_, now_ns: u64) {
        if (now_ns == 0) return;
        if (now_ns > _.host_clock_ns) _.host_clock_ns = now_ns;
        if (now_ns > _.last_now_ns) _.last_now_ns = now_ns;
    }
    fn setClockNs(*_, now_ns: u64) { _.noteHostNow(now_ns); _.syncOpenClocks(); }
    fn syncSessionClocks(*_, sync_ns: u64, include_hostless: bool) {
        if (sync_ns == 0) return;
        let i: usize = 0;
        while (i < _.live.len) : (i += 1) {
            if ((include_hostless || _.live.buf[i].isOpen()) && !_.live.buf[i].session.scene.staged) {
                _.live.buf[i].session.syncClock(sync_ns);
            }
        }
    }
    fn syncOpenClocks(*_) { _.syncSessionClocks(_.host_clock_ns, false); }
    fn nowNs(): u64 {
        let best = _.last_now_ns;
        let i: usize = 0;
        while (i < _.live.len) : (i += 1) {
            const sn = _.live.buf[i].session.nowNs();
            if (sn > best) best = sn;
        }
        return best;
    }
    fn findSlot(id: WinId): usize? {
        let i: usize = 0;
        while (i < _.live.len) : (i += 1) { if (winIdEql(_.live.buf[i].id, id)) return i; } return null;
    }
    fn findSlotBySeq(seq: u64): usize? {
        let i: usize = 0;
        while (i < _.live.len) : (i += 1) { if (_.live.buf[i].seq == seq) return i; } return null;
    }
    fn frontSlot(): usize? {
        let i: usize = 0;
        while (i < _.live.len) : (i += 1) { if (_.live.buf[i].focused) return i; } return if (_.live.len > 0) 0 else null;
    }
    fn isOpen(id: WinId): bool { return _.findSlot(id) != null; }
    fn windowHandle(id: WinId): u64 { if (ix := _.findSlot(id)) return _.live.buf[ix].hostHandle(); return 0; }
    fn slotId(slot: usize): WinId { return _.live.buf[slot].id; }
    fn hasOpenError(id: WinId): bool {
        let i: usize = 0;
        while (i < _.open_errs.len) : (i += 1) { if (winIdEql(_.open_errs.buf[i].id, id)) return true; } return false;
    }
    fn slotWindowInfo(host: auto, ix: usize): WindowInfo {
        const w = _.live.buf[ix].session.scene.vw;
        const h = _.live.buf[ix].session.scene.vh;
        const fallback: f32 = if (_.headless) backingScaleF32(_.headless_scale) else 1.0;
        let scale = fallback;
        if (_.live.buf[ix].isOpen()) {
            if (dm := _.live.buf[ix].sh.windowDisplay(host)) { if (dm.scale > 0.0 && isFiniteF32(dm.scale)) scale = dm.scale; }
        }
        return WindowInfo{ w: w, h: h, scale: scale, focused: _.live.buf[ix].focused };
    }
    fn windowInfo(host: auto, id: WinId): WindowInfo? {
        if (ix := _.findSlot(id)) return _.slotWindowInfo(host, ix);
        return null;
    }
    fn focusWindow(*_, id: WinId): bool {
        const target = _.findSlot(id) ?? return false;
        let i: usize = 0;
        while (i < _.live.len) : (i += 1) { _.live.buf[i].focused = (i == target); } _.live.buf[target].session.invalidate();
        return true;
    }
    fn focusedWindowId(): WinId? {
        let i: usize = 0;
        while (i < _.live.len) : (i += 1) { if (_.live.buf[i].focused) return _.live.buf[i].id; } return null;
    }
    fn invalidate(*_, id: WinId) { if (ix := _.findSlot(id)) _.live.buf[ix].session.invalidate(); }
    fn invalidateAll(*_) { let i: usize = 0; while (i < _.live.len) : (i += 1) { _.live.buf[i].session.invalidate(); } }
    fn invalidateOthers(*_, skip_slot: usize) { let i: usize = 0; while (i < _.live.len) : (i += 1) { if (i != skip_slot) _.live.buf[i].session.invalidate(); } }
    fn postChannelWake(*_, channel_id: u32, payload_u64: u64): void ! RaiiColError {
        _.channel_queue.post(channel_id, payload_u64, _.nowNs())?;
        _.wake_now_flag = true;
    }
    fn font(*_, host: auto, face: u8, spec: []const u8, weight: u8): void ! RaiiColError {
        _.fonts.add(face, spec, weight)?;
        let wi: usize = 0;
        while (wi < _.live.len) : (wi += 1) {
            if (_.live.buf[wi].sh.font(host, face, spec, weight)) _.live.buf[wi].session.invalidate();
        }
    }
    fn setFonts(*_, host: auto, move fonts: FontSet) {
        _.fonts.deinit();
        _.fonts = move fonts;
        let wi: usize = 0;
        while (wi < _.live.len) : (wi += 1) {
            let changed = false;
            let fi: usize = 0;
            while (fi < _.fonts.len()) : (fi += 1) {
                if (f := _.fonts.entryAt(fi)) {
                    if (_.live.buf[wi].sh.font(host, f.face, _.fonts.specAt(fi), f.weight)) changed = true;
                }
            }
            if (changed) _.live.buf[wi].session.invalidate();
        }
    }
    fn isClosedByUser(id: WinId): bool {
        let i: usize = 0;
        while (i < _.closed_by_user.len) : (i += 1) { if (winIdEql(_.closed_by_user.buf[i], id)) return true; } return false;
    }
    fn markClosedByUser(*_, id: WinId): void ! RaiiColError { if (!_.isClosedByUser(id)) _.closed_by_user.push(id)?; }
    fn clearClosedByUser(*_, id: WinId) {
        let i: usize = 0;
        while (i < _.closed_by_user.len) {
            if (winIdEql(_.closed_by_user.buf[i], id)) { * = _.closed_by_user.swapRemove(i); } else { i += 1; }
        }
    }
    fn detachFdsForSeq(*_, host: auto, closed_seq: u64) {
        if (closed_seq == 0) return;
        let i: usize = 0;
        while (i < _.fds.len) : (i += 1) {
            if (_.fds.buf[i].host_seq == closed_seq) {
                if (w := _.fds.buf[i].watch) { let mut_w = w; mut_w.close(host); } _.fds.buf[i].watch = null;
                _.fds.buf[i].host_seq = 0;
            }
        }
    }
    fn detachHotkeysForSeq(*_, host: auto, closed_seq: u64) {
        if (closed_seq == 0) return;
        let i: usize = 0;
        while (i < _.hotkeys.len) : (i += 1) {
            if (_.hotkeys.buf[i].host_seq == closed_seq) {
                if (ix := _.findSlotBySeq(closed_seq)) * = _.live.buf[ix].sh.unregisterHotkey(host, _.hotkeys.buf[i].hotkey_id);
                _.hotkeys.buf[i].host_seq = 0;
            }
        }
    }
    fn finishClosedLiveSlot(*_, host: auto, ix: usize): bool {
        if (_.live.buf[ix].isOpen()) return false;
        const sn = _.live.buf[ix].session.nowNs();
        if (sn > _.last_now_ns) _.last_now_ns = sn;
        const seq = _.live.buf[ix].seq;
        _.detachFdsForSeq(host, seq);
        _.live.buf[ix].deinit();
        * = _.live.orderedRemove(ix);
        _.stats.windows_closed += 1;
        if (_.live.len == 0) _.live_pool.close();
        return true;
    }
    fn closeLiveSlot(*_, host: auto, ix: usize): bool {
        _.detachHotkeysForSeq(host, _.live.buf[ix].seq);
        * = _.live.buf[ix].sh.close(host);
        return _.finishClosedLiveSlot(host, ix);
    }
    fn clearCarriedOnQuit(*_) {
        _.carried_closes.clearRetainingCapacity();
        _.carried_changes.clearRetainingCapacity();
        _.windowless_later.clearRetainingCapacity();
        _.carried_quit_seq = 0;
        _.app_quit = AppQuitState.Idle;
        _.windowless_later_floor = 0;
        _.shell_probe_change = null;
    }
    fn clearTimers(*_) {
        let i: usize = 0;
        while (i < _.everies.len) : (i += 1) { _.everies.buf[i].deinit(); } _.everies.clearRetainingCapacity();
        i = 0;
        while (i < _.ats.len) : (i += 1) { _.ats.buf[i].deinit(); } _.ats.clearRetainingCapacity();
    }
    /// Closes all active FD watches, hotkeys, and live windows. Idempotent.
    fn close(*_, host: auto) {
        let fi: usize = 0;
        while (fi < _.fds.len) : (fi += 1) {
            if (w := _.fds.buf[fi].watch) { let mut_w = w; mut_w.close(host); } } _.fds.clearRetainingCapacity();
        _.hotkeys.clearRetainingCapacity();
        let wi: usize = 0;
        while (wi < _.live.len) {
            * = _.live.buf[wi].sh.close(host);
            if (!_.live.buf[wi].isOpen()) {
                _.live.buf[wi].deinit();
                * = _.live.orderedRemove(wi);
                _.stats.windows_closed += 1;
            } else { wi += 1; }
        }
        _.sh.clear();
        _.carried_wakes.clearRetainingCapacity();
        _.fired_fds.clearRetainingCapacity();
        _.fired_channels.clearRetainingCapacity();
        _.clearTimers();
        _.pending_shell.clearRetainingCapacity();
        _.shell_eff_q.clearRetainingCapacity();
        _.shell_commit = ShellCommit.none();
        _.shell_on_window = false;
        _.quit_queued = false;
        _.clearCarriedOnQuit();
        _.route_ev_kind = 0;
        _.closed_by_user.clearRetainingCapacity();
        _.shell_cmd_buf.clear();
        _.shell_dirty = false;
        _.shell_then_step = false;
        _.post_route = false;
        _.quit_fired = false;
        _.ev_win.clearRetainingCapacity();
        _.ev_i = 0;
        _.ev_n = 0;
        if (_.live.len == 0) _.live_pool.close();
        _.live_handles.clearRetainingCapacity();
        _.live_parked.clearRetainingCapacity();
        _.phase = StepPhase.Idle;
        _.quit_flag = true;
    }
    /// Diffs `_.sh` against `_.live`, closing omitted windows, updating live windows, and opening new ones.
    fn reconcileWindows(*_, host: auto): void ! RaiiColError {
        _.open_errs.clearRetainingCapacity();
        let ci: usize = 0;
        while (ci < _.closed_by_user.len) {
            const cid = _.closed_by_user.buf[ci];
            let keep = false;
            let di: usize = 0;
            while (di < _.sh.items.len) : (di += 1) { if (winIdEql(_.sh.items.buf[di].id, cid)) { keep = true; break; } }
            if (!keep) { * = _.closed_by_user.swapRemove(ci); } else { ci += 1; } } const os_tag = @import("builtin").os.tag;
        const on_macos = os_tag == .macos;
        const on_linux = os_tag == .linux;
        let wi: usize = 0;
        while (wi < _.live.len) {
            let keep = false;
            let di: usize = 0;
            while (di < _.sh.items.len) : (di += 1) { if (winIdEql(_.sh.items.buf[di].id, _.live.buf[wi].id)) { keep = true; break; } }
            if (!keep) {
                if (!_.closeLiveSlot(host, wi)) wi += 1;
            } else {
                _.live.buf[wi].opened_this_turn = false;
                wi += 1;
            }
        }
        let di: usize = 0;
        while (di < _.sh.items.len) : (di += 1) {
            const decl_id = _.sh.items.buf[di].id;
            const decl_spec = _.sh.items.buf[di].spec;
            const decl_has_change = _.sh.items.buf[di].has_change;
            const title_slice = _.sh.titleSlice(di);
            if (ix := _.findSlot(decl_id)) {
                _.clearClosedByUser(decl_id);
                _.live.buf[ix].diffProps(host, title_slice, decl_spec, on_macos, on_linux, _.headless)?;
                _.live.buf[ix].has_change = decl_has_change;
            } else {
                if (_.isClosedByUser(decl_id)) continue;
                const sz = kindInitialSize(decl_spec.kind);
                const mn = kindMinSize(decl_spec.kind);
                const open_w = clampOpenDimApp(sz.w, mn.w);
                const open_h = clampOpenDimApp(sz.h, mn.h);
                const want_vis = kindVisible(decl_spec.kind);
                const defer_reveal = on_macos && !_.headless && want_vis;
                const position_first = on_linux && !_.headless && want_vis && kindOrigin(decl_spec.kind) != null;
                const start_hidden = !want_vis || defer_reveal || position_first;
                const mode = if (_.headless) decl_spec.kind.headlessMode(_.headless_scale) else decl_spec.kind.surfaceMode(start_hidden);
                let win_sh = WindowShell.open(_.alloc, host, sz.w, sz.h, title_slice, decl_spec.theme, mode)?;
                if (!win_sh.isOpen()) {
                    win_sh.deinit();
                    _.open_errs.push(OpenError<WinId>{ id: decl_id })?;
                } else {
                    const seq = _.next_win_seq;
                    _.next_win_seq += 1;
                    const cap: usize = if (decl_spec.capacity == 0) 256 else decl_spec.capacity;
                    let title_buf = OwnedBytes.init(_.alloc);
                    let slot_ok = false;
                    defer if (!slot_ok) { title_buf.deinit(); win_sh.deinit(); }
                    if (title_slice.len > 0) title_buf.appendSlice(title_slice)?;
                    let sess = Session<Msg>.openIn(_.alloc, seq, cap, open_w as f32, open_h as f32);
                    defer if (!slot_ok) sess.deinit();
                    const auto_focus = _.live.len == 0 && want_vis;
                    let lw = WindowSlot<WinId, Msg>{
                        id: decl_id, seq: seq, sh: move win_sh, session: move sess,
                        spec: decl_spec, title_bytes: move title_buf, pending_reveal: defer_reveal,
                        host_vis: if (start_hidden) HostVisibility.Hidden else HostVisibility.Visible,
                        opened_this_turn: true, focused: auto_focus, has_change: decl_has_change, last_info: null,
                    };
                    lw.applyInitialProps(host, &_.fonts);
                    if (position_first) { lw.sh.setVisible(host, true); lw.host_vis = HostVisibility.Visible; }
                    if (_.host_clock_ns > 0) lw.session.syncClock(_.host_clock_ns);
                    _.live.reserve(1)?;
                    _.live.appendAssumeCapacity(move lw);
                    slot_ok = true;
                    _.had_any_window = true;
                    _.quit_fired = false;
                    _.stats.windows_opened += 1;
                }
            }
        }
        if (_.live.len > 0 || _.sh.quit_msg == null) _.quit_fired = false;
    }
    fn beginSend(id: WinId): usize? { return _.findSlot(id); }
    fn takeSlotCmds(*_, slot: usize): Cmds<Msg> { return _.live.buf[slot].session.takeCmds(); }
    fn advanceSlotSend(*_, slot: usize, floor: usize, move sink: Cmds<Msg>): Msg?!RaiiColError {
        _.live.buf[slot].session.queueCmds(move sink)?;
        const next = _.live.buf[slot].session.nextSend(floor)?;
        if (_.live.buf[slot].session.isQuit()) _.quit_flag = true;
        return next;
    }
    fn abortSend(*_, slot: usize, floor: usize) {
        if (slot < _.live.len) { _.live.buf[slot].session.abortCmds(floor); _.invalidateOthers(slot); }
    }
    /// Injects `msg` into live window `id`, draining any resulting `Cmds.send` chain FIFO.
    fn sendToWindow(*_, id: WinId, msg: Msg, state: auto, on_fn: auto): bool ! RaiiColError {
        const ix = _.findSlot(id) ?? return false;
        const floor = _.live.buf[ix].session.cmdFloor();
        if (_.host_clock_ns > 0) _.live.buf[ix].session.syncClock(_.host_clock_ns);
        let next_opt: Msg? = msg;
        while (cur := next_opt) {
            let sink = _.takeSlotCmds(ix);
            on_fn(state, cur, *sink);
            next_opt = _.advanceSlotSend(ix, floor, move sink)?;
        }
        _.invalidateOthers(ix);
        return true;
    }
    fn deinit(*_) {
        let i: usize = 0;
        while (i < _.live.len) : (i += 1) { _.live.buf[i].deinit(); } _.live.deinit();
        _.clearTimers();
        _.everies.deinit(); _.ats.deinit(); _.sh.deinit();
        _.fds.deinit(); _.hotkeys.deinit(); _.fonts.deinit();
        _.channel_queue.deinit(); _.handoff.deinit();
        _.fired_fds.deinit(); _.fired_channels.deinit();
        _.pending_shell.deinit(); _.shell_eff_q.deinit();
        _.carried_closes.deinit(); _.carried_changes.deinit();
        _.windowless_later.deinit(); _.closed_by_user.deinit();
        _.shell_cmd_buf.deinit(); _.open_errs.deinit();
        _.ev_buf.deinit(); _.ev_win.deinit(); _.carried_wakes.deinit();
        _.live_pool.deinit(); _.live_handles.deinit(); _.live_parked.deinit();
    }
    ~init() { _.deinit(); }
}
