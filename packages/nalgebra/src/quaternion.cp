// Source: crates.io/nalgebra (https://github.com/dimforge/nalgebra)
// Quaternion and UnitQuaternion (SO(3) Hamilton quaternions, slerp, nlerp,
// exp, ln, powf, Euler/axis-angle/rotation-matrix conversions) ported 1:1 from
// nalgebra::geometry::{quaternion, quaternion_construction, quaternion_conversion,
// quaternion_coordinates, quaternion_ops, quaternion_simba}.

import {
    NA_EPSILON,
    NA_PI,
    na_abs,
    na_acos,
    na_atan2,
    na_clamp,
    na_cos,
    na_exp,
    na_ln,
    na_sin,
    na_sqrt,
    Normed,
    Unit,
} from "./scalar.cp";
import { UnitVector3, Vector3, Vector4 } from "./vector.cp";
import { Matrix3, Matrix4 } from "./matrix_static.cp";
import { Point3 } from "./point.cp";
import { AbstractRotation, AxisAngle3, EulerAngles, Rotation3 } from "./rotation.cp";

const FEATURE_STD: bool = true;
const FEATURE_ALLOC: bool = true;
const FEATURE_SERDE: bool = true;
const FEATURE_BYTEMUCK: bool = true;

/// General Hamilton quaternion `w + i*x + j*y + k*z` (`nalgebra::Quaternion<f64>`).
///
/// Internally stored as `[i, j, k, w]` in `coords: Vector4` matching `nalgebra`'s exact layout.
@[Copy, Clone, Debug, PartialEq]
pub struct Quaternion {
    /// Quaternion coordinates `(i, j, k, w)`.
    pub coords: Vector4;

    /// Construct a quaternion from `(w, i, j, k)` matching `Quaternion::new(w, i, j, k)`.
    pub static fn new(w_val: f64, i_val: f64, j_val: f64, k_val: f64): Quaternion {
        return Quaternion{ coords: Vector4.new(i_val, j_val, k_val, w_val) };
    }

    /// Construct from scalar part `w_val` and imaginary vector `v_im`.
    pub static fn from_parts(w_val: f64, v_im: Vector3): Quaternion {
        return Quaternion{ coords: Vector4.new(v_im.x, v_im.y, v_im.z, w_val) };
    }

    /// Construct a pure imaginary quaternion `(0, v_im)`.
    pub static fn from_imag(v_im: Vector3): Quaternion {
        return Quaternion{ coords: Vector4.new(v_im.x, v_im.y, v_im.z, 0.0) };
    }

    /// Construct a pure real quaternion `(w_val, 0, 0, 0)`.
    pub static fn from_real(w_val: f64): Quaternion {
        return Quaternion{ coords: Vector4.new(0.0, 0.0, 0.0, w_val) };
    }

    /// Construct from polar decomposition `s_val * (cos(theta) + ax * sin(theta))`.
    pub static fn from_polar_decomposition(s_val: f64, theta: f64, ax: UnitVector3): Quaternion {
        let c = na_cos(theta) * s_val;
        let s = na_sin(theta) * s_val;
        return Quaternion.from_parts(c, ax.value.scale(s));
    }

    /// Identity quaternion `(1, 0, 0, 0)`.
    pub static fn identity(): Quaternion {
        return Quaternion.new(1.0, 0.0, 0.0, 0.0);
    }

    /// Zero quaternion `(0, 0, 0, 0)`.
    pub static fn zeros(): Quaternion {
        return Quaternion{ coords: Vector4.zeros() };
    }

    /// Real (scalar) part `w`.
    pub fn scalar(): f64 { return _.coords.w; }
    /// Imaginary part `(i, j, k)` as `Vector3`.
    pub fn imag(): Vector3 { return Vector3.new(_.coords.x, _.coords.y, _.coords.z); }
    /// Access `w` component.
    pub fn w(): f64 { return _.coords.w; }
    /// Access `i` component.
    pub fn i(): f64 { return _.coords.x; }
    /// Access `j` component.
    pub fn j(): f64 { return _.coords.y; }
    /// Access `k` component.
    pub fn k(): f64 { return _.coords.z; }

    /// Borrow underlying 4D vector `(i, j, k, w)`.
    pub fn as_vector(): Vector4 {
        return _.coords;
    }

    /// Quaternion conjugate `w - i*x - j*y - k*z`.
    pub fn conjugate(): Quaternion {
        return Quaternion{ coords: Vector4.new(-_.coords.x, -_.coords.y, -_.coords.z, _.coords.w) };
    }

