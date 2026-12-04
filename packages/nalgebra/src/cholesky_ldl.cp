// Source: crates.io/nalgebra (https://github.com/dimforge/nalgebra)
// Cholesky (LL^T), LDL (LDL^T), and UDU (UDU^T) decompositions ported 1:1 from
// nalgebra::linalg::{cholesky, ldl, udu}.

import { NA_EPSILON, na_abs, na_ln, na_sqrt } from "./scalar.cp";
import { DVector } from "./vector.cp";
import { DMatrix } from "./matrix_dynamic.cp";
import { blas_solve_lower_triangular, blas_solve_lower_triangular_tr } from "./blas.cp";

const FEATURE_STD: bool = true;
const FEATURE_ALLOC: bool = true;
const FEATURE_SERDE: bool = true;

/// Cholesky decomposition `A = L * L^T` for symmetric positive definite matrices
/// (`nalgebra::linalg::Cholesky`).
@[Clone, Debug, PartialEq]
pub struct Cholesky {
    /// Lower triangular Cholesky factor `L`.
    pub chol: DMatrix;

    /// Attempt to compute the Cholesky decomposition of SPD matrix `mat` (`Cholesky::new`).
    ///
    /// Returns `null` if `mat` is not square or not positive definite.
    pub static fn new(mat: DMatrix): Cholesky? {
        if (!mat.is_square()) {
            return null;
        }
        let n = mat.nrows_val;
        let l_mat = DMatrix.zeros(n, n);
        let j: usize = 0;
        while (j < n) {
            let acc = mat.get(j, j);
            let k: usize = 0;
            while (k < j) {
                let ljk = l_mat.get(j, k);
                acc = acc - ljk * ljk;
                k = k + 1;
            }
            if (acc <= 0.0) {
                return null;
            }
            let diag = na_sqrt(acc);
            l_mat.set(j, j, diag);
            let inv_diag = 1.0 / diag;
            let r = j + 1;
            while (r < n) {
                let s = mat.get(r, j);
                let k2: usize = 0;
                while (k2 < j) {
                    s = s - l_mat.get(r, k2) * l_mat.get(j, k2);
                    k2 = k2 + 1;
                }
                l_mat.set(r, j, s * inv_diag);
                r = r + 1;
            }
            j = j + 1;
        }
        return Cholesky{ chol: l_mat };
    }

    /// Return the lower triangular factor `L` (`Cholesky::l`).
    pub fn l(): DMatrix {
        return _.chol.clone_mat();
    }

    /// Unpack `L` (`Cholesky::unpack`).
    pub fn unpack(): DMatrix {
        return _.chol;
    }

    /// Determinant `det(A) = prod(L_ii)^2` (`Cholesky::determinant`).
    pub fn determinant(): f64 {
        let prod: f64 = 1.0;
        let k: usize = 0;
        while (k < _.chol.nrows_val) {
            prod = prod * _.chol.get(k, k);
            k = k + 1;
        }
        return prod * prod;
    }

    /// Log-determinant `ln(det(A)) = 2 * sum(ln(L_ii))` (`Cholesky::ln_determinant`).
    pub fn ln_determinant(): f64 {
        let acc: f64 = 0.0;
        let k: usize = 0;
        while (k < _.chol.nrows_val) {
            acc = acc + na_ln(_.chol.get(k, k));
            k = k + 1;
        }
        return 2.0 * acc;
    }

    /// Solve `A * X = B` in place on `b_mat` (`Cholesky::solve_mut`).
    pub fn solve_mut(b_mat: *DMatrix) {
        * = blas_solve_lower_triangular(_.chol, b_mat, false);
        * = blas_solve_lower_triangular_tr(_.chol, b_mat, false);
    }

    /// Solve `A * X = B` (`Cholesky::solve`).
    pub fn solve(b_mat: DMatrix): DMatrix {
        let x = b_mat.clone_mat();
        _.solve_mut(&x);
        return x;
    }

    /// Solve `A * x = b` for a `DVector`.
    pub fn solve_vec(b: DVector): DVector {
        let bm = DMatrix.from_column_slice(b.len(), 1, b.data);
        return _.solve(bm).column(0);
    }

    /// Compute the inverse `A^-1` (`Cholesky::inverse`).
    pub fn inverse(): DMatrix {
        let n = _.chol.nrows_val;
        return _.solve(DMatrix.identity(n, n));
    }

    /// Rank-1 Cholesky update `L * L^T + sigma * x * x^T` (`rank_one_update`).
    pub fn rank_one_update(*_, x_in: DVector, sigma: f64): bool {
        let n = _.chol.nrows_val;
        if (x_in.len() != n) {
            return false;
        }
        let x = x_in.clone_vec();
        let sign_pos = sigma >= 0.0;
        let s_mag = na_sqrt(na_abs(sigma));
        let idx: usize = 0;
        while (idx < n) {
            x.data[idx] = x.data[idx] * s_mag;
            idx = idx + 1;
        }
        let k: usize = 0;
        while (k < n) {
            let lkk = _.chol.get(k, k);
            let xk = x.data[k];
            let r_sq = if (sign_pos) { lkk * lkk + xk * xk } else { lkk * lkk - xk * xk };
            if (r_sq <= 0.0) {
                return false;
            }
            let r = na_sqrt(r_sq);
            let c = r / lkk;
            let s = xk / lkk;
            _.chol.set(k, k, r);
            let j = k + 1;
            while (j < n) {
                let ljk = _.chol.get(j, k);
                let xj = x.data[j];
                let new_l = if (sign_pos) { (ljk + s * xj) / c } else { (ljk - s * xj) / c };
                _.chol.set(j, k, new_l);
                x.data[j] = c * xj - s * new_l;
                j = j + 1;
            }
            k = k + 1;
        }
        return true;
    }
}

