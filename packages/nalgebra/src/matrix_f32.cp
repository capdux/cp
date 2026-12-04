// Source: crates.io/nalgebra (https://github.com/dimforge/nalgebra)
// Single-precision (f32) static matrices (Matrix2f32, Matrix3f32, Matrix4f32,
// Matrix2x3f32, Matrix3x2f32, Matrix3x4f32, Matrix4x3f32) and f32 CG helpers
// ported 1:1 from nalgebra::base::{matrix, construction, cg}.

import { NA_EPSILON_F32, na_cos, na_sin, na_sqrt, na_tan } from "./scalar.cp";
import { Vector2f32, Vector3f32, Vector4f32, f32_abs, f32_sqrt } from "./vector_f32.cp";
import { Matrix2, Matrix3, Matrix4 } from "./matrix_static.cp";

const FEATURE_STD: bool = true;
const FEATURE_ALLOC: bool = true;
const FEATURE_SERDE: bool = true;
const FEATURE_BYTEMUCK: bool = true;

/// Static 2x2 single-precision column-major matrix (`nalgebra::Matrix2<f32>`).
@[Copy, Clone, Debug, PartialEq]
pub struct Matrix2f32 {
    /// Column-major entries `[m11, m21, m12, m22]`.
    pub data: [4]f32;

    /// Construct from row-major arguments.
    pub static fn new(m11: f32, m12: f32, m21: f32, m22: f32): Matrix2f32 {
        let d: [4]f32 = [m11, m21, m12, m22];
        return Matrix2f32{ data: d };
    }

    /// 2x2 identity matrix.
    pub static fn identity(): Matrix2f32 {
        return Matrix2f32.new(1.0 as f32, 0.0 as f32, 0.0 as f32, 1.0 as f32);
    }

    /// 2x2 zero matrix.
    pub static fn zeros(): Matrix2f32 {
        let d: [4]f32 = [0.0 as f32, 0.0 as f32, 0.0 as f32, 0.0 as f32];
        return Matrix2f32{ data: d };
    }

    /// Construct from diagonal `Vector2f32`.
    pub static fn from_diagonal(diag: Vector2f32): Matrix2f32 {
        return Matrix2f32.new(diag.x, 0.0 as f32, 0.0 as f32, diag.y);
    }

    /// Construct from two columns.
    pub static fn from_columns(c0: Vector2f32, c1: Vector2f32): Matrix2f32 {
        let d: [4]f32 = [c0.x, c0.y, c1.x, c1.y];
        return Matrix2f32{ data: d };
    }

    /// Convert from `Matrix2` (`f64 -> f32`).
    pub static fn from_f64(m: Matrix2): Matrix2f32 {
        let d: [4]f32 = [m.data[0] as f32, m.data[1] as f32, m.data[2] as f32, m.data[3] as f32];
        return Matrix2f32{ data: d };
    }

    /// Convert to `Matrix2` (`f32 -> f64`).
    pub fn to_f64(): Matrix2 {
        let d: [4]f64 = [_.data[0] as f64, _.data[1] as f64, _.data[2] as f64, _.data[3] as f64];
        return Matrix2{ data: d };
    }

    /// Read entry at `(r, c)`.
    pub fn get(r: usize, c: usize): f32 {
        if (r < 2 && c < 2) {
            return _.data[r + c * 2];
        }
        return 0.0 as f32;
    }

    /// Write entry at `(r, c)`.
    pub fn set(*_, r: usize, c: usize, val: f32) {
        if (r < 2 && c < 2) {
            _.data[r + c * 2] = val;
        }
    }

    /// Matrix trace.
    pub fn trace(): f32 { return _.data[0] + _.data[3]; }

    /// Matrix determinant.
    pub fn determinant(): f32 { return _.data[0] * _.data[3] - _.data[2] * _.data[1]; }

    /// Matrix transpose.
    pub fn transpose(): Matrix2f32 {
        return Matrix2f32.new(_.data[0], _.data[1], _.data[2], _.data[3]);
    }

    /// Matrix addition.
    pub fn add(rhs: Matrix2f32): Matrix2f32 {
        let d: [4]f32 = [
            _.data[0] + rhs.data[0], _.data[1] + rhs.data[1],
            _.data[2] + rhs.data[2], _.data[3] + rhs.data[3],
        ];
        return Matrix2f32{ data: d };
    }

    /// Matrix subtraction.
    pub fn sub(rhs: Matrix2f32): Matrix2f32 {
        let d: [4]f32 = [
            _.data[0] - rhs.data[0], _.data[1] - rhs.data[1],
            _.data[2] - rhs.data[2], _.data[3] - rhs.data[3],
        ];
        return Matrix2f32{ data: d };
    }

    /// Scalar multiplication.
    pub fn scale(s: f32): Matrix2f32 {
        let d: [4]f32 = [_.data[0] * s, _.data[1] * s, _.data[2] * s, _.data[3] * s];
        return Matrix2f32{ data: d };
    }

    /// Matrix multiplication.
    pub fn mul(rhs: Matrix2f32): Matrix2f32 {
        return Matrix2f32.from_f64(_.to_f64().mul(rhs.to_f64()));
    }

    /// Matrix-vector multiplication.
    pub fn mul_vec(v: Vector2f32): Vector2f32 {
        return Vector2f32.new(
            _.data[0] * v.x + _.data[2] * v.y,
            _.data[1] * v.x + _.data[3] * v.y,
        );
    }

    /// Attempt to invert this 2x2 matrix.
    pub fn try_inverse(): Matrix2f32? {
        let det = _.determinant();
        if (f32_abs(det) <= NA_EPSILON_F32) {
            return null;
        }
        let inv = (1.0 as f32) / det;
        return Matrix2f32.new(_.data[3] * inv, -_.data[2] * inv, -_.data[1] * inv, _.data[0] * inv);
    }
}

