// packages/emath/src/vec2.cp — 2D vector representing a change in position or size (emath::Vec2)
const std = @import("std");
import { lerpF32, clampF32 } from "./math_ext.cp";
import { Vec2b } from "./vec2b.cp";

/// A vector has a direction and length. A `Vec2` is often used to represent a size.
pub struct Vec2 {
    /// Rightwards. Width.
    pub x: f32 = 0.0,
    /// Downwards. Height.
    pub y: f32 = 0.0,

    pub const ZERO: Vec2 = Vec2{ .x = 0.0, .y = 0.0 };
    pub const ONE: Vec2 = Vec2{ .x = 1.0, .y = 1.0 };
    pub const X: Vec2 = Vec2{ .x = 1.0, .y = 0.0 };
    pub const Y: Vec2 = Vec2{ .x = 0.0, .y = 1.0 };
    pub const RIGHT: Vec2 = Vec2{ .x = 1.0, .y = 0.0 };
    pub const LEFT: Vec2 = Vec2{ .x = -1.0, .y = 0.0 };
    pub const UP: Vec2 = Vec2{ .x = 0.0, .y = -1.0 };
    pub const DOWN: Vec2 = Vec2{ .x = 0.0, .y = 1.0 };
    pub const INFINITY: Vec2 = Vec2{ .x = std.math.inf(f32), .y = std.math.inf(f32) };
    pub const NEG_INFINITY: Vec2 = Vec2{ .x = -std.math.inf(f32), .y = -std.math.inf(f32) };
    pub const NAN: Vec2 = Vec2{ .x = std.math.nan(f32), .y = std.math.nan(f32) };

    pub static fn init(xv: f32, yv: f32): Vec2 {
        return Vec2{ .x = xv, .y = yv };
    }

    /// Upstream alias matching `Vec2::new(x, y)`.
    pub static fn new(xv: f32, yv: f32): Vec2 {
        return Vec2{ .x = xv, .y = yv };
    }

    pub static fn splat(v: f32): Vec2 {
        return Vec2{ .x = v, .y = v };
    }

    pub static fn fromArray(arr: [2]f32): Vec2 {
        return Vec2{ .x = arr[0], .y = arr[1] };
    }

    /// Create a unit vector at `angle_rad` radians (0 = +X, PI/2 = +Y).
    pub static fn angled(angle_rad: f32): Vec2 {
        return Vec2{ .x = @cos(angle_rad), .y = @sin(angle_rad) };
    }

    pub fn toArray(): [2]f32 {
        return [_.x, _.y];
    }

    pub fn eq(other: Vec2): bool {
        return _.x == other.x and _.y == other.y;
    }

    pub fn add(rhs: Vec2): Vec2 {
        return Vec2{ .x = _.x + rhs.x, .y = _.y + rhs.y };
    }

    pub fn sub(rhs: Vec2): Vec2 {
        return Vec2{ .x = _.x - rhs.x, .y = _.y - rhs.y };
    }

    pub fn neg(): Vec2 {
        return Vec2{ .x = -_.x, .y = -_.y };
    }

    pub fn mul(rhs: Vec2): Vec2 {
        return Vec2{ .x = _.x * rhs.x, .y = _.y * rhs.y };
    }

    pub fn div(rhs: Vec2): Vec2 {
        return Vec2{ .x = _.x / rhs.x, .y = _.y / rhs.y };
    }

    pub fn scale(s: f32): Vec2 {
        return Vec2{ .x = _.x * s, .y = _.y * s };
    }

    pub fn divScalar(s: f32): Vec2 {
        return Vec2{ .x = _.x / s, .y = _.y / s };
    }

    pub fn addAssign(*_, rhs: Vec2) {
        _.x += rhs.x;
        _.y += rhs.y;
    }

    pub fn subAssign(*_, rhs: Vec2) {
        _.x -= rhs.x;
        _.y -= rhs.y;
    }

    pub fn scaleAssign(*_, s: f32) {
        _.x *= s;
        _.y *= s;
    }

    /// Length of the vector (`hypot(x, y)`).
    pub fn length(): f32 {
        return std.math.hypot(_.x, _.y);
    }

    /// Squared length (`x*x + y*y`).
    pub fn lengthSq(): f32 {
        return _.x * _.x + _.y * _.y;
    }

    /// Safe normalization; returns `Vec2.ZERO` if length <= 0.
    pub fn normalized(): Vec2 {
        const len = _.length();
        if (len <= 0.0) return Vec2.ZERO;
        return _.divScalar(len);
    }

    /// Normalize in place and return previous length.
    pub fn normalize(*_): f32 {
        const len = _.length();
        if (len <= 0.0) {
            _.x = 0.0;
            _.y = 0.0;
            return 0.0;
        }
        _.x /= len;
        _.y /= len;
        return len;
    }

