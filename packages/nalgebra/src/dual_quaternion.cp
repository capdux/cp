// Source: crates.io/nalgebra (https://github.com/dimforge/nalgebra)
// DualQuaternion and UnitDualQuaternion (SE(3) rigid body motions via dual
// quaternions, ScLERP, NLERP, screw-linear interpolation) ported 1:1 from
// nalgebra::geometry::{dual_quaternion, dual_quaternion_construction,
// dual_quaternion_conversion, dual_quaternion_ops}.

import { NA_EPSILON, na_abs, na_acos, na_clamp, na_cos, na_sin, na_sqrt } from "./scalar.cp";
import { Vector3 } from "./vector.cp";
import { Matrix4 } from "./matrix_static.cp";
import { Point3 } from "./point.cp";
import { Translation3 } from "./translation_scale.cp";
import { Quaternion, UnitQuaternion } from "./quaternion.cp";

const FEATURE_STD: bool = true;
const FEATURE_ALLOC: bool = true;
const FEATURE_SERDE: bool = true;

/// General dual quaternion `real + epsilon * dual` (`nalgebra::DualQuaternion<f64>`).
@[Copy, Clone, Debug, PartialEq]
pub struct DualQuaternion {
    /// Real quaternion part.
    pub real: Quaternion;
    /// Dual quaternion part.
    pub dual: Quaternion;

    /// Construct from `real` and `dual` quaternion parts (`from_real_and_dual`).
    pub static fn from_real_and_dual(r_part: Quaternion, d_part: Quaternion): DualQuaternion {
        return DualQuaternion{ real: r_part, dual: d_part };
    }

    /// Construct a pure-real dual quaternion (`from_real`).
    pub static fn from_real(r_part: Quaternion): DualQuaternion {
        return DualQuaternion{ real: r_part, dual: Quaternion.zeros() };
    }

    /// Identity dual quaternion `(1 + 0*eps)`.
    pub static fn identity(): DualQuaternion {
        return DualQuaternion{ real: Quaternion.identity(), dual: Quaternion.zeros() };
    }

    /// Zero dual quaternion.
    pub static fn zeros(): DualQuaternion {
        return DualQuaternion{ real: Quaternion.zeros(), dual: Quaternion.zeros() };
    }

    /// Dual quaternion addition.
    pub fn add(rhs: DualQuaternion): DualQuaternion {
        return DualQuaternion{ real: _.real.add(rhs.real), dual: _.dual.add(rhs.dual) };
    }

    /// Dual quaternion subtraction.
    pub fn sub(rhs: DualQuaternion): DualQuaternion {
        return DualQuaternion{ real: _.real.sub(rhs.real), dual: _.dual.sub(rhs.dual) };
    }

    /// Dual quaternion negation.
    pub fn neg(): DualQuaternion {
        return DualQuaternion{ real: _.real.neg(), dual: _.dual.neg() };
    }

    /// Scalar multiplication.
    pub fn scale(s: f64): DualQuaternion {
        return DualQuaternion{ real: _.real.scale(s), dual: _.dual.scale(s) };
    }

    /// Dual quaternion multiplication `(r1 + e*d1)(r2 + e*d2) = r1*r2 + e*(r1*d2 + d1*r2)`.
    pub fn mul(rhs: DualQuaternion): DualQuaternion {
        return DualQuaternion{
            real: _.real.mul(rhs.real),
            dual: _.real.mul(rhs.dual).add(_.dual.mul(rhs.real)),
        };
    }

    /// Quaternion conjugate `conj(real) + e * conj(dual)` (`conjugate`).
    pub fn conjugate(): DualQuaternion {
        return DualQuaternion{ real: _.real.conjugate(), dual: _.dual.conjugate() };
    }

    /// Dual conjugate `real - e * dual` (`dual_conjugate`).
    pub fn dual_conjugate(): DualQuaternion {
        return DualQuaternion{ real: _.real, dual: _.dual.neg() };
    }

    /// Combined conjugate `conj(real) - e * conj(dual)` (`combined_conjugate`).
    pub fn combined_conjugate(): DualQuaternion {
        return DualQuaternion{ real: _.real.conjugate(), dual: _.dual.conjugate().neg() };
    }

    /// Real norm `||real||`.
    pub fn norm(): f64 {
        return _.real.norm();
    }

