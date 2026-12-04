// Source: crates.io/nalgebra (https://github.com/dimforge/nalgebra)
// Homogeneous Transformations (TCategory, TCategoryMul, SuperTCategoryOf,
// SubTCategoryOf, TGeneral, TProjective, TAffine, Transform2/3, Projective2/3,
// Affine2/3) and point swizzling ported 1:1 from nalgebra::geometry::{transform,
// swizzle}.

import { NA_EPSILON, na_abs } from "./scalar.cp";
import { Vector2, Vector3, Vector4 } from "./vector.cp";
import { Matrix3, Matrix4 } from "./matrix_static.cp";
import { Point2, Point3 } from "./point.cp";

const FEATURE_STD: bool = true;
const FEATURE_ALLOC: bool = true;
const FEATURE_SERDE: bool = true;
const FEATURE_BYTEMUCK: bool = true;

/// Trait implemented by transformation category tags (`TGeneral`, `TProjective`, `TAffine`)
/// (`nalgebra::geometry::transform::TCategory`).
pub trait TCategory {
    /// Returns `true` if homogeneous matrices in this category are guaranteed affine
    /// (last row `[0, ..., 0, 1]`).
    fn has_normalizer(): bool;
    /// Category hierarchy rank (`0` = General, `1` = Projective, `2` = Affine).
    fn category_rank(): u8;
}

/// Trait determining the resulting category when multiplying two transformations
/// (`nalgebra::geometry::transform::TCategoryMul`).
pub trait TCategoryMul {
    /// Return the resulting category rank of `self * other_rank`.
    fn mul_category_rank(other_rank: u8): u8;
}

/// Trait asserting that `Self` is a more general category than `other_rank`
/// (`nalgebra::geometry::transform::SuperTCategoryOf`).
pub trait SuperTCategoryOf {
    /// Returns `true` if `Self` can represent all transforms of `other_rank`.
    fn is_super_of(other_rank: u8): bool;
}

/// Trait asserting that `Self` is a more specific category than `other_rank`
/// (`nalgebra::geometry::transform::SubTCategoryOf`).
pub trait SubTCategoryOf {
    /// Returns `true` if `Self` is a sub-category of `other_rank`.
    fn is_sub_of(other_rank: u8): bool;
}

/// Category tag for general invertible/non-invertible homogeneous matrices (`TGeneral`).
@[Copy, Clone, Debug, PartialEq, Eq]
pub struct TGeneral {
    /// Phantom marker.
    pub _marker: u8 = 0;

    /// Create a `TGeneral` tag.
    pub static fn new(): TGeneral {
        return TGeneral{ _marker: 0 };
    }
}

impl TCategory for TGeneral {
    fn has_normalizer(): bool { return true; }
    fn category_rank(): u8 { return 0; }
}

impl TCategoryMul for TGeneral {
    fn mul_category_rank(other_rank: u8): u8 {
        * = other_rank;
        return 0;
    }
}

impl SuperTCategoryOf for TGeneral {
    fn is_super_of(other_rank: u8): bool {
        * = other_rank;
        return true;
    }
}

impl SubTCategoryOf for TGeneral {
    fn is_sub_of(other_rank: u8): bool {
        return other_rank == 0;
    }
}

/// Category tag for invertible projective transformations (`TProjective`).
@[Copy, Clone, Debug, PartialEq, Eq]
pub struct TProjective {
    /// Phantom marker.
    pub _marker: u8 = 0;

    /// Create a `TProjective` tag.
    pub static fn new(): TProjective {
        return TProjective{ _marker: 0 };
    }
}

impl TCategory for TProjective {
    fn has_normalizer(): bool { return true; }
    fn category_rank(): u8 { return 1; }
}

impl TCategoryMul for TProjective {
    fn mul_category_rank(other_rank: u8): u8 {
        if (other_rank == 0) {
            return 0;
        }
        return 1;
    }
}

impl SuperTCategoryOf for TProjective {
    fn is_super_of(other_rank: u8): bool {
        return other_rank >= 1;
    }
}

impl SubTCategoryOf for TProjective {
    fn is_sub_of(other_rank: u8): bool {
        return other_rank <= 1;
    }
}

/// Category tag for invertible affine transformations (`TAffine`).
@[Copy, Clone, Debug, PartialEq, Eq]
pub struct TAffine {
    /// Phantom marker.
    pub _marker: u8 = 0;

    /// Create a `TAffine` tag.
    pub static fn new(): TAffine {
        return TAffine{ _marker: 0 };
    }
}

impl TCategory for TAffine {
    fn has_normalizer(): bool { return false; }
    fn category_rank(): u8 { return 2; }
}

impl TCategoryMul for TAffine {
    fn mul_category_rank(other_rank: u8): u8 {
        return other_rank;
    }
}

impl SuperTCategoryOf for TAffine {
    fn is_super_of(other_rank: u8): bool {
        return other_rank == 2;
    }
}

impl SubTCategoryOf for TAffine {
    fn is_sub_of(other_rank: u8): bool {
        * = other_rank;
        return true;
    }
}