    /// Rotate 90 degrees clockwise (in Y-down GUI coordinates: `(x, y) -> (-y, x)`).
    pub fn rot90(): Vec2 {
        return Vec2{ .x = -_.y, .y = _.x };
    }

    /// Angle in radians in `[-PI, PI]` via `atan2(y, x)`.
    pub fn angle(): f32 {
        return std.math.atan2(_.y, _.x);
    }

    /// Dot product (`x * other.x + y * other.y`).
    pub fn dot(other: Vec2): f32 {
        return _.x * other.x + _.y * other.y;
    }

    /// 2D cross product (scalar determinant `x * other.y - y * other.x`).
    pub fn cross(other: Vec2): f32 {
        return _.x * other.y - _.y * other.x;
    }

    /// Component-wise minimum.
    pub fn min(other: Vec2): Vec2 {
        return Vec2{
            .x = if (_.x < other.x) _.x else other.x,
            .y = if (_.y < other.y) _.y else other.y,
        };
    }

    /// Component-wise maximum.
    pub fn max(other: Vec2): Vec2 {
        return Vec2{
            .x = if (_.x > other.x) _.x else other.x,
            .y = if (_.y > other.y) _.y else other.y,
        };
    }

    /// Minimum of `x` and `y`.
    pub fn minElem(): f32 {
        return if (_.x < _.y) _.x else _.y;
    }

    /// Maximum of `x` and `y`.
    pub fn maxElem(): f32 {
        return if (_.x > _.y) _.x else _.y;
    }

    /// Clamp each component to `[lo, hi]`.
    pub fn clamp(lo: Vec2, hi: Vec2): Vec2 {
        return Vec2{
            .x = clampF32(_.x, lo.x, hi.x),
            .y = clampF32(_.y, lo.y, hi.y),
        };
    }

    /// Component-wise `at_least`.
    pub fn atLeast(min_v: Vec2): Vec2 {
        return _.max(min_v);
    }

    /// Component-wise `at_most`.
    pub fn atMost(max_v: Vec2): Vec2 {
        return _.min(max_v);
    }

    /// Component-wise absolute value.
    pub fn abs(): Vec2 {
        return Vec2{ .x = @abs(_.x), .y = @abs(_.y) };
    }

    /// Component-wise floor.
    pub fn floor(): Vec2 {
        return Vec2{ .x = @floor(_.x), .y = @floor(_.y) };
    }

    /// Component-wise ceil.
    pub fn ceil(): Vec2 {
        return Vec2{ .x = @ceil(_.x), .y = @ceil(_.y) };
    }

    /// Component-wise round.
    pub fn round(): Vec2 {
        return Vec2{ .x = @round(_.x), .y = @round(_.y) };
    }

    /// True if both components are finite.
    pub fn isFinite(): bool {
        return std.math.isFinite(_.x) and std.math.isFinite(_.y);
    }

    /// True if either component is NaN.
    pub fn anyNan(): bool {
        return std.math.isNan(_.x) or std.math.isNan(_.y);
    }

    /// Linearly interpolate toward `other` by factor `t`.
    pub fn lerp(other: Vec2, t: f32): Vec2 {
        return Vec2{
            .x = lerpF32(_.x, other.x, t),
            .y = lerpF32(_.y, other.y, t),
        };
    }

    /// Swap `x` and `y`.
    pub fn yx(): Vec2 {
        return Vec2{ .x = _.y, .y = _.x };
    }

    /// Sum of components (`x + y`).
    pub fn sum(): f32 {
        return _.x + _.y;
    }

    /// Product of components (`x * y`, area).
    pub fn product(): f32 {
        return _.x * _.y;
    }

    /// Component-wise `<` comparison returning `Vec2b`.
    pub fn cmpLt(other: Vec2): Vec2b {
        return Vec2b{ .x = _.x < other.x, .y = _.y < other.y };
    }

    /// Component-wise `<=` comparison returning `Vec2b`.
    pub fn cmpLe(other: Vec2): Vec2b {
        return Vec2b{ .x = _.x <= other.x, .y = _.y <= other.y };
    }

    /// Component-wise `>` comparison returning `Vec2b`.
    pub fn cmpGt(other: Vec2): Vec2b {
        return Vec2b{ .x = _.x > other.x, .y = _.y > other.y };
    }