/// Unpacked `(L, D)` pair returned by `LDL::unpack`.
@[Clone, Debug, PartialEq]
pub struct LDLUnpack {
    /// Unit lower triangular factor `L`.
    pub l: DMatrix;
    /// Diagonal vector `D`.
    pub d: DVector;
}

/// Square-root-free `L * D * L^T` decomposition (`nalgebra::linalg::LDL`).
@[Clone, Debug, PartialEq]
pub struct LDL {
    /// Unit lower triangular factor `L`.
    pub l_mat: DMatrix;
    /// Diagonal entries `D`.
    pub d_vec: DVector;

    /// Compute the `L * D * L^T` decomposition of symmetric matrix `mat` (`LDL::new`).
    pub static fn new(mat: DMatrix): LDL? {
        if (!mat.is_square()) {
            return null;
        }
        let n = mat.nrows_val;
        let l_mat = DMatrix.identity(n, n);
        let d_vec = DVector.zeros(n);
        let j: usize = 0;
        while (j < n) {
            let acc = mat.get(j, j);
            let k: usize = 0;
            while (k < j) {
                let ljk = l_mat.get(j, k);
                acc = acc - ljk * ljk * d_vec.data[k];
                k = k + 1;
            }
            if (na_abs(acc) <= NA_EPSILON) {
                return null;
            }
            d_vec.data[j] = acc;
            let inv_d = 1.0 / acc;
            let r = j + 1;
            while (r < n) {
                let s = mat.get(r, j);
                let k2: usize = 0;
                while (k2 < j) {
                    s = s - l_mat.get(r, k2) * l_mat.get(j, k2) * d_vec.data[k2];
                    k2 = k2 + 1;
                }
                l_mat.set(r, j, s * inv_d);
                r = r + 1;
            }
            j = j + 1;
        }
        return LDL{ l_mat: l_mat, d_vec: d_vec };
    }

    /// Return `L`.
    pub fn l(): DMatrix {
        return _.l_mat.clone_mat();
    }

    /// Return diagonal vector `D`.
    pub fn d(): DVector {
        return _.d_vec.clone_vec();
    }

    /// Unpack `(L, D)`.
    pub fn unpack(): LDLUnpack {
        return LDLUnpack{ l: _.l_mat, d: _.d_vec };
    }

    /// Determinant `prod(D_i)`.
    pub fn determinant(): f64 {
        let prod: f64 = 1.0;
        let k: usize = 0;
        while (k < _.d_vec.len()) {
            prod = prod * _.d_vec.at(k);
            k = k + 1;
        }
        return prod;
    }

    /// Solve `A * X = B` (`LDL::solve`).
    pub fn solve(b_mat: DMatrix): DMatrix {
        let x = b_mat.clone_mat();
        * = blas_solve_lower_triangular(_.l_mat, &x, true);
        let n = _.d_vec.len();
        let c: usize = 0;
        while (c < x.ncols_val) {
            let r: usize = 0;
            while (r < n) {
                x.set(r, c, x.get(r, c) / _.d_vec.at(r));
                r = r + 1;
            }
            c = c + 1;
        }
        * = blas_solve_lower_triangular_tr(_.l_mat, &x, true);
        return x;
    }

    /// Compute `A^-1`.
    pub fn inverse(): DMatrix {
        let n = _.l_mat.nrows_val;
        return _.solve(DMatrix.identity(n, n));
    }
}

/// Unpacked `(U, D)` pair returned by `Udu::unpack`.
@[Clone, Debug, PartialEq]
pub struct UduUnpack {
    /// Unit upper triangular factor `U`.
    pub u: DMatrix;
    /// Diagonal vector `D`.
    pub d: DVector;
}

/// Bierman `U * D * U^T` decomposition for Kalman filtering (`nalgebra::linalg::Udu`).
@[Clone, Debug, PartialEq]
pub struct Udu {
    /// Unit upper triangular factor `U`.
    pub u_mat: DMatrix;
    /// Diagonal vector `D`.
    pub d_vec: DVector;

