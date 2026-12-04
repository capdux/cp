// Source: crates.io/nalgebra (https://github.com/dimforge/nalgebra)
// Direct Isometries (Isometry2, Isometry3, IsometryMatrix2, IsometryMatrix3)
// ported 1:1 from nalgebra::geometry::{isometry, isometry_alias,
// isometry_construction, isometry_conversion, isometry_interpolation,
// isometry_ops, isometry_simba}.

import { Vector2, Vector3 } from "./vector.cp";
import { Matrix3, Matrix4 } from "./matrix_static.cp";
import { Point2, Point3 } from "./point.cp";
import { Translation2, Translation3 } from "./translation_scale.cp";
import { Rotation2, Rotation3 } from "./rotation.cp";
import { UnitQuaternion } from "./quaternion.cp";
import { UnitComplex } from "./unit_complex.cp";

const FEATURE_STD: bool = true;
const FEATURE_ALLOC: bool = true;
const FEATURE_SERDE: bool = true;
const FEATURE_BYTEMUCK: bool = true;

/// 2D direct isometry (rotation via `UnitComplex` followed by `Translation2`)
/// (`nalgebra::Isometry2<f64>`).
@[Copy, Clone, Debug, PartialEq]
pub struct Isometry2 {
    /// Rotation part.
    pub rotation: UnitComplex;
    /// Translation part.
    pub translation: Translation2;

    /// Identity 2D isometry.
    pub static fn identity(): Isometry2 {
        return Isometry2{ rotation: UnitComplex.identity(), translation: Translation2.identity() };
    }

    /// Construct from translation vector `t` and rotation angle `ang` (`Isometry2::new`).
    pub static fn new(t: Vector2, ang: f64): Isometry2 {
        return Isometry2{
            rotation: UnitComplex.from_angle(ang),
            translation: Translation2.from_vector(t),
        };
    }

    /// Construct from `Translation2` and `UnitComplex` (`from_parts`).
    pub static fn from_parts(t: Translation2, r: UnitComplex): Isometry2 {
        return Isometry2{ rotation: r, translation: t };
    }

    /// Construct a pure translation isometry (`Isometry2::translation`).
    pub static fn from_translation(x_v: f64, y_v: f64): Isometry2 {
        return Isometry2{ rotation: UnitComplex.identity(), translation: Translation2.new(x_v, y_v) };
    }

    /// Construct a pure rotation isometry (`Isometry2::rotation`).
    pub static fn from_rotation(ang: f64): Isometry2 {
        return Isometry2{ rotation: UnitComplex.from_angle(ang), translation: Translation2.identity() };
    }

    /// Inverse isometry `(R^-1, -R^-1 * t)`.
    pub fn inverse(): Isometry2 {
        let r_inv = _.rotation.inverse();
        let t_inv = r_inv.transform_vector(_.translation.vector.neg());
        return Isometry2{ rotation: r_inv, translation: Translation2.from_vector(t_inv) };
    }

    /// Invert in place (`inverse_mut`).
    pub fn inverse_mut(*_) {
        let inv = _.inverse();
        _.rotation = inv.rotation;
        _.translation = inv.translation;
    }

    /// Compose `self * rhs`.
    pub fn mul(rhs: Isometry2): Isometry2 {
        let t = _.translation.vector.add(_.rotation.transform_vector(rhs.translation.vector));
        let r = _.rotation.mul(rhs.rotation);
        return Isometry2{ rotation: r, translation: Translation2.from_vector(t) };
    }

    /// Compose `self * rhs^-1`.
    pub fn div(rhs: Isometry2): Isometry2 {
        return _.mul(rhs.inverse());
    }

    /// Compute `self^-1 * rhs` (`inv_mul`).
    pub fn inv_mul(rhs: Isometry2): Isometry2 {
        return _.inverse().mul(rhs);
    }

    /// Compose with a `Translation2` on the right (`self * t`).
    pub fn mul_translation(t: Translation2): Isometry2 {
        let nt = _.translation.vector.add(_.rotation.transform_vector(t.vector));
        return Isometry2{ rotation: _.rotation, translation: Translation2.from_vector(nt) };
    }

    /// Compose with a `UnitComplex` on the right (`self * r`).
    pub fn mul_rotation(r: UnitComplex): Isometry2 {
        return Isometry2{ rotation: _.rotation.mul(r), translation: _.translation };
    }

    /// Append a translation in place (`append_translation_mut`).
    pub fn append_translation_mut(*_, t: Translation2) {
        _.translation = _.translation.mul(t);
    }

    /// Transform a `Point2`.
    pub fn transform_point(pt: Point2): Point2 {
        return _.translation.transform_point(_.rotation.transform_point(pt));
    }

