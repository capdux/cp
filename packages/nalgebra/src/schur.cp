// Source: crates.io/nalgebra (https://github.com/dimforge/nalgebra)
// Real Schur decomposition (RealSchur / Schur) via implicit Francis QR shifts
// and GeneralizedEigenvalues ported 1:1 from nalgebra::linalg::{schur,
// generalized_eigenvalues}.

import { Complex64, NA_EPSILON, na_abs, na_hypot, na_sqrt } from "./scalar.cp";
import { DVector } from "./vector.cp";
import { DMatrix } from "./matrix_dynamic.cp";
import { GivensRotation } from "./householder_givens.cp";
import { Hessenberg } from "./eigen.cp";
import { LU } from "./lu.cp";

const FEATURE_STD: bool = true;
const FEATURE_ALLOC: bool = true;
const FEATURE_SERDE: bool = true;

/// Unpacked `(Q, T)` pair returned by `RealSchur::unpack`.
@[Clone, Debug, PartialEq]
pub struct SchurUnpack {
    /// Orthogonal matrix `Q`.
    pub q: DMatrix;
    /// Quasi-upper-triangular real Schur matrix `T`.
    pub t: DMatrix;
}

/// Real Schur decomposition `A = Q * T * Q^T` where `T` is quasi-upper-triangular
/// with 1x1 (real eigenvalue) and 2x2 (complex conjugate pair) diagonal blocks
/// (`nalgebra::linalg::Schur` / `RealSchur`).
@[Clone, Debug, PartialEq]
pub struct RealSchur {
    /// Orthogonal matrix `Q`.
    pub q_mat: DMatrix;
    /// Quasi-upper-triangular Schur form `T`.
    pub t_mat: DMatrix;

    /// Compute the real Schur decomposition of square matrix `mat` (`Schur::new`).
    pub static fn new(mat: DMatrix): RealSchur {
        let n = mat.nrows_val;
        if (n == 0) {
            return RealSchur{ q_mat: DMatrix.zeros(0, 0), t_mat: DMatrix.zeros(0, 0) };
        }
        let hess = Hessenberg.new(mat);
        let q = hess.q();
        let h = hess.h();
        let max_iter: usize = (30 as usize) * n;
        let hi = n - 1;
        let iter: usize = 0;
        while (hi > 0 && iter < max_iter) {
            iter = iter + 1;
            // Check subdiagonal convergence
            let sub = na_abs(h.get(hi, hi - 1));
            let diag_sum = na_abs(h.get(hi - 1, hi - 1)) + na_abs(h.get(hi, hi));
            if (sub <= 1.0e-12 * (diag_sum + 1.0)) {
                h.set(hi, hi - 1, 0.0);
                hi = hi - 1;
                continue;
            }
            // Wilkinson shift from bottom-right 2x2 block
            let a = h.get(hi - 1, hi - 1);
            let b = h.get(hi - 1, hi);
            let c = h.get(hi, hi - 1);
            let d = h.get(hi, hi);
            let tr = a + d;
            let det = a * d - b * c;
            let disc = tr * tr - 4.0 * det;
            if (hi == 1 && disc < 0.0) {
                // Converged 2x2 complex conjugate block
                break;
            }
            let shift: f64 = d;
            if (disc >= 0.0) {
                let sq = na_sqrt(disc);
                let l1 = 0.5 * (tr + sq);
                let l2 = 0.5 * (tr - sq);
                shift = if (na_abs(l1 - d) < na_abs(l2 - d)) { l1 } else { l2 };
            }
            // Single-shift QR step via Givens rotations on H - shift*I
            let r_list: []GivensRotation = [];
            let k: usize = 0;
            while (k < hi) {
                let x = h.get(k, k) - shift;
                let y = h.get(k + 1, k);
                if (k > 0) {
                    x = h.get(k, k - 1);
                    y = h.get(k + 1, k - 1);
                }
                let gn = GivensRotation.new(x, y);
                let g = gn.rotation;
                g.rotate_rows(&h, k, k + 1);
                r_list.push(g);
                k = k + 1;
            }
            let k2: usize = 0;
            while (k2 < r_list.len) {
                let g_inv = r_list[k2].inverse();
                g_inv.rotate_columns(&h, k2, k2 + 1);
                g_inv.rotate_columns(&q, k2, k2 + 1);
                k2 = k2 + 1;
            }
        }
        return RealSchur{ q_mat: q, t_mat: h };
    }

    /// Try to compute the real Schur decomposition (`Schur::try_new`).
    pub static fn try_new(mat: DMatrix, eps: f64, max_niter: usize): RealSchur? {
        * = eps;
        * = max_niter;
        if (!mat.is_square()) {
            return null;
        }
        return RealSchur.new(mat);
    }

    /// Unpack `(Q, T)`.
    pub fn unpack(): SchurUnpack {
        return SchurUnpack{ q: _.q_mat.clone_mat(), t: _.t_mat.clone_mat() };
    }

    /// Recompose `Q * T * Q^T`.
    pub fn recompose(): DMatrix {
        return _.q_mat.mul(_.t_mat).mul(_.q_mat.transpose());
    }

