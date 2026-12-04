// Source: crates.io/nalgebra (https://github.com/dimforge/nalgebra)
// Householder QR and Column-Pivoting ColPivQR decompositions ported 1:1 from
// nalgebra::linalg::{qr, col_piv_qr}.

import { NA_EPSILON, na_abs } from "./scalar.cp";
import { DVector } from "./vector.cp";
import { DMatrix } from "./matrix_dynamic.cp";
import { blas_solve_upper_triangular } from "./blas.cp";
import {
    householder_apply_left,
    householder_assemble_q,
    householder_clear_column,
} from "./householder_givens.cp";
import { PermutationSequence } from "./lu.cp";

const FEATURE_STD: bool = true;
const FEATURE_ALLOC: bool = true;
const FEATURE_SERDE: bool = true;

/// Unpacked `(Q, R)` pair returned by `QR::unpack`.
@[Clone, Debug, PartialEq]
pub struct QRUnpack {
    /// Orthogonal matrix `Q`.
    pub q: DMatrix;
    /// Upper triangular matrix `R`.
    pub r: DMatrix;
}

/// Householder QR decomposition `A = Q * R` (`nalgebra::linalg::QR`).
@[Clone, Debug, PartialEq]
pub struct QR {
    /// Upper triangular matrix `R` (stored in reduced/full dimensions).
    pub qr_mat: DMatrix;
    /// Sequence of Householder reflection axes.
    pub axes: []DVector;
    /// Row offsets for each reflection axis.
    pub offsets: []usize;

    /// Compute the Householder QR decomposition of `mat` (`QR::new`).
    pub static fn new(mat: DMatrix): QR {
        let nr = mat.nrows_val;
        let nc = mat.ncols_val;
        let min_dim = if (nr < nc) { nr } else { nc };
        let r_mat = mat.clone_mat();
        let axes: []DVector = [];
        let offsets: []usize = [];
        let k: usize = 0;
        while (k < min_dim) {
            let step = householder_clear_column(&r_mat, k, k);
            axes.push(step.axis);
            offsets.push(k);
            k = k + 1;
        }
        return QR{ qr_mat: r_mat, axes: axes, offsets: offsets };
    }

    /// Assemble the orthogonal factor `Q` (`QR::q`).
    pub fn q(): DMatrix {
        let nr = _.qr_mat.nrows_val;
        let nc = _.qr_mat.ncols_val;
        let full_q = householder_assemble_q(nr, _.axes, _.offsets);
        let k_dim = if (nr < nc) { nr } else { nc };
        return full_q.submatrix(0, 0, nr, k_dim);
    }

    /// Assemble the full `nr x nr` orthogonal matrix `Q`.
    pub fn q_full(): DMatrix {
        return householder_assemble_q(_.qr_mat.nrows_val, _.axes, _.offsets);
    }

    /// Extract the upper triangular factor `R` (`QR::r`).
    pub fn r(): DMatrix {
        let nr = _.qr_mat.nrows_val;
        let nc = _.qr_mat.ncols_val;
        let k_dim = if (nr < nc) { nr } else { nc };
        let out = DMatrix.zeros(k_dim, nc);
        let c: usize = 0;
        while (c < nc) {
            let lim = if (c + 1 < k_dim) { c + 1 } else { k_dim };
            let row: usize = 0;
            while (row < lim) {
                out.set(row, c, _.qr_mat.get(row, c));
                row = row + 1;
            }
            c = c + 1;
        }
        return out;
    }

    /// Unpack into `(Q, R)` (`QR::unpack`).
    pub fn unpack(): QRUnpack {
        return QRUnpack{ q: _.q(), r: _.r() };
    }

    /// Compute `Q^T * rhs` in place without assembling `Q` (`QR::q_tr_mul`).
    pub fn q_tr_mul(rhs: *DMatrix) {
        let k: usize = 0;
        while (k < _.axes.len) {
            if (_.axes[k].len() > 0) {
                householder_apply_left(rhs, _.offsets[k], _.axes[k]);
            }
            k = k + 1;
        }
    }

    /// Compute `Q * rhs` in place without assembling `Q` (`QR::q_mul`).
    pub fn q_mul(rhs: *DMatrix) {
        let rev: usize = 0;
        while (rev < _.axes.len) {
            let k = _.axes.len - 1 - rev;
            if (_.axes[k].len() > 0) {
                householder_apply_left(rhs, _.offsets[k], _.axes[k]);
            }
            rev = rev + 1;
        }
    }

    /// Returns `true` if `R` has non-zero diagonal entries (`is_invertible`).
    pub fn is_invertible(): bool {
        if (!_.qr_mat.is_square()) {
            return false;
        }
        let k: usize = 0;
        while (k < _.qr_mat.nrows_val) {
            if (na_abs(_.qr_mat.get(k, k)) <= 1.0e-12) {
                return false;
            }
            k = k + 1;
        }
        return true;
    }

