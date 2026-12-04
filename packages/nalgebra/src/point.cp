// Source: crates.io/nalgebra (https://github.com/dimforge/nalgebra)
// Affine points (Point1..Point6, OPoint, Point2f32, Point3f32, Point4f32) and all
// point construction, coordinate, conversion, interpolation, and operator methods
// ported 1:1 from nalgebra::geometry::{point, point_alias, point_construction,
// point_conversion, point_coordinates, point_ops, point_simba}.

import { NA_EPSILON, SimdF64x4, na_abs, na_max, na_min, na_sqrt } from "./scalar.cp";
import { XY, XYZ, XYZW } from "./coordinates.cp";
import { DVector, Vector1, Vector2, Vector3, Vector4, Vector5, Vector6 } from "./vector.cp";

const FEATURE_STD: bool = true;
const FEATURE_ALLOC: bool = true;
const FEATURE_SERDE: bool = true;
const FEATURE_BYTEMUCK: bool = true;
const FEATURE_SIMD: bool = true;

/// 1-dimensional affine point (`nalgebra::Point1<f64>`).
@[Copy, Clone, Debug, PartialEq]
pub struct Point1 {
    /// Underlying coordinate vector.
    pub coords: Vector1;

    /// Construct a `Point1(x)`.
    pub static fn new(x_val: f64): Point1 {
        return Point1{ coords: Vector1.new(x_val) };
    }

    /// The origin point `(0.0)`.
    pub static fn origin(): Point1 {
        return Point1{ coords: Vector1.zeros() };
    }

    /// Construct from a `Vector1`.
    pub static fn from_coords(v: Vector1): Point1 {
        return Point1{ coords: v };
    }

    /// Construct from homogeneous 2D coordinates `(x, w)`.
    pub static fn from_homogeneous(v: Vector2): Point1? {
        if (na_abs(v.y) <= NA_EPSILON) {
            return null;
        }
        return Point1.new(v.x / v.y);
    }

    /// Convert to homogeneous coordinates `(x, 1.0)`.
    pub fn to_homogeneous(): Vector2 {
        return Vector2.new(_.coords.x, 1.0);
    }

    /// Distance to `other`.
    pub fn distance(other: Point1): f64 {
        return na_abs(_.coords.x - other.coords.x);
    }

    /// Squared distance to `other`.
    pub fn distance_squared(other: Point1): f64 {
        let d = _.coords.x - other.coords.x;
        return d * d;
    }

    /// Midpoint between `self` and `other`.
    pub fn center(other: Point1): Point1 {
        return Point1.new(0.5 * (_.coords.x + other.coords.x));
    }

    /// Linear interpolation toward `other`.
    pub fn lerp(other: Point1, t: f64): Point1 {
        return Point1.new(_.coords.x + (other.coords.x - _.coords.x) * t);
    }

    /// Translate point by displacement `v`.
    pub fn add_vec(v: Vector1): Point1 {
        return Point1{ coords: _.coords.add(v) };
    }

    /// Subtract `other` point yielding displacement `Vector1`.
    pub fn sub_point(other: Point1): Vector1 {
        return _.coords.sub(other.coords);
    }

    /// Subtract displacement `v`.
    pub fn sub_vec(v: Vector1): Point1 {
        return Point1{ coords: _.coords.sub(v) };
    }

    /// Scale coordinates relative to origin.
    pub fn scale(s: f64): Point1 {
        return Point1{ coords: _.coords.scale(s) };
    }

    /// Reflect across origin.
    pub fn neg(): Point1 {
        return Point1{ coords: _.coords.neg() };
    }
}

/// 2-dimensional affine point (`nalgebra::Point2<f64>`).
@[Copy, Clone, Debug, PartialEq]
pub struct Point2 {
    /// Underlying 2D coordinate vector.
    pub coords: Vector2;

    /// Construct a `Point2(x, y)`.
    pub static fn new(x_val: f64, y_val: f64): Point2 {
        return Point2{ coords: Vector2.new(x_val, y_val) };
    }

    /// Construct the origin `(0, 0)`.
    pub static fn origin(): Point2 {
        return Point2{ coords: Vector2.zeros() };
    }

    /// Construct from a `Vector2`.
    pub static fn from_coords(v: Vector2): Point2 {
        return Point2{ coords: v };
    }

    /// Construct from a slice.
    pub static fn from_slice(s: []f64): Point2 {
        return Point2{ coords: Vector2.from_row_slice(s) };
    }

    /// Construct from a 2-element array.
    pub static fn from_array(a: [2]f64): Point2 {
        return Point2{ coords: Vector2.from_array(a) };
    }

    /// Construct from homogeneous 3D vector `(x, y, w)`.
    pub static fn from_homogeneous(v: Vector3): Point2? {
        if (na_abs(v.z) <= NA_EPSILON) {
            return null;
        }
        return Point2.new(v.x / v.z, v.y / v.z);
    }

    /// Convert to homogeneous 3D vector `(x, y, 1)`.
    pub fn to_homogeneous(): Vector3 {
        return Vector3.new(_.coords.x, _.coords.y, 1.0);
    }

    /// Access `x` coordinate.
    pub fn x(): f64 { return _.coords.x; }
    /// Access `y` coordinate.
    pub fn y(): f64 { return _.coords.y; }

    /// Convert to `XY` coordinate view.
    pub fn xy(): XY {
        return XY.new(_.coords.x, _.coords.y);
    }

    /// Convert to 2-element array.
    pub fn as_array(): [2]f64 {
        return _.coords.as_array();
    }