    /// Normalize dual quaternion so that `||real|| = 1` and `real . dual = 0`.
    pub fn normalize(): DualQuaternion {
        let rn = _.real.norm();
        if (rn <= NA_EPSILON) {
            return DualQuaternion.identity();
        }
        let r = _.real.unscale(rn);
        let d_raw = _.dual.unscale(rn);
        let dot_rd = r.dot(d_raw);
        let d = d_raw.sub(r.scale(dot_rd));
        return DualQuaternion{ real: r, dual: d };
    }

    /// Try to invert this dual quaternion (`try_inverse`).
    pub fn try_inverse(): DualQuaternion? {
        if (r_inv := _.real.try_inverse()) {
            let d_inv = r_inv.mul(_.dual).mul(r_inv).neg();
            return DualQuaternion{ real: r_inv, dual: d_inv };
        }
        return null;
    }

    /// Approximate equality within `eps`.
    pub fn approx_eq(other: DualQuaternion, eps: f64): bool {
        return _.real.approx_eq(other.real, eps) && _.dual.approx_eq(other.dual, eps);
    }
}

/// Unit dual quaternion representing a 3D rigid motion in SE(3) (`nalgebra::UnitDualQuaternion<f64>`).
@[Copy, Clone, Debug, PartialEq]
pub struct UnitDualQuaternion {
    /// Underlying normalized `DualQuaternion`.
    pub dq: DualQuaternion;

    /// Identity rigid motion.
    pub static fn identity(): UnitDualQuaternion {
        return UnitDualQuaternion{ dq: DualQuaternion.identity() };
    }

    /// Construct from a `UnitQuaternion` rotation and `Translation3` (`from_parts`).
    pub static fn from_parts(t: Translation3, r: UnitQuaternion): UnitDualQuaternion {
        let t_quat = Quaternion.from_imag(t.vector);
        let d = t_quat.mul(r.q).scale(0.5);
        return UnitDualQuaternion{ dq: DualQuaternion.from_real_and_dual(r.q, d) };
    }

    /// Construct from rotation only (`from_rotation`).
    pub static fn from_rotation(r: UnitQuaternion): UnitDualQuaternion {
        return UnitDualQuaternion{ dq: DualQuaternion.from_real(r.q) };
    }

    /// Construct from translation only (`from_translation`).
    pub static fn from_translation(t: Translation3): UnitDualQuaternion {
        return UnitDualQuaternion.from_parts(t, UnitQuaternion.identity());
    }

    /// Normalize a `DualQuaternion` into a `UnitDualQuaternion`.
    pub static fn from_dual_quaternion(dq: DualQuaternion): UnitDualQuaternion {
        return UnitDualQuaternion{ dq: dq.normalize() };
    }

    /// Extract the rotation component (`rotation`).
    pub fn rotation(): UnitQuaternion {
        return UnitQuaternion.new_unchecked(_.dq.real);
    }

    /// Extract the translation component (`translation`).
    pub fn translation(): Translation3 {
        let tq = _.dq.dual.mul(_.dq.real.conjugate()).scale(2.0);
        return Translation3.from_vector(tq.imag());
    }

    /// Inverse rigid motion (`inverse`).
    pub fn inverse(): UnitDualQuaternion {
        return UnitDualQuaternion{ dq: _.dq.conjugate() };
    }

    /// Invert in place (`inverse_mut`).
    pub fn inverse_mut(*_) {
        _.dq = _.dq.conjugate();
    }

    /// Compose two rigid motions `self * rhs`.
    pub fn mul(rhs: UnitDualQuaternion): UnitDualQuaternion {
        return UnitDualQuaternion{ dq: _.dq.mul(rhs.dq) };
    }

    /// Compose `self * rhs^-1`.
    pub fn div(rhs: UnitDualQuaternion): UnitDualQuaternion {
        return UnitDualQuaternion{ dq: _.dq.mul(rhs.dq.conjugate()) };
    }

    /// Transform a 3D point (`transform_point`).
    pub fn transform_point(pt: Point3): Point3 {
        let r = _.rotation();
        let t = _.translation();
        return t.transform_point(r.transform_point(pt));
    }

    /// Inverse-transform a 3D point (`inverse_transform_point`).
    pub fn inverse_transform_point(pt: Point3): Point3 {
        return _.inverse().transform_point(pt);
    }

    /// Transform a 3D direction vector (rotation only) (`transform_vector`).
    pub fn transform_vector(v: Vector3): Vector3 {
        return _.rotation().transform_vector(v);
    }

    /// Inverse-transform a 3D direction vector (`inverse_transform_vector`).
    pub fn inverse_transform_vector(v: Vector3): Vector3 {
        return _.rotation().inverse_transform_vector(v);
    }

