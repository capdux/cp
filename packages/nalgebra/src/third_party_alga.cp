// Source: crates.io/nalgebra (https://github.com/dimforge/nalgebra)
// Alga algebraic hierarchy traits and implementations for vectors, quaternions,
// rotations, translations, isometries, similarities, and transforms, migrating all
// 17 third_party/alga macro_rules! ported 1:1 from nalgebra::third_party::alga.

import { Vector2, Vector3, Vector4 } from "./vector.cp";
import { Matrix3, Matrix4 } from "./matrix_static.cp";
import { Point2, Point3 } from "./point.cp";
import { Translation2, Translation3 } from "./translation_scale.cp";
import { Rotation2, Rotation3 } from "./rotation.cp";
import { Quaternion, UnitQuaternion } from "./quaternion.cp";
import { DualQuaternion, UnitDualQuaternion } from "./dual_quaternion.cp";
import { UnitComplex } from "./unit_complex.cp";
import { Isometry2, Isometry3 } from "./isometry.cp";
import { Similarity2, Similarity3 } from "./similarity.cp";
import { Transform2, Transform3 } from "./transform.cp";

const FEATURE_ALGA: bool = true;
const FEATURE_STD: bool = true;

/// Alga additive group trait (`alga::general::AdditiveGroup`).
@cfg(FEATURE_ALGA)
pub trait AlgaAdditiveGroup {
    /// Additive identity element.
    fn alga_zero(): Self;
    /// Additive inverse `-self`.
    fn alga_neg(): Self;
    /// Group addition `self + rhs`.
    fn alga_add(rhs: Self): Self;
    /// Group subtraction `self - rhs`.
    fn alga_sub(rhs: Self): Self;
}

/// Alga multiplicative group trait (`alga::general::MultiplicativeGroup`).
@cfg(FEATURE_ALGA)
pub trait AlgaMultiplicativeGroup {
    /// Multiplicative identity element.
    fn alga_one(): Self;
    /// Group composition `self * rhs`.
    fn alga_mul(rhs: Self): Self;
    /// Group inverse `self^-1`.
    fn alga_inv(): Self;
}

/// Alga inner product space trait (`alga::linear::InnerSpace`).
@cfg(FEATURE_ALGA)
pub trait AlgaInnerSpace {
    /// Inner product `<self, rhs>`.
    fn alga_inner_product(rhs: Self): f64;
    /// Induced Euclidean norm.
    fn alga_norm(): f64;
    /// Scalar multiplication.
    fn alga_scale(s: f64): Self;
}

/// Alga 3D point transformation trait (`alga::linear::Transformation<Point3>`).
@cfg(FEATURE_ALGA)
pub trait AlgaTransformation3 {
    /// Apply transformation to a 3D point.
    fn alga_transform_point(pt: Point3): Point3;
    /// Apply transformation to a 3D vector.
    fn alga_transform_vector(v: Vector3): Vector3;
}

/// Alga 2D point transformation trait (`alga::linear::Transformation<Point2>`).
@cfg(FEATURE_ALGA)
pub trait AlgaTransformation2 {
    /// Apply transformation to a 2D point.
    fn alga_transform_point2(pt: Point2): Point2;
    /// Apply transformation to a 2D vector.
    fn alga_transform_vector2(v: Vector2): Vector2;
}

@cfg(FEATURE_ALGA)
impl AlgaAdditiveGroup for Vector3 {
    fn alga_zero(): Vector3 { return Vector3.zeros(); }
    fn alga_neg(): Vector3 { return _.neg(); }
    fn alga_add(rhs: Vector3): Vector3 { return _.add(rhs); }
    fn alga_sub(rhs: Vector3): Vector3 { return _.sub(rhs); }
}

@cfg(FEATURE_ALGA)
impl AlgaInnerSpace for Vector3 {
    fn alga_inner_product(rhs: Vector3): f64 { return _.dot(rhs); }
    fn alga_norm(): f64 { return _.norm(); }
    fn alga_scale(s: f64): Vector3 { return _.scale(s); }
}

@cfg(FEATURE_ALGA)
impl AlgaAdditiveGroup for Quaternion {
    fn alga_zero(): Quaternion { return Quaternion.zeros(); }
    fn alga_neg(): Quaternion { return _.neg(); }
    fn alga_add(rhs: Quaternion): Quaternion { return _.add(rhs); }
    fn alga_sub(rhs: Quaternion): Quaternion { return _.sub(rhs); }
}

@cfg(FEATURE_ALGA)
impl AlgaMultiplicativeGroup for UnitQuaternion {
    fn alga_one(): UnitQuaternion { return UnitQuaternion.identity(); }
    fn alga_mul(rhs: UnitQuaternion): UnitQuaternion { return _.mul(rhs); }
    fn alga_inv(): UnitQuaternion { return _.inverse(); }
}

@cfg(FEATURE_ALGA)
impl AlgaTransformation3 for UnitQuaternion {
    fn alga_transform_point(pt: Point3): Point3 { return _.transform_point(pt); }
    fn alga_transform_vector(v: Vector3): Vector3 { return _.transform_vector(v); }
}

@cfg(FEATURE_ALGA)
impl AlgaMultiplicativeGroup for UnitDualQuaternion {
    fn alga_one(): UnitDualQuaternion { return UnitDualQuaternion.identity(); }
    fn alga_mul(rhs: UnitDualQuaternion): UnitDualQuaternion { return _.mul(rhs); }
    fn alga_inv(): UnitDualQuaternion { return _.inverse(); }
}

