// Origin: Ported from _ref/blood/pkg/ui/session/session.blood, _ref/blood/pkg/ui/session/wakeup.blood, _ref/blood/pkg/ui/handoff/contract.blood, _ref/blood/pkg/ui/handoff/handoff.blood (MIT, anomalyco/blood, commit 302a713fa5f2)
// Portable `Wakeup` & `FrameRate` scheduling hints, `Effect<Msg>` / `Cmds<Msg>` command sink,
// `SceneState<Msg>` & `Session<Msg>` per-window runtime state, BUI1 wire-format `HandoffWriter` /
// `HandoffReader` reload/handoff codec, and `CrossWindowHandoff` transfer coordinator. Pure Safe CP Strict-RAII.
import std from "std";
import { ManagedVec, OwnedBytes, RaiiColError } from "cap:col";
import { isValidUtf8 } from "cap:unicode";
import { HostEvent, Id, NO_KEY, isFiniteF32, nonnegF32 } from "../gpu/abi.cp";
import { Cause, FrameKind } from "../slab/slab.cp";
import {
    Clock, MorphSnapshot, MotionPref, StyleKey, StyleTarget, resumeMorphSnapshot, sampleFinite,
} from "../motion/track.cp";
import { AuthorityChange } from "../routing/authority.cp";
import { EV_TICK } from "../window/coreEvents.cp";

export { StyleKey, StyleTarget, MorphSnapshot, sampleFinite, resumeMorphSnapshot };

// Portable `Wakeup` & `FrameRate` Scheduling Hints (`session/wakeup.blood`)
/// Earliest moment a host must wake to run the next UI step.
pub enum Wakeup {
    /// No animation, transition, or scheduled timer is pending; sleep until an external event.
    Idle,
    /// Wake no later than monotonic `deadline_ns` (nanoseconds on the scene's host clock).
    At: u64,
    /// Wake immediately for the next frame or pending redraw.
    Now,
    static fn idle(): Wakeup { return Wakeup.Idle; }
    static fn at(deadline_ns: u64): Wakeup { return Wakeup{ .At = deadline_ns }; }
    static fn now(): Wakeup { return Wakeup.Now; }
    fn isNow(): bool { switch (_) { .Now => return true, else => return false } }
    fn isIdle(): bool { switch (_) { .Idle => return true, else => return false } }
    fn eql(other: Wakeup): bool {
        switch (_) {
            .Idle => return other.isIdle(),
            .Now => return other.isNow(),
            .At a => switch (other) { .At b => return a == b, else => return false },
        }
    }
    /// Returns the earlier of two wakeups (`Now` < earlier `At` < later `At` < `Idle`).
    static fn join(a: Wakeup, b: Wakeup): Wakeup {
        switch (a) {
            .Now => return Wakeup.Now,
            .Idle => return b,
            .At da => switch (b) {
                .Now => return Wakeup.Now,
                .Idle => return Wakeup{ .At = da },
                .At db => return Wakeup{ .At = if (da < db) da else db },
            },
        }
    }
    /// Converts a wakeup into a poll timeout in milliseconds (rounded up so deadlines never wake
    /// early and busy-spin), clamped to `idle_ms`.
    fn waitMs(now_ns: u64, idle_ms: u64): u64 {
        switch (_) {
            .Now => return 0,
            .Idle => return idle_ms,
            .At deadline_ns => {
                if (deadline_ns <= now_ns) return 0;
                const rem = deadline_ns - now_ns;
                const ms = (rem - 1) / 1_000_000 + 1;
                return if (ms < idle_ms) ms else idle_ms;
            },
        }
    }
}
/// Desired display refresh-rate tier while a scene is actively animating.
pub enum FrameRate {
    Auto,
    Low,
    Normal,
    High,
    Fixed: f32,
    static fn fixed(hz: f32): FrameRate { return FrameRate{ .Fixed = hz }; }
    fn clean(): FrameRate {
        switch (_) {
            .Fixed hz => return if (isFiniteF32(hz) && hz > 0.0) FrameRate{ .Fixed = hz } else FrameRate.Auto,
            else => return _,
        }
    }
    fn eql(other: FrameRate): bool {
        switch (_) {
            .Auto => switch (other) { .Auto => return true, else => return false },
            .Low => switch (other) { .Low => return true, else => return false },
            .Normal => switch (other) { .Normal => return true, else => return false },
            .High => switch (other) { .High => return true, else => return false },
            .Fixed a => switch (other) { .Fixed b => return a == b, else => return false },
        }
    }
    /// Returns the higher-demand of two frame-rate hints.
    static fn join(a: FrameRate, b: FrameRate): FrameRate {
        const x = a.clean();
        const y = b.clean();
        switch (x) {
            .High => return FrameRate.High,
            .Auto => return y,
            .Low => switch (y) {
                .Auto, .Low => return FrameRate.Low,
                .Normal => return FrameRate.Normal,
                .High => return FrameRate.High,
                .Fixed hz => return if (hz > 30.0) FrameRate{ .Fixed = hz } else FrameRate.Low,
            },
            .Normal => switch (y) {
                .Auto, .Low, .Normal => return FrameRate.Normal,
                .High => return FrameRate.High,
                .Fixed hz => return if (hz > 60.0) FrameRate{ .Fixed = hz } else FrameRate.Normal,
            },
            .Fixed hx => switch (y) {
                .Auto => return FrameRate{ .Fixed = hx },
                .Low => return if (hx > 30.0) FrameRate{ .Fixed = hx } else FrameRate.Low,
                .Normal => return if (hx > 60.0) FrameRate{ .Fixed = hx } else FrameRate.Normal,
                .High => return FrameRate.High,
                .Fixed hy => return FrameRate{ .Fixed = if (hx >= hy) hx else hy },
            },
        }
    }
}

