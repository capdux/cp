// Origin: Ported from _ref/blood/pkg/ui/slab/motion.blood (MIT, anomalyco/blood, commit 302a713fa5f2)
// Closed-form commit-phase motion engine (`Tracks`, `Sprung`, `IdIndex`, `SizeInputs`),
// premultiplied linear RGBA surface transitions (from `motion/style.blood`), size placement springs
// (from `motion/size.blood`), FLIP translation & shared-element handoffs, enter/exit ghost fades
// with faintest-ghost eviction, and motion quality trace verification (`MotionTrace`, `Clean`).
// Reuses `@cap/motion` for all closed-form spring math. Pure Safe CP Strict-RAII.

import std from "std";
import { ManagedVec, RaiiColError } from "cap:col";
import {
    Spring, Pose, Form, Segment, MAX_SETTLE, SWIFT, REFLOW,
    segment, pose, settleWithin,
} from "../../../motion/src/index.cp";
import {
    Color, Id, NO_KEY, NO_NODE, Rect, absF32, clamp01, isFiniteF32, maxF32, minF32, nonnegF32,
} from "../gpu/abi.cp";
import { Direction, Font, Sizing, Style, Transition } from "../style.cp";
import {
    Channel, Curve, MorphSnapshot, MotionPref, Prop, StyleTarget, boundedSpring, springFromSpec,
} from "../motion/track.cp";
import {
    Decl, FADE_TEXT_FIELD, FADE_TEXT_PLACEHOLDER, FadeIcon, FadeImage, FadeText, FrameKind, Laid,
    NO_SLOT, NodeKind, Share, Shown, TextSlide, isGhostableKind, tableSize,
} from "./slab.cp";

// ============================================================================
// Constants, Tolerances & Closed-Form `Sprung` Segment
// ============================================================================

pub const NS_PER_S: f32 = 1_000_000_000.0;
pub const INITIAL_TRACK_CAP: usize = 64;
const COMPOSE_VEL_FACTOR: f32 = 62.5;
const GHOST_SCAN_LIMIT: usize = 16;

pub const FILL_LANES: [4]Prop = [Prop.Red, Prop.Green, Prop.Blue, Prop.FillAlpha];
pub const SNAP_PROPS: [16]Prop = [
    Prop.X, Prop.Y, Prop.Alpha, Prop.Shared,
    Prop.Width, Prop.Height, Prop.Radius, Prop.Border,
    Prop.Red, Prop.Green, Prop.Blue, Prop.FillAlpha,
    Prop.OffsetW, Prop.OffsetH, Prop.Scale, Prop.Rotation,
];

/// Settle position tolerance for property `p`.
pub fn epsOf(p: Prop): f32 {
    switch (p) {
        .X, .Y, .Width, .Height, .OffsetW, .OffsetH => return 0.25,
        .Radius => return 0.1,
        .Alpha, .Scroll, .Border, .Rotation => return 0.01,
        .Scale, .Shared, .Red, .Green, .Blue, .FillAlpha => return 0.001,
    }
}

/// Resolves the effective `@cap/motion.Spring` for `(pref, prop, custom)`.
pub fn resolveSpring(pref: MotionPref, prop: Prop, custom: Transition): Spring? {
    const ch = prop.channel();
    const fallback: Spring = if (ch == Channel.Fade) SWIFT.enter else REFLOW.enter;
    let curve: Curve = Curve.Inherit;
    switch (custom) {
        .Inherit => { curve = Curve.Inherit; },
        .Snap => { curve = Curve.Snap; },
        .Curve spec => { curve = Curve.spring(springFromSpec(spec)); },
    }
    const resolved = Curve.resolve(curve, pref, ch, fallback);
    switch (resolved) {
        .SpringCurve s => return s,
        else => return null,
    }
}

/// One closed-form sprung scalar segment active on `[start_ns, end_ns)`.
pub struct Sprung {
    seg: Segment = Segment{ target: 0.0, x0: 0.0, v0: 0.0, form: Form.Rest },
    start_ns: u64 = 0,
    end_ns: u64 = 0,

    static fn rest(x: f32): Sprung {
        const rx: f32 = if (isFiniteF32(x)) x else 0.0;
        return Sprung{
            seg: Segment{ target: rx, x0: rx, v0: 0.0, form: Form.Rest },
            start_ns: 0,
            end_ns: 0,
        };
    }

    static fn fromSpring(spring_opt: Spring?, origin: Pose, to_val: f32, t_ns: u64, eps: f32): Sprung {
        if (s := spring_opt) {
            const res = boundedSpring(s, origin.x, origin.v, to_val, eps);
            const span: u64 = if (res.settle > 0.0 && isFiniteF32(res.settle)) ((res.settle * NS_PER_S) as u64) else 0;
            return Sprung{ seg: res.seg, start_ns: t_ns, end_ns: t_ns +| span };
        }
        return Sprung.rest(to_val);
    }

    fn at(t_ns: u64): Pose {
        if (t_ns >= _.end_ns) return Pose{ x: _.seg.target, v: 0.0 };
        if (t_ns <= _.start_ns) return Pose{ x: _.seg.x0, v: _.seg.v0 };
        return pose(_.seg, ((t_ns - _.start_ns) as f32) / NS_PER_S);
    }

    fn busy(t_ns: u64): bool { return t_ns < _.end_ns; }
}

fn isRelaxedProp(prop: Prop): bool {
    switch (prop) {
        .X, .Y, .Width, .Height, .OffsetW, .OffsetH, .Radius, .Alpha => return true,
        else => return false,
    }
}

fn sprungForProp(spring_opt: Spring?, origin: Pose, to_val: f32, t_ns: u64, prop: Prop): Sprung {
    const eps = epsOf(prop);
    if (!isRelaxedProp(prop)) return Sprung.fromSpring(spring_opt, origin, to_val, t_ns, eps);
    if (s := spring_opt) {
        const seg = segment(s, origin.x, origin.v, to_val);
        const settle = settleWithin(seg, eps, eps * COMPOSE_VEL_FACTOR);
        if (settle < MAX_SETTLE) {
            const span: u64 = if (settle > 0.0) ((settle * NS_PER_S) as u64) else 0;
            return Sprung{ seg: seg, start_ns: t_ns, end_ns: t_ns +| span };
        }
        return Sprung.fromSpring(s, origin, to_val, t_ns, eps);
    }
    return Sprung.rest(to_val);
}

// ============================================================================
// Track Ownership Modes, Open-Addressed `IdIndex` & `MorphBuffer`
// ============================================================================

/// Ownership and color-space mode of a track entry.
pub enum TrackPin {
    Auto, AutoPremul, AutoHold: bool, Pinned: bool,
    fn isPinned(): bool { switch (_) { .Pinned _ => return true, else => return false } }
    fn isAutoPremul(): bool { switch (_) { .AutoPremul => return true, else => return false } }
    fn isAutoHold(): bool { switch (_) { .AutoHold _ => return true, else => return false } }
    fn isSettled(): bool {
        switch (_) { .Pinned s => return s, .AutoHold s => return s, else => return false }
    }
    fn eql(other: TrackPin): bool {
        switch (_) {
            .Auto => switch (other) { .Auto => return true, else => return false },
            .AutoPremul => switch (other) { .AutoPremul => return true, else => return false },
            .AutoHold a => switch (other) { .AutoHold b => return a == b, else => return false },
            .Pinned a => switch (other) { .Pinned b => return a == b, else => return false },
        }
    }
}

/// One active moving `(Id, Prop)` entry.
pub struct Moving { id: Id = NO_KEY, prop: Prop = Prop.X, s: Sprung = Sprung{}, pin: TrackPin = TrackPin.Auto }

/// The rect a shared tag's previous holder was shown at, which `id` interpolates out of.
pub struct Handoff { id: Id = NO_KEY, origin_rect: Rect = Rect{} }

/// Power-of-two open-addressed index mapping `Id` -> first row index in a parallel `Id` column.
pub struct IdIndex {
    slots: ManagedVec<u32>, mask: usize = 0, duplicates: bool = false,

    static fn init(alloc: std.mem.Allocator, cap: usize): IdIndex ! RaiiColError {
        const size = tableSize(cap);
        let slots = ManagedVec<u32>.init(alloc);
        let ok = false; defer if (!ok) slots.~init();
        slots.reserve(size)?;
        let i: usize = 0; while (i < size) : (i += 1) { slots.appendAssumeCapacity(NO_SLOT); }
        ok = true;
        return IdIndex{ slots: move slots, mask: size - 1, duplicates: false };
    }

    fn fill(*_, ids: []const Id): void ! RaiiColError { _.fillFrom(ids, 0)?; }

    fn fillFrom(*_, ids: []const Id, start_at: usize): void ! RaiiColError {
        const start = if (start_at < ids.len) start_at else ids.len;
        const size = tableSize(ids.len - start);
        _.duplicates = false;
        if (size > _.slots.len) {
            _.slots.clearRetainingCapacity(); _.slots.reserve(size)?;
            let k: usize = 0; while (k < size) : (k += 1) { _.slots.appendAssumeCapacity(NO_SLOT); }
        } else {
            let k: usize = 0; while (k < size) : (k += 1) { _.slots.buf[k] = NO_SLOT; }
        }
        _.mask = size - 1;
        let i: usize = start;
        while (i < ids.len) : (i += 1) {
            let k: usize = (ids[i].bits as usize) & _.mask;
            while (true) {
                const at = _.slots.buf[k];
                if (at == NO_SLOT || ids[at as usize].eql(ids[i])) break;
                k = (k + 1) & _.mask;
            }
            if (_.slots.buf[k] == NO_SLOT) _.slots.buf[k] = i as u32 else _.duplicates = true;
        }
    }

    fn find(ids: []const Id, id: Id): usize? {
        if (_.slots.len == 0) return null;
        let k: usize = (id.bits as usize) & _.mask;
        while (true) {
            const at = _.slots.buf[k];
            if (at == NO_SLOT) return null;
            if (ids[at as usize].eql(id)) return at as usize;
            k = (k + 1) & _.mask;
        }
    }

    fn clearSlots(*_) {
        let i: usize = 0; while (i < _.slots.len) : (i += 1) { _.slots.buf[i] = NO_SLOT; }
        _.duplicates = false;
    }

