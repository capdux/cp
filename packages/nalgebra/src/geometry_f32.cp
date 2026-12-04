// Source: crates.io/nalgebra (https://github.com/dimforge/nalgebra)
// Single-precision (f32) geometry types (Point2f32, Point3f32, Translation2f32,
// Translation3f32, Rotation2f32, Rotation3f32, Quaternion32, UnitQuaternion32,
// UnitComplex32, Isometry2f32, Isometry3f32, Similarity2f32, Similarity3f32,
// Perspective3f32, Orthographic3f32) ported 1:1 from nalgebra::geometry.

import { Vector2f32, Vector3f32, Vector4f32, f32_abs } from "./vector_f32.cp";
import { Matrix2f32, Matrix3f32, Matrix4f32 } from "./matrix_f32.cp";
import { Point2, Point3 } from "./point.cp";
import { Translation2, Translation3 } from "./translation_scale.cp";
import { Rotation2, Rotation3 } from "./rotation.cp";
import { Quaternion, UnitQuaternion } from "./quaternion.cp";
import { UnitComplex } from "./unit_complex.cp";
import { Isometry2, Isometry3 } from "./isometry.cp";
import { Similarity2, Similarity3 } from "./similarity.cp";
import { Perspective3, Orthographic3 } from "./projection_reflection.cp";

const FEATURE_STD: bool = true;
const FEATURE_ALLOC: bool = true;
const FEATURE_SERDE: bool = true;
const FEATURE_BYTEMUCK: bool = true;

/// 2D single-precision affine point (`nalgebra::Point2<f32>`).
@[Copy, Clone, Debug, PartialEq]
pub struct Point2f32 {
    /// Coordinate vector.
    pub coords: Vector2f32;

    /// Construct a `Point2f32(x, y)`.
    pub static fn new(x_v: f32, y_v: f32): Point2f32 {
        return Point2f32{ coords: Vector2f32.new(x_v, y_v) };
    }

    /// Origin `(0, 0)`.
    pub static fn origin(): Point2f32 {
        return Point2f32{ coords: Vector2f32.zeros() };
    }

    /// Convert to `Point2` (`f64`).
    pub fn to_f64(): Point2 {
        return Point2.from_coords(_.coords.to_f64());
    }

    /// Convert from `Point2` (`f64`).
    pub static fn from_f64(p: Point2): Point2f32 {
        return Point2f32{ coords: Vector2f32.from_f64(p.coords) };
    }

    /// Distance to `other`.
    pub fn distance(other: Point2f32): f32 {
        return _.coords.sub(other.coords).norm();
    }

    /// Translate by `v`.
    pub fn add_vec(v: Vector2f32): Point2f32 {
        return Point2f32{ coords: _.coords.add(v) };
    }

    /// Displacement `self - other`.
    pub fn sub_point(other: Point2f32): Vector2f32 {
        return _.coords.sub(other.coords);
    }
}

/// 3D single-precision affine point (`nalgebra::Point3<f32>`).
@[Copy, Clone, Debug, PartialEq]
pub struct Point3f32 {
    /// Coordinate vector.
    pub coords: Vector3f32;

    /// Construct a `Point3f32(x, y, z)`.
    pub static fn new(x_v: f32, y_v: f32, z_v: f32): Point3f32 {
        return Point3f32{ coords: Vector3f32.new(x_v, y_v, z_v) };
    }

    /// Origin `(0, 0, 0)`.
    pub static fn origin(): Point3f32 {
        return Point3f32{ coords: Vector3f32.zeros() };
    }

    /// Convert to `Point3` (`f64`).
    pub fn to_f64(): Point3 {
        return Point3.from_coords(_.coords.to_f64());
    }

    /// Convert from `Point3` (`f64`).
    pub static fn from_f64(p: Point3): Point3f32 {
        return Point3f32{ coords: Vector3f32.from_f64(p.coords) };
    }

    /// Distance to `other`.
    pub fn distance(other: Point3f32): f32 {
        return _.coords.sub(other.coords).norm();
    }

    /// Translate by `v`.
    pub fn add_vec(v: Vector3f32): Point3f32 {
        return Point3f32{ coords: _.coords.add(v) };
    }

    /// Displacement `self - other`.
    pub fn sub_point(other: Point3f32): Vector3f32 {
        return _.coords.sub(other.coords);
    }

    /// Linear interpolation.
    pub fn lerp(other: Point3f32, t: f32): Point3f32 {
        return Point3f32{ coords: _.coords.lerp(other.coords, t) };
    }
}

/// 2D single-precision translation (`nalgebra::Translation2<f32>`).
@[Copy, Clone, Debug, PartialEq]
pub struct Translation2f32 {
    /// Translation vector.
    pub vector: Vector2f32;

    /// Construct `Translation2f32(x, y)`.
    pub static fn new(x_v: f32, y_v: f32): Translation2f32 {
        return Translation2f32{ vector: Vector2f32.new(x_v, y_v) };
    }

    /// Identity translation.
    pub static fn identity(): Translation2f32 {
        return Translation2f32{ vector: Vector2f32.zeros() };
    }

    /// Inverse translation.
    pub fn inverse(): Translation2f32 {
        return Translation2f32{ vector: _.vector.neg() };
    }

    /// Compose `self * rhs`.
    pub fn mul(rhs: Translation2f32): Translation2f32 {
        return Translation2f32{ vector: _.vector.add(rhs.vector) };
    }

    /// Transform a `Point2f32`.
    pub fn transform_point(pt: Point2f32): Point2f32 {
        return pt.add_vec(_.vector);
    }
}

/// 3D single-precision translation (`nalgebra::Translation3<f32>`).
@[Copy, Clone, Debug, PartialEq]
pub struct Translation3f32 {
    /// Translation vector.
    pub vector: Vector3f32;

    /// Construct `Translation3f32(x, y, z)`.
    pub static fn new(x_v: f32, y_v: f32, z_v: f32): Translation3f32 {
        return Translation3f32{ vector: Vector3f32.new(x_v, y_v, z_v) };
    }

    /// Identity translation.
    pub static fn identity(): Translation3f32 {
        return Translation3f32{ vector: Vector3f32.zeros() };
    }

    /// Inverse translation.
    pub fn inverse(): Translation3f32 {
        return Translation3f32{ vector: _.vector.neg() };
    }

