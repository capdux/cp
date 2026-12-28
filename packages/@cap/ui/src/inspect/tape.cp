// Origin: Ported from _ref/blood/pkg/ui/inspect/tape.blood and _ref/blood/pkg/ui/inspect/test.blood (MIT, anomalyco/blood, commit 302a713fa5f2)
// Deterministic event tape recorder (`Tape`), multi-frame replay engine (`runTapeWith`),
// per-frame execution metrics (`TapeRun`), and re-exports of headless `OutlineText`, `TestText`,
// and `FakeShell`.

import std from "std";
import { ManagedVec, OwnedStr, RaiiColError } from "cap:col";
import { Id, NO_KEY } from "../gpu/abi.cp";
import { KeyIn, Mods } from "../text/editCore.cp";
import { Button, Input, SceneInputKind } from "../view/events.cp";
import {
    Breaker, FRACTIONAL_ADVANCE_PT, FRACTIONAL_LINE_H_PT, FakeShell, FrameKind,
    HeadlessScene, OutlineText, TestText,
} from "../host/index.cp";

export {
    OutlineText, Breaker, TestText, FRACTIONAL_ADVANCE_PT, FRACTIONAL_LINE_H_PT,
    FakeShell, FrameKind, HeadlessScene,
};

// --- Event Tape Recorder (`Tape`) ---

/// Ordered sequence of `Input` steps replayed one per frame against a headless scene.
/// `Input.tick(...)` with nothing due produces a `FrameKind.Idle` frame.
pub struct Tape {
    steps: ManagedVec<Input>,

    static fn init(alloc: std.mem.Allocator): Tape {
        return Tape{ steps: ManagedVec<Input>.init(alloc) };
    }

    static fn fromSlice(alloc: std.mem.Allocator, items: []const Input): Tape ! RaiiColError {
        let t = Tape.init(alloc);
        t.steps.reserve(items.len)?;
        let i: usize = 0;
        while (i < items.len) : (i += 1) { t.steps.appendAssumeCapacity(items[i]); }
        return t;
    }

    fn len(): usize { return _.steps.len; }
    fn isEmpty(): bool { return _.steps.len == 0; }
    fn clear(*_) { _.steps.clearRetainingCapacity(); }
    fn asSlice(): []const Input { return _.steps.asSlice(); }
    fn stepAt(ix: usize): Input? { return if (ix < _.steps.len) _.steps.asSlice()[ix] else null; }

    fn push(*_, ev: Input): void ! RaiiColError { _.steps.push(ev)?; }
    fn tick(*_, time_ns: u64): void ! RaiiColError { _.push(Input.tick(time_ns))?; }
    fn resize(*_, w: f32, h: f32, time_ns: u64): void ! RaiiColError { _.push(Input.resize(w, h, time_ns))?; }
    fn moveTo(*_, x: f32, y: f32, time_ns: u64): void ! RaiiColError { _.push(Input.moveTo(x, y, time_ns))?; }

    fn down(*_, x: f32, y: f32, button: Button, mods: Mods, time_ns: u64): void ! RaiiColError {
        _.push(Input.down(x, y, button, mods, time_ns))?;
    }

    fn up(*_, x: f32, y: f32, button: Button, mods: Mods, time_ns: u64): void ! RaiiColError {
        _.push(Input.up(x, y, button, mods, time_ns))?;
    }

    /// Appends a left-button press followed by a release at `(x, y)` spaced by 16 ms.
    fn click(*_, x: f32, y: f32, time_ns: u64): void ! RaiiColError {
        _.down(x, y, Button.Left, Mods{}, time_ns)?;
        _.up(x, y, Button.Left, Mods{}, time_ns + 16_000_000)?;
    }

    /// Appends a right-button press at `(x, y)`.
    fn rightClick(*_, x: f32, y: f32, time_ns: u64): void ! RaiiColError {
        _.down(x, y, Button.Right, Mods{}, time_ns)?;
    }

    fn wheel(*_, x: f32, y: f32, dx: f32, dy: f32, precise: bool, time_ns: u64): void ! RaiiColError {
        _.push(Input.wheel(x, y, dx, dy, precise, time_ns))?;
    }

    fn keyPress(*_, key: KeyIn, mods: Mods, repeat: bool, time_ns: u64): void ! RaiiColError {
        _.push(Input.keyPress(key, mods, repeat, time_ns))?;
    }

    fn textCommit(*_, text: []const u8, time_ns: u64): void ! RaiiColError {
        _.push(Input.textCommit(text, time_ns))?;
    }

