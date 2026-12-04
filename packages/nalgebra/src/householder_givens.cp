// Source: crates.io/nalgebra (https://github.com/dimforge/nalgebra)
// Householder reflections, Givens rotations, Parlett-Reinsch matrix balancing,
// and integer matrix powers ported 1:1 from nalgebra::linalg::{householder,
// givens, balancing, pow}.

import { NA_EPSILON, na_abs, na_copysign, na_cos, na_hypot, na_sin, na_sqrt } from "./scalar.cp";
import { DVector } from "./vector.cp";
import { DMatrix } from "./matrix_dynamic.cp";

const FEATURE_STD: bool = true;
const FEATURE_ALLOC: bool = true;

/// Result of a Householder column elimination step.
@[Clone, Debug, PartialEq]
pub struct HouseholderStep {
    /// Unit reflection vector `v` of length `m - start_row`.
    pub axis: DVector;
    /// Resulting diagonal entry after reflection.
    pub diag_val: f64;
    /// Non-zero if a reflection was applied.
    pub applied: bool;
}

/// Compute a Householder reflection vector zeroing entries below `col[start_row]`
/// (`nalgebra::linalg::householder::clear_column_unchecked`).
pub fn householder_clear_column(
    mat: *DMatrix,
    start_row: usize,
    col_idx: usize,
) : HouseholderStep {
    let nr = mat.nrows_val;
    let nc = mat.ncols_val;
    let sub_len = if (nr > start_row) { nr - start_row } else { 0 };
    if (sub_len == 0) {
        return HouseholderStep{ axis: DVector.zeros(0), diag_val: 0.0, applied: false };
    }
    let norm_sq: f64 = 0.0;
    let r = start_row;
    while (r < nr) {
        let v = mat.get(r, col_idx);
        norm_sq = norm_sq + v * v;
        r = r + 1;
    }
    let norm = na_sqrt(norm_sq);
    if (norm <= NA_EPSILON) {
        return HouseholderStep{ axis: DVector.zeros(sub_len), diag_val: 0.0, applied: false };
    }
    let x0 = mat.get(start_row, col_idx);
    let alpha = -na_copysign(norm, x0);
    let axis = DVector.zeros(sub_len);
    axis.data[0] = x0 - alpha;
    let k: usize = 1;
    while (k < sub_len) {
        axis.data[k] = mat.get(start_row + k, col_idx);
        k = k + 1;
    }
    let ax_norm = axis.norm();
    if (ax_norm <= NA_EPSILON) {
        return HouseholderStep{ axis: DVector.zeros(sub_len), diag_val: x0, applied: false };
    }
    let inv_ax = 1.0 / ax_norm;
    let j: usize = 0;
    while (j < sub_len) {
        axis.data[j] = axis.data[j] * inv_ax;
        j = j + 1;
    }
    // Apply H = I - 2 * v * v^T to columns col_idx..nc
    mat.set(start_row, col_idx, alpha);
    let z_r = start_row + 1;
    while (z_r < nr) {
        mat.set(z_r, col_idx, 0.0);
        z_r = z_r + 1;
    }
    let c = col_idx + 1;
    while (c < nc) {
        let dot_v: f64 = 0.0;
        let p: usize = 0;
        while (p < sub_len) {
            dot_v = dot_v + axis.data[p] * mat.get(start_row + p, c);
            p = p + 1;
        }
        let scale_f = 2.0 * dot_v;
        let p2: usize = 0;
        while (p2 < sub_len) {
            let cur = mat.get(start_row + p2, c);
            mat.set(start_row + p2, c, cur - scale_f * axis.data[p2]);
            p2 = p2 + 1;
        }
        c = c + 1;
    }
    return HouseholderStep{ axis: axis, diag_val: alpha, applied: true };
}

/// Apply a Householder reflection `I - 2 * v * v^T` from the left to rows `start_row..` of `mat`.
pub fn householder_apply_left(mat: *DMatrix, start_row: usize, axis: DVector) {
    let sub_len = axis.len();
    let nc = mat.ncols_val;
    let c: usize = 0;
    while (c < nc) {
        let dot_v: f64 = 0.0;
        let k: usize = 0;
        while (k < sub_len && start_row + k < mat.nrows_val) {
            dot_v = dot_v + axis.data[k] * mat.get(start_row + k, c);
            k = k + 1;
        }
        let scale_f = 2.0 * dot_v;
        let k2: usize = 0;
        while (k2 < sub_len && start_row + k2 < mat.nrows_val) {
            let cur = mat.get(start_row + k2, c);
            mat.set(start_row + k2, c, cur - scale_f * axis.data[k2]);
            k2 = k2 + 1;
        }
        c = c + 1;
    }
}