    /// Conjugate in place.
    pub fn conjugate_mut(*_) {
        _.coords.x = -_.coords.x;
        _.coords.y = -_.coords.y;
        _.coords.z = -_.coords.z;
    }

    /// Squared norm `i^2 + j^2 + k^2 + w^2`.
    pub fn norm_squared(): f64 {
        return _.coords.norm_squared();
    }

    /// Euclidean norm `sqrt(norm_squared())`.
    pub fn norm(): f64 {
        return _.coords.norm();
    }

    /// Normalize to unit length.
    pub fn normalize(): Quaternion {
        return Quaternion{ coords: _.coords.normalize() };
    }

    /// Multiplicative inverse `conjugate / norm_squared`, or `null` if zero.
    pub fn try_inverse(): Quaternion? {
        let n2 = _.norm_squared();
        if (n2 <= NA_EPSILON) {
            return null;
        }
        return Quaternion{
            coords: Vector4.new(
                -_.coords.x / n2,
                -_.coords.y / n2,
                -_.coords.z / n2,
                _.coords.w / n2,
            ),
        };
    }

    /// Quaternion addition `self + rhs`.
    pub fn add(rhs: Quaternion): Quaternion {
        return Quaternion{ coords: _.coords.add(rhs.coords) };
    }

    /// Quaternion subtraction `self - rhs`.
    pub fn sub(rhs: Quaternion): Quaternion {
        return Quaternion{ coords: _.coords.sub(rhs.coords) };
    }

    /// Quaternion negation `-self`.
    pub fn neg(): Quaternion {
        return Quaternion{ coords: _.coords.neg() };
    }

    /// Scalar multiplication `self * s`.
    pub fn scale(s: f64): Quaternion {
        return Quaternion{ coords: _.coords.scale(s) };
    }

    /// Scalar division `self / s`.
    pub fn unscale(s: f64): Quaternion {
        return Quaternion{ coords: _.coords.unscale(s) };
    }

    /// Hamilton quaternion product `self * rhs`.
    pub fn mul(rhs: Quaternion): Quaternion {
        let ax = _.coords.x;
        let ay = _.coords.y;
        let az = _.coords.z;
        let aw = _.coords.w;
        let bx = rhs.coords.x;
        let by = rhs.coords.y;
        let bz = rhs.coords.z;
        let bw = rhs.coords.w;
        return Quaternion{
            coords: Vector4.new(
                aw * bx + ax * bw + ay * bz - az * by,
                aw * by - ax * bz + ay * bw + az * bx,
                aw * bz + ax * by - ay * bx + az * bw,
                aw * bw - ax * bx - ay * by - az * bz,
            ),
        };
    }

    /// Dot product of quaternion coordinates.
    pub fn dot(rhs: Quaternion): f64 {
        return _.coords.dot(rhs.coords);
    }

    /// Quaternion exponential `exp(q)`.
    pub fn exp(): Quaternion {
        let v = _.imag();
        let vn = v.norm();
        let ew = na_exp(_.coords.w);
        if (vn <= NA_EPSILON) {
            return Quaternion.from_real(ew);
        }
        let s = ew * na_sin(vn) / vn;
        return Quaternion.from_parts(ew * na_cos(vn), v.scale(s));
    }

    /// Quaternion natural logarithm `ln(q)`.
    pub fn ln(): Quaternion {
        let qn = _.norm();
        if (qn <= NA_EPSILON) {
            return Quaternion.zeros();
        }
        let v = _.imag();
        let vn = v.norm();
        if (vn <= NA_EPSILON) {
            return Quaternion.from_real(na_ln(qn));
        }
        let theta = na_acos(na_clamp(_.coords.w / qn, -1.0, 1.0));
        return Quaternion.from_parts(na_ln(qn), v.scale(theta / vn));
    }

    /// Quaternion power `q^n = exp(ln(q) * n)`.
    pub fn powf(n: f64): Quaternion {
        return _.ln().scale(n).exp();
    }

    /// Linear interpolation between two quaternions.
    pub fn lerp(rhs: Quaternion, t: f64): Quaternion {
        return Quaternion{ coords: _.coords.lerp(rhs.coords, t) };
    }

    /// Approximate equality within `eps`.
    pub fn approx_eq(other: Quaternion, eps: f64): bool {
        return _.coords.approx_eq(other.coords, eps);
    }
}

impl Normed for Quaternion {
    fn norm(): f64 {
        return _.coords.norm();
    }
    fn norm_squared(): f64 {
        return _.coords.norm_squared();
    }
    fn scale_mut(*_, n: f64) {
        _.coords.scale_mut(n);
    }
    fn unscale_mut(*_, n: f64) {
        _.coords.unscale_mut(n);
    }
}

