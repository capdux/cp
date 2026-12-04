// Source: crates.io/nalgebra (https://github.com/dimforge/nalgebra)
// Random orthogonal & symmetric positive definite generators, Matrix Market I/O,
// and deterministic proptest strategy generators ported 1:1 from
// nalgebra::{debug, io, proptest}.

import { NA_PI, na_abs, na_cos, na_ln, na_sin, na_sqrt } from "./scalar.cp";
import { DVector, Vector2, Vector3 } from "./vector.cp";
import { DMatrix } from "./matrix_dynamic.cp";
import { Point3 } from "./point.cp";
import { UnitQuaternion } from "./quaternion.cp";
import { Isometry3 } from "./isometry.cp";
import { QR } from "./qr.cp";

const FEATURE_STD: bool = true;
const FEATURE_ALLOC: bool = true;
const FEATURE_DEBUG: bool = true;
const FEATURE_IO: bool = true;
const FEATURE_PROPTEST: bool = true;

/// Deterministic splitmix64/LCG PRNG for reproducible debug and proptest generators.
@[Copy, Clone, Debug, PartialEq, Eq]
pub struct NaRng {
    /// Internal 64-bit PRNG state.
    pub state: u64;

    /// Seed a new `NaRng`.
    pub static fn seed(s: u64): NaRng {
        let init_s = if (s == 0) { 0x9e3779b97f4a7c15 } else { s };
        return NaRng{ state: init_s };
    }

    /// Advance state and produce next 64-bit unsigned integer.
    pub fn next_u64(*_): u64 {
        _.state = _.state * 6364136223846793005 + 1442695040888963407;
        return _.state;
    }

    /// Uniform `f64` in `[0.0, 1.0)`.
    pub fn next_f64(*_): f64 {
        let v = _.next_u64() >> 11;
        return (v as f64) / 9007199254740992.0;
    }

    /// Uniform `f64` in `[lo, hi]`.
    pub fn next_range(*_, lo: f64, hi: f64): f64 {
        return lo + (hi - lo) * _.next_f64();
    }

    /// Standard normal `N(0, 1)` sample via Box-Muller transform.
    pub fn next_normal(*_): f64 {
        let u_a = _.next_f64();
        let u_b = _.next_f64();
        let clamped = if (u_a < 1.0e-12) { 1.0e-12 } else { u_a };
        return na_sqrt(-2.0 * na_ln(clamped)) * na_cos(2.0 * NA_PI * u_b);
    }
}

/// Random orthogonal matrix generator (`nalgebra::debug::RandomOrthogonal`).
@cfg(FEATURE_DEBUG)
@[Clone, Debug, PartialEq]
pub struct RandomOrthogonal {
    /// Generated orthogonal matrix `Q` satisfying `Q^T * Q = I`.
    pub q_mat: DMatrix;

    /// Generate a Haar-distributed `dim x dim` orthogonal matrix from `rng`.
    pub static fn new(dim: usize, rng: *NaRng): RandomOrthogonal {
        let g = DMatrix.zeros(dim, dim);
        let c: usize = 0;
        while (c < dim) {
            let r: usize = 0;
            while (r < dim) {
                g.set(r, c, rng.next_normal());
                r = r + 1;
            }
            c = c + 1;
        }
        let qr = QR.new(g);
        let q = qr.q_full();
        return RandomOrthogonal{ q_mat: q };
    }

    /// Unwrap the generated orthogonal matrix (`unwrap`).
    pub fn unwrap(): DMatrix {
        return _.q_mat;
    }
}

/// Random symmetric positive definite (SDP) matrix generator (`nalgebra::debug::RandomSDP`).
@cfg(FEATURE_DEBUG)
@[Clone, Debug, PartialEq]
pub struct RandomSDP {
    /// Generated SPD matrix `A = Q * diag(eigs) * Q^T`.
    pub sdp_mat: DMatrix;

    /// Generate a `dim x dim` random SPD matrix with eigenvalues in `[0.5, 5.0]`.
    pub static fn new(dim: usize, rng: *NaRng): RandomSDP {
        let ortho = RandomOrthogonal.new(dim, rng).unwrap();
        let diag = DVector.zeros(dim);
        let k: usize = 0;
        while (k < dim) {
            diag.data[k] = rng.next_range(0.5, 5.0);
            k = k + 1;
        }
        let d_mat = DMatrix.from_diagonal(diag);
        let mat = ortho.mul(d_mat).mul(ortho.transpose());
        return RandomSDP{ sdp_mat: mat };
    }

    /// Unwrap the generated SPD matrix (`unwrap`).
    pub fn unwrap(): DMatrix {
        return _.sdp_mat;
    }
}

/// Matrix Market symmetry classification (`nalgebra::io`).
@cfg(FEATURE_IO)
@[Copy, Clone, Debug, PartialEq, Eq]
pub enum MatrixMarketSymmetry {
    /// General unsymmetric matrix.
    General = 0,
    /// Symmetric matrix (`A_ij = A_ji`).
    Symmetric = 1,
    /// Skew-symmetric matrix (`A_ij = -A_ji`).
    SkewSymmetric = 2,
    /// Hermitian matrix.
    Hermitian = 3,
}

/// Matrix Market coordinate triplet entry `(row, col, val)`.
@cfg(FEATURE_IO)
@[Copy, Clone, Debug, PartialEq]
pub struct MatrixMarketEntry {
    /// 0-based row index.
    pub row: usize;
    /// 0-based column index.
    pub col: usize;
    /// Entry scalar value.
    pub value: f64;
}