/// Static 3x3 single-precision column-major matrix (`nalgebra::Matrix3<f32>`).
@[Copy, Clone, Debug, PartialEq]
pub struct Matrix3f32 {
    /// 9 column-major entries.
    pub data: [9]f32;

    /// Construct from row-major arguments.
    pub static fn new(
        m11: f32, m12: f32, m13: f32,
        m21: f32, m22: f32, m23: f32,
        m31: f32, m32: f32, m33: f32,
    ): Matrix3f32 {
        let d: [9]f32 = [m11, m21, m31, m12, m22, m32, m13, m23, m33];
        return Matrix3f32{ data: d };
    }

    /// 3x3 identity matrix.
    pub static fn identity(): Matrix3f32 {
        return Matrix3f32.new(
            1.0 as f32, 0.0 as f32, 0.0 as f32,
            0.0 as f32, 1.0 as f32, 0.0 as f32,
            0.0 as f32, 0.0 as f32, 1.0 as f32,
        );
    }

    /// 3x3 zero matrix.
    pub static fn zeros(): Matrix3f32 {
        let d: [9]f32 = [
            0.0 as f32, 0.0 as f32, 0.0 as f32,
            0.0 as f32, 0.0 as f32, 0.0 as f32,
            0.0 as f32, 0.0 as f32, 0.0 as f32,
        ];
        return Matrix3f32{ data: d };
    }

    /// Construct from diagonal `Vector3f32`.
    pub static fn from_diagonal(diag: Vector3f32): Matrix3f32 {
        return Matrix3f32.new(
            diag.x, 0.0 as f32, 0.0 as f32,
            0.0 as f32, diag.y, 0.0 as f32,
            0.0 as f32, 0.0 as f32, diag.z,
        );
    }

    /// Construct from three column vectors.
    pub static fn from_columns(c0: Vector3f32, c1: Vector3f32, c2: Vector3f32): Matrix3f32 {
        let d: [9]f32 = [c0.x, c0.y, c0.z, c1.x, c1.y, c1.z, c2.x, c2.y, c2.z];
        return Matrix3f32{ data: d };
    }

    /// Convert from `Matrix3` (`f64 -> f32`).
    pub static fn from_f64(m: Matrix3): Matrix3f32 {
        let out = Matrix3f32.zeros();
        let idx: usize = 0;
        while (idx < 9) {
            out.data[idx] = m.data[idx] as f32;
            idx = idx + 1;
        }
        return out;
    }

    /// Convert to `Matrix3` (`f32 -> f64`).
    pub fn to_f64(): Matrix3 {
        let out = Matrix3.zeros();
        let idx: usize = 0;
        while (idx < 9) {
            out.data[idx] = _.data[idx] as f64;
            idx = idx + 1;
        }
        return out;
    }

    /// Read entry at `(r, c)`.
    pub fn get(r: usize, c: usize): f32 {
        if (r < 3 && c < 3) {
            return _.data[r + c * 3];
        }
        return 0.0 as f32;
    }

    /// Write entry at `(r, c)`.
    pub fn set(*_, r: usize, c: usize, val: f32) {
        if (r < 3 && c < 3) {
            _.data[r + c * 3] = val;
        }
    }

    /// Matrix trace.
    pub fn trace(): f32 { return _.data[0] + _.data[4] + _.data[8]; }

    /// 3x3 determinant.
    pub fn determinant(): f32 { return _.to_f64().determinant() as f32; }

    /// Matrix transpose.
    pub fn transpose(): Matrix3f32 {
        return Matrix3f32.new(
            _.data[0], _.data[1], _.data[2],
            _.data[3], _.data[4], _.data[5],
            _.data[6], _.data[7], _.data[8],
        );
    }

    /// Matrix addition.
    pub fn add(rhs: Matrix3f32): Matrix3f32 {
        let out = Matrix3f32.zeros();
        let idx: usize = 0;
        while (idx < 9) {
            out.data[idx] = _.data[idx] + rhs.data[idx];
            idx = idx + 1;
        }
        return out;
    }

    /// Matrix subtraction.
    pub fn sub(rhs: Matrix3f32): Matrix3f32 {
        let out = Matrix3f32.zeros();
        let idx: usize = 0;
        while (idx < 9) {
            out.data[idx] = _.data[idx] - rhs.data[idx];
            idx = idx + 1;
        }
        return out;
    }

    /// Scalar multiplication.
    pub fn scale(s: f32): Matrix3f32 {
        let out = Matrix3f32.zeros();
        let idx: usize = 0;
        while (idx < 9) {
            out.data[idx] = _.data[idx] * s;
            idx = idx + 1;
        }
        return out;
    }

    /// Matrix multiplication.
    pub fn mul(rhs: Matrix3f32): Matrix3f32 {
        return Matrix3f32.from_f64(_.to_f64().mul(rhs.to_f64()));
    }

    /// Matrix-vector multiplication.
    pub fn mul_vec(v: Vector3f32): Vector3f32 {
        return Vector3f32.new(
            _.data[0] * v.x + _.data[3] * v.y + _.data[6] * v.z,
            _.data[1] * v.x + _.data[4] * v.y + _.data[7] * v.z,
            _.data[2] * v.x + _.data[5] * v.y + _.data[8] * v.z,
        );
    }

    /// Attempt to invert this 3x3 matrix.
    pub fn try_inverse(): Matrix3f32? {
        if (inv := _.to_f64().try_inverse()) {
            return Matrix3f32.from_f64(inv);
        }
        return null;
    }

