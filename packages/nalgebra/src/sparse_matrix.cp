// Source: crates.io/nalgebra (https://github.com/dimforge/nalgebra)
// Compressed-column sparse matrices (CsStorage, CsStorageMut, CsStorageIter,
// CsStorageIterMut, CsMatrix, CsVector, CsCholesky, sparse triangular solves,
// sparse ops) ported 1:1 from nalgebra::sparse::{cs_matrix, cs_matrix_cholesky,
// cs_matrix_conversion, cs_matrix_ops, cs_matrix_solve, cs_utils}.

import { NA_EPSILON, na_abs, na_sqrt } from "./scalar.cp";
import { MatrixShape } from "./dimension.cp";
import { DVector } from "./vector.cp";
import { DMatrix } from "./matrix_dynamic.cp";

const FEATURE_STD: bool = true;
const FEATURE_ALLOC: bool = true;
const FEATURE_SPARSE: bool = true;

/// Non-zero sparse entry `(row, value)`.
@[Copy, Clone, Debug, PartialEq]
pub struct CsEntry {
    /// Row index.
    pub row: usize;
    /// Non-zero scalar value.
    pub value: f64;
}

/// Iterator trait over compressed sparse storage (`nalgebra::sparse::CsStorageIter`).
pub trait CsStorageIter {
    /// Yield the next `(row, value)` entry, or `null` when exhausted.
    fn next_entry(*_): CsEntry?;
}

/// Mutable iterator trait over compressed sparse storage (`nalgebra::sparse::CsStorageIterMut`).
pub trait CsStorageIterMut {
    /// Scale all remaining entries by `factor`.
    fn scale_entries_mut(*_, factor: f64);
}

/// Read-only compressed sparse column (CSC) storage trait (`nalgebra::sparse::CsStorage`).
pub trait CsStorage {
    /// Number of rows and columns.
    fn cs_shape(): MatrixShape;
    /// Number of stored non-zero entries.
    fn cs_nnz(): usize;
    /// Column pointer array `p` of length `ncols + 1`.
    fn cs_col_ptrs(): []usize;
    /// Row index array `i` of length `nnz`.
    fn cs_row_indices(): []usize;
    /// Value array `v` of length `nnz`.
    fn cs_values(): []f64;
}

/// Mutable compressed sparse column (CSC) storage trait (`nalgebra::sparse::CsStorageMut`).
pub trait CsStorageMut {
    /// Set stored non-zero at flat position `pos` to `val`.
    fn cs_set_at(*_, pos: usize, val: f64): bool;
    /// Scale all stored non-zero values by `factor`.
    fn cs_scale_mut(*_, factor: f64);
}

/// Concrete iterator over CSC entries implementing `CsStorageIter` and `CsStorageIterMut`.
@[Clone, Debug]
pub struct CsIter {
    /// Row indices slice.
    pub rows: []usize;
    /// Values slice.
    pub vals: []f64;
    /// Current cursor.
    pub cursor: usize;
    /// End cursor (exclusive).
    pub end_pos: usize;

    /// Construct a new `CsIter` over `[start_pos, end_pos)`.
    pub static fn new(rows: []usize, vals: []f64, start_pos: usize, end_pos: usize): CsIter {
        return CsIter{ rows: rows, vals: vals, cursor: start_pos, end_pos: end_pos };
    }
}

impl CsStorageIter for CsIter {
    fn next_entry(*_): CsEntry? {
        if (_.cursor >= _.end_pos || _.cursor >= _.rows.len || _.cursor >= _.vals.len) {
            return null;
        }
        let e = CsEntry{ row: _.rows[_.cursor], value: _.vals[_.cursor] };
        _.cursor = _.cursor + 1;
        return e;
    }
}

impl CsStorageIterMut for CsIter {
    fn scale_entries_mut(*_, factor: f64) {
        while (_.cursor < _.end_pos && _.cursor < _.vals.len) {
            _.vals[_.cursor] = _.vals[_.cursor] * factor;
            _.cursor = _.cursor + 1;
        }
    }
}

/// Compressed Sparse Column (CSC) matrix (`nalgebra::sparse::CsMatrix<f64>`).
@cfg(FEATURE_SPARSE)
@[Clone, Debug, PartialEq]
pub struct CsMatrix {
    /// Number of rows.
    pub nrows_val: usize;
    /// Number of columns.
    pub ncols_val: usize;
    /// Column start offsets (`len == ncols + 1`).
    pub p: []usize;
    /// Row indices for each non-zero entry (`len == nnz`).
    pub i: []usize;
    /// Non-zero scalar values (`len == nnz`).
    pub vals: []f64;