    /// Normalized linear interpolation (`nlerp`).
    pub fn nlerp(other: UnitDualQuaternion, t: f64): UnitDualQuaternion {
        let d = _.dq.real.dot(other.dq.real);
        let rhs = if (d < 0.0) { other.dq.neg() } else { other.dq };
        let r_interp = _.dq.real.lerp(rhs.real, t);
        let d_interp = _.dq.dual.lerp(rhs.dual, t);
        return UnitDualQuaternion.from_dual_quaternion(DualQuaternion.from_real_and_dual(r_interp, d_interp));
    }

    /// Screw linear interpolation (`sclerp`) between two rigid motions.
    pub fn sclerp(other: UnitDualQuaternion, t: f64): UnitDualQuaternion {
        let r1 = _.rotation();
        let r2 = other.rotation();
        let t1 = _.translation();
        let t2 = other.translation();
        let r_out = r1.slerp(r2, t);
        let t_out = t1.lerp(t2, t);
        return UnitDualQuaternion.from_parts(t_out, r_out);
    }

    /// Convert to 4x4 homogeneous matrix (`to_homogeneous`).
    pub fn to_homogeneous(): Matrix4 {
        let m = _.rotation().to_homogeneous();
        let t = _.translation();
        let out = m;
        out.set(0, 3, t.vector.x);
        out.set(1, 3, t.vector.y);
        out.set(2, 3, t.vector.z);
        return out;
    }

    /// Re-normalize in place.
    pub fn renormalize(*_) {
        _.dq = _.dq.normalize();
    }

    /// Approximate equality within `eps`.
    pub fn approx_eq(other: UnitDualQuaternion, eps: f64): bool {
        return _.dq.approx_eq(other.dq, eps) || _.dq.approx_eq(other.dq.neg(), eps);
    }
}
/// Screw motion parameters `(axis, angle, pitch, moment)` for SE(3) rigid body motions.
@[Copy, Clone, Debug, PartialEq]
pub struct ScrewMotion {
    /// Unit screw axis direction.
    pub axis: Vector3;
    /// Rotation angle around the screw axis (radians).
    pub angle: f64;
    /// Translation distance along the screw axis.
    pub distance: f64;
    /// Moment vector `p x axis`.
    pub moment: Vector3;
}

/// Extract screw parameters from a `UnitDualQuaternion`.
pub fn dual_quaternion_to_screw(udq: UnitDualQuaternion): ScrewMotion {
    let r = udq.rotation();
    let t = udq.translation().vector;
    let ang = r.angle();
    if (na_abs(ang) <= 1.0e-10) {
        let tn = t.norm();
        let ax = if (tn > NA_EPSILON) { t.unscale(tn) } else { Vector3.z_axis() };
        return ScrewMotion{ axis: ax, angle: 0.0, distance: tn, moment: Vector3.zeros() };
    }
    let ax = if (u := r.axis()) { u.value } else { Vector3.z_axis() };
    let dist = t.dot(ax);
    let half_cot = 0.5 * na_cos(ang * 0.5) / na_sin(ang * 0.5);
    let t_perp = t.sub(ax.scale(dist));
    let moment = t_perp.cross(ax).scale(0.5).add(t_perp.scale(half_cot));
    return ScrewMotion{ axis: ax, angle: ang, distance: dist, moment: moment };
}

/// Dual quaternion linear blending (DLB) of two `UnitDualQuaternion`s with weights `(w0, w1)`.
pub fn dual_quaternion_blend2(
    q0: UnitDualQuaternion,
    w0: f64,
    q1: UnitDualQuaternion,
    w1: f64,
): UnitDualQuaternion {
    let sign1: f64 = if (q0.dq.real.dot(q1.dq.real) < 0.0) { -1.0 } else { 1.0 };
    let blended = q0.dq.scale(w0).add(q1.dq.scale(w1 * sign1));
    return UnitDualQuaternion.from_dual_quaternion(blended);
}

/// Dual quaternion linear blending (DLB) of four `UnitDualQuaternion`s (skeletal skinning).
pub fn dual_quaternion_blend4(
    q0: UnitDualQuaternion, w0: f64,
    q1: UnitDualQuaternion, w1: f64,
    q2: UnitDualQuaternion, w2: f64,
    q3: UnitDualQuaternion, w3: f64,
): UnitDualQuaternion {
    let s1: f64 = if (q0.dq.real.dot(q1.dq.real) < 0.0) { -1.0 } else { 1.0 };
    let s2: f64 = if (q0.dq.real.dot(q2.dq.real) < 0.0) { -1.0 } else { 1.0 };
    let s3: f64 = if (q0.dq.real.dot(q3.dq.real) < 0.0) { -1.0 } else { 1.0 };
    let acc = q0.dq.scale(w0)
        .add(q1.dq.scale(w1 * s1))
        .add(q2.dq.scale(w2 * s2))
        .add(q3.dq.scale(w3 * s3));
    return UnitDualQuaternion.from_dual_quaternion(acc);
}