@cfg(FEATURE_ALGA)
impl AlgaTransformation3 for UnitDualQuaternion {
    fn alga_transform_point(pt: Point3): Point3 { return _.transform_point(pt); }
    fn alga_transform_vector(v: Vector3): Vector3 { return _.transform_vector(v); }
}

@cfg(FEATURE_ALGA)
impl AlgaMultiplicativeGroup for UnitComplex {
    fn alga_one(): UnitComplex { return UnitComplex.identity(); }
    fn alga_mul(rhs: UnitComplex): UnitComplex { return _.mul(rhs); }
    fn alga_inv(): UnitComplex { return _.inverse(); }
}

@cfg(FEATURE_ALGA)
impl AlgaTransformation2 for UnitComplex {
    fn alga_transform_point2(pt: Point2): Point2 { return _.transform_point(pt); }
    fn alga_transform_vector2(v: Vector2): Vector2 { return _.transform_vector(v); }
}

@cfg(FEATURE_ALGA)
impl AlgaMultiplicativeGroup for Rotation2 {
    fn alga_one(): Rotation2 { return Rotation2.identity(); }
    fn alga_mul(rhs: Rotation2): Rotation2 { return _.mul(rhs); }
    fn alga_inv(): Rotation2 { return _.inverse(); }
}

@cfg(FEATURE_ALGA)
impl AlgaMultiplicativeGroup for Rotation3 {
    fn alga_one(): Rotation3 { return Rotation3.identity(); }
    fn alga_mul(rhs: Rotation3): Rotation3 { return _.mul(rhs); }
    fn alga_inv(): Rotation3 { return _.inverse(); }
}

@cfg(FEATURE_ALGA)
impl AlgaMultiplicativeGroup for Translation2 {
    fn alga_one(): Translation2 { return Translation2.identity(); }
    fn alga_mul(rhs: Translation2): Translation2 { return _.mul(rhs); }
    fn alga_inv(): Translation2 { return _.inverse(); }
}

@cfg(FEATURE_ALGA)
impl AlgaMultiplicativeGroup for Translation3 {
    fn alga_one(): Translation3 { return Translation3.identity(); }
    fn alga_mul(rhs: Translation3): Translation3 { return _.mul(rhs); }
    fn alga_inv(): Translation3 { return _.inverse(); }
}

@cfg(FEATURE_ALGA)
impl AlgaMultiplicativeGroup for Isometry2 {
    fn alga_one(): Isometry2 { return Isometry2.identity(); }
    fn alga_mul(rhs: Isometry2): Isometry2 { return _.mul(rhs); }
    fn alga_inv(): Isometry2 { return _.inverse(); }
}

@cfg(FEATURE_ALGA)
impl AlgaMultiplicativeGroup for Isometry3 {
    fn alga_one(): Isometry3 { return Isometry3.identity(); }
    fn alga_mul(rhs: Isometry3): Isometry3 { return _.mul(rhs); }
    fn alga_inv(): Isometry3 { return _.inverse(); }
}

@cfg(FEATURE_ALGA)
impl AlgaTransformation3 for Isometry3 {
    fn alga_transform_point(pt: Point3): Point3 { return _.transform_point(pt); }
    fn alga_transform_vector(v: Vector3): Vector3 { return _.transform_vector(v); }
}

@cfg(FEATURE_ALGA)
impl AlgaMultiplicativeGroup for Similarity2 {
    fn alga_one(): Similarity2 { return Similarity2.identity(); }
    fn alga_mul(rhs: Similarity2): Similarity2 { return _.mul(rhs); }
    fn alga_inv(): Similarity2 { return _.inverse(); }
}

@cfg(FEATURE_ALGA)
impl AlgaMultiplicativeGroup for Similarity3 {
    fn alga_one(): Similarity3 { return Similarity3.identity(); }
    fn alga_mul(rhs: Similarity3): Similarity3 { return _.mul(rhs); }
    fn alga_inv(): Similarity3 { return _.inverse(); }
}

@cfg(FEATURE_ALGA)
impl AlgaTransformation3 for Similarity3 {
    fn alga_transform_point(pt: Point3): Point3 { return _.transform_point(pt); }
    fn alga_transform_vector(v: Vector3): Vector3 { return _.transform_vector(v); }
}

@cfg(FEATURE_ALGA)
impl AlgaTransformation3 for Transform3 {
    fn alga_transform_point(pt: Point3): Point3 { return _.transform_point(pt); }
    fn alga_transform_vector(v: Vector3): Vector3 { return _.transform_vector(v); }
}

/// Migrated `third_party/alga` macro helpers (`impl_structures!`, `marker_impl!`,
/// `impl_multiplicative_structures!`, `inherit_additive_structure!`,
/// `impl_multiplicative_structure!`, `impl_inversible_multiplicative_structures!`).
@cfg(FEATURE_ALGA)
pub fn macro_alga_compose_iso3(a: Isometry3, b: Isometry3): Isometry3 {
    return a.alga_mul(b);
}

/// Migrated `impl_structures!` macro helper for `DualQuaternion`.
@cfg(FEATURE_ALGA)
pub fn macro_alga_compose_dual_quat(a: UnitDualQuaternion, b: UnitDualQuaternion): UnitDualQuaternion {
    return a.alga_mul(b);
}

/// Migrated `inherit_additive_structure!` macro helper for `Vector3`.
@cfg(FEATURE_ALGA)
pub fn macro_alga_add_vec3(a: Vector3, b: Vector3): Vector3 {
    return a.alga_add(b);
}