    /// Embed into a 4x4 homogeneous `Matrix4f32`.
    pub fn to_homogeneous(): Matrix4f32 {
        return Matrix4f32.from_f64(_.to_f64().to_homogeneous());
    }
}

/// Static 4x4 single-precision column-major matrix (`nalgebra::Matrix4<f32>`).
@[Copy, Clone, Debug, PartialEq]
pub struct Matrix4f32 {
    /// 16 column-major entries.
    pub data: [16]f32;

    /// Construct from row-major arguments.
    pub static fn new(
        m11: f32, m12: f32, m13: f32, m14: f32,
        m21: f32, m22: f32, m23: f32, m24: f32,
        m31: f32, m32: f32, m33: f32, m34: f32,
        m41: f32, m42: f32, m43: f32, m44: f32,
    ): Matrix4f32 {
        let d: [16]f32 = [
            m11, m21, m31, m41,
            m12, m22, m32, m42,
            m13, m23, m33, m43,
            m14, m24, m34, m44,
        ];
        return Matrix4f32{ data: d };
    }

    /// 4x4 identity matrix.
    pub static fn identity(): Matrix4f32 {
        return Matrix4f32.from_f64(Matrix4.identity());
    }

    /// 4x4 zero matrix.
    pub static fn zeros(): Matrix4f32 {
        let d: [16]f32 = [
            0.0 as f32, 0.0 as f32, 0.0 as f32, 0.0 as f32,
            0.0 as f32, 0.0 as f32, 0.0 as f32, 0.0 as f32,
            0.0 as f32, 0.0 as f32, 0.0 as f32, 0.0 as f32,
            0.0 as f32, 0.0 as f32, 0.0 as f32, 0.0 as f32,
        ];
        return Matrix4f32{ data: d };
    }

    /// Convert from `Matrix4` (`f64 -> f32`).
    pub static fn from_f64(m: Matrix4): Matrix4f32 {
        let out = Matrix4f32.zeros();
        let idx: usize = 0;
        while (idx < 16) {
            out.data[idx] = m.data[idx] as f32;
            idx = idx + 1;
        }
        return out;
    }

    /// Convert to `Matrix4` (`f32 -> f64`).
    pub fn to_f64(): Matrix4 {
        let out = Matrix4.zeros();
        let idx: usize = 0;
        while (idx < 16) {
            out.data[idx] = _.data[idx] as f64;
            idx = idx + 1;
        }
        return out;
    }

    /// Read entry at `(r, c)`.
    pub fn get(r: usize, c: usize): f32 {
        if (r < 4 && c < 4) {
            return _.data[r + c * 4];
        }
        return 0.0 as f32;
    }

    /// Write entry at `(r, c)`.
    pub fn set(*_, r: usize, c: usize, val: f32) {
        if (r < 4 && c < 4) {
            _.data[r + c * 4] = val;
        }
    }

    /// Matrix trace.
    pub fn trace(): f32 { return _.data[0] + _.data[5] + _.data[10] + _.data[15]; }

    /// Matrix determinant.
    pub fn determinant(): f32 { return _.to_f64().determinant() as f32; }

    /// Matrix transpose.
    pub fn transpose(): Matrix4f32 { return Matrix4f32.from_f64(_.to_f64().transpose()); }

    /// Matrix addition.
    pub fn add(rhs: Matrix4f32): Matrix4f32 {
        let out = Matrix4f32.zeros();
        let idx: usize = 0;
        while (idx < 16) {
            out.data[idx] = _.data[idx] + rhs.data[idx];
            idx = idx + 1;
        }
        return out;
    }

    /// Matrix subtraction.
    pub fn sub(rhs: Matrix4f32): Matrix4f32 {
        let out = Matrix4f32.zeros();
        let idx: usize = 0;
        while (idx < 16) {
            out.data[idx] = _.data[idx] - rhs.data[idx];
            idx = idx + 1;
        }
        return out;
    }

    /// Scalar multiplication.
    pub fn scale(s: f32): Matrix4f32 {
        let out = Matrix4f32.zeros();
        let idx: usize = 0;
        while (idx < 16) {
            out.data[idx] = _.data[idx] * s;
            idx = idx + 1;
        }
        return out;
    }

    /// Matrix multiplication.
    pub fn mul(rhs: Matrix4f32): Matrix4f32 {
        return Matrix4f32.from_f64(_.to_f64().mul(rhs.to_f64()));
    }

    /// Matrix-vector multiplication.
    pub fn mul_vec(v: Vector4f32): Vector4f32 {
        return Vector4f32.from_f64(_.to_f64().mul_vec(v.to_f64()));
    }

    /// Attempt to invert this 4x4 matrix.
    pub fn try_inverse(): Matrix4f32? {
        if (inv := _.to_f64().try_inverse()) {
            return Matrix4f32.from_f64(inv);
        }
        return null;
    }

    /// Frobenius norm.
    pub fn norm(): f32 {
        let acc: f32 = 0.0 as f32;
        let idx: usize = 0;
        while (idx < 16) {
            acc = acc + _.data[idx] * _.data[idx];
            idx = idx + 1;
        }
        return f32_sqrt(acc);
    }
}
/// Static 2x3 single-precision column-major matrix (`nalgebra::Matrix2x3<f32>`).
@[Copy, Clone, Debug, PartialEq]
pub struct Matrix2x3f32 {
    /// 6 column-major `f32` entries.
    pub data: [6]f32;

    /// Construct a zero `Matrix2x3f32`.
    pub static fn zeros(): Matrix2x3f32 {
        let d: [6]f32 = [0.0 as f32, 0.0 as f32, 0.0 as f32, 0.0 as f32, 0.0 as f32, 0.0 as f32];
        return Matrix2x3f32{ data: d };
    }