/// Unit quaternion representing a 3D rotation in SO(3) (`nalgebra::UnitQuaternion<f64>`).
@[Copy, Clone, Debug, PartialEq]
pub struct UnitQuaternion {
    /// Underlying normalized `Quaternion`.
    pub q: Quaternion;

    /// Construct the identity unit quaternion `(1, 0, 0, 0)`.
    pub static fn identity(): UnitQuaternion {
        return UnitQuaternion{ q: Quaternion.identity() };
    }

    /// Wrap a quaternion without normalizing (`new_unchecked`).
    pub static fn new_unchecked(q: Quaternion): UnitQuaternion {
        return UnitQuaternion{ q: q };
    }

    /// Normalize a quaternion into a `UnitQuaternion` (`from_quaternion`).
    pub static fn from_quaternion(q: Quaternion): UnitQuaternion {
        return UnitQuaternion{ q: q.normalize() };
    }

    /// Construct from a unit axis and angle in radians (`from_axis_angle`).
    pub static fn from_axis_angle(ax: UnitVector3, ang: f64): UnitQuaternion {
        let half = ang * 0.5;
        let s = na_sin(half);
        let c = na_cos(half);
        return UnitQuaternion{ q: Quaternion.from_parts(c, ax.value.scale(s)) };
    }

    /// Construct from scaled axis `axisangle = axis * angle` (`UnitQuaternion::new` / `from_scaled_axis`).
    pub static fn from_scaled_axis(axisangle: Vector3): UnitQuaternion {
        let ang = axisangle.norm();
        if (ang <= NA_EPSILON) {
            return UnitQuaternion.identity();
        }
        return UnitQuaternion.from_axis_angle(Unit<Vector3>.new_unchecked(axisangle.unscale(ang)), ang);
    }

    /// Alias for `from_scaled_axis` (`UnitQuaternion::new`).
    pub static fn new(axisangle: Vector3): UnitQuaternion {
        return UnitQuaternion.from_scaled_axis(axisangle);
    }

    /// Construct from intrinsic XYZ Euler angles `(roll, pitch, yaw)` (`from_euler_angles`).
    pub static fn from_euler_angles(roll: f64, pitch: f64, yaw: f64): UnitQuaternion {
        let sr = na_sin(roll * 0.5);
        let cr = na_cos(roll * 0.5);
        let sp = na_sin(pitch * 0.5);
        let cp = na_cos(pitch * 0.5);
        let sy = na_sin(yaw * 0.5);
        let cy = na_cos(yaw * 0.5);
        return UnitQuaternion{
            q: Quaternion.new(
                cr * cp * cy + sr * sp * sy,
                sr * cp * cy - cr * sp * sy,
                cr * sp * cy + sr * cp * sy,
                cr * cp * sy - sr * sp * cy,
            ),
        };
    }

    /// Construct from a `Rotation3` via Shepperd's method (`from_rotation_matrix`).
    pub static fn from_rotation_matrix(rot: Rotation3): UnitQuaternion {
        let m = rot.matrix;
        let m00 = m.get(0, 0);
        let m11 = m.get(1, 1);
        let m22 = m.get(2, 2);
        let tr = m00 + m11 + m22;
        if (tr > 0.0) {
            let s = na_sqrt(tr + 1.0) * 2.0;
            return UnitQuaternion.from_quaternion(Quaternion.new(
                0.25 * s,
                (m.get(2, 1) - m.get(1, 2)) / s,
                (m.get(0, 2) - m.get(2, 0)) / s,
                (m.get(1, 0) - m.get(0, 1)) / s,
            ));
        }
        if (m00 > m11 && m00 > m22) {
            let s = na_sqrt(1.0 + m00 - m11 - m22) * 2.0;
            return UnitQuaternion.from_quaternion(Quaternion.new(
                (m.get(2, 1) - m.get(1, 2)) / s,
                0.25 * s,
                (m.get(0, 1) + m.get(1, 0)) / s,
                (m.get(0, 2) + m.get(2, 0)) / s,
            ));
        }
        if (m11 > m22) {
            let s = na_sqrt(1.0 + m11 - m00 - m22) * 2.0;
            return UnitQuaternion.from_quaternion(Quaternion.new(
                (m.get(0, 2) - m.get(2, 0)) / s,
                (m.get(0, 1) + m.get(1, 0)) / s,
                0.25 * s,
                (m.get(1, 2) + m.get(2, 1)) / s,
            ));
        }
        let s = na_sqrt(1.0 + m22 - m00 - m11) * 2.0;
        return UnitQuaternion.from_quaternion(Quaternion.new(
            (m.get(1, 0) - m.get(0, 1)) / s,
            (m.get(0, 2) + m.get(2, 0)) / s,
            (m.get(1, 2) + m.get(2, 1)) / s,
            0.25 * s,
        ));
    }

