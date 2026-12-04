// Source: crates.io/nalgebra (https://github.com/dimforge/nalgebra)
// Direct Similarities (Similarity2, Similarity3, SimilarityMatrix2, SimilarityMatrix3)
// ported 1:1 from nalgebra::geometry::{similarity, similarity_alias,
// similarity_construction, similarity_conversion, similarity_ops, similarity_simba}.

import { NA_EPSILON, na_abs } from "./scalar.cp";
import { Vector2, Vector3 } from "./vector.cp";
import { Matrix3, Matrix4 } from "./matrix_static.cp";
import { Point2, Point3 } from "./point.cp";
import { Translation2, Translation3 } from "./translation_scale.cp";
import { Rotation2, Rotation3 } from "./rotation.cp";
import { UnitQuaternion } from "./quaternion.cp";
import { UnitComplex } from "./unit_complex.cp";
import { Isometry2, Isometry3, IsometryMatrix2, IsometryMatrix3 } from "./isometry.cp";

const FEATURE_STD: bool = true;
const FEATURE_ALLOC: bool = true;
const FEATURE_SERDE: bool = true;
const FEATURE_BYTEMUCK: bool = true;

/// 2D direct similarity (uniform scaling, followed by rotation and translation)
/// (`nalgebra::Similarity2<f64>`).
@[Copy, Clone, Debug, PartialEq]
pub struct Similarity2 {
    /// Underlying 2D direct isometry.
    pub isometry: Isometry2;
    /// Uniform non-zero scale factor.
    pub scaling_val: f64;

    /// Identity 2D similarity.
    pub static fn identity(): Similarity2 {
        return Similarity2{ isometry: Isometry2.identity(), scaling_val: 1.0 };
    }

    /// Construct from translation `t`, angle `ang`, and uniform scale `s` (`Similarity2::new`).
    pub static fn new(t: Vector2, ang: f64, s: f64): Similarity2 {
        return Similarity2{ isometry: Isometry2.new(t, ang), scaling_val: s };
    }

    /// Construct from `Isometry2` and scale factor `s` (`from_isometry`).
    pub static fn from_isometry(iso: Isometry2, s: f64): Similarity2 {
        return Similarity2{ isometry: iso, scaling_val: s };
    }

    /// Construct from `Translation2`, `UnitComplex`, and uniform scale `s` (`from_parts`).
    pub static fn from_parts(t: Translation2, r: UnitComplex, s: f64): Similarity2 {
        return Similarity2{ isometry: Isometry2.from_parts(t, r), scaling_val: s };
    }

    /// Construct a pure uniform scaling similarity (`from_scaling`).
    pub static fn from_scaling(s: f64): Similarity2 {
        return Similarity2{ isometry: Isometry2.identity(), scaling_val: s };
    }

    /// Return the uniform scale factor (`scaling`).
    pub fn scaling(): f64 {
        return _.scaling_val;
    }

    /// Set the uniform scale factor (`set_scaling`).
    pub fn set_scaling(*_, s: f64) {
        _.scaling_val = s;
    }

    /// Multiply scaling factor in place (`prepend_scaling_mut`).
    pub fn prepend_scaling_mut(*_, s: f64) {
        _.scaling_val = _.scaling_val * s;
    }

    /// Append uniform scaling in place (`append_scaling_mut`).
    pub fn append_scaling_mut(*_, s: f64) {
        _.scaling_val = _.scaling_val * s;
        _.isometry.translation.vector = _.isometry.translation.vector.scale(s);
    }

    /// Inverse similarity.
    pub fn inverse(): Similarity2 {
        let inv_s = if (na_abs(_.scaling_val) <= NA_EPSILON) { 1.0 } else { 1.0 / _.scaling_val };
        let r_inv = _.isometry.rotation.inverse();
        let t_inv = r_inv.transform_vector(_.isometry.translation.vector.neg()).scale(inv_s);
        return Similarity2{
            isometry: Isometry2.from_parts(Translation2.from_vector(t_inv), r_inv),
            scaling_val: inv_s,
        };
    }

    /// Compose `self * rhs`.
    pub fn mul(rhs: Similarity2): Similarity2 {
        let t = _.isometry.translation.vector.add(
            _.isometry.rotation.transform_vector(rhs.isometry.translation.vector).scale(_.scaling_val),
        );
        let r = _.isometry.rotation.mul(rhs.isometry.rotation);
        return Similarity2{
            isometry: Isometry2.from_parts(Translation2.from_vector(t), r),
            scaling_val: _.scaling_val * rhs.scaling_val,
        };
    }

    /// Compose `self * rhs^-1`.
    pub fn div(rhs: Similarity2): Similarity2 {
        return _.mul(rhs.inverse());
    }

    /// Transform a `Point2`.
    pub fn transform_point(pt: Point2): Point2 {
        let scaled = Point2.from_coords(pt.coords.scale(_.scaling_val));
        return _.isometry.transform_point(scaled);
    }

    /// Inverse-transform a `Point2`.
    pub fn inverse_transform_point(pt: Point2): Point2 {
        let inv_s = if (na_abs(_.scaling_val) <= NA_EPSILON) { 1.0 } else { 1.0 / _.scaling_val };
        let p = _.isometry.inverse_transform_point(pt);
        return Point2.from_coords(p.coords.scale(inv_s));
    }

    /// Transform a `Vector2`.
    pub fn transform_vector(v: Vector2): Vector2 {
        return _.isometry.transform_vector(v.scale(_.scaling_val));
    }

