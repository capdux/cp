// Origin: Ported from _ref/blood/pkg/ui/motion/track.blood (MIT, anomalyco/blood, commit 302a713fa5f2)
// Pure, allocation-free 4-axis motion algebra over `@cap/motion` (`Spring`, `Token`, `Pose`,
// `Segment`): preference & property vocabulary (`MotionPref`, `Prop`), curves (`Curve`, `Channel`,
// `Phase`, `Pair`), deterministic scaled time (`Clock`), domain-separated handoff identity
// (`Scope`), space/stacking axes (`Space`, `Stacking`, `Motion`), scroll-driven sticky clamping
// (`StickyOptions`, `StickyPose`, `stickyClamp`), monotonic stepping (`rateStep`), closed-form
// scalar tracks (`Track`, `TrackState`), rubber-band overscroll math, and reload handoff snapshots
// (`StyleKey`, `StyleTarget`, `MorphSnapshot`). Pure Safe CP Strict-RAII.

import std from "std";
import {
    Spring, Token, TAU, Pose, Form, Segment, MAX_SETTLE,
    segment, pose, settleAfter,
} from "../../../motion/src/index.cp";
import {
    Id, NO_KEY, key, clamp01, nonnegF32, isFiniteF32, absF32, minF32,
} from "../gpu/abi.cp";
import { SpringSpec } from "../style.cp";

// ============================================================================
// Motion Preference, Property Vocabulary & SpringSpec Bridge
// ============================================================================

/// How much a window moves: everything, only fade/scroll/reveal channels (system reduce-motion),
/// or nothing (snapping every animating curve, e.g. terminal or reduced-motion instant mode).
pub enum MotionPref {
    Full,
    Reduced,
    Instant,

    fn eql(other: MotionPref): bool { return _ == other; }
}

/// What a track animates. `X`/`Y` are offsets from layout target; `Alpha` is opacity; `Shared` is
/// shared-element handoff progress; `Scroll` is scroll offset; `Width`/`Height` feed placement;
/// `OffsetW`/`OffsetH` are presentation deltas for intrinsic lengths on an image reload swap.
pub enum Prop {
    X,
    Y,
    Alpha,
    Shared,
    Scroll,
    Width,
    Height,
    Radius,
    Border,
    Red,
    Green,
    Blue,
    FillAlpha,
    OffsetW,
    OffsetH,
    Scale,
    Rotation,

    /// Resting value with no active track: on layout target (0.0), opaque / unit scale / done (1.0).
    fn rest(): f32 {
        return if (_ == Prop.Scale || _ == Prop.Alpha || _ == Prop.Shared) 1.0 else 0.0;
    }

    fn bits(): u64 {
        switch (_) {
            .X => return 0,
            .Y => return 1,
            .Alpha => return 2,
            .Shared => return 3,
            .Scroll => return 4,
            .Width => return 5,
            .Height => return 6,
            .Radius => return 7,
            .Border => return 8,
            .Red => return 9,
            .Green => return 10,
            .Blue => return 11,
            .FillAlpha => return 12,
            .OffsetW => return 13,
            .OffsetH => return 14,
            .Scale => return 15,
            .Rotation => return 16,
        }
    }

    fn channel(): Channel {
        switch (_) {
            .Alpha, .Red, .Green, .Blue, .FillAlpha => return Channel.Fade,
            .Scroll => return Channel.Scroll,
            else => return Channel.Geometry,
        }
    }
}

/// Converts a physical `SpringSpec` (`stiffness`, `damping`, `mass`) from `style.cp` into
/// `@cap/motion`'s perceptual `Spring{ duration, bounce }`.
pub fn springFromSpec(spec: SpringSpec): Spring {
    const k: f32 = if (isFiniteF32(spec.stiffness) && spec.stiffness > 0.0) spec.stiffness else 300.0;
    const m: f32 = if (isFiniteF32(spec.mass) && spec.mass > 0.0) spec.mass else 1.0;
    const c: f32 = if (isFiniteF32(spec.damping) && spec.damping >= 0.0) spec.damping else 30.0;
    const w: f32 = @sqrt(k / m);
    const dur: f32 = if (w > 0.0 && isFiniteF32(w)) (TAU / w) else 0.3;
    const crit: f32 = 2.0 * @sqrt(k * m);
    const z: f32 = if (crit > 0.0 && isFiniteF32(crit)) (c / crit) else 1.0;
    let b: f32 = if (z <= 1.0) (1.0 - z) else (1.0 / z) - 1.0;
    if (b > 0.999) b = 0.999;
    if (b < -0.999) b = -0.999;
    return Spring{ duration: dur, bounce: b };
}

