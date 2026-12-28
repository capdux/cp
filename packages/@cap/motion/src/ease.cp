// Origin: Ported from _ref/blood/pkg/motion/ease.blood (MIT, anomalyco/blood, commit 302a713fa5f2)
// The easing vocabulary: every `Ease` curve with its exact value and first derivative, the
// one-word presets (`Ease.snap()`, `Ease.whip()`, `Ease.glide()`, `Ease.crisp()`, `Ease.exit()`)
// and the eased time windows built on them (`curveWindow`, `snapWindow`, `whipWindow`).
//
// Picking a curve:
// - Arrival (card, row, camera settle): `Ease.snap()` (`cubic-bezier(0.16, 1, 0.3, 1)`),
//   `Ease.glide()` (`QuintOut`), or `Ease.crisp()` (`CircOut`).
// - Rest-to-rest move (camera, morph, wipe): `Ease.whip()` (`cubic-bezier(0.83, 0, 0.17, 1)`).
// - Departure: `Ease.exit()` (`cubic-bezier(0.7, 0, 0.84, 0)`).
// - Any CSS / After Effects curve: `Ease.bezier(x1, y1, x2, y2)`.
// Every curve reports `d value / d u` in closed form so a spring taking over mid-ease inherits
// exact velocity.

const std = @import("std");

/// Value and closed-form first derivative `d value / d u` of an easing curve.
pub struct EaseEval {
    value: f32,
    slope: f32,
}

/// Analytic easing curves whose value and first derivative are exact in closed form.
pub enum Ease {
    Linear,
    Smoothstep,
    CubicIn,
    CubicOut,
    CubicInOut,
    ExpoOut,
    /// Pow2: the gentlest launch of the power family (2x the mean speed).
    QuadOut,
    QuadInOut,
    QuartOut,
    QuartInOut,
    QuintOut,
    QuintInOut,
    ExpoIn,
    ExpoInOut,
    /// A quarter circle: the fastest start of the named curves (vertical tangent at `u = 0`).
    CircOut,
    CircInOut,
    /// Overshoots its target by 5.7% and settles back (`BACK_OVERSHOOT`).
    BackOut,
    /// CSS / After Effects `cubic-bezier(x1, y1, x2, y2)`; `x1`/`x2` clamped to `[0, 1]`.
    Bezier: { x1: f32, y1: f32, x2: f32, y2: f32 },

    static fn bezier(x1: f32, y1: f32, x2: f32, y2: f32): Ease {
        return .Bezier { x1: x1, y1: y1, x2: x2, y2: y2 };
    }
    /// Default arrival, `cubic-bezier(0.16, 1, 0.3, 1)`: instant response, velvet landing.
    static fn snap(): Ease { return .Bezier { x1: 0.16, y1: 1.0, x2: 0.30, y2: 1.0 }; }
    /// Default rest-to-rest move, `cubic-bezier(0.83, 0, 0.17, 1)`: AE 85% / 85% speed graph.
    static fn whip(): Ease { return .Bezier { x1: 0.83, y1: 0.0, x2: 0.17, y2: 1.0 }; }
    /// Gentler arrival than `snap` (`QuintOut`).
    static fn glide(): Ease { return .QuintOut; }
    /// Hardest launch and longest settle (`CircOut`).
    static fn crisp(): Ease { return .CircOut; }
    /// Default departure, `cubic-bezier(0.7, 0, 0.84, 0)`: accelerates away, never brakes.
    static fn exit(): Ease { return .Bezier { x1: 0.70, y1: 0.0, x2: 0.84, y2: 0.0 }; }
}

/// Slope reported where a curve's tangent is vertical (`CircOut` at 0, `CircInOut` at 0.5,
/// or a `Bezier` handle with `x = 0`), and the upper bound on every slope.
pub const EASE_SLOPE_MAX: f32 = 64.0;

/// `BackOut` overshoot tension: 1.25 peaks 5.7% past target (vs 1.70158 at 10%).
pub const BACK_OVERSHOOT: f32 = 1.25;

/// `10 ln 2`, and `1 / (1 - 2^-10)`, stretching `2^(-10 u)` to land exactly on 0 and 1.
const EXPO_RATE: f32 = 6.931472;
const EXPO_NORM: f32 = 1.0009775;
const EXPO_FLOOR: f32 = 0.0009765625;