    /// Inverse-transform a `Vector2`.
    pub fn inverse_transform_vector(v: Vector2): Vector2 {
        let inv_s = if (na_abs(_.scaling_val) <= NA_EPSILON) { 1.0 } else { 1.0 / _.scaling_val };
        return _.isometry.inverse_transform_vector(v).scale(inv_s);
    }

    /// Convert to 3x3 homogeneous matrix (`to_homogeneous`).
    pub fn to_homogeneous(): Matrix3 {
        let out = _.isometry.to_homogeneous();
        out.set(0, 0, out.get(0, 0) * _.scaling_val);
        out.set(1, 0, out.get(1, 0) * _.scaling_val);
        out.set(0, 1, out.get(0, 1) * _.scaling_val);
        out.set(1, 1, out.get(1, 1) * _.scaling_val);
        return out;
    }

    /// Approximate equality within `eps`.
    pub fn approx_eq(other: Similarity2, eps: f64): bool {
        return _.isometry.approx_eq(other.isometry, eps)
            && na_abs(_.scaling_val - other.scaling_val) <= eps;
    }
}

/// 3D direct similarity (uniform scaling, followed by rotation and translation)
/// (`nalgebra::Similarity3<f64>`).
@[Copy, Clone, Debug, PartialEq]
pub struct Similarity3 {
    /// Underlying 3D direct isometry.
    pub isometry: Isometry3;
    /// Uniform non-zero scale factor.
    pub scaling_val: f64;

    /// Identity 3D similarity.
    pub static fn identity(): Similarity3 {
        return Similarity3{ isometry: Isometry3.identity(), scaling_val: 1.0 };
    }

    /// Construct from translation `t`, scaled axis `axisangle`, and scale `s` (`Similarity3::new`).
    pub static fn new(t: Vector3, axisangle: Vector3, s: f64): Similarity3 {
        return Similarity3{ isometry: Isometry3.new(t, axisangle), scaling_val: s };
    }

    /// Construct from `Isometry3` and scale `s` (`from_isometry`).
    pub static fn from_isometry(iso: Isometry3, s: f64): Similarity3 {
        return Similarity3{ isometry: iso, scaling_val: s };
    }

    /// Construct from `Translation3`, `UnitQuaternion`, and scale `s` (`from_parts`).
    pub static fn from_parts(t: Translation3, r: UnitQuaternion, s: f64): Similarity3 {
        return Similarity3{ isometry: Isometry3.from_parts(t, r), scaling_val: s };
    }

    /// Construct pure uniform scaling similarity (`from_scaling`).
    pub static fn from_scaling(s: f64): Similarity3 {
        return Similarity3{ isometry: Isometry3.identity(), scaling_val: s };
    }

    /// Return the uniform scale factor.
    pub fn scaling(): f64 {
        return _.scaling_val;
    }

    /// Set the uniform scale factor.
    pub fn set_scaling(*_, s: f64) {
        _.scaling_val = s;
    }

    /// Prepend uniform scaling in place.
    pub fn prepend_scaling_mut(*_, s: f64) {
        _.scaling_val = _.scaling_val * s;
    }

    /// Append uniform scaling in place.
    pub fn append_scaling_mut(*_, s: f64) {
        _.scaling_val = _.scaling_val * s;
        _.isometry.translation.vector = _.isometry.translation.vector.scale(s);
    }

    /// Inverse similarity.
    pub fn inverse(): Similarity3 {
        let inv_s = if (na_abs(_.scaling_val) <= NA_EPSILON) { 1.0 } else { 1.0 / _.scaling_val };
        let r_inv = _.isometry.rotation.inverse();
        let t_inv = r_inv.transform_vector(_.isometry.translation.vector.neg()).scale(inv_s);
        return Similarity3{
            isometry: Isometry3.from_parts(Translation3.from_vector(t_inv), r_inv),
            scaling_val: inv_s,
        };
    }

    /// Compose `self * rhs`.
    pub fn mul(rhs: Similarity3): Similarity3 {
        let t = _.isometry.translation.vector.add(
            _.isometry.rotation.transform_vector(rhs.isometry.translation.vector).scale(_.scaling_val),
        );
        let r = _.isometry.rotation.mul(rhs.isometry.rotation);
        return Similarity3{
            isometry: Isometry3.from_parts(Translation3.from_vector(t), r),
            scaling_val: _.scaling_val * rhs.scaling_val,
        };
    }

    /// Compose `self * rhs^-1`.
    pub fn div(rhs: Similarity3): Similarity3 {
        return _.mul(rhs.inverse());
    }

    /// Transform a `Point3`.
    pub fn transform_point(pt: Point3): Point3 {
        let scaled = Point3.from_coords(pt.coords.scale(_.scaling_val));
        return _.isometry.transform_point(scaled);
    }

    /// Inverse-transform a `Point3`.
    pub fn inverse_transform_point(pt: Point3): Point3 {
        let inv_s = if (na_abs(_.scaling_val) <= NA_EPSILON) { 1.0 } else { 1.0 / _.scaling_val };
        let p = _.isometry.inverse_transform_point(pt);
        return Point3.from_coords(p.coords.scale(inv_s));
    }

    /// Transform a `Vector3`.
    pub fn transform_vector(v: Vector3): Vector3 {
        return _.isometry.transform_vector(v.scale(_.scaling_val));
    }

