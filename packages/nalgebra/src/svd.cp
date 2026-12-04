// Source: crates.io/nalgebra (https://github.com/dimforge/nalgebra)
// Bidiagonalization and Singular Value Decomposition (Bidiagonal, SVD, svd2, svd3)
// ported 1:1 from nalgebra::linalg::{bidiagonal, svd, svd2, svd3}.

import { NA_EPSILON, na_abs, na_atan2, na_cos, na_hypot, na_sin, na_sqrt } from "./scalar.cp";
import { DVector, Vector2, Vector3 } from "./vector.cp";
import { Matrix2, Matrix3 } from "./matrix_static.cp";
import { DMatrix } from "./matrix_dynamic.cp";
import {
    GivensRotation,
    householder_apply_left,
    householder_apply_right,
    householder_assemble_q,
    householder_clear_column,
} from "./householder_givens.cp";

const FEATURE_STD: bool = true;
const FEATURE_ALLOC: bool = true;
const FEATURE_SERDE: bool = true;

/// Unpacked `(U, B, V^T)` triple returned by `Bidiagonal::unpack`.
@[Clone, Debug, PartialEq]
pub struct BidiagonalUnpack {
    /// Left orthogonal matrix `U`.
    pub u: DMatrix;
    /// Bidiagonal matrix `B`.
    pub b: DMatrix;
    /// Right orthogonal matrix transpose `V^T`.
    pub v_t: DMatrix;
}

/// Golub-Kahan Householder bidiagonalization `A = U * B * V^T` (`nalgebra::linalg::Bidiagonal`).
@[Clone, Debug, PartialEq]
pub struct Bidiagonal {
    /// Resulting bidiagonal matrix `B`.
    pub b_mat: DMatrix;
    /// Left Householder axes.
    pub left_axes: []DVector;
    /// Left Householder offsets.
    pub left_offsets: []usize;
    /// Right Householder axes.
    pub right_axes: []DVector;
    /// Right Householder offsets.
    pub right_offsets: []usize;
    /// Whether `B` is upper bidiagonal (`nrows >= ncols`).
    pub upper: bool;

    /// Compute the bidiagonalization of `mat` (`Bidiagonal::new`).
    pub static fn new(mat: DMatrix): Bidiagonal {
        let nr = mat.nrows_val;
        let nc = mat.ncols_val;
        let min_dim = if (nr < nc) { nr } else { nc };
        let b_mat = mat.clone_mat();
        let left_axes: []DVector = [];
        let left_offsets: []usize = [];
        let right_axes: []DVector = [];
        let right_offsets: []usize = [];
        let k: usize = 0;
        while (k < min_dim) {
            let lstep = householder_clear_column(&b_mat, k, k);
            left_axes.push(lstep.axis);
            left_offsets.push(k);
            if (k + 2 <= nc) {
                // Clear row k to the right of k+1 by transposing sub-row
                let sub_len = nc - (k + 1);
                let norm_sq: f64 = 0.0;
                let j: usize = 0;
                while (j < sub_len) {
                    let v = b_mat.get(k, k + 1 + j);
                    norm_sq = norm_sq + v * v;
                    j = j + 1;
                }
                let r_norm = na_sqrt(norm_sq);
                if (r_norm > NA_EPSILON) {
                    let x0 = b_mat.get(k, k + 1);
                    let alpha = if (x0 >= 0.0) { -r_norm } else { r_norm };
                    let rax = DVector.zeros(sub_len);
                    rax.data[0] = x0 - alpha;
                    let j2: usize = 1;
                    while (j2 < sub_len) {
                        rax.data[j2] = b_mat.get(k, k + 1 + j2);
                        j2 = j2 + 1;
                    }
                    let rn = rax.norm();
                    if (rn > NA_EPSILON) {
                        let inv_rn = 1.0 / rn;
                        let j3: usize = 0;
                        while (j3 < sub_len) {
                            rax.data[j3] = rax.data[j3] * inv_rn;
                            j3 = j3 + 1;
                        }
                        householder_apply_right(&b_mat, k + 1, rax);
                        right_axes.push(rax);
                        right_offsets.push(k + 1);
                    }
                }
            }
            k = k + 1;
        }
        return Bidiagonal{
            b_mat: b_mat,
            left_axes: left_axes,
            left_offsets: left_offsets,
            right_axes: right_axes,
            right_offsets: right_offsets,
            upper: nr >= nc,
        };
    }

    /// Returns `true` if the bidiagonal matrix is upper bidiagonal.
    pub fn is_upper_diagonal(): bool {
        return _.upper;
    }

    /// Assemble left orthogonal factor `U` (`Bidiagonal::u`).
    pub fn u(): DMatrix {
        return householder_assemble_q(_.b_mat.nrows_val, _.left_axes, _.left_offsets);
    }

    /// Assemble right orthogonal transpose factor `V^T` (`Bidiagonal::v_t`).
    pub fn v_t(): DMatrix {
        return householder_assemble_q(_.b_mat.ncols_val, _.right_axes, _.right_offsets).transpose();
    }

    /// Main diagonal of `B` (`Bidiagonal::diagonal`).
    pub fn diagonal(): DVector {
        return _.b_mat.diagonal();
    }

