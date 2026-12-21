// Cytoscape animation easing functions: cubic-bezier solver, spring physics, and standard CSS/Penner easings
// Ported from cytoscape/src/core/animation/{cubic-bezier.mjs, spring.mjs, easings.mjs, ease.mjs}
const std = @import("std");
import { Point, PI } from "./math.cp";
import { RgbaColor, lerpColor } from "./colors.cp";
import { clampF64, lerpF64, absF64, eqlIgnoreCase, trimAscii, splitComma, parseFloatLoose } from "./util.cp";

pub enum EasingKind {
    Linear,
    Ease,
    EaseIn,
    EaseOut,
    EaseInOut,
    EaseInSine,
    EaseOutSine,
    EaseInOutSine,
    EaseInQuad,
    EaseOutQuad,
    EaseInOutQuad,
    EaseInCubic,
    EaseOutCubic,
    EaseInOutCubic,
    EaseInQuart,
    EaseOutQuart,
    EaseInOutQuart,
    EaseInQuint,
    EaseOutQuint,
    EaseInOutQuint,
    EaseInExpo,
    EaseOutExpo,
    EaseInOutExpo,
    EaseInCirc,
    EaseOutCirc,
    EaseInOutCirc,
    CubicBezier,
    Spring,
}

/// Cubic Bezier easing curve solver (matching Gaëtan Renaudeau's BezierEasing used by Cytoscape).
pub struct CubicBezierEasing {
    pub x1: f64 = 0.25,
    pub y1: f64 = 0.1,
    pub x2: f64 = 0.25,
    pub y2: f64 = 1.0,

    pub static fn init(x1: f64, y1: f64, x2: f64, y2: f64): CubicBezierEasing {
        return CubicBezierEasing{
            x1: clampF64(x1, 0.0, 1.0),
            y1: y1,
            x2: clampF64(x2, 0.0, 1.0),
            y2: y2,
        };
    }

    pub static fn coeffA(a1: f64, a2: f64): f64 {
        return 1.0 - 3.0 * a2 + 3.0 * a1;
    }

    pub static fn coeffB(a1: f64, a2: f64): f64 {
        return 3.0 * a2 - 6.0 * a1;
    }

    pub static fn coeffC(a1: f64): f64 {
        return 3.0 * a1;
    }

    pub static fn calcBezier(t: f64, a1: f64, a2: f64): f64 {
        return ((CubicBezierEasing.coeffA(a1, a2) * t + CubicBezierEasing.coeffB(a1, a2)) * t + CubicBezierEasing.coeffC(a1)) * t;
    }

    pub static fn getSlope(t: f64, a1: f64, a2: f64): f64 {
        return 3.0 * CubicBezierEasing.coeffA(a1, a2) * t * t + 2.0 * CubicBezierEasing.coeffB(a1, a2) * t + CubicBezierEasing.coeffC(a1);
    }

    pub fn getTForX(x: f64): f64 {
        if (x <= 0.0) return 0.0;
        if (x >= 1.0) return 1.0;

        // Newton-Raphson iterations
        let guessT = x;
        let i: usize = 0;
        while (i < 6) {
            const slope = CubicBezierEasing.getSlope(guessT, _.x1, _.x2);
            if (absF64(slope) < 1e-6) break;
            const currentX = CubicBezierEasing.calcBezier(guessT, _.x1, _.x2) - x;
            guessT = clampF64(guessT - currentX / slope, 0.0, 1.0);
            i += 1;
        }

        const err = absF64(CubicBezierEasing.calcBezier(guessT, _.x1, _.x2) - x);
        if (err < 1e-6) return guessT;

        // Fallback to binary subdivision for flat-slope regions
        let lo: f64 = 0.0;
        let hi: f64 = 1.0;
        let mid: f64 = x;
        let iter: usize = 0;
        while (iter < 24) {
            mid = 0.5 * (lo + hi);
            const curX = CubicBezierEasing.calcBezier(mid, _.x1, _.x2);
            if (absF64(curX - x) < 1e-7) break;
            if (curX < x) {
                lo = mid;
            } else {
                hi = mid;
            }
            iter += 1;
        }
        return mid;
    }

    pub fn eval(x: f64): f64 {
        if (_.x1 == _.y1 && _.x2 == _.y2) return clampF64(x, 0.0, 1.0);
        if (x <= 0.0) return 0.0;
        if (x >= 1.0) return 1.0;
        const t = _.getTForX(x);
        return CubicBezierEasing.calcBezier(t, _.y1, _.y2);
    }
}