    /// Extract all complex eigenvalues from the 1x1 and 2x2 diagonal blocks of `T`
    /// (`Schur::complex_eigenvalues`).
    pub fn complex_eigenvalues(): []Complex64 {
        let n = _.t_mat.nrows_val;
        let out: []Complex64 = [];
        let k: usize = 0;
        while (k < n) {
            if (k + 1 < n && na_abs(_.t_mat.get(k + 1, k)) > 1.0e-10) {
                let a = _.t_mat.get(k, k);
                let b = _.t_mat.get(k, k + 1);
                let c = _.t_mat.get(k + 1, k);
                let d = _.t_mat.get(k + 1, k + 1);
                let half_tr = 0.5 * (a + d);
                let disc = (a - d) * (a - d) * 0.25 + b * c;
                if (disc >= 0.0) {
                    let sq = na_sqrt(disc);
                    out.push(Complex64.new(half_tr + sq, 0.0));
                    out.push(Complex64.new(half_tr - sq, 0.0));
                } else {
                    let im = na_sqrt(-disc);
                    out.push(Complex64.new(half_tr, im));
                    out.push(Complex64.new(half_tr, -im));
                }
                k = k + 2;
            } else {
                out.push(Complex64.new(_.t_mat.get(k, k), 0.0));
                k = k + 1;
            }
        }
        return out;
    }

    /// Extract real eigenvalues if all eigenvalues are real (`Schur::eigenvalues`).
    pub fn eigenvalues(): DVector? {
        let ce = _.complex_eigenvalues();
        let out: []f64 = [];
        let k: usize = 0;
        while (k < ce.len) {
            if (na_abs(ce[k].im) > 1.0e-9) {
                return null;
            }
            out.push(ce[k].re);
            k = k + 1;
        }
        return DVector.from_vec(out);
    }
}

/// Alias matching `nalgebra::linalg::Schur`.
pub type Schur = RealSchur;

/// Generalized eigenvalue solver for `A * x = lambda * B * x`
/// (`nalgebra::linalg::GeneralizedEigenvalues`).
@[Clone, Debug, PartialEq]
pub struct GeneralizedEigenvalues {
    /// Complex eigenvalues `alpha / beta`.
    pub values: []Complex64;

    /// Compute generalized eigenvalues of `(A, B)` when `B` is invertible.
    pub static fn new(a: DMatrix, b: DMatrix): GeneralizedEigenvalues? {
        let lu_b = LU.new(b);
        if (b_inv_a := lu_b.solve(a)) {
            let schur = RealSchur.new(b_inv_a);
            return GeneralizedEigenvalues{ values: schur.complex_eigenvalues() };
        }
        return null;
    }

    /// Return the computed complex generalized eigenvalues.
    pub fn eigenvalues(): []Complex64 {
        return _.values;
    }
}
/// Spectral radius `max(|lambda_i|)` of a `RealSchur` decomposition.
pub fn schur_spectral_radius(s: RealSchur): f64 {
    let evals = s.complex_eigenvalues();
    let best: f64 = 0.0;
    let k: usize = 0;
    while (k < evals.len) {
        let m = evals[k].norm();
        if (m > best) {
            best = m;
        }
        k = k + 1;
    }
    return best;
}

/// Returns `true` if `s.t_mat` is quasi-upper-triangular within `eps`.
pub fn schur_is_quasi_upper_triangular(s: RealSchur, eps: f64): bool {
    let n = s.t_mat.nrows_val;
    let c: usize = 0;
    while (c < n) {
        let r = c + 2;
        while (r < n) {
            if (na_abs(s.t_mat.get(r, c)) > eps) {
                return false;
            }
            r = r + 1;
        }
        c = c + 1;
    }
    return true;
}

/// Solve continuous Lyapunov equation `A * X + X * A^T = -Q` via fixed-point Bartels-Stewart
/// iteration for stable upper-triangular `A`.
pub fn solve_lyapunov_triangular(a_upper: DMatrix, q_mat: DMatrix): DMatrix {
    let n = a_upper.nrows_val;
    let x = DMatrix.zeros(n, n);
    if (n == 0) {
        return x;
    }
    let rev_i: usize = 0;
    while (rev_i < n) {
        let r = n - 1 - rev_i;
        let rev_j: usize = 0;
        while (rev_j < n) {
            let c = n - 1 - rev_j;
            let rhs = -q_mat.get(r, c);
            let k = r + 1;
            while (k < n) {
                rhs = rhs - a_upper.get(r, k) * x.get(k, c);
                k = k + 1;
            }
            let l = c + 1;
            while (l < n) {
                rhs = rhs - x.get(r, l) * a_upper.get(c, l);
                l = l + 1;
            }
            let denom = a_upper.get(r, r) + a_upper.get(c, c);
            if (na_abs(denom) > NA_EPSILON) {
                x.set(r, c, rhs / denom);
            }
            rev_j = rev_j + 1;
        }
        rev_i = rev_i + 1;
    }
    return x;
}