    /// Inverse-transform a `Vector3`.
    pub fn inverse_transform_vector(v: Vector3): Vector3 {
        let inv_s = if (na_abs(_.scaling_val) <= NA_EPSILON) { 1.0 } else { 1.0 / _.scaling_val };
        return _.isometry.inverse_transform_vector(v).scale(inv_s);
    }

    /// Convert to 4x4 homogeneous matrix (`to_homogeneous`).
    pub fn to_homogeneous(): Matrix4 {
        let out = _.isometry.to_homogeneous();
        let c: usize = 0;
        while (c < 3) {
            let r: usize = 0;
            while (r < 3) {
                out.set(r, c, out.get(r, c) * _.scaling_val);
                r = r + 1;
            }
            c = c + 1;
        }
        return out;
    }

    /// Approximate equality within `eps`.
    pub fn approx_eq(other: Similarity3, eps: f64): bool {
        return _.isometry.approx_eq(other.isometry, eps)
            && na_abs(_.scaling_val - other.scaling_val) <= eps;
    }
}

/// 2D matrix-backed similarity (`nalgebra::SimilarityMatrix2<f64>`).
@[Copy, Clone, Debug, PartialEq]
pub struct SimilarityMatrix2 {
    /// Underlying `IsometryMatrix2`.
    pub isometry: IsometryMatrix2;
    /// Uniform scale factor.
    pub scaling_val: f64;

    /// Identity 2D matrix similarity.
    pub static fn identity(): SimilarityMatrix2 {
        return SimilarityMatrix2{ isometry: IsometryMatrix2.identity(), scaling_val: 1.0 };
    }

    /// Transform a `Point2`.
    pub fn transform_point(pt: Point2): Point2 {
        return _.isometry.transform_point(Point2.from_coords(pt.coords.scale(_.scaling_val)));
    }
}

/// 3D matrix-backed similarity (`nalgebra::SimilarityMatrix3<f64>`).
@[Copy, Clone, Debug, PartialEq]
pub struct SimilarityMatrix3 {
    /// Underlying `IsometryMatrix3`.
    pub isometry: IsometryMatrix3;
    /// Uniform scale factor.
    pub scaling_val: f64;

    /// Identity 3D matrix similarity.
    pub static fn identity(): SimilarityMatrix3 {
        return SimilarityMatrix3{ isometry: IsometryMatrix3.identity(), scaling_val: 1.0 };
    }

    /// Transform a `Point3`.
    pub fn transform_point(pt: Point3): Point3 {
        return _.isometry.transform_point(Point3.from_coords(pt.coords.scale(_.scaling_val)));
    }
}

/// Migrated `similarity_construction_impl!` macro helper.
pub fn macro_similarity3_new(t: Vector3, axisangle: Vector3, s: f64): Similarity3 {
    return Similarity3.new(t, axisangle, s);
}

/// Migrated `similarity_binop_impl!` / `similarity_binop_impl_all!` macro helper.
pub fn macro_similarity3_mul(a: Similarity3, b: Similarity3): Similarity3 {
    return a.mul(b);
}

/// Migrated `similarity_binop_assign_impl_all!` macro helper.
pub fn macro_similarity3_mul_assign(a: *Similarity3, b: Similarity3) {
    let res = a.mul(b);
    a.isometry = res.isometry;
    a.scaling_val = res.scaling_val;
}

/// Migrated `similarity_from_composition_impl!` / `similarity_from_composition_impl_all!` macro helper.
pub fn macro_similarity3_from_iso(iso: Isometry3, s: f64): Similarity3 {
    return Similarity3.from_isometry(iso, s);
}
/// Compose `Similarity2 * Isometry2`.
pub fn similarity2_mul_isometry2(s: Similarity2, iso: Isometry2): Similarity2 {
    return s.mul(Similarity2.from_isometry(iso, 1.0));
}

/// Compose `Isometry2 * Similarity2`.
pub fn isometry2_mul_similarity2(iso: Isometry2, s: Similarity2): Similarity2 {
    return Similarity2.from_isometry(iso, 1.0).mul(s);
}

/// Compose `Similarity3 * Isometry3`.
pub fn similarity3_mul_isometry3(s: Similarity3, iso: Isometry3): Similarity3 {
    return s.mul(Similarity3.from_isometry(iso, 1.0));
}

/// Compose `Isometry3 * Similarity3`.
pub fn isometry3_mul_similarity3(iso: Isometry3, s: Similarity3): Similarity3 {
    return Similarity3.from_isometry(iso, 1.0).mul(s);
}

/// Compose `Similarity3 * Translation3`.
pub fn similarity3_mul_translation3(s: Similarity3, t: Translation3): Similarity3 {
    return s.mul(Similarity3.from_parts(t, UnitQuaternion.identity(), 1.0));
}

/// Compose `Translation3 * Similarity3`.
pub fn translation3_mul_similarity3(t: Translation3, s: Similarity3): Similarity3 {
    return Similarity3.from_parts(t, UnitQuaternion.identity(), 1.0).mul(s);
}

/// Compose `Similarity3 * UnitQuaternion`.
pub fn similarity3_mul_rotation3(s: Similarity3, r: UnitQuaternion): Similarity3 {
    return Similarity3.from_isometry(s.isometry.mul_rotation(r), s.scaling_val);
}

