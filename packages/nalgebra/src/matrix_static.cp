// Source: crates.io/nalgebra (https://github.com/dimforge/nalgebra)
// Statically-sized matrices (Matrix2, Matrix3, Matrix4, Matrix2x3, Matrix3x2,
// Matrix3x4, Matrix4x3, Matrix6) ported 1:1 from nalgebra::base::{matrix,
// construction, ops, conversion}.

import { NA_EPSILON, na_abs, na_sqrt } from "./scalar.cp";
import { Vector2, Vector3, Vector4, Vector6 } from "./vector.cp";

const FEATURE_STD: bool = true;
const FEATURE_ALLOC: bool = true;
const FEATURE_SERDE: bool = true;
const FEATURE_BYTEMUCK: bool = true;

/// Static 2x2 column-major matrix (`nalgebra::Matrix2<f64>` / `SMatrix<f64, 2, 2>`).
@[Copy, Clone, Debug, PartialEq]
pub struct Matrix2 {
    /// Column-major entries `[m11, m21, m12, m22]`.
    pub data: [4]f64;

    /// Construct a `Matrix2` from row-major arguments `(m11, m12, m21, m22)`.
    pub static fn new(m11: f64, m12: f64, m21: f64, m22: f64): Matrix2 {
        let d: [4]f64 = [m11, m21, m12, m22];
        return Matrix2{ data: d };
    }

    /// Construct the 2x2 identity matrix.
    pub static fn identity(): Matrix2 {
        return Matrix2.new(1.0, 0.0, 0.0, 1.0);
    }

    /// Construct the 2x2 zero matrix.
    pub static fn zeros(): Matrix2 {
        return Matrix2.new(0.0, 0.0, 0.0, 0.0);
    }

    /// Construct a 2x2 matrix with all entries equal to `val`.
    pub static fn from_element(val: f64): Matrix2 {
        return Matrix2.new(val, val, val, val);
    }

    /// Construct a 2x2 diagonal matrix from `diag`.
    pub static fn from_diagonal(diag: Vector2): Matrix2 {
        return Matrix2.new(diag.x, 0.0, 0.0, diag.y);
    }

    /// Construct from two column vectors `[c0, c1]`.
    pub static fn from_columns(c0: Vector2, c1: Vector2): Matrix2 {
        let d: [4]f64 = [c0.x, c0.y, c1.x, c1.y];
        return Matrix2{ data: d };
    }

    /// Construct from two row vectors `[r0, r1]`.
    pub static fn from_rows(r0: Vector2, r1: Vector2): Matrix2 {
        return Matrix2.new(r0.x, r0.y, r1.x, r1.y);
    }

    /// Construct from a column-major 4-element array.
    pub static fn from_column_array(d: [4]f64): Matrix2 {
        return Matrix2{ data: d };
    }

    /// Read entry at `(r, c)`.
    pub fn get(r: usize, c: usize): f64 {
        if (r < 2 && c < 2) {
            return _.data[r + c * 2];
        }
        return 0.0;
    }

    /// Write entry at `(r, c)`.
    pub fn set(*_, r: usize, c: usize, val: f64) {
        if (r < 2 && c < 2) {
            _.data[r + c * 2] = val;
        }
    }

    /// Extract column `c` as `Vector2`.
    pub fn column(c: usize): Vector2 {
        if (c == 0) {
            return Vector2.new(_.data[0], _.data[1]);
        }
        return Vector2.new(_.data[2], _.data[3]);
    }

    /// Extract row `r` as `Vector2`.
    pub fn row(r: usize): Vector2 {
        if (r == 0) {
            return Vector2.new(_.data[0], _.data[2]);
        }
        return Vector2.new(_.data[1], _.data[3]);
    }

    /// Extract main diagonal as `Vector2`.
    pub fn diagonal(): Vector2 {
        return Vector2.new(_.data[0], _.data[3]);
    }

    /// Matrix trace `m11 + m22`.
    pub fn trace(): f64 {
        return _.data[0] + _.data[3];
    }

    /// Matrix determinant `m11*m22 - m12*m21`.
    pub fn determinant(): f64 {
        return _.data[0] * _.data[3] - _.data[2] * _.data[1];
    }

    /// Matrix transpose.
    pub fn transpose(): Matrix2 {
        return Matrix2.new(_.data[0], _.data[1], _.data[2], _.data[3]);
    }

    /// Frobenius norm.
    pub fn norm(): f64 {
        let s = _.data[0] * _.data[0]
            + _.data[1] * _.data[1]
            + _.data[2] * _.data[2]
            + _.data[3] * _.data[3];
        return na_sqrt(s);
    }

    /// Matrix addition.
    pub fn add(rhs: Matrix2): Matrix2 {
        let d: [4]f64 = [
            _.data[0] + rhs.data[0],
            _.data[1] + rhs.data[1],
            _.data[2] + rhs.data[2],
            _.data[3] + rhs.data[3],
        ];
        return Matrix2{ data: d };
    }

    /// Matrix subtraction.
    pub fn sub(rhs: Matrix2): Matrix2 {
        let d: [4]f64 = [
            _.data[0] - rhs.data[0],
            _.data[1] - rhs.data[1],
            _.data[2] - rhs.data[2],
            _.data[3] - rhs.data[3],
        ];
        return Matrix2{ data: d };
    }

    /// Scalar multiplication.
    pub fn scale(s: f64): Matrix2 {
        let d: [4]f64 = [_.data[0] * s, _.data[1] * s, _.data[2] * s, _.data[3] * s];
        return Matrix2{ data: d };
    }