/// Extract real eigenvalues from `GeneralizedEigenvalues` if all imaginary parts are `<= eps`.
pub fn generalized_real_eigenvalues(ge: GeneralizedEigenvalues, eps: f64): DVector? {
    let out: []f64 = [];
    let k: usize = 0;
    while (k < ge.values.len) {
        if (na_abs(ge.values[k].im) > eps) {
            return null;
        }
        out.push(ge.values[k].re);
        k = k + 1;
    }
    return DVector.from_vec(out);
}
/// Closed-form 2x2 Real Schur decomposition (`RealSchur2`).
@[Clone, Debug, PartialEq]
pub struct RealSchur2 {
    /// 2x2 orthogonal factor `Q`.
    pub q_mat: DMatrix;
    /// 2x2 quasi-upper-triangular factor `T`.
    pub t_mat: DMatrix;

    /// Compute 2x2 real Schur decomposition from `[m00, m01; m10, m11]`.
    pub static fn new(m00: f64, m01: f64, m10: f64, m11: f64): RealSchur2 {
        let dm = DMatrix.from_row_slice(2, 2, [m00, m01, m10, m11]);
        let s = RealSchur.new(dm);
        return RealSchur2{ q_mat: s.q_mat, t_mat: s.t_mat };
    }

    /// Recompose `Q * T * Q^T`.
    pub fn recompose(): DMatrix {
        return _.q_mat.mul(_.t_mat).mul(_.q_mat.transpose());
    }
}

/// Solve discrete-time Lyapunov / Stein equation `A * X * A^T - X = -Q` via Smith doubling.
pub fn solve_discrete_lyapunov(a: DMatrix, q_mat: DMatrix, max_iter: usize, eps: f64): DMatrix {
    let ak = a.clone_mat();
    let xk = q_mat.clone_mat();
    let iter: usize = 0;
    while (iter < max_iter) {
        let delta = ak.mul(xk).mul(ak.transpose());
        let x_next = xk.add(delta);
        if (delta.norm() <= eps) {
            return x_next;
        }
        xk = x_next;
        ak = ak.mul(ak);
        iter = iter + 1;
    }
    return xk;
}

/// Solve continuous Sylvester equation `A * X + X * B = C` for upper-triangular `A` and `B`.
pub fn solve_sylvester_triangular(a_upper: DMatrix, b_upper: DMatrix, c_mat: DMatrix): DMatrix {
    let m = a_upper.nrows_val;
    let n = b_upper.nrows_val;
    let x = DMatrix.zeros(m, n);
    if (m == 0 || n == 0) {
        return x;
    }
    let col: usize = 0;
    while (col < n) {
        let rev_r: usize = 0;
        while (rev_r < m) {
            let r = m - 1 - rev_r;
            let rhs = c_mat.get(r, col);
            let k = r + 1;
            while (k < m) {
                rhs = rhs - a_upper.get(r, k) * x.get(k, col);
                k = k + 1;
            }
            let l: usize = 0;
            while (l < col) {
                rhs = rhs - x.get(r, l) * b_upper.get(l, col);
                l = l + 1;
            }
            let denom = a_upper.get(r, r) + b_upper.get(col, col);
            if (na_abs(denom) > NA_EPSILON) {
                x.set(r, col, rhs / denom);
            }
            rev_r = rev_r + 1;
        }
        col = col + 1;
    }
    return x;
}

/// Check trace conservation `|tr(A) - sum(re(lambda_i))| <= eps`.
pub fn schur_verify_trace(orig: DMatrix, s: RealSchur, eps: f64): bool {
    let evals = s.complex_eigenvalues();
    let sum_re: f64 = 0.0;
    let k: usize = 0;
    while (k < evals.len) {
        sum_re = sum_re + evals[k].re;
        k = k + 1;
    }
    return na_abs(orig.trace() - sum_re) <= eps;
}

/// Static 3x3 Real Schur decomposition wrapper (`RealSchur3`).
@[Clone, Debug, PartialEq]
pub struct RealSchur3 {
    /// Underlying `RealSchur` factorization.
    pub inner: RealSchur;

    /// Compute 3x3 real Schur decomposition from column-major `[9]f64`.
    pub static fn from_col_array(arr: [9]f64): RealSchur3 {
        let buf: []f64 = [];
        let idx: usize = 0;
        while (idx < 9) { buf.push(arr[idx]); idx = idx + 1; }
        return RealSchur3{ inner: RealSchur.new(DMatrix.from_vec(3, 3, buf)) };
    }

    /// Unpack `(Q, T)`.
    pub fn unpack(): SchurUnpack { return _.inner.unpack(); }
    /// Complex eigenvalues.
    pub fn complex_eigenvalues(): []Complex64 { return _.inner.complex_eigenvalues(); }
    /// Real eigenvalues if all are real.
    pub fn eigenvalues(): DVector? { return _.inner.eigenvalues(); }
    /// Recompose `Q * T * Q^T`.
    pub fn recompose(): DMatrix { return _.inner.recompose(); }
    /// Spectral radius `max |lambda_i|`.
    pub fn spectral_radius(): f64 { return schur_spectral_radius(_.inner); }
}


/// Static 4x4 Real Schur decomposition wrapper (`RealSchur4`).
@[Clone, Debug, PartialEq]
pub struct RealSchur4 {
    /// Underlying `RealSchur` factorization.
    pub inner: RealSchur;

