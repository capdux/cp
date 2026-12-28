// Origin: Ported from _ref/blood/pkg/ui/motion/morph.blood (MIT, anomalyco/blood, commit 302a713fa5f2)
// Reload morph transaction engine & scroll ephemera: captures resident window-coordinate bounds,
// velocities, and linear surface styles (`captureMorph`, `sampleOwner`, `inherited`), resets
// motion state across hot-reload image swaps (`resetMotion`), and seeds incoming declarations via
// exact `(window, id, owner_gen)` identity matching (`resumeRow`, `resumeMorph`, `MorphSession`).
// Pure Safe CP Strict-RAII reusing `@cap/motion` springs.

import std from "std";
import { ManagedVec, RaiiColError } from "cap:col";
import { Pose, Spring, REFLOW } from "../../../motion/src/index.cp";
import { Color, Id, NO_KEY, NO_NODE, Rect, absF32, clamp01, isFiniteF32, nonnegF32 } from "../gpu/abi.cp";
import { Sizing, Style, Transition } from "../style.cp";
import {
    MorphSnapshot, MotionPref, Prop, StyleKey, StyleTarget, band, clampScroll, resumeMorphSnapshot,
    sampleFinite,
} from "./track.cp";
import { Decl, NO_SLOT, NodeKind, Shown, SlabFrame } from "../slab/slab.cp";
import { MorphBuffer, NS_PER_S, Sprung, Tracks, epsOf, styleTarget } from "../slab/motion.cp";

// ============================================================================
// Scroll Ephemera (Per-Container Spring Scroll & Overscroll State)
// ============================================================================

/// One scroll container's live offset & closed-form settling spring.
pub struct ScrollEntry {
    id: Id = NO_KEY,
    spring: Sprung = Sprung{},
    max_scroll: f32 = 0.0,
    viewport_h: f32 = 0.0,
    rubber_band: bool = false,
}

/// Ephemeral scroll state keyed by container `Id`, supporting instant scroll, rubber-band
/// overscroll clamping, closed-form spring inertia, and velocity readback for `Morph` capture.
pub struct ScrollEphemera {
    entries: ManagedVec<ScrollEntry>,
    pref: MotionPref = MotionPref.Full,
    focus: Id = NO_KEY,
    hover: Id = NO_KEY,
    press: Id = NO_KEY,

    static fn init(alloc: std.mem.Allocator): ScrollEphemera {
        return ScrollEphemera{
            entries: ManagedVec<ScrollEntry>.init(alloc),
        };
    }

    static fn withCapacity(alloc: std.mem.Allocator, cap: usize): ScrollEphemera ! RaiiColError {
        let e = ScrollEphemera.init(alloc);
        let ok = false;
        defer if (!ok) e.~init();
        if (cap > 0) e.entries.reserve(cap)?;
        ok = true;
        return e;
    }

    fn find(id: Id): usize? {
        const es = _.entries.asSlice();
        let i: usize = 0;
        while (i < es.len) : (i += 1) {
            if (es[i].id.eql(id)) return i;
        }
        return null;
    }

    /// Samples container `id`'s scroll offset and velocity at `now_ns`.
    fn scrollAt(id: Id, now_ns: u64): Pose {
        if (idx := _.find(id)) {
            const e = _.entries.buf[idx];
            const p = e.spring.at(now_ns);
            if (e.rubber_band) {
                return Pose{ x: band(p.x, e.max_scroll, e.viewport_h), v: p.v };
            }
            return p;
        }
        return Pose{ x: 0.0, v: 0.0 };
    }

    /// Configures container bounds (`max_scroll`, `viewport_h`, `rubber_band`).
    fn setBounds(*_, id: Id, max_scroll: f32, viewport_h: f32, rubber_band: bool): void ! RaiiColError {
        const ms = nonnegF32(max_scroll);
        const vh = nonnegF32(viewport_h);
        if (idx := _.find(id)) {
            _.entries.buf[idx].max_scroll = ms;
            _.entries.buf[idx].viewport_h = vh;
            _.entries.buf[idx].rubber_band = rubber_band;
            return;
        }
        _.entries.push(ScrollEntry{
            id: id,
            spring: Sprung.rest(0.0),
            max_scroll: ms,
            viewport_h: vh,
            rubber_band: rubber_band,
        })?;
    }