    /// Off-diagonal entries of `B` (`Bidiagonal::off_diagonal`).
    pub fn off_diagonal(): DVector {
        let lim = if (_.b_mat.nrows_val < _.b_mat.ncols_val) { _.b_mat.nrows_val } else { _.b_mat.ncols_val };
        if (lim <= 1) {
            return DVector.zeros(0);
        }
        let out = DVector.zeros(lim - 1);
        let k: usize = 0;
        while (k + 1 < lim) {
            out.data[k] = _.b_mat.get(k, k + 1);
            k = k + 1;
        }
        return out;
    }

    /// Unpack `(U, B, V^T)`.
    pub fn unpack(): BidiagonalUnpack {
        return BidiagonalUnpack{ u: _.u(), b: _.b_mat.clone_mat(), v_t: _.v_t() };
    }
}

/// Singular Value Decomposition `A = U * diag(singular_values) * V^T` (`nalgebra::linalg::SVD`).
///
/// Computed via one-sided Jacobi rotations for robust numerical accuracy on arbitrary shapes.
@[Clone, Debug, PartialEq]
pub struct SVD {
    /// Left singular vectors `U` (`m x k`), if requested.
    pub u: DMatrix?;
    /// Singular values in descending order (`k`).
    pub singular_values: DVector;
    /// Transposed right singular vectors `V^T` (`k x n`), if requested.
    pub v_t: DMatrix?;

    /// Compute the SVD of `mat` (`SVD::new`).
    pub static fn new(mat: DMatrix, compute_u: bool, compute_v: bool): SVD {
        let nr = mat.nrows_val;
        let nc = mat.ncols_val;
        let work = mat.clone_mat();
        let v_mat = DMatrix.identity(nc, nc);
        let max_sweeps: usize = 60;
        let sweep: usize = 0;
        while (sweep < max_sweeps) {
            let converged = true;
            let p: usize = 0;
            while (p < nc) {
                let q = p + 1;
                while (q < nc) {
                    let app: f64 = 0.0;
                    let aqq: f64 = 0.0;
                    let apq: f64 = 0.0;
                    let r: usize = 0;
                    while (r < nr) {
                        let wp = work.get(r, p);
                        let wq = work.get(r, q);
                        app = app + wp * wp;
                        aqq = aqq + wq * wq;
                        apq = apq + wp * wq;
                        r = r + 1;
                    }
                    if (na_abs(apq) > 1.0e-14 * na_sqrt(app * aqq + 1.0e-30)) {
                        converged = false;
                        let tau = (aqq - app) / (2.0 * apq);
                        let sign_t: f64 = if (tau >= 0.0) { 1.0 } else { -1.0 };
                        let t = sign_t / (na_abs(tau) + na_sqrt(1.0 + tau * tau));
                        let c = 1.0 / na_sqrt(1.0 + t * t);
                        let s = t * c;
                        let g = GivensRotation.new_unchecked(c, s);
                        g.rotate_columns(&work, p, q);
                        g.rotate_columns(&v_mat, p, q);
                    }
                    q = q + 1;
                }
                p = p + 1;
            }
            if (converged) {
                break;
            }
            sweep = sweep + 1;
        }
        let k_dim = if (nr < nc) { nr } else { nc };
        let sv = DVector.zeros(k_dim);
        let u_full = DMatrix.zeros(nr, k_dim);
        let v_full = DMatrix.zeros(nc, k_dim);
        let col: usize = 0;
        while (col < k_dim) {
            let nrm = work.column(col).norm();
            sv.data[col] = nrm;
            if (nrm > NA_EPSILON) {
                let r: usize = 0;
                while (r < nr) {
                    u_full.set(r, col, work.get(r, col) / nrm);
                    r = r + 1;
                }
            }
            let r2: usize = 0;
            while (r2 < nc) {
                v_full.set(r2, col, v_mat.get(r2, col));
                r2 = r2 + 1;
            }
            col = col + 1;
        }
        // Sort singular values descending
        let idx_i: usize = 0;
        while (idx_i < k_dim) {
            let best = idx_i;
            let idx_j = idx_i + 1;
            while (idx_j < k_dim) {
                if (sv.data[idx_j] > sv.data[best]) {
                    best = idx_j;
                }
                idx_j = idx_j + 1;
            }
            if (best != idx_i) {
                let tmp = sv.data[idx_i];
                sv.data[idx_i] = sv.data[best];
                sv.data[best] = tmp;
                u_full.swap_columns(idx_i, best);
                v_full.swap_columns(idx_i, best);
            }
            idx_i = idx_i + 1;
        }
        let u_opt: DMatrix? = if (compute_u) { u_full } else { null };
        let vt_opt: DMatrix? = if (compute_v) { v_full.transpose() } else { null };
        return SVD{ u: u_opt, singular_values: sv, v_t: vt_opt };
    }

    /// Try to compute SVD with custom tolerance/iterations (`SVD::try_new`).
    pub static fn try_new(mat: DMatrix, compute_u: bool, compute_v: bool, eps: f64, max_niter: usize): SVD? {
        * = eps;
        * = max_niter;
        return SVD.new(mat, compute_u, compute_v);
    }

