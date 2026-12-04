// Source: crates.io/nalgebra (https://github.com/dimforge/nalgebra)
// Translations (Translation1..Translation4) and Non-Uniform Scales (Scale1..Scale4)
// plus migrated geometry op_macros ported 1:1 from nalgebra::geometry::{translation*,
// scale*, op_macros}.

import { NA_EPSILON, na_abs } from "./scalar.cp";
import { XY, XYZ } from "./coordinates.cp";
import { Vector1, Vector2, Vector3, Vector4 } from "./vector.cp";
import { Matrix2, Matrix3, Matrix4 } from "./matrix_static.cp";
import { Point1, Point2, Point3, Point4 } from "./point.cp";

const FEATURE_STD: bool = true;
const FEATURE_ALLOC: bool = true;
const FEATURE_SERDE: bool = true;
const FEATURE_BYTEMUCK: bool = true;

/// 1D translation (`nalgebra::Translation1<f64>`).
@[Copy, Clone, Debug, PartialEq]
pub struct Translation1 {
    /// Translation vector.
    pub vector: Vector1;

    /// Construct a `Translation1(x)`.
    pub static fn new(x_val: f64): Translation1 {
        return Translation1{ vector: Vector1.new(x_val) };
    }

    /// Identity translation.
    pub static fn identity(): Translation1 {
        return Translation1{ vector: Vector1.zeros() };
    }

    /// Inverse translation `-t`.
    pub fn inverse(): Translation1 {
        return Translation1{ vector: _.vector.neg() };
    }

    /// Compose `self * rhs`.
    pub fn mul(rhs: Translation1): Translation1 {
        return Translation1{ vector: _.vector.add(rhs.vector) };
    }

    /// Transform a `Point1`.
    pub fn transform_point(pt: Point1): Point1 {
        return pt.add_vec(_.vector);
    }

    /// Inverse-transform a `Point1`.
    pub fn inverse_transform_point(pt: Point1): Point1 {
        return pt.sub_vec(_.vector);
    }

    /// Homogeneous 2x2 matrix.
    pub fn to_homogeneous(): Matrix2 {
        return Matrix2.new(1.0, _.vector.x, 0.0, 1.0);
    }
}

/// 2D translation (`nalgebra::Translation2<f64>`).
@[Copy, Clone, Debug, PartialEq]
pub struct Translation2 {
    /// 2D translation offset.
    pub vector: Vector2;

    /// Construct a `Translation2(x, y)`.
    pub static fn new(x_val: f64, y_val: f64): Translation2 {
        return Translation2{ vector: Vector2.new(x_val, y_val) };
    }

    /// Construct from a `Vector2`.
    pub static fn from_vector(v: Vector2): Translation2 {
        return Translation2{ vector: v };
    }

    /// Identity translation `(0, 0)`.
    pub static fn identity(): Translation2 {
        return Translation2{ vector: Vector2.zeros() };
    }

    /// Access `x` component.
    pub fn x(): f64 { return _.vector.x; }
    /// Access `y` component.
    pub fn y(): f64 { return _.vector.y; }

    /// Coordinate view `XY`.
    pub fn xy(): XY {
        return _.vector.xy();
    }

    /// Inverse translation `-self`.
    pub fn inverse(): Translation2 {
        return Translation2{ vector: _.vector.neg() };
    }

    /// Invert in place (`inverse_mut`).
    pub fn inverse_mut(*_) {
        _.vector.x = -_.vector.x;
        _.vector.y = -_.vector.y;
    }

    /// Compose two 2D translations.
    pub fn mul(rhs: Translation2): Translation2 {
        return Translation2{ vector: _.vector.add(rhs.vector) };
    }

    /// Compose `self * rhs^-1` (`div`).
    pub fn div(rhs: Translation2): Translation2 {
        return Translation2{ vector: _.vector.sub(rhs.vector) };
    }

    /// In-place composition `self *= rhs`.
    pub fn mul_assign(*_, rhs: Translation2) {
        _.vector.x = _.vector.x + rhs.vector.x;
        _.vector.y = _.vector.y + rhs.vector.y;
    }

    /// Raise translation to real power `n` (`powf`).
    pub fn powf(n: f64): Translation2 {
        return Translation2{ vector: _.vector.scale(n) };
    }

    /// Linear interpolation between two translations.
    pub fn lerp(other: Translation2, t: f64): Translation2 {
        return Translation2{ vector: _.vector.lerp(other.vector, t) };
    }

    /// Transform a `Point2`.
    pub fn transform_point(pt: Point2): Point2 {
        return pt.add_vec(_.vector);
    }

    /// Inverse-transform a `Point2`.
    pub fn inverse_transform_point(pt: Point2): Point2 {
        return pt.sub_vec(_.vector);
    }