    /// Matrix-matrix multiplication `self * rhs`.
    pub fn mul(rhs: Matrix2): Matrix2 {
        let a00 = _.data[0];
        let a10 = _.data[1];
        let a01 = _.data[2];
        let a11 = _.data[3];
        let b00 = rhs.data[0];
        let b10 = rhs.data[1];
        let b01 = rhs.data[2];
        let b11 = rhs.data[3];
        let d: [4]f64 = [
            a00 * b00 + a01 * b10,
            a10 * b00 + a11 * b10,
            a00 * b01 + a01 * b11,
            a10 * b01 + a11 * b11,
        ];
        return Matrix2{ data: d };
    }

    /// Matrix-vector multiplication `self * v`.
    pub fn mul_vec(v: Vector2): Vector2 {
        return Vector2.new(
            _.data[0] * v.x + _.data[2] * v.y,
            _.data[1] * v.x + _.data[3] * v.y,
        );
    }

    /// Attempt to invert this 2x2 matrix (`try_inverse`).
    pub fn try_inverse(): Matrix2? {
        let det = _.determinant();
        if (na_abs(det) <= 1.0e-15) {
            return null;
        }
        let inv = 1.0 / det;
        return Matrix2.new(
            _.data[3] * inv,
            -_.data[2] * inv,
            -_.data[1] * inv,
            _.data[0] * inv,
        );
    }

    /// Approximate equality within `eps`.
    pub fn approx_eq(other: Matrix2, eps: f64): bool {
        let idx: usize = 0;
        while (idx < 4) {
            if (na_abs(_.data[idx] - other.data[idx]) > eps) {
                return false;
            }
            idx = idx + 1;
        }
        return true;
    }
}

/// Static 3x3 column-major matrix (`nalgebra::Matrix3<f64>` / `SMatrix<f64, 3, 3>`).
@[Copy, Clone, Debug, PartialEq]
pub struct Matrix3 {
    /// 9 column-major entries.
    pub data: [9]f64;

    /// Construct a `Matrix3` from row-major arguments.
    pub static fn new(
        m11: f64, m12: f64, m13: f64,
        m21: f64, m22: f64, m23: f64,
        m31: f64, m32: f64, m33: f64,
    ): Matrix3 {
        let d: [9]f64 = [m11, m21, m31, m12, m22, m32, m13, m23, m33];
        return Matrix3{ data: d };
    }

    /// 3x3 identity matrix.
    pub static fn identity(): Matrix3 {
        return Matrix3.new(
            1.0, 0.0, 0.0,
            0.0, 1.0, 0.0,
            0.0, 0.0, 1.0,
        );
    }

    /// 3x3 zero matrix.
    pub static fn zeros(): Matrix3 {
        let d: [9]f64 = [0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0];
        return Matrix3{ data: d };
    }

    /// Constant 3x3 matrix.
    pub static fn from_element(val: f64): Matrix3 {
        let d: [9]f64 = [val, val, val, val, val, val, val, val, val];
        return Matrix3{ data: d };
    }

    /// Diagonal 3x3 matrix from `Vector3`.
    pub static fn from_diagonal(diag: Vector3): Matrix3 {
        return Matrix3.new(
            diag.x, 0.0, 0.0,
            0.0, diag.y, 0.0,
            0.0, 0.0, diag.z,
        );
    }

    /// Construct from three column vectors.
    pub static fn from_columns(c0: Vector3, c1: Vector3, c2: Vector3): Matrix3 {
        let d: [9]f64 = [c0.x, c0.y, c0.z, c1.x, c1.y, c1.z, c2.x, c2.y, c2.z];
        return Matrix3{ data: d };
    }

    /// Construct from three row vectors.
    pub static fn from_rows(r0: Vector3, r1: Vector3, r2: Vector3): Matrix3 {
        return Matrix3.new(
            r0.x, r0.y, r0.z,
            r1.x, r1.y, r1.z,
            r2.x, r2.y, r2.z,
        );
    }

    /// Skew-symmetric cross-product matrix `[v]_x` such that `[v]_x * u = v x u`.
    pub static fn cross_matrix(v: Vector3): Matrix3 {
        return Matrix3.new(
            0.0, -v.z, v.y,
            v.z, 0.0, -v.x,
            -v.y, v.x, 0.0,
        );
    }

    /// Read entry at `(r, c)`.
    pub fn get(r: usize, c: usize): f64 {
        if (r < 3 && c < 3) {
            return _.data[r + c * 3];
        }
        return 0.0;
    }

    /// Write entry at `(r, c)`.
    pub fn set(*_, r: usize, c: usize, val: f64) {
        if (r < 3 && c < 3) {
            _.data[r + c * 3] = val;
        }
    }

    /// Extract column `c` as `Vector3`.
    pub fn column(c: usize): Vector3 {
        let base = c * 3;
        if (base + 2 < 9) {
            return Vector3.new(_.data[base], _.data[base + 1], _.data[base + 2]);
        }
        return Vector3.zeros();
    }

    /// Extract row `r` as `Vector3`.
    pub fn row(r: usize): Vector3 {
        if (r < 3) {
            return Vector3.new(_.data[r], _.data[r + 3], _.data[r + 6]);
        }
        return Vector3.zeros();
    }

    /// Main diagonal as `Vector3`.
    pub fn diagonal(): Vector3 {
        return Vector3.new(_.data[0], _.data[4], _.data[8]);
    }

    /// Trace `m11 + m22 + m33`.
    pub fn trace(): f64 {
        return _.data[0] + _.data[4] + _.data[8];
    }