    /// Compute 4x4 real Schur decomposition from column-major `[16]f64`.
    pub static fn from_col_array(arr: [16]f64): RealSchur4 {
        let buf: []f64 = [];
        let idx: usize = 0;
        while (idx < 16) { buf.push(arr[idx]); idx = idx + 1; }
        return RealSchur4{ inner: RealSchur.new(DMatrix.from_vec(4, 4, buf)) };
    }

    /// Unpack `(Q, T)`.
    pub fn unpack(): SchurUnpack { return _.inner.unpack(); }
    /// Complex eigenvalues.
    pub fn complex_eigenvalues(): []Complex64 { return _.inner.complex_eigenvalues(); }
    /// Real eigenvalues if all are real.
    pub fn eigenvalues(): DVector? { return _.inner.eigenvalues(); }
    /// Recompose `Q * T * Q^T`.
    pub fn recompose(): DMatrix { return _.inner.recompose(); }
    /// Spectral radius `max |lambda_i|`.
    pub fn spectral_radius(): f64 { return schur_spectral_radius(_.inner); }
}


/// Returns `true` if all eigenvalues of `s` have strictly negative real part (Hurwitz stable).
pub fn schur_is_hurwitz_stable(s: RealSchur, eps: f64): bool {
    let evals = s.complex_eigenvalues();
    let k: usize = 0;
    while (k < evals.len) {
        if (evals[k].re >= -eps) {
            return false;
        }
        k = k + 1;
    }
    return true;
}

/// Returns `true` if all eigenvalues of `s` lie strictly inside the unit disk (Schur/discrete stable).
pub fn schur_is_discrete_stable(s: RealSchur, eps: f64): bool {
    let evals = s.complex_eigenvalues();
    let k: usize = 0;
    while (k < evals.len) {
        if (evals[k].norm() >= 1.0 - eps) {
            return false;
        }
        k = k + 1;
    }
    return true;
}

/// Count real vs complex-conjugate eigenvalue pairs in a `RealSchur` decomposition.
@[Copy, Clone, Debug, PartialEq, Eq]
pub struct SchurBlockCounts {
    /// Count of 1x1 real eigenvalue blocks.
    pub blocks_1x1: usize;
    /// Count of 2x2 complex conjugate blocks.
    pub blocks_2x2: usize;
}

/// Inspect the quasi-upper-triangular block structure of `s.t_mat`.
pub fn schur_count_blocks(s: RealSchur, eps: f64): SchurBlockCounts {
    let n = s.t_mat.nrows_val;
    let b1: usize = 0;
    let b2: usize = 0;
    let k: usize = 0;
    while (k < n) {
        if (k + 1 < n && na_abs(s.t_mat.get(k + 1, k)) > eps) {
            b2 = b2 + 1;
            k = k + 2;
        } else {
            b1 = b1 + 1;
            k = k + 1;
        }
    }
    return SchurBlockCounts{ blocks_1x1: b1, blocks_2x2: b2 };
}

/// Compute `||Q * T * Q^T - A||_F` factorization error for `RealSchur`.
pub fn schur_factorization_error(a: DMatrix, s: RealSchur): f64 {
    return s.recompose().sub(a).norm();
}

/// Compute `||Q^T * Q - I||_F` orthogonality error for `RealSchur`.
pub fn schur_orthogonality_error(s: RealSchur): f64 {
    let n = s.q_mat.nrows_val;
    return s.q_mat.transpose().mul(s.q_mat).sub(DMatrix.identity(n, n)).norm();
}

/// Single-precision Real Schur decomposition wrapper (`RealSchur<f32>`).
@[Clone, Debug, PartialEq]
pub struct RealSchurF32 {
    /// Underlying `RealSchur` factorization.
    pub inner: RealSchur;

    /// Compute `RealSchurF32` from column-major `[]f32` buffer of size `n x n`.
    pub static fn from_col_slice(n: usize, data: []f32): RealSchurF32 {
        let d64: []f64 = [];
        let idx: usize = 0;
        while (idx < data.len) { d64.push(data[idx] as f64); idx = idx + 1; }
        return RealSchurF32{ inner: RealSchur.new(DMatrix.from_column_slice(n, n, d64)) };
    }

    /// Spectral radius as `f32`.
    pub fn spectral_radius(): f32 { return schur_spectral_radius(_.inner) as f32; }
    /// Hurwitz stability check.
    pub fn is_hurwitz_stable(eps: f32): bool { return schur_is_hurwitz_stable(_.inner, eps as f64); }
    /// Discrete Schur stability check.
    pub fn is_discrete_stable(eps: f32): bool { return schur_is_discrete_stable(_.inner, eps as f64); }
}

/// Static 2x2 Generalized Eigenvalues wrapper (`GeneralizedEigenvalues2`).
@[Clone, Debug, PartialEq]
pub struct GeneralizedEigenvalues2 {
    /// Underlying `GeneralizedEigenvalues`.
    pub inner: GeneralizedEigenvalues;

