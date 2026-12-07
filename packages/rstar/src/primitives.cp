// Geometric primitives mirroring `rstar/src/primitives/*` and `object.rs`:
// `Line2`, `Line3`, `Rectangle2`, `PointWithData<D>`, `Point3WithData<D>`,
// `GeomWithData<G, D>`, `CachedEnvelope<G>`, `ObjectRef2`.

const std = @import("std");
import { Point2, Point3 } from "./point.cp";
import { AABB2, AABB3 } from "./aabb.cp";

/// 2D line segment between `from` and `to`, mirroring `rstar::primitives::Line<[f64; 2]>`.
pub struct Line2 {
    pub start: Point2,
    pub end: Point2,

    pub static fn new(start: Point2, end: Point2): Line2 {
        return Line2 { start: start, end: end };
    }

    /// Returns the tight axis-aligned bounding box of this line segment.
    pub fn envelope(): AABB2 {
        return AABB2.fromCorners(_.start, _.end);
    }

    /// Returns the squared length of the line segment.
    pub fn length2(): f64 {
        return _.start.distance2(_.end);
    }

    /// Returns the Euclidean length of the line segment.
    pub fn length(): f64 {
        return @sqrt(_.length2());
    }

    /// Projects point `p` onto this line segment and returns the closest point on the segment.
    pub fn nearestPoint(p: Point2): Point2 {
        const ab = _.end.sub(_.start);
        const len2 = ab.length2();
        if (len2 == 0.0) return _.start;
        let t = p.sub(_.start).dot(ab) / len2;
        if (t < 0.0) t = 0.0;
        if (t > 1.0) t = 1.0;
        return _.start.add(ab.scale(t));
    }

    /// Squared Euclidean distance from `p` to this line segment.
    pub fn distance2(p: Point2): f64 {
        return p.distance2(_.nearestPoint(p));
    }

    /// Returns true if `p` lies on the line segment (distance2 == 0).
    pub fn containsPoint(p: Point2): bool {
        return _.distance2(p) <= 1e-12;
    }

    /// Returns true if two 2D line segments intersect (including endpoints and collinear overlap).
    pub fn intersectsLine(other: Line2): bool {
        if (!_.envelope().intersects(other.envelope())) return false;
        const d1 = _.end.sub(_.start).cross(other.start.sub(_.start));
        const d2 = _.end.sub(_.start).cross(other.end.sub(_.start));
        const d3 = other.end.sub(other.start).cross(_.start.sub(other.start));
        const d4 = other.end.sub(other.start).cross(_.end.sub(other.start));
        if (((d1 > 0.0 and d2 < 0.0) or (d1 < 0.0 and d2 > 0.0)) and
            ((d3 > 0.0 and d4 < 0.0) or (d3 < 0.0 and d4 > 0.0)))
        {
            return true;
        }
        if (d1 == 0.0 and _.envelope().containsPoint(other.start)) return true;
        if (d2 == 0.0 and _.envelope().containsPoint(other.end)) return true;
        if (d3 == 0.0 and other.envelope().containsPoint(_.start)) return true;
        if (d4 == 0.0 and other.envelope().containsPoint(_.end)) return true;
        return false;
    }

    pub fn eql(other: Line2): bool {
        return _.start.eql(other.start) and _.end.eql(other.end);
    }
}

/// 3D line segment between `start` and `end`, mirroring `rstar::primitives::Line<[f64; 3]>`.
pub struct Line3 {
    pub start: Point3,
    pub end: Point3,

    pub static fn new(start: Point3, end: Point3): Line3 {
        return Line3 { start: start, end: end };
    }

    pub fn envelope(): AABB3 {
        return AABB3.fromCorners(_.start, _.end);
    }

    pub fn length2(): f64 {
        return _.start.distance2(_.end);
    }

    pub fn nearestPoint(p: Point3): Point3 {
        const ab = _.end.sub(_.start);
        const len2 = ab.length2();
        if (len2 == 0.0) return _.start;
        let t = p.sub(_.start).dot(ab) / len2;
        if (t < 0.0) t = 0.0;
        if (t > 1.0) t = 1.0;
        return _.start.add(ab.scale(t));
    }

    pub fn distance2(p: Point3): f64 {
        return p.distance2(_.nearestPoint(p));
    }

    pub fn containsPoint(p: Point3): bool {
        return _.distance2(p) <= 1e-12;
    }

    pub fn eql(other: Line3): bool {
        return _.start.eql(other.start) and _.end.eql(other.end);
    }
}

/// 2D axis-aligned rectangle primitive mirroring `rstar::primitives::Rectangle<[f64; 2]>`.
pub struct Rectangle2 {
    pub aabb: AABB2,

    pub static fn fromCorners(p1: Point2, p2: Point2): Rectangle2 {
        return Rectangle2 { aabb: AABB2.fromCorners(p1, p2) };
    }

    pub static fn fromAabb(aabb: AABB2): Rectangle2 {
        return Rectangle2 { aabb: aabb };
    }

    pub fn lower(): Point2 {
        return _.aabb.lower;
    }

    pub fn upper(): Point2 {
        return _.aabb.upper;
    }

    pub fn envelope(): AABB2 {
        return _.aabb;
    }

    pub fn distance2(p: Point2): f64 {
        return _.aabb.distance2(p);
    }

