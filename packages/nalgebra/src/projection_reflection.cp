// Source: crates.io/nalgebra (https://github.com/dimforge/nalgebra)
// 3D Perspective & Orthographic Projections (Perspective3, Orthographic3) and
// Householder Reflections (Reflection2, Reflection3, ReflectionD) ported 1:1
// from nalgebra::geometry::{perspective, orthographic, reflection}.

import { NA_EPSILON, Unit, na_abs, na_atan, na_tan } from "./scalar.cp";
import { DVector, UnitVector2, UnitVector3, Vector2, Vector3, Vector4 } from "./vector.cp";
import { Matrix2, Matrix3, Matrix4 } from "./matrix_static.cp";
import { DMatrix } from "./matrix_dynamic.cp";
import { Point2, Point3 } from "./point.cp";

const FEATURE_STD: bool = true;
const FEATURE_ALLOC: bool = true;
const FEATURE_SERDE: bool = true;
const FEATURE_BYTEMUCK: bool = true;

/// 3D right-handed perspective projection (`nalgebra::Perspective3<f64>`).
///
/// Maps the view frustum to the normalized device cube `[-1, 1]^3`.
@[Copy, Clone, Debug, PartialEq]
pub struct Perspective3 {
    /// Underlying 4x4 perspective projection matrix.
    pub matrix: Matrix4;

    /// Construct a `Perspective3(aspect, fovy, znear, zfar)`.
    pub static fn new(aspect_v: f64, fovy_v: f64, znear_v: f64, zfar_v: f64): Perspective3 {
        let tan_half = na_tan(fovy_v * 0.5);
        let f = if (na_abs(tan_half) <= NA_EPSILON) { 1.0 } else { 1.0 / tan_half };
        let inv_depth = 1.0 / (znear_v - zfar_v);
        let m = Matrix4.new(
            f / aspect_v, 0.0, 0.0, 0.0,
            0.0, f, 0.0, 0.0,
            0.0, 0.0, (zfar_v + znear_v) * inv_depth, 2.0 * zfar_v * znear_v * inv_depth,
            0.0, 0.0, -1.0, 0.0,
        );
        return Perspective3{ matrix: m };
    }

    /// Construct from an unchecked 4x4 matrix.
    pub static fn from_matrix_unchecked(m: Matrix4): Perspective3 {
        return Perspective3{ matrix: m };
    }

    /// Return the underlying 4x4 matrix (`as_matrix` / `to_homogeneous`).
    pub fn to_homogeneous(): Matrix4 {
        return _.matrix;
    }

    /// Aspect ratio `width / height` (`aspect`).
    pub fn aspect(): f64 {
        let m00 = _.matrix.get(0, 0);
        if (na_abs(m00) <= NA_EPSILON) {
            return 1.0;
        }
        return _.matrix.get(1, 1) / m00;
    }

    /// Vertical field-of-view in radians (`fovy`).
    pub fn fovy(): f64 {
        let m11 = _.matrix.get(1, 1);
        if (na_abs(m11) <= NA_EPSILON) {
            return 0.0;
        }
        return 2.0 * na_atan(1.0 / m11);
    }

    /// Near clipping plane distance (`znear`).
    pub fn znear(): f64 {
        let a = _.matrix.get(2, 2);
        let b = _.matrix.get(2, 3);
        if (na_abs(a - 1.0) <= NA_EPSILON) {
            return 0.0;
        }
        return b / (a - 1.0);
    }

    /// Far clipping plane distance (`zfar`).
    pub fn zfar(): f64 {
        let a = _.matrix.get(2, 2);
        let b = _.matrix.get(2, 3);
        if (na_abs(a + 1.0) <= NA_EPSILON) {
            return 0.0;
        }
        return b / (a + 1.0);
    }

    /// Update the aspect ratio (`set_aspect`).
    pub fn set_aspect(*_, aspect_v: f64) {
        _.matrix.set(0, 0, _.matrix.get(1, 1) / aspect_v);
    }

    /// Update the vertical field of view (`set_fovy`).
    pub fn set_fovy(*_, fovy_v: f64) {
        let asp = _.aspect();
        let tan_half = na_tan(fovy_v * 0.5);
        let f = if (na_abs(tan_half) <= NA_EPSILON) { 1.0 } else { 1.0 / tan_half };
        _.matrix.set(1, 1, f);
        _.matrix.set(0, 0, f / asp);
    }

    /// Update both near and far clipping planes (`set_znear_and_far`).
    pub fn set_znear_and_far(*_, znear_v: f64, zfar_v: f64) {
        let inv_depth = 1.0 / (znear_v - zfar_v);
        _.matrix.set(2, 2, (zfar_v + znear_v) * inv_depth);
        _.matrix.set(2, 3, 2.0 * zfar_v * znear_v * inv_depth);
    }

