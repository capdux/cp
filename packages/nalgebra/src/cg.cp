// Source: crates.io/nalgebra (https://github.com/dimforge/nalgebra)
// Computer graphics matrix constructors and homogeneous transformations
// ported 1:1 from nalgebra::base::cg (new_scaling, new_translation, new_rotation,
// look_at_rh, look_at_lh, face_towards, new_perspective, new_orthographic,
// append/prepend transforms, transform_point, transform_vector, project/unproject).

import { NA_EPSILON, na_abs, na_cos, na_sin, na_tan, na_sqrt } from "./scalar.cp";
import { Vector2, Vector3, Vector4 } from "./vector.cp";
import { Matrix2, Matrix3, Matrix4 } from "./matrix_static.cp";

const FEATURE_STD: bool = true;
const FEATURE_ALLOC: bool = true;

/// Construct a 2D homogeneous uniform scaling matrix (`Matrix3::new_scaling`).
pub fn cg_mat3_new_scaling(scaling: f64): Matrix3 {
    return Matrix3.new(
        scaling, 0.0, 0.0,
        0.0, scaling, 0.0,
        0.0, 0.0, 1.0,
    );
}

/// Construct a 2D homogeneous non-uniform scaling matrix (`Matrix3::new_nonuniform_scaling`).
pub fn cg_mat3_new_nonuniform_scaling(scaling: Vector2): Matrix3 {
    return Matrix3.new(
        scaling.x, 0.0, 0.0,
        0.0, scaling.y, 0.0,
        0.0, 0.0, 1.0,
    );
}

/// Construct a 2D homogeneous translation matrix (`Matrix3::new_translation`).
pub fn cg_mat3_new_translation(t: Vector2): Matrix3 {
    return Matrix3.new(
        1.0, 0.0, t.x,
        0.0, 1.0, t.y,
        0.0, 0.0, 1.0,
    );
}

/// Construct a 2D rotation matrix `Matrix2` from `angle` in radians (`Matrix2::new_rotation`).
pub fn cg_mat2_new_rotation(angle: f64): Matrix2 {
    let c = na_cos(angle);
    let s = na_sin(angle);
    return Matrix2.new(c, -s, s, c);
}

/// Construct a 2D homogeneous rotation matrix `Matrix3` from `angle` in radians.
pub fn cg_mat3_new_rotation(angle: f64): Matrix3 {
    let c = na_cos(angle);
    let s = na_sin(angle);
    return Matrix3.new(
        c, -s, 0.0,
        s, c, 0.0,
        0.0, 0.0, 1.0,
    );
}

/// Construct a 3D rotation matrix `Matrix3` from axis-angle (`axis` should be unit length).
pub fn cg_mat3_from_axis_angle(axis: Vector3, angle: f64): Matrix3 {
    let u = axis.normalize();
    let c = na_cos(angle);
    let s = na_sin(angle);
    let t = 1.0 - c;
    return Matrix3.new(
        t * u.x * u.x + c, t * u.x * u.y - s * u.z, t * u.x * u.z + s * u.y,
        t * u.x * u.y + s * u.z, t * u.y * u.y + c, t * u.y * u.z - s * u.x,
        t * u.x * u.z - s * u.y, t * u.y * u.z + s * u.x, t * u.z * u.z + c,
    );
}

/// Construct a 3D rotation matrix `Matrix3` from scaled axis `axisangle = axis * angle`.
pub fn cg_mat3_from_scaled_axis(axisangle: Vector3): Matrix3 {
    let angle = axisangle.norm();
    if (angle <= NA_EPSILON) {
        return Matrix3.identity();
    }
    return cg_mat3_from_axis_angle(axisangle.unscale(angle), angle);
}

/// Construct a 3D rotation matrix `Matrix3` from intrinsic XYZ Euler angles `(roll, pitch, yaw)`.
pub fn cg_mat3_from_euler_angles(roll: f64, pitch: f64, yaw: f64): Matrix3 {
    let sr = na_sin(roll);
    let cr = na_cos(roll);
    let sp = na_sin(pitch);
    let cp = na_cos(pitch);
    let sy = na_sin(yaw);
    let cy = na_cos(yaw);
    return Matrix3.new(
        cy * cp, cy * sp * sr - sy * cr, cy * sp * cr + sy * sr,
        sy * cp, sy * sp * sr + cy * cr, sy * sp * cr - cy * sr,
        -sp, cp * sr, cp * cr,
    );
}

/// Construct a 3D homogeneous uniform scaling matrix (`Matrix4::new_scaling`).
pub fn cg_mat4_new_scaling(scaling: f64): Matrix4 {
    return Matrix4.new(
        scaling, 0.0, 0.0, 0.0,
        0.0, scaling, 0.0, 0.0,
        0.0, 0.0, scaling, 0.0,
        0.0, 0.0, 0.0, 1.0,
    );
}

/// Construct a 3D homogeneous non-uniform scaling matrix (`Matrix4::new_nonuniform_scaling`).
pub fn cg_mat4_new_nonuniform_scaling(scaling: Vector3): Matrix4 {
    return Matrix4.new(
        scaling.x, 0.0, 0.0, 0.0,
        0.0, scaling.y, 0.0, 0.0,
        0.0, 0.0, scaling.z, 0.0,
        0.0, 0.0, 0.0, 1.0,
    );
}

/// Construct a 3D homogeneous translation matrix (`Matrix4::new_translation`).
pub fn cg_mat4_new_translation(t: Vector3): Matrix4 {
    return Matrix4.new(
        1.0, 0.0, 0.0, t.x,
        0.0, 1.0, 0.0, t.y,
        0.0, 0.0, 1.0, t.z,
        0.0, 0.0, 0.0, 1.0,
    );
}

/// Construct a 3D homogeneous rotation matrix from scaled axis (`Matrix4::new_rotation`).
pub fn cg_mat4_new_rotation(axisangle: Vector3): Matrix4 {
    return cg_mat3_from_scaled_axis(axisangle).to_homogeneous();
}