/// Matrix Market parsed representation (`nalgebra::io::matrix_market`).
@cfg(FEATURE_IO)
@[Clone, Debug, PartialEq]
pub struct MatrixMarket {
    /// Number of rows.
    pub nrows_val: usize;
    /// Number of columns.
    pub ncols_val: usize;
    /// Symmetry flag.
    pub symmetry: MatrixMarketSymmetry;
    /// Coordinate entries.
    pub entries: []MatrixMarketEntry;

    /// Construct a `MatrixMarket` record from a dense `DMatrix`.
    pub static fn from_dense(m: DMatrix, sym: MatrixMarketSymmetry): MatrixMarket {
        let entries: []MatrixMarketEntry = [];
        let c: usize = 0;
        while (c < m.ncols_val) {
            let r: usize = 0;
            while (r < m.nrows_val) {
                let include = if (sym == .Symmetric) { r >= c } else { true };
                if (include) {
                    let v = m.get(r, c);
                    if (na_abs(v) > 1.0e-15) {
                        entries.push(MatrixMarketEntry{ row: r, col: c, value: v });
                    }
                }
                r = r + 1;
            }
            c = c + 1;
        }
        return MatrixMarket{
            nrows_val: m.nrows_val,
            ncols_val: m.ncols_val,
            symmetry: sym,
            entries: entries,
        };
    }

    /// Reconstruct a dense `DMatrix` from Matrix Market entries.
    pub fn to_dense(): DMatrix {
        let out = DMatrix.zeros(_.nrows_val, _.ncols_val);
        let k: usize = 0;
        while (k < _.entries.len) {
            let e = _.entries[k];
            out.set(e.row, e.col, e.value);
            if (_.symmetry == .Symmetric && e.row != e.col) {
                out.set(e.col, e.row, e.value);
            } else if (_.symmetry == .SkewSymmetric && e.row != e.col) {
                out.set(e.col, e.row, -e.value);
            }
            k = k + 1;
        }
        return out;
    }
}

/// Property-testing strategy generator (`nalgebra::proptest`).
@cfg(FEATURE_PROPTEST)
@[Copy, Clone, Debug, PartialEq]
pub struct ProptestRange {
    /// Minimum scalar value.
    pub min_val: f64;
    /// Maximum scalar value.
    pub max_val: f64;

    /// Construct a scalar range `[min_val, max_val]`.
    pub static fn new(min_v: f64, max_v: f64): ProptestRange {
        return ProptestRange{ min_val: min_v, max_val: max_v };
    }

    /// Generate a random `DMatrix` of shape `(nr, nc)` (`proptest::matrix`).
    pub fn gen_matrix(nr: usize, nc: usize, rng: *NaRng): DMatrix {
        let m = DMatrix.zeros(nr, nc);
        let c: usize = 0;
        while (c < nc) {
            let r: usize = 0;
            while (r < nr) {
                m.set(r, c, rng.next_range(_.min_val, _.max_val));
                r = r + 1;
            }
            c = c + 1;
        }
        return m;
    }

    /// Generate a random `DVector` of length `n` (`proptest::vector`).
    pub fn gen_vector(n: usize, rng: *NaRng): DVector {
        let v = DVector.zeros(n);
        let k: usize = 0;
        while (k < n) {
            v.data[k] = rng.next_range(_.min_val, _.max_val);
            k = k + 1;
        }
        return v;
    }

    /// Generate a random `Point3` (`proptest::point3`).
    pub fn gen_point3(rng: *NaRng): Point3 {
        return Point3.new(
            rng.next_range(_.min_val, _.max_val),
            rng.next_range(_.min_val, _.max_val),
            rng.next_range(_.min_val, _.max_val),
        );
    }

    /// Generate a random `UnitQuaternion` (`proptest::unit_quaternion`).
    pub fn gen_unit_quaternion(rng: *NaRng): UnitQuaternion {
        let ax = Vector3.new(rng.next_normal(), rng.next_normal(), rng.next_normal());
        let ang = rng.next_range(-NA_PI, NA_PI);
        return UnitQuaternion.from_scaled_axis(ax.normalize().scale(ang));
    }

    /// Generate a random `Isometry3` (`proptest::isometry3`).
    pub fn gen_isometry3(rng: *NaRng): Isometry3 {
        let t = Vector3.new(
            rng.next_range(_.min_val, _.max_val),
            rng.next_range(_.min_val, _.max_val),
            rng.next_range(_.min_val, _.max_val),
        );
        let q = _.gen_unit_quaternion(rng);
        return Isometry3{ rotation: q, translation: Isometry3.from_translation(t.x, t.y, t.z).translation };
    }
}
/// Generate a random symmetric `dim x dim` matrix from `rng`.
@cfg(FEATURE_DEBUG)
pub fn debug_random_symmetric(dim: usize, rng: *NaRng): DMatrix {
    let m = DMatrix.zeros(dim, dim);
    let c: usize = 0;
    while (c < dim) {
        let r = c;
        while (r < dim) {
            let v = rng.next_normal();
            m.set(r, c, v);
            m.set(c, r, v);
            r = r + 1;
        }
        c = c + 1;
    }
    return m;
}

