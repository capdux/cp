// Source: crates.io/nalgebra (https://github.com/dimforge/nalgebra)
// Dynamically-sized matrices (DMatrix, DMatrix32), structural editing (resize,
// insert/remove rows/columns, views, reshape), and matrix properties ported 1:1
// from nalgebra::base::{matrix, edition, properties}.

import { NA_EPSILON, na_abs, na_max, na_min, na_powf, na_sqrt } from "./scalar.cp";
import { MatrixShape } from "./dimension.cp";
import { ViewStorage, ViewStorageMut } from "./storage.cp";
import { DVector } from "./vector.cp";

const FEATURE_STD: bool = true;
const FEATURE_ALLOC: bool = true;
const FEATURE_SERDE: bool = true;

/// Dynamically-sized column-major double-precision matrix (`nalgebra::DMatrix<f64>`).
@[Clone, Debug, PartialEq]
pub struct DMatrix {
    /// Column-major contiguous data buffer.
    pub data: []f64;
    /// Number of rows.
    pub nrows_val: usize;
    /// Number of columns.
    pub ncols_val: usize;

    /// Construct a `DMatrix` from column-major data.
    pub static fn from_vec(nr: usize, nc: usize, data: []f64): DMatrix {
        return DMatrix{ data: data, nrows_val: nr, ncols_val: nc };
    }

    /// Construct a zero `DMatrix` of shape `(nr, nc)`.
    pub static fn zeros(nr: usize, nc: usize): DMatrix {
        let out: []f64 = [];
        let total = nr * nc;
        let idx: usize = 0;
        while (idx < total) {
            out.push(0.0);
            idx = idx + 1;
        }
        return DMatrix{ data: out, nrows_val: nr, ncols_val: nc };
    }

    /// Construct a `DMatrix` filled with `val`.
    pub static fn from_element(nr: usize, nc: usize, val: f64): DMatrix {
        let out: []f64 = [];
        let total = nr * nc;
        let idx: usize = 0;
        while (idx < total) {
            out.push(val);
            idx = idx + 1;
        }
        return DMatrix{ data: out, nrows_val: nr, ncols_val: nc };
    }

    /// Construct an identity `DMatrix` of shape `(nr, nc)`.
    pub static fn identity(nr: usize, nc: usize): DMatrix {
        let m = DMatrix.zeros(nr, nc);
        let lim = if (nr < nc) { nr } else { nc };
        let k: usize = 0;
        while (k < lim) {
            m.data[k + k * nr] = 1.0;
            k = k + 1;
        }
        return m;
    }

    /// Construct a diagonal matrix from `diag`.
    pub static fn from_diagonal(diag: DVector): DMatrix {
        let n = diag.len();
        let m = DMatrix.zeros(n, n);
        let k: usize = 0;
        while (k < n) {
            m.data[k + k * n] = diag.at(k);
            k = k + 1;
        }
        return m;
    }

    /// Construct from a row-major slice (`DMatrix::from_row_slice`).
    pub static fn from_row_slice(nr: usize, nc: usize, row_major: []f64): DMatrix {
        let m = DMatrix.zeros(nr, nc);
        let r: usize = 0;
        while (r < nr) {
            let c: usize = 0;
            while (c < nc) {
                let sidx = r * nc + c;
                if (sidx < row_major.len) {
                    m.data[r + c * nr] = row_major[sidx];
                }
                c = c + 1;
            }
            r = r + 1;
        }
        return m;
    }

    /// Construct from a column-major slice (`DMatrix::from_column_slice`).
    pub static fn from_column_slice(nr: usize, nc: usize, col_major: []f64): DMatrix {
        let out: []f64 = [];
        let total = nr * nc;
        let idx: usize = 0;
        while (idx < total) {
            if (idx < col_major.len) {
                out.push(col_major[idx]);
            } else {
                out.push(0.0);
            }
            idx = idx + 1;
        }
        return DMatrix{ data: out, nrows_val: nr, ncols_val: nc };
    }

    /// Number of rows.
    pub fn nrows(): usize {
        return _.nrows_val;
    }

    /// Number of columns.
    pub fn ncols(): usize {
        return _.ncols_val;
    }

    /// Matrix shape `(nrows, ncols)`.
    pub fn shape(): MatrixShape {
        return MatrixShape.new(_.nrows_val, _.ncols_val);
    }

    /// Total number of elements.
    pub fn len(): usize {
        return _.nrows_val * _.ncols_val;
    }

    /// Returns `true` if `nrows == 0 || ncols == 0`.
    pub fn is_empty(): bool {
        return _.nrows_val == 0 || _.ncols_val == 0;
    }

    /// Returns `true` if `nrows == ncols`.
    pub fn is_square(): bool {
        return _.nrows_val == _.ncols_val;
    }