/// Converts a perceptual `@cap/motion` `Spring{ duration, bounce }` into a physical `SpringSpec`.
pub fn specFromSpring(s: Spring): SpringSpec {
    const d: f32 = if (isFiniteF32(s.duration) && s.duration > 0.01) s.duration else 0.3;
    const b_raw: f32 = if (isFiniteF32(s.bounce)) s.bounce else 0.0;
    const b: f32 = if (b_raw > 0.999) 0.999 else if (b_raw < -0.999) -0.999 else b_raw;
    const w: f32 = TAU / d;
    const z: f32 = if (b >= 0.0) (1.0 - b) else (1.0 / (1.0 + b));
    return SpringSpec{
        stiffness: w * w,
        damping: 2.0 * z * w,
        mass: 1.0,
    };
}

// ============================================================================
// Constants & Scalar Helpers
// ============================================================================

const CLOCK_SCALE_ONE: u64 = 1000;
/// Upper bound on `Clock.scale_milli` (100x speed).
pub const CLOCK_MAX_SCALE_MILLI: u32 = 100_000;
/// Default settle tolerance for `Track.retarget` and `Track.shift`.
pub const DEFAULT_TOLERANCE: f32 = 0.001;
const SCOPE_SALT: string = "ui.motion.Scope.v1";
const SCOPE_MIX: u64 = 0x9E37_79B9_7F4A_7C15;
const NS_PER_S_F32: f32 = 1_000_000_000.0;
const NS_PER_S_F64: f64 = 1_000_000_000.0;
const MAX_U64_F64: f64 = 1.844674407370955e19;

@inline
pub fn finiteOr(v: f32, fallback: f32): f32 {
    return if (isFiniteF32(v)) v else fallback;
}

@inline
fn clampScale(scale_milli: u32): u32 {
    return if (scale_milli > CLOCK_MAX_SCALE_MILLI) CLOCK_MAX_SCALE_MILLI else scale_milli;
}

fn clampRange(v: f32, min_v: f32, max_v: f32): f32 {
    const min_ok = isFiniteF32(min_v);
    const max_ok = isFiniteF32(max_v);
    if (min_ok && max_ok) {
        const a = if (min_v <= max_v) min_v else max_v;
        const b = if (min_v <= max_v) max_v else min_v;
        if (v < a) return a;
        if (v > b) return b;
        return v;
    }
    if (min_ok && v < min_v) return min_v;
    if (max_ok && v > max_v) return max_v;
    return v;
}

fn splitmix64(z_in: u64): u64 {
    let z = (z_in ^ (z_in >> 30)) *% 0xBF58_476D_1CE4_E5B9;
    z = (z ^ (z >> 27)) *% 0x94D0_49BB_1331_11EB;
    return z ^ (z >> 31);
}

fn fallbackCurve(fallback: Spring?): Curve {
    if (s := fallback) return Curve{ .SpringCurve = s };
    return Curve.Snap;
}

// ============================================================================
// Channel, Phase, Curve & Pair
// ============================================================================

/// Property family governing reduced-motion and `snap_over` policy.
/// Under `MotionPref.Reduced`, `Fade`, `Scroll`, and `Reveal` keep their curve while `Geometry`
/// snaps except for `.Clamp`. Only `Geometry` is subject to `Motion.snap_over`.
pub enum Channel {
    /// Position, size, or transform geometry.
    Geometry,
    /// Opacity and color cross-fades.
    Fade,
    /// Scroll offset and inertia motion.
    Scroll,
    /// Progressive clip or mask reveals (such as streaming text).
    Reveal,
}

/// Direction of a presence transition.
pub enum Phase {
    /// Appearing or expanding.
    Enter,
    /// Leaving or collapsing.
    Exit,
}

pub struct ClampRange {
    min_v: f32 = 0.0,
    max_v: f32 = 1.0,

    fn eql(other: ClampRange): bool { return _.min_v == other.min_v && _.max_v == other.max_v; }
}