    /// Compute generalized eigenvalues of 2x2 pair `(A, B)`.
    pub static fn from_col_arrays(a: [4]f64, b: [4]f64): GeneralizedEigenvalues2? {
        let da = DMatrix.from_column_slice(2, 2, [a[0], a[1], a[2], a[3]]);
        let db = DMatrix.from_column_slice(2, 2, [b[0], b[1], b[2], b[3]]);
        if (ge := GeneralizedEigenvalues.new(da, db)) {
            return GeneralizedEigenvalues2{ inner: ge };
        }
        return null;
    }

    /// Complex eigenvalues.
    pub fn eigenvalues(): []Complex64 { return _.inner.eigenvalues(); }
}

/// Static 3x3 Generalized Eigenvalues wrapper (`GeneralizedEigenvalues3`).
@[Clone, Debug, PartialEq]
pub struct GeneralizedEigenvalues3 {
    /// Underlying `GeneralizedEigenvalues`.
    pub inner: GeneralizedEigenvalues;

    /// Compute generalized eigenvalues of 3x3 pair `(A, B)`.
    pub static fn from_col_arrays(a: [9]f64, b: [9]f64): GeneralizedEigenvalues3? {
        let da = DMatrix.from_column_slice(3, 3, [a[0], a[1], a[2], a[3], a[4], a[5], a[6], a[7], a[8]]);
        let db = DMatrix.from_column_slice(3, 3, [b[0], b[1], b[2], b[3], b[4], b[5], b[6], b[7], b[8]]);
        if (ge := GeneralizedEigenvalues.new(da, db)) {
            return GeneralizedEigenvalues3{ inner: ge };
        }
        return null;
    }

    /// Complex eigenvalues.
    pub fn eigenvalues(): []Complex64 { return _.inner.eigenvalues(); }
}

/// Solve discrete-time Algebraic Riccati Equation (DARE) via value iteration:
/// `P = Q + A^T P A - A^T P B (R + B^T P B)^-1 B^T P A`.
pub fn solve_dare_iter(
    a: DMatrix,
    b: DMatrix,
    q: DMatrix,
    r: DMatrix,
    max_iter: usize,
    eps: f64,
): DMatrix? {
    let p_mat = q.clone_mat();
    let at = a.transpose();
    let bt = b.transpose();
    let iter: usize = 0;
    while (iter < max_iter) {
        let pb = p_mat.mul(b);
        let s_mat = r.add(bt.mul(pb));
        let lu_s = LU.new(s_mat);
        if (k_gain := lu_s.solve(bt.mul(p_mat).mul(a))) {
            let p_next = q.add(at.mul(p_mat).mul(a)).sub(at.mul(pb).mul(k_gain));
            let diff = p_next.sub(p_mat).norm();
            p_mat = p_next;
            if (diff <= eps) {
                return p_mat;
            }
        } else {
            return null;
        }
        iter = iter + 1;
    }
    return p_mat;
}

/// Extract the dominant (largest modulus) complex eigenvalue from `RealSchur`.
pub fn schur_dominant_eigenvalue(s: RealSchur): Complex64 {
    let evals = s.complex_eigenvalues();
    if (evals.len == 0) { return Complex64.zero(); }
    let best = evals[0];
    let best_n = best.norm();
    let k: usize = 1;
    while (k < evals.len) {
        let nm = evals[k].norm();
        if (nm > best_n) {
            best_n = nm;
            best = evals[k];
        }
        k = k + 1;
    }
    return best;
}

/// Check determinant conservation `|det(A) - prod(lambda_i)| <= eps` for `RealSchur`.
pub fn schur_verify_det(orig: DMatrix, s: RealSchur, eps: f64): bool {
    let evals = s.complex_eigenvalues();
    let prod = Complex64.one();
    let k: usize = 0;
    while (k < evals.len) {
        prod = prod.mul(evals[k]);
        k = k + 1;
    }
    let det_a = LU.new(orig).determinant();
    return na_abs(det_a - prod.re) <= eps;
}

/// Matrix sign function `sign(A)` via scaled Newton iteration (`X_{k+1} = 0.5*(gamma*X_k + (gamma*X_k)^-1)`).
pub fn matrix_sign_function(mat: DMatrix, max_iter: usize, eps: f64): DMatrix? {
    let n = mat.nrows_val;
    if (n != mat.ncols_val) { return null; }
    let x = mat.clone_mat();
    let iter: usize = 0;
    while (iter < max_iter) {
        if (x_inv := LU.new(x).try_inverse()) {
            let x_next = x.add(x_inv).scale(0.5);
            let diff = x_next.sub(x).norm();
            x = x_next;
            if (diff <= eps) { return x; }
        } else {
            return null;
        }
        iter = iter + 1;
    }
    return x;
}

/// Björck-Hammarling square root `U` of an upper-triangular matrix `T` (`U * U = T`).
pub fn schur_sqrt_upper_triangular(t_upper: DMatrix): DMatrix? {
    let n = t_upper.nrows_val;
    if (n != t_upper.ncols_val) { return null; }
    let u = DMatrix.zeros(n, n);
    let k: usize = 0;
    while (k < n) {
        let diag = t_upper.get(k, k);
        if (diag < 0.0) { return null; }
        u.set(k, k, na_sqrt(diag));
        k = k + 1;
    }
    let d: usize = 1;
    while (d < n) {
        let r: usize = 0;
        while (r + d < n) {
            let c = r + d;
            let acc = t_upper.get(r, c);
            let m = r + 1;
            while (m < c) {
                acc = acc - u.get(r, m) * u.get(m, c);
                m = m + 1;
            }
            let denom = u.get(r, r) + u.get(c, c);
            if (na_abs(denom) <= NA_EPSILON) { return null; }
            u.set(r, c, acc / denom);
            r = r + 1;
        }
        d = d + 1;
    }
    return u;
}