    /// Solve `A * X = B` (exact for square invertible, least-squares for overdetermined)
    /// (`QR::solve`).
    pub fn solve(b_mat: DMatrix): DMatrix? {
        let nr = _.qr_mat.nrows_val;
        let nc = _.qr_mat.ncols_val;
        if (nr < nc) {
            return null;
        }
        let qtb = b_mat.clone_mat();
        _.q_tr_mul(&qtb);
        let top = qtb.submatrix(0, 0, nc, b_mat.ncols_val);
        let r_mat = _.r();
        if (!blas_solve_upper_triangular(r_mat, &top, false)) {
            return null;
        }
        return top;
    }

    /// Solve `A * x = b` for a `DVector`.
    pub fn solve_vec(b: DVector): DVector? {
        let bm = DMatrix.from_column_slice(b.len(), 1, b.data);
        if (sol := _.solve(bm)) {
            return sol.column(0);
        }
        return null;
    }

    /// Attempt to compute `A^-1` for square `A` (`QR::try_inverse`).
    pub fn try_inverse(): DMatrix? {
        if (!_.qr_mat.is_square()) {
            return null;
        }
        let n = _.qr_mat.nrows_val;
        return _.solve(DMatrix.identity(n, n));
    }
}

/// Unpacked `(Q, R, P)` triple returned by `ColPivQR::unpack`.
@[Clone, Debug, PartialEq]
pub struct ColPivQRUnpack {
    /// Orthogonal matrix `Q`.
    pub q: DMatrix;
    /// Upper triangular matrix `R`.
    pub r: DMatrix;
    /// Column permutation sequence `P`.
    pub p: PermutationSequence;
}

/// Column-pivoting QR decomposition `A * P = Q * R` (`nalgebra::linalg::ColPivQR`).
@[Clone, Debug, PartialEq]
pub struct ColPivQR {
    /// Upper triangular factor `R`.
    pub qr_mat: DMatrix;
    /// Sequence of Householder reflection axes.
    pub axes: []DVector;
    /// Row offsets for each reflection.
    pub offsets: []usize;
    /// Column pivot permutation sequence `P`.
    pub p_seq: PermutationSequence;

    /// Compute the column-pivoting QR decomposition of `mat` (`ColPivQR::new`).
    pub static fn new(mat: DMatrix): ColPivQR {
        let nr = mat.nrows_val;
        let nc = mat.ncols_val;
        let min_dim = if (nr < nc) { nr } else { nc };
        let r_mat = mat.clone_mat();
        let p_perm = PermutationSequence.identity();
        let axes: []DVector = [];
        let offsets: []usize = [];
        let k: usize = 0;
        while (k < min_dim) {
            // Find column with largest remaining Euclidean norm squared
            let piv_c = k;
            let best_norm: f64 = -1.0;
            let c = k;
            while (c < nc) {
                let acc: f64 = 0.0;
                let row = k;
                while (row < nr) {
                    let v = r_mat.get(row, c);
                    acc = acc + v * v;
                    row = row + 1;
                }
                if (acc > best_norm) {
                    best_norm = acc;
                    piv_c = c;
                }
                c = c + 1;
            }
            if (piv_c != k) {
                r_mat.swap_columns(k, piv_c);
                p_perm.append_permutation(k, piv_c);
            }
            let step = householder_clear_column(&r_mat, k, k);
            axes.push(step.axis);
            offsets.push(k);
            k = k + 1;
        }
        return ColPivQR{ qr_mat: r_mat, axes: axes, offsets: offsets, p_seq: p_perm };
    }

    /// Assemble orthogonal factor `Q`.
    pub fn q(): DMatrix {
        let nr = _.qr_mat.nrows_val;
        let nc = _.qr_mat.ncols_val;
        let full_q = householder_assemble_q(nr, _.axes, _.offsets);
        let k_dim = if (nr < nc) { nr } else { nc };
        return full_q.submatrix(0, 0, nr, k_dim);
    }

    /// Extract upper triangular factor `R`.
    pub fn r(): DMatrix {
        let nr = _.qr_mat.nrows_val;
        let nc = _.qr_mat.ncols_val;
        let k_dim = if (nr < nc) { nr } else { nc };
        let out = DMatrix.zeros(k_dim, nc);
        let c: usize = 0;
        while (c < nc) {
            let lim = if (c + 1 < k_dim) { c + 1 } else { k_dim };
            let row: usize = 0;
            while (row < lim) {
                out.set(row, c, _.qr_mat.get(row, c));
                row = row + 1;
            }
            c = c + 1;
        }
        return out;
    }

    /// Column permutation sequence `P`.
    pub fn p(): PermutationSequence {
        return _.p_seq;
    }