/// Clamps `x` to `[0, 1]`, mapping negatives and `NaN` to `0`.
@inline
pub fn clamp01(x: f32): f32 {
    if (!(x > 0.0)) return 0.0;
    if (x >= 1.0) return 1.0;
    return x;
}

// ── Evaluation ─────────────────────────────────────────────────────────────────────────────────

/// `num / den` for `den >= 0`, bounded by `EASE_SLOPE_MAX` (vertical tangent reports the bound).
@inline
fn easeRatio(num: f64, den: f64): f32 {
    const cap: f64 = EASE_SLOPE_MAX;
    if (den * cap <= @abs(num)) {
        return if (num < 0.0) 0.0 - EASE_SLOPE_MAX else EASE_SLOPE_MAX;
    }
    return (num / den) as f32;
}

/// One coordinate of the cubic through 0, `p1`, `p2`, 1 at parameter `t`.
@inline
fn bezierCoord(t: f64, p1: f64, p2: f64): f64 {
    const c: f64 = 3.0 * p1;
    const b: f64 = 3.0 * (p2 - p1) - c;
    const a: f64 = 1.0 - c - b;
    return ((a * t + b) * t + c) * t;
}

/// `d / dt` of `bezierCoord`.
@inline
fn bezierRate(t: f64, p1: f64, p2: f64): f64 {
    const c: f64 = 3.0 * p1;
    const b: f64 = 3.0 * (p2 - p1) - c;
    const a: f64 = 1.0 - c - b;
    return (3.0 * a * t + 2.0 * b) * t + c;
}

/// Parameter `t` where `x(t) = u`: 8 Newton-Raphson steps from `t = u`, falling back to
/// IEEE-754 `u64` bit-level bisection where the curve is too flat.
pub fn bezierSolve(u: f64, x1: f64, x2: f64): f64 {
    if (!(u > 0.0)) return 0.0;
    if (u >= 1.0) return 1.0;
    let t: f64 = u;
    let iter: usize = 0;
    while (iter < 8) : (iter += 1) {
        const coord: f64 = bezierCoord(t, x1, x2);
        if (coord == u) return t;
        const rate: f64 = bezierRate(t, x1, x2);
        if (@abs(rate) < 1.0e-6) break;
        const step: f64 = (coord - u) / rate;
        t = t - step;
        if (!(t >= 0.0 && t <= 1.0)) break;
        const gap: f64 = if (t < 1.0 - t) t else 1.0 - t;
        if (@abs(step) <= 1.0e-12 * gap) return t;
    }
    let lo: u64 = 0;
    const one_f64: f64 = 1.0;
    let hi: u64 = @as(u64, @bitCast(one_f64));
    while (hi - lo > 1) {
        const mid_bits: u64 = lo + ((hi - lo) >> 1);
        const mid: f64 = @as(f64, @bitCast(mid_bits));
        const coord: f64 = bezierCoord(mid, x1, x2);
        if (coord == u) return mid;
        if (coord < u) { lo = mid_bits; } else { hi = mid_bits; }
    }
    const lo_t: f64 = @as(f64, @bitCast(lo));
    const hi_t: f64 = @as(f64, @bitCast(hi));
    if (@abs(bezierCoord(lo_t, x1, x2) - u) <= @abs(bezierCoord(hi_t, x1, x2) - u)) return lo_t;
    return hi_t;
}

/// Slope leaving an endpoint along `(dx, dy)`, falling back to `(dx2, dy2)` or 1.0.
pub fn bezierEndSlope(dx: f64, dy: f64, dx2: f64, dy2: f64): f32 {
    if (dx > 0.0 || @abs(dy) > 0.0) return easeRatio(dy, dx);
    if (dx2 > 0.0 || @abs(dy2) > 0.0) return easeRatio(dy2, dx2);
    return 1.0;
}

/// Evaluates `cubic-bezier(x1, y1, x2, y2)` at normalized `u`, returning value and slope.
pub fn bezierEval(u: f32, x1: f32, y1: f32, x2: f32, y2: f32): EaseEval {
    const ax: f64 = clamp01(x1);
    const bx: f64 = clamp01(x2);
    const ay: f64 = y1;
    const by: f64 = y2;
    const t: f64 = bezierSolve(u, ax, bx);
    const rate_x: f64 = bezierRate(t, ax, bx);
    const rate_y: f64 = bezierRate(t, ay, by);
    const rx: f64 = if (rate_x > 0.0) rate_x else 0.0;
    const slope: f32 = if (rx == 0.0 && rate_y == 0.0) 1.0 else easeRatio(rate_y, rx);
    return EaseEval{ value: bezierCoord(t, ay, by) as f32, slope: slope };
}

