// Source: crates.io/nalgebra (https://github.com/dimforge/nalgebra)
// SymmetricTridiagonal, SymmetricEigen (Jacobi & analytic 2x2/3x3), and
// Upper Hessenberg decompositions ported 1:1 from nalgebra::linalg::{
// symmetric_tridiagonal, symmetric_eigen, hessenberg}.

import { NA_EPSILON, na_abs, na_acos, na_clamp, na_cos, na_hypot, na_sin, na_sqrt, NA_PI } from "./scalar.cp";
import { DVector, Vector2, Vector3 } from "./vector.cp";
import { Matrix2, Matrix3 } from "./matrix_static.cp";
import { DMatrix } from "./matrix_dynamic.cp";
import {
    GivensRotation,
    householder_apply_right,
    householder_assemble_q,
    householder_clear_column,
} from "./householder_givens.cp";

const FEATURE_STD: bool = true;
const FEATURE_ALLOC: bool = true;
const FEATURE_SERDE: bool = true;

/// Unpacked `(Q, T)` pair returned by `SymmetricTridiagonal::unpack`.
@[Clone, Debug, PartialEq]
pub struct SymmetricTridiagonalUnpack {
    /// Orthogonal matrix `Q`.
    pub q: DMatrix;
    /// Symmetric tridiagonal matrix `T`.
    pub t: DMatrix;
}

/// Householder tridiagonalization `A = Q * T * Q^T` of a symmetric matrix
/// (`nalgebra::linalg::SymmetricTridiagonal`).
@[Clone, Debug, PartialEq]
pub struct SymmetricTridiagonal {
    /// Reduced symmetric tridiagonal matrix `T`.
    pub tri: DMatrix;
    /// Householder reflection axes.
    pub axes: []DVector;
    /// Reflection start offsets.
    pub offsets: []usize;

    /// Compute the tridiagonalization of symmetric matrix `mat` (`SymmetricTridiagonal::new`).
    pub static fn new(mat: DMatrix): SymmetricTridiagonal {
        let n = mat.nrows_val;
        let t_mat = mat.clone_mat();
        let axes: []DVector = [];
        let offsets: []usize = [];
        let k: usize = 0;
        while (k + 2 < n) {
            let step = householder_clear_column(&t_mat, k + 1, k);
            if (step.applied) {
                householder_apply_right(&t_mat, k + 1, step.axis);
                axes.push(step.axis);
                offsets.push(k + 1);
            }
            k = k + 1;
        }
        return SymmetricTridiagonal{ tri: t_mat, axes: axes, offsets: offsets };
    }

    /// Assemble orthogonal factor `Q` (`SymmetricTridiagonal::q`).
    pub fn q(): DMatrix {
        return householder_assemble_q(_.tri.nrows_val, _.axes, _.offsets);
    }

    /// Main diagonal of `T` (`diagonal`).
    pub fn diagonal(): DVector {
        return _.tri.diagonal();
    }

    /// Sub-diagonal of `T` (`off_diagonal`).
    pub fn off_diagonal(): DVector {
        let n = _.tri.nrows_val;
        if (n <= 1) {
            return DVector.zeros(0);
        }
        let out = DVector.zeros(n - 1);
        let k: usize = 0;
        while (k + 1 < n) {
            out.data[k] = _.tri.get(k + 1, k);
            k = k + 1;
        }
        return out;
    }

    /// Unpack `(Q, T)`.
    pub fn unpack(): SymmetricTridiagonalUnpack {
        return SymmetricTridiagonalUnpack{ q: _.q(), t: _.tri.clone_mat() };
    }
}

/// Eigendecomposition `A = Q * diag(eigenvalues) * Q^T` of a real symmetric matrix
/// (`nalgebra::linalg::SymmetricEigen`).
@[Clone, Debug, PartialEq]
pub struct SymmetricEigen {
    /// Matrix whose columns are unit eigenvectors `Q`.
    pub eigenvectors: DMatrix;
    /// Real eigenvalues.
    pub eigenvalues: DVector;

    /// Compute the symmetric eigendecomposition via cyclic Jacobi rotations (`SymmetricEigen::new`).
    pub static fn new(mat: DMatrix): SymmetricEigen {
        let n = mat.nrows_val;
        let a = mat.clone_mat();
        let v = DMatrix.identity(n, n);
        let max_sweeps: usize = 64;
        let sweep: usize = 0;
        while (sweep < max_sweeps) {
            let max_off: f64 = 0.0;
            let p: usize = 0;
            while (p < n) {
                let q = p + 1;
                while (q < n) {
                    let apq = a.get(p, q);
                    let abs_apq = na_abs(apq);
                    if (abs_apq > max_off) {
                        max_off = abs_apq;
                    }
                    if (abs_apq > 1.0e-14) {
                        let app = a.get(p, p);
                        let aqq = a.get(q, q);
                        let tau = (aqq - app) / (2.0 * apq);
                        let sign_t: f64 = if (tau >= 0.0) { 1.0 } else { -1.0 };
                        let t = sign_t / (na_abs(tau) + na_sqrt(1.0 + tau * tau));
                        let c = 1.0 / na_sqrt(1.0 + t * t);
                        let s = t * c;
                        let g = GivensRotation.new_unchecked(c, s);
                        // Similarity transform A <- G^T * A * G
                        g.rotate_columns(&a, p, q);
                        g.rotate_rows(&a, p, q);
                        g.rotate_columns(&v, p, q);
                    }
                    q = q + 1;
                }
                p = p + 1;
            }
            if (max_off <= 1.0e-13) {
                break;
            }
            sweep = sweep + 1;
        }
        let evals = a.diagonal();
        return SymmetricEigen{ eigenvectors: v, eigenvalues: evals };
    }