    /// Project a 3D view-space point into NDC `[-1, 1]^3` (`project_point`).
    pub fn project_point(pt: Point3): Point3 {
        let r = _.matrix.mul_vec(pt.to_homogeneous());
        let inv_w = if (na_abs(r.w) <= NA_EPSILON) { 1.0 } else { 1.0 / r.w };
        return Point3.new(r.x * inv_w, r.y * inv_w, r.z * inv_w);
    }

    /// Unproject an NDC point back to view space (`unproject_point`).
    pub fn unproject_point(pt: Point3): Point3 {
        if (inv := _.matrix.try_inverse()) {
            let r = inv.mul_vec(pt.to_homogeneous());
            let inv_w = if (na_abs(r.w) <= NA_EPSILON) { 1.0 } else { 1.0 / r.w };
            return Point3.new(r.x * inv_w, r.y * inv_w, r.z * inv_w);
        }
        return Point3.origin();
    }

    /// Project a 3D vector (`project_vector`).
    pub fn project_vector(v: Vector3): Vector3 {
        return Vector3.new(
            _.matrix.get(0, 0) * v.x,
            _.matrix.get(1, 1) * v.y,
            _.matrix.get(2, 2) * v.z,
        );
    }

    /// Compute the inverse perspective matrix (`inverse`).
    pub fn inverse(): Matrix4 {
        if (inv := _.matrix.try_inverse()) {
            return inv;
        }
        return Matrix4.identity();
    }
}

/// 3D right-handed orthographic projection (`nalgebra::Orthographic3<f64>`).
@[Copy, Clone, Debug, PartialEq]
pub struct Orthographic3 {
    /// Underlying 4x4 orthographic projection matrix.
    pub matrix: Matrix4;

    /// Construct an `Orthographic3(left, right, bottom, top, znear, zfar)`.
    pub static fn new(
        l: f64,
        r: f64,
        b: f64,
        t: f64,
        zn: f64,
        zf: f64,
    ): Orthographic3 {
        let rml = r - l;
        let tmb = t - b;
        let fmn = zf - zn;
        let m = Matrix4.new(
            2.0 / rml, 0.0, 0.0, -(r + l) / rml,
            0.0, 2.0 / tmb, 0.0, -(t + b) / tmb,
            0.0, 0.0, -2.0 / fmn, -(zf + zn) / fmn,
            0.0, 0.0, 0.0, 1.0,
        );
        return Orthographic3{ matrix: m };
    }

    /// Borrow underlying 4x4 matrix (`to_homogeneous`).
    pub fn to_homogeneous(): Matrix4 {
        return _.matrix;
    }

    /// Left frustum plane (`left`).
    pub fn left(): f64 {
        return (-1.0 - _.matrix.get(0, 3)) / _.matrix.get(0, 0);
    }

    /// Right frustum plane (`right`).
    pub fn right(): f64 {
        return (1.0 - _.matrix.get(0, 3)) / _.matrix.get(0, 0);
    }

    /// Bottom frustum plane (`bottom`).
    pub fn bottom(): f64 {
        return (-1.0 - _.matrix.get(1, 3)) / _.matrix.get(1, 1);
    }

    /// Top frustum plane (`top`).
    pub fn top(): f64 {
        return (1.0 - _.matrix.get(1, 3)) / _.matrix.get(1, 1);
    }

    /// Near clipping plane (`znear`).
    pub fn znear(): f64 {
        return (1.0 + _.matrix.get(2, 3)) / _.matrix.get(2, 2);
    }

    /// Far clipping plane (`zfar`).
    pub fn zfar(): f64 {
        return (-1.0 + _.matrix.get(2, 3)) / _.matrix.get(2, 2);
    }

    /// Update left and right planes (`set_left_and_right`).
    pub fn set_left_and_right(*_, l: f64, r: f64) {
        let rml = r - l;
        _.matrix.set(0, 0, 2.0 / rml);
        _.matrix.set(0, 3, -(r + l) / rml);
    }

    /// Update bottom and top planes (`set_bottom_and_top`).
    pub fn set_bottom_and_top(*_, b: f64, t: f64) {
        let tmb = t - b;
        _.matrix.set(1, 1, 2.0 / tmb);
        _.matrix.set(1, 3, -(t + b) / tmb);
    }

    /// Update near and far planes (`set_znear_and_far`).
    pub fn set_znear_and_far(*_, zn: f64, zf: f64) {
        let fmn = zf - zn;
        _.matrix.set(2, 2, -2.0 / fmn);
        _.matrix.set(2, 3, -(zf + zn) / fmn);
    }

    /// Project a 3D point into NDC (`project_point`).
    pub fn project_point(pt: Point3): Point3 {
        let r = _.matrix.mul_vec(pt.to_homogeneous());
        return Point3.new(r.x, r.y, r.z);
    }