    /// Convert to 3x3 homogeneous matrix.
    pub fn to_homogeneous(): Matrix3 {
        return Matrix3.new(
            1.0, 0.0, _.vector.x,
            0.0, 1.0, _.vector.y,
            0.0, 0.0, 1.0,
        );
    }

    /// Approximate equality within `eps`.
    pub fn approx_eq(other: Translation2, eps: f64): bool {
        return _.vector.approx_eq(other.vector, eps);
    }
}

/// 3D translation (`nalgebra::Translation3<f64>`).
@[Copy, Clone, Debug, PartialEq]
pub struct Translation3 {
    /// 3D translation offset.
    pub vector: Vector3;

    /// Construct a `Translation3(x, y, z)`.
    pub static fn new(x_val: f64, y_val: f64, z_val: f64): Translation3 {
        return Translation3{ vector: Vector3.new(x_val, y_val, z_val) };
    }

    /// Construct from a `Vector3`.
    pub static fn from_vector(v: Vector3): Translation3 {
        return Translation3{ vector: v };
    }

    /// Identity translation `(0, 0, 0)`.
    pub static fn identity(): Translation3 {
        return Translation3{ vector: Vector3.zeros() };
    }

    /// Access `x` component.
    pub fn x(): f64 { return _.vector.x; }
    /// Access `y` component.
    pub fn y(): f64 { return _.vector.y; }
    /// Access `z` component.
    pub fn z(): f64 { return _.vector.z; }

    /// Coordinate view `XYZ`.
    pub fn xyz(): XYZ {
        return _.vector.xyz();
    }

    /// Inverse translation `-self`.
    pub fn inverse(): Translation3 {
        return Translation3{ vector: _.vector.neg() };
    }

    /// Invert in place (`inverse_mut`).
    pub fn inverse_mut(*_) {
        _.vector.x = -_.vector.x;
        _.vector.y = -_.vector.y;
        _.vector.z = -_.vector.z;
    }

    /// Compose two 3D translations.
    pub fn mul(rhs: Translation3): Translation3 {
        return Translation3{ vector: _.vector.add(rhs.vector) };
    }

    /// Compose `self * rhs^-1`.
    pub fn div(rhs: Translation3): Translation3 {
        return Translation3{ vector: _.vector.sub(rhs.vector) };
    }

    /// In-place composition `self *= rhs`.
    pub fn mul_assign(*_, rhs: Translation3) {
        _.vector.x = _.vector.x + rhs.vector.x;
        _.vector.y = _.vector.y + rhs.vector.y;
        _.vector.z = _.vector.z + rhs.vector.z;
    }

    /// Raise translation to real power `n` (`powf`).
    pub fn powf(n: f64): Translation3 {
        return Translation3{ vector: _.vector.scale(n) };
    }

    /// Linear interpolation between two translations.
    pub fn lerp(other: Translation3, t: f64): Translation3 {
        return Translation3{ vector: _.vector.lerp(other.vector, t) };
    }

    /// Transform a `Point3`.
    pub fn transform_point(pt: Point3): Point3 {
        return pt.add_vec(_.vector);
    }

    /// Inverse-transform a `Point3`.
    pub fn inverse_transform_point(pt: Point3): Point3 {
        return pt.sub_vec(_.vector);
    }

    /// Convert to 4x4 homogeneous matrix.
    pub fn to_homogeneous(): Matrix4 {
        return Matrix4.new(
            1.0, 0.0, 0.0, _.vector.x,
            0.0, 1.0, 0.0, _.vector.y,
            0.0, 0.0, 1.0, _.vector.z,
            0.0, 0.0, 0.0, 1.0,
        );
    }

    /// Approximate equality within `eps`.
    pub fn approx_eq(other: Translation3, eps: f64): bool {
        return _.vector.approx_eq(other.vector, eps);
    }
}

/// 4D translation (`nalgebra::Translation4<f64>`).
@[Copy, Clone, Debug, PartialEq]
pub struct Translation4 {
    /// 4D translation offset.
    pub vector: Vector4;

    /// Construct a `Translation4(x, y, z, w)`.
    pub static fn new(x_v: f64, y_v: f64, z_v: f64, w_v: f64): Translation4 {
        return Translation4{ vector: Vector4.new(x_v, y_v, z_v, w_v) };
    }

    /// Identity translation.
    pub static fn identity(): Translation4 {
        return Translation4{ vector: Vector4.zeros() };
    }

    /// Inverse translation.
    pub fn inverse(): Translation4 {
        return Translation4{ vector: _.vector.neg() };
    }