// Portable `Effect<Msg>`, `Cmds<Msg>` & `LaterTimer<Msg>`
/// Kind of side effect emitted by an application `update` handler into `Cmds<Msg>`.
pub enum EffectKind: u8 { Send = 0, After = 1, Focus = 2, Animate = 3, Quit = 4, Fullscreen = 5, Authority = 6, FrameRateHint = 7, }
/// One queued command effect emitted by `update` into `Cmds<Msg>`.
pub struct Effect<Msg> {
    kind: EffectKind = EffectKind.Quit,
    msg: Msg? = null,
    delay_ns: u64 = 0,
    focus_id: Id = NO_KEY,
    animate_ns: u64 = 0,
    authority: AuthorityChange? = null,
    frame_rate: FrameRate = FrameRate.Auto,
    static fn send(msg: Msg): Effect<Msg> {
        return Effect<Msg>{ kind: EffectKind.Send, msg: msg };
    }
    static fn after(delay_ns: u64, msg: Msg): Effect<Msg> {
        return Effect<Msg>{ kind: EffectKind.After, msg: msg, delay_ns: delay_ns };
    }
    static fn focus(id: Id): Effect<Msg> {
        return Effect<Msg>{ kind: EffectKind.Focus, focus_id: id };
    }
    static fn animate(duration_ns: u64): Effect<Msg> {
        return Effect<Msg>{ kind: EffectKind.Animate, animate_ns: duration_ns };
    }
    static fn quit(): Effect<Msg> {
        return Effect<Msg>{ kind: EffectKind.Quit };
    }
    static fn fullscreen(): Effect<Msg> {
        return Effect<Msg>{ kind: EffectKind.Fullscreen };
    }
    static fn authorityChange(change: AuthorityChange): Effect<Msg> {
        return Effect<Msg>{ kind: EffectKind.Authority, authority: change };
    }
    static fn frameRateHint(rate: FrameRate): Effect<Msg> {
        return Effect<Msg>{ kind: EffectKind.FrameRateHint, frame_rate: rate };
    }
}
/// Reusable FIFO command sink passed to `update` callbacks (`mut cmds: *Cmds<Msg>`).
pub struct Cmds<Msg> {
    items: ManagedVec<Effect<Msg> >,
    static fn init(alloc: std.mem.Allocator): Cmds<Msg> {
        return Cmds<Msg>{ items: ManagedVec<Effect<Msg> >.init(alloc) };
    }
    fn len(): usize { return _.items.len; }
    fn isEmpty(): bool { return _.items.len == 0; }
    fn clear(*_) { _.items.clearRetainingCapacity(); }
    fn send(*_, msg: Msg): void ! RaiiColError { _.items.push(Effect<Msg>.send(msg))?; }
    fn after(*_, delay_ns: u64, msg: Msg): void ! RaiiColError { _.items.push(Effect<Msg>.after(delay_ns, msg))?; }
    fn focus(*_, id: Id): void ! RaiiColError { _.items.push(Effect<Msg>.focus(id))?; }
    fn animate(*_, duration_ns: u64): void ! RaiiColError { _.items.push(Effect<Msg>.animate(duration_ns))?; }
    fn quit(*_): void ! RaiiColError { _.items.push(Effect<Msg>.quit())?; }
    fn fullscreen(*_): void ! RaiiColError { _.items.push(Effect<Msg>.fullscreen())?; }
    fn authority(*_, change: AuthorityChange): void ! RaiiColError { _.items.push(Effect<Msg>.authorityChange(change))?; }
    fn frameRate(*_, rate: FrameRate): void ! RaiiColError { _.items.push(Effect<Msg>.frameRateHint(rate))?; }
    fn pop(*_): Effect<Msg>? { return _.items.pop(); }
    fn popFront(*_): Effect<Msg>? { if (_.items.len == 0) return null; return _.items.orderedRemove(0); }
    fn deinit(*_) { _.items.deinit(); }
    ~init() { _.deinit(); }
}
/// One delayed message scheduled via `Cmds.after(delay_ns, msg)`.
pub struct LaterTimer<Msg> {
    due_ns: u64 = 0,
    msg: Msg,
}