/// Construct a 3D homogeneous rotation around `point` (`Matrix4::new_rotation_wrt_point`).
pub fn cg_mat4_new_rotation_wrt_point(axisangle: Vector3, pt: Vector3): Matrix4 {
    let t_neg = cg_mat4_new_translation(pt.neg());
    let rot = cg_mat4_new_rotation(axisangle);
    let t_pos = cg_mat4_new_translation(pt);
    return t_pos.mul(rot.mul(t_neg));
}

/// Construct a 3D homogeneous rotation from Euler angles `(roll, pitch, yaw)`.
pub fn cg_mat4_from_euler_angles(roll: f64, pitch: f64, yaw: f64): Matrix4 {
    return cg_mat3_from_euler_angles(roll, pitch, yaw).to_homogeneous();
}

/// Construct a right-handed look-at view matrix (`Matrix4::look_at_rh`).
pub fn cg_mat4_look_at_rh(eye: Vector3, target: Vector3, up: Vector3): Matrix4 {
    let f = target.sub(eye).normalize();
    let s = f.cross(up).normalize();
    let u = s.cross(f);
    return Matrix4.new(
        s.x, s.y, s.z, -s.dot(eye),
        u.x, u.y, u.z, -u.dot(eye),
        -f.x, -f.y, -f.z, f.dot(eye),
        0.0, 0.0, 0.0, 1.0,
    );
}

/// Construct a left-handed look-at view matrix (`Matrix4::look_at_lh`).
pub fn cg_mat4_look_at_lh(eye: Vector3, target: Vector3, up: Vector3): Matrix4 {
    let f = target.sub(eye).normalize();
    let s = up.cross(f).normalize();
    let u = f.cross(s);
    return Matrix4.new(
        s.x, s.y, s.z, -s.dot(eye),
        u.x, u.y, u.z, -u.dot(eye),
        f.x, f.y, f.z, -f.dot(eye),
        0.0, 0.0, 0.0, 1.0,
    );
}

/// Construct a right-handed observer frame matrix (`Matrix4::new_observer_frame`).
pub fn cg_mat4_new_observer_frame(eye: Vector3, target: Vector3, up: Vector3): Matrix4 {
    let zaxis = target.sub(eye).normalize();
    let xaxis = up.cross(zaxis).normalize();
    let yaxis = zaxis.cross(xaxis);
    return Matrix4.new(
        xaxis.x, yaxis.x, zaxis.x, eye.x,
        xaxis.y, yaxis.y, zaxis.y, eye.y,
        xaxis.z, yaxis.z, zaxis.z, eye.z,
        0.0, 0.0, 0.0, 1.0,
    );
}

/// Construct a 3D rotation matrix facing along `dir` with up direction `up` (`face_towards`).
pub fn cg_mat3_face_towards(dir: Vector3, up: Vector3): Matrix3 {
    let zaxis = dir.normalize();
    let xaxis = up.cross(zaxis).normalize();
    let yaxis = zaxis.cross(xaxis);
    return Matrix3.from_columns(xaxis, yaxis, zaxis);
}

/// Construct a right-handed perspective projection matrix (`Matrix4::new_perspective`).
pub fn cg_mat4_new_perspective(aspect: f64, fovy: f64, znear: f64, zfar: f64): Matrix4 {
    let tan_half = na_tan(fovy * 0.5);
    let f = if (na_abs(tan_half) <= NA_EPSILON) { 1.0 } else { 1.0 / tan_half };
    let inv_depth = 1.0 / (znear - zfar);
    return Matrix4.new(
        f / aspect, 0.0, 0.0, 0.0,
        0.0, f, 0.0, 0.0,
        0.0, 0.0, (zfar + znear) * inv_depth, 2.0 * zfar * znear * inv_depth,
        0.0, 0.0, -1.0, 0.0,
    );
}

/// Construct a right-handed orthographic projection matrix (`Matrix4::new_orthographic`).
pub fn cg_mat4_new_orthographic(
    left: f64,
    right: f64,
    bottom: f64,
    top: f64,
    znear: f64,
    zfar: f64,
): Matrix4 {
    let rml = right - left;
    let tmb = top - bottom;
    let fmn = zfar - znear;
    return Matrix4.new(
        2.0 / rml, 0.0, 0.0, -(right + left) / rml,
        0.0, 2.0 / tmb, 0.0, -(top + bottom) / tmb,
        0.0, 0.0, -2.0 / fmn, -(zfar + znear) / fmn,
        0.0, 0.0, 0.0, 1.0,
    );
}

/// Append a translation to `m`: `T * m` (`append_translation`).
pub fn cg_mat4_append_translation(m: Matrix4, t: Vector3): Matrix4 {
    return cg_mat4_new_translation(t).mul(m);
}

/// Prepend a translation to `m`: `m * T` (`prepend_translation`).
pub fn cg_mat4_prepend_translation(m: Matrix4, t: Vector3): Matrix4 {
    return m.mul(cg_mat4_new_translation(t));
}

/// Append uniform scaling to `m`: `S * m` (`append_scaling`).
pub fn cg_mat4_append_scaling(m: Matrix4, s: f64): Matrix4 {
    return cg_mat4_new_scaling(s).mul(m);
}

/// Prepend uniform scaling to `m`: `m * S` (`prepend_scaling`).
pub fn cg_mat4_prepend_scaling(m: Matrix4, s: f64): Matrix4 {
    return m.mul(cg_mat4_new_scaling(s));
}

/// Append non-uniform scaling to `m`: `S * m` (`append_nonuniform_scaling`).
pub fn cg_mat4_append_nonuniform_scaling(m: Matrix4, s: Vector3): Matrix4 {
    return cg_mat4_new_nonuniform_scaling(s).mul(m);
}

/// Prepend non-uniform scaling to `m`: `m * S` (`prepend_nonuniform_scaling`).
pub fn cg_mat4_prepend_nonuniform_scaling(m: Matrix4, s: Vector3): Matrix4 {
    return m.mul(cg_mat4_new_nonuniform_scaling(s));
}