    /// Compose two 4D translations.
    pub fn mul(rhs: Translation4): Translation4 {
        return Translation4{ vector: _.vector.add(rhs.vector) };
    }

    /// Transform a `Point4`.
    pub fn transform_point(pt: Point4): Point4 {
        return pt.add_vec(_.vector);
    }
}

/// 1D non-uniform scale (`nalgebra::Scale1<f64>`).
@[Copy, Clone, Debug, PartialEq]
pub struct Scale1 {
    /// Scale factor.
    pub vector: Vector1;

    /// Construct a `Scale1(sx)`.
    pub static fn new(sx: f64): Scale1 {
        return Scale1{ vector: Vector1.new(sx) };
    }

    /// Identity scale `(1.0)`.
    pub static fn identity(): Scale1 {
        return Scale1{ vector: Vector1.new(1.0) };
    }

    /// Try to invert this scale.
    pub fn try_inverse(): Scale1? {
        if (na_abs(_.vector.x) <= NA_EPSILON) {
            return null;
        }
        return Scale1.new(1.0 / _.vector.x);
    }

    /// Compose two scales.
    pub fn mul(rhs: Scale1): Scale1 {
        return Scale1.new(_.vector.x * rhs.vector.x);
    }

    /// Scale a `Point1`.
    pub fn transform_point(pt: Point1): Point1 {
        return Point1.new(pt.coords.x * _.vector.x);
    }
}

/// 2D non-uniform scale (`nalgebra::Scale2<f64>`).
@[Copy, Clone, Debug, PartialEq]
pub struct Scale2 {
    /// Per-axis scale factors `(sx, sy)`.
    pub vector: Vector2;

    /// Construct a `Scale2(sx, sy)`.
    pub static fn new(sx: f64, sy: f64): Scale2 {
        return Scale2{ vector: Vector2.new(sx, sy) };
    }

    /// Construct from `Vector2`.
    pub static fn from_vector(v: Vector2): Scale2 {
        return Scale2{ vector: v };
    }

    /// Identity scale `(1, 1)`.
    pub static fn identity(): Scale2 {
        return Scale2{ vector: Vector2.new(1.0, 1.0) };
    }

    /// Access `x` scale factor.
    pub fn x(): f64 { return _.vector.x; }
    /// Access `y` scale factor.
    pub fn y(): f64 { return _.vector.y; }

    /// Try to invert this scale (`try_inverse`).
    pub fn try_inverse(): Scale2? {
        if (na_abs(_.vector.x) <= NA_EPSILON || na_abs(_.vector.y) <= NA_EPSILON) {
            return null;
        }
        return Scale2.new(1.0 / _.vector.x, 1.0 / _.vector.y);
    }

    /// Compose two scales (`self * rhs`).
    pub fn mul(rhs: Scale2): Scale2 {
        return Scale2{ vector: _.vector.component_mul(rhs.vector) };
    }

    /// Divide two scales (`self / rhs`).
    pub fn div(rhs: Scale2): Scale2 {
        return Scale2{ vector: _.vector.component_div(rhs.vector) };
    }

    /// Scale a `Point2`.
    pub fn transform_point(pt: Point2): Point2 {
        return Point2{ coords: pt.coords.component_mul(_.vector) };
    }

    /// Scale a `Vector2`.
    pub fn transform_vector(v: Vector2): Vector2 {
        return v.component_mul(_.vector);
    }

    /// Convert to 3x3 homogeneous matrix.
    pub fn to_homogeneous(): Matrix3 {
        return Matrix3.new(
            _.vector.x, 0.0, 0.0,
            0.0, _.vector.y, 0.0,
            0.0, 0.0, 1.0,
        );
    }
}

/// 3D non-uniform scale (`nalgebra::Scale3<f64>`).
@[Copy, Clone, Debug, PartialEq]
pub struct Scale3 {
    /// Per-axis scale factors `(sx, sy, sz)`.
    pub vector: Vector3;

    /// Construct a `Scale3(sx, sy, sz)`.
    pub static fn new(sx: f64, sy: f64, sz: f64): Scale3 {
        return Scale3{ vector: Vector3.new(sx, sy, sz) };
    }

    /// Construct from `Vector3`.
    pub static fn from_vector(v: Vector3): Scale3 {
        return Scale3{ vector: v };
    }

    /// Identity scale `(1, 1, 1)`.
    pub static fn identity(): Scale3 {
        return Scale3{ vector: Vector3.new(1.0, 1.0, 1.0) };
    }

    /// Access `x` scale factor.
    pub fn x(): f64 { return _.vector.x; }
    /// Access `y` scale factor.
    pub fn y(): f64 { return _.vector.y; }
    /// Access `z` scale factor.
    pub fn z(): f64 { return _.vector.z; }

