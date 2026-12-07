// packages/emath/src/range.cp — 1D inclusive floating-point range (emath::Rangef)
const std = @import("std");
import { clampF32, lerpF32 } from "./math_ext.cp";

/// Inclusive range of floats, i.e. `min..=max`, more ergonomic than `RangeInclusive<f32>`.
pub struct Rangef {
    pub min: f32 = 0.0,
    pub max: f32 = 0.0,

    /// Infinite range `[-inf, +inf]` containing all values.
    pub const EVERYTHING: Rangef = Rangef{
        .min = -std.math.inf(f32),
        .max = std.math.inf(f32),
    };

    /// Empty inverted range `[+inf, -inf]`, identity element for `unionWith`.
    pub const NOTHING: Rangef = Rangef{
        .min = std.math.inf(f32),
        .max = -std.math.inf(f32),
    };

    /// Invalid range `[NaN, NaN]`.
    pub const NAN: Rangef = Rangef{
        .min = std.math.nan(f32),
        .max = std.math.nan(f32),
    };

    /// Zero-length range `[0.0, 0.0]`.
    pub const ZERO: Rangef = Rangef{ .min = 0.0, .max = 0.0 };

    /// Unit range `[0.0, 1.0]`.
    pub const UNIT: Rangef = Rangef{ .min = 0.0, .max = 1.0 };

    pub static fn init(min_v: f32, max_v: f32): Rangef {
        return Rangef{ .min = min_v, .max = max_v };
    }

    /// Upstream alias matching `Rangef::new(min, max)`.
    pub static fn new(min_v: f32, max_v: f32): Rangef {
        return Rangef{ .min = min_v, .max = max_v };
    }

    /// Construct a bounding range around a slice of floats (`NOTHING` if empty).
    pub static fn fromSlice(vals: []const f32): Rangef {
        let r = Rangef.NOTHING;
        let i: usize = 0;
        while (i < vals.len) {
            r.extendWith(vals[i]);
            i += 1;
        }
        return r;
    }

    /// Single-point range `[x, x]`.
    pub static fn point(x: f32): Rangef {
        return Rangef{ .min = x, .max = x };
    }

    /// Range from `center` and `span`.
    pub static fn fromCenterSpan(center_v: f32, span_v: f32): Rangef {
        const half = 0.5 * span_v;
        return Rangef{ .min = center_v - half, .max = center_v + half };
    }

    pub fn eq(other: Rangef): bool {
        return _.min == other.min and _.max == other.max;
    }

    /// Length of the range (`max - min`). Can be negative if inverted.
    pub fn span(): f32 {
        return _.max - _.min;
    }

    /// Midpoint `0.5 * (min + max)`.
    pub fn center(): f32 {
        return 0.5 * (_.min + _.max);
    }

    /// True if `min <= x && x <= max`.
    pub fn contains(x: f32): bool {
        return _.min <= x and x <= _.max;
    }

    /// True if `self` completely contains `other`.
    pub fn containsRange(other: Rangef): bool {
        return _.min <= other.min and other.max <= _.max;
    }

    /// Clamp `x` to `[min, max]`.
    pub fn clamp(x: f32): f32 {
        return clampF32(x, _.min, _.max);
    }

    /// True if `self` and `other` overlap (`min <= other.max && other.min <= max`).
    pub fn intersects(other: Rangef): bool {
        return _.min <= other.max and other.min <= _.max;
    }

    /// Intersection of two ranges (may be inverted if disjoint).
    pub fn intersection(other: Rangef): Rangef {
        return Rangef{
            .min = if (_.min > other.min) _.min else other.min,
            .max = if (_.max < other.max) _.max else other.max,
        };
    }

    /// Bounding union of two ranges.
    pub fn unionWith(other: Rangef): Rangef {
        return Rangef{
            .min = if (_.min < other.min) _.min else other.min,
            .max = if (_.max > other.max) _.max else other.max,
        };
    }

    /// Extend range in-place to include `x`.
    pub fn extendWith(*_, x: f32) {
        if (x < _.min) _.min = x;
        if (x > _.max) _.max = x;
    }

    /// Expand both ends by `amnt`.
    pub fn expand(amnt: f32): Rangef {
        return Rangef{ .min = _.min - amnt, .max = _.max + amnt };
    }

    /// Shrink both ends by `amnt`.
    pub fn shrink(amnt: f32): Rangef {
        return Rangef{ .min = _.min + amnt, .max = _.max - amnt };
    }