/// Transform a 3D point `(x, y, z, 1)` by a 4x4 affine matrix (`transform_point`).
pub fn cg_mat4_transform_point(m: Matrix4, pt: Vector3): Vector3 {
    let r = m.mul_vec(Vector4.new(pt.x, pt.y, pt.z, 1.0));
    if (na_abs(r.w) > NA_EPSILON && r.w != 1.0) {
        return Vector3.new(r.x / r.w, r.y / r.w, r.z / r.w);
    }
    return Vector3.new(r.x, r.y, r.z);
}

/// Transform a 3D direction vector `(x, y, z, 0)` by a 4x4 matrix (`transform_vector`).
pub fn cg_mat4_transform_vector(m: Matrix4, v: Vector3): Vector3 {
    let r = m.mul_vec(Vector4.new(v.x, v.y, v.z, 0.0));
    return Vector3.new(r.x, r.y, r.z);
}

/// Project a 3D point through a projective 4x4 matrix with perspective division (`try_project_point`).
pub fn cg_mat4_try_project_point(m: Matrix4, pt: Vector3): Vector3? {
    let r = m.mul_vec(Vector4.new(pt.x, pt.y, pt.z, 1.0));
    if (na_abs(r.w) <= NA_EPSILON) {
        return null;
    }
    return Vector3.new(r.x / r.w, r.y / r.w, r.z / r.w);
}

/// Unproject a normalized device coordinate point using the inverse of `m` (`unproject_point`).
pub fn cg_mat4_unproject_point(m: Matrix4, ndc: Vector3): Vector3? {
    if (inv := m.try_inverse()) {
        return cg_mat4_try_project_point(inv, ndc);
    }
    return null;
}
/// Construct a 2D homogeneous rotation around `pt` (`Matrix3::new_rotation_wrt_point`).
pub fn cg_mat3_new_rotation_wrt_point(angle: f64, pt: Vector2): Matrix3 {
    let t_neg = cg_mat3_new_translation(pt.neg());
    let rot = cg_mat3_new_rotation(angle);
    let t_pos = cg_mat3_new_translation(pt);
    return t_pos.mul(rot.mul(t_neg));
}

/// Append a 2D translation `T * m` to a 3x3 homogeneous matrix.
pub fn cg_mat3_append_translation(m: Matrix3, t: Vector2): Matrix3 {
    return cg_mat3_new_translation(t).mul(m);
}

/// Prepend a 2D translation `m * T` to a 3x3 homogeneous matrix.
pub fn cg_mat3_prepend_translation(m: Matrix3, t: Vector2): Matrix3 {
    return m.mul(cg_mat3_new_translation(t));
}

/// Append uniform 2D scaling `S * m` to a 3x3 homogeneous matrix.
pub fn cg_mat3_append_scaling(m: Matrix3, s: f64): Matrix3 {
    return cg_mat3_new_scaling(s).mul(m);
}

/// Prepend uniform 2D scaling `m * S` to a 3x3 homogeneous matrix.
pub fn cg_mat3_prepend_scaling(m: Matrix3, s: f64): Matrix3 {
    return m.mul(cg_mat3_new_scaling(s));
}

/// Append non-uniform 2D scaling `S * m`.
pub fn cg_mat3_append_nonuniform_scaling(m: Matrix3, s: Vector2): Matrix3 {
    return cg_mat3_new_nonuniform_scaling(s).mul(m);
}

/// Prepend non-uniform 2D scaling `m * S`.
pub fn cg_mat3_prepend_nonuniform_scaling(m: Matrix3, s: Vector2): Matrix3 {
    return m.mul(cg_mat3_new_nonuniform_scaling(s));
}

/// Transform a 2D point `(x, y, 1)` by a 3x3 homogeneous matrix.
pub fn cg_mat3_transform_point(m: Matrix3, pt: Vector2): Vector2 {
    let r = m.mul_vec(Vector3.new(pt.x, pt.y, 1.0));
    if (na_abs(r.z) > NA_EPSILON && r.z != 1.0) {
        return Vector2.new(r.x / r.z, r.y / r.z);
    }
    return Vector2.new(r.x, r.y);
}

/// Transform a 2D vector `(x, y, 0)` by a 3x3 homogeneous matrix.
pub fn cg_mat3_transform_vector(m: Matrix3, v: Vector2): Vector2 {
    let r = m.mul_vec(Vector3.new(v.x, v.y, 0.0));
    return Vector2.new(r.x, r.y);
}

/// Construct a 2D shear matrix along X and Y axes.
pub fn cg_mat3_new_shear(sh_x: f64, sh_y: f64): Matrix3 {
    return Matrix3.new(
        1.0, sh_x, 0.0,
        sh_y, 1.0, 0.0,
        0.0, 0.0, 1.0,
    );
}

/// Compute the 3x3 normal transformation matrix `(M_3x3^-1)^T` for lighting normals.
pub fn cg_mat4_normal_matrix(m: Matrix4): Matrix3? {
    let m3 = m.fixed_view_3x3();
    if (inv := m3.try_inverse()) {
        return inv.transpose();
    }
    return null;
}

/// Construct a 4x4 reversed-Z infinite perspective projection matrix (Vulkan / WebGPU `[0, 1]`).
pub fn cg_mat4_new_perspective_reversed_z(aspect: f64, fovy: f64, znear: f64): Matrix4 {
    let tan_half = na_tan(fovy * 0.5);
    let f = if (na_abs(tan_half) <= NA_EPSILON) { 1.0 } else { 1.0 / tan_half };
    return Matrix4.new(
        f / aspect, 0.0, 0.0, 0.0,
        0.0, f, 0.0, 0.0,
        0.0, 0.0, 0.0, znear,
        0.0, 0.0, -1.0, 0.0,
    );
}

/// Construct a 4x4 perspective matrix with depth range `[0, 1]` (WebGPU / DirectX / Metal).
pub fn cg_mat4_new_perspective_zo(aspect: f64, fovy: f64, znear: f64, zfar: f64): Matrix4 {
    let tan_half = na_tan(fovy * 0.5);
    let f = if (na_abs(tan_half) <= NA_EPSILON) { 1.0 } else { 1.0 / tan_half };
    let inv_depth = 1.0 / (znear - zfar);
    return Matrix4.new(
        f / aspect, 0.0, 0.0, 0.0,
        0.0, f, 0.0, 0.0,
        0.0, 0.0, zfar * inv_depth, zfar * znear * inv_depth,
        0.0, 0.0, -1.0, 0.0,
    );
}