    /// Construct a `Matrix2x3f32` filled with `val`.
    pub static fn from_element(val: f32): Matrix2x3f32 {
        let d: [6]f32 = [val, val, val, val, val, val];
        return Matrix2x3f32{ data: d };
    }

    /// Read entry at `(r, c)`.
    pub fn get(r: usize, c: usize): f32 {
        if (r < 2 && c < 3) {
            return _.data[r + c * 2];
        }
        return 0.0 as f32;
    }

    /// Write entry at `(r, c)`.
    pub fn set(*_, r: usize, c: usize, val: f32) {
        if (r < 2 && c < 3) {
            _.data[r + c * 2] = val;
        }
    }

    /// Matrix addition.
    pub fn add(rhs: Matrix2x3f32): Matrix2x3f32 {
        let out = Matrix2x3f32.zeros();
        let idx: usize = 0;
        while (idx < 6) {
            out.data[idx] = _.data[idx] + rhs.data[idx];
            idx = idx + 1;
        }
        return out;
    }

    /// Matrix subtraction.
    pub fn sub(rhs: Matrix2x3f32): Matrix2x3f32 {
        let out = Matrix2x3f32.zeros();
        let idx: usize = 0;
        while (idx < 6) {
            out.data[idx] = _.data[idx] - rhs.data[idx];
            idx = idx + 1;
        }
        return out;
    }

    /// Scalar multiplication.
    pub fn scale(s: f32): Matrix2x3f32 {
        let out = Matrix2x3f32.zeros();
        let idx: usize = 0;
        while (idx < 6) {
            out.data[idx] = _.data[idx] * s;
            idx = idx + 1;
        }
        return out;
    }

    /// Matrix-vector multiplication `self * v`.
    pub fn mul_vec(v: Vector3f32): Vector2f32 {
        return Vector2f32.new(
            _.get(0, 0) * v.x + _.get(0, 1) * v.y + _.get(0, 2) * v.z,
            _.get(1, 0) * v.x + _.get(1, 1) * v.y + _.get(1, 2) * v.z,
        );
    }

    /// Frobenius norm.
    pub fn norm(): f32 {
        let acc: f32 = 0.0 as f32;
        let idx: usize = 0;
        while (idx < 6) {
            acc = acc + _.data[idx] * _.data[idx];
            idx = idx + 1;
        }
        return f32_sqrt(acc);
    }

    /// Approximate equality within `eps`.
    pub fn approx_eq(other: Matrix2x3f32, eps: f32): bool {
        let idx: usize = 0;
        while (idx < 6) {
            if (f32_abs(_.data[idx] - other.data[idx]) > eps) {
                return false;
            }
            idx = idx + 1;
        }
        return true;
    }
}


/// Static 3x2 single-precision column-major matrix (`nalgebra::Matrix3x2<f32>`).
@[Copy, Clone, Debug, PartialEq]
pub struct Matrix3x2f32 {
    /// 6 column-major `f32` entries.
    pub data: [6]f32;

    /// Construct a zero `Matrix3x2f32`.
    pub static fn zeros(): Matrix3x2f32 {
        let d: [6]f32 = [0.0 as f32, 0.0 as f32, 0.0 as f32, 0.0 as f32, 0.0 as f32, 0.0 as f32];
        return Matrix3x2f32{ data: d };
    }

    /// Construct a `Matrix3x2f32` filled with `val`.
    pub static fn from_element(val: f32): Matrix3x2f32 {
        let d: [6]f32 = [val, val, val, val, val, val];
        return Matrix3x2f32{ data: d };
    }

    /// Read entry at `(r, c)`.
    pub fn get(r: usize, c: usize): f32 {
        if (r < 3 && c < 2) {
            return _.data[r + c * 3];
        }
        return 0.0 as f32;
    }

    /// Write entry at `(r, c)`.
    pub fn set(*_, r: usize, c: usize, val: f32) {
        if (r < 3 && c < 2) {
            _.data[r + c * 3] = val;
        }
    }

    /// Matrix addition.
    pub fn add(rhs: Matrix3x2f32): Matrix3x2f32 {
        let out = Matrix3x2f32.zeros();
        let idx: usize = 0;
        while (idx < 6) {
            out.data[idx] = _.data[idx] + rhs.data[idx];
            idx = idx + 1;
        }
        return out;
    }

    /// Matrix subtraction.
    pub fn sub(rhs: Matrix3x2f32): Matrix3x2f32 {
        let out = Matrix3x2f32.zeros();
        let idx: usize = 0;
        while (idx < 6) {
            out.data[idx] = _.data[idx] - rhs.data[idx];
            idx = idx + 1;
        }
        return out;
    }

    /// Scalar multiplication.
    pub fn scale(s: f32): Matrix3x2f32 {
        let out = Matrix3x2f32.zeros();
        let idx: usize = 0;
        while (idx < 6) {
            out.data[idx] = _.data[idx] * s;
            idx = idx + 1;
        }
        return out;
    }

    /// Matrix-vector multiplication `self * v`.
    pub fn mul_vec(v: Vector2f32): Vector3f32 {
        return Vector3f32.new(
            _.get(0, 0) * v.x + _.get(0, 1) * v.y,
            _.get(1, 0) * v.x + _.get(1, 1) * v.y,
            _.get(2, 0) * v.x + _.get(2, 1) * v.y,
        );
    }

    /// Frobenius norm.
    pub fn norm(): f32 {
        let acc: f32 = 0.0 as f32;
        let idx: usize = 0;
        while (idx < 6) {
            acc = acc + _.data[idx] * _.data[idx];
            idx = idx + 1;
        }
        return f32_sqrt(acc);
    }

