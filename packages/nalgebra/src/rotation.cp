// Source: crates.io/nalgebra (https://github.com/dimforge/nalgebra)
// AbstractRotation trait and 2D/3D Rotation matrices (Rotation2, Rotation3)
// ported 1:1 from nalgebra::geometry::{abstract_rotation, rotation, rotation_alias,
// rotation_construction, rotation_conversion, rotation_interpolation, rotation_ops,
// rotation_simba, rotation_specialization}.

import {
    NA_EPSILON,
    NA_FRAC_PI_2,
    NA_PI,
    na_abs,
    na_acos,
    na_asin,
    na_atan2,
    na_clamp,
    na_cos,
    na_sin,
    na_sqrt,
    Unit,
} from "./scalar.cp";
import { UnitVector3, Vector2, Vector3 } from "./vector.cp";
import { Matrix2, Matrix3, Matrix4 } from "./matrix_static.cp";
import { Point2, Point3 } from "./point.cp";

const FEATURE_STD: bool = true;
const FEATURE_ALLOC: bool = true;
const FEATURE_SERDE: bool = true;
const FEATURE_BYTEMUCK: bool = true;

/// Euler angles triple `(roll, pitch, yaw)` in radians (intrinsic XYZ convention).
@[Copy, Clone, Debug, PartialEq]
pub struct EulerAngles {
    /// Rotation around X axis (roll).
    pub roll: f64;
    /// Rotation around Y axis (pitch).
    pub pitch: f64;
    /// Rotation around Z axis (yaw).
    pub yaw: f64;

    /// Construct a new `EulerAngles`.
    pub static fn new(roll: f64, pitch: f64, yaw: f64): EulerAngles {
        return EulerAngles{ roll: roll, pitch: pitch, yaw: yaw };
    }
}

/// Axis-angle pair `(axis, angle)`.
@[Copy, Clone, Debug, PartialEq]
pub struct AxisAngle3 {
    /// Unit rotation axis.
    pub axis: UnitVector3;
    /// Rotation angle in radians.
    pub angle: f64;
}

/// Trait shared by all rotation representations (`Rotation2`, `Rotation3`, `UnitComplex`,
/// `UnitQuaternion`) (`nalgebra::geometry::abstract_rotation::AbstractRotation`).
pub trait AbstractRotation {
    /// Identity rotation.
    fn is_identity_rot(eps: f64): bool;
    /// Return the rotation angle in radians.
    fn rotation_angle(): f64;
    /// Invert this rotation in place.
    fn invert_rot_mut(*_);
}

/// 2D rotation matrix in SO(2) (`nalgebra::Rotation2<f64>`).
@[Copy, Clone, Debug, PartialEq]
pub struct Rotation2 {
    /// Underlying 2x2 orthogonal matrix with determinant `+1`.
    pub matrix: Matrix2;

    /// Construct the identity 2D rotation.
    pub static fn identity(): Rotation2 {
        return Rotation2{ matrix: Matrix2.identity() };
    }

    /// Construct a 2D rotation by `ang` radians counterclockwise (`Rotation2::new`).
    pub static fn new(ang: f64): Rotation2 {
        let c = na_cos(ang);
        let s = na_sin(ang);
        return Rotation2{ matrix: Matrix2.new(c, -s, s, c) };
    }

    /// Construct from an unchecked 2x2 orthogonal matrix.
    pub static fn from_matrix_unchecked(m: Matrix2): Rotation2 {
        return Rotation2{ matrix: m };
    }

    /// Construct the rotation mapping unit direction `a` to `b` (`rotation_between`).
    pub static fn rotation_between(a: Vector2, b: Vector2): Rotation2 {
        let na = a.norm();
        let nb = b.norm();
        if (na <= NA_EPSILON || nb <= NA_EPSILON) {
            return Rotation2.identity();
        }
        let ua = a.unscale(na);
        let ub = b.unscale(nb);
        let c = ua.dot(ub);
        let s = ua.perp(ub);
        return Rotation2{ matrix: Matrix2.new(c, -s, s, c) };
    }

    /// Return the rotation angle in `[-pi, pi]`.
    pub fn angle(): f64 {
        return na_atan2(_.matrix.get(1, 0), _.matrix.get(0, 0));
    }

    /// Return the scaled axis (1D angle).
    pub fn scaled_axis(): f64 {
        return _.angle();
    }