/// Construct a 4x4 orthographic matrix with depth range `[0, 1]` (WebGPU / DirectX / Metal).
pub fn cg_mat4_new_orthographic_zo(
    left: f64,
    right: f64,
    bottom: f64,
    top: f64,
    znear: f64,
    zfar: f64,
): Matrix4 {
    let rml = right - left;
    let tmb = top - bottom;
    let fmn = zfar - znear;
    return Matrix4.new(
        2.0 / rml, 0.0, 0.0, -(right + left) / rml,
        0.0, 2.0 / tmb, 0.0, -(top + bottom) / tmb,
        0.0, 0.0, -1.0 / fmn, -znear / fmn,
        0.0, 0.0, 0.0, 1.0,
    );
}

/// Construct a 4x4 viewport transform mapping NDC `[-1, 1]^2` to pixel coordinates.
pub fn cg_mat4_viewport(x: f64, y: f64, width: f64, height: f64): Matrix4 {
    let hw = width * 0.5;
    let hh = height * 0.5;
    return Matrix4.new(
        hw, 0.0, 0.0, x + hw,
        0.0, hh, 0.0, y + hh,
        0.0, 0.0, 0.5, 0.5,
        0.0, 0.0, 0.0, 1.0,
    );
}

/// Extract translation vector from column 3 of a 4x4 affine matrix.
pub fn cg_mat4_extract_translation(m: Matrix4): Vector3 {
    return Vector3.new(m.get(0, 3), m.get(1, 3), m.get(2, 3));
}

/// Extract per-axis scale magnitudes from columns 0..3 of a 4x4 affine matrix.
pub fn cg_mat4_extract_scale(m: Matrix4): Vector3 {
    let sx = Vector3.new(m.get(0, 0), m.get(1, 0), m.get(2, 0)).norm();
    let sy = Vector3.new(m.get(0, 1), m.get(1, 1), m.get(2, 1)).norm();
    let sz = Vector3.new(m.get(0, 2), m.get(1, 2), m.get(2, 2)).norm();
    return Vector3.new(sx, sy, sz);
}

/// Compose a 4x4 TRS matrix `T * R * S` from translation, scaled-axis rotation, and scale.
pub fn cg_mat4_compose_trs(t: Vector3, axisangle: Vector3, s: Vector3): Matrix4 {
    let tm = cg_mat4_new_translation(t);
    let rm = cg_mat4_new_rotation(axisangle);
    let sm = cg_mat4_new_nonuniform_scaling(s);
    return tm.mul(rm.mul(sm));
}

/// Extract the 6 frustum planes `(a, b, c, d)` from a combined View-Projection matrix.
@[Copy, Clone, Debug, PartialEq]
pub struct FrustumPlanes {
    /// Left clipping plane `(a, b, c, d)`.
    pub left: Vector4;
    /// Right clipping plane.
    pub right: Vector4;
    /// Bottom clipping plane.
    pub bottom: Vector4;
    /// Top clipping plane.
    pub top: Vector4;
    /// Near clipping plane.
    pub near: Vector4;
    /// Far clipping plane.
    pub far: Vector4;

    /// Extract normalized frustum planes using Gribb-Hartmann method.
    pub static fn from_view_proj(vp: Matrix4): FrustumPlanes {
        let r0 = vp.row(0);
        let r1 = vp.row(1);
        let r2 = vp.row(2);
        let r3 = vp.row(3);
        return FrustumPlanes{
            left: FrustumPlanes.normalize_plane(r3.add(r0)),
            right: FrustumPlanes.normalize_plane(r3.sub(r0)),
            bottom: FrustumPlanes.normalize_plane(r3.add(r1)),
            top: FrustumPlanes.normalize_plane(r3.sub(r1)),
            near: FrustumPlanes.normalize_plane(r3.add(r2)),
            far: FrustumPlanes.normalize_plane(r3.sub(r2)),
        };
    }

    /// Normalize a plane `(nx, ny, nz, d)` by `||(nx, ny, nz)||`.
    pub static fn normalize_plane(p: Vector4): Vector4 {
        let n = Vector3.new(p.x, p.y, p.z).norm();
        if (n <= NA_EPSILON) {
            return p;
        }
        return p.unscale(n);
    }

    /// Returns `true` if sphere `(center, radius)` intersects or lies inside the frustum.
    pub fn intersects_sphere(center: Vector3, radius: f64): bool {
        let p = Vector4.new(center.x, center.y, center.z, 1.0);
        if (_.left.dot(p) < -radius) { return false; }
        if (_.right.dot(p) < -radius) { return false; }
        if (_.bottom.dot(p) < -radius) { return false; }
        if (_.top.dot(p) < -radius) { return false; }
        if (_.near.dot(p) < -radius) { return false; }
        if (_.far.dot(p) < -radius) { return false; }
        return true;
    }
}

/// Construct a 2D single-precision rotation matrix `[[c, -s], [s, c]]`.
pub fn cg_mat2_new_rotation_f32(angle: f32): [4]f32 {
    let c = na_cos(angle as f64) as f32;
    let s = na_sin(angle as f64) as f32;
    let out: [4]f32 = [c, s, -s, c];
    return out;
}

/// Construct a 3D perspective projection with arbitrary frustum planes `(l, r, b, t, zn, zf)`.
pub fn cg_mat4_new_frustum(l: f64, r: f64, b: f64, t: f64, zn: f64, zf: f64): Matrix4 {
    let rml = r - l;
    let tmb = t - b;
    let fmn = zf - zn;
    return Matrix4.new(
        2.0 * zn / rml, 0.0, (r + l) / rml, 0.0,
        0.0, 2.0 * zn / tmb, (t + b) / tmb, 0.0,
        0.0, 0.0, -(zf + zn) / fmn, -2.0 * zf * zn / fmn,
        0.0, 0.0, -1.0, 0.0,
    );
}