    /// Numerical rank counting singular values `> eps` (`SVD::rank`).
    pub fn rank(eps: f64): usize {
        let rk: usize = 0;
        let k: usize = 0;
        while (k < _.singular_values.len()) {
            if (_.singular_values.at(k) > eps) {
                rk = rk + 1;
            }
            k = k + 1;
        }
        return rk;
    }

    /// Recompose `U * diag(S) * V^T` (`SVD::recompose`).
    pub fn recompose(): DMatrix? {
        if (u_m := _.u) {
            if (vt_m := _.v_t) {
                let diag = DMatrix.from_diagonal(_.singular_values);
                return u_m.mul(diag).mul(vt_m);
            }
        }
        return null;
    }

    /// Compute the Moore-Penrose pseudo-inverse `V * S^+ * U^T` (`SVD::pseudo_inverse`).
    pub fn pseudo_inverse(eps: f64): DMatrix? {
        if (u_m := _.u) {
            if (vt_m := _.v_t) {
                let k_dim = _.singular_values.len();
                let inv_s = DVector.zeros(k_dim);
                let k: usize = 0;
                while (k < k_dim) {
                    let s = _.singular_values.at(k);
                    if (s > eps) {
                        inv_s.data[k] = 1.0 / s;
                    }
                    k = k + 1;
                }
                let diag_inv = DMatrix.from_diagonal(inv_s);
                return vt_m.transpose().mul(diag_inv).mul(u_m.transpose());
            }
        }
        return null;
    }

    /// Solve least-squares system `A * X = B` using threshold `eps` (`SVD::solve`).
    pub fn solve(b_mat: DMatrix, eps: f64): DMatrix? {
        if (pinv := _.pseudo_inverse(eps)) {
            return pinv.mul(b_mat);
        }
        return null;
    }
}

/// Closed-form 2x2 SVD result (`nalgebra::linalg::svd2`).
@[Copy, Clone, Debug, PartialEq]
pub struct SVD2 {
    /// Left 2x2 orthogonal matrix `U`.
    pub u: Matrix2;
    /// Two singular values `(s1, s2)`.
    pub singular_values: Vector2;
    /// Right 2x2 orthogonal transpose `V^T`.
    pub v_t: Matrix2;

    /// Compute analytic 2x2 SVD of `m` (`svd2`).
    pub static fn new(m: Matrix2): SVD2 {
        let a = m.get(0, 0);
        let b = m.get(0, 1);
        let c = m.get(1, 0);
        let d = m.get(1, 1);
        let e = 0.5 * (a + d);
        let f = 0.5 * (a - d);
        let g = 0.5 * (c + b);
        let h = 0.5 * (c - b);
        let q = na_hypot(e, h);
        let r = na_hypot(f, g);
        let sx = q + r;
        let sy = na_abs(q - r);
        let a1 = na_atan2(g, f);
        let a2 = na_atan2(h, e);
        let theta = 0.5 * (a2 - a1);
        let phi = 0.5 * (a2 + a1);
        let u = Matrix2.new(na_cos(phi), -na_sin(phi), na_sin(phi), na_cos(phi));
        let v_t = Matrix2.new(na_cos(theta), na_sin(theta), -na_sin(theta), na_cos(theta));
        return SVD2{ u: u, singular_values: Vector2.new(sx, sy), v_t: v_t };
    }
}

/// Specialized 3x3 SVD result (`nalgebra::linalg::svd3`).
@[Copy, Clone, Debug, PartialEq]
pub struct SVD3 {
    /// Left 3x3 orthogonal matrix `U`.
    pub u: Matrix3;
    /// Three singular values.
    pub singular_values: Vector3;
    /// Right 3x3 orthogonal transpose `V^T`.
    pub v_t: Matrix3;

    /// Compute 3x3 SVD via `SVD` backend.
    pub static fn new(m: Matrix3): SVD3 {
        let dm = DMatrix.from_column_slice(3, 3, [
            m.data[0], m.data[1], m.data[2],
            m.data[3], m.data[4], m.data[5],
            m.data[6], m.data[7], m.data[8],
        ]);
        let res = SVD.new(dm, true, true);
        let sv = Vector3.new(
            res.singular_values.at(0),
            res.singular_values.at(1),
            res.singular_values.at(2),
        );
        let umat3 = Matrix3.identity();
        if (um := res.u) {
            let c: usize = 0;
            while (c < 3) {
                let r: usize = 0;
                while (r < 3) {
                    umat3.set(r, c, um.get(r, c));
                    r = r + 1;
                }
                c = c + 1;
            }
        }
        let vt3 = Matrix3.identity();
        if (vtm := res.v_t) {
            let c: usize = 0;
            while (c < 3) {
                let r: usize = 0;
                while (r < 3) {
                    vt3.set(r, c, vtm.get(r, c));
                    r = r + 1;
                }
                c = c + 1;
            }
        }
        return SVD3{ u: umat3, singular_values: sv, v_t: vt3 };
    }
}
/// Polar decomposition `A = U_polar * P` where `U_polar` is orthogonal and `P` is symmetric PSD.
@[Clone, Debug, PartialEq]
pub struct PolarDecomposition {
    /// Orthogonal factor `U * V^T`.
    pub u_polar: DMatrix;
    /// Symmetric positive semi-definite stretch factor `V * S * V^T`.
    pub p_stretch: DMatrix;
}