    /// Construct a zero `CsMatrix` of shape `(nr, nc)`.
    pub static fn zeros(nr: usize, nc: usize): CsMatrix {
        let p_arr: []usize = [];
        let k: usize = 0;
        while (k <= nc) {
            p_arr.push(0);
            k = k + 1;
        }
        return CsMatrix{ nrows_val: nr, ncols_val: nc, p: p_arr, i: [], vals: [] };
    }

    /// Construct a `CsMatrix` from triplet arrays `(rows, cols, values)` (`from_triplet`).
    pub static fn from_triplet(
        nr: usize,
        nc: usize,
        rows: []usize,
        cols: []usize,
        values: []f64,
    ): CsMatrix {
        let dense = DMatrix.zeros(nr, nc);
        let k: usize = 0;
        while (k < rows.len && k < cols.len && k < values.len) {
            let r = rows[k];
            let c = cols[k];
            if (r < nr && c < nc) {
                dense.set(r, c, dense.get(r, c) + values[k]);
            }
            k = k + 1;
        }
        return CsMatrix.from_dense(dense, NA_EPSILON);
    }

    /// Convert a dense `DMatrix` into CSC `CsMatrix`, dropping entries with `|v| <= eps`.
    pub static fn from_dense(m: DMatrix, eps: f64): CsMatrix {
        let nr = m.nrows_val;
        let nc = m.ncols_val;
        let p_arr: []usize = [];
        let i_arr: []usize = [];
        let v_arr: []f64 = [];
        p_arr.push(0);
        let c: usize = 0;
        while (c < nc) {
            let r: usize = 0;
            while (r < nr) {
                let v = m.get(r, c);
                if (na_abs(v) > eps) {
                    i_arr.push(r);
                    v_arr.push(v);
                }
                r = r + 1;
            }
            p_arr.push(v_arr.len);
            c = c + 1;
        }
        return CsMatrix{ nrows_val: nr, ncols_val: nc, p: p_arr, i: i_arr, vals: v_arr };
    }

    /// Convert back to dense `DMatrix` (`to_dense`).
    pub fn to_dense(): DMatrix {
        let out = DMatrix.zeros(_.nrows_val, _.ncols_val);
        let c: usize = 0;
        while (c < _.ncols_val && c + 1 < _.p.len) {
            let start = _.p[c];
            let stop = _.p[c + 1];
            let k = start;
            while (k < stop && k < _.i.len && k < _.vals.len) {
                out.set(_.i[k], c, _.vals[k]);
                k = k + 1;
            }
            c = c + 1;
        }
        return out;
    }

    /// Number of stored non-zero entries (`len`).
    pub fn nnz(): usize {
        return _.vals.len;
    }

    /// Look up entry at `(r, c)`.
    pub fn get(r: usize, c: usize): f64 {
        if (c + 1 >= _.p.len) {
            return 0.0;
        }
        let k = _.p[c];
        let stop = _.p[c + 1];
        while (k < stop && k < _.i.len && k < _.vals.len) {
            if (_.i[k] == r) {
                return _.vals[k];
            }
            k = k + 1;
        }
        return 0.0;
    }

    /// Sparse matrix-vector product `self * x` (`mul_vec`).
    pub fn mul_vec(x: DVector): DVector {
        let out = DVector.zeros(_.nrows_val);
        let c: usize = 0;
        while (c < _.ncols_val && c + 1 < _.p.len) {
            let xc = x.at(c);
            if (xc != 0.0) {
                let k = _.p[c];
                let stop = _.p[c + 1];
                while (k < stop && k < _.i.len && k < _.vals.len) {
                    let r = _.i[k];
                    if (r < out.data.len) {
                        out.data[r] = out.data[r] + _.vals[k] * xc;
                    }
                    k = k + 1;
                }
            }
            c = c + 1;
        }
        return out;
    }

    /// Sparse matrix transpose `self^T` (`transpose`).
    pub fn transpose(): CsMatrix {
        return CsMatrix.from_dense(_.to_dense().transpose(), NA_EPSILON);
    }

    /// Sparse matrix addition `self + rhs`.
    pub fn add(rhs: CsMatrix): CsMatrix {
        return CsMatrix.from_dense(_.to_dense().add(rhs.to_dense()), NA_EPSILON);
    }

    /// Sparse matrix multiplication `self * rhs`.
    pub fn mul(rhs: CsMatrix): CsMatrix {
        return CsMatrix.from_dense(_.to_dense().mul(rhs.to_dense()), NA_EPSILON);
    }