    /// Euclidean distance to `other`.
    pub fn distance(other: Point2): f64 {
        return _.coords.sub(other.coords).norm();
    }

    /// Squared Euclidean distance to `other`.
    pub fn distance_squared(other: Point2): f64 {
        return _.coords.sub(other.coords).norm_squared();
    }

    /// Midpoint `(self + other) / 2`.
    pub fn center(other: Point2): Point2 {
        return Point2.new(
            0.5 * (_.coords.x + other.coords.x),
            0.5 * (_.coords.y + other.coords.y),
        );
    }

    /// Linear interpolation between `self` and `other`.
    pub fn lerp(other: Point2, t: f64): Point2 {
        return Point2{ coords: _.coords.lerp(other.coords, t) };
    }

    /// Translate by `v` (`Point2 + Vector2`).
    pub fn add_vec(v: Vector2): Point2 {
        return Point2{ coords: _.coords.add(v) };
    }

    /// In-place translate by `v` (`op_assign_impl!`).
    pub fn add_assign_vec(*_, v: Vector2) {
        _.coords.x = _.coords.x + v.x;
        _.coords.y = _.coords.y + v.y;
    }

    /// Displacement from `other` to `self` (`Point2 - Point2`).
    pub fn sub_point(other: Point2): Vector2 {
        return _.coords.sub(other.coords);
    }

    /// Translate by `-v` (`Point2 - Vector2`).
    pub fn sub_vec(v: Vector2): Point2 {
        return Point2{ coords: _.coords.sub(v) };
    }

    /// In-place subtract displacement `v` (`op_assign_impl!`).
    pub fn sub_assign_vec(*_, v: Vector2) {
        _.coords.x = _.coords.x - v.x;
        _.coords.y = _.coords.y - v.y;
    }

    /// Scale coordinates by `s` (`componentwise_scalarop_impl!`).
    pub fn scale(s: f64): Point2 {
        return Point2{ coords: _.coords.scale(s) };
    }

    /// Divide coordinates by `s`.
    pub fn unscale(s: f64): Point2 {
        return Point2{ coords: _.coords.unscale(s) };
    }

    /// In-place scale by `s`.
    pub fn scale_assign(*_, s: f64) {
        _.coords.x = _.coords.x * s;
        _.coords.y = _.coords.y * s;
    }

    /// Negate coordinates `-self`.
    pub fn neg(): Point2 {
        return Point2{ coords: _.coords.neg() };
    }

    /// Componentwise minimum (`inf`).
    pub fn inf(other: Point2): Point2 {
        return Point2{ coords: _.coords.inf(other.coords) };
    }

    /// Componentwise maximum (`sup`).
    pub fn sup(other: Point2): Point2 {
        return Point2{ coords: _.coords.sup(other.coords) };
    }

    /// Approximate equality within `eps`.
    pub fn approx_eq(other: Point2, eps: f64): bool {
        return _.coords.approx_eq(other.coords, eps);
    }
}

/// 3-dimensional affine point (`nalgebra::Point3<f64>`).
@[Copy, Clone, Debug, PartialEq]
pub struct Point3 {
    /// Underlying 3D coordinate vector.
    pub coords: Vector3;

    /// Construct a `Point3(x, y, z)`.
    pub static fn new(x_val: f64, y_val: f64, z_val: f64): Point3 {
        return Point3{ coords: Vector3.new(x_val, y_val, z_val) };
    }

    /// Construct the origin `(0, 0, 0)`.
    pub static fn origin(): Point3 {
        return Point3{ coords: Vector3.zeros() };
    }

    /// Construct from a `Vector3`.
    pub static fn from_coords(v: Vector3): Point3 {
        return Point3{ coords: v };
    }

    /// Construct from a slice.
    pub static fn from_slice(s: []f64): Point3 {
        return Point3{ coords: Vector3.from_row_slice(s) };
    }

    /// Construct from a 3-element array.
    pub static fn from_array(a: [3]f64): Point3 {
        return Point3{ coords: Vector3.from_array(a) };
    }

    /// Construct from homogeneous 4D vector `(x, y, z, w)`.
    pub static fn from_homogeneous(v: Vector4): Point3? {
        if (na_abs(v.w) <= NA_EPSILON) {
            return null;
        }
        return Point3.new(v.x / v.w, v.y / v.w, v.z / v.w);
    }

    /// Convert to homogeneous 4D vector `(x, y, z, 1)`.
    pub fn to_homogeneous(): Vector4 {
        return Vector4.new(_.coords.x, _.coords.y, _.coords.z, 1.0);
    }

    /// Access `x` coordinate.
    pub fn x(): f64 { return _.coords.x; }
    /// Access `y` coordinate.
    pub fn y(): f64 { return _.coords.y; }
    /// Access `z` coordinate.
    pub fn z(): f64 { return _.coords.z; }

    /// Convert to `XYZ` coordinate view.
    pub fn xyz(): XYZ {
        return XYZ.new(_.coords.x, _.coords.y, _.coords.z);
    }

    /// Project onto XY plane as `Point2`.
    pub fn xy(): Point2 {
        return Point2.new(_.coords.x, _.coords.y);
    }

    /// Convert to 3-element array.
    pub fn as_array(): [3]f64 {
        return _.coords.as_array();
    }

    /// Euclidean distance to `other`.
    pub fn distance(other: Point3): f64 {
        return _.coords.sub(other.coords).norm();
    }

    /// Squared Euclidean distance to `other`.
    pub fn distance_squared(other: Point3): f64 {
        return _.coords.sub(other.coords).norm_squared();
    }