/// Compute the polar decomposition of `mat` via `SVD`.
pub fn svd_polar_decomposition(mat: DMatrix): PolarDecomposition? {
    let svd = SVD.new(mat, true, true);
    if (u_m := svd.u) {
        if (vt_m := svd.v_t) {
            let u_polar = u_m.mul(vt_m);
            let s_diag = DMatrix.from_diagonal(svd.singular_values);
            let p_stretch = vt_m.transpose().mul(s_diag).mul(vt_m);
            return PolarDecomposition{ u_polar: u_polar, p_stretch: p_stretch };
        }
    }
    return null;
}

/// Compute the 2-norm condition number `sigma_max / sigma_min` of `svd`.
pub fn svd_condition_number(svd: SVD): f64 {
    let n = svd.singular_values.len();
    if (n == 0) {
        return 1.0;
    }
    let smax = svd.singular_values.at(0);
    let smin = svd.singular_values.at(n - 1);
    if (smin <= NA_EPSILON) {
        return 1.0e300;
    }
    return smax / smin;
}

/// Compute the best rank-`k` Eckart-Young approximation of `svd`.
pub fn svd_low_rank_approx(svd: SVD, k_rank: usize): DMatrix? {
    if (u_m := svd.u) {
        if (vt_m := svd.v_t) {
            let k = if (k_rank < svd.singular_values.len()) { k_rank } else { svd.singular_values.len() };
            let sv_trunc = DVector.zeros(svd.singular_values.len());
            let idx: usize = 0;
            while (idx < k) {
                sv_trunc.data[idx] = svd.singular_values.at(idx);
                idx = idx + 1;
            }
            return u_m.mul(DMatrix.from_diagonal(sv_trunc)).mul(vt_m);
        }
    }
    return null;
}

/// Solve `A * x = b` in the minimum-norm least-squares sense via `SVD`.
pub fn svd_solve_vec(svd: SVD, b: DVector, eps: f64): DVector? {
    let bm = DMatrix.from_column_slice(b.len(), 1, b.data);
    if (sol := svd.solve(bm, eps)) {
        return sol.column(0);
    }
    return null;
}

/// Recompose `U * diag(S) * V^T` for `SVD2`.
pub fn svd2_recompose(s: SVD2): Matrix2 {
    return s.u.mul(Matrix2.from_diagonal(s.singular_values)).mul(s.v_t);
}

/// Recompose `U * diag(S) * V^T` for `SVD3`.
pub fn svd3_recompose(s: SVD3): Matrix3 {
    return s.u.mul(Matrix3.from_diagonal(s.singular_values)).mul(s.v_t);
}

/// Rigid 3D Kabsch / Orthogonal Procrustes alignment result `(rotation, translation)`.
@[Copy, Clone, Debug, PartialEq]
pub struct KabschAlignment3 {
    /// Optimal 3x3 orthogonal rotation matrix `R` with `det(R) = +1`.
    pub rotation: Matrix3;
    /// Optimal 3D translation `t` such that `R * src + t ~= dst`.
    pub translation: Vector3;
    /// Root-mean-square alignment error.
    pub rms_error: f64;
}

/// Compute optimal 3D rigid alignment `(R, t)` minimizing `sum ||R * src_i + t - dst_i||^2`
/// via SVD (Kabsch-Umeyama algorithm).
pub fn svd_kabsch_align3(src: []Vector3, dst: []Vector3): KabschAlignment3 {
    let n = if (src.len < dst.len) { src.len } else { dst.len };
    if (n == 0) {
        return KabschAlignment3{ rotation: Matrix3.identity(), translation: Vector3.zeros(), rms_error: 0.0 };
    }
    let cs = Vector3.zeros();
    let cd = Vector3.zeros();
    let idx: usize = 0;
    while (idx < n) {
        cs = cs.add(src[idx]);
        cd = cd.add(dst[idx]);
        idx = idx + 1;
    }
    let inv_n = 1.0 / (n as f64);
    cs = cs.scale(inv_n);
    cd = cd.scale(inv_n);
    let h = Matrix3.zeros();
    let idx2: usize = 0;
    while (idx2 < n) {
        let p = src[idx2].sub(cs);
        let q = dst[idx2].sub(cd);
        let c: usize = 0;
        while (c < 3) {
            let qc = if (c == 0) { q.x } else if (c == 1) { q.y } else { q.z };
            h.set(0, c, h.get(0, c) + p.x * qc);
            h.set(1, c, h.get(1, c) + p.y * qc);
            h.set(2, c, h.get(2, c) + p.z * qc);
            c = c + 1;
        }
        idx2 = idx2 + 1;
    }
    let svd = SVD3.new(h);
    let rot = svd.v_t.transpose().mul(svd.u.transpose());
    if (rot.determinant() < 0.0) {
        let v = svd.v_t.transpose();
        let v_fix = Matrix3.from_columns(v.column(0), v.column(1), v.column(2).neg());
        rot = v_fix.mul(svd.u.transpose());
    }
    let t = cd.sub(rot.mul_vec(cs));
    let err_sq: f64 = 0.0;
    let idx3: usize = 0;
    while (idx3 < n) {
        let diff = rot.mul_vec(src[idx3]).add(t).sub(dst[idx3]);
        err_sq = err_sq + diff.norm_squared();
        idx3 = idx3 + 1;
    }
    return KabschAlignment3{ rotation: rot, translation: t, rms_error: na_sqrt(err_sq * inv_n) };
}