    /// Compute the `U * D * U^T` decomposition of SPD matrix `mat` (`Udu::new`).
    pub static fn new(mat: DMatrix): Udu? {
        if (!mat.is_square()) {
            return null;
        }
        let n = mat.nrows_val;
        if (n == 0) {
            return Udu{ u_mat: DMatrix.zeros(0, 0), d_vec: DVector.zeros(0) };
        }
        let u_mat = DMatrix.identity(n, n);
        let d_vec = DVector.zeros(n);
        let p = mat.clone_mat();
        let rev: usize = 0;
        while (rev < n) {
            let j = n - 1 - rev;
            let dj = p.get(j, j);
            if (dj <= 0.0) {
                return null;
            }
            d_vec.data[j] = dj;
            let alpha = 1.0 / dj;
            let k: usize = 0;
            while (k < j) {
                let beta = p.get(k, j);
                u_mat.set(k, j, alpha * beta);
                let r: usize = 0;
                while (r <= k) {
                    p.set(r, k, p.get(r, k) - beta * u_mat.get(r, j));
                    r = r + 1;
                }
                k = k + 1;
            }
            rev = rev + 1;
        }
        return Udu{ u_mat: u_mat, d_vec: d_vec };
    }

    /// Return `U`.
    pub fn u(): DMatrix {
        return _.u_mat.clone_mat();
    }

    /// Return `D`.
    pub fn d(): DVector {
        return _.d_vec.clone_vec();
    }

    /// Unpack `(U, D)`.
    pub fn unpack(): UduUnpack {
        return UduUnpack{ u: _.u_mat, d: _.d_vec };
    }
}
/// Inertia triple `(n_pos, n_neg, n_zero)` of a symmetric matrix from `LDL`.
@[Copy, Clone, Debug, PartialEq, Eq]
pub struct MatrixInertia {
    /// Count of positive diagonal pivots.
    pub positive: usize;
    /// Count of negative diagonal pivots.
    pub negative: usize;
    /// Count of zero diagonal pivots.
    pub zero: usize;
}

/// Recompose `L * L^T` from a `Cholesky` decomposition.
pub fn cholesky_recompose(chol: Cholesky): DMatrix {
    let l_m = chol.l();
    return l_m.mul(l_m.transpose());
}

/// Recompose `L * D * L^T` from an `LDL` decomposition.
pub fn ldl_recompose(ldl: LDL): DMatrix {
    let l_m = ldl.l();
    let d_m = DMatrix.from_diagonal(ldl.d());
    return l_m.mul(d_m).mul(l_m.transpose());
}

/// Compute Sylvester inertia `(positive, negative, zero)` from an `LDL` decomposition.
pub fn ldl_inertia(ldl: LDL, eps: f64): MatrixInertia {
    let pos: usize = 0;
    let neg: usize = 0;
    let zer: usize = 0;
    let k: usize = 0;
    while (k < ldl.d_vec.len()) {
        let v = ldl.d_vec.at(k);
        if (v > eps) {
            pos = pos + 1;
        } else if (v < -eps) {
            neg = neg + 1;
        } else {
            zer = zer + 1;
        }
        k = k + 1;
    }
    return MatrixInertia{ positive: pos, negative: neg, zero: zer };
}

/// Recompose `U * D * U^T` from a `Udu` decomposition.
pub fn udu_recompose(udu: Udu): DMatrix {
    let u_m = udu.u();
    let d_m = DMatrix.from_diagonal(udu.d());
    return u_m.mul(d_m).mul(u_m.transpose());
}

/// Estimate 1-norm condition number `||L|| * ||L^-1||` squared from `Cholesky`.
pub fn cholesky_condition_est(chol: Cholesky): f64 {
    let n = chol.chol.nrows_val;
    if (n == 0) {
        return 1.0;
    }
    let min_d = chol.chol.get(0, 0);
    let max_d = min_d;
    let k: usize = 1;
    while (k < n) {
        let d = chol.chol.get(k, k);
        if (d < min_d) { min_d = d; }
        if (d > max_d) { max_d = d; }
        k = k + 1;
    }
    if (min_d <= NA_EPSILON) {
        return 1.0e300;
    }
    let ratio = max_d / min_d;
    return ratio * ratio;
}
/// Static 2x2 Cholesky decomposition wrapper (`Cholesky2`).
@[Clone, Debug, PartialEq]
pub struct Cholesky2 {
    /// Underlying `Cholesky` factorization.
    pub inner: Cholesky;

    /// Attempt to compute 2x2 Cholesky factorization from column-major `[4]f64`.
    pub static fn from_col_array(arr: [4]f64): Cholesky2? {
        let buf: []f64 = [];
        let idx: usize = 0;
        while (idx < 4) { buf.push(arr[idx]); idx = idx + 1; }
        if (ch := Cholesky.new(DMatrix.from_vec(2, 2, buf))) {
            return Cholesky2{ inner: ch };
        }
        return null;
    }

    /// Lower triangular factor `L`.
    pub fn l(): DMatrix { return _.inner.l(); }

    /// Determinant `det(A)`.
    pub fn determinant(): f64 { return _.inner.determinant(); }

    /// Log-determinant `ln(det(A))`.
    pub fn ln_determinant(): f64 { return _.inner.ln_determinant(); }

    /// Solve `A * x = b`.
    pub fn solve_vec(b: DVector): DVector { return _.inner.solve_vec(b); }

    /// Inverse `A^-1`.
    pub fn inverse(): DMatrix { return _.inner.inverse(); }
}


/// Static 3x3 Cholesky decomposition wrapper (`Cholesky3`).
@[Clone, Debug, PartialEq]
pub struct Cholesky3 {
    /// Underlying `Cholesky` factorization.
    pub inner: Cholesky;