/// Apply a Householder reflection `I - 2 * v * v^T` from the right to columns `start_col..` of `mat`.
pub fn householder_apply_right(mat: *DMatrix, start_col: usize, axis: DVector) {
    let sub_len = axis.len();
    let nr = mat.nrows_val;
    let r: usize = 0;
    while (r < nr) {
        let dot_v: f64 = 0.0;
        let k: usize = 0;
        while (k < sub_len && start_col + k < mat.ncols_val) {
            dot_v = dot_v + mat.get(r, start_col + k) * axis.data[k];
            k = k + 1;
        }
        let scale_f = 2.0 * dot_v;
        let k2: usize = 0;
        while (k2 < sub_len && start_col + k2 < mat.ncols_val) {
            let cur = mat.get(r, start_col + k2);
            mat.set(r, start_col + k2, cur - scale_f * axis.data[k2]);
            k2 = k2 + 1;
        }
        r = r + 1;
    }
}

/// Assemble orthogonal matrix `Q` from a sequence of Householder reflection axes
/// (`nalgebra::linalg::householder::assemble_q`).
pub fn householder_assemble_q(dim: usize, axes: []DVector, offsets: []usize): DMatrix {
    let q = DMatrix.identity(dim, dim);
    if (axes.len == 0) {
        return q;
    }
    let rev: usize = 0;
    while (rev < axes.len) {
        let idx = axes.len - 1 - rev;
        let off = if (idx < offsets.len) { offsets[idx] } else { idx };
        if (axes[idx].len() > 0) {
            householder_apply_left(&q, off, axes[idx]);
        }
        rev = rev + 1;
    }
    return q;
}

/// Result pair `(rotation, r_val)` returned by `GivensRotation::new`.
@[Copy, Clone, Debug, PartialEq]
pub struct GivensAndNorm {
    /// Computed Givens rotation.
    pub rotation: GivensRotation;
    /// Resulting positive first entry `r = hypot(x, y)`.
    pub r_val: f64;
}

/// 2D Givens rotation matrix `[c, -s; s, c]` (`nalgebra::linalg::givens::GivensRotation`).
@[Copy, Clone, Debug, PartialEq]
pub struct GivensRotation {
    /// Cosine component `c`.
    pub c_val: f64;
    /// Sine component `s`.
    pub s_val: f64;

    /// Construct a Givens rotation zeroing the second entry of `(x, y)` (`GivensRotation::new`).
    pub static fn new(x_v: f64, y_v: f64): GivensAndNorm {
        if (na_abs(y_v) <= NA_EPSILON) {
            return GivensAndNorm{
                rotation: GivensRotation{ c_val: 1.0, s_val: 0.0 },
                r_val: x_v,
            };
        }
        let r = na_hypot(x_v, y_v);
        let cos_v = x_v / r;
        let sin_v = -y_v / r;
        return GivensAndNorm{
            rotation: GivensRotation{ c_val: cos_v, s_val: sin_v },
            r_val: r,
        };
    }

    /// Try to construct a Givens rotation if `|y| > eps` (`try_new`).
    pub static fn try_new(x_v: f64, y_v: f64, eps: f64): GivensAndNorm? {
        if (na_abs(y_v) <= eps) {
            return null;
        }
        return GivensRotation.new(x_v, y_v);
    }

    /// Construct directly from `(c, s)` without checking normalization (`new_unchecked`).
    pub static fn new_unchecked(c_v: f64, s_v: f64): GivensRotation {
        return GivensRotation{ c_val: c_v, s_val: s_v };
    }

    /// Construct from angle in radians.
    pub static fn from_angle(ang: f64): GivensRotation {
        return GivensRotation{ c_val: na_cos(ang), s_val: na_sin(ang) };
    }

    /// Cosine component `c`.
    pub fn c(): f64 { return _.c_val; }
    /// Sine component `s`.
    pub fn s(): f64 { return _.s_val; }

    /// Inverse Givens rotation `(c, -s)`.
    pub fn inverse(): GivensRotation {
        return GivensRotation{ c_val: _.c_val, s_val: -_.s_val };
    }

    /// Apply Givens rotation to rows `r1` and `r2` of `mat` from the left (`rotate_rows`).
    pub fn rotate_rows(mat: *DMatrix, r1: usize, r2: usize) {
        let nc = mat.ncols_val;
        let col: usize = 0;
        while (col < nc) {
            let a = mat.get(r1, col);
            let b = mat.get(r2, col);
            mat.set(r1, col, _.c_val * a - _.s_val * b);
            mat.set(r2, col, _.s_val * a + _.c_val * b);
            col = col + 1;
        }
    }

    /// Apply Givens rotation to columns `c1` and `c2` of `mat` from the right (`rotate_columns`).
    pub fn rotate_columns(mat: *DMatrix, c1: usize, c2: usize) {
        let nr = mat.nrows_val;
        let row: usize = 0;
        while (row < nr) {
            let a = mat.get(row, c1);
            let b = mat.get(row, c2);
            mat.set(row, c1, _.c_val * a - _.s_val * b);
            mat.set(row, c2, _.s_val * a + _.c_val * b);
            row = row + 1;
        }
    }
}