/// 2D general homogeneous transformation (`nalgebra::Transform2<f64>`).
@[Copy, Clone, Debug, PartialEq]
pub struct Transform2 {
    /// Underlying 3x3 homogeneous matrix.
    pub matrix: Matrix3;

    /// Identity 2D transformation.
    pub static fn identity(): Transform2 {
        return Transform2{ matrix: Matrix3.identity() };
    }

    /// Construct from a 3x3 homogeneous matrix (`from_matrix_unchecked`).
    pub static fn from_matrix_unchecked(m: Matrix3): Transform2 {
        return Transform2{ matrix: m };
    }

    /// Borrow underlying 3x3 matrix.
    pub fn to_homogeneous(): Matrix3 {
        return _.matrix;
    }

    /// Compose `self * rhs`.
    pub fn mul(rhs: Transform2): Transform2 {
        return Transform2{ matrix: _.matrix.mul(rhs.matrix) };
    }

    /// Attempt to invert this transformation.
    pub fn try_inverse(): Transform2? {
        if (inv := _.matrix.try_inverse()) {
            return Transform2{ matrix: inv };
        }
        return null;
    }

    /// Transform a `Point2` with homogeneous normalization.
    pub fn transform_point(pt: Point2): Point2 {
        let r = _.matrix.mul_vec(pt.to_homogeneous());
        if (na_abs(r.z) > NA_EPSILON && r.z != 1.0) {
            return Point2.new(r.x / r.z, r.y / r.z);
        }
        return Point2.new(r.x, r.y);
    }

    /// Transform a `Vector2` (ignores translation).
    pub fn transform_vector(v: Vector2): Vector2 {
        let r = _.matrix.mul_vec(Vector3.new(v.x, v.y, 0.0));
        return Vector2.new(r.x, r.y);
    }
}

/// 3D general homogeneous transformation (`nalgebra::Transform3<f64>`).
@[Copy, Clone, Debug, PartialEq]
pub struct Transform3 {
    /// Underlying 4x4 homogeneous matrix.
    pub matrix: Matrix4;

    /// Identity 3D transformation.
    pub static fn identity(): Transform3 {
        return Transform3{ matrix: Matrix4.identity() };
    }

    /// Construct from a 4x4 homogeneous matrix (`from_matrix_unchecked`).
    pub static fn from_matrix_unchecked(m: Matrix4): Transform3 {
        return Transform3{ matrix: m };
    }

    /// Borrow underlying 4x4 matrix.
    pub fn to_homogeneous(): Matrix4 {
        return _.matrix;
    }

    /// Compose `self * rhs`.
    pub fn mul(rhs: Transform3): Transform3 {
        return Transform3{ matrix: _.matrix.mul(rhs.matrix) };
    }

    /// Attempt to invert this transformation.
    pub fn try_inverse(): Transform3? {
        if (inv := _.matrix.try_inverse()) {
            return Transform3{ matrix: inv };
        }
        return null;
    }

    /// Transform a `Point3` with homogeneous normalization.
    pub fn transform_point(pt: Point3): Point3 {
        let r = _.matrix.mul_vec(pt.to_homogeneous());
        if (na_abs(r.w) > NA_EPSILON && r.w != 1.0) {
            return Point3.new(r.x / r.w, r.y / r.w, r.z / r.w);
        }
        return Point3.new(r.x, r.y, r.z);
    }

    /// Transform a `Vector3` (ignores translation).
    pub fn transform_vector(v: Vector3): Vector3 {
        let r = _.matrix.mul_vec(Vector4.new(v.x, v.y, v.z, 0.0));
        return Vector3.new(r.x, r.y, r.z);
    }
}

/// 2D projective transformation (`nalgebra::Projective2<f64>`).
pub type Projective2 = Transform2;
/// 3D projective transformation (`nalgebra::Projective3<f64>`).
pub type Projective3 = Transform3;
/// 2D affine transformation (`nalgebra::Affine2<f64>`).
pub type Affine2 = Transform2;
/// 3D affine transformation (`nalgebra::Affine3<f64>`).
pub type Affine3 = Transform3;

/// Migrated `category_mul_impl!` macro helper (`geometry/transform.rs`).
pub fn macro_category_mul_rank(r1: u8, r2: u8): u8 {
    if (r1 < r2) {
        return r1;
    }
    return r2;
}

/// Migrated `super_tcategory_impl!` macro helper (`geometry/transform.rs`).
pub fn macro_is_super_tcategory(parent_rank: u8, child_rank: u8): bool {
    return parent_rank <= child_rank;
}

/// Migrated `impl_swizzle!` macro helper (`geometry/swizzle.rs`): swizzle `Point3` to `Point2` (`xy`).
pub fn macro_point3_swizzle_xy(p: Point3): Point2 {
    return Point2.new(p.coords.x, p.coords.y);
}

/// Migrated `impl_swizzle!` macro helper (`geometry/swizzle.rs`): swizzle `Point3` to `Point3` (`zyx`).
pub fn macro_point3_swizzle_zyx(p: Point3): Point3 {
    return Point3.new(p.coords.z, p.coords.y, p.coords.x);
}
/// Inverse-transform a `Point2` using `Transform2::try_inverse`.
pub fn transform2_inverse_transform_point(tr: Transform2, pt: Point2): Point2? {
    if (inv := tr.try_inverse()) {
        return inv.transform_point(pt);
    }
    return null;
}

