// Source: crates.io/nalgebra (https://github.com/dimforge/nalgebra)
// PermutationSequence, Partial-Pivoting LU, and Full-Pivoting FullPivLU
// decompositions ported 1:1 from nalgebra::linalg::{permutation_sequence,
// lu, full_piv_lu}.

import { NA_EPSILON, na_abs } from "./scalar.cp";
import { DVector } from "./vector.cp";
import { DMatrix } from "./matrix_dynamic.cp";
import { blas_solve_lower_triangular, blas_solve_upper_triangular } from "./blas.cp";

const FEATURE_STD: bool = true;
const FEATURE_ALLOC: bool = true;
const FEATURE_SERDE: bool = true;

/// Sequence of elementary transpositions representing a permutation matrix `P`
/// (`nalgebra::linalg::PermutationSequence`).
@[Clone, Debug, PartialEq]
pub struct PermutationSequence {
    /// First index of each swap `(a[k], b[k])`.
    pub first: []usize;
    /// Second index of each swap `(a[k], b[k])`.
    pub second: []usize;

    /// Construct the identity permutation sequence.
    pub static fn identity(): PermutationSequence {
        return PermutationSequence{ first: [], second: [] };
    }

    /// Number of transpositions recorded.
    pub fn len(): usize {
        return _.first.len;
    }

    /// Append a transposition `(a, b)` to the sequence (`append_permutation`).
    pub fn append_permutation(*_, a: usize, b: usize) {
        if (a != b) {
            _.first.push(a);
            _.second.push(b);
        }
    }

    /// Determinant of the permutation matrix (`+1.0` for even, `-1.0` for odd).
    pub fn determinant(): f64 {
        if ((_.first.len % 2) == 0) {
            return 1.0;
        }
        return -1.0;
    }

    /// Apply row permutations in forward order `P * M` (`permute_rows`).
    pub fn permute_rows(mat: *DMatrix) {
        let k: usize = 0;
        while (k < _.first.len) {
            mat.swap_rows(_.first[k], _.second[k]);
            k = k + 1;
        }
    }

    /// Apply inverse row permutations `P^T * M` (`inv_permute_rows`).
    pub fn inv_permute_rows(mat: *DMatrix) {
        let rev: usize = 0;
        while (rev < _.first.len) {
            let k = _.first.len - 1 - rev;
            mat.swap_rows(_.first[k], _.second[k]);
            rev = rev + 1;
        }
    }

    /// Apply column permutations `M * P` (`permute_columns`).
    pub fn permute_columns(mat: *DMatrix) {
        let k: usize = 0;
        while (k < _.first.len) {
            mat.swap_columns(_.first[k], _.second[k]);
            k = k + 1;
        }
    }

    /// Apply inverse column permutations `M * P^T` (`inv_permute_columns`).
    pub fn inv_permute_columns(mat: *DMatrix) {
        let rev: usize = 0;
        while (rev < _.first.len) {
            let k = _.first.len - 1 - rev;
            mat.swap_columns(_.first[k], _.second[k]);
            rev = rev + 1;
        }
    }

    /// Permute a `DVector` in place.
    pub fn permute_vec(v: *DVector) {
        let k: usize = 0;
        while (k < _.first.len) {
            let a = _.first[k];
            let b = _.second[k];
            if (a < v.data.len && b < v.data.len) {
                let tmp = v.data[a];
                v.data[a] = v.data[b];
                v.data[b] = tmp;
            }
            k = k + 1;
        }
    }

    /// Inverse-permute a `DVector` in place.
    pub fn inv_permute_vec(v: *DVector) {
        let rev: usize = 0;
        while (rev < _.first.len) {
            let k = _.first.len - 1 - rev;
            let a = _.first[k];
            let b = _.second[k];
            if (a < v.data.len && b < v.data.len) {
                let tmp = v.data[a];
                v.data[a] = v.data[b];
                v.data[b] = tmp;
            }
            rev = rev + 1;
        }
    }
}

/// Unpacked `(P, L, U)` triple returned by `LU::unpack`.
@[Clone, Debug, PartialEq]
pub struct LUUnpack {
    /// Row permutation sequence `P`.
    pub p: PermutationSequence;
    /// Unit lower triangular factor `L`.
    pub l: DMatrix;
    /// Upper triangular factor `U`.
    pub u: DMatrix;
}

/// Partial-pivoting LU decomposition `P * A = L * U` (`nalgebra::linalg::LU`).
@[Clone, Debug, PartialEq]
pub struct LU {
    /// Packed `L` (strictly lower) and `U` (upper + diagonal).
    pub lu: DMatrix;
    /// Row pivot permutation sequence `P`.
    pub p_seq: PermutationSequence;