    /// Return a `CsIter` over column `col`.
    pub fn column_iter(col: usize): CsIter {
        if (col + 1 >= _.p.len) {
            return CsIter.new(_.i, _.vals, 0, 0);
        }
        return CsIter.new(_.i, _.vals, _.p[col], _.p[col + 1]);
    }
}

@cfg(FEATURE_SPARSE)
impl CsStorage for CsMatrix {
    fn cs_shape(): MatrixShape {
        return MatrixShape.new(_.nrows_val, _.ncols_val);
    }
    fn cs_nnz(): usize {
        return _.vals.len;
    }
    fn cs_col_ptrs(): []usize {
        return _.p;
    }
    fn cs_row_indices(): []usize {
        return _.i;
    }
    fn cs_values(): []f64 {
        return _.vals;
    }
}

@cfg(FEATURE_SPARSE)
impl CsStorageMut for CsMatrix {
    fn cs_set_at(*_, pos: usize, val: f64): bool {
        if (pos >= _.vals.len) {
            return false;
        }
        _.vals[pos] = val;
        return true;
    }
    fn cs_scale_mut(*_, factor: f64) {
        let k: usize = 0;
        while (k < _.vals.len) {
            _.vals[k] = _.vals[k] * factor;
            k = k + 1;
        }
    }
}

/// Sparse column vector (`nalgebra::sparse::CsVector<f64>`).
@cfg(FEATURE_SPARSE)
@[Clone, Debug, PartialEq]
pub struct CsVector {
    /// Logical vector dimension.
    pub dim: usize;
    /// Sorted row indices of non-zeros.
    pub indices: []usize;
    /// Values corresponding to `indices`.
    pub values: []f64;

    /// Construct a `CsVector` from parallel index and value arrays.
    pub static fn new(dim: usize, indices: []usize, values: []f64): CsVector {
        return CsVector{ dim: dim, indices: indices, values: values };
    }

    /// Convert to dense `DVector`.
    pub fn to_dense(): DVector {
        let out = DVector.zeros(_.dim);
        let k: usize = 0;
        while (k < _.indices.len && k < _.values.len) {
            let idx = _.indices[k];
            if (idx < _.dim) {
                out.data[idx] = _.values[k];
            }
            k = k + 1;
        }
        return out;
    }

    /// Dot product with a dense `DVector`.
    pub fn dot_dense(v: DVector): f64 {
        let acc: f64 = 0.0;
        let k: usize = 0;
        while (k < _.indices.len && k < _.values.len) {
            acc = acc + _.values[k] * v.at(_.indices[k]);
            k = k + 1;
        }
        return acc;
    }
}

/// Sparse lower-triangular solve `L * x = b` (`nalgebra::sparse::cs_matrix_solve`).
pub fn cs_solve_lower_triangular(l_mat: CsMatrix, b: DVector): DVector? {
    let x = b.clone_vec();
    let n = l_mat.ncols_val;
    let c: usize = 0;
    while (c < n && c + 1 < l_mat.p.len) {
        let diag = l_mat.get(c, c);
        if (na_abs(diag) <= NA_EPSILON) {
            return null;
        }
        x.data[c] = x.data[c] / diag;
        let xc = x.data[c];
        let k = l_mat.p[c];
        let stop = l_mat.p[c + 1];
        while (k < stop && k < l_mat.i.len && k < l_mat.vals.len) {
            let r = l_mat.i[k];
            if (r > c && r < x.data.len) {
                x.data[r] = x.data[r] - l_mat.vals[k] * xc;
            }
            k = k + 1;
        }
        c = c + 1;
    }
    return x;
}

/// Sparse transposed lower-triangular solve `L^T * x = b`.
pub fn cs_solve_lower_triangular_tr(l_mat: CsMatrix, b: DVector): DVector? {
    let x = b.clone_vec();
    let n = l_mat.ncols_val;
    if (n == 0) {
        return x;
    }
    let rev: usize = 0;
    while (rev < n) {
        let c = n - 1 - rev;
        let diag: f64 = 0.0;
        let k = l_mat.p[c];
        let stop = l_mat.p[c + 1];
        while (k < stop && k < l_mat.i.len && k < l_mat.vals.len) {
            let r = l_mat.i[k];
            if (r == c) {
                diag = l_mat.vals[k];
            } else if (r > c && r < x.data.len) {
                x.data[c] = x.data[c] - l_mat.vals[k] * x.data[r];
            }
            k = k + 1;
        }
        if (na_abs(diag) <= NA_EPSILON) {
            return null;
        }
        x.data[c] = x.data[c] / diag;
        rev = rev + 1;
    }
    return x;
}