    fn deinit(*_) { _.~init(); }
    ~init() { _.slots.~init(); _.mask = 0; _.duplicates = false; }
}

/// Reload morph sample buffer owned by `Tracks` and driven by `motion/morph.cp`.
pub struct MorphBuffer {
    pending: bool = false, samples: ManagedVec<MorphSnapshot>, rows: ManagedVec<u32>,

    static fn init(alloc: std.mem.Allocator, cap: usize): MorphBuffer ! RaiiColError {
        let m = MorphBuffer{ samples: ManagedVec<MorphSnapshot>.init(alloc), rows: ManagedVec<u32>.init(alloc) };
        let ok = false; defer if (!ok) m.~init();
        if (cap > 0) { m.samples.reserve(cap)?; m.rows.reserve(cap)?; }
        ok = true;
        return m;
    }

    fn beginResume(*_) { _.samples.clearRetainingCapacity(); _.rows.clearRetainingCapacity(); _.pending = true; }
    fn pushSample(*_, sample: MorphSnapshot): void ! RaiiColError { _.samples.push(sample)?; }

    /// Matches captured samples against `decl.id` and `decl.owner_gen`.
    fn matchRows(*_, d: &Decl): void ! RaiiColError {
        _.rows.clearRetainingCapacity();
        const og = d.owner_gen.asSlice(); const ids = d.id.asSlice(); const samps = _.samples.asSlice();
        let i: usize = 0;
        while (i < og.len && i < ids.len) : (i += 1) {
            let found: u32 = NO_SLOT;
            let j: usize = 0;
            while (j < samps.len) : (j += 1) {
                const k = samps[j].key;
                if (k.id == ids[i].bits && k.owner_gen == og[i]) { found = j as u32; break; }
            }
            _.rows.push(found)?;
        }
    }

    fn at(i: usize): MorphSnapshot? {
        if (i >= _.rows.len || _.rows.buf[i] == NO_SLOT) return null;
        const r: usize = _.rows.buf[i] as usize;
        return if (r < _.samples.len) _.samples.buf[r] else null;
    }

    fn clear(*_) { _.pending = false; _.samples.clearRetainingCapacity(); _.rows.clearRetainingCapacity(); }
    fn deinit(*_) { _.~init(); }
    ~init() { _.samples.~init(); _.rows.~init(); _.pending = false; }
}

pub struct SizedNode { id: Id = NO_KEY, row: usize = 0 }

/// Animated width/height override columns fed into layout when size springs are active.
pub struct SizeInputs {
    widths: ManagedVec<Sizing>, heights: ManagedVec<Sizing>, active: ManagedVec<SizedNode>,

    static fn init(alloc: std.mem.Allocator, cap: usize): SizeInputs ! RaiiColError {
        let s = SizeInputs{
            widths: ManagedVec<Sizing>.init(alloc), heights: ManagedVec<Sizing>.init(alloc),
            active: ManagedVec<SizedNode>.init(alloc),
        };
        let ok = false; defer if (!ok) s.~init();
        if (cap > 0) { s.widths.reserve(cap)?; s.heights.reserve(cap)?; s.active.reserve(cap)?; }
        ok = true;
        return s;
    }

    fn clear(*_) { _.widths.clearRetainingCapacity(); _.heights.clearRetainingCapacity(); _.active.clearRetainingCapacity(); }
    fn deinit(*_) { _.~init(); }
    ~init() { _.widths.~init(); _.heights.~init(); _.active.~init(); }
}

// ============================================================================
// Premultiplied Linear RGBA & Style Metric Helpers (from motion/style.blood)
// ============================================================================

@inline
pub fn finiteOrZero(x: f32): f32 { return if (isFiniteF32(x)) x else 0.0; }

@inline
pub fn clampedVel(p: Pose): f32 {
    return if (p.x >= 0.0 && p.x <= 1.0) finiteOrZero(p.v) else 0.0;
}

/// Converts a presented `radius` or `border_w` back to local points at composed `scale`.
@inline
pub fn unscaleStyleMetric(presented: f32, scale_val: f32, fallback: f32): f32 {
    if (scale_val == 1.0) return presented;
    if (!(scale_val > 0.0) || !isFiniteF32(scale_val) || !isFiniteF32(presented)) return fallback;
    if (fallback * scale_val == presented) return fallback;
    const local = presented / scale_val;
    return if (isFiniteF32(local)) local else fallback;
}

/// Converts straight linear RGBA into premultiplied linear RGBA.
@inline
pub fn premulRgba(rgba: [4]f32): [4]f32 {
    const a = clamp01(rgba[3]);
    if (!(a > 0.0)) return [0.0, 0.0, 0.0, 0.0];
    return [finiteOrZero(rgba[0]) * a, finiteOrZero(rgba[1]) * a, finiteOrZero(rgba[2]) * a, a];
}

/// Converts straight linear RGBA velocity into premultiplied velocity via `d(c*a)/dt = c'*a + c*a'`.
@inline
pub fn premulVelocity(origin_rgba: [4]f32, vel: [4]f32): [4]f32 {
    const a = clamp01(origin_rgba[3]);
    const da = finiteOrZero(vel[3]);
    let out: [4]f32 = [0.0, 0.0, 0.0, da];
    let k: usize = 0;
    while (k < 3) : (k += 1) {
        const c = finiteOrZero(origin_rgba[k]);
        const dc = finiteOrZero(vel[k]);
        out[k] = finiteOrZero(dc * a + c * da);
    }
    return out;
}

/// Extracts a `StyleTarget` from `Style`.
pub fn styleTarget(s: Style): StyleTarget {
    const c = s.bg ?? Color.clear();
    return StyleTarget{
        radius: nonnegF32(s.radius),
        border_w: nonnegF32(s.border_w),
        fill_rgba: [c.r, c.g, c.b, c.a],
        alpha: clamp01(s.opacity),
    };
}

fn optColorSame(a: Color?, b: Color?): bool {
    if (ca := a) {
        if (cb := b) return ca.eql(cb);
        return false;
    }
    return b == null;
}

enum TrackBucketKind { Plain, Sizing, Styling, Stretching }

@inline
fn trackKindOf(p: Prop): TrackBucketKind {
    switch (p) {
        .Width, .Height => return TrackBucketKind.Sizing,
        .Radius, .Border, .Red, .Green, .Blue, .FillAlpha => return TrackBucketKind.Styling,
        .OffsetW, .OffsetH => return TrackBucketKind.Stretching,
        else => return TrackBucketKind.Plain,
    }
}

@inline
fn homeBucket(id: Id, prop: Prop, mask: usize): usize {
    return ((id.bits ^ (prop.bits() *% 11400714819323198485)) as usize) & mask;
}

// ============================================================================
// Core Motion Track Table (`Tracks`)
// ============================================================================

/// A window's active closed-form motion tracks keyed by `(Id, Prop)`, shared-element handoffs,
/// duplicate-ID rejection set, and hot-reload `MorphBuffer`.
pub struct Tracks {
    pref: MotionPref = MotionPref.Full, items: ManagedVec<Moving>, items_cap: usize = 0,
    keyed: IdIndex, handoffs: ManagedVec<Handoff>, was: IdIndex, now: IdIndex, dups: ManagedVec<Id>,
    sizing: bool = false, styling: bool = false, stretching: bool = false,
    sizing_count: usize = 0, styling_count: usize = 0, stretching_count: usize = 0,
    morph: MorphBuffer,

    static fn init(alloc: std.mem.Allocator, cap: usize): Tracks ! RaiiColError {
        const track_cap: usize = if (cap == 0) 0 else INITIAL_TRACK_CAP;
        const hand_cap: usize = if (cap == 0) 0 else (if (16 > cap * 2) 16 else cap * 2);
        let keyed = IdIndex.init(alloc, track_cap)?; let ok_k = false; defer if (!ok_k) keyed.~init();
        let was = IdIndex.init(alloc, cap * 2)?; let ok_w = false; defer if (!ok_w) was.~init();
        let now = IdIndex.init(alloc, cap)?; let ok_n = false; defer if (!ok_n) now.~init();
        let morph = MorphBuffer.init(alloc, cap)?; let ok_m = false; defer if (!ok_m) morph.~init();
        let t = Tracks{
            pref: MotionPref.Full, items: ManagedVec<Moving>.init(alloc), items_cap: track_cap,
            keyed: move keyed, handoffs: ManagedVec<Handoff>.init(alloc), was: move was,
            now: move now, dups: ManagedVec<Id>.init(alloc), morph: move morph,
        };
        ok_k = true; ok_w = true; ok_n = true; ok_m = true;
        let ok = false; defer if (!ok) t.~init();
        if (track_cap > 0) t.items.reserve(track_cap)?;
        if (hand_cap > 0) t.handoffs.reserve(hand_cap)?;
        if (cap > 0) t.dups.reserve(cap)?;
        ok = true;
        return t;
    }

    fn spring(prop: Prop): Spring? { return resolveSpring(_.pref, prop, Transition.Inherit); }

    fn trackProbe(id: Id, prop: Prop): usize {
        let k = homeBucket(id, prop, _.keyed.mask);
        while (true) {
            const slot_val = _.keyed.slots.buf[k];
            if (slot_val == NO_SLOT) return k;
            const it = _.items.buf[slot_val as usize];
            if (it.id.eql(id) && it.prop == prop) return k;
            k = (k + 1) & _.keyed.mask;
        }
    }

    fn slot(id: Id, prop: Prop): usize {
        if (_.keyed.slots.len == 0) return _.items.len;
        const slot_val = _.keyed.slots.buf[_.trackProbe(id, prop)];
        return if (slot_val == NO_SLOT) _.items.len else (slot_val as usize);
    }

    fn reindexInPlace(*_) {
        _.keyed.clearSlots();
        let i: usize = 0;
        while (i < _.items.len) : (i += 1) {
            const k = _.trackProbe(_.items.buf[i].id, _.items.buf[i].prop);
            _.keyed.slots.buf[k] = i as u32;
        }
    }