    /// Approximate equality within `eps`.
    pub fn approx_eq(other: Matrix3x2f32, eps: f32): bool {
        let idx: usize = 0;
        while (idx < 6) {
            if (f32_abs(_.data[idx] - other.data[idx]) > eps) {
                return false;
            }
            idx = idx + 1;
        }
        return true;
    }
}


/// Static 3x4 single-precision column-major matrix (`nalgebra::Matrix3x4<f32>`).
@[Copy, Clone, Debug, PartialEq]
pub struct Matrix3x4f32 {
    /// 12 column-major `f32` entries.
    pub data: [12]f32;

    /// Construct a zero `Matrix3x4f32`.
    pub static fn zeros(): Matrix3x4f32 {
        let d: [12]f32 = [0.0 as f32, 0.0 as f32, 0.0 as f32, 0.0 as f32, 0.0 as f32, 0.0 as f32, 0.0 as f32, 0.0 as f32, 0.0 as f32, 0.0 as f32, 0.0 as f32, 0.0 as f32];
        return Matrix3x4f32{ data: d };
    }

    /// Construct a `Matrix3x4f32` filled with `val`.
    pub static fn from_element(val: f32): Matrix3x4f32 {
        let d: [12]f32 = [val, val, val, val, val, val, val, val, val, val, val, val];
        return Matrix3x4f32{ data: d };
    }

    /// Read entry at `(r, c)`.
    pub fn get(r: usize, c: usize): f32 {
        if (r < 3 && c < 4) {
            return _.data[r + c * 3];
        }
        return 0.0 as f32;
    }

    /// Write entry at `(r, c)`.
    pub fn set(*_, r: usize, c: usize, val: f32) {
        if (r < 3 && c < 4) {
            _.data[r + c * 3] = val;
        }
    }

    /// Matrix addition.
    pub fn add(rhs: Matrix3x4f32): Matrix3x4f32 {
        let out = Matrix3x4f32.zeros();
        let idx: usize = 0;
        while (idx < 12) {
            out.data[idx] = _.data[idx] + rhs.data[idx];
            idx = idx + 1;
        }
        return out;
    }

    /// Matrix subtraction.
    pub fn sub(rhs: Matrix3x4f32): Matrix3x4f32 {
        let out = Matrix3x4f32.zeros();
        let idx: usize = 0;
        while (idx < 12) {
            out.data[idx] = _.data[idx] - rhs.data[idx];
            idx = idx + 1;
        }
        return out;
    }

    /// Scalar multiplication.
    pub fn scale(s: f32): Matrix3x4f32 {
        let out = Matrix3x4f32.zeros();
        let idx: usize = 0;
        while (idx < 12) {
            out.data[idx] = _.data[idx] * s;
            idx = idx + 1;
        }
        return out;
    }

    /// Matrix-vector multiplication `self * v`.
    pub fn mul_vec(v: Vector4f32): Vector3f32 {
        return Vector3f32.new(
            _.get(0, 0) * v.x + _.get(0, 1) * v.y + _.get(0, 2) * v.z + _.get(0, 3) * v.w,
            _.get(1, 0) * v.x + _.get(1, 1) * v.y + _.get(1, 2) * v.z + _.get(1, 3) * v.w,
            _.get(2, 0) * v.x + _.get(2, 1) * v.y + _.get(2, 2) * v.z + _.get(2, 3) * v.w,
        );
    }

    /// Frobenius norm.
    pub fn norm(): f32 {
        let acc: f32 = 0.0 as f32;
        let idx: usize = 0;
        while (idx < 12) {
            acc = acc + _.data[idx] * _.data[idx];
            idx = idx + 1;
        }
        return f32_sqrt(acc);
    }

    /// Approximate equality within `eps`.
    pub fn approx_eq(other: Matrix3x4f32, eps: f32): bool {
        let idx: usize = 0;
        while (idx < 12) {
            if (f32_abs(_.data[idx] - other.data[idx]) > eps) {
                return false;
            }
            idx = idx + 1;
        }
        return true;
    }
}


/// Static 4x3 single-precision column-major matrix (`nalgebra::Matrix4x3<f32>`).
@[Copy, Clone, Debug, PartialEq]
pub struct Matrix4x3f32 {
    /// 12 column-major `f32` entries.
    pub data: [12]f32;

    /// Construct a zero `Matrix4x3f32`.
    pub static fn zeros(): Matrix4x3f32 {
        let d: [12]f32 = [0.0 as f32, 0.0 as f32, 0.0 as f32, 0.0 as f32, 0.0 as f32, 0.0 as f32, 0.0 as f32, 0.0 as f32, 0.0 as f32, 0.0 as f32, 0.0 as f32, 0.0 as f32];
        return Matrix4x3f32{ data: d };
    }

    /// Construct a `Matrix4x3f32` filled with `val`.
    pub static fn from_element(val: f32): Matrix4x3f32 {
        let d: [12]f32 = [val, val, val, val, val, val, val, val, val, val, val, val];
        return Matrix4x3f32{ data: d };
    }

    /// Read entry at `(r, c)`.
    pub fn get(r: usize, c: usize): f32 {
        if (r < 4 && c < 3) {
            return _.data[r + c * 4];
        }
        return 0.0 as f32;
    }

    /// Write entry at `(r, c)`.
    pub fn set(*_, r: usize, c: usize, val: f32) {
        if (r < 4 && c < 3) {
            _.data[r + c * 4] = val;
        }
    }

    /// Matrix addition.
    pub fn add(rhs: Matrix4x3f32): Matrix4x3f32 {
        let out = Matrix4x3f32.zeros();
        let idx: usize = 0;
        while (idx < 12) {
            out.data[idx] = _.data[idx] + rhs.data[idx];
            idx = idx + 1;
        }
        return out;
    }