    /// Read entry at `(r, c)` (returns `0.0` if out of bounds).
    pub fn get(r: usize, c: usize): f64 {
        if (r < _.nrows_val && c < _.ncols_val) {
            let idx = r + c * _.nrows_val;
            if (idx < _.data.len) {
                return _.data[idx];
            }
        }
        return 0.0;
    }

    /// Bounds-checked read at `(r, c)`.
    pub fn try_get(r: usize, c: usize): f64? {
        if (r >= _.nrows_val || c >= _.ncols_val) {
            return null;
        }
        let idx = r + c * _.nrows_val;
        if (idx >= _.data.len) {
            return null;
        }
        return _.data[idx];
    }

    /// Write entry at `(r, c)`.
    pub fn set(*_, r: usize, c: usize, val: f64) {
        if (r < _.nrows_val && c < _.ncols_val) {
            let idx = r + c * _.nrows_val;
            if (idx < _.data.len) {
                _.data[idx] = val;
            }
        }
    }

    /// Deep clone this matrix.
    pub fn clone_mat(): DMatrix {
        return DMatrix.from_column_slice(_.nrows_val, _.ncols_val, _.data);
    }

    /// Extract column `c` as a `DVector`.
    pub fn column(c: usize): DVector {
        let out: []f64 = [];
        let r: usize = 0;
        while (r < _.nrows_val) {
            out.push(_.get(r, c));
            r = r + 1;
        }
        return DVector.from_vec(out);
    }

    /// Extract row `r` as a `DVector`.
    pub fn row(r: usize): DVector {
        let out: []f64 = [];
        let c: usize = 0;
        while (c < _.ncols_val) {
            out.push(_.get(r, c));
            c = c + 1;
        }
        return DVector.from_vec(out);
    }

    /// Set column `c` from `v`.
    pub fn set_column(*_, c: usize, v: DVector) {
        let lim = if (_.nrows_val < v.len()) { _.nrows_val } else { v.len() };
        let r: usize = 0;
        while (r < lim) {
            _.set(r, c, v.at(r));
            r = r + 1;
        }
    }

    /// Set row `r` from `v`.
    pub fn set_row(*_, r: usize, v: DVector) {
        let lim = if (_.ncols_val < v.len()) { _.ncols_val } else { v.len() };
        let c: usize = 0;
        while (c < lim) {
            _.set(r, c, v.at(c));
            c = c + 1;
        }
    }

    /// Extract main diagonal as `DVector`.
    pub fn diagonal(): DVector {
        let lim = if (_.nrows_val < _.ncols_val) { _.nrows_val } else { _.ncols_val };
        let out: []f64 = [];
        let k: usize = 0;
        while (k < lim) {
            out.push(_.get(k, k));
            k = k + 1;
        }
        return DVector.from_vec(out);
    }

    /// Set main diagonal entries from `diag`.
    pub fn set_diagonal(*_, diag: DVector) {
        let lim_rc = if (_.nrows_val < _.ncols_val) { _.nrows_val } else { _.ncols_val };
        let lim = if (lim_rc < diag.len()) { lim_rc } else { diag.len() };
        let k: usize = 0;
        while (k < lim) {
            _.set(k, k, diag.at(k));
            k = k + 1;
        }
    }

    /// Swap rows `r1` and `r2` in place (`swap_rows`).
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

    /// Swap columns `c1` and `c2` in place (`swap_columns`).
    pub fn swap_columns(*_, c1: usize, c2: usize) {
        if (c1 == c2 || c1 >= _.ncols_val || c2 >= _.ncols_val) {
            return;
        }
        let r: usize = 0;
        while (r < _.nrows_val) {
            let tmp = _.get(r, c1);
            _.set(r, c1, _.get(r, c2));
            _.set(r, c2, tmp);
            r = r + 1;
        }
    }

    /// Extract an immutable strided view starting at `(r0, c0)` of shape `(nr, nc)`.
    pub fn view(r0: usize, c0: usize, nr: usize, nc: usize): ViewStorage {
        let off = r0 + c0 * _.nrows_val;
        return ViewStorage.from_slice_with_strides(_.data, off, nr, nc, 1, _.nrows_val);
    }

    /// Extract a mutable strided view starting at `(r0, c0)` of shape `(nr, nc)`.
    pub fn view_mut(*_, r0: usize, c0: usize, nr: usize, nc: usize): ViewStorageMut {
        let off = r0 + c0 * _.nrows_val;
        return ViewStorageMut.from_slice_with_strides_mut(_.data, off, nr, nc, 1, _.nrows_val);
    }

    /// Return a copied submatrix starting at `(r0, c0)` with shape `(nr, nc)`.
    pub fn submatrix(r0: usize, c0: usize, nr: usize, nc: usize): DMatrix {
        let out = DMatrix.zeros(nr, nc);
        let c: usize = 0;
        while (c < nc) {
            let r: usize = 0;
            while (r < nr) {
                out.set(r, c, _.get(r0 + r, c0 + c));
                r = r + 1;
            }
            c = c + 1;
        }
        return out;
    }