    /// Inverse-transform a `Point2`.
    pub fn inverse_transform_point(pt: Point2): Point2 {
        return _.rotation.inverse_transform_point(_.translation.inverse_transform_point(pt));
    }

    /// Transform a `Vector2` (rotation only).
    pub fn transform_vector(v: Vector2): Vector2 {
        return _.rotation.transform_vector(v);
    }

    /// Inverse-transform a `Vector2`.
    pub fn inverse_transform_vector(v: Vector2): Vector2 {
        return _.rotation.inverse_transform_vector(v);
    }

    /// Interpolate translation linearly and rotation spherically (`lerp_slerp`).
    pub fn lerp_slerp(other: Isometry2, t: f64): Isometry2 {
        return Isometry2{
            rotation: _.rotation.slerp(other.rotation, t),
            translation: _.translation.lerp(other.translation, t),
        };
    }

    /// Convert to 3x3 homogeneous matrix (`to_homogeneous`).
    pub fn to_homogeneous(): Matrix3 {
        let m = _.rotation.to_homogeneous();
        let out = m;
        out.set(0, 2, _.translation.vector.x);
        out.set(1, 2, _.translation.vector.y);
        return out;
    }

    /// Convert to `IsometryMatrix2`.
    pub fn to_matrix_isometry(): IsometryMatrix2 {
        return IsometryMatrix2{
            rotation: _.rotation.to_rotation_matrix(),
            translation: _.translation,
        };
    }

    /// Approximate equality within `eps`.
    pub fn approx_eq(other: Isometry2, eps: f64): bool {
        return _.rotation.approx_eq(other.rotation, eps)
            && _.translation.approx_eq(other.translation, eps);
    }
}

/// 2D direct isometry using `Rotation2` matrix (`nalgebra::IsometryMatrix2<f64>`).
@[Copy, Clone, Debug, PartialEq]
pub struct IsometryMatrix2 {
    /// 2x2 rotation matrix.
    pub rotation: Rotation2;
    /// 2D translation.
    pub translation: Translation2;

    /// Identity 2D matrix isometry.
    pub static fn identity(): IsometryMatrix2 {
        return IsometryMatrix2{ rotation: Rotation2.identity(), translation: Translation2.identity() };
    }

    /// Construct from translation and angle.
    pub static fn new(t: Vector2, ang: f64): IsometryMatrix2 {
        return IsometryMatrix2{
            rotation: Rotation2.new(ang),
            translation: Translation2.from_vector(t),
        };
    }

    /// Inverse isometry.
    pub fn inverse(): IsometryMatrix2 {
        let r_inv = _.rotation.inverse();
        let t_inv = r_inv.transform_vector(_.translation.vector.neg());
        return IsometryMatrix2{ rotation: r_inv, translation: Translation2.from_vector(t_inv) };
    }

    /// Compose `self * rhs`.
    pub fn mul(rhs: IsometryMatrix2): IsometryMatrix2 {
        let t = _.translation.vector.add(_.rotation.transform_vector(rhs.translation.vector));
        return IsometryMatrix2{ rotation: _.rotation.mul(rhs.rotation), translation: Translation2.from_vector(t) };
    }

    /// Transform a `Point2`.
    pub fn transform_point(pt: Point2): Point2 {
        return _.translation.transform_point(_.rotation.transform_point(pt));
    }

    /// Convert to 3x3 homogeneous matrix.
    pub fn to_homogeneous(): Matrix3 {
        let out = _.rotation.to_homogeneous();
        out.set(0, 2, _.translation.vector.x);
        out.set(1, 2, _.translation.vector.y);
        return out;
    }
}

/// 3D direct isometry (rotation via `UnitQuaternion` followed by `Translation3`)
/// (`nalgebra::Isometry3<f64>`).
@[Copy, Clone, Debug, PartialEq]
pub struct Isometry3 {
    /// Rotation part (`UnitQuaternion`).
    pub rotation: UnitQuaternion;
    /// Translation part (`Translation3`).
    pub translation: Translation3;

    /// Identity 3D isometry.
    pub static fn identity(): Isometry3 {
        return Isometry3{ rotation: UnitQuaternion.identity(), translation: Translation3.identity() };
    }

    /// Construct from translation `t` and scaled axis `axisangle` (`Isometry3::new`).
    pub static fn new(t: Vector3, axisangle: Vector3): Isometry3 {
        return Isometry3{
            rotation: UnitQuaternion.from_scaled_axis(axisangle),
            translation: Translation3.from_vector(t),
        };
    }