    /// Immediately sets container `id`'s scroll offset to `offset` (clamped unless rubber-banded).
    fn setScroll(*_, id: Id, offset: f32): void ! RaiiColError {
        const safe = if (isFiniteF32(offset)) offset else 0.0;
        if (idx := _.find(id)) {
            const clamped = if (_.entries.buf[idx].rubber_band) safe else clampScroll(safe, _.entries.buf[idx].max_scroll);
            _.entries.buf[idx].spring = Sprung.rest(clamped);
            return;
        }
        _.entries.push(ScrollEntry{
            id: id,
            spring: Sprung.rest(if (safe > 0.0) safe else 0.0),
        })?;
    }

    /// Animates container `id` toward `goal` using a closed-form `@cap/motion` spring, keeping
    /// current position and velocity continuous at `now_ns`.
    fn scrollTo(*_, id: Id, goal: f32, now_ns: u64, custom_spring: Spring?): void ! RaiiColError {
        const safe_goal = if (isFiniteF32(goal)) goal else 0.0;
        const cur = _.scrollAt(id, now_ns);
        const sp: Spring? = if (_.pref == MotionPref.Instant) null else (custom_spring ?? REFLOW.enter);
        if (idx := _.find(id)) {
            const clamped = clampScroll(safe_goal, _.entries.buf[idx].max_scroll);
            _.entries.buf[idx].spring = Sprung.fromSpring(sp, cur, clamped, now_ns, epsOf(Prop.Scroll));
            return;
        }
        const clamped = if (safe_goal > 0.0) safe_goal else 0.0;
        _.entries.push(ScrollEntry{
            id: id,
            spring: Sprung.fromSpring(sp, cur, clamped, now_ns, epsOf(Prop.Scroll)),
            max_scroll: clamped,
        })?;
    }

    /// Applies an impulsive fling velocity `vel` toward `goal` from current pose at `now_ns`.
    fn flingScroll(*_, id: Id, vel: f32, goal: f32, now_ns: u64): void ! RaiiColError {
        const cur = _.scrollAt(id, now_ns);
        const safe_v = if (isFiniteF32(vel)) vel else 0.0;
        const safe_goal = if (isFiniteF32(goal)) goal else cur.x;
        const sp: Spring? = if (_.pref == MotionPref.Instant) null else REFLOW.enter;
        if (idx := _.find(id)) {
            const clamped = clampScroll(safe_goal, _.entries.buf[idx].max_scroll);
            _.entries.buf[idx].spring = Sprung.fromSpring(sp, Pose{ x: cur.x, v: cur.v + safe_v }, clamped, now_ns, epsOf(Prop.Scroll));
            return;
        }
        const clamped = if (safe_goal > 0.0) safe_goal else 0.0;
        _.entries.push(ScrollEntry{
            id: id,
            spring: Sprung.fromSpring(sp, Pose{ x: cur.x, v: safe_v }, clamped, now_ns, epsOf(Prop.Scroll)),
            max_scroll: clamped,
        })?;
    }

    /// True if any scroll container's spring is still settling at `now_ns`.
    fn isScrolling(now_ns: u64): bool {
        const es = _.entries.asSlice();
        let i: usize = 0;
        while (i < es.len) : (i += 1) {
            if (es[i].spring.busy(now_ns)) return true;
        }
        return false;
    }

    /// Resets transient pointer/input state during a hot-reload swap.
    fn clearInputState(*_) {
        _.hover = NO_KEY;
        _.press = NO_KEY;
    }

    /// Prunes scroll entries whose containers are no longer present in `decl`.
    fn pruneDead(*_, decl: &Decl) {
        let kept: usize = 0;
        let i: usize = 0;
        while (i < _.entries.len) : (i += 1) {
            const e = _.entries.buf[i];
            if (decl.find(e.id) != null) {
                if (kept != i) _.entries.buf[kept] = e;
                kept += 1;
            }
        }
        _.entries.truncate(kept);
    }