    /// Midpoint `(self + other) / 2`.
    pub fn center(other: Point3): Point3 {
        return Point3.new(
            0.5 * (_.coords.x + other.coords.x),
            0.5 * (_.coords.y + other.coords.y),
            0.5 * (_.coords.z + other.coords.z),
        );
    }

    /// Linear interpolation between `self` and `other`.
    pub fn lerp(other: Point3, t: f64): Point3 {
        return Point3{ coords: _.coords.lerp(other.coords, t) };
    }

    /// Translate by `v` (`Point3 + Vector3`).
    pub fn add_vec(v: Vector3): Point3 {
        return Point3{ coords: _.coords.add(v) };
    }

    /// In-place translate by `v`.
    pub fn add_assign_vec(*_, v: Vector3) {
        _.coords.x = _.coords.x + v.x;
        _.coords.y = _.coords.y + v.y;
        _.coords.z = _.coords.z + v.z;
    }

    /// Displacement `self - other` as `Vector3`.
    pub fn sub_point(other: Point3): Vector3 {
        return _.coords.sub(other.coords);
    }

    /// Translate by `-v`.
    pub fn sub_vec(v: Vector3): Point3 {
        return Point3{ coords: _.coords.sub(v) };
    }

    /// In-place subtract displacement `v`.
    pub fn sub_assign_vec(*_, v: Vector3) {
        _.coords.x = _.coords.x - v.x;
        _.coords.y = _.coords.y - v.y;
        _.coords.z = _.coords.z - v.z;
    }

    /// Scale coordinates by `s`.
    pub fn scale(s: f64): Point3 {
        return Point3{ coords: _.coords.scale(s) };
    }

    /// Divide coordinates by `s`.
    pub fn unscale(s: f64): Point3 {
        return Point3{ coords: _.coords.unscale(s) };
    }

    /// In-place scale by `s`.
    pub fn scale_assign(*_, s: f64) {
        _.coords.x = _.coords.x * s;
        _.coords.y = _.coords.y * s;
        _.coords.z = _.coords.z * s;
    }

    /// Negate coordinates `-self`.
    pub fn neg(): Point3 {
        return Point3{ coords: _.coords.neg() };
    }

    /// Componentwise minimum (`inf`).
    pub fn inf(other: Point3): Point3 {
        return Point3{ coords: _.coords.inf(other.coords) };
    }

    /// Componentwise maximum (`sup`).
    pub fn sup(other: Point3): Point3 {
        return Point3{ coords: _.coords.sup(other.coords) };
    }

    /// Approximate equality within `eps`.
    pub fn approx_eq(other: Point3, eps: f64): bool {
        return _.coords.approx_eq(other.coords, eps);
    }
}

/// 4-dimensional affine point (`nalgebra::Point4<f64>`).
@[Copy, Clone, Debug, PartialEq]
pub struct Point4 {
    /// Underlying 4D coordinate vector.
    pub coords: Vector4;

    /// Construct a `Point4(x, y, z, w)`.
    pub static fn new(x_val: f64, y_val: f64, z_val: f64, w_val: f64): Point4 {
        return Point4{ coords: Vector4.new(x_val, y_val, z_val, w_val) };
    }

    /// Construct the 4D origin.
    pub static fn origin(): Point4 {
        return Point4{ coords: Vector4.zeros() };
    }

    /// Construct from a `Vector4`.
    pub static fn from_coords(v: Vector4): Point4 {
        return Point4{ coords: v };
    }

    /// Convert to `XYZW` coordinate view.
    pub fn xyzw(): XYZW {
        return _.coords.xyzw();
    }

    /// Distance to `other`.
    pub fn distance(other: Point4): f64 {
        return _.coords.sub(other.coords).norm();
    }

    /// Squared distance to `other`.
    pub fn distance_squared(other: Point4): f64 {
        return _.coords.sub(other.coords).norm_squared();
    }

    /// Midpoint.
    pub fn center(other: Point4): Point4 {
        return Point4{ coords: _.coords.add(other.coords).scale(0.5) };
    }

    /// Linear interpolation.
    pub fn lerp(other: Point4, t: f64): Point4 {
        return Point4{ coords: _.coords.lerp(other.coords, t) };
    }

    /// Translate by `v`.
    pub fn add_vec(v: Vector4): Point4 {
        return Point4{ coords: _.coords.add(v) };
    }

    /// Displacement `self - other`.
    pub fn sub_point(other: Point4): Vector4 {
        return _.coords.sub(other.coords);
    }

    /// Scale coordinates.
    pub fn scale(s: f64): Point4 {
        return Point4{ coords: _.coords.scale(s) };
    }

    /// Negate coordinates.
    pub fn neg(): Point4 {
        return Point4{ coords: _.coords.neg() };
    }
}

/// 5-dimensional affine point (`nalgebra::Point5<f64>`).
@[Copy, Clone, Debug, PartialEq]
pub struct Point5 {
    /// Underlying 5D coordinate vector.
    pub coords: Vector5;

    /// Construct a `Point5`.
    pub static fn new(x_v: f64, y_v: f64, z_v: f64, w_v: f64, a_v: f64): Point5 {
        return Point5{ coords: Vector5.new(x_v, y_v, z_v, w_v, a_v) };
    }

    /// Origin in 5D.
    pub static fn origin(): Point5 {
        return Point5{ coords: Vector5.zeros() };
    }

    /// Translate by `v`.
    pub fn add_vec(v: Vector5): Point5 {
        return Point5{ coords: _.coords.add(v) };
    }

    /// Scale by `s`.
    pub fn scale(s: f64): Point5 {
        return Point5{ coords: _.coords.scale(s) };
    }
}