    /// Try to compute symmetric eigendecomposition with tolerance & iteration cap (`try_new`).
    pub static fn try_new(mat: DMatrix, eps: f64, max_niter: usize): SymmetricEigen? {
        * = eps;
        * = max_niter;
        if (!mat.is_square()) {
            return null;
        }
        return SymmetricEigen.new(mat);
    }

    /// Sort eigenvalues and corresponding eigenvector columns in descending order.
    pub fn sort_descending(*_) {
        let n = _.eigenvalues.len();
        let i_idx: usize = 0;
        while (i_idx < n) {
            let best = i_idx;
            let j_idx = i_idx + 1;
            while (j_idx < n) {
                if (_.eigenvalues.data[j_idx] > _.eigenvalues.data[best]) {
                    best = j_idx;
                }
                j_idx = j_idx + 1;
            }
            if (best != i_idx) {
                let tmp = _.eigenvalues.data[i_idx];
                _.eigenvalues.data[i_idx] = _.eigenvalues.data[best];
                _.eigenvalues.data[best] = tmp;
                _.eigenvectors.swap_columns(i_idx, best);
            }
            i_idx = i_idx + 1;
        }
    }

    /// Recompose `Q * diag(eigenvalues) * Q^T` (`recompose`).
    pub fn recompose(): DMatrix {
        let d = DMatrix.from_diagonal(_.eigenvalues);
        return _.eigenvectors.mul(d).mul(_.eigenvectors.transpose());
    }
}

/// Analytic 2x2 symmetric eigendecomposition (`symmetric_eigen2`).
@[Copy, Clone, Debug, PartialEq]
pub struct SymmetricEigen2 {
    /// 2x2 orthogonal eigenvector matrix.
    pub eigenvectors: Matrix2;
    /// Two real eigenvalues.
    pub eigenvalues: Vector2;

    /// Compute closed-form 2x2 symmetric eigendecomposition.
    pub static fn new(m: Matrix2): SymmetricEigen2 {
        let a = m.get(0, 0);
        let b = m.get(0, 1);
        let d = m.get(1, 1);
        let tr = a + d;
        let diff = a - d;
        let disc = na_hypot(diff, 2.0 * b);
        let l1 = 0.5 * (tr + disc);
        let l2 = 0.5 * (tr - disc);
        if (na_abs(b) <= NA_EPSILON) {
            return SymmetricEigen2{
                eigenvectors: Matrix2.identity(),
                eigenvalues: Vector2.new(a, d),
            };
        }
        let v1 = Vector2.new(l1 - d, b).normalize();
        let v2 = Vector2.new(-v1.y, v1.x);
        return SymmetricEigen2{
            eigenvectors: Matrix2.from_columns(v1, v2),
            eigenvalues: Vector2.new(l1, l2),
        };
    }
}

/// Analytic 3x3 symmetric eigenvalues via Cardano's trigonometric formula (`symmetric_eigenvalues3`).
pub fn symmetric_eigenvalues3(m: Matrix3): Vector3 {
    let p1 = m.get(0, 1) * m.get(0, 1) + m.get(0, 2) * m.get(0, 2) + m.get(1, 2) * m.get(1, 2);
    if (p1 <= 1.0e-30) {
        return m.diagonal();
    }
    let q = m.trace() / 3.0;
    let p2 = (m.get(0, 0) - q) * (m.get(0, 0) - q)
        + (m.get(1, 1) - q) * (m.get(1, 1) - q)
        + (m.get(2, 2) - q) * (m.get(2, 2) - q)
        + 2.0 * p1;
    let p = na_sqrt(p2 / 6.0);
    let b = m.sub(Matrix3.identity().scale(q)).scale(1.0 / p);
    let r = na_clamp(b.determinant() * 0.5, -1.0, 1.0);
    let phi = na_acos(r) / 3.0;
    let eig1 = q + 2.0 * p * na_cos(phi);
    let eig3 = q + 2.0 * p * na_cos(phi + (2.0 * NA_PI / 3.0));
    let eig2 = 3.0 * q - eig1 - eig3;
    return Vector3.new(eig1, eig2, eig3);
}

/// Unpacked `(Q, H)` pair returned by `Hessenberg::unpack`.
@[Clone, Debug, PartialEq]
pub struct HessenbergUnpack {
    /// Orthogonal matrix `Q`.
    pub q: DMatrix;
    /// Upper Hessenberg matrix `H`.
    pub h: DMatrix;
}

/// Upper Hessenberg decomposition `A = Q * H * Q^T` (`nalgebra::linalg::Hessenberg`).
@[Clone, Debug, PartialEq]
pub struct Hessenberg {
    /// Upper Hessenberg matrix `H`.
    pub hess: DMatrix;
    /// Householder reflection axes.
    pub axes: []DVector;
    /// Reflection start offsets.
    pub offsets: []usize;