    fn clear(*_) {
        _.entries.clearRetainingCapacity();
        _.focus = NO_KEY;
        _.hover = NO_KEY;
        _.press = NO_KEY;
    }

    fn deinit(*_) { _.~init(); }
    ~init() { _.entries.~init(); }
}

// ============================================================================
// Inherited Ancestor Translation & Morph Snapshot Sampling
// ============================================================================

/// Accumulated ancestor translation & velocity `[dx, dy, vx, vy]`, including scroll containers.
/// Child offsets and velocities are local, whereas `MorphSnapshot.bounds` are in window coordinates.
pub fn inherited(t: &Tracks, eph: &ScrollEphemera, d: &Decl, row: usize, now_ns: u64): [4]f32 {
    let offset: [4]f32 = [0.0, 0.0, 0.0, 0.0];
    let parent_node = d.parent.buf[row];
    let steps: usize = 0;
    const limit = d.len();
    while (parent_node != NO_NODE && steps < limit) : (steps += 1) {
        const i: usize = parent_node as usize;
        if (i >= limit) break;
        const x = t.at(d.id.buf[i], Prop.X, now_ns);
        const y = t.at(d.id.buf[i], Prop.Y, now_ns);
        const dir = d.styleOf(i).direction;
        offset[0] += dir.horizontal(x.x);
        offset[1] += y.x;
        offset[2] += dir.horizontal(x.v);
        offset[3] += y.v;
        const is_scrollable = switch (d.kind.buf[i]) {
            .Scroll, .List _ => true,
            else => false,
        };
        if (is_scrollable) {
            const sc = eph.scrollAt(d.id.buf[i], now_ns);
            offset[1] -= sc.x;
            offset[3] -= sc.v;
        }
        parent_node = d.parent.buf[i];
    }
    return offset;
}

/// Samples a single owned row `i` into a window-coordinate `MorphSnapshot` at `now_ns`.
pub fn sampleOwner(
    t: &Tracks, eph: &ScrollEphemera, d: &Decl, drawn: &Shown,
    i: usize, window_id: u64, last_ns: u64, now_ns: u64,
): MorphSnapshot {
    const id = d.id.buf[i];
    const owner_gen: u64 = if (i < d.owner_gen.len) d.owner_gen.buf[i] else 0;
    const key_id = StyleKey{ window: window_id, id: id.bits, owner_gen: owner_gen };
    const r = if (i < drawn.presented.len) drawn.presented.buf[i] else Rect.zero();
    const x = t.at(id, Prop.X, now_ns);
    const y = t.at(id, Prop.Y, now_ns);
    const before = inherited(t, eph, d, i, last_ns);
    const parent_off = inherited(t, eph, d, i, now_ns);
    const base_style = d.styleOf(i);
    const dx = base_style.direction.horizontal(x.x - t.at(id, Prop.X, last_ns).x) + (parent_off[0] - before[0]);
    const dy = y.x - t.at(id, Prop.Y, last_ns).x + (parent_off[1] - before[1]);
    const width = t.value(id, Prop.Width, r.w, now_ns);
    const height = t.value(id, Prop.Height, r.h, now_ns);
    const dw = t.at(id, Prop.OffsetW, now_ns);
    const dh = t.at(id, Prop.OffsetH, now_ns);
    const w = width.x + (dw.x - t.at(id, Prop.OffsetW, last_ns).x);
    const h = height.x + (dh.x - t.at(id, Prop.OffsetH, last_ns).x);
    let style = base_style;
    style.opacity = t.opacity(id, style.opacity, now_ns).x;
    t.surfaceAt(id, *style, now_ns);
    const vel = StyleTarget{
        radius: t.at(id, Prop.Radius, now_ns).v,
        border_w: t.at(id, Prop.Border, now_ns).v,
        fill_rgba: t.fillVelocityAt(id, style.bg ?? Color.clear(), now_ns),
        alpha: t.at(id, Prop.Alpha, now_ns).v,
    };
    return MorphSnapshot{
        key: key_id,
        sampled_ns: now_ns,
        bounds: [r.x + dx, r.y + dy, w, h],
        bounds_velocity: [
            style.direction.horizontal(x.v) + parent_off[2],
            y.v + parent_off[3],
            width.v + dw.v,
            height.v + dh.v,
        ],
        style: styleTarget(style),
        style_velocity: vel,
    };
}