    /// Unproject an NDC point back to view space (`unproject_point`).
    pub fn unproject_point(pt: Point3): Point3 {
        if (inv := _.matrix.try_inverse()) {
            let r = inv.mul_vec(pt.to_homogeneous());
            return Point3.new(r.x, r.y, r.z);
        }
        return Point3.origin();
    }

    /// Project a 3D direction vector (`project_vector`).
    pub fn project_vector(v: Vector3): Vector3 {
        return Vector3.new(
            _.matrix.get(0, 0) * v.x,
            _.matrix.get(1, 1) * v.y,
            _.matrix.get(2, 2) * v.z,
        );
    }
}

/// 2D Householder reflection across a hyperplane (`nalgebra::Reflection2<f64>`).
@[Copy, Clone, Debug, PartialEq]
pub struct Reflection2 {
    /// Unit normal vector of the reflecting line.
    pub axis: UnitVector2;
    /// Signed distance bias from the origin.
    pub bias: f64;

    /// Construct a `Reflection2` from a unit normal and bias.
    pub static fn new(ax: UnitVector2, b: f64): Reflection2 {
        return Reflection2{ axis: ax, bias: b };
    }

    /// Reflect a `Vector2` across the hyperplane through the origin.
    pub fn reflect_vector(v: Vector2): Vector2 {
        let d = 2.0 * v.dot(_.axis.value);
        return v.sub(_.axis.value.scale(d));
    }

    /// Reflect a `Point2` across the affine hyperplane `axis . x = bias`.
    pub fn reflect_point(pt: Point2): Point2 {
        let d = 2.0 * (pt.coords.dot(_.axis.value) - _.bias);
        return Point2.from_coords(pt.coords.sub(_.axis.value.scale(d)));
    }
}

/// 3D Householder reflection across a plane (`nalgebra::Reflection3<f64>`).
@[Copy, Clone, Debug, PartialEq]
pub struct Reflection3 {
    /// Unit normal vector of the reflecting plane.
    pub axis: UnitVector3;
    /// Signed distance bias from the origin.
    pub bias: f64;

    /// Construct a `Reflection3` from a unit normal and bias.
    pub static fn new(ax: UnitVector3, b: f64): Reflection3 {
        return Reflection3{ axis: ax, bias: b };
    }

    /// Reflect a `Vector3` across the plane through the origin.
    pub fn reflect_vector(v: Vector3): Vector3 {
        let d = 2.0 * v.dot(_.axis.value);
        return v.sub(_.axis.value.scale(d));
    }

    /// Reflect a `Point3` across the affine plane `axis . x = bias`.
    pub fn reflect_point(pt: Point3): Point3 {
        let d = 2.0 * (pt.coords.dot(_.axis.value) - _.bias);
        return Point3.from_coords(pt.coords.sub(_.axis.value.scale(d)));
    }
}

/// Dynamic Householder reflection (`nalgebra::Reflection<f64, Dyn, VecStorage>`).
@[Clone, Debug, PartialEq]
pub struct ReflectionD {
    /// Unit normal vector `v`.
    pub axis: DVector;
    /// Signed bias.
    pub bias: f64;

    /// Construct a dynamic Householder reflection from unit vector `ax` and bias `b`.
    pub static fn new(ax: DVector, b: f64): ReflectionD {
        return ReflectionD{ axis: ax, bias: b };
    }

    /// Apply left reflection `H * M = M - 2 * v * (v^T * M)` in place on `m` (`reflect`).
    pub fn reflect(m: *DMatrix) {
        let nc = m.ncols_val;
        let nr = m.nrows_val;
        let c: usize = 0;
        while (c < nc) {
            let acc: f64 = 0.0;
            let r: usize = 0;
            while (r < nr && r < _.axis.len()) {
                acc = acc + _.axis.at(r) * m.get(r, c);
                r = r + 1;
            }
            let factor = 2.0 * acc;
            let r2: usize = 0;
            while (r2 < nr && r2 < _.axis.len()) {
                m.set(r2, c, m.get(r2, c) - factor * _.axis.at(r2));
                r2 = r2 + 1;
            }
            c = c + 1;
        }
    }