    /// Construct the shortest-arc rotation from `a` to `b` (`rotation_between`).
    pub static fn rotation_between(a: Vector3, b: Vector3): UnitQuaternion? {
        if (rot := Rotation3.rotation_between(a, b)) {
            return UnitQuaternion.from_rotation_matrix(rot);
        }
        return null;
    }

    /// Construct a rotation facing `dir` with up `up` (`face_towards`).
    pub static fn face_towards(dir: Vector3, up: Vector3): UnitQuaternion {
        return UnitQuaternion.from_rotation_matrix(Rotation3.face_towards(dir, up));
    }

    /// Construct right-handed look-at rotation (`look_at_rh`).
    pub static fn look_at_rh(dir: Vector3, up: Vector3): UnitQuaternion {
        return UnitQuaternion.from_rotation_matrix(Rotation3.look_at_rh(dir, up));
    }

    /// Construct left-handed look-at rotation (`look_at_lh`).
    pub static fn look_at_lh(dir: Vector3, up: Vector3): UnitQuaternion {
        return UnitQuaternion.from_rotation_matrix(Rotation3.look_at_lh(dir, up));
    }

    /// Retrieve underlying `Quaternion`.
    pub fn quaternion(): Quaternion {
        return _.q;
    }

    /// Conjugate / inverse unit quaternion (`inverse` / `conjugate`).
    pub fn inverse(): UnitQuaternion {
        return UnitQuaternion{ q: _.q.conjugate() };
    }

    /// Invert in place (`inverse_mut`).
    pub fn inverse_mut(*_) {
        _.q.conjugate_mut();
    }

    /// Compose `self * rhs`.
    pub fn mul(rhs: UnitQuaternion): UnitQuaternion {
        return UnitQuaternion{ q: _.q.mul(rhs.q) };
    }

    /// Compose `self * rhs^-1`.
    pub fn div(rhs: UnitQuaternion): UnitQuaternion {
        return UnitQuaternion{ q: _.q.mul(rhs.q.conjugate()) };
    }

    /// Rotation angle in `[0, pi]` (`angle`).
    pub fn angle(): f64 {
        let vn = _.q.imag().norm();
        return 2.0 * na_atan2(vn, na_abs(_.q.coords.w));
    }

    /// Rotation axis if angle is non-zero (`axis`).
    pub fn axis(): UnitVector3? {
        let v = _.q.imag();
        let vn = v.norm();
        if (vn <= NA_EPSILON) {
            return null;
        }
        let sign: f64 = if (_.q.coords.w < 0.0) { -1.0 } else { 1.0 };
        return Unit<Vector3>.new_unchecked(v.scale(sign / vn));
    }

    /// Axis-angle pair (`axis_angle`).
    pub fn axis_angle(): AxisAngle3? {
        if (ax := _.axis()) {
            return AxisAngle3{ axis: ax, angle: _.angle() };
        }
        return null;
    }

    /// Scaled rotation axis `axis * angle` (`scaled_axis`).
    pub fn scaled_axis(): Vector3 {
        if (ax := _.axis()) {
            return ax.value.scale(_.angle());
        }
        return Vector3.zeros();
    }

    /// Convert to `Rotation3` (`to_rotation_matrix`).
    pub fn to_rotation_matrix(): Rotation3 {
        let x = _.q.coords.x;
        let y = _.q.coords.y;
        let z = _.q.coords.z;
        let w = _.q.coords.w;
        let xx = x * x;
        let yy = y * y;
        let zz = z * z;
        let xy = x * y;
        let xz = x * z;
        let yz = y * z;
        let wx = w * x;
        let wy = w * y;
        let wz = w * z;
        return Rotation3.from_matrix_unchecked(Matrix3.new(
            1.0 - 2.0 * (yy + zz), 2.0 * (xy - wz), 2.0 * (xz + wy),
            2.0 * (xy + wz), 1.0 - 2.0 * (xx + zz), 2.0 * (yz - wx),
            2.0 * (xz - wy), 2.0 * (yz + wx), 1.0 - 2.0 * (xx + yy),
        ));
    }

    /// Convert to 4x4 homogeneous matrix (`to_homogeneous`).
    pub fn to_homogeneous(): Matrix4 {
        return _.to_rotation_matrix().to_homogeneous();
    }