/// How a scalar moves toward its target.
pub enum Curve {
    /// Inherit the ambient or scope default spring for this property.
    Inherit,
    /// Land on the target immediately without falling back to an ambient spring.
    Snap,
    /// Closed-form perceptual spring (`@cap/motion.Spring`).
    SpringCurve: Spring,
    /// Monotonic, velocity-less rate limit in units/second; non-finite or `<= 0.0` snaps.
    Rate: f32,
    /// Instant clamp to `[min_v, max_v]`.
    Clamp: ClampRange,

    static fn spring(s: Spring): Curve { return Curve{ .SpringCurve = s }; }
    static fn rate(r: f32): Curve { return Curve{ .Rate = r }; }
    static fn clamp(min_v: f32, max_v: f32): Curve { return Curve{ .Clamp = ClampRange{ min_v: min_v, max_v: max_v } }; }

    fn isInherit(): bool {
        switch (_) { .Inherit => return true, else => return false }
    }

    fn isSnap(): bool {
        switch (_) { .Snap => return true, else => return false }
    }

    fn isClamp(): bool {
        switch (_) { .Clamp _ => return true, else => return false }
    }

    fn eql(other: Curve): bool {
        switch (_) {
            .Inherit => switch (other) { .Inherit => return true, else => return false },
            .Snap => switch (other) { .Snap => return true, else => return false },
            .SpringCurve a => switch (other) { .SpringCurve b => return a.eql(b), else => return false },
            .Rate a => switch (other) { .Rate b => return a == b, else => return false },
            .Clamp a => switch (other) { .Clamp b => return a.eql(b), else => return false },
        }
    }

    /// Resolves `c` against `pref`, `channel`, and optional ambient `fallback` spring. `Instant`
    /// snaps all animating curves while preserving `.Clamp` bounds. `Reduced` keeps `.SpringCurve`,
    /// `.Rate`, `.Clamp`, and `fallback` for `Fade`, `Scroll`, and `Reveal` channels, snapping
    /// `Geometry` except `.Clamp`. `Full` resolves `.Inherit` to `fallback` (or `.Snap`).
    static fn resolve(c: Curve, pref: MotionPref, channel: Channel, fallback: Spring?): Curve {
        switch (pref) {
            .Instant => {
                switch (c) {
                    .Clamp r => return Curve{ .Clamp = r },
                    else => return Curve.Snap,
                }
            },
            .Reduced => {
                switch (channel) {
                    .Fade, .Scroll, .Reveal => {
                        switch (c) {
                            .Inherit => return fallbackCurve(fallback),
                            else => return c,
                        }
                    },
                    .Geometry => {
                        switch (c) {
                            .Clamp r => return Curve{ .Clamp = r },
                            else => return Curve.Snap,
                        }
                    },
                }
            },
            .Full => {
                switch (c) {
                    .Inherit => return fallbackCurve(fallback),
                    else => return c,
                }
            },
        }
    }
}

/// Separate enter and exit curves for presence transitions.
pub struct Pair {
    enter: Curve = Curve.Inherit,
    exit: Curve = Curve.Inherit,

    /// Uses `c` for both entering and exiting transitions.
    static fn both(c: Curve): Pair { return Pair{ enter: c, exit: c }; }

    /// Builds an enter/exit pair from a motion `Token`.
    static fn fromToken(t: Token): Pair {
        return Pair{ enter: Curve.spring(t.enter), exit: Curve.spring(t.exit) };
    }

    /// Selects the enter or exit curve for `phase`.
    fn curve(phase: Phase): Curve {
        return if (phase == Phase.Enter) _.enter else _.exit;
    }

    fn eql(other: Pair): bool { return _.enter.eql(other.enter) && _.exit.eql(other.exit); }
}

// ============================================================================
// Deterministic Scaled Clock
// ============================================================================

/// Explicit deterministic time driver supporting pause, slow-mo/fast-forward, and single-frame
/// stepping with zero global wall-clock state and an exact sub-nanosecond fractional remainder.
pub struct Clock {
    now_ns: u64 = 0,
    paused: bool = false,
    scale_milli: u32 = 1000,
    raw_last_ns: u64 = 0,
    has_raw: bool = false,
    frac_rem: u64 = 0,

    /// Creates a running `1x` clock positioned at `now_ns`.
    static fn init(now_ns: u64): Clock {
        return Clock{ now_ns: now_ns };
    }

    fn saturate(*_): u64 {
        _.now_ns = std.math.maxInt(u64);
        _.frac_rem = 0;
        return _.now_ns;
    }

