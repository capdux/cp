// Origin: Ported from _ref/blood/pkg/ui/app/sinks.blood (MIT, anomalyco/blood, commit 302a713fa5f2)
// Reusable per-turn declarative `Shell<WinId, Msg>` sink passed into `shell(state, *sh)`.
// Backing buffers retain capacity across turns so steady-state frames allocate zero heap bytes.
// Supports windows, close/change/quit hooks, repeating `every`, one-shot `at`, `fd`, channel
// wakeup, global hotkey, and immediate `frame` / `frameRate` sinks. Pure Safe CP Strict-RAII.
import std from "std";
import { ManagedVec, OwnedBytes, RaiiColError } from "cap:col";
import { Mods } from "../text/editCore.cp";
import { WindowInfo } from "../window/core.cp";
import { WindowSpec } from "./spec.cp";
import { FrameRate, Wakeup } from "./session.cp";

// Internal Per-Turn Declaration Records (`sinks.blood`)

pub struct WinDecl<WinId> {
    id: WinId,
    title_off: usize = 0,
    title_len: usize = 0,
    spec: WindowSpec = WindowSpec{},
    close_msg: usize? = null,
    has_change: bool = false,
}

pub struct EveryDecl {
    name_off: usize = 0,
    name_len: usize = 0,
    interval_ns: u64 = 1,
    msg_idx: usize = 0,
}

pub struct AtDecl {
    name_off: usize = 0,
    name_len: usize = 0,
    deadline_ns: u64 = 0,
    msg_idx: usize = 0,
}

pub struct FdDecl {
    fd: i32 = -1,
    msg_idx: usize = 0,
}
/// Cross-thread channel wake subscription declared through `Shell.channelWake`.
pub struct ChannelWakeDecl {
    channel_id: u32 = 0,
    msg_idx: usize = 0,
}
/// Global hotkey subscription declared through `Shell.hotkey`.
pub struct HotkeyDecl {
    hotkey_id: u32 = 0,
    key_code: u32 = 0,
    mods: Mods = Mods{},
    msg_idx: usize = 0,
}