    /// Unpack `(Q, R, P)`.
    pub fn unpack(): ColPivQRUnpack {
        return ColPivQRUnpack{ q: _.q(), r: _.r(), p: _.p_seq };
    }

    /// Numerical rank with threshold `eps` (`ColPivQR::rank`).
    pub fn rank(eps: f64): usize {
        let lim = if (_.qr_mat.nrows_val < _.qr_mat.ncols_val) { _.qr_mat.nrows_val } else { _.qr_mat.ncols_val };
        let rk: usize = 0;
        let k: usize = 0;
        while (k < lim) {
            if (na_abs(_.qr_mat.get(k, k)) > eps) {
                rk = rk + 1;
            }
            k = k + 1;
        }
        return rk;
    }

    /// Returns `true` if square and full rank.
    pub fn is_invertible(): bool {
        if (!_.qr_mat.is_square()) {
            return false;
        }
        return _.rank(1.0e-12) == _.qr_mat.nrows_val;
    }

    /// Solve `A * X = B` (`ColPivQR::solve`).
    pub fn solve(b_mat: DMatrix): DMatrix? {
        let nr = _.qr_mat.nrows_val;
        let nc = _.qr_mat.ncols_val;
        if (nr < nc) {
            return null;
        }
        let qtb = b_mat.clone_mat();
        let k: usize = 0;
        while (k < _.axes.len) {
            if (_.axes[k].len() > 0) {
                householder_apply_left(&qtb, _.offsets[k], _.axes[k]);
            }
            k = k + 1;
        }
        let x = qtb.submatrix(0, 0, nc, b_mat.ncols_val);
        let r_mat = _.r();
        if (!blas_solve_upper_triangular(r_mat, &x, false)) {
            return null;
        }
        _.p_seq.inv_permute_rows(&x);
        return x;
    }

    /// Attempt to compute `A^-1` for square `A`.
    pub fn try_inverse(): DMatrix? {
        if (!_.qr_mat.is_square()) {
            return null;
        }
        let n = _.qr_mat.nrows_val;
        return _.solve(DMatrix.identity(n, n));
    }
}
/// Recompose `Q * R` from a `QR` decomposition.
pub fn qr_recompose(qr: QR): DMatrix {
    return qr.q().mul(qr.r());
}

/// Recompose `Q * R * P^T` from a `ColPivQR` decomposition.
pub fn col_piv_qr_recompose(cpqr: ColPivQR): DMatrix {
    let prod = cpqr.q().mul(cpqr.r());
    cpqr.p_seq.inv_permute_columns(&prod);
    return prod;
}

/// Modified Gram-Schmidt orthonormalization of the columns of `mat` (`m >= n`).
pub fn modified_gram_schmidt(mat: DMatrix): QRUnpack {
    let nr = mat.nrows_val;
    let nc = mat.ncols_val;
    let q = DMatrix.zeros(nr, nc);
    let r = DMatrix.zeros(nc, nc);
    let j: usize = 0;
    while (j < nc) {
        let v = mat.column(j);
        let i_idx: usize = 0;
        while (i_idx < j) {
            let qi = q.column(i_idx);
            let rij = qi.dot(v);
            r.set(i_idx, j, rij);
            v = v.sub(qi.scale(rij));
            i_idx = i_idx + 1;
        }
        let rjj = v.norm();
        r.set(j, j, rjj);
        if (rjj > NA_EPSILON) {
            q.set_column(j, v.scale(1.0 / rjj));
        }
        j = j + 1;
    }
    return QRUnpack{ q: q, r: r };
}

/// Solve overdetermined linear least-squares `min ||A * x - b||_2` via `QR`.
pub fn qr_least_squares(a: DMatrix, b: DVector): DVector? {
    let qr = QR.new(a);
    return qr.solve_vec(b);
}
/// Static 2x2 QR decomposition wrapper (`QR2`).
@[Clone, Debug, PartialEq]
pub struct QR2 {
    /// Underlying `QR` factorization.
    pub inner: QR;

    /// Compute 2x2 QR factorization from column-major `[4]f64`.
    pub static fn from_col_array(arr: [4]f64): QR2 {
        let buf: []f64 = [];
        let idx: usize = 0;
        while (idx < 4) { buf.push(arr[idx]); idx = idx + 1; }
        return QR2{ inner: QR.new(DMatrix.from_vec(2, 2, buf)) };
    }

    /// Orthogonal factor `Q`.
    pub fn q(): DMatrix { return _.inner.q(); }

    /// Upper triangular factor `R`.
    pub fn r(): DMatrix { return _.inner.r(); }

    /// Solve linear system `A * x = b`.
    pub fn solve_vec(b: DVector): DVector? { return _.inner.solve_vec(b); }