/// Parlett-Reinsch diagonal balancing of a square matrix (`nalgebra::linalg::balancing`).
///
/// Reduces the condition number prior to eigenvalue/Schur computations by finding
/// a diagonal scaling matrix `D` such that `D^-1 * A * D` has balanced row and column norms.
pub fn balance_parlett_reinsch(mat: *DMatrix): DVector {
    let n = mat.nrows_val;
    let d = DVector.from_element(n, 1.0);
    let radix: f64 = 2.0;
    let sqrdx = radix * radix;
    let converged = false;
    let iter: usize = 0;
    while (!converged && iter < 64) {
        converged = true;
        let i_idx: usize = 0;
        while (i_idx < n) {
            let col_norm: f64 = 0.0;
            let row_norm: f64 = 0.0;
            let j_idx: usize = 0;
            while (j_idx < n) {
                if (j_idx != i_idx) {
                    col_norm = col_norm + na_abs(mat.get(j_idx, i_idx));
                    row_norm = row_norm + na_abs(mat.get(i_idx, j_idx));
                }
                j_idx = j_idx + 1;
            }
            if (col_norm > 0.0 && row_norm > 0.0) {
                let g = row_norm / radix;
                let f: f64 = 1.0;
                let s = col_norm + row_norm;
                while (col_norm < g) {
                    f = f * radix;
                    col_norm = col_norm * sqrdx;
                }
                g = row_norm * radix;
                while (col_norm > g) {
                    f = f / radix;
                    col_norm = col_norm / sqrdx;
                }
                if ((col_norm + row_norm) / f < 0.95 * s) {
                    converged = false;
                    let inv_f = 1.0 / f;
                    d.data[i_idx] = d.data[i_idx] * f;
                    let k: usize = 0;
                    while (k < n) {
                        mat.set(i_idx, k, mat.get(i_idx, k) * inv_f);
                        mat.set(k, i_idx, mat.get(k, i_idx) * f);
                        k = k + 1;
                    }
                }
            }
            i_idx = i_idx + 1;
        }
        iter = iter + 1;
    }
    return d;
}

/// Undo Parlett-Reinsch balancing on eigenvectors `V <- D * V` (`unbalance`).
pub fn unbalance_eigenvectors(mat: *DMatrix, d: DVector) {
    let nr = mat.nrows_val;
    let nc = mat.ncols_val;
    let r: usize = 0;
    while (r < nr && r < d.len()) {
        let scale_r = d.at(r);
        let c: usize = 0;
        while (c < nc) {
            mat.set(r, c, mat.get(r, c) * scale_r);
            c = c + 1;
        }
        r = r + 1;
    }
}

/// Raise a square `DMatrix` to integer power `exp` via binary exponentiation
/// (`nalgebra::linalg::pow::pow`).
pub fn matrix_pow(mat: DMatrix, exp: usize): DMatrix {
    let n = mat.nrows_val;
    if (exp == 0) {
        return DMatrix.identity(n, n);
    }
    let result = DMatrix.identity(n, n);
    let base = mat.clone_mat();
    let e = exp;
    while (e > 0) {
        if ((e % 2) == 1) {
            result = result.mul(base);
        }
        e = e / 2;
        if (e > 0) {
            base = base.mul(base);
        }
    }
    return result;
}
/// Apply a `GivensRotation` to entries `(i_idx, j_idx)` of a `DVector` in place.
pub fn givens_rotate_vec(g: GivensRotation, v: *DVector, i_idx: usize, j_idx: usize) {
    if (i_idx >= v.data.len || j_idx >= v.data.len) {
        return;
    }
    let a = v.data[i_idx];
    let b = v.data[j_idx];
    v.data[i_idx] = g.c_val * a - g.s_val * b;
    v.data[j_idx] = g.s_val * a + g.c_val * b;
}

/// Compose two `GivensRotation`s `g1 * g2`.
pub fn givens_compose(g1: GivensRotation, g2: GivensRotation): GivensRotation {
    return GivensRotation.new_unchecked(
        g1.c_val * g2.c_val - g1.s_val * g2.s_val,
        g1.s_val * g2.c_val + g1.c_val * g2.s_val,
    );
}

/// Apply a Householder reflection `I - 2 * v * v^T` to a `DVector` starting at `offset`.
pub fn householder_apply_vec(v: *DVector, offset: usize, axis: DVector) {
    let sub_len = axis.len();
    let dot_v: f64 = 0.0;
    let k: usize = 0;
    while (k < sub_len && offset + k < v.data.len) {
        dot_v = dot_v + axis.data[k] * v.data[offset + k];
        k = k + 1;
    }
    let factor = 2.0 * dot_v;
    let k2: usize = 0;
    while (k2 < sub_len && offset + k2 < v.data.len) {
        v.data[offset + k2] = v.data[offset + k2] - factor * axis.data[k2];
        k2 = k2 + 1;
    }
}