// Portable `SceneState<Msg>` & `Session<Msg>` (`session/session.blood`)
/// Portable per-window scene state with monotonic clock, motion preference, dirty/pending frame
/// tracking, delayed timers (`later`), and FIFO command dispatch queue (`cmd_pending`).
pub struct SceneState<Msg> {
    alloc: std.mem.Allocator,
    window: u64 = 1,
    capacity: usize = 256,
    vw: f32 = 800.0,
    vh: f32 = 600.0,
    now_ns: u64 = 0,
    clock: Clock = Clock{},
    motion_pref: MotionPref = MotionPref.Full,
    pending: FrameKind = FrameKind{ .Rebuild = Cause.Open },
    staged: bool = false,
    quit: bool = false,
    fullscreen_requested: bool = false,
    reads_viewport: bool = false,
    surfaces_changed_flag: bool = false,
    routes_dirty: bool = false,
    animating_until_ns: u64 = 0,
    frame_rate: FrameRate = FrameRate.Auto,
    focused_key: Id = NO_KEY,
    deferred_focus: Id? = null,
    frame_seq: u64 = 0,
    cmd_pending: ManagedVec<Effect<Msg> >,
    cmd_reusable: Cmds<Msg>,
    later: ManagedVec<LaterTimer<Msg> >,
    authority_log: ManagedVec<AuthorityChange>,
    static fn openIn(alloc: std.mem.Allocator, window: u64, cap: usize, w: f32, h: f32): SceneState<Msg> {
        return SceneState<Msg>{
            alloc: alloc,
            window: window,
            capacity: if (cap > 0) cap else 256,
            vw: nonnegF32(w),
            vh: nonnegF32(h),
            cmd_pending: ManagedVec<Effect<Msg> >.init(alloc),
            cmd_reusable: Cmds<Msg>.init(alloc),
            later: ManagedVec<LaterTimer<Msg> >.init(alloc),
            authority_log: ManagedVec<AuthorityChange>.init(alloc),
        };
    }
    fn wantsFrameNow(): bool { return _.animating_until_ns > _.now_ns; }
    fn surfacesChanged(): bool { return _.surfaces_changed_flag; }
    fn needsRoutesStep(): bool { return _.routes_dirty; }
    fn nextDeadlineNs(): u64? {
        let best: u64? = null;
        const ls = _.later.asSlice();
        let i: usize = 0;
        while (i < ls.len) : (i += 1) {
            const d = ls[i].due_ns;
            if (prev := best) {
                if (d < prev) best = d;
            } else { best = d; }
        }
        return best;
    }
    /// Rebases pending timers and animation deadlines onto `base_ns` when clock was unanchored (`0`).
    fn rebaseClock(*_, base_ns: u64) {
        if (base_ns == 0) return;
        const old = _.now_ns;
        _.now_ns = base_ns;
        * = _.clock.advance(base_ns);
        if (old == 0) {
            let ls = _.later.asMutSlice();
            let i: usize = 0;
            while (i < ls.len) : (i += 1) { ls[i].due_ns = ls[i].due_ns +| base_ns; }
            if (_.animating_until_ns > 0) { _.animating_until_ns = _.animating_until_ns +| base_ns; }
        }
    }
    fn invalidate(*_) { _.staged = false; _.pending = FrameKind.join(_.pending, FrameKind.rebuild(Cause.Msg)); }
    fn prefer(*_, pref: MotionPref) { _.motion_pref = pref; }
    fn applyViewport(*_, w_pt: f32, h_pt: f32) {
        const nw = nonnegF32(w_pt);
        const nh = nonnegF32(h_pt);
        if (_.vw == nw && _.vh == nh) return;
        _.vw = nw;
        _.vh = nh;
        if (_.reads_viewport) {
            _.staged = false;
            _.pending = FrameKind.join(_.pending, FrameKind.rebuild(Cause.Viewport));
        } else { _.pending = FrameKind.join(_.pending, FrameKind.Relayout); }
    }
    /// Moves `sink`'s queued effects onto `cmd_pending` in FIFO emission order (stored reversed on
    /// stack so `pop()` yields FIFO order matching Blood's `dispatch_enqueue`).
    fn dispatchEnqueue(*_, move sink: Cmds<Msg>): void ! RaiiColError {
        let s = move sink;
        defer {
            s.clear();
            _.cmd_reusable.deinit();
            _.cmd_reusable = move s;
        }
        let i: usize = s.items.len;
        while (i > 0) {
            i -= 1;
            _.cmd_pending.push(s.items.buf[i])?;
        }
    }
    fn dispatchPrepare(*_): Cmds<Msg> {
        let out = move _.cmd_reusable;
        _.cmd_reusable = Cmds<Msg>.init(_.alloc);
        out.clear();
        return out;
    }
    /// Executes non-`Send` effects above `floor` and returns the next `Send` message or `null`.
    fn popNextSend(*_, floor: usize): Msg?!RaiiColError {
        while (_.cmd_pending.len > floor) {
            const eff = _.cmd_pending.pop() ?? break;
            switch (eff.kind) {
                .Send => { if (m := eff.msg) return m; },
                .After => {
                    if (m := eff.msg) {
                        _.later.push(LaterTimer<Msg>{ due_ns: _.now_ns +| eff.delay_ns, msg: m })?;
                    }
                },
                .Focus => {
                    if (eff.focus_id.eql(NO_KEY)) {
                        _.focused_key = NO_KEY;
                        _.deferred_focus = null;
                    } else {
                        _.focused_key = eff.focus_id;
                        _.deferred_focus = eff.focus_id;
                    }
                    _.pending = FrameKind.join(_.pending, FrameKind.Paint);
                },
                .Animate => {
                    const until = _.now_ns +| (if (eff.animate_ns > 0) eff.animate_ns else 16_000_000);
                    if (until > _.animating_until_ns) _.animating_until_ns = until;
                    _.pending = FrameKind.join(_.pending, FrameKind.Paint);
                },
                .Quit => { _.quit = true; },
                .Fullscreen => { _.fullscreen_requested = true; },
                .Authority => {
                    if (chg := eff.authority) {
                        _.authority_log.push(chg)?;
                        _.routes_dirty = true;
                    }
                },
                .FrameRateHint => { _.frame_rate = FrameRate.join(_.frame_rate, eff.frame_rate); },
            }
        }
        return null;
    }
    /// Drains all `later` timers with `due_ns <= eff_now` into `out`.
    fn drainDueLater(*_, eff_now: u64, out: *ManagedVec<Msg>): usize ! RaiiColError {
        const before = out.len;
        let write: usize = 0;
        let i: usize = 0;
        while (i < _.later.len) : (i += 1) {
            if (_.later.buf[i].due_ns <= eff_now) {
                out.push(_.later.buf[i].msg)?;
            } else {
                if (write != i) _.later.buf[write] = _.later.buf[i];
                write += 1;
            }
        }
        _.later.truncate(write);
        return out.len - before;
    }
    fn deinit(*_) { _.cmd_pending.deinit(); _.cmd_reusable.deinit(); _.later.deinit(); _.authority_log.deinit(); }
    ~init() { _.deinit(); }
}
/// Portable UI session state for one logical window or embedded surface (`session/session.blood`).
pub struct Session<Msg> {
    scene: SceneState<Msg>,
    window: u64 = 1,
    dirty: bool = true,
    static fn open(alloc: std.mem.Allocator, cap: usize, w: f32, h: f32): Session<Msg> {
        return Session<Msg>.openIn(alloc, 1, cap, w, h);
    }
    static fn openIn(alloc: std.mem.Allocator, window: u64, cap: usize, w: f32, h: f32): Session<Msg> {
        return Session<Msg>{ scene: SceneState<Msg>.openIn(alloc, window, cap, w, h), window: window, dirty: true, };
    }
    /// Earliest moment the host must wake for this session.
    fn wakeup(): Wakeup {
        if (_.dirty || _.scene.wantsFrameNow()) return Wakeup.Now;
        if (deadline_ns := _.scene.nextDeadlineNs()) return Wakeup.at(deadline_ns);
        return Wakeup.Idle;
    }
    /// Latest monotonic timestamp observed by this session's scene (nanoseconds).
    fn nowNs(): u64 { return _.scene.now_ns; }
    /// Advances this session's monotonic clock without rewinding (`0` is ignored).
    fn syncClock(*_, now_ns: u64) {
        if (now_ns == 0) return;
        if (_.scene.now_ns == 0) {
            _.scene.rebaseClock(now_ns);
        } else if (now_ns > _.scene.now_ns) {
            _.scene.now_ns = now_ns;
            * = _.scene.clock.advance(now_ns);
        }
    }
    /// Whether an `Effect.Quit` has been executed on this session.
    fn isQuit(): bool { return _.scene.quit; }
    /// Marks this session dirty and requests a rebuild on the next step.
    fn invalidate(*_) { _.dirty = true; _.scene.invalidate(); }
    /// Updates the session's reduced-motion preference.
    fn setMotion(*_, pref: MotionPref) { _.scene.prefer(pref); }
    /// Returns `false` for backward `EV_TICK` events (`ev.t_ns < scene.now_ns`).
    fn acceptsTick(ev: HostEvent): bool { return !(ev.kind == EV_TICK && ev.t_ns < _.scene.now_ns); }
    /// Whether this session needs a step before sleeping.
    fn hasWork(): bool { return _.dirty || !_.scene.pending.eql(FrameKind.Idle) || _.scene.staged || _.scene.needsRoutesStep(); }
    fn cmdFloor(): usize { return _.scene.cmd_pending.len; }
    fn takeCmds(*_): Cmds<Msg> {
        _.dirty = true;
        _.scene.staged = false;
        return _.scene.dispatchPrepare();
    }
    fn queueCmds(*_, move sink: Cmds<Msg>): void ! RaiiColError { _.scene.dispatchEnqueue(move sink)?; }
    fn nextSend(*_, floor: usize): Msg?!RaiiColError { return _.scene.popNextSend(floor); }
    fn abortCmds(*_, floor: usize) {
        if (_.scene.cmd_pending.len > floor) { _.scene.cmd_pending.truncate(floor); } _.scene.staged = false;
        _.dirty = true;
    }
    fn applyViewport(*_, w_pt: f32, h_pt: f32) {
        const old_w = _.scene.vw;
        const old_h = _.scene.vh;
        _.scene.applyViewport(w_pt, h_pt);
        if (_.scene.vw != old_w || _.scene.vh != old_h) _.dirty = true;
    }
    fn deinit(*_) { _.scene.deinit(); }
    ~init() { _.deinit(); }
}