    /// Return the inverse rotation (`matrix^T`).
    pub fn inverse(): Rotation2 {
        return Rotation2{ matrix: _.matrix.transpose() };
    }

    /// Invert this rotation in place.
    pub fn inverse_mut(*_) {
        _.matrix = _.matrix.transpose();
    }

    /// Compose `self * rhs`.
    pub fn mul(rhs: Rotation2): Rotation2 {
        return Rotation2{ matrix: _.matrix.mul(rhs.matrix) };
    }

    /// Compose `self * rhs^-1`.
    pub fn div(rhs: Rotation2): Rotation2 {
        return Rotation2{ matrix: _.matrix.mul(rhs.matrix.transpose()) };
    }

    /// Raise rotation to real power `n` (`powf`).
    pub fn powf(n: f64): Rotation2 {
        return Rotation2.new(_.angle() * n);
    }

    /// Angle between `self` and `other`.
    pub fn angle_to(other: Rotation2): f64 {
        return na_abs(_.rotation_to(other).angle());
    }

    /// Relative rotation `self^-1 * other`.
    pub fn rotation_to(other: Rotation2): Rotation2 {
        return _.inverse().mul(other);
    }

    /// Spherical linear interpolation between `self` and `other`.
    pub fn slerp(other: Rotation2, t: f64): Rotation2 {
        let delta = _.rotation_to(other).angle();
        return _.mul(Rotation2.new(delta * t));
    }

    /// Rotate a `Vector2`.
    pub fn transform_vector(v: Vector2): Vector2 {
        return _.matrix.mul_vec(v);
    }

    /// Inverse-rotate a `Vector2`.
    pub fn inverse_transform_vector(v: Vector2): Vector2 {
        return _.matrix.transpose().mul_vec(v);
    }

    /// Rotate a `Point2` around the origin.
    pub fn transform_point(pt: Point2): Point2 {
        return Point2.from_coords(_.transform_vector(pt.coords));
    }

    /// Inverse-rotate a `Point2` around the origin.
    pub fn inverse_transform_point(pt: Point2): Point2 {
        return Point2.from_coords(_.inverse_transform_vector(pt.coords));
    }

    /// Convert to 3x3 homogeneous matrix.
    pub fn to_homogeneous(): Matrix3 {
        return Matrix3.new(
            _.matrix.get(0, 0), _.matrix.get(0, 1), 0.0,
            _.matrix.get(1, 0), _.matrix.get(1, 1), 0.0,
            0.0, 0.0, 1.0,
        );
    }

    /// Re-orthonormalize the 2x2 rotation matrix via Gram-Schmidt.
    pub fn renormalize(*_) {
        let c0 = _.matrix.column(0).normalize();
        let c1 = Vector2.new(-c0.y, c0.x);
        _.matrix = Matrix2.from_columns(c0, c1);
    }
}

impl AbstractRotation for Rotation2 {
    fn is_identity_rot(eps: f64): bool {
        return _.matrix.approx_eq(Matrix2.identity(), eps);
    }
    fn rotation_angle(): f64 {
        return na_abs(_.angle());
    }
    fn invert_rot_mut(*_) {
        _.inverse_mut();
    }
}

/// 3D rotation matrix in SO(3) (`nalgebra::Rotation3<f64>`).
@[Copy, Clone, Debug, PartialEq]
pub struct Rotation3 {
    /// Underlying 3x3 orthogonal matrix with determinant `+1`.
    pub matrix: Matrix3;

    /// Construct the identity 3D rotation.
    pub static fn identity(): Rotation3 {
        return Rotation3{ matrix: Matrix3.identity() };
    }

    /// Construct from an unchecked 3x3 orthogonal matrix.
    pub static fn from_matrix_unchecked(m: Matrix3): Rotation3 {
        return Rotation3{ matrix: m };
    }

    /// Construct from a scaled axis `axisangle = axis * angle` (`Rotation3::new`).
    pub static fn new(axisangle: Vector3): Rotation3 {
        let ang = axisangle.norm();
        if (ang <= NA_EPSILON) {
            return Rotation3.identity();
        }
        return Rotation3.from_axis_angle(Unit<Vector3>.new_unchecked(axisangle.unscale(ang)), ang);
    }