/// Interpolate two `Similarity2`s (linear translation & scale, spherical rotation).
pub fn similarity2_lerp_slerp(a: Similarity2, b: Similarity2, t: f64): Similarity2 {
    return Similarity2{
        isometry: a.isometry.lerp_slerp(b.isometry, t),
        scaling_val: a.scaling_val + (b.scaling_val - a.scaling_val) * t,
    };
}

/// Interpolate two `Similarity3`s (linear translation & scale, spherical rotation).
pub fn similarity3_lerp_slerp(a: Similarity3, b: Similarity3, t: f64): Similarity3 {
    return Similarity3{
        isometry: a.isometry.lerp_slerp(b.isometry, t),
        scaling_val: a.scaling_val + (b.scaling_val - a.scaling_val) * t,
    };
}

/// Compute `a^-1 * b` for `Similarity3`.
pub fn similarity3_inv_mul(a: Similarity3, b: Similarity3): Similarity3 {
    return a.inverse().mul(b);
}

/// Transform a batch of `Point3`s by `Similarity3`.
pub fn similarity3_transform_points(s: Similarity3, pts: []Point3): []Point3 {
    let out: []Point3 = [];
    let idx: usize = 0;
    while (idx < pts.len) {
        out.push(s.transform_point(pts[idx]));
        idx = idx + 1;
    }
    return out;
}

/// Transform a batch of `Point2`s by `Similarity2`.
pub fn similarity2_transform_points(s: Similarity2, pts: []Point2): []Point2 {
    let out: []Point2 = [];
    let idx: usize = 0;
    while (idx < pts.len) {
        out.push(s.transform_point(pts[idx]));
        idx = idx + 1;
    }
    return out;
}

/// Append a `Translation2` to `Similarity2` (`T * S`).
pub fn similarity2_append_translation(s: Similarity2, t: Translation2): Similarity2 {
    return Similarity2.from_parts(t.mul(s.isometry.translation), s.isometry.rotation, s.scaling_val);
}

/// Prepend a `Translation2` to `Similarity2` (`S * T`).
pub fn similarity2_prepend_translation(s: Similarity2, t: Translation2): Similarity2 {
    return s.mul(Similarity2.from_parts(t, UnitComplex.identity(), 1.0));
}

/// Append a `UnitComplex` rotation to `Similarity2` (`R * S`).
pub fn similarity2_append_rotation(s: Similarity2, r: UnitComplex): Similarity2 {
    let nt = Translation2.from_vector(r.transform_vector(s.isometry.translation.vector));
    return Similarity2.from_parts(nt, r.mul(s.isometry.rotation), s.scaling_val);
}

/// Prepend a `UnitComplex` rotation to `Similarity2` (`S * R`).
pub fn similarity2_prepend_rotation(s: Similarity2, r: UnitComplex): Similarity2 {
    return Similarity2.from_isometry(s.isometry.mul_rotation(r), s.scaling_val);
}

/// Append a `UnitQuaternion` rotation to `Similarity3` (`R * S`).
pub fn similarity3_append_rotation(s: Similarity3, r: UnitQuaternion): Similarity3 {
    let nt = Translation3.from_vector(r.transform_vector(s.isometry.translation.vector));
    return Similarity3.from_parts(nt, r.mul(s.isometry.rotation), s.scaling_val);
}

/// Convert `Similarity2` to `SimilarityMatrix2`.
pub fn similarity2_to_matrix_sim(s: Similarity2): SimilarityMatrix2 {
    return SimilarityMatrix2{ isometry: s.isometry.to_matrix_isometry(), scaling_val: s.scaling_val };
}

/// Convert `Similarity3` to `SimilarityMatrix3`.
pub fn similarity3_to_matrix_sim(s: Similarity3): SimilarityMatrix3 {
    return SimilarityMatrix3{ isometry: s.isometry.to_matrix_isometry(), scaling_val: s.scaling_val };
}

/// Sample a piecewise `lerp_slerp` trajectory of `Similarity3` poses at `t` in `[0, 1]`.
pub fn similarity3_sample_path(sims: []Similarity3, t: f64): Similarity3 {
    if (sims.len == 0) { return Similarity3.identity(); }
    if (sims.len == 1 || t <= 0.0) { return sims[0]; }
    if (t >= 1.0) { return sims[sims.len - 1]; }
    let scaled = t * ((sims.len - 1) as f64);
    let idx = scaled as usize;
    if (idx + 1 >= sims.len) { return sims[sims.len - 1]; }
    return similarity3_lerp_slerp(sims[idx], sims[idx + 1], scaled - (idx as f64));
}

/// Compose `SimilarityMatrix2 * SimilarityMatrix2`.
pub fn similarity_matrix2_mul(a: SimilarityMatrix2, b: SimilarityMatrix2): SimilarityMatrix2 {
    let t = a.isometry.translation.vector.add(
        a.isometry.rotation.transform_vector(b.isometry.translation.vector).scale(a.scaling_val),
    );
    let r = a.isometry.rotation.mul(b.isometry.rotation);
    return SimilarityMatrix2{
        isometry: IsometryMatrix2{ rotation: r, translation: Translation2.from_vector(t) },
        scaling_val: a.scaling_val * b.scaling_val,
    };
}

/// Invert `SimilarityMatrix2`.
pub fn similarity_matrix2_inverse(s: SimilarityMatrix2): SimilarityMatrix2 {
    let inv_s = if (na_abs(s.scaling_val) <= NA_EPSILON) { 1.0 } else { 1.0 / s.scaling_val };
    let r_inv = s.isometry.rotation.inverse();
    let t_inv = r_inv.transform_vector(s.isometry.translation.vector.neg()).scale(inv_s);
    return SimilarityMatrix2{
        isometry: IsometryMatrix2{ rotation: r_inv, translation: Translation2.from_vector(t_inv) },
        scaling_val: inv_s,
    };
}