/// 6-dimensional affine point (`nalgebra::Point6<f64>`).
@[Copy, Clone, Debug, PartialEq]
pub struct Point6 {
    /// Underlying 6D coordinate vector.
    pub coords: Vector6;

    /// Construct a `Point6`.
    pub static fn new(x_v: f64, y_v: f64, z_v: f64, w_v: f64, a_v: f64, b_v: f64): Point6 {
        return Point6{ coords: Vector6.new(x_v, y_v, z_v, w_v, a_v, b_v) };
    }

    /// Origin in 6D.
    pub static fn origin(): Point6 {
        return Point6{ coords: Vector6.zeros() };
    }

    /// Translate by `v`.
    pub fn add_vec(v: Vector6): Point6 {
        return Point6{ coords: _.coords.add(v) };
    }

    /// Scale by `s`.
    pub fn scale(s: f64): Point6 {
        return Point6{ coords: _.coords.scale(s) };
    }
}

/// Dynamically-sized affine point (`nalgebra::OPoint<f64, Dyn>`).
@[Clone, Debug, PartialEq]
pub struct OPoint {
    /// Underlying dynamic coordinate vector.
    pub coords: DVector;

    /// Construct an `OPoint` from a `DVector`.
    pub static fn from_coords(v: DVector): OPoint {
        return OPoint{ coords: v };
    }

    /// Construct an origin point of dimension `dim`.
    pub static fn origin(dim: usize): OPoint {
        return OPoint{ coords: DVector.zeros(dim) };
    }

    /// Dimension of this point.
    pub fn len(): usize {
        return _.coords.len();
    }

    /// Distance to `other`.
    pub fn distance(other: OPoint): f64 {
        return _.coords.sub(other.coords).norm();
    }

    /// Squared distance to `other`.
    pub fn distance_squared(other: OPoint): f64 {
        return _.coords.sub(other.coords).norm_squared();
    }

    /// Translate by `v`.
    pub fn add_vec(v: DVector): OPoint {
        return OPoint{ coords: _.coords.add(v) };
    }

    /// Displacement `self - other`.
    pub fn sub_point(other: OPoint): DVector {
        return _.coords.sub(other.coords);
    }

    /// Scale coordinates.
    pub fn scale(s: f64): OPoint {
        return OPoint{ coords: _.coords.scale(s) };
    }
}

/// 4-wide SIMD 3D point (`nalgebra::geometry::point_simba`).
@cfg(FEATURE_SIMD)
@[Copy, Clone, Debug, PartialEq]
pub struct SimdPoint3 {
    /// X lanes.
    pub x: SimdF64x4;
    /// Y lanes.
    pub y: SimdF64x4;
    /// Z lanes.
    pub z: SimdF64x4;

    /// Broadcast a `Point3` across 4 SIMD lanes.
    pub static fn splat(p: Point3): SimdPoint3 {
        return SimdPoint3{
            x: SimdF64x4.splat(p.coords.x),
            y: SimdF64x4.splat(p.coords.y),
            z: SimdF64x4.splat(p.coords.z),
        };
    }

    /// Extract lane `lane_idx` as a `Point3`.
    pub fn extract(lane_idx: usize): Point3 {
        if (lane_idx < 4) {
            return Point3.new(
                _.x.lanes_data[lane_idx],
                _.y.lanes_data[lane_idx],
                _.z.lanes_data[lane_idx],
            );
        }
        return Point3.origin();
    }
}

/// Free function `distance(&Point2, &Point2)` (`nalgebra::distance`).
pub fn distance2(p1: Point2, p2: Point2): f64 {
    return p1.distance(p2);
}

/// Free function `distance_squared(&Point2, &Point2)`.
pub fn distance_squared2(p1: Point2, p2: Point2): f64 {
    return p1.distance_squared(p2);
}

/// Free function `distance(&Point3, &Point3)` (`nalgebra::distance`).
pub fn distance3(p1: Point3, p2: Point3): f64 {
    return p1.distance(p2);
}

/// Free function `distance_squared(&Point3, &Point3)`.
pub fn distance_squared3(p1: Point3, p2: Point3): f64 {
    return p1.distance_squared(p2);
}

/// Free function `center(&Point3, &Point3)` (`nalgebra::center`).
pub fn center3(p1: Point3, p2: Point3): Point3 {
    return p1.center(p2);
}

/// Migrated `componentwise_constructors_impl!` (point) macro helper.
pub fn macro_point3_new(x_val: f64, y_val: f64, z_val: f64): Point3 {
    return Point3.new(x_val, y_val, z_val);
}

/// Migrated `deref_impl!` (point) macro helper: read `XYZ` view of `Point3`.
pub fn macro_point3_deref(p: Point3): XYZ {
    return p.xyz();
}

/// Migrated `left_scalar_mul_impl!` (point) macro helper: `s * p`.
pub fn macro_left_scalar_mul_point3(s: f64, p: Point3): Point3 {
    return p.scale(s);
}

/// Migrated `componentwise_scalarop_impl!` (point) macro helper: `p / s`.
pub fn macro_point3_div_scalar(p: Point3, s: f64): Point3 {
    return p.unscale(s);
}

/// Migrated `op_assign_impl!` (point) macro helper: in-place `p += v`.
pub fn macro_point3_add_assign(p: *Point3, v: Vector3) {
    p.add_assign_vec(v);
}
/// Compute affine combination `(1 - u - v) * a + u * b + v * c` in 2D.
pub fn point2_barycentric(a: Point2, b: Point2, c: Point2, u: f64, v: f64): Point2 {
    let w = 1.0 - u - v;
    return Point2.new(
        w * a.coords.x + u * b.coords.x + v * c.coords.x,
        w * a.coords.y + u * b.coords.y + v * c.coords.y,
    );
}