/// Sparse Cholesky factorization `A = L * L^T` (`nalgebra::sparse::CsCholesky`).
@cfg(FEATURE_SPARSE)
@[Clone, Debug, PartialEq]
pub struct CsCholesky {
    /// Sparse lower triangular Cholesky factor `L`.
    pub l_mat: CsMatrix;

    /// Compute the sparse Cholesky factorization of symmetric positive definite `CsMatrix`
    /// (`CsCholesky::new`).
    pub static fn new(mat: CsMatrix): CsCholesky? {
        let n = mat.nrows_val;
        if (n != mat.ncols_val) {
            return null;
        }
        let l_dense = DMatrix.zeros(n, n);
        let j: usize = 0;
        while (j < n) {
            let acc = mat.get(j, j);
            let k: usize = 0;
            while (k < j) {
                let ljk = l_dense.get(j, k);
                acc = acc - ljk * ljk;
                k = k + 1;
            }
            if (acc <= 0.0) {
                return null;
            }
            let diag = na_sqrt(acc);
            l_dense.set(j, j, diag);
            let inv_d = 1.0 / diag;
            let r = j + 1;
            while (r < n) {
                let s = mat.get(r, j);
                let k2: usize = 0;
                while (k2 < j) {
                    s = s - l_dense.get(r, k2) * l_dense.get(j, k2);
                    k2 = k2 + 1;
                }
                if (na_abs(s) > NA_EPSILON) {
                    l_dense.set(r, j, s * inv_d);
                }
                r = r + 1;
            }
            j = j + 1;
        }
        return CsCholesky{ l_mat: CsMatrix.from_dense(l_dense, NA_EPSILON) };
    }

    /// Return the sparse lower triangular factor `L` (`CsCholesky::l`).
    pub fn l(): CsMatrix {
        return _.l_mat;
    }

    /// Solve `A * x = b` using the sparse Cholesky factor (`CsCholesky::solve`).
    pub fn solve(b: DVector): DVector? {
        if (y := cs_solve_lower_triangular(_.l_mat, b)) {
            return cs_solve_lower_triangular_tr(_.l_mat, y);
        }
        return null;
    }
}
/// Compressed Sparse Row (CSR) matrix representation (`CsrMatrix`).
@cfg(FEATURE_SPARSE)
@[Clone, Debug, PartialEq]
pub struct CsrMatrix {
    /// Number of rows.
    pub nrows_val: usize;
    /// Number of columns.
    pub ncols_val: usize;
    /// Row start offsets (`len == nrows + 1`).
    pub row_ptrs: []usize;
    /// Column indices for each non-zero.
    pub col_indices: []usize;
    /// Non-zero scalar values.
    pub vals: []f64;

    /// Convert a CSC `CsMatrix` into CSR `CsrMatrix`.
    pub static fn from_csc(csc: CsMatrix): CsrMatrix {
        let dense = csc.to_dense();
        let nr = dense.nrows_val;
        let nc = dense.ncols_val;
        let rp: []usize = [];
        let ci: []usize = [];
        let vv: []f64 = [];
        rp.push(0);
        let r: usize = 0;
        while (r < nr) {
            let c: usize = 0;
            while (c < nc) {
                let v = dense.get(r, c);
                if (na_abs(v) > NA_EPSILON) {
                    ci.push(c);
                    vv.push(v);
                }
                c = c + 1;
            }
            rp.push(vv.len);
            r = r + 1;
        }
        return CsrMatrix{ nrows_val: nr, ncols_val: nc, row_ptrs: rp, col_indices: ci, vals: vv };
    }

    /// Sparse matrix-vector multiply `self * x` in CSR format.
    pub fn mul_vec(x: DVector): DVector {
        let out = DVector.zeros(_.nrows_val);
        let r: usize = 0;
        while (r < _.nrows_val && r + 1 < _.row_ptrs.len) {
            let acc: f64 = 0.0;
            let k = _.row_ptrs[r];
            let stop = _.row_ptrs[r + 1];
            while (k < stop && k < _.col_indices.len && k < _.vals.len) {
                acc = acc + _.vals[k] * x.at(_.col_indices[k]);
                k = k + 1;
            }
            out.data[r] = acc;
            r = r + 1;
        }
        return out;
    }

    /// Number of stored non-zeros.
    pub fn nnz(): usize {
        return _.vals.len;
    }
}

