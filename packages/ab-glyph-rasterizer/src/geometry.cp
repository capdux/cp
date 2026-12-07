// 2D Point geometry and linear interpolation (mirrors `src/geometry.rs`).

const std = @import("std");
import { sqrtF32 } from "./nostd_float.cp";

/// An `(x, y)` coordinate.
///
/// # Example
/// ```cp
/// import { point, Point } from "ab-glyph-rasterizer";
/// const p: Point = point(0.1, 23.2);
/// ```
pub struct Point {
    pub x: f32,
    pub y: f32,

    /// Default zero point `(0.0, 0.0)`.
    pub static fn default(): Point {
        return Point { x: 0.0, y: 0.0 };
    }

    /// Construct a `Point` from explicit `f32` coordinates.
    pub static fn new(x: f32, y: f32): Point {
        return Point { x: x, y: y };
    }

    /// Construct a `Point` from a 2-element array `[x, y]` (`From<[f32; 2]>`).
    pub static fn fromArray(arr: [2]f32): Point {
        return Point { x: arr[0], y: arr[1] };
    }

    /// Construct a `Point` from a 2-element `u8` array `[x, y]` (`From<[u8; 2]>`).
    pub static fn fromU8Array(arr: [2]u8): Point {
        return Point {
            x: @as(f32, @floatFromInt(arr[0])),
            y: @as(f32, @floatFromInt(arr[1])),
        };
    }

    /// Construct a `Point` from integer coordinates (`From<(i32, i32)>`).
    pub static fn fromInt(ix: i32, iy: i32): Point {
        return Point {
            x: @as(f32, @floatFromInt(ix)),
            y: @as(f32, @floatFromInt(iy)),
        };
    }

    /// Euclidean distance from `self` to `other`.
    pub fn distanceTo(other: Point): f32 {
        const d = other.sub(Point { x: _.x, y: _.y });
        return sqrtF32(d.x * d.x + d.y * d.y);
    }

    /// Subtract `rhs.x` from `x`, `rhs.y` from `y` (`core::ops::Sub`).
    pub fn sub(rhs: Point): Point {
        return Point { x: _.x - rhs.x, y: _.y - rhs.y };
    }

    /// Add `rhs.x` to `x`, `rhs.y` to `y` (`core::ops::Add`).
    pub fn add(rhs: Point): Point {
        return Point { x: _.x + rhs.x, y: _.y + rhs.y };
    }

    /// In-place addition (`core::ops::AddAssign`).
    pub fn addAssign(*_, other: Point) {
        _.x += other.x;
        _.y += other.y;
    }

    /// In-place subtraction (`core::ops::SubAssign`).
    pub fn subAssign(*_, other: Point) {
        _.x -= other.x;
        _.y -= other.y;
    }

    /// Exact component-wise equality (`PartialEq`).
    pub fn eql(other: Point): bool {
        return _.x == other.x and _.y == other.y;
    }

    /// Lexicographic partial comparison (`PartialOrd`).
    /// Returns `-1` if `self < other`, `0` if equal, `1` if `self > other`, or `null` if NaN.
    pub fn partialCmp(other: Point): i8? {
        if (std.math.isNan(_.x) or std.math.isNan(_.y) or std.math.isNan(other.x) or std.math.isNan(other.y)) {
            return null;
        }
        if (_.x < other.x) {
            return -1;
        }
        if (_.x > other.x) {
            return 1;
        }
        if (_.y < other.y) {
            return -1;
        }
        if (_.y > other.y) {
            return 1;
        }
        return 0;
    }

    /// Formats the point as `point(x, y)` (mirrors `core::fmt::Debug`).
    pub fn formatDebug(alloc: std.mem.Allocator): ([]u8)! {
        return std.fmt.allocPrint(alloc, "point({d}, {d})", .{ _.x, _.y });
    }
}

/// `Point` constructor.
///
/// # Example
/// ```cp
/// const p = point(0.1, 23.2);
/// ```
pub fn point(x: f32, y: f32): Point {
    return Point { x: x, y: y };
}

/// Linear interpolation between points `p0` and `p1` at parameter `t`.
pub fn lerp(t: f32, p0: Point, p1: Point): Point {
    return Point {
        x: p0.x + t * (p1.x - p0.x),
        y: p0.y + t * (p1.y - p0.y),
    };
}