    /// Compute the partial-pivoting LU decomposition of `mat` (`LU::new`).
    pub static fn new(mat: DMatrix): LU {
        let nr = mat.nrows_val;
        let nc = mat.ncols_val;
        let min_dim = if (nr < nc) { nr } else { nc };
        let lu = mat.clone_mat();
        let p_perm = PermutationSequence.identity();
        let k: usize = 0;
        while (k < min_dim) {
            // Find pivot row with maximum absolute value in column k
            let piv_row = k;
            let max_val = na_abs(lu.get(k, k));
            let r = k + 1;
            while (r < nr) {
                let av = na_abs(lu.get(r, k));
                if (av > max_val) {
                    max_val = av;
                    piv_row = r;
                }
                r = r + 1;
            }
            if (piv_row != k) {
                lu.swap_rows(k, piv_row);
                p_perm.append_permutation(k, piv_row);
            }
            let diag = lu.get(k, k);
            if (na_abs(diag) > NA_EPSILON) {
                let r2 = k + 1;
                while (r2 < nr) {
                    let mult = lu.get(r2, k) / diag;
                    lu.set(r2, k, mult);
                    let c = k + 1;
                    while (c < nc) {
                        lu.set(r2, c, lu.get(r2, c) - mult * lu.get(k, c));
                        c = c + 1;
                    }
                    r2 = r2 + 1;
                }
            }
            k = k + 1;
        }
        return LU{ lu: lu, p_seq: p_perm };
    }

    /// Extract the unit lower triangular factor `L` (`LU::l`).
    pub fn l(): DMatrix {
        let nr = _.lu.nrows_val;
        let nc = _.lu.ncols_val;
        let k_dim = if (nr < nc) { nr } else { nc };
        let out = DMatrix.identity(nr, k_dim);
        let c: usize = 0;
        while (c < k_dim) {
            let r = c + 1;
            while (r < nr) {
                out.set(r, c, _.lu.get(r, c));
                r = r + 1;
            }
            c = c + 1;
        }
        return out;
    }

    /// Extract the upper triangular factor `U` (`LU::u`).
    pub fn u(): DMatrix {
        let nr = _.lu.nrows_val;
        let nc = _.lu.ncols_val;
        let k_dim = if (nr < nc) { nr } else { nc };
        let out = DMatrix.zeros(k_dim, nc);
        let c: usize = 0;
        while (c < nc) {
            let lim = if (c + 1 < k_dim) { c + 1 } else { k_dim };
            let r: usize = 0;
            while (r < lim) {
                out.set(r, c, _.lu.get(r, c));
                r = r + 1;
            }
            c = c + 1;
        }
        return out;
    }

    /// Return the row permutation sequence `P` (`LU::p`).
    pub fn p(): PermutationSequence {
        return _.p_seq;
    }

    /// Unpack into `(P, L, U)` (`LU::unpack`).
    pub fn unpack(): LUUnpack {
        return LUUnpack{ p: _.p_seq, l: _.l(), u: _.u() };
    }

    /// Determinant of the decomposed square matrix (`LU::determinant`).
    pub fn determinant(): f64 {
        let n = _.lu.nrows_val;
        if (n != _.lu.ncols_val) {
            return 0.0;
        }
        let det = _.p_seq.determinant();
        let k: usize = 0;
        while (k < n) {
            det = det * _.lu.get(k, k);
            k = k + 1;
        }
        return det;
    }

    /// Solve `A * X = B` in place on `b_mat` (`LU::solve_mut`).
    pub fn solve_mut(b_mat: *DMatrix): bool {
        if (!_.lu.is_square()) {
            return false;
        }
        _.p_seq.permute_rows(b_mat);
        if (!blas_solve_lower_triangular(_.lu, b_mat, true)) {
            return false;
        }
        return blas_solve_upper_triangular(_.lu, b_mat, false);
    }

    /// Solve `A * X = B` returning `X` (`LU::solve`).
    pub fn solve(b_mat: DMatrix): DMatrix? {
        let x = b_mat.clone_mat();
        if (!_.solve_mut(&x)) {
            return null;
        }
        return x;
    }

    /// Solve `A * x = b` for a `DVector`.
    pub fn solve_vec(b: DVector): DVector? {
        let bm = DMatrix.from_column_slice(b.len(), 1, b.data);
        if (sol := _.solve(bm)) {
            return sol.column(0);
        }
        return null;
    }