/// Damped harmonic oscillator spring easing (ported from cytoscape/src/core/animation/spring.mjs).
pub struct SpringEasing {
    pub tension: f64 = 500.0,
    pub friction: f64 = 20.0,
    pub mass: f64 = 1.0,
    pub durationMs: f64 = 1000.0,

    pub static fn init(tension: f64, friction: f64, durationMs: f64): SpringEasing {
        return SpringEasing{
            tension: if (tension > 0.0) tension else 500.0,
            friction: if (friction > 0.0) friction else 20.0,
            mass: 1.0,
            durationMs: if (durationMs > 0.0) durationMs else 1000.0,
        };
    }

    /// Evaluate spring displacement at normalized progress t in [0, 1].
    pub fn eval(tIn: f64): f64 {
        const t = clampF64(tIn, 0.0, 1.0);
        if (t <= 0.0) return 0.0;
        if (t >= 1.0) return 1.0;

        const timeSec = t * (_.durationMs / 1000.0);
        const omega0 = @sqrt(_.tension / _.mass);
        const zeta = _.friction / (2.0 * @sqrt(_.tension * _.mass));

        if (zeta < 1.0) {
            // Under-damped oscillation
            const omegaD = omega0 * @sqrt(1.0 - zeta * zeta);
            const decay = @exp(-zeta * omega0 * timeSec);
            const cosTerm = @cos(omegaD * timeSec);
            const sinTerm = (zeta * omega0 / omegaD) * @sin(omegaD * timeSec);
            return 1.0 - decay * (cosTerm + sinTerm);
        } else if (absF64(zeta - 1.0) < 1e-6) {
            // Critically damped
            const decay = @exp(-omega0 * timeSec);
            return 1.0 - decay * (1.0 + omega0 * timeSec);
        } else {
            // Over-damped
            const s = @sqrt(zeta * zeta - 1.0);
            const r1 = -omega0 * (zeta - s);
            const r2 = -omega0 * (zeta + s);
            const c2 = r1 / (r1 - r2);
            const c1 = 1.0 - c2;
            return 1.0 - (c1 * @exp(r1 * timeSec) + c2 * @exp(r2 * timeSec));
        }
    }
}

pub struct EasingSpec {
    pub kind: EasingKind = EasingKind.Linear,
    pub bezier: CubicBezierEasing = CubicBezierEasing{},
    pub spring: SpringEasing = SpringEasing{},

    pub static fn linear(): EasingSpec {
        return EasingSpec{ kind: EasingKind.Linear };
    }

    pub static fn fromKind(k: EasingKind): EasingSpec {
        return EasingSpec{ kind: k };
    }

    pub static fn cubicBezier(x1: f64, y1: f64, x2: f64, y2: f64): EasingSpec {
        return EasingSpec{
            kind: EasingKind.CubicBezier,
            bezier: CubicBezierEasing.init(x1, y1, x2, y2),
        };
    }

    pub static fn makeSpring(tension: f64, friction: f64, durationMs: f64): EasingSpec {
        return EasingSpec{
            kind: EasingKind.Spring,
            spring: SpringEasing.init(tension, friction, durationMs),
        };
    }