    /// Attempt to compute 3x3 Cholesky factorization from column-major `[9]f64`.
    pub static fn from_col_array(arr: [9]f64): Cholesky3? {
        let buf: []f64 = [];
        let idx: usize = 0;
        while (idx < 9) { buf.push(arr[idx]); idx = idx + 1; }
        if (ch := Cholesky.new(DMatrix.from_vec(3, 3, buf))) {
            return Cholesky3{ inner: ch };
        }
        return null;
    }

    /// Lower triangular factor `L`.
    pub fn l(): DMatrix { return _.inner.l(); }

    /// Determinant `det(A)`.
    pub fn determinant(): f64 { return _.inner.determinant(); }

    /// Log-determinant `ln(det(A))`.
    pub fn ln_determinant(): f64 { return _.inner.ln_determinant(); }

    /// Solve `A * x = b`.
    pub fn solve_vec(b: DVector): DVector { return _.inner.solve_vec(b); }

    /// Inverse `A^-1`.
    pub fn inverse(): DMatrix { return _.inner.inverse(); }
}


/// Static 4x4 Cholesky decomposition wrapper (`Cholesky4`).
@[Clone, Debug, PartialEq]
pub struct Cholesky4 {
    /// Underlying `Cholesky` factorization.
    pub inner: Cholesky;

    /// Attempt to compute 4x4 Cholesky factorization from column-major `[16]f64`.
    pub static fn from_col_array(arr: [16]f64): Cholesky4? {
        let buf: []f64 = [];
        let idx: usize = 0;
        while (idx < 16) { buf.push(arr[idx]); idx = idx + 1; }
        if (ch := Cholesky.new(DMatrix.from_vec(4, 4, buf))) {
            return Cholesky4{ inner: ch };
        }
        return null;
    }

    /// Lower triangular factor `L`.
    pub fn l(): DMatrix { return _.inner.l(); }

    /// Determinant `det(A)`.
    pub fn determinant(): f64 { return _.inner.determinant(); }

    /// Log-determinant `ln(det(A))`.
    pub fn ln_determinant(): f64 { return _.inner.ln_determinant(); }

    /// Solve `A * x = b`.
    pub fn solve_vec(b: DVector): DVector { return _.inner.solve_vec(b); }

    /// Inverse `A^-1`.
    pub fn inverse(): DMatrix { return _.inner.inverse(); }
}

/// Compute squared Mahalanobis distance `(x - mu)^T * Sigma^-1 * (x - mu)` using `Cholesky(Sigma)`.
pub fn cholesky_mahalanobis_sq(chol: Cholesky, x: DVector, mu: DVector): f64 {
    let diff = x.sub(mu);
    let bm = DMatrix.from_column_slice(diff.len(), 1, diff.data);
    * = blas_solve_lower_triangular(chol.chol, &bm, false);
    return bm.column(0).norm_squared();
}

/// Compute Mahalanobis distance `sqrt((x - mu)^T * Sigma^-1 * (x - mu))`.
pub fn cholesky_mahalanobis(chol: Cholesky, x: DVector, mu: DVector): f64 {
    return na_sqrt(cholesky_mahalanobis_sq(chol, x, mu));
}

/// Solve `A * x = b` for a `DVector` using `LDL`.
pub fn ldl_solve_vec(ldl: LDL, b: DVector): DVector {
    let bm = DMatrix.from_column_slice(b.len(), 1, b.data);
    return ldl.solve(bm).column(0);
}

/// Solve `U * D * U^T * x = b` for a `DVector` using `Udu`.
pub fn udu_solve_vec(udu: Udu, b: DVector): DVector {
    let n = udu.d_vec.len();
    let y = b.clone_vec();
    // Solve U * z = b by back substitution (unit upper)
    if (n > 0) {
        let rev: usize = 0;
        while (rev < n) {
            let r = n - 1 - rev;
            let k = r + 1;
            while (k < n) {
                y.data[r] = y.data[r] - udu.u_mat.get(r, k) * y.data[k];
                k = k + 1;
            }
            rev = rev + 1;
        }
    }
    // Scale by D^-1
    let idx: usize = 0;
    while (idx < n) {
        y.data[idx] = y.data[idx] / udu.d_vec.at(idx);
        idx = idx + 1;
    }
    // Solve U^T * x = z by forward substitution (unit lower)
    let r2: usize = 0;
    while (r2 < n) {
        let k: usize = 0;
        while (k < r2) {
            y.data[r2] = y.data[r2] - udu.u_mat.get(k, r2) * y.data[k];
            k = k + 1;
        }
        r2 = r2 + 1;
    }
    return y;
}

/// Check if a symmetric matrix `mat` is positive definite via `Cholesky::new`.
pub fn is_spd_cholesky(mat: DMatrix): bool {
    if (c := Cholesky.new(mat)) {
        * = c;
        return true;
    }
    return false;
}

/// Static 2x2 LDL decomposition wrapper (`LDL2`).
@[Clone, Debug, PartialEq]
pub struct LDL2 {
    /// Underlying `LDL` factorization.
    pub inner: LDL;