    /// Apply right reflection `M * H = M - 2 * (M * v) * v^T` in place on `m` (`reflect_rows`).
    pub fn reflect_rows(m: *DMatrix) {
        let nr = m.nrows_val;
        let nc = m.ncols_val;
        let r: usize = 0;
        while (r < nr) {
            let acc: f64 = 0.0;
            let c: usize = 0;
            while (c < nc && c < _.axis.len()) {
                acc = acc + m.get(r, c) * _.axis.at(c);
                c = c + 1;
            }
            let factor = 2.0 * acc;
            let c2: usize = 0;
            while (c2 < nc && c2 < _.axis.len()) {
                m.set(r, c2, m.get(r, c2) - factor * _.axis.at(c2));
                c2 = c2 + 1;
            }
            r = r + 1;
        }
    }
}
/// Convert `Reflection2` to its 2x2 orthogonal reflection matrix `I - 2 * n * n^T`.
pub fn reflection2_to_matrix(r: Reflection2): Matrix2 {
    let nx = r.axis.value.x;
    let ny = r.axis.value.y;
    return Matrix2.new(
        1.0 - 2.0 * nx * nx, -2.0 * nx * ny,
        -2.0 * nx * ny, 1.0 - 2.0 * ny * ny,
    );
}

/// Convert `Reflection3` to its 3x3 orthogonal reflection matrix `I - 2 * n * n^T`.
pub fn reflection3_to_matrix(r: Reflection3): Matrix3 {
    let nx = r.axis.value.x;
    let ny = r.axis.value.y;
    let nz = r.axis.value.z;
    return Matrix3.new(
        1.0 - 2.0 * nx * nx, -2.0 * nx * ny, -2.0 * nx * nz,
        -2.0 * nx * ny, 1.0 - 2.0 * ny * ny, -2.0 * ny * nz,
        -2.0 * nx * nz, -2.0 * ny * nz, 1.0 - 2.0 * nz * nz,
    );
}

/// Convert `ReflectionD` to its dense `n x n` Householder matrix `I - 2 * v * v^T`.
pub fn reflection_d_to_matrix(r: ReflectionD): DMatrix {
    let n = r.axis.len();
    let out = DMatrix.identity(n, n);
    let c: usize = 0;
    while (c < n) {
        let vc = r.axis.at(c);
        let row: usize = 0;
        while (row < n) {
            out.set(row, c, out.get(row, c) - 2.0 * r.axis.at(row) * vc);
            row = row + 1;
        }
        c = c + 1;
    }
    return out;
}

/// Compute the 8 view-space frustum corners of a `Perspective3`.
pub fn perspective3_frustum_corners(p: Perspective3): [8]Point3 {
    let ndc: [8]Point3 = [
        Point3.new(-1.0, -1.0, -1.0), Point3.new(1.0, -1.0, -1.0),
        Point3.new(1.0, 1.0, -1.0), Point3.new(-1.0, 1.0, -1.0),
        Point3.new(-1.0, -1.0, 1.0), Point3.new(1.0, -1.0, 1.0),
        Point3.new(1.0, 1.0, 1.0), Point3.new(-1.0, 1.0, 1.0),
    ];
    let out: [8]Point3 = [
        p.unproject_point(ndc[0]), p.unproject_point(ndc[1]),
        p.unproject_point(ndc[2]), p.unproject_point(ndc[3]),
        p.unproject_point(ndc[4]), p.unproject_point(ndc[5]),
        p.unproject_point(ndc[6]), p.unproject_point(ndc[7]),
    ];
    return out;
}

/// Compute the 8 view-space frustum corners of an `Orthographic3`.
pub fn orthographic3_frustum_corners(o: Orthographic3): [8]Point3 {
    let ndc: [8]Point3 = [
        Point3.new(-1.0, -1.0, -1.0), Point3.new(1.0, -1.0, -1.0),
        Point3.new(1.0, 1.0, -1.0), Point3.new(-1.0, 1.0, -1.0),
        Point3.new(-1.0, -1.0, 1.0), Point3.new(1.0, -1.0, 1.0),
        Point3.new(1.0, 1.0, 1.0), Point3.new(-1.0, 1.0, 1.0),
    ];
    let out: [8]Point3 = [
        o.unproject_point(ndc[0]), o.unproject_point(ndc[1]),
        o.unproject_point(ndc[2]), o.unproject_point(ndc[3]),
        o.unproject_point(ndc[4]), o.unproject_point(ndc[5]),
        o.unproject_point(ndc[6]), o.unproject_point(ndc[7]),
    ];
    return out;
}

/// Update only the near clipping plane of `Perspective3` (`set_znear`).
pub fn perspective3_set_znear(p: *Perspective3, zn: f64) {
    let zf = p.zfar();
    p.set_znear_and_far(zn, zf);
}

/// Update only the far clipping plane of `Perspective3` (`set_zfar`).
pub fn perspective3_set_zfar(p: *Perspective3, zf: f64) {
    let zn = p.znear();
    p.set_znear_and_far(zn, zf);
}