/// Raise a square `DMatrix` to power `exp` in place (`pow_mut`).
pub fn matrix_pow_mut(mat: *DMatrix, exp: usize) {
    let res = matrix_pow(mat.clone_mat(), exp);
    mat.data = res.data;
}

/// Compute the 2-norm balance ratio `max_row_norm / min_row_norm` of a matrix.
pub fn matrix_balance_ratio(mat: DMatrix): f64 {
    let n = mat.nrows_val;
    if (n == 0) {
        return 1.0;
    }
    let min_n: f64 = 1.0e300;
    let max_n: f64 = 0.0;
    let r: usize = 0;
    while (r < n) {
        let rn = mat.row(r).norm();
        if (rn < min_n) { min_n = rn; }
        if (rn > max_n) { max_n = rn; }
        r = r + 1;
    }
    if (min_n <= NA_EPSILON) {
        return max_n;
    }
    return max_n / min_n;
}

/// Ruiz diagonal matrix equilibration (`D_r * A * D_c`) reducing row/col inf-norm spread.
@[Clone, Debug, PartialEq]
pub struct RuizEquilibration {
    /// Equilibrated matrix `D_r * A * D_c`.
    pub scaled: DMatrix;
    /// Left row scaling vector `D_r`.
    pub row_scale: DVector;
    /// Right column scaling vector `D_c`.
    pub col_scale: DVector;

    /// Equilibrate `mat` for `iters` sweeps.
    pub static fn new(mat: DMatrix, iters: usize): RuizEquilibration {
        let nr = mat.nrows_val;
        let nc = mat.ncols_val;
        let a = mat.clone_mat();
        let dr = DVector.from_element(nr, 1.0);
        let dc = DVector.from_element(nc, 1.0);
        let it: usize = 0;
        while (it < iters) {
            let r: usize = 0;
            while (r < nr) {
                let rmax = a.row(r).amax();
                if (rmax > NA_EPSILON) {
                    let s = 1.0 / na_sqrt(rmax);
                    dr.data[r] = dr.data[r] * s;
                    let c: usize = 0;
                    while (c < nc) {
                        a.set(r, c, a.get(r, c) * s);
                        c = c + 1;
                    }
                }
                r = r + 1;
            }
            let c2: usize = 0;
            while (c2 < nc) {
                let cmax = a.column(c2).amax();
                if (cmax > NA_EPSILON) {
                    let s = 1.0 / na_sqrt(cmax);
                    dc.data[c2] = dc.data[c2] * s;
                    let r2: usize = 0;
                    while (r2 < nr) {
                        a.set(r2, c2, a.get(r2, c2) * s);
                        r2 = r2 + 1;
                    }
                }
                c2 = c2 + 1;
            }
            it = it + 1;
        }
        return RuizEquilibration{ scaled: a, row_scale: dr, col_scale: dc };
    }
}

/// Single-precision Givens rotation (`GivensRotation<f32>`).
@[Copy, Clone, Debug, PartialEq]
pub struct GivensRotationF32 {
    /// Cosine component.
    pub c_val: f32;
    /// Sine component.
    pub s_val: f32;

    /// Construct from `(x, y)`.
    pub static fn new(x_v: f32, y_v: f32): GivensRotationF32 {
        let g = GivensRotation.new(x_v as f64, y_v as f64).rotation;
        return GivensRotationF32{ c_val: g.c_val as f32, s_val: g.s_val as f32 };
    }

    /// Inverse rotation.
    pub fn inverse(): GivensRotationF32 {
        return GivensRotationF32{ c_val: _.c_val, s_val: -_.s_val };
    }
}

/// Static 2x2 matrix integer power on column-major `[4]f64` (`matrix2_pow`).
pub fn matrix2_pow_buf(mat: [4]f64, exp: usize): [4]f64 {
    let res: [4]f64 = [0.0, 0.0, 0.0, 0.0];
    let d: usize = 0;
    while (d < 2) { res[d + d * 2] = 1.0; d = d + 1; }
    let base = mat;
    let e = exp;
    while (e > 0) {
        if ((e % 2) == 1) {
            let next: [4]f64 = [0.0, 0.0, 0.0, 0.0];
            let c: usize = 0;
            while (c < 2) {
                let r: usize = 0;
                while (r < 2) {
                    let acc: f64 = 0.0;
                    let k: usize = 0;
                    while (k < 2) { acc = acc + res[r + k * 2] * base[k + c * 2]; k = k + 1; }
                    next[r + c * 2] = acc;
                    r = r + 1;
                }
                c = c + 1;
            }
            res = next;
        }
        e = e / 2;
        if (e > 0) {
            let sq: [4]f64 = [0.0, 0.0, 0.0, 0.0];
            let c: usize = 0;
            while (c < 2) {
                let r: usize = 0;
                while (r < 2) {
                    let acc: f64 = 0.0;
                    let k: usize = 0;
                    while (k < 2) { acc = acc + base[r + k * 2] * base[k + c * 2]; k = k + 1; }
                    sq[r + c * 2] = acc;
                    r = r + 1;
                }
                c = c + 1;
            }
            base = sq;
        }
    }
    return res;
}