    pub fn eval(tIn: f64): f64 {
        const t = clampF64(tIn, 0.0, 1.0);
        switch (_.kind) {
            EasingKind.Linear => return t,
            EasingKind.Ease => return CubicBezierEasing.init(0.25, 0.1, 0.25, 1.0).eval(t),
            EasingKind.EaseIn => return CubicBezierEasing.init(0.42, 0.0, 1.0, 1.0).eval(t),
            EasingKind.EaseOut => return CubicBezierEasing.init(0.0, 0.0, 0.58, 1.0).eval(t),
            EasingKind.EaseInOut => return CubicBezierEasing.init(0.42, 0.0, 0.58, 1.0).eval(t),
            EasingKind.EaseInSine => return 1.0 - @cos(t * PI * 0.5),
            EasingKind.EaseOutSine => return @sin(t * PI * 0.5),
            EasingKind.EaseInOutSine => return -0.5 * (@cos(PI * t) - 1.0),
            EasingKind.EaseInQuad => return t * t,
            EasingKind.EaseOutQuad => return t * (2.0 - t),
            EasingKind.EaseInOutQuad => return if (t < 0.5) 2.0 * t * t else -1.0 + (4.0 - 2.0 * t) * t,
            EasingKind.EaseInCubic => return t * t * t,
            EasingKind.EaseOutCubic => {
                const u = t - 1.0;
                return u * u * u + 1.0;
            },
            EasingKind.EaseInOutCubic => {
                if (t < 0.5) return 4.0 * t * t * t;
                const u = 2.0 * t - 2.0;
                return 0.5 * u * u * u + 1.0;
            },
            EasingKind.EaseInQuart => return t * t * t * t,
            EasingKind.EaseOutQuart => {
                const u = t - 1.0;
                return 1.0 - u * u * u * u;
            },
            EasingKind.EaseInOutQuart => {
                if (t < 0.5) return 8.0 * t * t * t * t;
                const u = t - 1.0;
                return 1.0 - 8.0 * u * u * u * u;
            },
            EasingKind.EaseInQuint => return t * t * t * t * t,
            EasingKind.EaseOutQuint => {
                const u = t - 1.0;
                return 1.0 + u * u * u * u * u;
            },
            EasingKind.EaseInOutQuint => {
                if (t < 0.5) return 16.0 * t * t * t * t * t;
                const u = t - 1.0;
                return 1.0 + 16.0 * u * u * u * u * u;
            },
            EasingKind.EaseInExpo => return if (t == 0.0) 0.0 else std.math.pow(f64, 2.0, 10.0 * (t - 1.0)),
            EasingKind.EaseOutExpo => return if (t == 1.0) 1.0 else 1.0 - std.math.pow(f64, 2.0, -10.0 * t),
            EasingKind.EaseInOutExpo => {
                if (t == 0.0) return 0.0;
                if (t == 1.0) return 1.0;
                if (t < 0.5) return 0.5 * std.math.pow(f64, 2.0, 20.0 * t - 10.0);
                return 1.0 - 0.5 * std.math.pow(f64, 2.0, -20.0 * t + 10.0);
            },
            EasingKind.EaseInCirc => return 1.0 - @sqrt(clampF64(1.0 - t * t, 0.0, 1.0)),
            EasingKind.EaseOutCirc => {
                const u = t - 1.0;
                return @sqrt(clampF64(1.0 - u * u, 0.0, 1.0));
            },
            EasingKind.EaseInOutCirc => {
                if (t < 0.5) {
                    return 0.5 * (1.0 - @sqrt(clampF64(1.0 - 4.0 * t * t, 0.0, 1.0)));
                }
                const u = 2.0 * t - 2.0;
                return 0.5 * (@sqrt(clampF64(1.0 - u * u, 0.0, 1.0)) + 1.0);
            },
            EasingKind.CubicBezier => return _.bezier.eval(t),
            EasingKind.Spring => return _.spring.eval(t),
        }
    }
}

