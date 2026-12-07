// Axis-aligned bounding boxes (`AABB2`, `AABB3`, `AABB2I`) mirroring `rstar/src/aabb.rs` & `envelope.rs`.

const std = @import("std");
import { Point2, Point3, Point2I } from "./point.cp";

/// 2D Axis-Aligned Bounding Box (`AABB<[f64; 2]>`), mirroring `rstar::AABB`.
pub struct AABB2 {
    pub lower: Point2,
    pub upper: Point2,

    /// Creates a degenerate AABB containing a single point `p`.
    pub static fn fromPoint(p: Point2): AABB2 {
        return AABB2 { lower: p, upper: p };
    }

    /// Creates the minimal AABB containing both corner points `p1` and `p2`.
    pub static fn fromCorners(p1: Point2, p2: Point2): AABB2 {
        return AABB2 {
            lower: p1.minPoint(p2),
            upper: p1.maxPoint(p2),
        };
    }

    /// Creates an empty (inverted infinite) AABB suitable as a neutral element for `merge`.
    pub static fn newEmpty(): AABB2 {
        const inf = std.math.inf(f64);
        return AABB2 {
            lower: Point2.new(inf, inf),
            upper: Point2.new(-inf, -inf),
        };
    }

    /// Creates the minimal AABB enclosing a non-empty slice of points (or empty AABB if empty).
    pub static fn fromPoints(pts: []const Point2): AABB2 {
        if (pts.len == 0) return AABB2.newEmpty();
        let box = AABB2.fromPoint(pts[0]);
        for (i of 1..pts.len) {
            box.expandToIncludePoint(pts[i]);
        }
        return box;
    }

    /// Returns true if this AABB is empty (inverted bounds).
    pub fn isEmpty(): bool {
        return _.lower.x > _.upper.x or _.lower.y > _.upper.y;
    }

    /// Returns true if any side length is zero.
    pub fn isDegenerate(): bool {
        return _.lower.x >= _.upper.x or _.lower.y >= _.upper.y;
    }

    /// Returns the width (`upper.x - lower.x`).
    pub fn width(): f64 {
        return if (_.isEmpty()) 0.0 else _.upper.x - _.lower.x;
    }

    /// Returns the height (`upper.y - lower.y`).
    pub fn height(): f64 {
        return if (_.isEmpty()) 0.0 else _.upper.y - _.lower.y;
    }

    /// Returns the side lengths as a `Point2`.
    pub fn size(): Point2 {
        return Point2.new(_.width(), _.height());
    }

    /// Returns the geometric center of this AABB.
    pub fn center(): Point2 {
        return _.lower.midpoint(_.upper);
    }

    /// Returns the 2D area (`width * height`).
    pub fn area(): f64 {
        if (_.isEmpty()) return 0.0;
        return (_.upper.x - _.lower.x) * (_.upper.y - _.lower.y);
    }

    /// Returns the half-perimeter (`width + height`), used as the R*-tree margin metric.
    pub fn margin(): f64 {
        if (_.isEmpty()) return 0.0;
        return (_.upper.x - _.lower.x) + (_.upper.y - _.lower.y);
    }

    /// Returns the perimeter (`2 * (width + height)`).
    pub fn perimeter(): f64 {
        return 2.0 * _.margin();
    }

    /// Returns true if `p` lies inside or on the boundary of this AABB.
    pub fn containsPoint(p: Point2): bool {
        return _.lower.x <= p.x and p.x <= _.upper.x and
            _.lower.y <= p.y and p.y <= _.upper.y;
    }

    /// Returns true if `other` is completely contained within `self`.
    pub fn containsEnvelope(other: AABB2): bool {
        return _.lower.x <= other.lower.x and other.upper.x <= _.upper.x and
            _.lower.y <= other.lower.y and other.upper.y <= _.upper.y;
    }

    /// Returns true if `self` and `other` intersect (including touching boundaries).
    pub fn intersects(other: AABB2): bool {
        return _.lower.x <= other.upper.x and other.lower.x <= _.upper.x and
            _.lower.y <= other.upper.y and other.lower.y <= _.upper.y;
    }

    /// Returns the intersection AABB of `self` and `other` (empty AABB if disjoint).
    pub fn intersection(other: AABB2): AABB2 {
        const lo = _.lower.maxPoint(other.lower);
        const hi = _.upper.minPoint(other.upper);
        if (lo.x > hi.x or lo.y > hi.y) {
            return AABB2.newEmpty();
        }
        return AABB2 { lower: lo, upper: hi };
    }

    /// Returns the overlapping area between `self` and `other` (0.0 if disjoint).
    pub fn intersectionArea(other: AABB2): f64 {
        const lx = if (_.lower.x > other.lower.x) _.lower.x else other.lower.x;
        const ux = if (_.upper.x < other.upper.x) _.upper.x else other.upper.x;
        if (lx >= ux) return 0.0;
        const ly = if (_.lower.y > other.lower.y) _.lower.y else other.lower.y;
        const uy = if (_.upper.y < other.upper.y) _.upper.y else other.upper.y;
        if (ly >= uy) return 0.0;
        return (ux - lx) * (uy - ly);
    }

