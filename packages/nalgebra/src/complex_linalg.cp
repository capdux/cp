// Source: crates.io/nalgebra (https://github.com/dimforge/nalgebra)
// Complex-valued vectors, matrices, Hermitian BLAS, and Complex LU / Cholesky / QR
// decompositions ported 1:1 from nalgebra::{base, linalg} over Complex<f64>.

import { Complex64, NA_EPSILON, na_abs, na_sqrt } from "./scalar.cp";
import { MatrixShape } from "./dimension.cp";

const FEATURE_STD: bool = true;
const FEATURE_ALLOC: bool = true;
const FEATURE_COMPLEX: bool = true;

/// Dynamically-sized complex column vector (`nalgebra::DVector<Complex<f64>>`).
@cfg(FEATURE_COMPLEX)
@[Clone, Debug, PartialEq]
pub struct CVector {
    /// Contiguous `Complex64` entries.
    pub data: []Complex64;

    /// Construct a zero `CVector` of length `n`.
    pub static fn zeros(n: usize): CVector {
        let out: []Complex64 = [];
        let idx: usize = 0;
        while (idx < n) {
            out.push(Complex64.zero());
            idx = idx + 1;
        }
        return CVector{ data: out };
    }

    /// Construct from a slice of `Complex64`.
    pub static fn from_vec(v: []Complex64): CVector {
        return CVector{ data: v };
    }

    /// Construct from parallel real and imaginary slices.
    pub static fn from_re_im(re: []f64, im: []f64): CVector {
        let n = if (re.len < im.len) { re.len } else { im.len };
        let out: []Complex64 = [];
        let idx: usize = 0;
        while (idx < n) {
            out.push(Complex64.new(re[idx], im[idx]));
            idx = idx + 1;
        }
        return CVector{ data: out };
    }

    /// Return vector length.
    pub fn len(): usize {
        return _.data.len;
    }

    /// Read entry at `idx`.
    pub fn at(idx: usize): Complex64 {
        if (idx < _.data.len) {
            return _.data[idx];
        }
        return Complex64.zero();
    }

    /// Write entry at `idx`.
    pub fn set(*_, idx: usize, val: Complex64): bool {
        if (idx >= _.data.len) {
            return false;
        }
        _.data[idx] = val;
        return true;
    }

    /// Deep clone.
    pub fn clone_vec(): CVector {
        let out: []Complex64 = [];
        let idx: usize = 0;
        while (idx < _.data.len) {
            out.push(_.data[idx]);
            idx = idx + 1;
        }
        return CVector{ data: out };
    }

    /// Hermitian inner product `sum(conj(self_i) * rhs_i)` (`dotc`).
    pub fn dotc(rhs: CVector): Complex64 {
        let n = if (_.data.len < rhs.data.len) { _.data.len } else { rhs.data.len };
        let acc = Complex64.zero();
        let idx: usize = 0;
        while (idx < n) {
            acc = acc.add(_.data[idx].conj().mul(rhs.data[idx]));
            idx = idx + 1;
        }
        return acc;
    }

    /// Non-conjugate bilinear dot product `sum(self_i * rhs_i)` (`dot`).
    pub fn dot(rhs: CVector): Complex64 {
        let n = if (_.data.len < rhs.data.len) { _.data.len } else { rhs.data.len };
        let acc = Complex64.zero();
        let idx: usize = 0;
        while (idx < n) {
            acc = acc.add(_.data[idx].mul(rhs.data[idx]));
            idx = idx + 1;
        }
        return acc;
    }

    /// Squared Euclidean norm `sum(|z_i|^2)`.
    pub fn norm_squared(): f64 {
        let acc: f64 = 0.0;
        let idx: usize = 0;
        while (idx < _.data.len) {
            acc = acc + _.data[idx].norm_sqr();
            idx = idx + 1;
        }
        return acc;
    }

    /// Euclidean norm.
    pub fn norm(): f64 {
        return na_sqrt(_.norm_squared());
    }

    /// Componentwise complex conjugate.
    pub fn conjugate(): CVector {
        let out: []Complex64 = [];
        let idx: usize = 0;
        while (idx < _.data.len) {
            out.push(_.data[idx].conj());
            idx = idx + 1;
        }
        return CVector{ data: out };
    }

    /// Vector addition.
    pub fn add(rhs: CVector): CVector {
        let n = if (_.data.len < rhs.data.len) { _.data.len } else { rhs.data.len };
        let out: []Complex64 = [];
        let idx: usize = 0;
        while (idx < n) {
            out.push(_.data[idx].add(rhs.data[idx]));
            idx = idx + 1;
        }
        return CVector{ data: out };
    }

    /// Vector subtraction.
    pub fn sub(rhs: CVector): CVector {
        let n = if (_.data.len < rhs.data.len) { _.data.len } else { rhs.data.len };
        let out: []Complex64 = [];
        let idx: usize = 0;
        while (idx < n) {
            out.push(_.data[idx].sub(rhs.data[idx]));
            idx = idx + 1;
        }
        return CVector{ data: out };
    }

    /// Complex scalar multiplication.
    pub fn scale_complex(s: Complex64): CVector {
        let out: []Complex64 = [];
        let idx: usize = 0;
        while (idx < _.data.len) {
            out.push(_.data[idx].mul(s));
            idx = idx + 1;
        }
        return CVector{ data: out };
    }