    fn reindex(*_): void ! RaiiColError {
        const n = _.items.len;
        if (n > _.keyed.slots.len / 2) {
            const new_size = tableSize(n);
            _.keyed.slots.clearRetainingCapacity();
            _.keyed.slots.reserve(new_size)?;
            let k: usize = 0;
            while (k < new_size) : (k += 1) { _.keyed.slots.appendAssumeCapacity(NO_SLOT); }
            _.keyed.mask = new_size - 1;
        }
        _.reindexInPlace();
    }

    fn unkey(*_, k_start: usize) {
        const mask = _.keyed.mask;
        _.keyed.slots.buf[k_start] = NO_SLOT;
        let hole = k_start;
        let j = (k_start + 1) & mask;
        while (true) {
            const slot_val = _.keyed.slots.buf[j];
            if (slot_val == NO_SLOT) break;
            const it = _.items.buf[slot_val as usize];
            const h = homeBucket(it.id, it.prop, mask);
            const dist_home = (j + mask + 1 - h) & mask;
            const dist_hole = (j + mask + 1 - hole) & mask;
            if (dist_home >= dist_hole) {
                _.keyed.slots.buf[hole] = slot_val;
                _.keyed.slots.buf[j] = NO_SLOT;
                hole = j;
            }
            j = (j + 1) & mask;
        }
    }

    fn clearTrackFlags(*_) {
        _.sizing = false; _.styling = false; _.stretching = false;
        _.sizing_count = 0; _.styling_count = 0; _.stretching_count = 0;
    }

    fn note(*_, p: Prop) {
        switch (trackKindOf(p)) {
            .Sizing => { _.sizing_count += 1; _.sizing = true; },
            .Styling => { _.styling_count += 1; _.styling = true; },
            .Stretching => { _.stretching_count += 1; _.stretching = true; },
            .Plain => {},
        }
    }

    fn unnote(*_, p: Prop) {
        switch (trackKindOf(p)) {
            .Sizing => {
                if (_.sizing_count > 0) _.sizing_count -= 1;
                _.sizing = _.sizing_count > 0;
            },
            .Styling => {
                if (_.styling_count > 0) _.styling_count -= 1;
                _.styling = _.styling_count > 0;
            },
            .Stretching => {
                if (_.stretching_count > 0) _.stretching_count -= 1;
                _.stretching = _.stretching_count > 0;
            },
            .Plain => {},
        }
    }

    fn unpremulPose(id: Id, pp: Pose, now_ns: u64): Pose {
        const sa = _.slot(id, Prop.FillAlpha);
        if (sa >= _.items.len || _.items.buf[sa].pin.isPinned()) return pp;
        const fp = _.items.buf[sa].s.at(now_ns);
        const a = clamp01(fp.x);
        if (!(a > 0.0)) return Pose{ x: 0.0, v: 0.0 };
        const c = finiteOrZero(finiteOrZero(pp.x) / a);
        const dc = finiteOrZero((finiteOrZero(pp.v) - c * clampedVel(fp)) / a);
        return Pose{ x: c, v: dc };
    }

    fn value(id: Id, p: Prop, fallback: f32, now_ns: u64): Pose {
        const i = _.slot(id, p);
        if (i >= _.items.len) return Pose{ x: fallback, v: 0.0 };
        const it = _.items.buf[i];
        const cur = it.s.at(now_ns);
        if (it.pin.isAutoPremul()) return _.unpremulPose(id, cur, now_ns);
        return cur;
    }

    /// Samples `prop` of `id` at `t_ns` (returns resting value with zero velocity when untracked).
    fn at(id: Id, prop: Prop, t_ns: u64): Pose { return _.value(id, prop, prop.rest(), t_ns); }

    /// Samples local opacity before ancestor multiplication.
    fn opacity(id: Id, rest_val: f32, t_ns: u64): Pose { return _.value(id, Prop.Alpha, clamp01(rest_val), t_ns); }

    fn hasTrack(id: Id, prop: Prop): bool { return _.slot(id, prop) < _.items.len; }

    fn isPinned(id: Id, prop: Prop): bool {
        const i = _.slot(id, prop);
        return i < _.items.len && _.items.buf[i].pin.isPinned();
    }

    fn sizingBusy(t_ns: u64): bool {
        if (!_.sizing) return false;
        const its = _.items.asSlice();
        let i: usize = 0;
        while (i < its.len) : (i += 1) {
            if ((its[i].prop == Prop.Width || its[i].prop == Prop.Height) && its[i].s.busy(t_ns)) return true;
        }
        return false;
    }

    fn busy(t_ns: u64): bool {
        const its = _.items.asSlice();
        let i: usize = 0;
        while (i < its.len) : (i += 1) {
            if (its[i].s.busy(t_ns)) return true;
        }
        return false;
    }

    fn dropTrack(*_, id: Id, prop: Prop) {
        if (_.items.len == 0 || _.keyed.slots.len == 0) return;
        const k = _.trackProbe(id, prop);
        const slot_val = _.keyed.slots.buf[k];
        if (slot_val != NO_SLOT) {
            const i: usize = slot_val as usize;
            const n = _.items.len;
            _.unkey(k);
            if (i + 1 < n) {
                const last_item = _.items.buf[n - 1];
                const last_k = _.trackProbe(last_item.id, last_item.prop);
                _.keyed.slots.buf[last_k] = slot_val;
                _.items.buf[i] = last_item;
            }
            _.items.truncate(n - 1);
            if (n == 1) {
                _.clearTrackFlags();
            } else {
                _.unnote(prop);
            }
        }
    }

    fn putTrack(*_, id: Id, prop: Prop, origin: Pose, to_val: f32, t_ns: u64, custom: Transition, pin: TrackPin): void ! RaiiColError {
        if (custom.eql(Transition.Snap) && !pin.isPinned()) {
            if (!_.isPinned(id, prop)) _.dropTrack(id, prop);
            return;
        }
        const sp = resolveSpring(_.pref, prop, custom);
        const entry = Moving{ id: id, prop: prop, s: sprungForProp(sp, origin, to_val, t_ns, prop), pin: pin };
        const k = _.trackProbe(id, prop);
        const slot_val = _.keyed.slots.buf[k];
        if (slot_val != NO_SLOT) {
            _.items.buf[slot_val as usize] = entry;
        } else {
            _.note(prop);
            _.keyed.slots.buf[k] = _.items.len as u32;
            _.items.push(entry)?;
            if (_.items.len > _.items_cap) _.items_cap = _.items.len;
            if (_.items.len > _.keyed.slots.len / 2) _.reindex()?;
        }
    }

    fn transition(*_, id: Id, prop: Prop, origin: Pose, to_val: f32, t_ns: u64, custom: Transition): void ! RaiiColError {
        _.putTrack(id, prop, origin, to_val, t_ns, custom, TrackPin.Auto)?;
    }

    fn to(*_, id: Id, prop: Prop, origin: Pose, to_val: f32, t_ns: u64): void ! RaiiColError {
        _.transition(id, prop, origin, to_val, t_ns, Transition.Inherit)?;
    }

    /// Converts active `.AutoPremul` RGB lanes for `id` back to straight `.Auto` / `.AutoHold`
    /// before `.FillAlpha` is pinned independently.
    fn unpremulRgb(*_, id: Id, now_ns: u64) {
        const n = _.items.len;
        const sa = _.slot(id, Prop.FillAlpha);
        if (sa >= n || _.items.buf[sa].pin.isPinned()) return;
        const fa = _.items.buf[sa];
        const fp = fa.s.at(now_ns);
        const a_now = clamp01(fp.x);
        const da_now = clampedVel(fp);
        const a_target = clamp01(fa.s.seg.target);
        const next_pin: TrackPin = if (a_target > 0.0) TrackPin.Auto else TrackPin{ .AutoHold = false };
        const unit_rest = a_now == 1.0 && da_now == 0.0 && a_target == 1.0 && !fa.s.busy(now_ns);
        let k: usize = 0;
        while (k < 3) : (k += 1) {
            const lane = FILL_LANES[k];
            const ix = _.slot(id, lane);
            if (ix >= n) continue;
            let it = _.items.buf[ix];
            if (!it.pin.isAutoPremul()) continue;
            it.pin = next_pin;
            if (!unit_rest) {
                const pp = it.s.at(now_ns);
                const c_now: f32 = if (a_now > 0.0) finiteOrZero(finiteOrZero(pp.x) / a_now) else 0.0;
                const dc_now: f32 = if (a_now > 0.0) finiteOrZero((finiteOrZero(pp.v) - c_now * da_now) / a_now) else 0.0;
                const c_target: f32 = if (a_target > 0.0) finiteOrZero(it.s.seg.target / a_target) else c_now;
                it.s = Sprung.fromSpring(_.spring(lane), Pose{ x: c_now, v: dc_now }, c_target, now_ns, epsOf(lane));
            }
            _.items.buf[ix] = it;
        }
    }

    /// Starts or retargets an explicit pinned animation track persisting across rebuilds.
    fn animate(*_, id: Id, prop: Prop, origin: Pose, to_val: f32, t_ns: u64, custom: Transition): void ! RaiiColError {
        if (prop == Prop.FillAlpha && _.styling) _.unpremulRgb(id, t_ns);
        _.putTrack(id, prop, origin, to_val, t_ns, custom, TrackPin{ .Pinned = false })?;
    }

    /// Retargets `(id, prop)` toward `to_val` from its exact current `(x, v)` at `t_ns`.
    fn retarget(*_, id: Id, prop: Prop, to_val: f32, t_ns: u64): void ! RaiiColError {
        const p = _.at(id, prop, t_ns);
        _.to(id, prop, p, to_val, t_ns)?;
    }

    /// Sends `(id, prop)` toward `to_val`, ignoring intervening rebuilds with the same target.
    fn toward(*_, id: Id, p: Prop, x: f32, v: f32, to_val: f32, now_ns: u64, custom: Transition): void ! RaiiColError {
        if (custom.eql(Transition.Snap)) {
            if (!_.isPinned(id, p)) _.dropTrack(id, p);
            return;
        }
        const i = _.slot(id, p);
        let origin = Pose{ x: x, v: v };
        if (i < _.items.len) {
            if (_.items.buf[i].pin.isPinned() || _.items.buf[i].s.seg.target == to_val) return;
            origin = _.items.buf[i].s.at(now_ns);
        } else if (x == to_val && v == 0.0) {
            return;
        }
        _.transition(id, p, origin, to_val, now_ns, custom)?;
    }