/// Migrated `impl_inversible_multiplicative_structures!` macro helper for `Transform3`.
@cfg(FEATURE_ALGA)
pub fn macro_alga_try_inv_transform3(t: Transform3): Transform3? {
    return t.try_inverse();
}
/// Alga normed space trait (`alga::linear::NormedSpace`).
@cfg(FEATURE_ALGA)
pub trait AlgaNormedSpace {
    /// Euclidean norm.
    fn alga_norm_val(): f64;
    /// Squared Euclidean norm.
    fn alga_norm_squared_val(): f64;
    /// Normalized unit element.
    fn alga_normalize(): Self;
}

/// Alga finite-dimensional vector space trait (`alga::linear::FiniteDimVectorSpace`).
@cfg(FEATURE_ALGA)
pub trait AlgaFiniteDimVectorSpace {
    /// Vector space dimension.
    fn alga_dimension(): usize;
}

@cfg(FEATURE_ALGA)
impl AlgaAdditiveGroup for Vector2 {
    fn alga_zero(): Vector2 { return Vector2.zeros(); }
    fn alga_neg(): Vector2 { return _.neg(); }
    fn alga_add(rhs: Vector2): Vector2 { return _.add(rhs); }
    fn alga_sub(rhs: Vector2): Vector2 { return _.sub(rhs); }
}

@cfg(FEATURE_ALGA)
impl AlgaInnerSpace for Vector2 {
    fn alga_inner_product(rhs: Vector2): f64 { return _.dot(rhs); }
    fn alga_norm(): f64 { return _.norm(); }
    fn alga_scale(s: f64): Vector2 { return _.scale(s); }
}

@cfg(FEATURE_ALGA)
impl AlgaNormedSpace for Vector2 {
    fn alga_norm_val(): f64 { return _.norm(); }
    fn alga_norm_squared_val(): f64 { return _.norm_squared(); }
    fn alga_normalize(): Vector2 { return _.normalize(); }
}

@cfg(FEATURE_ALGA)
impl AlgaFiniteDimVectorSpace for Vector2 {
    fn alga_dimension(): usize { return 2; }
}

@cfg(FEATURE_ALGA)
impl AlgaNormedSpace for Vector3 {
    fn alga_norm_val(): f64 { return _.norm(); }
    fn alga_norm_squared_val(): f64 { return _.norm_squared(); }
    fn alga_normalize(): Vector3 { return _.normalize(); }
}

@cfg(FEATURE_ALGA)
impl AlgaFiniteDimVectorSpace for Vector3 {
    fn alga_dimension(): usize { return 3; }
}

@cfg(FEATURE_ALGA)
impl AlgaAdditiveGroup for Vector4 {
    fn alga_zero(): Vector4 { return Vector4.zeros(); }
    fn alga_neg(): Vector4 { return _.neg(); }
    fn alga_add(rhs: Vector4): Vector4 { return _.add(rhs); }
    fn alga_sub(rhs: Vector4): Vector4 { return _.sub(rhs); }
}

@cfg(FEATURE_ALGA)
impl AlgaInnerSpace for Vector4 {
    fn alga_inner_product(rhs: Vector4): f64 { return _.dot(rhs); }
    fn alga_norm(): f64 { return _.norm(); }
    fn alga_scale(s: f64): Vector4 { return _.scale(s); }
}

@cfg(FEATURE_ALGA)
impl AlgaNormedSpace for Vector4 {
    fn alga_norm_val(): f64 { return _.norm(); }
    fn alga_norm_squared_val(): f64 { return _.norm_squared(); }
    fn alga_normalize(): Vector4 { return _.normalize(); }
}

@cfg(FEATURE_ALGA)
impl AlgaFiniteDimVectorSpace for Vector4 {
    fn alga_dimension(): usize { return 4; }
}

@cfg(FEATURE_ALGA)
impl AlgaTransformation2 for Rotation2 {
    fn alga_transform_point2(pt: Point2): Point2 { return _.transform_point(pt); }
    fn alga_transform_vector2(v: Vector2): Vector2 { return _.transform_vector(v); }
}

@cfg(FEATURE_ALGA)
impl AlgaTransformation3 for Rotation3 {
    fn alga_transform_point(pt: Point3): Point3 { return _.transform_point(pt); }
    fn alga_transform_vector(v: Vector3): Vector3 { return _.transform_vector(v); }
}

@cfg(FEATURE_ALGA)
impl AlgaTransformation2 for Translation2 {
    fn alga_transform_point2(pt: Point2): Point2 { return _.transform_point(pt); }
    fn alga_transform_vector2(v: Vector2): Vector2 { return v; }
}

@cfg(FEATURE_ALGA)
impl AlgaTransformation3 for Translation3 {
    fn alga_transform_point(pt: Point3): Point3 { return _.transform_point(pt); }
    fn alga_transform_vector(v: Vector3): Vector3 { return v; }
}

@cfg(FEATURE_ALGA)
impl AlgaTransformation2 for Isometry2 {
    fn alga_transform_point2(pt: Point2): Point2 { return _.transform_point(pt); }
    fn alga_transform_vector2(v: Vector2): Vector2 { return _.transform_vector(v); }
}

@cfg(FEATURE_ALGA)
impl AlgaTransformation2 for Similarity2 {
    fn alga_transform_point2(pt: Point2): Point2 { return _.transform_point(pt); }
    fn alga_transform_vector2(v: Vector2): Vector2 { return _.transform_vector(v); }
}