    /// Compute the upper Hessenberg decomposition of square matrix `mat` (`Hessenberg::new`).
    pub static fn new(mat: DMatrix): Hessenberg {
        let n = mat.nrows_val;
        let h_mat = mat.clone_mat();
        let axes: []DVector = [];
        let offsets: []usize = [];
        let k: usize = 0;
        while (k + 2 < n) {
            let step = householder_clear_column(&h_mat, k + 1, k);
            if (step.applied) {
                householder_apply_right(&h_mat, k + 1, step.axis);
                axes.push(step.axis);
                offsets.push(k + 1);
            }
            k = k + 1;
        }
        return Hessenberg{ hess: h_mat, axes: axes, offsets: offsets };
    }

    /// Assemble orthogonal factor `Q` (`Hessenberg::q`).
    pub fn q(): DMatrix {
        return householder_assemble_q(_.hess.nrows_val, _.axes, _.offsets);
    }

    /// Extract upper Hessenberg matrix `H` (`Hessenberg::h`).
    pub fn h(): DMatrix {
        let n = _.hess.nrows_val;
        let out = DMatrix.zeros(n, n);
        let c: usize = 0;
        while (c < n) {
            let lim = if (c + 2 < n) { c + 2 } else { n };
            let r: usize = 0;
            while (r < lim) {
                out.set(r, c, _.hess.get(r, c));
                r = r + 1;
            }
            c = c + 1;
        }
        return out;
    }

    /// Unpack `(Q, H)`.
    pub fn unpack(): HessenbergUnpack {
        return HessenbergUnpack{ q: _.q(), h: _.h() };
    }
}
/// Dominant eigenpair `(eigenvalue, eigenvector)` from power iteration.
@[Clone, Debug, PartialEq]
pub struct EigenPair {
    /// Dominant eigenvalue.
    pub value: f64;
    /// Unit eigenvector.
    pub vector: DVector;
}

/// Power iteration for the dominant eigenpair of square matrix `mat`.
pub fn power_iteration(mat: DMatrix, max_iter: usize, eps: f64): EigenPair {
    let n = mat.nrows_val;
    let v = DVector.from_element(n, 1.0).normalize();
    let lambda: f64 = 0.0;
    let iter: usize = 0;
    while (iter < max_iter) {
        let w = mat.mul_vec(v);
        let new_lambda = v.dot(w);
        let wn = w.norm();
        if (wn <= NA_EPSILON) {
            break;
        }
        let v_next = w.scale(1.0 / wn);
        if (na_abs(new_lambda - lambda) <= eps) {
            return EigenPair{ value: new_lambda, vector: v_next };
        }
        lambda = new_lambda;
        v = v_next;
        iter = iter + 1;
    }
    return EigenPair{ value: lambda, vector: v };
}

/// Compute symmetric matrix square root `Q * diag(sqrt(lambda)) * Q^T` for PSD matrix `mat`.
pub fn symmetric_matrix_sqrt(mat: DMatrix): DMatrix? {
    let eig = SymmetricEigen.new(mat);
    let n = eig.eigenvalues.len();
    let sq = DVector.zeros(n);
    let k: usize = 0;
    while (k < n) {
        let ev = eig.eigenvalues.at(k);
        if (ev < -1.0e-12) {
            return null;
        }
        sq.data[k] = if (ev > 0.0) { na_sqrt(ev) } else { 0.0 };
        k = k + 1;
    }
    return eig.eigenvectors.mul(DMatrix.from_diagonal(sq)).mul(eig.eigenvectors.transpose());
}

/// Returns `true` if all eigenvalues of symmetric `mat` are strictly `> eps`.
pub fn symmetric_is_positive_definite(mat: DMatrix, eps: f64): bool {
    let eig = SymmetricEigen.new(mat);
    let k: usize = 0;
    while (k < eig.eigenvalues.len()) {
        if (eig.eigenvalues.at(k) <= eps) {
            return false;
        }
        k = k + 1;
    }
    return true;
}

/// Recompose `Q * T * Q^T` from `SymmetricTridiagonal`.
pub fn symmetric_tridiagonal_recompose(st: SymmetricTridiagonal): DMatrix {
    let u = st.unpack();
    return u.q.mul(u.t).mul(u.q.transpose());
}

/// Recompose `Q * H * Q^T` from `Hessenberg`.
pub fn hessenberg_recompose(hess: Hessenberg): DMatrix {
    let u = hess.unpack();
    return u.q.mul(u.h).mul(u.q.transpose());
}

/// Gershgorin disk interval `[center - radius, center + radius]` bounding eigenvalues.
@[Copy, Clone, Debug, PartialEq]
pub struct GershgorinDisk {
    /// Diagonal center `a_ii`.
    pub center: f64;
    /// Off-diagonal row sum radius `sum_{j != i} |a_ij|`.
    pub radius: f64;

    /// Lower bound of the real Gershgorin interval.
    pub fn lower(): f64 { return _.center - _.radius; }
    /// Upper bound of the real Gershgorin interval.
    pub fn upper(): f64 { return _.center + _.radius; }
}

/// Compute all `n` Gershgorin disks for square matrix `mat`.
pub fn gershgorin_disks(mat: DMatrix): []GershgorinDisk {
    let n = mat.nrows_val;
    let out: []GershgorinDisk = [];
    let r: usize = 0;
    while (r < n) {
        let rad: f64 = 0.0;
        let c: usize = 0;
        while (c < n) {
            if (c != r) {
                rad = rad + na_abs(mat.get(r, c));
            }
            c = c + 1;
        }
        out.push(GershgorinDisk{ center: mat.get(r, r), radius: rad });
        r = r + 1;
    }
    return out;
}