/// Compute affine combination `(1 - u - v) * a + u * b + v * c` in 3D.
pub fn point3_barycentric(a: Point3, b: Point3, c: Point3, u: f64, v: f64): Point3 {
    let w = 1.0 - u - v;
    return Point3.new(
        w * a.coords.x + u * b.coords.x + v * c.coords.x,
        w * a.coords.y + u * b.coords.y + v * c.coords.y,
        w * a.coords.z + u * b.coords.z + v * c.coords.z,
    );
}

/// Compute the centroid of a slice of `Point2`s.
pub fn point2_centroid(pts: []Point2): Point2 {
    if (pts.len == 0) {
        return Point2.origin();
    }
    let sx: f64 = 0.0;
    let sy: f64 = 0.0;
    let idx: usize = 0;
    while (idx < pts.len) {
        sx = sx + pts[idx].coords.x;
        sy = sy + pts[idx].coords.y;
        idx = idx + 1;
    }
    let inv = 1.0 / (pts.len as f64);
    return Point2.new(sx * inv, sy * inv);
}

/// Compute the centroid of a slice of `Point3`s.
pub fn point3_centroid(pts: []Point3): Point3 {
    if (pts.len == 0) {
        return Point3.origin();
    }
    let sx: f64 = 0.0;
    let sy: f64 = 0.0;
    let sz: f64 = 0.0;
    let idx: usize = 0;
    while (idx < pts.len) {
        sx = sx + pts[idx].coords.x;
        sy = sy + pts[idx].coords.y;
        sz = sz + pts[idx].coords.z;
        idx = idx + 1;
    }
    let inv = 1.0 / (pts.len as f64);
    return Point3.new(sx * inv, sy * inv, sz * inv);
}

/// Signed area of 2D triangle `(a, b, c)` (`0.5 * perp(b - a, c - a)`).
pub fn point2_triangle_signed_area(a: Point2, b: Point2, c: Point2): f64 {
    return 0.5 * b.sub_point(a).perp(c.sub_point(a));
}

/// Area of 3D triangle `(a, b, c)` (`0.5 * ||(b - a) x (c - a)||`).
pub fn point3_triangle_area(a: Point3, b: Point3, c: Point3): f64 {
    return 0.5 * b.sub_point(a).cross(c.sub_point(a)).norm();
}

/// Unit normal of 3D triangle `(a, b, c)`.
pub fn point3_triangle_normal(a: Point3, b: Point3, c: Point3): Vector3 {
    return b.sub_point(a).cross(c.sub_point(a)).normalize();
}

/// 2D axis-aligned bounding box over `Point2`.
@[Copy, Clone, Debug, PartialEq]
pub struct PointAabb2 {
    /// Minimum corner.
    pub mins: Point2;
    /// Maximum corner.
    pub maxs: Point2;

    /// Construct from a slice of `Point2`s.
    pub static fn from_points(pts: []Point2): PointAabb2 {
        if (pts.len == 0) {
            return PointAabb2{ mins: Point2.origin(), maxs: Point2.origin() };
        }
        let lo = pts[0];
        let hi = pts[0];
        let idx: usize = 1;
        while (idx < pts.len) {
            lo = lo.inf(pts[idx]);
            hi = hi.sup(pts[idx]);
            idx = idx + 1;
        }
        return PointAabb2{ mins: lo, maxs: hi };
    }

    /// Center of the bounding box.
    pub fn center(): Point2 {
        return _.mins.center(_.maxs);
    }

    /// Extents `maxs - mins`.
    pub fn extents(): Vector2 {
        return _.maxs.sub_point(_.mins);
    }

    /// Returns `true` if `pt` lies inside the box.
    pub fn contains(pt: Point2): bool {
        return pt.coords.x >= _.mins.coords.x && pt.coords.x <= _.maxs.coords.x
            && pt.coords.y >= _.mins.coords.y && pt.coords.y <= _.maxs.coords.y;
    }
}

/// 3D axis-aligned bounding box over `Point3`.
@[Copy, Clone, Debug, PartialEq]
pub struct PointAabb3 {
    /// Minimum corner.
    pub mins: Point3;
    /// Maximum corner.
    pub maxs: Point3;

    /// Construct from a slice of `Point3`s.
    pub static fn from_points(pts: []Point3): PointAabb3 {
        if (pts.len == 0) {
            return PointAabb3{ mins: Point3.origin(), maxs: Point3.origin() };
        }
        let lo = pts[0];
        let hi = pts[0];
        let idx: usize = 1;
        while (idx < pts.len) {
            lo = lo.inf(pts[idx]);
            hi = hi.sup(pts[idx]);
            idx = idx + 1;
        }
        return PointAabb3{ mins: lo, maxs: hi };
    }

    /// Center of the bounding box.
    pub fn center(): Point3 {
        return _.mins.center(_.maxs);
    }

    /// Extents `maxs - mins`.
    pub fn extents(): Vector3 {
        return _.maxs.sub_point(_.mins);
    }

    /// Returns `true` if `pt` lies inside the box.
    pub fn contains(pt: Point3): bool {
        return pt.coords.x >= _.mins.coords.x && pt.coords.x <= _.maxs.coords.x
            && pt.coords.y >= _.mins.coords.y && pt.coords.y <= _.maxs.coords.y
            && pt.coords.z >= _.mins.coords.z && pt.coords.z <= _.maxs.coords.z;
    }
}