    /// Attempt to invert the 2x2 matrix.
    pub fn try_inverse(): DMatrix? { return _.inner.try_inverse(); }

    /// Check invertibility.
    pub fn is_invertible(): bool { return _.inner.is_invertible(); }
}


/// Static 3x3 QR decomposition wrapper (`QR3`).
@[Clone, Debug, PartialEq]
pub struct QR3 {
    /// Underlying `QR` factorization.
    pub inner: QR;

    /// Compute 3x3 QR factorization from column-major `[9]f64`.
    pub static fn from_col_array(arr: [9]f64): QR3 {
        let buf: []f64 = [];
        let idx: usize = 0;
        while (idx < 9) { buf.push(arr[idx]); idx = idx + 1; }
        return QR3{ inner: QR.new(DMatrix.from_vec(3, 3, buf)) };
    }

    /// Orthogonal factor `Q`.
    pub fn q(): DMatrix { return _.inner.q(); }

    /// Upper triangular factor `R`.
    pub fn r(): DMatrix { return _.inner.r(); }

    /// Solve linear system `A * x = b`.
    pub fn solve_vec(b: DVector): DVector? { return _.inner.solve_vec(b); }

    /// Attempt to invert the 3x3 matrix.
    pub fn try_inverse(): DMatrix? { return _.inner.try_inverse(); }

    /// Check invertibility.
    pub fn is_invertible(): bool { return _.inner.is_invertible(); }
}


/// Static 4x4 QR decomposition wrapper (`QR4`).
@[Clone, Debug, PartialEq]
pub struct QR4 {
    /// Underlying `QR` factorization.
    pub inner: QR;

    /// Compute 4x4 QR factorization from column-major `[16]f64`.
    pub static fn from_col_array(arr: [16]f64): QR4 {
        let buf: []f64 = [];
        let idx: usize = 0;
        while (idx < 16) { buf.push(arr[idx]); idx = idx + 1; }
        return QR4{ inner: QR.new(DMatrix.from_vec(4, 4, buf)) };
    }

    /// Orthogonal factor `Q`.
    pub fn q(): DMatrix { return _.inner.q(); }

    /// Upper triangular factor `R`.
    pub fn r(): DMatrix { return _.inner.r(); }

    /// Solve linear system `A * x = b`.
    pub fn solve_vec(b: DVector): DVector? { return _.inner.solve_vec(b); }

    /// Attempt to invert the 4x4 matrix.
    pub fn try_inverse(): DMatrix? { return _.inner.try_inverse(); }

    /// Check invertibility.
    pub fn is_invertible(): bool { return _.inner.is_invertible(); }
}

/// Classical Gram-Schmidt orthonormalization of columns of `mat` (`m >= n`).
pub fn classical_gram_schmidt(mat: DMatrix): QRUnpack {
    let nr = mat.nrows_val;
    let nc = mat.ncols_val;
    let q = DMatrix.zeros(nr, nc);
    let r = DMatrix.zeros(nc, nc);
    let j: usize = 0;
    while (j < nc) {
        let aj = mat.column(j);
        let v = aj.clone_vec();
        let i_idx: usize = 0;
        while (i_idx < j) {
            let qi = q.column(i_idx);
            let rij = qi.dot(aj);
            r.set(i_idx, j, rij);
            v = v.sub(qi.scale(rij));
            i_idx = i_idx + 1;
        }
        let rjj = v.norm();
        r.set(j, j, rjj);
        if (rjj > NA_EPSILON) {
            q.set_column(j, v.scale(1.0 / rjj));
        }
        j = j + 1;
    }
    return QRUnpack{ q: q, r: r };
}

/// Orthogonal projection matrix `P = Q * Q^T` onto the column space of `mat`.
pub fn qr_column_space_projector(mat: DMatrix): DMatrix {
    let qr = QR.new(mat);
    let q_m = qr.q();
    return q_m.mul(q_m.transpose());
}

/// Compute least-squares residual norm `||A * x - b||_2` using `QR`.
pub fn qr_least_squares_residual_norm(a: DMatrix, b: DVector): f64? {
    if (x := qr_least_squares(a, b)) {
        return a.mul_vec(x).sub(b).norm();
    }
    return null;
}

/// Estimate condition number ratio `max(|R_ii|) / min(|R_ii|)` from `QR`.
pub fn qr_diag_condition_est(qr: QR): f64 {
    let lim = if (qr.qr_mat.nrows_val < qr.qr_mat.ncols_val) { qr.qr_mat.nrows_val } else { qr.qr_mat.ncols_val };
    if (lim == 0) {
        return 1.0;
    }
    let lo = na_abs(qr.qr_mat.get(0, 0));
    let hi = lo;
    let k: usize = 1;
    while (k < lim) {
        let av = na_abs(qr.qr_mat.get(k, k));
        if (av < lo) { lo = av; }
        if (av > hi) { hi = av; }
        k = k + 1;
    }
    if (lo <= NA_EPSILON) {
        return 1.0e300;
    }
    return hi / lo;
}