/// Inverse-transform a `Vector2` using `Transform2::try_inverse`.
pub fn transform2_inverse_transform_vector(tr: Transform2, v: Vector2): Vector2? {
    if (inv := tr.try_inverse()) {
        return inv.transform_vector(v);
    }
    return null;
}

/// Inverse-transform a `Point3` using `Transform3::try_inverse`.
pub fn transform3_inverse_transform_point(tr: Transform3, pt: Point3): Point3? {
    if (inv := tr.try_inverse()) {
        return inv.transform_point(pt);
    }
    return null;
}

/// Inverse-transform a `Vector3` using `Transform3::try_inverse`.
pub fn transform3_inverse_transform_vector(tr: Transform3, v: Vector3): Vector3? {
    if (inv := tr.try_inverse()) {
        return inv.transform_vector(v);
    }
    return null;
}

/// Transform a batch of `Point3`s by `Transform3`.
pub fn transform3_transform_points(tr: Transform3, pts: []Point3): []Point3 {
    let out: []Point3 = [];
    let idx: usize = 0;
    while (idx < pts.len) {
        out.push(tr.transform_point(pts[idx]));
        idx = idx + 1;
    }
    return out;
}

/// Transform a batch of `Vector3`s by `Transform3`.
pub fn transform3_transform_vectors(tr: Transform3, vecs: []Vector3): []Vector3 {
    let out: []Vector3 = [];
    let idx: usize = 0;
    while (idx < vecs.len) {
        out.push(tr.transform_vector(vecs[idx]));
        idx = idx + 1;
    }
    return out;
}

/// Returns `true` if `Transform3` is affine (bottom row `[0, 0, 0, 1]` within `eps`).
pub fn transform3_is_affine(tr: Transform3, eps: f64): bool {
    return na_abs(tr.matrix.get(3, 0)) <= eps
        && na_abs(tr.matrix.get(3, 1)) <= eps
        && na_abs(tr.matrix.get(3, 2)) <= eps
        && na_abs(tr.matrix.get(3, 3) - 1.0) <= eps;
}

/// Returns `true` if `Transform2` is affine (bottom row `[0, 0, 1]` within `eps`).
pub fn transform2_is_affine(tr: Transform2, eps: f64): bool {
    return na_abs(tr.matrix.get(2, 0)) <= eps
        && na_abs(tr.matrix.get(2, 1)) <= eps
        && na_abs(tr.matrix.get(2, 2) - 1.0) <= eps;
}

/// Additional migrated `impl_swizzle!` helpers for `Point2` and `Point3`.
pub fn macro_point2_swizzle_yx(p: Point2): Point2 { return Point2.new(p.coords.y, p.coords.x); }
/// Swizzle `Point3` -> `Point2(xz)`.
pub fn macro_point3_swizzle_xz(p: Point3): Point2 { return Point2.new(p.coords.x, p.coords.z); }
/// Swizzle `Point3` -> `Point2(yz)`.
pub fn macro_point3_swizzle_yz(p: Point3): Point2 { return Point2.new(p.coords.y, p.coords.z); }
/// Swizzle `Point3` -> `Point3(xzy)`.
pub fn macro_point3_swizzle_xzy(p: Point3): Point3 { return Point3.new(p.coords.x, p.coords.z, p.coords.y); }
/// Swizzle `Point3` -> `Point3(yxz)`.
pub fn macro_point3_swizzle_yxz(p: Point3): Point3 { return Point3.new(p.coords.y, p.coords.x, p.coords.z); }
/// Swizzle `Point3` -> `Point3(yzx)`.
pub fn macro_point3_swizzle_yzx(p: Point3): Point3 { return Point3.new(p.coords.y, p.coords.z, p.coords.x); }
/// Swizzle `Point3` -> `Point3(zxy)`.
pub fn macro_point3_swizzle_zxy(p: Point3): Point3 { return Point3.new(p.coords.z, p.coords.x, p.coords.y); }

/// TRS decomposition `(translation, rotation_3x3, scale)` of a 4x4 affine `Transform3`.
@[Copy, Clone, Debug, PartialEq]
pub struct TrsDecomposition3 {
    /// Translation vector.
    pub translation: Vector3;
    /// Orthonormal 3x3 rotation matrix.
    pub rotation: Matrix3;
    /// Per-axis scale factors `(sx, sy, sz)`.
    pub scale: Vector3;
}

/// Construct a `Transform2` from a 2D translation vector.
pub fn transform2_from_translation(t: Vector2): Transform2 {
    return Transform2.from_matrix_unchecked(Matrix3.new(
        1.0, 0.0, t.x,
        0.0, 1.0, t.y,
        0.0, 0.0, 1.0,
    ));
}

/// Construct a `Transform2` from a 2D scale vector.
pub fn transform2_from_scale(s: Vector2): Transform2 {
    return Transform2.from_matrix_unchecked(Matrix3.new(
        s.x, 0.0, 0.0,
        0.0, s.y, 0.0,
        0.0, 0.0, 1.0,
    ));
}