    /// Real scalar multiplication.
    pub fn scale(s: f64): CVector {
        let out: []Complex64 = [];
        let idx: usize = 0;
        while (idx < _.data.len) {
            out.push(_.data[idx].scale(s));
            idx = idx + 1;
        }
        return CVector{ data: out };
    }

    /// Normalize vector to unit Euclidean norm.
    pub fn normalize(): CVector {
        let n = _.norm();
        if (n <= NA_EPSILON) {
            return _.clone_vec();
        }
        return _.scale(1.0 / n);
    }
}

/// Dynamically-sized complex matrix (`nalgebra::DMatrix<Complex<f64>>`).
@cfg(FEATURE_COMPLEX)
@[Clone, Debug, PartialEq]
pub struct CMatrix {
    /// Column-major `Complex64` entries.
    pub data: []Complex64;
    /// Row count.
    pub nrows_val: usize;
    /// Column count.
    pub ncols_val: usize;

    /// Construct a zero `CMatrix` of shape `(nr, nc)`.
    pub static fn zeros(nr: usize, nc: usize): CMatrix {
        let out: []Complex64 = [];
        let total = nr * nc;
        let idx: usize = 0;
        while (idx < total) {
            out.push(Complex64.zero());
            idx = idx + 1;
        }
        return CMatrix{ data: out, nrows_val: nr, ncols_val: nc };
    }

    /// Construct a complex identity matrix.
    pub static fn identity(nr: usize, nc: usize): CMatrix {
        let m = CMatrix.zeros(nr, nc);
        let lim = if (nr < nc) { nr } else { nc };
        let k: usize = 0;
        while (k < lim) {
            m.data[k + k * nr] = Complex64.one();
            k = k + 1;
        }
        return m;
    }

    /// Matrix shape.
    pub fn shape(): MatrixShape {
        return MatrixShape.new(_.nrows_val, _.ncols_val);
    }

    /// Read entry at `(r, c)`.
    pub fn get(r: usize, c: usize): Complex64 {
        if (r < _.nrows_val && c < _.ncols_val) {
            let idx = r + c * _.nrows_val;
            if (idx < _.data.len) {
                return _.data[idx];
            }
        }
        return Complex64.zero();
    }

    /// Write entry at `(r, c)`.
    pub fn set(*_, r: usize, c: usize, val: Complex64) {
        if (r < _.nrows_val && c < _.ncols_val) {
            let idx = r + c * _.nrows_val;
            if (idx < _.data.len) {
                _.data[idx] = val;
            }
        }
    }

    /// Deep clone.
    pub fn clone_mat(): CMatrix {
        let out: []Complex64 = [];
        let idx: usize = 0;
        while (idx < _.data.len) {
            out.push(_.data[idx]);
            idx = idx + 1;
        }
        return CMatrix{ data: out, nrows_val: _.nrows_val, ncols_val: _.ncols_val };
    }

    /// Transpose `A^T` (without conjugation).
    pub fn transpose(): CMatrix {
        let out = CMatrix.zeros(_.ncols_val, _.nrows_val);
        let c: usize = 0;
        while (c < _.ncols_val) {
            let r: usize = 0;
            while (r < _.nrows_val) {
                out.set(c, r, _.get(r, c));
                r = r + 1;
            }
            c = c + 1;
        }
        return out;
    }

    /// Conjugate transpose (Hermitian adjoint) `A^H` (`adjoint`).
    pub fn adjoint(): CMatrix {
        let out = CMatrix.zeros(_.ncols_val, _.nrows_val);
        let c: usize = 0;
        while (c < _.ncols_val) {
            let r: usize = 0;
            while (r < _.nrows_val) {
                out.set(c, r, _.get(r, c).conj());
                r = r + 1;
            }
            c = c + 1;
        }
        return out;
    }

    /// Swap rows `r1` and `r2`.
    pub fn swap_rows(*_, r1: usize, r2: usize) {
        if (r1 == r2 || r1 >= _.nrows_val || r2 >= _.nrows_val) {
            return;
        }
        let c: usize = 0;
        while (c < _.ncols_val) {
            let tmp = _.get(r1, c);
            _.set(r1, c, _.get(r2, c));
            _.set(r2, c, tmp);
            c = c + 1;
        }
    }

    /// Matrix addition.
    pub fn add(rhs: CMatrix): CMatrix {
        let out = CMatrix.zeros(_.nrows_val, _.ncols_val);
        let idx: usize = 0;
        while (idx < _.data.len && idx < rhs.data.len) {
            out.data[idx] = _.data[idx].add(rhs.data[idx]);
            idx = idx + 1;
        }
        return out;
    }

    /// Matrix subtraction.
    pub fn sub(rhs: CMatrix): CMatrix {
        let out = CMatrix.zeros(_.nrows_val, _.ncols_val);
        let idx: usize = 0;
        while (idx < _.data.len && idx < rhs.data.len) {
            out.data[idx] = _.data[idx].sub(rhs.data[idx]);
            idx = idx + 1;
        }
        return out;
    }

    /// Matrix-matrix multiplication `self * rhs`.
    pub fn mul(rhs: CMatrix): CMatrix {
        let out = CMatrix.zeros(_.nrows_val, rhs.ncols_val);
        let c: usize = 0;
        while (c < rhs.ncols_val) {
            let r: usize = 0;
            while (r < _.nrows_val) {
                let acc = Complex64.zero();
                let k: usize = 0;
                while (k < _.ncols_val) {
                    acc = acc.add(_.get(r, k).mul(rhs.get(k, c)));
                    k = k + 1;
                }
                out.set(r, c, acc);
                r = r + 1;
            }
            c = c + 1;
        }
        return out;
    }