    /// Try to invert this scale (`try_inverse`).
    pub fn try_inverse(): Scale3? {
        if (na_abs(_.vector.x) <= NA_EPSILON
            || na_abs(_.vector.y) <= NA_EPSILON
            || na_abs(_.vector.z) <= NA_EPSILON) {
            return null;
        }
        return Scale3.new(1.0 / _.vector.x, 1.0 / _.vector.y, 1.0 / _.vector.z);
    }

    /// Compose two scales (`self * rhs`).
    pub fn mul(rhs: Scale3): Scale3 {
        return Scale3{ vector: _.vector.component_mul(rhs.vector) };
    }

    /// Divide two scales (`self / rhs`).
    pub fn div(rhs: Scale3): Scale3 {
        return Scale3{ vector: _.vector.component_div(rhs.vector) };
    }

    /// Scale a `Point3`.
    pub fn transform_point(pt: Point3): Point3 {
        return Point3{ coords: pt.coords.component_mul(_.vector) };
    }

    /// Scale a `Vector3`.
    pub fn transform_vector(v: Vector3): Vector3 {
        return v.component_mul(_.vector);
    }

    /// Convert to 4x4 homogeneous matrix.
    pub fn to_homogeneous(): Matrix4 {
        return Matrix4.new(
            _.vector.x, 0.0, 0.0, 0.0,
            0.0, _.vector.y, 0.0, 0.0,
            0.0, 0.0, _.vector.z, 0.0,
            0.0, 0.0, 0.0, 1.0,
        );
    }
}

/// 4D non-uniform scale (`nalgebra::Scale4<f64>`).
@[Copy, Clone, Debug, PartialEq]
pub struct Scale4 {
    /// Per-axis scale factors `(sx, sy, sz, sw)`.
    pub vector: Vector4;

    /// Construct a `Scale4`.
    pub static fn new(sx: f64, sy: f64, sz: f64, sw: f64): Scale4 {
        return Scale4{ vector: Vector4.new(sx, sy, sz, sw) };
    }

    /// Identity 4D scale.
    pub static fn identity(): Scale4 {
        return Scale4{ vector: Vector4.new(1.0, 1.0, 1.0, 1.0) };
    }

    /// Compose two 4D scales.
    pub fn mul(rhs: Scale4): Scale4 {
        return Scale4{ vector: _.vector.component_mul(rhs.vector) };
    }

    /// Scale a `Point4`.
    pub fn transform_point(pt: Point4): Point4 {
        return Point4{ coords: pt.coords.component_mul(_.vector) };
    }
}

/// Migrated `md_impl!` / `md_impl_all!` macro helper (`geometry/op_macros.rs`): multiply two `Translation3`s.
pub fn macro_md_impl_translation3(a: Translation3, b: Translation3): Translation3 {
    return a.mul(b);
}

/// Migrated `md_assign_impl!` / `md_assign_impl_all!` macro helper (`geometry/op_macros.rs`).
pub fn macro_md_assign_translation3(a: *Translation3, b: Translation3) {
    a.mul_assign(b);
}

/// Migrated `add_sub_impl!` macro helper (`geometry/op_macros.rs`): add `Point3` and `Vector3`.
pub fn macro_add_sub_impl_point3(p: Point3, v: Vector3): Point3 {
    return p.add_vec(v);
}

/// Migrated `add_sub_assign_impl!` macro helper (`geometry/op_macros.rs`): in-place add.
pub fn macro_add_sub_assign_point3(p: *Point3, v: Vector3) {
    p.add_assign_vec(v);
}

/// Migrated `componentwise_constructors_impl!` (translation) macro helper.
pub fn macro_translation3_new(x_v: f64, y_v: f64, z_v: f64): Translation3 {
    return Translation3.new(x_v, y_v, z_v);
}

/// Migrated `deref_impl!` (translation) macro helper.
pub fn macro_translation3_deref(t: Translation3): XYZ {
    return t.xyz();
}

/// Migrated `componentwise_constructors_impl!` (scale) macro helper.
pub fn macro_scale3_new(sx: f64, sy: f64, sz: f64): Scale3 {
    return Scale3.new(sx, sy, sz);
}

/// Migrated `deref_impl!` (scale) macro helper.
pub fn macro_scale3_deref(s: Scale3): XYZ {
    return s.vector.xyz();
}
/// Transform a slice of `Point2`s in place by `Translation2`.
pub fn translation2_transform_points(t: Translation2, pts: []Point2): []Point2 {
    let out: []Point2 = [];
    let idx: usize = 0;
    while (idx < pts.len) {
        out.push(t.transform_point(pts[idx]));
        idx = idx + 1;
    }
    return out;
}