    /// Feeds a monotonic raw host timestamp `raw_ns` and returns the updated `now_ns`.
    /// First call anchors `raw_last_ns` without advancing; backward timestamps do not rewind;
    /// paused or zero-scale clocks track `raw_last_ns` without advancing `now_ns`.
    fn advance(*_, raw_ns: u64): u64 {
        if (!_.has_raw) {
            _.raw_last_ns = raw_ns;
            _.has_raw = true;
            return _.now_ns;
        }
        if (raw_ns <= _.raw_last_ns) return _.now_ns;
        const raw_dt: u64 = raw_ns - _.raw_last_ns;
        _.raw_last_ns = raw_ns;
        if (_.paused || _.scale_milli == 0) return _.now_ns;
        const scale: u64 = clampScale(_.scale_milli) as u64;
        const q: u64 = raw_dt / CLOCK_SCALE_ONE;
        const r: u64 = raw_dt % CLOCK_SCALE_ONE;
        const rem_num: u64 = r * scale + _.frac_rem;
        const carry: u64 = rem_num / CLOCK_SCALE_ONE;
        const next_rem: u64 = rem_num % CLOCK_SCALE_ONE;
        const max_u64 = std.math.maxInt(u64);
        if (q > max_u64 / scale) return _.saturate();
        const whole: u64 = q * scale;
        if (whole > max_u64 - carry) return _.saturate();
        const scaled: u64 = whole + carry;
        if (scaled > max_u64 - _.now_ns) return _.saturate();
        _.now_ns = _.now_ns + scaled;
        _.frac_rem = next_rem;
        return _.now_ns;
    }

    /// Explicitly advances `now_ns` by `dt_ns` (saturating at `u64.max`), even while paused.
    fn step(*_, dt_ns: u64): u64 {
        const max_u64 = std.math.maxInt(u64);
        if (dt_ns > max_u64 - _.now_ns) return _.saturate();
        _.now_ns = _.now_ns + dt_ns;
        return _.now_ns;
    }

    fn pause(*_) { _.paused = true; }
    fn resumeClock(*_) { _.paused = false; }
    fn toggle(*_) { _.paused = !_.paused; }
    fn setScale(*_, scale_milli: u32) { _.scale_milli = clampScale(scale_milli); }
    fn nowNs(): u64 { return _.now_ns; }
    fn isPaused(): bool { return _.paused; }
    fn scaleMilli(): u32 { return _.scale_milli; }
    fn isFrozen(): bool { return _.paused || _.scale_milli == 0; }

    fn eql(other: Clock): bool {
        return _.now_ns == other.now_ns && _.paused == other.paused
            && _.scale_milli == other.scale_milli && _.raw_last_ns == other.raw_last_ns
            && _.has_raw == other.has_raw && _.frac_rem == other.frac_rem;
    }
}

// ============================================================================
// Domain-Separated Handoff Scope & 4-Axis Motion Descriptor
// ============================================================================

/// Domain-separated identity namespace preventing unrelated lists from colliding on shared IDs.
pub struct Scope {
    bits: u64 = 0,

    /// Derives a top-level scope from `name` under the `ui.motion.Scope.v1` domain salt.
    static fn init(name: string): Scope {
        return Scope{ bits: key(SCOPE_SALT).child(name).bits };
    }

    /// Derives a nested child scope under this scope.
    fn child(name: string): Scope {
        const base = if (_.bits == 0) key(SCOPE_SALT) else Id{ bits: _.bits };
        return Scope{ bits: base.child(name).bits };
    }

    /// Maps `id` into this scope. Preserves `NO_KEY`; otherwise returns a non-zero ID distinct from `id`.
    fn qualify(id: Id): Id {
        if (id.eql(NO_KEY)) return NO_KEY;
        const rot = std.math.rotl(u64, _.bits, 17);
        const mixed = splitmix64(rot ^ splitmix64(id.bits ^ SCOPE_MIX));
        const safe: u64 = if (mixed == 0) 1 else mixed;
        const out: u64 = if (safe == id.bits) (if (safe == std.math.maxInt(u64)) 1 else safe + 1) else safe;
        return Id{ bits: out };
    }

    /// Derives a scoped `Id` directly from `name` (equivalent to `qualify(key(name))`).
    fn scopedKey(name: string): Id { return _.qualify(key(name)); }
    fn eql(other: Scope): bool { return _.bits == other.bits; }
}