    /// Extract Euler angles `(roll, pitch, yaw)`.
    pub fn euler_angles(): EulerAngles {
        return _.to_rotation_matrix().euler_angles();
    }

    /// Rotate a `Vector3` (`q * v * q^-1`).
    pub fn transform_vector(v: Vector3): Vector3 {
        let qv = _.q.imag();
        let t = qv.cross(v).scale(2.0);
        return v.add(t.scale(_.q.coords.w)).add(qv.cross(t));
    }

    /// Inverse-rotate a `Vector3`.
    pub fn inverse_transform_vector(v: Vector3): Vector3 {
        return _.inverse().transform_vector(v);
    }

    /// Rotate a `Point3` around the origin.
    pub fn transform_point(pt: Point3): Point3 {
        return Point3.from_coords(_.transform_vector(pt.coords));
    }

    /// Inverse-rotate a `Point3` around the origin.
    pub fn inverse_transform_point(pt: Point3): Point3 {
        return Point3.from_coords(_.inverse_transform_vector(pt.coords));
    }

    /// Relative rotation `self^-1 * other`.
    pub fn rotation_to(other: UnitQuaternion): UnitQuaternion {
        return _.inverse().mul(other);
    }

    /// Geodesic angle distance between `self` and `other`.
    pub fn angle_to(other: UnitQuaternion): f64 {
        let d = na_clamp(na_abs(_.q.dot(other.q)), 0.0, 1.0);
        return 2.0 * na_acos(d);
    }

    /// Raise unit quaternion to real power `n` (`powf`).
    pub fn powf(n: f64): UnitQuaternion {
        if (ax := _.axis()) {
            return UnitQuaternion.from_axis_angle(ax, _.angle() * n);
        }
        return UnitQuaternion.identity();
    }

    /// Normalized linear interpolation (`nlerp`).
    pub fn nlerp(other: UnitQuaternion, t: f64): UnitQuaternion {
        let d = _.q.dot(other.q);
        let target = if (d < 0.0) { other.q.neg() } else { other.q };
        return UnitQuaternion.from_quaternion(_.q.lerp(target, t));
    }

    /// Spherical linear interpolation (`slerp`).
    pub fn slerp(other: UnitQuaternion, t: f64): UnitQuaternion {
        let d = _.q.dot(other.q);
        let target = if (d < 0.0) { other.q.neg() } else { other.q };
        let cos_theta = na_clamp(na_abs(d), -1.0, 1.0);
        if (cos_theta > 1.0 - 1.0e-6) {
            return _.nlerp(other, t);
        }
        let theta = na_acos(cos_theta);
        let sin_theta = na_sin(theta);
        let w1 = na_sin((1.0 - t) * theta) / sin_theta;
        let w2 = na_sin(t * theta) / sin_theta;
        return UnitQuaternion.from_quaternion(_.q.scale(w1).add(target.scale(w2)));
    }

    /// Try spherical linear interpolation, returning `null` if antipodal within `eps`.
    pub fn try_slerp(other: UnitQuaternion, t: f64, eps: f64): UnitQuaternion? {
        let d = na_abs(_.q.dot(other.q));
        if (d <= eps) {
            return null;
        }
        return _.slerp(other, t);
    }

    /// Re-normalize the unit quaternion in place.
    pub fn renormalize(*_) {
        _.q = _.q.normalize();
    }

    /// Approximate equality up to quaternion sign `q == -q`.
    pub fn approx_eq(other: UnitQuaternion, eps: f64): bool {
        return _.q.approx_eq(other.q, eps) || _.q.approx_eq(other.q.neg(), eps);
    }
}

impl AbstractRotation for UnitQuaternion {
    fn is_identity_rot(eps: f64): bool {
        return _.approx_eq(UnitQuaternion.identity(), eps);
    }
    fn rotation_angle(): f64 {
        return _.angle();
    }
    fn invert_rot_mut(*_) {
        _.inverse_mut();
    }
}

/// Migrated `quaternion_op_impl!` macro helper (`geometry/quaternion_ops.rs`): multiply two `Quaternion`s.
pub fn macro_quaternion_op_mul(a: Quaternion, b: Quaternion): Quaternion {
    return a.mul(b);
}

/// Migrated `scalar_op_impl!` macro helper (`geometry/quaternion_ops.rs`): scale quaternion by scalar.
pub fn macro_quaternion_scalar_op(q: Quaternion, s: f64): Quaternion {
    return q.scale(s);
}