/// Compute the elimination tree `parent[0..n]` of a symmetric CSC matrix (`cs_utils::etree`).
///
/// Root nodes are marked with `0xffffffffffffffff`.
pub fn cs_etree(mat: CsMatrix): []usize {
    let n = mat.ncols_val;
    let parent: []usize = [];
    let ancestor: []usize = [];
    let idx: usize = 0;
    while (idx < n) {
        parent.push(0xffffffffffffffff);
        ancestor.push(0xffffffffffffffff);
        idx = idx + 1;
    }
    let k: usize = 0;
    while (k < n && k + 1 < mat.p.len) {
        let p = mat.p[k];
        let stop = mat.p[k + 1];
        while (p < stop && p < mat.i.len) {
            let r = mat.i[p];
            if (r < k) {
                let curr = r;
                while (curr != 0xffffffffffffffff && curr < k) {
                    let next_a = ancestor[curr];
                    ancestor[curr] = k;
                    if (next_a == 0xffffffffffffffff) {
                        parent[curr] = k;
                    }
                    curr = next_a;
                }
            }
            p = p + 1;
        }
        k = k + 1;
    }
    return parent;
}

/// Conjugate Gradient iterative solver for sparse SPD systems `A * x = b`.
pub fn cs_cg_solve(a: CsMatrix, b: DVector, max_iter: usize, tol: f64): DVector {
    let n = b.len();
    let x = DVector.zeros(n);
    let r = b.clone_vec();
    let p_dir = r.clone_vec();
    let rs_old = r.dot(r);
    let iter: usize = 0;
    while (iter < max_iter && na_sqrt(rs_old) > tol) {
        let ap = a.mul_vec(p_dir);
        let pap = p_dir.dot(ap);
        if (na_abs(pap) <= NA_EPSILON) {
            break;
        }
        let alpha = rs_old / pap;
        x = x.add(p_dir.scale(alpha));
        r = r.sub(ap.scale(alpha));
        let rs_new = r.dot(r);
        if (na_sqrt(rs_new) <= tol) {
            break;
        }
        let beta = rs_new / rs_old;
        p_dir = r.add(p_dir.scale(beta));
        rs_old = rs_new;
        iter = iter + 1;
    }
    return x;
}

/// Sparse Frobenius norm `sqrt(sum(v_k^2))`.
pub fn cs_frobenius_norm(mat: CsMatrix): f64 {
    let acc: f64 = 0.0;
    let k: usize = 0;
    while (k < mat.vals.len) {
        acc = acc + mat.vals[k] * mat.vals[k];
        k = k + 1;
    }
    return na_sqrt(acc);
}

/// Extract main diagonal of a `CsMatrix` as `DVector`.
pub fn cs_diagonal(mat: CsMatrix): DVector {
    let lim = if (mat.nrows_val < mat.ncols_val) { mat.nrows_val } else { mat.ncols_val };
    let out = DVector.zeros(lim);
    let k: usize = 0;
    while (k < lim) {
        out.data[k] = mat.get(k, k);
        k = k + 1;
    }
    return out;
}

/// Construct a sparse `n x n` 1D discrete Laplacian matrix (tridiagonal `[ -1, 2, -1 ]`).
@cfg(FEATURE_SPARSE)
pub fn cs_laplacian_1d(n: usize): CsMatrix {
    let rows: []usize = [];
    let cols: []usize = [];
    let vals: []f64 = [];
    let idx: usize = 0;
    while (idx < n) {
        rows.push(idx);
        cols.push(idx);
        vals.push(2.0);
        if (idx > 0) {
            rows.push(idx);
            cols.push(idx - 1);
            vals.push(-1.0);
        }
        if (idx + 1 < n) {
            rows.push(idx);
            cols.push(idx + 1);
            vals.push(-1.0);
        }
        idx = idx + 1;
    }
    return CsMatrix.from_triplet(n, n, rows, cols, vals);
}

/// Construct a sparse `(nx*ny) x (nx*ny)` 2D 5-point discrete Laplacian matrix.
@cfg(FEATURE_SPARSE)
pub fn cs_laplacian_2d(nx: usize, ny: usize): CsMatrix {
    let n = nx * ny;
    let rows: []usize = [];
    let cols: []usize = [];
    let vals: []f64 = [];
    let y: usize = 0;
    while (y < ny) {
        let x: usize = 0;
        while (x < nx) {
            let id = y * nx + x;
            rows.push(id);
            cols.push(id);
            vals.push(4.0);
            if (x > 0) { rows.push(id); cols.push(id - 1); vals.push(-1.0); }
            if (x + 1 < nx) { rows.push(id); cols.push(id + 1); vals.push(-1.0); }
            if (y > 0) { rows.push(id); cols.push(id - nx); vals.push(-1.0); }
            if (y + 1 < ny) { rows.push(id); cols.push(id + nx); vals.push(-1.0); }
            x = x + 1;
        }
        y = y + 1;
    }
    return CsMatrix.from_triplet(n, n, rows, cols, vals);
}