/// Generate a random diagonally dominant invertible `dim x dim` matrix from `rng`.
@cfg(FEATURE_DEBUG)
pub fn debug_random_invertible(dim: usize, rng: *NaRng): DMatrix {
    let m = DMatrix.zeros(dim, dim);
    let r: usize = 0;
    while (r < dim) {
        let row_sum: f64 = 0.0;
        let c: usize = 0;
        while (c < dim) {
            if (r != c) {
                let v = rng.next_range(-1.0, 1.0);
                m.set(r, c, v);
                row_sum = row_sum + na_abs(v);
            }
            c = c + 1;
        }
        m.set(r, r, row_sum + rng.next_range(1.0, 2.0));
        r = r + 1;
    }
    return m;
}

/// Generate a random upper triangular `dim x dim` matrix with positive diagonal.
@cfg(FEATURE_DEBUG)
pub fn debug_random_upper_triangular(dim: usize, rng: *NaRng): DMatrix {
    let m = DMatrix.zeros(dim, dim);
    let c: usize = 0;
    while (c < dim) {
        let r: usize = 0;
        while (r <= c) {
            let v = if (r == c) { rng.next_range(0.5, 3.0) } else { rng.next_range(-2.0, 2.0) };
            m.set(r, c, v);
            r = r + 1;
        }
        c = c + 1;
    }
    return m;
}

/// Matrix Market sparsity density `nnz / (nrows * ncols)`.
@cfg(FEATURE_IO)
pub fn matrix_market_density(mm: MatrixMarket): f64 {
    let total = mm.nrows_val * mm.ncols_val;
    if (total == 0) {
        return 0.0;
    }
    return (mm.entries.len as f64) / (total as f64);
}

/// Validate all `MatrixMarket` entry indices are strictly within bounds.
@cfg(FEATURE_IO)
pub fn matrix_market_validate(mm: MatrixMarket): bool {
    let k: usize = 0;
    while (k < mm.entries.len) {
        let e = mm.entries[k];
        if (e.row >= mm.nrows_val || e.col >= mm.ncols_val) {
            return false;
        }
        k = k + 1;
    }
    return true;
}

/// Generate a random `Vector2` within `ProptestRange`.
@cfg(FEATURE_PROPTEST)
pub fn proptest_gen_vec2(range: ProptestRange, rng: *NaRng): Vector2 {
    return Vector2.new(
        rng.next_range(range.min_val, range.max_val),
        rng.next_range(range.min_val, range.max_val),
    );
}

/// Generate a random `Vector3` within `ProptestRange`.
@cfg(FEATURE_PROPTEST)
pub fn proptest_gen_vec3(range: ProptestRange, rng: *NaRng): Vector3 {
    return Vector3.new(
        rng.next_range(range.min_val, range.max_val),
        rng.next_range(range.min_val, range.max_val),
        rng.next_range(range.min_val, range.max_val),
    );
}

/// Generate a random lower triangular `dim x dim` matrix with positive diagonal.
@cfg(FEATURE_DEBUG)
pub fn debug_random_lower_triangular(dim: usize, rng: *NaRng): DMatrix {
    return debug_random_upper_triangular(dim, rng).transpose();
}

/// Generate a random skew-symmetric `dim x dim` matrix (`A^T = -A`).
@cfg(FEATURE_DEBUG)
pub fn debug_random_skew_symmetric(dim: usize, rng: *NaRng): DMatrix {
    let m = DMatrix.zeros(dim, dim);
    let c: usize = 0;
    while (c < dim) {
        let r = c + 1;
        while (r < dim) {
            let v = rng.next_normal();
            m.set(r, c, v);
            m.set(c, r, -v);
            r = r + 1;
        }
        c = c + 1;
    }
    return m;
}

/// Generate a random row-stochastic Markov transition matrix (non-negative rows summing to 1).
@cfg(FEATURE_DEBUG)
pub fn debug_random_stochastic(dim: usize, rng: *NaRng): DMatrix {
    let m = DMatrix.zeros(dim, dim);
    let r: usize = 0;
    while (r < dim) {
        let s: f64 = 0.0;
        let c: usize = 0;
        while (c < dim) {
            let v = rng.next_range(0.01, 1.0);
            m.set(r, c, v);
            s = s + v;
            c = c + 1;
        }
        let c2: usize = 0;
        while (c2 < dim) {
            m.set(r, c2, m.get(r, c2) / s);
            c2 = c2 + 1;
        }
        r = r + 1;
    }
    return m;
}

/// Generate a random symmetric tridiagonal `dim x dim` matrix.
@cfg(FEATURE_DEBUG)
pub fn debug_random_tridiagonal(dim: usize, rng: *NaRng): DMatrix {
    let m = DMatrix.zeros(dim, dim);
    let k: usize = 0;
    while (k < dim) {
        m.set(k, k, rng.next_range(1.0, 5.0));
        if (k + 1 < dim) {
            let off = rng.next_range(-1.0, 1.0);
            m.set(k, k + 1, off);
            m.set(k + 1, k, off);
        }
        k = k + 1;
    }
    return m;
}

/// Generate a random banded `dim x dim` matrix with half-bandwidth `bw`.
@cfg(FEATURE_DEBUG)
pub fn debug_random_banded(dim: usize, bw: usize, rng: *NaRng): DMatrix {
    let m = DMatrix.zeros(dim, dim);
    let c: usize = 0;
    while (c < dim) {
        let r: usize = 0;
        while (r < dim) {
            let dist = if (r >= c) { r - c } else { c - r };
            if (dist <= bw) {
                m.set(r, c, rng.next_range(-2.0, 2.0));
            }
            r = r + 1;
        }
        c = c + 1;
    }
    return m;
}