/// Captures one `MorphSnapshot` per owned node (`owner_gen[i] != 0`) into `out`.
pub fn captureMorph(
    t: &Tracks, eph: &ScrollEphemera, frame: &SlabFrame,
    window_id: u64, shown_ns: u64, now_ns: u64, out: *ManagedVec<MorphSnapshot>,
): void ! RaiiColError {
    out.clearRetainingCapacity();
    const og = frame.decl.owner_gen.asSlice();
    let i: usize = 0;
    while (i < og.len && i < frame.decl.len()) : (i += 1) {
        if (og[i] == 0) continue;
        const snap = sampleOwner(t, eph, &frame.decl, &frame.shown, i, window_id, shown_ns, now_ns);
        out.push(snap)?;
    }
}

/// Drops all active motion, handoffs, and pending morph samples on `t`, keeping only `t.pref`.
pub fn resetMotion(t: *Tracks) {
    t.clear();
}

/// Seeds row `i` of an incoming image from its matched `MorphSnapshot` without restarting from rest.
/// Fixed axes are already handled before layout via `Tracks.startSizes`; intrinsic boxes retain
/// their layout constraints and interpolate visual extent via `OffsetW`/`OffsetH`.
pub fn resumeRow(
    t: *Tracks, d: &Decl, eph: &ScrollEphemera, i: usize,
    r: Rect, dx: f32, dy: f32, now_ns: u64,
): void ! RaiiColError {
    const s = t.morph.at(i) ?? return;
    const id = d.id.buf[i];
    if (t.dups.len > 0 && t.idDuplicated(id)) return;
    const parent_off = inherited(t, eph, d, i, now_ns);
    const style = d.styleOf(i);
    const custom = style.transition;
    t.toward(
        id, Prop.X,
        style.direction.horizontal(s.bounds[0] - (r.x + dx)),
        style.direction.horizontal(s.bounds_velocity[0] - parent_off[2]),
        0.0, now_ns, custom,
    )?;
    t.toward(
        id, Prop.Y,
        s.bounds[1] - (r.y + dy),
        s.bounds_velocity[1] - parent_off[3],
        0.0, now_ns, custom,
    )?;
    const w_fixed = switch (d.w.buf[i]) { .Fixed _ => true, else => false };
    if (!w_fixed) {
        t.toward(id, Prop.OffsetW, s.bounds[2] - r.w, s.bounds_velocity[2], 0.0, now_ns, custom)?;
    }
    const h_fixed = switch (d.h.buf[i]) { .Fixed _ => true, else => false };
    if (!h_fixed) {
        t.toward(id, Prop.OffsetH, s.bounds[3] - r.h, s.bounds_velocity[3], 0.0, now_ns, custom)?;
    }
    t.toward(id, Prop.Alpha, s.style.alpha, s.style_velocity.alpha, clamp01(style.opacity), now_ns, custom)?;
    t.surfaceTo(id, s.style, s.style_velocity, style, now_ns)?;
}

// ============================================================================
// Reload Transaction Coordinator (`OwnerMember`, `MorphSession`)
// ============================================================================

/// Live control owner identity preserved across hot-reload code swaps.
pub struct OwnerMember {
    key_bits: u64 = 0,
    gen: u64 = 0,
    has_parent: bool = false,
}

/// Statistics from a completed `MorphSession.commitSwap`.
pub struct MorphResumeReport {
    total_members: usize = 0,
    matched_samples: usize = 0,
    skipped_unmatched: usize = 0,
}

/// Explicit hot-reload transaction manager wrapping `Tracks.morph` and `ScrollEphemera`.
/// Ensures only unique, finite snapshots matching exact `(window, id, owner_gen)` carry
/// mid-flight geometry, style, and velocity into the incoming code image.
pub struct MorphSession {
    window_id: u64 = 0,
    captured: ManagedVec<MorphSnapshot>,
    image_revision: u64 = 0,
    last_report: MorphResumeReport = MorphResumeReport{},