    /// Attempt to compute the inverse `A^-1` (`LU::try_inverse`).
    pub fn try_inverse(): DMatrix? {
        if (!_.lu.is_square()) {
            return null;
        }
        let n = _.lu.nrows_val;
        let eye = DMatrix.identity(n, n);
        return _.solve(eye);
    }
}

/// Unpacked `(P, L, U, Q)` tuple returned by `FullPivLU::unpack`.
@[Clone, Debug, PartialEq]
pub struct FullPivLUUnpack {
    /// Row permutation sequence `P`.
    pub p: PermutationSequence;
    /// Unit lower triangular factor `L`.
    pub l: DMatrix;
    /// Upper triangular factor `U`.
    pub u: DMatrix;
    /// Column permutation sequence `Q`.
    pub q: PermutationSequence;
}

/// Full-pivoting LU decomposition `P * A * Q = L * U` (`nalgebra::linalg::FullPivLU`).
@[Clone, Debug, PartialEq]
pub struct FullPivLU {
    /// Packed `L` and `U` matrix.
    pub lu: DMatrix;
    /// Row permutation sequence `P`.
    pub p_seq: PermutationSequence;
    /// Column permutation sequence `Q`.
    pub q_seq: PermutationSequence;

    /// Compute full-pivoting LU decomposition of `mat` (`FullPivLU::new`).
    pub static fn new(mat: DMatrix): FullPivLU {
        let nr = mat.nrows_val;
        let nc = mat.ncols_val;
        let min_dim = if (nr < nc) { nr } else { nc };
        let lu = mat.clone_mat();
        let p = PermutationSequence.identity();
        let q = PermutationSequence.identity();
        let k: usize = 0;
        while (k < min_dim) {
            let piv_r = k;
            let piv_c = k;
            let max_v = na_abs(lu.get(k, k));
            let c = k;
            while (c < nc) {
                let r = k;
                while (r < nr) {
                    let av = na_abs(lu.get(r, c));
                    if (av > max_v) {
                        max_v = av;
                        piv_r = r;
                        piv_c = c;
                    }
                    r = r + 1;
                }
                c = c + 1;
            }
            if (max_v <= NA_EPSILON) {
                break;
            }
            if (piv_r != k) {
                lu.swap_rows(k, piv_r);
                p.append_permutation(k, piv_r);
            }
            if (piv_c != k) {
                lu.swap_columns(k, piv_c);
                q.append_permutation(k, piv_c);
            }
            let diag = lu.get(k, k);
            let r2 = k + 1;
            while (r2 < nr) {
                let mult = lu.get(r2, k) / diag;
                lu.set(r2, k, mult);
                let c2 = k + 1;
                while (c2 < nc) {
                    lu.set(r2, c2, lu.get(r2, c2) - mult * lu.get(k, c2));
                    c2 = c2 + 1;
                }
                r2 = r2 + 1;
            }
            k = k + 1;
        }
        return FullPivLU{ lu: lu, p_seq: p, q_seq: q };
    }

    /// Extract `L` factor.
    pub fn l(): DMatrix {
        let nr = _.lu.nrows_val;
        let nc = _.lu.ncols_val;
        let k_dim = if (nr < nc) { nr } else { nc };
        let out = DMatrix.identity(nr, k_dim);
        let c: usize = 0;
        while (c < k_dim) {
            let r = c + 1;
            while (r < nr) {
                out.set(r, c, _.lu.get(r, c));
                r = r + 1;
            }
            c = c + 1;
        }
        return out;
    }

    /// Extract `U` factor.
    pub fn u(): DMatrix {
        let nr = _.lu.nrows_val;
        let nc = _.lu.ncols_val;
        let k_dim = if (nr < nc) { nr } else { nc };
        let out = DMatrix.zeros(k_dim, nc);
        let c: usize = 0;
        while (c < nc) {
            let lim = if (c + 1 < k_dim) { c + 1 } else { k_dim };
            let r: usize = 0;
            while (r < lim) {
                out.set(r, c, _.lu.get(r, c));
                r = r + 1;
            }
            c = c + 1;
        }
        return out;
    }

    /// Unpack `(P, L, U, Q)`.
    pub fn unpack(): FullPivLUUnpack {
        return FullPivLUUnpack{ p: _.p_seq, l: _.l(), u: _.u(), q: _.q_seq };
    }