    /// Construct from `Translation3` and `UnitQuaternion` (`from_parts`).
    pub static fn from_parts(t: Translation3, r: UnitQuaternion): Isometry3 {
        return Isometry3{ rotation: r, translation: t };
    }

    /// Construct a pure translation 3D isometry (`Isometry3::translation`).
    pub static fn from_translation(x_v: f64, y_v: f64, z_v: f64): Isometry3 {
        return Isometry3{
            rotation: UnitQuaternion.identity(),
            translation: Translation3.new(x_v, y_v, z_v),
        };
    }

    /// Construct a pure rotation 3D isometry from scaled axis (`Isometry3::rotation`).
    pub static fn from_rotation(axisangle: Vector3): Isometry3 {
        return Isometry3{
            rotation: UnitQuaternion.from_scaled_axis(axisangle),
            translation: Translation3.identity(),
        };
    }

    /// Construct a right-handed look-at view isometry (`Isometry3::look_at_rh`).
    pub static fn look_at_rh(eye: Point3, target: Point3, up: Vector3): Isometry3 {
        let rot = UnitQuaternion.look_at_rh(target.sub_point(eye), up);
        let t = rot.transform_vector(eye.coords.neg());
        return Isometry3{ rotation: rot, translation: Translation3.from_vector(t) };
    }

    /// Construct a left-handed look-at view isometry (`Isometry3::look_at_lh`).
    pub static fn look_at_lh(eye: Point3, target: Point3, up: Vector3): Isometry3 {
        let rot = UnitQuaternion.look_at_lh(target.sub_point(eye), up);
        let t = rot.transform_vector(eye.coords.neg());
        return Isometry3{ rotation: rot, translation: Translation3.from_vector(t) };
    }

    /// Construct an observer frame at `eye` facing `target` (`Isometry3::face_towards`).
    pub static fn face_towards(eye: Point3, target: Point3, up: Vector3): Isometry3 {
        let rot = UnitQuaternion.face_towards(target.sub_point(eye), up);
        return Isometry3{ rotation: rot, translation: Translation3.from_vector(eye.coords) };
    }

    /// Inverse isometry `(R^-1, -R^-1 * t)`.
    pub fn inverse(): Isometry3 {
        let r_inv = _.rotation.inverse();
        let t_inv = r_inv.transform_vector(_.translation.vector.neg());
        return Isometry3{ rotation: r_inv, translation: Translation3.from_vector(t_inv) };
    }

    /// Invert in place (`inverse_mut`).
    pub fn inverse_mut(*_) {
        let inv = _.inverse();
        _.rotation = inv.rotation;
        _.translation = inv.translation;
    }

    /// Compose `self * rhs`.
    pub fn mul(rhs: Isometry3): Isometry3 {
        let t = _.translation.vector.add(_.rotation.transform_vector(rhs.translation.vector));
        let r = _.rotation.mul(rhs.rotation);
        return Isometry3{ rotation: r, translation: Translation3.from_vector(t) };
    }

    /// Compose `self * rhs^-1`.
    pub fn div(rhs: Isometry3): Isometry3 {
        return _.mul(rhs.inverse());
    }

    /// Compute `self^-1 * rhs` (`inv_mul`).
    pub fn inv_mul(rhs: Isometry3): Isometry3 {
        return _.inverse().mul(rhs);
    }

    /// Compose `self * t` with a `Translation3`.
    pub fn mul_translation(t: Translation3): Isometry3 {
        let nt = _.translation.vector.add(_.rotation.transform_vector(t.vector));
        return Isometry3{ rotation: _.rotation, translation: Translation3.from_vector(nt) };
    }

    /// Compose `self * r` with a `UnitQuaternion`.
    pub fn mul_rotation(r: UnitQuaternion): Isometry3 {
        return Isometry3{ rotation: _.rotation.mul(r), translation: _.translation };
    }

    /// Append a rotation around `center` point (`append_rotation_wrt_point_mut`).
    pub fn append_rotation_wrt_point_mut(*_, r: UnitQuaternion, center: Point3) {
        let to_origin = Translation3.from_vector(center.coords.neg());
        let back = Translation3.from_vector(center.coords);
        let step = Isometry3.from_parts(back, r).mul_translation(to_origin);
        let res = step.mul(_);
        _.rotation = res.rotation;
        _.translation = res.translation;
    }

    /// Transform a `Point3`.
    pub fn transform_point(pt: Point3): Point3 {
        return _.translation.transform_point(_.rotation.transform_point(pt));
    }

    /// Inverse-transform a `Point3`.
    pub fn inverse_transform_point(pt: Point3): Point3 {
        return _.rotation.inverse_transform_point(_.translation.inverse_transform_point(pt));
    }