    fn towardFill(
        *_, id: Id, p: Prop, x: f32, v: f32, to_val: f32, to_straight: f32,
        keep_hold: bool, now_ns: u64, custom: Transition, pin: TrackPin, a_seed: f32, da_seed: f32,
    ): void ! RaiiColError {
        if (custom.eql(Transition.Snap)) {
            if (!_.isPinned(id, p)) _.dropTrack(id, p);
            return;
        }
        const i = _.slot(id, p);
        let origin = Pose{ x: x, v: v };
        if (i < _.items.len) {
            const it = _.items.buf[i];
            if (it.pin.isPinned()) return;
            if (keep_hold && it.pin.isAutoHold()) return;
            if (it.pin.eql(pin) && it.s.seg.target == to_val) return;
            const cur = it.s.at(now_ns);
            if (pin.isAutoPremul() && !it.pin.isAutoPremul()) {
                const cx = finiteOrZero(cur.x);
                const cv = finiteOrZero(cur.v);
                origin = Pose{ x: finiteOrZero(cx * a_seed), v: finiteOrZero(cv * a_seed + cx * da_seed) };
            } else {
                origin = cur;
            }
        } else if (x == to_val && v == 0.0 && (!pin.isAutoPremul() || (to_val == 0.0 && to_straight == 0.0))) {
            return;
        }
        _.putTrack(id, p, origin, to_val, now_ns, custom, pin)?;
    }

    fn surfaceTo(*_, id: Id, origin_st: StyleTarget, vel_st: StyleTarget, style: Style, now_ns: u64): void ! RaiiColError {
        const to_st = styleTarget(style);
        const custom = style.transition;
        _.toward(id, Prop.Radius, origin_st.radius, vel_st.radius, to_st.radius, now_ns, custom)?;
        _.toward(id, Prop.Border, origin_st.border_w, vel_st.border_w, to_st.border_w, now_ns, custom)?;
        if (style.bg == null) {
            if (_.styling) {
                let k: usize = 0;
                while (k < 4) : (k += 1) {
                    if (!_.isPinned(id, FILL_LANES[k])) _.dropTrack(id, FILL_LANES[k]);
                }
            }
            return;
        }
        const sa = _.slot(id, Prop.FillAlpha);
        const fa_pinned = sa < _.items.len && _.items.buf[sa].pin.isPinned();
        const fa_active = sa < _.items.len && !fa_pinned;
        const origin_a = clamp01(origin_st.fill_rgba[3]);
        const to_a = clamp01(to_st.fill_rgba[3]);
        const vel_a = finiteOrZero(vel_st.fill_rgba[3]);
        if (!fa_pinned && !fa_active && origin_a == 0.0 && to_a == 0.0 && vel_a == 0.0) {
            if (_.styling) {
                let k: usize = 0;
                while (k < 3) : (k += 1) {
                    if (!_.isPinned(id, FILL_LANES[k])) _.dropTrack(id, FILL_LANES[k]);
                }
            }
            return;
        }
        if (fa_pinned || (!fa_active && origin_a == to_a && vel_a == 0.0)) {
            const keep_hold = fa_pinned && to_a == 0.0;
            let k: usize = 0;
            while (k < 3) : (k += 1) {
                const tc = finiteOrZero(to_st.fill_rgba[k]);
                _.towardFill(
                    id, FILL_LANES[k], finiteOrZero(origin_st.fill_rgba[k]),
                    finiteOrZero(vel_st.fill_rgba[k]), tc, tc, keep_hold,
                    now_ns, custom, TrackPin.Auto, 1.0, 0.0,
                )?;
            }
            return;
        }
        const origin_pre = premulRgba(origin_st.fill_rgba);
        const vel_pre = premulVelocity(origin_st.fill_rgba, vel_st.fill_rgba);
        const to_pre = premulRgba(to_st.fill_rgba);
        const fa_seed = if (fa_active) _.items.buf[sa].s.at(now_ns) else Pose{ x: origin_a, v: vel_a };
        const a_seed = if (fa_active) clamp01(fa_seed.x) else origin_a;
        const da_seed = if (fa_active) clampedVel(fa_seed) else vel_a;
        let k: usize = 0;
        while (k < 3) : (k += 1) {
            _.towardFill(
                id, FILL_LANES[k], origin_pre[k], vel_pre[k], to_pre[k],
                finiteOrZero(to_st.fill_rgba[k]), false, now_ns, custom, TrackPin.AutoPremul, a_seed, da_seed,
            )?;
        }
        _.toward(id, Prop.FillAlpha, origin_a, vel_a, to_a, now_ns, custom)?;
    }

    fn styleChange(*_, id: Id, old: Style, next: Style, returning: bool, now_ns: u64): void ! RaiiColError {
        const next_curve = switch (next.transition) { .Curve _ => true, else => false };
        if (!(returning || next.animate || next_curve)) {
            if (_.items.len == 0) return;
            if (!_.isPinned(id, Prop.Rotation)) _.dropTrack(id, Prop.Rotation);
            if (!_.isPinned(id, Prop.Scale)) _.dropTrack(id, Prop.Scale);
            const ai = _.slot(id, Prop.Alpha);
            const old_curve = switch (old.transition) { .Curve _ => true, else => false };
            const keep_enter = ai < _.items.len && next.fade_enter && !(old.animate || old_curve)
                && _.items.buf[ai].s.seg.target == clamp01(next.opacity);
            if (!_.isPinned(id, Prop.Alpha) && !keep_enter) _.dropTrack(id, Prop.Alpha);
            if (_.styling) {
                if (!_.isPinned(id, Prop.Radius)) _.dropTrack(id, Prop.Radius);
                if (!_.isPinned(id, Prop.Border)) _.dropTrack(id, Prop.Border);
                let k: usize = 0; while (k < 4) : (k += 1) { if (!_.isPinned(id, FILL_LANES[k])) _.dropTrack(id, FILL_LANES[k]); }
            }
            return;
        }
        if (old.rotation != next.rotation || _.hasTrack(id, Prop.Rotation)) _.toward(id, Prop.Rotation, old.rotation, 0.0, next.rotation, now_ns, next.transition)?;
        if (old.scale != next.scale || _.hasTrack(id, Prop.Scale)) _.toward(id, Prop.Scale, old.scale, 0.0, next.scale, now_ns, next.transition)?;
        if (returning || old.opacity != next.opacity || _.hasTrack(id, Prop.Alpha)) _.toward(id, Prop.Alpha, clamp01(old.opacity), 0.0, clamp01(next.opacity), now_ns, next.transition)?;
        if (_.styling || old.radius != next.radius || old.border_w != next.border_w || !optColorSame(old.bg, next.bg)) {
            _.surfaceTo(id, styleTarget(old), StyleTarget.zero(), next, now_ns)?;
        }
    }

    fn unpremulLane(ix: usize, n: usize, ch: f32, ca: f32, a: f32, fa_unpinned: bool, now_ns: u64): f32 {
        if (ix < n) {
            const it = _.items.buf[ix]; const x = it.s.at(now_ns).x;
            return if (!it.pin.isAutoPremul()) x else finiteOrZero(x / a);
        }
        return if (!fa_unpinned || a == ca) ch else finiteOrZero((ch * ca) / a);
    }

    /// Samples animated surface properties (`radius`, `border_w`, un-premultiplied `bg`) into `style`.
    fn surfaceAt(id: Id, style: *Style, now_ns: u64) {
        style.radius = nonnegF32(_.value(id, Prop.Radius, style.radius, now_ns).x);
        style.border_w = nonnegF32(_.value(id, Prop.Border, style.border_w, now_ns).x);
        if (c := style.bg) {
            const n = _.items.len;
            const sr = _.slot(id, Prop.Red); const sg = _.slot(id, Prop.Green);
            const sb = _.slot(id, Prop.Blue); const sa = _.slot(id, Prop.FillAlpha);
            if (sr >= n && sg >= n && sb >= n && sa >= n) return;
            const ca = clamp01(c.a);
            const a = if (sa < n) clamp01(_.items.buf[sa].s.at(now_ns).x) else ca;
            const fa_unpinned = sa < n && !_.items.buf[sa].pin.isPinned();
            if (!(a > 0.0)) { style.bg = Color.clear(); return; }
            style.bg = Color{
                r: _.unpremulLane(sr, n, c.r, ca, a, fa_unpinned, now_ns),
                g: _.unpremulLane(sg, n, c.g, ca, a, fa_unpinned, now_ns),
                b: _.unpremulLane(sb, n, c.b, ca, a, fa_unpinned, now_ns),
                a: a,
            };
        }
    }

    /// Straight linear RGBA velocity for `id` at `now_ns`, matching `StyleTarget`.
    fn fillVelocityAt(id: Id, c: Color, now_ns: u64): [4]f32 {
        const n = _.items.len; const fa_slot = _.slot(id, Prop.FillAlpha); const has_fa = fa_slot < n;
        const fa_unpinned = has_fa && !_.items.buf[fa_slot].pin.isPinned();
        const fa_pose = if (has_fa) _.items.buf[fa_slot].s.at(now_ns) else Pose{ x: 0.0, v: 0.0 };
        const da: f32 = if (has_fa) clampedVel(fa_pose) else 0.0;
        const a = clamp01(c.a);
        const straight: [3]f32 = [finiteOrZero(c.r), finiteOrZero(c.g), finiteOrZero(c.b)];
        let out: [4]f32 = [0.0, 0.0, 0.0, finiteOrZero(fa_pose.v)];
        let k: usize = 0;
        while (k < 3) : (k += 1) {
            const s_ix = _.slot(id, FILL_LANES[k]);
            if (s_ix < n) {
                const it = _.items.buf[s_ix]; const dp = finiteOrZero(it.s.at(now_ns).v);
                if (!it.pin.isAutoPremul()) out[k] = dp else if (a > 0.0) out[k] = finiteOrZero((dp - straight[k] * da) / a);
            } else if (fa_unpinned && da != 0.0 && a > 0.0) {
                out[k] = finiteOrZero((-straight[k] * da) / a);
            }
        }
        return out;
    }