/// Static 3x3 matrix integer power on column-major `[9]f64` (`matrix3_pow`).
pub fn matrix3_pow_buf(mat: [9]f64, exp: usize): [9]f64 {
    let res: [9]f64 = [0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0];
    let d: usize = 0;
    while (d < 3) { res[d + d * 3] = 1.0; d = d + 1; }
    let base = mat;
    let e = exp;
    while (e > 0) {
        if ((e % 2) == 1) {
            let next: [9]f64 = [0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0];
            let c: usize = 0;
            while (c < 3) {
                let r: usize = 0;
                while (r < 3) {
                    let acc: f64 = 0.0;
                    let k: usize = 0;
                    while (k < 3) { acc = acc + res[r + k * 3] * base[k + c * 3]; k = k + 1; }
                    next[r + c * 3] = acc;
                    r = r + 1;
                }
                c = c + 1;
            }
            res = next;
        }
        e = e / 2;
        if (e > 0) {
            let sq: [9]f64 = [0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0];
            let c: usize = 0;
            while (c < 3) {
                let r: usize = 0;
                while (r < 3) {
                    let acc: f64 = 0.0;
                    let k: usize = 0;
                    while (k < 3) { acc = acc + base[r + k * 3] * base[k + c * 3]; k = k + 1; }
                    sq[r + c * 3] = acc;
                    r = r + 1;
                }
                c = c + 1;
            }
            base = sq;
        }
    }
    return res;
}


/// Static 4x4 matrix integer power on column-major `[16]f64` (`matrix4_pow`).
pub fn matrix4_pow_buf(mat: [16]f64, exp: usize): [16]f64 {
    let res: [16]f64 = [0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0];
    let d: usize = 0;
    while (d < 4) { res[d + d * 4] = 1.0; d = d + 1; }
    let base = mat;
    let e = exp;
    while (e > 0) {
        if ((e % 2) == 1) {
            let next: [16]f64 = [0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0];
            let c: usize = 0;
            while (c < 4) {
                let r: usize = 0;
                while (r < 4) {
                    let acc: f64 = 0.0;
                    let k: usize = 0;
                    while (k < 4) { acc = acc + res[r + k * 4] * base[k + c * 4]; k = k + 1; }
                    next[r + c * 4] = acc;
                    r = r + 1;
                }
                c = c + 1;
            }
            res = next;
        }
        e = e / 2;
        if (e > 0) {
            let sq: [16]f64 = [0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0];
            let c: usize = 0;
            while (c < 4) {
                let r: usize = 0;
                while (r < 4) {
                    let acc: f64 = 0.0;
                    let k: usize = 0;
                    while (k < 4) { acc = acc + base[r + k * 4] * base[k + c * 4]; k = k + 1; }
                    sq[r + c * 4] = acc;
                    r = r + 1;
                }
                c = c + 1;
            }
            base = sq;
        }
    }
    return res;
}


/// Apply a single Wilkinson-shifted implicit Givens QR bulge-chase step to a symmetric
/// tridiagonal matrix `(diag, off)` in range `[lo, hi]`.
pub fn givens_tridiagonal_qr_step(diag: *DVector, off: *DVector, lo: usize, hi: usize) {
    if (hi <= lo || hi >= diag.len() || hi > off.len()) {
        return;
    }
    let d_val = 0.5 * (diag.data[hi - 1] - diag.data[hi]);
    let e_hi = off.data[hi - 1];
    let sign_d: f64 = if (d_val >= 0.0) { 1.0 } else { -1.0 };
    let mu = diag.data[hi] - (e_hi * e_hi) / (d_val + sign_d * na_hypot(d_val, e_hi));
    let x = diag.data[lo] - mu;
    let z = off.data[lo];
    let k = lo;
    while (k < hi) {
        let gn = GivensRotation.new(x, z);
        let c = gn.rotation.c_val;
        let s = gn.rotation.s_val;
        if (k > lo) {
            off.data[k - 1] = gn.r_val;
        }
        let dk = diag.data[k];
        let dk1 = diag.data[k + 1];
        let ek = off.data[k];
        diag.data[k] = c * c * dk - 2.0 * c * s * ek + s * s * dk1;
        diag.data[k + 1] = s * s * dk + 2.0 * c * s * ek + c * c * dk1;
        off.data[k] = (c * c - s * s) * ek + c * s * (dk - dk1);
        if (k + 1 < hi) {
            x = off.data[k];
            z = -s * off.data[k + 1];
            off.data[k + 1] = c * off.data[k + 1];
        }
        k = k + 1;
    }
}