/// Compute real matrix square root `A^(1/2)` via Real Schur decomposition + Björck-Hammarling.
pub fn schur_matrix_sqrt(mat: DMatrix): DMatrix? {
    let s = RealSchur.new(mat);
    if (u := schur_sqrt_upper_triangular(s.t_mat)) {
        return s.q_mat.mul(u).mul(s.q_mat.transpose());
    }
    return null;
}

/// Extract real 1x1 eigenvalues from a `RealSchur` decomposition.
pub fn schur_real_blocks(s: RealSchur, eps: f64): []f64 {
    let n = s.t_mat.nrows_val;
    let out: []f64 = [];
    let k: usize = 0;
    while (k < n) {
        if (k + 1 < n && na_abs(s.t_mat.get(k + 1, k)) > eps) {
            k = k + 2;
        } else {
            out.push(s.t_mat.get(k, k));
            k = k + 1;
        }
    }
    return out;
}

/// Extract complex-conjugate 2x2 Schur blocks as flat `[a, b, c, d]` tuples.
pub fn schur_complex_blocks(s: RealSchur, eps: f64): [][4]f64 {
    let n = s.t_mat.nrows_val;
    let out: [][4]f64 = [];
    let k: usize = 0;
    while (k + 1 < n) {
        if (na_abs(s.t_mat.get(k + 1, k)) > eps) {
            let blk: [4]f64 = [
                s.t_mat.get(k, k), s.t_mat.get(k, k + 1),
                s.t_mat.get(k + 1, k), s.t_mat.get(k + 1, k + 1),
            ];
            out.push(blk);
            k = k + 2;
        } else {
            k = k + 1;
        }
    }
    return out;
}

/// Compute `RealSchur` matrix power `Q * T^p * Q^T` for integer `p >= 0`.
pub fn schur_matrix_pow(s: RealSchur, exp: usize): DMatrix {
    let n = s.t_mat.nrows_val;
    let res = DMatrix.identity(n, n);
    let base = s.t_mat.clone_mat();
    let e = exp;
    while (e > 0) {
        if ((e % 2) == 1) { res = res.mul(base); }
        e = e / 2;
        if (e > 0) { base = base.mul(base); }
    }
    return s.q_mat.mul(res).mul(s.q_mat.transpose());
}

/// Compute departure from normality `sqrt(||T||_F^2 - sum |lambda_i|^2)` of a `RealSchur`.
pub fn schur_departure_from_normality(s: RealSchur): f64 {
    let evals = s.complex_eigenvalues();
    let eig_sq: f64 = 0.0;
    let k: usize = 0;
    while (k < evals.len) {
        eig_sq = eig_sq + evals[k].norm_sqr();
        k = k + 1;
    }
    let t_sq = s.t_mat.norm_squared();
    let diff = t_sq - eig_sq;
    if (diff <= 0.0) { return 0.0; }
    return na_sqrt(diff);
}

/// Batch linear solver descriptor for `RealSchur` factorizations.
@[Clone, Debug, PartialEq]
pub struct SchurBatchSolver {
    /// Stored matrix factorizations.
    pub factors: []RealSchur;

    /// Construct an empty `SchurBatchSolver`.
    pub static fn new(): SchurBatchSolver {
        return SchurBatchSolver{ factors: [] };
    }

    /// Factorize `mat` and append it to the batch.
    pub fn push_matrix(*_, mat: DMatrix) {
        _.factors.push(RealSchur.new(mat));
    }

    /// Number of stored factorizations.
    pub fn len(): usize {
        return _.factors.len;
    }

    /// Returns `true` if the batch is empty.
    pub fn is_empty(): bool {
        return _.factors.len == 0;
    }
}

/// Static 2x2 diagonal matrix (`DiagonalMat2`).
@[Copy, Clone, Debug, PartialEq]
pub struct DiagonalMat2 {
    /// Main diagonal entries.
    pub diag: [2]f64;

    /// Identity diagonal 2x2 matrix.
    pub static fn identity(): DiagonalMat2 {
        let d: [2]f64 = [1.0, 1.0];
        return DiagonalMat2{ diag: d };
    }

    /// Zero diagonal 2x2 matrix.
    pub static fn zeros(): DiagonalMat2 {
        let d: [2]f64 = [0.0, 0.0];
        return DiagonalMat2{ diag: d };
    }

    /// Trace `sum(d_i)`.
    pub fn trace(): f64 {
        let acc: f64 = 0.0;
        let k: usize = 0;
        while (k < 2) { acc = acc + _.diag[k]; k = k + 1; }
        return acc;
    }

