// Origin: Ported from _ref/blood/pkg/ui/routing/overscroll.blood (MIT, anomalyco/blood, commit 302a713fa5f2)
// Opt-in Android-style stretch overscroll physics (`EdgeEffect` `TYPE_STRETCH` & Compose
// `AndroidOverscroll`) plus two-axis rubber-band pan & `@cap/motion` closed-form spring snap-back.
// Zero heap allocations on all hot paths; reuses `@cap/motion` springs for elastic bounce-back.

import std from "std";
import {
    Spring, Pose, Segment, TAU, segment, pose, settleWithin, SNAP, SWIFT,
} from "../../../motion/src/index.cp";
import {
    Id, NO_KEY, absF32, isFiniteF32, maxF32, minF32, nonnegF32,
} from "../gpu/abi.cp";
import { band, clampScroll, unband } from "../motion/track.cp";
import { NS_PER_S, Sprung } from "../slab/motion.cp";

// ============================================================================
// EdgeEffect Stretch & Spline Fling Physics Constants
// ============================================================================

/// Linear component of `EdgeEffect.dampStretchVector` (`LINEAR_STRETCH_INTENSITY`).
pub const STRETCH_LINEAR_INTENSITY: f32 = 0.016;
/// Exponential component of `EdgeEffect.dampStretchVector` (`EXP_STRETCH_INTENSITY`).
pub const STRETCH_EXP_INTENSITY: f32 = 0.016;
/// Fraction of the viewport affected by the exponential curve (`SCROLL_DIST_AFFECTED_BY_EXP_STRETCH`).
pub const STRETCH_EXP_DIST: f32 = 0.33;
/// Euler's number for `Math.E / SCROLL_DIST_AFFECTED_BY_EXP_STRETCH`.
pub const STRETCH_E: f32 = 2.7182818;
/// Release spring natural frequency in rad/s (`EdgeEffect.NATURAL_FREQUENCY`).
pub const STRETCH_NATURAL_FREQ: f32 = 24.657;
/// Release spring damping ratio (`EdgeEffect.DAMPING_RATIO`).
pub const STRETCH_DAMPING_RATIO: f32 = 0.98;
/// `STRETCH_DAMPING_RATIO * STRETCH_NATURAL_FREQ`.
pub const STRETCH_DECAY: f32 = 24.16386;
/// `STRETCH_NATURAL_FREQ * sqrt(1 - STRETCH_DAMPING_RATIO^2)`.
pub const STRETCH_DAMPED_FREQ: f32 = 4.906681;
/// Velocity (px/s) below which a nearly settled spring finishes linearly (`LINEAR_VELOCITY_TAKE_OVER`).
pub const STRETCH_LINEAR_VEL_TAKEOVER: f32 = 200.0;
/// Displacement (px) below which a nearly settled spring finishes linearly (`LINEAR_DISTANCE_TAKE_OVER`).
pub const STRETCH_LINEAR_DIST_TAKEOVER: f32 = 8.0;
/// Equilibrium displacement threshold in px (`EdgeEffect.VALUE_THRESHOLD`).
pub const STRETCH_VALUE_THRESHOLD: f32 = 0.001;
/// Equilibrium velocity threshold in px/s (`EdgeEffect.VELOCITY_THRESHOLD`).
pub const STRETCH_VELOCITY_THRESHOLD: f32 = 0.01;
/// Minimum elapsed time before advancing the release spring (1 ms, `EdgeEffect.updateSpring`).
pub const STRETCH_MIN_DT_NS: u64 = 1_000_000;
/// Minimum leftover scroll delta in physical pixels to start/extend a pull (`AndroidOverscroll`).
pub const STRETCH_MIN_PULL_PX: f32 = 0.5;
/// Multiplier when momentum scroll relaxes an opposing stretch (`FlingDestretchFactor`).
pub const STRETCH_FLING_DESTRETCH: f32 = 4.0;
/// Velocity multiplier applied when a fling hits an edge (`EdgeEffect.ON_ABSORB_VELOCITY_ADJUSTMENT`).
pub const STRETCH_ABSORB_VEL_ADJUST: f32 = 13.0;
/// Largest `i32`-range magnitude exactly representable in `f32` for `EdgeEffect.onAbsorb(int)`.
const STRETCH_MAX_ABSORB_VEL: f32 = 2_147_483_520.0;