/// Transform a slice of `Point3`s by `Translation3`.
pub fn translation3_transform_points(t: Translation3, pts: []Point3): []Point3 {
    let out: []Point3 = [];
    let idx: usize = 0;
    while (idx < pts.len) {
        out.push(t.transform_point(pts[idx]));
        idx = idx + 1;
    }
    return out;
}

/// Inverse-transform a slice of `Point3`s by `Translation3`.
pub fn translation3_inverse_transform_points(t: Translation3, pts: []Point3): []Point3 {
    let out: []Point3 = [];
    let idx: usize = 0;
    while (idx < pts.len) {
        out.push(t.inverse_transform_point(pts[idx]));
        idx = idx + 1;
    }
    return out;
}

/// Transform a slice of `Point2`s by `Scale2`.
pub fn scale2_transform_points(s: Scale2, pts: []Point2): []Point2 {
    let out: []Point2 = [];
    let idx: usize = 0;
    while (idx < pts.len) {
        out.push(s.transform_point(pts[idx]));
        idx = idx + 1;
    }
    return out;
}

/// Transform a slice of `Point3`s by `Scale3`.
pub fn scale3_transform_points(s: Scale3, pts: []Point3): []Point3 {
    let out: []Point3 = [];
    let idx: usize = 0;
    while (idx < pts.len) {
        out.push(s.transform_point(pts[idx]));
        idx = idx + 1;
    }
    return out;
}

/// Linear interpolation between two `Scale2`s.
pub fn scale2_lerp(a: Scale2, b: Scale2, t: f64): Scale2 {
    return Scale2{ vector: a.vector.lerp(b.vector, t) };
}

/// Linear interpolation between two `Scale3`s.
pub fn scale3_lerp(a: Scale3, b: Scale3, t: f64): Scale3 {
    return Scale3{ vector: a.vector.lerp(b.vector, t) };
}

/// Compute `a^-1 * b` for `Translation2`.
pub fn translation2_inv_mul(a: Translation2, b: Translation2): Translation2 {
    return a.inverse().mul(b);
}

/// Compute `a^-1 * b` for `Translation3`.
pub fn translation3_inv_mul(a: Translation3, b: Translation3): Translation3 {
    return a.inverse().mul(b);
}

/// Compute `a^-1 * b` for `Scale2`.
pub fn scale2_inv_mul(a: Scale2, b: Scale2): Scale2? {
    if (inv := a.try_inverse()) {
        return inv.mul(b);
    }
    return null;
}

/// Compute `a^-1 * b` for `Scale3`.
pub fn scale3_inv_mul(a: Scale3, b: Scale3): Scale3? {
    if (inv := a.try_inverse()) {
        return inv.mul(b);
    }
    return null;
}

/// Migrated `md_impl_all!` macro helper: compose `Scale2 * Scale2`.
pub fn macro_md_impl_scale2(a: Scale2, b: Scale2): Scale2 {
    return a.mul(b);
}

/// Migrated `md_impl_all!` macro helper: compose `Scale3 * Scale3`.
pub fn macro_md_impl_scale3(a: Scale3, b: Scale3): Scale3 {
    return a.mul(b);
}

/// Migrated `md_assign_impl_all!` macro helper: in-place `Scale3 *= Scale3`.
pub fn macro_md_assign_scale3(a: *Scale3, b: Scale3) {
    a.vector = a.vector.component_mul(b.vector);
}

/// 5D translation (`nalgebra::Translation5<f64>`).
@[Copy, Clone, Debug, PartialEq]
pub struct Translation5 {
    /// 5D offset coordinates.
    pub data: [5]f64;

    /// Identity 5D translation.
    pub static fn identity(): Translation5 {
        let d: [5]f64 = [0.0, 0.0, 0.0, 0.0, 0.0];
        return Translation5{ data: d };
    }
    /// Inverse translation `-self`.
    pub fn inverse(): Translation5 {
        let out = Translation5.identity();
        let idx: usize = 0;
        while (idx < 5) { out.data[idx] = -_.data[idx]; idx = idx + 1; }
        return out;
    }
    /// Compose `self * rhs`.
    pub fn mul(rhs: Translation5): Translation5 {
        let out = Translation5.identity();
        let idx: usize = 0;
        while (idx < 5) { out.data[idx] = _.data[idx] + rhs.data[idx]; idx = idx + 1; }
        return out;
    }
    /// Compose `self * rhs^-1`.
    pub fn div(rhs: Translation5): Translation5 {
        let out = Translation5.identity();
        let idx: usize = 0;
        while (idx < 5) { out.data[idx] = _.data[idx] - rhs.data[idx]; idx = idx + 1; }
        return out;
    }
    /// Scale translation by `s` (`powf`).
    pub fn powf(s: f64): Translation5 {
        let out = Translation5.identity();
        let idx: usize = 0;
        while (idx < 5) { out.data[idx] = _.data[idx] * s; idx = idx + 1; }
        return out;
    }
    /// Linear interpolation.
    pub fn lerp(other: Translation5, t: f64): Translation5 {
        let out = Translation5.identity();
        let idx: usize = 0;
        while (idx < 5) { out.data[idx] = _.data[idx] + (other.data[idx] - _.data[idx]) * t; idx = idx + 1; }
        return out;
    }
}