    /// Resize matrix to `(new_nr, new_nc)` filling new entries with `val` (`edition::resize`).
    pub fn resize(new_nr: usize, new_nc: usize, val: f64): DMatrix {
        let out = DMatrix.from_element(new_nr, new_nc, val);
        let cr = if (_.nrows_val < new_nr) { _.nrows_val } else { new_nr };
        let cc = if (_.ncols_val < new_nc) { _.ncols_val } else { new_nc };
        let c: usize = 0;
        while (c < cc) {
            let r: usize = 0;
            while (r < cr) {
                out.set(r, c, _.get(r, c));
                r = r + 1;
            }
            c = c + 1;
        }
        return out;
    }

    /// Insert `ninsert` rows filled with `val` at row index `at_row` (`insert_rows`).
    pub fn insert_rows(at_row: usize, ninsert: usize, val: f64): DMatrix {
        let pos = if (at_row > _.nrows_val) { _.nrows_val } else { at_row };
        let new_nr = _.nrows_val + ninsert;
        let out = DMatrix.from_element(new_nr, _.ncols_val, val);
        let c: usize = 0;
        while (c < _.ncols_val) {
            let r: usize = 0;
            while (r < pos) {
                out.set(r, c, _.get(r, c));
                r = r + 1;
            }
            let r2 = pos;
            while (r2 < _.nrows_val) {
                out.set(r2 + ninsert, c, _.get(r2, c));
                r2 = r2 + 1;
            }
            c = c + 1;
        }
        return out;
    }

    /// Insert `ninsert` columns filled with `val` at column index `at_col` (`insert_columns`).
    pub fn insert_columns(at_col: usize, ninsert: usize, val: f64): DMatrix {
        let pos = if (at_col > _.ncols_val) { _.ncols_val } else { at_col };
        let new_nc = _.ncols_val + ninsert;
        let out = DMatrix.from_element(_.nrows_val, new_nc, val);
        let c: usize = 0;
        while (c < pos) {
            let r: usize = 0;
            while (r < _.nrows_val) {
                out.set(r, c, _.get(r, c));
                r = r + 1;
            }
            c = c + 1;
        }
        let c2 = pos;
        while (c2 < _.ncols_val) {
            let r: usize = 0;
            while (r < _.nrows_val) {
                out.set(r, c2 + ninsert, _.get(r, c2));
                r = r + 1;
            }
            c2 = c2 + 1;
        }
        return out;
    }

    /// Remove `nremove` rows starting at `at_row` (`remove_rows`).
    pub fn remove_rows(at_row: usize, nremove: usize): DMatrix {
        if (at_row >= _.nrows_val || nremove == 0) {
            return _.clone_mat();
        }
        let actual = if (at_row + nremove > _.nrows_val) { _.nrows_val - at_row } else { nremove };
        let new_nr = _.nrows_val - actual;
        let out = DMatrix.zeros(new_nr, _.ncols_val);
        let c: usize = 0;
        while (c < _.ncols_val) {
            let r: usize = 0;
            while (r < at_row) {
                out.set(r, c, _.get(r, c));
                r = r + 1;
            }
            let r2 = at_row + actual;
            while (r2 < _.nrows_val) {
                out.set(r2 - actual, c, _.get(r2, c));
                r2 = r2 + 1;
            }
            c = c + 1;
        }
        return out;
    }

    /// Remove `nremove` columns starting at `at_col` (`remove_columns`).
    pub fn remove_columns(at_col: usize, nremove: usize): DMatrix {
        if (at_col >= _.ncols_val || nremove == 0) {
            return _.clone_mat();
        }
        let actual = if (at_col + nremove > _.ncols_val) { _.ncols_val - at_col } else { nremove };
        let new_nc = _.ncols_val - actual;
        let out = DMatrix.zeros(_.nrows_val, new_nc);
        let c: usize = 0;
        while (c < at_col) {
            let r: usize = 0;
            while (r < _.nrows_val) {
                out.set(r, c, _.get(r, c));
                r = r + 1;
            }
            c = c + 1;
        }
        let c2 = at_col + actual;
        while (c2 < _.ncols_val) {
            let r: usize = 0;
            while (r < _.nrows_val) {
                out.set(r, c2 - actual, _.get(r, c2));
                r = r + 1;
            }
            c2 = c2 + 1;
        }
        return out;
    }

    /// Reshape to `(new_nr, new_nc)` preserving column-major element order.
    pub fn reshape_generic(new_nr: usize, new_nc: usize): DMatrix? {
        if (new_nr * new_nc != _.nrows_val * _.ncols_val) {
            return null;
        }
        return DMatrix.from_column_slice(new_nr, new_nc, _.data);
    }