/// `EdgeEffectCompat.flingDistance` constants (matches Android `SplineOverScroller`).
const FLING_INFLECTION: f64 = 0.35;
const FLING_SCROLL_FRICTION: f64 = 0.015;
/// `9.80665 * 39.37 * 160.0 * 0.84` (physical coefficient per unit display density).
const FLING_PHYS_COEFF_PER_DENSITY: f64 = 51890.2017312;
/// `decel / (decel - 1)` where `decel = ln(0.78) / ln(0.9)`.
const FLING_DECEL_RATIO: f64 = 1.736267606656372;
/// Finite cap for `stretchFlingDistancePx` when `exp` overflows `f32`.
const FLING_MAX_DIST_PX: f32 = 1.0e30;

/// Maximum per-node vertical stretch outset entries held in `Ephemera`.
pub const STRETCH_OUTSET_CAP: usize = 4;

/// Closed-form `@cap/motion.Spring` matching `EdgeEffect`'s natural frequency (`24.657` rad/s)
/// and damping ratio (`0.98`, i.e., `bounce = 0.02`).
pub const EDGE_STRETCH_SPRING: Spring = Spring{
    duration: TAU / STRETCH_NATURAL_FREQ, bounce: 1.0 - STRETCH_DAMPING_RATIO,
};

/// Default `@cap/motion.Spring` for rubber-band pan snap-back (critically damped, brisk settle).
pub const RUBBER_BAND_SPRING: Spring = Spring{ duration: 0.35, bounce: 0.0 };

// ============================================================================
// EdgeStretch & StretchPair (Single-Edge and Opposite-Edge Stretch State)
// ============================================================================

/// Lifecycle phase of one edge's stretch.
pub enum StretchPhase: u8 {
    /// At rest with zero stretch; asks for no frames.
    Idle = 0,
    /// Held by an active direct-touch drag; asks for no frames while stationary.
    Pull = 1,
    /// Springing back to zero after release; asks for frames until settled.
    Recede = 2,
}

@inline
pub fn isPosFinite(v: f32): bool { return v > 0.0 && isFiniteF32(v); }

/// Result of applying a pull/relax delta to one `EdgeStretch`.
pub struct StretchPullResult {
    edge: EdgeStretch = EdgeStretch{},
    consumed_delta: f32 = 0.0,
}

/// Result of relaxing an active stretch against an opposing scroll delta.
pub struct StretchRelaxResult { consumed: f32 = 0.0, changed: bool = false, }

/// Pair of `(top, bottom)` vertical stretch outsets in logical points.
pub struct StretchOutsetPair { top: f32 = 0.0, bottom: f32 = 0.0, }

/// Extra vertical span (in logical points/dp) above and below a scroll node's own viewport used
/// solely as the `Overscroll.Stretch` anchor and `EdgeEffect` height.
pub struct StretchOutset {
    id: Id = NO_KEY, top: f32 = 0.0, bottom: f32 = 0.0,

    fn eql(other: StretchOutset): bool {
        return _.id.eql(other.id) && _.top == other.top && _.bottom == other.bottom;
    }
}

/// One edge's normalized stretch state (`distance` in `0..=1`, `velocity` in px/s).
/// Uses `@cap/motion` closed-form damped harmonic spring (`EDGE_STRETCH_SPRING`) for recede bounce.
pub struct EdgeStretch {
    phase: StretchPhase = StretchPhase.Idle, distance: f32 = 0.0, velocity: f32 = 0.0, height_px: f32 = 0.0,
    last_ns: u64 = 0,