/// Transpose a `MatrixMarket` coordinate representation.
@cfg(FEATURE_IO)
pub fn matrix_market_transpose(mm: MatrixMarket): MatrixMarket {
    let entries: []MatrixMarketEntry = [];
    let k: usize = 0;
    while (k < mm.entries.len) {
        let e = mm.entries[k];
        entries.push(MatrixMarketEntry{ row: e.col, col: e.row, value: e.value });
        k = k + 1;
    }
    return MatrixMarket{
        nrows_val: mm.ncols_val,
        ncols_val: mm.nrows_val,
        symmetry: mm.symmetry,
        entries: entries,
    };
}

/// Return number of non-zero entries in `MatrixMarket`.
@cfg(FEATURE_IO)
pub fn matrix_market_nnz(mm: MatrixMarket): usize {
    return mm.entries.len;
}

/// Check whether `MatrixMarket` represents a square matrix.
@cfg(FEATURE_IO)
pub fn matrix_market_is_square(mm: MatrixMarket): bool {
    return mm.nrows_val == mm.ncols_val;
}

/// Generate a random SPD `dim x dim` matrix for property testing (`proptest_gen_spd`).
@cfg(FEATURE_PROPTEST)
pub fn proptest_gen_spd(dim: usize, rng: *NaRng): DMatrix {
    return RandomSDP.new(dim, rng).unwrap();
}

/// Generate a random orthogonal `dim x dim` matrix for property testing (`proptest_gen_orthogonal`).
@cfg(FEATURE_PROPTEST)
pub fn proptest_gen_orthogonal(dim: usize, rng: *NaRng): DMatrix {
    return RandomOrthogonal.new(dim, rng).unwrap();
}

/// Static 2x2 random orthogonal matrix generator (`RandomOrthogonal2`).
@cfg(FEATURE_DEBUG)
pub fn debug_random_orthogonal_2(rng: *NaRng): DMatrix {
    return RandomOrthogonal.new(2, rng).unwrap();
}

/// Static 3x3 random orthogonal matrix generator (`RandomOrthogonal3`).
@cfg(FEATURE_DEBUG)
pub fn debug_random_orthogonal_3(rng: *NaRng): DMatrix {
    return RandomOrthogonal.new(3, rng).unwrap();
}

/// Static 2x2 random SPD matrix generator (`RandomSDP2`).
@cfg(FEATURE_DEBUG)
pub fn debug_random_sdp_2(rng: *NaRng): DMatrix {
    return RandomSDP.new(2, rng).unwrap();
}

/// Static 3x3 random SPD matrix generator (`RandomSDP3`).
@cfg(FEATURE_DEBUG)
pub fn debug_random_sdp_3(rng: *NaRng): DMatrix {
    return RandomSDP.new(3, rng).unwrap();
}

/// Generate a random rank-`k` `nr x nc` matrix for low-rank SVD testing.
@cfg(FEATURE_DEBUG)
pub fn debug_random_low_rank(nr: usize, nc: usize, rk: usize, rng: *NaRng): DMatrix {
    let u = DMatrix.zeros(nr, rk);
    let v = DMatrix.zeros(rk, nc);
    let c: usize = 0;
    while (c < rk) {
        let r: usize = 0;
        while (r < nr) { u.set(r, c, rng.next_normal()); r = r + 1; }
        c = c + 1;
    }
    let c2: usize = 0;
    while (c2 < nc) {
        let r2: usize = 0;
        while (r2 < rk) { v.set(r2, c2, rng.next_normal()); r2 = r2 + 1; }
        c2 = c2 + 1;
    }
    return u.mul(v);
}

/// Generate a random Hilbert-perturbed ill-conditioned matrix of size `n x n`.
@cfg(FEATURE_DEBUG)
pub fn debug_random_ill_conditioned(n: usize, noise: f64, rng: *NaRng): DMatrix {
    let m = DMatrix.zeros(n, n);
    let c: usize = 0;
    while (c < n) {
        let r: usize = 0;
        while (r < n) {
            m.set(r, c, 1.0 / ((r + c + 1) as f64) + rng.next_range(-noise, noise));
            r = r + 1;
        }
        c = c + 1;
    }
    return m;
}

/// Proptest generator for a batch of `count` random `Point3`s.
@cfg(FEATURE_PROPTEST)
pub fn proptest_gen_point3_batch(range: ProptestRange, count: usize, rng: *NaRng): []Point3 {
    let out: []Point3 = [];
    let k: usize = 0;
    while (k < count) { out.push(range.gen_point3(rng)); k = k + 1; }
    return out;
}

/// Proptest generator for a batch of `count` random `UnitQuaternion`s.
@cfg(FEATURE_PROPTEST)
pub fn proptest_gen_quat_batch(range: ProptestRange, count: usize, rng: *NaRng): []UnitQuaternion {
    let out: []UnitQuaternion = [];
    let k: usize = 0;
    while (k < count) { out.push(range.gen_unit_quaternion(rng)); k = k + 1; }
    return out;
}

/// Proptest generator for a batch of `count` random `Isometry3` poses.
@cfg(FEATURE_PROPTEST)
pub fn proptest_gen_iso3_batch(range: ProptestRange, count: usize, rng: *NaRng): []Isometry3 {
    let out: []Isometry3 = [];
    let k: usize = 0;
    while (k < count) { out.push(range.gen_isometry3(rng)); k = k + 1; }
    return out;
}