/// Migrated `left_scalar_mul_impl!` macro helper (`geometry/quaternion_ops.rs`): `s * q`.
pub fn macro_left_scalar_mul_quat(s: f64, q: Quaternion): Quaternion {
    return q.scale(s);
}
/// Swing-twist decomposition result `(swing, twist)` around an axis.
@[Copy, Clone, Debug, PartialEq]
pub struct SwingTwist {
    /// Swing rotation perpendicular to the twist axis.
    pub swing: UnitQuaternion;
    /// Twist rotation around the twist axis.
    pub twist: UnitQuaternion;
}

/// Decompose a `UnitQuaternion` into `swing * twist` around `twist_axis`.
pub fn unit_quaternion_swing_twist(q: UnitQuaternion, twist_axis: UnitVector3): SwingTwist {
    let ra = q.q.imag();
    let proj = twist_axis.value.scale(ra.dot(twist_axis.value));
    let twist_raw = Quaternion.from_parts(q.q.coords.w, proj);
    let twist = if (twist_raw.norm_squared() <= NA_EPSILON) {
        UnitQuaternion.identity()
    } else {
        UnitQuaternion.from_quaternion(twist_raw)
    };
    let swing = q.mul(twist.inverse());
    return SwingTwist{ swing: swing, twist: twist };
}

/// Compute intermediate SQUAD control point `s_i` for cubic spherical spline interpolation.
pub fn unit_quaternion_squad_tangent(
    q_prev: UnitQuaternion,
    q_curr: UnitQuaternion,
    q_next: UnitQuaternion,
): UnitQuaternion {
    let inv_c = q_curr.inverse();
    let ln1 = inv_c.mul(q_next).q.ln();
    let ln2 = inv_c.mul(q_prev).q.ln();
    let avg = ln1.add(ln2).scale(-0.25);
    return UnitQuaternion.from_quaternion(q_curr.q.mul(avg.exp()));
}

/// Spherical quadrangle cubic interpolation (`squad`) between `q0` and `q1` with tangents `s0`, `s1`.
pub fn unit_quaternion_squad(
    q0: UnitQuaternion,
    q1: UnitQuaternion,
    s0: UnitQuaternion,
    s1: UnitQuaternion,
    t: f64,
): UnitQuaternion {
    let sl_q = q0.slerp(q1, t);
    let sl_s = s0.slerp(s1, t);
    return sl_q.slerp(sl_s, 2.0 * t * (1.0 - t));
}

/// Integrate orientation `q` by world-frame angular velocity `omega` over time step `dt`.
pub fn unit_quaternion_integrate(q: UnitQuaternion, omega: Vector3, dt: f64): UnitQuaternion {
    let dq = UnitQuaternion.from_scaled_axis(omega.scale(dt));
    return dq.mul(q);
}

/// Compute quaternion time derivative `dq/dt = 0.5 * (0, omega) * q`.
pub fn quaternion_derivative(q: UnitQuaternion, omega: Vector3): Quaternion {
    return Quaternion.from_imag(omega).mul(q.q).scale(0.5);
}

/// Compute `a^-1 * b` for `UnitQuaternion`.
pub fn unit_quaternion_inv_mul(a: UnitQuaternion, b: UnitQuaternion): UnitQuaternion {
    return a.inverse().mul(b);
}

/// Rotate a batch of `Vector3`s by `UnitQuaternion`.
pub fn unit_quaternion_transform_vectors(q: UnitQuaternion, vecs: []Vector3): []Vector3 {
    let out: []Vector3 = [];
    let idx: usize = 0;
    while (idx < vecs.len) {
        out.push(q.transform_vector(vecs[idx]));
        idx = idx + 1;
    }
    return out;
}

/// Rotate a batch of `Point3`s by `UnitQuaternion`.
pub fn unit_quaternion_transform_points(q: UnitQuaternion, pts: []Point3): []Point3 {
    let out: []Point3 = [];
    let idx: usize = 0;
    while (idx < pts.len) {
        out.push(q.transform_point(pts[idx]));
        idx = idx + 1;
    }
    return out;
}

/// Multiply a `UnitQuaternion` by a general `Quaternion`.
pub fn unit_quat_mul_quat(u: UnitQuaternion, q: Quaternion): Quaternion {
    return u.q.mul(q);
}

/// Multiply a general `Quaternion` by a `UnitQuaternion`.
pub fn quat_mul_unit_quat(q: Quaternion, u: UnitQuaternion): Quaternion {
    return q.mul(u.q);
}