    /// Matrix-vector multiplication `self * v`.
    pub fn mul_vec(v: CVector): CVector {
        let out = CVector.zeros(_.nrows_val);
        let r: usize = 0;
        while (r < _.nrows_val) {
            let acc = Complex64.zero();
            let c: usize = 0;
            while (c < _.ncols_val) {
                acc = acc.add(_.get(r, c).mul(v.at(c)));
                c = c + 1;
            }
            out.data[r] = acc;
            r = r + 1;
        }
        return out;
    }

    /// Adjoint matrix-vector multiplication `self^H * v` (`ad_mul`).
    pub fn ad_mul_vec(v: CVector): CVector {
        let out = CVector.zeros(_.ncols_val);
        let c: usize = 0;
        while (c < _.ncols_val) {
            let acc = Complex64.zero();
            let r: usize = 0;
            while (r < _.nrows_val) {
                acc = acc.add(_.get(r, c).conj().mul(v.at(r)));
                r = r + 1;
            }
            out.data[c] = acc;
            c = c + 1;
        }
        return out;
    }

    /// Trace `sum(a_kk)`.
    pub fn trace(): Complex64 {
        let lim = if (_.nrows_val < _.ncols_val) { _.nrows_val } else { _.ncols_val };
        let acc = Complex64.zero();
        let k: usize = 0;
        while (k < lim) {
            acc = acc.add(_.get(k, k));
            k = k + 1;
        }
        return acc;
    }

    /// Frobenius norm `sqrt(sum(|a_ij|^2))`.
    pub fn norm(): f64 {
        let acc: f64 = 0.0;
        let idx: usize = 0;
        while (idx < _.data.len) {
            acc = acc + _.data[idx].norm_sqr();
            idx = idx + 1;
        }
        return na_sqrt(acc);
    }

    /// Returns `true` if `self == self^H` within `eps` (`is_hermitian`).
    pub fn is_hermitian(eps: f64): bool {
        if (_.nrows_val != _.ncols_val) {
            return false;
        }
        let c: usize = 0;
        while (c < _.ncols_val) {
            let r = c;
            while (r < _.nrows_val) {
                if (!_.get(r, c).approx_eq(_.get(c, r).conj(), eps)) {
                    return false;
                }
                r = r + 1;
            }
            c = c + 1;
        }
        return true;
    }

    /// Returns `true` if `self^H * self == I` within `eps` (`is_unitary`).
    pub fn is_unitary(eps: f64): bool {
        let prod = _.adjoint().mul(_);
        let n = prod.nrows_val;
        let c: usize = 0;
        while (c < n) {
            let r: usize = 0;
            while (r < n) {
                let target = if (r == c) { Complex64.one() } else { Complex64.zero() };
                if (!prod.get(r, c).approx_eq(target, eps)) {
                    return false;
                }
                r = r + 1;
            }
            c = c + 1;
        }
        return true;
    }
}

/// Complex partial-pivoting LU decomposition `P * A = L * U`.
@cfg(FEATURE_COMPLEX)
@[Clone, Debug, PartialEq]
pub struct ComplexLU {
    /// Packed complex `L` and `U` factors.
    pub lu: CMatrix;
    /// Row pivot permutation indices.
    pub pivots: []usize;
    /// Sign of permutation (`+1.0` or `-1.0`).
    pub perm_sign: f64;

    /// Compute complex LU decomposition of square `mat`.
    pub static fn new(mat: CMatrix): ComplexLU {
        let n = mat.nrows_val;
        let lu = mat.clone_mat();
        let piv: []usize = [];
        let idx: usize = 0;
        while (idx < n) {
            piv.push(idx);
            idx = idx + 1;
        }
        let sign: f64 = 1.0;
        let k: usize = 0;
        while (k < n) {
            let best_r = k;
            let best_n = lu.get(k, k).norm();
            let r = k + 1;
            while (r < n) {
                let nr = lu.get(r, k).norm();
                if (nr > best_n) {
                    best_n = nr;
                    best_r = r;
                }
                r = r + 1;
            }
            if (best_r != k) {
                lu.swap_rows(k, best_r);
                let tmp = piv[k];
                piv[k] = piv[best_r];
                piv[best_r] = tmp;
                sign = -sign;
            }
            let diag = lu.get(k, k);
            if (diag.norm() > NA_EPSILON) {
                let inv_d = diag.inv();
                let r2 = k + 1;
                while (r2 < n) {
                    let mult = lu.get(r2, k).mul(inv_d);
                    lu.set(r2, k, mult);
                    let c = k + 1;
                    while (c < n) {
                        lu.set(r2, c, lu.get(r2, c).sub(mult.mul(lu.get(k, c))));
                        c = c + 1;
                    }
                    r2 = r2 + 1;
                }
            }
            k = k + 1;
        }
        return ComplexLU{ lu: lu, pivots: piv, perm_sign: sign };
    }

    /// Complex determinant `det(A)`.
    pub fn determinant(): Complex64 {
        let n = _.lu.nrows_val;
        let det = Complex64.new(_.perm_sign, 0.0);
        let k: usize = 0;
        while (k < n) {
            det = det.mul(_.lu.get(k, k));
            k = k + 1;
        }
        return det;
    }