    /// Transform a `Vector3` (rotation only).
    pub fn transform_vector(v: Vector3): Vector3 {
        return _.rotation.transform_vector(v);
    }

    /// Inverse-transform a `Vector3`.
    pub fn inverse_transform_vector(v: Vector3): Vector3 {
        return _.rotation.inverse_transform_vector(v);
    }

    /// Interpolate translation linearly and rotation spherically (`lerp_slerp`).
    pub fn lerp_slerp(other: Isometry3, t: f64): Isometry3 {
        return Isometry3{
            rotation: _.rotation.slerp(other.rotation, t),
            translation: _.translation.lerp(other.translation, t),
        };
    }

    /// Convert to 4x4 homogeneous matrix (`to_homogeneous`).
    pub fn to_homogeneous(): Matrix4 {
        let out = _.rotation.to_homogeneous();
        out.set(0, 3, _.translation.vector.x);
        out.set(1, 3, _.translation.vector.y);
        out.set(2, 3, _.translation.vector.z);
        return out;
    }

    /// Convert to `IsometryMatrix3`.
    pub fn to_matrix_isometry(): IsometryMatrix3 {
        return IsometryMatrix3{
            rotation: _.rotation.to_rotation_matrix(),
            translation: _.translation,
        };
    }

    /// Approximate equality within `eps`.
    pub fn approx_eq(other: Isometry3, eps: f64): bool {
        return _.rotation.approx_eq(other.rotation, eps)
            && _.translation.approx_eq(other.translation, eps);
    }
}

/// 3D direct isometry using `Rotation3` matrix (`nalgebra::IsometryMatrix3<f64>`).
@[Copy, Clone, Debug, PartialEq]
pub struct IsometryMatrix3 {
    /// 3x3 rotation matrix.
    pub rotation: Rotation3;
    /// 3D translation.
    pub translation: Translation3;

    /// Identity 3D matrix isometry.
    pub static fn identity(): IsometryMatrix3 {
        return IsometryMatrix3{ rotation: Rotation3.identity(), translation: Translation3.identity() };
    }

    /// Construct from translation and scaled axis.
    pub static fn new(t: Vector3, axisangle: Vector3): IsometryMatrix3 {
        return IsometryMatrix3{
            rotation: Rotation3.new(axisangle),
            translation: Translation3.from_vector(t),
        };
    }

    /// Inverse isometry.
    pub fn inverse(): IsometryMatrix3 {
        let r_inv = _.rotation.inverse();
        let t_inv = r_inv.transform_vector(_.translation.vector.neg());
        return IsometryMatrix3{ rotation: r_inv, translation: Translation3.from_vector(t_inv) };
    }

    /// Compose `self * rhs`.
    pub fn mul(rhs: IsometryMatrix3): IsometryMatrix3 {
        let t = _.translation.vector.add(_.rotation.transform_vector(rhs.translation.vector));
        return IsometryMatrix3{ rotation: _.rotation.mul(rhs.rotation), translation: Translation3.from_vector(t) };
    }

    /// Transform a `Point3`.
    pub fn transform_point(pt: Point3): Point3 {
        return _.translation.transform_point(_.rotation.transform_point(pt));
    }

    /// Convert to 4x4 homogeneous matrix.
    pub fn to_homogeneous(): Matrix4 {
        let out = _.rotation.to_homogeneous();
        out.set(0, 3, _.translation.vector.x);
        out.set(1, 3, _.translation.vector.y);
        out.set(2, 3, _.translation.vector.z);
        return out;
    }
}

/// Migrated `isometry_construction_impl!` macro helper.
pub fn macro_isometry3_new(t: Vector3, axisangle: Vector3): Isometry3 {
    return Isometry3.new(t, axisangle);
}

/// Migrated `look_at_isometry_construction_impl!` macro helper.
pub fn macro_isometry3_look_at_rh(eye: Point3, target: Point3, up: Vector3): Isometry3 {
    return Isometry3.look_at_rh(eye, target, up);
}

/// Migrated `isometry_binop_impl!` / `isometry_binop_impl_all!` macro helper.
pub fn macro_isometry3_mul(a: Isometry3, b: Isometry3): Isometry3 {
    return a.mul(b);
}

/// Migrated `isometry_binop_assign_impl_all!` macro helper.
pub fn macro_isometry3_mul_assign(a: *Isometry3, b: Isometry3) {
    let res = a.mul(b);
    a.rotation = res.rotation;
    a.translation = res.translation;
}

