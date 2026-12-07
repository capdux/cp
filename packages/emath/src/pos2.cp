// packages/emath/src/pos2.cp — 2D position on screen (emath::Pos2)
const std = @import("std");
import { lerpF32, clampF32 } from "./math_ext.cp";
import { Vec2 } from "./vec2.cp";

/// A position on screen, in logical points.
/// Normally given in points (logical pixels).
pub struct Pos2 {
    /// How far to the right.
    pub x: f32 = 0.0,
    /// How far down.
    pub y: f32 = 0.0,

    pub const ZERO: Pos2 = Pos2{ .x = 0.0, .y = 0.0 };
    pub const NAN: Pos2 = Pos2{ .x = std.math.nan(f32), .y = std.math.nan(f32) };
    pub const INFINITY: Pos2 = Pos2{ .x = std.math.inf(f32), .y = std.math.inf(f32) };
    pub const NEG_INFINITY: Pos2 = Pos2{ .x = -std.math.inf(f32), .y = -std.math.inf(f32) };

    pub static fn init(xv: f32, yv: f32): Pos2 {
        return Pos2{ .x = xv, .y = yv };
    }

    /// Upstream alias matching `Pos2::new(x, y)`.
    pub static fn new(xv: f32, yv: f32): Pos2 {
        return Pos2{ .x = xv, .y = yv };
    }

    /// Convert a `Vec2` displacement from origin into a `Pos2`.
    pub static fn fromVec2(v: Vec2): Pos2 {
        return Pos2{ .x = v.x, .y = v.y };
    }

    pub static fn fromArray(arr: [2]f32): Pos2 {
        return Pos2{ .x = arr[0], .y = arr[1] };
    }

    pub fn toArray(): [2]f32 {
        return [_.x, _.y];
    }

    /// The vector from the origin `(0, 0)` to this position.
    pub fn toVec2(): Vec2 {
        return Vec2{ .x = _.x, .y = _.y };
    }

    pub fn eq(other: Pos2): bool {
        return _.x == other.x and _.y == other.y;
    }

    /// Translate position by vector `v`.
    pub fn addVec(v: Vec2): Pos2 {
        return Pos2{ .x = _.x + v.x, .y = _.y + v.y };
    }

    /// Translate position by `-v`.
    pub fn subVec(v: Vec2): Pos2 {
        return Pos2{ .x = _.x - v.x, .y = _.y - v.y };
    }

    /// Displacement vector from `other` to `self` (`self - other`).
    pub fn subPos(other: Pos2): Vec2 {
        return Vec2{ .x = _.x - other.x, .y = _.y - other.y };
    }

    pub fn addVecAssign(*_, v: Vec2) {
        _.x += v.x;
        _.y += v.y;
    }

    pub fn subVecAssign(*_, v: Vec2) {
        _.x -= v.x;
        _.y -= v.y;
    }

    /// Euclidean distance between two positions.
    pub fn distance(other: Pos2): f32 {
        return _.subPos(other).length();
    }

    /// Squared Euclidean distance between two positions.
    pub fn distanceSq(other: Pos2): f32 {
        return _.subPos(other).lengthSq();
    }

    /// Component-wise floor.
    pub fn floor(): Pos2 {
        return Pos2{ .x = @floor(_.x), .y = @floor(_.y) };
    }

    /// Component-wise round.
    pub fn round(): Pos2 {
        return Pos2{ .x = @round(_.x), .y = @round(_.y) };
    }

    /// Component-wise ceil.
    pub fn ceil(): Pos2 {
        return Pos2{ .x = @ceil(_.x), .y = @ceil(_.y) };
    }

    /// True if both coordinates are finite.
    pub fn isFinite(): bool {
        return std.math.isFinite(_.x) and std.math.isFinite(_.y);
    }

    /// True if either coordinate is NaN.
    pub fn anyNan(): bool {
        return std.math.isNan(_.x) or std.math.isNan(_.y);
    }

    /// Component-wise minimum.
    pub fn min(other: Pos2): Pos2 {
        return Pos2{
            .x = if (_.x < other.x) _.x else other.x,
            .y = if (_.y < other.y) _.y else other.y,
        };
    }

    /// Component-wise maximum.
    pub fn max(other: Pos2): Pos2 {
        return Pos2{
            .x = if (_.x > other.x) _.x else other.x,
            .y = if (_.y > other.y) _.y else other.y,
        };
    }