/// Property-test invariant checker: verify `Q^T * Q == I` within `eps`.
@cfg(FEATURE_PROPTEST)
pub fn prop_check_orthogonal(q: DMatrix, eps: f64): bool {
    let n = q.ncols_val;
    let prod = q.transpose().mul(q);
    return prod.sub(DMatrix.identity(n, n)).amax() <= eps;
}

/// Property-test invariant checker: verify `A == A^T` within `eps`.
@cfg(FEATURE_PROPTEST)
pub fn prop_check_symmetric(a: DMatrix, eps: f64): bool {
    return a.is_symmetric(eps);
}

/// Property-test invariant checker: verify `Isometry3` preserves Euclidean distance between `p1` and `p2`.
@cfg(FEATURE_PROPTEST)
pub fn prop_check_isometry3_distance(iso: Isometry3, p1: Point3, p2: Point3, eps: f64): bool {
    let d_before = p1.distance(p2);
    let d_after = iso.transform_point(p1).distance(iso.transform_point(p2));
    return na_abs(d_before - d_after) <= eps;
}

/// Property-test invariant checker: verify `Isometry3 * Isometry3^-1 == Identity`.
@cfg(FEATURE_PROPTEST)
pub fn prop_check_isometry3_inverse(iso: Isometry3, eps: f64): bool {
    return iso.mul(iso.inverse()).approx_eq(Isometry3.identity(), eps);
}

/// Property-test invariant checker: verify `UnitQuaternion` preserves `Vector3` norm.
@cfg(FEATURE_PROPTEST)
pub fn prop_check_quat_norm_preserved(q: UnitQuaternion, v: Vector3, eps: f64): bool {
    return na_abs(v.norm() - q.transform_vector(v).norm()) <= eps;
}

/// Filter `MatrixMarket` entries keeping only those with `|value| > threshold`.
@cfg(FEATURE_IO)
pub fn matrix_market_prune(mm: MatrixMarket, threshold: f64): MatrixMarket {
    let kept: []MatrixMarketEntry = [];
    let k: usize = 0;
    while (k < mm.entries.len) {
        if (na_abs(mm.entries[k].value) > threshold) {
            kept.push(mm.entries[k]);
        }
        k = k + 1;
    }
    return MatrixMarket{
        nrows_val: mm.nrows_val,
        ncols_val: mm.ncols_val,
        symmetry: mm.symmetry,
        entries: kept,
    };
}

/// Scale all `MatrixMarket` entries by `factor`.
@cfg(FEATURE_IO)
pub fn matrix_market_scale(mm: MatrixMarket, factor: f64): MatrixMarket {
    let scaled: []MatrixMarketEntry = [];
    let k: usize = 0;
    while (k < mm.entries.len) {
        let e = mm.entries[k];
        scaled.push(MatrixMarketEntry{ row: e.row, col: e.col, value: e.value * factor });
        k = k + 1;
    }
    return MatrixMarket{
        nrows_val: mm.nrows_val,
        ncols_val: mm.ncols_val,
        symmetry: mm.symmetry,
        entries: scaled,
    };
}

/// Summary report of numerical linear algebra verification metrics.
@[Copy, Clone, Debug, PartialEq]
pub struct NumericalAuditReport {
    /// Residual norm `||A * x - b||`.
    pub residual_norm: f64;
    /// Orthogonality error `||Q^T * Q - I||`.
    pub orthogonality_error: f64;
    /// Symmetry error `||A - A^T||`.
    pub symmetry_error: f64;
    /// Whether all metrics passed tolerance.
    pub passed: bool;

    /// Construct a `NumericalAuditReport` checking against `tol`.
    pub static fn evaluate(res: f64, ortho: f64, sym: f64, tol: f64): NumericalAuditReport {
        return NumericalAuditReport{
            residual_norm: res,
            orthogonality_error: ortho,
            symmetry_error: sym,
            passed: res <= tol && ortho <= tol && sym <= tol,
        };
    }
}

/// Measure symmetry deviation `||A - A^T||_F`.
@cfg(FEATURE_DEBUG)
pub fn debug_symmetry_error(m: DMatrix): f64 {
    return m.sub(m.transpose()).norm();
}

/// Measure orthogonality deviation `||Q^T * Q - I||_F`.
@cfg(FEATURE_DEBUG)
pub fn debug_orthogonality_error(q: DMatrix): f64 {
    let nc = q.ncols_val;
    return q.transpose().mul(q).sub(DMatrix.identity(nc, nc)).norm();
}

/// Generate a random permutation matrix of size `n x n`.
@cfg(FEATURE_DEBUG)
pub fn debug_random_permutation_matrix(n: usize, rng: *NaRng): DMatrix {
    let perm: []usize = [];
    let idx: usize = 0;
    while (idx < n) { perm.push(idx); idx = idx + 1; }
    let i_idx: usize = 0;
    while (i_idx < n) {
        let j_idx = ((rng.next_u64() as usize) % (n - i_idx)) + i_idx;
        let tmp = perm[i_idx];
        perm[i_idx] = perm[j_idx];
        perm[j_idx] = tmp;
        i_idx = i_idx + 1;
    }
    let m = DMatrix.zeros(n, n);
    let r: usize = 0;
    while (r < n) { m.set(r, perm[r], 1.0); r = r + 1; }
    return m;
}