/// Whether motion runs strictly at presentation time or animates layout box geometry.
pub enum Space {
    /// Presentation-only (FLIP/GPU); layout does not re-run.
    Paint,
    /// Animates layout box size, pushing siblings.
    Flow,
}

pub struct StickyBand {
    top: f32 = 0.0,
    fade: f32 = 0.0,
    fn eql(other: StickyBand): bool { return _.top == other.top && _.fade == other.fade; }
}

/// Stacking and scroll-pinning placement for a node.
pub enum Stacking {
    /// Normal in-flow placement.
    Local,
    /// Pinned at `top` once scrolled past, ramping shadow/fade opacity over `fade` points.
    Sticky: StickyBand,
    /// Floating overlay above local content.
    Overlay,

    static fn sticky(top: f32, fade: f32): Stacking {
        return Stacking{ .Sticky = StickyBand{ top: top, fade: fade } };
    }
}

/// Composable motion description combining curve, presence, space, stacking, fade, and handoff axes.
pub struct Motion {
    curve: Curve = Curve.Inherit,
    presence: Pair = Pair{},
    space: Space = Space.Paint,
    stacking: Stacking = Stacking.Local,
    fade_enter: bool = false,
    fade_exit: bool = false,
    enter_offset_y: f32 = 0.0,
    shared: Id = NO_KEY,
    snap_over: f32 = 0.0,

    /// Resolves effective curve, picking `presence` when non-`.Inherit` (else `curve`), snapping
    /// geometry transitions (other than `.Clamp`) whose `|delta|` exceeds positive finite `snap_over`.
    fn resolve(pref: MotionPref, channel: Channel, phase: Phase, delta: f32, fallback: Spring?): Curve {
        const pc = _.presence.curve(phase);
        const chosen = if (pc.isInherit()) _.curve else pc;
        const resolved = Curve.resolve(chosen, pref, channel, fallback);
        if (resolved.isClamp()) return resolved;
        if (channel == Channel.Geometry && isFiniteF32(_.snap_over) && _.snap_over > 0.0 && absF32(delta) > _.snap_over) {
            return Curve.Snap;
        }
        return resolved;
    }
}

// ============================================================================
// Sticky Clamp & Monotonic Rate Stepping
// ============================================================================

/// Inputs to `stickyClamp` for a section spanning `[top_y, bottom_y]` against `stack_top`.
pub struct StickyOptions {
    top_y: f32 = 0.0,
    bottom_y: f32 = 0.0,
    stack_top: f32 = 0.0,
    header_height: f32 = 0.0,
    fade_distance: f32 = 0.0,
    min_remaining: f32 = 0.0,
}

/// Output of `stickyClamp` for a section header pinned inside a scroll viewport.
pub struct StickyPose {
    active: bool = false,
    offset_y: f32 = 0.0,
    shadow_alpha: f32 = 0.0,

    fn eql(other: StickyPose): bool {
        return _.active == other.active && _.offset_y == other.offset_y && _.shadow_alpha == other.shadow_alpha;
    }
}

/// Computes pinned sticky header geometry for `options`. Non-finite inputs return an inactive `StickyPose`.
pub fn stickyClamp(options: StickyOptions): StickyPose {
    if (!isFiniteF32(options.top_y) || !isFiniteF32(options.bottom_y) || !isFiniteF32(options.stack_top)
        || !isFiniteF32(options.header_height) || !isFiniteF32(options.fade_distance) || !isFiniteF32(options.min_remaining)) {
        return StickyPose{};
    }
    const header_h = nonnegF32(options.header_height);
    const min_rem = nonnegF32(options.min_remaining);
    if (!(options.top_y < options.stack_top && options.bottom_y - options.stack_top > min_rem)) {
        return StickyPose{};
    }
    const push: f32 = options.bottom_y - (options.stack_top + header_h);
    const offset_y: f32 = if (push < 0.0 && isFiniteF32(push)) push else 0.0;
    const shadow_alpha: f32 = if (options.fade_distance > 0.0) clamp01((options.stack_top - options.top_y) / options.fade_distance) else 1.0;
    return StickyPose{ active: true, offset_y: offset_y, shadow_alpha: shadow_alpha };
}