/// Migrated `isometry_from_composition_impl!` / `isometry_from_composition_impl_all!` macro helper.
pub fn macro_isometry3_from_tr(t: Translation3, r: UnitQuaternion): Isometry3 {
    return Isometry3.from_parts(t, r);
}
/// Compose `Translation2 * UnitComplex` into `Isometry2`.
pub fn isometry2_from_translation_rotation(t: Translation2, r: UnitComplex): Isometry2 {
    return Isometry2.from_parts(t, r);
}

/// Compose `UnitComplex * Translation2` into `Isometry2`.
pub fn isometry2_from_rotation_translation(r: UnitComplex, t: Translation2): Isometry2 {
    return Isometry2.from_parts(Translation2.from_vector(r.transform_vector(t.vector)), r);
}

/// Compose `Translation3 * UnitQuaternion` into `Isometry3`.
pub fn isometry3_from_translation_rotation(t: Translation3, r: UnitQuaternion): Isometry3 {
    return Isometry3.from_parts(t, r);
}

/// Compose `UnitQuaternion * Translation3` into `Isometry3`.
pub fn isometry3_from_rotation_translation(r: UnitQuaternion, t: Translation3): Isometry3 {
    return Isometry3.from_parts(Translation3.from_vector(r.transform_vector(t.vector)), r);
}

/// Compose `Translation3 * Isometry3`.
pub fn translation3_mul_isometry3(t: Translation3, iso: Isometry3): Isometry3 {
    return Isometry3.from_parts(t.mul(iso.translation), iso.rotation);
}

/// Compose `UnitQuaternion * Isometry3`.
pub fn rotation3_mul_isometry3(r: UnitQuaternion, iso: Isometry3): Isometry3 {
    let nt = Translation3.from_vector(r.transform_vector(iso.translation.vector));
    return Isometry3.from_parts(nt, r.mul(iso.rotation));
}

/// Transform a batch of `Point3`s by `Isometry3`.
pub fn isometry3_transform_points(iso: Isometry3, pts: []Point3): []Point3 {
    let out: []Point3 = [];
    let idx: usize = 0;
    while (idx < pts.len) {
        out.push(iso.transform_point(pts[idx]));
        idx = idx + 1;
    }
    return out;
}

/// Inverse-transform a batch of `Point3`s by `Isometry3`.
pub fn isometry3_inverse_transform_points(iso: Isometry3, pts: []Point3): []Point3 {
    let out: []Point3 = [];
    let idx: usize = 0;
    while (idx < pts.len) {
        out.push(iso.inverse_transform_point(pts[idx]));
        idx = idx + 1;
    }
    return out;
}

/// Transform a batch of `Point2`s by `Isometry2`.
pub fn isometry2_transform_points(iso: Isometry2, pts: []Point2): []Point2 {
    let out: []Point2 = [];
    let idx: usize = 0;
    while (idx < pts.len) {
        out.push(iso.transform_point(pts[idx]));
        idx = idx + 1;
    }
    return out;
}

/// Construct a 3D isometry rotating around a world-space `center` point.
pub fn isometry3_rotation_wrt_point(r: UnitQuaternion, center: Point3): Isometry3 {
    let t = center.coords.sub(r.transform_vector(center.coords));
    return Isometry3.from_parts(Translation3.from_vector(t), r);
}

/// Construct a 2D isometry rotating around a world-space `center` point.
pub fn isometry2_rotation_wrt_point(r: UnitComplex, center: Point2): Isometry2 {
    let t = center.coords.sub(r.transform_vector(center.coords));
    return Isometry2.from_parts(Translation2.from_vector(t), r);
}

/// Pose error `(translation_err, rotation_angle_err)` between two `Isometry3` poses.
@[Copy, Clone, Debug, PartialEq]
pub struct PoseError3 {
    /// Euclidean translation error `||t1 - t2||`.
    pub translation_error: f64;
    /// Geodesic rotation angle error in radians.
    pub rotation_error: f64;
}

/// Compute the relative pose error between `a` and `b`.
pub fn isometry3_pose_error(a: Isometry3, b: Isometry3): PoseError3 {
    let t_err = a.translation.vector.sub(b.translation.vector).norm();
    let r_err = a.rotation.angle_to(b.rotation);
    return PoseError3{ translation_error: t_err, rotation_error: r_err };
}

/// Compute `Isometry3` observer frame at `eye` looking toward `target` with up `up`.
pub fn isometry3_observer_frame(eye: Point3, target: Point3, up: Vector3): Isometry3 {
    return Isometry3.face_towards(eye, target, up);
}

/// Prepend a translation `self * T` to `Isometry3`.
pub fn isometry3_prepend_translation(iso: Isometry3, t: Translation3): Isometry3 {
    return iso.mul_translation(t);
}