/// Generate a random Vandermonde matrix from uniform nodes in `[lo, hi]`.
@cfg(FEATURE_DEBUG)
pub fn debug_random_vandermonde(nr: usize, nc: usize, lo: f64, hi: f64, rng: *NaRng): DMatrix {
    let xs: []f64 = [];
    let r: usize = 0;
    while (r < nr) { xs.push(rng.next_range(lo, hi)); r = r + 1; }
    let m = DMatrix.zeros(nr, nc);
    let r2: usize = 0;
    while (r2 < nr) {
        let p: f64 = 1.0;
        let c: usize = 0;
        while (c < nc) { m.set(r2, c, p); p = p * xs[r2]; c = c + 1; }
        r2 = r2 + 1;
    }
    return m;
}

/// Static 3x3 tridiagonal matrix (`DebugTridiag3`).
@[Copy, Clone, Debug, PartialEq]
pub struct DebugTridiag3 {
    /// Sub-diagonal entries (`2`).
    pub sub_diag: [2]f64;
    /// Main diagonal entries (`3`).
    pub main_diag: [3]f64;
    /// Super-diagonal entries (`2`).
    pub sup_diag: [2]f64;

    /// Construct a zero 3x3 tridiagonal matrix.
    pub static fn zeros(): DebugTridiag3 {
        let lo: [2]f64 = [0.0, 0.0];
        let md: [3]f64 = [0.0, 0.0, 0.0];
        let hi: [2]f64 = [0.0, 0.0];
        return DebugTridiag3{ sub_diag: lo, main_diag: md, sup_diag: hi };
    }

    /// Construct a 1D discrete Laplacian tridiagonal matrix (`[-1, 2, -1]`).
    pub static fn laplacian(): DebugTridiag3 {
        let m = DebugTridiag3.zeros();
        let k: usize = 0;
        while (k < 3) { m.main_diag[k] = 2.0; k = k + 1; }
        let j: usize = 0;
        while (j < 2) { m.sub_diag[j] = -1.0; m.sup_diag[j] = -1.0; j = j + 1; }
        return m;
    }

    /// Trace `sum(main_diag)`.
    pub fn trace(): f64 {
        let acc: f64 = 0.0;
        let k: usize = 0;
        while (k < 3) { acc = acc + _.main_diag[k]; k = k + 1; }
        return acc;
    }

    /// Matrix-vector product `self * v`.
    pub fn mul_vec_buf(v: [3]f64): [3]f64 {
        let out: [3]f64 = [0.0, 0.0, 0.0];
        let k: usize = 0;
        while (k < 3) {
            let acc = _.main_diag[k] * v[k];
            if (k > 0) { acc = acc + _.sub_diag[k - 1] * v[k - 1]; }
            if (k + 1 < 3) { acc = acc + _.sup_diag[k] * v[k + 1]; }
            out[k] = acc;
            k = k + 1;
        }
        return out;
    }

    /// Addition of two tridiagonal matrices.
    pub fn add(rhs: DebugTridiag3): DebugTridiag3 {
        let out = DebugTridiag3.zeros();
        let k: usize = 0;
        while (k < 3) { out.main_diag[k] = _.main_diag[k] + rhs.main_diag[k]; k = k + 1; }
        let j: usize = 0;
        while (j < 2) {
            out.sub_diag[j] = _.sub_diag[j] + rhs.sub_diag[j];
            out.sup_diag[j] = _.sup_diag[j] + rhs.sup_diag[j];
            j = j + 1;
        }
        return out;
    }

    /// Scalar multiplication.
    pub fn scale(s: f64): DebugTridiag3 {
        let out = DebugTridiag3.zeros();
        let k: usize = 0;
        while (k < 3) { out.main_diag[k] = _.main_diag[k] * s; k = k + 1; }
        let j: usize = 0;
        while (j < 2) {
            out.sub_diag[j] = _.sub_diag[j] * s;
            out.sup_diag[j] = _.sup_diag[j] * s;
            j = j + 1;
        }
        return out;
    }

    /// Determinant via 3-term recurrence `d_k = a_k * d_(k-1) - b_(k-1) * c_(k-1) * d_(k-2)`.
    pub fn determinant(): f64 {
        let d_prev2: f64 = 1.0;
        let d_prev1 = _.main_diag[0];
        let k: usize = 1;
        while (k < 3) {
            let d_curr = _.main_diag[k] * d_prev1 - _.sub_diag[k - 1] * _.sup_diag[k - 1] * d_prev2;
            d_prev2 = d_prev1;
            d_prev1 = d_curr;
            k = k + 1;
        }
        return d_prev1;
    }
}


/// Static 4x4 tridiagonal matrix (`DebugTridiag4`).
@[Copy, Clone, Debug, PartialEq]
pub struct DebugTridiag4 {
    /// Sub-diagonal entries (`3`).
    pub sub_diag: [3]f64;
    /// Main diagonal entries (`4`).
    pub main_diag: [4]f64;
    /// Super-diagonal entries (`3`).
    pub sup_diag: [3]f64;

    /// Construct a zero 4x4 tridiagonal matrix.
    pub static fn zeros(): DebugTridiag4 {
        let lo: [3]f64 = [0.0, 0.0, 0.0];
        let md: [4]f64 = [0.0, 0.0, 0.0, 0.0];
        let hi: [3]f64 = [0.0, 0.0, 0.0];
        return DebugTridiag4{ sub_diag: lo, main_diag: md, sup_diag: hi };
    }