    /// 3x3 determinant.
    pub fn determinant(): f64 {
        let m00 = _.data[0];
        let m10 = _.data[1];
        let m20 = _.data[2];
        let m01 = _.data[3];
        let m11 = _.data[4];
        let m21 = _.data[5];
        let m02 = _.data[6];
        let m12 = _.data[7];
        let m22 = _.data[8];
        return m00 * (m11 * m22 - m12 * m21)
            - m01 * (m10 * m22 - m12 * m20)
            + m02 * (m10 * m21 - m11 * m20);
    }

    /// Transpose of this 3x3 matrix.
    pub fn transpose(): Matrix3 {
        return Matrix3.new(
            _.data[0], _.data[1], _.data[2],
            _.data[3], _.data[4], _.data[5],
            _.data[6], _.data[7], _.data[8],
        );
    }

    /// Frobenius norm.
    pub fn norm(): f64 {
        let sum: f64 = 0.0;
        let idx: usize = 0;
        while (idx < 9) {
            sum = sum + _.data[idx] * _.data[idx];
            idx = idx + 1;
        }
        return na_sqrt(sum);
    }

    /// Matrix addition.
    pub fn add(rhs: Matrix3): Matrix3 {
        let d: [9]f64 = [
            _.data[0] + rhs.data[0], _.data[1] + rhs.data[1], _.data[2] + rhs.data[2],
            _.data[3] + rhs.data[3], _.data[4] + rhs.data[4], _.data[5] + rhs.data[5],
            _.data[6] + rhs.data[6], _.data[7] + rhs.data[7], _.data[8] + rhs.data[8],
        ];
        return Matrix3{ data: d };
    }

    /// Matrix subtraction.
    pub fn sub(rhs: Matrix3): Matrix3 {
        let d: [9]f64 = [
            _.data[0] - rhs.data[0], _.data[1] - rhs.data[1], _.data[2] - rhs.data[2],
            _.data[3] - rhs.data[3], _.data[4] - rhs.data[4], _.data[5] - rhs.data[5],
            _.data[6] - rhs.data[6], _.data[7] - rhs.data[7], _.data[8] - rhs.data[8],
        ];
        return Matrix3{ data: d };
    }

    /// Scalar multiplication.
    pub fn scale(s: f64): Matrix3 {
        let d: [9]f64 = [
            _.data[0] * s, _.data[1] * s, _.data[2] * s,
            _.data[3] * s, _.data[4] * s, _.data[5] * s,
            _.data[6] * s, _.data[7] * s, _.data[8] * s,
        ];
        return Matrix3{ data: d };
    }

    /// Matrix-matrix multiplication `self * rhs`.
    pub fn mul(rhs: Matrix3): Matrix3 {
        let out = Matrix3.zeros();
        let c: usize = 0;
        while (c < 3) {
            let r: usize = 0;
            while (r < 3) {
                let s = _.get(r, 0) * rhs.get(0, c)
                    + _.get(r, 1) * rhs.get(1, c)
                    + _.get(r, 2) * rhs.get(2, c);
                out.set(r, c, s);
                r = r + 1;
            }
            c = c + 1;
        }
        return out;
    }

    /// Matrix-vector multiplication `self * v`.
    pub fn mul_vec(v: Vector3): Vector3 {
        return Vector3.new(
            _.data[0] * v.x + _.data[3] * v.y + _.data[6] * v.z,
            _.data[1] * v.x + _.data[4] * v.y + _.data[7] * v.z,
            _.data[2] * v.x + _.data[5] * v.y + _.data[8] * v.z,
        );
    }

    /// Transpose matrix-vector multiplication `self^T * v`.
    pub fn tr_mul_vec(v: Vector3): Vector3 {
        return Vector3.new(
            _.data[0] * v.x + _.data[1] * v.y + _.data[2] * v.z,
            _.data[3] * v.x + _.data[4] * v.y + _.data[5] * v.z,
            _.data[6] * v.x + _.data[7] * v.y + _.data[8] * v.z,
        );
    }

    /// Attempt to invert this 3x3 matrix (`try_inverse`).
    pub fn try_inverse(): Matrix3? {
        let det = _.determinant();
        if (na_abs(det) <= 1.0e-15) {
            return null;
        }
        let inv = 1.0 / det;
        let m00 = _.data[0];
        let m10 = _.data[1];
        let m20 = _.data[2];
        let m01 = _.data[3];
        let m11 = _.data[4];
        let m21 = _.data[5];
        let m02 = _.data[6];
        let m12 = _.data[7];
        let m22 = _.data[8];
        return Matrix3.new(
            (m11 * m22 - m12 * m21) * inv,
            (m02 * m21 - m01 * m22) * inv,
            (m01 * m12 - m02 * m11) * inv,
            (m12 * m20 - m10 * m22) * inv,
            (m00 * m22 - m02 * m20) * inv,
            (m02 * m10 - m00 * m12) * inv,
            (m10 * m21 - m11 * m20) * inv,
            (m01 * m20 - m00 * m21) * inv,
            (m00 * m11 - m01 * m10) * inv,
        );
    }

    /// Embed into a 4x4 homogeneous matrix.
    pub fn to_homogeneous(): Matrix4 {
        return Matrix4.new(
            _.data[0], _.data[3], _.data[6], 0.0,
            _.data[1], _.data[4], _.data[7], 0.0,
            _.data[2], _.data[5], _.data[8], 0.0,
            0.0, 0.0, 0.0, 1.0,
        );
    }

    /// Approximate equality within `eps`.
    pub fn approx_eq(other: Matrix3, eps: f64): bool {
        let idx: usize = 0;
        while (idx < 9) {
            if (na_abs(_.data[idx] - other.data[idx]) > eps) {
                return false;
            }
            idx = idx + 1;
        }
        return true;
    }
}