pub enum ShellProbeTag: u8 { None = 0, Change = 1, }
/// Reusable per-turn declarative sink passed into `shell(state, *sh)`.
/// `onClose` and `onChange` attach to the most recently declared `window` / `windowWith` in the
/// current turn, remaining attached across app-wide `onQuit`, `every`, `at`, `fd`, `channelWake`,
/// `hotkey`, and `frame` declarations; `onQuit` is app-scoped, not window-scoped.
pub struct Shell<WinId, Msg> {
    items: ManagedVec<WinDecl<WinId> >,
    title_bytes: OwnedBytes,
    name_bytes: OwnedBytes,
    msgs: ManagedVec<Msg>,
    quit_msg: usize? = null,
    everies: ManagedVec<EveryDecl>,
    ats: ManagedVec<AtDecl>,
    fds: ManagedVec<FdDecl>,
    channels: ManagedVec<ChannelWakeDecl>,
    hotkeys: ManagedVec<HotkeyDecl>,
    hint: Wakeup = Wakeup.Idle,
    frame_rate: FrameRate = FrameRate.Auto,
    last_win: usize? = null,
    probe_tag: ShellProbeTag = ShellProbeTag.None,
    probe_target_id: WinId? = null,
    probe_info: WindowInfo = WindowInfo{},
    probe_win: WinId? = null,
    probe_reply: Msg? = null,
    static fn init(alloc: std.mem.Allocator): Shell<WinId, Msg> {
        return Shell<WinId, Msg>{
            items: ManagedVec<WinDecl<WinId> >.init(alloc),
            title_bytes: OwnedBytes.init(alloc),
            name_bytes: OwnedBytes.init(alloc),
            msgs: ManagedVec<Msg>.init(alloc),
            everies: ManagedVec<EveryDecl>.init(alloc),
            ats: ManagedVec<AtDecl>.init(alloc),
            fds: ManagedVec<FdDecl>.init(alloc),
            channels: ManagedVec<ChannelWakeDecl>.init(alloc),
            hotkeys: ManagedVec<HotkeyDecl>.init(alloc),
        };
    }
    /// Clears all per-turn declarations while retaining backing capacity for the next turn.
    fn clear(*_) {
        _.items.clearRetainingCapacity();
        _.title_bytes.clearRetainingCapacity();
        _.name_bytes.clearRetainingCapacity();
        _.msgs.clearRetainingCapacity();
        _.quit_msg = null;
        _.everies.clearRetainingCapacity();
        _.ats.clearRetainingCapacity();
        _.fds.clearRetainingCapacity();
        _.channels.clearRetainingCapacity();
        _.hotkeys.clearRetainingCapacity();
        _.hint = Wakeup.Idle;
        _.frame_rate = FrameRate.Auto;
        _.last_win = null;
        _.probe_tag = ShellProbeTag.None;
        _.probe_target_id = null;
        _.probe_win = null;
        _.probe_reply = null;
    }
    fn len(): usize { return _.items.len; }
    fn titleCap(): usize { return _.title_bytes.capacity(); }
    fn wakeup(): Wakeup { return _.hint; }
    fn frameRateHint(): FrameRate { return _.frame_rate; }
    fn fdLen(): usize { return _.fds.len; }
    fn everyLen(): usize { return _.everies.len; }
    fn atLen(): usize { return _.ats.len; }
    fn channelLen(): usize { return _.channels.len; }
    fn hotkeyLen(): usize { return _.hotkeys.len; }
    fn isProbing(): bool { return _.probe_tag != ShellProbeTag.None; }
    /// Starts a change probe for window `id` without clearing already-declared sinks.
    fn beginChangeProbe(*_, id: WinId, info: WindowInfo) {
        _.probe_tag = ShellProbeTag.Change;
        _.probe_target_id = id;
        _.probe_info = info;
        _.probe_win = null;
        _.probe_reply = null;
    }
    /// Ends the active change probe and returns the message produced by `onChange`, if any.
    fn finishProbe(*_): Msg? {
        _.probe_tag = ShellProbeTag.None;
        _.probe_target_id = null;
        _.probe_win = null;
        const out = _.probe_reply;
        _.probe_reply = null;
        return out;
    }
    fn pushMsg(*_, msg: Msg): usize ! RaiiColError {
        const idx = _.msgs.len;
        _.msgs.push(msg)?;
        return idx;
    }
    /// Slice view of the title bytes for declared window `idx`.
    fn titleSlice(idx: usize): []const u8 {
        if (idx >= _.items.len) return "";
        const d = _.items.buf[idx];
        const raw = _.title_bytes.asSlice();
        if (d.title_off > raw.len || d.title_len > raw.len - d.title_off) return "";
        return raw[d.title_off .. d.title_off + d.title_len];
    }
    /// Slice view of `name_len` bytes at `name_off` in the internal timer name buffer.
    fn nameSlice(off: usize, n: usize): []const u8 {
        const raw = _.name_bytes.asSlice();
        if (off > raw.len || n > raw.len - off) return "";
        return raw[off .. off + n];
    }
    /// Declares a window keyed by `id` with `title` and `spec` (last write wins for duplicate `id`).
    fn windowWith(*_, id: WinId, title: []const u8, spec: WindowSpec): void ! RaiiColError {
        if (_.probe_tag == ShellProbeTag.Change) {
            _.probe_win = id;
            if (pid := _.probe_target_id) { if (winIdEql(id, pid)) _.probe_reply = null; } return;
        }
        if (_.probe_tag != ShellProbeTag.None) {
            _.probe_win = id;
            return;
        }
        const off = _.title_bytes.len;
        if (title.len > 0) _.title_bytes.appendSlice(title)?;
        let j: usize = 0;
        while (j < _.items.len) : (j += 1) {
            if (winIdEql(_.items.buf[j].id, id)) {
                _.items.buf[j].title_off = off;
                _.items.buf[j].title_len = title.len;
                _.items.buf[j].spec = spec;
                _.items.buf[j].close_msg = null;
                _.items.buf[j].has_change = false;
                _.last_win = j;
                return;
            }
        }
        _.items.push(WinDecl<WinId>{
            id: id,
            title_off: off,
            title_len: title.len,
            spec: spec,
        })?;
        _.last_win = _.items.len - 1;
    }
    /// Shorthand declaring a standard dark window keyed by `id` with `title` and size `(w, h)`.
    fn window(*_, id: WinId, title: []const u8, w: f32, h: f32): void ! RaiiColError {
        _.windowWith(id, title, WindowSpec.standard(w, h))?;
    }
    /// Attaches a close message to the most recently declared window in this turn.
    fn onClose(*_, msg: Msg): void ! RaiiColError {
        if (_.probe_tag != ShellProbeTag.None) return;
        if (ix := _.last_win) {
            if (ix < _.items.len) {
                const m = _.pushMsg(msg)?;
                _.items.buf[ix].close_msg = m;
            }
        }
    }
    /// Attaches a window-change callback to the most recently declared window, or answers an active probe.
    fn onChange(*_, make_msg: fn (WindowInfo) Msg) {
        if (_.probe_tag == ShellProbeTag.Change) {
            if (pid := _.probe_target_id) {
                if (wid := _.probe_win) {
                    if (winIdEql(wid, pid)) { _.probe_reply = make_msg(_.probe_info); } } } return;
        }
        if (_.probe_tag != ShellProbeTag.None) return;
        if (ix := _.last_win) {
            if (ix < _.items.len) { _.items.buf[ix].has_change = true; }
        }
    }
    /// Declares the app-scoped message sent on quit (`QuitPolicy.LastWindowClosed`, `.Ask`, or `QUIT_APP`).
    fn onQuit(*_, msg: Msg): void ! RaiiColError {
        if (_.probe_tag != ShellProbeTag.None) return;
        const m = _.pushMsg(msg)?;
        _.quit_msg = m;
    }
    /// Declares a repeating timer named `name` firing every `interval_ns` nanoseconds (min 1 ns).
    fn every(*_, name: []const u8, interval_ns_in: u64, msg: Msg): void ! RaiiColError {
        if (_.probe_tag != ShellProbeTag.None) return;
        const interval_ns: u64 = if (interval_ns_in == 0) 1 else interval_ns_in;
        const m = _.pushMsg(msg)?;
        let j: usize = 0;
        while (j < _.everies.len) : (j += 1) {
            const d = _.everies.buf[j];
            if (std.mem.eql(u8, name, _.nameSlice(d.name_off, d.name_len))) {
                _.everies.buf[j].interval_ns = interval_ns;
                _.everies.buf[j].msg_idx = m;
                return;
            }
        }
        const off = _.name_bytes.len;
        if (name.len > 0) _.name_bytes.appendSlice(name)?;
        _.everies.push(EveryDecl{ name_off: off, name_len: name.len, interval_ns: interval_ns, msg_idx: m })?;
    }
    /// Declares a one-shot timer named `name` due at monotonic `deadline_ns`.
    fn at(*_, name: []const u8, deadline_ns: u64, msg: Msg): void ! RaiiColError {
        if (_.probe_tag != ShellProbeTag.None) return;
        const m = _.pushMsg(msg)?;
        let j: usize = 0;
        while (j < _.ats.len) : (j += 1) {
            const d = _.ats.buf[j];
            if (std.mem.eql(u8, name, _.nameSlice(d.name_off, d.name_len))) {
                _.ats.buf[j].deadline_ns = deadline_ns;
                _.ats.buf[j].msg_idx = m;
                return;
            }
        }
        const off = _.name_bytes.len;
        if (name.len > 0) _.name_bytes.appendSlice(name)?;
        _.ats.push(AtDecl{ name_off: off, name_len: name.len, deadline_ns: deadline_ns, msg_idx: m })?;
    }
    /// Declares a read-readiness wake on `fd`, sending `msg` (last write wins per `fd`).
    fn fd(*_, fd_num: i32, msg: Msg): void ! RaiiColError {
        if (_.probe_tag != ShellProbeTag.None) return;
        const m = _.pushMsg(msg)?;
        let j: usize = 0;
        while (j < _.fds.len) : (j += 1) {
            if (_.fds.buf[j].fd == fd_num) {
                _.fds.buf[j].msg_idx = m;
                return;
            }
        }
        _.fds.push(FdDecl{ fd: fd_num, msg_idx: m })?;
    }
    /// Declares a cross-thread channel wakeup sink keyed by `channel_id`.
    fn channelWake(*_, channel_id: u32, msg: Msg): void ! RaiiColError {
        if (_.probe_tag != ShellProbeTag.None) return;
        const m = _.pushMsg(msg)?;
        let j: usize = 0;
        while (j < _.channels.len) : (j += 1) {
            if (_.channels.buf[j].channel_id == channel_id) {
                _.channels.buf[j].msg_idx = m;
                return;
            }
        }
        _.channels.push(ChannelWakeDecl{ channel_id: channel_id, msg_idx: m })?;
    }
    /// Declares a global desktop hotkey routed to `msg` when `EV_HOTKEY` fires with `hotkey_id`.
    fn hotkey(*_, hotkey_id: u32, key_code: u32, mods: Mods, msg: Msg): void ! RaiiColError {
        if (_.probe_tag != ShellProbeTag.None) return;
        const m = _.pushMsg(msg)?;
        let j: usize = 0;
        while (j < _.hotkeys.len) : (j += 1) {
            if (_.hotkeys.buf[j].hotkey_id == hotkey_id) {
                _.hotkeys.buf[j].key_code = key_code;
                _.hotkeys.buf[j].mods = mods;
                _.hotkeys.buf[j].msg_idx = m;
                return;
            }
        }
        _.hotkeys.push(HotkeyDecl{ hotkey_id: hotkey_id, key_code: key_code, mods: mods, msg_idx: m })?;
    }
    /// Requests an immediate wake on the next turn.
    fn frame(*_) { if (_.probe_tag != ShellProbeTag.None) return; _.hint = Wakeup.Now; }
    /// Hints desired display refresh-rate tier for the current turn.
    fn setFrameRate(*_, rate: FrameRate) {
        if (_.probe_tag != ShellProbeTag.None) return;
        _.frame_rate = FrameRate.join(_.frame_rate, rate);
    }
    fn deinit(*_) {
        _.items.deinit();
        _.title_bytes.deinit();
        _.name_bytes.deinit();
        _.msgs.deinit();
        _.everies.deinit();
        _.ats.deinit();
        _.fds.deinit();
        _.channels.deinit();
        _.hotkeys.deinit();
    }
    ~init() { _.deinit(); }
}
/// Equality helper supporting both primitive `WinId` (integers/enums) and structs with `.eql()`.
pub fn winIdEql(a: auto, b: auto): bool {
    const T = @typeOf(a);
    const info = @typeInfo(T);
    switch (info) {
        .@"struct" => {
            if (@hasDecl(T, "eql")) return a.eql(b);
            return std.meta.eql(a, b);
        },
        else => return a == b,
    }
}