/// Construct a 3D infinite perspective projection (OpenGL `[-1, 1]` NDC).
pub fn cg_mat4_new_infinite_perspective(aspect: f64, fovy: f64, znear: f64): Matrix4 {
    let tan_half = na_tan(fovy * 0.5);
    let f = if (na_abs(tan_half) <= NA_EPSILON) { 1.0 } else { 1.0 / tan_half };
    return Matrix4.new(
        f / aspect, 0.0, 0.0, 0.0,
        0.0, f, 0.0, 0.0,
        0.0, 0.0, -1.0, -2.0 * znear,
        0.0, 0.0, -1.0, 0.0,
    );
}

/// Construct a 4x4 reflection matrix across plane `normal . x = d`.
pub fn cg_mat4_new_reflection(normal: Vector3, d: f64): Matrix4 {
    let n = normal.normalize();
    return Matrix4.new(
        1.0 - 2.0 * n.x * n.x, -2.0 * n.x * n.y, -2.0 * n.x * n.z, 2.0 * d * n.x,
        -2.0 * n.y * n.x, 1.0 - 2.0 * n.y * n.y, -2.0 * n.y * n.z, 2.0 * d * n.y,
        -2.0 * n.z * n.x, -2.0 * n.z * n.y, 1.0 - 2.0 * n.z * n.z, 2.0 * d * n.z,
        0.0, 0.0, 0.0, 1.0,
    );
}

/// Construct a 4x4 planar shadow projection matrix onto plane `plane = (a, b, c, d)` from `light`.
pub fn cg_mat4_shadow_projection(plane: Vector4, light: Vector4): Matrix4 {
    let dot_pl = plane.dot(light);
    return Matrix4.new(
        dot_pl - light.x * plane.x, -light.x * plane.y, -light.x * plane.z, -light.x * plane.w,
        -light.y * plane.x, dot_pl - light.y * plane.y, -light.y * plane.z, -light.y * plane.w,
        -light.z * plane.x, -light.z * plane.y, dot_pl - light.z * plane.z, -light.z * plane.w,
        -light.w * plane.x, -light.w * plane.y, -light.w * plane.z, dot_pl - light.w * plane.w,
    );
}

/// Construct an arcball rotation matrix mapping unit sphere point `from_dir` to `to_dir`.
pub fn cg_mat3_arcball(from_dir: Vector3, to_dir: Vector3): Matrix3 {
    let a = from_dir.normalize();
    let b = to_dir.normalize();
    let v = a.cross(b);
    let c = a.dot(b);
    let s2 = v.norm_squared();
    if (s2 <= NA_EPSILON) {
        return Matrix3.identity();
    }
    let k = Matrix3.cross_matrix(v);
    let k2 = k.mul(k);
    return Matrix3.identity().add(k).add(k2.scale((1.0 - c) / s2));
}

/// Construct an orthonormal tangent-bitangent-normal (TBN) basis matrix from unit `normal`.
pub fn cg_mat3_orthonormal_basis(normal: Vector3): Matrix3 {
    let n = normal.normalize();
    let up = if (na_abs(n.z) < 0.999) { Vector3.z_axis() } else { Vector3.x_axis() };
    let t = up.cross(n).normalize();
    let b = n.cross(t);
    return Matrix3.from_columns(t, b, n);
}

/// Construct a 4x4 billboard matrix at `pos` facing `camera_pos` with world up `up`.
pub fn cg_mat4_billboard(pos: Vector3, camera_pos: Vector3, up: Vector3): Matrix4 {
    let look = camera_pos.sub(pos).normalize();
    let right = up.cross(look).normalize();
    let true_up = look.cross(right);
    return Matrix4.new(
        right.x, true_up.x, look.x, pos.x,
        right.y, true_up.y, look.y, pos.y,
        right.z, true_up.z, look.z, pos.z,
        0.0, 0.0, 0.0, 1.0,
    );
}

/// Transform a 3D ray `(origin, dir)` by a 4x4 affine matrix.
@[Copy, Clone, Debug, PartialEq]
pub struct CgRay3 {
    /// Ray origin.
    pub origin: Vector3;
    /// Normalized ray direction.
    pub direction: Vector3;

    /// Construct a `CgRay3`.
    pub static fn new(origin: Vector3, dir: Vector3): CgRay3 {
        return CgRay3{ origin: origin, direction: dir.normalize() };
    }

    /// Evaluate point along ray at distance `t`.
    pub fn at(t: f64): Vector3 {
        return _.origin.add(_.direction.scale(t));
    }

    /// Transform this ray by a 4x4 matrix `m`.
    pub fn transform(m: Matrix4): CgRay3 {
        let o = cg_mat4_transform_point(m, _.origin);
        let d = cg_mat4_transform_vector(m, _.direction).normalize();
        return CgRay3{ origin: o, direction: d };
    }
}

/// Unproject screen pixel `(px, py)` in viewport `(vw, vh)` into a world-space picking ray.
pub fn cg_screen_to_ray(
    px: f64,
    py: f64,
    vw: f64,
    vh: f64,
    inv_view_proj: Matrix4,
): CgRay3? {
    let ndc_x = (2.0 * px) / vw - 1.0;
    let ndc_y = 1.0 - (2.0 * py) / vh;
    if (near_pt := cg_mat4_try_project_point(inv_view_proj, Vector3.new(ndc_x, ndc_y, -1.0))) {
        if (far_pt := cg_mat4_try_project_point(inv_view_proj, Vector3.new(ndc_x, ndc_y, 1.0))) {
            return CgRay3.new(near_pt, far_pt.sub(near_pt));
        }
    }
    return null;
}

/// Project a world-space 3D point into viewport pixel coordinates `(px, py, depth)`.
pub fn cg_world_to_screen(
    world_pt: Vector3,
    view_proj: Matrix4,
    vw: f64,
    vh: f64,
): Vector3? {
    if (ndc := cg_mat4_try_project_point(view_proj, world_pt)) {
        let px = (ndc.x + 1.0) * 0.5 * vw;
        let py = (1.0 - ndc.y) * 0.5 * vh;
        let depth = (ndc.z + 1.0) * 0.5;
        return Vector3.new(px, py, depth);
    }
    return null;
}