/// `(2^(10 u - 10) - 2^-10) / (1 - 2^-10)` and its slope: exactly 0 at 0 and 1 at 1.
@inline
fn expoIn(u: f32): EaseEval {
    const p: f32 = std.math.pow(f32, 2.0, 10.0 * u - 10.0);
    return EaseEval{ value: (p - EXPO_FLOOR) * EXPO_NORM, slope: EXPO_RATE * p * EXPO_NORM };
}

/// `(1 - 2^(-10 u)) / (1 - 2^-10)` and its slope: exactly 0 at 0 and 1 at 1.
@inline
fn expoOut(u: f32): EaseEval {
    const p: f32 = std.math.pow(f32, 2.0, -10.0 * u);
    return EaseEval{ value: (1.0 - p) * EXPO_NORM, slope: EXPO_RATE * p * EXPO_NORM };
}

/// `sqrt(1 - w^2)` for `w` in `[0, 1]` given `gap = 1 - w`, and slope `w / sqrt(1 - w^2)`.
@inline
fn circArc(gap: f32): EaseEval {
    const w: f32 = 1.0 - gap;
    const s: f32 = @sqrt(gap * (1.0 + w));
    return EaseEval{ value: s, slope: easeRatio(w, s) };
}

/// The slope of `e` at `u = 0`.
fn easeSlopeStart(e: Ease): f32 {
    return switch (e) {
        .Linear => 1.0,
        .Smoothstep | .CubicIn | .CubicInOut | .QuadInOut | .QuartInOut | .QuintInOut | .CircInOut => 0.0,
        .QuadOut => 2.0,
        .CubicOut => 3.0,
        .QuartOut => 4.0,
        .QuintOut => 5.0,
        .ExpoOut => EXPO_RATE * EXPO_NORM,
        .ExpoIn | .ExpoInOut => EXPO_RATE * EXPO_FLOOR * EXPO_NORM,
        .CircOut => EASE_SLOPE_MAX,
        .BackOut => 3.0 + BACK_OVERSHOOT,
        .Bezier { x1, y1, x2, y2 } => bezierEndSlope(clamp01(x1), y1, clamp01(x2), y2),
    };
}

/// The slope of `e` at `u = 1`.
fn easeSlopeEnd(e: Ease): f32 {
    return switch (e) {
        .Linear => 1.0,
        .Smoothstep | .CubicOut | .CubicInOut | .QuadOut | .QuadInOut | .QuartOut | .QuartInOut | .QuintOut | .QuintInOut | .CircOut | .CircInOut | .BackOut => 0.0,
        .CubicIn => 3.0,
        .ExpoOut | .ExpoInOut => EXPO_RATE * EXPO_FLOOR * EXPO_NORM,
        .ExpoIn => EXPO_RATE * EXPO_NORM,
        .Bezier { x1, y1, x2, y2 } => bezierEndSlope(1.0 - clamp01(x2), 1.0 - y2, 1.0 - clamp01(x1), 1.0 - y1),
    };
}

