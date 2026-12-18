// packages/emath/src/easing.cp — Animation easing curves & Easing enum (emath::easing)
const std = @import("std");
import { clampF32 } from "./math_ext.cp";

const PI: f32 = std.math.pi;
const FRAC_PI_2: f32 = std.math.pi * 0.5;

/// Standard animation easing curves mirroring `emath::easing::Easing`.
pub enum Easing {
    Linear,
    QuadraticIn,
    QuadraticOut,
    QuadraticInOut,
    CubicIn,
    CubicOut,
    CubicInOut,
    SinIn,
    SinOut,
    SinInOut,
    CircularIn,
    CircularOut,
    CircularInOut,
    ExponentialIn,
    ExponentialOut,
    ExponentialInOut,
    BackIn,
    BackOut,
    BackInOut,
    BounceIn,
    BounceOut,
    BounceInOut,

    /// Evaluate the easing curve at `t` (clamped to `[0, 1]`).
    pub fn eval(t: f32): f32 {
        return switch (_) {
            .Linear => linear(t),
            .QuadraticIn => quadraticIn(t),
            .QuadraticOut => quadraticOut(t),
            .QuadraticInOut => quadraticInOut(t),
            .CubicIn => cubicIn(t),
            .CubicOut => cubicOut(t),
            .CubicInOut => cubicInOut(t),
            .SinIn => sinIn(t),
            .SinOut => sinOut(t),
            .SinInOut => sinInOut(t),
            .CircularIn => circularIn(t),
            .CircularOut => circularOut(t),
            .CircularInOut => circularInOut(t),
            .ExponentialIn => exponentialIn(t),
            .ExponentialOut => exponentialOut(t),
            .ExponentialInOut => exponentialInOut(t),
            .BackIn => backIn(t),
            .BackOut => backOut(t),
            .BackInOut => backInOut(t),
            .BounceIn => bounceIn(t),
            .BounceOut => bounceOut(t),
            .BounceInOut => bounceInOut(t),
        };
    }

    /// Return the human-readable name of the easing curve.
    pub fn name(): []const u8 {
        return switch (_) {
            .Linear => "Linear",
            .QuadraticIn => "QuadraticIn",
            .QuadraticOut => "QuadraticOut",
            .QuadraticInOut => "QuadraticInOut",
            .CubicIn => "CubicIn",
            .CubicOut => "CubicOut",
            .CubicInOut => "CubicInOut",
            .SinIn => "SinIn",
            .SinOut => "SinOut",
            .SinInOut => "SinInOut",
            .CircularIn => "CircularIn",
            .CircularOut => "CircularOut",
            .CircularInOut => "CircularInOut",
            .ExponentialIn => "ExponentialIn",
            .ExponentialOut => "ExponentialOut",
            .ExponentialInOut => "ExponentialInOut",
            .BackIn => "BackIn",
            .BackOut => "BackOut",
            .BackInOut => "BackInOut",
            .BounceIn => "BounceIn",
            .BounceOut => "BounceOut",
            .BounceInOut => "BounceInOut",
        };
    }

    /// All 22 built-in easing curves (`Easing::ALL`).
    pub const ALL: [22]Easing = [22]Easing{
        Easing.Linear,
        Easing.QuadraticIn,
        Easing.QuadraticOut,
        Easing.QuadraticInOut,
        Easing.CubicIn,
        Easing.CubicOut,
        Easing.CubicInOut,
        Easing.SinIn,
        Easing.SinOut,
        Easing.SinInOut,
        Easing.CircularIn,
        Easing.CircularOut,
        Easing.CircularInOut,
        Easing.ExponentialIn,
        Easing.ExponentialOut,
        Easing.ExponentialInOut,
        Easing.BackIn,
        Easing.BackOut,
        Easing.BackInOut,
        Easing.BounceIn,
        Easing.BounceOut,
        Easing.BounceInOut,
    };

    /// Upstream alias for `eval(t)` (`Easing::apply`).
    pub fn apply(t: f32): f32 {
        return _.eval(t);
    }

    /// Interpolate between `a` and `b` using this easing curve at progress `t`.
    pub fn lerp(a: f32, b: f32, t: f32): f32 {
        const e = _.eval(t);
        return a + (b - a) * e;
    }