/// Apply a Householder reflection clearing row `row_idx` to the right of `start_col`.
pub fn householder_clear_row(mat: *DMatrix, row_idx: usize, start_col: usize): HouseholderStep {
    let nc = mat.ncols_val;
    let sub_len = if (nc > start_col) { nc - start_col } else { 0 };
    if (sub_len == 0) {
        return HouseholderStep{ axis: DVector.zeros(0), diag_val: 0.0, applied: false };
    }
    let norm_sq: f64 = 0.0;
    let c = start_col;
    while (c < nc) {
        let v = mat.get(row_idx, c);
        norm_sq = norm_sq + v * v;
        c = c + 1;
    }
    let nrm = na_sqrt(norm_sq);
    if (nrm <= NA_EPSILON) {
        return HouseholderStep{ axis: DVector.zeros(sub_len), diag_val: 0.0, applied: false };
    }
    let x0 = mat.get(row_idx, start_col);
    let alpha = -na_copysign(nrm, x0);
    let axis = DVector.zeros(sub_len);
    axis.data[0] = x0 - alpha;
    let k: usize = 1;
    while (k < sub_len) {
        axis.data[k] = mat.get(row_idx, start_col + k);
        k = k + 1;
    }
    let ax_n = axis.norm();
    if (ax_n <= NA_EPSILON) {
        return HouseholderStep{ axis: DVector.zeros(sub_len), diag_val: x0, applied: false };
    }
    let inv_ax = 1.0 / ax_n;
    let j: usize = 0;
    while (j < sub_len) { axis.data[j] = axis.data[j] * inv_ax; j = j + 1; }
    householder_apply_right(mat, start_col, axis);
    return HouseholderStep{ axis: axis, diag_val: alpha, applied: true };
}

/// Static 2D Householder reflection `H = I - 2 * v * v^T` (`Householder2`).
@[Copy, Clone, Debug, PartialEq]
pub struct Householder2 {
    /// Unit reflection normal vector `v`.
    pub axis: [2]f64;

    /// Construct a normalized `Householder2` from raw vector `v`.
    pub static fn new(v: [2]f64): Householder2 {
        let nsq: f64 = 0.0;
        let idx: usize = 0;
        while (idx < 2) { nsq = nsq + v[idx] * v[idx]; idx = idx + 1; }
        let nrm = na_sqrt(nsq);
        let ax: [2]f64 = [0.0, 0.0];
        if (nrm > NA_EPSILON) {
            let k: usize = 0;
            while (k < 2) { ax[k] = v[k] / nrm; k = k + 1; }
        }
        return Householder2{ axis: ax };
    }

    /// Reflect an `2`-element vector `x` (`x - 2 * (v . x) * v`).
    pub fn reflect_vec(x: [2]f64): [2]f64 {
        let d: f64 = 0.0;
        let idx: usize = 0;
        while (idx < 2) { d = d + _.axis[idx] * x[idx]; idx = idx + 1; }
        let factor = 2.0 * d;
        let out: [2]f64 = [0.0, 0.0];
        let k: usize = 0;
        while (k < 2) { out[k] = x[k] - factor * _.axis[k]; k = k + 1; }
        return out;
    }

    /// Materialize the `2x2` column-major reflection matrix `I - 2 * v * v^T`.
    pub fn to_matrix_buf(): [4]f64 {
        let out: [4]f64 = [0.0, 0.0, 0.0, 0.0];
        let c: usize = 0;
        while (c < 2) {
            let r: usize = 0;
            while (r < 2) {
                let eye_v: f64 = if (r == c) { 1.0 } else { 0.0 };
                out[r + c * 2] = eye_v - 2.0 * _.axis[r] * _.axis[c];
                r = r + 1;
            }
            c = c + 1;
        }
        return out;
    }
}


/// Static 3D Householder reflection `H = I - 2 * v * v^T` (`Householder3`).
@[Copy, Clone, Debug, PartialEq]
pub struct Householder3 {
    /// Unit reflection normal vector `v`.
    pub axis: [3]f64;

    /// Construct a normalized `Householder3` from raw vector `v`.
    pub static fn new(v: [3]f64): Householder3 {
        let nsq: f64 = 0.0;
        let idx: usize = 0;
        while (idx < 3) { nsq = nsq + v[idx] * v[idx]; idx = idx + 1; }
        let nrm = na_sqrt(nsq);
        let ax: [3]f64 = [0.0, 0.0, 0.0];
        if (nrm > NA_EPSILON) {
            let k: usize = 0;
            while (k < 3) { ax[k] = v[k] / nrm; k = k + 1; }
        }
        return Householder3{ axis: ax };
    }