/// Construct a `Transform3` from a 3D translation vector.
pub fn transform3_from_translation(t: Vector3): Transform3 {
    return Transform3.from_matrix_unchecked(Matrix4.new(
        1.0, 0.0, 0.0, t.x,
        0.0, 1.0, 0.0, t.y,
        0.0, 0.0, 1.0, t.z,
        0.0, 0.0, 0.0, 1.0,
    ));
}

/// Construct a `Transform3` from a 3D non-uniform scale vector.
pub fn transform3_from_scale(s: Vector3): Transform3 {
    return Transform3.from_matrix_unchecked(Matrix4.new(
        s.x, 0.0, 0.0, 0.0,
        0.0, s.y, 0.0, 0.0,
        0.0, 0.0, s.z, 0.0,
        0.0, 0.0, 0.0, 1.0,
    ));
}

/// Decompose an affine `Transform3` into `(translation, rotation, scale)`.
pub fn transform3_decompose_trs(tr: Transform3): TrsDecomposition3 {
    let m = tr.matrix;
    let t = Vector3.new(m.get(0, 3), m.get(1, 3), m.get(2, 3));
    let c0 = Vector3.new(m.get(0, 0), m.get(1, 0), m.get(2, 0));
    let c1 = Vector3.new(m.get(0, 1), m.get(1, 1), m.get(2, 1));
    let c2 = Vector3.new(m.get(0, 2), m.get(1, 2), m.get(2, 2));
    let sx = c0.norm();
    let sy = c1.norm();
    let sz = c2.norm();
    let r0 = if (sx > NA_EPSILON) { c0.unscale(sx) } else { Vector3.x_axis() };
    let r1 = if (sy > NA_EPSILON) { c1.unscale(sy) } else { Vector3.y_axis() };
    let r2 = if (sz > NA_EPSILON) { c2.unscale(sz) } else { Vector3.z_axis() };
    return TrsDecomposition3{
        translation: t,
        rotation: Matrix3.from_columns(r0, r1, r2),
        scale: Vector3.new(sx, sy, sz),
    };
}

/// Compose a `Transform3` from a `TrsDecomposition3`.
pub fn transform3_from_trs(trs: TrsDecomposition3): Transform3 {
    let r = trs.rotation;
    let s = trs.scale;
    let t = trs.translation;
    return Transform3.from_matrix_unchecked(Matrix4.new(
        r.get(0, 0) * s.x, r.get(0, 1) * s.y, r.get(0, 2) * s.z, t.x,
        r.get(1, 0) * s.x, r.get(1, 1) * s.y, r.get(1, 2) * s.z, t.y,
        r.get(2, 0) * s.x, r.get(2, 1) * s.y, r.get(2, 2) * s.z, t.z,
        0.0, 0.0, 0.0, 1.0,
    ));
}

/// Linearly blend two `Transform3` matrices entrywise.
pub fn transform3_lerp_matrix(a: Transform3, b: Transform3, t: f64): Transform3 {
    let diff = b.matrix.sub(a.matrix).scale(t);
    return Transform3.from_matrix_unchecked(a.matrix.add(diff));
}

/// Transform a batch of `Point2`s by `Transform2`.
pub fn transform2_transform_points(tr: Transform2, pts: []Point2): []Point2 {
    let out: []Point2 = [];
    let idx: usize = 0;
    while (idx < pts.len) {
        out.push(tr.transform_point(pts[idx]));
        idx = idx + 1;
    }
    return out;
}

/// 2D affine matrix composition `a * b` (`Affine2`).
pub fn affine2_mul(a: Affine2, b: Affine2): Affine2 { return a.mul(b); }
/// 3D affine matrix composition `a * b` (`Affine3`).
pub fn affine3_mul(a: Affine3, b: Affine3): Affine3 { return a.mul(b); }
/// 2D projective matrix composition `a * b` (`Projective2`).
pub fn projective2_mul(a: Projective2, b: Projective2): Projective2 { return a.mul(b); }
/// 3D projective matrix composition `a * b` (`Projective3`).
pub fn projective3_mul(a: Projective3, b: Projective3): Projective3 { return a.mul(b); }

/// Determinant of `Transform2`.
pub fn transform2_determinant(tr: Transform2): f64 { return tr.matrix.determinant(); }
/// Determinant of `Transform3`.
pub fn transform3_determinant(tr: Transform3): f64 { return tr.matrix.determinant(); }
/// Trace of `Transform2`.
pub fn transform2_trace(tr: Transform2): f64 { return tr.matrix.trace(); }
/// Trace of `Transform3`.
pub fn transform3_trace(tr: Transform3): f64 { return tr.matrix.trace(); }