/// Static 4x4 column-major matrix (`nalgebra::Matrix4<f64>` / `SMatrix<f64, 4, 4>`).
@[Copy, Clone, Debug, PartialEq]
pub struct Matrix4 {
    /// 16 column-major entries.
    pub data: [16]f64;

    /// Construct a `Matrix4` from row-major arguments.
    pub static fn new(
        m11: f64, m12: f64, m13: f64, m14: f64,
        m21: f64, m22: f64, m23: f64, m24: f64,
        m31: f64, m32: f64, m33: f64, m34: f64,
        m41: f64, m42: f64, m43: f64, m44: f64,
    ): Matrix4 {
        let d: [16]f64 = [
            m11, m21, m31, m41,
            m12, m22, m32, m42,
            m13, m23, m33, m43,
            m14, m24, m34, m44,
        ];
        return Matrix4{ data: d };
    }

    /// 4x4 identity matrix.
    pub static fn identity(): Matrix4 {
        return Matrix4.new(
            1.0, 0.0, 0.0, 0.0,
            0.0, 1.0, 0.0, 0.0,
            0.0, 0.0, 1.0, 0.0,
            0.0, 0.0, 0.0, 1.0,
        );
    }

    /// 4x4 zero matrix.
    pub static fn zeros(): Matrix4 {
        let d: [16]f64 = [
            0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0,
            0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0,
        ];
        return Matrix4{ data: d };
    }

    /// Diagonal 4x4 matrix from `Vector4`.
    pub static fn from_diagonal(diag: Vector4): Matrix4 {
        return Matrix4.new(
            diag.x, 0.0, 0.0, 0.0,
            0.0, diag.y, 0.0, 0.0,
            0.0, 0.0, diag.z, 0.0,
            0.0, 0.0, 0.0, diag.w,
        );
    }

    /// Construct from four column vectors.
    pub static fn from_columns(c0: Vector4, c1: Vector4, c2: Vector4, c3: Vector4): Matrix4 {
        let d: [16]f64 = [
            c0.x, c0.y, c0.z, c0.w,
            c1.x, c1.y, c1.z, c1.w,
            c2.x, c2.y, c2.z, c2.w,
            c3.x, c3.y, c3.z, c3.w,
        ];
        return Matrix4{ data: d };
    }

    /// Read entry at `(r, c)`.
    pub fn get(r: usize, c: usize): f64 {
        if (r < 4 && c < 4) {
            return _.data[r + c * 4];
        }
        return 0.0;
    }

    /// Write entry at `(r, c)`.
    pub fn set(*_, r: usize, c: usize, val: f64) {
        if (r < 4 && c < 4) {
            _.data[r + c * 4] = val;
        }
    }

    /// Extract column `c` as `Vector4`.
    pub fn column(c: usize): Vector4 {
        let b = c * 4;
        if (b + 3 < 16) {
            return Vector4.new(_.data[b], _.data[b + 1], _.data[b + 2], _.data[b + 3]);
        }
        return Vector4.zeros();
    }

    /// Extract row `r` as `Vector4`.
    pub fn row(r: usize): Vector4 {
        if (r < 4) {
            return Vector4.new(_.data[r], _.data[r + 4], _.data[r + 8], _.data[r + 12]);
        }
        return Vector4.zeros();
    }

    /// Extract top-left 3x3 submatrix.
    pub fn fixed_view_3x3(): Matrix3 {
        return Matrix3.new(
            _.get(0, 0), _.get(0, 1), _.get(0, 2),
            _.get(1, 0), _.get(1, 1), _.get(1, 2),
            _.get(2, 0), _.get(2, 1), _.get(2, 2),
        );
    }

    /// Trace `m11 + m22 + m33 + m44`.
    pub fn trace(): f64 {
        return _.data[0] + _.data[5] + _.data[10] + _.data[15];
    }