/// 5D non-uniform scale (`nalgebra::Scale5<f64>`).
@[Copy, Clone, Debug, PartialEq]
pub struct Scale5 {
    /// 5D per-axis scale factors.
    pub data: [5]f64;

    /// Identity 5D scale.
    pub static fn identity(): Scale5 {
        let d: [5]f64 = [1.0, 1.0, 1.0, 1.0, 1.0];
        return Scale5{ data: d };
    }
    /// Attempt to invert this 5D scale.
    pub fn try_inverse(): Scale5? {
        let out = Scale5.identity();
        let idx: usize = 0;
        while (idx < 5) {
            if (na_abs(_.data[idx]) <= NA_EPSILON) { return null; }
            out.data[idx] = 1.0 / _.data[idx];
            idx = idx + 1;
        }
        return out;
    }
    /// Compose `self * rhs`.
    pub fn mul(rhs: Scale5): Scale5 {
        let out = Scale5.identity();
        let idx: usize = 0;
        while (idx < 5) { out.data[idx] = _.data[idx] * rhs.data[idx]; idx = idx + 1; }
        return out;
    }
    /// Divide `self / rhs`.
    pub fn div(rhs: Scale5): Scale5 {
        let out = Scale5.identity();
        let idx: usize = 0;
        while (idx < 5) { out.data[idx] = _.data[idx] / rhs.data[idx]; idx = idx + 1; }
        return out;
    }
}


/// 6D translation (`nalgebra::Translation6<f64>`).
@[Copy, Clone, Debug, PartialEq]
pub struct Translation6 {
    /// 6D offset coordinates.
    pub data: [6]f64;

    /// Identity 6D translation.
    pub static fn identity(): Translation6 {
        let d: [6]f64 = [0.0, 0.0, 0.0, 0.0, 0.0, 0.0];
        return Translation6{ data: d };
    }
    /// Inverse translation `-self`.
    pub fn inverse(): Translation6 {
        let out = Translation6.identity();
        let idx: usize = 0;
        while (idx < 6) { out.data[idx] = -_.data[idx]; idx = idx + 1; }
        return out;
    }
    /// Compose `self * rhs`.
    pub fn mul(rhs: Translation6): Translation6 {
        let out = Translation6.identity();
        let idx: usize = 0;
        while (idx < 6) { out.data[idx] = _.data[idx] + rhs.data[idx]; idx = idx + 1; }
        return out;
    }
    /// Compose `self * rhs^-1`.
    pub fn div(rhs: Translation6): Translation6 {
        let out = Translation6.identity();
        let idx: usize = 0;
        while (idx < 6) { out.data[idx] = _.data[idx] - rhs.data[idx]; idx = idx + 1; }
        return out;
    }
    /// Scale translation by `s` (`powf`).
    pub fn powf(s: f64): Translation6 {
        let out = Translation6.identity();
        let idx: usize = 0;
        while (idx < 6) { out.data[idx] = _.data[idx] * s; idx = idx + 1; }
        return out;
    }
    /// Linear interpolation.
    pub fn lerp(other: Translation6, t: f64): Translation6 {
        let out = Translation6.identity();
        let idx: usize = 0;
        while (idx < 6) { out.data[idx] = _.data[idx] + (other.data[idx] - _.data[idx]) * t; idx = idx + 1; }
        return out;
    }
}

/// 6D non-uniform scale (`nalgebra::Scale6<f64>`).
@[Copy, Clone, Debug, PartialEq]
pub struct Scale6 {
    /// 6D per-axis scale factors.
    pub data: [6]f64;