/// Evaluates `e` at normalized `u` in `[0, 1]`, returning `{ value, slope }` (`d value / d u`).
/// Outside the range it holds the end value with the end slope.
pub fn easeEval(e: Ease, u: f32): EaseEval {
    if (!(u > 0.0)) return EaseEval{ value: 0.0, slope: easeSlopeStart(e) };
    if (u >= 1.0) return EaseEval{ value: 1.0, slope: easeSlopeEnd(e) };
    const w: f32 = 1.0 - u;
    let out = EaseEval{ value: u, slope: 1.0 };
    switch (e) {
        .Linear => { out = EaseEval{ value: u, slope: 1.0 }; },
        .Smoothstep => { out = EaseEval{ value: u * u * (3.0 - 2.0 * u), slope: 6.0 * u * w }; },
        .CubicIn => { out = EaseEval{ value: u * u * u, slope: 3.0 * u * u }; },
        .CubicOut => { out = EaseEval{ value: 1.0 - w * w * w, slope: 3.0 * w * w }; },
        .CubicInOut => {
            if (u < 0.5) {
                out = EaseEval{ value: 4.0 * u * u * u, slope: 12.0 * u * u };
            } else {
                const k: f32 = 2.0 * w;
                out = EaseEval{ value: 1.0 - 0.5 * k * k * k, slope: 3.0 * k * k };
            }
        },
        .QuadOut => { out = EaseEval{ value: 1.0 - w * w, slope: 2.0 * w }; },
        .QuadInOut => {
            if (u < 0.5) {
                out = EaseEval{ value: 2.0 * u * u, slope: 4.0 * u };
            } else {
                const k: f32 = 2.0 * w;
                out = EaseEval{ value: 1.0 - 0.5 * k * k, slope: 2.0 * k };
            }
        },
        .QuartOut => { out = EaseEval{ value: 1.0 - w * w * w * w, slope: 4.0 * w * w * w }; },
        .QuartInOut => {
            if (u < 0.5) {
                out = EaseEval{ value: 8.0 * u * u * u * u, slope: 32.0 * u * u * u };
            } else {
                const k: f32 = 2.0 * w;
                out = EaseEval{ value: 1.0 - 0.5 * k * k * k * k, slope: 4.0 * k * k * k };
            }
        },
        .QuintOut => { out = EaseEval{ value: 1.0 - w * w * w * w * w, slope: 5.0 * w * w * w * w }; },
        .QuintInOut => {
            if (u < 0.5) {
                out = EaseEval{ value: 16.0 * u * u * u * u * u, slope: 80.0 * u * u * u * u };
            } else {
                const k: f32 = 2.0 * w;
                out = EaseEval{ value: 1.0 - 0.5 * k * k * k * k * k, slope: 5.0 * k * k * k * k };
            }
        },
        .ExpoOut => { out = expoOut(u); },
        .ExpoIn => { out = expoIn(u); },
        .ExpoInOut => {
            if (u < 0.5) {
                const a = expoIn(2.0 * u);
                out = EaseEval{ value: 0.5 * a.value, slope: a.slope };
            } else {
                const b = expoOut(2.0 * u - 1.0);
                out = EaseEval{ value: 0.5 + 0.5 * b.value, slope: b.slope };
            }
        },
        .CircOut => { out = circArc(u); },
        .CircInOut => {
            if (u < 0.5) {
                const a = circArc(1.0 - 2.0 * u);
                out = EaseEval{ value: 0.5 - 0.5 * a.value, slope: a.slope };
            } else {
                const b = circArc(2.0 * u - 1.0);
                out = EaseEval{ value: 0.5 + 0.5 * b.value, slope: b.slope };
            }
        },
        .BackOut => {
            const c: f32 = BACK_OVERSHOOT + 1.0;
            out = EaseEval{
                value: 1.0 - c * w * w * w + BACK_OVERSHOOT * w * w,
                slope: 3.0 * c * w * w - 2.0 * BACK_OVERSHOOT * w,
            };
        },
        .Bezier { x1, y1, x2, y2 } => { out = bezierEval(u, x1, y1, x2, y2); },
    }
    return out;
}

/// The value of `e` at `u` (clamped to `[0, 1]`).
@inline
pub fn easeAt(e: Ease, u: f32): f32 { return easeEval(e, u).value; }

/// Linear progress of `t_ns` through `[start_ns, start_ns + dur_ns]`, clamped to `[0, 1]`.
/// Subtracts before comparing because `start_ns + dur_ns` wraps past `u64::MAX`.
fn ramp(t_ns: u64, start_ns: u64, dur_ns: u64): f32 {
    if (t_ns <= start_ns) return 0.0;
    if (dur_ns == 0 || t_ns - start_ns >= dur_ns) return 1.0;
    return (((t_ns - start_ns) as f64) / (dur_ns as f64)) as f32;
}

// ── Eased windows ──────────────────────────────────────────────────────────────────────────────

/// Progress of `t_ns` through `[start_ns, start_ns + dur_ns]` on curve `e`: 0 before, 1 after.
pub fn curveWindow(t_ns: u64, start_ns: u64, dur_ns: u64, e: Ease): f32 {
    return easeAt(e, ramp(t_ns, start_ns, dur_ns));
}

/// `curveWindow` on `Ease.snap()`: an arrival.
pub fn snapWindow(t_ns: u64, start_ns: u64, dur_ns: u64): f32 {
    return curveWindow(t_ns, start_ns, dur_ns, Ease.snap());
}

/// `curveWindow` on `Ease.whip()`: a move from one rest to another.
pub fn whipWindow(t_ns: u64, start_ns: u64, dur_ns: u64): f32 {
    return curveWindow(t_ns, start_ns, dur_ns, Ease.whip());
}