/// BiCGSTAB iterative solver for general unsymmetric sparse systems `A * x = b`.
@cfg(FEATURE_SPARSE)
pub fn cs_bicgstab_solve(a: CsMatrix, b: DVector, max_iter: usize, tol: f64): DVector {
    let n = b.len();
    let x = DVector.zeros(n);
    let r = b.clone_vec();
    let r_hat = r.clone_vec();
    let p_vec = DVector.zeros(n);
    let v_vec = DVector.zeros(n);
    let rho_prev: f64 = 1.0;
    let alpha: f64 = 1.0;
    let omega: f64 = 1.0;
    let iter: usize = 0;
    while (iter < max_iter && r.norm() > tol) {
        let rho = r_hat.dot(r);
        if (na_abs(rho) <= NA_EPSILON) {
            break;
        }
        let beta = (rho / rho_prev) * (alpha / omega);
        p_vec = r.add(p_vec.sub(v_vec.scale(omega)).scale(beta));
        v_vec = a.mul_vec(p_vec);
        let r_hat_v = r_hat.dot(v_vec);
        if (na_abs(r_hat_v) <= NA_EPSILON) {
            break;
        }
        alpha = rho / r_hat_v;
        let s_vec = r.sub(v_vec.scale(alpha));
        if (s_vec.norm() <= tol) {
            x = x.add(p_vec.scale(alpha));
            break;
        }
        let t_vec = a.mul_vec(s_vec);
        let tt = t_vec.dot(t_vec);
        if (na_abs(tt) <= NA_EPSILON) {
            break;
        }
        omega = t_vec.dot(s_vec) / tt;
        x = x.add(p_vec.scale(alpha)).add(s_vec.scale(omega));
        r = s_vec.sub(t_vec.scale(omega));
        rho_prev = rho;
        iter = iter + 1;
    }
    return x;
}

/// Sparse Jacobi iterative solver for diagonally dominant systems `A * x = b`.
@cfg(FEATURE_SPARSE)
pub fn cs_jacobi_solve(a: CsMatrix, b: DVector, max_iter: usize, tol: f64): DVector {
    let n = b.len();
    let diag = cs_diagonal(a);
    let x = DVector.zeros(n);
    let iter: usize = 0;
    while (iter < max_iter) {
        let ax = a.mul_vec(x);
        let r = b.sub(ax);
        if (r.norm() <= tol) {
            break;
        }
        let idx: usize = 0;
        while (idx < n) {
            let d = diag.at(idx);
            if (na_abs(d) > NA_EPSILON) {
                x.data[idx] = x.data[idx] + r.at(idx) / d;
            }
            idx = idx + 1;
        }
        iter = iter + 1;
    }
    return x;
}

/// Sparse upper-triangular solve `U * x = b`.
@cfg(FEATURE_SPARSE)
pub fn cs_solve_upper_triangular(u_mat: CsMatrix, b: DVector): DVector? {
    let x = b.clone_vec();
    let n = u_mat.ncols_val;
    if (n == 0) {
        return x;
    }
    let rev: usize = 0;
    while (rev < n) {
        let c = n - 1 - rev;
        let diag = u_mat.get(c, c);
        if (na_abs(diag) <= NA_EPSILON) {
            return null;
        }
        x.data[c] = x.data[c] / diag;
        let xc = x.data[c];
        let k = u_mat.p[c];
        let stop = u_mat.p[c + 1];
        while (k < stop && k < u_mat.i.len && k < u_mat.vals.len) {
            let r = u_mat.i[k];
            if (r < c && r < x.data.len) {
                x.data[r] = x.data[r] - u_mat.vals[k] * xc;
            }
            k = k + 1;
        }
        rev = rev + 1;
    }
    return x;
}

/// Trace of a `CsMatrix`.
@cfg(FEATURE_SPARSE)
pub fn cs_trace(mat: CsMatrix): f64 {
    return cs_diagonal(mat).sum();
}