    /// Interpolate between `f64` values `a` and `b` using this easing curve at progress `t`.
    pub fn lerpF64(a: f64, b: f64, t: f32): f64 {
        const e: f64 = @floatCast(_.eval(t));
        return a + (b - a) * e;
    }

    /// Sample `out.len` evenly-spaced points across `[0.0, 1.0]` into `out`.
    pub fn sample(out: []f32) {
        if (out.len == 0) return;
        if (out.len == 1) {
            out[0] = _.eval(0.0);
            return;
        }
        const denom: f32 = @floatFromInt(out.len - 1);
        let i: usize = 0;
        while (i < out.len) {
            const t = @as(f32, @floatFromInt(i)) / denom;
            out[i] = _.eval(t);
            i += 1;
        }
    }

    /// Numerical derivative approximation at `t` using central differences.
    pub fn derivative(t: f32): f32 {
        const eps: f32 = 1e-4;
        const t0 = clampF32(t - eps, 0.0, 1.0);
        const t1 = clampF32(t + eps, 0.0, 1.0);
        const dt = t1 - t0;
        if (dt <= 0.0) return 0.0;
        return (_.eval(t1) - _.eval(t0)) / dt;
    }

    /// True if this is an ease-in curve.
    pub fn isIn(): bool {
        return switch (_) {
            .QuadraticIn, .CubicIn, .SinIn, .CircularIn, .ExponentialIn, .BackIn, .BounceIn => true,
            else => false,
        };
    }

    /// True if this is an ease-out curve.
    pub fn isOut(): bool {
        return switch (_) {
            .QuadraticOut, .CubicOut, .SinOut, .CircularOut, .ExponentialOut, .BackOut, .BounceOut => true,
            else => false,
        };
    }

    /// True if this is an ease-in-out curve.
    pub fn isInOut(): bool {
        return switch (_) {
            .QuadraticInOut, .CubicInOut, .SinInOut, .CircularInOut, .ExponentialInOut, .BackInOut, .BounceInOut => true,
            else => false,
        };
    }

    /// Parse an easing curve by its canonical name, returning `null` if unknown.
    pub static fn fromName(s: []const u8): Easing? {
        const all = Easing.ALL;
        let i: usize = 0;
        while (i < all.len) {
            const e = all[i];
            if (std.mem.eql(u8, e.name(), s)) return e;
            i += 1;
        }
        return null;
    }
}

pub fn linear(t: f32): f32 {
    return clampF32(t, 0.0, 1.0);
}

pub fn quadraticIn(t_in: f32): f32 {
    const t = clampF32(t_in, 0.0, 1.0);
    return t * t;
}

pub fn quadraticOut(t_in: f32): f32 {
    const t = clampF32(t_in, 0.0, 1.0);
    return 1.0 - (1.0 - t) * (1.0 - t);
}

pub fn quadraticInOut(t_in: f32): f32 {
    const t = clampF32(t_in, 0.0, 1.0);
    if (t < 0.5) {
        return 2.0 * t * t;
    }
    const u = -2.0 * t + 2.0;
    return 1.0 - (u * u) * 0.5;
}

pub fn cubicIn(t_in: f32): f32 {
    const t = clampF32(t_in, 0.0, 1.0);
    return t * t * t;
}

pub fn cubicOut(t_in: f32): f32 {
    const t = clampF32(t_in, 0.0, 1.0);
    const u = 1.0 - t;
    return 1.0 - u * u * u;
}

pub fn cubicInOut(t_in: f32): f32 {
    const t = clampF32(t_in, 0.0, 1.0);
    if (t < 0.5) {
        return 4.0 * t * t * t;
    }
    const u = -2.0 * t + 2.0;
    return 1.0 - (u * u * u) * 0.5;
}

pub fn sinIn(t_in: f32): f32 {
    const t = clampF32(t_in, 0.0, 1.0);
    return 1.0 - @cos(t * FRAC_PI_2);
}

pub fn sinOut(t_in: f32): f32 {
    const t = clampF32(t_in, 0.0, 1.0);
    return @sin(t * FRAC_PI_2);
}