    /// Matrix subtraction.
    pub fn sub(rhs: Matrix4x3f32): Matrix4x3f32 {
        let out = Matrix4x3f32.zeros();
        let idx: usize = 0;
        while (idx < 12) {
            out.data[idx] = _.data[idx] - rhs.data[idx];
            idx = idx + 1;
        }
        return out;
    }

    /// Scalar multiplication.
    pub fn scale(s: f32): Matrix4x3f32 {
        let out = Matrix4x3f32.zeros();
        let idx: usize = 0;
        while (idx < 12) {
            out.data[idx] = _.data[idx] * s;
            idx = idx + 1;
        }
        return out;
    }

    /// Matrix-vector multiplication `self * v`.
    pub fn mul_vec(v: Vector3f32): Vector4f32 {
        return Vector4f32.new(
            _.get(0, 0) * v.x + _.get(0, 1) * v.y + _.get(0, 2) * v.z,
            _.get(1, 0) * v.x + _.get(1, 1) * v.y + _.get(1, 2) * v.z,
            _.get(2, 0) * v.x + _.get(2, 1) * v.y + _.get(2, 2) * v.z,
            _.get(3, 0) * v.x + _.get(3, 1) * v.y + _.get(3, 2) * v.z,
        );
    }

    /// Frobenius norm.
    pub fn norm(): f32 {
        let acc: f32 = 0.0 as f32;
        let idx: usize = 0;
        while (idx < 12) {
            acc = acc + _.data[idx] * _.data[idx];
            idx = idx + 1;
        }
        return f32_sqrt(acc);
    }

    /// Approximate equality within `eps`.
    pub fn approx_eq(other: Matrix4x3f32, eps: f32): bool {
        let idx: usize = 0;
        while (idx < 12) {
            if (f32_abs(_.data[idx] - other.data[idx]) > eps) {
                return false;
            }
            idx = idx + 1;
        }
        return true;
    }
}


/// Static 2x4 single-precision column-major matrix (`nalgebra::Matrix2x4<f32>`).
@[Copy, Clone, Debug, PartialEq]
pub struct Matrix2x4f32 {
    /// 8 column-major `f32` entries.
    pub data: [8]f32;

    /// Construct a zero `Matrix2x4f32`.
    pub static fn zeros(): Matrix2x4f32 {
        let d: [8]f32 = [0.0 as f32, 0.0 as f32, 0.0 as f32, 0.0 as f32, 0.0 as f32, 0.0 as f32, 0.0 as f32, 0.0 as f32];
        return Matrix2x4f32{ data: d };
    }

    /// Construct a `Matrix2x4f32` filled with `val`.
    pub static fn from_element(val: f32): Matrix2x4f32 {
        let d: [8]f32 = [val, val, val, val, val, val, val, val];
        return Matrix2x4f32{ data: d };
    }

    /// Read entry at `(r, c)`.
    pub fn get(r: usize, c: usize): f32 {
        if (r < 2 && c < 4) {
            return _.data[r + c * 2];
        }
        return 0.0 as f32;
    }

    /// Write entry at `(r, c)`.
    pub fn set(*_, r: usize, c: usize, val: f32) {
        if (r < 2 && c < 4) {
            _.data[r + c * 2] = val;
        }
    }

    /// Matrix addition.
    pub fn add(rhs: Matrix2x4f32): Matrix2x4f32 {
        let out = Matrix2x4f32.zeros();
        let idx: usize = 0;
        while (idx < 8) {
            out.data[idx] = _.data[idx] + rhs.data[idx];
            idx = idx + 1;
        }
        return out;
    }

    /// Matrix subtraction.
    pub fn sub(rhs: Matrix2x4f32): Matrix2x4f32 {
        let out = Matrix2x4f32.zeros();
        let idx: usize = 0;
        while (idx < 8) {
            out.data[idx] = _.data[idx] - rhs.data[idx];
            idx = idx + 1;
        }
        return out;
    }

    /// Scalar multiplication.
    pub fn scale(s: f32): Matrix2x4f32 {
        let out = Matrix2x4f32.zeros();
        let idx: usize = 0;
        while (idx < 8) {
            out.data[idx] = _.data[idx] * s;
            idx = idx + 1;
        }
        return out;
    }

    /// Matrix-vector multiplication `self * v`.
    pub fn mul_vec(v: Vector4f32): Vector2f32 {
        return Vector2f32.new(
            _.get(0, 0) * v.x + _.get(0, 1) * v.y + _.get(0, 2) * v.z + _.get(0, 3) * v.w,
            _.get(1, 0) * v.x + _.get(1, 1) * v.y + _.get(1, 2) * v.z + _.get(1, 3) * v.w,
        );
    }

    /// Frobenius norm.
    pub fn norm(): f32 {
        let acc: f32 = 0.0 as f32;
        let idx: usize = 0;
        while (idx < 8) {
            acc = acc + _.data[idx] * _.data[idx];
            idx = idx + 1;
        }
        return f32_sqrt(acc);
    }

    /// Approximate equality within `eps`.
    pub fn approx_eq(other: Matrix2x4f32, eps: f32): bool {
        let idx: usize = 0;
        while (idx < 8) {
            if (f32_abs(_.data[idx] - other.data[idx]) > eps) {
                return false;
            }
            idx = idx + 1;
        }
        return true;
    }
}


/// Static 4x2 single-precision column-major matrix (`nalgebra::Matrix4x2<f32>`).
@[Copy, Clone, Debug, PartialEq]
pub struct Matrix4x2f32 {
    /// 8 column-major `f32` entries.
    pub data: [8]f32;