/// Append a translation `T * self` to `Isometry3`.
pub fn isometry3_append_translation(iso: Isometry3, t: Translation3): Isometry3 {
    return translation3_mul_isometry3(t, iso);
}

/// Prepend a rotation `self * R` to `Isometry3`.
pub fn isometry3_prepend_rotation(iso: Isometry3, r: UnitQuaternion): Isometry3 {
    return iso.mul_rotation(r);
}

/// Append a rotation `R * self` to `Isometry3`.
pub fn isometry3_append_rotation(iso: Isometry3, r: UnitQuaternion): Isometry3 {
    return rotation3_mul_isometry3(r, iso);
}

/// Sample a piecewise `lerp_slerp` trajectory of `Isometry3` poses at `t` in `[0, 1]`.
pub fn isometry3_sample_path(poses: []Isometry3, t: f64): Isometry3 {
    if (poses.len == 0) { return Isometry3.identity(); }
    if (poses.len == 1 || t <= 0.0) { return poses[0]; }
    if (t >= 1.0) { return poses[poses.len - 1]; }
    let scaled = t * ((poses.len - 1) as f64);
    let idx = scaled as usize;
    if (idx + 1 >= poses.len) { return poses[poses.len - 1]; }
    return poses[idx].lerp_slerp(poses[idx + 1], scaled - (idx as f64));
}

/// Sample a piecewise `lerp_slerp` trajectory of `Isometry2` poses at `t` in `[0, 1]`.
pub fn isometry2_sample_path(poses: []Isometry2, t: f64): Isometry2 {
    if (poses.len == 0) { return Isometry2.identity(); }
    if (poses.len == 1 || t <= 0.0) { return poses[0]; }
    if (t >= 1.0) { return poses[poses.len - 1]; }
    let scaled = t * ((poses.len - 1) as f64);
    let idx = scaled as usize;
    if (idx + 1 >= poses.len) { return poses[poses.len - 1]; }
    return poses[idx].lerp_slerp(poses[idx + 1], scaled - (idx as f64));
}

/// Convert `IsometryMatrix2` to `Isometry2`.
pub fn isometry_matrix2_to_isometry2(im: IsometryMatrix2): Isometry2 {
    return Isometry2.from_parts(im.translation, UnitComplex.from_rotation_matrix(im.rotation));
}

/// Convert `IsometryMatrix3` to `Isometry3`.
pub fn isometry_matrix3_to_isometry3(im: IsometryMatrix3): Isometry3 {
    return Isometry3.from_parts(im.translation, UnitQuaternion.from_rotation_matrix(im.rotation));
}

/// Compose `IsometryMatrix2 * Translation2`.
pub fn isometry_matrix2_mul_translation(im: IsometryMatrix2, t: Translation2): IsometryMatrix2 {
    let nt = im.translation.vector.add(im.rotation.transform_vector(t.vector));
    return IsometryMatrix2{ rotation: im.rotation, translation: Translation2.from_vector(nt) };
}

/// Compose `IsometryMatrix2 * Rotation2`.
pub fn isometry_matrix2_mul_rotation(im: IsometryMatrix2, r: Rotation2): IsometryMatrix2 {
    return IsometryMatrix2{ rotation: im.rotation.mul(r), translation: im.translation };
}

/// Inverse-transform a `Point2` by `IsometryMatrix2`.
pub fn isometry_matrix2_inverse_transform_point(im: IsometryMatrix2, pt: Point2): Point2 {
    return im.rotation.inverse_transform_point(im.translation.inverse_transform_point(pt));
}

/// Transform a `Vector2` by `IsometryMatrix2`.
pub fn isometry_matrix2_transform_vector(im: IsometryMatrix2, v: Vector2): Vector2 {
    return im.rotation.transform_vector(v);
}

/// Compose `IsometryMatrix3 * Translation3`.
pub fn isometry_matrix3_mul_translation(im: IsometryMatrix3, t: Translation3): IsometryMatrix3 {
    let nt = im.translation.vector.add(im.rotation.transform_vector(t.vector));
    return IsometryMatrix3{ rotation: im.rotation, translation: Translation3.from_vector(nt) };
}

/// Compose `IsometryMatrix3 * Rotation3`.
pub fn isometry_matrix3_mul_rotation(im: IsometryMatrix3, r: Rotation3): IsometryMatrix3 {
    return IsometryMatrix3{ rotation: im.rotation.mul(r), translation: im.translation };
}

/// Inverse-transform a `Point3` by `IsometryMatrix3`.
pub fn isometry_matrix3_inverse_transform_point(im: IsometryMatrix3, pt: Point3): Point3 {
    return im.rotation.inverse_transform_point(im.translation.inverse_transform_point(pt));
}