/// Static 2x2 Column-Pivoting QR decomposition (`ColPivQR2`).
@[Clone, Debug, PartialEq]
pub struct ColPivQR2 {
    /// Underlying `ColPivQR` factorization.
    pub inner: ColPivQR;

    /// Compute 2x2 column-pivoting QR from column-major `[4]f64`.
    pub static fn from_col_array(arr: [4]f64): ColPivQR2 {
        let buf: []f64 = [];
        let idx: usize = 0;
        while (idx < 4) { buf.push(arr[idx]); idx = idx + 1; }
        return ColPivQR2{ inner: ColPivQR.new(DMatrix.from_vec(2, 2, buf)) };
    }

    /// Orthogonal factor `Q`.
    pub fn q(): DMatrix { return _.inner.q(); }
    /// Upper triangular factor `R`.
    pub fn r(): DMatrix { return _.inner.r(); }
    /// Column permutation `P`.
    pub fn p(): PermutationSequence { return _.inner.p(); }
    /// Numerical rank.
    pub fn rank(eps: f64): usize { return _.inner.rank(eps); }
    /// Check invertibility.
    pub fn is_invertible(): bool { return _.inner.is_invertible(); }
    /// Solve `A * X = B`.
    pub fn solve(b: DMatrix): DMatrix? { return _.inner.solve(b); }
    /// Attempt to compute `A^-1`.
    pub fn try_inverse(): DMatrix? { return _.inner.try_inverse(); }
}


/// Static 3x3 Column-Pivoting QR decomposition (`ColPivQR3`).
@[Clone, Debug, PartialEq]
pub struct ColPivQR3 {
    /// Underlying `ColPivQR` factorization.
    pub inner: ColPivQR;

    /// Compute 3x3 column-pivoting QR from column-major `[9]f64`.
    pub static fn from_col_array(arr: [9]f64): ColPivQR3 {
        let buf: []f64 = [];
        let idx: usize = 0;
        while (idx < 9) { buf.push(arr[idx]); idx = idx + 1; }
        return ColPivQR3{ inner: ColPivQR.new(DMatrix.from_vec(3, 3, buf)) };
    }

    /// Orthogonal factor `Q`.
    pub fn q(): DMatrix { return _.inner.q(); }
    /// Upper triangular factor `R`.
    pub fn r(): DMatrix { return _.inner.r(); }
    /// Column permutation `P`.
    pub fn p(): PermutationSequence { return _.inner.p(); }
    /// Numerical rank.
    pub fn rank(eps: f64): usize { return _.inner.rank(eps); }
    /// Check invertibility.
    pub fn is_invertible(): bool { return _.inner.is_invertible(); }
    /// Solve `A * X = B`.
    pub fn solve(b: DMatrix): DMatrix? { return _.inner.solve(b); }
    /// Attempt to compute `A^-1`.
    pub fn try_inverse(): DMatrix? { return _.inner.try_inverse(); }
}


/// Static 4x4 Column-Pivoting QR decomposition (`ColPivQR4`).
@[Clone, Debug, PartialEq]
pub struct ColPivQR4 {
    /// Underlying `ColPivQR` factorization.
    pub inner: ColPivQR;

    /// Compute 4x4 column-pivoting QR from column-major `[16]f64`.
    pub static fn from_col_array(arr: [16]f64): ColPivQR4 {
        let buf: []f64 = [];
        let idx: usize = 0;
        while (idx < 16) { buf.push(arr[idx]); idx = idx + 1; }
        return ColPivQR4{ inner: ColPivQR.new(DMatrix.from_vec(4, 4, buf)) };
    }

    /// Orthogonal factor `Q`.
    pub fn q(): DMatrix { return _.inner.q(); }
    /// Upper triangular factor `R`.
    pub fn r(): DMatrix { return _.inner.r(); }
    /// Column permutation `P`.
    pub fn p(): PermutationSequence { return _.inner.p(); }
    /// Numerical rank.
    pub fn rank(eps: f64): usize { return _.inner.rank(eps); }
    /// Check invertibility.
    pub fn is_invertible(): bool { return _.inner.is_invertible(); }
    /// Solve `A * X = B`.
    pub fn solve(b: DMatrix): DMatrix? { return _.inner.solve(b); }
    /// Attempt to compute `A^-1`.
    pub fn try_inverse(): DMatrix? { return _.inner.try_inverse(); }
}