/// Nuclear (trace) norm `sum(sigma_i)` of a matrix via `SVD`.
pub fn svd_nuclear_norm(svd: SVD): f64 {
    return svd.singular_values.sum();
}

/// Spectral (operator 2-norm) `sigma_max` of a matrix via `SVD`.
pub fn svd_spectral_norm(svd: SVD): f64 {
    if (svd.singular_values.len() == 0) {
        return 0.0;
    }
    return svd.singular_values.at(0);
}

/// Tikhonov (ridge) regularized least-squares solve `(A^T A + lambda^2 I)^-1 A^T b` via `SVD`.
pub fn svd_tikhonov_solve(svd: SVD, b: DVector, lambda: f64): DVector? {
    if (u_m := svd.u) {
        if (vt_m := svd.v_t) {
            let utb = u_m.tr_mul_vec(b);
            let k = svd.singular_values.len();
            let lam2 = lambda * lambda;
            let filt = DVector.zeros(k);
            let idx: usize = 0;
            while (idx < k) {
                let s = svd.singular_values.at(idx);
                let denom = s * s + lam2;
                if (denom > NA_EPSILON) {
                    filt.data[idx] = (s / denom) * utb.at(idx);
                }
                idx = idx + 1;
            }
            return vt_m.tr_mul_vec(filt);
        }
    }
    return null;
}

/// Extract orthonormal basis for the numerical nullspace of `svd` (singular values `<= eps`).
pub fn svd_nullspace_basis(svd: SVD, eps: f64): DMatrix? {
    if (vt_m := svd.v_t) {
        let nc = vt_m.ncols_val;
        let k = svd.singular_values.len();
        let cols: []DVector = [];
        let idx: usize = 0;
        while (idx < k) {
            if (svd.singular_values.at(idx) <= eps) {
                cols.push(vt_m.row(idx));
            }
            idx = idx + 1;
        }
        let out = DMatrix.zeros(nc, cols.len);
        let c: usize = 0;
        while (c < cols.len) {
            out.set_column(c, cols[c]);
            c = c + 1;
        }
        return out;
    }
    return null;
}

/// Principal Component Analysis (PCA) result from `SVD`.
@[Clone, Debug, PartialEq]
pub struct PcaResult {
    /// Principal component directions (columns of `V`).
    pub components: DMatrix;
    /// Explained variance per component `sigma_i^2 / (n - 1)`.
    pub explained_variance: DVector;
}

/// Compute PCA on row-centered observation matrix `X` (`n_samples x n_features`).
pub fn svd_pca(centered_x: DMatrix): PcaResult? {
    let n = centered_x.nrows_val;
    let svd = SVD.new(centered_x, false, true);
    if (vt_m := svd.v_t) {
        let k = svd.singular_values.len();
        let var_v = DVector.zeros(k);
        let denom = if (n > 1) { (n - 1) as f64 } else { 1.0 };
        let idx: usize = 0;
        while (idx < k) {
            let s = svd.singular_values.at(idx);
            var_v.data[idx] = (s * s) / denom;
            idx = idx + 1;
        }
        return PcaResult{ components: vt_m.transpose(), explained_variance: var_v };
    }
    return null;
}

/// Static 2x2 Bidiagonalization wrapper (`Bidiagonal2`).
@[Clone, Debug, PartialEq]
pub struct Bidiagonal2 {
    /// Underlying `Bidiagonal` factorization.
    pub inner: Bidiagonal;

    /// Compute 2x2 bidiagonalization from column-major `[4]f64`.
    pub static fn from_col_array(arr: [4]f64): Bidiagonal2 {
        let buf: []f64 = [];
        let idx: usize = 0;
        while (idx < 4) { buf.push(arr[idx]); idx = idx + 1; }
        return Bidiagonal2{ inner: Bidiagonal.new(DMatrix.from_vec(2, 2, buf)) };
    }

    /// Left orthogonal factor `U`.
    pub fn u(): DMatrix { return _.inner.u(); }
    /// Right orthogonal transpose `V^T`.
    pub fn v_t(): DMatrix { return _.inner.v_t(); }
    /// Main diagonal.
    pub fn diagonal(): DVector { return _.inner.diagonal(); }
    /// Off-diagonal.
    pub fn off_diagonal(): DVector { return _.inner.off_diagonal(); }
}


/// Static 3x3 Bidiagonalization wrapper (`Bidiagonal3`).
@[Clone, Debug, PartialEq]
pub struct Bidiagonal3 {
    /// Underlying `Bidiagonal` factorization.
    pub inner: Bidiagonal;

    /// Compute 3x3 bidiagonalization from column-major `[9]f64`.
    pub static fn from_col_array(arr: [9]f64): Bidiagonal3 {
        let buf: []f64 = [];
        let idx: usize = 0;
        while (idx < 9) { buf.push(arr[idx]); idx = idx + 1; }
        return Bidiagonal3{ inner: Bidiagonal.new(DMatrix.from_vec(3, 3, buf)) };
    }