    /// Compute 2x2 `L * D * L^T` factorization from column-major `[4]f64`.
    pub static fn from_col_array(arr: [4]f64): LDL2? {
        let buf: []f64 = [];
        let idx: usize = 0;
        while (idx < 4) { buf.push(arr[idx]); idx = idx + 1; }
        if (res := LDL.new(DMatrix.from_vec(2, 2, buf))) {
            return LDL2{ inner: res };
        }
        return null;
    }

    /// Unit lower factor `L`.
    pub fn l(): DMatrix { return _.inner.l(); }
    /// Diagonal vector `D`.
    pub fn d(): DVector { return _.inner.d(); }
    /// Determinant.
    pub fn determinant(): f64 { return _.inner.determinant(); }
    /// Solve `A * X = B`.
    pub fn solve(b: DMatrix): DMatrix { return _.inner.solve(b); }
    /// Inverse `A^-1`.
    pub fn inverse(): DMatrix { return _.inner.inverse(); }
}

/// Static 2x2 Bierman UDU decomposition wrapper (`Udu2`).
@[Clone, Debug, PartialEq]
pub struct Udu2 {
    /// Underlying `Udu` factorization.
    pub inner: Udu;

    /// Compute 2x2 `U * D * U^T` factorization from column-major `[4]f64`.
    pub static fn from_col_array(arr: [4]f64): Udu2? {
        let buf: []f64 = [];
        let idx: usize = 0;
        while (idx < 4) { buf.push(arr[idx]); idx = idx + 1; }
        if (res := Udu.new(DMatrix.from_vec(2, 2, buf))) {
            return Udu2{ inner: res };
        }
        return null;
    }

    /// Unit upper factor `U`.
    pub fn u(): DMatrix { return _.inner.u(); }
    /// Diagonal vector `D`.
    pub fn d(): DVector { return _.inner.d(); }
    /// Solve `U * D * U^T * x = b`.
    pub fn solve_vec(b: DVector): DVector { return udu_solve_vec(_.inner, b); }
}


/// Static 3x3 LDL decomposition wrapper (`LDL3`).
@[Clone, Debug, PartialEq]
pub struct LDL3 {
    /// Underlying `LDL` factorization.
    pub inner: LDL;

    /// Compute 3x3 `L * D * L^T` factorization from column-major `[9]f64`.
    pub static fn from_col_array(arr: [9]f64): LDL3? {
        let buf: []f64 = [];
        let idx: usize = 0;
        while (idx < 9) { buf.push(arr[idx]); idx = idx + 1; }
        if (res := LDL.new(DMatrix.from_vec(3, 3, buf))) {
            return LDL3{ inner: res };
        }
        return null;
    }

    /// Unit lower factor `L`.
    pub fn l(): DMatrix { return _.inner.l(); }
    /// Diagonal vector `D`.
    pub fn d(): DVector { return _.inner.d(); }
    /// Determinant.
    pub fn determinant(): f64 { return _.inner.determinant(); }
    /// Solve `A * X = B`.
    pub fn solve(b: DMatrix): DMatrix { return _.inner.solve(b); }
    /// Inverse `A^-1`.
    pub fn inverse(): DMatrix { return _.inner.inverse(); }
}

/// Static 3x3 Bierman UDU decomposition wrapper (`Udu3`).
@[Clone, Debug, PartialEq]
pub struct Udu3 {
    /// Underlying `Udu` factorization.
    pub inner: Udu;

    /// Compute 3x3 `U * D * U^T` factorization from column-major `[9]f64`.
    pub static fn from_col_array(arr: [9]f64): Udu3? {
        let buf: []f64 = [];
        let idx: usize = 0;
        while (idx < 9) { buf.push(arr[idx]); idx = idx + 1; }
        if (res := Udu.new(DMatrix.from_vec(3, 3, buf))) {
            return Udu3{ inner: res };
        }
        return null;
    }

    /// Unit upper factor `U`.
    pub fn u(): DMatrix { return _.inner.u(); }
    /// Diagonal vector `D`.
    pub fn d(): DVector { return _.inner.d(); }
    /// Solve `U * D * U^T * x = b`.
    pub fn solve_vec(b: DVector): DVector { return udu_solve_vec(_.inner, b); }
}


/// Static 4x4 LDL decomposition wrapper (`LDL4`).
@[Clone, Debug, PartialEq]
pub struct LDL4 {
    /// Underlying `LDL` factorization.
    pub inner: LDL;

    /// Compute 4x4 `L * D * L^T` factorization from column-major `[16]f64`.
    pub static fn from_col_array(arr: [16]f64): LDL4? {
        let buf: []f64 = [];
        let idx: usize = 0;
        while (idx < 16) { buf.push(arr[idx]); idx = idx + 1; }
        if (res := LDL.new(DMatrix.from_vec(4, 4, buf))) {
            return LDL4{ inner: res };
        }
        return null;
    }

    /// Unit lower factor `L`.
    pub fn l(): DMatrix { return _.inner.l(); }
    /// Diagonal vector `D`.
    pub fn d(): DVector { return _.inner.d(); }
    /// Determinant.
    pub fn determinant(): f64 { return _.inner.determinant(); }
    /// Solve `A * X = B`.
    pub fn solve(b: DMatrix): DMatrix { return _.inner.solve(b); }
    /// Inverse `A^-1`.
    pub fn inverse(): DMatrix { return _.inner.inverse(); }
}