// BUI1 Reload & Cross-Window Handoff Codec (`handoff/contract.blood`, `handoff/handoff.blood`)
/// BUI1 wire header magic, offsets, and wire kind tags.
pub const HANDOFF_MAGIC: [4]u8 = ['B', 'U', 'I', '1'];
pub const HANDOFF_MAGIC_LEN: usize = 4;
pub const HANDOFF_VERSION_AT: usize = 4;
pub const HANDOFF_PAYLOAD_LEN_AT: usize = 8;
pub const HANDOFF_HEADER_LEN: usize = 12;
pub const HANDOFF_FIELD_KIND_AT: usize = 4;
pub const HANDOFF_FIELD_LEN_AT: usize = 5;
pub const HANDOFF_FIELD_PREFIX_LEN: usize = 9;
pub const HANDOFF_MAX_FIELD_LEN: usize = 0xFFFF_FFFF;

pub const HANDOFF_KIND_U64: u8 = 1;
pub const HANDOFF_KIND_F32: u8 = 2;
pub const HANDOFF_KIND_BOOL: u8 = 3;
pub const HANDOFF_KIND_TEXT: u8 = 4;
pub const HANDOFF_KIND_BYTES: u8 = 5;
/// Wire decoding errors matching `ui.handoff.DecodeError`.
pub err HandoffError {
    Header,
    Version,
    Truncated,
    Length,
    InvalidTag,
    DuplicateTag,
    InvalidBool,
    InvalidUtf8,
    TypeMismatch,
    OutOfMemory,
}
/// Owned BUI1 binary envelope buffer.
pub struct HandoffBuf {
    bytes: OwnedBytes,
    static fn init(alloc: std.mem.Allocator): HandoffBuf {
        return HandoffBuf{ bytes: OwnedBytes.init(alloc) };
    }
    static fn fromSlice(alloc: std.mem.Allocator, raw: []const u8): HandoffBuf ! HandoffError {
        let out = HandoffBuf.init(alloc);
        let ok = false;
        defer if (!ok) out.~init();
        if (raw.len > 0) out.bytes.appendSlice(raw) catch return HandoffError.OutOfMemory;
        ok = true;
        return out;
    }
    fn asSlice(): []const u8 { return _.bytes.asSlice(); }
    fn len(): usize { return _.bytes.len; }
    fn clone(alloc: std.mem.Allocator): HandoffBuf ! HandoffError { return HandoffBuf.fromSlice(alloc, _.bytes.asSlice()); }
    fn deinit(*_) { _.bytes.deinit(); }
    ~init() { _.deinit(); }
}