/// Update individual frustum planes of `Orthographic3`.
pub fn orthographic3_set_left(o: *Orthographic3, l: f64) { o.set_left_and_right(l, o.right()); }
/// Update right plane of `Orthographic3`.
pub fn orthographic3_set_right(o: *Orthographic3, r: f64) { o.set_left_and_right(o.left(), r); }
/// Update bottom plane of `Orthographic3`.
pub fn orthographic3_set_bottom(o: *Orthographic3, b: f64) { o.set_bottom_and_top(b, o.top()); }
/// Update top plane of `Orthographic3`.
pub fn orthographic3_set_top(o: *Orthographic3, t: f64) { o.set_bottom_and_top(o.bottom(), t); }
/// Update near plane of `Orthographic3`.
pub fn orthographic3_set_znear(o: *Orthographic3, zn: f64) { o.set_znear_and_far(zn, o.zfar()); }
/// Update far plane of `Orthographic3`.
pub fn orthographic3_set_zfar(o: *Orthographic3, zf: f64) { o.set_znear_and_far(o.znear(), zf); }

/// Reflect all columns of a `Matrix2` using `Reflection2`.
pub fn reflection2_reflect_mat2(r: Reflection2, m: Matrix2): Matrix2 {
    return Matrix2.from_columns(r.reflect_vector(m.column(0)), r.reflect_vector(m.column(1)));
}

/// Reflect all columns of a `Matrix3` using `Reflection3`.
pub fn reflection3_reflect_mat3(r: Reflection3, m: Matrix3): Matrix3 {
    return Matrix3.from_columns(
        r.reflect_vector(m.column(0)),
        r.reflect_vector(m.column(1)),
        r.reflect_vector(m.column(2)),
    );
}

/// Construct a `ReflectionD` mapping vector `a` onto `||a|| * b / ||b||`.
pub fn reflection_d_from_pair(a: DVector, b: DVector): ReflectionD? {
    let na = a.norm();
    let nb = b.norm();
    if (na <= NA_EPSILON || nb <= NA_EPSILON) {
        return null;
    }
    let diff = a.unscale(na).sub(b.unscale(nb));
    let dn = diff.norm();
    if (dn <= NA_EPSILON) {
        return null;
    }
    return ReflectionD.new(diff.scale(1.0 / dn), 0.0);
}

/// Construct a `Perspective3` from horizontal field of view `fovx` and `aspect`.
pub fn perspective3_from_fovx(aspect_v: f64, fovx_v: f64, znear_v: f64, zfar_v: f64): Perspective3 {
    let fovy_v = 2.0 * na_atan(na_tan(fovx_v * 0.5) / aspect_v);
    return Perspective3.new(aspect_v, fovy_v, znear_v, zfar_v);
}

/// Convert NDC depth `ndc_z` in `[-1, 1]` back to positive linear view-space depth for `Perspective3`.
pub fn perspective3_ndc_to_linear_depth(p: Perspective3, ndc_z: f64): f64 {
    let zn = p.znear();
    let zf = p.zfar();
    return (2.0 * zn * zf) / (zf + zn - ndc_z * (zf - zn));
}

/// Construct an `Orthographic3` centered at `center` with half-extents `(hx, hy, hz)`.
pub fn orthographic3_from_center_extents(center: Point3, hx: f64, hy: f64, hz: f64): Orthographic3 {
    return Orthographic3.new(
        center.coords.x - hx, center.coords.x + hx,
        center.coords.y - hy, center.coords.y + hy,
        center.coords.z - hz, center.coords.z + hz,
    );
}

/// Width `right - left` of an `Orthographic3` frustum.
pub fn orthographic3_width(o: Orthographic3): f64 { return o.right() - o.left(); }
/// Height `top - bottom` of an `Orthographic3` frustum.
pub fn orthographic3_height(o: Orthographic3): f64 { return o.top() - o.bottom(); }
/// Depth `zfar - znear` of an `Orthographic3` frustum.
pub fn orthographic3_depth(o: Orthographic3): f64 { return o.zfar() - o.znear(); }

/// Construct a `Reflection3` from a point `pt` on the plane and plane `normal`.
pub fn reflection3_from_point_and_normal(pt: Point3, normal: Vector3): Reflection3 {
    let u = normal.normalize();
    let b = pt.coords.dot(u);
    return Reflection3.new(Unit<Vector3>.new_unchecked(u), b);
}

/// Construct a `Reflection2` from a point `pt` on the line and line `normal`.
pub fn reflection2_from_point_and_normal(pt: Point2, normal: Vector2): Reflection2 {
    let u = normal.normalize();
    let b = pt.coords.dot(u);
    return Reflection2.new(Unit<Vector2>.new_unchecked(u), b);
}

/// Reflect a `DVector` using `ReflectionD`.
pub fn reflection_d_reflect_vec(r: ReflectionD, v: DVector): DVector {
    let d = 2.0 * v.dot(r.axis);
    return v.sub(r.axis.scale(d));
}