/// Static 4x4 Bierman UDU decomposition wrapper (`Udu4`).
@[Clone, Debug, PartialEq]
pub struct Udu4 {
    /// Underlying `Udu` factorization.
    pub inner: Udu;

    /// Compute 4x4 `U * D * U^T` factorization from column-major `[16]f64`.
    pub static fn from_col_array(arr: [16]f64): Udu4? {
        let buf: []f64 = [];
        let idx: usize = 0;
        while (idx < 16) { buf.push(arr[idx]); idx = idx + 1; }
        if (res := Udu.new(DMatrix.from_vec(4, 4, buf))) {
            return Udu4{ inner: res };
        }
        return null;
    }

    /// Unit upper factor `U`.
    pub fn u(): DMatrix { return _.inner.u(); }
    /// Diagonal vector `D`.
    pub fn d(): DVector { return _.inner.d(); }
    /// Solve `U * D * U^T * x = b`.
    pub fn solve_vec(b: DVector): DVector { return udu_solve_vec(_.inner, b); }
}


/// Cholesky rank-1 downdate `L * L^T - x * x^T` (`cholesky_rank1_downdate`).
pub fn cholesky_rank1_downdate(chol: *Cholesky, x: DVector): bool {
    return chol.rank_one_update(x, -1.0);
}

/// Compute `||L * L^T - A||_F` factorization error for `Cholesky`.
pub fn cholesky_factorization_error(a: DMatrix, chol: Cholesky): f64 {
    return cholesky_recompose(chol).sub(a).norm();
}

/// Compute `||L * D * L^T - A||_F` factorization error for `LDL`.
pub fn ldl_factorization_error(a: DMatrix, ldl: LDL): f64 {
    return ldl_recompose(ldl).sub(a).norm();
}

/// Compute `||U * D * U^T - A||_F` factorization error for `Udu`.
pub fn udu_factorization_error(a: DMatrix, udu: Udu): f64 {
    return udu_recompose(udu).sub(a).norm();
}

/// Single-precision Cholesky decomposition (`Cholesky<f32>`).
@[Clone, Debug, PartialEq]
pub struct CholeskyF32 {
    /// Underlying `Cholesky` factorization.
    pub inner: Cholesky;

    /// Compute `CholeskyF32` from column-major `[]f32` buffer of size `n x n`.
    pub static fn from_col_slice(n: usize, data: []f32): CholeskyF32? {
        let d64: []f64 = [];
        let idx: usize = 0;
        while (idx < data.len) { d64.push(data[idx] as f64); idx = idx + 1; }
        if (ch := Cholesky.new(DMatrix.from_column_slice(n, n, d64))) {
            return CholeskyF32{ inner: ch };
        }
        return null;
    }

    /// Determinant as `f32`.
    pub fn determinant(): f32 { return _.inner.determinant() as f32; }
    /// Log-determinant as `f32`.
    pub fn ln_determinant(): f32 { return _.inner.ln_determinant() as f32; }

    /// Solve `A * x = b` for `[]f32` RHS vector.
    pub fn solve_slice(b: []f32): []f32 {
        let b64: []f64 = [];
        let idx: usize = 0;
        while (idx < b.len) { b64.push(b[idx] as f64); idx = idx + 1; }
        let sol = _.inner.solve_vec(DVector.from_vec(b64));
        let out: []f32 = [];
        let k: usize = 0;
        while (k < sol.data.len) { out.push(sol.data[k] as f32); k = k + 1; }
        return out;
    }
}

/// Compute modified Cholesky factorization `A + E = L * L^T` by adding diagonal shift `delta`
/// until positive definite (Gill-Murray-Wright style regularization).
pub fn cholesky_modified_shift(mat: DMatrix, init_shift: f64, max_tries: usize): Cholesky? {
    if (ch := Cholesky.new(mat)) {
        return ch;
    }
    let n = mat.nrows_val;
    let shift = if (init_shift > 0.0) { init_shift } else { 1.0e-6 };
    let t: usize = 0;
    while (t < max_tries) {
        let shifted = mat.clone_mat();
        let k: usize = 0;
        while (k < n) {
            shifted.set(k, k, shifted.get(k, k) + shift);
            k = k + 1;
        }
        if (ch := Cholesky.new(shifted)) {
            return ch;
        }
        shift = shift * 10.0;
        t = t + 1;
    }
    return null;
}

/// Compute whitening transform `L^-1 * (x - mu)` given `Cholesky(Sigma)`.
pub fn cholesky_whiten(chol: Cholesky, x: DVector, mu: DVector): DVector {
    let diff = x.sub(mu);
    let bm = DMatrix.from_column_slice(diff.len(), 1, diff.data);
    * = blas_solve_lower_triangular(chol.chol, &bm, false);
    return bm.column(0);
}

/// Compute correlated sample `mu + L * z` from standard normal `z` and `Cholesky(Sigma)`.
pub fn cholesky_correlate_sample(chol: Cholesky, mu: DVector, z: DVector): DVector {
    return mu.add(chol.chol.mul_vec(z));
}