/// Construct a 4x4 rotation matrix around X axis by `angle` radians.
pub fn cg_mat4_rotation_x(angle: f64): Matrix4 {
    let c = na_cos(angle);
    let s = na_sin(angle);
    return Matrix4.new(
        1.0, 0.0, 0.0, 0.0,
        0.0, c, -s, 0.0,
        0.0, s, c, 0.0,
        0.0, 0.0, 0.0, 1.0,
    );
}

/// Construct a 4x4 rotation matrix around Y axis by `angle` radians.
pub fn cg_mat4_rotation_y(angle: f64): Matrix4 {
    let c = na_cos(angle);
    let s = na_sin(angle);
    return Matrix4.new(
        c, 0.0, s, 0.0,
        0.0, 1.0, 0.0, 0.0,
        -s, 0.0, c, 0.0,
        0.0, 0.0, 0.0, 1.0,
    );
}

/// Construct a 4x4 rotation matrix around Z axis by `angle` radians.
pub fn cg_mat4_rotation_z(angle: f64): Matrix4 {
    let c = na_cos(angle);
    let s = na_sin(angle);
    return Matrix4.new(
        c, -s, 0.0, 0.0,
        s, c, 0.0, 0.0,
        0.0, 0.0, 1.0, 0.0,
        0.0, 0.0, 0.0, 1.0,
    );
}

/// Construct a 3x3 rotation matrix around X axis by `angle` radians.
pub fn cg_mat3_rotation_x(angle: f64): Matrix3 {
    let c = na_cos(angle);
    let s = na_sin(angle);
    return Matrix3.new(1.0, 0.0, 0.0, 0.0, c, -s, 0.0, s, c);
}

/// Construct a 3x3 rotation matrix around Y axis by `angle` radians.
pub fn cg_mat3_rotation_y(angle: f64): Matrix3 {
    let c = na_cos(angle);
    let s = na_sin(angle);
    return Matrix3.new(c, 0.0, s, 0.0, 1.0, 0.0, -s, 0.0, c);
}

/// Construct a 3x3 rotation matrix around Z axis by `angle` radians.
pub fn cg_mat3_rotation_z(angle: f64): Matrix3 {
    let c = na_cos(angle);
    let s = na_sin(angle);
    return Matrix3.new(c, -s, 0.0, s, c, 0.0, 0.0, 0.0, 1.0);
}

/// Construct a 4x4 `Matrix4` scale-rotate-translate (SRT) model matrix from `pos`, Euler `(r,p,y)`, and `scale`.
pub fn cg_mat4_model_matrix(pos: Vector3, roll: f64, pitch: f64, yaw: f64, sc: Vector3): Matrix4 {
    let t = cg_mat4_new_translation(pos);
    let r = cg_mat4_from_euler_angles(roll, pitch, yaw);
    let s = cg_mat4_new_nonuniform_scaling(sc);
    return t.mul(r.mul(s));
}

/// Construct a 3x3 2D model matrix `T * R * S` from `pos`, `angle`, and `scale`.
pub fn cg_mat3_model_matrix_2d(pos: Vector2, angle: f64, sc: Vector2): Matrix3 {
    let t = cg_mat3_new_translation(pos);
    let r = cg_mat3_new_rotation(angle);
    let s = cg_mat3_new_nonuniform_scaling(sc);
    return t.mul(r.mul(s));
}

/// Construct a 4x4 look-at view matrix from spherical orbit coordinates `(target, radius, yaw, pitch)`.
pub fn cg_mat4_orbit_camera(target: Vector3, radius: f64, yaw: f64, pitch: f64): Matrix4 {
    let cp = na_cos(pitch);
    let eye = Vector3.new(
        target.x + radius * cp * na_sin(yaw),
        target.y + radius * na_sin(pitch),
        target.z + radius * cp * na_cos(yaw),
    );
    return cg_mat4_look_at_rh(eye, target, Vector3.y_axis());
}

/// Construct a 4x4 shear matrix in 3D (`xy, xz, yx, yz, zx, zy`).
pub fn cg_mat4_new_shear(xy: f64, xz: f64, yx: f64, yz: f64, zx: f64, zy: f64): Matrix4 {
    return Matrix4.new(
        1.0, xy, xz, 0.0,
        yx, 1.0, yz, 0.0,
        zx, zy, 1.0, 0.0,
        0.0, 0.0, 0.0, 1.0,
    );
}

/// Compute screen-space bounding rectangle `[min_x, min_y, max_x, max_y]` of a 3D AABB projected by `vp`.
pub fn cg_project_aabb_bounds(mins: Vector3, maxs: Vector3, vp: Matrix4, vw: f64, vh: f64): Vector4 {
    let corners: [8]Vector3 = [
        Vector3.new(mins.x, mins.y, mins.z), Vector3.new(maxs.x, mins.y, mins.z),
        Vector3.new(mins.x, maxs.y, mins.z), Vector3.new(maxs.x, maxs.y, mins.z),
        Vector3.new(mins.x, mins.y, maxs.z), Vector3.new(maxs.x, mins.y, maxs.z),
        Vector3.new(mins.x, maxs.y, maxs.z), Vector3.new(maxs.x, maxs.y, maxs.z),
    ];
    let min_x: f64 = vw;
    let min_y: f64 = vh;
    let max_x: f64 = 0.0;
    let max_y: f64 = 0.0;
    let idx: usize = 0;
    while (idx < 8) {
        if (sc := cg_world_to_screen(corners[idx], vp, vw, vh)) {
            if (sc.x < min_x) { min_x = sc.x; }
            if (sc.y < min_y) { min_y = sc.y; }
            if (sc.x > max_x) { max_x = sc.x; }
            if (sc.y > max_y) { max_y = sc.y; }
        }
        idx = idx + 1;
    }
    return Vector4.new(min_x, min_y, max_x, max_y);
}