    static fn idle(): EdgeStretch {
        return EdgeStretch{};
    }
    fn eql(other: EdgeStretch): bool {
        return _.phase == other.phase
            && _.distance == other.distance
            && _.velocity == other.velocity
            && _.height_px == other.height_px
            && _.last_ns == other.last_ns;
    }

    @inline
    fn hasRecedeMotion(): bool {
        return isFiniteF32(_.velocity) && (isPosFinite(_.distance) || (_.distance == 0.0 && _.velocity > 0.0));
    }

    /// True while this edge is visibly stretched or newly absorbed with finite outward velocity.
    fn isActive(): bool {
        switch (_.phase) {
            .Idle => return false,
            .Pull => return isPosFinite(_.distance),
            .Recede => return _.hasRecedeMotion(),
        }
    }

    /// True while this edge needs animation frames to finish receding.
    fn isBusy(): bool { return _.phase == StretchPhase.Recede && _.hasRecedeMotion(); }

    @inline
    fn activeDistance(): f32 { return if (_.isActive() && _.distance > 0.0) minF32(1.0, _.distance) else 0.0; }

    /// Advances a receding edge spring to `t_ns` using `@cap/motion`'s closed-form harmonic
    /// spring solver parameterized by `spring` (defaults to `EDGE_STRETCH_SPRING` matching
    /// Android `EdgeEffect.updateSpring`), with linear finish takeover and no opposite-edge overshoot.
    fn stepWithSpring(t_ns: u64, spring: Spring): EdgeStretch {
        if (_.phase != StretchPhase.Recede) return _;
        if (!isPosFinite(_.height_px) || !_.hasRecedeMotion()) { return EdgeStretch.idle(); }
        if (t_ns <= _.last_ns || t_ns - _.last_ns < STRETCH_MIN_DT_NS) { return _; }
        const dt: f32 = ((t_ns - _.last_ns) as f32) / NS_PER_S;
        if (!isFiniteF32(dt) || dt > 10.0) { return EdgeStretch.idle(); } const h = _.height_px;
        const d0 = _.activeDistance();
        const disp0 = d0 * h;
        if (absF32(_.velocity) <= STRETCH_LINEAR_VEL_TAKEOVER && disp0 < STRETCH_LINEAR_DIST_TAKEOVER
            && _.velocity < 0.0) {
            const v: f32 = -STRETCH_LINEAR_VEL_TAKEOVER;
            const target = d0 + (v * dt) / h;
            if (!isPosFinite(target)) { return EdgeStretch.idle(); } return EdgeStretch{
                phase: StretchPhase.Recede, distance: target, velocity: v, height_px: h, last_ns: t_ns,
            };
        }
        // Closed-form damped harmonic spring via `@cap/motion.segment` + `@cap/motion.pose`.
        const seg: Segment = segment(spring, disp0, _.velocity, 0.0);
        const p: Pose = pose(seg, dt);
        const disp = p.x;
        const vel = p.v;
        if (!isFiniteF32(disp) || !isFiniteF32(vel)) { return EdgeStretch.idle(); }
        // No overshoot past zero onto the opposite edge (`EdgeEffect.isAtEquilibrium`).
        if (disp < 0.0 || (absF32(vel) < STRETCH_VELOCITY_THRESHOLD && disp < STRETCH_VALUE_THRESHOLD)) {
            return EdgeStretch.idle();
        }
        let nd = disp / h;
        let nv = vel;
        if (!isFiniteF32(nd) || nd > 1.0) {
            nd = 1.0;
            nv = 0.0;
        } else if (!(nd > 0.0)) {
            if (!(nv > 0.0)) return EdgeStretch.idle();
            nd = 0.0;
        }
        return EdgeStretch{
            phase: StretchPhase.Recede, distance: nd, velocity: nv, height_px: h, last_ns: t_ns,
        };
    }

    /// Advances a receding edge spring to `t_ns` using `EDGE_STRETCH_SPRING`.
    /// Non-receding edges and steps shorter than 1 ms are returned unchanged.
    fn step(t_ns: u64): EdgeStretch { return _.stepWithSpring(t_ns, EDGE_STRETCH_SPRING); }