/// Advances `current` monotonically toward `target` at `rate_per_second` units/second over `dt_seconds`.
/// Non-finite or `<= 0.0` `rate_per_second` snaps to `target`; `dt_seconds <= 0.0` (or `NaN`) returns `current`.
pub fn rateStep(current: f32, target: f32, rate_per_second: f32, dt_seconds: f32): f32 {
    if (!isFiniteF32(target)) return finiteOr(current, 0.0);
    if (!isFiniteF32(current) || !isFiniteF32(rate_per_second) || !(rate_per_second > 0.0)) return target;
    if (!(dt_seconds > 0.0)) return current;
    if (!isFiniteF32(dt_seconds)) return target;
    const diff: f64 = (target as f64) - (current as f64);
    const step: f64 = (rate_per_second as f64) * (dt_seconds as f64);
    if (!std.math.isFinite(step) || step >= @abs(diff)) return target;
    return (if (diff > 0.0) (current as f64) + step else (current as f64) - step) as f32;
}

// ============================================================================
// Bounded Closed-Form Spring Segment & Standalone Scalar Track
// ============================================================================

pub struct BoundedSpringResult { seg: Segment, settle: f32 }

/// Builds a closed-form spring segment and settle time (seconds) bounded below `MAX_SETTLE`.
pub fn boundedSpring(s: Spring, start_x: f32, velocity: f32, target: f32, tolerance: f32): BoundedSpringResult {
    const safe_tol: f32 = if (isFiniteF32(tolerance) && tolerance > 0.0) tolerance else DEFAULT_TOLERANCE;
    const seg = segment(s, start_x, velocity, target);
    const settle = settleAfter(seg, safe_tol);
    if (settle < MAX_SETTLE) return BoundedSpringResult{ seg: seg, settle: settle };
    const base: f32 = if (isFiniteF32(s.duration) && s.duration > 0.01) (if (s.duration < 0.25) s.duration else 0.25) else 0.25;
    let dur: f32 = base; let tries: u64 = 0;
    while (true) {
        const bseg = segment(Spring{ duration: dur, bounce: 0.0 }, start_x, velocity, target);
        const bsettle = settleAfter(bseg, safe_tol);
        if (bsettle < MAX_SETTLE || tries >= 6 || dur <= 0.002) return BoundedSpringResult{ seg: bseg, settle: bsettle };
        dur = dur * 0.5; tries += 1;
    }
}

pub struct SprungTrackData { seg: Segment, start_ns: u64, end_ns: u64 }
pub struct LinearTrackData { start_x: f32, to_x: f32, rate: f32, start_ns: u64, end_ns: u64 }

/// Active closed-form segment backing a `Track`.
pub enum TrackState { Rest: f32, Sprung: SprungTrackData, Linear: LinearTrackData }

/// Standalone closed-form scalar driven by any `Curve` and sampled at `now_ns`.
pub struct Track {
    state: TrackState = TrackState{ .Rest = 0.0 },

    static fn rest(x: f32): Track { return Track{ state: TrackState{ .Rest = finiteOr(x, 0.0) } }; }
    fn snap(*_, x: f32) { if (isFiniteF32(x)) _.state = TrackState{ .Rest = x }; }
    fn retarget(*_, goal_val: f32, curve: Curve, now_ns: u64, tolerance: f32) {
        if (!isFiniteF32(goal_val)) return;
        _.startFrom(_.sample(now_ns), goal_val, curve, now_ns, tolerance);
    }
    fn retargetDefault(*_, goal_val: f32, curve: Curve, now_ns: u64) { _.retarget(goal_val, curve, now_ns, DEFAULT_TOLERANCE); }
    fn shift(*_, delta: f32, curve: Curve, now_ns: u64, tolerance: f32) {
        if (!isFiniteF32(delta)) return;
        const cur = _.sample(now_ns); const shifted = cur.x + delta;
        if (!isFiniteF32(shifted)) return;
        _.startFrom(Pose{ x: shifted, v: cur.v }, _.target(), curve, now_ns, tolerance);
    }