    /// Expands `self` in-place to enclose `other`.
    pub fn merge(*_, other: AABB2) {
        _.lower = _.lower.minPoint(other.lower);
        _.upper = _.upper.maxPoint(other.upper);
    }

    /// Returns the minimal AABB enclosing both `self` and `other`.
    pub fn merged(other: AABB2): AABB2 {
        return AABB2 {
            lower: _.lower.minPoint(other.lower),
            upper: _.upper.maxPoint(other.upper),
        };
    }

    /// Expands `self` in-place to include point `p`.
    pub fn expandToIncludePoint(*_, p: Point2) {
        _.lower = _.lower.minPoint(p);
        _.upper = _.upper.maxPoint(p);
    }

    /// Returns a new AABB expanded uniformly by `delta` on all sides.
    pub fn expandedBy(delta: f64): AABB2 {
        return AABB2 {
            lower: Point2.new(_.lower.x - delta, _.lower.y - delta),
            upper: Point2.new(_.upper.x + delta, _.upper.y + delta),
        };
    }

    /// Returns the area enlargement required to merge `other` into `self`.
    pub fn enlargement(other: AABB2): f64 {
        return _.merged(other).area() - _.area();
    }

    /// Returns the closest point on or inside `self` to query point `p`.
    pub fn minPointTo(p: Point2): Point2 {
        return p.clamp(_.lower, _.upper);
    }

    /// Returns the squared Euclidean distance from `p` to the nearest point of `self` (`0.0` if inside).
    pub fn distance2(p: Point2): f64 {
        let dx: f64 = 0.0;
        if (p.x < _.lower.x) {
            dx = _.lower.x - p.x;
        } else if (p.x > _.upper.x) {
            dx = p.x - _.upper.x;
        }
        let dy: f64 = 0.0;
        if (p.y < _.lower.y) {
            dy = _.lower.y - p.y;
        } else if (p.y > _.upper.y) {
            dy = p.y - _.upper.y;
        }
        return dx * dx + dy * dy;
    }

    /// Returns the squared Euclidean distance from `p` to the farthest corner of `self`.
    pub fn maxDistance2(p: Point2): f64 {
        const dx1 = @abs(p.x - _.lower.x);
        const dx2 = @abs(p.x - _.upper.x);
        const dx = if (dx1 > dx2) dx1 else dx2;
        const dy1 = @abs(p.y - _.lower.y);
        const dy2 = @abs(p.y - _.upper.y);
        const dy = if (dy1 > dy2) dy1 else dy2;
        return dx * dx + dy * dy;
    }

    /// Returns the MINMAXDIST^2 upper bound from `p` to any object guaranteed to touch each face of `self`.
    pub fn minMaxDist2(p: Point2): f64 {
        const rx = if (p.x <= (_.lower.x + _.upper.x) * 0.5) _.lower.x else _.upper.x;
        const ry = if (p.y <= (_.lower.y + _.upper.y) * 0.5) _.lower.y else _.upper.y;
        const Rx = if (p.x >= (_.lower.x + _.upper.x) * 0.5) _.lower.x else _.upper.x;
        const Ry = if (p.y >= (_.lower.y + _.upper.y) * 0.5) _.lower.y else _.upper.y;
        const d_x = (p.x - rx) * (p.x - rx) + (p.y - Ry) * (p.y - Ry);
        const d_y = (p.x - Rx) * (p.x - Rx) + (p.y - ry) * (p.y - ry);
        return if (d_x < d_y) d_x else d_y;
    }

    /// Exact equality of lower and upper corners.
    pub fn eql(other: AABB2): bool {
        return _.lower.eql(other.lower) and _.upper.eql(other.upper);
    }
}

/// 3D Axis-Aligned Bounding Box (`AABB<[f64; 3]>`), mirroring `rstar::AABB` in 3D.
pub struct AABB3 {
    pub lower: Point3,
    pub upper: Point3,

    pub static fn fromPoint(p: Point3): AABB3 {
        return AABB3 { lower: p, upper: p };
    }

    pub static fn fromCorners(p1: Point3, p2: Point3): AABB3 {
        return AABB3 {
            lower: p1.minPoint(p2),
            upper: p1.maxPoint(p2),
        };
    }

    pub static fn newEmpty(): AABB3 {
        const inf = std.math.inf(f64);
        return AABB3 {
            lower: Point3.new(inf, inf, inf),
            upper: Point3.new(-inf, -inf, -inf),
        };
    }

    pub static fn fromPoints(pts: []const Point3): AABB3 {
        if (pts.len == 0) return AABB3.newEmpty();
        let box = AABB3.fromPoint(pts[0]);
        for (i of 1..pts.len) {
            box.lower = box.lower.minPoint(pts[i]);
            box.upper = box.upper.maxPoint(pts[i]);
        }
        return box;
    }

    pub fn isEmpty(): bool {
        return _.lower.x > _.upper.x or _.lower.y > _.upper.y or _.lower.z > _.upper.z;
    }