    /// Reflect an `3`-element vector `x` (`x - 2 * (v . x) * v`).
    pub fn reflect_vec(x: [3]f64): [3]f64 {
        let d: f64 = 0.0;
        let idx: usize = 0;
        while (idx < 3) { d = d + _.axis[idx] * x[idx]; idx = idx + 1; }
        let factor = 2.0 * d;
        let out: [3]f64 = [0.0, 0.0, 0.0];
        let k: usize = 0;
        while (k < 3) { out[k] = x[k] - factor * _.axis[k]; k = k + 1; }
        return out;
    }

    /// Materialize the `3x3` column-major reflection matrix `I - 2 * v * v^T`.
    pub fn to_matrix_buf(): [9]f64 {
        let out: [9]f64 = [0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0];
        let c: usize = 0;
        while (c < 3) {
            let r: usize = 0;
            while (r < 3) {
                let eye_v: f64 = if (r == c) { 1.0 } else { 0.0 };
                out[r + c * 3] = eye_v - 2.0 * _.axis[r] * _.axis[c];
                r = r + 1;
            }
            c = c + 1;
        }
        return out;
    }
}


/// Static 4D Householder reflection `H = I - 2 * v * v^T` (`Householder4`).
@[Copy, Clone, Debug, PartialEq]
pub struct Householder4 {
    /// Unit reflection normal vector `v`.
    pub axis: [4]f64;

    /// Construct a normalized `Householder4` from raw vector `v`.
    pub static fn new(v: [4]f64): Householder4 {
        let nsq: f64 = 0.0;
        let idx: usize = 0;
        while (idx < 4) { nsq = nsq + v[idx] * v[idx]; idx = idx + 1; }
        let nrm = na_sqrt(nsq);
        let ax: [4]f64 = [0.0, 0.0, 0.0, 0.0];
        if (nrm > NA_EPSILON) {
            let k: usize = 0;
            while (k < 4) { ax[k] = v[k] / nrm; k = k + 1; }
        }
        return Householder4{ axis: ax };
    }

    /// Reflect an `4`-element vector `x` (`x - 2 * (v . x) * v`).
    pub fn reflect_vec(x: [4]f64): [4]f64 {
        let d: f64 = 0.0;
        let idx: usize = 0;
        while (idx < 4) { d = d + _.axis[idx] * x[idx]; idx = idx + 1; }
        let factor = 2.0 * d;
        let out: [4]f64 = [0.0, 0.0, 0.0, 0.0];
        let k: usize = 0;
        while (k < 4) { out[k] = x[k] - factor * _.axis[k]; k = k + 1; }
        return out;
    }

    /// Materialize the `4x4` column-major reflection matrix `I - 2 * v * v^T`.
    pub fn to_matrix_buf(): [16]f64 {
        let out: [16]f64 = [0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0];
        let c: usize = 0;
        while (c < 4) {
            let r: usize = 0;
            while (r < 4) {
                let eye_v: f64 = if (r == c) { 1.0 } else { 0.0 };
                out[r + c * 4] = eye_v - 2.0 * _.axis[r] * _.axis[c];
                r = r + 1;
            }
            c = c + 1;
        }
        return out;
    }
}

/// Static 2x2 lower-triangular matrix (`LowerTriangular2`).
@[Copy, Clone, Debug, PartialEq]
pub struct LowerTriangular2 {
    /// Column-major lower-triangular storage.
    pub data: [4]f64;

    /// Zero lower-triangular 2x2 matrix.
    pub static fn zeros(): LowerTriangular2 {
        let d: [4]f64 = [0.0, 0.0, 0.0, 0.0];
        return LowerTriangular2{ data: d };
    }