    fn focusWindow(*_, time_ns: u64): void ! RaiiColError { _.push(Input.focusWindow(time_ns))?; }
    fn blurWindow(*_, time_ns: u64): void ! RaiiColError { _.push(Input.blurWindow(time_ns))?; }
    fn activate(*_, target: Id, time_ns: u64): void ! RaiiColError { _.push(Input.activate(target, time_ns))?; }
    fn cancel(*_, time_ns: u64): void ! RaiiColError { _.push(Input.cancel(time_ns))?; }
    fn leave(*_, time_ns: u64): void ! RaiiColError { _.push(Input.leave(time_ns))?; }

    /// Deterministic FNV-1a 64-bit digest over all recorded tape steps for regression pinning.
    fn fingerprint(): u64 {
        let h: u64 = 0xCBF2_9CE4_8422_2325;
        const s = _.steps.asSlice();
        let i: usize = 0;
        while (i < s.len) : (i += 1) {
            const ev = s[i];
            h = (h ^ ((@intFromEnum(ev.kind)) as u64)) *% 0x0000_0100_0000_01B3;
            const bx: u32 = @bitCast(ev.x);
            const by: u32 = @bitCast(ev.y);
            const bdx: u32 = @bitCast(ev.dx);
            const bdy: u32 = @bitCast(ev.dy);
            h = (h ^ (bx as u64)) *% 0x0000_0100_0000_01B3;
            h = (h ^ (by as u64)) *% 0x0000_0100_0000_01B3;
            h = (h ^ (bdx as u64)) *% 0x0000_0100_0000_01B3;
            h = (h ^ (bdy as u64)) *% 0x0000_0100_0000_01B3;
            h = (h ^ ((@intFromEnum(ev.button)) as u64)) *% 0x0000_0100_0000_01B3;
            h = (h ^ ((@intFromEnum(ev.key.kind)) as u64)) *% 0x0000_0100_0000_01B3;
            h = (h ^ (ev.key.code as u64)) *% 0x0000_0100_0000_01B3;
            h = (h ^ ev.target.bits) *% 0x0000_0100_0000_01B3;
            h = (h ^ ev.time_ns) *% 0x0000_0100_0000_01B3;
            let k: usize = 0;
            while (k < ev.text.len) : (k += 1) {
                h = (h ^ (ev.text[k] as u64)) *% 0x0000_0100_0000_01B3;
            }
        }
        return h;
    }

    fn deinit(*_) { _.steps.deinit(); }
    ~init() { _.deinit(); }
}

// --- Per-Frame Execution Trace (`TapeRun`) ---

fn appendU64Dec(out: *OwnedStr, value: u64): void ! RaiiColError {
    if (value == 0) {
        out.appendByte('0')?;
        return;
    }
    let tmp: [24]u8 = [0; 24];
    let n: usize = 0;
    let v = value;
    while (v > 0) {
        tmp[n] = ('0' as u8) + ((v % 10) as u8);
        v /= 10;
        n += 1;
    }
    let i: usize = 0;
    while (i < n) : (i += 1) {
        out.appendByte(tmp[n - 1 - i])?;
    }
}

/// Recorded execution trace of a `Tape`: each frame's `FrameKind`, buffer growth allocations,
/// a11y update size, quad/run counts, and dispatched message counts.
pub struct TapeRun {
    kinds: ManagedVec<FrameKind>,
    allocs: ManagedVec<u64>,
    a11y: ManagedVec<u64>,
    quads: ManagedVec<u64>,
    runs: ManagedVec<u64>,
    dispatched: ManagedVec<u64>,

    static fn init(alloc: std.mem.Allocator, cap: usize): TapeRun ! RaiiColError {
        let kinds = ManagedVec<FrameKind>.init(alloc);
        let allocs = ManagedVec<u64>.init(alloc);
        let a11y = ManagedVec<u64>.init(alloc);
        let quads = ManagedVec<u64>.init(alloc);
        let runs = ManagedVec<u64>.init(alloc);
        let dispatched = ManagedVec<u64>.init(alloc);
        if (cap > 0) {
            kinds.reserve(cap)?;
            allocs.reserve(cap)?;
            a11y.reserve(cap)?;
            quads.reserve(cap)?;
            runs.reserve(cap)?;
            dispatched.reserve(cap)?;
        }
        return TapeRun{
            kinds: move kinds,
            allocs: move allocs,
            a11y: move a11y,
            quads: move quads,
            runs: move runs,
            dispatched: move dispatched,
        };
    }