    /// Compose `self * rhs`.
    pub fn mul(rhs: Translation3f32): Translation3f32 {
        return Translation3f32{ vector: _.vector.add(rhs.vector) };
    }

    /// Transform a `Point3f32`.
    pub fn transform_point(pt: Point3f32): Point3f32 {
        return pt.add_vec(_.vector);
    }

    /// Convert to `Translation3` (`f64`).
    pub fn to_f64(): Translation3 {
        return Translation3.from_vector(_.vector.to_f64());
    }
}

/// Single-precision quaternion (`nalgebra::Quaternion<f32>`).
@[Copy, Clone, Debug, PartialEq]
pub struct Quaternion32 {
    /// Coordinates `(i, j, k, w)`.
    pub coords: Vector4f32;

    /// Construct from `(w, i, j, k)`.
    pub static fn new(w_v: f32, i_v: f32, j_v: f32, k_v: f32): Quaternion32 {
        return Quaternion32{ coords: Vector4f32.new(i_v, j_v, k_v, w_v) };
    }

    /// Identity quaternion.
    pub static fn identity(): Quaternion32 {
        return Quaternion32.new(1.0 as f32, 0.0 as f32, 0.0 as f32, 0.0 as f32);
    }

    /// Convert to `Quaternion` (`f64`).
    pub fn to_f64(): Quaternion {
        return Quaternion{ coords: _.coords.to_f64() };
    }

    /// Convert from `Quaternion` (`f64`).
    pub static fn from_f64(q: Quaternion): Quaternion32 {
        return Quaternion32{ coords: Vector4f32.from_f64(q.coords) };
    }

    /// Quaternion conjugate.
    pub fn conjugate(): Quaternion32 {
        return Quaternion32{
            coords: Vector4f32.new(-_.coords.x, -_.coords.y, -_.coords.z, _.coords.w),
        };
    }

    /// Euclidean norm.
    pub fn norm(): f32 { return _.coords.norm(); }

    /// Normalize quaternion.
    pub fn normalize(): Quaternion32 {
        return Quaternion32{ coords: _.coords.normalize() };
    }

    /// Quaternion multiplication.
    pub fn mul(rhs: Quaternion32): Quaternion32 {
        return Quaternion32.from_f64(_.to_f64().mul(rhs.to_f64()));
    }
}

/// Single-precision unit quaternion (`nalgebra::UnitQuaternion<f32>`).
@[Copy, Clone, Debug, PartialEq]
pub struct UnitQuaternion32 {
    /// Underlying normalized `Quaternion32`.
    pub q: Quaternion32;

    /// Identity rotation.
    pub static fn identity(): UnitQuaternion32 {
        return UnitQuaternion32{ q: Quaternion32.identity() };
    }

    /// Construct from scaled axis `axisangle`.
    pub static fn from_scaled_axis(axisangle: Vector3f32): UnitQuaternion32 {
        return UnitQuaternion32{
            q: Quaternion32.from_f64(UnitQuaternion.from_scaled_axis(axisangle.to_f64()).q),
        };
    }

    /// Construct from Euler angles `(roll, pitch, yaw)`.
    pub static fn from_euler_angles(roll: f32, pitch: f32, yaw: f32): UnitQuaternion32 {
        return UnitQuaternion32{
            q: Quaternion32.from_f64(UnitQuaternion.from_euler_angles(roll as f64, pitch as f64, yaw as f64).q),
        };
    }

    /// Convert to `UnitQuaternion` (`f64`).
    pub fn to_f64(): UnitQuaternion {
        return UnitQuaternion.new_unchecked(_.q.to_f64());
    }

    /// Inverse rotation.
    pub fn inverse(): UnitQuaternion32 {
        return UnitQuaternion32{ q: _.q.conjugate() };
    }

    /// Compose `self * rhs`.
    pub fn mul(rhs: UnitQuaternion32): UnitQuaternion32 {
        return UnitQuaternion32{ q: _.q.mul(rhs.q) };
    }

    /// Spherical linear interpolation.
    pub fn slerp(other: UnitQuaternion32, t: f32): UnitQuaternion32 {
        return UnitQuaternion32{
            q: Quaternion32.from_f64(_.to_f64().slerp(other.to_f64(), t as f64).q),
        };
    }

    /// Rotate a `Vector3f32`.
    pub fn transform_vector(v: Vector3f32): Vector3f32 {
        return Vector3f32.from_f64(_.to_f64().transform_vector(v.to_f64()));
    }

    /// Rotate a `Point3f32`.
    pub fn transform_point(pt: Point3f32): Point3f32 {
        return Point3f32.from_f64(_.to_f64().transform_point(pt.to_f64()));
    }

    /// Convert to 4x4 homogeneous `Matrix4f32`.
    pub fn to_homogeneous(): Matrix4f32 {
        return Matrix4f32.from_f64(_.to_f64().to_homogeneous());
    }
}

/// Single-precision 3D isometry (`nalgebra::Isometry3<f32>`).
@[Copy, Clone, Debug, PartialEq]
pub struct Isometry3f32 {
    /// Rotation part.
    pub rotation: UnitQuaternion32;
    /// Translation part.
    pub translation: Translation3f32;

    /// Identity 3D isometry.
    pub static fn identity(): Isometry3f32 {
        return Isometry3f32{
            rotation: UnitQuaternion32.identity(),
            translation: Translation3f32.identity(),
        };
    }

    /// Construct from translation and scaled axis.
    pub static fn new(t: Vector3f32, axisangle: Vector3f32): Isometry3f32 {
        return Isometry3f32{
            rotation: UnitQuaternion32.from_scaled_axis(axisangle),
            translation: Translation3f32{ vector: t },
        };
    }

    /// Convert to `Isometry3` (`f64`).
    pub fn to_f64(): Isometry3 {
        return Isometry3.from_parts(_.translation.to_f64(), _.rotation.to_f64());
    }

    /// Inverse isometry.
    pub fn inverse(): Isometry3f32 {
        let inv = _.to_f64().inverse();
        return Isometry3f32{
            rotation: UnitQuaternion32{ q: Quaternion32.from_f64(inv.rotation.q) },
            translation: Translation3f32{ vector: Vector3f32.from_f64(inv.translation.vector) },
        };
    }