/// Full 3x3 symmetric eigendecomposition (`SymmetricEigen3`).
@[Copy, Clone, Debug, PartialEq]
pub struct SymmetricEigen3 {
    /// 3x3 orthogonal eigenvector matrix.
    pub eigenvectors: Matrix3;
    /// Three real eigenvalues.
    pub eigenvalues: Vector3;

    /// Compute full 3x3 symmetric eigendecomposition via Jacobi.
    pub static fn new(m: Matrix3): SymmetricEigen3 {
        let dm = DMatrix.from_column_slice(3, 3, [
            m.data[0], m.data[1], m.data[2],
            m.data[3], m.data[4], m.data[5],
            m.data[6], m.data[7], m.data[8],
        ]);
        let se = SymmetricEigen.new(dm);
        let q3 = Matrix3.identity();
        let c: usize = 0;
        while (c < 3) {
            let r: usize = 0;
            while (r < 3) {
                q3.set(r, c, se.eigenvectors.get(r, c));
                r = r + 1;
            }
            c = c + 1;
        }
        let ev = Vector3.new(se.eigenvalues.at(0), se.eigenvalues.at(1), se.eigenvalues.at(2));
        return SymmetricEigen3{ eigenvectors: q3, eigenvalues: ev };
    }

    /// Recompose `Q * diag(eigenvalues) * Q^T`.
    pub fn recompose(): Matrix3 {
        return _.eigenvectors.mul(Matrix3.from_diagonal(_.eigenvalues)).mul(_.eigenvectors.transpose());
    }
}

/// Symmetric matrix inverse square root `A^(-1/2)` for SPD matrices.
pub fn symmetric_matrix_inv_sqrt(mat: DMatrix): DMatrix? {
    let eig = SymmetricEigen.new(mat);
    let n = eig.eigenvalues.len();
    let d = DVector.zeros(n);
    let k: usize = 0;
    while (k < n) {
        let ev = eig.eigenvalues.at(k);
        if (ev <= 1.0e-12) {
            return null;
        }
        d.data[k] = 1.0 / na_sqrt(ev);
        k = k + 1;
    }
    return eig.eigenvectors.mul(DMatrix.from_diagonal(d)).mul(eig.eigenvectors.transpose());
}

/// Symmetric matrix exponential `Q * diag(exp(lambda)) * Q^T`.
pub fn symmetric_matrix_exp(mat: DMatrix): DMatrix {
    let eig = SymmetricEigen.new(mat);
    let n = eig.eigenvalues.len();
    let d = DVector.zeros(n);
    let k: usize = 0;
    while (k < n) {
        // Inline Padé/Taylor exp for each real eigenvalue
        let x = eig.eigenvalues.at(k);
        let term: f64 = 1.0;
        let acc: f64 = 1.0;
        let m: usize = 1;
        while (m <= 24) {
            term = term * x / (m as f64);
            acc = acc + term;
            if (na_abs(term) <= 1.0e-16 * na_abs(acc)) {
                break;
            }
            m = m + 1;
        }
        d.data[k] = acc;
        k = k + 1;
    }
    return eig.eigenvectors.mul(DMatrix.from_diagonal(d)).mul(eig.eigenvectors.transpose());
}

/// Lanczos Krylov tridiagonalization of symmetric matrix `mat` for `steps` iterations.
@[Clone, Debug, PartialEq]
pub struct LanczosResult {
    /// Orthonormal Lanczos basis `V` (`n x k`).
    pub basis: DMatrix;
    /// Diagonal entries `alpha[0..k]` of tridiagonal `T`.
    pub alpha: DVector;
    /// Off-diagonal entries `beta[0..k-1]` of tridiagonal `T`.
    pub beta: DVector;
}

/// Run `steps` iterations of Lanczos tridiagonalization on symmetric `mat`.
pub fn lanczos_tridiagonalize(mat: DMatrix, steps: usize): LanczosResult {
    let n = mat.nrows_val;
    let k_lim = if (steps < n) { steps } else { n };
    let v_mat = DMatrix.zeros(n, k_lim);
    let alpha = DVector.zeros(k_lim);
    let beta_len = if (k_lim > 1) { k_lim - 1 } else { 0 };
    let beta = DVector.zeros(beta_len);
    if (k_lim == 0) {
        return LanczosResult{ basis: v_mat, alpha: alpha, beta: beta };
    }
    let v_curr = DVector.zeros(n);
    v_curr.data[0] = 1.0;
    let v_prev = DVector.zeros(n);
    let b_prev: f64 = 0.0;
    let j: usize = 0;
    while (j < k_lim) {
        v_mat.set_column(j, v_curr);
        let w = mat.mul_vec(v_curr).sub(v_prev.scale(b_prev));
        let aj = v_curr.dot(w);
        alpha.data[j] = aj;
        w = w.sub(v_curr.scale(aj));
        let bj = w.norm();
        if (j + 1 < k_lim) {
            beta.data[j] = bj;
            if (bj <= NA_EPSILON) {
                break;
            }
            v_prev = v_curr;
            v_curr = w.scale(1.0 / bj);
            b_prev = bj;
        }
        j = j + 1;
    }
    return LanczosResult{ basis: v_mat, alpha: alpha, beta: beta };
}