    /// Applies a normalized pull or relax delta (`EdgeEffect.onPullDistance`).
    /// Passing `0.0` while receding catches the edge in `.Pull` at its current distance.
    /// Returns the updated edge and the consumed normalized delta (negative when relaxing).
    fn pullDistance(delta_dist: f32, height_px: f32, t_ns: u64): StretchPullResult {
        const cur = _.step(t_ns);
        if (!isFiniteF32(delta_dist) || !isPosFinite(height_px)) {
            return StretchPullResult{ edge: cur, consumed_delta: 0.0 };
        }
        const base_d = cur.activeDistance();
        let final_d = maxF32(0.0, base_d + delta_dist);
        if (delta_dist < 0.0 && final_d * height_px < STRETCH_VALUE_THRESHOLD) { final_d = 0.0; }
        const delta = final_d - base_d;
        if (delta == 0.0 && base_d == 0.0) {
            // Catching a zero-distance launch (or clearing a malformed edge) resets to idle.
            if (cur.phase == StretchPhase.Recede || !(cur.distance == 0.0)) {
                return StretchPullResult{ edge: EdgeStretch.idle(), consumed_delta: 0.0 };
            }
            return StretchPullResult{ edge: cur, consumed_delta: 0.0 };
        }
        const clamped = minF32(1.0, final_d);
        if (!(clamped > 0.0)) {
            return StretchPullResult{ edge: EdgeStretch.idle(), consumed_delta: delta };
        }
        return StretchPullResult{
            edge: EdgeStretch{
                phase: StretchPhase.Pull, distance: clamped, velocity: 0.0, height_px: height_px, last_ns: t_ns,
            },
            consumed_delta: delta,
        };
    }

    /// Starts receding a pulled edge from rest velocity (`EdgeEffect.onRelease`).
    fn releaseEdge(t_ns: u64): EdgeStretch {
        if (_.phase != StretchPhase.Pull) return _;
        const dist = _.activeDistance();
        if (!(dist > 0.0) || !isPosFinite(_.height_px)) return EdgeStretch.idle();
        return EdgeStretch{
            phase: StretchPhase.Recede, distance: dist, velocity: 0.0, height_px: _.height_px, last_ns: t_ns,
        };
    }

    /// Absorbs an impact velocity in physical px/s (`EdgeEffect.onAbsorb` for `TYPE_STRETCH`).
    /// Positive velocity pushes this edge outward; negative velocity relaxes an already-stretched
    /// edge back toward zero. Rounds to integer px/s and scales by `STRETCH_ABSORB_VEL_ADJUST`.
    fn absorb(velocity_px_s: f32, height_px: f32, t_ns: u64): EdgeStretch {
        const cur = _.step(t_ns);
        if (!isFiniteF32(velocity_px_s) || !isPosFinite(height_px)) { return cur; }
        const clamped = minF32(STRETCH_MAX_ABSORB_VEL, maxF32(-STRETCH_MAX_ABSORB_VEL, velocity_px_s));
        const rounded: f32 = @round(clamped);
        const vel = rounded * STRETCH_ABSORB_VEL_ADJUST;
        const dist = cur.activeDistance();
        if (!(dist > 0.0) && !(vel > 0.0)) { return EdgeStretch.idle(); } return EdgeStretch{
            phase: StretchPhase.Recede, distance: dist, velocity: vel, height_px: height_px, last_ns: t_ns,
        };
    }

    /// Estimated remaining settle time in seconds using `@cap/motion.settleWithin`.
    fn estimatedSettleSec(): f32 {
        if (!_.isBusy() || !isPosFinite(_.height_px)) return 0.0;
        const disp0 = _.activeDistance() * _.height_px;
        const seg = segment(EDGE_STRETCH_SPRING, disp0, _.velocity, 0.0);
        return settleWithin(seg, STRETCH_VALUE_THRESHOLD, STRETCH_VELOCITY_THRESHOLD);
    }
}