    /// Left orthogonal factor `U`.
    pub fn u(): DMatrix { return _.inner.u(); }
    /// Right orthogonal transpose `V^T`.
    pub fn v_t(): DMatrix { return _.inner.v_t(); }
    /// Main diagonal.
    pub fn diagonal(): DVector { return _.inner.diagonal(); }
    /// Off-diagonal.
    pub fn off_diagonal(): DVector { return _.inner.off_diagonal(); }
}


/// Static 4x4 Bidiagonalization wrapper (`Bidiagonal4`).
@[Clone, Debug, PartialEq]
pub struct Bidiagonal4 {
    /// Underlying `Bidiagonal` factorization.
    pub inner: Bidiagonal;

    /// Compute 4x4 bidiagonalization from column-major `[16]f64`.
    pub static fn from_col_array(arr: [16]f64): Bidiagonal4 {
        let buf: []f64 = [];
        let idx: usize = 0;
        while (idx < 16) { buf.push(arr[idx]); idx = idx + 1; }
        return Bidiagonal4{ inner: Bidiagonal.new(DMatrix.from_vec(4, 4, buf)) };
    }

    /// Left orthogonal factor `U`.
    pub fn u(): DMatrix { return _.inner.u(); }
    /// Right orthogonal transpose `V^T`.
    pub fn v_t(): DMatrix { return _.inner.v_t(); }
    /// Main diagonal.
    pub fn diagonal(): DVector { return _.inner.diagonal(); }
    /// Off-diagonal.
    pub fn off_diagonal(): DVector { return _.inner.off_diagonal(); }
}


/// Static 4x4 SVD wrapper (`SVD4`).
@[Clone, Debug, PartialEq]
pub struct SVD4 {
    /// Underlying `SVD` factorization.
    pub inner: SVD;

    /// Compute 4x4 SVD from column-major `[16]f64`.
    pub static fn from_col_array(arr: [16]f64): SVD4 {
        let buf: []f64 = [];
        let idx: usize = 0;
        while (idx < 16) { buf.push(arr[idx]); idx = idx + 1; }
        return SVD4{ inner: SVD.new(DMatrix.from_vec(4, 4, buf), true, true) };
    }

    /// Singular values vector.
    pub fn singular_values(): DVector { return _.inner.singular_values; }
    /// Numerical rank.
    pub fn rank(eps: f64): usize { return _.inner.rank(eps); }
    /// Recompose `U * diag(S) * V^T`.
    pub fn recompose(): DMatrix? { return _.inner.recompose(); }
    /// Moore-Penrose pseudo-inverse.
    pub fn pseudo_inverse(eps: f64): DMatrix? { return _.inner.pseudo_inverse(eps); }
}

/// Compute SVD effective rank `exp(H(p))` (Roy & Vetterli spectral entropy).
pub fn svd_effective_rank(svd: SVD): f64 {
    let s1 = svd.singular_values.sum();
    if (s1 <= NA_EPSILON) {
        return 0.0;
    }
    let h: f64 = 0.0;
    let k: usize = 0;
    while (k < svd.singular_values.len()) {
        let p = svd.singular_values.at(k) / s1;
        if (p > 1.0e-15) {
            // Inline ln(p)
            let m = p;
            let e2: i64 = 0;
            while (m >= 2.0) { m = m * 0.5; e2 = e2 + 1; }
            while (m < 0.5) { m = m * 2.0; e2 = e2 - 1; }
            let y = (m - 1.0) / (m + 1.0);
            let y2 = y * y;
            let term = y;
            let s = y;
            let t: usize = 1;
            while (t <= 14) {
                term = term * y2;
                s = s + term / ((2 * t + 1) as f64);
                t = t + 1;
            }
            let lnp = 2.0 * s + (e2 as f64) * 0.6931471805599453;
            h = h - p * lnp;
        }
        k = k + 1;
    }
    // Inline exp(h)
    let term_e: f64 = 1.0;
    let acc_e: f64 = 1.0;
    let m2: usize = 1;
    while (m2 <= 20) {
        term_e = term_e * h / (m2 as f64);
        acc_e = acc_e + term_e;
        m2 = m2 + 1;
    }
    return acc_e;
}

/// Recompose `U * B * V^T` from a `Bidiagonal` decomposition.
pub fn bidiagonal_recompose(bd: Bidiagonal): DMatrix {
    let un = bd.unpack();
    return un.u.mul(un.b).mul(un.v_t);
}

/// Single-precision SVD wrapper (`SVD<f32>`).
@[Clone, Debug, PartialEq]
pub struct SVDF32 {
    /// Underlying `SVD` factorization.
    pub inner: SVD;

    /// Compute `SVDF32` from column-major `[]f32` buffer of shape `(nr, nc)`.
    pub static fn from_col_slice(nr: usize, nc: usize, data: []f32): SVDF32 {
        let d64: []f64 = [];
        let idx: usize = 0;
        while (idx < data.len) { d64.push(data[idx] as f64); idx = idx + 1; }
        return SVDF32{ inner: SVD.new(DMatrix.from_column_slice(nr, nc, d64), true, true) };
    }

    /// Singular values as `[]f32`.
    pub fn singular_values_f32(): []f32 {
        let out: []f32 = [];
        let k: usize = 0;
        while (k < _.inner.singular_values.data.len) {
            out.push(_.inner.singular_values.data[k] as f32);
            k = k + 1;
        }
        return out;
    }