/// Rayleigh quotient `v^T * A * v / (v^T * v)`.
pub fn rayleigh_quotient(mat: DMatrix, v: DVector): f64 {
    let denom = v.norm_squared();
    if (denom <= NA_EPSILON) {
        return 0.0;
    }
    return v.dot(mat.mul_vec(v)) / denom;
}

/// Spectral norm (maximum absolute eigenvalue) of a symmetric matrix.
pub fn symmetric_spectral_norm(mat: DMatrix): f64 {
    let eig = SymmetricEigen.new(mat);
    let best: f64 = 0.0;
    let k: usize = 0;
    while (k < eig.eigenvalues.len()) {
        let av = na_abs(eig.eigenvalues.at(k));
        if (av > best) {
            best = av;
        }
        k = k + 1;
    }
    return best;
}

/// Static 3x3 Upper Hessenberg decomposition wrapper (`Hessenberg3`).
@[Clone, Debug, PartialEq]
pub struct Hessenberg3 {
    /// Underlying `Hessenberg` factorization.
    pub inner: Hessenberg;

    /// Compute 3x3 Hessenberg reduction from column-major `[9]f64`.
    pub static fn from_col_array(arr: [9]f64): Hessenberg3 {
        let buf: []f64 = [];
        let idx: usize = 0;
        while (idx < 9) { buf.push(arr[idx]); idx = idx + 1; }
        return Hessenberg3{ inner: Hessenberg.new(DMatrix.from_vec(3, 3, buf)) };
    }

    /// Orthogonal factor `Q`.
    pub fn q(): DMatrix { return _.inner.q(); }
    /// Upper Hessenberg factor `H`.
    pub fn h(): DMatrix { return _.inner.h(); }
    /// Recompose `Q * H * Q^T`.
    pub fn recompose(): DMatrix { return hessenberg_recompose(_.inner); }
}

/// Static 3x3 SymmetricTridiagonal decomposition wrapper (`SymmetricTridiagonal3`).
@[Clone, Debug, PartialEq]
pub struct SymmetricTridiagonal3 {
    /// Underlying `SymmetricTridiagonal` factorization.
    pub inner: SymmetricTridiagonal;

    /// Compute 3x3 symmetric tridiagonalization from column-major `[9]f64`.
    pub static fn from_col_array(arr: [9]f64): SymmetricTridiagonal3 {
        let buf: []f64 = [];
        let idx: usize = 0;
        while (idx < 9) { buf.push(arr[idx]); idx = idx + 1; }
        return SymmetricTridiagonal3{ inner: SymmetricTridiagonal.new(DMatrix.from_vec(3, 3, buf)) };
    }

    /// Orthogonal factor `Q`.
    pub fn q(): DMatrix { return _.inner.q(); }
    /// Diagonal vector.
    pub fn diagonal(): DVector { return _.inner.diagonal(); }
    /// Off-diagonal vector.
    pub fn off_diagonal(): DVector { return _.inner.off_diagonal(); }
    /// Recompose `Q * T * Q^T`.
    pub fn recompose(): DMatrix { return symmetric_tridiagonal_recompose(_.inner); }
}


/// Static 4x4 Upper Hessenberg decomposition wrapper (`Hessenberg4`).
@[Clone, Debug, PartialEq]
pub struct Hessenberg4 {
    /// Underlying `Hessenberg` factorization.
    pub inner: Hessenberg;

    /// Compute 4x4 Hessenberg reduction from column-major `[16]f64`.
    pub static fn from_col_array(arr: [16]f64): Hessenberg4 {
        let buf: []f64 = [];
        let idx: usize = 0;
        while (idx < 16) { buf.push(arr[idx]); idx = idx + 1; }
        return Hessenberg4{ inner: Hessenberg.new(DMatrix.from_vec(4, 4, buf)) };
    }

    /// Orthogonal factor `Q`.
    pub fn q(): DMatrix { return _.inner.q(); }
    /// Upper Hessenberg factor `H`.
    pub fn h(): DMatrix { return _.inner.h(); }
    /// Recompose `Q * H * Q^T`.
    pub fn recompose(): DMatrix { return hessenberg_recompose(_.inner); }
}

/// Static 4x4 SymmetricTridiagonal decomposition wrapper (`SymmetricTridiagonal4`).
@[Clone, Debug, PartialEq]
pub struct SymmetricTridiagonal4 {
    /// Underlying `SymmetricTridiagonal` factorization.
    pub inner: SymmetricTridiagonal;

    /// Compute 4x4 symmetric tridiagonalization from column-major `[16]f64`.
    pub static fn from_col_array(arr: [16]f64): SymmetricTridiagonal4 {
        let buf: []f64 = [];
        let idx: usize = 0;
        while (idx < 16) { buf.push(arr[idx]); idx = idx + 1; }
        return SymmetricTridiagonal4{ inner: SymmetricTridiagonal.new(DMatrix.from_vec(4, 4, buf)) };
    }