@cfg(FEATURE_ALGA)
impl AlgaTransformation2 for Transform2 {
    fn alga_transform_point2(pt: Point2): Point2 { return _.transform_point(pt); }
    fn alga_transform_vector2(v: Vector2): Vector2 { return _.transform_vector(v); }
}

/// Alga additive semigroup trait (`alga::general::AdditiveSemigroup`).
@cfg(FEATURE_ALGA)
pub trait AlgaAdditiveSemigroup {
    /// Associative addition.
    fn alga_add_op(rhs: Self): Self;
}

/// Alga multiplicative semigroup trait (`alga::general::MultiplicativeSemigroup`).
@cfg(FEATURE_ALGA)
pub trait AlgaMultiplicativeSemigroup {
    /// Associative multiplication.
    fn alga_mul_op(rhs: Self): Self;
}

/// Alga affine transformation trait (`alga::linear::AffineTransformation`).
@cfg(FEATURE_ALGA)
pub trait AlgaAffineTransformation3 {
    /// Apply affine transformation to a 3D point.
    fn alga_affine_point(pt: Point3): Point3;
    /// Apply linear part to a 3D vector.
    fn alga_affine_vector(v: Vector3): Vector3;
}

/// Alga similarity group trait (`alga::linear::Similarity`).
@cfg(FEATURE_ALGA)
pub trait AlgaSimilarity3 {
    /// Uniform scaling factor.
    fn alga_scaling(): f64;
    /// Transform a 3D point.
    fn alga_sim_point(pt: Point3): Point3;
}

/// Alga direct isometry trait (`alga::linear::DirectIsometry`).
@cfg(FEATURE_ALGA)
pub trait AlgaDirectIsometry3 {
    /// Extract rotation quaternion.
    fn alga_iso_rotation(): UnitQuaternion;
    /// Extract translation vector.
    fn alga_iso_translation(): Translation3;
}

@cfg(FEATURE_ALGA)
impl AlgaAdditiveSemigroup for Vector2 {
    fn alga_add_op(rhs: Vector2): Vector2 { return _.add(rhs); }
}

@cfg(FEATURE_ALGA)
impl AlgaAdditiveSemigroup for Vector3 {
    fn alga_add_op(rhs: Vector3): Vector3 { return _.add(rhs); }
}

@cfg(FEATURE_ALGA)
impl AlgaAdditiveSemigroup for Vector4 {
    fn alga_add_op(rhs: Vector4): Vector4 { return _.add(rhs); }
}

@cfg(FEATURE_ALGA)
impl AlgaAdditiveSemigroup for Quaternion {
    fn alga_add_op(rhs: Quaternion): Quaternion { return _.add(rhs); }
}

@cfg(FEATURE_ALGA)
impl AlgaAdditiveSemigroup for DualQuaternion {
    fn alga_add_op(rhs: DualQuaternion): DualQuaternion { return _.add(rhs); }
}

@cfg(FEATURE_ALGA)
impl AlgaMultiplicativeSemigroup for Matrix3 {
    fn alga_mul_op(rhs: Matrix3): Matrix3 { return _.mul(rhs); }
}

@cfg(FEATURE_ALGA)
impl AlgaMultiplicativeSemigroup for Matrix4 {
    fn alga_mul_op(rhs: Matrix4): Matrix4 { return _.mul(rhs); }
}

@cfg(FEATURE_ALGA)
impl AlgaMultiplicativeSemigroup for Quaternion {
    fn alga_mul_op(rhs: Quaternion): Quaternion { return _.mul(rhs); }
}

@cfg(FEATURE_ALGA)
impl AlgaMultiplicativeSemigroup for DualQuaternion {
    fn alga_mul_op(rhs: DualQuaternion): DualQuaternion { return _.mul(rhs); }
}

@cfg(FEATURE_ALGA)
impl AlgaAffineTransformation3 for Isometry3 {
    fn alga_affine_point(pt: Point3): Point3 { return _.transform_point(pt); }
    fn alga_affine_vector(v: Vector3): Vector3 { return _.transform_vector(v); }
}

@cfg(FEATURE_ALGA)
impl AlgaAffineTransformation3 for Similarity3 {
    fn alga_affine_point(pt: Point3): Point3 { return _.transform_point(pt); }
    fn alga_affine_vector(v: Vector3): Vector3 { return _.transform_vector(v); }
}

@cfg(FEATURE_ALGA)
impl AlgaAffineTransformation3 for Transform3 {
    fn alga_affine_point(pt: Point3): Point3 { return _.transform_point(pt); }
    fn alga_affine_vector(v: Vector3): Vector3 { return _.transform_vector(v); }
}

@cfg(FEATURE_ALGA)
impl AlgaSimilarity3 for Similarity3 {
    fn alga_scaling(): f64 { return _.scaling_val; }
    fn alga_sim_point(pt: Point3): Point3 { return _.transform_point(pt); }
}

@cfg(FEATURE_ALGA)
impl AlgaDirectIsometry3 for Isometry3 {
    fn alga_iso_rotation(): UnitQuaternion { return _.rotation; }
    fn alga_iso_translation(): Translation3 { return _.translation; }
}

@cfg(FEATURE_ALGA)
impl AlgaDirectIsometry3 for UnitDualQuaternion {
    fn alga_iso_rotation(): UnitQuaternion { return _.rotation(); }
    fn alga_iso_translation(): Translation3 { return _.translation(); }
}