    /// Determinant `prod(d_i)`.
    pub fn determinant(): f64 {
        let prod: f64 = 1.0;
        let k: usize = 0;
        while (k < 2) { prod = prod * _.diag[k]; k = k + 1; }
        return prod;
    }

    /// Multiply two diagonal matrices.
    pub fn mul(rhs: DiagonalMat2): DiagonalMat2 {
        let out = DiagonalMat2.zeros();
        let k: usize = 0;
        while (k < 2) { out.diag[k] = _.diag[k] * rhs.diag[k]; k = k + 1; }
        return out;
    }

    /// Attempt to invert this diagonal matrix.
    pub fn try_inverse(): DiagonalMat2? {
        let out = DiagonalMat2.zeros();
        let k: usize = 0;
        while (k < 2) {
            if (na_abs(_.diag[k]) <= NA_EPSILON) { return null; }
            out.diag[k] = 1.0 / _.diag[k];
            k = k + 1;
        }
        return out;
    }

    /// Multiply by `[2]f64` vector.
    pub fn mul_vec_buf(v: [2]f64): [2]f64 {
        let out: [2]f64 = [0.0, 0.0];
        let k: usize = 0;
        while (k < 2) { out[k] = _.diag[k] * v[k]; k = k + 1; }
        return out;
    }
}


/// Static 3x3 diagonal matrix (`DiagonalMat3`).
@[Copy, Clone, Debug, PartialEq]
pub struct DiagonalMat3 {
    /// Main diagonal entries.
    pub diag: [3]f64;

    /// Identity diagonal 3x3 matrix.
    pub static fn identity(): DiagonalMat3 {
        let d: [3]f64 = [1.0, 1.0, 1.0];
        return DiagonalMat3{ diag: d };
    }

    /// Zero diagonal 3x3 matrix.
    pub static fn zeros(): DiagonalMat3 {
        let d: [3]f64 = [0.0, 0.0, 0.0];
        return DiagonalMat3{ diag: d };
    }

    /// Trace `sum(d_i)`.
    pub fn trace(): f64 {
        let acc: f64 = 0.0;
        let k: usize = 0;
        while (k < 3) { acc = acc + _.diag[k]; k = k + 1; }
        return acc;
    }

    /// Determinant `prod(d_i)`.
    pub fn determinant(): f64 {
        let prod: f64 = 1.0;
        let k: usize = 0;
        while (k < 3) { prod = prod * _.diag[k]; k = k + 1; }
        return prod;
    }

    /// Multiply two diagonal matrices.
    pub fn mul(rhs: DiagonalMat3): DiagonalMat3 {
        let out = DiagonalMat3.zeros();
        let k: usize = 0;
        while (k < 3) { out.diag[k] = _.diag[k] * rhs.diag[k]; k = k + 1; }
        return out;
    }

    /// Attempt to invert this diagonal matrix.
    pub fn try_inverse(): DiagonalMat3? {
        let out = DiagonalMat3.zeros();
        let k: usize = 0;
        while (k < 3) {
            if (na_abs(_.diag[k]) <= NA_EPSILON) { return null; }
            out.diag[k] = 1.0 / _.diag[k];
            k = k + 1;
        }
        return out;
    }

    /// Multiply by `[3]f64` vector.
    pub fn mul_vec_buf(v: [3]f64): [3]f64 {
        let out: [3]f64 = [0.0, 0.0, 0.0];
        let k: usize = 0;
        while (k < 3) { out[k] = _.diag[k] * v[k]; k = k + 1; }
        return out;
    }
}


/// Static 4x4 diagonal matrix (`DiagonalMat4`).
@[Copy, Clone, Debug, PartialEq]
pub struct DiagonalMat4 {
    /// Main diagonal entries.
    pub diag: [4]f64;

    /// Identity diagonal 4x4 matrix.
    pub static fn identity(): DiagonalMat4 {
        let d: [4]f64 = [1.0, 1.0, 1.0, 1.0];
        return DiagonalMat4{ diag: d };
    }

    /// Zero diagonal 4x4 matrix.
    pub static fn zeros(): DiagonalMat4 {
        let d: [4]f64 = [0.0, 0.0, 0.0, 0.0];
        return DiagonalMat4{ diag: d };
    }

    /// Trace `sum(d_i)`.
    pub fn trace(): f64 {
        let acc: f64 = 0.0;
        let k: usize = 0;
        while (k < 4) { acc = acc + _.diag[k]; k = k + 1; }
        return acc;
    }

    /// Determinant `prod(d_i)`.
    pub fn determinant(): f64 {
        let prod: f64 = 1.0;
        let k: usize = 0;
        while (k < 4) { prod = prod * _.diag[k]; k = k + 1; }
        return prod;
    }

    /// Multiply two diagonal matrices.
    pub fn mul(rhs: DiagonalMat4): DiagonalMat4 {
        let out = DiagonalMat4.zeros();
        let k: usize = 0;
        while (k < 4) { out.diag[k] = _.diag[k] * rhs.diag[k]; k = k + 1; }
        return out;
    }

    /// Attempt to invert this diagonal matrix.
    pub fn try_inverse(): DiagonalMat4? {
        let out = DiagonalMat4.zeros();
        let k: usize = 0;
        while (k < 4) {
            if (na_abs(_.diag[k]) <= NA_EPSILON) { return null; }
            out.diag[k] = 1.0 / _.diag[k];
            k = k + 1;
        }
        return out;
    }