    /// Solve complex linear system `A * x = b`.
    pub fn solve_vec(b: CVector): CVector? {
        let n = _.lu.nrows_val;
        let x = CVector.zeros(n);
        let r: usize = 0;
        while (r < n) {
            x.data[r] = b.at(_.pivots[r]);
            r = r + 1;
        }
        // Forward substitution (unit lower)
        let i_idx: usize = 0;
        while (i_idx < n) {
            let acc = x.data[i_idx];
            let k: usize = 0;
            while (k < i_idx) {
                acc = acc.sub(_.lu.get(i_idx, k).mul(x.data[k]));
                k = k + 1;
            }
            x.data[i_idx] = acc;
            i_idx = i_idx + 1;
        }
        // Back substitution (upper)
        let rev: usize = 0;
        while (rev < n) {
            let r2 = n - 1 - rev;
            let acc = x.data[r2];
            let k = r2 + 1;
            while (k < n) {
                acc = acc.sub(_.lu.get(r2, k).mul(x.data[k]));
                k = k + 1;
            }
            let diag = _.lu.get(r2, r2);
            if (diag.norm() <= NA_EPSILON) {
                return null;
            }
            x.data[r2] = acc.mul(diag.inv());
            rev = rev + 1;
        }
        return x;
    }
}

/// Complex Cholesky decomposition `A = L * L^H` for Hermitian positive definite matrices.
@cfg(FEATURE_COMPLEX)
@[Clone, Debug, PartialEq]
pub struct ComplexCholesky {
    /// Lower triangular complex factor `L`.
    pub chol: CMatrix;

    /// Compute Hermitian Cholesky factorization of `mat`.
    pub static fn new(mat: CMatrix): ComplexCholesky? {
        let n = mat.nrows_val;
        if (n != mat.ncols_val) {
            return null;
        }
        let l_mat = CMatrix.zeros(n, n);
        let j: usize = 0;
        while (j < n) {
            let acc = mat.get(j, j).re;
            let k: usize = 0;
            while (k < j) {
                acc = acc - l_mat.get(j, k).norm_sqr();
                k = k + 1;
            }
            if (acc <= 0.0) {
                return null;
            }
            let diag = na_sqrt(acc);
            l_mat.set(j, j, Complex64.new(diag, 0.0));
            let inv_d = 1.0 / diag;
            let r = j + 1;
            while (r < n) {
                let s = mat.get(r, j);
                let k2: usize = 0;
                while (k2 < j) {
                    s = s.sub(l_mat.get(r, k2).mul(l_mat.get(j, k2).conj()));
                    k2 = k2 + 1;
                }
                l_mat.set(r, j, s.scale(inv_d));
                r = r + 1;
            }
            j = j + 1;
        }
        return ComplexCholesky{ chol: l_mat };
    }
}
/// Complex QR decomposition `A = Q * R` via Modified Gram-Schmidt (`ComplexQR`).
@cfg(FEATURE_COMPLEX)
@[Clone, Debug, PartialEq]
pub struct ComplexQR {
    /// Unitary matrix `Q` (`Q^H * Q = I`).
    pub q_mat: CMatrix;
    /// Upper triangular complex matrix `R`.
    pub r_mat: CMatrix;

    /// Compute complex QR decomposition of `mat` (`m >= n`).
    pub static fn new(mat: CMatrix): ComplexQR {
        let nr = mat.nrows_val;
        let nc = mat.ncols_val;
        let q = CMatrix.zeros(nr, nc);
        let r = CMatrix.zeros(nc, nc);
        let j: usize = 0;
        while (j < nc) {
            let v = CVector.zeros(nr);
            let row: usize = 0;
            while (row < nr) {
                v.data[row] = mat.get(row, j);
                row = row + 1;
            }
            let i_idx: usize = 0;
            while (i_idx < j) {
                let qi = CVector.zeros(nr);
                let r2: usize = 0;
                while (r2 < nr) {
                    qi.data[r2] = q.get(r2, i_idx);
                    r2 = r2 + 1;
                }
                let rij = qi.dotc(v);
                r.set(i_idx, j, rij);
                v = v.sub(qi.scale_complex(rij));
                i_idx = i_idx + 1;
            }
            let rjj = v.norm();
            r.set(j, j, Complex64.new(rjj, 0.0));
            if (rjj > NA_EPSILON) {
                let inv_r = 1.0 / rjj;
                let r3: usize = 0;
                while (r3 < nr) {
                    q.set(r3, j, v.data[r3].scale(inv_r));
                    r3 = r3 + 1;
                }
            }
            j = j + 1;
        }
        return ComplexQR{ q_mat: q, r_mat: r };
    }

    /// Recompose `Q * R`.
    pub fn recompose(): CMatrix {
        return _.q_mat.mul(_.r_mat);
    }
}

/// Complex BLAS Level-1 `axpy`: `y = alpha * x + beta * y`.
@cfg(FEATURE_COMPLEX)
pub fn cblas_axpy(y: *CVector, alpha: Complex64, x: CVector, beta: Complex64) {
    let n = if (y.data.len < x.data.len) { y.data.len } else { x.data.len };
    let idx: usize = 0;
    while (idx < n) {
        y.data[idx] = alpha.mul(x.data[idx]).add(beta.mul(y.data[idx]));
        idx = idx + 1;
    }
}