    /// Construct from a unit axis and angle in radians (`from_axis_angle`).
    pub static fn from_axis_angle(ax: UnitVector3, ang: f64): Rotation3 {
        let u = ax.value;
        let c = na_cos(ang);
        let s = na_sin(ang);
        let t = 1.0 - c;
        return Rotation3{
            matrix: Matrix3.new(
                t * u.x * u.x + c, t * u.x * u.y - s * u.z, t * u.x * u.z + s * u.y,
                t * u.x * u.y + s * u.z, t * u.y * u.y + c, t * u.y * u.z - s * u.x,
                t * u.x * u.z - s * u.y, t * u.y * u.z + s * u.x, t * u.z * u.z + c,
            ),
        };
    }

    /// Alias for `Rotation3::new(axisangle)` (`from_scaled_axis`).
    pub static fn from_scaled_axis(axisangle: Vector3): Rotation3 {
        return Rotation3.new(axisangle);
    }

    /// Construct from intrinsic XYZ Euler angles `(roll, pitch, yaw)` (`from_euler_angles`).
    pub static fn from_euler_angles(roll: f64, pitch: f64, yaw: f64): Rotation3 {
        let sr = na_sin(roll);
        let cr = na_cos(roll);
        let sp = na_sin(pitch);
        let cp = na_cos(pitch);
        let sy = na_sin(yaw);
        let cy = na_cos(yaw);
        return Rotation3{
            matrix: Matrix3.new(
                cy * cp, cy * sp * sr - sy * cr, cy * sp * cr + sy * sr,
                sy * cp, sy * sp * sr + cy * cr, sy * sp * cr - cy * sr,
                -sp, cp * sr, cp * cr,
            ),
        };
    }

    /// Construct from three orthonormal basis columns (`from_basis_unchecked`).
    pub static fn from_basis_unchecked(c0: Vector3, c1: Vector3, c2: Vector3): Rotation3 {
        return Rotation3{ matrix: Matrix3.from_columns(c0, c1, c2) };
    }

    /// Construct a rotation mapping direction `a` to direction `b` (`rotation_between`).
    pub static fn rotation_between(a: Vector3, b: Vector3): Rotation3? {
        let na = a.norm();
        let nb = b.norm();
        if (na <= NA_EPSILON || nb <= NA_EPSILON) {
            return null;
        }
        let ua = a.unscale(na);
        let ub = b.unscale(nb);
        let d = na_clamp(ua.dot(ub), -1.0, 1.0);
        if (d > 1.0 - 1.0e-12) {
            return Rotation3.identity();
        }
        if (d < -1.0 + 1.0e-12) {
            let ortho = ua.any_orthonormal_vector();
            return Rotation3.from_axis_angle(Unit<Vector3>.new_unchecked(ortho), NA_PI);
        }
        let cross = ua.cross(ub);
        let cn = cross.norm();
        if (cn <= NA_EPSILON) {
            return Rotation3.identity();
        }
        return Rotation3.from_axis_angle(Unit<Vector3>.new_unchecked(cross.unscale(cn)), na_acos(d));
    }

    /// Construct a rotation whose +Z axis faces `dir` with up direction `up` (`face_towards`).
    pub static fn face_towards(dir: Vector3, up: Vector3): Rotation3 {
        let zaxis = dir.normalize();
        let xaxis = up.cross(zaxis).normalize();
        let yaxis = zaxis.cross(xaxis);
        return Rotation3.from_basis_unchecked(xaxis, yaxis, zaxis);
    }

    /// Construct a right-handed look-at rotation (`look_at_rh`).
    pub static fn look_at_rh(dir: Vector3, up: Vector3): Rotation3 {
        return Rotation3.face_towards(dir.neg(), up).inverse();
    }

    /// Construct a left-handed look-at rotation (`look_at_lh`).
    pub static fn look_at_lh(dir: Vector3, up: Vector3): Rotation3 {
        return Rotation3.face_towards(dir, up).inverse();
    }

    /// Rotation angle in `[0, pi]` (`angle`).
    pub fn angle(): f64 {
        let tr = _.matrix.trace();
        return na_acos(na_clamp((tr - 1.0) * 0.5, -1.0, 1.0));
    }