    /// Construct a 1D discrete Laplacian tridiagonal matrix (`[-1, 2, -1]`).
    pub static fn laplacian(): DebugTridiag4 {
        let m = DebugTridiag4.zeros();
        let k: usize = 0;
        while (k < 4) { m.main_diag[k] = 2.0; k = k + 1; }
        let j: usize = 0;
        while (j < 3) { m.sub_diag[j] = -1.0; m.sup_diag[j] = -1.0; j = j + 1; }
        return m;
    }

    /// Trace `sum(main_diag)`.
    pub fn trace(): f64 {
        let acc: f64 = 0.0;
        let k: usize = 0;
        while (k < 4) { acc = acc + _.main_diag[k]; k = k + 1; }
        return acc;
    }

    /// Matrix-vector product `self * v`.
    pub fn mul_vec_buf(v: [4]f64): [4]f64 {
        let out: [4]f64 = [0.0, 0.0, 0.0, 0.0];
        let k: usize = 0;
        while (k < 4) {
            let acc = _.main_diag[k] * v[k];
            if (k > 0) { acc = acc + _.sub_diag[k - 1] * v[k - 1]; }
            if (k + 1 < 4) { acc = acc + _.sup_diag[k] * v[k + 1]; }
            out[k] = acc;
            k = k + 1;
        }
        return out;
    }

    /// Addition of two tridiagonal matrices.
    pub fn add(rhs: DebugTridiag4): DebugTridiag4 {
        let out = DebugTridiag4.zeros();
        let k: usize = 0;
        while (k < 4) { out.main_diag[k] = _.main_diag[k] + rhs.main_diag[k]; k = k + 1; }
        let j: usize = 0;
        while (j < 3) {
            out.sub_diag[j] = _.sub_diag[j] + rhs.sub_diag[j];
            out.sup_diag[j] = _.sup_diag[j] + rhs.sup_diag[j];
            j = j + 1;
        }
        return out;
    }

    /// Scalar multiplication.
    pub fn scale(s: f64): DebugTridiag4 {
        let out = DebugTridiag4.zeros();
        let k: usize = 0;
        while (k < 4) { out.main_diag[k] = _.main_diag[k] * s; k = k + 1; }
        let j: usize = 0;
        while (j < 3) {
            out.sub_diag[j] = _.sub_diag[j] * s;
            out.sup_diag[j] = _.sup_diag[j] * s;
            j = j + 1;
        }
        return out;
    }

    /// Determinant via 3-term recurrence `d_k = a_k * d_(k-1) - b_(k-1) * c_(k-1) * d_(k-2)`.
    pub fn determinant(): f64 {
        let d_prev2: f64 = 1.0;
        let d_prev1 = _.main_diag[0];
        let k: usize = 1;
        while (k < 4) {
            let d_curr = _.main_diag[k] * d_prev1 - _.sub_diag[k - 1] * _.sup_diag[k - 1] * d_prev2;
            d_prev2 = d_prev1;
            d_prev1 = d_curr;
            k = k + 1;
        }
        return d_prev1;
    }
}


/// Static 5x5 tridiagonal matrix (`DebugTridiag5`).
@[Copy, Clone, Debug, PartialEq]
pub struct DebugTridiag5 {
    /// Sub-diagonal entries (`4`).
    pub sub_diag: [4]f64;
    /// Main diagonal entries (`5`).
    pub main_diag: [5]f64;
    /// Super-diagonal entries (`4`).
    pub sup_diag: [4]f64;

    /// Construct a zero 5x5 tridiagonal matrix.
    pub static fn zeros(): DebugTridiag5 {
        let lo: [4]f64 = [0.0, 0.0, 0.0, 0.0];
        let md: [5]f64 = [0.0, 0.0, 0.0, 0.0, 0.0];
        let hi: [4]f64 = [0.0, 0.0, 0.0, 0.0];
        return DebugTridiag5{ sub_diag: lo, main_diag: md, sup_diag: hi };
    }

    /// Construct a 1D discrete Laplacian tridiagonal matrix (`[-1, 2, -1]`).
    pub static fn laplacian(): DebugTridiag5 {
        let m = DebugTridiag5.zeros();
        let k: usize = 0;
        while (k < 5) { m.main_diag[k] = 2.0; k = k + 1; }
        let j: usize = 0;
        while (j < 4) { m.sub_diag[j] = -1.0; m.sup_diag[j] = -1.0; j = j + 1; }
        return m;
    }

    /// Trace `sum(main_diag)`.
    pub fn trace(): f64 {
        let acc: f64 = 0.0;
        let k: usize = 0;
        while (k < 5) { acc = acc + _.main_diag[k]; k = k + 1; }
        return acc;
    }

    /// Matrix-vector product `self * v`.
    pub fn mul_vec_buf(v: [5]f64): [5]f64 {
        let out: [5]f64 = [0.0, 0.0, 0.0, 0.0, 0.0];
        let k: usize = 0;
        while (k < 5) {
            let acc = _.main_diag[k] * v[k];
            if (k > 0) { acc = acc + _.sub_diag[k - 1] * v[k - 1]; }
            if (k + 1 < 5) { acc = acc + _.sup_diag[k] * v[k + 1]; }
            out[k] = acc;
            k = k + 1;
        }
        return out;
    }