/// Complex BLAS Level-2 `gerc`: `A = alpha * x * y^H + A`.
@cfg(FEATURE_COMPLEX)
pub fn cblas_gerc(a: *CMatrix, alpha: Complex64, x: CVector, y: CVector) {
    let nr = a.nrows_val;
    let nc = a.ncols_val;
    let c: usize = 0;
    while (c < nc) {
        let ay = alpha.mul(y.at(c).conj());
        let r: usize = 0;
        while (r < nr) {
            a.set(r, c, a.get(r, c).add(x.at(r).mul(ay)));
            r = r + 1;
        }
        c = c + 1;
    }
}
/// Static 2x2 complex matrix (`nalgebra::Matrix2<Complex<f64>>`).
@cfg(FEATURE_COMPLEX)
@[Copy, Clone, Debug, PartialEq]
pub struct CMatrix2 {
    /// 4 column-major `Complex64` entries.
    pub data: [4]Complex64;

    /// Zero 2x2 complex matrix.
    pub static fn zeros(): CMatrix2 {
        let d: [4]Complex64 = [Complex64.zero(), Complex64.zero(), Complex64.zero(), Complex64.zero()];
        return CMatrix2{ data: d };
    }

    /// Identity 2x2 complex matrix.
    pub static fn identity(): CMatrix2 {
        let m = CMatrix2.zeros();
        let d: usize = 0;
        while (d < 2) {
            m.data[d + d * 2] = Complex64.one();
            d = d + 1;
        }
        return m;
    }

    /// Read entry at `(r, c)`.
    pub fn get(r: usize, c: usize): Complex64 {
        if (r < 2 && c < 2) { return _.data[r + c * 2]; }
        return Complex64.zero();
    }

    /// Write entry at `(r, c)`.
    pub fn set(*_, r: usize, c: usize, val: Complex64) {
        if (r < 2 && c < 2) { _.data[r + c * 2] = val; }
    }

    /// Conjugate transpose (Hermitian adjoint) `self^H`.
    pub fn adjoint(): CMatrix2 {
        let out = CMatrix2.zeros();
        let c: usize = 0;
        while (c < 2) {
            let r: usize = 0;
            while (r < 2) {
                out.set(c, r, _.get(r, c).conj());
                r = r + 1;
            }
            c = c + 1;
        }
        return out;
    }

    /// Complex matrix addition.
    pub fn add(rhs: CMatrix2): CMatrix2 {
        let out = CMatrix2.zeros();
        let idx: usize = 0;
        while (idx < 4) { out.data[idx] = _.data[idx].add(rhs.data[idx]); idx = idx + 1; }
        return out;
    }

    /// Complex matrix subtraction.
    pub fn sub(rhs: CMatrix2): CMatrix2 {
        let out = CMatrix2.zeros();
        let idx: usize = 0;
        while (idx < 4) { out.data[idx] = _.data[idx].sub(rhs.data[idx]); idx = idx + 1; }
        return out;
    }

    /// Complex matrix multiplication `self * rhs`.
    pub fn mul(rhs: CMatrix2): CMatrix2 {
        let out = CMatrix2.zeros();
        let c: usize = 0;
        while (c < 2) {
            let r: usize = 0;
            while (r < 2) {
                let acc = Complex64.zero();
                let k: usize = 0;
                while (k < 2) {
                    acc = acc.add(_.get(r, k).mul(rhs.get(k, c)));
                    k = k + 1;
                }
                out.set(r, c, acc);
                r = r + 1;
            }
            c = c + 1;
        }
        return out;
    }

    /// Complex trace.
    pub fn trace(): Complex64 {
        let acc = Complex64.zero();
        let k: usize = 0;
        while (k < 2) { acc = acc.add(_.get(k, k)); k = k + 1; }
        return acc;
    }

    /// Frobenius norm.
    pub fn norm(): f64 {
        let acc: f64 = 0.0;
        let idx: usize = 0;
        while (idx < 4) { acc = acc + _.data[idx].norm_sqr(); idx = idx + 1; }
        return na_sqrt(acc);
    }
}


/// Static 3x3 complex matrix (`nalgebra::Matrix3<Complex<f64>>`).
@cfg(FEATURE_COMPLEX)
@[Copy, Clone, Debug, PartialEq]
pub struct CMatrix3 {
    /// 9 column-major `Complex64` entries.
    pub data: [9]Complex64;

    /// Zero 3x3 complex matrix.
    pub static fn zeros(): CMatrix3 {
        let d: [9]Complex64 = [Complex64.zero(), Complex64.zero(), Complex64.zero(), Complex64.zero(), Complex64.zero(), Complex64.zero(), Complex64.zero(), Complex64.zero(), Complex64.zero()];
        return CMatrix3{ data: d };
    }

    /// Identity 3x3 complex matrix.
    pub static fn identity(): CMatrix3 {
        let m = CMatrix3.zeros();
        let d: usize = 0;
        while (d < 3) {
            m.data[d + d * 3] = Complex64.one();
            d = d + 1;
        }
        return m;
    }

    /// Read entry at `(r, c)`.
    pub fn get(r: usize, c: usize): Complex64 {
        if (r < 3 && c < 3) { return _.data[r + c * 3]; }
        return Complex64.zero();
    }

    /// Write entry at `(r, c)`.
    pub fn set(*_, r: usize, c: usize, val: Complex64) {
        if (r < 3 && c < 3) { _.data[r + c * 3] = val; }
    }

    /// Conjugate transpose (Hermitian adjoint) `self^H`.
    pub fn adjoint(): CMatrix3 {
        let out = CMatrix3.zeros();
        let c: usize = 0;
        while (c < 3) {
            let r: usize = 0;
            while (r < 3) {
                out.set(c, r, _.get(r, c).conj());
                r = r + 1;
            }
            c = c + 1;
        }
        return out;
    }

