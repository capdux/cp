// packages/kasuari/src/strength.cp
// Constraint strength weights and arithmetic matching crates.io/kasuari@0.4.13.

const std = @import("std");

/// Clamp `v` into `[lo, hi]`.
fn clampF64(v: f64, lo: f64, hi: f64): f64 {
    if (v < lo) return lo;
    if (v > hi) return hi;
    return v;
}

/// Constraint precedence weight in `[0.0, 1_001_001_000.0]` (`kasuari::Strength`).
///
/// The solver enforces all `REQUIRED` constraints strictly and minimizes weighted violations
/// of non-required constraints in descending strength order (`STRONG` > `MEDIUM` > `WEAK`).
pub struct Strength {
    val: f64,

    /// The required strength for a constraint (strongest possible; cannot be violated).
    pub const REQUIRED: Strength = Strength{ .val = 1001001000.0 };

    /// Strong constraint strength (weaker than `REQUIRED`, stronger than `MEDIUM`).
    pub const STRONG: Strength = Strength{ .val = 1000000.0 };

    /// Medium constraint strength (weaker than `STRONG`, stronger than `WEAK`).
    pub const MEDIUM: Strength = Strength{ .val = 1000.0 };

    /// Weak constraint strength (weaker than `MEDIUM`, stronger than `ZERO`).
    pub const WEAK: Strength = Strength{ .val = 1.0 };

    /// Zero strength (weakest possible).
    pub const ZERO: Strength = Strength{ .val = 0.0 };

    /// Create a new `Strength` clipped to `[0.0, REQUIRED]`.
    pub static fn init(v: f64): Strength {
        return Strength{ .val = clampF64(v, 0.0, Strength.REQUIRED.val) };
    }

    /// Create a strength as a weighted linear combination of `STRONG`, `MEDIUM`, and `WEAK`
    /// (`Strength::create`).
    pub static fn create(strong: f64, medium: f64, weak: f64, multiplier: f64): Strength {
        const s = clampF64(strong * multiplier, 0.0, 1000.0) * Strength.STRONG.val;
        const m = clampF64(medium * multiplier, 0.0, 1000.0) * Strength.MEDIUM.val;
        const w = clampF64(weak * multiplier, 0.0, 1000.0) * Strength.WEAK.val;
        return Strength.init(s + m + w);
    }

    /// Return the underlying floating-point strength value (`Strength::value`).
    pub fn value(): f64 {
        return _.val;
    }

    /// Return true if this strength equals `Strength.REQUIRED`.
    pub fn isRequired(): bool {
        return _.val >= Strength.REQUIRED.val;
    }

    /// Add two strengths, clipping to `[0.0, REQUIRED]`.
    pub fn add(rhs: Strength): Strength {
        return Strength.init(_.val + rhs.val);
    }

    /// Subtract `rhs` from this strength, clipping to `[0.0, REQUIRED]`.
    pub fn sub(rhs: Strength): Strength {
        return Strength.init(_.val - rhs.val);
    }

    /// Multiply by an `f64` scalar, clipping to `[0.0, REQUIRED]`.
    pub fn mulF64(rhs: f64): Strength {
        return Strength.init(_.val * rhs);
    }

    /// Multiply by an `f32` scalar, clipping to `[0.0, REQUIRED]`.
    pub fn mulF32(rhs: f32): Strength {
        return Strength.init(_.val * @as(f64, rhs));
    }

    /// Divide by an `f64` scalar, clipping to `[0.0, REQUIRED]`.
    pub fn divF64(rhs: f64): Strength {
        return Strength.init(_.val / rhs);
    }

    /// Divide by an `f32` scalar, clipping to `[0.0, REQUIRED]`.
    pub fn divF32(rhs: f32): Strength {
        return Strength.init(_.val / @as(f64, rhs));
    }

    /// Compare two strengths for exact equality.
    pub fn eql(other: Strength): bool {
        return _.val == other.val;
    }

    /// Ordering comparison between two strengths.
    pub fn cmp(other: Strength): std.math.Order {
        if (_.val < other.val) return .lt;
        if (_.val > other.val) return .gt;
        return .eq;
    }

    pub fn lt(other: Strength): bool {
        return _.val < other.val;
    }

    pub fn le(other: Strength): bool {
        return _.val <= other.val;
    }

    pub fn gt(other: Strength): bool {
        return _.val > other.val;
    }

    pub fn ge(other: Strength): bool {
        return _.val >= other.val;
    }

    /// Return the stronger of two strengths.
    pub fn max(other: Strength): Strength {
        return if (_.val >= other.val) _ else other;
    }

    /// Return the weaker of two strengths.
    pub fn min(other: Strength): Strength {
        return if (_.val <= other.val) _ else other;
    }
}

/// Convenience constant aliases matching upstream `kasuari::strength::*`.
pub const REQUIRED: Strength = Strength.REQUIRED;
pub const STRONG: Strength = Strength.STRONG;
pub const MEDIUM: Strength = Strength.MEDIUM;
pub const WEAK: Strength = Strength.WEAK;
pub const ZERO: Strength = Strength.ZERO;