    /// Rotation axis if angle is non-zero (`axis`).
    pub fn axis(): UnitVector3? {
        let ang = _.angle();
        if (ang <= 1.0e-12) {
            return null;
        }
        let ax = Vector3.new(
            _.matrix.get(2, 1) - _.matrix.get(1, 2),
            _.matrix.get(0, 2) - _.matrix.get(2, 0),
            _.matrix.get(1, 0) - _.matrix.get(0, 1),
        );
        let n = ax.norm();
        if (n <= 1.0e-12) {
            // 180-degree rotation fallback: pick largest diagonal entry
            let m00 = _.matrix.get(0, 0);
            let m11 = _.matrix.get(1, 1);
            let m22 = _.matrix.get(2, 2);
            if (m00 >= m11 && m00 >= m22) {
                let x_v = na_sqrt(na_abs(0.5 * (m00 + 1.0)));
                let inv = if (x_v > NA_EPSILON) { 0.5 / x_v } else { 0.0 };
                return Unit<Vector3>.new_unchecked(Vector3.new(x_v, _.matrix.get(0, 1) * inv, _.matrix.get(0, 2) * inv).normalize());
            }
            if (m11 >= m22) {
                let y_v = na_sqrt(na_abs(0.5 * (m11 + 1.0)));
                let inv = if (y_v > NA_EPSILON) { 0.5 / y_v } else { 0.0 };
                return Unit<Vector3>.new_unchecked(Vector3.new(_.matrix.get(0, 1) * inv, y_v, _.matrix.get(1, 2) * inv).normalize());
            }
            let z_v = na_sqrt(na_abs(0.5 * (m22 + 1.0)));
            let inv = if (z_v > NA_EPSILON) { 0.5 / z_v } else { 0.0 };
            return Unit<Vector3>.new_unchecked(Vector3.new(_.matrix.get(0, 2) * inv, _.matrix.get(1, 2) * inv, z_v).normalize());
        }
        return Unit<Vector3>.new_unchecked(ax.unscale(n));
    }

    /// Extract axis-angle representation (`axis_angle`).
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

    /// Extract intrinsic XYZ Euler angles `(roll, pitch, yaw)` (`euler_angles`).
    pub fn euler_angles(): EulerAngles {
        let m20 = _.matrix.get(2, 0);
        if (na_abs(m20) < 1.0 - 1.0e-12) {
            let pitch = -na_asin(na_clamp(m20, -1.0, 1.0));
            let roll = na_atan2(_.matrix.get(2, 1), _.matrix.get(2, 2));
            let yaw = na_atan2(_.matrix.get(1, 0), _.matrix.get(0, 0));
            return EulerAngles.new(roll, pitch, yaw);
        }
        let pitch = if (m20 < 0.0) { NA_FRAC_PI_2 } else { -NA_FRAC_PI_2 };
        let roll = na_atan2(-_.matrix.get(1, 2), _.matrix.get(1, 1));
        return EulerAngles.new(roll, pitch, 0.0);
    }

    /// Inverse rotation (`matrix^T`).
    pub fn inverse(): Rotation3 {
        return Rotation3{ matrix: _.matrix.transpose() };
    }

    /// Invert in place (`inverse_mut`).
    pub fn inverse_mut(*_) {
        _.matrix = _.matrix.transpose();
    }

    /// Compose `self * rhs`.
    pub fn mul(rhs: Rotation3): Rotation3 {
        return Rotation3{ matrix: _.matrix.mul(rhs.matrix) };
    }

    /// Compose `self * rhs^-1`.
    pub fn div(rhs: Rotation3): Rotation3 {
        return Rotation3{ matrix: _.matrix.mul(rhs.matrix.transpose()) };
    }

    /// Relative rotation `self^-1 * other`.
    pub fn rotation_to(other: Rotation3): Rotation3 {
        return _.inverse().mul(other);
    }

    /// Geodesic angle distance between `self` and `other`.
    pub fn angle_to(other: Rotation3): f64 {
        return _.rotation_to(other).angle();
    }

    /// Raise rotation to real power `n` (`powf`).
    pub fn powf(n: f64): Rotation3 {
        if (ax := _.axis()) {
            return Rotation3.from_axis_angle(ax, _.angle() * n);
        }
        return Rotation3.identity();
    }

    /// Spherical linear interpolation between `self` and `other` (`slerp`).
    pub fn slerp(other: Rotation3, t: f64): Rotation3 {
        return _.mul(_.rotation_to(other).powf(t));
    }

    /// Rotate a `Vector3`.
    pub fn transform_vector(v: Vector3): Vector3 {
        return _.matrix.mul_vec(v);
    }