    /// Transpose of this 4x4 matrix.
    pub fn transpose(): Matrix4 {
        let out = Matrix4.zeros();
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
    pub fn add(rhs: Matrix4): Matrix4 {
        let out = Matrix4.zeros();
        let idx: usize = 0;
        while (idx < 16) {
            out.data[idx] = _.data[idx] + rhs.data[idx];
            idx = idx + 1;
        }
        return out;
    }

    /// Matrix subtraction.
    pub fn sub(rhs: Matrix4): Matrix4 {
        let out = Matrix4.zeros();
        let idx: usize = 0;
        while (idx < 16) {
            out.data[idx] = _.data[idx] - rhs.data[idx];
            idx = idx + 1;
        }
        return out;
    }

    /// Scalar multiplication.
    pub fn scale(s: f64): Matrix4 {
        let out = Matrix4.zeros();
        let idx: usize = 0;
        while (idx < 16) {
            out.data[idx] = _.data[idx] * s;
            idx = idx + 1;
        }
        return out;
    }

    /// Matrix-matrix multiplication `self * rhs`.
    pub fn mul(rhs: Matrix4): Matrix4 {
        let out = Matrix4.zeros();
        let c: usize = 0;
        while (c < 4) {
            let r: usize = 0;
            while (r < 4) {
                let s = _.get(r, 0) * rhs.get(0, c)
                    + _.get(r, 1) * rhs.get(1, c)
                    + _.get(r, 2) * rhs.get(2, c)
                    + _.get(r, 3) * rhs.get(3, c);
                out.set(r, c, s);
                r = r + 1;
            }
            c = c + 1;
        }
        return out;
    }

    /// Matrix-vector multiplication `self * v`.
    pub fn mul_vec(v: Vector4): Vector4 {
        return Vector4.new(
            _.get(0, 0) * v.x + _.get(0, 1) * v.y + _.get(0, 2) * v.z + _.get(0, 3) * v.w,
            _.get(1, 0) * v.x + _.get(1, 1) * v.y + _.get(1, 2) * v.z + _.get(1, 3) * v.w,
            _.get(2, 0) * v.x + _.get(2, 1) * v.y + _.get(2, 2) * v.z + _.get(2, 3) * v.w,
            _.get(3, 0) * v.x + _.get(3, 1) * v.y + _.get(3, 2) * v.z + _.get(3, 3) * v.w,
        );
    }

    /// 4x4 determinant via 2x2 sub-determinant expansion.
    pub fn determinant(): f64 {
        let s0 = _.get(0, 0) * _.get(1, 1) - _.get(1, 0) * _.get(0, 1);
        let s1 = _.get(0, 0) * _.get(1, 2) - _.get(1, 0) * _.get(0, 2);
        let s2 = _.get(0, 0) * _.get(1, 3) - _.get(1, 0) * _.get(0, 3);
        let s3 = _.get(0, 1) * _.get(1, 2) - _.get(1, 1) * _.get(0, 2);
        let s4 = _.get(0, 1) * _.get(1, 3) - _.get(1, 1) * _.get(0, 3);
        let s5 = _.get(0, 2) * _.get(1, 3) - _.get(1, 2) * _.get(0, 3);

        let c5 = _.get(2, 2) * _.get(3, 3) - _.get(3, 2) * _.get(2, 3);
        let c4 = _.get(2, 1) * _.get(3, 3) - _.get(3, 1) * _.get(2, 3);
        let c3 = _.get(2, 1) * _.get(3, 2) - _.get(3, 1) * _.get(2, 2);
        let c2 = _.get(2, 0) * _.get(3, 3) - _.get(3, 0) * _.get(2, 3);
        let c1 = _.get(2, 0) * _.get(3, 2) - _.get(3, 0) * _.get(2, 2);
        let c0 = _.get(2, 0) * _.get(3, 1) - _.get(3, 0) * _.get(2, 1);

        return s0 * c5 - s1 * c4 + s2 * c3 + s3 * c2 - s4 * c1 + s5 * c0;
    }

    /// 4x4 matrix inverse via adjugate / 2x2 sub-determinants (`try_inverse`).
    pub fn try_inverse(): Matrix4? {
        let s0 = _.get(0, 0) * _.get(1, 1) - _.get(1, 0) * _.get(0, 1);
        let s1 = _.get(0, 0) * _.get(1, 2) - _.get(1, 0) * _.get(0, 2);
        let s2 = _.get(0, 0) * _.get(1, 3) - _.get(1, 0) * _.get(0, 3);
        let s3 = _.get(0, 1) * _.get(1, 2) - _.get(1, 1) * _.get(0, 2);
        let s4 = _.get(0, 1) * _.get(1, 3) - _.get(1, 1) * _.get(0, 3);
        let s5 = _.get(0, 2) * _.get(1, 3) - _.get(1, 2) * _.get(0, 3);

        let c5 = _.get(2, 2) * _.get(3, 3) - _.get(3, 2) * _.get(2, 3);
        let c4 = _.get(2, 1) * _.get(3, 3) - _.get(3, 1) * _.get(2, 3);
        let c3 = _.get(2, 1) * _.get(3, 2) - _.get(3, 1) * _.get(2, 2);
        let c2 = _.get(2, 0) * _.get(3, 3) - _.get(3, 0) * _.get(2, 3);
        let c1 = _.get(2, 0) * _.get(3, 2) - _.get(3, 0) * _.get(2, 2);
        let c0 = _.get(2, 0) * _.get(3, 1) - _.get(3, 0) * _.get(2, 1);

        let det = s0 * c5 - s1 * c4 + s2 * c3 + s3 * c2 - s4 * c1 + s5 * c0;
        if (na_abs(det) <= 1.0e-15) {
            return null;
        }
        let inv = 1.0 / det;
        return Matrix4.new(
            (_.get(1, 1) * c5 - _.get(1, 2) * c4 + _.get(1, 3) * c3) * inv,
            (-_.get(0, 1) * c5 + _.get(0, 2) * c4 - _.get(0, 3) * c3) * inv,
            (_.get(3, 1) * s5 - _.get(3, 2) * s4 + _.get(3, 3) * s3) * inv,
            (-_.get(2, 1) * s5 + _.get(2, 2) * s4 - _.get(2, 3) * s3) * inv,
            (-_.get(1, 0) * c5 + _.get(1, 2) * c2 - _.get(1, 3) * c1) * inv,
            (_.get(0, 0) * c5 - _.get(0, 2) * c2 + _.get(0, 3) * c1) * inv,
            (-_.get(3, 0) * s5 + _.get(3, 2) * s2 - _.get(3, 3) * s1) * inv,
            (_.get(2, 0) * s5 - _.get(2, 2) * s2 + _.get(2, 3) * s1) * inv,
            (_.get(1, 0) * c4 - _.get(1, 1) * c2 + _.get(1, 3) * c0) * inv,
            (-_.get(0, 0) * c4 + _.get(0, 1) * c2 - _.get(0, 3) * c0) * inv,
            (_.get(3, 0) * s4 - _.get(3, 1) * s2 + _.get(3, 3) * s0) * inv,
            (-_.get(2, 0) * s4 + _.get(2, 1) * s2 - _.get(2, 3) * s0) * inv,
            (-_.get(1, 0) * c3 + _.get(1, 1) * c1 - _.get(1, 2) * c0) * inv,
            (_.get(0, 0) * c3 - _.get(0, 1) * c1 + _.get(0, 2) * c0) * inv,
            (-_.get(3, 0) * s3 + _.get(3, 1) * s1 - _.get(3, 2) * s0) * inv,
            (_.get(2, 0) * s3 - _.get(2, 1) * s1 + _.get(2, 2) * s0) * inv,
        );
    }

    /// Frobenius norm.
    pub fn norm(): f64 {
        let sum: f64 = 0.0;
        let idx: usize = 0;
        while (idx < 16) {
            sum = sum + _.data[idx] * _.data[idx];
            idx = idx + 1;
        }
        return na_sqrt(sum);
    }

    /// Approximate equality within `eps`.
    pub fn approx_eq(other: Matrix4, eps: f64): bool {
        let idx: usize = 0;
        while (idx < 16) {
            if (na_abs(_.data[idx] - other.data[idx]) > eps) {
                return false;
            }
            idx = idx + 1;
        }
        return true;
    }
}

/// Static 2x3 column-major matrix (`nalgebra::Matrix2x3<f64>`).
@[Copy, Clone, Debug, PartialEq]
pub struct Matrix2x3 {
    /// 6 column-major entries.
    pub data: [6]f64;