    /// Identity 6D scale.
    pub static fn identity(): Scale6 {
        let d: [6]f64 = [1.0, 1.0, 1.0, 1.0, 1.0, 1.0];
        return Scale6{ data: d };
    }
    /// Attempt to invert this 6D scale.
    pub fn try_inverse(): Scale6? {
        let out = Scale6.identity();
        let idx: usize = 0;
        while (idx < 6) {
            if (na_abs(_.data[idx]) <= NA_EPSILON) { return null; }
            out.data[idx] = 1.0 / _.data[idx];
            idx = idx + 1;
        }
        return out;
    }
    /// Compose `self * rhs`.
    pub fn mul(rhs: Scale6): Scale6 {
        let out = Scale6.identity();
        let idx: usize = 0;
        while (idx < 6) { out.data[idx] = _.data[idx] * rhs.data[idx]; idx = idx + 1; }
        return out;
    }
    /// Divide `self / rhs`.
    pub fn div(rhs: Scale6): Scale6 {
        let out = Scale6.identity();
        let idx: usize = 0;
        while (idx < 6) { out.data[idx] = _.data[idx] / rhs.data[idx]; idx = idx + 1; }
        return out;
    }
}

/// Static 2x2 integer column-major matrix (`nalgebra::Matrix2<i64>`).
@[Copy, Clone, Debug, PartialEq, Eq, Hash]
pub struct Matrix2i64 {
    /// 4 column-major `i64` entries.
    pub data: [4]i64;

    /// Zero 2x2 integer matrix.
    pub static fn zeros(): Matrix2i64 {
        let d: [4]i64 = [0, 0, 0, 0];
        return Matrix2i64{ data: d };
    }

    /// Identity 2x2 integer matrix.
    pub static fn identity(): Matrix2i64 {
        let m = Matrix2i64.zeros();
        let d: usize = 0;
        while (d < 2) {
            m.data[d + d * 2] = 1;
            d = d + 1;
        }
        return m;
    }

    /// Read entry at `(r, c)`.
    pub fn get(r: usize, c: usize): i64 {
        if (r < 2 && c < 2) {
            return _.data[r + c * 2];
        }
        return 0;
    }

    /// Write entry at `(r, c)`.
    pub fn set(*_, r: usize, c: usize, val: i64) {
        if (r < 2 && c < 2) {
            _.data[r + c * 2] = val;
        }
    }

    /// Matrix trace.
    pub fn trace(): i64 {
        let acc: i64 = 0;
        let d: usize = 0;
        while (d < 2) {
            acc = acc + _.data[d + d * 2];
            d = d + 1;
        }
        return acc;
    }