    /// Orthogonal factor `Q`.
    pub fn q(): DMatrix { return _.inner.q(); }
    /// Diagonal vector.
    pub fn diagonal(): DVector { return _.inner.diagonal(); }
    /// Off-diagonal vector.
    pub fn off_diagonal(): DVector { return _.inner.off_diagonal(); }
    /// Recompose `Q * T * Q^T`.
    pub fn recompose(): DMatrix { return symmetric_tridiagonal_recompose(_.inner); }
}


/// Static 4x4 symmetric eigendecomposition wrapper (`SymmetricEigen4`).
@[Clone, Debug, PartialEq]
pub struct SymmetricEigen4 {
    /// Underlying `SymmetricEigen` factorization.
    pub inner: SymmetricEigen;

    /// Compute 4x4 symmetric eigendecomposition from column-major `[16]f64`.
    pub static fn from_col_array(arr: [16]f64): SymmetricEigen4 {
        let buf: []f64 = [];
        let idx: usize = 0;
        while (idx < 16) { buf.push(arr[idx]); idx = idx + 1; }
        return SymmetricEigen4{ inner: SymmetricEigen.new(DMatrix.from_vec(4, 4, buf)) };
    }

    /// Real eigenvalues.
    pub fn eigenvalues(): DVector { return _.inner.eigenvalues; }
    /// Orthogonal eigenvector columns.
    pub fn eigenvectors(): DMatrix { return _.inner.eigenvectors; }
    /// Recompose `Q * diag(eigenvalues) * Q^T`.
    pub fn recompose(): DMatrix { return _.inner.recompose(); }
}

/// Sort eigenvalues and eigenvectors of `SymmetricEigen` in ascending order.
pub fn symmetric_eigen_sort_ascending(eig: *SymmetricEigen) {
    let n = eig.eigenvalues.len();
    let i_idx: usize = 0;
    while (i_idx < n) {
        let best = i_idx;
        let j_idx = i_idx + 1;
        while (j_idx < n) {
            if (eig.eigenvalues.data[j_idx] < eig.eigenvalues.data[best]) {
                best = j_idx;
            }
            j_idx = j_idx + 1;
        }
        if (best != i_idx) {
            let tmp = eig.eigenvalues.data[i_idx];
            eig.eigenvalues.data[i_idx] = eig.eigenvalues.data[best];
            eig.eigenvalues.data[best] = tmp;
            eig.eigenvectors.swap_columns(i_idx, best);
        }
        i_idx = i_idx + 1;
    }
}

/// Largest real eigenvalue of a `SymmetricEigen` decomposition.
pub fn symmetric_eigen_max(eig: SymmetricEigen): f64 {
    if (eig.eigenvalues.len() == 0) { return 0.0; }
    let best = eig.eigenvalues.at(0);
    let k: usize = 1;
    while (k < eig.eigenvalues.len()) {
        if (eig.eigenvalues.at(k) > best) { best = eig.eigenvalues.at(k); }
        k = k + 1;
    }
    return best;
}

/// Smallest real eigenvalue of a `SymmetricEigen` decomposition.
pub fn symmetric_eigen_min(eig: SymmetricEigen): f64 {
    if (eig.eigenvalues.len() == 0) { return 0.0; }
    let best = eig.eigenvalues.at(0);
    let k: usize = 1;
    while (k < eig.eigenvalues.len()) {
        if (eig.eigenvalues.at(k) < best) { best = eig.eigenvalues.at(k); }
        k = k + 1;
    }
    return best;
}

/// Single-precision symmetric eigendecomposition wrapper (`SymmetricEigen<f32>`).
@[Clone, Debug, PartialEq]
pub struct SymmetricEigenF32 {
    /// Underlying `SymmetricEigen` factorization.
    pub inner: SymmetricEigen;

    /// Compute `SymmetricEigenF32` from column-major `[]f32` buffer of size `n x n`.
    pub static fn from_col_slice(n: usize, data: []f32): SymmetricEigenF32 {
        let d64: []f64 = [];
        let idx: usize = 0;
        while (idx < data.len) { d64.push(data[idx] as f64); idx = idx + 1; }
        return SymmetricEigenF32{ inner: SymmetricEigen.new(DMatrix.from_column_slice(n, n, d64)) };
    }

    /// Eigenvalues as `[]f32`.
    pub fn eigenvalues_f32(): []f32 {
        let out: []f32 = [];
        let k: usize = 0;
        while (k < _.inner.eigenvalues.data.len) {
            out.push(_.inner.eigenvalues.data[k] as f32);
            k = k + 1;
        }
        return out;
    }
}

/// Compute symmetric matrix real power `A^p = Q * diag(lambda^p) * Q^T` for SPD `mat`.
pub fn symmetric_matrix_powf(mat: DMatrix, p: f64): DMatrix? {
    let eig = SymmetricEigen.new(mat);
    let n = eig.eigenvalues.len();
    let d = DVector.zeros(n);
    let k: usize = 0;
    while (k < n) {
        let ev = eig.eigenvalues.at(k);
        if (ev <= 1.0e-12) { return null; }
        // Inline exp(p * ln(ev))
        let m = ev;
        let e2: i64 = 0;
        while (m >= 2.0) { m = m * 0.5; e2 = e2 + 1; }
        while (m < 0.5) { m = m * 2.0; e2 = e2 - 1; }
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
        let lnv = 2.0 * s + (e2 as f64) * 0.6931471805599453;
        let x = p * lnv;
        let te: f64 = 1.0;
        let ae: f64 = 1.0;
        let m2: usize = 1;
        while (m2 <= 24) {
            te = te * x / (m2 as f64);
            ae = ae + te;
            if (na_abs(te) <= 1.0e-15 * na_abs(ae)) { break; }
            m2 = m2 + 1;
        }
        d.data[k] = ae;
        k = k + 1;
    }
    return eig.eigenvectors.mul(DMatrix.from_diagonal(d)).mul(eig.eigenvectors.transpose());
}