    /// Construct from row-major arguments.
    pub static fn new(m11: f64, m12: f64, m13: f64, m21: f64, m22: f64, m23: f64): Matrix2x3 {
        let d: [6]f64 = [m11, m21, m12, m22, m13, m23];
        return Matrix2x3{ data: d };
    }

    /// Zero 2x3 matrix.
    pub static fn zeros(): Matrix2x3 {
        let d: [6]f64 = [0.0, 0.0, 0.0, 0.0, 0.0, 0.0];
        return Matrix2x3{ data: d };
    }

    /// Multiply by `Vector3` yielding `Vector2`.
    pub fn mul_vec(v: Vector3): Vector2 {
        return Vector2.new(
            _.data[0] * v.x + _.data[2] * v.y + _.data[4] * v.z,
            _.data[1] * v.x + _.data[3] * v.y + _.data[5] * v.z,
        );
    }

    /// Transpose yielding `Matrix3x2`.
    pub fn transpose(): Matrix3x2 {
        return Matrix3x2.new(
            _.data[0], _.data[1],
            _.data[2], _.data[3],
            _.data[4], _.data[5],
        );
    }
}

/// Static 3x2 column-major matrix (`nalgebra::Matrix3x2<f64>`).
@[Copy, Clone, Debug, PartialEq]
pub struct Matrix3x2 {
    /// 6 column-major entries.
    pub data: [6]f64;

    /// Construct from row-major arguments.
    pub static fn new(m11: f64, m12: f64, m21: f64, m22: f64, m31: f64, m32: f64): Matrix3x2 {
        let d: [6]f64 = [m11, m21, m31, m12, m22, m32];
        return Matrix3x2{ data: d };
    }

    /// Zero 3x2 matrix.
    pub static fn zeros(): Matrix3x2 {
        let d: [6]f64 = [0.0, 0.0, 0.0, 0.0, 0.0, 0.0];
        return Matrix3x2{ data: d };
    }

    /// Multiply by `Vector2` yielding `Vector3`.
    pub fn mul_vec(v: Vector2): Vector3 {
        return Vector3.new(
            _.data[0] * v.x + _.data[3] * v.y,
            _.data[1] * v.x + _.data[4] * v.y,
            _.data[2] * v.x + _.data[5] * v.y,
        );
    }

    /// Transpose yielding `Matrix2x3`.
    pub fn transpose(): Matrix2x3 {
        return Matrix2x3.new(
            _.data[0], _.data[1], _.data[2],
            _.data[3], _.data[4], _.data[5],
        );
    }
}

/// Static 3x4 column-major matrix (`nalgebra::Matrix3x4<f64>`).
@[Copy, Clone, Debug, PartialEq]
pub struct Matrix3x4 {
    /// 12 column-major entries.
    pub data: [12]f64;

    /// Zero 3x4 matrix.
    pub static fn zeros(): Matrix3x4 {
        let d: [12]f64 = [0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0];
        return Matrix3x4{ data: d };
    }

    /// Read entry at `(row, col)`.
    pub fn get(row: usize, col: usize): f64 {
        if (row < 3 && col < 4) {
            return _.data[row + col * 3];
        }
        return 0.0;
    }

    /// Write entry at `(row, col)`.
    pub fn set(*_, row: usize, col: usize, val: f64) {
        if (row < 3 && col < 4) {
            _.data[row + col * 3] = val;
        }
    }

    /// Multiply by `Vector4` yielding `Vector3`.
    pub fn mul_vec(v: Vector4): Vector3 {
        return Vector3.new(
            _.get(0, 0) * v.x + _.get(0, 1) * v.y + _.get(0, 2) * v.z + _.get(0, 3) * v.w,
            _.get(1, 0) * v.x + _.get(1, 1) * v.y + _.get(1, 2) * v.z + _.get(1, 3) * v.w,
            _.get(2, 0) * v.x + _.get(2, 1) * v.y + _.get(2, 2) * v.z + _.get(2, 3) * v.w,
        );
    }
}

/// Static 6x6 column-major matrix (`nalgebra::Matrix6<f64>`).
@[Copy, Clone, Debug, PartialEq]
pub struct Matrix6 {
    /// 36 column-major entries.
    pub data: [36]f64;

    /// Zero 6x6 matrix.
    pub static fn zeros(): Matrix6 {
        let d: [36]f64 = [
            0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0,
            0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0,
            0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0,
        ];
        return Matrix6{ data: d };
    }