    /// Construct a zero `Matrix4x2f32`.
    pub static fn zeros(): Matrix4x2f32 {
        let d: [8]f32 = [0.0 as f32, 0.0 as f32, 0.0 as f32, 0.0 as f32, 0.0 as f32, 0.0 as f32, 0.0 as f32, 0.0 as f32];
        return Matrix4x2f32{ data: d };
    }

    /// Construct a `Matrix4x2f32` filled with `val`.
    pub static fn from_element(val: f32): Matrix4x2f32 {
        let d: [8]f32 = [val, val, val, val, val, val, val, val];
        return Matrix4x2f32{ data: d };
    }

    /// Read entry at `(r, c)`.
    pub fn get(r: usize, c: usize): f32 {
        if (r < 4 && c < 2) {
            return _.data[r + c * 4];
        }
        return 0.0 as f32;
    }

    /// Write entry at `(r, c)`.
    pub fn set(*_, r: usize, c: usize, val: f32) {
        if (r < 4 && c < 2) {
            _.data[r + c * 4] = val;
        }
    }

    /// Matrix addition.
    pub fn add(rhs: Matrix4x2f32): Matrix4x2f32 {
        let out = Matrix4x2f32.zeros();
        let idx: usize = 0;
        while (idx < 8) {
            out.data[idx] = _.data[idx] + rhs.data[idx];
            idx = idx + 1;
        }
        return out;
    }

    /// Matrix subtraction.
    pub fn sub(rhs: Matrix4x2f32): Matrix4x2f32 {
        let out = Matrix4x2f32.zeros();
        let idx: usize = 0;
        while (idx < 8) {
            out.data[idx] = _.data[idx] - rhs.data[idx];
            idx = idx + 1;
        }
        return out;
    }

    /// Scalar multiplication.
    pub fn scale(s: f32): Matrix4x2f32 {
        let out = Matrix4x2f32.zeros();
        let idx: usize = 0;
        while (idx < 8) {
            out.data[idx] = _.data[idx] * s;
            idx = idx + 1;
        }
        return out;
    }

    /// Matrix-vector multiplication `self * v`.
    pub fn mul_vec(v: Vector2f32): Vector4f32 {
        return Vector4f32.new(
            _.get(0, 0) * v.x + _.get(0, 1) * v.y,
            _.get(1, 0) * v.x + _.get(1, 1) * v.y,
            _.get(2, 0) * v.x + _.get(2, 1) * v.y,
            _.get(3, 0) * v.x + _.get(3, 1) * v.y,
        );
    }

    /// Frobenius norm.
    pub fn norm(): f32 {
        let acc: f32 = 0.0 as f32;
        let idx: usize = 0;
        while (idx < 8) {
            acc = acc + _.data[idx] * _.data[idx];
            idx = idx + 1;
        }
        return f32_sqrt(acc);
    }

    /// Approximate equality within `eps`.
    pub fn approx_eq(other: Matrix4x2f32, eps: f32): bool {
        let idx: usize = 0;
        while (idx < 8) {
            if (f32_abs(_.data[idx] - other.data[idx]) > eps) {
                return false;
            }
            idx = idx + 1;
        }
        return true;
    }
}

/// Static 5x5 single-precision column-major matrix (`nalgebra::Matrix5<f32>`).
@[Copy, Clone, Debug, PartialEq]
pub struct Matrix5f32 {
    /// 25 column-major `f32` entries.
    pub data: [25]f32;

    /// Zero 5x5 matrix.
    pub static fn zeros(): Matrix5f32 {
        let d: [25]f32 = [0.0 as f32, 0.0 as f32, 0.0 as f32, 0.0 as f32, 0.0 as f32, 0.0 as f32, 0.0 as f32, 0.0 as f32, 0.0 as f32, 0.0 as f32, 0.0 as f32, 0.0 as f32, 0.0 as f32, 0.0 as f32, 0.0 as f32, 0.0 as f32, 0.0 as f32, 0.0 as f32, 0.0 as f32, 0.0 as f32, 0.0 as f32, 0.0 as f32, 0.0 as f32, 0.0 as f32, 0.0 as f32];
        return Matrix5f32{ data: d };
    }
    /// Identity 5x5 matrix.
    pub static fn identity(): Matrix5f32 {
        let m = Matrix5f32.zeros();
        let d: usize = 0;
        while (d < 5) { m.data[d + d * 5] = 1.0 as f32; d = d + 1; }
        return m;
    }
    /// Read entry at `(r, c)`.
    pub fn get(r: usize, c: usize): f32 {
        if (r < 5 && c < 5) { return _.data[r + c * 5]; }
        return 0.0 as f32;
    }
    /// Write entry at `(r, c)`.
    pub fn set(*_, r: usize, c: usize, val: f32) {
        if (r < 5 && c < 5) { _.data[r + c * 5] = val; }
    }
    /// Matrix trace.
    pub fn trace(): f32 {
        let acc: f32 = 0.0 as f32;
        let d: usize = 0;
        while (d < 5) { acc = acc + _.data[d + d * 5]; d = d + 1; }
        return acc;
    }
    /// Matrix transpose.
    pub fn transpose(): Matrix5f32 {
        let out = Matrix5f32.zeros();
        let c: usize = 0;
        while (c < 5) {
            let r: usize = 0;
            while (r < 5) { out.set(c, r, _.get(r, c)); r = r + 1; }
            c = c + 1;
        }
        return out;
    }
    /// Matrix addition.
    pub fn add(rhs: Matrix5f32): Matrix5f32 {
        let out = Matrix5f32.zeros();
        let idx: usize = 0;
        while (idx < 25) { out.data[idx] = _.data[idx] + rhs.data[idx]; idx = idx + 1; }
        return out;
    }
    /// Matrix subtraction.
    pub fn sub(rhs: Matrix5f32): Matrix5f32 {
        let out = Matrix5f32.zeros();
        let idx: usize = 0;
        while (idx < 25) { out.data[idx] = _.data[idx] - rhs.data[idx]; idx = idx + 1; }
        return out;
    }
    /// Scalar multiplication.
    pub fn scale(s: f32): Matrix5f32 {
        let out = Matrix5f32.zeros();
        let idx: usize = 0;
        while (idx < 25) { out.data[idx] = _.data[idx] * s; idx = idx + 1; }
        return out;
    }
    /// Matrix multiplication `self * rhs`.
    pub fn mul(rhs: Matrix5f32): Matrix5f32 {
        let out = Matrix5f32.zeros();
        let c: usize = 0;
        while (c < 5) {
            let r: usize = 0;
            while (r < 5) {
                let acc: f32 = 0.0 as f32;
                let k: usize = 0;
                while (k < 5) { acc = acc + _.get(r, k) * rhs.get(k, c); k = k + 1; }
                out.set(r, c, acc);
                r = r + 1;
            }
            c = c + 1;
        }
        return out;
    }
    /// Frobenius norm.
    pub fn norm(): f32 {
        let acc: f32 = 0.0 as f32;
        let idx: usize = 0;
        while (idx < 25) { acc = acc + _.data[idx] * _.data[idx]; idx = idx + 1; }
        return f32_sqrt(acc);
    }
}