    /// Compose `self * rhs`.
    pub fn mul(rhs: Isometry3f32): Isometry3f32 {
        let res = _.to_f64().mul(rhs.to_f64());
        return Isometry3f32{
            rotation: UnitQuaternion32{ q: Quaternion32.from_f64(res.rotation.q) },
            translation: Translation3f32{ vector: Vector3f32.from_f64(res.translation.vector) },
        };
    }

    /// Transform a `Point3f32`.
    pub fn transform_point(pt: Point3f32): Point3f32 {
        return Point3f32.from_f64(_.to_f64().transform_point(pt.to_f64()));
    }

    /// Convert to 4x4 homogeneous `Matrix4f32`.
    pub fn to_homogeneous(): Matrix4f32 {
        return Matrix4f32.from_f64(_.to_f64().to_homogeneous());
    }
}

/// Single-precision 3D similarity (`nalgebra::Similarity3<f32>`).
@[Copy, Clone, Debug, PartialEq]
pub struct Similarity3f32 {
    /// Underlying isometry.
    pub isometry: Isometry3f32;
    /// Uniform scale factor.
    pub scaling_val: f32;

    /// Identity 3D similarity.
    pub static fn identity(): Similarity3f32 {
        return Similarity3f32{ isometry: Isometry3f32.identity(), scaling_val: 1.0 as f32 };
    }

    /// Transform a `Point3f32`.
    pub fn transform_point(pt: Point3f32): Point3f32 {
        let scaled = Point3f32{ coords: pt.coords.scale(_.scaling_val) };
        return _.isometry.transform_point(scaled);
    }

    /// Convert to 4x4 homogeneous `Matrix4f32`.
    pub fn to_homogeneous(): Matrix4f32 {
        return Matrix4f32.from_f64(Similarity3.from_isometry(_.isometry.to_f64(), _.scaling_val as f64).to_homogeneous());
    }
}

/// Single-precision 3D perspective projection (`nalgebra::Perspective3<f32>`).
@[Copy, Clone, Debug, PartialEq]
pub struct Perspective3f32 {
    /// Underlying 4x4 projection matrix.
    pub matrix: Matrix4f32;

    /// Construct `Perspective3f32(aspect, fovy, znear, zfar)`.
    pub static fn new(aspect_v: f32, fovy_v: f32, znear_v: f32, zfar_v: f32): Perspective3f32 {
        let p = Perspective3.new(aspect_v as f64, fovy_v as f64, znear_v as f64, zfar_v as f64);
        return Perspective3f32{ matrix: Matrix4f32.from_f64(p.matrix) };
    }

    /// Project a 3D point.
    pub fn project_point(pt: Point3f32): Point3f32 {
        let p64 = Perspective3.from_matrix_unchecked(_.matrix.to_f64());
        return Point3f32.from_f64(p64.project_point(pt.to_f64()));
    }
}

/// Single-precision 3D orthographic projection (`nalgebra::Orthographic3<f32>`).
@[Copy, Clone, Debug, PartialEq]
pub struct Orthographic3f32 {
    /// Underlying 4x4 orthographic matrix.
    pub matrix: Matrix4f32;

    /// Construct `Orthographic3f32(l, r, b, t, zn, zf)`.
    pub static fn new(l: f32, r: f32, b: f32, t: f32, zn: f32, zf: f32): Orthographic3f32 {
        let o = Orthographic3.new(l as f64, r as f64, b as f64, t as f64, zn as f64, zf as f64);
        return Orthographic3f32{ matrix: Matrix4f32.from_f64(o.matrix) };
    }

    /// Project a 3D point.
    pub fn project_point(pt: Point3f32): Point3f32 {
        let r = _.matrix.mul_vec(Vector4f32.new(pt.coords.x, pt.coords.y, pt.coords.z, 1.0 as f32));
        return Point3f32.new(r.x, r.y, r.z);
    }
}
/// 2D single-precision non-uniform scale (`nalgebra::Scale2<f32>`).
@[Copy, Clone, Debug, PartialEq]
pub struct Scale2f32 {
    /// Per-axis scale factors `(sx, sy)`.
    pub vector: Vector2f32;

    /// Construct a `Scale2f32`.
    pub static fn new(sx: f32, sy: f32): Scale2f32 {
        return Scale2f32{ vector: Vector2f32.new(sx, sy) };
    }

    /// Identity scale `(1, 1)`.
    pub static fn identity(): Scale2f32 {
        return Scale2f32.new(1.0 as f32, 1.0 as f32);
    }

    /// Compose two 2D scales.
    pub fn mul(rhs: Scale2f32): Scale2f32 {
        return Scale2f32{ vector: _.vector.component_mul(rhs.vector) };
    }

    /// Scale a `Point2f32`.
    pub fn transform_point(pt: Point2f32): Point2f32 {
        return Point2f32{ coords: pt.coords.component_mul(_.vector) };
    }

    /// Scale a `Vector2f32`.
    pub fn transform_vector(v: Vector2f32): Vector2f32 {
        return v.component_mul(_.vector);
    }
}

/// 3D single-precision non-uniform scale (`nalgebra::Scale3<f32>`).
@[Copy, Clone, Debug, PartialEq]
pub struct Scale3f32 {
    /// Per-axis scale factors `(sx, sy, sz)`.
    pub vector: Vector3f32;

    /// Construct a `Scale3f32`.
    pub static fn new(sx: f32, sy: f32, sz: f32): Scale3f32 {
        return Scale3f32{ vector: Vector3f32.new(sx, sy, sz) };
    }

    /// Identity scale `(1, 1, 1)`.
    pub static fn identity(): Scale3f32 {
        return Scale3f32.new(1.0 as f32, 1.0 as f32, 1.0 as f32);
    }

    /// Compose two 3D scales.
    pub fn mul(rhs: Scale3f32): Scale3f32 {
        return Scale3f32{ vector: _.vector.component_mul(rhs.vector) };
    }

    /// Scale a `Point3f32`.
    pub fn transform_point(pt: Point3f32): Point3f32 {
        return Point3f32{ coords: pt.coords.component_mul(_.vector) };
    }

    /// Scale a `Vector3f32`.
    pub fn transform_vector(v: Vector3f32): Vector3f32 {
        return v.component_mul(_.vector);
    }