pub fn sinInOut(t_in: f32): f32 {
    const t = clampF32(t_in, 0.0, 1.0);
    return -(@cos(PI * t) - 1.0) * 0.5;
}

pub fn circularIn(t_in: f32): f32 {
    const t = clampF32(t_in, 0.0, 1.0);
    return 1.0 - @sqrt(1.0 - t * t);
}

pub fn circularOut(t_in: f32): f32 {
    const t = clampF32(t_in, 0.0, 1.0);
    const u = t - 1.0;
    return @sqrt(1.0 - u * u);
}

pub fn circularInOut(t_in: f32): f32 {
    const t = clampF32(t_in, 0.0, 1.0);
    if (t < 0.5) {
        const u = 2.0 * t;
        return (1.0 - @sqrt(1.0 - u * u)) * 0.5;
    }
    const u = -2.0 * t + 2.0;
    return (@sqrt(1.0 - u * u) + 1.0) * 0.5;
}

pub fn exponentialIn(t_in: f32): f32 {
    const t = clampF32(t_in, 0.0, 1.0);
    if (t <= 0.0) return 0.0;
    return std.math.pow(f32, 2.0, 10.0 * t - 10.0);
}

pub fn exponentialOut(t_in: f32): f32 {
    const t = clampF32(t_in, 0.0, 1.0);
    if (t >= 1.0) return 1.0;
    return 1.0 - std.math.pow(f32, 2.0, -10.0 * t);
}

pub fn exponentialInOut(t_in: f32): f32 {
    const t = clampF32(t_in, 0.0, 1.0);
    if (t <= 0.0) return 0.0;
    if (t >= 1.0) return 1.0;
    if (t < 0.5) {
        return std.math.pow(f32, 2.0, 20.0 * t - 10.0) * 0.5;
    }
    return (2.0 - std.math.pow(f32, 2.0, -20.0 * t + 10.0)) * 0.5;
}

pub fn backIn(t_in: f32): f32 {
    const t = clampF32(t_in, 0.0, 1.0);
    const c1: f32 = 1.70158;
    const c3: f32 = c1 + 1.0;
    return c3 * t * t * t - c1 * t * t;
}

pub fn backOut(t_in: f32): f32 {
    const t = clampF32(t_in, 0.0, 1.0);
    const c1: f32 = 1.70158;
    const c3: f32 = c1 + 1.0;
    const u = t - 1.0;
    return 1.0 + c3 * u * u * u + c1 * u * u;
}

pub fn backInOut(t_in: f32): f32 {
    const t = clampF32(t_in, 0.0, 1.0);
    const c1: f32 = 1.70158;
    const c2: f32 = c1 * 1.525;
    if (t < 0.5) {
        const u = 2.0 * t;
        return (u * u * ((c2 + 1.0) * u - c2)) * 0.5;
    }
    const u = 2.0 * t - 2.0;
    return (u * u * ((c2 + 1.0) * u + c2) + 2.0) * 0.5;
}

pub fn bounceOut(t_in: f32): f32 {
    let t = clampF32(t_in, 0.0, 1.0);
    const n1: f32 = 7.5625;
    const d1: f32 = 2.75;
    if (t < 1.0 / d1) {
        return n1 * t * t;
    } else if (t < 2.0 / d1) {
        t -= 1.5 / d1;
        return n1 * t * t + 0.75;
    } else if (t < 2.5 / d1) {
        t -= 2.25 / d1;
        return n1 * t * t + 0.9375;
    } else {
        t -= 2.625 / d1;
        return n1 * t * t + 0.984375;
    }
}

pub fn bounceIn(t_in: f32): f32 {
    const t = clampF32(t_in, 0.0, 1.0);
    return 1.0 - bounceOut(1.0 - t);
}

pub fn bounceInOut(t_in: f32): f32 {
    const t = clampF32(t_in, 0.0, 1.0);
    if (t < 0.5) {
        return (1.0 - bounceOut(1.0 - 2.0 * t)) * 0.5;
    }
    return (1.0 + bounceOut(2.0 * t - 1.0)) * 0.5;
}