    /// Updates motion preference; snaps any in-flight track whose resolved spring becomes `null`.
    fn restrict(*_, pref: MotionPref) {
        _.pref = pref;
        if (pref == MotionPref.Full) return;
        let i: usize = 0;
        while (i < _.items.len) : (i += 1) {
            if (_.spring(_.items.buf[i].prop) == null) _.items.buf[i].s = Sprung.rest(_.items.buf[i].s.seg.target);
        }
    }

    fn idDuplicated(id: Id): bool {
        const ds = _.dups.asSlice();
        let i: usize = 0; while (i < ds.len) : (i += 1) { if (ds[i].eql(id)) return true; }
        return false;
    }

    fn dropId(*_, id: Id) {
        if (_.items.len == 0) return;
        let kept: usize = 0; let removed = false;
        _.clearTrackFlags();
        let i: usize = 0;
        while (i < _.items.len) : (i += 1) {
            const it = _.items.buf[i];
            if (it.id.eql(id)) { removed = true; } else { _.note(it.prop); _.items.buf[kept] = it; kept += 1; }
        }
        if (removed) {
            _.items.truncate(kept); _.reindexInPlace();
            let held: usize = 0; let k: usize = 0;
            while (k < _.handoffs.len) : (k += 1) {
                if (!_.handoffs.buf[k].id.eql(id)) { _.handoffs.buf[held] = _.handoffs.buf[k]; held += 1; }
            }
            _.handoffs.truncate(held);
        }
    }

    fn refreshDups(*_, ids: []const Id): void ! RaiiColError {
        _.now.fill(ids)?; _.dups.clearRetainingCapacity();
        if (_.now.duplicates) {
            let i: usize = 0;
            while (i < ids.len) : (i += 1) {
                const id = ids[i];
                let is_first = false;
                if (first_idx := _.now.find(ids, id)) { is_first = first_idx == i; }
                if (!is_first && !_.idDuplicated(id)) _.dups.push(id)?;
            }
            let d_idx: usize = 0; while (d_idx < _.dups.len) : (d_idx += 1) { _.dropId(_.dups.buf[d_idx]); }
        }
    }

    fn compactHandoffs(*_) {
        let held: usize = 0; let k: usize = 0;
        while (k < _.handoffs.len) : (k += 1) {
            if (_.hasTrack(_.handoffs.buf[k].id, Prop.Shared)) { _.handoffs.buf[held] = _.handoffs.buf[k]; held += 1; }
        }
        _.handoffs.truncate(held);
    }

    fn dropSnapTracks(*_, id: Id) {
        if (_.items.len == 0) return;
        let dropped_shared = false; let k: usize = 0;
        while (k < 16) : (k += 1) {
            const p = SNAP_PROPS[k]; const ix = _.slot(id, p);
            if (ix >= _.items.len || _.items.buf[ix].pin.isPinned()) continue;
            if (p == Prop.Shared) dropped_shared = true;
            _.dropTrack(id, p);
            if (_.items.len == 0) break;
        }
        if (dropped_shared && _.handoffs.len > 0) _.compactHandoffs();
    }

    fn hasBusyPremulRgb(id: Id, t_ns: u64): bool {
        let k: usize = 0;
        while (k < 3) : (k += 1) {
            const ix = _.slot(id, FILL_LANES[k]);
            if (ix < _.items.len && _.items.buf[ix].pin.isAutoPremul() && _.items.buf[ix].s.busy(t_ns)) return true;
        }
        return false;
    }

    fn hasBusyUnpinnedAlpha(id: Id, t_ns: u64): bool {
        const ix = _.slot(id, Prop.FillAlpha);
        return ix < _.items.len && !_.items.buf[ix].pin.isPinned() && _.items.buf[ix].s.busy(t_ns);
    }

    fn hasPinnedAlpha(id: Id): bool {
        const ix = _.slot(id, Prop.FillAlpha);
        return ix < _.items.len && _.items.buf[ix].pin.isPinned();
    }

    /// Drops settled automatic tracks while preserving pinned animations and coupled premul pairs.
    fn sweep(*_, t_ns: u64) {
        const n = _.items.len; let kept: usize = 0; const had_styling = _.styling;
        _.clearTrackFlags();
        if (had_styling) {
            let i: usize = 0;
            while (i < n) : (i += 1) {
                let it = _.items.buf[i]; const is_busy = it.s.busy(t_ns);
                const keep_linked = !is_busy && (
                    (it.prop == Prop.FillAlpha && !it.pin.isPinned() && _.hasBusyPremulRgb(it.id, t_ns))
                    || (it.pin.isAutoPremul() && _.hasBusyUnpinnedAlpha(it.id, t_ns))
                    || (it.pin.isAutoHold() && _.hasPinnedAlpha(it.id))
                );
                if (is_busy || it.pin.isPinned() || keep_linked) {
                    if (!is_busy) {
                        if (it.pin.isPinned()) it.pin = TrackPin{ .Pinned = true }
                        else if (it.pin.isAutoHold()) it.pin = TrackPin{ .AutoHold = true };
                    }
                    _.note(it.prop);
                    if (kept != i) {
                        const k = _.trackProbe(it.id, it.prop);
                        _.items.buf[kept] = it; _.keyed.slots.buf[k] = kept as u32;
                    } else { _.items.buf[kept] = it; }
                    kept += 1;
                } else {
                    const k = _.trackProbe(it.id, it.prop);
                    if (_.keyed.slots.buf[k] != NO_SLOT) _.unkey(k);
                }
            }
            if (kept < n) _.items.truncate(kept);
        } else {
            let i: usize = 0;
            while (i < n) : (i += 1) {
                let it = _.items.buf[i]; const is_busy = it.s.busy(t_ns);
                if (is_busy || it.pin.isPinned()) {
                    if (!is_busy && it.pin.isPinned()) it.pin = TrackPin{ .Pinned = true };
                    _.note(it.prop); _.items.buf[kept] = it; kept += 1;
                }
            }
            if (kept < n) { _.items.truncate(kept); _.reindexInPlace(); }
        }
        _.compactHandoffs();
    }

    fn axis(*_, id: Id, p: Prop, dim: Sizing, x: f32, velocity: f32, now_ns: u64, custom: Transition): void ! RaiiColError {
        if (_.isPinned(id, p)) return;
        switch (dim) { .Fixed pt => { _.toward(id, p, x, velocity, nonnegF32(pt), now_ns, custom)?; }, else => { _.dropTrack(id, p); } }
    }

    /// Initializes size placement springs for nodes opted in via `decl.sprung` or pending morph.
    fn startSizes(*_, d: &Decl, prev: &Shown, now_ns: u64, kind: FrameKind, out: *SizeInputs): void ! RaiiColError {
        if (_.morph.pending) _.morph.matchRows(d)?;
        if (!_.sizing && (_.pref != MotionPref.Full || (d.sprung.len == 0 && !_.morph.pending))) return;
        _.was.fill(prev.id.asSlice())?; _.refreshDups(d.id.asSlice())?;
        out.active.clearRetainingCapacity();
        let next_s: usize = 0; let i: usize = 0;
        while (i < d.len()) : (i += 1) {
            const id = d.id.buf[i];
            const opted = next_s < d.sprung.len && (d.sprung.buf[next_s] as usize) == i;
            if (opted) next_s += 1;
            if (i == 0 || (_.dups.len > 0 && _.idDuplicated(id))) continue;
            const custom = d.styleOf(i).transition;
            if (_.morph.pending) {
                if (sample := _.morph.at(i)) {
                    _.axis(id, Prop.Width, d.w.buf[i], sample.bounds[2], sample.bounds_velocity[2], now_ns, custom)?;
                    _.axis(id, Prop.Height, d.h.buf[i], sample.bounds[3], sample.bounds_velocity[3], now_ns, custom)?;
                } else { continue; }
            } else {
                const has_w = _.sizing && _.hasTrack(id, Prop.Width);
                const has_h = _.sizing && _.hasTrack(id, Prop.Height);
                const start_new = opted && kind.isRebuildMsg();
                if (!start_new && !has_w && !has_h) continue;
                if ((start_new || has_w) && !_.isPinned(id, Prop.Width)) {
                    if (last_idx := _.was.find(prev.id.asSlice(), id)) _.axis(id, Prop.Width, d.w.buf[i], prev.laid.buf[last_idx].w, 0.0, now_ns, custom)?;
                }
                if ((start_new || has_h) && !_.isPinned(id, Prop.Height)) {
                    if (last_idx := _.was.find(prev.id.asSlice(), id)) _.axis(id, Prop.Height, d.h.buf[i], prev.laid.buf[last_idx].h, 0.0, now_ns, custom)?;
                }
            }
            if (_.hasTrack(id, Prop.Width) || _.hasTrack(id, Prop.Height)) out.active.push(SizedNode{ id: id, row: i })?;
        }
        if (out.active.len == 0) return;
        out.widths.clearRetainingCapacity(); out.heights.clearRetainingCapacity();
        out.widths.appendSlice(d.w.asSlice())?; out.heights.appendSlice(d.h.asSlice())?;
    }

    /// Samples active width/height spring overrides into `out` before layout measurement sweeps.
    fn sampleSizes(now_ns: u64, out: *SizeInputs) {
        const nodes = out.active.asSlice();
        let i: usize = 0;
        while (i < nodes.len) : (i += 1) {
            const node = nodes[i];
            const wi = _.slot(node.id, Prop.Width); const hi = _.slot(node.id, Prop.Height);
            if (wi < _.items.len) out.widths.buf[node.row] = Sizing.fixed(nonnegF32(_.items.buf[wi].s.at(now_ns).x));
            if (hi < _.items.len) out.heights.buf[node.row] = Sizing.fixed(nonnegF32(_.items.buf[hi].s.at(now_ns).x));
        }
    }