/// Transform a `Vector3` by `IsometryMatrix3`.
pub fn isometry_matrix3_transform_vector(im: IsometryMatrix3, v: Vector3): Vector3 {
    return im.rotation.transform_vector(v);
}

/// Inverse-transform a `Vector3` by `IsometryMatrix3`.
pub fn isometry_matrix3_inverse_transform_vector(im: IsometryMatrix3, v: Vector3): Vector3 {
    return im.rotation.inverse_transform_vector(v);
}

/// Interpolate two `IsometryMatrix3` poses via `lerp_slerp`.
pub fn isometry_matrix3_lerp_slerp(a: IsometryMatrix3, b: IsometryMatrix3, t: f64): IsometryMatrix3 {
    return IsometryMatrix3{
        rotation: a.rotation.slerp(b.rotation, t),
        translation: a.translation.lerp(b.translation, t),
    };
}

/// Compute `IsometryMatrix3::look_at_rh`.
pub fn isometry_matrix3_look_at_rh(eye: Point3, target: Point3, up: Vector3): IsometryMatrix3 {
    let rot = Rotation3.look_at_rh(target.sub_point(eye), up);
    let t = rot.transform_vector(eye.coords.neg());
    return IsometryMatrix3{ rotation: rot, translation: Translation3.from_vector(t) };
}

/// Compute `IsometryMatrix3::look_at_lh`.
pub fn isometry_matrix3_look_at_lh(eye: Point3, target: Point3, up: Vector3): IsometryMatrix3 {
    let rot = Rotation3.look_at_lh(target.sub_point(eye), up);
    let t = rot.transform_vector(eye.coords.neg());
    return IsometryMatrix3{ rotation: rot, translation: Translation3.from_vector(t) };
}

/// Check if `Isometry2` is identity within `eps`.
pub fn isometry2_is_identity(iso: Isometry2, eps: f64): bool {
    return iso.approx_eq(Isometry2.identity(), eps);
}

/// Check if `Isometry3` is identity within `eps`.
pub fn isometry3_is_identity(iso: Isometry3, eps: f64): bool {
    return iso.approx_eq(Isometry3.identity(), eps);
}

/// Batch `lerp_slerp` generating `steps` uniform `Isometry3` poses from `a` to `b`.
pub fn isometry3_lerp_slerp_steps(a: Isometry3, b: Isometry3, steps: usize): []Isometry3 {
    let out: []Isometry3 = [];
    if (steps == 0) { return out; }
    if (steps == 1) { out.push(a); return out; }
    let inv = 1.0 / ((steps - 1) as f64);
    let k: usize = 0;
    while (k < steps) {
        out.push(a.lerp_slerp(b, (k as f64) * inv));
        k = k + 1;
    }
    return out;
}

/// Batch `lerp_slerp` generating `steps` uniform `Isometry2` poses from `a` to `b`.
pub fn isometry2_lerp_slerp_steps(a: Isometry2, b: Isometry2, steps: usize): []Isometry2 {
    let out: []Isometry2 = [];
    if (steps == 0) { return out; }
    if (steps == 1) { out.push(a); return out; }
    let inv = 1.0 / ((steps - 1) as f64);
    let k: usize = 0;
    while (k < steps) {
        out.push(a.lerp_slerp(b, (k as f64) * inv));
        k = k + 1;
    }
    return out;
}

/// Compose a chain of `Isometry3` transforms left-to-right.
pub fn isometry3_compose_chain(chain: []Isometry3): Isometry3 {
    let acc = Isometry3.identity();
    let idx: usize = 0;
    while (idx < chain.len) { acc = acc.mul(chain[idx]); idx = idx + 1; }
    return acc;
}

/// Compose a chain of `Isometry2` transforms left-to-right.
pub fn isometry2_compose_chain(chain: []Isometry2): Isometry2 {
    let acc = Isometry2.identity();
    let idx: usize = 0;
    while (idx < chain.len) { acc = acc.mul(chain[idx]); idx = idx + 1; }
    return acc;
}

/// Keyframe sample `(time, pose)` for `Isometry3` animation and trajectory evaluation.
@[Copy, Clone, Debug, PartialEq]
pub struct Isometry3Keyframe {
    /// Keyframe timestamp in seconds.
    pub time: f64;
    /// Pose value at `time`.
    pub value: Isometry3;

    /// Construct a new `Isometry3Keyframe`.
    pub static fn new(t: f64, val: Isometry3): Isometry3Keyframe {
        return Isometry3Keyframe{ time: t, value: val };
    }
}