    /// Complex matrix addition.
    pub fn add(rhs: CMatrix3): CMatrix3 {
        let out = CMatrix3.zeros();
        let idx: usize = 0;
        while (idx < 9) { out.data[idx] = _.data[idx].add(rhs.data[idx]); idx = idx + 1; }
        return out;
    }

    /// Complex matrix subtraction.
    pub fn sub(rhs: CMatrix3): CMatrix3 {
        let out = CMatrix3.zeros();
        let idx: usize = 0;
        while (idx < 9) { out.data[idx] = _.data[idx].sub(rhs.data[idx]); idx = idx + 1; }
        return out;
    }

    /// Complex matrix multiplication `self * rhs`.
    pub fn mul(rhs: CMatrix3): CMatrix3 {
        let out = CMatrix3.zeros();
        let c: usize = 0;
        while (c < 3) {
            let r: usize = 0;
            while (r < 3) {
                let acc = Complex64.zero();
                let k: usize = 0;
                while (k < 3) {
                    acc = acc.add(_.get(r, k).mul(rhs.get(k, c)));
                    k = k + 1;
                }
                out.set(r, c, acc);
                r = r + 1;
            }
            c = c + 1;
        }
        return out;
    }

    /// Complex trace.
    pub fn trace(): Complex64 {
        let acc = Complex64.zero();
        let k: usize = 0;
        while (k < 3) { acc = acc.add(_.get(k, k)); k = k + 1; }
        return acc;
    }

    /// Frobenius norm.
    pub fn norm(): f64 {
        let acc: f64 = 0.0;
        let idx: usize = 0;
        while (idx < 9) { acc = acc + _.data[idx].norm_sqr(); idx = idx + 1; }
        return na_sqrt(acc);
    }
}


/// Static 4x4 complex matrix (`nalgebra::Matrix4<Complex<f64>>`).
@cfg(FEATURE_COMPLEX)
@[Copy, Clone, Debug, PartialEq]
pub struct CMatrix4 {
    /// 16 column-major `Complex64` entries.
    pub data: [16]Complex64;

    /// Zero 4x4 complex matrix.
    pub static fn zeros(): CMatrix4 {
        let d: [16]Complex64 = [Complex64.zero(), Complex64.zero(), Complex64.zero(), Complex64.zero(), Complex64.zero(), Complex64.zero(), Complex64.zero(), Complex64.zero(), Complex64.zero(), Complex64.zero(), Complex64.zero(), Complex64.zero(), Complex64.zero(), Complex64.zero(), Complex64.zero(), Complex64.zero()];
        return CMatrix4{ data: d };
    }

    /// Identity 4x4 complex matrix.
    pub static fn identity(): CMatrix4 {
        let m = CMatrix4.zeros();
        let d: usize = 0;
        while (d < 4) {
            m.data[d + d * 4] = Complex64.one();
            d = d + 1;
        }
        return m;
    }

    /// Read entry at `(r, c)`.
    pub fn get(r: usize, c: usize): Complex64 {
        if (r < 4 && c < 4) { return _.data[r + c * 4]; }
        return Complex64.zero();
    }

    /// Write entry at `(r, c)`.
    pub fn set(*_, r: usize, c: usize, val: Complex64) {
        if (r < 4 && c < 4) { _.data[r + c * 4] = val; }
    }

    /// Conjugate transpose (Hermitian adjoint) `self^H`.
    pub fn adjoint(): CMatrix4 {
        let out = CMatrix4.zeros();
        let c: usize = 0;
        while (c < 4) {
            let r: usize = 0;
            while (r < 4) {
                out.set(c, r, _.get(r, c).conj());
                r = r + 1;
            }
            c = c + 1;
        }
        return out;
    }

    /// Complex matrix addition.
    pub fn add(rhs: CMatrix4): CMatrix4 {
        let out = CMatrix4.zeros();
        let idx: usize = 0;
        while (idx < 16) { out.data[idx] = _.data[idx].add(rhs.data[idx]); idx = idx + 1; }
        return out;
    }

    /// Complex matrix subtraction.
    pub fn sub(rhs: CMatrix4): CMatrix4 {
        let out = CMatrix4.zeros();
        let idx: usize = 0;
        while (idx < 16) { out.data[idx] = _.data[idx].sub(rhs.data[idx]); idx = idx + 1; }
        return out;
    }

    /// Complex matrix multiplication `self * rhs`.
    pub fn mul(rhs: CMatrix4): CMatrix4 {
        let out = CMatrix4.zeros();
        let c: usize = 0;
        while (c < 4) {
            let r: usize = 0;
            while (r < 4) {
                let acc = Complex64.zero();
                let k: usize = 0;
                while (k < 4) {
                    acc = acc.add(_.get(r, k).mul(rhs.get(k, c)));
                    k = k + 1;
                }
                out.set(r, c, acc);
                r = r + 1;
            }
            c = c + 1;
        }
        return out;
    }

    /// Complex trace.
    pub fn trace(): Complex64 {
        let acc = Complex64.zero();
        let k: usize = 0;
        while (k < 4) { acc = acc.add(_.get(k, k)); k = k + 1; }
        return acc;
    }

    /// Frobenius norm.
    pub fn norm(): f64 {
        let acc: f64 = 0.0;
        let idx: usize = 0;
        while (idx < 16) { acc = acc + _.data[idx].norm_sqr(); idx = idx + 1; }
        return na_sqrt(acc);
    }
}