    /// Addition of two tridiagonal matrices.
    pub fn add(rhs: DebugTridiag5): DebugTridiag5 {
        let out = DebugTridiag5.zeros();
        let k: usize = 0;
        while (k < 5) { out.main_diag[k] = _.main_diag[k] + rhs.main_diag[k]; k = k + 1; }
        let j: usize = 0;
        while (j < 4) {
            out.sub_diag[j] = _.sub_diag[j] + rhs.sub_diag[j];
            out.sup_diag[j] = _.sup_diag[j] + rhs.sup_diag[j];
            j = j + 1;
        }
        return out;
    }

    /// Scalar multiplication.
    pub fn scale(s: f64): DebugTridiag5 {
        let out = DebugTridiag5.zeros();
        let k: usize = 0;
        while (k < 5) { out.main_diag[k] = _.main_diag[k] * s; k = k + 1; }
        let j: usize = 0;
        while (j < 4) {
            out.sub_diag[j] = _.sub_diag[j] * s;
            out.sup_diag[j] = _.sup_diag[j] * s;
            j = j + 1;
        }
        return out;
    }

    /// Determinant via 3-term recurrence `d_k = a_k * d_(k-1) - b_(k-1) * c_(k-1) * d_(k-2)`.
    pub fn determinant(): f64 {
        let d_prev2: f64 = 1.0;
        let d_prev1 = _.main_diag[0];
        let k: usize = 1;
        while (k < 5) {
            let d_curr = _.main_diag[k] * d_prev1 - _.sub_diag[k - 1] * _.sup_diag[k - 1] * d_prev2;
            d_prev2 = d_prev1;
            d_prev1 = d_curr;
            k = k + 1;
        }
        return d_prev1;
    }
}


/// Static 6x6 tridiagonal matrix (`DebugTridiag6`).
@[Copy, Clone, Debug, PartialEq]
pub struct DebugTridiag6 {
    /// Sub-diagonal entries (`5`).
    pub sub_diag: [5]f64;
    /// Main diagonal entries (`6`).
    pub main_diag: [6]f64;
    /// Super-diagonal entries (`5`).
    pub sup_diag: [5]f64;

    /// Construct a zero 6x6 tridiagonal matrix.
    pub static fn zeros(): DebugTridiag6 {
        let lo: [5]f64 = [0.0, 0.0, 0.0, 0.0, 0.0];
        let md: [6]f64 = [0.0, 0.0, 0.0, 0.0, 0.0, 0.0];
        let hi: [5]f64 = [0.0, 0.0, 0.0, 0.0, 0.0];
        return DebugTridiag6{ sub_diag: lo, main_diag: md, sup_diag: hi };
    }

    /// Construct a 1D discrete Laplacian tridiagonal matrix (`[-1, 2, -1]`).
    pub static fn laplacian(): DebugTridiag6 {
        let m = DebugTridiag6.zeros();
        let k: usize = 0;
        while (k < 6) { m.main_diag[k] = 2.0; k = k + 1; }
        let j: usize = 0;
        while (j < 5) { m.sub_diag[j] = -1.0; m.sup_diag[j] = -1.0; j = j + 1; }
        return m;
    }

    /// Trace `sum(main_diag)`.
    pub fn trace(): f64 {
        let acc: f64 = 0.0;
        let k: usize = 0;
        while (k < 6) { acc = acc + _.main_diag[k]; k = k + 1; }
        return acc;
    }

    /// Matrix-vector product `self * v`.
    pub fn mul_vec_buf(v: [6]f64): [6]f64 {
        let out: [6]f64 = [0.0, 0.0, 0.0, 0.0, 0.0, 0.0];
        let k: usize = 0;
        while (k < 6) {
            let acc = _.main_diag[k] * v[k];
            if (k > 0) { acc = acc + _.sub_diag[k - 1] * v[k - 1]; }
            if (k + 1 < 6) { acc = acc + _.sup_diag[k] * v[k + 1]; }
            out[k] = acc;
            k = k + 1;
        }
        return out;
    }

    /// Addition of two tridiagonal matrices.
    pub fn add(rhs: DebugTridiag6): DebugTridiag6 {
        let out = DebugTridiag6.zeros();
        let k: usize = 0;
        while (k < 6) { out.main_diag[k] = _.main_diag[k] + rhs.main_diag[k]; k = k + 1; }
        let j: usize = 0;
        while (j < 5) {
            out.sub_diag[j] = _.sub_diag[j] + rhs.sub_diag[j];
            out.sup_diag[j] = _.sup_diag[j] + rhs.sup_diag[j];
            j = j + 1;
        }
        return out;
    }

    /// Scalar multiplication.
    pub fn scale(s: f64): DebugTridiag6 {
        let out = DebugTridiag6.zeros();
        let k: usize = 0;
        while (k < 6) { out.main_diag[k] = _.main_diag[k] * s; k = k + 1; }
        let j: usize = 0;
        while (j < 5) {
            out.sub_diag[j] = _.sub_diag[j] * s;
            out.sup_diag[j] = _.sup_diag[j] * s;
            j = j + 1;
        }
        return out;
    }

    /// Determinant via 3-term recurrence `d_k = a_k * d_(k-1) - b_(k-1) * c_(k-1) * d_(k-2)`.
    pub fn determinant(): f64 {
        let d_prev2: f64 = 1.0;
        let d_prev1 = _.main_diag[0];
        let k: usize = 1;
        while (k < 6) {
            let d_curr = _.main_diag[k] * d_prev1 - _.sub_diag[k - 1] * _.sup_diag[k - 1] * d_prev2;
            d_prev2 = d_prev1;
            d_prev1 = d_curr;
            k = k + 1;
        }
        return d_prev1;
    }
}