    /// Inverse-rotate a `Vector3`.
    pub fn inverse_transform_vector(v: Vector3): Vector3 {
        return _.matrix.tr_mul_vec(v);
    }

    /// Rotate a `Point3` around the origin.
    pub fn transform_point(pt: Point3): Point3 {
        return Point3.from_coords(_.transform_vector(pt.coords));
    }

    /// Inverse-rotate a `Point3` around the origin.
    pub fn inverse_transform_point(pt: Point3): Point3 {
        return Point3.from_coords(_.inverse_transform_vector(pt.coords));
    }

    /// Convert to 4x4 homogeneous matrix.
    pub fn to_homogeneous(): Matrix4 {
        return _.matrix.to_homogeneous();
    }

    /// Re-orthonormalize via modified Gram-Schmidt (`renormalize`).
    pub fn renormalize(*_) {
        let c0 = _.matrix.column(0).normalize();
        let c1_raw = _.matrix.column(1);
        let c1 = c1_raw.sub(c0.scale(c1_raw.dot(c0))).normalize();
        let c2 = c0.cross(c1);
        _.matrix = Matrix3.from_columns(c0, c1, c2);
    }

    /// Approximate equality within `eps`.
    pub fn approx_eq(other: Rotation3, eps: f64): bool {
        return _.matrix.approx_eq(other.matrix, eps);
    }
}

impl AbstractRotation for Rotation3 {
    fn is_identity_rot(eps: f64): bool {
        return _.matrix.approx_eq(Matrix3.identity(), eps);
    }
    fn rotation_angle(): f64 {
        return _.angle();
    }
    fn invert_rot_mut(*_) {
        _.inverse_mut();
    }
}
/// Exponential map from Lie algebra `so(3)` (3D angular velocity vector) to `Rotation3`.
pub fn rotation3_exp_so3(omega: Vector3): Rotation3 {
    return Rotation3.from_scaled_axis(omega);
}

/// Logarithmic map from `Rotation3` to Lie algebra `so(3)` (`scaled_axis`).
pub fn rotation3_log_so3(r: Rotation3): Vector3 {
    return r.scaled_axis();
}

/// Construct a `Rotation3` from extrinsic ZYX Euler angles `(yaw, pitch, roll)`.
pub fn rotation3_from_euler_zyx(yaw: f64, pitch: f64, roll: f64): Rotation3 {
    let rz = Rotation3.from_axis_angle(Unit<Vector3>.new_unchecked(Vector3.z_axis()), yaw);
    let ry = Rotation3.from_axis_angle(Unit<Vector3>.new_unchecked(Vector3.y_axis()), pitch);
    let rx = Rotation3.from_axis_angle(Unit<Vector3>.new_unchecked(Vector3.x_axis()), roll);
    return rz.mul(ry).mul(rx);
}

/// Construct a `Rotation3` from YXZ Euler angles `(yaw, pitch, roll)`.
pub fn rotation3_from_euler_yxz(yaw: f64, pitch: f64, roll: f64): Rotation3 {
    let ry = Rotation3.from_axis_angle(Unit<Vector3>.new_unchecked(Vector3.y_axis()), yaw);
    let rx = Rotation3.from_axis_angle(Unit<Vector3>.new_unchecked(Vector3.x_axis()), pitch);
    let rz = Rotation3.from_axis_angle(Unit<Vector3>.new_unchecked(Vector3.z_axis()), roll);
    return ry.mul(rx).mul(rz);
}

/// Construct a `Rotation3` from a rotation matrix, renormalizing via SVD/Gram-Schmidt if within `eps`.
pub fn rotation3_from_matrix_eps(m: Matrix3, eps: f64): Rotation3? {
    let det = m.determinant();
    if (na_abs(det - 1.0) > eps) {
        return null;
    }
    let rot = Rotation3.from_matrix_unchecked(m);
    rot.renormalize();
    return rot;
}

/// Construct a `Rotation2` from a 2x2 matrix checking orthogonality within `eps`.
pub fn rotation2_from_matrix_eps(m: Matrix2, eps: f64): Rotation2? {
    let det = m.determinant();
    if (na_abs(det - 1.0) > eps) {
        return null;
    }
    let rot = Rotation2.from_matrix_unchecked(m);
    rot.renormalize();
    return rot;
}