    /// Clamp position within `[lo, hi]`.
    pub fn clamp(lo: Pos2, hi: Pos2): Pos2 {
        return Pos2{
            .x = clampF32(_.x, lo.x, hi.x),
            .y = clampF32(_.y, lo.y, hi.y),
        };
    }

    /// Linearly interpolate between `self` and `other`.
    pub fn lerp(other: Pos2, t: f32): Pos2 {
        return Pos2{
            .x = lerpF32(_.x, other.x, t),
            .y = lerpF32(_.y, other.y, t),
        };
    }

    /// Midpoint between `self` and `other`.
    pub fn midpoint(other: Pos2): Pos2 {
        return Pos2{
            .x = 0.5 * (_.x + other.x),
            .y = 0.5 * (_.y + other.y),
        };
    }

    /// Axis indexing (`0 => x`, `1 => y`).
    pub fn at(axis: usize): f32 {
        return if (axis == 0) _.x else _.y;
    }

    /// Mutable axis assignment.
    pub fn setAt(*_, axis: usize, val: f32) {
        if (axis == 0) {
            _.x = val;
        } else {
            _.y = val;
        }
    }

    /// Component-wise `at_least` (maximum with `min_p`).
    pub fn atLeast(min_p: Pos2): Pos2 {
        return _.max(min_p);
    }

    /// Component-wise `at_most` (minimum with `max_p`).
    pub fn atMost(max_p: Pos2): Pos2 {
        return _.min(max_p);
    }

    /// Swap `x` and `y` coordinates.
    pub fn yx(): Pos2 {
        return Pos2{ .x = _.y, .y = _.x };
    }

    /// Scale coordinates from the origin by `s`.
    pub fn scaleFromOrigin(s: f32): Pos2 {
        return Pos2{ .x = _.x * s, .y = _.y * s };
    }

    /// Divide coordinates from the origin by `s`.
    pub fn divFromOrigin(s: f32): Pos2 {
        return Pos2{ .x = _.x / s, .y = _.y / s };
    }

    /// Component-wise absolute coordinates.
    pub fn abs(): Pos2 {
        return Pos2{ .x = @abs(_.x), .y = @abs(_.y) };
    }

    /// True if both coordinates are zero.
    pub fn isZero(): bool {
        return _.x == 0.0 and _.y == 0.0;
    }

    /// Approximate equality within `eps`.
    pub fn approxEq(other: Pos2, eps: f32): bool {
        return @abs(_.x - other.x) <= eps and @abs(_.y - other.y) <= eps;
    }

    /// Manhattan (L1) distance to `other`.
    pub fn manhattanDistance(other: Pos2): f32 {
        return @abs(_.x - other.x) + @abs(_.y - other.y);
    }

    /// Chebyshev (L-infinity) distance to `other`.
    pub fn chebyshevDistance(other: Pos2): f32 {
        const dx = @abs(_.x - other.x);
        const dy = @abs(_.y - other.y);
        return if (dx > dy) dx else dy;
    }

    /// Project this point onto the line segment `[a, b]`, returning the closest point on the segment.
    pub fn projectOntoSegment(a: Pos2, b: Pos2): Pos2 {
        const ab = b.subPos(a);
        const len_sq = ab.lengthSq();
        if (len_sq <= 0.0) return a;
        const ap = _.subPos(a);
        const t = clampF32(ap.dot(ab) / len_sq, 0.0, 1.0);
        return a.addVec(ab.scale(t));
    }

    /// Shortest distance from this point to line segment `[a, b]`.
    pub fn distanceToSegment(a: Pos2, b: Pos2): f32 {
        return _.distance(_.projectOntoSegment(a, b));
    }

    /// Move toward `target` by at most `max_delta` distance.
    pub fn moveTowards(target: Pos2, max_delta: f32): Pos2 {
        const delta = target.subPos(_);
        const dist = delta.length();
        if (dist <= max_delta or dist <= 0.0) return target;
        return _.addVec(delta.scale(max_delta / dist));
    }

    /// Format `[x y]` into `buf`, returning the written slice.
    pub fn format(buf: []u8): []const u8 {
        return std.fmt.bufPrint(buf, "[{d:.2} {d:.2}]", .{ _.x, _.y }) catch "";
    }
}

/// Shorthand constructor matching `emath::pos2(x, y)`.
pub fn pos2(x: f32, y: f32): Pos2 {
    return Pos2{ .x = x, .y = y };
}

/// Convert a `Vec2` to `Pos2` (matching `Vec2::to_pos2`).
pub fn vec2ToPos2(v: Vec2): Pos2 {
    return Pos2{ .x = v.x, .y = v.y };
}