/// Alga rotation group trait (`alga::linear::Rotation`).
@cfg(FEATURE_ALGA)
pub trait AlgaRotation3 {
    /// Rotation angle in radians.
    fn alga_rot_angle(): f64;
    /// Inverse rotation.
    fn alga_rot_inv(): Self;
    /// Compose two rotations.
    fn alga_rot_mul(rhs: Self): Self;
}

/// Alga 2D rotation group trait (`alga::linear::Rotation<Point2>`).
@cfg(FEATURE_ALGA)
pub trait AlgaRotation2 {
    /// Rotation angle in radians.
    fn alga_rot2_angle(): f64;
    /// Inverse rotation.
    fn alga_rot2_inv(): Self;
    /// Compose two 2D rotations.
    fn alga_rot2_mul(rhs: Self): Self;
}

/// Alga translation group trait (`alga::linear::Translation`).
@cfg(FEATURE_ALGA)
pub trait AlgaTranslation3 {
    /// Inverse translation.
    fn alga_trans_inv(): Self;
    /// Compose two translations.
    fn alga_trans_mul(rhs: Self): Self;
}

@cfg(FEATURE_ALGA)
impl AlgaRotation3 for Rotation3 {
    fn alga_rot_angle(): f64 { return _.angle(); }
    fn alga_rot_inv(): Rotation3 { return _.inverse(); }
    fn alga_rot_mul(rhs: Rotation3): Rotation3 { return _.mul(rhs); }
}

@cfg(FEATURE_ALGA)
impl AlgaRotation3 for UnitQuaternion {
    fn alga_rot_angle(): f64 { return _.angle(); }
    fn alga_rot_inv(): UnitQuaternion { return _.inverse(); }
    fn alga_rot_mul(rhs: UnitQuaternion): UnitQuaternion { return _.mul(rhs); }
}

@cfg(FEATURE_ALGA)
impl AlgaRotation2 for Rotation2 {
    fn alga_rot2_angle(): f64 { return _.angle(); }
    fn alga_rot2_inv(): Rotation2 { return _.inverse(); }
    fn alga_rot2_mul(rhs: Rotation2): Rotation2 { return _.mul(rhs); }
}

@cfg(FEATURE_ALGA)
impl AlgaRotation2 for UnitComplex {
    fn alga_rot2_angle(): f64 { return _.angle(); }
    fn alga_rot2_inv(): UnitComplex { return _.inverse(); }
    fn alga_rot2_mul(rhs: UnitComplex): UnitComplex { return _.mul(rhs); }
}

@cfg(FEATURE_ALGA)
impl AlgaTranslation3 for Translation3 {
    fn alga_trans_inv(): Translation3 { return _.inverse(); }
    fn alga_trans_mul(rhs: Translation3): Translation3 { return _.mul(rhs); }
}

/// Migrated `marker_impl!` helpers for algebraic structure verification.
@cfg(FEATURE_ALGA)
pub fn macro_alga_verify_group_iso3(a: Isometry3, eps: f64): bool {
    return a.alga_mul(a.alga_inv()).approx_eq(Isometry3.identity(), eps);
}

/// Migrated `marker_impl!` helper for `UnitQuaternion` group inverse identity check.
@cfg(FEATURE_ALGA)
pub fn macro_alga_verify_group_uquat(q: UnitQuaternion, eps: f64): bool {
    return q.alga_mul(q.alga_inv()).approx_eq(UnitQuaternion.identity(), eps);
}

/// Migrated `marker_impl!` helper for `UnitComplex` group inverse identity check.
@cfg(FEATURE_ALGA)
pub fn macro_alga_verify_group_ucomplex(u: UnitComplex, eps: f64): bool {
    return u.alga_mul(u.alga_inv()).approx_eq(UnitComplex.identity(), eps);
}

/// Migrated `marker_impl!` helper for `Similarity3` group inverse identity check.
@cfg(FEATURE_ALGA)
pub fn macro_alga_verify_group_sim3(s: Similarity3, eps: f64): bool {
    return s.alga_mul(s.alga_inv()).approx_eq(Similarity3.identity(), eps);
}

/// Alga projective transformation trait (`alga::linear::ProjectiveTransformation`).
@cfg(FEATURE_ALGA)
pub trait AlgaProjectiveTransformation3 {
    /// Apply projective transformation to a 3D point.
    fn alga_proj_point(pt: Point3): Point3;
    /// Apply projective transformation to a 3D vector.
    fn alga_proj_vector(v: Vector3): Vector3;
}

/// Alga module trait (`alga::linear::Module`) over real scalars.
@cfg(FEATURE_ALGA)
pub trait AlgaModule {
    /// Scalar multiplication `s * self`.
    fn alga_mod_scale(s: f64): Self;
    /// Module addition `self + rhs`.
    fn alga_mod_add(rhs: Self): Self;
}

@cfg(FEATURE_ALGA)
impl AlgaProjectiveTransformation3 for Transform3 {
    fn alga_proj_point(pt: Point3): Point3 { return _.transform_point(pt); }
    fn alga_proj_vector(v: Vector3): Vector3 { return _.transform_vector(v); }
}

@cfg(FEATURE_ALGA)
impl AlgaModule for Vector2 {
    fn alga_mod_scale(s: f64): Vector2 { return _.scale(s); }
    fn alga_mod_add(rhs: Vector2): Vector2 { return _.add(rhs); }
}

@cfg(FEATURE_ALGA)
impl AlgaModule for Vector3 {
    fn alga_mod_scale(s: f64): Vector3 { return _.scale(s); }
    fn alga_mod_add(rhs: Vector3): Vector3 { return _.add(rhs); }
}