    pub fn containsPoint(p: Point2): bool {
        return _.aabb.containsPoint(p);
    }

    pub fn area(): f64 {
        return _.aabb.area();
    }

    pub fn perimeter(): f64 {
        return _.aabb.perimeter();
    }

    pub fn eql(other: Rectangle2): bool {
        return _.aabb.eql(other.aabb);
    }
}

/// 2D point paired with arbitrary user payload `D`, mirroring `rstar::primitives::PointWithData`.
pub struct PointWithData<D> {
    pub point: Point2,
    pub data: D,

    pub static fn new(point: Point2, data: D): PointWithData<D> {
        return PointWithData<D> { point: point, data: data };
    }

    pub fn envelope(): AABB2 {
        return AABB2.fromPoint(_.point);
    }

    pub fn distance2(p: Point2): f64 {
        return _.point.distance2(p);
    }

    pub fn containsPoint(p: Point2): bool {
        return _.point.eql(p);
    }
}

/// 3D point paired with arbitrary user payload `D`, mirroring `rstar::primitives::PointWithData` in 3D.
pub struct Point3WithData<D> {
    pub point: Point3,
    pub data: D,

    pub static fn new(point: Point3, data: D): Point3WithData<D> {
        return Point3WithData<D> { point: point, data: data };
    }

    pub fn envelope(): AABB3 {
        return AABB3.fromPoint(_.point);
    }

    pub fn distance2(p: Point3): f64 {
        return _.point.distance2(p);
    }

    pub fn containsPoint(p: Point3): bool {
        return _.point.eql(p);
    }
}

/// Arbitrary 2D geometry `G` paired with payload `D`, mirroring `rstar::primitives::GeomWithData<G, D>`.
pub struct GeomWithData<G, D> {
    pub geom: G,
    pub data: D,

    pub static fn new(geom: G, data: D): GeomWithData<G, D> {
        return GeomWithData<G, D> { geom: geom, data: data };
    }

    pub fn envelope(): AABB2 {
        return _.geom.envelope();
    }

    pub fn distance2(p: Point2): f64 {
        return _.geom.distance2(p);
    }

    pub fn containsPoint(p: Point2): bool {
        return _.geom.containsPoint(p);
    }
}

/// Caches the precomputed `AABB2` envelope of geometry `G`, mirroring `rstar::primitives::CachedEnvelope<G>`.
pub struct CachedEnvelope<G> {
    pub geom: G,
    pub cached_aabb: AABB2,

    pub static fn new(geom: G): CachedEnvelope<G> {
        return CachedEnvelope<G> {
            geom: geom,
            cached_aabb: geom.envelope(),
        };
    }

    pub fn envelope(): AABB2 {
        return _.cached_aabb;
    }

    pub fn distance2(p: Point2): f64 {
        return _.geom.distance2(p);
    }

    pub fn containsPoint(p: Point2): bool {
        return _.geom.containsPoint(p);
    }
}

/// Lightweight indexed spatial reference carrying an integer `id` and precomputed `AABB2`,
/// mirroring `rstar::primitives::ObjectRef`.
pub struct ObjectRef2 {
    pub id: usize,
    pub aabb: AABB2,

    pub static fn new(id: usize, aabb: AABB2): ObjectRef2 {
        return ObjectRef2 { id: id, aabb: aabb };
    }

    pub fn envelope(): AABB2 {
        return _.aabb;
    }

    pub fn distance2(p: Point2): f64 {
        return _.aabb.distance2(p);
    }

    pub fn containsPoint(p: Point2): bool {
        return _.aabb.containsPoint(p);
    }

    pub fn eql(other: ObjectRef2): bool {
        return _.id == other.id and _.aabb.eql(other.aabb);
    }
}

/// Wrapper adapting a bare `Point2` as an R*-tree object (`envelope()`, `distance2()`, `containsPoint()`).
pub struct PointObject2 {
    pub point: Point2,

    pub static fn new(x: f64, y: f64): PointObject2 {
        return PointObject2 { point: Point2.new(x, y) };
    }

    pub static fn fromPoint(p: Point2): PointObject2 {
        return PointObject2 { point: p };
    }

    pub fn envelope(): AABB2 {
        return AABB2.fromPoint(_.point);
    }

    pub fn distance2(p: Point2): f64 {
        return _.point.distance2(p);
    }

    pub fn containsPoint(p: Point2): bool {
        return _.point.eql(p);
    }

    pub fn eql(other: PointObject2): bool {
        return _.point.eql(other.point);
    }
}

/// Wrapper adapting a bare `Point3` as a 3D R*-tree object.
pub struct PointObject3 {
    pub point: Point3,

    pub static fn new(x: f64, y: f64, z: f64): PointObject3 {
        return PointObject3 { point: Point3.new(x, y, z) };
    }

    pub static fn fromPoint(p: Point3): PointObject3 {
        return PointObject3 { point: p };
    }

    pub fn envelope(): AABB3 {
        return AABB3.fromPoint(_.point);
    }

    pub fn distance2(p: Point3): f64 {
        return _.point.distance2(p);
    }

    pub fn containsPoint(p: Point3): bool {
        return _.point.eql(p);
    }

    pub fn eql(other: PointObject3): bool {
        return _.point.eql(other.point);
    }
}