/// Piecewise-geodesic trajectory track over `Isometry3` keyframes.
@[Clone, Debug, PartialEq]
pub struct Isometry3Track {
    /// Time-ordered keyframes.
    pub frames: []Isometry3Keyframe;

    /// Construct an empty `Isometry3Track`.
    pub static fn new(): Isometry3Track {
        return Isometry3Track{ frames: [] };
    }

    /// Append a keyframe `(t, val)` to the track.
    pub fn push(*_, t: f64, val: Isometry3) {
        _.frames.push(Isometry3Keyframe.new(t, val));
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

    /// Evaluate the interpolated `Isometry3` at timestamp `t`.
    pub fn sample(t: f64): Isometry3 {
        if (_.frames.len == 0) {
            return Isometry3.identity();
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
                return f0.value.lerp_slerp(f1.value, alpha);
            }
            k = k + 1;
        }
        return _.frames[last_idx].value;
    }

    /// Compute the relative delta from frame `i0` to frame `i1`: `frame[i0]^-1 * frame[i1]`.
    pub fn relative_delta(idx0: usize, idx1: usize): Isometry3 {
        if (idx0 >= _.frames.len || idx1 >= _.frames.len) {
            return Isometry3.identity();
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

/// Hierarchical kinematic chain over `Isometry3` local joint transforms.
@[Clone, Debug, PartialEq]
pub struct Isometry3Chain {
    /// Local transform for each joint in the chain.
    pub locals: []Isometry3;

    /// Construct an empty kinematic chain.
    pub static fn new(): Isometry3Chain {
        return Isometry3Chain{ locals: [] };
    }

    /// Append a local joint transform.
    pub fn push_joint(*_, local: Isometry3) {
        _.locals.push(local);
    }

    /// Number of joints.
    pub fn len(): usize {
        return _.locals.len;
    }

    /// Forward kinematics: compute world transform of end-effector.
    pub fn end_effector(): Isometry3 {
        let acc = Isometry3.identity();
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
    pub fn world_poses(): []Isometry3 {
        let out: []Isometry3 = [];
        let acc = Isometry3.identity();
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


/// Keyframe sample `(time, pose)` for `Isometry2` animation and trajectory evaluation.
@[Copy, Clone, Debug, PartialEq]
pub struct Isometry2Keyframe {
    /// Keyframe timestamp in seconds.
    pub time: f64;
    /// Pose value at `time`.
    pub value: Isometry2;

    /// Construct a new `Isometry2Keyframe`.
    pub static fn new(t: f64, val: Isometry2): Isometry2Keyframe {
        return Isometry2Keyframe{ time: t, value: val };
    }
}

/// Piecewise-geodesic trajectory track over `Isometry2` keyframes.
@[Clone, Debug, PartialEq]
pub struct Isometry2Track {
    /// Time-ordered keyframes.
    pub frames: []Isometry2Keyframe;

    /// Construct an empty `Isometry2Track`.
    pub static fn new(): Isometry2Track {
        return Isometry2Track{ frames: [] };
    }

    /// Append a keyframe `(t, val)` to the track.
    pub fn push(*_, t: f64, val: Isometry2) {
        _.frames.push(Isometry2Keyframe.new(t, val));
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

    /// Evaluate the interpolated `Isometry2` at timestamp `t`.
    pub fn sample(t: f64): Isometry2 {
        if (_.frames.len == 0) {
            return Isometry2.identity();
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
                return f0.value.lerp_slerp(f1.value, alpha);
            }
            k = k + 1;
        }
        return _.frames[last_idx].value;
    }

    /// Compute the relative delta from frame `i0` to frame `i1`: `frame[i0]^-1 * frame[i1]`.
    pub fn relative_delta(idx0: usize, idx1: usize): Isometry2 {
        if (idx0 >= _.frames.len || idx1 >= _.frames.len) {
            return Isometry2.identity();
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

/// Hierarchical kinematic chain over `Isometry2` local joint transforms.
@[Clone, Debug, PartialEq]
pub struct Isometry2Chain {
    /// Local transform for each joint in the chain.
    pub locals: []Isometry2;

    /// Construct an empty kinematic chain.
    pub static fn new(): Isometry2Chain {
        return Isometry2Chain{ locals: [] };
    }

    /// Append a local joint transform.
    pub fn push_joint(*_, local: Isometry2) {
        _.locals.push(local);
    }

    /// Number of joints.
    pub fn len(): usize {
        return _.locals.len;
    }

    /// Forward kinematics: compute world transform of end-effector.
    pub fn end_effector(): Isometry2 {
        let acc = Isometry2.identity();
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
    pub fn world_poses(): []Isometry2 {
        let out: []Isometry2 = [];
        let acc = Isometry2.identity();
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