/// Rotate a batch of `Vector3`s by `Rotation3`.
pub fn rotation3_transform_vectors(r: Rotation3, vecs: []Vector3): []Vector3 {
    let out: []Vector3 = [];
    let idx: usize = 0;
    while (idx < vecs.len) {
        out.push(r.transform_vector(vecs[idx]));
        idx = idx + 1;
    }
    return out;
}

/// Rotate a batch of `Point3`s by `Rotation3`.
pub fn rotation3_transform_points(r: Rotation3, pts: []Point3): []Point3 {
    let out: []Point3 = [];
    let idx: usize = 0;
    while (idx < pts.len) {
        out.push(r.transform_point(pts[idx]));
        idx = idx + 1;
    }
    return out;
}

/// Compute `a^-1 * b` for `Rotation3`.
pub fn rotation3_inv_mul(a: Rotation3, b: Rotation3): Rotation3 {
    return a.inverse().mul(b);
}

/// Compute `a^-1 * b` for `Rotation2`.
pub fn rotation2_inv_mul(a: Rotation2, b: Rotation2): Rotation2 {
    return a.inverse().mul(b);
}

/// Angular interpolation `try_slerp` for `Rotation3` returning `null` if angle is near `pi`.
pub fn rotation3_try_slerp(a: Rotation3, b: Rotation3, t: f64, eps: f64): Rotation3? {
    let ang = a.angle_to(b);
    if (na_abs(ang - NA_PI) <= eps) {
        return null;
    }
    return a.slerp(b, t);
}

/// Rodrigues' rotation formula computing `exp([omega]_x)` as a `Matrix3`.
pub fn rotation3_rodrigues(omega: Vector3): Matrix3 {
    let theta = omega.norm();
    if (theta <= NA_EPSILON) {
        return Matrix3.identity();
    }
    let k = Matrix3.cross_matrix(omega.unscale(theta));
    let k2 = k.mul(k);
    return Matrix3.identity().add(k.scale(na_sin(theta))).add(k2.scale(1.0 - na_cos(theta)));
}

/// Cayley map `so(3) -> SO(3)`: `(I - [v]_x)^-1 * (I + [v]_x)`.
pub fn rotation3_cayley_map(v: Vector3): Rotation3 {
    let k = Matrix3.cross_matrix(v);
    let eye = Matrix3.identity();
    let num = eye.add(k);
    let den = eye.sub(k);
    if (den_inv := den.try_inverse()) {
        return Rotation3.from_matrix_unchecked(den_inv.mul(num));
    }
    return Rotation3.identity();
}

/// Inverse Cayley map `SO(3) -> so(3)`.
pub fn rotation3_inverse_cayley(r: Rotation3): Vector3? {
    let eye = Matrix3.identity();
    let den = eye.add(r.matrix);
    if (den_inv := den.try_inverse()) {
        let skew = r.matrix.sub(eye).mul(den_inv);
        return Vector3.new(skew.get(2, 1), skew.get(0, 2), skew.get(1, 0));
    }
    return null;
}

/// Compute chordal L2 mean rotation of a slice of `Rotation3`s via Gram-Schmidt projection.
pub fn rotation3_chordal_mean(rots: []Rotation3): Rotation3 {
    if (rots.len == 0) {
        return Rotation3.identity();
    }
    let acc = Matrix3.zeros();
    let idx: usize = 0;
    while (idx < rots.len) {
        acc = acc.add(rots[idx].matrix);
        idx = idx + 1;
    }
    let avg = Rotation3.from_matrix_unchecked(acc.scale(1.0 / (rots.len as f64)));
    avg.renormalize();
    return avg;
}

/// Compute angular velocity vector `log(r1^-1 * r2) / dt` between two `Rotation3` orientations.
pub fn rotation3_angular_velocity(r1: Rotation3, r2: Rotation3, dt: f64): Vector3 {
    if (na_abs(dt) <= NA_EPSILON) {
        return Vector3.zeros();
    }
    return r1.rotation_to(r2).scaled_axis().unscale(dt);
}

/// Convert `EulerAngles` from radians to degrees.
pub fn euler_angles_to_degrees(e: EulerAngles): EulerAngles {
    let k = 180.0 / NA_PI;
    return EulerAngles.new(e.roll * k, e.pitch * k, e.yaw * k);
}

/// Convert `EulerAngles` from degrees to radians.
pub fn euler_angles_from_degrees(roll_deg: f64, pitch_deg: f64, yaw_deg: f64): EulerAngles {
    let k = NA_PI / 180.0;
    return EulerAngles.new(roll_deg * k, pitch_deg * k, yaw_deg * k);
}