fn pushU32Le(dst: *OwnedBytes, v: u32): void ! RaiiColError {
    let b: [4]u8 = [
        (v & 0xFF) as u8,
        ((v >> 8) & 0xFF) as u8,
        ((v >> 16) & 0xFF) as u8,
        ((v >> 24) & 0xFF) as u8,
    ];
    dst.appendSlice(b[0..4])?;
}

fn putU32Le(dst: *OwnedBytes, at: usize, v: u32) {
    let s = dst.asMutSlice();
    if (at + 4 > s.len) return;
    s[at] = (v & 0xFF) as u8;
    s[at + 1] = ((v >> 8) & 0xFF) as u8;
    s[at + 2] = ((v >> 16) & 0xFF) as u8;
    s[at + 3] = ((v >> 24) & 0xFF) as u8;
}

fn pushU64Le(dst: *OwnedBytes, v: u64): void ! RaiiColError {
    let b: [8]u8 = [
        (v & 0xFF) as u8,
        ((v >> 8) & 0xFF) as u8,
        ((v >> 16) & 0xFF) as u8,
        ((v >> 24) & 0xFF) as u8,
        ((v >> 32) & 0xFF) as u8,
        ((v >> 40) & 0xFF) as u8,
        ((v >> 48) & 0xFF) as u8,
        ((v >> 56) & 0xFF) as u8,
    ];
    dst.appendSlice(b[0..8])?;
}

fn loadU32Le(bytes: []const u8, at: usize): u32 {
    return (bytes[at] as u32)
        | ((bytes[at + 1] as u32) << 8)
        | ((bytes[at + 2] as u32) << 16)
        | ((bytes[at + 3] as u32) << 24);
}

fn loadU64Le(bytes: []const u8, at: usize): u64 {
    return (bytes[at] as u64)
        | ((bytes[at + 1] as u64) << 8)
        | ((bytes[at + 2] as u64) << 16)
        | ((bytes[at + 3] as u64) << 24)
        | ((bytes[at + 4] as u64) << 32)
        | ((bytes[at + 5] as u64) << 40)
        | ((bytes[at + 6] as u64) << 48)
        | ((bytes[at + 7] as u64) << 56);
}