/// Construct a 4x4 single-precision translation matrix (`[16]f32`).
pub fn cg_mat4f32_translation(tx: f32, ty: f32, tz: f32): [16]f32 {
    let out: [16]f32 = [
        1.0 as f32, 0.0 as f32, 0.0 as f32, 0.0 as f32,
        0.0 as f32, 1.0 as f32, 0.0 as f32, 0.0 as f32,
        0.0 as f32, 0.0 as f32, 1.0 as f32, 0.0 as f32,
        tx, ty, tz, 1.0 as f32,
    ];
    return out;
}

/// Construct a 4x4 single-precision scaling matrix (`[16]f32`).
pub fn cg_mat4f32_scaling(sx: f32, sy: f32, sz: f32): [16]f32 {
    let out: [16]f32 = [
        sx, 0.0 as f32, 0.0 as f32, 0.0 as f32,
        0.0 as f32, sy, 0.0 as f32, 0.0 as f32,
        0.0 as f32, 0.0 as f32, sz, 0.0 as f32,
        0.0 as f32, 0.0 as f32, 0.0 as f32, 1.0 as f32,
    ];
    return out;
}

/// Construct a 4x4 single-precision perspective matrix (`[16]f32`).
pub fn cg_mat4f32_perspective(aspect: f32, fovy: f32, zn: f32, zf: f32): [16]f32 {
    let m = cg_mat4_new_perspective(aspect as f64, fovy as f64, zn as f64, zf as f64);
    let out: [16]f32 = [
        m.data[0] as f32, m.data[1] as f32, m.data[2] as f32, m.data[3] as f32,
        m.data[4] as f32, m.data[5] as f32, m.data[6] as f32, m.data[7] as f32,
        m.data[8] as f32, m.data[9] as f32, m.data[10] as f32, m.data[11] as f32,
        m.data[12] as f32, m.data[13] as f32, m.data[14] as f32, m.data[15] as f32,
    ];
    return out;
}

/// Construct a 4x4 single-precision orthographic matrix (`[16]f32`).
pub fn cg_mat4f32_orthographic(l: f32, r: f32, b: f32, t: f32, zn: f32, zf: f32): [16]f32 {
    let m = cg_mat4_new_orthographic(l as f64, r as f64, b as f64, t as f64, zn as f64, zf as f64);
    let out: [16]f32 = [
        m.data[0] as f32, m.data[1] as f32, m.data[2] as f32, m.data[3] as f32,
        m.data[4] as f32, m.data[5] as f32, m.data[6] as f32, m.data[7] as f32,
        m.data[8] as f32, m.data[9] as f32, m.data[10] as f32, m.data[11] as f32,
        m.data[12] as f32, m.data[13] as f32, m.data[14] as f32, m.data[15] as f32,
    ];
    return out;
}

/// Construct a 4x4 single-precision right-handed look-at matrix (`[16]f32`).
pub fn cg_mat4f32_look_at_rh(eye: Vector3, target: Vector3, up: Vector3): [16]f32 {
    let m = cg_mat4_look_at_rh(eye, target, up);
    let out: [16]f32 = [
        m.data[0] as f32, m.data[1] as f32, m.data[2] as f32, m.data[3] as f32,
        m.data[4] as f32, m.data[5] as f32, m.data[6] as f32, m.data[7] as f32,
        m.data[8] as f32, m.data[9] as f32, m.data[10] as f32, m.data[11] as f32,
        m.data[12] as f32, m.data[13] as f32, m.data[14] as f32, m.data[15] as f32,
    ];
    return out;
}

/// Compute a 3D bounding sphere `(center, radius)` from a slice of `Vector3` points (Ritter's pass).
@[Copy, Clone, Debug, PartialEq]
pub struct BoundingSphere3 {
    /// Sphere center.
    pub center: Vector3;
    /// Sphere radius.
    pub radius: f64;

    /// Build a tight bounding sphere enclosing `pts`.
    pub static fn from_points(pts: []Vector3): BoundingSphere3 {
        if (pts.len == 0) {
            return BoundingSphere3{ center: Vector3.zeros(), radius: 0.0 };
        }
        let c = Vector3.zeros();
        let idx: usize = 0;
        while (idx < pts.len) {
            c = c.add(pts[idx]);
            idx = idx + 1;
        }
        c = c.scale(1.0 / (pts.len as f64));
        let max_r: f64 = 0.0;
        let idx2: usize = 0;
        while (idx2 < pts.len) {
            let d = pts[idx2].sub(c).norm();
            if (d > max_r) { max_r = d; }
            idx2 = idx2 + 1;
        }
        return BoundingSphere3{ center: c, radius: max_r };
    }

    /// Test whether `pt` is inside this sphere.
    pub fn contains(pt: Vector3): bool {
        return pt.sub(_.center).norm_squared() <= _.radius * _.radius;
    }

    /// Test whether two spheres intersect.
    pub fn intersects(other: BoundingSphere3): bool {
        let r_sum = _.radius + other.radius;
        return _.center.sub(other.center).norm_squared() <= r_sum * r_sum;
    }
}

/// Static 2x2 symmetric matrix packed in upper-triangular storage (`InertiaTensor2`).
@[Copy, Clone, Debug, PartialEq]
pub struct InertiaTensor2 {
    /// Column-major symmetric 2x2 backing buffer.
    pub data: [4]f64;

    /// Zero symmetric 2x2 matrix.
    pub static fn zeros(): InertiaTensor2 {
        let d: [4]f64 = [0.0, 0.0, 0.0, 0.0];
        return InertiaTensor2{ data: d };
    }

    /// Identity symmetric 2x2 matrix.
    pub static fn identity(): InertiaTensor2 {
        let m = InertiaTensor2.zeros();
        let d: usize = 0;
        while (d < 2) {
            m.data[d + d * 2] = 1.0;
            d = d + 1;
        }
        return m;
    }

    /// Read symmetric entry `(r, c)`.
    pub fn get(r: usize, c: usize): f64 {
        if (r < 2 && c < 2) {
            return _.data[r + c * 2];
        }
        return 0.0;
    }

    /// Write symmetric entry `(r, c)` and mirror `(c, r)`.
    pub fn set_sym(*_, r: usize, c: usize, val: f64) {
        if (r < 2 && c < 2) {
            _.data[r + c * 2] = val;
            _.data[c + r * 2] = val;
        }
    }