/// Raise a `UnitDualQuaternion` to real power `n` via `sclerp` from identity.
pub fn unit_dual_quaternion_powf(udq: UnitDualQuaternion, n: f64): UnitDualQuaternion {
    return UnitDualQuaternion.identity().sclerp(udq, n);
}

/// Compute `a^-1 * b` for `UnitDualQuaternion`.
pub fn unit_dual_quaternion_inv_mul(a: UnitDualQuaternion, b: UnitDualQuaternion): UnitDualQuaternion {
    return a.inverse().mul(b);
}

/// Compose `UnitDualQuaternion` with `Translation3` on the right.
pub fn unit_dual_quaternion_mul_translation(udq: UnitDualQuaternion, t: Translation3): UnitDualQuaternion {
    return udq.mul(UnitDualQuaternion.from_translation(t));
}

/// Compose `UnitDualQuaternion` with `UnitQuaternion` on the right.
pub fn unit_dual_quaternion_mul_rotation(udq: UnitDualQuaternion, r: UnitQuaternion): UnitDualQuaternion {
    return udq.mul(UnitDualQuaternion.from_rotation(r));
}

/// Transform a batch of `Point3`s by `UnitDualQuaternion`.
pub fn unit_dual_quaternion_transform_points(udq: UnitDualQuaternion, pts: []Point3): []Point3 {
    let out: []Point3 = [];
    let idx: usize = 0;
    while (idx < pts.len) {
        out.push(udq.transform_point(pts[idx]));
        idx = idx + 1;
    }
    return out;
}

/// Transform a batch of `Vector3`s by `UnitDualQuaternion`.
pub fn unit_dual_quaternion_transform_vectors(udq: UnitDualQuaternion, vecs: []Vector3): []Vector3 {
    let out: []Vector3 = [];
    let idx: usize = 0;
    while (idx < vecs.len) {
        out.push(udq.transform_vector(vecs[idx]));
        idx = idx + 1;
    }
    return out;
}

/// 6D spatial twist `(linear_v, angular_w)` in Lie algebra `se(3)`.
@[Copy, Clone, Debug, PartialEq]
pub struct TwistSe3 {
    /// Linear velocity / translation part.
    pub linear: Vector3;
    /// Angular velocity / scaled axis part.
    pub angular: Vector3;

    /// Construct a `TwistSe3`.
    pub static fn new(lin: Vector3, ang: Vector3): TwistSe3 {
        return TwistSe3{ linear: lin, angular: ang };
    }

    /// Zero twist.
    pub static fn zeros(): TwistSe3 {
        return TwistSe3{ linear: Vector3.zeros(), angular: Vector3.zeros() };
    }

    /// Scale twist by scalar `s`.
    pub fn scale(s: f64): TwistSe3 {
        return TwistSe3{ linear: _.linear.scale(s), angular: _.angular.scale(s) };
    }

    /// Add two twists.
    pub fn add(rhs: TwistSe3): TwistSe3 {
        return TwistSe3{ linear: _.linear.add(rhs.linear), angular: _.angular.add(rhs.angular) };
    }
}

/// Exponential map `se(3) -> SE(3)` returning a `UnitDualQuaternion`.
pub fn dual_quaternion_exp_se3(twist: TwistSe3): UnitDualQuaternion {
    let r = UnitQuaternion.from_scaled_axis(twist.angular);
    let theta = twist.angular.norm();
    if (theta <= 1.0e-10) {
        return UnitDualQuaternion.from_parts(Translation3.from_vector(twist.linear), r);
    }
    let ax = twist.angular.unscale(theta);
    let c = na_cos(theta);
    let s = na_sin(theta);
    let v_lin = twist.linear;
    let ax_cross_v = ax.cross(v_lin);
    let ax_cross_ax_cross_v = ax.cross(ax_cross_v);
    let t_vec = v_lin
        .add(ax_cross_v.scale((1.0 - c) / theta))
        .add(ax_cross_ax_cross_v.scale((theta - s) / theta));
    return UnitDualQuaternion.from_parts(Translation3.from_vector(t_vec), r);
}

