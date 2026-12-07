// Ported 1:1 from tiny-skia-path@0.12.0 `src/lib.rs` (Point & set_point_length)
const std = @import("std");
import { f32x2 } from "./f32x2_t.cp";
import { isFinite as isFiniteF32, isNearlyZeroWithinTolerance } from "./scalar.cp";

/// A 2D point (single-precision `f32`, not guaranteed finite).
pub struct Point {
    pub x: f32,
    pub y: f32,

    /// Creates a new `Point`.
    pub static fn fromXy(px: f32, py: f32): Point {
        return Point { x: px, y: py };
    }

    /// Creates a new `Point` from `f32x2`.
    pub static fn fromF32x2(r: f32x2): Point {
        return Point { x: r.x(), y: r.y() };
    }

    /// Converts a `Point` into a `f32x2`.
    pub fn toF32x2(): f32x2 {
        return f32x2.new(_.x, _.y);
    }

    /// Creates a point at `(0.0, 0.0)`.
    pub static fn zero(): Point {
        return Point { x: 0.0, y: 0.0 };
    }

    /// Default point at `(0.0, 0.0)`.
    pub static fn default(): Point {
        return Point.zero();
    }

    /// Returns true if `x` and `y` are both zero.
    pub fn isZero(): bool {
        return _.x == 0.0 && _.y == 0.0;
    }

    /// Returns true if both `x` and `y` are finite.
    pub fn isFinite(): bool {
        return isFiniteF32(_.x * _.y);
    }

    /// Checks that two `Point`s are almost equal.
    pub fn almostEqual(other: Point): bool {
        return !_.sub(other).canNormalize();
    }

    /// Checks that two `Point`s are almost equal within `tolerance`.
    pub fn equalsWithinTolerance(other: Point, tolerance: f32): bool {
        return isNearlyZeroWithinTolerance(_.x - other.x, tolerance)
            && isNearlyZeroWithinTolerance(_.y - other.y, tolerance);
    }

    /// Scales `(x, y)` so that `length()` returns 1, if possible.
    pub fn normalize(*_): bool {
        return _.setLengthFrom(_.x, _.y, 1.0);
    }

    /// Sets vector to `(nx, ny)` scaled to unit length, if possible.
    pub fn setNormalize(*_, nx: f32, ny: f32): bool {
        return _.setLengthFrom(nx, ny, 1.0);
    }

    pub fn canNormalize(): bool {
        return isFiniteF32(_.x) && isFiniteF32(_.y) && (_.x != 0.0 || _.y != 0.0);
    }

    /// Returns the Euclidean distance from origin.
    pub fn length(): f32 {
        const mag2 = _.x * _.x + _.y * _.y;
        if (isFiniteF32(mag2)) {
            return @sqrt(mag2);
        }
        const xx: f64 = @floatCast(_.x);
        const yy: f64 = @floatCast(_.y);
        return @floatCast(@sqrt(xx * xx + yy * yy));
    }

    /// Scales vector so that `length()` returns `new_len`, if possible.
    pub fn setLength(*_, new_len: f32): bool {
        return _.setLengthFrom(_.x, _.y, new_len);
    }

    /// Sets vector to `(nx, ny)` scaled to `new_len`, if possible.
    pub fn setLengthFrom(*_, nx: f32, ny: f32, new_len: f32): bool {
        return setPointLength(_, nx, ny, new_len, null);
    }

    /// Returns the Euclidean distance to `other`.
    pub fn distance(other: Point): f32 {
        return _.sub(other).length();
    }

    /// Returns the dot product of two points.
    pub fn dot(other: Point): f32 {
        return _.x * other.x + _.y * other.y;
    }

    /// Returns the 2D cross product z-component.
    pub fn cross(other: Point): f32 {
        return _.x * other.y - _.y * other.x;
    }

    /// Squared distance to `pt`.
    pub fn distanceToSqd(pt: Point): f32 {
        const dx = _.x - pt.x;
        const dy = _.y - pt.y;
        return dx * dx + dy * dy;
    }

    /// Squared length.
    pub fn lengthSqd(): f32 {
        return _.x * _.x + _.y * _.y;
    }

    /// Scales `Point` in-place by `s`.
    pub fn scale(*_, s: f32) {
        _.x *= s;
        _.y *= s;
    }

    /// Returns a scaled copy of `Point`.
    pub fn scaled(s: f32): Point {
        return Point.fromXy(_.x * s, _.y * s);
    }

    /// Swaps `x` and `y` in-place.
    pub fn swapCoords(*_) {
        const tmp = _.x;
        _.x = _.y;
        _.y = tmp;
    }

    /// Rotates 90 degrees clockwise in-place.
    pub fn rotateCw(*_) {
        _.swapCoords();
        _.x = -_.x;
    }

    /// Rotates 90 degrees counter-clockwise in-place.
    pub fn rotateCcw(*_) {
        _.swapCoords();
        _.y = -_.y;
    }

    pub fn neg(): Point {
        return Point { x: -_.x, y: -_.y };
    }

    pub fn add(other: Point): Point {
        return Point { x: _.x + other.x, y: _.y + other.y };
    }

    pub fn addAssign(*_, other: Point) {
        _.x += other.x;
        _.y += other.y;
    }

    pub fn sub(other: Point): Point {
        return Point { x: _.x - other.x, y: _.y - other.y };
    }

    pub fn subAssign(*_, other: Point) {
        _.x -= other.x;
        _.y -= other.y;
    }

    pub fn mul(other: Point): Point {
        return Point { x: _.x * other.x, y: _.y * other.y };
    }

    pub fn mulAssign(*_, other: Point) {
        _.x *= other.x;
        _.y *= other.y;
    }

    pub fn eql(other: Point): bool {
        return _.x == other.x && _.y == other.y;
    }
}

/// Set point to `(nx, ny)` scaled to `new_len` using `f64` intermediates to avoid overflow.
pub fn setPointLength(pt: *Point, nx: f32, ny: f32, new_len: f32, orig_length: (*f32)?): bool {
    const xx: f64 = nx as f64;
    const yy: f64 = ny as f64;
    const dmag: f64 = @sqrt(xx * xx + yy * yy);
    const dscale: f64 = (new_len as f64) / dmag;
    const sx: f32 = nx * (dscale as f32);
    const sy: f32 = ny * (dscale as f32);

    if (!isFiniteF32(sx) || !isFiniteF32(sy) || (sx == 0.0 && sy == 0.0)) {
        pt.* = Point.zero();
        return false;
    }

    pt.* = Point.fromXy(sx, sy);

    if (out_len := orig_length) {
        out_len.* = @floatCast(dmag);
    }

    return true;
}