    /// Matrix transpose.
    pub fn transpose(): DMatrix {
        let out = DMatrix.zeros(_.ncols_val, _.nrows_val);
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

    /// Matrix addition `self + rhs`.
    pub fn add(rhs: DMatrix): DMatrix {
        let out = DMatrix.zeros(_.nrows_val, _.ncols_val);
        let total = _.data.len;
        let idx: usize = 0;
        while (idx < total) {
            let rv = if (idx < rhs.data.len) { rhs.data[idx] } else { 0.0 };
            out.data[idx] = _.data[idx] + rv;
            idx = idx + 1;
        }
        return out;
    }

    /// Matrix subtraction `self - rhs`.
    pub fn sub(rhs: DMatrix): DMatrix {
        let out = DMatrix.zeros(_.nrows_val, _.ncols_val);
        let total = _.data.len;
        let idx: usize = 0;
        while (idx < total) {
            let rv = if (idx < rhs.data.len) { rhs.data[idx] } else { 0.0 };
            out.data[idx] = _.data[idx] - rv;
            idx = idx + 1;
        }
        return out;
    }

    /// Scalar multiplication `self * s`.
    pub fn scale(s: f64): DMatrix {
        let out = DMatrix.zeros(_.nrows_val, _.ncols_val);
        let idx: usize = 0;
        while (idx < _.data.len) {
            out.data[idx] = _.data[idx] * s;
            idx = idx + 1;
        }
        return out;
    }

    /// Matrix-matrix multiplication `self * rhs`.
    pub fn mul(rhs: DMatrix): DMatrix {
        let out = DMatrix.zeros(_.nrows_val, rhs.ncols_val);
        let c: usize = 0;
        while (c < rhs.ncols_val) {
            let k: usize = 0;
            while (k < _.ncols_val) {
                let bkc = rhs.get(k, c);
                if (bkc != 0.0) {
                    let r: usize = 0;
                    while (r < _.nrows_val) {
                        let cur = out.get(r, c);
                        out.set(r, c, cur + _.get(r, k) * bkc);
                        r = r + 1;
                    }
                }
                k = k + 1;
            }
            c = c + 1;
        }
        return out;
    }

    /// Matrix-vector multiplication `self * v`.
    pub fn mul_vec(v: DVector): DVector {
        let out = DVector.zeros(_.nrows_val);
        let c: usize = 0;
        while (c < _.ncols_val) {
            let vc = v.at(c);
            if (vc != 0.0) {
                let r: usize = 0;
                while (r < _.nrows_val) {
                    out.data[r] = out.data[r] + _.get(r, c) * vc;
                    r = r + 1;
                }
            }
            c = c + 1;
        }
        return out;
    }

    /// Transpose matrix-vector multiplication `self^T * v`.
    pub fn tr_mul_vec(v: DVector): DVector {
        let out = DVector.zeros(_.ncols_val);
        let c: usize = 0;
        while (c < _.ncols_val) {
            let acc: f64 = 0.0;
            let r: usize = 0;
            while (r < _.nrows_val) {
                acc = acc + _.get(r, c) * v.at(r);
                r = r + 1;
            }
            out.data[c] = acc;
            c = c + 1;
        }
        return out;
    }

    /// Kronecker product `self (x) rhs` (`DMatrix::kronecker`).
    pub fn kronecker(rhs: DMatrix): DMatrix {
        let out_r = _.nrows_val * rhs.nrows_val;
        let out_c = _.ncols_val * rhs.ncols_val;
        let out = DMatrix.zeros(out_r, out_c);
        let c1: usize = 0;
        while (c1 < _.ncols_val) {
            let r1: usize = 0;
            while (r1 < _.nrows_val) {
                let a = _.get(r1, c1);
                let c2: usize = 0;
                while (c2 < rhs.ncols_val) {
                    let r2: usize = 0;
                    while (r2 < rhs.nrows_val) {
                        out.set(r1 * rhs.nrows_val + r2, c1 * rhs.ncols_val + c2, a * rhs.get(r2, c2));
                        r2 = r2 + 1;
                    }
                    c2 = c2 + 1;
                }
                r1 = r1 + 1;
            }
            c1 = c1 + 1;
        }
        return out;
    }

    /// Trace (sum of diagonal entries).
    pub fn trace(): f64 {
        let lim = if (_.nrows_val < _.ncols_val) { _.nrows_val } else { _.ncols_val };
        let acc: f64 = 0.0;
        let k: usize = 0;
        while (k < lim) {
            acc = acc + _.get(k, k);
            k = k + 1;
        }
        return acc;
    }

    /// Frobenius norm `sqrt(sum(a_ij^2))`.
    pub fn norm(): f64 {
        let acc: f64 = 0.0;
        let idx: usize = 0;
        while (idx < _.data.len) {
            let v = _.data[idx];
            acc = acc + v * v;
            idx = idx + 1;
        }
        return na_sqrt(acc);
    }

    /// Squared Frobenius norm.
    pub fn norm_squared(): f64 {
        let acc: f64 = 0.0;
        let idx: usize = 0;
        while (idx < _.data.len) {
            let v = _.data[idx];
            acc = acc + v * v;
            idx = idx + 1;
        }
        return acc;
    }

    /// Entrywise Lp norm.
    pub fn lp_norm(p: i32): f64 {
        if (p <= 0) {
            return 0.0;
        }
        if (p == 2) {
            return _.norm();
        }
        let pf = p as f64;
        let acc: f64 = 0.0;
        let idx: usize = 0;
        while (idx < _.data.len) {
            acc = acc + na_powf(na_abs(_.data[idx]), pf);
            idx = idx + 1;
        }
        return na_powf(acc, 1.0 / pf);
    }

    /// Sum of all entries.
    pub fn sum(): f64 {
        let acc: f64 = 0.0;
        let idx: usize = 0;
        while (idx < _.data.len) {
            acc = acc + _.data[idx];
            idx = idx + 1;
        }
        return acc;
    }

    /// Mean of all entries.
    pub fn mean(): f64 {
        if (_.data.len == 0) {
            return 0.0;
        }
        return _.sum() / (_.data.len as f64);
    }

    /// Maximum absolute entry (`amax`).
    pub fn amax(): f64 {
        let best: f64 = 0.0;
        let idx: usize = 0;
        while (idx < _.data.len) {
            let av = na_abs(_.data[idx]);
            if (av > best) {
                best = av;
            }
            idx = idx + 1;
        }
        return best;
    }

    /// Returns `true` if matrix is identity within tolerance `eps` (`properties::is_identity`).
    pub fn is_identity(eps: f64): bool {
        let c: usize = 0;
        while (c < _.ncols_val) {
            let r: usize = 0;
            while (r < _.nrows_val) {
                let target: f64 = if (r == c) { 1.0 } else { 0.0 };
                if (na_abs(_.get(r, c) - target) > eps) {
                    return false;
                }
                r = r + 1;
            }
            c = c + 1;
        }
        return true;
    }

    /// Returns `true` if matrix is symmetric within tolerance `eps`.
    pub fn is_symmetric(eps: f64): bool {
        if (!_.is_square()) {
            return false;
        }
        let c: usize = 0;
        while (c < _.ncols_val) {
            let r = c + 1;
            while (r < _.nrows_val) {
                if (na_abs(_.get(r, c) - _.get(c, r)) > eps) {
                    return false;
                }
                r = r + 1;
            }
            c = c + 1;
        }
        return true;
    }

    /// Returns `true` if matrix is upper triangular within `eps`.
    pub fn is_upper_triangular(eps: f64): bool {
        let c: usize = 0;
        while (c < _.ncols_val) {
            let r = c + 1;
            while (r < _.nrows_val) {
                if (na_abs(_.get(r, c)) > eps) {
                    return false;
                }
                r = r + 1;
            }
            c = c + 1;
        }
        return true;
    }

    /// Returns `true` if matrix is lower triangular within `eps`.
    pub fn is_lower_triangular(eps: f64): bool {
        let c: usize = 0;
        while (c < _.ncols_val) {
            let r: usize = 0;
            while (r < c && r < _.nrows_val) {
                if (na_abs(_.get(r, c)) > eps) {
                    return false;
                }
                r = r + 1;
            }
            c = c + 1;
        }
        return true;
    }

    /// Returns `true` if matrix is diagonal within `eps`.
    pub fn is_diagonal(eps: f64): bool {
        return _.is_upper_triangular(eps) && _.is_lower_triangular(eps);
    }

    /// Returns `true` if `self^T * self == I` within `eps` (`is_orthogonal`).
    pub fn is_orthogonal(eps: f64): bool {
        let prod = _.transpose().mul(_);
        return prod.is_identity(eps);
    }

    /// Extract strictly lower triangular part with unit diagonal (`lower_triangle`).
    pub fn lower_triangle(): DMatrix {
        let out = DMatrix.zeros(_.nrows_val, _.ncols_val);
        let c: usize = 0;
        while (c < _.ncols_val) {
            let r = c;
            while (r < _.nrows_val) {
                out.set(r, c, _.get(r, c));
                r = r + 1;
            }
            c = c + 1;
        }
        return out;
    }

    /// Extract upper triangular part (`upper_triangle`).
    pub fn upper_triangle(): DMatrix {
        let out = DMatrix.zeros(_.nrows_val, _.ncols_val);
        let c: usize = 0;
        while (c < _.ncols_val) {
            let lim = if (c + 1 < _.nrows_val) { c + 1 } else { _.nrows_val };
            let r: usize = 0;
            while (r < lim) {
                out.set(r, c, _.get(r, c));
                r = r + 1;
            }
            c = c + 1;
        }
        return out;
    }

    /// Approximate equality within `eps`.
    pub fn approx_eq(other: DMatrix, eps: f64): bool {
        if (_.nrows_val != other.nrows_val || _.ncols_val != other.ncols_val) {
            return false;
        }
        let idx: usize = 0;
        while (idx < _.data.len) {
            if (na_abs(_.data[idx] - other.data[idx]) > eps) {
                return false;
            }
            idx = idx + 1;
        }
        return true;
    }
}

/// Single-precision dynamic matrix (`nalgebra::DMatrix<f32>`).
@[Clone, Debug, PartialEq]
pub struct DMatrix32 {
    /// Column-major single-precision data buffer.
    pub data: []f32;
    /// Number of rows.
    pub nrows_val: usize;
    /// Number of columns.
    pub ncols_val: usize;