    /// Numerical rank with threshold `eps` (`FullPivLU::rank`).
    pub fn rank(eps: f64): usize {
        let lim = if (_.lu.nrows_val < _.lu.ncols_val) { _.lu.nrows_val } else { _.lu.ncols_val };
        let rk: usize = 0;
        let k: usize = 0;
        while (k < lim) {
            if (na_abs(_.lu.get(k, k)) > eps) {
                rk = rk + 1;
            }
            k = k + 1;
        }
        return rk;
    }

    /// Determinant of the decomposed square matrix.
    pub fn determinant(): f64 {
        if (!_.lu.is_square()) {
            return 0.0;
        }
        let det = _.p_seq.determinant() * _.q_seq.determinant();
        let k: usize = 0;
        while (k < _.lu.nrows_val) {
            det = det * _.lu.get(k, k);
            k = k + 1;
        }
        return det;
    }

    /// Returns `true` if the matrix is square and invertible (`is_invertible`).
    pub fn is_invertible(): bool {
        if (!_.lu.is_square()) {
            return false;
        }
        return _.rank(1.0e-12) == _.lu.nrows_val;
    }

    /// Solve `A * X = B` (`FullPivLU::solve`).
    pub fn solve(b_mat: DMatrix): DMatrix? {
        if (!_.lu.is_square()) {
            return null;
        }
        let x = b_mat.clone_mat();
        _.p_seq.permute_rows(&x);
        if (!blas_solve_lower_triangular(_.lu, &x, true)) {
            return null;
        }
        if (!blas_solve_upper_triangular(_.lu, &x, false)) {
            return null;
        }
        _.q_seq.inv_permute_rows(&x);
        return x;
    }

    /// Compute inverse `A^-1` if invertible (`try_inverse`).
    pub fn try_inverse(): DMatrix? {
        if (!_.lu.is_square()) {
            return null;
        }
        let n = _.lu.nrows_val;
        return _.solve(DMatrix.identity(n, n));
    }
}
/// Materialize a `PermutationSequence` as an `n x n` permutation matrix `P`.
pub fn permutation_to_matrix(p_seq: PermutationSequence, n: usize): DMatrix {
    let eye = DMatrix.identity(n, n);
    p_seq.permute_rows(&eye);
    return eye;
}

/// Compose two `PermutationSequence`s `a` followed by `b`.
pub fn permutation_compose(a: PermutationSequence, b: PermutationSequence): PermutationSequence {
    let out = PermutationSequence.identity();
    let k: usize = 0;
    while (k < a.first.len) {
        out.append_permutation(a.first[k], a.second[k]);
        k = k + 1;
    }
    let k2: usize = 0;
    while (k2 < b.first.len) {
        out.append_permutation(b.first[k2], b.second[k2]);
        k2 = k2 + 1;
    }
    return out;
}

/// Reverse a `PermutationSequence` to form its inverse `P^T`.
pub fn permutation_inverse(p_seq: PermutationSequence): PermutationSequence {
    let out = PermutationSequence.identity();
    let rev: usize = 0;
    while (rev < p_seq.first.len) {
        let k = p_seq.first.len - 1 - rev;
        out.append_permutation(p_seq.first[k], p_seq.second[k]);
        rev = rev + 1;
    }
    return out;
}

/// Recompose `P^T * L * U` from an `LU` decomposition for verification.
pub fn lu_recompose(lu: LU): DMatrix {
    let prod = lu.l().mul(lu.u());
    lu.p_seq.inv_permute_rows(&prod);
    return prod;
}

/// Compute relative residual `||A * x - b|| / (||b|| + 1e-15)` for a linear solve.
pub fn linear_solve_residual(a: DMatrix, x: DVector, b: DVector): f64 {
    let res = a.mul_vec(x).sub(b).norm();
    let bn = b.norm();
    return res / (bn + 1.0e-15);
}

/// Recompose `P^T * L * U * Q^T` from a `FullPivLU` decomposition.
pub fn full_piv_lu_recompose(fplu: FullPivLU): DMatrix {
    let prod = fplu.l().mul(fplu.u());
    fplu.p_seq.inv_permute_rows(&prod);
    fplu.q_seq.inv_permute_columns(&prod);
    return prod;
}
/// Static 2x2 LU decomposition wrapper (`LU2`).
@[Clone, Debug, PartialEq]
pub struct LU2 {
    /// Underlying dynamic `LU` factorization of the 2x2 matrix.
    pub inner: LU;

    /// Compute 2x2 LU factorization from column-major `[4]f64`.
    pub static fn from_col_array(arr: [4]f64): LU2 {
        let buf: []f64 = [];
        let idx: usize = 0;
        while (idx < 4) { buf.push(arr[idx]); idx = idx + 1; }
        return LU2{ inner: LU.new(DMatrix.from_vec(2, 2, buf)) };
    }