    /// Component-wise `>=` comparison returning `Vec2b`.
    pub fn cmpGe(other: Vec2): Vec2b {
        return Vec2b{ .x = _.x >= other.x, .y = _.y >= other.y };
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

    /// Component-wise multiply in place.
    pub fn mulAssign(*_, rhs: Vec2) {
        _.x *= rhs.x;
        _.y *= rhs.y;
    }

    /// Component-wise divide in place.
    pub fn divAssign(*_, rhs: Vec2) {
        _.x /= rhs.x;
        _.y /= rhs.y;
    }

    /// Divide by scalar in place.
    pub fn divScalarAssign(*_, s: f32) {
        _.x /= s;
        _.y /= s;
    }

    /// Negate in place.
    pub fn negAssign(*_) {
        _.x = -_.x;
        _.y = -_.y;
    }

    /// True if vector length is approximately 1.0 (matching `emath::Vec2::is_normalized`).
    pub fn isNormalized(): bool {
        return @abs(_.lengthSq() - 1.0) < 1e-4;
    }

    /// True if both components are exactly zero.
    pub fn isZero(): bool {
        return _.x == 0.0 and _.y == 0.0;
    }

    /// True if either component is infinite.
    pub fn anyInfinite(): bool {
        return std.math.isInf(_.x) or std.math.isInf(_.y);
    }

    /// Approximate component-wise equality within `eps`.
    pub fn approxEq(other: Vec2, eps: f32): bool {
        return @abs(_.x - other.x) <= eps and @abs(_.y - other.y) <= eps;
    }

    /// Rotate 90 degrees counter-clockwise in Y-down GUI coordinates: `(x, y) -> (y, -x)`.
    pub fn rot90CCW(): Vec2 {
        return Vec2{ .x = _.y, .y = -_.x };
    }

    /// Euclidean distance between two vectors treated as points.
    pub fn distance(other: Vec2): f32 {
        return _.sub(other).length();
    }

    /// Squared Euclidean distance between two vectors.
    pub fn distanceSq(other: Vec2): f32 {
        return _.sub(other).lengthSq();
    }

    /// Signed angle in radians from `self` to `other` in `[-PI, PI]`.
    pub fn angleBetween(other: Vec2): f32 {
        return std.math.atan2(_.cross(other), _.dot(other));
    }

    /// Project `self` onto `onto` (returns `ZERO` if `onto` has zero length).
    pub fn projectOnto(onto: Vec2): Vec2 {
        const denom = onto.lengthSq();
        if (denom <= 0.0) return Vec2.ZERO;
        return onto.scale(_.dot(onto) / denom);
    }

    /// Reject `self` from `onto` (component perpendicular to `onto`).
    pub fn rejectFrom(onto: Vec2): Vec2 {
        return _.sub(_.projectOnto(onto));
    }

    /// Reflect `self` across a unit `normal`.
    pub fn reflect(normal: Vec2): Vec2 {
        const d = _.dot(normal) * 2.0;
        return _.sub(normal.scale(d));
    }

    /// Clamp vector length to `[min_len, max_len]`.
    pub fn clampLength(min_len: f32, max_len: f32): Vec2 {
        const len = _.length();
        if (len <= 0.0) return Vec2.ZERO;
        const target = clampF32(len, min_len, max_len);
        return _.scale(target / len);
    }

    /// Ensure vector length is at most `max_len`.
    pub fn clampLengthMax(max_len: f32): Vec2 {
        const len = _.length();
        if (len > max_len and len > 0.0) {
            return _.scale(max_len / len);
        }
        return _;
    }

    /// Ensure vector length is at least `min_len`.
    pub fn clampLengthMin(min_len: f32): Vec2 {
        const len = _.length();
        if (len < min_len and len > 0.0) {
            return _.scale(min_len / len);
        }
        return _;
    }

    /// Component-wise floating-point remainder (`@rem`).
    pub fn rem(rhs: Vec2): Vec2 {
        return Vec2{ .x = @rem(_.x, rhs.x), .y = @rem(_.y, rhs.y) };
    }

    /// Component-wise reciprocal (`1.0 / x, 1.0 / y`).
    pub fn recip(): Vec2 {
        return Vec2{ .x = 1.0 / _.x, .y = 1.0 / _.y };
    }

    /// Component-wise sign (`-1.0`, `0.0`, or `1.0`).
    pub fn signum(): Vec2 {
        const sx: f32 = if (_.x > 0.0) 1.0 else if (_.x < 0.0) -1.0 else 0.0;
        const sy: f32 = if (_.y > 0.0) 1.0 else if (_.y < 0.0) -1.0 else 0.0;
        return Vec2{ .x = sx, .y = sy };
    }

    /// Format `[x y]` into `buf`, returning the written slice.
    pub fn format(buf: []u8): []const u8 {
        return std.fmt.bufPrint(buf, "[{d:.2} {d:.2}]", .{ _.x, _.y }) catch "";
    }
}

/// Shorthand constructor matching `emath::vec2(x, y)`.
pub fn vec2(x: f32, y: f32): Vec2 {
    return Vec2{ .x = x, .y = y };
}