/// Static 2D complex column vector (`nalgebra::Vector2<Complex<f64>>`).
@cfg(FEATURE_COMPLEX)
@[Copy, Clone, Debug, PartialEq]
pub struct CVector2 {
    /// 2 contiguous `Complex64` entries.
    pub data: [2]Complex64;

    /// Zero 2D complex vector.
    pub static fn zeros(): CVector2 {
        let d: [2]Complex64 = [Complex64.zero(), Complex64.zero()];
        return CVector2{ data: d };
    }
    /// Read component `idx`.
    pub fn at(idx: usize): Complex64 {
        if (idx < 2) { return _.data[idx]; }
        return Complex64.zero();
    }
    /// Write component `idx`.
    pub fn set(*_, idx: usize, val: Complex64) {
        if (idx < 2) { _.data[idx] = val; }
    }
    /// Vector addition.
    pub fn add(rhs: CVector2): CVector2 {
        let out = CVector2.zeros();
        let idx: usize = 0;
        while (idx < 2) { out.data[idx] = _.data[idx].add(rhs.data[idx]); idx = idx + 1; }
        return out;
    }
    /// Vector subtraction.
    pub fn sub(rhs: CVector2): CVector2 {
        let out = CVector2.zeros();
        let idx: usize = 0;
        while (idx < 2) { out.data[idx] = _.data[idx].sub(rhs.data[idx]); idx = idx + 1; }
        return out;
    }
    /// Real scalar multiplication.
    pub fn scale(s: f64): CVector2 {
        let out = CVector2.zeros();
        let idx: usize = 0;
        while (idx < 2) { out.data[idx] = _.data[idx].scale(s); idx = idx + 1; }
        return out;
    }
    /// Complex scalar multiplication.
    pub fn scale_complex(s: Complex64): CVector2 {
        let out = CVector2.zeros();
        let idx: usize = 0;
        while (idx < 2) { out.data[idx] = _.data[idx].mul(s); idx = idx + 1; }
        return out;
    }
    /// Complex conjugate.
    pub fn conjugate(): CVector2 {
        let out = CVector2.zeros();
        let idx: usize = 0;
        while (idx < 2) { out.data[idx] = _.data[idx].conj(); idx = idx + 1; }
        return out;
    }
    /// Hermitian inner product `sum(conj(self_i) * rhs_i)`.
    pub fn dotc(rhs: CVector2): Complex64 {
        let acc = Complex64.zero();
        let idx: usize = 0;
        while (idx < 2) { acc = acc.add(_.data[idx].conj().mul(rhs.data[idx])); idx = idx + 1; }
        return acc;
    }
    /// Euclidean norm.
    pub fn norm(): f64 {
        let acc: f64 = 0.0;
        let idx: usize = 0;
        while (idx < 2) { acc = acc + _.data[idx].norm_sqr(); idx = idx + 1; }
        return na_sqrt(acc);
    }
    /// Normalize to unit Euclidean norm.
    pub fn normalize(): CVector2 {
        let nrm = _.norm();
        if (nrm <= NA_EPSILON) { return CVector2.zeros(); }
        return _.scale(1.0 / nrm);
    }
}

/// Multiply static `CMatrix2` by `CVector2`.
@cfg(FEATURE_COMPLEX)
pub fn cmatrix2_mul_vec(m: CMatrix2, v: CVector2): CVector2 {
    let out = CVector2.zeros();
    let r: usize = 0;
    while (r < 2) {
        let acc = Complex64.zero();
        let c: usize = 0;
        while (c < 2) { acc = acc.add(m.get(r, c).mul(v.data[c])); c = c + 1; }
        out.data[r] = acc;
        r = r + 1;
    }
    return out;
}


/// Static 3D complex column vector (`nalgebra::Vector3<Complex<f64>>`).
@cfg(FEATURE_COMPLEX)
@[Copy, Clone, Debug, PartialEq]
pub struct CVector3 {
    /// 3 contiguous `Complex64` entries.
    pub data: [3]Complex64;

    /// Zero 3D complex vector.
    pub static fn zeros(): CVector3 {
        let d: [3]Complex64 = [Complex64.zero(), Complex64.zero(), Complex64.zero()];
        return CVector3{ data: d };
    }
    /// Read component `idx`.
    pub fn at(idx: usize): Complex64 {
        if (idx < 3) { return _.data[idx]; }
        return Complex64.zero();
    }
    /// Write component `idx`.
    pub fn set(*_, idx: usize, val: Complex64) {
        if (idx < 3) { _.data[idx] = val; }
    }
    /// Vector addition.
    pub fn add(rhs: CVector3): CVector3 {
        let out = CVector3.zeros();
        let idx: usize = 0;
        while (idx < 3) { out.data[idx] = _.data[idx].add(rhs.data[idx]); idx = idx + 1; }
        return out;
    }
    /// Vector subtraction.
    pub fn sub(rhs: CVector3): CVector3 {
        let out = CVector3.zeros();
        let idx: usize = 0;
        while (idx < 3) { out.data[idx] = _.data[idx].sub(rhs.data[idx]); idx = idx + 1; }
        return out;
    }
    /// Real scalar multiplication.
    pub fn scale(s: f64): CVector3 {
        let out = CVector3.zeros();
        let idx: usize = 0;
        while (idx < 3) { out.data[idx] = _.data[idx].scale(s); idx = idx + 1; }
        return out;
    }
    /// Complex scalar multiplication.
    pub fn scale_complex(s: Complex64): CVector3 {
        let out = CVector3.zeros();
        let idx: usize = 0;
        while (idx < 3) { out.data[idx] = _.data[idx].mul(s); idx = idx + 1; }
        return out;
    }
    /// Complex conjugate.
    pub fn conjugate(): CVector3 {
        let out = CVector3.zeros();
        let idx: usize = 0;
        while (idx < 3) { out.data[idx] = _.data[idx].conj(); idx = idx + 1; }
        return out;
    }
    /// Hermitian inner product `sum(conj(self_i) * rhs_i)`.
    pub fn dotc(rhs: CVector3): Complex64 {
        let acc = Complex64.zero();
        let idx: usize = 0;
        while (idx < 3) { acc = acc.add(_.data[idx].conj().mul(rhs.data[idx])); idx = idx + 1; }
        return acc;
    }
    /// Euclidean norm.
    pub fn norm(): f64 {
        let acc: f64 = 0.0;
        let idx: usize = 0;
        while (idx < 3) { acc = acc + _.data[idx].norm_sqr(); idx = idx + 1; }
        return na_sqrt(acc);
    }
    /// Normalize to unit Euclidean norm.
    pub fn normalize(): CVector3 {
        let nrm = _.norm();
        if (nrm <= NA_EPSILON) { return CVector3.zeros(); }
        return _.scale(1.0 / nrm);
    }
}