/// Compute log-density of multivariate Gaussian `N(mu, Sigma)` at `x` using `Cholesky(Sigma)`.
pub fn cholesky_mvn_log_pdf(chol: Cholesky, x: DVector, mu: DVector): f64 {
    let d = x.len() as f64;
    let maha2 = cholesky_mahalanobis_sq(chol, x, mu);
    let log_det = chol.ln_determinant();
    let log_2pi: f64 = 1.8378770664093453;
    return -0.5 * (d * log_2pi + log_det + maha2);
}

/// Compute `L^-1` directly by forward substitution against identity.
pub fn cholesky_l_inverse(chol: Cholesky): DMatrix {
    let n = chol.chol.nrows_val;
    let eye = DMatrix.identity(n, n);
    * = blas_solve_lower_triangular(chol.chol, &eye, false);
    return eye;
}

/// Incomplete Cholesky `IC(0)` factorization preserving the zero sparsity pattern of `mat`.
pub fn cholesky_incomplete_0(mat: DMatrix, zero_eps: f64): DMatrix? {
    if (!mat.is_square()) { return null; }
    let n = mat.nrows_val;
    let l_mat = DMatrix.zeros(n, n);
    let j: usize = 0;
    while (j < n) {
        let acc = mat.get(j, j);
        let k: usize = 0;
        while (k < j) {
            let ljk = l_mat.get(j, k);
            acc = acc - ljk * ljk;
            k = k + 1;
        }
        if (acc <= 0.0) { return null; }
        let diag = na_sqrt(acc);
        l_mat.set(j, j, diag);
        let inv_d = 1.0 / diag;
        let r = j + 1;
        while (r < n) {
            if (na_abs(mat.get(r, j)) > zero_eps) {
                let s = mat.get(r, j);
                let k2: usize = 0;
                while (k2 < j) {
                    s = s - l_mat.get(r, k2) * l_mat.get(j, k2);
                    k2 = k2 + 1;
                }
                l_mat.set(r, j, s * inv_d);
            }
            r = r + 1;
        }
        j = j + 1;
    }
    return l_mat;
}

/// Returns `true` if `LDL` shows strictly positive definite matrix.
pub fn ldl_is_positive_definite(ldl: LDL, eps: f64): bool {
    let inrt = ldl_inertia(ldl, eps);
    return inrt.positive == ldl.d_vec.len();
}

/// Returns `true` if `LDL` shows strictly negative definite matrix.
pub fn ldl_is_negative_definite(ldl: LDL, eps: f64): bool {
    let inrt = ldl_inertia(ldl, eps);
    return inrt.negative == ldl.d_vec.len();
}

/// Returns `true` if `LDL` shows an indefinite symmetric matrix.
pub fn ldl_is_indefinite(ldl: LDL, eps: f64): bool {
    let inrt = ldl_inertia(ldl, eps);
    return inrt.positive > 0 && inrt.negative > 0;
}

/// Bordered Cholesky extension: append a new row/column `(col_vec, diag_val)` to an existing `Cholesky`.
pub fn cholesky_append_border(chol: Cholesky, col_vec: DVector, diag_val: f64): Cholesky? {
    let n = chol.chol.nrows_val;
    if (col_vec.len() != n) { return null; }
    let bm = DMatrix.from_column_slice(n, 1, col_vec.data);
    * = blas_solve_lower_triangular(chol.chol, &bm, false);
    let y = bm.column(0);
    let rem = diag_val - y.norm_squared();
    if (rem <= 0.0) { return null; }
    let out = DMatrix.zeros(n + 1, n + 1);
    let c: usize = 0;
    while (c < n) {
        let r: usize = 0;
        while (r < n) { out.set(r, c, chol.chol.get(r, c)); r = r + 1; }
        out.set(n, c, y.at(c));
        c = c + 1;
    }
    out.set(n, n, na_sqrt(rem));
    return Cholesky{ chol: out };
}

/// Static 2x2 symmetric matrix packed in upper-triangular storage (`SymmetricMat2`).
@[Copy, Clone, Debug, PartialEq]
pub struct SymmetricMat2 {
    /// Column-major symmetric 2x2 backing buffer.
    pub data: [4]f64;

    /// Zero symmetric 2x2 matrix.
    pub static fn zeros(): SymmetricMat2 {
        let d: [4]f64 = [0.0, 0.0, 0.0, 0.0];
        return SymmetricMat2{ data: d };
    }