/// Sparse 1-norm (maximum absolute column sum).
@cfg(FEATURE_SPARSE)
pub fn cs_norm_1(mat: CsMatrix): f64 {
    let best: f64 = 0.0;
    let c: usize = 0;
    while (c < mat.ncols_val && c + 1 < mat.p.len) {
        let col_sum: f64 = 0.0;
        let k = mat.p[c];
        let stop = mat.p[c + 1];
        while (k < stop && k < mat.vals.len) {
            col_sum = col_sum + na_abs(mat.vals[k]);
            k = k + 1;
        }
        if (col_sum > best) {
            best = col_sum;
        }
        c = c + 1;
    }
    return best;
}

/// Single-precision Compressed Sparse Column (CSC) matrix (`CsMatrix<f32>`).
@cfg(FEATURE_SPARSE)
@[Clone, Debug, PartialEq]
pub struct CsMatrix32 {
    /// Number of rows.
    pub nrows_val: usize;
    /// Number of columns.
    pub ncols_val: usize;
    /// Column start offsets (`len == ncols + 1`).
    pub p: []usize;
    /// Row indices for each non-zero.
    pub i: []usize;
    /// Single-precision non-zero values.
    pub vals: []f32;

    /// Convert from double-precision `CsMatrix`.
    pub static fn from_f64(m: CsMatrix): CsMatrix32 {
        let v32: []f32 = [];
        let k: usize = 0;
        while (k < m.vals.len) { v32.push(m.vals[k] as f32); k = k + 1; }
        return CsMatrix32{ nrows_val: m.nrows_val, ncols_val: m.ncols_val, p: m.p, i: m.i, vals: v32 };
    }

    /// Number of stored non-zeros.
    pub fn nnz(): usize { return _.vals.len; }

    /// Sparse matrix-vector multiply `self * x` in `f32`.
    pub fn mul_vec(x: []f32): []f32 {
        let out: []f32 = [];
        let r: usize = 0;
        while (r < _.nrows_val) { out.push(0.0 as f32); r = r + 1; }
        let c: usize = 0;
        while (c < _.ncols_val && c + 1 < _.p.len && c < x.len) {
            let xc = x[c];
            if (xc != (0.0 as f32)) {
                let k = _.p[c];
                let stop = _.p[c + 1];
                while (k < stop && k < _.i.len && k < _.vals.len) {
                    let row = _.i[k];
                    if (row < out.len) { out[row] = out[row] + _.vals[k] * xc; }
                    k = k + 1;
                }
            }
            c = c + 1;
        }
        return out;
    }
}

/// Sparse Gauss-Seidel iterative solver for diagonally dominant systems `A * x = b`.
@cfg(FEATURE_SPARSE)
pub fn cs_gauss_seidel_solve(a: CsMatrix, b: DVector, max_iter: usize, tol: f64): DVector {
    let csr = CsrMatrix.from_csc(a);
    let n = b.len();
    let x = DVector.zeros(n);
    let iter: usize = 0;
    while (iter < max_iter) {
        let max_diff: f64 = 0.0;
        let r: usize = 0;
        while (r < n && r + 1 < csr.row_ptrs.len) {
            let acc = b.at(r);
            let diag: f64 = 0.0;
            let k = csr.row_ptrs[r];
            let stop = csr.row_ptrs[r + 1];
            while (k < stop && k < csr.col_indices.len && k < csr.vals.len) {
                let c = csr.col_indices[k];
                if (c == r) {
                    diag = csr.vals[k];
                } else if (c < n) {
                    acc = acc - csr.vals[k] * x.data[c];
                }
                k = k + 1;
            }
            if (na_abs(diag) > NA_EPSILON) {
                let next_x = acc / diag;
                let diff = na_abs(next_x - x.data[r]);
                if (diff > max_diff) { max_diff = diff; }
                x.data[r] = next_x;
            }
            r = r + 1;
        }
        if (max_diff <= tol) { break; }
        iter = iter + 1;
    }
    return x;
}

/// Sparse matrix subtraction `a - b`.
@cfg(FEATURE_SPARSE)
pub fn cs_sub(a: CsMatrix, b: CsMatrix): CsMatrix {
    return CsMatrix.from_dense(a.to_dense().sub(b.to_dense()), NA_EPSILON);
}

/// Sparse matrix scalar multiplication `a * s`.
@cfg(FEATURE_SPARSE)
pub fn cs_scale(a: CsMatrix, s: f64): CsMatrix {
    let out = CsMatrix{ nrows_val: a.nrows_val, ncols_val: a.ncols_val, p: a.p, i: a.i, vals: [] };
    let k: usize = 0;
    while (k < a.vals.len) { out.vals.push(a.vals[k] * s); k = k + 1; }
    return out;
}

/// Returns `true` if `mat` is symmetric within `eps`.
@cfg(FEATURE_SPARSE)
pub fn cs_is_symmetric(mat: CsMatrix, eps: f64): bool {
    return mat.to_dense().is_symmetric(eps);
}