/// Convert `SimilarityMatrix2` to 3x3 homogeneous matrix.
pub fn similarity_matrix2_to_homogeneous(s: SimilarityMatrix2): Matrix3 {
    let out = s.isometry.to_homogeneous();
    out.set(0, 0, out.get(0, 0) * s.scaling_val);
    out.set(1, 0, out.get(1, 0) * s.scaling_val);
    out.set(0, 1, out.get(0, 1) * s.scaling_val);
    out.set(1, 1, out.get(1, 1) * s.scaling_val);
    return out;
}

/// Compose `SimilarityMatrix3 * SimilarityMatrix3`.
pub fn similarity_matrix3_mul(a: SimilarityMatrix3, b: SimilarityMatrix3): SimilarityMatrix3 {
    let t = a.isometry.translation.vector.add(
        a.isometry.rotation.transform_vector(b.isometry.translation.vector).scale(a.scaling_val),
    );
    let r = a.isometry.rotation.mul(b.isometry.rotation);
    return SimilarityMatrix3{
        isometry: IsometryMatrix3{ rotation: r, translation: Translation3.from_vector(t) },
        scaling_val: a.scaling_val * b.scaling_val,
    };
}

/// Invert `SimilarityMatrix3`.
pub fn similarity_matrix3_inverse(s: SimilarityMatrix3): SimilarityMatrix3 {
    let inv_s = if (na_abs(s.scaling_val) <= NA_EPSILON) { 1.0 } else { 1.0 / s.scaling_val };
    let r_inv = s.isometry.rotation.inverse();
    let t_inv = r_inv.transform_vector(s.isometry.translation.vector.neg()).scale(inv_s);
    return SimilarityMatrix3{
        isometry: IsometryMatrix3{ rotation: r_inv, translation: Translation3.from_vector(t_inv) },
        scaling_val: inv_s,
    };
}

/// Convert `SimilarityMatrix3` to 4x4 homogeneous matrix.
pub fn similarity_matrix3_to_homogeneous(s: SimilarityMatrix3): Matrix4 {
    let out = s.isometry.to_homogeneous();
    let c: usize = 0;
    while (c < 3) {
        let r: usize = 0;
        while (r < 3) {
            out.set(r, c, out.get(r, c) * s.scaling_val);
            r = r + 1;
        }
        c = c + 1;
    }
    return out;
}

/// Fit a 2D similarity transform mapping point pairs `(p0, p1)` to `(q0, q1)`.
pub fn similarity2_from_two_point_pairs(p0: Point2, p1: Point2, q0: Point2, q1: Point2): Similarity2? {
    let dp = p1.sub_point(p0);
    let dq = q1.sub_point(q0);
    let np = dp.norm();
    let nq = dq.norm();
    if (np <= NA_EPSILON || nq <= NA_EPSILON) {
        return null;
    }
    let s = nq / np;
    let rot = UnitComplex.rotation_between(dp, dq);
    let t = q0.coords.sub(rot.transform_vector(p0.coords).scale(s));
    return Similarity2.from_parts(Translation2.from_vector(t), rot, s);
}

/// Check if `Similarity2` is identity within `eps`.
pub fn similarity2_is_identity(s: Similarity2, eps: f64): bool {
    return s.approx_eq(Similarity2.identity(), eps);
}

/// Check if `Similarity3` is identity within `eps`.
pub fn similarity3_is_identity(s: Similarity3, eps: f64): bool {
    return s.approx_eq(Similarity3.identity(), eps);
}

/// Check if `Similarity3` is a pure isometry (`|scaling - 1| <= eps`).
pub fn similarity3_is_isometry(s: Similarity3, eps: f64): bool {
    return na_abs(s.scaling_val - 1.0) <= eps;
}

/// Check if `Similarity2` is a pure isometry (`|scaling - 1| <= eps`).
pub fn similarity2_is_isometry(s: Similarity2, eps: f64): bool {
    return na_abs(s.scaling_val - 1.0) <= eps;
}

/// Determinant `scaling^3` of a `Similarity3`.
pub fn similarity3_determinant(s: Similarity3): f64 {
    return s.scaling_val * s.scaling_val * s.scaling_val;
}

/// Determinant `scaling^2` of a `Similarity2`.
pub fn similarity2_determinant(s: Similarity2): f64 {
    return s.scaling_val * s.scaling_val;
}

/// Compose a chain of `Similarity3` transforms left-to-right.
pub fn similarity3_compose_chain(chain: []Similarity3): Similarity3 {
    let acc = Similarity3.identity();
    let idx: usize = 0;
    while (idx < chain.len) { acc = acc.mul(chain[idx]); idx = idx + 1; }
    return acc;
}

/// Batch `lerp_slerp` generating `steps` uniform `Similarity3` transforms from `a` to `b`.
pub fn similarity3_lerp_slerp_steps(a: Similarity3, b: Similarity3, steps: usize): []Similarity3 {
    let out: []Similarity3 = [];
    if (steps == 0) { return out; }
    if (steps == 1) { out.push(a); return out; }
    let inv = 1.0 / ((steps - 1) as f64);
    let k: usize = 0;
    while (k < steps) {
        out.push(similarity3_lerp_slerp(a, b, (k as f64) * inv));
        k = k + 1;
    }
    return out;
}