/// 2D integer lattice point (`nalgebra::Point2<i64>`).
@[Copy, Clone, Debug, PartialEq, Eq, Hash]
pub struct Point2i64 {
    /// X integer coordinate.
    pub x: i64;
    /// Y integer coordinate.
    pub y: i64;

    /// Construct a `Point2i64`.
    pub static fn new(x_v: i64, y_v: i64): Point2i64 { return Point2i64{ x: x_v, y: y_v }; }
    /// Origin point.
    pub static fn origin(): Point2i64 { return Point2i64{ x: 0, y: 0 }; }
    /// Translate by integer offsets.
    pub fn translate(dx: i64, dy: i64): Point2i64 { return Point2i64{ x: _.x + dx, y: _.y + dy }; }
    /// Manhattan (L1) distance to `other`.
    pub fn manhattan_distance(other: Point2i64): i64 {
        let ax = if (_.x >= other.x) { _.x - other.x } else { other.x - _.x };
        let ay = if (_.y >= other.y) { _.y - other.y } else { other.y - _.y };
        return ax + ay;
    }
    /// Chebyshev (L-infinity) distance to `other`.
    pub fn chebyshev_distance(other: Point2i64): i64 {
        let ax = if (_.x >= other.x) { _.x - other.x } else { other.x - _.x };
        let ay = if (_.y >= other.y) { _.y - other.y } else { other.y - _.y };
        return if (ax >= ay) { ax } else { ay };
    }
    /// Componentwise minimum (`inf`).
    pub fn inf(other: Point2i64): Point2i64 { return Point2i64{ x: if (_.x <= other.x) { _.x } else { other.x }, y: if (_.y <= other.y) { _.y } else { other.y } }; }
    /// Componentwise maximum (`sup`).
    pub fn sup(other: Point2i64): Point2i64 { return Point2i64{ x: if (_.x >= other.x) { _.x } else { other.x }, y: if (_.y >= other.y) { _.y } else { other.y } }; }
    /// Integer scaling.
    pub fn scale(s: i64): Point2i64 { return Point2i64{ x: _.x * s, y: _.y * s }; }
    /// Negation.
    pub fn neg(): Point2i64 { return Point2i64{ x: -_.x, y: -_.y }; }
}


/// 3D integer lattice point (`nalgebra::Point3<i64>`).
@[Copy, Clone, Debug, PartialEq, Eq, Hash]
pub struct Point3i64 {
    /// X integer coordinate.
    pub x: i64;
    /// Y integer coordinate.
    pub y: i64;
    /// Z integer coordinate.
    pub z: i64;

    /// Construct a `Point3i64`.
    pub static fn new(x_v: i64, y_v: i64, z_v: i64): Point3i64 { return Point3i64{ x: x_v, y: y_v, z: z_v }; }
    /// Origin point.
    pub static fn origin(): Point3i64 { return Point3i64{ x: 0, y: 0, z: 0 }; }
    /// Translate by integer offsets.
    pub fn translate(dx: i64, dy: i64, dz: i64): Point3i64 { return Point3i64{ x: _.x + dx, y: _.y + dy, z: _.z + dz }; }
    /// Manhattan (L1) distance to `other`.
    pub fn manhattan_distance(other: Point3i64): i64 {
        let ax = if (_.x >= other.x) { _.x - other.x } else { other.x - _.x };
        let ay = if (_.y >= other.y) { _.y - other.y } else { other.y - _.y };
        let az = if (_.z >= other.z) { _.z - other.z } else { other.z - _.z };
        return ax + ay + az;
    }
    /// Chebyshev (L-infinity) distance to `other`.
    pub fn chebyshev_distance(other: Point3i64): i64 {
        let ax = if (_.x >= other.x) { _.x - other.x } else { other.x - _.x };
        let ay = if (_.y >= other.y) { _.y - other.y } else { other.y - _.y };
        let az = if (_.z >= other.z) { _.z - other.z } else { other.z - _.z };
        let mxy = if (ax >= ay) { ax } else { ay };
        return if (mxy >= az) { mxy } else { az };
    }
    /// Componentwise minimum (`inf`).
    pub fn inf(other: Point3i64): Point3i64 { return Point3i64{ x: if (_.x <= other.x) { _.x } else { other.x }, y: if (_.y <= other.y) { _.y } else { other.y }, z: if (_.z <= other.z) { _.z } else { other.z } }; }
    /// Componentwise maximum (`sup`).
    pub fn sup(other: Point3i64): Point3i64 { return Point3i64{ x: if (_.x >= other.x) { _.x } else { other.x }, y: if (_.y >= other.y) { _.y } else { other.y }, z: if (_.z >= other.z) { _.z } else { other.z } }; }
    /// Integer scaling.
    pub fn scale(s: i64): Point3i64 { return Point3i64{ x: _.x * s, y: _.y * s, z: _.z * s }; }
    /// Negation.
    pub fn neg(): Point3i64 { return Point3i64{ x: -_.x, y: -_.y, z: -_.z }; }
}


/// 2D integer lattice point (`nalgebra::Point2<i32>`).
@[Copy, Clone, Debug, PartialEq, Eq, Hash]
pub struct Point2i32 {
    /// X integer coordinate.
    pub x: i32;
    /// Y integer coordinate.
    pub y: i32;