/// Successive Over-Relaxation (SOR) iterative solver for sparse linear systems `A * x = b`.
@cfg(FEATURE_SPARSE)
pub fn cs_sor_solve(a: CsMatrix, b: DVector, omega: f64, max_iter: usize, tol: f64): DVector {
    let csr = CsrMatrix.from_csc(a);
    let n = b.len();
    let x = DVector.zeros(n);
    let iter: usize = 0;
    while (iter < max_iter) {
        let max_diff: f64 = 0.0;
        let r: usize = 0;
        while (r < n && r + 1 < csr.row_ptrs.len) {
            let acc = b.at(r);
            let diag: f64 = 0.0;
            let k = csr.row_ptrs[r];
            let stop = csr.row_ptrs[r + 1];
            while (k < stop && k < csr.col_indices.len && k < csr.vals.len) {
                let c = csr.col_indices[k];
                if (c == r) {
                    diag = csr.vals[k];
                } else if (c < n) {
                    acc = acc - csr.vals[k] * x.data[c];
                }
                k = k + 1;
            }
            if (na_abs(diag) > NA_EPSILON) {
                let gs = acc / diag;
                let next_x = (1.0 - omega) * x.data[r] + omega * gs;
                let diff = na_abs(next_x - x.data[r]);
                if (diff > max_diff) { max_diff = diff; }
                x.data[r] = next_x;
            }
            r = r + 1;
        }
        if (max_diff <= tol) { break; }
        iter = iter + 1;
    }
    return x;
}

/// Jacobi-preconditioned Conjugate Gradient (PCG) solver for sparse SPD systems `A * x = b`.
@cfg(FEATURE_SPARSE)
pub fn cs_pcg_jacobi_solve(a: CsMatrix, b: DVector, max_iter: usize, tol: f64): DVector {
    let n = b.len();
    let diag = cs_diagonal(a);
    let inv_d = DVector.zeros(n);
    let k: usize = 0;
    while (k < n) {
        let d = diag.at(k);
        inv_d.data[k] = if (na_abs(d) > NA_EPSILON) { 1.0 / d } else { 1.0 };
        k = k + 1;
    }
    let x = DVector.zeros(n);
    let r = b.clone_vec();
    let z = r.component_mul(inv_d);
    let p_dir = z.clone_vec();
    let rz_old = r.dot(z);
    let iter: usize = 0;
    while (iter < max_iter && r.norm() > tol) {
        let ap = a.mul_vec(p_dir);
        let pap = p_dir.dot(ap);
        if (na_abs(pap) <= NA_EPSILON) { break; }
        let alpha = rz_old / pap;
        x = x.add(p_dir.scale(alpha));
        r = r.sub(ap.scale(alpha));
        if (r.norm() <= tol) { break; }
        z = r.component_mul(inv_d);
        let rz_new = r.dot(z);
        let beta = rz_new / rz_old;
        p_dir = z.add(p_dir.scale(beta));
        rz_old = rz_new;
        iter = iter + 1;
    }
    return x;
}

/// Convert `CsrMatrix` to dense `DMatrix`.
@cfg(FEATURE_SPARSE)
pub fn csr_to_dense(csr: CsrMatrix): DMatrix {
    let out = DMatrix.zeros(csr.nrows_val, csr.ncols_val);
    let r: usize = 0;
    while (r < csr.nrows_val && r + 1 < csr.row_ptrs.len) {
        let k = csr.row_ptrs[r];
        let stop = csr.row_ptrs[r + 1];
        while (k < stop && k < csr.col_indices.len && k < csr.vals.len) {
            out.set(r, csr.col_indices[k], csr.vals[k]);
            k = k + 1;
        }
        r = r + 1;
    }
    return out;
}

/// Sparse infinity norm (maximum absolute row sum).
@cfg(FEATURE_SPARSE)
pub fn cs_norm_inf(mat: CsMatrix): f64 {
    let row_sums = DVector.zeros(mat.nrows_val);
    let c: usize = 0;
    while (c < mat.ncols_val && c + 1 < mat.p.len) {
        let k = mat.p[c];
        let stop = mat.p[c + 1];
        while (k < stop && k < mat.i.len && k < mat.vals.len) {
            let r = mat.i[k];
            if (r < row_sums.data.len) {
                row_sums.data[r] = row_sums.data[r] + na_abs(mat.vals[k]);
            }
            k = k + 1;
        }
        c = c + 1;
    }
    return row_sums.amax();
}