/// Parse a Cytoscape easing string (e.g. "ease-in-out-cubic", "cubic-bezier(0.25,0.1,0.25,1)", "spring(500,20)").
pub fn parseEasing(allocator: std.mem.Allocator, raw: []const u8): EasingSpec {
    const s = trimAscii(raw);
    if (eqlIgnoreCase(s, "linear")) return EasingSpec.fromKind(EasingKind.Linear);
    if (eqlIgnoreCase(s, "ease")) return EasingSpec.fromKind(EasingKind.Ease);
    if (eqlIgnoreCase(s, "ease-in")) return EasingSpec.fromKind(EasingKind.EaseIn);
    if (eqlIgnoreCase(s, "ease-out")) return EasingSpec.fromKind(EasingKind.EaseOut);
    if (eqlIgnoreCase(s, "ease-in-out")) return EasingSpec.fromKind(EasingKind.EaseInOut);
    if (eqlIgnoreCase(s, "ease-in-sine")) return EasingSpec.fromKind(EasingKind.EaseInSine);
    if (eqlIgnoreCase(s, "ease-out-sine")) return EasingSpec.fromKind(EasingKind.EaseOutSine);
    if (eqlIgnoreCase(s, "ease-in-out-sine")) return EasingSpec.fromKind(EasingKind.EaseInOutSine);
    if (eqlIgnoreCase(s, "ease-in-quad")) return EasingSpec.fromKind(EasingKind.EaseInQuad);
    if (eqlIgnoreCase(s, "ease-out-quad")) return EasingSpec.fromKind(EasingKind.EaseOutQuad);
    if (eqlIgnoreCase(s, "ease-in-out-quad")) return EasingSpec.fromKind(EasingKind.EaseInOutQuad);
    if (eqlIgnoreCase(s, "ease-in-cubic")) return EasingSpec.fromKind(EasingKind.EaseInCubic);
    if (eqlIgnoreCase(s, "ease-out-cubic")) return EasingSpec.fromKind(EasingKind.EaseOutCubic);
    if (eqlIgnoreCase(s, "ease-in-out-cubic")) return EasingSpec.fromKind(EasingKind.EaseInOutCubic);
    if (eqlIgnoreCase(s, "ease-in-quart")) return EasingSpec.fromKind(EasingKind.EaseInQuart);
    if (eqlIgnoreCase(s, "ease-out-quart")) return EasingSpec.fromKind(EasingKind.EaseOutQuart);
    if (eqlIgnoreCase(s, "ease-in-out-quart")) return EasingSpec.fromKind(EasingKind.EaseInOutQuart);
    if (eqlIgnoreCase(s, "ease-in-quint")) return EasingSpec.fromKind(EasingKind.EaseInQuint);
    if (eqlIgnoreCase(s, "ease-out-quint")) return EasingSpec.fromKind(EasingKind.EaseOutQuint);
    if (eqlIgnoreCase(s, "ease-in-out-quint")) return EasingSpec.fromKind(EasingKind.EaseInOutQuint);
    if (eqlIgnoreCase(s, "ease-in-expo")) return EasingSpec.fromKind(EasingKind.EaseInExpo);
    if (eqlIgnoreCase(s, "ease-out-expo")) return EasingSpec.fromKind(EasingKind.EaseOutExpo);
    if (eqlIgnoreCase(s, "ease-in-out-expo")) return EasingSpec.fromKind(EasingKind.EaseInOutExpo);
    if (eqlIgnoreCase(s, "ease-in-circ")) return EasingSpec.fromKind(EasingKind.EaseInCirc);
    if (eqlIgnoreCase(s, "ease-out-circ")) return EasingSpec.fromKind(EasingKind.EaseOutCirc);
    if (eqlIgnoreCase(s, "ease-in-out-circ")) return EasingSpec.fromKind(EasingKind.EaseInOutCirc);

    if (open := std.mem.indexOfScalar(u8, s, '(')) {
        if (s[s.len - 1] == ')') {
            const name = trimAscii(s[0..open]);
            const inner = trimAscii(s[open + 1..s.len - 1]);
            const parts = splitComma(allocator, inner) catch return EasingSpec.linear();
            defer { unsafe { allocator.free(parts); } }
            if (eqlIgnoreCase(name, "cubic-bezier") && parts.len == 4) {
                const x1 = parseFloatLoose(parts[0]) orelse 0.25;
                const y1 = parseFloatLoose(parts[1]) orelse 0.1;
                const x2 = parseFloatLoose(parts[2]) orelse 0.25;
                const y2 = parseFloatLoose(parts[3]) orelse 1.0;
                return EasingSpec.cubicBezier(x1, y1, x2, y2);
            }
            if (eqlIgnoreCase(name, "spring") && parts.len >= 2) {
                const tension = parseFloatLoose(parts[0]) orelse 500.0;
                const friction = parseFloatLoose(parts[1]) orelse 20.0;
                return EasingSpec.makeSpring(tension, friction, 1000.0);
            }
        }
    }
    return EasingSpec.linear();
}

/// Ease a scalar from `startVal` to `endVal` at normalized progress `percent` using `spec`.
pub fn easeScalar(startVal: f64, endVal: f64, percent: f64, spec: EasingSpec): f64 {
    return lerpF64(startVal, endVal, spec.eval(percent));
}

/// Ease a 2D point from `startPt` to `endPt`.
pub fn easePoint(startPt: Point, endPt: Point, percent: f64, spec: EasingSpec): Point {
    const p = spec.eval(percent);
    return Point{
        x: lerpF64(startPt.x, endPt.x, p),
        y: lerpF64(startPt.y, endPt.y, p),
    };
}

/// Ease an RGBA color from `startColor` to `endColor`.
pub fn easeColor(startColor: RgbaColor, endColor: RgbaColor, percent: f64, spec: EasingSpec): RgbaColor {
    return lerpColor(startColor, endColor, spec.eval(percent));
}