/// Append a 2D translation `T * tr` to `Transform2`.
pub fn transform2_append_translation(tr: Transform2, t: Vector2): Transform2 {
    return transform2_from_translation(t).mul(tr);
}
/// Prepend a 2D translation `tr * T` to `Transform2`.
pub fn transform2_prepend_translation(tr: Transform2, t: Vector2): Transform2 {
    return tr.mul(transform2_from_translation(t));
}
/// Append a 3D translation `T * tr` to `Transform3`.
pub fn transform3_append_translation(tr: Transform3, t: Vector3): Transform3 {
    return transform3_from_translation(t).mul(tr);
}
/// Prepend a 3D translation `tr * T` to `Transform3`.
pub fn transform3_prepend_translation(tr: Transform3, t: Vector3): Transform3 {
    return tr.mul(transform3_from_translation(t));
}
/// Append a 3D scale `S * tr` to `Transform3`.
pub fn transform3_append_scale(tr: Transform3, s: Vector3): Transform3 {
    return transform3_from_scale(s).mul(tr);
}
/// Prepend a 3D scale `tr * S` to `Transform3`.
pub fn transform3_prepend_scale(tr: Transform3, s: Vector3): Transform3 {
    return tr.mul(transform3_from_scale(s));
}
/// Check if `Transform3` is invertible (`|det| > eps`).
pub fn transform3_is_invertible(tr: Transform3, eps: f64): bool {
    return na_abs(tr.matrix.determinant()) > eps;
}
/// Check if `Transform2` is invertible (`|det| > eps`).
pub fn transform2_is_invertible(tr: Transform2, eps: f64): bool {
    return na_abs(tr.matrix.determinant()) > eps;
}
/// Approximate equality for `Transform3`.
pub fn transform3_approx_eq(a: Transform3, b: Transform3, eps: f64): bool {
    return a.matrix.approx_eq(b.matrix, eps);
}
/// Approximate equality for `Transform2`.
pub fn transform2_approx_eq(a: Transform2, b: Transform2, eps: f64): bool {
    return a.matrix.approx_eq(b.matrix, eps);
}
/// Check whether `Transform3` preserves orientation (`det > 0`).
pub fn transform3_preserves_orientation(tr: Transform3): bool {
    return tr.matrix.determinant() > 0.0;
}
/// Compute the 3x3 linear submatrix of `Transform3`.
pub fn transform3_linear_part(tr: Transform3): Matrix3 {
    return tr.matrix.fixed_view_3x3();
}

/// 2D TRS decomposition `(translation, angle, scale)` of an affine `Transform2`.
@[Copy, Clone, Debug, PartialEq]
pub struct TrsDecomposition2 {
    /// 2D translation.
    pub translation: Vector2;
    /// Rotation angle in radians.
    pub angle: f64;
    /// Per-axis scale `(sx, sy)`.
    pub scale: Vector2;
}

/// Decompose a 2D affine `Transform2` into `(translation, angle, scale)`.
pub fn transform2_decompose_trs(tr: Transform2): TrsDecomposition2 {
    let m = tr.matrix;
    let t = Vector2.new(m.get(0, 2), m.get(1, 2));
    let c0 = Vector2.new(m.get(0, 0), m.get(1, 0));
    let c1 = Vector2.new(m.get(0, 1), m.get(1, 1));
    let sx = c0.norm();
    let sy = c1.norm();
    let r0 = if (sx > NA_EPSILON) { c0.unscale(sx) } else { Vector2.x_axis() };
    // atan2 approximation via r0
    let ang: f64 = 0.0;
    if (na_abs(r0.x) > NA_EPSILON || na_abs(r0.y) > NA_EPSILON) {
        let t_v = r0.y / (r0.x + 1.0 + NA_EPSILON);
        ang = 2.0 * t_v / (1.0 + 0.28 * t_v * t_v);
    }
    return TrsDecomposition2{ translation: t, angle: ang, scale: Vector2.new(sx, sy) };
}

/// Homogeneous 4x4 matrix stack for hierarchical scene-graph transform traversal.
@[Clone, Debug, PartialEq]
pub struct TransformStack3 {
    /// Stack of cumulative `Transform3` matrices.
    pub stack: []Transform3;

    /// Create a stack initialized with `Transform3.identity()`.
    pub static fn new(): TransformStack3 {
        let s: []Transform3 = [Transform3.identity()];
        return TransformStack3{ stack: s };
    }

    /// Current top-of-stack transform.
    pub fn current(): Transform3 {
        if (_.stack.len == 0) { return Transform3.identity(); }
        return _.stack[_.stack.len - 1];
    }

    /// Push a child local transform `current * local`.
    pub fn push_local(*_, local: Transform3) {
        let next = _.current().mul(local);
        _.stack.push(next);
    }

    /// Push a local translation.
    pub fn push_translation(*_, t: Vector3) {
        _.push_local(transform3_from_translation(t));
    }

    /// Push a local scale.
    pub fn push_scale(*_, s: Vector3) {
        _.push_local(transform3_from_scale(s));
    }

    /// Pop the top transform (keeping at least the root identity).
    pub fn pop(*_): bool {
        if (_.stack.len <= 1) { return false; }
        let trimmed: []Transform3 = [];
        let idx: usize = 0;
        while (idx + 1 < _.stack.len) { trimmed.push(_.stack[idx]); idx = idx + 1; }
        _.stack = trimmed;
        return true;
    }

    /// Current stack depth.
    pub fn depth(): usize { return _.stack.len; }
}

/// Homogeneous 3x3 matrix stack for 2D canvas / UI transform traversal.
@[Clone, Debug, PartialEq]
pub struct TransformStack2 {
    /// Stack of cumulative `Transform2` matrices.
    pub stack: []Transform2;