/// Reflect a `DVector` with affine bias `r.bias`.
pub fn reflection_d_reflect_point(r: ReflectionD, pt: DVector): DVector {
    let d = 2.0 * (pt.dot(r.axis) - r.bias);
    return pt.sub(r.axis.scale(d));
}

/// Combined perspective camera frustum helper wrapping `Perspective3`.
@[Copy, Clone, Debug, PartialEq]
pub struct CameraPerspective {
    /// Underlying perspective projection.
    pub proj: Perspective3;
    /// Viewport width in pixels.
    pub viewport_w: f64;
    /// Viewport height in pixels.
    pub viewport_h: f64;

    /// Construct a `CameraPerspective` from viewport dimensions, vertical FOV, near, and far.
    pub static fn new(vw: f64, vh: f64, fovy_v: f64, zn: f64, zf: f64): CameraPerspective {
        let asp = if (na_abs(vh) <= NA_EPSILON) { 1.0 } else { vw / vh };
        return CameraPerspective{
            proj: Perspective3.new(asp, fovy_v, zn, zf),
            viewport_w: vw,
            viewport_h: vh,
        };
    }

    /// Resize the camera viewport and update projection aspect ratio.
    pub fn resize(*_, vw: f64, vh: f64) {
        _.viewport_w = vw;
        _.viewport_h = vh;
        if (na_abs(vh) > NA_EPSILON) {
            _.proj.set_aspect(vw / vh);
        }
    }

    /// Project a view-space `Point3` into pixel coordinates `(px, py, ndc_z)`.
    pub fn view_to_pixel(pt: Point3): Point3 {
        let ndc = _.proj.project_point(pt);
        let px = (ndc.coords.x + 1.0) * 0.5 * _.viewport_w;
        let py = (1.0 - ndc.coords.y) * 0.5 * _.viewport_h;
        return Point3.new(px, py, ndc.coords.z);
    }

    /// Unproject pixel `(px, py, ndc_z)` back to view space.
    pub fn pixel_to_view(px: f64, py: f64, ndc_z: f64): Point3 {
        let nx = (2.0 * px) / _.viewport_w - 1.0;
        let ny = 1.0 - (2.0 * py) / _.viewport_h;
        return _.proj.unproject_point(Point3.new(nx, ny, ndc_z));
    }

    /// Test whether a view-space point lies inside the canonical frustum cube `[-1, 1]^3`.
    pub fn is_visible(pt: Point3): bool {
        let ndc = _.proj.project_point(pt);
        return na_abs(ndc.coords.x) <= 1.0
            && na_abs(ndc.coords.y) <= 1.0
            && na_abs(ndc.coords.z) <= 1.0;
    }
}

/// Combined orthographic camera helper wrapping `Orthographic3`.
@[Copy, Clone, Debug, PartialEq]
pub struct CameraOrthographic {
    /// Underlying orthographic projection.
    pub proj: Orthographic3;
    /// Viewport width in pixels.
    pub viewport_w: f64;
    /// Viewport height in pixels.
    pub viewport_h: f64;

    /// Construct a centered `CameraOrthographic` with vertical half-height `ortho_half_h`.
    pub static fn new(vw: f64, vh: f64, ortho_half_h: f64, zn: f64, zf: f64): CameraOrthographic {
        let asp = if (na_abs(vh) <= NA_EPSILON) { 1.0 } else { vw / vh };
        let hw = ortho_half_h * asp;
        return CameraOrthographic{
            proj: Orthographic3.new(-hw, hw, -ortho_half_h, ortho_half_h, zn, zf),
            viewport_w: vw,
            viewport_h: vh,
        };
    }

    /// Project view-space point to pixel coordinates.
    pub fn view_to_pixel(pt: Point3): Point3 {
        let ndc = _.proj.project_point(pt);
        let px = (ndc.coords.x + 1.0) * 0.5 * _.viewport_w;
        let py = (1.0 - ndc.coords.y) * 0.5 * _.viewport_h;
        return Point3.new(px, py, ndc.coords.z);
    }

    /// Test whether a view-space point lies inside the orthographic frustum.
    pub fn is_visible(pt: Point3): bool {
        let ndc = _.proj.project_point(pt);
        return na_abs(ndc.coords.x) <= 1.0
            && na_abs(ndc.coords.y) <= 1.0
            && na_abs(ndc.coords.z) <= 1.0;
    }
}

/// Reflect a batch of `Point3`s across a `Reflection3` plane.
pub fn reflection3_reflect_points(r: Reflection3, pts: []Point3): []Point3 {
    let out: []Point3 = [];
    let idx: usize = 0;
    while (idx < pts.len) { out.push(r.reflect_point(pts[idx])); idx = idx + 1; }
    return out;
}