/// Estimated physical-pixel travel of an Android spline fling (`EdgeEffectCompat.flingDistance`).
pub fn stretchFlingDistancePx(density: f32, velocity_px_s: f32): f32 {
    if (!isPosFinite(density) || !isFiniteF32(velocity_px_s)) { return 0.0; }
    const speed: f64 = absF32(velocity_px_s) as f64;
    if (!(speed > 0.0)) return 0.0;
    const coeff: f64 = FLING_PHYS_COEFF_PER_DENSITY * (density as f64);
    const denom: f64 = FLING_SCROLL_FRICTION * coeff;
    if (!(denom > 0.0) || !std.math.isFinite(denom)) return 0.0;
    const ratio: f64 = (FLING_INFLECTION * speed) / denom;
    if (!(ratio > 0.0) || !std.math.isFinite(ratio)) return 0.0;
    const l: f64 = @log(ratio);
    const dist: f64 = denom * @exp(FLING_DECEL_RATIO * l);
    if (!std.math.isFinite(dist) || dist > (FLING_MAX_DIST_PX as f64)) { return FLING_MAX_DIST_PX; }
    return dist as f32;
}

/// Maps a signed normalized pull distance in `[-1, 1]` to a damped stretch intensity in
/// roughly `[-0.032, 0.032]` (`EdgeEffect.dampStretchVector`).
pub fn dampStretch(normalized: f32): f32 {
    if (!isFiniteF32(normalized) || normalized == 0.0) return 0.0;
    const clamped = minF32(1.0, maxF32(-1.0, normalized));
    const sign: f32 = if (clamped > 0.0) 1.0 else -1.0;
    const over = absF32(clamped);
    const lin = STRETCH_LINEAR_INTENSITY * over;
    const scalar = STRETCH_E / STRETCH_EXP_DIST;
    const exp_part = STRETCH_EXP_INTENSITY * (1.0 - @exp(-(over * scalar)));
    return sign * (lin + exp_part);
}

/// Top/bottom (or left/right for horizontal axis) edge stretches belonging to one scrollable container.
pub struct StretchPair {
    top: EdgeStretch = EdgeStretch{},
    bottom: EdgeStretch = EdgeStretch{},

    static fn idle(): StretchPair {
        return StretchPair{};
    }
    fn eql(other: StretchPair): bool { return _.top.eql(other.top) && _.bottom.eql(other.bottom); }

    /// True while either edge is visibly stretched.
    fn isActive(): bool { return _.top.isActive() || _.bottom.isActive(); }

    /// True while either edge is actively receding.
    fn isBusy(): bool { return _.top.isBusy() || _.bottom.isBusy(); }

    /// Signed damped stretch intensity at `t_ns`: positive pins the leading edge (top/left),
    /// negative pins the trailing edge (bottom/right).
    fn intensityAt(t_ns: u64): f32 {
        const t = _.top.step(t_ns).activeDistance();
        const b = _.bottom.step(t_ns).activeDistance();
        const net = t - b;
        return if (net == 0.0) 0.0 else dampStretch(net);
    }

    /// Advances both edges to `t_ns`.
    fn step(t_ns: u64): StretchPair {
        return StretchPair{ top: _.top.step(t_ns), bottom: _.bottom.step(t_ns) };
    }

    /// Releases both edges from `.Pull` into their `@cap/motion` recede springs.
    fn releasePair(t_ns: u64): StretchPair {
        return StretchPair{ top: _.top.releaseEdge(t_ns), bottom: _.bottom.releaseEdge(t_ns) };
    }
}

// ============================================================================
// ScrollAt & Two-Axis Rubber-Band + `@cap/motion` Spring Snap-Back Helpers
// ============================================================================