    /// Construct a zero `DMatrix32`.
    pub static fn zeros(nr: usize, nc: usize): DMatrix32 {
        let out: []f32 = [];
        let total = nr * nc;
        let idx: usize = 0;
        while (idx < total) {
            out.push(0.0 as f32);
            idx = idx + 1;
        }
        return DMatrix32{ data: out, nrows_val: nr, ncols_val: nc };
    }

    /// Convert to double-precision `DMatrix`.
    pub fn to_f64(): DMatrix {
        let out: []f64 = [];
        let idx: usize = 0;
        while (idx < _.data.len) {
            out.push(_.data[idx] as f64);
            idx = idx + 1;
        }
        return DMatrix.from_vec(_.nrows_val, _.ncols_val, out);
    }

    /// Convert from double-precision `DMatrix`.
    pub static fn from_f64(m: DMatrix): DMatrix32 {
        let out: []f32 = [];
        let idx: usize = 0;
        while (idx < m.data.len) {
            out.push(m.data[idx] as f32);
            idx = idx + 1;
        }
        return DMatrix32{ data: out, nrows_val: m.nrows_val, ncols_val: m.ncols_val };
    }
}
/// Vertically stack two matrices `top` and `bottom` with equal column counts.
pub fn dmatrix_stack_vertical(top: DMatrix, bottom: DMatrix): DMatrix? {
    if (top.ncols_val != bottom.ncols_val) {
        return null;
    }
    let nc = top.ncols_val;
    let out = DMatrix.zeros(top.nrows_val + bottom.nrows_val, nc);
    let c: usize = 0;
    while (c < nc) {
        let r: usize = 0;
        while (r < top.nrows_val) {
            out.set(r, c, top.get(r, c));
            r = r + 1;
        }
        let r2: usize = 0;
        while (r2 < bottom.nrows_val) {
            out.set(top.nrows_val + r2, c, bottom.get(r2, c));
            r2 = r2 + 1;
        }
        c = c + 1;
    }
    return out;
}

/// Horizontally stack two matrices `left` and `right` with equal row counts.
pub fn dmatrix_stack_horizontal(left: DMatrix, right: DMatrix): DMatrix? {
    if (left.nrows_val != right.nrows_val) {
        return null;
    }
    let nr = left.nrows_val;
    let out = DMatrix.zeros(nr, left.ncols_val + right.ncols_val);
    let c: usize = 0;
    while (c < left.ncols_val) {
        let r: usize = 0;
        while (r < nr) {
            out.set(r, c, left.get(r, c));
            r = r + 1;
        }
        c = c + 1;
    }
    let c2: usize = 0;
    while (c2 < right.ncols_val) {
        let r: usize = 0;
        while (r < nr) {
            out.set(r, left.ncols_val + c2, right.get(r, c2));
            r = r + 1;
        }
        c2 = c2 + 1;
    }
    return out;
}

/// Elementwise Hadamard product `a .* b` (`component_mul`).
pub fn dmatrix_component_mul(a: DMatrix, b: DMatrix): DMatrix {
    let out = DMatrix.zeros(a.nrows_val, a.ncols_val);
    let idx: usize = 0;
    while (idx < a.data.len && idx < b.data.len) {
        out.data[idx] = a.data[idx] * b.data[idx];
        idx = idx + 1;
    }
    return out;
}

/// Elementwise division `a ./ b` (`component_div`).
pub fn dmatrix_component_div(a: DMatrix, b: DMatrix): DMatrix {
    let out = DMatrix.zeros(a.nrows_val, a.ncols_val);
    let idx: usize = 0;
    while (idx < a.data.len && idx < b.data.len) {
        out.data[idx] = a.data[idx] / b.data[idx];
        idx = idx + 1;
    }
    return out;
}

/// Elementwise minimum `inf(a, b)`.
pub fn dmatrix_inf(a: DMatrix, b: DMatrix): DMatrix {
    let out = DMatrix.zeros(a.nrows_val, a.ncols_val);
    let idx: usize = 0;
    while (idx < a.data.len && idx < b.data.len) {
        out.data[idx] = na_min(a.data[idx], b.data[idx]);
        idx = idx + 1;
    }
    return out;
}

/// Elementwise maximum `sup(a, b)`.
pub fn dmatrix_sup(a: DMatrix, b: DMatrix): DMatrix {
    let out = DMatrix.zeros(a.nrows_val, a.ncols_val);
    let idx: usize = 0;
    while (idx < a.data.len && idx < b.data.len) {
        out.data[idx] = na_max(a.data[idx], b.data[idx]);
        idx = idx + 1;
    }
    return out;
}

/// Elementwise absolute value `abs(a)`.
pub fn dmatrix_abs(a: DMatrix): DMatrix {
    let out = DMatrix.zeros(a.nrows_val, a.ncols_val);
    let idx: usize = 0;
    while (idx < a.data.len) {
        out.data[idx] = na_abs(a.data[idx]);
        idx = idx + 1;
    }
    return out;
}

/// Elementwise clamp to `[lo, hi]`.
pub fn dmatrix_clamp(a: DMatrix, lo: f64, hi: f64): DMatrix {
    let out = DMatrix.zeros(a.nrows_val, a.ncols_val);
    let idx: usize = 0;
    while (idx < a.data.len) {
        let v = a.data[idx];
        if (v < lo) {
            out.data[idx] = lo;
        } else if (v > hi) {
            out.data[idx] = hi;
        } else {
            out.data[idx] = v;
        }
        idx = idx + 1;
    }
    return out;
}

/// Frobenius inner product `<a, b>_F = tr(a^T * b)`.
pub fn dmatrix_frobenius_dot(a: DMatrix, b: DMatrix): f64 {
    let acc: f64 = 0.0;
    let idx: usize = 0;
    while (idx < a.data.len && idx < b.data.len) {
        acc = acc + a.data[idx] * b.data[idx];
        idx = idx + 1;
    }
    return acc;
}

/// Euclidean metric distance `||a - b||_F`.
pub fn dmatrix_metric_distance(a: DMatrix, b: DMatrix): f64 {
    return a.sub(b).norm();
}

/// Returns `true` if `m` is skew-symmetric (`m^T == -m`) within `eps`.
pub fn dmatrix_is_skew_symmetric(m: DMatrix, eps: f64): bool {
    if (!m.is_square()) {
        return false;
    }
    let c: usize = 0;
    while (c < m.ncols_val) {
        let r: usize = 0;
        while (r < m.nrows_val) {
            if (na_abs(m.get(r, c) + m.get(c, r)) > eps) {
                return false;
            }
            r = r + 1;
        }
        c = c + 1;
    }
    return true;
}

/// Construct a block-diagonal matrix from `a` and `b`.
pub fn dmatrix_block_diag(a: DMatrix, b: DMatrix): DMatrix {
    let out = DMatrix.zeros(a.nrows_val + b.nrows_val, a.ncols_val + b.ncols_val);
    let c: usize = 0;
    while (c < a.ncols_val) {
        let r: usize = 0;
        while (r < a.nrows_val) {
            out.set(r, c, a.get(r, c));
            r = r + 1;
        }
        c = c + 1;
    }
    let c2: usize = 0;
    while (c2 < b.ncols_val) {
        let r2: usize = 0;
        while (r2 < b.nrows_val) {
            out.set(a.nrows_val + r2, a.ncols_val + c2, b.get(r2, c2));
            r2 = r2 + 1;
        }
        c2 = c2 + 1;
    }
    return out;
}

/// Construct a companion matrix for monic polynomial coefficients `c[0..n]`.
pub fn dmatrix_companion(coeffs: []f64): DMatrix {
    let n = coeffs.len;
    if (n == 0) {
        return DMatrix.zeros(0, 0);
    }
    let m = DMatrix.zeros(n, n);
    let r: usize = 1;
    while (r < n) {
        m.set(r, r - 1, 1.0);
        r = r + 1;
    }
    let k: usize = 0;
    while (k < n) {
        m.set(k, n - 1, -coeffs[k]);
        k = k + 1;
    }
    return m;
}

/// Construct a Vandermonde matrix from nodes `x` with `ncols` polynomial powers.
pub fn dmatrix_vandermonde(x: []f64, nc: usize): DMatrix {
    let nr = x.len;
    let m = DMatrix.zeros(nr, nc);
    let r: usize = 0;
    while (r < nr) {
        let p: f64 = 1.0;
        let c: usize = 0;
        while (c < nc) {
            m.set(r, c, p);
            p = p * x[r];
            c = c + 1;
        }
        r = r + 1;
    }
    return m;
}

/// Construct a Hilbert matrix `H_ij = 1 / (i + j + 1)` of size `n x n`.
pub fn dmatrix_hilbert(n: usize): DMatrix {
    let m = DMatrix.zeros(n, n);
    let c: usize = 0;
    while (c < n) {
        let r: usize = 0;
        while (r < n) {
            m.set(r, c, 1.0 / ((r + c + 1) as f64));
            r = r + 1;
        }
        c = c + 1;
    }
    return m;
}

/// Construct a Toeplitz matrix from first column `col` and first row `row`.
pub fn dmatrix_toeplitz(col: []f64, row: []f64): DMatrix {
    let nr = col.len;
    let nc = row.len;
    let m = DMatrix.zeros(nr, nc);
    let c: usize = 0;
    while (c < nc) {
        let r: usize = 0;
        while (r < nr) {
            if (r >= c) {
                m.set(r, c, col[r - c]);
            } else {
                m.set(r, c, row[c - r]);
            }
            r = r + 1;
        }
        c = c + 1;
    }
    return m;
}

/// Construct a `DMatrix32` identity matrix of shape `(nr, nc)`.
pub fn dmatrix32_identity(nr: usize, nc: usize): DMatrix32 {
    let m = DMatrix32.zeros(nr, nc);
    let lim = if (nr < nc) { nr } else { nc };
    let k: usize = 0;
    while (k < lim) { m.data[k + k * nr] = 1.0 as f32; k = k + 1; }
    return m;
}

/// Read `(r, c)` from `DMatrix32`.
pub fn dmatrix32_get(m: DMatrix32, r: usize, c: usize): f32 {
    if (r < m.nrows_val && c < m.ncols_val) {
        let idx = r + c * m.nrows_val;
        if (idx < m.data.len) { return m.data[idx]; }
    }
    return 0.0 as f32;
}

/// Write `(r, c)` into `DMatrix32`.
pub fn dmatrix32_set(m: *DMatrix32, r: usize, c: usize, val: f32) {
    if (r < m.nrows_val && c < m.ncols_val) {
        let idx = r + c * m.nrows_val;
        if (idx < m.data.len) { m.data[idx] = val; }
    }
}

/// Add two `DMatrix32` matrices.
pub fn dmatrix32_add(a: DMatrix32, b: DMatrix32): DMatrix32 {
    let out = DMatrix32.zeros(a.nrows_val, a.ncols_val);
    let idx: usize = 0;
    while (idx < a.data.len && idx < b.data.len) {
        out.data[idx] = a.data[idx] + b.data[idx];
        idx = idx + 1;
    }
    return out;
}

/// Subtract two `DMatrix32` matrices.
pub fn dmatrix32_sub(a: DMatrix32, b: DMatrix32): DMatrix32 {
    let out = DMatrix32.zeros(a.nrows_val, a.ncols_val);
    let idx: usize = 0;
    while (idx < a.data.len && idx < b.data.len) {
        out.data[idx] = a.data[idx] - b.data[idx];
        idx = idx + 1;
    }
    return out;
}

/// Scale a `DMatrix32` by `s`.
pub fn dmatrix32_scale(a: DMatrix32, s: f32): DMatrix32 {
    let out = DMatrix32.zeros(a.nrows_val, a.ncols_val);
    let idx: usize = 0;
    while (idx < a.data.len) { out.data[idx] = a.data[idx] * s; idx = idx + 1; }
    return out;
}

/// Transpose a `DMatrix32`.
pub fn dmatrix32_transpose(a: DMatrix32): DMatrix32 {
    let out = DMatrix32.zeros(a.ncols_val, a.nrows_val);
    let c: usize = 0;
    while (c < a.ncols_val) {
        let r: usize = 0;
        while (r < a.nrows_val) { dmatrix32_set(&out, c, r, dmatrix32_get(a, r, c)); r = r + 1; }
        c = c + 1;
    }
    return out;
}

/// Multiply two `DMatrix32` matrices.
pub fn dmatrix32_mul(a: DMatrix32, b: DMatrix32): DMatrix32 {
    let out = DMatrix32.zeros(a.nrows_val, b.ncols_val);
    let c: usize = 0;
    while (c < b.ncols_val) {
        let k: usize = 0;
        while (k < a.ncols_val) {
            let bkc = dmatrix32_get(b, k, c);
            if (bkc != (0.0 as f32)) {
                let r: usize = 0;
                while (r < a.nrows_val) {
                    let cur = dmatrix32_get(out, r, c);
                    dmatrix32_set(&out, r, c, cur + dmatrix32_get(a, r, k) * bkc);
                    r = r + 1;
                }
            }
            k = k + 1;
        }
        c = c + 1;
    }
    return out;
}

/// Trace of `DMatrix32`.
pub fn dmatrix32_trace(a: DMatrix32): f32 {
    let lim = if (a.nrows_val < a.ncols_val) { a.nrows_val } else { a.ncols_val };
    let acc: f32 = 0.0 as f32;
    let k: usize = 0;
    while (k < lim) { acc = acc + dmatrix32_get(a, k, k); k = k + 1; }
    return acc;
}

/// Frobenius norm of `DMatrix32`.
pub fn dmatrix32_norm(a: DMatrix32): f32 {
    let acc: f64 = 0.0;
    let idx: usize = 0;
    while (idx < a.data.len) {
        let v = a.data[idx] as f64;
        acc = acc + v * v;
        idx = idx + 1;
    }
    return na_sqrt(acc) as f32;
}