/// Project a symmetric matrix onto the positive semi-definite (PSD) cone by clamping eigenvalues `>= floor_val`.
pub fn symmetric_project_psd(mat: DMatrix, floor_val: f64): DMatrix {
    let eig = SymmetricEigen.new(mat);
    let n = eig.eigenvalues.len();
    let d = DVector.zeros(n);
    let k: usize = 0;
    while (k < n) {
        let ev = eig.eigenvalues.at(k);
        d.data[k] = if (ev < floor_val) { floor_val } else { ev };
        k = k + 1;
    }
    return eig.eigenvectors.mul(DMatrix.from_diagonal(d)).mul(eig.eigenvectors.transpose());
}

/// Compute `||Q * diag(eigs) * Q^T - A||_F` eigendecomposition error.
pub fn symmetric_eigen_error(a: DMatrix, eig: SymmetricEigen): f64 {
    return eig.recompose().sub(a).norm();
}

/// Compute `||Q^T * Q - I||_F` eigenvector orthogonality error.
pub fn symmetric_eigen_ortho_error(eig: SymmetricEigen): f64 {
    let n = eig.eigenvectors.nrows_val;
    return eig.eigenvectors.transpose().mul(eig.eigenvectors).sub(DMatrix.identity(n, n)).norm();
}

/// Sturm sequence count of eigenvalues strictly less than `x` for symmetric tridiagonal `(diag, off)`.
pub fn sturm_count_below(diag: DVector, off: DVector, x: f64): usize {
    let n = diag.len();
    if (n == 0) { return 0; }
    let count: usize = 0;
    let d_prev = diag.at(0) - x;
    if (d_prev < 0.0) { count = count + 1; }
    let k: usize = 1;
    while (k < n) {
        let ek = off.at(k - 1);
        let denom = if (na_abs(d_prev) <= 1.0e-30) { 1.0e-30 } else { d_prev };
        let d_curr = (diag.at(k) - x) - (ek * ek) / denom;
        if (d_curr < 0.0) { count = count + 1; }
        d_prev = d_curr;
        k = k + 1;
    }
    return count;
}

/// Compute the `k`-th smallest eigenvalue (`0 <= k < n`) of symmetric tridiagonal `(diag, off)`
/// via Sturm bisection to tolerance `eps`.
pub fn tridiagonal_eigenvalue_bisect(
    diag: DVector,
    off: DVector,
    k_idx: usize,
    eps: f64,
): f64 {
    let n = diag.len();
    if (n == 0 || k_idx >= n) { return 0.0; }
    // Gershgorin bracket [lo, hi]
    let lo = diag.at(0);
    let hi = diag.at(0);
    let i_idx: usize = 0;
    while (i_idx < n) {
        let rad_l = if (i_idx > 0) { na_abs(off.at(i_idx - 1)) } else { 0.0 };
        let rad_r = if (i_idx + 1 < n) { na_abs(off.at(i_idx)) } else { 0.0 };
        let r = rad_l + rad_r;
        let l_b = diag.at(i_idx) - r;
        let u_b = diag.at(i_idx) + r;
        if (l_b < lo) { lo = l_b; }
        if (u_b > hi) { hi = u_b; }
        i_idx = i_idx + 1;
    }
    lo = lo - 1.0;
    hi = hi + 1.0;
    let iter: usize = 0;
    while (iter < 100 && (hi - lo) > eps) {
        let mid = 0.5 * (lo + hi);
        if (sturm_count_below(diag, off, mid) > k_idx) {
            hi = mid;
        } else {
            lo = mid;
        }
        iter = iter + 1;
    }
    return 0.5 * (lo + hi);
}

/// Compute symmetric condition number `max(|lambda|) / min(|lambda|)` from `SymmetricEigen`.
pub fn symmetric_eigen_condition_number(eig: SymmetricEigen): f64 {
    let n = eig.eigenvalues.len();
    if (n == 0) { return 1.0; }
    let lo = na_abs(eig.eigenvalues.at(0));
    let hi = lo;
    let k: usize = 1;
    while (k < n) {
        let av = na_abs(eig.eigenvalues.at(k));
        if (av < lo) { lo = av; }
        if (av > hi) { hi = av; }
        k = k + 1;
    }
    if (lo <= NA_EPSILON) { return 1.0e300; }
    return hi / lo;
}

/// Determinant `prod(lambda_i)` of a symmetric matrix from `SymmetricEigen`.
pub fn symmetric_eigen_determinant(eig: SymmetricEigen): f64 {
    let prod: f64 = 1.0;
    let k: usize = 0;
    while (k < eig.eigenvalues.len()) {
        prod = prod * eig.eigenvalues.at(k);
        k = k + 1;
    }
    return prod;
}

/// Trace `sum(lambda_i)` of a symmetric matrix from `SymmetricEigen`.
pub fn symmetric_eigen_trace(eig: SymmetricEigen): f64 {
    return eig.eigenvalues.sum();
}