/// Reflect a batch of `Vector3`s across a `Reflection3` plane.
pub fn reflection3_reflect_vectors(r: Reflection3, vecs: []Vector3): []Vector3 {
    let out: []Vector3 = [];
    let idx: usize = 0;
    while (idx < vecs.len) { out.push(r.reflect_vector(vecs[idx])); idx = idx + 1; }
    return out;
}

/// Reflect a batch of `Point2`s across a `Reflection2` line.
pub fn reflection2_reflect_points(r: Reflection2, pts: []Point2): []Point2 {
    let out: []Point2 = [];
    let idx: usize = 0;
    while (idx < pts.len) { out.push(r.reflect_point(pts[idx])); idx = idx + 1; }
    return out;
}

/// Signed distance from `pt` to the reflecting plane of `Reflection3`.
pub fn reflection3_signed_distance(r: Reflection3, pt: Point3): f64 {
    return pt.coords.dot(r.axis.value) - r.bias;
}

/// Closest point projection of `pt` onto the reflecting plane of `Reflection3`.
pub fn reflection3_project_point(r: Reflection3, pt: Point3): Point3 {
    let d = reflection3_signed_distance(r, pt);
    return Point3.from_coords(pt.coords.sub(r.axis.value.scale(d)));
}

/// Signed distance from `pt` to the reflecting line of `Reflection2`.
pub fn reflection2_signed_distance(r: Reflection2, pt: Point2): f64 {
    return pt.coords.dot(r.axis.value) - r.bias;
}

/// Closest point projection of `pt` onto the reflecting line of `Reflection2`.
pub fn reflection2_project_point(r: Reflection2, pt: Point2): Point2 {
    let d = reflection2_signed_distance(r, pt);
    return Point2.from_coords(pt.coords.sub(r.axis.value.scale(d)));
}

/// 3D bounding frustum + ray intersection helper (`Perspective3` + `Orthographic3`).
@[Copy, Clone, Debug, PartialEq]
pub struct FrustumBounds3 {
    /// Minimum X coordinate at near plane.
    pub min_x: f64;
    /// Maximum X coordinate at near plane.
    pub max_x: f64;
    /// Minimum Y coordinate at near plane.
    pub min_y: f64;
    /// Maximum Y coordinate at near plane.
    pub max_y: f64;
    /// Near plane distance.
    pub near_z: f64;
    /// Far plane distance.
    pub far_z: f64;

    /// Construct from `Orthographic3`.
    pub static fn from_orthographic(o: Orthographic3): FrustumBounds3 {
        return FrustumBounds3{
            min_x: o.left(),
            max_x: o.right(),
            min_y: o.bottom(),
            max_y: o.top(),
            near_z: o.znear(),
            far_z: o.zfar(),
        };
    }

    /// Volume of the orthographic frustum box.
    pub fn box_volume(): f64 {
        return na_abs((_.max_x - _.min_x) * (_.max_y - _.min_y) * (_.far_z - _.near_z));
    }

    /// Center point of the frustum box.
    pub fn center(): Point3 {
        return Point3.new(
            0.5 * (_.min_x + _.max_x),
            0.5 * (_.min_y + _.max_y),
            0.5 * (_.near_z + _.far_z),
        );
    }

    /// Returns `true` if `pt` lies inside the axis-aligned box.
    pub fn contains_point(pt: Point3): bool {
        return pt.coords.x >= _.min_x && pt.coords.x <= _.max_x
            && pt.coords.y >= _.min_y && pt.coords.y <= _.max_y
            && pt.coords.z >= _.near_z && pt.coords.z <= _.far_z;
    }
}

/// Compose two 2D Householder reflections into a 2D rotation matrix `H2 * H1`.
pub fn reflection2_compose_to_mat2(r1: Reflection2, r2: Reflection2): Matrix2 {
    return reflection2_to_matrix(r2).mul(reflection2_to_matrix(r1));
}

/// Compose two 3D Householder reflections into a 3D rotation matrix `H2 * H1`.
pub fn reflection3_compose_to_mat3(r1: Reflection3, r2: Reflection3): Matrix3 {
    return reflection3_to_matrix(r2).mul(reflection3_to_matrix(r1));
}

/// Static 3x3 tridiagonal matrix (`ProjTridiag3`).
@[Copy, Clone, Debug, PartialEq]
pub struct ProjTridiag3 {
    /// Sub-diagonal entries (`2`).
    pub sub_diag: [2]f64;
    /// Main diagonal entries (`3`).
    pub main_diag: [3]f64;
    /// Super-diagonal entries (`2`).
    pub sup_diag: [2]f64;