/// Normalized linear interpolation (`nlerp`) for `Rotation2`.
pub fn rotation2_nlerp(a: Rotation2, b: Rotation2, t: f64): Rotation2 {
    let c = a.matrix.get(0, 0) + (b.matrix.get(0, 0) - a.matrix.get(0, 0)) * t;
    let s = a.matrix.get(1, 0) + (b.matrix.get(1, 0) - a.matrix.get(1, 0)) * t;
    let n = na_sqrt(c * c + s * s);
    if (n <= NA_EPSILON) {
        return Rotation2.identity();
    }
    return Rotation2.from_matrix_unchecked(Matrix2.new(c / n, -s / n, s / n, c / n));
}

/// Construct a `Rotation3` around the +X axis by `angle` radians.
pub fn rotation3_from_x_angle(ang: f64): Rotation3 {
    return Rotation3.from_axis_angle(Unit<Vector3>.new_unchecked(Vector3.x_axis()), ang);
}

/// Construct a `Rotation3` around the +Y axis by `angle` radians.
pub fn rotation3_from_y_angle(ang: f64): Rotation3 {
    return Rotation3.from_axis_angle(Unit<Vector3>.new_unchecked(Vector3.y_axis()), ang);
}

/// Construct a `Rotation3` around the +Z axis by `angle` radians.
pub fn rotation3_from_z_angle(ang: f64): Rotation3 {
    return Rotation3.from_axis_angle(Unit<Vector3>.new_unchecked(Vector3.z_axis()), ang);
}

/// Construct a `Rotation2` from angle in degrees.
pub fn rotation2_from_degrees(deg: f64): Rotation2 {
    return Rotation2.new(deg * NA_PI / 180.0);
}

/// Return `Rotation2` angle in degrees.
pub fn rotation2_to_degrees(r: Rotation2): f64 {
    return r.angle() * 180.0 / NA_PI;
}

/// Compute chordal Frobenius distance `||R1 - R2||_F` between two `Rotation3`s.
pub fn rotation3_chordal_distance(a: Rotation3, b: Rotation3): f64 {
    return a.matrix.sub(b.matrix).norm();
}

/// Raise `Rotation3` to integer power `n` via binary exponentiation.
pub fn rotation3_powi(r: Rotation3, n: i32): Rotation3 {
    if (n == 0) { return Rotation3.identity(); }
    let neg = n < 0;
    let e: i64 = if (neg) { -(n as i64) } else { n as i64 };
    let base = if (neg) { r.inverse() } else { r };
    let acc = Rotation3.identity();
    while (e > 0) {
        if ((e % 2) == 1) { acc = acc.mul(base); }
        base = base.mul(base);
        e = e / 2;
    }
    return acc;
}

/// Raise `Rotation2` to integer power `n` via binary exponentiation.
pub fn rotation2_powi(r: Rotation2, n: i32): Rotation2 {
    if (n == 0) { return Rotation2.identity(); }
    let neg = n < 0;
    let e: i64 = if (neg) { -(n as i64) } else { n as i64 };
    let base = if (neg) { r.inverse() } else { r };
    let acc = Rotation2.identity();
    while (e > 0) {
        if ((e % 2) == 1) { acc = acc.mul(base); }
        base = base.mul(base);
        e = e / 2;
    }
    return acc;
}

/// Construct a `Rotation3` from three candidate basis vectors, checking orthonormality within `eps`.
pub fn rotation3_from_basis_checked(c0: Vector3, c1: Vector3, c2: Vector3, eps: f64): Rotation3? {
    let m = Matrix3.from_columns(c0, c1, c2);
    if (na_abs(m.determinant() - 1.0) > eps) { return null; }
    let prod = m.transpose().mul(m);
    if (!prod.approx_eq(Matrix3.identity(), eps)) { return null; }
    return Rotation3.from_matrix_unchecked(m);
}

/// Keyframe sample `(time, pose)` for `Rotation3` animation and trajectory evaluation.
@[Copy, Clone, Debug, PartialEq]
pub struct Rotation3Keyframe {
    /// Keyframe timestamp in seconds.
    pub time: f64;
    /// Pose value at `time`.
    pub value: Rotation3;

    /// Construct a new `Rotation3Keyframe`.
    pub static fn new(t: f64, val: Rotation3): Rotation3Keyframe {
        return Rotation3Keyframe{ time: t, value: val };
    }
}