/// How far the scroll view `id` has moved its content along Y and X: both axes are backed by
/// `@cap/motion` closed-form `Sprung` segments so pans past either end rubber-band and spring back,
/// paired with Android-style `StretchPair` edge physics on both vertical and horizontal axes.
pub struct ScrollAt {
    id: Id = NO_KEY,
    /// Vertical scroll offset (`Sprung` backed by `@cap/motion` closed-form spring).
    y: Sprung = Sprung{},
    /// Horizontal scroll offset (`Sprung` backed by `@cap/motion` closed-form spring).
    x: Sprung = Sprung{},
    touched: u64 = 0,
    /// Vertical edge stretch (`top` = top edge, `bottom` = bottom edge).
    stretch: StretchPair = StretchPair{},
    /// Horizontal edge stretch (`top` = left edge, `bottom` = right edge).
    stretch_x: StretchPair = StretchPair{},
    /// True when `y` holds a `NodeKind.List` paint-only residual from `Ephemera.setListScroll`.
    list_residual: bool = false,

    fn isAxisIdle(t_ns: u64): bool {
        return !_.stretch.isActive()
            && !_.stretch_x.isActive()
            && !_.y.busy(t_ns)
            && _.y.seg.target == 0.0
            && !_.x.busy(t_ns)
            && _.x.seg.target == 0.0;
    }
    fn isAnyBusy(t_ns: u64): bool {
        return _.y.busy(t_ns) || _.x.busy(t_ns) || _.stretch.isBusy() || _.stretch_x.isBusy();
    }
}

/// Computes a rubber-banded pan step on one axis (`cur_pos` -> `raw + delta`), returning a
/// `@cap/motion` `Sprung` segment that either springs back to the clamped boundary `[0, most]`
/// when `spring_opt` is provided, or clamps directly when `null`.
pub fn rubberBandPanSprung(
    cur_pos: f32, delta: f32, most: f32, viewport_span: f32, t_ns: u64, spring_opt: Spring?,
): Sprung {
    const top = nonnegF32(most);
    const banded = band(unband(cur_pos, top, viewport_span) + delta, top, viewport_span);
    const clamped = clampScroll(banded, top);
    const moving_start: f32 = if (spring_opt != null) banded else clamped;
    return Sprung.fromSpring(spring_opt, Pose{ x: moving_start, v: 0.0 }, clamped, t_ns, 0.01);
}

/// Launches a `@cap/motion` spring snap-back from an overscrolled pose `(cur_x, cur_v)` back to
/// the nearest valid scroll boundary `[0, most]`, preserving initial velocity for smooth handoff.
pub fn overscrollSnapBack(
    cur_pose: Pose, most: f32, t_ns: u64, spring_opt: Spring?,
): Sprung {
    const top = nonnegF32(most);
    const target = clampScroll(cur_pose.x, top);
    const eff_spring: Spring = spring_opt ?? RUBBER_BAND_SPRING;
    return Sprung.fromSpring(eff_spring, cur_pose, target, t_ns, 0.01);
}

/// Standalone two-axis rubber-band + edge-stretch controller for a single scrollable viewport,
/// suitable for direct interactive drag tests and widget-level overscroll simulation.
pub struct OverscrollAxisPair {
    x_sprung: Sprung = Sprung{},
    y_sprung: Sprung = Sprung{},
    stretch_x: StretchPair = StretchPair{},
    stretch_y: StretchPair = StretchPair{},
    viewport_w: f32 = 0.0, viewport_h: f32 = 0.0, max_x: f32 = 0.0, max_y: f32 = 0.0, pixel_scale: f32 = 1.0,
    spring: Spring = RUBBER_BAND_SPRING,

    static fn init(vw: f32, vh: f32, max_x: f32, max_y: f32, pixel_scale: f32): OverscrollAxisPair {
        return OverscrollAxisPair{
            x_sprung: Sprung.rest(0.0), y_sprung: Sprung.rest(0.0), stretch_x: StretchPair.idle(),
            stretch_y: StretchPair.idle(), viewport_w: nonnegF32(vw), viewport_h: nonnegF32(vh),
            max_x: nonnegF32(max_x), max_y: nonnegF32(max_y),
            pixel_scale: if (isPosFinite(pixel_scale)) pixel_scale else 1.0, spring: RUBBER_BAND_SPRING,
        };
    }
    fn withSpring(s: Spring): OverscrollAxisPair {
        let out = _;
        out.spring = s;
        return out;
    }