    /// Trace of this symmetric matrix.
    pub fn trace(): f64 {
        let acc: f64 = 0.0;
        let d: usize = 0;
        while (d < 2) {
            acc = acc + _.data[d + d * 2];
            d = d + 1;
        }
        return acc;
    }

    /// Symmetric matrix addition.
    pub fn add(rhs: InertiaTensor2): InertiaTensor2 {
        let out = InertiaTensor2.zeros();
        let idx: usize = 0;
        while (idx < 4) {
            out.data[idx] = _.data[idx] + rhs.data[idx];
            idx = idx + 1;
        }
        return out;
    }

    /// Symmetric matrix subtraction.
    pub fn sub(rhs: InertiaTensor2): InertiaTensor2 {
        let out = InertiaTensor2.zeros();
        let idx: usize = 0;
        while (idx < 4) {
            out.data[idx] = _.data[idx] - rhs.data[idx];
            idx = idx + 1;
        }
        return out;
    }

    /// Scalar multiplication.
    pub fn scale(s: f64): InertiaTensor2 {
        let out = InertiaTensor2.zeros();
        let idx: usize = 0;
        while (idx < 4) {
            out.data[idx] = _.data[idx] * s;
            idx = idx + 1;
        }
        return out;
    }

    /// Multiply by `[2]f64` vector.
    pub fn mul_vec_buf(v: [2]f64): [2]f64 {
        let out: [2]f64 = [0.0, 0.0];
        let r: usize = 0;
        while (r < 2) {
            let acc: f64 = 0.0;
            let c: usize = 0;
            while (c < 2) {
                acc = acc + _.get(r, c) * v[c];
                c = c + 1;
            }
            out[r] = acc;
            r = r + 1;
        }
        return out;
    }

    /// Quadratic form `v^T * S * v`.
    pub fn quadform(v: [2]f64): f64 {
        let sv = _.mul_vec_buf(v);
        let acc: f64 = 0.0;
        let k: usize = 0;
        while (k < 2) {
            acc = acc + v[k] * sv[k];
            k = k + 1;
        }
        return acc;
    }

    /// Frobenius norm.
    pub fn norm(): f64 {
        let acc: f64 = 0.0;
        let idx: usize = 0;
        while (idx < 4) {
            acc = acc + _.data[idx] * _.data[idx];
            idx = idx + 1;
        }
        return na_sqrt(acc);
    }
}


/// Static 3x3 symmetric matrix packed in upper-triangular storage (`InertiaTensor3`).
@[Copy, Clone, Debug, PartialEq]
pub struct InertiaTensor3 {
    /// Column-major symmetric 3x3 backing buffer.
    pub data: [9]f64;

    /// Zero symmetric 3x3 matrix.
    pub static fn zeros(): InertiaTensor3 {
        let d: [9]f64 = [0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0];
        return InertiaTensor3{ data: d };
    }

    /// Identity symmetric 3x3 matrix.
    pub static fn identity(): InertiaTensor3 {
        let m = InertiaTensor3.zeros();
        let d: usize = 0;
        while (d < 3) {
            m.data[d + d * 3] = 1.0;
            d = d + 1;
        }
        return m;
    }

    /// Read symmetric entry `(r, c)`.
    pub fn get(r: usize, c: usize): f64 {
        if (r < 3 && c < 3) {
            return _.data[r + c * 3];
        }
        return 0.0;
    }

    /// Write symmetric entry `(r, c)` and mirror `(c, r)`.
    pub fn set_sym(*_, r: usize, c: usize, val: f64) {
        if (r < 3 && c < 3) {
            _.data[r + c * 3] = val;
            _.data[c + r * 3] = val;
        }
    }

    /// Trace of this symmetric matrix.
    pub fn trace(): f64 {
        let acc: f64 = 0.0;
        let d: usize = 0;
        while (d < 3) {
            acc = acc + _.data[d + d * 3];
            d = d + 1;
        }
        return acc;
    }

    /// Symmetric matrix addition.
    pub fn add(rhs: InertiaTensor3): InertiaTensor3 {
        let out = InertiaTensor3.zeros();
        let idx: usize = 0;
        while (idx < 9) {
            out.data[idx] = _.data[idx] + rhs.data[idx];
            idx = idx + 1;
        }
        return out;
    }

    /// Symmetric matrix subtraction.
    pub fn sub(rhs: InertiaTensor3): InertiaTensor3 {
        let out = InertiaTensor3.zeros();
        let idx: usize = 0;
        while (idx < 9) {
            out.data[idx] = _.data[idx] - rhs.data[idx];
            idx = idx + 1;
        }
        return out;
    }

    /// Scalar multiplication.
    pub fn scale(s: f64): InertiaTensor3 {
        let out = InertiaTensor3.zeros();
        let idx: usize = 0;
        while (idx < 9) {
            out.data[idx] = _.data[idx] * s;
            idx = idx + 1;
        }
        return out;
    }

    /// Multiply by `[3]f64` vector.
    pub fn mul_vec_buf(v: [3]f64): [3]f64 {
        let out: [3]f64 = [0.0, 0.0, 0.0];
        let r: usize = 0;
        while (r < 3) {
            let acc: f64 = 0.0;
            let c: usize = 0;
            while (c < 3) {
                acc = acc + _.get(r, c) * v[c];
                c = c + 1;
            }
            out[r] = acc;
            r = r + 1;
        }
        return out;
    }

    /// Quadratic form `v^T * S * v`.
    pub fn quadform(v: [3]f64): f64 {
        let sv = _.mul_vec_buf(v);
        let acc: f64 = 0.0;
        let k: usize = 0;
        while (k < 3) {
            acc = acc + v[k] * sv[k];
            k = k + 1;
        }
        return acc;
    }

    /// Frobenius norm.
    pub fn norm(): f64 {
        let acc: f64 = 0.0;
        let idx: usize = 0;
        while (idx < 9) {
            acc = acc + _.data[idx] * _.data[idx];
            idx = idx + 1;
        }
        return na_sqrt(acc);
    }
}