    pub fn center(): Point3 {
        return _.lower.midpoint(_.upper);
    }

    pub fn volume(): f64 {
        if (_.isEmpty()) return 0.0;
        return (_.upper.x - _.lower.x) * (_.upper.y - _.lower.y) * (_.upper.z - _.lower.z);
    }

    /// 3D margin (sum of edge lengths along x, y, z).
    pub fn margin(): f64 {
        if (_.isEmpty()) return 0.0;
        return (_.upper.x - _.lower.x) + (_.upper.y - _.lower.y) + (_.upper.z - _.lower.z);
    }

    pub fn containsPoint(p: Point3): bool {
        return _.lower.x <= p.x and p.x <= _.upper.x and
            _.lower.y <= p.y and p.y <= _.upper.y and
            _.lower.z <= p.z and p.z <= _.upper.z;
    }

    pub fn containsEnvelope(other: AABB3): bool {
        return _.lower.x <= other.lower.x and other.upper.x <= _.upper.x and
            _.lower.y <= other.lower.y and other.upper.y <= _.upper.y and
            _.lower.z <= other.lower.z and other.upper.z <= _.upper.z;
    }

    pub fn intersects(other: AABB3): bool {
        return _.lower.x <= other.upper.x and other.lower.x <= _.upper.x and
            _.lower.y <= other.upper.y and other.lower.y <= _.upper.y and
            _.lower.z <= other.upper.z and other.lower.z <= _.upper.z;
    }

    pub fn intersectionVolume(other: AABB3): f64 {
        const lx = if (_.lower.x > other.lower.x) _.lower.x else other.lower.x;
        const ux = if (_.upper.x < other.upper.x) _.upper.x else other.upper.x;
        if (lx >= ux) return 0.0;
        const ly = if (_.lower.y > other.lower.y) _.lower.y else other.lower.y;
        const uy = if (_.upper.y < other.upper.y) _.upper.y else other.upper.y;
        if (ly >= uy) return 0.0;
        const lz = if (_.lower.z > other.lower.z) _.lower.z else other.lower.z;
        const uz = if (_.upper.z < other.upper.z) _.upper.z else other.upper.z;
        if (lz >= uz) return 0.0;
        return (ux - lx) * (uy - ly) * (uz - lz);
    }

    pub fn merge(*_, other: AABB3) {
        _.lower = _.lower.minPoint(other.lower);
        _.upper = _.upper.maxPoint(other.upper);
    }

    pub fn merged(other: AABB3): AABB3 {
        return AABB3 {
            lower: _.lower.minPoint(other.lower),
            upper: _.upper.maxPoint(other.upper),
        };
    }

    pub fn enlargement(other: AABB3): f64 {
        return _.merged(other).volume() - _.volume();
    }

    pub fn distance2(p: Point3): f64 {
        let dx: f64 = 0.0;
        if (p.x < _.lower.x) {
            dx = _.lower.x - p.x;
        } else if (p.x > _.upper.x) {
            dx = p.x - _.upper.x;
        }
        let dy: f64 = 0.0;
        if (p.y < _.lower.y) {
            dy = _.lower.y - p.y;
        } else if (p.y > _.upper.y) {
            dy = p.y - _.upper.y;
        }
        let dz: f64 = 0.0;
        if (p.z < _.lower.z) {
            dz = _.lower.z - p.z;
        } else if (p.z > _.upper.z) {
            dz = p.z - _.upper.z;
        }
        return dx * dx + dy * dy + dz * dz;
    }

    pub fn eql(other: AABB3): bool {
        return _.lower.eql(other.lower) and _.upper.eql(other.upper);
    }
}

/// 2D integer Axis-Aligned Bounding Box (`AABB<[i64; 2]>`).
pub struct AABB2I {
    pub lower: Point2I,
    pub upper: Point2I,

    pub static fn fromPoint(p: Point2I): AABB2I {
        return AABB2I { lower: p, upper: p };
    }

    pub static fn fromCorners(p1: Point2I, p2: Point2I): AABB2I {
        return AABB2I {
            lower: p1.minPoint(p2),
            upper: p1.maxPoint(p2),
        };
    }

    pub fn area(): i64 {
        return (_.upper.x - _.lower.x) * (_.upper.y - _.lower.y);
    }

    pub fn containsPoint(p: Point2I): bool {
        return _.lower.x <= p.x and p.x <= _.upper.x and
            _.lower.y <= p.y and p.y <= _.upper.y;
    }

    pub fn intersects(other: AABB2I): bool {
        return _.lower.x <= other.upper.x and other.lower.x <= _.upper.x and
            _.lower.y <= other.upper.y and other.lower.y <= _.upper.y;
    }

    pub fn merged(other: AABB2I): AABB2I {
        return AABB2I {
            lower: _.lower.minPoint(other.lower),
            upper: _.upper.maxPoint(other.upper),
        };
    }

    pub fn eql(other: AABB2I): bool {
        return _.lower.eql(other.lower) and _.upper.eql(other.upper);
    }
}