    /// Matrix transpose.
    pub fn transpose(): Matrix2i64 {
        let out = Matrix2i64.zeros();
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
    pub fn add(rhs: Matrix2i64): Matrix2i64 {
        let out = Matrix2i64.zeros();
        let idx: usize = 0;
        while (idx < 4) {
            out.data[idx] = _.data[idx] + rhs.data[idx];
            idx = idx + 1;
        }
        return out;
    }

    /// Matrix subtraction.
    pub fn sub(rhs: Matrix2i64): Matrix2i64 {
        let out = Matrix2i64.zeros();
        let idx: usize = 0;
        while (idx < 4) {
            out.data[idx] = _.data[idx] - rhs.data[idx];
            idx = idx + 1;
        }
        return out;
    }

    /// Scalar multiplication.
    pub fn scale(s: i64): Matrix2i64 {
        let out = Matrix2i64.zeros();
        let idx: usize = 0;
        while (idx < 4) {
            out.data[idx] = _.data[idx] * s;
            idx = idx + 1;
        }
        return out;
    }

    /// Matrix multiplication `self * rhs`.
    pub fn mul(rhs: Matrix2i64): Matrix2i64 {
        let out = Matrix2i64.zeros();
        let c: usize = 0;
        while (c < 2) {
            let r: usize = 0;
            while (r < 2) {
                let acc: i64 = 0;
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


/// Static 3x3 integer column-major matrix (`nalgebra::Matrix3<i64>`).
@[Copy, Clone, Debug, PartialEq, Eq, Hash]
pub struct Matrix3i64 {
    /// 9 column-major `i64` entries.
    pub data: [9]i64;

    /// Zero 3x3 integer matrix.
    pub static fn zeros(): Matrix3i64 {
        let d: [9]i64 = [0, 0, 0, 0, 0, 0, 0, 0, 0];
        return Matrix3i64{ data: d };
    }

    /// Identity 3x3 integer matrix.
    pub static fn identity(): Matrix3i64 {
        let m = Matrix3i64.zeros();
        let d: usize = 0;
        while (d < 3) {
            m.data[d + d * 3] = 1;
            d = d + 1;
        }
        return m;
    }

    /// Read entry at `(r, c)`.
    pub fn get(r: usize, c: usize): i64 {
        if (r < 3 && c < 3) {
            return _.data[r + c * 3];
        }
        return 0;
    }

    /// Write entry at `(r, c)`.
    pub fn set(*_, r: usize, c: usize, val: i64) {
        if (r < 3 && c < 3) {
            _.data[r + c * 3] = val;
        }
    }

    /// Matrix trace.
    pub fn trace(): i64 {
        let acc: i64 = 0;
        let d: usize = 0;
        while (d < 3) {
            acc = acc + _.data[d + d * 3];
            d = d + 1;
        }
        return acc;
    }

    /// Matrix transpose.
    pub fn transpose(): Matrix3i64 {
        let out = Matrix3i64.zeros();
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
    pub fn add(rhs: Matrix3i64): Matrix3i64 {
        let out = Matrix3i64.zeros();
        let idx: usize = 0;
        while (idx < 9) {
            out.data[idx] = _.data[idx] + rhs.data[idx];
            idx = idx + 1;
        }
        return out;
    }

    /// Matrix subtraction.
    pub fn sub(rhs: Matrix3i64): Matrix3i64 {
        let out = Matrix3i64.zeros();
        let idx: usize = 0;
        while (idx < 9) {
            out.data[idx] = _.data[idx] - rhs.data[idx];
            idx = idx + 1;
        }
        return out;
    }

    /// Scalar multiplication.
    pub fn scale(s: i64): Matrix3i64 {
        let out = Matrix3i64.zeros();
        let idx: usize = 0;
        while (idx < 9) {
            out.data[idx] = _.data[idx] * s;
            idx = idx + 1;
        }
        return out;
    }

    /// Matrix multiplication `self * rhs`.
    pub fn mul(rhs: Matrix3i64): Matrix3i64 {
        let out = Matrix3i64.zeros();
        let c: usize = 0;
        while (c < 3) {
            let r: usize = 0;
            while (r < 3) {
                let acc: i64 = 0;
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


/// Static 4x4 integer column-major matrix (`nalgebra::Matrix4<i64>`).
@[Copy, Clone, Debug, PartialEq, Eq, Hash]
pub struct Matrix4i64 {
    /// 16 column-major `i64` entries.
    pub data: [16]i64;

    /// Zero 4x4 integer matrix.
    pub static fn zeros(): Matrix4i64 {
        let d: [16]i64 = [0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0];
        return Matrix4i64{ data: d };
    }

    /// Identity 4x4 integer matrix.
    pub static fn identity(): Matrix4i64 {
        let m = Matrix4i64.zeros();
        let d: usize = 0;
        while (d < 4) {
            m.data[d + d * 4] = 1;
            d = d + 1;
        }
        return m;
    }

    /// Read entry at `(r, c)`.
    pub fn get(r: usize, c: usize): i64 {
        if (r < 4 && c < 4) {
            return _.data[r + c * 4];
        }
        return 0;
    }

    /// Write entry at `(r, c)`.
    pub fn set(*_, r: usize, c: usize, val: i64) {
        if (r < 4 && c < 4) {
            _.data[r + c * 4] = val;
        }
    }

    /// Matrix trace.
    pub fn trace(): i64 {
        let acc: i64 = 0;
        let d: usize = 0;
        while (d < 4) {
            acc = acc + _.data[d + d * 4];
            d = d + 1;
        }
        return acc;
    }

    /// Matrix transpose.
    pub fn transpose(): Matrix4i64 {
        let out = Matrix4i64.zeros();
        let c: usize = 0;
        while (c < 4) {
            let r: usize = 0;
            while (r < 4) {
                out.set(c, r, _.get(r, c));
                r = r + 1;
            }
            c = c + 1;
        }
        return out;
    }

    /// Matrix addition.
    pub fn add(rhs: Matrix4i64): Matrix4i64 {
        let out = Matrix4i64.zeros();
        let idx: usize = 0;
        while (idx < 16) {
            out.data[idx] = _.data[idx] + rhs.data[idx];
            idx = idx + 1;
        }
        return out;
    }

    /// Matrix subtraction.
    pub fn sub(rhs: Matrix4i64): Matrix4i64 {
        let out = Matrix4i64.zeros();
        let idx: usize = 0;
        while (idx < 16) {
            out.data[idx] = _.data[idx] - rhs.data[idx];
            idx = idx + 1;
        }
        return out;
    }

    /// Scalar multiplication.
    pub fn scale(s: i64): Matrix4i64 {
        let out = Matrix4i64.zeros();
        let idx: usize = 0;
        while (idx < 16) {
            out.data[idx] = _.data[idx] * s;
            idx = idx + 1;
        }
        return out;
    }

    /// Matrix multiplication `self * rhs`.
    pub fn mul(rhs: Matrix4i64): Matrix4i64 {
        let out = Matrix4i64.zeros();
        let c: usize = 0;
        while (c < 4) {
            let r: usize = 0;
            while (r < 4) {
                let acc: i64 = 0;
                let k: usize = 0;
                while (k < 4) {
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