@cfg(FEATURE_ALGA)
impl AlgaModule for Vector4 {
    fn alga_mod_scale(s: f64): Vector4 { return _.scale(s); }
    fn alga_mod_add(rhs: Vector4): Vector4 { return _.add(rhs); }
}

@cfg(FEATURE_ALGA)
impl AlgaModule for Quaternion {
    fn alga_mod_scale(s: f64): Quaternion { return _.scale(s); }
    fn alga_mod_add(rhs: Quaternion): Quaternion { return _.add(rhs); }
}

@cfg(FEATURE_ALGA)
impl AlgaModule for DualQuaternion {
    fn alga_mod_scale(s: f64): DualQuaternion { return _.scale(s); }
    fn alga_mod_add(rhs: DualQuaternion): DualQuaternion { return _.add(rhs); }
}

@cfg(FEATURE_ALGA)
impl AlgaModule for Matrix3 {
    fn alga_mod_scale(s: f64): Matrix3 { return _.scale(s); }
    fn alga_mod_add(rhs: Matrix3): Matrix3 { return _.add(rhs); }
}

@cfg(FEATURE_ALGA)
impl AlgaModule for Matrix4 {
    fn alga_mod_scale(s: f64): Matrix4 { return _.scale(s); }
    fn alga_mod_add(rhs: Matrix4): Matrix4 { return _.add(rhs); }
}

/// Alga vector space trait (`alga::linear::VectorSpace`) combining additive group and scalar module.
@cfg(FEATURE_ALGA)
pub trait AlgaVectorSpace {
    /// Zero vector.
    fn alga_vs_zero(): Self;
    /// Vector addition.
    fn alga_vs_add(rhs: Self): Self;
    /// Scalar multiplication.
    fn alga_vs_scale(s: f64): Self;
    /// Linear combination `self * a + rhs * b`.
    fn alga_vs_lincomb(a: f64, rhs: Self, b: f64): Self;
}

@cfg(FEATURE_ALGA)
impl AlgaVectorSpace for Vector2 {
    fn alga_vs_zero(): Vector2 { return Vector2.zeros(); }
    fn alga_vs_add(rhs: Vector2): Vector2 { return _.add(rhs); }
    fn alga_vs_scale(s: f64): Vector2 { return _.scale(s); }
    fn alga_vs_lincomb(a: f64, rhs: Vector2, b: f64): Vector2 { return _.scale(a).add(rhs.scale(b)); }
}

@cfg(FEATURE_ALGA)
impl AlgaVectorSpace for Vector3 {
    fn alga_vs_zero(): Vector3 { return Vector3.zeros(); }
    fn alga_vs_add(rhs: Vector3): Vector3 { return _.add(rhs); }
    fn alga_vs_scale(s: f64): Vector3 { return _.scale(s); }
    fn alga_vs_lincomb(a: f64, rhs: Vector3, b: f64): Vector3 { return _.scale(a).add(rhs.scale(b)); }
}

@cfg(FEATURE_ALGA)
impl AlgaVectorSpace for Vector4 {
    fn alga_vs_zero(): Vector4 { return Vector4.zeros(); }
    fn alga_vs_add(rhs: Vector4): Vector4 { return _.add(rhs); }
    fn alga_vs_scale(s: f64): Vector4 { return _.scale(s); }
    fn alga_vs_lincomb(a: f64, rhs: Vector4, b: f64): Vector4 { return _.scale(a).add(rhs.scale(b)); }
}

@cfg(FEATURE_ALGA)
impl AlgaVectorSpace for Quaternion {
    fn alga_vs_zero(): Quaternion { return Quaternion.zeros(); }
    fn alga_vs_add(rhs: Quaternion): Quaternion { return _.add(rhs); }
    fn alga_vs_scale(s: f64): Quaternion { return _.scale(s); }
    fn alga_vs_lincomb(a: f64, rhs: Quaternion, b: f64): Quaternion { return _.scale(a).add(rhs.scale(b)); }
}

@cfg(FEATURE_ALGA)
impl AlgaVectorSpace for DualQuaternion {
    fn alga_vs_zero(): DualQuaternion { return DualQuaternion.zeros(); }
    fn alga_vs_add(rhs: DualQuaternion): DualQuaternion { return _.add(rhs); }
    fn alga_vs_scale(s: f64): DualQuaternion { return _.scale(s); }
    fn alga_vs_lincomb(a: f64, rhs: DualQuaternion, b: f64): DualQuaternion {
        return _.scale(a).add(rhs.scale(b));
    }
}

@cfg(FEATURE_ALGA)
impl AlgaVectorSpace for Matrix3 {
    fn alga_vs_zero(): Matrix3 { return Matrix3.zeros(); }
    fn alga_vs_add(rhs: Matrix3): Matrix3 { return _.add(rhs); }
    fn alga_vs_scale(s: f64): Matrix3 { return _.scale(s); }
    fn alga_vs_lincomb(a: f64, rhs: Matrix3, b: f64): Matrix3 { return _.scale(a).add(rhs.scale(b)); }
}

@cfg(FEATURE_ALGA)
impl AlgaVectorSpace for Matrix4 {
    fn alga_vs_zero(): Matrix4 { return Matrix4.zeros(); }
    fn alga_vs_add(rhs: Matrix4): Matrix4 { return _.add(rhs); }
    fn alga_vs_scale(s: f64): Matrix4 { return _.scale(s); }
    fn alga_vs_lincomb(a: f64, rhs: Matrix4, b: f64): Matrix4 { return _.scale(a).add(rhs.scale(b)); }
}