    /// Translate both ends by `delta`.
    pub fn translate(delta: f32): Rangef {
        return Rangef{ .min = _.min + delta, .max = _.max + delta };
    }

    /// Flip `[min, max]` to `[max, min]`.
    pub fn flip(): Rangef {
        return Rangef{ .min = _.max, .max = _.min };
    }

    /// Ensure `min <= max` by swapping if inverted.
    pub fn asPositive(): Rangef {
        if (_.min <= _.max) return _;
        return _.flip();
    }

    /// True if `min > max`.
    pub fn isInverted(): bool {
        return _.min > _.max;
    }

    /// True if both endpoints are finite.
    pub fn isFinite(): bool {
        return std.math.isFinite(_.min) and std.math.isFinite(_.max);
    }

    /// True if either endpoint is NaN.
    pub fn anyNan(): bool {
        return std.math.isNan(_.min) or std.math.isNan(_.max);
    }

    /// Linearly interpolate within `[min, max]` by `t`.
    pub fn lerp(t: f32): f32 {
        return lerpF32(_.min, _.max, t);
    }

    /// Distance from `x` to this range (0 if contained).
    pub fn distanceTo(x: f32): f32 {
        if (x < _.min) return _.min - x;
        if (x > _.max) return x - _.max;
        return 0.0;
    }

    /// Upstream alias for `flip()`.
    pub fn flipped(): Rangef {
        return _.flip();
    }

    /// Upstream alias for `unionWith()`.
    pub fn unionRange(other: Rangef): Rangef {
        return _.unionWith(other);
    }

    /// Extend this range in-place to enclose `other`.
    pub fn extendWithRange(*_, other: Rangef) {
        if (other.min < _.min) _.min = other.min;
        if (other.max > _.max) _.max = other.max;
    }

    /// Normalized position of `x` within `[min, max]`, or `null` if `min == max`.
    pub fn inverseLerp(x: f32): f32? {
        const s = _.span();
        if (s == 0.0) return null;
        return (x - _.min) / s;
    }

    /// Remap `x` from this range into `to_range`.
    pub fn remap(x: f32, to_range: Rangef): f32 {
        const t = _.inverseLerp(x) orelse 0.5;
        return to_range.lerp(t);
    }

    /// Remap `x` clamped to this range into `to_range`.
    pub fn remapClamp(x: f32, to_range: Rangef): f32 {
        return _.remap(_.clamp(x), to_range);
    }

    /// Scale this range around its center by `factor`.
    pub fn scaleFromCenter(factor: f32): Rangef {
        return Rangef.fromCenterSpan(_.center(), _.span() * factor);
    }

    /// Split into two sub-ranges at `x` (clamped inside `[min, max]`).
    pub fn splitAt(x: f32): [2]Rangef {
        const sx = _.clamp(x);
        return [
            Rangef{ .min = _.min, .max = sx },
            Rangef{ .min = sx, .max = _.max },
        ];
    }

    /// Split into two sub-ranges at normalized fraction `frac`.
    pub fn splitAtFraction(frac: f32): [2]Rangef {
        return _.splitAt(_.lerp(frac));
    }

    /// True if `min <= max`.
    pub fn isPositive(): bool {
        return _.min <= _.max;
    }

    /// True if `min == max`.
    pub fn isEmpty(): bool {
        return _.min >= _.max;
    }

    /// Approximate equality within `eps`.
    pub fn approxEq(other: Rangef, eps: f32): bool {
        return @abs(_.min - other.min) <= eps and @abs(_.max - other.max) <= eps;
    }

    /// Round both endpoints.
    pub fn round(): Rangef {
        return Rangef{ .min = @round(_.min), .max = @round(_.max) };
    }

    /// Floor both endpoints.
    pub fn floor(): Rangef {
        return Rangef{ .min = @floor(_.min), .max = @floor(_.max) };
    }

    /// Ceil both endpoints.
    pub fn ceil(): Rangef {
        return Rangef{ .min = @ceil(_.min), .max = @ceil(_.max) };
    }

    /// Format `[min..=max]` into `buf`.
    pub fn format(buf: []u8): []const u8 {
        return std.fmt.bufPrint(buf, "{d:.2}..={d:.2}", .{ _.min, _.max }) catch "";
    }
}

/// Shorthand constructor matching `emath::Rangef::new(min, max)`.
pub fn rangef(min_v: f32, max_v: f32): Rangef {
    return Rangef.init(min_v, max_v);
}