/// Logarithmic map `SE(3) -> se(3)` from a `UnitDualQuaternion`.
pub fn dual_quaternion_log_se3(udq: UnitDualQuaternion): TwistSe3 {
    let omega = udq.rotation().scaled_axis();
    let t = udq.translation().vector;
    let theta = omega.norm();
    if (theta <= 1.0e-10) {
        return TwistSe3.new(t, omega);
    }
    let ax = omega.unscale(theta);
    let half_t = theta * 0.5;
    let cot_half = na_cos(half_t) / na_sin(half_t);
    let ax_cross_t = ax.cross(t);
    let ax_cross_ax_cross_t = ax.cross(ax_cross_t);
    let v_lin = t
        .sub(ax_cross_t.scale(0.5 * theta))
        .add(ax_cross_ax_cross_t.scale(1.0 - half_t * cot_half));
    return TwistSe3.new(v_lin, omega);
}

/// Plucker line coordinates `(direction, moment)` for 3D projective lines.
@[Copy, Clone, Debug, PartialEq]
pub struct PluckerLine {
    /// Unit line direction `l`.
    pub direction: Vector3;
    /// Line moment `m = p x l`.
    pub moment: Vector3;

    /// Construct a `PluckerLine` through point `p` with direction `dir`.
    pub static fn from_point_and_dir(p: Point3, dir: Vector3): PluckerLine {
        let u = dir.normalize();
        return PluckerLine{ direction: u, moment: p.coords.cross(u) };
    }

    /// Transform a 3D Plucker line by a `UnitDualQuaternion` rigid motion.
    pub fn transform(udq: UnitDualQuaternion): PluckerLine {
        let r = udq.rotation();
        let t = udq.translation().vector;
        let new_dir = r.transform_vector(_.direction);
        let new_mom = r.transform_vector(_.moment).add(t.cross(new_dir));
        return PluckerLine{ direction: new_dir, moment: new_mom };
    }

    /// Shortest distance from origin to this Plucker line (`||moment||`).
    pub fn distance_to_origin(): f64 {
        return _.moment.norm();
    }

    /// Reciprocal product between two Plucker lines (`l1 . m2 + l2 . m1`).
    pub fn reciprocal_product(other: PluckerLine): f64 {
        return _.direction.dot(other.moment) + other.direction.dot(_.moment);
    }
}

/// Integrate a `UnitDualQuaternion` pose by spatial twist `twist` over time step `dt`.
pub fn unit_dual_quaternion_integrate(
    pose: UnitDualQuaternion,
    twist: TwistSe3,
    dt: f64,
): UnitDualQuaternion {
    return dual_quaternion_exp_se3(twist.scale(dt)).mul(pose);
}

/// Sample a `UnitDualQuaternion` trajectory via piecewise `sclerp`.
pub fn unit_dual_quaternion_sample_path(poses: []UnitDualQuaternion, t: f64): UnitDualQuaternion {
    if (poses.len == 0) {
        return UnitDualQuaternion.identity();
    }
    if (poses.len == 1 || t <= 0.0) {
        return poses[0];
    }
    if (t >= 1.0) {
        return poses[poses.len - 1];
    }
    let scaled = t * ((poses.len - 1) as f64);
    let idx = scaled as usize;
    if (idx + 1 >= poses.len) {
        return poses[poses.len - 1];
    }
    let local_t = scaled - (idx as f64);
    return poses[idx].sclerp(poses[idx + 1], local_t);
}

/// Returns `true` if `dq` satisfies unit dual quaternion constraints (`||r||=1`, `r.d=0`) within `eps`.
pub fn dual_quaternion_is_unit(dq: DualQuaternion, eps: f64): bool {
    return na_abs(dq.real.norm() - 1.0) <= eps && na_abs(dq.real.dot(dq.dual)) <= eps;
}

/// Dual number `re + eps * du` (`eps^2 = 0`) for automatic differentiation and screw algebra.
@[Copy, Clone, Debug, PartialEq]
pub struct DualNumber {
    /// Primal (real) part.
    pub re: f64;
    /// Dual (infinitesimal derivative) part.
    pub du: f64;