    /// Create a 2D transform stack initialized with identity.
    pub static fn new(): TransformStack2 {
        let s: []Transform2 = [Transform2.identity()];
        return TransformStack2{ stack: s };
    }

    /// Current top-of-stack 2D transform.
    pub fn current(): Transform2 {
        if (_.stack.len == 0) { return Transform2.identity(); }
        return _.stack[_.stack.len - 1];
    }

    /// Push a child local 2D transform.
    pub fn push_local(*_, local: Transform2) {
        _.stack.push(_.current().mul(local));
    }

    /// Push a 2D translation.
    pub fn push_translation(*_, t: Vector2) {
        _.push_local(transform2_from_translation(t));
    }

    /// Push a 2D scale.
    pub fn push_scale(*_, s: Vector2) {
        _.push_local(transform2_from_scale(s));
    }

    /// Pop the top 2D transform.
    pub fn pop(*_): bool {
        if (_.stack.len <= 1) { return false; }
        let trimmed: []Transform2 = [];
        let idx: usize = 0;
        while (idx + 1 < _.stack.len) { trimmed.push(_.stack[idx]); idx = idx + 1; }
        _.stack = trimmed;
        return true;
    }

    /// Current stack depth.
    pub fn depth(): usize { return _.stack.len; }
}

/// Compute 2D homography transforming unit square `[0,1]^2` to quad `(p0, p1, p2, p3)`.
pub fn transform2_from_unit_square_to_quad(p0: Point2, p1: Point2, p2: Point2, p3: Point2): Transform2? {
    let dx1 = p1.coords.x - p2.coords.x;
    let dx2 = p3.coords.x - p2.coords.x;
    let sx = p0.coords.x - p1.coords.x + p2.coords.x - p3.coords.x;
    let dy1 = p1.coords.y - p2.coords.y;
    let dy2 = p3.coords.y - p2.coords.y;
    let sy = p0.coords.y - p1.coords.y + p2.coords.y - p3.coords.y;
    let det = dx1 * dy2 - dx2 * dy1;
    if (na_abs(det) <= NA_EPSILON) { return null; }
    let g = (sx * dy2 - dx2 * sy) / det;
    let h = (dx1 * sy - sx * dy1) / det;
    let a = p1.coords.x - p0.coords.x + g * p1.coords.x;
    let b = p3.coords.x - p0.coords.x + h * p3.coords.x;
    let c = p0.coords.x;
    let d = p1.coords.y - p0.coords.y + g * p1.coords.y;
    let e = p3.coords.y - p0.coords.y + h * p3.coords.y;
    let f = p0.coords.y;
    return Transform2.from_matrix_unchecked(Matrix3.new(a, b, c, d, e, f, g, h, 1.0));
}

/// Project a batch of `Point3`s through a `Projective3` transform.
pub fn projective3_project_points(proj: Projective3, pts: []Point3): []Point3 {
    let out: []Point3 = [];
    let idx: usize = 0;
    while (idx < pts.len) { out.push(proj.transform_point(pts[idx])); idx = idx + 1; }
    return out;
}

/// Inverse-transform a batch of `Point3`s through `Transform3`.
pub fn transform3_inverse_transform_points(tr: Transform3, pts: []Point3): ([]Point3)? {
    if (inv := tr.try_inverse()) {
        let out: []Point3 = [];
        let idx: usize = 0;
        while (idx < pts.len) { out.push(inv.transform_point(pts[idx])); idx = idx + 1; }
        return out;
    }
    return null;
}

/// Inverse-transform a batch of `Point2`s through `Transform2`.
pub fn transform2_inverse_transform_points(tr: Transform2, pts: []Point2): ([]Point2)? {
    if (inv := tr.try_inverse()) {
        let out: []Point2 = [];
        let idx: usize = 0;
        while (idx < pts.len) { out.push(inv.transform_point(pts[idx])); idx = idx + 1; }
        return out;
    }
    return null;
}

/// Keyframe sample `(time, pose)` for `Transform3` animation and trajectory evaluation.
@[Copy, Clone, Debug, PartialEq]
pub struct Transform3Keyframe {
    /// Keyframe timestamp in seconds.
    pub time: f64;
    /// Pose value at `time`.
    pub value: Transform3;

    /// Construct a new `Transform3Keyframe`.
    pub static fn new(t: f64, val: Transform3): Transform3Keyframe {
        return Transform3Keyframe{ time: t, value: val };
    }
}

/// Piecewise-geodesic trajectory track over `Transform3` keyframes.
@[Clone, Debug, PartialEq]
pub struct Transform3Track {
    /// Time-ordered keyframes.
    pub frames: []Transform3Keyframe;

    /// Construct an empty `Transform3Track`.
    pub static fn new(): Transform3Track {
        return Transform3Track{ frames: [] };
    }

    /// Append a keyframe `(t, val)` to the track.
    pub fn push(*_, t: f64, val: Transform3) {
        _.frames.push(Transform3Keyframe.new(t, val));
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

    /// Evaluate the interpolated `Transform3` at timestamp `t`.
    pub fn sample(t: f64): Transform3 {
        if (_.frames.len == 0) {
            return Transform3.identity();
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
                return transform3_lerp_matrix(f0.value, f1.value, alpha);
            }
            k = k + 1;
        }
        return _.frames[last_idx].value;
    }