    fn startFrom(*_, origin: Pose, goal_val: f32, curve: Curve, now_ns: u64, tolerance: f32) {
        if (!isFiniteF32(goal_val)) return;
        const fx = finiteOr(origin.x, _.target()); const fv = finiteOr(origin.v, 0.0);
        switch (curve) {
            .Inherit, .Snap => { _.state = TrackState{ .Rest = goal_val }; },
            .Clamp r => { _.state = TrackState{ .Rest = clampRange(goal_val, r.min_v, r.max_v) }; },
            .Rate r => {
                if (!isFiniteF32(r) || !(r > 0.0) || fx == goal_val) { _.state = TrackState{ .Rest = goal_val }; return; }
                const span_f: f64 = (@abs((goal_val as f64) - (fx as f64)) / (r as f64)) * NS_PER_S_F64;
                let span_ns: u64 = 0;
                if (!std.math.isFinite(span_f) || span_f >= MAX_U64_F64) { span_ns = std.math.maxInt(u64); }
                else if (span_f > 0.0) {
                    const whole: u64 = span_f as u64;
                    span_ns = if ((whole as f64) < span_f && whole < std.math.maxInt(u64)) (whole + 1) else whole;
                }
                const end_ns: u64 = now_ns +| span_ns;
                _.state = if (span_ns == 0 || end_ns <= now_ns) TrackState{ .Rest = goal_val }
                    else TrackState{ .Linear = LinearTrackData{ start_x: fx, to_x: goal_val, rate: r, start_ns: now_ns, end_ns: end_ns } };
            },
            .SpringCurve s => {
                const res = boundedSpring(s, fx, fv, goal_val, tolerance);
                const span_ns: u64 = if (res.settle > 0.0 && isFiniteF32(res.settle)) (((res.settle as f64) * NS_PER_S_F64) as u64) else 0;
                const end_ns: u64 = now_ns +| span_ns;
                _.state = if (span_ns == 0 || end_ns <= now_ns) TrackState{ .Rest = res.seg.target }
                    else TrackState{ .Sprung = SprungTrackData{ seg: res.seg, start_ns: now_ns, end_ns: end_ns } };
            },
        }
    }

    fn aim(*_, goal_val: f32, token: Token, pref: MotionPref, now_ns: u64) {
        const goal = finiteOr(goal_val, _.target());
        const spring_choice = if (goal > _.target()) token.enter else token.exit;
        const curve = Curve.resolve(Curve.spring(spring_choice), pref, Channel.Geometry, null);
        if (goal == _.target() && !(curve.isSnap() && _.isActive(now_ns))) return;
        const span = absF32(goal - _.sample(now_ns).x);
        _.retarget(goal, curve, now_ns, minF32(span * 0.001, 0.01));
    }

    fn rebase(*_, now_ns: u64) {
        switch (_.state) {
            .Rest _ => {},
            .Sprung d => {
                if (d.start_ns == 0) _.state = TrackState{ .Sprung = SprungTrackData{ seg: d.seg, start_ns: now_ns, end_ns: d.end_ns +| now_ns } };
            },
            .Linear d => {
                if (d.start_ns == 0) _.state = TrackState{ .Linear = LinearTrackData{ start_x: d.start_x, to_x: d.to_x, rate: d.rate, start_ns: now_ns, end_ns: d.end_ns +| now_ns } };
            },
        }
    }

    fn sample(now_ns: u64): Pose {
        switch (_.state) {
            .Rest x => return Pose{ x: x, v: 0.0 },
            .Sprung d => {
                if (now_ns >= d.end_ns) return Pose{ x: d.seg.target, v: 0.0 };
                if (now_ns <= d.start_ns) return Pose{ x: d.seg.x0, v: d.seg.v0 };
                return pose(d.seg, ((now_ns - d.start_ns) as f32) / NS_PER_S_F32);
            },
            .Linear d => {
                if (!isFiniteF32(d.rate) || !(d.rate > 0.0)) return Pose{ x: d.to_x, v: 0.0 };
                if (now_ns <= d.start_ns) return Pose{ x: d.start_x, v: 0.0 };
                if (d.end_ns < std.math.maxInt(u64) && now_ns >= d.end_ns) return Pose{ x: d.to_x, v: 0.0 };
                const elapsed_s: f64 = ((now_ns - d.start_ns) as f64) / NS_PER_S_F64;
                const diff: f64 = (d.to_x as f64) - (d.start_x as f64);
                const step: f64 = (d.rate as f64) * elapsed_s;
                let x: f32 = d.to_x;
                if (std.math.isFinite(step) && step < @abs(diff)) {
                    x = finiteOr((if (diff > 0.0) (d.start_x as f64) + step else (d.start_x as f64) - step) as f32, d.to_x);
                }
                return Pose{ x: x, v: 0.0 };
            },
        }
    }

    fn isActive(now_ns: u64): bool { return now_ns < _.endNs(); }
    fn target(): f32 {
        switch (_.state) { .Rest x => return x, .Sprung d => return d.seg.target, .Linear d => return d.to_x }
    }
    fn endNs(): u64 {
        switch (_.state) { .Rest _ => return 0, .Sprung d => return d.end_ns, .Linear d => return d.end_ns }
    }
}