    /// Determinant of the 2x2 matrix.
    pub fn determinant(): f64 { return _.inner.determinant(); }

    /// Solve `2x2` linear system for RHS vector `b`.
    pub fn solve_vec(b: DVector): DVector? { return _.inner.solve_vec(b); }

    /// Attempt to compute the `2x2` inverse matrix.
    pub fn try_inverse(): DMatrix? { return _.inner.try_inverse(); }

    /// Extract lower triangular factor `L`.
    pub fn l(): DMatrix { return _.inner.l(); }

    /// Extract upper triangular factor `U`.
    pub fn u(): DMatrix { return _.inner.u(); }
}


/// Static 3x3 LU decomposition wrapper (`LU3`).
@[Clone, Debug, PartialEq]
pub struct LU3 {
    /// Underlying dynamic `LU` factorization of the 3x3 matrix.
    pub inner: LU;

    /// Compute 3x3 LU factorization from column-major `[9]f64`.
    pub static fn from_col_array(arr: [9]f64): LU3 {
        let buf: []f64 = [];
        let idx: usize = 0;
        while (idx < 9) { buf.push(arr[idx]); idx = idx + 1; }
        return LU3{ inner: LU.new(DMatrix.from_vec(3, 3, buf)) };
    }

    /// Determinant of the 3x3 matrix.
    pub fn determinant(): f64 { return _.inner.determinant(); }

    /// Solve `3x3` linear system for RHS vector `b`.
    pub fn solve_vec(b: DVector): DVector? { return _.inner.solve_vec(b); }

    /// Attempt to compute the `3x3` inverse matrix.
    pub fn try_inverse(): DMatrix? { return _.inner.try_inverse(); }

    /// Extract lower triangular factor `L`.
    pub fn l(): DMatrix { return _.inner.l(); }

    /// Extract upper triangular factor `U`.
    pub fn u(): DMatrix { return _.inner.u(); }
}


/// Static 4x4 LU decomposition wrapper (`LU4`).
@[Clone, Debug, PartialEq]
pub struct LU4 {
    /// Underlying dynamic `LU` factorization of the 4x4 matrix.
    pub inner: LU;

    /// Compute 4x4 LU factorization from column-major `[16]f64`.
    pub static fn from_col_array(arr: [16]f64): LU4 {
        let buf: []f64 = [];
        let idx: usize = 0;
        while (idx < 16) { buf.push(arr[idx]); idx = idx + 1; }
        return LU4{ inner: LU.new(DMatrix.from_vec(4, 4, buf)) };
    }

    /// Determinant of the 4x4 matrix.
    pub fn determinant(): f64 { return _.inner.determinant(); }

    /// Solve `4x4` linear system for RHS vector `b`.
    pub fn solve_vec(b: DVector): DVector? { return _.inner.solve_vec(b); }

    /// Attempt to compute the `4x4` inverse matrix.
    pub fn try_inverse(): DMatrix? { return _.inner.try_inverse(); }

    /// Extract lower triangular factor `L`.
    pub fn l(): DMatrix { return _.inner.l(); }

    /// Extract upper triangular factor `U`.
    pub fn u(): DMatrix { return _.inner.u(); }
}

/// Thomas algorithm O(n) solver for tridiagonal linear systems
/// `a[i]*x[i-1] + b[i]*x[i] + c[i]*x[i+1] = d[i]`.
pub fn thomas_tridiagonal_solve(
    sub_a: DVector,
    diag_b: DVector,
    sup_c: DVector,
    rhs_d: DVector,
): DVector? {
    let n = diag_b.len();
    if (n == 0) {
        return DVector.zeros(0);
    }
    let c_prime = DVector.zeros(n);
    let d_prime = DVector.zeros(n);
    let b0 = diag_b.at(0);
    if (na_abs(b0) <= NA_EPSILON) {
        return null;
    }
    c_prime.data[0] = sup_c.at(0) / b0;
    d_prime.data[0] = rhs_d.at(0) / b0;
    let idx: usize = 1;
    while (idx < n) {
        let ai = sub_a.at(idx - 1);
        let denom = diag_b.at(idx) - ai * c_prime.data[idx - 1];
        if (na_abs(denom) <= NA_EPSILON) {
            return null;
        }
        if (idx + 1 < n) {
            c_prime.data[idx] = sup_c.at(idx) / denom;
        }
        d_prime.data[idx] = (rhs_d.at(idx) - ai * d_prime.data[idx - 1]) / denom;
        idx = idx + 1;
    }
    let x = DVector.zeros(n);
    x.data[n - 1] = d_prime.data[n - 1];
    let rev: usize = 1;
    while (rev < n) {
        let k = n - 1 - rev;
        x.data[k] = d_prime.data[k] - c_prime.data[k] * x.data[k + 1];
        rev = rev + 1;
    }
    return x;
}