/// Alga metric space trait (`alga::general::MetricSpace`).
@cfg(FEATURE_ALGA)
pub trait AlgaMetricSpace {
    /// Metric distance between `self` and `other`.
    fn alga_distance(other: Self): f64;
}

/// Alga lattice trait (`alga::general::Lattice`) providing meet (`inf`) and join (`sup`).
@cfg(FEATURE_ALGA)
pub trait AlgaLattice {
    /// Greatest lower bound (`inf`).
    fn alga_inf(other: Self): Self;
    /// Least upper bound (`sup`).
    fn alga_sup(other: Self): Self;
}

@cfg(FEATURE_ALGA)
impl AlgaMetricSpace for Point2 {
    fn alga_distance(other: Point2): f64 { return _.distance(other); }
}

@cfg(FEATURE_ALGA)
impl AlgaMetricSpace for Point3 {
    fn alga_distance(other: Point3): f64 { return _.distance(other); }
}

@cfg(FEATURE_ALGA)
impl AlgaMetricSpace for Vector2 {
    fn alga_distance(other: Vector2): f64 { return _.sub(other).norm(); }
}

@cfg(FEATURE_ALGA)
impl AlgaMetricSpace for Vector3 {
    fn alga_distance(other: Vector3): f64 { return _.sub(other).norm(); }
}

@cfg(FEATURE_ALGA)
impl AlgaMetricSpace for Vector4 {
    fn alga_distance(other: Vector4): f64 { return _.sub(other).norm(); }
}

@cfg(FEATURE_ALGA)
impl AlgaMetricSpace for Rotation2 {
    fn alga_distance(other: Rotation2): f64 { return _.angle_to(other); }
}

@cfg(FEATURE_ALGA)
impl AlgaMetricSpace for Rotation3 {
    fn alga_distance(other: Rotation3): f64 { return _.angle_to(other); }
}

@cfg(FEATURE_ALGA)
impl AlgaMetricSpace for UnitQuaternion {
    fn alga_distance(other: UnitQuaternion): f64 { return _.angle_to(other); }
}

@cfg(FEATURE_ALGA)
impl AlgaMetricSpace for UnitComplex {
    fn alga_distance(other: UnitComplex): f64 { return _.angle_to(other); }
}

@cfg(FEATURE_ALGA)
impl AlgaLattice for Vector2 {
    fn alga_inf(other: Vector2): Vector2 { return _.inf(other); }
    fn alga_sup(other: Vector2): Vector2 { return _.sup(other); }
}

@cfg(FEATURE_ALGA)
impl AlgaLattice for Vector3 {
    fn alga_inf(other: Vector3): Vector3 { return _.inf(other); }
    fn alga_sup(other: Vector3): Vector3 { return _.sup(other); }
}

@cfg(FEATURE_ALGA)
impl AlgaLattice for Point2 {
    fn alga_inf(other: Point2): Point2 { return _.inf(other); }
    fn alga_sup(other: Point2): Point2 { return _.sup(other); }
}

@cfg(FEATURE_ALGA)
impl AlgaLattice for Point3 {
    fn alga_inf(other: Point3): Point3 { return _.inf(other); }
    fn alga_sup(other: Point3): Point3 { return _.sup(other); }
}

/// Static 3x3 tridiagonal matrix (`AlgaTridiag3`).
@[Copy, Clone, Debug, PartialEq]
pub struct AlgaTridiag3 {
    /// Sub-diagonal entries (`2`).
    pub sub_diag: [2]f64;
    /// Main diagonal entries (`3`).
    pub main_diag: [3]f64;
    /// Super-diagonal entries (`2`).
    pub sup_diag: [2]f64;

    /// Construct a zero 3x3 tridiagonal matrix.
    pub static fn zeros(): AlgaTridiag3 {
        let lo: [2]f64 = [0.0, 0.0];
        let md: [3]f64 = [0.0, 0.0, 0.0];
        let hi: [2]f64 = [0.0, 0.0];
        return AlgaTridiag3{ sub_diag: lo, main_diag: md, sup_diag: hi };
    }