    /// Convert to 4x4 homogeneous `Matrix4f32`.
    pub fn to_homogeneous(): Matrix4f32 {
        return Matrix4f32.new(
            _.vector.x, 0.0 as f32, 0.0 as f32, 0.0 as f32,
            0.0 as f32, _.vector.y, 0.0 as f32, 0.0 as f32,
            0.0 as f32, 0.0 as f32, _.vector.z, 0.0 as f32,
            0.0 as f32, 0.0 as f32, 0.0 as f32, 1.0 as f32,
        );
    }
}

/// 2D single-precision rotation matrix (`nalgebra::Rotation2<f32>`).
@[Copy, Clone, Debug, PartialEq]
pub struct Rotation2f32 {
    /// Underlying 2x2 rotation matrix.
    pub matrix: Matrix2f32;

    /// Identity 2D rotation.
    pub static fn identity(): Rotation2f32 {
        return Rotation2f32{ matrix: Matrix2f32.identity() };
    }

    /// Construct from angle in radians.
    pub static fn new(ang: f32): Rotation2f32 {
        return Rotation2f32{ matrix: Matrix2f32.from_f64(Rotation2.new(ang as f64).matrix) };
    }

    /// Inverse rotation.
    pub fn inverse(): Rotation2f32 {
        return Rotation2f32{ matrix: _.matrix.transpose() };
    }

    /// Compose `self * rhs`.
    pub fn mul(rhs: Rotation2f32): Rotation2f32 {
        return Rotation2f32{ matrix: _.matrix.mul(rhs.matrix) };
    }

    /// Rotate a `Vector2f32`.
    pub fn transform_vector(v: Vector2f32): Vector2f32 {
        return _.matrix.mul_vec(v);
    }

    /// Rotate a `Point2f32`.
    pub fn transform_point(pt: Point2f32): Point2f32 {
        return Point2f32{ coords: _.matrix.mul_vec(pt.coords) };
    }
}

/// 3D single-precision rotation matrix (`nalgebra::Rotation3<f32>`).
@[Copy, Clone, Debug, PartialEq]
pub struct Rotation3f32 {
    /// Underlying 3x3 rotation matrix.
    pub matrix: Matrix3f32;

    /// Identity 3D rotation.
    pub static fn identity(): Rotation3f32 {
        return Rotation3f32{ matrix: Matrix3f32.identity() };
    }

    /// Construct from scaled axis `axisangle`.
    pub static fn new(axisangle: Vector3f32): Rotation3f32 {
        return Rotation3f32{ matrix: Matrix3f32.from_f64(Rotation3.new(axisangle.to_f64()).matrix) };
    }

    /// Construct from Euler angles `(roll, pitch, yaw)`.
    pub static fn from_euler_angles(roll: f32, pitch: f32, yaw: f32): Rotation3f32 {
        return Rotation3f32{
            matrix: Matrix3f32.from_f64(Rotation3.from_euler_angles(roll as f64, pitch as f64, yaw as f64).matrix),
        };
    }

    /// Inverse rotation.
    pub fn inverse(): Rotation3f32 {
        return Rotation3f32{ matrix: _.matrix.transpose() };
    }

    /// Compose `self * rhs`.
    pub fn mul(rhs: Rotation3f32): Rotation3f32 {
        return Rotation3f32{ matrix: _.matrix.mul(rhs.matrix) };
    }

    /// Rotate a `Vector3f32`.
    pub fn transform_vector(v: Vector3f32): Vector3f32 {
        return _.matrix.mul_vec(v);
    }

    /// Rotate a `Point3f32`.
    pub fn transform_point(pt: Point3f32): Point3f32 {
        return Point3f32{ coords: _.matrix.mul_vec(pt.coords) };
    }

    /// Convert to 4x4 homogeneous `Matrix4f32`.
    pub fn to_homogeneous(): Matrix4f32 {
        return _.matrix.to_homogeneous();
    }
}

/// 2D single-precision direct isometry (`nalgebra::Isometry2<f32>`).
@[Copy, Clone, Debug, PartialEq]
pub struct Isometry2f32 {
    /// 2D rotation matrix.
    pub rotation: Rotation2f32;
    /// 2D translation.
    pub translation: Translation2f32;

    /// Identity 2D isometry.
    pub static fn identity(): Isometry2f32 {
        return Isometry2f32{ rotation: Rotation2f32.identity(), translation: Translation2f32.identity() };
    }

    /// Construct from translation and angle.
    pub static fn new(t: Vector2f32, ang: f32): Isometry2f32 {
        return Isometry2f32{
            rotation: Rotation2f32.new(ang),
            translation: Translation2f32{ vector: t },
        };
    }

    /// Inverse isometry.
    pub fn inverse(): Isometry2f32 {
        let r_inv = _.rotation.inverse();
        let t_inv = r_inv.transform_vector(_.translation.vector.neg());
        return Isometry2f32{ rotation: r_inv, translation: Translation2f32{ vector: t_inv } };
    }

    /// Compose `self * rhs`.
    pub fn mul(rhs: Isometry2f32): Isometry2f32 {
        let t = _.translation.vector.add(_.rotation.transform_vector(rhs.translation.vector));
        return Isometry2f32{ rotation: _.rotation.mul(rhs.rotation), translation: Translation2f32{ vector: t } };
    }

    /// Transform a `Point2f32`.
    pub fn transform_point(pt: Point2f32): Point2f32 {
        return _.translation.transform_point(_.rotation.transform_point(pt));
    }

    /// Transform a `Vector2f32`.
    pub fn transform_vector(v: Vector2f32): Vector2f32 {
        return _.rotation.transform_vector(v);
    }
}

/// 2D single-precision homogeneous transform (`nalgebra::Transform2<f32>`).
@[Copy, Clone, Debug, PartialEq]
pub struct Transform2f32 {
    /// Underlying 3x3 homogeneous matrix.
    pub matrix: Matrix3f32;

    /// Identity 2D transform.
    pub static fn identity(): Transform2f32 {
        return Transform2f32{ matrix: Matrix3f32.identity() };
    }

    /// Compose `self * rhs`.
    pub fn mul(rhs: Transform2f32): Transform2f32 {
        return Transform2f32{ matrix: _.matrix.mul(rhs.matrix) };
    }

    /// Try to invert.
    pub fn try_inverse(): Transform2f32? {
        if (inv := _.matrix.try_inverse()) {
            return Transform2f32{ matrix: inv };
        }
        return null;
    }