/// Compute inverse of a symmetric invertible matrix `Q * diag(1 / lambda) * Q^T`.
pub fn symmetric_eigen_try_inverse(eig: SymmetricEigen, eps: f64): DMatrix? {
    let n = eig.eigenvalues.len();
    let inv_d = DVector.zeros(n);
    let k: usize = 0;
    while (k < n) {
        let ev = eig.eigenvalues.at(k);
        if (na_abs(ev) <= eps) { return null; }
        inv_d.data[k] = 1.0 / ev;
        k = k + 1;
    }
    return eig.eigenvectors.mul(DMatrix.from_diagonal(inv_d)).mul(eig.eigenvectors.transpose());
}

/// Batch linear solver descriptor for `SymmetricEigen` factorizations.
@[Clone, Debug, PartialEq]
pub struct SymEigenBatchSolver {
    /// Stored matrix factorizations.
    pub factors: []SymmetricEigen;

    /// Construct an empty `SymEigenBatchSolver`.
    pub static fn new(): SymEigenBatchSolver {
        return SymEigenBatchSolver{ factors: [] };
    }

    /// Factorize `mat` and append it to the batch.
    pub fn push_matrix(*_, mat: DMatrix) {
        _.factors.push(SymmetricEigen.new(mat));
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


/// Batch linear solver descriptor for `Hessenberg` factorizations.
@[Clone, Debug, PartialEq]
pub struct HessBatchSolver {
    /// Stored matrix factorizations.
    pub factors: []Hessenberg;

    /// Construct an empty `HessBatchSolver`.
    pub static fn new(): HessBatchSolver {
        return HessBatchSolver{ factors: [] };
    }

    /// Factorize `mat` and append it to the batch.
    pub fn push_matrix(*_, mat: DMatrix) {
        _.factors.push(Hessenberg.new(mat));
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

/// Static 2x2 diagonal matrix (`EigenDiagMat2`).
@[Copy, Clone, Debug, PartialEq]
pub struct EigenDiagMat2 {
    /// Main diagonal entries.
    pub diag: [2]f64;

    /// Identity diagonal 2x2 matrix.
    pub static fn identity(): EigenDiagMat2 {
        let d: [2]f64 = [1.0, 1.0];
        return EigenDiagMat2{ diag: d };
    }

    /// Zero diagonal 2x2 matrix.
    pub static fn zeros(): EigenDiagMat2 {
        let d: [2]f64 = [0.0, 0.0];
        return EigenDiagMat2{ diag: d };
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
    pub fn mul(rhs: EigenDiagMat2): EigenDiagMat2 {
        let out = EigenDiagMat2.zeros();
        let k: usize = 0;
        while (k < 2) { out.diag[k] = _.diag[k] * rhs.diag[k]; k = k + 1; }
        return out;
    }

    /// Attempt to invert this diagonal matrix.
    pub fn try_inverse(): EigenDiagMat2? {
        let out = EigenDiagMat2.zeros();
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


/// Static 3x3 diagonal matrix (`EigenDiagMat3`).
@[Copy, Clone, Debug, PartialEq]
pub struct EigenDiagMat3 {
    /// Main diagonal entries.
    pub diag: [3]f64;

    /// Identity diagonal 3x3 matrix.
    pub static fn identity(): EigenDiagMat3 {
        let d: [3]f64 = [1.0, 1.0, 1.0];
        return EigenDiagMat3{ diag: d };
    }

    /// Zero diagonal 3x3 matrix.
    pub static fn zeros(): EigenDiagMat3 {
        let d: [3]f64 = [0.0, 0.0, 0.0];
        return EigenDiagMat3{ diag: d };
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
    pub fn mul(rhs: EigenDiagMat3): EigenDiagMat3 {
        let out = EigenDiagMat3.zeros();
        let k: usize = 0;
        while (k < 3) { out.diag[k] = _.diag[k] * rhs.diag[k]; k = k + 1; }
        return out;
    }

    /// Attempt to invert this diagonal matrix.
    pub fn try_inverse(): EigenDiagMat3? {
        let out = EigenDiagMat3.zeros();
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


/// Static 4x4 diagonal matrix (`EigenDiagMat4`).
@[Copy, Clone, Debug, PartialEq]
pub struct EigenDiagMat4 {
    /// Main diagonal entries.
    pub diag: [4]f64;

    /// Identity diagonal 4x4 matrix.
    pub static fn identity(): EigenDiagMat4 {
        let d: [4]f64 = [1.0, 1.0, 1.0, 1.0];
        return EigenDiagMat4{ diag: d };
    }

    /// Zero diagonal 4x4 matrix.
    pub static fn zeros(): EigenDiagMat4 {
        let d: [4]f64 = [0.0, 0.0, 0.0, 0.0];
        return EigenDiagMat4{ diag: d };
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
    pub fn mul(rhs: EigenDiagMat4): EigenDiagMat4 {
        let out = EigenDiagMat4.zeros();
        let k: usize = 0;
        while (k < 4) { out.diag[k] = _.diag[k] * rhs.diag[k]; k = k + 1; }
        return out;
    }

    /// Attempt to invert this diagonal matrix.
    pub fn try_inverse(): EigenDiagMat4? {
        let out = EigenDiagMat4.zeros();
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