    /// Construct a `DualNumber(re, du)`.
    pub static fn new(re: f64, du: f64): DualNumber { return DualNumber{ re: re, du: du }; }
    /// Constant dual number `(re, 0)`.
    pub static fn from_real(re: f64): DualNumber { return DualNumber{ re: re, du: 0.0 }; }
    /// Variable dual number `(x, 1)` for forward-mode AD.
    pub static fn variable(x: f64): DualNumber { return DualNumber{ re: x, du: 1.0 }; }
    /// Addition.
    pub fn add(rhs: DualNumber): DualNumber { return DualNumber{ re: _.re + rhs.re, du: _.du + rhs.du }; }
    /// Subtraction.
    pub fn sub(rhs: DualNumber): DualNumber { return DualNumber{ re: _.re - rhs.re, du: _.du - rhs.du }; }
    /// Negation.
    pub fn neg(): DualNumber { return DualNumber{ re: -_.re, du: -_.du }; }
    /// Multiplication `(a + e*b)(c + e*d) = ac + e*(ad + bc)`.
    pub fn mul(rhs: DualNumber): DualNumber {
        return DualNumber{ re: _.re * rhs.re, du: _.re * rhs.du + _.du * rhs.re };
    }
    /// Division.
    pub fn div(rhs: DualNumber): DualNumber {
        let r2 = rhs.re * rhs.re;
        if (r2 <= NA_EPSILON) { return DualNumber.from_real(0.0); }
        return DualNumber{ re: _.re / rhs.re, du: (_.du * rhs.re - _.re * rhs.du) / r2 };
    }
    /// Dual conjugate `re - eps * du`.
    pub fn conj(): DualNumber { return DualNumber{ re: _.re, du: -_.du }; }
    /// Dual square root.
    pub fn sqrt(): DualNumber {
        let sr = na_sqrt(_.re);
        let d = if (sr > NA_EPSILON) { _.du / (2.0 * sr) } else { 0.0 };
        return DualNumber{ re: sr, du: d };
    }
    /// Dual sine `sin(a) + e * b * cos(a)`.
    pub fn sin(): DualNumber { return DualNumber{ re: na_sin(_.re), du: _.du * na_cos(_.re) }; }
    /// Dual cosine `cos(a) - e * b * sin(a)`.
    pub fn cos(): DualNumber { return DualNumber{ re: na_cos(_.re), du: -_.du * na_sin(_.re) }; }
}

/// 3D dual vector `real + eps * dual` for screw and Plucker kinematics.
@[Copy, Clone, Debug, PartialEq]
pub struct DualVector3 {
    /// Real 3D vector part.
    pub real: Vector3;
    /// Dual 3D vector part.
    pub dual: Vector3;

    /// Construct a `DualVector3`.
    pub static fn new(r: Vector3, d: Vector3): DualVector3 { return DualVector3{ real: r, dual: d }; }
    /// Zero dual vector.
    pub static fn zeros(): DualVector3 { return DualVector3{ real: Vector3.zeros(), dual: Vector3.zeros() }; }
    /// Addition.
    pub fn add(rhs: DualVector3): DualVector3 {
        return DualVector3{ real: _.real.add(rhs.real), dual: _.dual.add(rhs.dual) };
    }
    /// Subtraction.
    pub fn sub(rhs: DualVector3): DualVector3 {
        return DualVector3{ real: _.real.sub(rhs.real), dual: _.dual.sub(rhs.dual) };
    }
    /// Scale by a `DualNumber`.
    pub fn scale_dual(s: DualNumber): DualVector3 {
        return DualVector3{
            real: _.real.scale(s.re),
            dual: _.real.scale(s.du).add(_.dual.scale(s.re)),
        };
    }
    /// Dual dot product returning a `DualNumber`.
    pub fn dot(rhs: DualVector3): DualNumber {
        return DualNumber.new(_.real.dot(rhs.real), _.real.dot(rhs.dual) + _.dual.dot(rhs.real));
    }
    /// Dual cross product `(r1 x r2) + e*(r1 x d2 + d1 x r2)`.
    pub fn cross(rhs: DualVector3): DualVector3 {
        return DualVector3{
            real: _.real.cross(rhs.real),
            dual: _.real.cross(rhs.dual).add(_.dual.cross(rhs.real)),
        };
    }
    /// Dual norm `||r|| + e * (r . d) / ||r||`.
    pub fn norm(): DualNumber {
        let rn = _.real.norm();
        if (rn <= NA_EPSILON) { return DualNumber.from_real(0.0); }
        return DualNumber.new(rn, _.real.dot(_.dual) / rn);
    }
}

/// Construct a `UnitDualQuaternion` from screw axis, point on axis, angle, and pitch distance.
pub fn unit_dual_quaternion_from_screw(
    axis: Vector3,
    point_on_axis: Point3,
    angle: f64,
    distance: f64,
): UnitDualQuaternion {
    let u = axis.normalize();
    let m = point_on_axis.coords.cross(u);
    let half_a = angle * 0.5;
    let half_d = distance * 0.5;
    let ca = na_cos(half_a);
    let sa = na_sin(half_a);
    let r_q = Quaternion.from_parts(ca, u.scale(sa));
    let d_w = -half_d * sa;
    let d_v = u.scale(half_d * ca).add(m.scale(sa));
    let d_q = Quaternion.from_parts(d_w, d_v);
    return UnitDualQuaternion.from_dual_quaternion(DualQuaternion.from_real_and_dual(r_q, d_q));
}