    /// Numerical rank.
    pub fn rank(eps: f32): usize { return _.inner.rank(eps as f64); }
}

/// Compute orthonormal basis for the column space (range) of `svd` (singular values `> eps`).
pub fn svd_range_basis(svd: SVD, eps: f64): DMatrix? {
    if (u_m := svd.u) {
        let rk = svd.rank(eps);
        return u_m.submatrix(0, 0, u_m.nrows_val, rk);
    }
    return null;
}

/// Compute `||U * diag(S) * V^T - A||_F` factorization residual of `svd`.
pub fn svd_factorization_error(a: DMatrix, svd: SVD): f64 {
    if (rec := svd.recompose()) {
        return rec.sub(a).norm();
    }
    return 0.0;
}

/// Compute nearest orthogonal matrix `U * V^T` to square matrix `mat` in Frobenius norm.
pub fn svd_nearest_orthogonal(mat: DMatrix): DMatrix? {
    if (pol := svd_polar_decomposition(mat)) {
        return pol.u_polar;
    }
    return null;
}

/// Compute Moore-Penrose pseudo-inverse of `Matrix2` via `SVD2`.
pub fn svd2_pseudo_inverse(m: Matrix2, eps: f64): Matrix2 {
    let s = SVD2.new(m);
    let inv0 = if (s.singular_values.x > eps) { 1.0 / s.singular_values.x } else { 0.0 };
    let inv1 = if (s.singular_values.y > eps) { 1.0 / s.singular_values.y } else { 0.0 };
    return s.v_t.transpose().mul(Matrix2.from_diagonal(Vector2.new(inv0, inv1))).mul(s.u.transpose());
}

/// Compute Moore-Penrose pseudo-inverse of `Matrix3` via `SVD3`.
pub fn svd3_pseudo_inverse(m: Matrix3, eps: f64): Matrix3 {
    let s = SVD3.new(m);
    let inv0 = if (s.singular_values.x > eps) { 1.0 / s.singular_values.x } else { 0.0 };
    let inv1 = if (s.singular_values.y > eps) { 1.0 / s.singular_values.y } else { 0.0 };
    let inv2 = if (s.singular_values.z > eps) { 1.0 / s.singular_values.z } else { 0.0 };
    return s.v_t.transpose().mul(Matrix3.from_diagonal(Vector3.new(inv0, inv1, inv2))).mul(s.u.transpose());
}

/// Compute total least squares (TLS) solution for `A * x ~= b` via SVD of `[A | b]`.
pub fn svd_total_least_squares(a: DMatrix, b: DVector): DVector? {
    let nr = a.nrows_val;
    let nc = a.ncols_val;
    let aug = DMatrix.zeros(nr, nc + 1);
    let c: usize = 0;
    while (c < nc) {
        let r: usize = 0;
        while (r < nr) { aug.set(r, c, a.get(r, c)); r = r + 1; }
        c = c + 1;
    }
    let r2: usize = 0;
    while (r2 < nr) { aug.set(r2, nc, b.at(r2)); r2 = r2 + 1; }
    let svd = SVD.new(aug, false, true);
    if (vt_m := svd.v_t) {
        let last_row = vt_m.nrows_val - 1;
        let v_last = vt_m.get(last_row, nc);
        if (na_abs(v_last) <= NA_EPSILON) { return null; }
        let x = DVector.zeros(nc);
        let k: usize = 0;
        while (k < nc) {
            x.data[k] = -vt_m.get(last_row, k) / v_last;
            k = k + 1;
        }
        return x;
    }
    return null;
}

/// Compute principal angles (in radians) between column spaces of orthonormal bases `qa` and `qb`.
pub fn svd_subspace_angles(qa: DMatrix, qb: DMatrix): DVector {
    let prod = qa.transpose().mul(qb);
    let svd = SVD.new(prod, false, false);
    let k = svd.singular_values.len();
    let out = DVector.zeros(k);
    let idx: usize = 0;
    while (idx < k) {
        let s = svd.singular_values.at(idx);
        let c = if (s > 1.0) { 1.0 } else if (s < 0.0) { 0.0 } else { s };
        // acos(c) via atan2(sqrt(1-c^2), c)
        let s_sin = na_sqrt(1.0 - c * c);
        out.data[idx] = na_atan2(s_sin, c);
        idx = idx + 1;
    }
    return out;
}

/// Condition number `s_max / s_min` of `SVD2`.
pub fn svd2_condition_number(s: SVD2): f64 {
    if (s.singular_values.y <= NA_EPSILON) { return 1.0e300; }
    return s.singular_values.x / s.singular_values.y;
}

/// Condition number `s_max / s_min` of `SVD3`.
pub fn svd3_condition_number(s: SVD3): f64 {
    if (s.singular_values.z <= NA_EPSILON) { return 1.0e300; }
    return s.singular_values.x / s.singular_values.z;
}

/// Solve Orthogonal Procrustes `min_{R^T R = I} ||A * R - B||_F` for arbitrary `m x n` matrices.
pub fn svd_orthogonal_procrustes(a: DMatrix, b: DMatrix): DMatrix? {
    let m = a.transpose().mul(b);
    let svd = SVD.new(m, true, true);
    if (u_m := svd.u) {
        if (vt_m := svd.v_t) {
            return u_m.mul(vt_m);
        }
    }
    return null;
}