    /// Identity 6x6 matrix.
    pub static fn identity(): Matrix6 {
        let m = Matrix6.zeros();
        let d: usize = 0;
        while (d < 6) {
            m.data[d + d * 6] = 1.0;
            d = d + 1;
        }
        return m;
    }

    /// Read entry at `(row, col)`.
    pub fn get(row: usize, col: usize): f64 {
        if (row < 6 && col < 6) {
            return _.data[row + col * 6];
        }
        return 0.0;
    }

    /// Write entry at `(row, col)`.
    pub fn set(*_, row: usize, col: usize, val: f64) {
        if (row < 6 && col < 6) {
            _.data[row + col * 6] = val;
        }
    }

    /// Multiply by `Vector6`.
    pub fn mul_vec(v: Vector6): Vector6 {
        let out = Vector6.zeros();
        let r: usize = 0;
        while (r < 6) {
            let s: f64 = 0.0;
            let c: usize = 0;
            while (c < 6) {
                s = s + _.get(r, c) * v.data[c];
                c = c + 1;
            }
            out.data[r] = s;
            r = r + 1;
        }
        return out;
    }

    /// Trace of 6x6 matrix.
    pub fn trace(): f64 {
        return _.data[0] + _.data[7] + _.data[14] + _.data[21] + _.data[28] + _.data[35];
    }
}

/// Migrated `transpose_array!` macro helper (`nalgebra::base::construction`): transpose 2x2 array.
pub fn macro_transpose_array_2x2(a: [4]f64): [4]f64 {
    let out: [4]f64 = [a[0], a[2], a[1], a[3]];
    return out;
}

/// Migrated `transpose_array!` macro helper: transpose 3x3 array.
pub fn macro_transpose_array_3x3(a: [9]f64): [9]f64 {
    let out: [9]f64 = [
        a[0], a[3], a[6],
        a[1], a[4], a[7],
        a[2], a[5], a[8],
    ];
    return out;
}

/// Migrated `impl_constructors!` & `impl_constructors_from_data!` macro helper: build `Matrix3` from data.
pub fn macro_matrix3_from_data(col_major: [9]f64): Matrix3 {
    return Matrix3{ data: col_major };
}

/// Migrated `impl_from_into_asref_borrow_2D!` macro helper: convert 2x2 column-major array to `Matrix2`.
pub fn macro_from_array_2d_2x2(arr: [4]f64): Matrix2 {
    return Matrix2{ data: arr };
}

/// Migrated `impl_fmt!` macro helper (`nalgebra::base::matrix`): format summary tag for a matrix shape.
pub fn macro_impl_fmt_tag(nr: usize, nc: usize): usize {
    return nr * 1000 + nc;
}
/// Static 4x3 column-major matrix (`nalgebra::Matrix4x3<f64>`).
@[Copy, Clone, Debug, PartialEq]
pub struct Matrix4x3 {
    /// 12 column-major entries.
    pub data: [12]f64;

    /// Zero 4x3 matrix.
    pub static fn zeros(): Matrix4x3 {
        let d: [12]f64 = [0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0];
        return Matrix4x3{ data: d };
    }

    /// Read entry at `(r, c)`.
    pub fn get(r: usize, c: usize): f64 {
        if (r < 4 && c < 3) {
            return _.data[r + c * 4];
        }
        return 0.0;
    }

    /// Write entry at `(r, c)`.
    pub fn set(*_, r: usize, c: usize, val: f64) {
        if (r < 4 && c < 3) {
            _.data[r + c * 4] = val;
        }
    }

    /// Multiply by `Vector3` yielding `Vector4`.
    pub fn mul_vec(v: Vector3): Vector4 {
        return Vector4.new(
            _.get(0, 0) * v.x + _.get(0, 1) * v.y + _.get(0, 2) * v.z,
            _.get(1, 0) * v.x + _.get(1, 1) * v.y + _.get(1, 2) * v.z,
            _.get(2, 0) * v.x + _.get(2, 1) * v.y + _.get(2, 2) * v.z,
            _.get(3, 0) * v.x + _.get(3, 1) * v.y + _.get(3, 2) * v.z,
        );
    }