    /// Identity symmetric 2x2 matrix.
    pub static fn identity(): SymmetricMat2 {
        let m = SymmetricMat2.zeros();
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
    pub fn add(rhs: SymmetricMat2): SymmetricMat2 {
        let out = SymmetricMat2.zeros();
        let idx: usize = 0;
        while (idx < 4) {
            out.data[idx] = _.data[idx] + rhs.data[idx];
            idx = idx + 1;
        }
        return out;
    }

    /// Symmetric matrix subtraction.
    pub fn sub(rhs: SymmetricMat2): SymmetricMat2 {
        let out = SymmetricMat2.zeros();
        let idx: usize = 0;
        while (idx < 4) {
            out.data[idx] = _.data[idx] - rhs.data[idx];
            idx = idx + 1;
        }
        return out;
    }

    /// Scalar multiplication.
    pub fn scale(s: f64): SymmetricMat2 {
        let out = SymmetricMat2.zeros();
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


/// Static 3x3 symmetric matrix packed in upper-triangular storage (`SymmetricMat3`).
@[Copy, Clone, Debug, PartialEq]
pub struct SymmetricMat3 {
    /// Column-major symmetric 3x3 backing buffer.
    pub data: [9]f64;

    /// Zero symmetric 3x3 matrix.
    pub static fn zeros(): SymmetricMat3 {
        let d: [9]f64 = [0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0];
        return SymmetricMat3{ data: d };
    }

    /// Identity symmetric 3x3 matrix.
    pub static fn identity(): SymmetricMat3 {
        let m = SymmetricMat3.zeros();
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
    pub fn add(rhs: SymmetricMat3): SymmetricMat3 {
        let out = SymmetricMat3.zeros();
        let idx: usize = 0;
        while (idx < 9) {
            out.data[idx] = _.data[idx] + rhs.data[idx];
            idx = idx + 1;
        }
        return out;
    }

    /// Symmetric matrix subtraction.
    pub fn sub(rhs: SymmetricMat3): SymmetricMat3 {
        let out = SymmetricMat3.zeros();
        let idx: usize = 0;
        while (idx < 9) {
            out.data[idx] = _.data[idx] - rhs.data[idx];
            idx = idx + 1;
        }
        return out;
    }

    /// Scalar multiplication.
    pub fn scale(s: f64): SymmetricMat3 {
        let out = SymmetricMat3.zeros();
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


/// Static 4x4 symmetric matrix packed in upper-triangular storage (`SymmetricMat4`).
@[Copy, Clone, Debug, PartialEq]
pub struct SymmetricMat4 {
    /// Column-major symmetric 4x4 backing buffer.
    pub data: [16]f64;

    /// Zero symmetric 4x4 matrix.
    pub static fn zeros(): SymmetricMat4 {
        let d: [16]f64 = [0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0];
        return SymmetricMat4{ data: d };
    }

    /// Identity symmetric 4x4 matrix.
    pub static fn identity(): SymmetricMat4 {
        let m = SymmetricMat4.zeros();
        let d: usize = 0;
        while (d < 4) {
            m.data[d + d * 4] = 1.0;
            d = d + 1;
        }
        return m;
    }

    /// Read symmetric entry `(r, c)`.
    pub fn get(r: usize, c: usize): f64 {
        if (r < 4 && c < 4) {
            return _.data[r + c * 4];
        }
        return 0.0;
    }

    /// Write symmetric entry `(r, c)` and mirror `(c, r)`.
    pub fn set_sym(*_, r: usize, c: usize, val: f64) {
        if (r < 4 && c < 4) {
            _.data[r + c * 4] = val;
            _.data[c + r * 4] = val;
        }
    }

    /// Trace of this symmetric matrix.
    pub fn trace(): f64 {
        let acc: f64 = 0.0;
        let d: usize = 0;
        while (d < 4) {
            acc = acc + _.data[d + d * 4];
            d = d + 1;
        }
        return acc;
    }

    /// Symmetric matrix addition.
    pub fn add(rhs: SymmetricMat4): SymmetricMat4 {
        let out = SymmetricMat4.zeros();
        let idx: usize = 0;
        while (idx < 16) {
            out.data[idx] = _.data[idx] + rhs.data[idx];
            idx = idx + 1;
        }
        return out;
    }

    /// Symmetric matrix subtraction.
    pub fn sub(rhs: SymmetricMat4): SymmetricMat4 {
        let out = SymmetricMat4.zeros();
        let idx: usize = 0;
        while (idx < 16) {
            out.data[idx] = _.data[idx] - rhs.data[idx];
            idx = idx + 1;
        }
        return out;
    }

    /// Scalar multiplication.
    pub fn scale(s: f64): SymmetricMat4 {
        let out = SymmetricMat4.zeros();
        let idx: usize = 0;
        while (idx < 16) {
            out.data[idx] = _.data[idx] * s;
            idx = idx + 1;
        }
        return out;
    }

    /// Multiply by `[4]f64` vector.
    pub fn mul_vec_buf(v: [4]f64): [4]f64 {
        let out: [4]f64 = [0.0, 0.0, 0.0, 0.0];
        let r: usize = 0;
        while (r < 4) {
            let acc: f64 = 0.0;
            let c: usize = 0;
            while (c < 4) {
                acc = acc + _.get(r, c) * v[c];
                c = c + 1;
            }
            out[r] = acc;
            r = r + 1;
        }
        return out;
    }

    /// Quadratic form `v^T * S * v`.
    pub fn quadform(v: [4]f64): f64 {
        let sv = _.mul_vec_buf(v);
        let acc: f64 = 0.0;
        let k: usize = 0;
        while (k < 4) {
            acc = acc + v[k] * sv[k];
            k = k + 1;
        }
        return acc;
    }

    /// Frobenius norm.
    pub fn norm(): f64 {
        let acc: f64 = 0.0;
        let idx: usize = 0;
        while (idx < 16) {
            acc = acc + _.data[idx] * _.data[idx];
            idx = idx + 1;
        }
        return na_sqrt(acc);
    }
}