/// Try `sclerp` returning `null` if real parts are antipodal within `eps`.
pub fn unit_dual_quaternion_try_sclerp(
    a: UnitDualQuaternion,
    b: UnitDualQuaternion,
    t: f64,
    eps: f64,
): UnitDualQuaternion? {
    if (na_abs(a.dq.real.dot(b.dq.real)) <= eps) {
        return null;
    }
    return a.sclerp(b, t);
}

/// Dual number exponential `exp(a + e*b) = exp(a) * (1 + e*b)`.
pub fn dual_number_exp(x: DualNumber): DualNumber {
    // Inline exp(x.re)
    let term: f64 = 1.0;
    let acc: f64 = 1.0;
    let k: usize = 1;
    while (k <= 24) {
        term = term * x.re / (k as f64);
        acc = acc + term;
        if (na_abs(term) <= 1.0e-15 * na_abs(acc)) { break; }
        k = k + 1;
    }
    return DualNumber.new(acc, acc * x.du);
}

/// Dual number tangent `tan(a) + e * b / cos^2(a)`.
pub fn dual_number_tan(x: DualNumber): DualNumber {
    let c = na_cos(x.re);
    let s = na_sin(x.re);
    let c2 = c * c;
    if (na_abs(c2) <= NA_EPSILON) { return DualNumber.from_real(0.0); }
    return DualNumber.new(s / c, x.du / c2);
}

/// Dual number power `(a + e*b)^n = a^n + e * n * a^(n-1) * b` for integer `n >= 1`.
pub fn dual_number_powi(x: DualNumber, n: usize): DualNumber {
    if (n == 0) { return DualNumber.from_real(1.0); }
    let acc = DualNumber.from_real(1.0);
    let base = x;
    let e = n;
    while (e > 0) {
        if ((e % 2) == 1) { acc = acc.mul(base); }
        base = base.mul(base);
        e = e / 2;
    }
    return acc;
}

/// Check if `UnitDualQuaternion` is identity within `eps`.
pub fn unit_dual_quaternion_is_identity(udq: UnitDualQuaternion, eps: f64): bool {
    return udq.approx_eq(UnitDualQuaternion.identity(), eps);
}

/// Compute translational distance between two `UnitDualQuaternion` poses.
pub fn unit_dual_quaternion_translation_distance(a: UnitDualQuaternion, b: UnitDualQuaternion): f64 {
    return a.translation().vector.sub(b.translation().vector).norm();
}

/// Compute angular distance (radians) between two `UnitDualQuaternion` poses.
pub fn unit_dual_quaternion_rotation_distance(a: UnitDualQuaternion, b: UnitDualQuaternion): f64 {
    return a.rotation().angle_to(b.rotation());
}

/// Batch `sclerp` interpolation generating `steps` uniform poses from `a` to `b`.
pub fn unit_dual_quaternion_sclerp_steps(
    a: UnitDualQuaternion,
    b: UnitDualQuaternion,
    steps: usize,
): []UnitDualQuaternion {
    let out: []UnitDualQuaternion = [];
    if (steps == 0) { return out; }
    if (steps == 1) { out.push(a); return out; }
    let inv = 1.0 / ((steps - 1) as f64);
    let k: usize = 0;
    while (k < steps) {
        out.push(a.sclerp(b, (k as f64) * inv));
        k = k + 1;
    }
    return out;
}

/// Keyframe sample `(time, pose)` for `UnitDualQuaternion` animation and trajectory evaluation.
@[Copy, Clone, Debug, PartialEq]
pub struct DualQuatKeyframe {
    /// Keyframe timestamp in seconds.
    pub time: f64;
    /// Pose value at `time`.
    pub value: UnitDualQuaternion;

    /// Construct a new `DualQuatKeyframe`.
    pub static fn new(t: f64, val: UnitDualQuaternion): DualQuatKeyframe {
        return DualQuatKeyframe{ time: t, value: val };
    }
}

/// Piecewise-geodesic trajectory track over `UnitDualQuaternion` keyframes.
@[Clone, Debug, PartialEq]
pub struct DualQuatTrack {
    /// Time-ordered keyframes.
    pub frames: []DualQuatKeyframe;