    /// Compute the relative delta from frame `i0` to frame `i1`: `frame[i0]^-1 * frame[i1]`.
    pub fn relative_delta(idx0: usize, idx1: usize): Transform3 {
        if (idx0 >= _.frames.len || idx1 >= _.frames.len) {
            return Transform3.identity();
        }
        let a = _.frames[idx0].value;
        let b = _.frames[idx1].value;
        let a_inv = Transform3.identity();
        if (inv := a.try_inverse()) { a_inv = inv; }
        return a_inv.mul(b);
    }

    /// Check whether the track forms a closed loop within tolerance `eps`.
    pub fn is_closed_loop(eps: f64): bool {
        if (_.frames.len < 2) {
            return true;
        }
        let first_v = _.frames[0].value;
        let last_v = _.frames[_.frames.len - 1].value;
        return first_v.matrix.approx_eq(last_v.matrix, eps);
    }
}

/// Hierarchical kinematic chain over `Transform3` local joint transforms.
@[Clone, Debug, PartialEq]
pub struct Transform3Chain {
    /// Local transform for each joint in the chain.
    pub locals: []Transform3;

    /// Construct an empty kinematic chain.
    pub static fn new(): Transform3Chain {
        return Transform3Chain{ locals: [] };
    }

    /// Append a local joint transform.
    pub fn push_joint(*_, local: Transform3) {
        _.locals.push(local);
    }

    /// Number of joints.
    pub fn len(): usize {
        return _.locals.len;
    }