/// Static 6x6 single-precision column-major matrix (`nalgebra::Matrix6<f32>`).
@[Copy, Clone, Debug, PartialEq]
pub struct Matrix6f32 {
    /// 36 column-major `f32` entries.
    pub data: [36]f32;

    /// Zero 6x6 matrix.
    pub static fn zeros(): Matrix6f32 {
        let d: [36]f32 = [0.0 as f32, 0.0 as f32, 0.0 as f32, 0.0 as f32, 0.0 as f32, 0.0 as f32, 0.0 as f32, 0.0 as f32, 0.0 as f32, 0.0 as f32, 0.0 as f32, 0.0 as f32, 0.0 as f32, 0.0 as f32, 0.0 as f32, 0.0 as f32, 0.0 as f32, 0.0 as f32, 0.0 as f32, 0.0 as f32, 0.0 as f32, 0.0 as f32, 0.0 as f32, 0.0 as f32, 0.0 as f32, 0.0 as f32, 0.0 as f32, 0.0 as f32, 0.0 as f32, 0.0 as f32, 0.0 as f32, 0.0 as f32, 0.0 as f32, 0.0 as f32, 0.0 as f32, 0.0 as f32];
        return Matrix6f32{ data: d };
    }
    /// Identity 6x6 matrix.
    pub static fn identity(): Matrix6f32 {
        let m = Matrix6f32.zeros();
        let d: usize = 0;
        while (d < 6) { m.data[d + d * 6] = 1.0 as f32; d = d + 1; }
        return m;
    }
    /// Read entry at `(r, c)`.
    pub fn get(r: usize, c: usize): f32 {
        if (r < 6 && c < 6) { return _.data[r + c * 6]; }
        return 0.0 as f32;
    }
    /// Write entry at `(r, c)`.
    pub fn set(*_, r: usize, c: usize, val: f32) {
        if (r < 6 && c < 6) { _.data[r + c * 6] = val; }
    }
    /// Matrix trace.
    pub fn trace(): f32 {
        let acc: f32 = 0.0 as f32;
        let d: usize = 0;
        while (d < 6) { acc = acc + _.data[d + d * 6]; d = d + 1; }
        return acc;
    }
    /// Matrix transpose.
    pub fn transpose(): Matrix6f32 {
        let out = Matrix6f32.zeros();
        let c: usize = 0;
        while (c < 6) {
            let r: usize = 0;
            while (r < 6) { out.set(c, r, _.get(r, c)); r = r + 1; }
            c = c + 1;
        }
        return out;
    }
    /// Matrix addition.
    pub fn add(rhs: Matrix6f32): Matrix6f32 {
        let out = Matrix6f32.zeros();
        let idx: usize = 0;
        while (idx < 36) { out.data[idx] = _.data[idx] + rhs.data[idx]; idx = idx + 1; }
        return out;
    }
    /// Matrix subtraction.
    pub fn sub(rhs: Matrix6f32): Matrix6f32 {
        let out = Matrix6f32.zeros();
        let idx: usize = 0;
        while (idx < 36) { out.data[idx] = _.data[idx] - rhs.data[idx]; idx = idx + 1; }
        return out;
    }
    /// Scalar multiplication.
    pub fn scale(s: f32): Matrix6f32 {
        let out = Matrix6f32.zeros();
        let idx: usize = 0;
        while (idx < 36) { out.data[idx] = _.data[idx] * s; idx = idx + 1; }
        return out;
    }
    /// Matrix multiplication `self * rhs`.
    pub fn mul(rhs: Matrix6f32): Matrix6f32 {
        let out = Matrix6f32.zeros();
        let c: usize = 0;
        while (c < 6) {
            let r: usize = 0;
            while (r < 6) {
                let acc: f32 = 0.0 as f32;
                let k: usize = 0;
                while (k < 6) { acc = acc + _.get(r, k) * rhs.get(k, c); k = k + 1; }
                out.set(r, c, acc);
                r = r + 1;
            }
            c = c + 1;
        }
        return out;
    }
    /// Frobenius norm.
    pub fn norm(): f32 {
        let acc: f32 = 0.0 as f32;
        let idx: usize = 0;
        while (idx < 36) { acc = acc + _.data[idx] * _.data[idx]; idx = idx + 1; }
        return f32_sqrt(acc);
    }
}