    /// Identity lower-triangular 2x2 matrix.
    pub static fn identity(): LowerTriangular2 {
        let m = LowerTriangular2.zeros();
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

/// Static 2x2 upper-triangular matrix (`UpperTriangular2`).
@[Copy, Clone, Debug, PartialEq]
pub struct UpperTriangular2 {
    /// Column-major upper-triangular storage.
    pub data: [4]f64;

    /// Zero upper-triangular 2x2 matrix.
    pub static fn zeros(): UpperTriangular2 {
        let d: [4]f64 = [0.0, 0.0, 0.0, 0.0];
        return UpperTriangular2{ data: d };
    }

    /// Identity upper-triangular 2x2 matrix.
    pub static fn identity(): UpperTriangular2 {
        let m = UpperTriangular2.zeros();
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


/// Static 3x3 lower-triangular matrix (`LowerTriangular3`).
@[Copy, Clone, Debug, PartialEq]
pub struct LowerTriangular3 {
    /// Column-major lower-triangular storage.
    pub data: [9]f64;

    /// Zero lower-triangular 3x3 matrix.
    pub static fn zeros(): LowerTriangular3 {
        let d: [9]f64 = [0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0];
        return LowerTriangular3{ data: d };
    }

    /// Identity lower-triangular 3x3 matrix.
    pub static fn identity(): LowerTriangular3 {
        let m = LowerTriangular3.zeros();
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

/// Static 3x3 upper-triangular matrix (`UpperTriangular3`).
@[Copy, Clone, Debug, PartialEq]
pub struct UpperTriangular3 {
    /// Column-major upper-triangular storage.
    pub data: [9]f64;

    /// Zero upper-triangular 3x3 matrix.
    pub static fn zeros(): UpperTriangular3 {
        let d: [9]f64 = [0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0];
        return UpperTriangular3{ data: d };
    }

    /// Identity upper-triangular 3x3 matrix.
    pub static fn identity(): UpperTriangular3 {
        let m = UpperTriangular3.zeros();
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


/// Static 4x4 lower-triangular matrix (`LowerTriangular4`).
@[Copy, Clone, Debug, PartialEq]
pub struct LowerTriangular4 {
    /// Column-major lower-triangular storage.
    pub data: [16]f64;

    /// Zero lower-triangular 4x4 matrix.
    pub static fn zeros(): LowerTriangular4 {
        let d: [16]f64 = [0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0];
        return LowerTriangular4{ data: d };
    }

    /// Identity lower-triangular 4x4 matrix.
    pub static fn identity(): LowerTriangular4 {
        let m = LowerTriangular4.zeros();
        let d: usize = 0;
        while (d < 4) { m.data[d + d * 4] = 1.0; d = d + 1; }
        return m;
    }

    /// Read entry at `(r, c)` (`0.0` above diagonal).
    pub fn get(r: usize, c: usize): f64 {
        if (r < 4 && c <= r) { return _.data[r + c * 4]; }
        return 0.0;
    }

    /// Write entry at `(r, c)` if `r >= c`.
    pub fn set(*_, r: usize, c: usize, val: f64) {
        if (r < 4 && c <= r) { _.data[r + c * 4] = val; }
    }

    /// Determinant `prod(L_kk)`.
    pub fn determinant(): f64 {
        let prod: f64 = 1.0;
        let k: usize = 0;
        while (k < 4) { prod = prod * _.data[k + k * 4]; k = k + 1; }
        return prod;
    }

    /// Forward-substitution solve `L * x = b`.
    pub fn solve_vec_buf(b: [4]f64): ([4]f64)? {
        let x: [4]f64 = [0.0, 0.0, 0.0, 0.0];
        let r: usize = 0;
        while (r < 4) {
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

/// Static 4x4 upper-triangular matrix (`UpperTriangular4`).
@[Copy, Clone, Debug, PartialEq]
pub struct UpperTriangular4 {
    /// Column-major upper-triangular storage.
    pub data: [16]f64;

    /// Zero upper-triangular 4x4 matrix.
    pub static fn zeros(): UpperTriangular4 {
        let d: [16]f64 = [0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0];
        return UpperTriangular4{ data: d };
    }

    /// Identity upper-triangular 4x4 matrix.
    pub static fn identity(): UpperTriangular4 {
        let m = UpperTriangular4.zeros();
        let d: usize = 0;
        while (d < 4) { m.data[d + d * 4] = 1.0; d = d + 1; }
        return m;
    }

    /// Read entry at `(r, c)` (`0.0` below diagonal).
    pub fn get(r: usize, c: usize): f64 {
        if (c < 4 && r <= c) { return _.data[r + c * 4]; }
        return 0.0;
    }

    /// Write entry at `(r, c)` if `r <= c`.
    pub fn set(*_, r: usize, c: usize, val: f64) {
        if (c < 4 && r <= c) { _.data[r + c * 4] = val; }
    }

    /// Determinant `prod(U_kk)`.
    pub fn determinant(): f64 {
        let prod: f64 = 1.0;
        let k: usize = 0;
        while (k < 4) { prod = prod * _.data[k + k * 4]; k = k + 1; }
        return prod;
    }

    /// Back-substitution solve `U * x = b`.
    pub fn solve_vec_buf(b: [4]f64): ([4]f64)? {
        let x: [4]f64 = [0.0, 0.0, 0.0, 0.0];
        let rev: usize = 0;
        while (rev < 4) {
            let r = 4 - 1 - rev;
            let acc = b[r];
            let k = r + 1;
            while (k < 4) { acc = acc - _.get(r, k) * x[k]; k = k + 1; }
            let diag = _.get(r, r);
            if (na_abs(diag) <= NA_EPSILON) { return null; }
            x[r] = acc / diag;
            rev = rev + 1;
        }
        return x;
    }
}