    /// Samples horizontal offset & velocity at `t_ns`.
    fn poseX(t_ns: u64): Pose { return _.x_sprung.at(t_ns); }

    /// Samples vertical offset & velocity at `t_ns`.
    fn poseY(t_ns: u64): Pose { return _.y_sprung.at(t_ns); }

    /// Samples damped horizontal stretch intensity (`> 0` left, `< 0` right) at `t_ns`.
    fn stretchIntensityX(t_ns: u64): f32 { return _.stretch_x.intensityAt(t_ns); }

    /// Samples damped vertical stretch intensity (`> 0` top, `< 0` bottom) at `t_ns`.
    fn stretchIntensityY(t_ns: u64): f32 { return _.stretch_y.intensityAt(t_ns); }

    /// True if either axis's `@cap/motion` snap-back spring or edge stretch is still animating.
    fn isBusy(t_ns: u64): bool {
        return _.x_sprung.busy(t_ns) || _.y_sprung.busy(t_ns) || _.stretch_x.isBusy() || _.stretch_y.isBusy();
    }

    /// Applies a 2D rubber-band pan `(dx, dy)` at `t_ns`, launching `@cap/motion` snap-back springs
    /// on any axis dragged past `[0, max]`.
    fn pan(*_, dx: f32, dy: f32, t_ns: u64): bool {
        let moved = false;
        if (isFiniteF32(dx) && dx != 0.0) {
            const prev_x = _.x_sprung.at(t_ns).x;
            _.x_sprung = rubberBandPanSprung(prev_x, dx, _.max_x, _.viewport_w, t_ns, _.spring);
            if (_.x_sprung.at(t_ns).x != prev_x || _.x_sprung.busy(t_ns)) moved = true;
        }
        if (isFiniteF32(dy) && dy != 0.0) {
            const prev_y = _.y_sprung.at(t_ns).x;
            _.y_sprung = rubberBandPanSprung(prev_y, dy, _.max_y, _.viewport_h, t_ns, _.spring);
            if (_.y_sprung.at(t_ns).x != prev_y || _.y_sprung.busy(t_ns)) moved = true;
        }
        return moved;
    }

    /// Pulls Android-style stretch edges directly on both axes by leftover `(dx, dy)`.
    fn pullStretch(*_, dx: f32, dy: f32, t_ns: u64): bool {
        let changed = false;
        if (isFiniteF32(dx) && dx != 0.0 && isPosFinite(_.viewport_w)) {
            const span_px = _.viewport_w * _.pixel_scale;
            const raw_d = absF32(dx) / _.viewport_w;
            const step_d = minF32(1.0, raw_d);
            if (dx < 0.0) {
                const res = _.stretch_x.top.pullDistance(step_d, span_px, t_ns);
                if (!res.edge.eql(_.stretch_x.top)) { _.stretch_x.top = res.edge; changed = true; } } else {
                const res = _.stretch_x.bottom.pullDistance(step_d, span_px, t_ns);
                if (!res.edge.eql(_.stretch_x.bottom)) { _.stretch_x.bottom = res.edge; changed = true; } } }
                    if (isFiniteF32(dy) && dy != 0.0 && isPosFinite(_.viewport_h)) {
            const span_px = _.viewport_h * _.pixel_scale;
            const raw_d = absF32(dy) / _.viewport_h;
            const step_d = minF32(1.0, raw_d);
            if (dy < 0.0) {
                const res = _.stretch_y.top.pullDistance(step_d, span_px, t_ns);
                if (!res.edge.eql(_.stretch_y.top)) { _.stretch_y.top = res.edge; changed = true; } } else {
                const res = _.stretch_y.bottom.pullDistance(step_d, span_px, t_ns);
                if (!res.edge.eql(_.stretch_y.bottom)) { _.stretch_y.bottom = res.edge; changed = true; } } }
                    return changed;
    }