/// Left Hamilton multiplication matrix `L(q)` such that `L(q) * p.coords = (q * p).coords`.
pub fn quaternion_left_mul_matrix(q: Quaternion): Matrix4 {
    let x = q.coords.x;
    let y = q.coords.y;
    let z = q.coords.z;
    let w = q.coords.w;
    return Matrix4.new(
        w, -z, y, x,
        z, w, -x, y,
        -y, x, w, z,
        -x, -y, -z, w,
    );
}

/// Right Hamilton multiplication matrix `R(q)` such that `R(q) * p.coords = (p * q).coords`.
pub fn quaternion_right_mul_matrix(q: Quaternion): Matrix4 {
    let x = q.coords.x;
    let y = q.coords.y;
    let z = q.coords.z;
    let w = q.coords.w;
    return Matrix4.new(
        w, z, -y, x,
        -z, w, x, y,
        y, -x, w, z,
        -x, -y, -z, w,
    );
}

/// Exponential map `so(3) -> UnitQuaternion` (`exp_map_so3`).
pub fn unit_quaternion_exp_so3(omega: Vector3): UnitQuaternion {
    return UnitQuaternion.from_scaled_axis(omega);
}

/// Logarithmic map `UnitQuaternion -> so(3)` (`log_map_so3`).
pub fn unit_quaternion_log_so3(q: UnitQuaternion): Vector3 {
    return q.scaled_axis();
}

/// Compute average `UnitQuaternion` of a slice of rotations (hemisphere-aligned mean).
pub fn unit_quaternion_mean(quats: []UnitQuaternion): UnitQuaternion {
    if (quats.len == 0) {
        return UnitQuaternion.identity();
    }
    let ref_q = quats[0].q;
    let acc = ref_q;
    let idx: usize = 1;
    while (idx < quats.len) {
        let qi = quats[idx].q;
        let aligned = if (ref_q.dot(qi) < 0.0) { qi.neg() } else { qi };
        acc = acc.add(aligned);
        idx = idx + 1;
    }
    return UnitQuaternion.from_quaternion(acc);
}

/// Compute world-frame angular velocity `log(q2 * q1^-1) / dt`.
pub fn unit_quaternion_angular_velocity(q1: UnitQuaternion, q2: UnitQuaternion, dt: f64): Vector3 {
    if (na_abs(dt) <= NA_EPSILON) {
        return Vector3.zeros();
    }
    return q2.mul(q1.inverse()).scaled_axis().unscale(dt);
}

/// Check whether a `Quaternion` has unit norm within `eps`.
pub fn quaternion_is_unit(q: Quaternion, eps: f64): bool {
    return na_abs(q.norm() - 1.0) <= eps;
}

/// Construct a `UnitQuaternion` from a 3x3 matrix if orthogonal within `eps`.
pub fn unit_quaternion_from_matrix_eps(m: Matrix3, eps: f64): UnitQuaternion? {
    if (na_abs(m.determinant() - 1.0) > eps) {
        return null;
    }
    return UnitQuaternion.from_rotation_matrix(Rotation3.from_matrix_unchecked(m));
}

/// Construct a `UnitQuaternion` around the +X axis by `angle` radians.
pub fn unit_quaternion_from_x_angle(ang: f64): UnitQuaternion {
    return UnitQuaternion.from_axis_angle(Unit<Vector3>.new_unchecked(Vector3.x_axis()), ang);
}

/// Construct a `UnitQuaternion` around the +Y axis by `angle` radians.
pub fn unit_quaternion_from_y_angle(ang: f64): UnitQuaternion {
    return UnitQuaternion.from_axis_angle(Unit<Vector3>.new_unchecked(Vector3.y_axis()), ang);
}

/// Construct a `UnitQuaternion` around the +Z axis by `angle` radians.
pub fn unit_quaternion_from_z_angle(ang: f64): UnitQuaternion {
    return UnitQuaternion.from_axis_angle(Unit<Vector3>.new_unchecked(Vector3.z_axis()), ang);
}

/// Construct a `UnitQuaternion` from ZYX Euler angles `(yaw, pitch, roll)`.
pub fn unit_quaternion_from_euler_zyx(yaw: f64, pitch: f64, roll: f64): UnitQuaternion {
    let qz = unit_quaternion_from_z_angle(yaw);
    let qy = unit_quaternion_from_y_angle(pitch);
    let qx = unit_quaternion_from_x_angle(roll);
    return qz.mul(qy).mul(qx);
}