/// Compute orthonormal basis for the column space of `mat` using `ColPivQR` and threshold `eps`.
pub fn qr_column_space_basis(mat: DMatrix, eps: f64): DMatrix {
    let cpqr = ColPivQR.new(mat);
    let rk = cpqr.rank(eps);
    let q_m = cpqr.q();
    return q_m.submatrix(0, 0, q_m.nrows_val, rk);
}

/// Solve minimum-norm underdetermined system `A * x = b` (`m < n`) via QR of `A^T`.
pub fn qr_min_norm_underdetermined(a: DMatrix, b: DVector): DVector? {
    let at = a.transpose();
    let qr = QR.new(at);
    let r_m = qr.r();
    let m = a.nrows_val;
    // Solve R^T * y = b (forward substitution)
    let y = b.clone_vec();
    let row: usize = 0;
    while (row < m) {
        let acc = y.data[row];
        let k: usize = 0;
        while (k < row) {
            acc = acc - r_m.get(k, row) * y.data[k];
            k = k + 1;
        }
        let diag = r_m.get(row, row);
        if (na_abs(diag) <= NA_EPSILON) {
            return null;
        }
        y.data[row] = acc / diag;
        row = row + 1;
    }
    return qr.q().mul_vec(y);
}

/// Compute `Q^T * Q - I` orthogonality error norm of a `QR` decomposition.
pub fn qr_orthogonality_error(qr: QR): f64 {
    let q_m = qr.q();
    let k = q_m.ncols_val;
    let prod = q_m.transpose().mul(q_m);
    return prod.sub(DMatrix.identity(k, k)).norm();
}

/// Compute `||Q * R - A||_F` factorization residual of a `QR` decomposition.
pub fn qr_factorization_error(a: DMatrix, qr: QR): f64 {
    return qr_recompose(qr).sub(a).norm();
}

/// Single-precision QR decomposition (`QR<f32>`).
@[Clone, Debug, PartialEq]
pub struct QRF32 {
    /// Underlying `QR` factorization.
    pub inner: QR;

    /// Compute `QRF32` from column-major `[]f32` buffer of shape `(nr, nc)`.
    pub static fn from_col_slice(nr: usize, nc: usize, data: []f32): QRF32 {
        let d64: []f64 = [];
        let idx: usize = 0;
        while (idx < data.len) { d64.push(data[idx] as f64); idx = idx + 1; }
        return QRF32{ inner: QR.new(DMatrix.from_column_slice(nr, nc, d64)) };
    }

    /// Solve least-squares system `A * x = b` for `[]f32` RHS vector.
    pub fn solve_slice(b: []f32): ([]f32)? {
        let b64: []f64 = [];
        let idx: usize = 0;
        while (idx < b.len) { b64.push(b[idx] as f64); idx = idx + 1; }
        if (sol := _.inner.solve_vec(DVector.from_vec(b64))) {
            let out: []f32 = [];
            let k: usize = 0;
            while (k < sol.data.len) { out.push(sol.data[k] as f32); k = k + 1; }
            return out;
        }
        return null;
    }

    /// Check invertibility.
    pub fn is_invertible(): bool { return _.inner.is_invertible(); }
}

/// Compute QR factorization of `A` and return the `R`-diagonal absolute values.
pub fn qr_r_diag_abs(qr: QR): DVector {
    let lim = if (qr.qr_mat.nrows_val < qr.qr_mat.ncols_val) { qr.qr_mat.nrows_val } else { qr.qr_mat.ncols_val };
    let out = DVector.zeros(lim);
    let k: usize = 0;
    while (k < lim) {
        out.data[k] = na_abs(qr.qr_mat.get(k, k));
        k = k + 1;
    }
    return out;
}

/// Compute absolute determinant `|det(A)| = prod |R_ii|` from a square `QR` decomposition.
pub fn qr_abs_determinant(qr: QR): f64 {
    if (!qr.qr_mat.is_square()) { return 0.0; }
    let prod: f64 = 1.0;
    let k: usize = 0;
    while (k < qr.qr_mat.nrows_val) {
        prod = prod * na_abs(qr.qr_mat.get(k, k));
        k = k + 1;
    }
    return prod;
}

/// Orthogonalize a set of column vectors in `mat` returning `Q` with positive `R` diagonal.
pub fn qr_positive_diagonal_q(mat: DMatrix): DMatrix {
    let qr = QR.new(mat);
    let q = qr.q();
    let r = qr.r();
    let lim = if (r.nrows_val < r.ncols_val) { r.nrows_val } else { r.ncols_val };
    let c: usize = 0;
    while (c < lim) {
        if (r.get(c, c) < 0.0) {
            let row: usize = 0;
            while (row < q.nrows_val) {
                q.set(row, c, -q.get(row, c));
                row = row + 1;
            }
        }
        c = c + 1;
    }
    return q;
}