    /// Purges exit `Alpha -> 0` tracks for nodes returning on a non-animating rebuild.
    fn reviveReturning(*_, decl: &Decl, prev: &Shown): void ! RaiiColError {
        const prev_live: usize = prev.exiting_from as usize;
        if (prev_live >= prev.id.len) return;
        const indexed = prev.id.len - prev_live > 1;
        if (indexed) _.now.fill(decl.id.asSlice())?;
        let j: usize = prev_live;
        while (j < prev.id.len) : (j += 1) {
            const id = prev.id.buf[j];
            const live = if (indexed) (_.now.find(decl.id.asSlice(), id) != null) else (decl.find(id) != null);
            if (live && !_.isPinned(id, Prop.Alpha)) _.dropTrack(id, Prop.Alpha);
        }
    }

    /// Clears all tracks, handoffs, and morph buffers, keeping only `pref`.
    fn clear(*_) {
        _.items.clearRetainingCapacity(); _.keyed.clearSlots(); _.handoffs.clearRetainingCapacity();
        _.dups.clearRetainingCapacity(); _.clearTrackFlags(); _.morph.clear();
    }

    fn deinit(*_) { _.~init(); }
    ~init() {
        _.items.~init(); _.keyed.~init(); _.handoffs.~init();
        _.was.~init(); _.now.~init(); _.dups.~init(); _.morph.~init();
    }
}

// ============================================================================
// FLIP Start, Shared-Element Handoff & Exit Ghost Lifecycle
// ============================================================================

fn tagOf(shares: []const Share, node: usize): Id {
    let i: usize = 0; while (i < shares.len) : (i += 1) { if ((shares[i].node as usize) == node) return shares[i].tag; }
    return NO_KEY;
}

fn hasTag(shares: []const Share, tag: Id): bool {
    if (tag.isNone()) return false;
    let i: usize = 0; while (i < shares.len) : (i += 1) { if (shares[i].tag.eql(tag)) return true; }
    return false;
}

fn putHandoff(t: *Tracks, id: Id, origin_rect: Rect): void ! RaiiColError {
    let k: usize = 0;
    while (k < t.handoffs.len) : (k += 1) {
        if (t.handoffs.buf[k].id.eql(id)) { t.handoffs.buf[k] = Handoff{ id: id, origin_rect: origin_rect }; return; }
    }
    t.handoffs.push(Handoff{ id: id, origin_rect: origin_rect })?;
}

fn nodeSnapped(decl: &Decl, i: usize, style: Style): bool {
    const p_node = decl.parent.buf[i];
    return (p_node != NO_NODE && decl.snapsChildren(p_node as usize)) || style.transition.eql(Transition.Snap);
}

fn handFrom(decl: &Decl, i: usize, to_rect: Rect, custom: Transition, prev: &Shown, t: *Tracks, t_ns: u64): bool ! RaiiColError {
    const tag = tagOf(decl.shares.asSlice(), i); const id = decl.id.buf[i];
    let found: usize? = null;
    if (!tag.isNone()) {
        const ptags = prev.tags.asSlice(); let k: usize = 0;
        while (k < ptags.len) : (k += 1) {
            const j: usize = ptags[k].node as usize;
            if (j < prev.id.len && ptags[k].tag.eql(tag) && !prev.id.buf[j].eql(id)) { found = j; break; }
        }
    }
    const j = found ?? return false;
    if (custom.eql(Transition.Snap)) return true;
    const origin_rect = prev.presented.buf[j]; const prev_id = prev.id.buf[j];
    const raw_vx = t.at(prev_id, Prop.X, t_ns).v;
    let vx_dir = prev.style.buf[j].direction;
    if (raw_vx != 0.0) {
        if (k := t.now.find(decl.id.asSlice(), prev_id)) {
            if (k < i && !nodeSnapped(decl, k, decl.styleOf(k))) vx_dir = decl.styleOf(k).direction;
        }
    }
    let vx = vx_dir.horizontal(raw_vx); let vy = t.at(prev_id, Prop.Y, t_ns).v;
    const hs = t.handoffs.asSlice(); let hi: usize = 0;
    while (hi < hs.len) : (hi += 1) {
        if (hs[hi].id.eql(prev_id)) {
            const vp = t.at(prev_id, Prop.Shared, t_ns).v;
            vx += (prev.laid.buf[j].x - hs[hi].origin_rect.x) * vp;
            vy += (prev.laid.buf[j].y - hs[hi].origin_rect.y) * vp;
            break;
        }
    }
    const dx = to_rect.x - origin_rect.x; const dy = to_rect.y - origin_rect.y;
    const len2 = dx * dx + dy * dy;
    let v_prog: f32 = 0.0;
    if (len2 > 1.0) {
        const raw = (vx * dx + vy * dy) / len2;
        if (isFiniteF32(raw)) v_prog = if (raw > 20.0) 20.0 else if (raw < -20.0) -20.0 else raw;
    }
    putHandoff(t, id, origin_rect)?;
    t.transition(id, Prop.Shared, Pose{ x: 0.0, v: v_prog }, 1.0, t_ns, custom)?;
    return true;
}

struct AlphaPose { a: f32 = 1.0, v: f32 = 0.0 }

fn ancestorAlphaPose(decl: &Decl, t: &Tracks, node: u32, t_ns: u64): AlphaPose {
    const n = decl.len(); let a: f32 = 1.0; let v: f32 = 0.0; let cur: u32 = node; let steps: usize = 0;
    while (cur != NO_NODE && steps < n) : (steps += 1) {
        const p: usize = cur as usize; if (p >= n) break;
        const st = decl.styleOf(p);
        const op_pose = t.opacity(decl.id.buf[p], clamp01(st.opacity), t_ns);
        const wp = st.opacity_window.applyPose(op_pose.x, op_pose.v);
        const next_v = v * wp.value + a * wp.velocity;
        a = a * wp.value; v = if (isFiniteF32(next_v)) next_v else 0.0;
        if (!(a > 0.0001)) return AlphaPose{ a: a, v: 0.0 };
        cur = decl.parent.buf[p];
    }
    return AlphaPose{ a: a, v: v };
}

/// Starts FLIP position/style/enter/shared-handoff tracks for a message rebuild at `t_ns`.
pub fn startTracks(decl: &Decl, laid: &Laid, prev: &Shown, t: *Tracks, t_ns: u64): void ! RaiiColError {
    t.was.fill(prev.id.asSlice())?; t.refreshDups(decl.id.asSlice())?;
    if (t.morph.pending) return;
    const ghosts: usize = prev.exiting_from as usize;
    let i: usize = 0;
    while (i < decl.len()) : (i += 1) {
        const id = decl.id.buf[i];
        if (t.dups.len > 0 && t.idDuplicated(id)) continue;
        const l = laid.target.buf[i]; const p_node = decl.parent.buf[i];
        const style = decl.styleOf(i); const opacity = clamp01(style.opacity);
        if (style.transition.eql(Transition.Snap)) t.dropSnapTracks(id);
        let prev_p: usize? = null;
        if (p_node != NO_NODE) prev_p = t.was.find(prev.id.asSlice(), decl.id.buf[p_node as usize]);
        if (val_idx := t.was.find(prev.id.asSlice(), id)) {
            const was_r = prev.laid.buf[val_idx];
            let physical_dx: f32 = was_r.x - l.x; let dy_rel: f32 = was_r.y - l.y;
            if (pp := prev_p) {
                physical_dx = (was_r.x - prev.laid.buf[pp].x) - (l.x - laid.target.buf[p_node as usize].x);
                dy_rel = (was_r.y - prev.laid.buf[pp].y) - (l.y - laid.target.buf[p_node as usize].y);
            }
            const dx_rel = style.direction.horizontal(physical_dx);
            const snapped = nodeSnapped(decl, i, style);
            const is_curve = switch (style.transition) { .Curve _ => true, else => false };
            const opted = style.animate || is_curve;
            if (snapped) {
                if (!t.isPinned(id, Prop.X)) t.dropTrack(id, Prop.X);
                if (!t.isPinned(id, Prop.Y)) t.dropTrack(id, Prop.Y);
            } else {
                if (!opted && t.items.len > 0) {
                    const prev_curve = switch (prev.style.buf[val_idx].transition) { .Curve _ => true, else => false };
                    const prev_opted = prev.style.buf[val_idx].animate || prev_curve;
                    if (!t.isPinned(id, Prop.X)) t.dropTrack(id, Prop.X);
                    if (!t.isPinned(id, Prop.Y) && (prev_opted || style.enter_dy == 0.0 || dy_rel != 0.0)) t.dropTrack(id, Prop.Y);
                }
                const dir_changed = (prev.style.buf[val_idx].direction == Direction.RightToLeft) != (style.direction == Direction.RightToLeft);
                if (dx_rel != 0.0 || (dir_changed && t.items.len > 0)) {
                    const ix = if (t.items.len > 0) t.slot(id, Prop.X) else 0;
                    const has_x = t.items.len > 0 && ix < t.items.len;
                    const pinned_x = has_x && t.items.buf[ix].pin.isPinned();
                    const dir_flipped = dir_changed && has_x;
                    if ((dx_rel != 0.0 || dir_flipped) && (opted || pinned_x)) {
                        const p = t.at(id, Prop.X, t_ns);
                        if (dx_rel != 0.0 || p.x != 0.0 || p.v != 0.0) {
                            const origin = Pose{ x: dx_rel + (if (dir_flipped) -p.x else p.x), v: if (dir_flipped) -p.v else p.v };
                            if (pinned_x) t.animate(id, Prop.X, origin, t.items.buf[ix].s.seg.target, t_ns, style.transition)?
                            else t.transition(id, Prop.X, origin, 0.0, t_ns, style.transition)?;
                        }
                    }
                }
                if (dy_rel != 0.0 && (opted || t.isPinned(id, Prop.Y))) {
                    const p = t.at(id, Prop.Y, t_ns); const iy = t.slot(id, Prop.Y);
                    if (iy < t.items.len && t.items.buf[iy].pin.isPinned()) {
                        t.animate(id, Prop.Y, Pose{ x: dy_rel + p.x, v: p.v }, t.items.buf[iy].s.seg.target, t_ns, style.transition)?;
                    } else {
                        t.transition(id, Prop.Y, Pose{ x: dy_rel + p.x, v: p.v }, 0.0, t_ns, style.transition)?;
                    }
                }
            }
            const returning = val_idx >= ghosts;
            if (returning && t.hasTrack(id, Prop.Alpha) && !t.isPinned(id, Prop.Alpha)) {
                const anc = if (p_node != NO_NODE) ancestorAlphaPose(decl, t, p_node, t_ns) else AlphaPose{};
                const ow = style.opacity_window.normalize();
                if (anc.a != 1.0 || anc.v != 0.0 || ow.start != 0.0 || ow.end != 1.0) {
                    const g_pose = t.at(id, Prop.Alpha, t_ns);
                    const g_a = clamp01(g_pose.x);
                    const g_v: f32 = if (isFiniteF32(g_pose.v) && g_pose.x >= 0.0 && g_pose.x <= 1.0) g_pose.v else 0.0;
                    let seed_x: f32 = opacity; let seed_v: f32 = 0.0;
                    if (anc.a > 0.0001) {
                        const raw_x = g_a / anc.a;
                        const local_a: f32 = if (raw_x >= 1.0) 1.0 else raw_x;
                        const local_v: f32 = if (raw_x >= 1.0) 0.0 else finiteOrZero((g_v - anc.v * raw_x) / anc.a);
                        const inv = ow.invertPose(local_a, local_v, opacity);
                        seed_x = inv.value; seed_v = inv.velocity;
                    }
                    t.transition(id, Prop.Alpha, Pose{ x: seed_x, v: seed_v }, opacity, t_ns, style.transition)?;
                }
            }
            const old_scale = prev.scaleAt(val_idx);
            if (old_scale != 1.0) {
                let old = prev.style.buf[val_idx];
                old.radius = unscaleStyleMetric(old.radius, old_scale, style.radius);
                old.border_w = unscaleStyleMetric(old.border_w, old_scale, style.border_w);
                t.styleChange(id, old, style, returning, t_ns)?;
            } else {
                t.styleChange(id, prev.style.buf[val_idx], style, returning, t_ns)?;
            }
        } else {
            const parent_new = p_node != NO_NODE && prev_p == null;
            if (!handFrom(decl, i, l, style.transition, prev, t, t_ns)? && !parent_new) {
                if (style.fade_enter && !t.isPinned(id, Prop.Alpha)) t.transition(id, Prop.Alpha, Pose{ x: 0.0, v: 0.0 }, opacity, t_ns, style.transition)?;
                if (style.enter_dy != 0.0 && !t.isPinned(id, Prop.Y)) t.transition(id, Prop.Y, Pose{ x: style.enter_dy, v: 0.0 }, 0.0, t_ns, style.transition)?;
            }
        }
    }
}