    /// Transpose yielding `Matrix3x4`.
    pub fn transpose(): Matrix3x4 {
        let out = Matrix3x4.zeros();
        let c: usize = 0;
        while (c < 3) {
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
    pub fn add(rhs: Matrix4x3): Matrix4x3 {
        let out = Matrix4x3.zeros();
        let idx: usize = 0;
        while (idx < 12) {
            out.data[idx] = _.data[idx] + rhs.data[idx];
            idx = idx + 1;
        }
        return out;
    }

    /// Scalar multiplication.
    pub fn scale(s: f64): Matrix4x3 {
        let out = Matrix4x3.zeros();
        let idx: usize = 0;
        while (idx < 12) {
            out.data[idx] = _.data[idx] * s;
            idx = idx + 1;
        }
        return out;
    }

    /// Frobenius norm.
    pub fn norm(): f64 {
        let acc: f64 = 0.0;
        let idx: usize = 0;
        while (idx < 12) {
            acc = acc + _.data[idx] * _.data[idx];
            idx = idx + 1;
        }
        return na_sqrt(acc);
    }
}

/// Static 2x4 column-major matrix (`nalgebra::Matrix2x4<f64>`).
@[Copy, Clone, Debug, PartialEq]
pub struct Matrix2x4 {
    /// 8 column-major entries.
    pub data: [8]f64;

    /// Zero 2x4 matrix.
    pub static fn zeros(): Matrix2x4 {
        let d: [8]f64 = [0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0];
        return Matrix2x4{ data: d };
    }

    /// Read entry at `(r, c)`.
    pub fn get(r: usize, c: usize): f64 {
        if (r < 2 && c < 4) {
            return _.data[r + c * 2];
        }
        return 0.0;
    }

    /// Write entry at `(r, c)`.
    pub fn set(*_, r: usize, c: usize, val: f64) {
        if (r < 2 && c < 4) {
            _.data[r + c * 2] = val;
        }
    }

    /// Multiply by `Vector4` yielding `Vector2`.
    pub fn mul_vec(v: Vector4): Vector2 {
        return Vector2.new(
            _.get(0, 0) * v.x + _.get(0, 1) * v.y + _.get(0, 2) * v.z + _.get(0, 3) * v.w,
            _.get(1, 0) * v.x + _.get(1, 1) * v.y + _.get(1, 2) * v.z + _.get(1, 3) * v.w,
        );
    }

    /// Transpose yielding `Matrix4x2`.
    pub fn transpose(): Matrix4x2 {
        let out = Matrix4x2.zeros();
        let c: usize = 0;
        while (c < 4) {
            let r: usize = 0;
            while (r < 2) {
                out.set(c, r, _.get(r, c));
                r = r + 1;
            }
            c = c + 1;
        }
        return out;
    }
}

/// Static 4x2 column-major matrix (`nalgebra::Matrix4x2<f64>`).
@[Copy, Clone, Debug, PartialEq]
pub struct Matrix4x2 {
    /// 8 column-major entries.
    pub data: [8]f64;

    /// Zero 4x2 matrix.
    pub static fn zeros(): Matrix4x2 {
        let d: [8]f64 = [0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0];
        return Matrix4x2{ data: d };
    }

    /// Read entry at `(r, c)`.
    pub fn get(r: usize, c: usize): f64 {
        if (r < 4 && c < 2) {
            return _.data[r + c * 4];
        }
        return 0.0;
    }

    /// Write entry at `(r, c)`.
    pub fn set(*_, r: usize, c: usize, val: f64) {
        if (r < 4 && c < 2) {
            _.data[r + c * 4] = val;
        }
    }

    /// Multiply by `Vector2` yielding `Vector4`.
    pub fn mul_vec(v: Vector2): Vector4 {
        return Vector4.new(
            _.get(0, 0) * v.x + _.get(0, 1) * v.y,
            _.get(1, 0) * v.x + _.get(1, 1) * v.y,
            _.get(2, 0) * v.x + _.get(2, 1) * v.y,
            _.get(3, 0) * v.x + _.get(3, 1) * v.y,
        );
    }

    /// Transpose yielding `Matrix2x4`.
    pub fn transpose(): Matrix2x4 {
        let out = Matrix2x4.zeros();
        let c: usize = 0;
        while (c < 2) {
            let r: usize = 0;
            while (r < 4) {
                out.set(c, r, _.get(r, c));
                r = r + 1;
            }
            c = c + 1;
        }
        return out;
    }
}

/// Static 5x5 column-major matrix (`nalgebra::Matrix5<f64>`).
@[Copy, Clone, Debug, PartialEq]
pub struct Matrix5 {
    /// 25 column-major entries.
    pub data: [25]f64;

    /// Zero 5x5 matrix.
    pub static fn zeros(): Matrix5 {
        let d: [25]f64 = [
            0.0, 0.0, 0.0, 0.0, 0.0,
            0.0, 0.0, 0.0, 0.0, 0.0,
            0.0, 0.0, 0.0, 0.0, 0.0,
            0.0, 0.0, 0.0, 0.0, 0.0,
            0.0, 0.0, 0.0, 0.0, 0.0,
        ];
        return Matrix5{ data: d };
    }

    /// Identity 5x5 matrix.
    pub static fn identity(): Matrix5 {
        let m = Matrix5.zeros();
        let d: usize = 0;
        while (d < 5) {
            m.data[d + d * 5] = 1.0;
            d = d + 1;
        }
        return m;
    }

    /// Read entry at `(r, c)`.
    pub fn get(r: usize, c: usize): f64 {
        if (r < 5 && c < 5) {
            return _.data[r + c * 5];
        }
        return 0.0;
    }

    /// Write entry at `(r, c)`.
    pub fn set(*_, r: usize, c: usize, val: f64) {
        if (r < 5 && c < 5) {
            _.data[r + c * 5] = val;
        }
    }

    /// Matrix trace.
    pub fn trace(): f64 {
        return _.data[0] + _.data[6] + _.data[12] + _.data[18] + _.data[24];
    }

    /// Matrix transpose.
    pub fn transpose(): Matrix5 {
        let out = Matrix5.zeros();
        let c: usize = 0;
        while (c < 5) {
            let r: usize = 0;
            while (r < 5) {
                out.set(c, r, _.get(r, c));
                r = r + 1;
            }
            c = c + 1;
        }
        return out;
    }

    /// Matrix multiplication.
    pub fn mul(rhs: Matrix5): Matrix5 {
        let out = Matrix5.zeros();
        let c: usize = 0;
        while (c < 5) {
            let r: usize = 0;
            while (r < 5) {
                let acc: f64 = 0.0;
                let k: usize = 0;
                while (k < 5) {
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

    /// Frobenius norm.
    pub fn norm(): f64 {
        let acc: f64 = 0.0;
        let idx: usize = 0;
        while (idx < 25) {
            acc = acc + _.data[idx] * _.data[idx];
            idx = idx + 1;
        }
        return na_sqrt(acc);
    }
}