/// Solve weighted linear least squares `min ||W^(1/2) * (A * x - b)||_2` via `QR`.
pub fn qr_weighted_least_squares(a: DMatrix, b: DVector, sqrt_weights: DVector): DVector? {
    let nr = a.nrows_val;
    let nc = a.ncols_val;
    let aw = DMatrix.zeros(nr, nc);
    let bw = DVector.zeros(nr);
    let r: usize = 0;
    while (r < nr) {
        let w = sqrt_weights.at(r);
        bw.data[r] = b.at(r) * w;
        let c: usize = 0;
        while (c < nc) {
            aw.set(r, c, a.get(r, c) * w);
            c = c + 1;
        }
        r = r + 1;
    }
    return qr_least_squares(aw, bw);
}

/// Solve constrained equality least-squares via stacked penalty `QR` (`[A; mu*C] x ~= [b; mu*d]`).
pub fn qr_penalty_constrained_ls(
    a: DMatrix,
    b: DVector,
    c_mat: DMatrix,
    d_vec: DVector,
    mu: f64,
): DVector? {
    let nr1 = a.nrows_val;
    let nr2 = c_mat.nrows_val;
    let nc = a.ncols_val;
    let stacked = DMatrix.zeros(nr1 + nr2, nc);
    let rhs = DVector.zeros(nr1 + nr2);
    let r: usize = 0;
    while (r < nr1) {
        rhs.data[r] = b.at(r);
        let col: usize = 0;
        while (col < nc) { stacked.set(r, col, a.get(r, col)); col = col + 1; }
        r = r + 1;
    }
    let r2: usize = 0;
    while (r2 < nr2) {
        rhs.data[nr1 + r2] = d_vec.at(r2) * mu;
        let col: usize = 0;
        while (col < nc) { stacked.set(nr1 + r2, col, c_mat.get(r2, col) * mu); col = col + 1; }
        r2 = r2 + 1;
    }
    return qr_least_squares(stacked, rhs);
}

/// Solve `ColPivQR` for a `DVector` RHS (`ColPivQR::solve_vec`).
pub fn col_piv_qr_solve_vec(cpqr: ColPivQR, b: DVector): DVector? {
    let bm = DMatrix.from_column_slice(b.len(), 1, b.data);
    if (sol := cpqr.solve(bm)) {
        return sol.column(0);
    }
    return null;
}

/// Compute `||Q * R * P^T - A||_F` factorization error for `ColPivQR`.
pub fn col_piv_qr_factorization_error(a: DMatrix, cpqr: ColPivQR): f64 {
    return col_piv_qr_recompose(cpqr).sub(a).norm();
}

/// Householder LQ decomposition `A = L * Q` (transposed QR for wide matrices `m <= n`).
@[Clone, Debug, PartialEq]
pub struct LQ {
    /// Lower triangular factor `L`.
    pub l_mat: DMatrix;
    /// Orthogonal factor `Q` (`Q * Q^T = I`).
    pub q_mat: DMatrix;

    /// Compute the LQ decomposition of `mat` via QR of `mat^T`.
    pub static fn new(mat: DMatrix): LQ {
        let qr = QR.new(mat.transpose());
        return LQ{ l_mat: qr.r().transpose(), q_mat: qr.q().transpose() };
    }

    /// Return lower triangular factor `L`.
    pub fn l(): DMatrix { return _.l_mat.clone_mat(); }
    /// Return orthogonal factor `Q`.
    pub fn q(): DMatrix { return _.q_mat.clone_mat(); }
    /// Recompose `L * Q`.
    pub fn recompose(): DMatrix { return _.l_mat.mul(_.q_mat); }

    /// Solve minimum-norm underdetermined system `A * x = b`.
    pub fn solve_min_norm(b: DVector): DVector? {
        let n = _.l_mat.nrows_val;
        let y = b.clone_vec();
        let r: usize = 0;
        while (r < n) {
            let acc = y.data[r];
            let k: usize = 0;
            while (k < r) { acc = acc - _.l_mat.get(r, k) * y.data[k]; k = k + 1; }
            let diag = _.l_mat.get(r, r);
            if (na_abs(diag) <= NA_EPSILON) { return null; }
            y.data[r] = acc / diag;
            r = r + 1;
        }
        return _.q_mat.tr_mul_vec(y);
    }
}

