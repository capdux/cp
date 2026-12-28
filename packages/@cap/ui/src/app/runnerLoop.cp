// Origin: Ported from _ref/blood/pkg/ui/app/runner.blood (MIT, anomalyco/blood, commit 302a713fa5f2)
// Multi-window turn state machine & event-loop execution engine (`RunnerLoop<WinId, Msg>`):
// step/present phases, `every`/`at`/`fd`/`channel`/`hotkey` reconciliation, poll timeout calculation,
// carried wake/close/change recovery across aborts, multi-window event routing (`QUIT_APP`,
// `EV_QUIT`, `EV_HOTKEY`, `EV_FOCUS`/`EV_BLUR`, `EV_RESIZE`, `EV_TICK`), and turn drivers.
// Pure Safe CP Strict-RAII.
import std from "std";
import { ManagedVec, OwnedBytes, RaiiColError } from "cap:col";
import { HostEvent, NO_KEY } from "../gpu/abi.cp";
import { FrameKind } from "../slab/slab.cp";
import {
    EV_BLUR, EV_FOCUS, EV_HOTKEY, EV_QUIT, EV_RESIZE, EV_TICK,
} from "../window/coreEvents.cp";
import { WindowInfo } from "../window/core.cp";
import { LiveRelayoutSlot } from "../window/shell.cp";
import {
    ACTIVE_WAIT_MS, CHANNEL_WAKE_EVENT_KIND, ClosePolicy, DEGRADED_FD_WAIT_MS,
    FD_WAKE_EVENT_KIND, PER_WINDOW_EVENT_CAP, QUIT_APP, QuitPolicy, kindClosePolicy,
} from "./spec.cp";
import { Wakeup } from "./session.cp";
import { winIdEql } from "./sinks.cp";
import {
    AppQuitState, AppRunner, CarriedChange, CarriedWake, HostVisibility, LiveAt,
    LiveEvery, LiveFd, LiveHotkey, PendingShell, PendingShellTag, QuitSource,
    ShellCommit, ShellCommitTag, StepPhase, WindowlessLater, slotEffectiveNowNs,
} from "./runner.cp";

fn findLiveEvery(everies: &ManagedVec<LiveEvery>, name: []const u8): usize? {
    let i: usize = 0;
    while (i < everies.len) : (i += 1) { if (std.mem.eql(u8, everies.buf[i].name.asSlice(), name)) return i; } return null;
}