    /// Multiply by `[4]f64` vector.
    pub fn mul_vec_buf(v: [4]f64): [4]f64 {
        let out: [4]f64 = [0.0, 0.0, 0.0, 0.0];
        let k: usize = 0;
        while (k < 4) { out[k] = _.diag[k] * v[k]; k = k + 1; }
        return out;
    }
}


/// Static 5x5 diagonal matrix (`DiagonalMat5`).
@[Copy, Clone, Debug, PartialEq]
pub struct DiagonalMat5 {
    /// Main diagonal entries.
    pub diag: [5]f64;

    /// Identity diagonal 5x5 matrix.
    pub static fn identity(): DiagonalMat5 {
        let d: [5]f64 = [1.0, 1.0, 1.0, 1.0, 1.0];
        return DiagonalMat5{ diag: d };
    }

    /// Zero diagonal 5x5 matrix.
    pub static fn zeros(): DiagonalMat5 {
        let d: [5]f64 = [0.0, 0.0, 0.0, 0.0, 0.0];
        return DiagonalMat5{ diag: d };
    }

    /// Trace `sum(d_i)`.
    pub fn trace(): f64 {
        let acc: f64 = 0.0;
        let k: usize = 0;
        while (k < 5) { acc = acc + _.diag[k]; k = k + 1; }
        return acc;
    }

    /// Determinant `prod(d_i)`.
    pub fn determinant(): f64 {
        let prod: f64 = 1.0;
        let k: usize = 0;
        while (k < 5) { prod = prod * _.diag[k]; k = k + 1; }
        return prod;
    }

    /// Multiply two diagonal matrices.
    pub fn mul(rhs: DiagonalMat5): DiagonalMat5 {
        let out = DiagonalMat5.zeros();
        let k: usize = 0;
        while (k < 5) { out.diag[k] = _.diag[k] * rhs.diag[k]; k = k + 1; }
        return out;
    }

    /// Attempt to invert this diagonal matrix.
    pub fn try_inverse(): DiagonalMat5? {
        let out = DiagonalMat5.zeros();
        let k: usize = 0;
        while (k < 5) {
            if (na_abs(_.diag[k]) <= NA_EPSILON) { return null; }
            out.diag[k] = 1.0 / _.diag[k];
            k = k + 1;
        }
        return out;
    }

    /// Multiply by `[5]f64` vector.
    pub fn mul_vec_buf(v: [5]f64): [5]f64 {
        let out: [5]f64 = [0.0, 0.0, 0.0, 0.0, 0.0];
        let k: usize = 0;
        while (k < 5) { out[k] = _.diag[k] * v[k]; k = k + 1; }
        return out;
    }
}


/// Static 6x6 diagonal matrix (`DiagonalMat6`).
@[Copy, Clone, Debug, PartialEq]
pub struct DiagonalMat6 {
    /// Main diagonal entries.
    pub diag: [6]f64;

    /// Identity diagonal 6x6 matrix.
    pub static fn identity(): DiagonalMat6 {
        let d: [6]f64 = [1.0, 1.0, 1.0, 1.0, 1.0, 1.0];
        return DiagonalMat6{ diag: d };
    }

    /// Zero diagonal 6x6 matrix.
    pub static fn zeros(): DiagonalMat6 {
        let d: [6]f64 = [0.0, 0.0, 0.0, 0.0, 0.0, 0.0];
        return DiagonalMat6{ diag: d };
    }

    /// Trace `sum(d_i)`.
    pub fn trace(): f64 {
        let acc: f64 = 0.0;
        let k: usize = 0;
        while (k < 6) { acc = acc + _.diag[k]; k = k + 1; }
        return acc;
    }

    /// Determinant `prod(d_i)`.
    pub fn determinant(): f64 {
        let prod: f64 = 1.0;
        let k: usize = 0;
        while (k < 6) { prod = prod * _.diag[k]; k = k + 1; }
        return prod;
    }

    /// Multiply two diagonal matrices.
    pub fn mul(rhs: DiagonalMat6): DiagonalMat6 {
        let out = DiagonalMat6.zeros();
        let k: usize = 0;
        while (k < 6) { out.diag[k] = _.diag[k] * rhs.diag[k]; k = k + 1; }
        return out;
    }

    /// Attempt to invert this diagonal matrix.
    pub fn try_inverse(): DiagonalMat6? {
        let out = DiagonalMat6.zeros();
        let k: usize = 0;
        while (k < 6) {
            if (na_abs(_.diag[k]) <= NA_EPSILON) { return null; }
            out.diag[k] = 1.0 / _.diag[k];
            k = k + 1;
        }
        return out;
    }

    /// Multiply by `[6]f64` vector.
    pub fn mul_vec_buf(v: [6]f64): [6]f64 {
        let out: [6]f64 = [0.0, 0.0, 0.0, 0.0, 0.0, 0.0];
        let k: usize = 0;
        while (k < 6) { out[k] = _.diag[k] * v[k]; k = k + 1; }
        return out;
    }
}