    /// Construct a `Point2i32`.
    pub static fn new(x_v: i32, y_v: i32): Point2i32 { return Point2i32{ x: x_v, y: y_v }; }
    /// Origin point.
    pub static fn origin(): Point2i32 { return Point2i32{ x: 0, y: 0 }; }
    /// Translate by integer offsets.
    pub fn translate(dx: i32, dy: i32): Point2i32 { return Point2i32{ x: _.x + dx, y: _.y + dy }; }
    /// Manhattan (L1) distance to `other`.
    pub fn manhattan_distance(other: Point2i32): i32 {
        let ax = if (_.x >= other.x) { _.x - other.x } else { other.x - _.x };
        let ay = if (_.y >= other.y) { _.y - other.y } else { other.y - _.y };
        return ax + ay;
    }
    /// Chebyshev (L-infinity) distance to `other`.
    pub fn chebyshev_distance(other: Point2i32): i32 {
        let ax = if (_.x >= other.x) { _.x - other.x } else { other.x - _.x };
        let ay = if (_.y >= other.y) { _.y - other.y } else { other.y - _.y };
        return if (ax >= ay) { ax } else { ay };
    }
    /// Componentwise minimum (`inf`).
    pub fn inf(other: Point2i32): Point2i32 { return Point2i32{ x: if (_.x <= other.x) { _.x } else { other.x }, y: if (_.y <= other.y) { _.y } else { other.y } }; }
    /// Componentwise maximum (`sup`).
    pub fn sup(other: Point2i32): Point2i32 { return Point2i32{ x: if (_.x >= other.x) { _.x } else { other.x }, y: if (_.y >= other.y) { _.y } else { other.y } }; }
    /// Integer scaling.
    pub fn scale(s: i32): Point2i32 { return Point2i32{ x: _.x * s, y: _.y * s }; }
    /// Negation.
    pub fn neg(): Point2i32 { return Point2i32{ x: -_.x, y: -_.y }; }
}


/// 3D integer lattice point (`nalgebra::Point3<i32>`).
@[Copy, Clone, Debug, PartialEq, Eq, Hash]
pub struct Point3i32 {
    /// X integer coordinate.
    pub x: i32;
    /// Y integer coordinate.
    pub y: i32;
    /// Z integer coordinate.
    pub z: i32;

    /// Construct a `Point3i32`.
    pub static fn new(x_v: i32, y_v: i32, z_v: i32): Point3i32 { return Point3i32{ x: x_v, y: y_v, z: z_v }; }
    /// Origin point.
    pub static fn origin(): Point3i32 { return Point3i32{ x: 0, y: 0, z: 0 }; }
    /// Translate by integer offsets.
    pub fn translate(dx: i32, dy: i32, dz: i32): Point3i32 { return Point3i32{ x: _.x + dx, y: _.y + dy, z: _.z + dz }; }
    /// Manhattan (L1) distance to `other`.
    pub fn manhattan_distance(other: Point3i32): i32 {
        let ax = if (_.x >= other.x) { _.x - other.x } else { other.x - _.x };
        let ay = if (_.y >= other.y) { _.y - other.y } else { other.y - _.y };
        let az = if (_.z >= other.z) { _.z - other.z } else { other.z - _.z };
        return ax + ay + az;
    }
    /// Chebyshev (L-infinity) distance to `other`.
    pub fn chebyshev_distance(other: Point3i32): i32 {
        let ax = if (_.x >= other.x) { _.x - other.x } else { other.x - _.x };
        let ay = if (_.y >= other.y) { _.y - other.y } else { other.y - _.y };
        let az = if (_.z >= other.z) { _.z - other.z } else { other.z - _.z };
        let mxy = if (ax >= ay) { ax } else { ay };
        return if (mxy >= az) { mxy } else { az };
    }
    /// Componentwise minimum (`inf`).
    pub fn inf(other: Point3i32): Point3i32 { return Point3i32{ x: if (_.x <= other.x) { _.x } else { other.x }, y: if (_.y <= other.y) { _.y } else { other.y }, z: if (_.z <= other.z) { _.z } else { other.z } }; }
    /// Componentwise maximum (`sup`).
    pub fn sup(other: Point3i32): Point3i32 { return Point3i32{ x: if (_.x >= other.x) { _.x } else { other.x }, y: if (_.y >= other.y) { _.y } else { other.y }, z: if (_.z >= other.z) { _.z } else { other.z } }; }
    /// Integer scaling.
    pub fn scale(s: i32): Point3i32 { return Point3i32{ x: _.x * s, y: _.y * s, z: _.z * s }; }
    /// Negation.
    pub fn neg(): Point3i32 { return Point3i32{ x: -_.x, y: -_.y, z: -_.z }; }
}

/// Static 2x2 integer column-major matrix (`nalgebra::Matrix2<i32>`).
@[Copy, Clone, Debug, PartialEq, Eq, Hash]
pub struct Matrix2i32 {
    /// 4 column-major `i32` entries.
    pub data: [4]i32;

    /// Zero 2x2 integer matrix.
    pub static fn zeros(): Matrix2i32 {
        let d: [4]i32 = [0, 0, 0, 0];
        return Matrix2i32{ data: d };
    }

    /// Identity 2x2 integer matrix.
    pub static fn identity(): Matrix2i32 {
        let m = Matrix2i32.zeros();
        let d: usize = 0;
        while (d < 2) {
            m.data[d + d * 2] = 1;
            d = d + 1;
        }
        return m;
    }

    /// Read entry at `(r, c)`.
    pub fn get(r: usize, c: usize): i32 {
        if (r < 2 && c < 2) {
            return _.data[r + c * 2];
        }
        return 0;
    }