fn handoffFixedWidth(kind: u8): usize? {
    if (kind == HANDOFF_KIND_U64) return 8;
    if (kind == HANDOFF_KIND_F32) return 4;
    if (kind == HANDOFF_KIND_BOOL) return 1;
    return null;
}

struct HandoffFieldSpan {
    tag: u32 = 0,
    kind: u8 = 0,
    at: usize = 0,
    len: usize = 0,
}
/// Incremental BUI1 wire-format writer rejecting zero/duplicate tags and oversized payloads.
pub struct HandoffWriter {
    buf: HandoffBuf,
    seen: ManagedVec<u32>,
    static fn init(alloc: std.mem.Allocator, schema_ver: u32): HandoffWriter ! HandoffError {
        let buf = HandoffBuf.init(alloc);
        let ok = false;
        defer if (!ok) buf.~init();
        buf.bytes.reserve(HANDOFF_HEADER_LEN) catch return HandoffError.OutOfMemory;
        buf.bytes.appendSlice(HANDOFF_MAGIC[0..4]) catch return HandoffError.OutOfMemory;
        pushU32Le(*buf.bytes, schema_ver) catch return HandoffError.OutOfMemory;
        pushU32Le(*buf.bytes, 0) catch return HandoffError.OutOfMemory;
        let seen = ManagedVec<u32>.init(alloc);
        ok = true;
        return HandoffWriter{ buf: move buf, seen: move seen };
    }
    fn hasTag(tag: u32): bool {
        const ss = _.seen.asSlice();
        let i: usize = 0;
        while (i < ss.len) : (i += 1) { if (ss[i] == tag) return true; } return false;
    }
    fn canAppend(tag: u32, payload_len: usize): bool {
        if (tag == 0 || _.hasTag(tag)) return false;
        if (payload_len > HANDOFF_MAX_FIELD_LEN) return false;
        const total = _.buf.bytes.len;
        if (total < HANDOFF_HEADER_LEN) return false;
        const cur_payload = total - HANDOFF_HEADER_LEN;
        return cur_payload +| HANDOFF_FIELD_PREFIX_LEN +| payload_len <= HANDOFF_MAX_FIELD_LEN;
    }
    fn writeHeaderAndMark(*_, tag: u32, kind: u8, payload_len: usize): bool ! HandoffError {
        if (!_.canAppend(tag, payload_len)) return false;
        _.seen.reserve(1) catch return HandoffError.OutOfMemory;
        _.buf.bytes.reserve(HANDOFF_FIELD_PREFIX_LEN + payload_len) catch return HandoffError.OutOfMemory;
        pushU32Le(*_.buf.bytes, tag) catch return HandoffError.OutOfMemory;
        _.buf.bytes.appendByte(kind) catch return HandoffError.OutOfMemory;
        pushU32Le(*_.buf.bytes, payload_len as u32) catch return HandoffError.OutOfMemory;
        _.seen.appendAssumeCapacity(tag);
        return true;
    }
    fn putU64(*_, tag: u32, val: u64): bool ! HandoffError {
        if (!_.writeHeaderAndMark(tag, HANDOFF_KIND_U64, 8)?) return false;
        pushU64Le(*_.buf.bytes, val) catch return HandoffError.OutOfMemory;
        return true;
    }
    fn putF32(*_, tag: u32, val: f32): bool ! HandoffError {
        if (!_.writeHeaderAndMark(tag, HANDOFF_KIND_F32, 4)?) return false;
        const bits: u32 = @bitCast(val);
        pushU32Le(*_.buf.bytes, bits) catch return HandoffError.OutOfMemory;
        return true;
    }
    fn putBool(*_, tag: u32, val: bool): bool ! HandoffError {
        if (!_.writeHeaderAndMark(tag, HANDOFF_KIND_BOOL, 1)?) return false;
        _.buf.bytes.appendByte(if (val) 1 else 0) catch return HandoffError.OutOfMemory;
        return true;
    }
    fn putText(*_, tag: u32, text: []const u8): bool ! HandoffError {
        if (!isValidUtf8(text)) return false;
        if (!_.writeHeaderAndMark(tag, HANDOFF_KIND_TEXT, text.len)?) return false;
        if (text.len > 0) _.buf.bytes.appendSlice(text) catch return HandoffError.OutOfMemory;
        return true;
    }
    fn putBytes(*_, tag: u32, raw: []const u8): bool ! HandoffError {
        if (!_.writeHeaderAndMark(tag, HANDOFF_KIND_BYTES, raw.len)?) return false;
        if (raw.len > 0) _.buf.bytes.appendSlice(raw) catch return HandoffError.OutOfMemory;
        return true;
    }
    /// Backpatches the envelope payload length and transfers ownership of the sealed `HandoffBuf`.
    fn finish(*_): HandoffBuf {
        const total = _.buf.bytes.len;
        if (total >= HANDOFF_HEADER_LEN) { putU32Le(*_.buf.bytes, HANDOFF_PAYLOAD_LEN_AT, (total - HANDOFF_HEADER_LEN) as u32); }
        const out = move _.buf;
        _.buf = HandoffBuf.init(_.seen.alloc);
        _.seen.clearRetainingCapacity();
        return out;
    }
    fn deinit(*_) { _.buf.deinit(); _.seen.deinit(); }
    ~init() { _.deinit(); }
}
/// Validated BUI1 wire-format reader verifying magic, version range, lengths, unique nonzero tags,
/// boolean domains, and UTF-8 text before exposing any field.
pub struct HandoffReader {
    alloc: std.mem.Allocator,
    schema_ver: u32 = 0,
    buf: HandoffBuf,
    spans: ManagedVec<HandoffFieldSpan>,
    static fn open(alloc: std.mem.Allocator, move buf: HandoffBuf, min_ver: u32, max_ver: u32): HandoffReader ! HandoffError {
        let owned = move buf;
        let ok = false;
        defer if (!ok) owned.~init();
        const raw = owned.asSlice();
        if (raw.len < HANDOFF_MAGIC_LEN) return HandoffError.Truncated;
        if (!std.mem.eql(u8, raw[0..HANDOFF_MAGIC_LEN], HANDOFF_MAGIC[0..4])) return HandoffError.Header;
        if (raw.len < HANDOFF_HEADER_LEN) return HandoffError.Truncated;
        const ver = loadU32Le(raw, HANDOFF_VERSION_AT);
        if (ver == 0 || ver < min_ver || ver > max_ver) return HandoffError.Version;
        const declared = loadU32Le(raw, HANDOFF_PAYLOAD_LEN_AT) as usize;
        if (raw.len - HANDOFF_HEADER_LEN < declared) return HandoffError.Truncated;
        if (raw.len - HANDOFF_HEADER_LEN > declared) return HandoffError.Length;
        let spans = ManagedVec<HandoffFieldSpan>.init(alloc);
        defer if (!ok) spans.~init();
        let at: usize = HANDOFF_HEADER_LEN;
        while (at < raw.len) {
            if (raw.len - at < HANDOFF_FIELD_PREFIX_LEN) return HandoffError.Truncated;
            const tag = loadU32Le(raw, at);
            if (tag == 0) return HandoffError.InvalidTag;
            const kind = raw[at + HANDOFF_FIELD_KIND_AT];
            const flen = loadU32Le(raw, at + HANDOFF_FIELD_LEN_AT) as usize;
            const payload = at + HANDOFF_FIELD_PREFIX_LEN;
            if (raw.len - payload < flen) return HandoffError.Truncated;
            // Reject duplicate tags.
            let si: usize = 0;
            while (si < spans.len) : (si += 1) { if (spans.buf[si].tag == tag) return HandoffError.DuplicateTag; }
            if (w := handoffFixedWidth(kind)) { if (flen != w) return HandoffError.Length; }
            if (kind == HANDOFF_KIND_BOOL && raw[payload] > 1) return HandoffError.InvalidBool;
            if (kind == HANDOFF_KIND_TEXT && !isValidUtf8(raw[payload .. payload + flen])) { return HandoffError.InvalidUtf8; }
            spans.push(HandoffFieldSpan{ tag: tag, kind: kind, at: payload, len: flen }) catch return HandoffError.OutOfMemory;
            at = payload + flen;
        }
        ok = true;
        return HandoffReader{ alloc: alloc, schema_ver: ver, buf: move owned, spans: move spans };
    }
    fn schemaVer(): u32 { return _.schema_ver; }
    fn fieldCount(): usize { return _.spans.len; }
    fn findSpan(tag: u32): HandoffFieldSpan? {
        const ss = _.spans.asSlice();
        let i: usize = 0;
        while (i < ss.len) : (i += 1) { if (ss[i].tag == tag) return ss[i]; } return null;
    }
    fn getU64(tag: u32, fallback: u64): u64 ! HandoffError {
        const sp = _.findSpan(tag) ?? return fallback;
        if (sp.kind != HANDOFF_KIND_U64) return HandoffError.TypeMismatch;
        if (sp.len != 8) return HandoffError.Length;
        return loadU64Le(_.buf.asSlice(), sp.at);
    }
    fn getF32(tag: u32, fallback: f32): f32 ! HandoffError {
        const sp = _.findSpan(tag) ?? return fallback;
        if (sp.kind != HANDOFF_KIND_F32) return HandoffError.TypeMismatch;
        if (sp.len != 4) return HandoffError.Length;
        const bits = loadU32Le(_.buf.asSlice(), sp.at);
        return @bitCast(bits);
    }
    fn getBool(tag: u32, fallback: bool): bool ! HandoffError {
        const sp = _.findSpan(tag) ?? return fallback;
        if (sp.kind != HANDOFF_KIND_BOOL) return HandoffError.TypeMismatch;
        if (sp.len != 1) return HandoffError.Length;
        const flag = _.buf.asSlice()[sp.at];
        if (flag > 1) return HandoffError.InvalidBool;
        return flag == 1;
    }
    fn getText(tag: u32, fallback: []const u8): []const u8 ! HandoffError {
        const sp = _.findSpan(tag) ?? return fallback;
        if (sp.kind != HANDOFF_KIND_TEXT) return HandoffError.TypeMismatch;
        return _.buf.asSlice()[sp.at .. sp.at + sp.len];
    }
    fn getBytes(tag: u32, fallback: []const u8): []const u8 ! HandoffError {
        const sp = _.findSpan(tag) ?? return fallback;
        if (sp.kind != HANDOFF_KIND_BYTES) return HandoffError.TypeMismatch;
        return _.buf.asSlice()[sp.at .. sp.at + sp.len];
    }
    fn deinit(*_) { _.buf.deinit(); _.spans.deinit(); }
    ~init() { _.deinit(); }
}