// ============================================================================
// Rubber-Band Overscroll Physics & Hot-Reload Handoff Contract
// ============================================================================

pub const RUBBER: f32 = 0.55;

pub fn clampScroll(y: f32, most: f32): f32 {
    const hi = nonnegF32(most);
    return if (!(y > 0.0)) 0.0 else if (y > hi) hi else y;
}

pub fn rubber(x: f32, d: f32): f32 {
    if (!isFiniteF32(x) || !(x > 0.0) || !(d > 0.0)) return 0.0;
    return if (!isFiniteF32(d)) RUBBER * x else (1.0 - 1.0 / (RUBBER * x / d + 1.0)) * d;
}

pub fn unrubber(b: f32, d: f32): f32 {
    if (!isFiniteF32(b) || !(b > 0.0) || !(d > 0.0)) return 0.0;
    if (!isFiniteF32(d)) return b / RUBBER;
    const denom = 1.0 - b / d;
    return if (!(denom > 0.001)) (b / RUBBER) * 1000.0 else b / (RUBBER * denom);
}

pub fn band(raw: f32, most: f32, d: f32): f32 {
    const hi = nonnegF32(most);
    if (!isFiniteF32(raw)) return 0.0;
    if (!(d > 0.0)) return clampScroll(raw, hi);
    return if (raw < 0.0) -rubber(-raw, d) else if (raw > hi) hi + rubber(raw - hi, d) else raw;
}

pub fn unband(y: f32, most: f32, d: f32): f32 {
    const hi = nonnegF32(most);
    if (!isFiniteF32(y)) return 0.0;
    if (!(d > 0.0)) return clampScroll(y, hi);
    return if (y < 0.0) -unrubber(-y, d) else if (y > hi) hi + unrubber(y - hi, d) else y;
}

pub struct StyleKey {
    window: u64 = 0, id: u64 = 0, owner_gen: u64 = 0,
    fn eql(other: StyleKey): bool { return _.window == other.window && _.id == other.id && _.owner_gen == other.owner_gen; }
}

pub struct StyleTarget {
    radius: f32 = 0.0, border_w: f32 = 0.0, fill_rgba: [4]f32 = [0.0, 0.0, 0.0, 0.0], alpha: f32 = 1.0,
    static fn zero(): StyleTarget { return StyleTarget{ alpha: 0.0 }; }
}

pub struct MorphSnapshot {
    key: StyleKey = StyleKey{}, sampled_ns: u64 = 0,
    bounds: [4]f32 = [0.0, 0.0, 0.0, 0.0], bounds_velocity: [4]f32 = [0.0, 0.0, 0.0, 0.0],
    style: StyleTarget = StyleTarget{}, style_velocity: StyleTarget = StyleTarget{ alpha: 0.0 },
}

fn targetFinite(st: StyleTarget): bool {
    return isFiniteF32(st.radius) && isFiniteF32(st.border_w) && isFiniteF32(st.alpha)
        && isFiniteF32(st.fill_rgba[0]) && isFiniteF32(st.fill_rgba[1])
        && isFiniteF32(st.fill_rgba[2]) && isFiniteF32(st.fill_rgba[3]);
}

pub fn sampleFinite(sample: MorphSnapshot): bool {
    return isFiniteF32(sample.bounds[0]) && isFiniteF32(sample.bounds[1])
        && isFiniteF32(sample.bounds[2]) && isFiniteF32(sample.bounds[3])
        && isFiniteF32(sample.bounds_velocity[0]) && isFiniteF32(sample.bounds_velocity[1])
        && isFiniteF32(sample.bounds_velocity[2]) && isFiniteF32(sample.bounds_velocity[3])
        && targetFinite(sample.style) && targetFinite(sample.style_velocity);
}

pub fn resumeMorphSnapshot(samples: []const MorphSnapshot, target_key: StyleKey): MorphSnapshot? {
    let found: MorphSnapshot? = null; let count: usize = 0; let at: usize = 0;
    while (at < samples.len) : (at += 1) {
        if (samples[at].key.eql(target_key)) {
            count += 1; if (count > 1) return null;
            found = samples[at];
        }
    }
    if (s := found) { if (sampleFinite(s)) return s; }
    return null;
}