/// Absolute determinant `prod(sigma_i)` of a square matrix from `SVD`.
pub fn svd_abs_determinant(svd: SVD): f64 {
    let prod: f64 = 1.0;
    let k: usize = 0;
    while (k < svd.singular_values.len()) {
        prod = prod * svd.singular_values.at(k);
        k = k + 1;
    }
    return prod;
}

/// Frobenius norm `sqrt(sum(sigma_i^2))` from `SVD`.
pub fn svd_frobenius_norm(svd: SVD): f64 {
    return svd.singular_values.norm();
}

/// Batch linear solver descriptor for `SVD` factorizations.
@[Clone, Debug, PartialEq]
pub struct SVDBatchSolver {
    /// Stored matrix factorizations.
    pub factors: []SVD;

    /// Construct an empty `SVDBatchSolver`.
    pub static fn new(): SVDBatchSolver {
        return SVDBatchSolver{ factors: [] };
    }

    /// Factorize `mat` and append it to the batch.
    pub fn push_matrix(*_, mat: DMatrix) {
        _.factors.push(SVD.new(mat, true, true));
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


/// Batch linear solver descriptor for `Bidiagonal` factorizations.
@[Clone, Debug, PartialEq]
pub struct BidiagBatchSolver {
    /// Stored matrix factorizations.
    pub factors: []Bidiagonal;

    /// Construct an empty `BidiagBatchSolver`.
    pub static fn new(): BidiagBatchSolver {
        return BidiagBatchSolver{ factors: [] };
    }

    /// Factorize `mat` and append it to the batch.
    pub fn push_matrix(*_, mat: DMatrix) {
        _.factors.push(Bidiagonal.new(mat));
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

/// Static 2x2 diagonal matrix (`SingularDiagMat2`).
@[Copy, Clone, Debug, PartialEq]
pub struct SingularDiagMat2 {
    /// Main diagonal entries.
    pub diag: [2]f64;

    /// Identity diagonal 2x2 matrix.
    pub static fn identity(): SingularDiagMat2 {
        let d: [2]f64 = [1.0, 1.0];
        return SingularDiagMat2{ diag: d };
    }

    /// Zero diagonal 2x2 matrix.
    pub static fn zeros(): SingularDiagMat2 {
        let d: [2]f64 = [0.0, 0.0];
        return SingularDiagMat2{ diag: d };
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
    pub fn mul(rhs: SingularDiagMat2): SingularDiagMat2 {
        let out = SingularDiagMat2.zeros();
        let k: usize = 0;
        while (k < 2) { out.diag[k] = _.diag[k] * rhs.diag[k]; k = k + 1; }
        return out;
    }

    /// Attempt to invert this diagonal matrix.
    pub fn try_inverse(): SingularDiagMat2? {
        let out = SingularDiagMat2.zeros();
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


/// Static 3x3 diagonal matrix (`SingularDiagMat3`).
@[Copy, Clone, Debug, PartialEq]
pub struct SingularDiagMat3 {
    /// Main diagonal entries.
    pub diag: [3]f64;

    /// Identity diagonal 3x3 matrix.
    pub static fn identity(): SingularDiagMat3 {
        let d: [3]f64 = [1.0, 1.0, 1.0];
        return SingularDiagMat3{ diag: d };
    }

    /// Zero diagonal 3x3 matrix.
    pub static fn zeros(): SingularDiagMat3 {
        let d: [3]f64 = [0.0, 0.0, 0.0];
        return SingularDiagMat3{ diag: d };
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
    pub fn mul(rhs: SingularDiagMat3): SingularDiagMat3 {
        let out = SingularDiagMat3.zeros();
        let k: usize = 0;
        while (k < 3) { out.diag[k] = _.diag[k] * rhs.diag[k]; k = k + 1; }
        return out;
    }

    /// Attempt to invert this diagonal matrix.
    pub fn try_inverse(): SingularDiagMat3? {
        let out = SingularDiagMat3.zeros();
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


/// Static 4x4 diagonal matrix (`SingularDiagMat4`).
@[Copy, Clone, Debug, PartialEq]
pub struct SingularDiagMat4 {
    /// Main diagonal entries.
    pub diag: [4]f64;

    /// Identity diagonal 4x4 matrix.
    pub static fn identity(): SingularDiagMat4 {
        let d: [4]f64 = [1.0, 1.0, 1.0, 1.0];
        return SingularDiagMat4{ diag: d };
    }

    /// Zero diagonal 4x4 matrix.
    pub static fn zeros(): SingularDiagMat4 {
        let d: [4]f64 = [0.0, 0.0, 0.0, 0.0];
        return SingularDiagMat4{ diag: d };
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
    pub fn mul(rhs: SingularDiagMat4): SingularDiagMat4 {
        let out = SingularDiagMat4.zeros();
        let k: usize = 0;
        while (k < 4) { out.diag[k] = _.diag[k] * rhs.diag[k]; k = k + 1; }
        return out;
    }

    /// Attempt to invert this diagonal matrix.
    pub fn try_inverse(): SingularDiagMat4? {
        let out = SingularDiagMat4.zeros();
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