    /// Releases any held X/Y stretch edges into their `@cap/motion` recede springs.
    fn releaseStretch(*_, t_ns: u64): bool {
        const nx = _.stretch_x.releasePair(t_ns);
        const ny = _.stretch_y.releasePair(t_ns);
        const changed = !nx.eql(_.stretch_x) || !ny.eql(_.stretch_y);
        _.stretch_x = nx;
        _.stretch_y = ny;
        return changed;
    }

    /// Steps both stretch edge pairs to `t_ns`.
    fn advance(*_, t_ns: u64): bool {
        const nx = if (_.stretch_x.isBusy()) _.stretch_x.step(t_ns) else _.stretch_x;
        const ny = if (_.stretch_y.isBusy()) _.stretch_y.step(t_ns) else _.stretch_y;
        const changed = !nx.eql(_.stretch_x) || !ny.eql(_.stretch_y);
        _.stretch_x = nx;
        _.stretch_y = ny;
        return changed;
    }

    /// Retargets both axes immediately back to valid bounds with `@cap/motion` springs.
    fn snapBack(*_, t_ns: u64) {
        _.x_sprung = overscrollSnapBack(_.x_sprung.at(t_ns), _.max_x, t_ns, _.spring);
        _.y_sprung = overscrollSnapBack(_.y_sprung.at(t_ns), _.max_y, t_ns, _.spring);
    }

    /// Applies an impact velocity `(vx_px_s, vy_px_s)` to the X/Y edge stretch pairs.
    fn absorbVelocity(*_, vx_px_s: f32, vy_px_s: f32, t_ns: u64): bool {
        let changed = false;
        if (isFiniteF32(vx_px_s) && @round(vx_px_s) != 0.0 && isPosFinite(_.viewport_w)) {
            const span_px = _.viewport_w * _.pixel_scale;
            if (vx_px_s < 0.0) {
                const next = _.stretch_x.top.absorb(-vx_px_s, span_px, t_ns);
                if (!next.eql(_.stretch_x.top)) { _.stretch_x.top = next; changed = true; } } else {
                const next = _.stretch_x.bottom.absorb(vx_px_s, span_px, t_ns);
                if (!next.eql(_.stretch_x.bottom)) { _.stretch_x.bottom = next; changed = true; } } }
                    if (isFiniteF32(vy_px_s) && @round(vy_px_s) != 0.0 && isPosFinite(_.viewport_h)) {
            const span_px = _.viewport_h * _.pixel_scale;
            if (vy_px_s < 0.0) {
                const next = _.stretch_y.top.absorb(-vy_px_s, span_px, t_ns);
                if (!next.eql(_.stretch_y.top)) { _.stretch_y.top = next; changed = true; } } else {
                const next = _.stretch_y.bottom.absorb(vy_px_s, span_px, t_ns);
                if (!next.eql(_.stretch_y.bottom)) { _.stretch_y.bottom = next; changed = true; } } } return changed;
    }

    /// Clears all active overscroll state across both axes.
    fn reset(*_) {
        _.x_sprung = Sprung.rest(clampScroll(_.x_sprung.seg.target, _.max_x));
        _.y_sprung = Sprung.rest(clampScroll(_.y_sprung.seg.target, _.max_y));
        _.stretch_x = StretchPair.idle();
        _.stretch_y = StretchPair.idle();
    }
}

/// Returns the preset `@cap/motion` spring best suited for a crisp snap-back (`SNAP.enter`)
/// or swift release (`SWIFT.enter`) based on whether reduced motion is requested.
pub fn overscrollSpringPreset(reduced_motion: bool): Spring? { return if (reduced_motion) null else SNAP.enter; }

/// Helper returning `SWIFT.enter` for smooth fling destretch animations.
pub fn overscrollSwiftSpring(): Spring { return SWIFT.enter; }