    static fn init(alloc: std.mem.Allocator, window_id: u64, cap: usize): MorphSession ! RaiiColError {
        let s = MorphSession{
            window_id: window_id,
            captured: ManagedVec<MorphSnapshot>.init(alloc),
        };
        let ok = false;
        defer if (!ok) s.~init();
        if (cap > 0) s.captured.reserve(cap)?;
        ok = true;
        return s;
    }

    /// Step 1: captures mid-flight snapshots from the currently running image before `dlclose`.
    fn captureFromFrame(
        *_, t: &Tracks, eph: &ScrollEphemera, frame: &SlabFrame,
        shown_ns: u64, now_ns: u64,
    ): usize ! RaiiColError {
        captureMorph(t, eph, frame, _.window_id, shown_ns, now_ns, *_.captured)?;
        return _.captured.len;
    }

    /// Step 2: commits the swap into the incoming image, sweeping old tracks, resetting input
    /// state, and pushing only unique finite snapshots for surviving `members`.
    fn beginResume(
        *_, t: *Tracks, eph: *ScrollEphemera, members: []const OwnerMember,
        samples_override: []const MorphSnapshot,
    ): MorphResumeReport ! RaiiColError {
        const src = if (samples_override.len > 0) samples_override else _.captured.asSlice();
        t.sweep(std.math.maxInt(u64));
        t.morph.beginResume();
        _.image_revision += 1;
        let matched: usize = 0;
        let skipped: usize = 0;
        let i: usize = 0;
        while (i < members.len) : (i += 1) {
            const m = members[i];
            const k = StyleKey{ window: _.window_id, id: m.key_bits, owner_gen: m.gen };
            if (snap := resumeMorphSnapshot(src, k)) {
                t.morph.pushSample(snap)?;
                matched += 1;
            } else {
                skipped += 1;
            }
        }
        eph.clearInputState();
        _.last_report = MorphResumeReport{
            total_members: members.len,
            matched_samples: matched,
            skipped_unmatched: skipped,
        };
        return _.last_report;
    }

    /// Step 3: matches captured samples against the incoming declaration and seeds every matched
    /// row's position, extent, alpha, and surface springs in one pass.
    fn applyToIncoming(
        *_, t: *Tracks, eph: &ScrollEphemera, d: &Decl, laid_rects: []const Rect, now_ns: u64,
    ): usize ! RaiiColError {
        if (!t.morph.pending) return 0;
        t.morph.matchRows(d)?;
        t.refreshDups(d.id.asSlice())?;
        let seeded: usize = 0;
        let i: usize = 0;
        while (i < d.len() && i < laid_rects.len) : (i += 1) {
            if (t.morph.at(i) != null) {
                resumeRow(t, d, eph, i, laid_rects[i], 0.0, 0.0, now_ns)?;
                seeded += 1;
            }
        }
        t.morph.pending = false;
        return seeded;
    }

    fn capturedSlice(): []const MorphSnapshot { return _.captured.asSlice(); }

    fn validCount(): usize {
        let count: usize = 0;
        const s = _.captured.asSlice();
        let i: usize = 0;
        while (i < s.len) : (i += 1) {
            if (sampleFinite(s[i])) count += 1;
        }
        return count;
    }

    fn clear(*_) {
        _.captured.clearRetainingCapacity();
        _.last_report = MorphResumeReport{};
    }

    fn deinit(*_) { _.~init(); }
    ~init() { _.captured.~init(); }
}

// ============================================================================
// Motion Quality Trace Verification (`MotionTrace`, `Clean`)
// ============================================================================

/// Recorded trajectory `(t_ns, x, v)` across presented frames for automated motion hygiene checks.
pub struct MotionTrace {
    t_ns: ManagedVec<u64>, x: ManagedVec<f32>, v: ManagedVec<f32>,