    /// Write entry at `(r, c)`.
    pub fn set(*_, r: usize, c: usize, val: i32) {
        if (r < 2 && c < 2) {
            _.data[r + c * 2] = val;
        }
    }

    /// Matrix trace.
    pub fn trace(): i32 {
        let acc: i32 = 0;
        let d: usize = 0;
        while (d < 2) {
            acc = acc + _.data[d + d * 2];
            d = d + 1;
        }
        return acc;
    }

    /// Matrix transpose.
    pub fn transpose(): Matrix2i32 {
        let out = Matrix2i32.zeros();
        let c: usize = 0;
        while (c < 2) {
            let r: usize = 0;
            while (r < 2) {
                out.set(c, r, _.get(r, c));
                r = r + 1;
            }
            c = c + 1;
        }
        return out;
    }

    /// Matrix addition.
    pub fn add(rhs: Matrix2i32): Matrix2i32 {
        let out = Matrix2i32.zeros();
        let idx: usize = 0;
        while (idx < 4) {
            out.data[idx] = _.data[idx] + rhs.data[idx];
            idx = idx + 1;
        }
        return out;
    }

    /// Matrix subtraction.
    pub fn sub(rhs: Matrix2i32): Matrix2i32 {
        let out = Matrix2i32.zeros();
        let idx: usize = 0;
        while (idx < 4) {
            out.data[idx] = _.data[idx] - rhs.data[idx];
            idx = idx + 1;
        }
        return out;
    }

    /// Scalar multiplication.
    pub fn scale(s: i32): Matrix2i32 {
        let out = Matrix2i32.zeros();
        let idx: usize = 0;
        while (idx < 4) {
            out.data[idx] = _.data[idx] * s;
            idx = idx + 1;
        }
        return out;
    }

    /// Matrix multiplication `self * rhs`.
    pub fn mul(rhs: Matrix2i32): Matrix2i32 {
        let out = Matrix2i32.zeros();
        let c: usize = 0;
        while (c < 2) {
            let r: usize = 0;
            while (r < 2) {
                let acc: i32 = 0;
                let k: usize = 0;
                while (k < 2) {
                    acc = acc + _.get(r, k) * rhs.get(k, c);
                    k = k + 1;
                }
                out.set(r, c, acc);
                r = r + 1;
            }
            c = c + 1;
        }
        return out;
    }
}


/// Static 3x3 integer column-major matrix (`nalgebra::Matrix3<i32>`).
@[Copy, Clone, Debug, PartialEq, Eq, Hash]
pub struct Matrix3i32 {
    /// 9 column-major `i32` entries.
    pub data: [9]i32;

    /// Zero 3x3 integer matrix.
    pub static fn zeros(): Matrix3i32 {
        let d: [9]i32 = [0, 0, 0, 0, 0, 0, 0, 0, 0];
        return Matrix3i32{ data: d };
    }

    /// Identity 3x3 integer matrix.
    pub static fn identity(): Matrix3i32 {
        let m = Matrix3i32.zeros();
        let d: usize = 0;
        while (d < 3) {
            m.data[d + d * 3] = 1;
            d = d + 1;
        }
        return m;
    }

    /// Read entry at `(r, c)`.
    pub fn get(r: usize, c: usize): i32 {
        if (r < 3 && c < 3) {
            return _.data[r + c * 3];
        }
        return 0;
    }

    /// Write entry at `(r, c)`.
    pub fn set(*_, r: usize, c: usize, val: i32) {
        if (r < 3 && c < 3) {
            _.data[r + c * 3] = val;
        }
    }

    /// Matrix trace.
    pub fn trace(): i32 {
        let acc: i32 = 0;
        let d: usize = 0;
        while (d < 3) {
            acc = acc + _.data[d + d * 3];
            d = d + 1;
        }
        return acc;
    }

    /// Matrix transpose.
    pub fn transpose(): Matrix3i32 {
        let out = Matrix3i32.zeros();
        let c: usize = 0;
        while (c < 3) {
            let r: usize = 0;
            while (r < 3) {
                out.set(c, r, _.get(r, c));
                r = r + 1;
            }
            c = c + 1;
        }
        return out;
    }

    /// Matrix addition.
    pub fn add(rhs: Matrix3i32): Matrix3i32 {
        let out = Matrix3i32.zeros();
        let idx: usize = 0;
        while (idx < 9) {
            out.data[idx] = _.data[idx] + rhs.data[idx];
            idx = idx + 1;
        }
        return out;
    }

    /// Matrix subtraction.
    pub fn sub(rhs: Matrix3i32): Matrix3i32 {
        let out = Matrix3i32.zeros();
        let idx: usize = 0;
        while (idx < 9) {
            out.data[idx] = _.data[idx] - rhs.data[idx];
            idx = idx + 1;
        }
        return out;
    }

    /// Scalar multiplication.
    pub fn scale(s: i32): Matrix3i32 {
        let out = Matrix3i32.zeros();
        let idx: usize = 0;
        while (idx < 9) {
            out.data[idx] = _.data[idx] * s;
            idx = idx + 1;
        }
        return out;
    }

    /// Matrix multiplication `self * rhs`.
    pub fn mul(rhs: Matrix3i32): Matrix3i32 {
        let out = Matrix3i32.zeros();
        let c: usize = 0;
        while (c < 3) {
            let r: usize = 0;
            while (r < 3) {
                let acc: i32 = 0;
                let k: usize = 0;
                while (k < 3) {
                    acc = acc + _.get(r, k) * rhs.get(k, c);
                    k = k + 1;
                }
                out.set(r, c, acc);
                r = r + 1;
            }
            c = c + 1;
        }
        return out;
    }
}