/// Applies active shared-element handoffs onto `shown.presented`, carrying container descendants.
pub fn handOff(decl: &Decl, t: &Tracks, t_ns: u64, shown: *Shown) {
    const shares = decl.shares.asSlice(); const handoffs = t.handoffs.asSlice();
    let si: usize = 0;
    while (si < shares.len) : (si += 1) {
        const i: usize = shares[si].node as usize;
        if (i >= shown.presented.len) continue;
        let hi: usize = 0;
        while (hi < handoffs.len) : (hi += 1) {
            const h = handoffs[hi];
            if (h.id.eql(decl.id.buf[i])) {
                const p = t.at(h.id, Prop.Shared, t_ns).x; const to_r = shown.presented.buf[i];
                const nx = h.origin_rect.x + (to_r.x - h.origin_rect.x) * p;
                const ny = h.origin_rect.y + (to_r.y - h.origin_rect.y) * p;
                const nw = nonnegF32(h.origin_rect.w + (to_r.w - h.origin_rect.w) * p);
                const nh = nonnegF32(h.origin_rect.h + (to_r.h - h.origin_rect.h) * p);
                const dx = nx - to_r.x; const dy = ny - to_r.y;
                shown.presented.buf[i] = Rect{ x: nx, y: ny, w: nw, h: nh };
                const end_i: usize = decl.end_idx.buf[i] as usize;
                const limit = if (end_i < shown.presented.len) end_i else shown.presented.len;
                if ((dx != 0.0 || dy != 0.0) && i + 1 < limit) {
                    let d_idx: usize = i + 1;
                    while (d_idx < limit) : (d_idx += 1) {
                        const dr = shown.presented.buf[d_idx];
                        shown.presented.buf[d_idx] = Rect{ x: dr.x + dx, y: dr.y + dy, w: dr.w, h: dr.h };
                    }
                }
                break;
            }
        }
    }
}

fn ghostAlive(shown: &Shown, start_idx: usize, id: Id): bool {
    let k: usize = start_idx; while (k < shown.id.len) : (k += 1) { if (shown.id.buf[k].eql(id)) return true; }
    return false;
}

fn faintestGhost(shown: &Shown, start_idx: usize): usize {
    let ix = start_idx; let low = shown.alpha.buf[start_idx]; let k: usize = start_idx + 1;
    while (k < shown.id.len) : (k += 1) { if (shown.alpha.buf[k] < low) { low = shown.alpha.buf[k]; ix = k; } }
    return ix;
}

fn findFieldSlide(slides: []const TextSlide, node: usize, cursor: *usize): TextSlide? {
    if (slides.len == 0) return null;
    if (cursor.* > 0 && (cursor.* >= slides.len || (slides[cursor.*].node as usize) > node)) cursor.* = 0;
    while (cursor.* < slides.len && (slides[cursor.*].node as usize) < node) { cursor.* += 1; }
    if (cursor.* < slides.len && (slides[cursor.*].node as usize) == node) return slides[cursor.*];
    return null;
}

fn findLiveFadeText(prev: &Shown, node: usize, cursor: *usize): u32 {
    const gt: usize = prev.ghost_texts_from as usize;
    const limit = if (gt < prev.fade_texts.len) gt else prev.fade_texts.len;
    while (cursor.* < limit && (prev.fade_texts.buf[cursor.*].node as usize) < node) { cursor.* += 1; }
    return if (cursor.* < limit && (prev.fade_texts.buf[cursor.*].node as usize) == node) (cursor.* as u32) else NO_NODE;
}

fn findLiveFadeIcon(prev: &Shown, node: usize, cursor: *usize): u32 {
    const gi: usize = prev.ghost_icons_from as usize;
    const limit = if (gi < prev.fade_icons.len) gi else prev.fade_icons.len;
    while (cursor.* < limit && (prev.fade_icons.buf[cursor.*].node as usize) < node) { cursor.* += 1; }
    return if (cursor.* < limit && (prev.fade_icons.buf[cursor.*].node as usize) == node) (cursor.* as u32) else NO_NODE;
}

fn findLiveFadeImage(prev: &Shown, node: usize, cursor: *usize): u32 {
    const gim: usize = prev.ghost_images_from as usize;
    const limit = if (gim < prev.fade_images.len) gim else prev.fade_images.len;
    while (cursor.* < limit && (prev.fade_images.buf[cursor.*].node as usize) < node) { cursor.* += 1; }
    return if (cursor.* < limit && (prev.fade_images.buf[cursor.*].node as usize) == node) (cursor.* as u32) else NO_NODE;
}

fn copyGhostPayload(
    prev: &Shown, dst_node: u32, src_text: u32, src_icon: u32, src_img: u32,
    use_preedit: bool, fslide: TextSlide?, shown: *Shown,
): u32 ! RaiiColError {
    const has_ft = src_text != NO_NODE && (src_text as usize) < prev.fade_texts.len;
    if (has_ft || use_preedit) {
        let ft = if (has_ft) prev.fade_texts.buf[src_text as usize] else FadeText{ font: Font.body(), flags: FADE_TEXT_FIELD };
        let off: u32 = 0; let blen: u32 = 0;
        if (use_preedit) {
            const plen = prev.field_text.len;
            off = shown.pushFadeBytes(prev.field_text.asSlice(), 0, plen) ?? return NO_NODE;
            ft.flags = (ft.flags | FADE_TEXT_FIELD) & (FADE_TEXT_PLACEHOLDER ^ 0xFF);
            blen = plen as u32;
        } else {
            off = shown.pushFadeBytes(prev.fade_bytes.asSlice(), ft.byte_off as usize, ft.byte_len as usize) ?? return NO_NODE;
            blen = ft.byte_len;
        }
        if (fs := fslide) {
            ft.flags |= FADE_TEXT_FIELD; ft.slide_dx = fs.dx; ft.slide_dy = fs.dy;
            if (fs.fade_y != 0.0) ft.slide_fade_y = fs.fade_y;
            ft.min_w = fs.min_w; ft.top_inset = fs.top_inset;
        }
        ft.node = dst_node; ft.byte_off = off; ft.byte_len = blen;
        const ix: u32 = shown.fade_texts.len as u32;
        shown.fade_texts.push(ft)?;
        return ix;
    }
    if (src_icon != NO_NODE && (src_icon as usize) < prev.fade_icons.len) {
        let fi = prev.fade_icons.buf[src_icon as usize];
        fi.byte_off = shown.pushFadeBytes(prev.fade_bytes.asSlice(), fi.byte_off as usize, fi.byte_len as usize) ?? return NO_NODE;
        fi.node = dst_node;
        const ix: u32 = shown.fade_icons.len as u32;
        shown.fade_icons.push(fi)?;
        return ix;
    }
    if (src_img != NO_NODE && (src_img as usize) < prev.fade_images.len) {
        const im = prev.fade_images.buf[src_img as usize];
        const ix: u32 = shown.fade_images.len as u32;
        shown.fade_images.push(FadeImage{ node: dst_node, image: im.image, stamp: im.stamp })?;
        return ix;
    }
    return NO_NODE;
}

fn clearGhostPayload(shown: *Shown, victim: usize, live_now: usize) {
    const slot_idx = victim - live_now;
    if (slot_idx >= shown.ghost_payload.len) return;
    const old_p = shown.ghost_payload.buf[slot_idx];
    if (old_p == NO_NODE) return;
    switch (shown.kind.buf[victim]) {
        .Text, .Button => { if ((old_p as usize) < shown.fade_texts.len) shown.fade_texts.buf[old_p as usize].node = NO_NODE; },
        .Icon => { if ((old_p as usize) < shown.fade_icons.len) shown.fade_icons.buf[old_p as usize].node = NO_NODE; },
        .Spacer => { if ((old_p as usize) < shown.fade_images.len) shown.fade_images.buf[old_p as usize].node = NO_NODE; },
        else => {},
    }
}