    /// Transform a `Point2f32`.
    pub fn transform_point(pt: Point2f32): Point2f32 {
        let r = _.matrix.mul_vec(Vector3f32.new(pt.coords.x, pt.coords.y, 1.0 as f32));
        if (f32_abs(r.z) > (1.0e-7 as f32) && r.z != (1.0 as f32)) {
            return Point2f32.new(r.x / r.z, r.y / r.z);
        }
        return Point2f32.new(r.x, r.y);
    }
}

/// 3D single-precision homogeneous transform (`nalgebra::Transform3<f32>`).
@[Copy, Clone, Debug, PartialEq]
pub struct Transform3f32 {
    /// Underlying 4x4 homogeneous matrix.
    pub matrix: Matrix4f32;

    /// Identity 3D transform.
    pub static fn identity(): Transform3f32 {
        return Transform3f32{ matrix: Matrix4f32.identity() };
    }

    /// Compose `self * rhs`.
    pub fn mul(rhs: Transform3f32): Transform3f32 {
        return Transform3f32{ matrix: _.matrix.mul(rhs.matrix) };
    }

    /// Try to invert.
    pub fn try_inverse(): Transform3f32? {
        if (inv := _.matrix.try_inverse()) {
            return Transform3f32{ matrix: inv };
        }
        return null;
    }

    /// Transform a `Point3f32`.
    pub fn transform_point(pt: Point3f32): Point3f32 {
        let r = _.matrix.mul_vec(Vector4f32.new(pt.coords.x, pt.coords.y, pt.coords.z, 1.0 as f32));
        if (f32_abs(r.w) > (1.0e-7 as f32) && r.w != (1.0 as f32)) {
            return Point3f32.new(r.x / r.w, r.y / r.w, r.z / r.w);
        }
        return Point3f32.new(r.x, r.y, r.z);
    }

    /// Transform a `Vector3f32`.
    pub fn transform_vector(v: Vector3f32): Vector3f32 {
        let r = _.matrix.mul_vec(Vector4f32.new(v.x, v.y, v.z, 0.0 as f32));
        return Vector3f32.new(r.x, r.y, r.z);
    }
}

/// Single-precision dual quaternion (`nalgebra::DualQuaternion<f32>`).
@[Copy, Clone, Debug, PartialEq]
pub struct DualQuaternion32 {
    /// Real quaternion part.
    pub real: Quaternion32;
    /// Dual quaternion part.
    pub dual: Quaternion32;

    /// Identity dual quaternion.
    pub static fn identity(): DualQuaternion32 {
        return DualQuaternion32{
            real: Quaternion32.identity(),
            dual: Quaternion32.new(0.0 as f32, 0.0 as f32, 0.0 as f32, 0.0 as f32),
        };
    }

    /// Conjugate.
    pub fn conjugate(): DualQuaternion32 {
        return DualQuaternion32{ real: _.real.conjugate(), dual: _.dual.conjugate() };
    }

    /// Dual quaternion product.
    pub fn mul(rhs: DualQuaternion32): DualQuaternion32 {
        let r_p = _.real.mul(rhs.real);
        let d1 = _.real.mul(rhs.dual);
        let d2 = _.dual.mul(rhs.real);
        let d_p = Quaternion32{ coords: d1.coords.add(d2.coords) };
        return DualQuaternion32{ real: r_p, dual: d_p };
    }
}

/// 1D single-precision affine point (`nalgebra::Point1<f32>`).
@[Copy, Clone, Debug, PartialEq]
pub struct Point1f32 {
    /// Coordinate scalar.
    pub x: f32;

    /// Construct a `Point1f32`.
    pub static fn new(x_v: f32): Point1f32 { return Point1f32{ x: x_v }; }
    /// Origin `(0.0)`.
    pub static fn origin(): Point1f32 { return Point1f32{ x: 0.0 as f32 }; }
    /// Distance to `other`.
    pub fn distance(other: Point1f32): f32 { return f32_abs(_.x - other.x); }
    /// Midpoint.
    pub fn center(other: Point1f32): Point1f32 { return Point1f32{ x: (0.5 as f32) * (_.x + other.x) }; }
    /// Linear interpolation.
    pub fn lerp(other: Point1f32, t: f32): Point1f32 { return Point1f32{ x: _.x + (other.x - _.x) * t }; }
    /// Scale relative to origin.
    pub fn scale(s: f32): Point1f32 { return Point1f32{ x: _.x * s }; }
    /// Reflect across origin.
    pub fn neg(): Point1f32 { return Point1f32{ x: -_.x }; }
}

/// 4D single-precision affine point (`nalgebra::Point4<f32>`).
@[Copy, Clone, Debug, PartialEq]
pub struct Point4f32 {
    /// Coordinate vector.
    pub coords: Vector4f32;

    /// Construct a `Point4f32`.
    pub static fn new(x_v: f32, y_v: f32, z_v: f32, w_v: f32): Point4f32 {
        return Point4f32{ coords: Vector4f32.new(x_v, y_v, z_v, w_v) };
    }
    /// Origin `(0, 0, 0, 0)`.
    pub static fn origin(): Point4f32 { return Point4f32{ coords: Vector4f32.zeros() }; }
    /// Distance to `other`.
    pub fn distance(other: Point4f32): f32 { return _.coords.sub(other.coords).norm(); }
    /// Midpoint.
    pub fn center(other: Point4f32): Point4f32 {
        return Point4f32{ coords: _.coords.add(other.coords).scale(0.5 as f32) };
    }
    /// Linear interpolation.
    pub fn lerp(other: Point4f32, t: f32): Point4f32 {
        return Point4f32{ coords: _.coords.lerp(other.coords, t) };
    }
    /// Translate by `v`.
    pub fn add_vec(v: Vector4f32): Point4f32 { return Point4f32{ coords: _.coords.add(v) }; }
    /// Displacement `self - other`.
    pub fn sub_point(other: Point4f32): Vector4f32 { return _.coords.sub(other.coords); }
    /// Scale relative to origin.
    pub fn scale(s: f32): Point4f32 { return Point4f32{ coords: _.coords.scale(s) }; }
}

/// 1D single-precision translation (`nalgebra::Translation1<f32>`).
@[Copy, Clone, Debug, PartialEq]
pub struct Translation1f32 {
    /// Scalar offset.
    pub x: f32;

