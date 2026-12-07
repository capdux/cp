// Spatial point types (`Point2`, `Point3`, `Point2I`, `Point3I`) and vector math
// mirroring `rstar/src/point.rs` & `mint.rs`.

const std = @import("std");

/// 2D floating-point spatial point `[x, y]`, mirroring `rstar::Point` for `[f64; 2]`.
pub struct Point2 {
    pub x: f64 = 0.0,
    pub y: f64 = 0.0,

    pub const DIMENSIONS: usize = 2;

    /// Creates a new `Point2` at `(x, y)`.
    pub static fn new(x: f64, y: f64): Point2 {
        return Point2 { x: x, y: y };
    }

    /// Creates the origin point `(0.0, 0.0)`.
    pub static fn zero(): Point2 {
        return Point2 { x: 0.0, y: 0.0 };
    }

    /// Creates a `Point2` from a 2-element array.
    pub static fn fromArray(arr: [2]f64): Point2 {
        return Point2 { x: arr[0], y: arr[1] };
    }

    /// Converts this point to a `[2]f64` array.
    pub fn toArray(): [2]f64 {
        return [_.x, _.y];
    }

    /// Returns the coordinate along axis `index` (`0 => x`, `1 => y`).
    pub fn nth(index: usize): f64 {
        return if (index == 0) _.x else _.y;
    }

    /// Sets the coordinate along axis `index` (`0 => x`, `1 => y`).
    pub fn setNth(*_, index: usize, value: f64) {
        if (index == 0) {
            _.x = value;
        } else {
            _.y = value;
        }
    }

    /// Component-wise minimum of two points.
    pub fn minPoint(other: Point2): Point2 {
        return Point2 {
            x: if (_.x < other.x) _.x else other.x,
            y: if (_.y < other.y) _.y else other.y,
        };
    }

    /// Component-wise maximum of two points.
    pub fn maxPoint(other: Point2): Point2 {
        return Point2 {
            x: if (_.x > other.x) _.x else other.x,
            y: if (_.y > other.y) _.y else other.y,
        };
    }

    /// Vector addition (`self + other`).
    pub fn add(other: Point2): Point2 {
        return Point2 { x: _.x + other.x, y: _.y + other.y };
    }

    /// Vector subtraction (`self - other`).
    pub fn sub(other: Point2): Point2 {
        return Point2 { x: _.x - other.x, y: _.y - other.y };
    }

    /// Scalar multiplication (`self * s`).
    pub fn scale(s: f64): Point2 {
        return Point2 { x: _.x * s, y: _.y * s };
    }

    /// Component-wise multiplication.
    pub fn mul(other: Point2): Point2 {
        return Point2 { x: _.x * other.x, y: _.y * other.y };
    }

    /// Dot product (`self · other`).
    pub fn dot(other: Point2): f64 {
        return _.x * other.x + _.y * other.y;
    }

    /// 2D perpendicular cross product (`self.x * other.y - self.y * other.x`).
    pub fn cross(other: Point2): f64 {
        return _.x * other.y - _.y * other.x;
    }

    /// Squared Euclidean distance to `other`.
    pub fn distance2(other: Point2): f64 {
        const dx = _.x - other.x;
        const dy = _.y - other.y;
        return dx * dx + dy * dy;
    }

    /// Euclidean distance to `other`.
    pub fn distance(other: Point2): f64 {
        return @sqrt(_.distance2(other));
    }

    /// Manhattan (L1) distance to `other`.
    pub fn manhattanDistance(other: Point2): f64 {
        return @abs(_.x - other.x) + @abs(_.y - other.y);
    }

    /// Squared norm (`x^2 + y^2`).
    pub fn length2(): f64 {
        return _.x * _.x + _.y * _.y;
    }

    /// Euclidean norm (`sqrt(x^2 + y^2)`).
    pub fn length(): f64 {
        return @sqrt(_.length2());
    }

    /// Midpoint between `self` and `other`.
    pub fn midpoint(other: Point2): Point2 {
        return Point2 { x: (_.x + other.x) * 0.5, y: (_.y + other.y) * 0.5 };
    }

    /// Linear interpolation `self + (other - self) * t`.
    pub fn lerp(other: Point2, t: f64): Point2 {
        return Point2 {
            x: _.x + (other.x - _.x) * t,
            y: _.y + (other.y - _.y) * t,
        };
    }

    /// Exact coordinate equality.
    pub fn eql(other: Point2): bool {
        return _.x == other.x and _.y == other.y;
    }

    /// Approximate equality within tolerance `eps`.
    pub fn approxEql(other: Point2, eps: f64): bool {
        return @abs(_.x - other.x) <= eps and @abs(_.y - other.y) <= eps;
    }

    /// Returns true if all coordinates are strictly `<=` `other`.
    pub fn allLessOrEqual(other: Point2): bool {
        return _.x <= other.x and _.y <= other.y;
    }

    /// Clamps each coordinate of `self` to `[lo, hi]`.
    pub fn clamp(lo: Point2, hi: Point2): Point2 {
        let cx = _.x;
        if (cx < lo.x) cx = lo.x;
        if (cx > hi.x) cx = hi.x;
        let cy = _.y;
        if (cy < lo.y) cy = lo.y;
        if (cy > hi.y) cy = hi.y;
        return Point2 { x: cx, y: cy };
    }
}

/// 3D floating-point spatial point `[x, y, z]`, mirroring `rstar::Point` for `[f64; 3]`.
pub struct Point3 {
    pub x: f64 = 0.0,
    pub y: f64 = 0.0,
    pub z: f64 = 0.0,

    pub const DIMENSIONS: usize = 3;

    pub static fn new(x: f64, y: f64, z: f64): Point3 {
        return Point3 { x: x, y: y, z: z };
    }