/// Construct a `UnitQuaternion` from YXZ Euler angles `(yaw, pitch, roll)`.
pub fn unit_quaternion_from_euler_yxz(yaw: f64, pitch: f64, roll: f64): UnitQuaternion {
    let qy = unit_quaternion_from_y_angle(yaw);
    let qx = unit_quaternion_from_x_angle(pitch);
    let qz = unit_quaternion_from_z_angle(roll);
    return qy.mul(qx).mul(qz);
}

/// Raise `UnitQuaternion` to integer power `n` via binary exponentiation.
pub fn unit_quaternion_powi(q: UnitQuaternion, n: i32): UnitQuaternion {
    if (n == 0) { return UnitQuaternion.identity(); }
    let neg = n < 0;
    let e: i64 = if (neg) { -(n as i64) } else { n as i64 };
    let base = if (neg) { q.inverse() } else { q };
    let acc = UnitQuaternion.identity();
    while (e > 0) {
        if ((e % 2) == 1) { acc = acc.mul(base); }
        base = base.mul(base);
        e = e / 2;
    }
    return acc;
}

/// Principal square root of a `Quaternion` (`q^(1/2)`).
pub fn quaternion_sqrt(q: Quaternion): Quaternion {
    return q.powf(0.5);
}

/// Sample a piecewise `slerp` trajectory of `UnitQuaternion`s at `t` in `[0, 1]`.
pub fn unit_quaternion_sample_path(quats: []UnitQuaternion, t: f64): UnitQuaternion {
    if (quats.len == 0) { return UnitQuaternion.identity(); }
    if (quats.len == 1 || t <= 0.0) { return quats[0]; }
    if (t >= 1.0) { return quats[quats.len - 1]; }
    let scaled = t * ((quats.len - 1) as f64);
    let idx = scaled as usize;
    if (idx + 1 >= quats.len) { return quats[quats.len - 1]; }
    return quats[idx].slerp(quats[idx + 1], scaled - (idx as f64));
}

/// Keyframe sample `(time, pose)` for `UnitQuaternion` animation and trajectory evaluation.
@[Copy, Clone, Debug, PartialEq]
pub struct UnitQuatKeyframe {
    /// Keyframe timestamp in seconds.
    pub time: f64;
    /// Pose value at `time`.
    pub value: UnitQuaternion;

    /// Construct a new `UnitQuatKeyframe`.
    pub static fn new(t: f64, val: UnitQuaternion): UnitQuatKeyframe {
        return UnitQuatKeyframe{ time: t, value: val };
    }
}

/// Piecewise-geodesic trajectory track over `UnitQuaternion` keyframes.
@[Clone, Debug, PartialEq]
pub struct UnitQuatTrack {
    /// Time-ordered keyframes.
    pub frames: []UnitQuatKeyframe;

    /// Construct an empty `UnitQuatTrack`.
    pub static fn new(): UnitQuatTrack {
        return UnitQuatTrack{ frames: [] };
    }

    /// Append a keyframe `(t, val)` to the track.
    pub fn push(*_, t: f64, val: UnitQuaternion) {
        _.frames.push(UnitQuatKeyframe.new(t, val));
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

    /// Evaluate the interpolated `UnitQuaternion` at timestamp `t`.
    pub fn sample(t: f64): UnitQuaternion {
        if (_.frames.len == 0) {
            return UnitQuaternion.identity();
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
                return f0.value.slerp(f1.value, alpha);
            }
            k = k + 1;
        }
        return _.frames[last_idx].value;
    }

    /// Compute the relative delta from frame `i0` to frame `i1`: `frame[i0]^-1 * frame[i1]`.
    pub fn relative_delta(idx0: usize, idx1: usize): UnitQuaternion {
        if (idx0 >= _.frames.len || idx1 >= _.frames.len) {
            return UnitQuaternion.identity();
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

/// Hierarchical kinematic chain over `UnitQuaternion` local joint transforms.
@[Clone, Debug, PartialEq]
pub struct UnitQuatChain {
    /// Local transform for each joint in the chain.
    pub locals: []UnitQuaternion;

    /// Construct an empty kinematic chain.
    pub static fn new(): UnitQuatChain {
        return UnitQuatChain{ locals: [] };
    }

    /// Append a local joint transform.
    pub fn push_joint(*_, local: UnitQuaternion) {
        _.locals.push(local);
    }

    /// Number of joints.
    pub fn len(): usize {
        return _.locals.len;
    }

    /// Forward kinematics: compute world transform of end-effector.
    pub fn end_effector(): UnitQuaternion {
        let acc = UnitQuaternion.identity();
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
    pub fn world_poses(): []UnitQuaternion {
        let out: []UnitQuaternion = [];
        let acc = UnitQuaternion.identity();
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