    /// Construct a `Translation1f32`.
    pub static fn new(x_v: f32): Translation1f32 { return Translation1f32{ x: x_v }; }
    /// Identity translation.
    pub static fn identity(): Translation1f32 { return Translation1f32{ x: 0.0 as f32 }; }
    /// Inverse translation.
    pub fn inverse(): Translation1f32 { return Translation1f32{ x: -_.x }; }
    /// Compose `self * rhs`.
    pub fn mul(rhs: Translation1f32): Translation1f32 { return Translation1f32{ x: _.x + rhs.x }; }
    /// Transform `Point1f32`.
    pub fn transform_point(pt: Point1f32): Point1f32 { return Point1f32{ x: pt.x + _.x }; }
}

/// 4D single-precision translation (`nalgebra::Translation4<f32>`).
@[Copy, Clone, Debug, PartialEq]
pub struct Translation4f32 {
    /// 4D offset vector.
    pub vector: Vector4f32;

    /// Construct a `Translation4f32`.
    pub static fn new(x_v: f32, y_v: f32, z_v: f32, w_v: f32): Translation4f32 {
        return Translation4f32{ vector: Vector4f32.new(x_v, y_v, z_v, w_v) };
    }
    /// Identity translation.
    pub static fn identity(): Translation4f32 { return Translation4f32{ vector: Vector4f32.zeros() }; }
    /// Inverse translation.
    pub fn inverse(): Translation4f32 { return Translation4f32{ vector: _.vector.neg() }; }
    /// Compose `self * rhs`.
    pub fn mul(rhs: Translation4f32): Translation4f32 {
        return Translation4f32{ vector: _.vector.add(rhs.vector) };
    }
    /// Transform `Point4f32`.
    pub fn transform_point(pt: Point4f32): Point4f32 { return pt.add_vec(_.vector); }
}

/// 2D single-precision direct similarity (`nalgebra::Similarity2<f32>`).
@[Copy, Clone, Debug, PartialEq]
pub struct Similarity2f32 {
    /// Underlying 2D isometry.
    pub isometry: Isometry2f32;
    /// Uniform scale factor.
    pub scaling_val: f32;

    /// Identity 2D similarity.
    pub static fn identity(): Similarity2f32 {
        return Similarity2f32{ isometry: Isometry2f32.identity(), scaling_val: 1.0 as f32 };
    }
    /// Construct from translation, angle, and scale.
    pub static fn new(t: Vector2f32, ang: f32, s: f32): Similarity2f32 {
        return Similarity2f32{ isometry: Isometry2f32.new(t, ang), scaling_val: s };
    }
    /// Return scale factor.
    pub fn scaling(): f32 { return _.scaling_val; }
    /// Set scale factor.
    pub fn set_scaling(*_, s: f32) { _.scaling_val = s; }
    /// Inverse similarity.
    pub fn inverse(): Similarity2f32 {
        let inv_s = if (f32_abs(_.scaling_val) <= (1.0e-7 as f32)) { 1.0 as f32 } else { (1.0 as f32) / _.scaling_val };
        let r_inv = _.isometry.rotation.inverse();
        let t_inv = r_inv.transform_vector(_.isometry.translation.vector.neg()).scale(inv_s);
        return Similarity2f32{
            isometry: Isometry2f32{ rotation: r_inv, translation: Translation2f32{ vector: t_inv } },
            scaling_val: inv_s,
        };
    }
    /// Compose `self * rhs`.
    pub fn mul(rhs: Similarity2f32): Similarity2f32 {
        let t = _.isometry.translation.vector.add(
            _.isometry.rotation.transform_vector(rhs.isometry.translation.vector).scale(_.scaling_val),
        );
        return Similarity2f32{
            isometry: Isometry2f32{ rotation: _.isometry.rotation.mul(rhs.isometry.rotation), translation: Translation2f32{ vector: t } },
            scaling_val: _.scaling_val * rhs.scaling_val,
        };
    }
    /// Transform `Point2f32`.
    pub fn transform_point(pt: Point2f32): Point2f32 {
        return _.isometry.transform_point(Point2f32{ coords: pt.coords.scale(_.scaling_val) });
    }
    /// Transform `Vector2f32`.
    pub fn transform_vector(v: Vector2f32): Vector2f32 {
        return _.isometry.transform_vector(v.scale(_.scaling_val));
    }
}

/// Single-precision unit dual quaternion (`nalgebra::UnitDualQuaternion<f32>`).
@[Copy, Clone, Debug, PartialEq]
pub struct UnitDualQuaternion32 {
    /// Underlying normalized `DualQuaternion32`.
    pub dq: DualQuaternion32;

    /// Identity 3D rigid motion.
    pub static fn identity(): UnitDualQuaternion32 {
        return UnitDualQuaternion32{ dq: DualQuaternion32.identity() };
    }
    /// Construct from `Translation3f32` and `UnitQuaternion32`.
    pub static fn from_parts(t: Translation3f32, r: UnitQuaternion32): UnitDualQuaternion32 {
        let tq = Quaternion32.new(0.0 as f32, t.vector.x, t.vector.y, t.vector.z);
        let d = Quaternion32{ coords: tq.mul(r.q).coords.scale(0.5 as f32) };
        return UnitDualQuaternion32{ dq: DualQuaternion32{ real: r.q, dual: d } };
    }
    /// Extract rotation part.
    pub fn rotation(): UnitQuaternion32 { return UnitQuaternion32{ q: _.dq.real }; }
    /// Extract translation part.
    pub fn translation(): Translation3f32 {
        let tq = _.dq.dual.mul(_.dq.real.conjugate());
        return Translation3f32.new(tq.coords.x * (2.0 as f32), tq.coords.y * (2.0 as f32), tq.coords.z * (2.0 as f32));
    }
    /// Inverse rigid motion.
    pub fn inverse(): UnitDualQuaternion32 { return UnitDualQuaternion32{ dq: _.dq.conjugate() }; }
    /// Compose `self * rhs`.
    pub fn mul(rhs: UnitDualQuaternion32): UnitDualQuaternion32 {
        return UnitDualQuaternion32{ dq: _.dq.mul(rhs.dq) };
    }
    /// Transform `Point3f32`.
    pub fn transform_point(pt: Point3f32): Point3f32 {
        return _.translation().transform_point(_.rotation().transform_point(pt));
    }
    /// Transform `Vector3f32`.
    pub fn transform_vector(v: Vector3f32): Vector3f32 {
        return _.rotation().transform_vector(v);
    }
}