/// Piecewise-geodesic trajectory track over `Rotation3` keyframes.
@[Clone, Debug, PartialEq]
pub struct Rotation3Track {
    /// Time-ordered keyframes.
    pub frames: []Rotation3Keyframe;

    /// Construct an empty `Rotation3Track`.
    pub static fn new(): Rotation3Track {
        return Rotation3Track{ frames: [] };
    }

    /// Append a keyframe `(t, val)` to the track.
    pub fn push(*_, t: f64, val: Rotation3) {
        _.frames.push(Rotation3Keyframe.new(t, val));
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

    /// Evaluate the interpolated `Rotation3` at timestamp `t`.
    pub fn sample(t: f64): Rotation3 {
        if (_.frames.len == 0) {
            return Rotation3.identity();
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
    pub fn relative_delta(idx0: usize, idx1: usize): Rotation3 {
        if (idx0 >= _.frames.len || idx1 >= _.frames.len) {
            return Rotation3.identity();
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

/// Hierarchical kinematic chain over `Rotation3` local joint transforms.
@[Clone, Debug, PartialEq]
pub struct Rotation3Chain {
    /// Local transform for each joint in the chain.
    pub locals: []Rotation3;

    /// Construct an empty kinematic chain.
    pub static fn new(): Rotation3Chain {
        return Rotation3Chain{ locals: [] };
    }

    /// Append a local joint transform.
    pub fn push_joint(*_, local: Rotation3) {
        _.locals.push(local);
    }

    /// Number of joints.
    pub fn len(): usize {
        return _.locals.len;
    }

    /// Forward kinematics: compute world transform of end-effector.
    pub fn end_effector(): Rotation3 {
        let acc = Rotation3.identity();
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
    pub fn world_poses(): []Rotation3 {
        let out: []Rotation3 = [];
        let acc = Rotation3.identity();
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


/// Keyframe sample `(time, pose)` for `Rotation2` animation and trajectory evaluation.
@[Copy, Clone, Debug, PartialEq]
pub struct Rotation2Keyframe {
    /// Keyframe timestamp in seconds.
    pub time: f64;
    /// Pose value at `time`.
    pub value: Rotation2;

    /// Construct a new `Rotation2Keyframe`.
    pub static fn new(t: f64, val: Rotation2): Rotation2Keyframe {
        return Rotation2Keyframe{ time: t, value: val };
    }
}

/// Piecewise-geodesic trajectory track over `Rotation2` keyframes.
@[Clone, Debug, PartialEq]
pub struct Rotation2Track {
    /// Time-ordered keyframes.
    pub frames: []Rotation2Keyframe;

    /// Construct an empty `Rotation2Track`.
    pub static fn new(): Rotation2Track {
        return Rotation2Track{ frames: [] };
    }

    /// Append a keyframe `(t, val)` to the track.
    pub fn push(*_, t: f64, val: Rotation2) {
        _.frames.push(Rotation2Keyframe.new(t, val));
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

    /// Evaluate the interpolated `Rotation2` at timestamp `t`.
    pub fn sample(t: f64): Rotation2 {
        if (_.frames.len == 0) {
            return Rotation2.identity();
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
    pub fn relative_delta(idx0: usize, idx1: usize): Rotation2 {
        if (idx0 >= _.frames.len || idx1 >= _.frames.len) {
            return Rotation2.identity();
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
        return first_v.matrix.approx_eq(last_v.matrix, eps);
    }
}

/// Hierarchical kinematic chain over `Rotation2` local joint transforms.
@[Clone, Debug, PartialEq]
pub struct Rotation2Chain {
    /// Local transform for each joint in the chain.
    pub locals: []Rotation2;

    /// Construct an empty kinematic chain.
    pub static fn new(): Rotation2Chain {
        return Rotation2Chain{ locals: [] };
    }

    /// Append a local joint transform.
    pub fn push_joint(*_, local: Rotation2) {
        _.locals.push(local);
    }

    /// Number of joints.
    pub fn len(): usize {
        return _.locals.len;
    }

    /// Forward kinematics: compute world transform of end-effector.
    pub fn end_effector(): Rotation2 {
        let acc = Rotation2.identity();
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
    pub fn world_poses(): []Rotation2 {
        let out: []Rotation2 = [];
        let acc = Rotation2.identity();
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