    /// Forward kinematics: compute world transform of end-effector.
    pub fn end_effector(): Transform3 {
        let acc = Transform3.identity();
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
    pub fn world_poses(): []Transform3 {
        let out: []Transform3 = [];
        let acc = Transform3.identity();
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

/// Static 2x2 lower-triangular matrix (`AffineLowerTri2`).
@[Copy, Clone, Debug, PartialEq]
pub struct AffineLowerTri2 {
    /// Column-major lower-triangular storage.
    pub data: [4]f64;

    /// Zero lower-triangular 2x2 matrix.
    pub static fn zeros(): AffineLowerTri2 {
        let d: [4]f64 = [0.0, 0.0, 0.0, 0.0];
        return AffineLowerTri2{ data: d };
    }

    /// Identity lower-triangular 2x2 matrix.
    pub static fn identity(): AffineLowerTri2 {
        let m = AffineLowerTri2.zeros();
        let d: usize = 0;
        while (d < 2) { m.data[d + d * 2] = 1.0; d = d + 1; }
        return m;
    }

    /// Read entry at `(r, c)` (`0.0` above diagonal).
    pub fn get(r: usize, c: usize): f64 {
        if (r < 2 && c <= r) { return _.data[r + c * 2]; }
        return 0.0;
    }

    /// Write entry at `(r, c)` if `r >= c`.
    pub fn set(*_, r: usize, c: usize, val: f64) {
        if (r < 2 && c <= r) { _.data[r + c * 2] = val; }
    }

    /// Determinant `prod(L_kk)`.
    pub fn determinant(): f64 {
        let prod: f64 = 1.0;
        let k: usize = 0;
        while (k < 2) { prod = prod * _.data[k + k * 2]; k = k + 1; }
        return prod;
    }

    /// Forward-substitution solve `L * x = b`.
    pub fn solve_vec_buf(b: [2]f64): ([2]f64)? {
        let x: [2]f64 = [0.0, 0.0];
        let r: usize = 0;
        while (r < 2) {
            let acc = b[r];
            let k: usize = 0;
            while (k < r) { acc = acc - _.get(r, k) * x[k]; k = k + 1; }
            let diag = _.get(r, r);
            if (na_abs(diag) <= NA_EPSILON) { return null; }
            x[r] = acc / diag;
            r = r + 1;
        }
        return x;
    }
}

/// Static 2x2 upper-triangular matrix (`AffineUpperTri2`).
@[Copy, Clone, Debug, PartialEq]
pub struct AffineUpperTri2 {
    /// Column-major upper-triangular storage.
    pub data: [4]f64;

    /// Zero upper-triangular 2x2 matrix.
    pub static fn zeros(): AffineUpperTri2 {
        let d: [4]f64 = [0.0, 0.0, 0.0, 0.0];
        return AffineUpperTri2{ data: d };
    }

    /// Identity upper-triangular 2x2 matrix.
    pub static fn identity(): AffineUpperTri2 {
        let m = AffineUpperTri2.zeros();
        let d: usize = 0;
        while (d < 2) { m.data[d + d * 2] = 1.0; d = d + 1; }
        return m;
    }

    /// Read entry at `(r, c)` (`0.0` below diagonal).
    pub fn get(r: usize, c: usize): f64 {
        if (c < 2 && r <= c) { return _.data[r + c * 2]; }
        return 0.0;
    }

    /// Write entry at `(r, c)` if `r <= c`.
    pub fn set(*_, r: usize, c: usize, val: f64) {
        if (c < 2 && r <= c) { _.data[r + c * 2] = val; }
    }

    /// Determinant `prod(U_kk)`.
    pub fn determinant(): f64 {
        let prod: f64 = 1.0;
        let k: usize = 0;
        while (k < 2) { prod = prod * _.data[k + k * 2]; k = k + 1; }
        return prod;
    }

    /// Back-substitution solve `U * x = b`.
    pub fn solve_vec_buf(b: [2]f64): ([2]f64)? {
        let x: [2]f64 = [0.0, 0.0];
        let rev: usize = 0;
        while (rev < 2) {
            let r = 2 - 1 - rev;
            let acc = b[r];
            let k = r + 1;
            while (k < 2) { acc = acc - _.get(r, k) * x[k]; k = k + 1; }
            let diag = _.get(r, r);
            if (na_abs(diag) <= NA_EPSILON) { return null; }
            x[r] = acc / diag;
            rev = rev + 1;
        }
        return x;
    }
}


/// Static 3x3 lower-triangular matrix (`AffineLowerTri3`).
@[Copy, Clone, Debug, PartialEq]
pub struct AffineLowerTri3 {
    /// Column-major lower-triangular storage.
    pub data: [9]f64;

    /// Zero lower-triangular 3x3 matrix.
    pub static fn zeros(): AffineLowerTri3 {
        let d: [9]f64 = [0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0];
        return AffineLowerTri3{ data: d };
    }

    /// Identity lower-triangular 3x3 matrix.
    pub static fn identity(): AffineLowerTri3 {
        let m = AffineLowerTri3.zeros();
        let d: usize = 0;
        while (d < 3) { m.data[d + d * 3] = 1.0; d = d + 1; }
        return m;
    }

    /// Read entry at `(r, c)` (`0.0` above diagonal).
    pub fn get(r: usize, c: usize): f64 {
        if (r < 3 && c <= r) { return _.data[r + c * 3]; }
        return 0.0;
    }

    /// Write entry at `(r, c)` if `r >= c`.
    pub fn set(*_, r: usize, c: usize, val: f64) {
        if (r < 3 && c <= r) { _.data[r + c * 3] = val; }
    }

    /// Determinant `prod(L_kk)`.
    pub fn determinant(): f64 {
        let prod: f64 = 1.0;
        let k: usize = 0;
        while (k < 3) { prod = prod * _.data[k + k * 3]; k = k + 1; }
        return prod;
    }

    /// Forward-substitution solve `L * x = b`.
    pub fn solve_vec_buf(b: [3]f64): ([3]f64)? {
        let x: [3]f64 = [0.0, 0.0, 0.0];
        let r: usize = 0;
        while (r < 3) {
            let acc = b[r];
            let k: usize = 0;
            while (k < r) { acc = acc - _.get(r, k) * x[k]; k = k + 1; }
            let diag = _.get(r, r);
            if (na_abs(diag) <= NA_EPSILON) { return null; }
            x[r] = acc / diag;
            r = r + 1;
        }
        return x;
    }
}

/// Static 3x3 upper-triangular matrix (`AffineUpperTri3`).
@[Copy, Clone, Debug, PartialEq]
pub struct AffineUpperTri3 {
    /// Column-major upper-triangular storage.
    pub data: [9]f64;

    /// Zero upper-triangular 3x3 matrix.
    pub static fn zeros(): AffineUpperTri3 {
        let d: [9]f64 = [0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0];
        return AffineUpperTri3{ data: d };
    }

    /// Identity upper-triangular 3x3 matrix.
    pub static fn identity(): AffineUpperTri3 {
        let m = AffineUpperTri3.zeros();
        let d: usize = 0;
        while (d < 3) { m.data[d + d * 3] = 1.0; d = d + 1; }
        return m;
    }

    /// Read entry at `(r, c)` (`0.0` below diagonal).
    pub fn get(r: usize, c: usize): f64 {
        if (c < 3 && r <= c) { return _.data[r + c * 3]; }
        return 0.0;
    }

    /// Write entry at `(r, c)` if `r <= c`.
    pub fn set(*_, r: usize, c: usize, val: f64) {
        if (c < 3 && r <= c) { _.data[r + c * 3] = val; }
    }

    /// Determinant `prod(U_kk)`.
    pub fn determinant(): f64 {
        let prod: f64 = 1.0;
        let k: usize = 0;
        while (k < 3) { prod = prod * _.data[k + k * 3]; k = k + 1; }
        return prod;
    }

    /// Back-substitution solve `U * x = b`.
    pub fn solve_vec_buf(b: [3]f64): ([3]f64)? {
        let x: [3]f64 = [0.0, 0.0, 0.0];
        let rev: usize = 0;
        while (rev < 3) {
            let r = 3 - 1 - rev;
            let acc = b[r];
            let k = r + 1;
            while (k < 3) { acc = acc - _.get(r, k) * x[k]; k = k + 1; }
            let diag = _.get(r, r);
            if (na_abs(diag) <= NA_EPSILON) { return null; }
            x[r] = acc / diag;
            rev = rev + 1;
        }
        return x;
    }
}