    fn totalFrames(): usize { return _.kinds.len; }

    fn countKind(target: FrameKind): usize {
        let c: usize = 0;
        const s = _.kinds.asSlice();
        let i: usize = 0;
        while (i < s.len) : (i += 1) {
            if (s[i] == target) c += 1;
        }
        return c;
    }

    /// Space-separated frame kinds, e.g. `"rebuild paint idle relayout"`.
    fn kindsText(alloc: std.mem.Allocator): OwnedStr ! RaiiColError {
        let out = OwnedStr.init(alloc);
        const s = _.kinds.asSlice();
        let i: usize = 0;
        while (i < s.len) : (i += 1) {
            if (i > 0) out.appendByte(' ')?;
            out.appendSlice(s[i].slug())?;
        }
        return out;
    }

    /// Space-separated per-frame a11y update sizes, e.g. `"5 0 0 1"`.
    fn a11yText(alloc: std.mem.Allocator): OwnedStr ! RaiiColError {
        let out = OwnedStr.init(alloc);
        const s = _.a11y.asSlice();
        let i: usize = 0;
        while (i < s.len) : (i += 1) {
            if (i > 0) out.appendByte(' ')?;
            appendU64Dec(*out, s[i])?;
        }
        return out;
    }

    /// Total buffer-growth allocations recorded from frame `start_frame` onward.
    fn allocsFrom(start_frame: usize): u64 {
        let total: u64 = 0;
        const s = _.allocs.asSlice();
        let i = start_frame;
        while (i < s.len) : (i += 1) { total += s[i]; }
        return total;
    }

    /// Total messages dispatched across all replayed frames.
    fn totalDispatched(): u64 {
        let total: u64 = 0;
        const s = _.dispatched.asSlice();
        let i: usize = 0;
        while (i < s.len) : (i += 1) { total += s[i]; }
        return total;
    }

    fn deinit(*_) {
        _.kinds.deinit();
        _.allocs.deinit();
        _.a11y.deinit();
        _.quads.deinit();
        _.runs.deinit();
        _.dispatched.deinit();
    }
    ~init() { _.deinit(); }
}

/// Computes total retained slab + frame-buffer backing capacity across `scene` so warm-frame
/// replay can detect unexpected growth without raw allocator hooks.
fn sceneCapacityWatermark(scene: auto): u64 {
    return (scene.view.decl.id.capacity() as u64)
        + (scene.view.decl.bytes.capacity() as u64)
        + (scene.fb.quads.capacity() as u64)
        + (scene.fb.runs.capacity() as u64)
        + (scene.fb.clips.capacity() as u64)
        + (scene.fb.text.capacity() as u64)
        + (scene.enc_shown.presented.capacity() as u64);
}

/// Deterministically replays every input step in `tape` against `scene` + `app` + `shell` + `text`,
/// invoking `on(app, msg)` for each dispatched message and `draw(app, view)` whenever a rebuild is due.
/// Pre-reserves `TapeRun` buffers before frame 0 so recording itself costs zero allocations.
pub fn runTapeWith(
    alloc: std.mem.Allocator,
    tape: &Tape,
    scene: auto,
    app: auto,
    shell: *FakeShell,
    text: OutlineText,
    draw: auto,
    on: auto,
): TapeRun ! RaiiColError {
    const n = tape.len();
    let run = TapeRun.init(alloc, n)?;
    const steps = tape.asSlice();
    let i: usize = 0;
    while (i < n) : (i += 1) {
        const cap_before = sceneCapacityWatermark(scene);
        scene.dispatched.clearRetainingCapacity();
        scene.routeInput(steps[i])?;
        const msg_count = scene.dispatched.len;
        let mi: usize = 0;
        while (mi < msg_count) : (mi += 1) {
            on(app, scene.dispatched.asSlice()[mi]);
        }
        const kind = scene.step(app, shell, text, draw)?;
        const cap_after = sceneCapacityWatermark(scene);
        const cap_delta: u64 = if (cap_after > cap_before) (cap_after - cap_before) else 0;
        run.kinds.appendAssumeCapacity(kind);
        run.allocs.appendAssumeCapacity(cap_delta);
        run.a11y.appendAssumeCapacity(scene.a11y.size());
        run.quads.appendAssumeCapacity(shell.quads);
        run.runs.appendAssumeCapacity(shell.runs);
        run.dispatched.appendAssumeCapacity(msg_count as u64);
    }
    return run;
}