/// Single-precision 3D reflection across a plane (`nalgebra::Reflection3<f32>`).
@[Copy, Clone, Debug, PartialEq]
pub struct Reflection3f32 {
    /// Unit plane normal.
    pub normal: Vector3f32;
    /// Signed plane bias.
    pub bias: f32;

    /// Construct a `Reflection3f32`.
    pub static fn new(n: Vector3f32, b: f32): Reflection3f32 {
        return Reflection3f32{ normal: n.normalize(), bias: b };
    }
    /// Reflect a `Vector3f32`.
    pub fn reflect_vector(v: Vector3f32): Vector3f32 {
        let d = (2.0 as f32) * v.dot(_.normal);
        return v.sub(_.normal.scale(d));
    }
    /// Reflect a `Point3f32`.
    pub fn reflect_point(pt: Point3f32): Point3f32 {
        let d = (2.0 as f32) * (pt.coords.dot(_.normal) - _.bias);
        return Point3f32{ coords: pt.coords.sub(_.normal.scale(d)) };
    }
}

/// Static 3x3 tridiagonal matrix (`GeomTridiag3`).
@[Copy, Clone, Debug, PartialEq]
pub struct GeomTridiag3 {
    /// Sub-diagonal entries (`2`).
    pub sub_diag: [2]f64;
    /// Main diagonal entries (`3`).
    pub main_diag: [3]f64;
    /// Super-diagonal entries (`2`).
    pub sup_diag: [2]f64;

    /// Construct a zero 3x3 tridiagonal matrix.
    pub static fn zeros(): GeomTridiag3 {
        let lo: [2]f64 = [0.0, 0.0];
        let md: [3]f64 = [0.0, 0.0, 0.0];
        let hi: [2]f64 = [0.0, 0.0];
        return GeomTridiag3{ sub_diag: lo, main_diag: md, sup_diag: hi };
    }

    /// Construct a 1D discrete Laplacian tridiagonal matrix (`[-1, 2, -1]`).
    pub static fn laplacian(): GeomTridiag3 {
        let m = GeomTridiag3.zeros();
        let k: usize = 0;
        while (k < 3) { m.main_diag[k] = 2.0; k = k + 1; }
        let j: usize = 0;
        while (j < 2) { m.sub_diag[j] = -1.0; m.sup_diag[j] = -1.0; j = j + 1; }
        return m;
    }

    /// Trace `sum(main_diag)`.
    pub fn trace(): f64 {
        let acc: f64 = 0.0;
        let k: usize = 0;
        while (k < 3) { acc = acc + _.main_diag[k]; k = k + 1; }
        return acc;
    }

    /// Matrix-vector product `self * v`.
    pub fn mul_vec_buf(v: [3]f64): [3]f64 {
        let out: [3]f64 = [0.0, 0.0, 0.0];
        let k: usize = 0;
        while (k < 3) {
            let acc = _.main_diag[k] * v[k];
            if (k > 0) { acc = acc + _.sub_diag[k - 1] * v[k - 1]; }
            if (k + 1 < 3) { acc = acc + _.sup_diag[k] * v[k + 1]; }
            out[k] = acc;
            k = k + 1;
        }
        return out;
    }

    /// Addition of two tridiagonal matrices.
    pub fn add(rhs: GeomTridiag3): GeomTridiag3 {
        let out = GeomTridiag3.zeros();
        let k: usize = 0;
        while (k < 3) { out.main_diag[k] = _.main_diag[k] + rhs.main_diag[k]; k = k + 1; }
        let j: usize = 0;
        while (j < 2) {
            out.sub_diag[j] = _.sub_diag[j] + rhs.sub_diag[j];
            out.sup_diag[j] = _.sup_diag[j] + rhs.sup_diag[j];
            j = j + 1;
        }
        return out;
    }

    /// Scalar multiplication.
    pub fn scale(s: f64): GeomTridiag3 {
        let out = GeomTridiag3.zeros();
        let k: usize = 0;
        while (k < 3) { out.main_diag[k] = _.main_diag[k] * s; k = k + 1; }
        let j: usize = 0;
        while (j < 2) {
            out.sub_diag[j] = _.sub_diag[j] * s;
            out.sup_diag[j] = _.sup_diag[j] * s;
            j = j + 1;
        }
        return out;
    }

    /// Determinant via 3-term recurrence `d_k = a_k * d_(k-1) - b_(k-1) * c_(k-1) * d_(k-2)`.
    pub fn determinant(): f64 {
        let d_prev2: f64 = 1.0;
        let d_prev1 = _.main_diag[0];
        let k: usize = 1;
        while (k < 3) {
            let d_curr = _.main_diag[k] * d_prev1 - _.sub_diag[k - 1] * _.sup_diag[k - 1] * d_prev2;
            d_prev2 = d_prev1;
            d_prev1 = d_curr;
            k = k + 1;
        }
        return d_prev1;
    }
}


/// Static 4x4 tridiagonal matrix (`GeomTridiag4`).
@[Copy, Clone, Debug, PartialEq]
pub struct GeomTridiag4 {
    /// Sub-diagonal entries (`3`).
    pub sub_diag: [3]f64;
    /// Main diagonal entries (`4`).
    pub main_diag: [4]f64;
    /// Super-diagonal entries (`3`).
    pub sup_diag: [3]f64;

    /// Construct a zero 4x4 tridiagonal matrix.
    pub static fn zeros(): GeomTridiag4 {
        let lo: [3]f64 = [0.0, 0.0, 0.0];
        let md: [4]f64 = [0.0, 0.0, 0.0, 0.0];
        let hi: [3]f64 = [0.0, 0.0, 0.0];
        return GeomTridiag4{ sub_diag: lo, main_diag: md, sup_diag: hi };
    }

    /// Construct a 1D discrete Laplacian tridiagonal matrix (`[-1, 2, -1]`).
    pub static fn laplacian(): GeomTridiag4 {
        let m = GeomTridiag4.zeros();
        let k: usize = 0;
        while (k < 4) { m.main_diag[k] = 2.0; k = k + 1; }
        let j: usize = 0;
        while (j < 3) { m.sub_diag[j] = -1.0; m.sup_diag[j] = -1.0; j = j + 1; }
        return m;
    }

    /// Trace `sum(main_diag)`.
    pub fn trace(): f64 {
        let acc: f64 = 0.0;
        let k: usize = 0;
        while (k < 4) { acc = acc + _.main_diag[k]; k = k + 1; }
        return acc;
    }