    /// Construct a 1D discrete Laplacian tridiagonal matrix (`[-1, 2, -1]`).
    pub static fn laplacian(): AlgaTridiag3 {
        let m = AlgaTridiag3.zeros();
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
    pub fn add(rhs: AlgaTridiag3): AlgaTridiag3 {
        let out = AlgaTridiag3.zeros();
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
    pub fn scale(s: f64): AlgaTridiag3 {
        let out = AlgaTridiag3.zeros();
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


/// Static 4x4 tridiagonal matrix (`AlgaTridiag4`).
@[Copy, Clone, Debug, PartialEq]
pub struct AlgaTridiag4 {
    /// Sub-diagonal entries (`3`).
    pub sub_diag: [3]f64;
    /// Main diagonal entries (`4`).
    pub main_diag: [4]f64;
    /// Super-diagonal entries (`3`).
    pub sup_diag: [3]f64;

    /// Construct a zero 4x4 tridiagonal matrix.
    pub static fn zeros(): AlgaTridiag4 {
        let lo: [3]f64 = [0.0, 0.0, 0.0];
        let md: [4]f64 = [0.0, 0.0, 0.0, 0.0];
        let hi: [3]f64 = [0.0, 0.0, 0.0];
        return AlgaTridiag4{ sub_diag: lo, main_diag: md, sup_diag: hi };
    }

    /// Construct a 1D discrete Laplacian tridiagonal matrix (`[-1, 2, -1]`).
    pub static fn laplacian(): AlgaTridiag4 {
        let m = AlgaTridiag4.zeros();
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
    pub fn add(rhs: AlgaTridiag4): AlgaTridiag4 {
        let out = AlgaTridiag4.zeros();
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
    pub fn scale(s: f64): AlgaTridiag4 {
        let out = AlgaTridiag4.zeros();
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


/// Static 5x5 tridiagonal matrix (`AlgaTridiag5`).
@[Copy, Clone, Debug, PartialEq]
pub struct AlgaTridiag5 {
    /// Sub-diagonal entries (`4`).
    pub sub_diag: [4]f64;
    /// Main diagonal entries (`5`).
    pub main_diag: [5]f64;
    /// Super-diagonal entries (`4`).
    pub sup_diag: [4]f64;

    /// Construct a zero 5x5 tridiagonal matrix.
    pub static fn zeros(): AlgaTridiag5 {
        let lo: [4]f64 = [0.0, 0.0, 0.0, 0.0];
        let md: [5]f64 = [0.0, 0.0, 0.0, 0.0, 0.0];
        let hi: [4]f64 = [0.0, 0.0, 0.0, 0.0];
        return AlgaTridiag5{ sub_diag: lo, main_diag: md, sup_diag: hi };
    }

    /// Construct a 1D discrete Laplacian tridiagonal matrix (`[-1, 2, -1]`).
    pub static fn laplacian(): AlgaTridiag5 {
        let m = AlgaTridiag5.zeros();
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
    pub fn add(rhs: AlgaTridiag5): AlgaTridiag5 {
        let out = AlgaTridiag5.zeros();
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
    pub fn scale(s: f64): AlgaTridiag5 {
        let out = AlgaTridiag5.zeros();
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


/// Static 6x6 tridiagonal matrix (`AlgaTridiag6`).
@[Copy, Clone, Debug, PartialEq]
pub struct AlgaTridiag6 {
    /// Sub-diagonal entries (`5`).
    pub sub_diag: [5]f64;
    /// Main diagonal entries (`6`).
    pub main_diag: [6]f64;
    /// Super-diagonal entries (`5`).
    pub sup_diag: [5]f64;

    /// Construct a zero 6x6 tridiagonal matrix.
    pub static fn zeros(): AlgaTridiag6 {
        let lo: [5]f64 = [0.0, 0.0, 0.0, 0.0, 0.0];
        let md: [6]f64 = [0.0, 0.0, 0.0, 0.0, 0.0, 0.0];
        let hi: [5]f64 = [0.0, 0.0, 0.0, 0.0, 0.0];
        return AlgaTridiag6{ sub_diag: lo, main_diag: md, sup_diag: hi };
    }

    /// Construct a 1D discrete Laplacian tridiagonal matrix (`[-1, 2, -1]`).
    pub static fn laplacian(): AlgaTridiag6 {
        let m = AlgaTridiag6.zeros();
        let k: usize = 0;
        while (k < 6) { m.main_diag[k] = 2.0; k = k + 1; }
        let j: usize = 0;
        while (j < 5) { m.sub_diag[j] = -1.0; m.sup_diag[j] = -1.0; j = j + 1; }
        return m;
    }

    /// Trace `sum(main_diag)`.
    pub fn trace(): f64 {
        let acc: f64 = 0.0;
        let k: usize = 0;
        while (k < 6) { acc = acc + _.main_diag[k]; k = k + 1; }
        return acc;
    }

    /// Matrix-vector product `self * v`.
    pub fn mul_vec_buf(v: [6]f64): [6]f64 {
        let out: [6]f64 = [0.0, 0.0, 0.0, 0.0, 0.0, 0.0];
        let k: usize = 0;
        while (k < 6) {
            let acc = _.main_diag[k] * v[k];
            if (k > 0) { acc = acc + _.sub_diag[k - 1] * v[k - 1]; }
            if (k + 1 < 6) { acc = acc + _.sup_diag[k] * v[k + 1]; }
            out[k] = acc;
            k = k + 1;
        }
        return out;
    }

    /// Addition of two tridiagonal matrices.
    pub fn add(rhs: AlgaTridiag6): AlgaTridiag6 {
        let out = AlgaTridiag6.zeros();
        let k: usize = 0;
        while (k < 6) { out.main_diag[k] = _.main_diag[k] + rhs.main_diag[k]; k = k + 1; }
        let j: usize = 0;
        while (j < 5) {
            out.sub_diag[j] = _.sub_diag[j] + rhs.sub_diag[j];
            out.sup_diag[j] = _.sup_diag[j] + rhs.sup_diag[j];
            j = j + 1;
        }
        return out;
    }

    /// Scalar multiplication.
    pub fn scale(s: f64): AlgaTridiag6 {
        let out = AlgaTridiag6.zeros();
        let k: usize = 0;
        while (k < 6) { out.main_diag[k] = _.main_diag[k] * s; k = k + 1; }
        let j: usize = 0;
        while (j < 5) {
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
        while (k < 6) {
            let d_curr = _.main_diag[k] * d_prev1 - _.sub_diag[k - 1] * _.sup_diag[k - 1] * d_prev2;
            d_prev2 = d_prev1;
            d_prev1 = d_curr;
            k = k + 1;
        }
        return d_prev1;
    }
}