/// Keyframe sample `(time, pose)` for `Similarity3` animation and trajectory evaluation.
@[Copy, Clone, Debug, PartialEq]
pub struct Similarity3Keyframe {
    /// Keyframe timestamp in seconds.
    pub time: f64;
    /// Pose value at `time`.
    pub value: Similarity3;

    /// Construct a new `Similarity3Keyframe`.
    pub static fn new(t: f64, val: Similarity3): Similarity3Keyframe {
        return Similarity3Keyframe{ time: t, value: val };
    }
}

/// Piecewise-geodesic trajectory track over `Similarity3` keyframes.
@[Clone, Debug, PartialEq]
pub struct Similarity3Track {
    /// Time-ordered keyframes.
    pub frames: []Similarity3Keyframe;

    /// Construct an empty `Similarity3Track`.
    pub static fn new(): Similarity3Track {
        return Similarity3Track{ frames: [] };
    }

    /// Append a keyframe `(t, val)` to the track.
    pub fn push(*_, t: f64, val: Similarity3) {
        _.frames.push(Similarity3Keyframe.new(t, val));
    }

    /// Number of keyframes in this track.
    pub fn len(): usize {
        return _.frames.len;
    }

    /// Returns `true` if the track has no keyframes.
    pub fn is_empty(): bool {
        return _.frames.len == 0;
    }

    /// Total duration `last.time - first.time`.
    pub fn duration(): f64 {
        if (_.frames.len < 2) {
            return 0.0;
        }
        return _.frames[_.frames.len - 1].time - _.frames[0].time;
    }

    /// Evaluate the interpolated `Similarity3` at timestamp `t`.
    pub fn sample(t: f64): Similarity3 {
        if (_.frames.len == 0) {
            return Similarity3.identity();
        }
        if (_.frames.len == 1 || t <= _.frames[0].time) {
            return _.frames[0].value;
        }
        let last_idx = _.frames.len - 1;
        if (t >= _.frames[last_idx].time) {
            return _.frames[last_idx].value;
        }
        let k: usize = 0;
        while (k + 1 < _.frames.len) {
            let f0 = _.frames[k];
            let f1 = _.frames[k + 1];
            if (t >= f0.time && t <= f1.time) {
                let dt = f1.time - f0.time;
                if (dt <= 1.0e-15) {
                    return f0.value;
                }
                let alpha = (t - f0.time) / dt;
                return similarity3_lerp_slerp(f0.value, f1.value, alpha);
            }
            k = k + 1;
        }
        return _.frames[last_idx].value;
    }

    /// Compute the relative delta from frame `i0` to frame `i1`: `frame[i0]^-1 * frame[i1]`.
    pub fn relative_delta(idx0: usize, idx1: usize): Similarity3 {
        if (idx0 >= _.frames.len || idx1 >= _.frames.len) {
            return Similarity3.identity();
        }
        let a = _.frames[idx0].value;
        let b = _.frames[idx1].value;
        let a_inv = a.inverse();
        return a_inv.mul(b);
    }

    /// Check whether the track forms a closed loop within tolerance `eps`.
    pub fn is_closed_loop(eps: f64): bool {
        if (_.frames.len < 2) {
            return true;
        }
        let first_v = _.frames[0].value;
        let last_v = _.frames[_.frames.len - 1].value;
        return first_v.approx_eq(last_v, eps);
    }
}

/// Hierarchical kinematic chain over `Similarity3` local joint transforms.
@[Clone, Debug, PartialEq]
pub struct Similarity3Chain {
    /// Local transform for each joint in the chain.
    pub locals: []Similarity3;

    /// Construct an empty kinematic chain.
    pub static fn new(): Similarity3Chain {
        return Similarity3Chain{ locals: [] };
    }

    /// Append a local joint transform.
    pub fn push_joint(*_, local: Similarity3) {
        _.locals.push(local);
    }

    /// Number of joints.
    pub fn len(): usize {
        return _.locals.len;
    }

    /// Forward kinematics: compute world transform of end-effector.
    pub fn end_effector(): Similarity3 {
        let acc = Similarity3.identity();
        let k: usize = 0;
        while (k < _.locals.len) {
            let a_inv = acc;
            let b = _.locals[k];
            acc = a_inv.mul(b);
            k = k + 1;
        }
        return acc;
    }

    /// Forward kinematics: compute world transform for every joint in the chain.
    pub fn world_poses(): []Similarity3 {
        let out: []Similarity3 = [];
        let acc = Similarity3.identity();
        let k: usize = 0;
        while (k < _.locals.len) {
            let a_inv = acc;
            let b = _.locals[k];
            acc = a_inv.mul(b);
            out.push(acc);
            k = k + 1;
        }
        return out;
    }
}


/// Keyframe sample `(time, pose)` for `Similarity2` animation and trajectory evaluation.
@[Copy, Clone, Debug, PartialEq]
pub struct Similarity2Keyframe {
    /// Keyframe timestamp in seconds.
    pub time: f64;
    /// Pose value at `time`.
    pub value: Similarity2;

    /// Construct a new `Similarity2Keyframe`.
    pub static fn new(t: f64, val: Similarity2): Similarity2Keyframe {
        return Similarity2Keyframe{ time: t, value: val };
    }
}