fn appendGhost(
    prev: &Shown, j: usize, src_text: u32, src_icon: u32, src_img: u32,
    use_preedit: bool, fslide: TextSlide?, track_payload: bool,
    t: *Tracks, t_ns: u64, live_now: usize, ghost_limit: usize, shown: *Shown,
): void ! RaiiColError {
    const id = prev.id.buf[j];
    if (ghostAlive(shown, live_now, id)) return;
    const alpha_v = clamp01(t.at(id, Prop.Alpha, t_ns).x);
    if (!(alpha_v > 0.0)) { t.dropTrack(id, Prop.Alpha); return; }
    const cur_ghosts = shown.id.len - live_now;
    if (cur_ghosts < ghost_limit) {
        const dst: u32 = shown.id.len as u32;
        shown.id.push(id)?; shown.kind.push(prev.kind.buf[j])?; shown.laid.push(prev.laid.buf[j])?;
        shown.presented.push(prev.presented.buf[j])?; shown.scales.push(prev.scaleAt(j))?;
        shown.scales_y.push(prev.scaleYAt(j))?; shown.clip.push(prev.clip.buf[j])?;
        shown.clip_radii.push(prev.clipRadiiAt(j))?; shown.alpha.push(alpha_v)?; shown.state.push(0)?;
        shown.style.push(prev.style.buf[j])?; shown.exit_transition.push(prev.exitTransitionAt(j))?;
        if (track_payload) {
            const p = copyGhostPayload(prev, dst, src_text, src_icon, src_img, use_preedit, fslide, shown)?;
            shown.ghost_payload.push(p)?;
        }
    } else if (ghost_limit > 0) {
        const victim = faintestGhost(shown, live_now);
        if (alpha_v > shown.alpha.buf[victim]) {
            t.dropTrack(shown.id.buf[victim], Prop.Alpha);
            if (track_payload) clearGhostPayload(shown, victim, live_now);
            shown.id.buf[victim] = id; shown.kind.buf[victim] = prev.kind.buf[j];
            shown.laid.buf[victim] = prev.laid.buf[j]; shown.presented.buf[victim] = prev.presented.buf[j];
            shown.scales.buf[victim] = prev.scaleAt(j); shown.scales_y.buf[victim] = prev.scaleYAt(j);
            shown.clip.buf[victim] = prev.clip.buf[j]; shown.clip_radii.buf[victim] = prev.clipRadiiAt(j);
            shown.alpha.buf[victim] = alpha_v; shown.state.buf[victim] = 0;
            shown.style.buf[victim] = prev.style.buf[j]; shown.exit_transition.buf[victim] = prev.exitTransitionAt(j);
            if (track_payload) {
                shown.ghost_payload.buf[victim - live_now] = copyGhostPayload(
                    prev, victim as u32, src_text, src_icon, src_img, use_preedit, fslide, shown,
                )?;
            }
        } else {
            t.dropTrack(id, Prop.Alpha);
        }
    } else {
        t.dropTrack(id, Prop.Alpha);
    }
}

fn pruneDeadTracks(decl: &Decl, shown: &Shown, live_now: usize, t: *Tracks): void ! RaiiColError {
    if (t.items.len == 0) return;
    const ghost_count: usize = if (shown.id.len > live_now) (shown.id.len - live_now) else 0;
    const use_index = ghost_count > GHOST_SCAN_LIMIT;
    let ghosts_indexed = false;
    let kept: usize = 0;
    t.clearTrackFlags();
    let i: usize = 0;
    while (i < t.items.len) : (i += 1) {
        const it = t.items.buf[i];
        let keep = t.now.find(decl.id.asSlice(), it.id) != null;
        if (!keep && ghost_count > 0 && it.prop == Prop.Alpha && !it.pin.isPinned()) {
            if (use_index) {
                if (!ghosts_indexed) { t.was.fillFrom(shown.id.asSlice(), live_now)?; ghosts_indexed = true; }
                keep = t.was.find(shown.id.asSlice(), it.id) != null;
            } else {
                keep = ghostAlive(shown, live_now, it.id);
            }
        }
        if (keep) { t.note(it.prop); t.items.buf[kept] = it; kept += 1; }
    }
    if (kept < t.items.len) { t.items.truncate(kept); t.reindexInPlace(); t.compactHandoffs(); }
}

/// Carries existing ghosts until settled, spawns new exit-fade ghosts on animated rebuilds,
/// and prunes all tracks for removed nodes.
pub fn keepGhosts(decl: &Decl, prev: &Shown, t: *Tracks, animate: bool, t_ns: u64, shown: *Shown): void ! RaiiColError {
    const live_now = decl.len();
    shown.exiting_from = live_now as u32;
    shown.ghost_texts_from = shown.fade_texts.len as u32;
    shown.ghost_icons_from = shown.fade_icons.len as u32;
    shown.ghost_images_from = shown.fade_images.len as u32;
    shown.ghost_bytes_from = shown.fade_bytes.len as u32;
    if (t.pref == MotionPref.Instant) {
        if (t.items.len > 0) { t.now.fill(decl.id.asSlice())?; pruneDeadTracks(decl, shown, live_now, t)?; }
        return;
    }
    const prev_live: usize = prev.exiting_from as usize;
    if (!animate && (prev_live < prev.id.len || t.items.len > 0)) t.now.fill(decl.id.asSlice())?;
    const ghost_limit = if (shown.ghost_cap > live_now) shown.ghost_cap else live_now;
    const has_prev_ghost_payload = (prev.ghost_texts_from as usize) < prev.fade_texts.len
        || (prev.ghost_icons_from as usize) < prev.fade_icons.len
        || (prev.ghost_images_from as usize) < prev.fade_images.len;
    const preedit_node: usize = prev.field_preedit_node as usize;
    let prev_preedit_live = false;
    if (prev.field_preedit_node != NO_NODE && preedit_node < prev_live && preedit_node < prev.style.len && preedit_node < prev.kind.len) {
        const is_tk = switch (prev.kind.buf[preedit_node]) { .Text, .Button => true, else => false };
        prev_preedit_live = prev.style.buf[preedit_node].fade_exit && is_tk && prev.field_text.len > 0;
    }
    const has_prev_live_payload = prev.fade_texts.len > 0 || prev.fade_icons.len > 0 || prev.fade_images.len > 0 || prev_preedit_live;
    const track_payload = has_prev_ghost_payload || (animate && has_prev_live_payload);
    let j: usize = prev_live;
    while (j < prev.id.len) : (j += 1) {
        if (t.now.find(decl.id.asSlice(), prev.id.buf[j]) == null && !t.morph.pending) {
            const slot_idx = j - prev_live;
            const p: u32 = if (slot_idx < prev.ghost_payload.len) prev.ghost_payload.buf[slot_idx] else NO_NODE;
            const pk = prev.kind.buf[j];
            const src_text: u32 = switch (pk) { .Text, .Button => p, else => NO_NODE };
            const src_icon: u32 = switch (pk) { .Icon => p, else => NO_NODE };
            const src_img: u32 = switch (pk) { .Spacer => p, else => NO_NODE };
            appendGhost(prev, j, src_text, src_icon, src_img, false, null, track_payload, t, t_ns, live_now, ghost_limit, shown)?;
        }
    }
    if (animate) {
        let prev_ti: usize = 0; let prev_ii: usize = 0; let prev_imi: usize = 0; let prev_fsi: usize = 0;
        j = 0;
        while (j < prev_live) : (j += 1) {
            if (!prev.style.buf[j].fade_exit) continue;
            const k = prev.kind.buf[j];
            const is_spacer = switch (k) { .Spacer => true, else => false };
            const src_img: u32 = if (is_spacer) findLiveFadeImage(prev, j, *prev_imi) else NO_NODE;
            if (!isGhostableKind(k) && src_img == NO_NODE) continue;
            const id = prev.id.buf[j];
            if (t.now.find(decl.id.asSlice(), id) != null || ghostAlive(shown, live_now, id)) continue;
            const is_text_like = switch (k) { .Text, .Button => true, else => false };
            const is_text = switch (k) { .Text => true, else => false };
            const is_icon = switch (k) { .Icon => true, else => false };
            const src_text: u32 = if (is_text_like) findLiveFadeText(prev, j, *prev_ti) else NO_NODE;
            const src_icon: u32 = if (is_icon) findLiveFadeIcon(prev, j, *prev_ii) else NO_NODE;
            const use_preedit = is_text_like && prev_preedit_live && preedit_node == j;
            const fslide: TextSlide? = if (is_text_like) findFieldSlide(prev.field_slides.asSlice(), j, *prev_fsi) else null;
            if ((is_text && src_text == NO_NODE && !use_preedit) || (is_icon && src_icon == NO_NODE)) continue;
            if (!hasTag(decl.shares.asSlice(), tagOf(prev.tags.asSlice(), j))) {
                const exit_transition = if (prev.style.buf[j].transition.eql(Transition.Inherit))
                    prev.exitTransitionAt(j) else prev.style.buf[j].transition;
                if (exit_transition.eql(Transition.Snap)) continue;
                const cur = t.at(id, Prop.Alpha, t_ns);
                const wp = prev.style.buf[j].opacity_window.applyPose(cur.x, cur.v);
                const prev_a = clamp01(prev.alpha.buf[j] * prev.groupAlphaAt(j));
                const start_a = minF32(wp.value, prev_a);
                let scaled_v: f32 = wp.velocity;
                if (prev_a < wp.value) {
                    scaled_v = if (wp.value > 0.0001) finiteOrZero(wp.velocity * (prev_a / wp.value)) else 0.0;
                }
                const start_v = minF32(maxF32(scaled_v, -64.0), 0.0);
                t.transition(id, Prop.Alpha, Pose{ x: start_a, v: start_v }, 0.0, t_ns, exit_transition)?;
                appendGhost(prev, j, src_text, src_icon, src_img, use_preedit, fslide, track_payload, t, t_ns, live_now, ghost_limit, shown)?;
            }
        }
    }
    pruneDeadTracks(decl, shown, live_now, t)?;
}