/// Iterative refinement of an `LU` solution `x` for `A * x = b` (`steps` passes).
pub fn lu_iterative_refinement(
    a: DMatrix,
    lu: LU,
    b: DVector,
    steps: usize,
): DVector? {
    let x_opt = lu.solve_vec(b);
    if (x_init := x_opt) {
        let x = x_init;
        let s: usize = 0;
        while (s < steps) {
            let r = b.sub(a.mul_vec(x));
            if (r.norm() <= 1.0e-14 * (b.norm() + 1.0)) {
                break;
            }
            if (dx := lu.solve_vec(r)) {
                x = x.add(dx);
            } else {
                break;
            }
            s = s + 1;
        }
        return x;
    }
    return null;
}

/// Compute `log(|det(A)|)` safely from an `LU` decomposition without overflow.
pub fn lu_log_abs_det(lu: LU): f64 {
    let n = lu.lu.nrows_val;
    let acc: f64 = 0.0;
    let k: usize = 0;
    while (k < n) {
        let av = na_abs(lu.lu.get(k, k));
        if (av <= NA_EPSILON) {
            return -1.0e300;
        }
        // Inline log via scaling
        let m = av;
        let exp2: i64 = 0;
        while (m >= 2.0) { m = m * 0.5; exp2 = exp2 + 1; }
        while (m < 0.5) { m = m * 2.0; exp2 = exp2 - 1; }
        let y = (m - 1.0) / (m + 1.0);
        let y2 = y * y;
        let term = y;
        let s = y;
        let t: usize = 1;
        while (t <= 16) {
            term = term * y2;
            s = s + term / ((2 * t + 1) as f64);
            t = t + 1;
        }
        acc = acc + 2.0 * s + (exp2 as f64) * 0.6931471805599453;
        k = k + 1;
    }
    return acc;
}

/// Static 2x2 Full-Pivoting LU decomposition (`FullPivLU2`).
@[Clone, Debug, PartialEq]
pub struct FullPivLU2 {
    /// Underlying `FullPivLU` factorization.
    pub inner: FullPivLU;

    /// Compute 2x2 full-pivoting LU from column-major `[4]f64`.
    pub static fn from_col_array(arr: [4]f64): FullPivLU2 {
        let buf: []f64 = [];
        let idx: usize = 0;
        while (idx < 4) { buf.push(arr[idx]); idx = idx + 1; }
        return FullPivLU2{ inner: FullPivLU.new(DMatrix.from_vec(2, 2, buf)) };
    }

    /// Determinant.
    pub fn determinant(): f64 { return _.inner.determinant(); }
    /// Numerical rank.
    pub fn rank(eps: f64): usize { return _.inner.rank(eps); }
    /// Check invertibility.
    pub fn is_invertible(): bool { return _.inner.is_invertible(); }
    /// Solve `A * X = B`.
    pub fn solve(b: DMatrix): DMatrix? { return _.inner.solve(b); }
    /// Inverse `A^-1`.
    pub fn try_inverse(): DMatrix? { return _.inner.try_inverse(); }
    /// Lower factor `L`.
    pub fn l(): DMatrix { return _.inner.l(); }
    /// Upper factor `U`.
    pub fn u(): DMatrix { return _.inner.u(); }
}


/// Static 3x3 Full-Pivoting LU decomposition (`FullPivLU3`).
@[Clone, Debug, PartialEq]
pub struct FullPivLU3 {
    /// Underlying `FullPivLU` factorization.
    pub inner: FullPivLU;

    /// Compute 3x3 full-pivoting LU from column-major `[9]f64`.
    pub static fn from_col_array(arr: [9]f64): FullPivLU3 {
        let buf: []f64 = [];
        let idx: usize = 0;
        while (idx < 9) { buf.push(arr[idx]); idx = idx + 1; }
        return FullPivLU3{ inner: FullPivLU.new(DMatrix.from_vec(3, 3, buf)) };
    }