    /// Construct a zero 3x3 tridiagonal matrix.
    pub static fn zeros(): ProjTridiag3 {
        let lo: [2]f64 = [0.0, 0.0];
        let md: [3]f64 = [0.0, 0.0, 0.0];
        let hi: [2]f64 = [0.0, 0.0];
        return ProjTridiag3{ sub_diag: lo, main_diag: md, sup_diag: hi };
    }

    /// Construct a 1D discrete Laplacian tridiagonal matrix (`[-1, 2, -1]`).
    pub static fn laplacian(): ProjTridiag3 {
        let m = ProjTridiag3.zeros();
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
    pub fn add(rhs: ProjTridiag3): ProjTridiag3 {
        let out = ProjTridiag3.zeros();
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
    pub fn scale(s: f64): ProjTridiag3 {
        let out = ProjTridiag3.zeros();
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


/// Static 4x4 tridiagonal matrix (`ProjTridiag4`).
@[Copy, Clone, Debug, PartialEq]
pub struct ProjTridiag4 {
    /// Sub-diagonal entries (`3`).
    pub sub_diag: [3]f64;
    /// Main diagonal entries (`4`).
    pub main_diag: [4]f64;
    /// Super-diagonal entries (`3`).
    pub sup_diag: [3]f64;

    /// Construct a zero 4x4 tridiagonal matrix.
    pub static fn zeros(): ProjTridiag4 {
        let lo: [3]f64 = [0.0, 0.0, 0.0];
        let md: [4]f64 = [0.0, 0.0, 0.0, 0.0];
        let hi: [3]f64 = [0.0, 0.0, 0.0];
        return ProjTridiag4{ sub_diag: lo, main_diag: md, sup_diag: hi };
    }

    /// Construct a 1D discrete Laplacian tridiagonal matrix (`[-1, 2, -1]`).
    pub static fn laplacian(): ProjTridiag4 {
        let m = ProjTridiag4.zeros();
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
    pub fn add(rhs: ProjTridiag4): ProjTridiag4 {
        let out = ProjTridiag4.zeros();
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
    pub fn scale(s: f64): ProjTridiag4 {
        let out = ProjTridiag4.zeros();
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


/// Static 5x5 tridiagonal matrix (`ProjTridiag5`).
@[Copy, Clone, Debug, PartialEq]
pub struct ProjTridiag5 {
    /// Sub-diagonal entries (`4`).
    pub sub_diag: [4]f64;
    /// Main diagonal entries (`5`).
    pub main_diag: [5]f64;
    /// Super-diagonal entries (`4`).
    pub sup_diag: [4]f64;

    /// Construct a zero 5x5 tridiagonal matrix.
    pub static fn zeros(): ProjTridiag5 {
        let lo: [4]f64 = [0.0, 0.0, 0.0, 0.0];
        let md: [5]f64 = [0.0, 0.0, 0.0, 0.0, 0.0];
        let hi: [4]f64 = [0.0, 0.0, 0.0, 0.0];
        return ProjTridiag5{ sub_diag: lo, main_diag: md, sup_diag: hi };
    }

    /// Construct a 1D discrete Laplacian tridiagonal matrix (`[-1, 2, -1]`).
    pub static fn laplacian(): ProjTridiag5 {
        let m = ProjTridiag5.zeros();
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
    pub fn add(rhs: ProjTridiag5): ProjTridiag5 {
        let out = ProjTridiag5.zeros();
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
    pub fn scale(s: f64): ProjTridiag5 {
        let out = ProjTridiag5.zeros();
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


/// Static 6x6 tridiagonal matrix (`ProjTridiag6`).
@[Copy, Clone, Debug, PartialEq]
pub struct ProjTridiag6 {
    /// Sub-diagonal entries (`5`).
    pub sub_diag: [5]f64;
    /// Main diagonal entries (`6`).
    pub main_diag: [6]f64;
    /// Super-diagonal entries (`5`).
    pub sup_diag: [5]f64;

    /// Construct a zero 6x6 tridiagonal matrix.
    pub static fn zeros(): ProjTridiag6 {
        let lo: [5]f64 = [0.0, 0.0, 0.0, 0.0, 0.0];
        let md: [6]f64 = [0.0, 0.0, 0.0, 0.0, 0.0, 0.0];
        let hi: [5]f64 = [0.0, 0.0, 0.0, 0.0, 0.0];
        return ProjTridiag6{ sub_diag: lo, main_diag: md, sup_diag: hi };
    }

    /// Construct a 1D discrete Laplacian tridiagonal matrix (`[-1, 2, -1]`).
    pub static fn laplacian(): ProjTridiag6 {
        let m = ProjTridiag6.zeros();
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
    pub fn add(rhs: ProjTridiag6): ProjTridiag6 {
        let out = ProjTridiag6.zeros();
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
    pub fn scale(s: f64): ProjTridiag6 {
        let out = ProjTridiag6.zeros();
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