fn findLiveAt(ats: &ManagedVec<LiveAt>, name: []const u8): usize? {
    let i: usize = 0;
    while (i < ats.len) : (i += 1) { if (std.mem.eql(u8, ats.buf[i].name.asSlice(), name)) return i; } return null;
}
/// Strongly-typed multi-window turn driver operating on `*AppRunner<WinId, Msg>`.
pub struct RunnerLoop<WinId, Msg> {
    tag: u8 = 0,
    // Step & Present Turn Phase
    static fn beginStep(r: *AppRunner<WinId, Msg>, host: auto): usize?!RaiiColError {
        r.shell_then_step = false;
        r.cur_slot = 0;
        r.phase = StepPhase.Stepping;
        return RunnerLoop<WinId, Msg>.advanceStepSlot(r, host);
    }
    static fn advanceStepSlot(r: *AppRunner<WinId, Msg>, host: auto): usize?!RaiiColError {
        while (r.cur_slot < r.live.len) {
            const ix = r.cur_slot;
            if (!r.live.buf[ix].session.hasWork()
                && !r.live.buf[ix].opened_this_turn
                && !r.live.buf[ix].sh.hasPendingSubmit())
            {
                if (r.live.buf[ix].needsDisarm()) * = r.live.buf[ix].present(host, FrameKind.Idle)?;
                r.cur_slot += 1;
                continue;
            }
            let is_rebuild = false;
            switch (r.live.buf[ix].session.scene.pending) { .Rebuild => is_rebuild = true, else => {} }
            const need_draw = r.live.buf[ix].session.dirty
                || r.live.buf[ix].opened_this_turn
                || is_rebuild;
            if (need_draw) {
                r.phase = StepPhase.StepDraw;
                return ix;
            }
            const kind = r.live.buf[ix].session.scene.pending;
            r.live.buf[ix].session.scene.pending = FrameKind.Idle;
            r.live.buf[ix].session.dirty = false;
            r.live.buf[ix].opened_this_turn = false;
            r.live.buf[ix].session.scene.frame_seq += 1;
            * = r.live.buf[ix].present(host, kind)?;
            r.stats.frames_presented += 1;
            if (r.live.buf[ix].session.isQuit()) r.quit_flag = true;
            r.cur_slot += 1;
        }
        r.phase = StepPhase.Idle;
        return null;
    }
    static fn afterStepDraw(r: *AppRunner<WinId, Msg>, host: auto): usize?!RaiiColError {
        if (r.phase != StepPhase.StepDraw || r.cur_slot >= r.live.len) {
            r.phase = StepPhase.Idle;
            return null;
        }
        const ix = r.cur_slot;
        const kind = r.live.buf[ix].session.scene.pending;
        r.live.buf[ix].session.scene.pending = FrameKind.Idle;
        r.live.buf[ix].session.dirty = false;
        r.live.buf[ix].opened_this_turn = false;
        r.live.buf[ix].session.scene.frame_seq += 1;
        * = r.live.buf[ix].present(host, kind)?;
        r.stats.frames_presented += 1;
        if (r.live.buf[ix].session.isQuit()) r.quit_flag = true;
        r.cur_slot += 1;
        r.phase = StepPhase.Stepping;
        return RunnerLoop<WinId, Msg>.advanceStepSlot(r, host);
    }
    static fn checkQuitAfterStep(r: &AppRunner<WinId, Msg>): bool {
        if (r.quit_flag) return true;
        if (r.had_any_window && r.live.len == 0 && r.quit_policy == QuitPolicy.LastWindowClosed) { return r.sh.quit_msg == null; }
        return false;
    }
    // Timers (`every` / `at`), FD Wakes, Channel Wakes & Hotkeys Reconciliation
    static fn reconcileShellTimers(r: *AppRunner<WinId, Msg>): void ! RaiiColError {
        const now = r.nowNs();
        let i: usize = r.everies.len;
        while (i > 0) {
            i -= 1;
            let keep = false;
            let di: usize = 0;
            while (di < r.sh.everies.len) : (di += 1) {
                const d = r.sh.everies.buf[di];
                if (std.mem.eql(u8, r.everies.buf[i].name.asSlice(), r.sh.nameSlice(d.name_off, d.name_len))) { keep = true; break; }
            }
            if (!keep) { r.everies.buf[i].deinit(); * = r.everies.swapRemove(i); } } let di: usize = 0;
        while (di < r.sh.everies.len) : (di += 1) {
            const d = r.sh.everies.buf[di];
            const name_key = r.sh.nameSlice(d.name_off, d.name_len);
            if (ix := findLiveEvery(&r.everies, name_key)) {
                if (r.everies.buf[ix].interval_ns != d.interval_ns) {
                    r.everies.buf[ix].interval_ns = d.interval_ns;
                    r.everies.buf[ix].next_due_ns = now +| d.interval_ns;
                }
            } else {
                let name_buf = OwnedBytes.init(r.alloc);
                let ok = false;
                defer if (!ok) name_buf.deinit();
                if (name_key.len > 0) name_buf.appendSlice(name_key)?;
                r.everies.reserve(1)?;
                r.everies.appendAssumeCapacity(LiveEvery{ name: move name_buf, interval_ns: d.interval_ns, next_due_ns: now +| d.interval_ns });
                ok = true;
            }
        }
        let ai: usize = r.ats.len;
        while (ai > 0) {
            ai -= 1;
            let keep = false;
            di = 0;
            while (di < r.sh.ats.len) : (di += 1) {
                const d = r.sh.ats.buf[di];
                if (std.mem.eql(u8, r.ats.buf[ai].name.asSlice(), r.sh.nameSlice(d.name_off, d.name_len))) { keep = true; break; }
            }
            if (!keep) { r.ats.buf[ai].deinit(); * = r.ats.swapRemove(ai); } } di = 0;
        while (di < r.sh.ats.len) : (di += 1) {
            const d = r.sh.ats.buf[di];
            const name_key = r.sh.nameSlice(d.name_off, d.name_len);
            if (ix := findLiveAt(&r.ats, name_key)) {
                if (r.ats.buf[ix].deadline_ns != d.deadline_ns) {
                    r.ats.buf[ix].deadline_ns = d.deadline_ns;
                    r.ats.buf[ix].fired = false;
                }
            } else {
                let name_buf = OwnedBytes.init(r.alloc);
                let ok = false;
                defer if (!ok) name_buf.deinit();
                if (name_key.len > 0) name_buf.appendSlice(name_key)?;
                r.ats.reserve(1)?;
                r.ats.appendAssumeCapacity(LiveAt{ name: move name_buf, deadline_ns: d.deadline_ns, fired: false });
                ok = true;
            }
        }
        if (r.sh.quit_msg == null) r.quit_fired = false;
    }
    static fn reconcileHotkeys(r: *AppRunner<WinId, Msg>, host: auto): void ! RaiiColError {
        let hi: usize = 0;
        while (hi < r.hotkeys.len) {
            let keep = false;
            let di: usize = 0;
            while (di < r.sh.hotkeys.len) : (di += 1) {
                const d = r.sh.hotkeys.buf[di];
                if (d.hotkey_id == r.hotkeys.buf[hi].hotkey_id
                    && d.key_code == r.hotkeys.buf[hi].key_code
                    && d.mods.cmd == r.hotkeys.buf[hi].mods.cmd
                    && d.mods.shift == r.hotkeys.buf[hi].mods.shift
                    && d.mods.opt == r.hotkeys.buf[hi].mods.opt
                    && d.mods.ctrl == r.hotkeys.buf[hi].mods.ctrl)
                {
                    keep = true;
                    break;
                }
            }
            if (!keep) {
                if (r.hotkeys.buf[hi].host_seq != 0) {
                    if (ix := r.findSlotBySeq(r.hotkeys.buf[hi].host_seq)) {
                        * = r.live.buf[ix].sh.unregisterHotkey(host, r.hotkeys.buf[hi].hotkey_id);
                    }
                }
                * = r.hotkeys.swapRemove(hi);
            } else { hi += 1; }
        }
        let di: usize = 0;
        while (di < r.sh.hotkeys.len) : (di += 1) {
            const d = r.sh.hotkeys.buf[di];
            let found: usize? = null;
            let j: usize = 0;
            while (j < r.hotkeys.len) : (j += 1) { if (r.hotkeys.buf[j].hotkey_id == d.hotkey_id) { found = j; break; } }
            if (ix := found) {
                if (r.hotkeys.buf[ix].host_seq == 0 && r.live.len > 0) {
                    if (r.live.buf[0].sh.registerHotkey(host, d.hotkey_id, d.key_code, d.mods)?) {
                        r.hotkeys.buf[ix].host_seq = r.live.buf[0].seq;
                    }
                }
            } else {
                let hseq: u64 = 0;
                if (r.live.len > 0) {
                    if (r.live.buf[0].sh.registerHotkey(host, d.hotkey_id, d.key_code, d.mods)?) hseq = r.live.buf[0].seq;
                }
                r.hotkeys.push(LiveHotkey{ hotkey_id: d.hotkey_id, key_code: d.key_code, mods: d.mods, host_seq: hseq })?;
            }
        }
    }
    static fn isWakeCarried(r: &AppRunner<WinId, Msg>, cw: CarriedWake): bool {
        let i: usize = 0;
        while (i < r.carried_wakes.len) : (i += 1) { if (r.carried_wakes.buf[i].eql(cw)) return true; } return false;
    }
    static fn reconcileWakes(r: *AppRunner<WinId, Msg>, host: auto): void ! RaiiColError {
        RunnerLoop<WinId, Msg>.reconcileShellTimers(r)?;
        RunnerLoop<WinId, Msg>.reconcileHotkeys(r, host)?;
        let degraded = false;
        let fi: usize = 0;
        while (fi < r.fds.len) {
            let keep = false;
            let di: usize = 0;
            while (di < r.sh.fds.len) : (di += 1) { if (r.sh.fds.buf[di].fd == r.fds.buf[fi].fd) { keep = true; break; } }
            if (!keep) {
                if (w := r.fds.buf[fi].watch) { let mut_w = w; mut_w.close(host); } * = r.fds.swapRemove(fi);
            } else {
                let rearm_failed = false;
                if (r.fds.buf[fi].fired_last && !RunnerLoop<WinId, Msg>.isWakeCarried(r, CarriedWake{ fd: r.fds.buf[fi].fd })) {
                    r.fds.buf[fi].fired_last = false;
                    if (w := r.fds.buf[fi].watch) { if (!w.rearm(host)) rearm_failed = true; } } if (rearm_failed) {
                    if (w := r.fds.buf[fi].watch) { let mut_w = w; mut_w.close(host); } r.fds.buf[fi].watch = null;
                    r.fds.buf[fi].host_seq = 0;
                    r.fds.buf[fi].fired_last = false;
                }
                fi += 1;
            }
        }
        let di: usize = 0;
        while (di < r.sh.fds.len) : (di += 1) {
            const decl = r.sh.fds.buf[di];
            let found: usize? = null;
            let j: usize = 0;
            while (j < r.fds.len) : (j += 1) { if (r.fds.buf[j].fd == decl.fd) { found = j; break; } } if (ix := found) {
                if (r.fds.buf[ix].watch == null && !RunnerLoop<WinId, Msg>.isWakeCarried(r, CarriedWake{ fd: decl.fd })) {
                    if (r.live.len > 0) {
                        const w = r.live.buf[0].sh.watchFd(host, decl.fd, FD_WAKE_EVENT_KIND);
                        if (w != null) { r.fds.buf[ix].host_seq = r.live.buf[0].seq; } else { degraded = true; }
                        r.fds.buf[ix].watch = w;
                    } else { degraded = true; }
                }
            } else {
                if (r.live.len > 0) {
                    const w = r.live.buf[0].sh.watchFd(host, decl.fd, FD_WAKE_EVENT_KIND);
                    const hseq: u64 = if (w != null) r.live.buf[0].seq else 0;
                    if (w == null) degraded = true;
                    r.fds.push(LiveFd{ fd: decl.fd, host_seq: hseq, watch: w, fired_last: false })?;
                } else {
                    degraded = true;
                    r.fds.push(LiveFd{ fd: decl.fd, host_seq: 0, watch: null, fired_last: false })?;
                }
            }
        }
        r.degraded_fd = degraded;
    }
    static fn computeWaitMs(r: &AppRunner<WinId, Msg>): u64 {
        if (r.wake_now_flag || r.sh.wakeup().isNow() || !r.channel_queue.isEmpty()) return 0;
        let cap = if (r.degraded_fd && DEGRADED_FD_WAIT_MS < r.idle_wait_ms) DEGRADED_FD_WAIT_MS else r.idle_wait_ms;
        if (r.live.len > 1 && cap > ACTIVE_WAIT_MS) cap = ACTIVE_WAIT_MS;
        const now = r.nowNs();
        let best = r.sh.wakeup().waitMs(now, cap);
        let i: usize = 0;
        while (i < r.live.len) : (i += 1) {
            if (r.live.buf[i].session.hasWork() || r.live.buf[i].sh.hasPendingSubmit()) return 0;
            if ((r.live.buf[i].session.scene.wantsFrameNow() || r.live.buf[i].needsDisarm()) && ACTIVE_WAIT_MS < best) best = ACTIVE_WAIT_MS;
            if (deadline_ns := r.live.buf[i].session.scene.nextDeadlineNs()) {
                const eff_now = slotEffectiveNowNs(r.live.buf[i].session.nowNs(), r.host_clock_ns, r.live.buf[i].isOpen());
                const dw = Wakeup.at(deadline_ns).waitMs(eff_now, best);
                if (dw < best) best = dw;
            }
        }
        let ei: usize = 0;
        while (ei < r.everies.len) : (ei += 1) {
            const dw = Wakeup.at(r.everies.buf[ei].next_due_ns).waitMs(now, best);
            if (dw < best) best = dw;
        }
        let ai: usize = 0;
        while (ai < r.ats.len) : (ai += 1) {
            if (!r.ats.buf[ai].fired) {
                const d = r.ats.buf[ai].deadline_ns;
                if (d <= now) return 0;
                const dw = Wakeup.at(d).waitMs(now, best);
                if (dw < best) best = dw;
            }
        }
        let wli: usize = 0;
        while (wli < r.windowless_later.len) : (wli += 1) {
            const d = r.windowless_later.buf[wli].due_ns;
            if (d <= now) return 0;
            const dw = Wakeup.at(d).waitMs(now, best);
            if (dw < best) best = dw;
        }
        return best;
    }
    // Carried State, Pending Shell Queue & Commit Helpers
    static fn fdFired(r: &AppRunner<WinId, Msg>, fd: i32): bool {
        let i: usize = 0;
        while (i < r.fired_fds.len) : (i += 1) { if (r.fired_fds.buf[i] == fd) return true; } return false;
    }
    static fn commitQueuedOrInflight(r: &AppRunner<WinId, Msg>, probe: ShellCommit): bool {
        if (r.shell_commit.matchesKey(probe)) return true;
        let i: usize = 0;
        while (i < r.pending_shell.len) : (i += 1) {
            if (r.pending_shell.buf[i].tag == PendingShellTag.Msg && r.pending_shell.buf[i].commit.matchesKey(probe)) return true;
        }
        return false;
    }
    static fn fdQueuedOrInflight(r: &AppRunner<WinId, Msg>, fd: i32): bool {
        return RunnerLoop<WinId, Msg>.fdFired(r, fd) || RunnerLoop<WinId, Msg>.commitQueuedOrInflight(r, ShellCommit.fdCommit(fd));
    }
    static fn lookupFdMsgIdx(r: &AppRunner<WinId, Msg>, fd: i32): usize? {
        let i: usize = 0;
        while (i < r.sh.fds.len) : (i += 1) { if (r.sh.fds.buf[i].fd == fd) return r.sh.fds.buf[i].msg_idx; } return null;
    }
    static fn lookupChannelMsgIdx(r: &AppRunner<WinId, Msg>, ch_id: u32): usize? {
        let i: usize = 0;
        while (i < r.sh.channels.len) : (i += 1) { if (r.sh.channels.buf[i].channel_id == ch_id) return r.sh.channels.buf[i].msg_idx; }
        return null;
    }
    static fn lookupHotkeyMsgIdx(r: &AppRunner<WinId, Msg>, hk_id: u32): usize? {
        let i: usize = 0;
        while (i < r.sh.hotkeys.len) : (i += 1) { if (r.sh.hotkeys.buf[i].hotkey_id == hk_id) return r.sh.hotkeys.buf[i].msg_idx; }
        return null;
    }
    static fn carryFdWake(r: *AppRunner<WinId, Msg>, seq: u64, fd: i32): void ! RaiiColError {
        let fi: usize = 0;
        while (fi < r.fds.len) : (fi += 1) {
            if (r.fds.buf[fi].fd == fd && (r.fds.buf[fi].host_seq == 0 || r.fds.buf[fi].host_seq == seq)) {
                r.fds.buf[fi].fired_last = false;
                const cw = CarriedWake{ fd: fd };
                if (!RunnerLoop<WinId, Msg>.isWakeCarried(r, cw)) r.carried_wakes.push(cw)?;
            }
        }
    }
    static fn commitFdWake(r: *AppRunner<WinId, Msg>, fd: i32): void ! RaiiColError {
        let fi: usize = 0;
        while (fi < r.fds.len) : (fi += 1) { if (r.fds.buf[fi].fd == fd) { r.fds.buf[fi].fired_last = true; break; } }
        let write: usize = 0;
        let ci: usize = 0;
        while (ci < r.carried_wakes.len) : (ci += 1) {
            if (r.carried_wakes.buf[ci].fd != fd) {
                if (write != ci) r.carried_wakes.buf[write] = r.carried_wakes.buf[ci];
                write += 1;
            }
        }
        r.carried_wakes.truncate(write);
        if (!RunnerLoop<WinId, Msg>.fdFired(r, fd)) { r.fired_fds.push(fd)?; r.stats.fds_fired += 1; }
    }
    static fn commitAllCarriedWakes(r: *AppRunner<WinId, Msg>): void ! RaiiColError {
        let ci: usize = 0;
        while (ci < r.carried_wakes.len) : (ci += 1) {
            const fd = r.carried_wakes.buf[ci].fd;
            let fi: usize = 0;
            while (fi < r.fds.len) : (fi += 1) {
                if (r.fds.buf[fi].fd == fd) {
                    r.fds.buf[fi].fired_last = true;
                    if (!RunnerLoop<WinId, Msg>.fdFired(r, fd)) r.fired_fds.push(fd)?;
                    break;
                }
            }
        }
        r.carried_wakes.clearRetainingCapacity();
    }
    static fn pruneCarriedWakes(r: *AppRunner<WinId, Msg>): bool {
        let write: usize = 0;
        let ci: usize = 0;
        while (ci < r.carried_wakes.len) : (ci += 1) {
            const fd = r.carried_wakes.buf[ci].fd;
            let live_fd = false;
            let fi: usize = 0;
            while (fi < r.fds.len) : (fi += 1) { if (r.fds.buf[fi].fd == fd) { live_fd = true; break; } }
            if (live_fd) { if (write != ci) r.carried_wakes.buf[write] = r.carried_wakes.buf[ci]; write += 1; }
        }
        r.carried_wakes.truncate(write);
        return write > 0;
    }
    static fn queueCarriedWakes(r: *AppRunner<WinId, Msg>): void ! RaiiColError {
        let ci: usize = 0;
        while (ci < r.carried_wakes.len) {
            const fd = r.carried_wakes.buf[ci].fd;
            if (RunnerLoop<WinId, Msg>.fdFired(r, fd)) { RunnerLoop<WinId, Msg>.commitFdWake(r, fd)?; continue; }
            let has_fd = false;
            let fi: usize = 0;
            while (fi < r.fds.len) : (fi += 1) { if (r.fds.buf[fi].fd == fd) { has_fd = true; break; } }
            if (!has_fd) { * = r.carried_wakes.swapRemove(ci); continue; }
            if (midx := RunnerLoop<WinId, Msg>.lookupFdMsgIdx(r, fd)) {
                if (!RunnerLoop<WinId, Msg>.fdQueuedOrInflight(r, fd)) {
                    r.pending_shell.push(PendingShell<Msg>.msgItem(0, ShellCommit.fdCommit(fd), r.sh.msgs.buf[midx]))?;
                }
                ci += 1;
            } else { RunnerLoop<WinId, Msg>.commitFdWake(r, fd)?; }
        }
    }
    static fn surfaceDegradedWakes(r: *AppRunner<WinId, Msg>): void ! RaiiColError {
        if (!r.degraded_fd) return;
        let fi: usize = 0;
        while (fi < r.fds.len) : (fi += 1) {
            const fd = r.fds.buf[fi].fd;
            if (r.fds.buf[fi].watch == null && !RunnerLoop<WinId, Msg>.isWakeCarried(r, CarriedWake{ fd: fd })) {
                if (!RunnerLoop<WinId, Msg>.fdQueuedOrInflight(r, fd)) {
                    if (midx := RunnerLoop<WinId, Msg>.lookupFdMsgIdx(r, fd)) {
                        r.pending_shell.push(PendingShell<Msg>.msgItem(0, ShellCommit.fdCommit(fd), r.sh.msgs.buf[midx]))?;
                    } else { RunnerLoop<WinId, Msg>.commitFdWake(r, fd)?; }
                }
            }
        }
    }
    static fn drainChannelWakeQueue(r: *AppRunner<WinId, Msg>): void ! RaiiColError {
        while (ev := r.channel_queue.popFront()) {
            if (midx := RunnerLoop<WinId, Msg>.lookupChannelMsgIdx(r, ev.channel_id)) {
                if (!RunnerLoop<WinId, Msg>.commitQueuedOrInflight(r, ShellCommit.channelCommit(ev.channel_id))) {
                    r.pending_shell.push(PendingShell<Msg>.msgItem(0, ShellCommit.channelCommit(ev.channel_id), r.sh.msgs.buf[midx]))?;
                    r.stats.channels_fired += 1;
                }
            }
        }
    }
    static fn fireDueShellTimers(r: *AppRunner<WinId, Msg>, now: u64): void ! RaiiColError {
        let di: usize = 0;
        while (di < r.sh.everies.len) : (di += 1) {
            const d = r.sh.everies.buf[di];
            const t = findLiveEvery(&r.everies, r.sh.nameSlice(d.name_off, d.name_len)) ?? continue;
            const due = r.everies.buf[t].next_due_ns;
            if (now < due || RunnerLoop<WinId, Msg>.commitQueuedOrInflight(r, ShellCommit.every(t, due))) continue;
            const interval = r.everies.buf[t].interval_ns;
            const new_due_ns: u64 = if (interval > 0) (due +| (((now - due) / interval +| 1) *| interval)) else due;
            r.pending_shell.push(PendingShell<Msg>.msgItem(0, ShellCommit.every(t, new_due_ns), r.sh.msgs.buf[d.msg_idx]))?;
        }
        let ai: usize = 0;
        while (ai < r.sh.ats.len) : (ai += 1) {
            const d = r.sh.ats.buf[ai];
            const t = findLiveAt(&r.ats, r.sh.nameSlice(d.name_off, d.name_len)) ?? continue;
            if (!r.ats.buf[t].fired && now >= r.ats.buf[t].deadline_ns
                && !RunnerLoop<WinId, Msg>.commitQueuedOrInflight(r, ShellCommit.at(t, d.deadline_ns)))
            { r.pending_shell.push(PendingShell<Msg>.msgItem(0, ShellCommit.at(t, d.deadline_ns), r.sh.msgs.buf[d.msg_idx]))?; }
        }
    }
    static fn queueDueWindowlessLater(r: *AppRunner<WinId, Msg>, now: u64): void ! RaiiColError {
        let i: usize = 0;
        while (i < r.windowless_later.len) : (i += 1) {
            const id = r.windowless_later.buf[i].id;
            if (now >= r.windowless_later.buf[i].due_ns
                && !RunnerLoop<WinId, Msg>.commitQueuedOrInflight(r, ShellCommit.windowlessLater(id)))
            {
                r.pending_shell.push(PendingShell<Msg>.msgItem(0, ShellCommit.windowlessLater(id), r.windowless_later.buf[i].msg))?;
            }
        }
    }
    static fn pushChangeSince(r: *AppRunner<WinId, Msg>, seq: u64, info: WindowInfo, fallback: WindowInfo?): void ! RaiiColError {
        let prev = fallback;
        let found_pending = false;
        let i: usize = r.pending_shell.len;
        while (i > 0) {
            i -= 1;
            if (r.pending_shell.buf[i].tag == PendingShellTag.Change && r.pending_shell.buf[i].seq == seq) {
                prev = r.pending_shell.buf[i].info;
                found_pending = true;
                break;
            }
        }
        if (!found_pending && r.shell_commit.tag == ShellCommitTag.Change && r.shell_commit.seq == seq) prev = r.shell_commit.info;
        let same = false;
        if (p := prev) { same = p.eql(info); } if (!same) r.pending_shell.push(PendingShell<Msg>.changeItem(seq, info))?;
    }
    static fn queueWindowChangeFor(r: *AppRunner<WinId, Msg>, host: auto, ix: usize): void ! RaiiColError {
        if (ix >= r.live.len || !r.live.buf[ix].has_change) return;
        RunnerLoop<WinId, Msg>.pushChangeSince(r, r.live.buf[ix].seq, r.slotWindowInfo(host, ix), r.live.buf[ix].last_info)?;
    }
    static fn queueWindowChanges(r: *AppRunner<WinId, Msg>, host: auto): void ! RaiiColError {
        let i: usize = 0;
        while (i < r.live.len) : (i += 1) { RunnerLoop<WinId, Msg>.queueWindowChangeFor(r, host, i)?; }
    }
    static fn carryChange(r: *AppRunner<WinId, Msg>, seq: u64, info: WindowInfo): void ! RaiiColError {
        let i: usize = r.carried_changes.len;
        while (i > 0) {
            i -= 1;
            if (r.carried_changes.buf[i].seq == seq) { if (r.carried_changes.buf[i].info.eql(info)) return; break; }
        }
        r.carried_changes.push(CarriedChange{ seq: seq, info: info })?;
    }
    static fn pruneCarriedChanges(r: *AppRunner<WinId, Msg>): bool {
        let write: usize = 0;
        let ci: usize = 0;
        while (ci < r.carried_changes.len) : (ci += 1) {
            const cc = r.carried_changes.buf[ci];
            let keep = false;
            if (ix := r.findSlotBySeq(cc.seq)) { if (r.live.buf[ix].has_change) keep = true; }
            if (keep) { if (write != ci) r.carried_changes.buf[write] = cc; write += 1; } } r.carried_changes.truncate(write);
        return write > 0;
    }
    static fn queueCarriedChanges(r: *AppRunner<WinId, Msg>): void ! RaiiColError {
        let ci: usize = 0;
        while (ci < r.carried_changes.len) : (ci += 1) {
            RunnerLoop<WinId, Msg>.pushChangeSince(r, r.carried_changes.buf[ci].seq, r.carried_changes.buf[ci].info, null)?;
        }
        r.carried_changes.clearRetainingCapacity();
    }
    static fn liveCloseMsgIdx(r: &AppRunner<WinId, Msg>, ix: usize): usize? {
        let di: usize = 0;
        while (di < r.sh.items.len) : (di += 1) {
            if (winIdEql(r.sh.items.buf[di].id, r.live.buf[ix].id)) return r.sh.items.buf[di].close_msg;
        }
        return null;
    }
    static fn carryCloseSeq(r: *AppRunner<WinId, Msg>, seq: u64): void ! RaiiColError {
        let i: usize = 0;
        while (i < r.carried_closes.len) : (i += 1) { if (r.carried_closes.buf[i] == seq) return; } r.carried_closes.push(seq)?;
    }
    static fn pruneCarriedCloses(r: *AppRunner<WinId, Msg>): bool {
        let write: usize = 0;
        let ci: usize = 0;
        while (ci < r.carried_closes.len) : (ci += 1) {
            const seq = r.carried_closes.buf[ci];
            let keep = false;
            if (ix := r.findSlotBySeq(seq)) { if (RunnerLoop<WinId, Msg>.liveCloseMsgIdx(r, ix) != null) keep = true; }
            if (keep) { if (write != ci) r.carried_closes.buf[write] = seq; write += 1; } } r.carried_closes.truncate(write);
        return write > 0;
    }
    static fn queueCarriedCloses(r: *AppRunner<WinId, Msg>): void ! RaiiColError {
        let ci: usize = 0;
        while (ci < r.carried_closes.len) : (ci += 1) {
            const seq = r.carried_closes.buf[ci];
            if (ix := r.findSlotBySeq(seq)) {
                if (midx := RunnerLoop<WinId, Msg>.liveCloseMsgIdx(r, ix)) {
                    if (!RunnerLoop<WinId, Msg>.commitQueuedOrInflight(r, ShellCommit.close(seq))) {
                        r.pending_shell.push(PendingShell<Msg>.msgItem(seq, ShellCommit.close(seq), r.sh.msgs.buf[midx]))?;
                    }
                }
            }
        }
        r.carried_closes.clearRetainingCapacity();
    }
    static fn queueOnQuitOnce(r: *AppRunner<WinId, Msg>): bool ! RaiiColError {
        if (r.quit_fired || r.quit_queued) return false;
        if (qidx := r.sh.quit_msg) {
            r.quit_queued = true;
            r.pending_shell.push(PendingShell<Msg>.msgItem(0, ShellCommit.quit(), r.sh.msgs.buf[qidx]))?;
            return true;
        }
        return false;
    }
    static fn handleQuitRequest(r: *AppRunner<WinId, Msg>, source: QuitSource): bool ! RaiiColError {
        if (r.quit_policy == QuitPolicy.Explicit && source != QuitSource.App) return false;
        if (r.sh.quit_msg != null) {
            const queued = RunnerLoop<WinId, Msg>.queueOnQuitOnce(r)?;
            if ((queued || r.quit_queued) && source == QuitSource.App) r.app_quit = AppQuitState.Queued;
            return false;
        }
        if (r.quit_policy == QuitPolicy.LastWindowClosed) {
            if (source == QuitSource.SoleAsk) return false;
            r.quit_flag = true;
            return true;
        }
        r.quit_req = true;
        return false;
    }
    static fn commitInflightShell(r: *AppRunner<WinId, Msg>): void ! RaiiColError {
        const c = r.shell_commit;
        r.shell_commit = ShellCommit.none();
        r.shell_on_window = false;
        switch (c.tag) {
            .None, .Close, .Hotkey => {},
            .Change => { if (ix := r.findSlotBySeq(c.seq)) { r.live.buf[ix].last_info = c.info; r.stats.changes_delivered += 1; } },
            .Quit => { r.quit_queued = false; r.app_quit = AppQuitState.Idle; r.quit_fired = true; r.carried_quit_seq = 0; },
            .Every => { if (c.idx < r.everies.len) { r.everies.buf[c.idx].next_due_ns = c.time_ns; r.stats.timers_fired += 1; } },
            .At => { if (c.idx < r.ats.len && r.ats.buf[c.idx].deadline_ns == c.time_ns) { r.ats.buf[c.idx].fired = true; r.stats.timers_fired += 1; } },
            .Fd => { RunnerLoop<WinId, Msg>.commitFdWake(r, c.fd)?; },
            .Channel => { r.fired_channels.push(c.id_u32)?; },
            .WindowlessLater => {
                let wi: usize = 0;
                while (wi < r.windowless_later.len) : (wi += 1) {
                    if (r.windowless_later.buf[wi].id == c.later_id) { * = r.windowless_later.orderedRemove(wi); break; }
                }
            },
        }
        r.windowless_later_floor = r.windowless_later.len;
    }
    static fn finishQuitShell(r: *AppRunner<WinId, Msg>) {
        r.pending_shell.clearRetainingCapacity();
        r.clearCarriedOnQuit();
        r.quit_flag = true;
        r.shell_then_step = false;
        r.phase = StepPhase.Idle;
    }
    static fn finishQuitRoute(r: *AppRunner<WinId, Msg>): void ! RaiiColError {
        RunnerLoop<WinId, Msg>.commitAllCarriedWakes(r)?;
        r.quit_queued = false;
        RunnerLoop<WinId, Msg>.finishQuitShell(r);
    }
    // Multi-Window Polling, Event Routing & Due-Timer Synthesis
    static fn ensureEvBuf(r: *AppRunner<WinId, Msg>, win_count: usize): void ! RaiiColError {
        const want = win_count * (PER_WINDOW_EVENT_CAP + 1);
        const z = HostEvent{ kind: 0, mods: 0, a: 0, b: 0, t_ns: 0 };
        if (want > r.ev_buf.len) {
            r.ev_buf.reserve(want - r.ev_buf.len)?;
            while (r.ev_buf.len < want) { r.ev_buf.appendAssumeCapacity(z); }
        }
    }
    static fn hasTickCovering(r: &AppRunner<WinId, Msg>, seq: u64, limit: usize, min_ns: u64): bool {
        let k: usize = 0;
        while (k < limit && k < r.ev_win.len) : (k += 1) {
            if (r.ev_win.buf[k] == seq && r.ev_buf.buf[k].kind == EV_TICK && r.ev_buf.buf[k].t_ns >= min_ns) return true;
        }
        return false;
    }
    static fn queueDueTimerTicks(r: *AppRunner<WinId, Msg>, host_now: u64, polled_n: usize): void ! RaiiColError {
        r.noteHostNow(host_now);
        let wi: usize = 0;
        while (wi < r.live.len) : (wi += 1) {
            if (!r.live.buf[wi].isOpen()) continue;
            const s_now = r.live.buf[wi].session.nowNs();
            const eff_now = if (host_now > s_now) host_now else s_now;
            if (next_d := r.live.buf[wi].session.scene.nextDeadlineNs()) {
                if (next_d <= eff_now) {
                    const seq = r.live.buf[wi].seq;
                    const cover_ns = if (s_now > next_d) s_now else next_d;
                    if (!RunnerLoop<WinId, Msg>.hasTickCovering(r, seq, polled_n, cover_ns) && r.ev_n < r.ev_buf.len) {
                        r.ev_buf.buf[r.ev_n] = HostEvent{ kind: EV_TICK, mods: 0, a: 0, b: 0, t_ns: eff_now };
                        r.ev_win.push(seq)?;
                        r.ev_n += 1;
                    }
                }
            }
        }
    }
    static fn preserveEvTail(r: *AppRunner<WinId, Msg>): void ! RaiiColError {
        const limit = if (r.ev_n < r.ev_win.len) r.ev_n else r.ev_win.len;
        let k = r.ev_i;
        let write: usize = 0;
        while (k < limit) : (k += 1) {
            const ev = r.ev_buf.buf[k];
            const seq = r.ev_win.buf[k];
            if (ev.kind == FD_WAKE_EVENT_KIND) {
                RunnerLoop<WinId, Msg>.carryFdWake(r, seq, ev.a)?;
            } else {
                if (write != k) { r.ev_buf.buf[write] = ev; r.ev_win.buf[write] = seq; } write += 1;
            }
        }
        r.ev_win.truncate(write);
        r.ev_i = 0;
        r.ev_n = write;
    }
    static fn pollAll(r: *AppRunner<WinId, Msg>, host: auto): void ! RaiiColError {
        r.fired_fds.clearRetainingCapacity();
        r.fired_channels.clearRetainingCapacity();
        r.quit_req = false;
        const has_carried_wakes = RunnerLoop<WinId, Msg>.pruneCarriedWakes(r);
        const has_carried_closes = RunnerLoop<WinId, Msg>.pruneCarriedCloses(r);
        const has_carried_changes = RunnerLoop<WinId, Msg>.pruneCarriedChanges(r);
        const has_carried_quit = r.carried_quit_seq != 0 || r.app_quit == AppQuitState.Carried;
        if (r.ev_i < r.ev_n || has_carried_wakes || has_carried_closes || has_carried_changes || has_carried_quit) {
            RunnerLoop<WinId, Msg>.surfaceDegradedWakes(r)?;
            RunnerLoop<WinId, Msg>.drainChannelWakeQueue(r)?;
            if (has_carried_changes && !r.quit_flag) RunnerLoop<WinId, Msg>.queueCarriedChanges(r)?;
            r.phase = StepPhase.Routing;
            return;
        }
        r.ev_win.clearRetainingCapacity();
        r.ev_i = 0;
        r.ev_n = 0;
        const wait_ms = RunnerLoop<WinId, Msg>.computeWaitMs(r);
        r.wake_now_flag = false;
        const wn = r.live.len;
        if (wn > 0) {
            RunnerLoop<WinId, Msg>.ensureEvBuf(r, wn)?;
            r.live_handles.clearRetainingCapacity();
            r.live_parked.clearRetainingCapacity();
            if (wn > 1) {
                let pi: usize = 0;
                while (pi < wn) : (pi += 1) {
                    const h = r.live.buf[pi].hostHandle();
                    r.live_handles.push(h)?;
                    if (h != 0) {
                        const slot_snap = LiveRelayoutSlot{
                            host_handle: h, vw: r.live.buf[pi].session.scene.vw, vh: r.live.buf[pi].session.scene.vh,
                            now_ns: r.live.buf[pi].session.nowNs(), frames: r.live.buf[pi].session.scene.frame_seq,
                            animating: r.live.buf[pi].session.scene.wantsFrameNow(),
                            has_later: r.live.buf[pi].session.scene.later.len > 0,
                        };
                        if (r.live_pool.park(slot_snap)?) r.live_parked.push(pi)?;
                    }
                }
            }
            let wi: usize = 0;
            while (wi < wn) : (wi += 1) {
                const start = r.ev_n;
                const w_ms: u64 = if (wi == 0) wait_ms else 0;
                const ni = r.live.buf[wi].sh.poll(host, w_ms, r.ev_buf.buf[start .. start + PER_WINDOW_EVENT_CAP]);
                if (ni == PER_WINDOW_EVENT_CAP) r.wake_now_flag = true;
                const seq = r.live.buf[wi].seq;
                let k: usize = 0;
                while (k < ni) : (k += 1) { r.ev_win.push(seq)?; } r.ev_n = start + ni;
            }
            while (r.live_parked.len > 0) { * = r.live_parked.pop(); * = r.live_pool.unparkLast(); }
        }
        RunnerLoop<WinId, Msg>.surfaceDegradedWakes(r)?;
        RunnerLoop<WinId, Msg>.drainChannelWakeQueue(r)?;
        if (r.host_clock_ns > 0) RunnerLoop<WinId, Msg>.queueDueTimerTicks(r, r.host_clock_ns, r.ev_n)?;
        r.phase = StepPhase.Routing;
    }
    static fn routePolledEvents(r: *AppRunner<WinId, Msg>, host: auto): void ! RaiiColError {
        const on_macos = @import("builtin").os.tag == .macos;
        while (r.ev_i < r.ev_n) {
            let ev = r.ev_buf.buf[r.ev_i];
            const seq = r.ev_win.buf[r.ev_i];
            r.ev_i += 1;
            r.stats.events_routed += 1;
            if (ev.t_ns > r.last_now_ns) r.last_now_ns = ev.t_ns;
            if (ev.kind == FD_WAKE_EVENT_KIND) { RunnerLoop<WinId, Msg>.carryFdWake(r, seq, ev.a)?; continue; }
            if (ev.kind == CHANNEL_WAKE_EVENT_KIND) { r.channel_queue.post(ev.a as u32, ev.b as u64, ev.t_ns)?; continue; }
            if (ev.kind == EV_HOTKEY) {
                const hk_id: u32 = ev.a as u32;
                if (midx := RunnerLoop<WinId, Msg>.lookupHotkeyMsgIdx(r, hk_id)) {
                    r.pending_shell.push(PendingShell<Msg>.msgItem(seq, ShellCommit.hotkeyCommit(hk_id), r.sh.msgs.buf[midx]))?;
                    r.stats.hotkeys_routed += 1;
                }
                continue;
            }
            if (ev.kind == EV_QUIT && (ev.mods & QUIT_APP) != 0) {
                if (RunnerLoop<WinId, Msg>.handleQuitRequest(r, QuitSource.App)?) { RunnerLoop<WinId, Msg>.finishQuitRoute(r)?; return; }
                continue;
            }
            const ix = r.findSlotBySeq(seq) ?? continue;
            if (ev.kind == EV_QUIT) {
                const wid = r.live.buf[ix].id;
                const slot_seq = r.live.buf[ix].seq;
                if (midx := RunnerLoop<WinId, Msg>.liveCloseMsgIdx(r, ix)) {
                    if (on_macos && !r.headless) { r.live.buf[ix].pending_reveal = false; r.live.buf[ix].host_vis = HostVisibility.Unknown; }
                    if (!RunnerLoop<WinId, Msg>.commitQueuedOrInflight(r, ShellCommit.close(slot_seq))) {
                        r.pending_shell.push(PendingShell<Msg>.msgItem(slot_seq, ShellCommit.close(slot_seq), r.sh.msgs.buf[midx]))?;
                    }
                    continue;
                }
                switch (kindClosePolicy(r.live.buf[ix].spec.kind)) {
                    .Close => {
                        if (r.closeLiveSlot(host, ix)) {
                            r.markClosedByUser(wid)?;
                            if (r.live.len == 0 && RunnerLoop<WinId, Msg>.handleQuitRequest(r, QuitSource.LastWindow)?) {
                                RunnerLoop<WinId, Msg>.finishQuitRoute(r)?;
                                return;
                            }
                        }
                    },
                    .Hide => {
                        r.live.buf[ix].hidden_by_user = true;
                        r.live.buf[ix].sh.setVisible(host, false);
                        r.live.buf[ix].pending_reveal = false;
                        r.live.buf[ix].host_vis = HostVisibility.Hidden;
                    },
                    .Ask => {
                        if (on_macos && !r.headless) { r.live.buf[ix].host_vis = HostVisibility.Unknown; r.live.buf[ix].pending_reveal = false; }
                        if (r.live.len == 1 && r.quit_policy == QuitPolicy.Ask) * = RunnerLoop<WinId, Msg>.handleQuitRequest(r, QuitSource.SoleAsk)?;
                    },
                }
                continue;
            }
            if (ev.kind != EV_TICK && ev.t_ns == 0 && r.live.buf[ix].isOpen() && r.host_clock_ns > 0) ev.t_ns = r.host_clock_ns;
            if (!r.live.buf[ix].session.acceptsTick(ev)) continue;
            if (ev.t_ns > 0) r.live.buf[ix].session.syncClock(ev.t_ns);
            if (ev.kind == EV_FOCUS) {
                let fi: usize = 0;
                while (fi < r.live.len) : (fi += 1) { r.live.buf[fi].focused = (fi == ix); }
                RunnerLoop<WinId, Msg>.queueWindowChangeFor(r, host, ix)?;
            } else if (ev.kind == EV_BLUR) {
                r.live.buf[ix].focused = false;
                RunnerLoop<WinId, Msg>.queueWindowChangeFor(r, host, ix)?;
            } else if (ev.kind == EV_RESIZE) {
                r.live.buf[ix].session.applyViewport(ev.a as f32, ev.b as f32);
                if (r.live.buf[ix].has_change) RunnerLoop<WinId, Msg>.queueWindowChangeFor(r, host, ix)?;
            } else if (ev.kind == EV_TICK) {
                let due_msgs = ManagedVec<Msg>.init(r.alloc);
                defer due_msgs.deinit();
                * = r.live.buf[ix].session.scene.drainDueLater(r.live.buf[ix].session.nowNs(), *due_msgs)?;
                let dm_i: usize = 0;
                while (dm_i < due_msgs.len) : (dm_i += 1) {
                    r.pending_shell.push(PendingShell<Msg>.msgItem(seq, ShellCommit.none(), due_msgs.buf[dm_i]))?;
                }
            }
            const tr = r.live.buf[ix].sh.core.input.processHostEvent(ev, NO_KEY, "", on_macos)?;
            if (tr.hover_changed || tr.focus_changed || tr.click_fired || tr.has_drag
                || tr.scroll_fired || tr.ime_preedit_changed || tr.ime_committed || tr.resize_fired)
            { r.live.buf[ix].session.invalidate(); }
        }
        r.syncOpenClocks();
        RunnerLoop<WinId, Msg>.queueCarriedCloses(r)?;
        RunnerLoop<WinId, Msg>.queueCarriedWakes(r)?;
        RunnerLoop<WinId, Msg>.drainChannelWakeQueue(r)?;
        if (r.app_quit == AppQuitState.Carried) {
            r.app_quit = AppQuitState.Idle;
            r.carried_quit_seq = 0;
            if (!r.quit_flag && RunnerLoop<WinId, Msg>.handleQuitRequest(r, QuitSource.App)?) { RunnerLoop<WinId, Msg>.finishQuitRoute(r)?; return; }
        } else if (r.carried_quit_seq != 0) {
            r.carried_quit_seq = 0;
            * = RunnerLoop<WinId, Msg>.queueOnQuitOnce(r)?;
        }
        if (!r.quit_flag) {
            * = RunnerLoop<WinId, Msg>.pruneCarriedChanges(r);
            RunnerLoop<WinId, Msg>.queueCarriedChanges(r)?;
            RunnerLoop<WinId, Msg>.queueWindowChanges(r, host)?;
            const now = r.nowNs();
            RunnerLoop<WinId, Msg>.queueDueWindowlessLater(r, now)?;
            RunnerLoop<WinId, Msg>.fireDueShellTimers(r, now)?;
        }
        r.shell_then_step = false;
        r.phase = StepPhase.Shell;
    }
    // Shell Command Dispatch, Windowless Effects & Abort Recovery
    static fn dispatchMsgOnSlot(r: *AppRunner<WinId, Msg>, ix: usize, initial_msg: Msg, state: auto, update_fn: auto): void ! RaiiColError {
        const floor = r.live.buf[ix].session.cmdFloor();
        r.shell_cmd_floor = floor;
        let next_opt: Msg? = initial_msg;
        while (cur := next_opt) {
            let sink = r.live.buf[ix].session.takeCmds();
            update_fn(state, cur, *sink);
            r.live.buf[ix].session.queueCmds(move sink)?;
            next_opt = r.live.buf[ix].session.nextSend(floor)?;
            if (r.live.buf[ix].session.isQuit()) { r.quit_flag = true; break; } } r.invalidateOthers(ix);
    }
    static fn dispatchMsgWindowless(r: *AppRunner<WinId, Msg>, initial_msg: Msg, state: auto, update_fn: auto): void ! RaiiColError {
        let next_opt: Msg? = initial_msg;
        while (cur := next_opt) {
            r.shell_cmd_buf.clear();
            update_fn(state, cur, *r.shell_cmd_buf);
            let i: usize = r.shell_cmd_buf.items.len;
            while (i > 0) { i -= 1; r.shell_eff_q.push(r.shell_cmd_buf.items.buf[i])?; } r.shell_cmd_buf.clear();
            next_opt = null;
            while (eff := r.shell_eff_q.pop()) {
                switch (eff.kind) {
                    .Send => { if (m := eff.msg) { next_opt = m; break; } },
                    .After => {
                        if (m := eff.msg) {
                            const lid = r.next_later_id;
                            r.next_later_id += 1;
                            r.windowless_later.push(WindowlessLater<Msg>{ id: lid, due_ns: r.nowNs() +| eff.delay_ns, msg: m })?;
                        }
                    },
                    .Quit => { r.shell_eff_q.clearRetainingCapacity(); RunnerLoop<WinId, Msg>.finishQuitShell(r); return; },
                    else => {},
                }
            }
        }
    }
    static fn drainPendingShell(r: *AppRunner<WinId, Msg>, host: auto, state: auto, shell_fn: auto, update_fn: auto): void ! RaiiColError {
        while (r.pending_shell.len > 0) {
            if (r.quit_flag) break;
            const item = r.pending_shell.orderedRemove(0) ?? break;
            if (item.tag == PendingShellTag.Change) {
                const ix = r.findSlotBySeq(item.seq) ?? continue;
                if (prev := r.live.buf[ix].last_info) { if (prev.eql(item.info)) continue; } r.cur_slot = ix;
                r.phase = StepPhase.ShellProbe;
                r.shell_probe_change = CarriedChange{ seq: item.seq, info: item.info };
                r.sh.beginChangeProbe(r.slotId(ix), item.info);
                shell_fn(state, *r.sh);
                r.shell_probe_change = null;
                if (msg := r.sh.finishProbe()) {
                    r.shell_dirty = true;
                    r.shell_commit = ShellCommit.change(item.seq, item.info);
                    r.shell_on_window = true;
                    RunnerLoop<WinId, Msg>.dispatchMsgOnSlot(r, ix, msg, state, update_fn)?;
                    RunnerLoop<WinId, Msg>.commitInflightShell(r)?;
                } else { r.live.buf[ix].last_info = item.info; }
                continue;
            }
            const msg = item.msg ?? continue;
            r.shell_dirty = true;
            const target = if (item.seq != 0) r.findSlotBySeq(item.seq) else r.frontSlot();
            if (ix := target) {
                r.cur_slot = ix;
                r.shell_on_window = true;
                r.shell_commit = item.commit;
                r.phase = StepPhase.Shell;
                RunnerLoop<WinId, Msg>.dispatchMsgOnSlot(r, ix, msg, state, update_fn)?;
                RunnerLoop<WinId, Msg>.commitInflightShell(r)?;
                if (r.live.buf[ix].session.isQuit()) { RunnerLoop<WinId, Msg>.finishQuitShell(r); return; }
            } else if (item.seq != 0) {
                if (item.commit.tag == ShellCommitTag.Quit) r.quit_queued = false;
                continue;
            } else {
                r.shell_on_window = false;
                r.shell_commit = item.commit;
                r.phase = StepPhase.Shell;
                r.windowless_later_floor = r.windowless_later.len;
                RunnerLoop<WinId, Msg>.dispatchMsgWindowless(r, msg, state, update_fn)?;
                RunnerLoop<WinId, Msg>.commitInflightShell(r)?;
                if (r.quit_flag) return;
            }
        }
        * = host;
        r.phase = StepPhase.Idle;
    }
    static fn abortTurn(r: *AppRunner<WinId, Msg>): void ! RaiiColError {
        * = r.sh.finishProbe();
        if (r.shell_commit.tag == ShellCommitTag.Close) RunnerLoop<WinId, Msg>.carryCloseSeq(r, r.shell_commit.seq)?;
        let pi: usize = 0;
        while (pi < r.pending_shell.len) : (pi += 1) {
            const it = r.pending_shell.buf[pi];
            if (it.tag == PendingShellTag.Msg && it.commit.tag == ShellCommitTag.Close) RunnerLoop<WinId, Msg>.carryCloseSeq(r, it.commit.seq)?;
        }
        if (r.app_quit == AppQuitState.Queued) {
            r.app_quit = AppQuitState.Carried;
        } else if (r.app_quit != AppQuitState.Carried && r.live.len == 1 && r.quit_policy == QuitPolicy.Ask) {
            if (RunnerLoop<WinId, Msg>.commitQueuedOrInflight(r, ShellCommit.quit())) r.carried_quit_seq = r.live.buf[0].seq;
        }
        if (r.shell_commit.tag == ShellCommitTag.Change) RunnerLoop<WinId, Msg>.carryChange(r, r.shell_commit.seq, r.shell_commit.info)?;
        if (r.phase == StepPhase.ShellProbe) { if (cc := r.shell_probe_change) RunnerLoop<WinId, Msg>.carryChange(r, cc.seq, cc.info)?; }
        let ci: usize = 0;
        while (ci < r.pending_shell.len) : (ci += 1) {
            const it = r.pending_shell.buf[ci];
            if (it.tag == PendingShellTag.Change) RunnerLoop<WinId, Msg>.carryChange(r, it.seq, it.info)?;
        }
        r.shell_probe_change = null;
        if (r.phase == StepPhase.Shell && r.shell_on_window && r.cur_slot < r.live.len) {
            r.live.buf[r.cur_slot].session.abortCmds(r.shell_cmd_floor);
            r.live.buf[r.cur_slot].session.invalidate();
            r.invalidateOthers(r.cur_slot);
        } else if (r.phase == StepPhase.Shell && !r.shell_on_window) { r.windowless_later.truncate(r.windowless_later_floor); }
        RunnerLoop<WinId, Msg>.preserveEvTail(r)?;
        r.pending_shell.clearRetainingCapacity();
        r.shell_commit = ShellCommit.none();
        r.shell_on_window = false;
        r.quit_queued = false;
        r.shell_eff_q.clearRetainingCapacity();
        r.shell_dirty = false;
        r.shell_then_step = false;
        r.post_route = false;
        r.phase = StepPhase.Idle;
        r.windowless_later_floor = r.windowless_later.len;
    }
    // High-Level Multi-Window Turn Drivers (`Runner.next`, `run`)
    static fn nextTurn(r: *AppRunner<WinId, Msg>, host: auto, state: auto, shell_fn: auto, draw_fn: auto, update_fn: auto): bool ! RaiiColError {
        if (r.shouldExit()) return false;
        r.stats.turns += 1;
        let retries: u8 = 0;
        while (true) {
            r.post_route = false;
            r.shell_dirty = false;
            r.sh.clear();
            shell_fn(state, *r.sh);
            r.reconcileWindows(host)?;
            * = RunnerLoop<WinId, Msg>.pruneCarriedChanges(r);
            RunnerLoop<WinId, Msg>.queueCarriedChanges(r)?;
            RunnerLoop<WinId, Msg>.queueWindowChanges(r, host)?;
            RunnerLoop<WinId, Msg>.drainPendingShell(r, host, state, shell_fn, update_fn)?;
            if (r.shouldExit()) return false;
            if (r.shell_dirty) {
                r.shell_dirty = false;
                if (retries < 4) { retries += 1; continue; } r.wakeNow();
            }
            break;
        }
        let draw_slot = RunnerLoop<WinId, Msg>.beginStep(r, host)?;
        while (slot := draw_slot) {
            draw_fn(r.slotId(slot), state, *r.live.buf[slot].session);
            draw_slot = RunnerLoop<WinId, Msg>.afterStepDraw(r, host)?;
        }
        if (RunnerLoop<WinId, Msg>.checkQuitAfterStep(r)) return false;
        if (!r.quit_flag && r.had_any_window && r.live.len == 0
            && (r.quit_policy == QuitPolicy.LastWindowClosed || r.quit_policy == QuitPolicy.Ask))
        {
            if (RunnerLoop<WinId, Msg>.queueOnQuitOnce(r)?) {
                RunnerLoop<WinId, Msg>.drainPendingShell(r, host, state, shell_fn, update_fn)?;
                if (r.shouldExit()) return false;
            }
        }
        RunnerLoop<WinId, Msg>.reconcileWakes(r, host)?;
        r.post_route = true;
        RunnerLoop<WinId, Msg>.pollAll(r, host)?;
        RunnerLoop<WinId, Msg>.routePolledEvents(r, host)?;
        if (!r.shouldExit()) RunnerLoop<WinId, Msg>.drainPendingShell(r, host, state, shell_fn, update_fn)?;
        return !r.shouldExit();
    }
    static fn runLoop(r: *AppRunner<WinId, Msg>, host: auto, state: auto, max_turns: u64, shell_fn: auto, draw_fn: auto, update_fn: auto): u64 ! RaiiColError {
        let executed: u64 = 0;
        while (max_turns == 0 || executed < max_turns) {
            const keep_going = RunnerLoop<WinId, Msg>.nextTurn(r, host, state, shell_fn, draw_fn, update_fn)?;
            executed += 1;
            if (!keep_going) break;
        }
        return executed;
    }
}