    /// Determinant.
    pub fn determinant(): f64 { return _.inner.determinant(); }
    /// Numerical rank.
    pub fn rank(eps: f64): usize { return _.inner.rank(eps); }
    /// Check invertibility.
    pub fn is_invertible(): bool { return _.inner.is_invertible(); }
    /// Solve `A * X = B`.
    pub fn solve(b: DMatrix): DMatrix? { return _.inner.solve(b); }
    /// Inverse `A^-1`.
    pub fn try_inverse(): DMatrix? { return _.inner.try_inverse(); }
    /// Lower factor `L`.
    pub fn l(): DMatrix { return _.inner.l(); }
    /// Upper factor `U`.
    pub fn u(): DMatrix { return _.inner.u(); }
}


/// Static 4x4 Full-Pivoting LU decomposition (`FullPivLU4`).
@[Clone, Debug, PartialEq]
pub struct FullPivLU4 {
    /// Underlying `FullPivLU` factorization.
    pub inner: FullPivLU;

    /// Compute 4x4 full-pivoting LU from column-major `[16]f64`.
    pub static fn from_col_array(arr: [16]f64): FullPivLU4 {
        let buf: []f64 = [];
        let idx: usize = 0;
        while (idx < 16) { buf.push(arr[idx]); idx = idx + 1; }
        return FullPivLU4{ inner: FullPivLU.new(DMatrix.from_vec(4, 4, buf)) };
    }

    /// Determinant.
    pub fn determinant(): f64 { return _.inner.determinant(); }
    /// Numerical rank.
    pub fn rank(eps: f64): usize { return _.inner.rank(eps); }
    /// Check invertibility.
    pub fn is_invertible(): bool { return _.inner.is_invertible(); }
    /// Solve `A * X = B`.
    pub fn solve(b: DMatrix): DMatrix? { return _.inner.solve(b); }
    /// Inverse `A^-1`.
    pub fn try_inverse(): DMatrix? { return _.inner.try_inverse(); }
    /// Lower factor `L`.
    pub fn l(): DMatrix { return _.inner.l(); }
    /// Upper factor `U`.
    pub fn u(): DMatrix { return _.inner.u(); }
}


/// Solve `A^T * x = b` using an existing `LU` factorization of `A` (`P * A = L * U`).
pub fn lu_solve_transpose_vec(lu: LU, b: DVector): DVector? {
    let n = lu.lu.nrows_val;
    if (n != lu.lu.ncols_val) {
        return null;
    }
    let y = b.clone_vec();
    // Solve U^T * y = b (forward substitution)
    let r: usize = 0;
    while (r < n) {
        let acc = y.data[r];
        let k: usize = 0;
        while (k < r) {
            acc = acc - lu.lu.get(k, r) * y.data[k];
            k = k + 1;
        }
        let diag = lu.lu.get(r, r);
        if (na_abs(diag) <= NA_EPSILON) {
            return null;
        }
        y.data[r] = acc / diag;
        r = r + 1;
    }
    // Solve L^T * z = y (back substitution, unit diagonal)
    if (n > 0) {
        let rev: usize = 0;
        while (rev < n) {
            let r2 = n - 1 - rev;
            let acc = y.data[r2];
            let k = r2 + 1;
            while (k < n) {
                acc = acc - lu.lu.get(k, r2) * y.data[k];
                k = k + 1;
            }
            y.data[r2] = acc;
            rev = rev + 1;
        }
    }
    // Apply P^T
    lu.p_seq.inv_permute_vec(&y);
    return y;
}

/// Compute LU pivot growth factor `max(|U_ij|) / max(|A_ij|)`.
pub fn lu_pivot_growth_factor(a: DMatrix, lu: LU): f64 {
    let amax_a = a.amax();
    if (amax_a <= NA_EPSILON) {
        return 1.0;
    }
    let amax_u = lu.u().amax();
    return amax_u / amax_a;
}

/// Construct a permutation vector `perm[0..n]` from a `PermutationSequence`.
pub fn permutation_to_indices(p_seq: PermutationSequence, n: usize): []usize {
    let out: []usize = [];
    let idx: usize = 0;
    while (idx < n) {
        out.push(idx);
        idx = idx + 1;
    }
    let k: usize = 0;
    while (k < p_seq.first.len) {
        let a = p_seq.first[k];
        let b = p_seq.second[k];
        if (a < n && b < n) {
            let tmp = out[a];
            out[a] = out[b];
            out[b] = tmp;
        }
        k = k + 1;
    }
    return out;
}

/// Single-precision partial-pivoting LU decomposition (`LU<f32>`).
@[Clone, Debug, PartialEq]
pub struct LUF32 {
    /// Underlying `LU` factorization.
    pub inner: LU;