    static fn init(alloc: std.mem.Allocator, cap: usize): MotionTrace ! RaiiColError {
        let tr = MotionTrace{
            t_ns: ManagedVec<u64>.init(alloc), x: ManagedVec<f32>.init(alloc), v: ManagedVec<f32>.init(alloc),
        };
        let ok = false; defer if (!ok) tr.~init();
        if (cap > 0) { tr.t_ns.reserve(cap)?; tr.x.reserve(cap)?; tr.v.reserve(cap)?; }
        ok = true;
        return tr;
    }

    fn push(*_, ts: u64, p: Pose): void ! RaiiColError { _.t_ns.push(ts)?; _.x.push(p.x)?; _.v.push(p.v)?; }
    fn clear(*_) { _.t_ns.clearRetainingCapacity(); _.x.clearRetainingCapacity(); _.v.clearRetainingCapacity(); }
    fn assertClean(goal: f32, eps: f32): Clean { return traceCheck(_.t_ns.asSlice(), _.x.asSlice(), _.v.asSlice(), goal, eps, false); }
    fn assertBouncy(goal: f32, eps: f32): Clean { return traceCheck(_.t_ns.asSlice(), _.x.asSlice(), _.v.asSlice(), goal, eps, true); }

    fn lateFrames(goal: f32, eps: f32, settle_ns: u64): u64 {
        let late: u64 = 0;
        let k: usize = 0;
        while (k < _.x.len) : (k += 1) {
            if (_.t_ns.buf[k] > settle_ns) {
                const xv = _.x.buf[k];
                if (!isFiniteF32(xv) || absF32(xv - goal) > eps) late += 1;
            }
        }
        return late;
    }

    fn deinit(*_) { _.~init(); }
    ~init() { _.t_ns.~init(); _.x.~init(); _.v.~init(); }
}

/// Summary produced by `MotionTrace.assertClean` / `assertBouncy`.
pub struct Clean {
    frames: u64 = 0, pops: u64 = 0, reversals: u64 = 0, landed: bool = false, jiggles: u64 = 0,
    fn ok(): bool { return _.pops == 0 && _.reversals == 0 && _.jiggles == 0 && _.landed; }
}

fn traceCheck(t_ns: []const u64, x: []const f32, v: []const f32, goal: f32, eps: f32, bouncy: bool): Clean {
    const n = x.len;
    let pops: u64 = 0; let reversals: u64 = 0; let jiggles: u64 = 0;
    if (n == 1 && (!isFiniteF32(x[0]) || !isFiniteF32(v[0]))) pops = 1;
    let k: usize = 1;
    while (k < n) : (k += 1) {
        const dt: f32 = if (t_ns[k] > t_ns[k - 1]) (((t_ns[k] - t_ns[k - 1]) as f32) / NS_PER_S) else 0.0;
        const dx = x[k] - x[k - 1];
        const a = absF32(v[k - 1]); const b = absF32(v[k]);
        const speed = if (a > b) a else b;
        if (!isFiniteF32(x[k - 1]) || !isFiniteF32(x[k]) || !isFiniteF32(v[k - 1])
            || !isFiniteF32(v[k]) || !isFiniteF32(dx) || absF32(dx) > 1.25 * speed * dt + eps) pops += 1;
        if (!bouncy && (goal - x[k - 1]) * dx < 0.0 && absF32(dx) > eps) reversals += 1;
        if (k >= 3) {
            const s0 = x[k - 2] - x[k - 3];
            const s1 = x[k - 1] - x[k - 2];
            if (isFiniteF32(s0) && isFiniteF32(s1) && isFiniteF32(dx)
                && s0 * s1 < 0.0 && s1 * dx < 0.0 && (absF32(s1) > eps || absF32(dx) > eps)) jiggles += 1;
        }
    }
    let landed = false;
    if (n > 0) {
        const lx = x[n - 1]; const lv = v[n - 1];
        landed = if (bouncy) (isFiniteF32(lx) && absF32(lx - goal) <= eps && lv == 0.0) else (lx == goal && lv == 0.0);
    }
    return Clean{ frames: n as u64, pops: pops, reversals: reversals, landed: landed, jiggles: jiggles };
}