/// Multiply static `CMatrix3` by `CVector3`.
@cfg(FEATURE_COMPLEX)
pub fn cmatrix3_mul_vec(m: CMatrix3, v: CVector3): CVector3 {
    let out = CVector3.zeros();
    let r: usize = 0;
    while (r < 3) {
        let acc = Complex64.zero();
        let c: usize = 0;
        while (c < 3) { acc = acc.add(m.get(r, c).mul(v.data[c])); c = c + 1; }
        out.data[r] = acc;
        r = r + 1;
    }
    return out;
}


/// Static 4D complex column vector (`nalgebra::Vector4<Complex<f64>>`).
@cfg(FEATURE_COMPLEX)
@[Copy, Clone, Debug, PartialEq]
pub struct CVector4 {
    /// 4 contiguous `Complex64` entries.
    pub data: [4]Complex64;

    /// Zero 4D complex vector.
    pub static fn zeros(): CVector4 {
        let d: [4]Complex64 = [Complex64.zero(), Complex64.zero(), Complex64.zero(), Complex64.zero()];
        return CVector4{ data: d };
    }
    /// Read component `idx`.
    pub fn at(idx: usize): Complex64 {
        if (idx < 4) { return _.data[idx]; }
        return Complex64.zero();
    }
    /// Write component `idx`.
    pub fn set(*_, idx: usize, val: Complex64) {
        if (idx < 4) { _.data[idx] = val; }
    }
    /// Vector addition.
    pub fn add(rhs: CVector4): CVector4 {
        let out = CVector4.zeros();
        let idx: usize = 0;
        while (idx < 4) { out.data[idx] = _.data[idx].add(rhs.data[idx]); idx = idx + 1; }
        return out;
    }
    /// Vector subtraction.
    pub fn sub(rhs: CVector4): CVector4 {
        let out = CVector4.zeros();
        let idx: usize = 0;
        while (idx < 4) { out.data[idx] = _.data[idx].sub(rhs.data[idx]); idx = idx + 1; }
        return out;
    }
    /// Real scalar multiplication.
    pub fn scale(s: f64): CVector4 {
        let out = CVector4.zeros();
        let idx: usize = 0;
        while (idx < 4) { out.data[idx] = _.data[idx].scale(s); idx = idx + 1; }
        return out;
    }
    /// Complex scalar multiplication.
    pub fn scale_complex(s: Complex64): CVector4 {
        let out = CVector4.zeros();
        let idx: usize = 0;
        while (idx < 4) { out.data[idx] = _.data[idx].mul(s); idx = idx + 1; }
        return out;
    }
    /// Complex conjugate.
    pub fn conjugate(): CVector4 {
        let out = CVector4.zeros();
        let idx: usize = 0;
        while (idx < 4) { out.data[idx] = _.data[idx].conj(); idx = idx + 1; }
        return out;
    }
    /// Hermitian inner product `sum(conj(self_i) * rhs_i)`.
    pub fn dotc(rhs: CVector4): Complex64 {
        let acc = Complex64.zero();
        let idx: usize = 0;
        while (idx < 4) { acc = acc.add(_.data[idx].conj().mul(rhs.data[idx])); idx = idx + 1; }
        return acc;
    }
    /// Euclidean norm.
    pub fn norm(): f64 {
        let acc: f64 = 0.0;
        let idx: usize = 0;
        while (idx < 4) { acc = acc + _.data[idx].norm_sqr(); idx = idx + 1; }
        return na_sqrt(acc);
    }
    /// Normalize to unit Euclidean norm.
    pub fn normalize(): CVector4 {
        let nrm = _.norm();
        if (nrm <= NA_EPSILON) { return CVector4.zeros(); }
        return _.scale(1.0 / nrm);
    }
}

/// Multiply static `CMatrix4` by `CVector4`.
@cfg(FEATURE_COMPLEX)
pub fn cmatrix4_mul_vec(m: CMatrix4, v: CVector4): CVector4 {
    let out = CVector4.zeros();
    let r: usize = 0;
    while (r < 4) {
        let acc = Complex64.zero();
        let c: usize = 0;
        while (c < 4) { acc = acc.add(m.get(r, c).mul(v.data[c])); c = c + 1; }
        out.data[r] = acc;
        r = r + 1;
    }
    return out;
}