    /// Matrix-vector product `self * v`.
    pub fn mul_vec_buf(v: [4]f64): [4]f64 {
        let out: [4]f64 = [0.0, 0.0, 0.0, 0.0];
        let k: usize = 0;
        while (k < 4) {
            let acc = _.main_diag[k] * v[k];
            if (k > 0) { acc = acc + _.sub_diag[k - 1] * v[k - 1]; }
            if (k + 1 < 4) { acc = acc + _.sup_diag[k] * v[k + 1]; }
            out[k] = acc;
            k = k + 1;
        }
        return out;
    }

    /// Addition of two tridiagonal matrices.
    pub fn add(rhs: GeomTridiag4): GeomTridiag4 {
        let out = GeomTridiag4.zeros();
        let k: usize = 0;
        while (k < 4) { out.main_diag[k] = _.main_diag[k] + rhs.main_diag[k]; k = k + 1; }
        let j: usize = 0;
        while (j < 3) {
            out.sub_diag[j] = _.sub_diag[j] + rhs.sub_diag[j];
            out.sup_diag[j] = _.sup_diag[j] + rhs.sup_diag[j];
            j = j + 1;
        }
        return out;
    }

    /// Scalar multiplication.
    pub fn scale(s: f64): GeomTridiag4 {
        let out = GeomTridiag4.zeros();
        let k: usize = 0;
        while (k < 4) { out.main_diag[k] = _.main_diag[k] * s; k = k + 1; }
        let j: usize = 0;
        while (j < 3) {
            out.sub_diag[j] = _.sub_diag[j] * s;
            out.sup_diag[j] = _.sup_diag[j] * s;
            j = j + 1;
        }
        return out;
    }

    /// Determinant via 3-term recurrence `d_k = a_k * d_(k-1) - b_(k-1) * c_(k-1) * d_(k-2)`.
    pub fn determinant(): f64 {
        let d_prev2: f64 = 1.0;
        let d_prev1 = _.main_diag[0];
        let k: usize = 1;
        while (k < 4) {
            let d_curr = _.main_diag[k] * d_prev1 - _.sub_diag[k - 1] * _.sup_diag[k - 1] * d_prev2;
            d_prev2 = d_prev1;
            d_prev1 = d_curr;
            k = k + 1;
        }
        return d_prev1;
    }
}


/// Static 5x5 tridiagonal matrix (`GeomTridiag5`).
@[Copy, Clone, Debug, PartialEq]
pub struct GeomTridiag5 {
    /// Sub-diagonal entries (`4`).
    pub sub_diag: [4]f64;
    /// Main diagonal entries (`5`).
    pub main_diag: [5]f64;
    /// Super-diagonal entries (`4`).
    pub sup_diag: [4]f64;

    /// Construct a zero 5x5 tridiagonal matrix.
    pub static fn zeros(): GeomTridiag5 {
        let lo: [4]f64 = [0.0, 0.0, 0.0, 0.0];
        let md: [5]f64 = [0.0, 0.0, 0.0, 0.0, 0.0];
        let hi: [4]f64 = [0.0, 0.0, 0.0, 0.0];
        return GeomTridiag5{ sub_diag: lo, main_diag: md, sup_diag: hi };
    }

    /// Construct a 1D discrete Laplacian tridiagonal matrix (`[-1, 2, -1]`).
    pub static fn laplacian(): GeomTridiag5 {
        let m = GeomTridiag5.zeros();
        let k: usize = 0;
        while (k < 5) { m.main_diag[k] = 2.0; k = k + 1; }
        let j: usize = 0;
        while (j < 4) { m.sub_diag[j] = -1.0; m.sup_diag[j] = -1.0; j = j + 1; }
        return m;
    }

    /// Trace `sum(main_diag)`.
    pub fn trace(): f64 {
        let acc: f64 = 0.0;
        let k: usize = 0;
        while (k < 5) { acc = acc + _.main_diag[k]; k = k + 1; }
        return acc;
    }

    /// Matrix-vector product `self * v`.
    pub fn mul_vec_buf(v: [5]f64): [5]f64 {
        let out: [5]f64 = [0.0, 0.0, 0.0, 0.0, 0.0];
        let k: usize = 0;
        while (k < 5) {
            let acc = _.main_diag[k] * v[k];
            if (k > 0) { acc = acc + _.sub_diag[k - 1] * v[k - 1]; }
            if (k + 1 < 5) { acc = acc + _.sup_diag[k] * v[k + 1]; }
            out[k] = acc;
            k = k + 1;
        }
        return out;
    }

    /// Addition of two tridiagonal matrices.
    pub fn add(rhs: GeomTridiag5): GeomTridiag5 {
        let out = GeomTridiag5.zeros();
        let k: usize = 0;
        while (k < 5) { out.main_diag[k] = _.main_diag[k] + rhs.main_diag[k]; k = k + 1; }
        let j: usize = 0;
        while (j < 4) {
            out.sub_diag[j] = _.sub_diag[j] + rhs.sub_diag[j];
            out.sup_diag[j] = _.sup_diag[j] + rhs.sup_diag[j];
            j = j + 1;
        }
        return out;
    }

    /// Scalar multiplication.
    pub fn scale(s: f64): GeomTridiag5 {
        let out = GeomTridiag5.zeros();
        let k: usize = 0;
        while (k < 5) { out.main_diag[k] = _.main_diag[k] * s; k = k + 1; }
        let j: usize = 0;
        while (j < 4) {
            out.sub_diag[j] = _.sub_diag[j] * s;
            out.sup_diag[j] = _.sup_diag[j] * s;
            j = j + 1;
        }
        return out;
    }

    /// Determinant via 3-term recurrence `d_k = a_k * d_(k-1) - b_(k-1) * c_(k-1) * d_(k-2)`.
    pub fn determinant(): f64 {
        let d_prev2: f64 = 1.0;
        let d_prev1 = _.main_diag[0];
        let k: usize = 1;
        while (k < 5) {
            let d_curr = _.main_diag[k] * d_prev1 - _.sub_diag[k - 1] * _.sup_diag[k - 1] * d_prev2;
            d_prev2 = d_prev1;
            d_prev1 = d_curr;
            k = k + 1;
        }
        return d_prev1;
    }
}