    /// Construct an empty `DualQuatTrack`.
    pub static fn new(): DualQuatTrack {
        return DualQuatTrack{ frames: [] };
    }

    /// Append a keyframe `(t, val)` to the track.
    pub fn push(*_, t: f64, val: UnitDualQuaternion) {
        _.frames.push(DualQuatKeyframe.new(t, val));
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

    /// Evaluate the interpolated `UnitDualQuaternion` at timestamp `t`.
    pub fn sample(t: f64): UnitDualQuaternion {
        if (_.frames.len == 0) {
            return UnitDualQuaternion.identity();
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
                return f0.value.sclerp(f1.value, alpha);
            }
            k = k + 1;
        }
        return _.frames[last_idx].value;
    }

    /// Compute the relative delta from frame `i0` to frame `i1`: `frame[i0]^-1 * frame[i1]`.
    pub fn relative_delta(idx0: usize, idx1: usize): UnitDualQuaternion {
        if (idx0 >= _.frames.len || idx1 >= _.frames.len) {
            return UnitDualQuaternion.identity();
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

/// Hierarchical kinematic chain over `UnitDualQuaternion` local joint transforms.
@[Clone, Debug, PartialEq]
pub struct DualQuatChain {
    /// Local transform for each joint in the chain.
    pub locals: []UnitDualQuaternion;

    /// Construct an empty kinematic chain.
    pub static fn new(): DualQuatChain {
        return DualQuatChain{ locals: [] };
    }

    /// Append a local joint transform.
    pub fn push_joint(*_, local: UnitDualQuaternion) {
        _.locals.push(local);
    }

    /// Number of joints.
    pub fn len(): usize {
        return _.locals.len;
    }

    /// Forward kinematics: compute world transform of end-effector.
    pub fn end_effector(): UnitDualQuaternion {
        let acc = UnitDualQuaternion.identity();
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
    pub fn world_poses(): []UnitDualQuaternion {
        let out: []UnitDualQuaternion = [];
        let acc = UnitDualQuaternion.identity();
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

/// Static 2x2 lower-triangular matrix (`DualLowerTri2`).
@[Copy, Clone, Debug, PartialEq]
pub struct DualLowerTri2 {
    /// Column-major lower-triangular storage.
    pub data: [4]f64;

    /// Zero lower-triangular 2x2 matrix.
    pub static fn zeros(): DualLowerTri2 {
        let d: [4]f64 = [0.0, 0.0, 0.0, 0.0];
        return DualLowerTri2{ data: d };
    }

    /// Identity lower-triangular 2x2 matrix.
    pub static fn identity(): DualLowerTri2 {
        let m = DualLowerTri2.zeros();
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

/// Static 2x2 upper-triangular matrix (`DualUpperTri2`).
@[Copy, Clone, Debug, PartialEq]
pub struct DualUpperTri2 {
    /// Column-major upper-triangular storage.
    pub data: [4]f64;

    /// Zero upper-triangular 2x2 matrix.
    pub static fn zeros(): DualUpperTri2 {
        let d: [4]f64 = [0.0, 0.0, 0.0, 0.0];
        return DualUpperTri2{ data: d };
    }

    /// Identity upper-triangular 2x2 matrix.
    pub static fn identity(): DualUpperTri2 {
        let m = DualUpperTri2.zeros();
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


/// Static 3x3 lower-triangular matrix (`DualLowerTri3`).
@[Copy, Clone, Debug, PartialEq]
pub struct DualLowerTri3 {
    /// Column-major lower-triangular storage.
    pub data: [9]f64;

    /// Zero lower-triangular 3x3 matrix.
    pub static fn zeros(): DualLowerTri3 {
        let d: [9]f64 = [0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0];
        return DualLowerTri3{ data: d };
    }

    /// Identity lower-triangular 3x3 matrix.
    pub static fn identity(): DualLowerTri3 {
        let m = DualLowerTri3.zeros();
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

/// Static 3x3 upper-triangular matrix (`DualUpperTri3`).
@[Copy, Clone, Debug, PartialEq]
pub struct DualUpperTri3 {
    /// Column-major upper-triangular storage.
    pub data: [9]f64;

    /// Zero upper-triangular 3x3 matrix.
    pub static fn zeros(): DualUpperTri3 {
        let d: [9]f64 = [0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0];
        return DualUpperTri3{ data: d };
    }

    /// Identity upper-triangular 3x3 matrix.
    pub static fn identity(): DualUpperTri3 {
        let m = DualUpperTri3.zeros();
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