/// Piecewise-geodesic trajectory track over `Similarity2` keyframes.
@[Clone, Debug, PartialEq]
pub struct Similarity2Track {
    /// Time-ordered keyframes.
    pub frames: []Similarity2Keyframe;

    /// Construct an empty `Similarity2Track`.
    pub static fn new(): Similarity2Track {
        return Similarity2Track{ frames: [] };
    }

    /// Append a keyframe `(t, val)` to the track.
    pub fn push(*_, t: f64, val: Similarity2) {
        _.frames.push(Similarity2Keyframe.new(t, val));
    }

    /// Number of keyframes in this track.
    pub fn len(): usize {
        return _.frames.len;
    }

    /// Returns `true` if the track has no keyframes.
    pub fn is_empty(): bool {
        return _.frames.len == 0;
    }

    /// Total duration `last.time - first.time`.
    pub fn duration(): f64 {
        if (_.frames.len < 2) {
            return 0.0;
        }
        return _.frames[_.frames.len - 1].time - _.frames[0].time;
    }

    /// Evaluate the interpolated `Similarity2` at timestamp `t`.
    pub fn sample(t: f64): Similarity2 {
        if (_.frames.len == 0) {
            return Similarity2.identity();
        }
        if (_.frames.len == 1 || t <= _.frames[0].time) {
            return _.frames[0].value;
        }
        let last_idx = _.frames.len - 1;
        if (t >= _.frames[last_idx].time) {
            return _.frames[last_idx].value;
        }
        let k: usize = 0;
        while (k + 1 < _.frames.len) {
            let f0 = _.frames[k];
            let f1 = _.frames[k + 1];
            if (t >= f0.time && t <= f1.time) {
                let dt = f1.time - f0.time;
                if (dt <= 1.0e-15) {
                    return f0.value;
                }
                let alpha = (t - f0.time) / dt;
                return similarity2_lerp_slerp(f0.value, f1.value, alpha);
            }
            k = k + 1;
        }
        return _.frames[last_idx].value;
    }

    /// Compute the relative delta from frame `i0` to frame `i1`: `frame[i0]^-1 * frame[i1]`.
    pub fn relative_delta(idx0: usize, idx1: usize): Similarity2 {
        if (idx0 >= _.frames.len || idx1 >= _.frames.len) {
            return Similarity2.identity();
        }
        let a = _.frames[idx0].value;
        let b = _.frames[idx1].value;
        let a_inv = a.inverse();
        return a_inv.mul(b);
    }

    /// Check whether the track forms a closed loop within tolerance `eps`.
    pub fn is_closed_loop(eps: f64): bool {
        if (_.frames.len < 2) {
            return true;
        }
        let first_v = _.frames[0].value;
        let last_v = _.frames[_.frames.len - 1].value;
        return first_v.approx_eq(last_v, eps);
    }
}

/// Hierarchical kinematic chain over `Similarity2` local joint transforms.
@[Clone, Debug, PartialEq]
pub struct Similarity2Chain {
    /// Local transform for each joint in the chain.
    pub locals: []Similarity2;

    /// Construct an empty kinematic chain.
    pub static fn new(): Similarity2Chain {
        return Similarity2Chain{ locals: [] };
    }

    /// Append a local joint transform.
    pub fn push_joint(*_, local: Similarity2) {
        _.locals.push(local);
    }

    /// Number of joints.
    pub fn len(): usize {
        return _.locals.len;
    }

    /// Forward kinematics: compute world transform of end-effector.
    pub fn end_effector(): Similarity2 {
        let acc = Similarity2.identity();
        let k: usize = 0;
        while (k < _.locals.len) {
            let a_inv = acc;
            let b = _.locals[k];
            acc = a_inv.mul(b);
            k = k + 1;
        }
        return acc;
    }

    /// Forward kinematics: compute world transform for every joint in the chain.
    pub fn world_poses(): []Similarity2 {
        let out: []Similarity2 = [];
        let acc = Similarity2.identity();
        let k: usize = 0;
        while (k < _.locals.len) {
            let a_inv = acc;
            let b = _.locals[k];
            acc = a_inv.mul(b);
            out.push(acc);
            k = k + 1;
        }
        return out;
    }
}

/// Static 2x2 diagonal matrix (`UniformDiagScale2`).
@[Copy, Clone, Debug, PartialEq]
pub struct UniformDiagScale2 {
    /// Main diagonal entries.
    pub diag: [2]f64;

    /// Identity diagonal 2x2 matrix.
    pub static fn identity(): UniformDiagScale2 {
        let d: [2]f64 = [1.0, 1.0];
        return UniformDiagScale2{ diag: d };
    }

    /// Zero diagonal 2x2 matrix.
    pub static fn zeros(): UniformDiagScale2 {
        let d: [2]f64 = [0.0, 0.0];
        return UniformDiagScale2{ diag: d };
    }

    /// Trace `sum(d_i)`.
    pub fn trace(): f64 {
        let acc: f64 = 0.0;
        let k: usize = 0;
        while (k < 2) { acc = acc + _.diag[k]; k = k + 1; }
        return acc;
    }

    /// Determinant `prod(d_i)`.
    pub fn determinant(): f64 {
        let prod: f64 = 1.0;
        let k: usize = 0;
        while (k < 2) { prod = prod * _.diag[k]; k = k + 1; }
        return prod;
    }

    /// Multiply two diagonal matrices.
    pub fn mul(rhs: UniformDiagScale2): UniformDiagScale2 {
        let out = UniformDiagScale2.zeros();
        let k: usize = 0;
        while (k < 2) { out.diag[k] = _.diag[k] * rhs.diag[k]; k = k + 1; }
        return out;
    }