    pub static fn zero(): Point3 {
        return Point3 { x: 0.0, y: 0.0, z: 0.0 };
    }

    pub static fn fromArray(arr: [3]f64): Point3 {
        return Point3 { x: arr[0], y: arr[1], z: arr[2] };
    }

    pub fn toArray(): [3]f64 {
        return [_.x, _.y, _.z];
    }

    pub fn nth(index: usize): f64 {
        if (index == 0) return _.x;
        if (index == 1) return _.y;
        return _.z;
    }

    pub fn setNth(*_, index: usize, value: f64) {
        if (index == 0) {
            _.x = value;
        } else if (index == 1) {
            _.y = value;
        } else {
            _.z = value;
        }
    }

    pub fn minPoint(other: Point3): Point3 {
        return Point3 {
            x: if (_.x < other.x) _.x else other.x,
            y: if (_.y < other.y) _.y else other.y,
            z: if (_.z < other.z) _.z else other.z,
        };
    }

    pub fn maxPoint(other: Point3): Point3 {
        return Point3 {
            x: if (_.x > other.x) _.x else other.x,
            y: if (_.y > other.y) _.y else other.y,
            z: if (_.z > other.z) _.z else other.z,
        };
    }

    pub fn add(other: Point3): Point3 {
        return Point3 { x: _.x + other.x, y: _.y + other.y, z: _.z + other.z };
    }

    pub fn sub(other: Point3): Point3 {
        return Point3 { x: _.x - other.x, y: _.y - other.y, z: _.z - other.z };
    }

    pub fn scale(s: f64): Point3 {
        return Point3 { x: _.x * s, y: _.y * s, z: _.z * s };
    }

    pub fn dot(other: Point3): f64 {
        return _.x * other.x + _.y * other.y + _.z * other.z;
    }

    pub fn cross(other: Point3): Point3 {
        return Point3 {
            x: _.y * other.z - _.z * other.y,
            y: _.z * other.x - _.x * other.z,
            z: _.x * other.y - _.y * other.x,
        };
    }

    pub fn distance2(other: Point3): f64 {
        const dx = _.x - other.x;
        const dy = _.y - other.y;
        const dz = _.z - other.z;
        return dx * dx + dy * dy + dz * dz;
    }

    pub fn distance(other: Point3): f64 {
        return @sqrt(_.distance2(other));
    }

    pub fn length2(): f64 {
        return _.x * _.x + _.y * _.y + _.z * _.z;
    }

    pub fn midpoint(other: Point3): Point3 {
        return Point3 {
            x: (_.x + other.x) * 0.5,
            y: (_.y + other.y) * 0.5,
            z: (_.z + other.z) * 0.5,
        };
    }

    pub fn eql(other: Point3): bool {
        return _.x == other.x and _.y == other.y and _.z == other.z;
    }

    pub fn approxEql(other: Point3, eps: f64): bool {
        return @abs(_.x - other.x) <= eps and @abs(_.y - other.y) <= eps and @abs(_.z - other.z) <= eps;
    }

    pub fn allLessOrEqual(other: Point3): bool {
        return _.x <= other.x and _.y <= other.y and _.z <= other.z;
    }

    pub fn clamp(lo: Point3, hi: Point3): Point3 {
        let cx = _.x;
        if (cx < lo.x) cx = lo.x;
        if (cx > hi.x) cx = hi.x;
        let cy = _.y;
        if (cy < lo.y) cy = lo.y;
        if (cy > hi.y) cy = hi.y;
        let cz = _.z;
        if (cz < lo.z) cz = lo.z;
        if (cz > hi.z) cz = hi.z;
        return Point3 { x: cx, y: cy, z: cz };
    }
}

/// 2D signed 64-bit integer spatial point `[x, y]`.
pub struct Point2I {
    pub x: i64 = 0,
    pub y: i64 = 0,

    pub static fn new(x: i64, y: i64): Point2I {
        return Point2I { x: x, y: y };
    }

    pub fn nth(index: usize): i64 {
        return if (index == 0) _.x else _.y;
    }

    pub fn minPoint(other: Point2I): Point2I {
        return Point2I {
            x: if (_.x < other.x) _.x else other.x,
            y: if (_.y < other.y) _.y else other.y,
        };
    }

    pub fn maxPoint(other: Point2I): Point2I {
        return Point2I {
            x: if (_.x > other.x) _.x else other.x,
            y: if (_.y > other.y) _.y else other.y,
        };
    }

    pub fn distance2(other: Point2I): i64 {
        const dx = _.x - other.x;
        const dy = _.y - other.y;
        return dx * dx + dy * dy;
    }

    pub fn eql(other: Point2I): bool {
        return _.x == other.x and _.y == other.y;
    }

    pub fn toPoint2(): Point2 {
        return Point2.new(@floatFromInt(_.x), @floatFromInt(_.y));
    }
}

/// 3D signed 64-bit integer spatial point `[x, y, z]`.
pub struct Point3I {
    pub x: i64 = 0,
    pub y: i64 = 0,
    pub z: i64 = 0,

    pub static fn new(x: i64, y: i64, z: i64): Point3I {
        return Point3I { x: x, y: y, z: z };
    }

    pub fn distance2(other: Point3I): i64 {
        const dx = _.x - other.x;
        const dy = _.y - other.y;
        const dz = _.z - other.z;
        return dx * dx + dy * dy + dz * dz;
    }

    pub fn eql(other: Point3I): bool {
        return _.x == other.x and _.y == other.y and _.z == other.z;
    }

    pub fn toPoint3(): Point3 {
        return Point3.new(@floatFromInt(_.x), @floatFromInt(_.y), @floatFromInt(_.z));
    }
}