/// Fast O(n^2) Givens QR factorization of an upper Hessenberg matrix `H = Q * R`.
pub fn hessenberg_qr_givens(h_mat: DMatrix): QRUnpack {
    let n = h_mat.nrows_val;
    let r = h_mat.clone_mat();
    let q = DMatrix.identity(n, n);
    let k: usize = 0;
    while (k + 1 < n) {
        let a = r.get(k, k);
        let b = r.get(k + 1, k);
        let hyp = if (na_abs(a) > na_abs(b)) {
            let t = b / (a + 1.0e-30);
            na_abs(a) * (1.0 + 0.5 * t * t)
        } else if (na_abs(b) > NA_EPSILON) {
            let t = a / (b + 1.0e-30);
            na_abs(b) * (1.0 + 0.5 * t * t)
        } else {
            0.0
        };
        if (na_abs(b) > NA_EPSILON && hyp > NA_EPSILON) {
            let c = a / hyp;
            let s = -b / hyp;
            // Apply to rows k, k+1 of R
            let col = k;
            while (col < n) {
                let r1 = r.get(k, col);
                let r2 = r.get(k + 1, col);
                r.set(k, col, c * r1 - s * r2);
                r.set(k + 1, col, s * r1 + c * r2);
                col = col + 1;
            }
            // Accumulate into columns k, k+1 of Q
            let row: usize = 0;
            while (row < n) {
                let q1 = q.get(row, k);
                let q2 = q.get(row, k + 1);
                q.set(row, k, c * q1 - s * q2);
                q.set(row, k + 1, s * q1 + c * q2);
                row = row + 1;
            }
        }
        k = k + 1;
    }
    return QRUnpack{ q: q, r: r };
}

/// Batch linear solver descriptor for `QR` factorizations.
@[Clone, Debug, PartialEq]
pub struct QRBatchSolver {
    /// Stored matrix factorizations.
    pub factors: []QR;

    /// Construct an empty `QRBatchSolver`.
    pub static fn new(): QRBatchSolver {
        return QRBatchSolver{ factors: [] };
    }

    /// Factorize `mat` and append it to the batch.
    pub fn push_matrix(*_, mat: DMatrix) {
        _.factors.push(QR.new(mat));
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


/// Batch linear solver descriptor for `ColPivQR` factorizations.
@[Clone, Debug, PartialEq]
pub struct ColPivQRBatchSolver {
    /// Stored matrix factorizations.
    pub factors: []ColPivQR;

    /// Construct an empty `ColPivQRBatchSolver`.
    pub static fn new(): ColPivQRBatchSolver {
        return ColPivQRBatchSolver{ factors: [] };
    }

    /// Factorize `mat` and append it to the batch.
    pub fn push_matrix(*_, mat: DMatrix) {
        _.factors.push(ColPivQR.new(mat));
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

/// Static 2x2 lower-triangular matrix (`QrLowerTri2`).
@[Copy, Clone, Debug, PartialEq]
pub struct QrLowerTri2 {
    /// Column-major lower-triangular storage.
    pub data: [4]f64;

    /// Zero lower-triangular 2x2 matrix.
    pub static fn zeros(): QrLowerTri2 {
        let d: [4]f64 = [0.0, 0.0, 0.0, 0.0];
        return QrLowerTri2{ data: d };
    }

    /// Identity lower-triangular 2x2 matrix.
    pub static fn identity(): QrLowerTri2 {
        let m = QrLowerTri2.zeros();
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

/// Static 2x2 upper-triangular matrix (`QrUpperTri2`).
@[Copy, Clone, Debug, PartialEq]
pub struct QrUpperTri2 {
    /// Column-major upper-triangular storage.
    pub data: [4]f64;

    /// Zero upper-triangular 2x2 matrix.
    pub static fn zeros(): QrUpperTri2 {
        let d: [4]f64 = [0.0, 0.0, 0.0, 0.0];
        return QrUpperTri2{ data: d };
    }

    /// Identity upper-triangular 2x2 matrix.
    pub static fn identity(): QrUpperTri2 {
        let m = QrUpperTri2.zeros();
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


/// Static 3x3 lower-triangular matrix (`QrLowerTri3`).
@[Copy, Clone, Debug, PartialEq]
pub struct QrLowerTri3 {
    /// Column-major lower-triangular storage.
    pub data: [9]f64;

    /// Zero lower-triangular 3x3 matrix.
    pub static fn zeros(): QrLowerTri3 {
        let d: [9]f64 = [0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0];
        return QrLowerTri3{ data: d };
    }

    /// Identity lower-triangular 3x3 matrix.
    pub static fn identity(): QrLowerTri3 {
        let m = QrLowerTri3.zeros();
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

/// Static 3x3 upper-triangular matrix (`QrUpperTri3`).
@[Copy, Clone, Debug, PartialEq]
pub struct QrUpperTri3 {
    /// Column-major upper-triangular storage.
    pub data: [9]f64;

    /// Zero upper-triangular 3x3 matrix.
    pub static fn zeros(): QrUpperTri3 {
        let d: [9]f64 = [0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0];
        return QrUpperTri3{ data: d };
    }

    /// Identity upper-triangular 3x3 matrix.
    pub static fn identity(): QrUpperTri3 {
        let m = QrUpperTri3.zeros();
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