// Cross-Window Handoff Protocol (`CrossWindowHandoff`)
/// One staged cross-window handoff envelope carrying serialized BUI1 payload and optional morph pose.
pub struct HandoffTicket {
    ticket_id: u64 = 0,
    source_window: u64 = 0,
    target_window: u64 = 0,
    schema_ver: u32 = 1,
    created_ns: u64 = 0,
    expires_ns: u64 = 0,
    payload: HandoffBuf,
    morph: MorphSnapshot? = null,
    fn deinit(*_) { _.payload.deinit(); }
}
/// Manages pending cross-window handoff payloads and `MorphSnapshot` transitions between windows
/// (e.g. detaching a tab/pane/inspector into a new window or hot-reloading state across incarnations).
pub struct CrossWindowHandoff {
    alloc: std.mem.Allocator,
    pending: ManagedVec<HandoffTicket>,
    snapshots: ManagedVec<MorphSnapshot>,
    next_ticket_id: u64 = 1,
    completed_count: u64 = 0,
    expired_count: u64 = 0,
    static fn init(alloc: std.mem.Allocator): CrossWindowHandoff {
        return CrossWindowHandoff{
            alloc: alloc,
            pending: ManagedVec<HandoffTicket>.init(alloc),
            snapshots: ManagedVec<MorphSnapshot>.init(alloc),
        };
    }
    fn pendingCount(): usize { return _.pending.len; }
    fn completedCount(): u64 { return _.completed_count; }
    fn expiredCount(): u64 { return _.expired_count; }
    /// Stages a sealed `HandoffBuf` from `source_window` targeting `target_window` (`0` = any window).
    fn stage(
        *_,
        source_window: u64,
        target_window: u64,
        schema_ver: u32,
        move payload: HandoffBuf,
        morph: MorphSnapshot?,
        now_ns: u64,
        ttl_ns: u64,
    ): u64 ! RaiiColError {
        let p = move payload;
        let ok = false;
        defer if (!ok) p.~init();
        const tid = _.next_ticket_id;
        _.next_ticket_id += 1;
        const expires = if (ttl_ns > 0) (now_ns +| ttl_ns) else 0;
        _.pending.reserve(1)?;
        _.pending.appendAssumeCapacity(HandoffTicket{
            ticket_id: tid,
            source_window: source_window,
            target_window: target_window,
            schema_ver: schema_ver,
            created_ns: now_ns,
            expires_ns: expires,
            payload: move p,
            morph: morph,
        });
        if (ms := morph) { if (sampleFinite(ms)) _.snapshots.push(ms)?; } ok = true;
        return tid;
    }
    /// Expires stale tickets whose `expires_ns > 0 && now_ns >= expires_ns`.
    fn pruneExpired(*_, now_ns: u64): usize {
        let dropped: usize = 0;
        let i: usize = _.pending.len;
        while (i > 0) {
            i -= 1;
            const exp = _.pending.buf[i].expires_ns;
            if (exp > 0 && now_ns >= exp) {
                _.pending.buf[i].deinit();
                * = _.pending.orderedRemove(i);
                _.expired_count += 1;
                dropped += 1;
            }
        }
        return dropped;
    }
    /// Atomically claims the oldest pending handoff envelope for `target_window` (or wildcard `0`).
    fn claimForWindow(*_, target_window: u64, now_ns: u64): HandoffTicket? {
        * = _.pruneExpired(now_ns);
        let i: usize = 0;
        while (i < _.pending.len) : (i += 1) {
            const tw = _.pending.buf[i].target_window;
            if (tw == target_window || tw == 0) {
                _.completed_count += 1;
                return _.pending.orderedRemove(i);
            }
        }
        return null;
    }
    /// Cancels a staged ticket by ID without delivering it.
    fn cancel(*_, ticket_id: u64): bool {
        let i: usize = 0;
        while (i < _.pending.len) : (i += 1) {
            if (_.pending.buf[i].ticket_id == ticket_id) {
                _.pending.buf[i].deinit();
                * = _.pending.orderedRemove(i);
                return true;
            }
        }
        return false;
    }
    /// Resumes a unique finite `MorphSnapshot` matching `key` from recorded handoff samples.
    fn resumeMorph(target_key: StyleKey): MorphSnapshot? { return resumeMorphSnapshot(_.snapshots.asSlice(), target_key); }
    fn clearSnapshots(*_) { _.snapshots.clearRetainingCapacity(); }
    fn deinit(*_) {
        let i: usize = 0;
        while (i < _.pending.len) : (i += 1) { _.pending.buf[i].deinit(); } _.pending.deinit();
        _.snapshots.deinit();
    }
    ~init() { _.deinit(); }
}