    /// Attempt to invert this diagonal matrix.
    pub fn try_inverse(): UniformDiagScale2? {
        let out = UniformDiagScale2.zeros();
        let k: usize = 0;
        while (k < 2) {
            if (na_abs(_.diag[k]) <= NA_EPSILON) { return null; }
            out.diag[k] = 1.0 / _.diag[k];
            k = k + 1;
        }
        return out;
    }

    /// Multiply by `[2]f64` vector.
    pub fn mul_vec_buf(v: [2]f64): [2]f64 {
        let out: [2]f64 = [0.0, 0.0];
        let k: usize = 0;
        while (k < 2) { out[k] = _.diag[k] * v[k]; k = k + 1; }
        return out;
    }
}


/// Static 3x3 diagonal matrix (`UniformDiagScale3`).
@[Copy, Clone, Debug, PartialEq]
pub struct UniformDiagScale3 {
    /// Main diagonal entries.
    pub diag: [3]f64;

    /// Identity diagonal 3x3 matrix.
    pub static fn identity(): UniformDiagScale3 {
        let d: [3]f64 = [1.0, 1.0, 1.0];
        return UniformDiagScale3{ diag: d };
    }

    /// Zero diagonal 3x3 matrix.
    pub static fn zeros(): UniformDiagScale3 {
        let d: [3]f64 = [0.0, 0.0, 0.0];
        return UniformDiagScale3{ diag: d };
    }

    /// Trace `sum(d_i)`.
    pub fn trace(): f64 {
        let acc: f64 = 0.0;
        let k: usize = 0;
        while (k < 3) { acc = acc + _.diag[k]; k = k + 1; }
        return acc;
    }

    /// Determinant `prod(d_i)`.
    pub fn determinant(): f64 {
        let prod: f64 = 1.0;
        let k: usize = 0;
        while (k < 3) { prod = prod * _.diag[k]; k = k + 1; }
        return prod;
    }

    /// Multiply two diagonal matrices.
    pub fn mul(rhs: UniformDiagScale3): UniformDiagScale3 {
        let out = UniformDiagScale3.zeros();
        let k: usize = 0;
        while (k < 3) { out.diag[k] = _.diag[k] * rhs.diag[k]; k = k + 1; }
        return out;
    }

    /// Attempt to invert this diagonal matrix.
    pub fn try_inverse(): UniformDiagScale3? {
        let out = UniformDiagScale3.zeros();
        let k: usize = 0;
        while (k < 3) {
            if (na_abs(_.diag[k]) <= NA_EPSILON) { return null; }
            out.diag[k] = 1.0 / _.diag[k];
            k = k + 1;
        }
        return out;
    }

    /// Multiply by `[3]f64` vector.
    pub fn mul_vec_buf(v: [3]f64): [3]f64 {
        let out: [3]f64 = [0.0, 0.0, 0.0];
        let k: usize = 0;
        while (k < 3) { out[k] = _.diag[k] * v[k]; k = k + 1; }
        return out;
    }
}


/// Static 4x4 diagonal matrix (`UniformDiagScale4`).
@[Copy, Clone, Debug, PartialEq]
pub struct UniformDiagScale4 {
    /// Main diagonal entries.
    pub diag: [4]f64;

    /// Identity diagonal 4x4 matrix.
    pub static fn identity(): UniformDiagScale4 {
        let d: [4]f64 = [1.0, 1.0, 1.0, 1.0];
        return UniformDiagScale4{ diag: d };
    }

    /// Zero diagonal 4x4 matrix.
    pub static fn zeros(): UniformDiagScale4 {
        let d: [4]f64 = [0.0, 0.0, 0.0, 0.0];
        return UniformDiagScale4{ diag: d };
    }

    /// Trace `sum(d_i)`.
    pub fn trace(): f64 {
        let acc: f64 = 0.0;
        let k: usize = 0;
        while (k < 4) { acc = acc + _.diag[k]; k = k + 1; }
        return acc;
    }

    /// Determinant `prod(d_i)`.
    pub fn determinant(): f64 {
        let prod: f64 = 1.0;
        let k: usize = 0;
        while (k < 4) { prod = prod * _.diag[k]; k = k + 1; }
        return prod;
    }

    /// Multiply two diagonal matrices.
    pub fn mul(rhs: UniformDiagScale4): UniformDiagScale4 {
        let out = UniformDiagScale4.zeros();
        let k: usize = 0;
        while (k < 4) { out.diag[k] = _.diag[k] * rhs.diag[k]; k = k + 1; }
        return out;
    }

    /// Attempt to invert this diagonal matrix.
    pub fn try_inverse(): UniformDiagScale4? {
        let out = UniformDiagScale4.zeros();
        let k: usize = 0;
        while (k < 4) {
            if (na_abs(_.diag[k]) <= NA_EPSILON) { return null; }
            out.diag[k] = 1.0 / _.diag[k];
            k = k + 1;
        }
        return out;
    }

    /// Multiply by `[4]f64` vector.
    pub fn mul_vec_buf(v: [4]f64): [4]f64 {
        let out: [4]f64 = [0.0, 0.0, 0.0, 0.0];
        let k: usize = 0;
        while (k < 4) { out[k] = _.diag[k] * v[k]; k = k + 1; }
        return out;
    }
}