    /// Compute `LUF32` from column-major `[]f32` buffer of shape `(nr, nc)`.
    pub static fn from_col_slice(nr: usize, nc: usize, data: []f32): LUF32 {
        let d64: []f64 = [];
        let idx: usize = 0;
        while (idx < data.len) { d64.push(data[idx] as f64); idx = idx + 1; }
        return LUF32{ inner: LU.new(DMatrix.from_column_slice(nr, nc, d64)) };
    }

    /// Determinant as `f32`.
    pub fn determinant(): f32 { return _.inner.determinant() as f32; }

    /// Solve `A * x = b` for `[]f32` RHS vector.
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

    /// Compute inverse `A^-1` as column-major `[]f32`.
    pub fn try_inverse_slice(): ([]f32)? {
        if (inv := _.inner.try_inverse()) {
            let out: []f32 = [];
            let k: usize = 0;
            while (k < inv.data.len) { out.push(inv.data[k] as f32); k = k + 1; }
            return out;
        }
        return null;
    }
}

/// Banded matrix solver for symmetric pentadiagonal systems (`a2, a1, d, c1, c2`).
pub fn pentadiagonal_solve(
    n: usize,
    sub2: DVector,
    sub1: DVector,
    diag: DVector,
    sup1: DVector,
    sup2: DVector,
    rhs: DVector,
): DVector? {
    let m = DMatrix.zeros(n, n);
    let r: usize = 0;
    while (r < n) {
        m.set(r, r, diag.at(r));
        if (r >= 1) { m.set(r, r - 1, sub1.at(r - 1)); }
        if (r >= 2) { m.set(r, r - 2, sub2.at(r - 2)); }
        if (r + 1 < n) { m.set(r, r + 1, sup1.at(r)); }
        if (r + 2 < n) { m.set(r, r + 2, sup2.at(r)); }
        r = r + 1;
    }
    return LU.new(m).solve_vec(rhs);
}

/// Compute 1-norm inverse condition estimate `1 / (||A||_1 * ||A^-1||_1)` via `LU`.
pub fn lu_rcond_1(a: DMatrix, lu: LU): f64 {
    if (inv := lu.try_inverse()) {
        let n1_a = a.amax();
        let n1_inv = inv.amax();
        let denom = n1_a * n1_inv;
        if (denom <= NA_EPSILON) { return 0.0; }
        return 1.0 / denom;
    }
    return 0.0;
}

/// Solve multiple right-hand sides `A * X = B` with `steps` iterative refinement passes.
pub fn lu_solve_refined_mat(a: DMatrix, lu: LU, b: DMatrix, steps: usize): DMatrix? {
    if (x0 := lu.solve(b)) {
        let x = x0;
        let s: usize = 0;
        while (s < steps) {
            let r = b.sub(a.mul(x));
            if (r.norm() <= 1.0e-14 * (b.norm() + 1.0)) { break; }
            if (dx := lu.solve(r)) {
                x = x.add(dx);
            } else {
                break;
            }
            s = s + 1;
        }
        return x;
    }
    return null;
}

/// Check whether `LU` factor has any zero pivot below `eps`.
pub fn lu_is_singular(lu: LU, eps: f64): bool {
    let lim = if (lu.lu.nrows_val < lu.lu.ncols_val) { lu.lu.nrows_val } else { lu.lu.ncols_val };
    let k: usize = 0;
    while (k < lim) {
        if (na_abs(lu.lu.get(k, k)) <= eps) { return true; }
        k = k + 1;
    }
    return false;
}

/// Batch linear solver descriptor for `LU` factorizations.
@[Clone, Debug, PartialEq]
pub struct LUBatchSolver {
    /// Stored matrix factorizations.
    pub factors: []LU;

    /// Construct an empty `LUBatchSolver`.
    pub static fn new(): LUBatchSolver {
        return LUBatchSolver{ factors: [] };
    }

    /// Factorize `mat` and append it to the batch.
    pub fn push_matrix(*_, mat: DMatrix) {
        _.factors.push(LU.new(mat));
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


/// Batch linear solver descriptor for `FullPivLU` factorizations.
@[Clone, Debug, PartialEq]
pub struct FullPivLUBatchSolver {
    /// Stored matrix factorizations.
    pub factors: []FullPivLU;

    /// Construct an empty `FullPivLUBatchSolver`.
    pub static fn new(): FullPivLUBatchSolver {
        return FullPivLUBatchSolver{ factors: [] };
    }

    /// Factorize `mat` and append it to the batch.
    pub fn push_matrix(*_, mat: DMatrix) {
        _.factors.push(FullPivLU.new(mat));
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
