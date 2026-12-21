// packages/numpy/src/linalg_decomp.cp — Matrix Decompositions (LU, QR, Jacobi Eigen, Gauss-Jordan Inverse) & Special Matrices

const std = @import("std");
import { NumpyErr } from "./error.cp";
import { Shape } from "./shape_strides.cp";
import { NdArrayF64 } from "./array_f64.cp";
import { matmul2D, trace2D } from "./sum_products.cp";

pub struct LuResult {
    pub l: NdArrayF64;
    pub u: NdArrayF64;
    pub perm: []usize;
    pub sign: f64;
    pub allocator: std.mem.Allocator;

    pub fn deinit(*_) {
        _.l.deinit();
        _.u.deinit();
        if (_.perm.len > 0) {
            unsafe { _.allocator.free(_.perm); }
        }
        _.perm = &.{};
    }

    pub fn determinant(): f64 {
        const n = _.u.shape.dims[0];
        let det = _.sign;
        let i: usize = 0;
        while (i < n) {
            det = det * _.u.data[i * n + i];
            i = i + 1;
        }
        return det;
    }
}

pub fn luDecompose(allocator: std.mem.Allocator, a: NdArrayF64): !LuResult {
    if (a.shape.ndim != 2 || a.shape.dims[0] != a.shape.dims[1]) {
        return NumpyErr.ShapeMismatch;
    }
    const n = a.shape.dims[0];
    let u = try a.clone(allocator);
    let l = try NdArrayF64.identity(allocator, n);
    let perm = try unsafe { allocator.alloc(usize, n) };
    let i: usize = 0;
    while (i < n) { perm[i] = i; i = i + 1; }
    let sign: f64 = 1.0;

    let col: usize = 0;
    while (col < n) {
        let piv = col;
        let max_v = @abs(u.data[col * n + col]);
        let r: usize = col + 1;
        while (r < n) {
            const v = @abs(u.data[r * n + col]);
            if (v > max_v) {
                max_v = v;
                piv = r;
            }
            r = r + 1;
        }
        if (piv != col) {
            sign = -sign;
            const tp = perm[col];
            perm[col] = perm[piv];
            perm[piv] = tp;
            let k: usize = col;
            while (k < n) {
                const tmp = u.data[col * n + k];
                u.data[col * n + k] = u.data[piv * n + k];
                u.data[piv * n + k] = tmp;
                k = k + 1;
            }
            k = 0;
            while (k < col) {
                const tmp2 = l.data[col * n + k];
                l.data[col * n + k] = l.data[piv * n + k];
                l.data[piv * n + k] = tmp2;
                k = k + 1;
            }
        }
        const diag = u.data[col * n + col];
        if (@abs(diag) > 1e-15) {
            r = col + 1;
            while (r < n) {
                const factor = u.data[r * n + col] / diag;
                l.data[r * n + col] = factor;
                let k: usize = col;
                while (k < n) {
                    u.data[r * n + k] = u.data[r * n + k] - factor * u.data[col * n + k];
                    k = k + 1;
                }
                r = r + 1;
            }
        }
        col = col + 1;
    }

    return LuResult {
        l: l,
        u: u,
        perm: perm,
        sign: sign,
        allocator: allocator,
    };
}

pub struct QrResult {
    pub q: NdArrayF64;
    pub r: NdArrayF64;

    pub fn deinit(*_) {
        _.q.deinit();
        _.r.deinit();
    }
}

// Modified Gram-Schmidt QR decomposition (m x n with m >= n)
pub fn qrDecompose(allocator: std.mem.Allocator, a: NdArrayF64): !QrResult {
    if (a.shape.ndim != 2) { return NumpyErr.DimensionMismatch; }
    const m = a.shape.dims[0];
    const n = a.shape.dims[1];
    if (m < n) { return NumpyErr.ShapeMismatch; }
    let q = try NdArrayF64.zeros(allocator, Shape.d2(m, n));
    let r = try NdArrayF64.zeros(allocator, Shape.d2(n, n));

    // Copy A into Q as initial column vectors
    let i: usize = 0;
    while (i < m) {
        let j: usize = 0;
        while (j < n) {
            q.data[i * n + j] = a.data[i * n + j];
            j = j + 1;
        }
        i = i + 1;
    }

    let j: usize = 0;
    while (j < n) {
        let k: usize = 0;
        while (k < j) {
            let dot_val: f64 = 0.0;
            i = 0;
            while (i < m) {
                dot_val = dot_val + q.data[i * n + k] * q.data[i * n + j];
                i = i + 1;
            }
            r.data[k * n + j] = dot_val;
            i = 0;
            while (i < m) {
                q.data[i * n + j] = q.data[i * n + j] - dot_val * q.data[i * n + k];
                i = i + 1;
            }
            k = k + 1;
        }
        let norm_sq: f64 = 0.0;
        i = 0;
        while (i < m) {
            const v = q.data[i * n + j];
            norm_sq = norm_sq + v * v;
            i = i + 1;
        }
        const nrm = @sqrt(norm_sq);
        r.data[j * n + j] = nrm;
        if (nrm > 1e-15) {
            const inv_n = 1.0 / nrm;
            i = 0;
            while (i < m) {
                q.data[i * n + j] = q.data[i * n + j] * inv_n;
                i = i + 1;
            }
        }
        j = j + 1;
    }
    return QrResult { q: q, r: r };
}

// General N x N Gauss-Jordan matrix inversion
pub fn invNxN(allocator: std.mem.Allocator, a_in: NdArrayF64): !NdArrayF64 {
    if (a_in.shape.ndim != 2 || a_in.shape.dims[0] != a_in.shape.dims[1]) {
        return NumpyErr.ShapeMismatch;
    }
    const n = a_in.shape.dims[0];
    let a = try a_in.clone(allocator);
    defer a.deinit();
    let inv = try NdArrayF64.identity(allocator, n);

    let col: usize = 0;
    while (col < n) {
        let piv = col;
        let max_v = @abs(a.data[col * n + col]);
        let r: usize = col + 1;
        while (r < n) {
            const v = @abs(a.data[r * n + col]);
            if (v > max_v) {
                max_v = v;
                piv = r;
            }
            r = r + 1;
        }
        if (max_v < 1e-15) {
            inv.deinit();
            return NumpyErr.SingularMatrix;
        }
        if (piv != col) {
            let k: usize = 0;
            while (k < n) {
                const ta = a.data[col * n + k];
                a.data[col * n + k] = a.data[piv * n + k];
                a.data[piv * n + k] = ta;
                const ti = inv.data[col * n + k];
                inv.data[col * n + k] = inv.data[piv * n + k];
                inv.data[piv * n + k] = ti;
                k = k + 1;
            }
        }
        const diag_inv = 1.0 / a.data[col * n + col];
        let k: usize = 0;
        while (k < n) {
            a.data[col * n + k] = a.data[col * n + k] * diag_inv;
            inv.data[col * n + k] = inv.data[col * n + k] * diag_inv;
            k = k + 1;
        }
        r = 0;
        while (r < n) {
            if (r != col) {
                const factor = a.data[r * n + col];
                k = 0;
                while (k < n) {
                    a.data[r * n + k] = a.data[r * n + k] - factor * a.data[col * n + k];
                    inv.data[r * n + k] = inv.data[r * n + k] - factor * inv.data[col * n + k];
                    k = k + 1;
                }
            }
            r = r + 1;
        }
        col = col + 1;
    }
    return inv;
}

pub fn matrixPower(allocator: std.mem.Allocator, a: NdArrayF64, power: usize): !NdArrayF64 {
    if (a.shape.ndim != 2 || a.shape.dims[0] != a.shape.dims[1]) {
        return NumpyErr.ShapeMismatch;
    }
    const n = a.shape.dims[0];
    let result = try NdArrayF64.identity(allocator, n);
    if (power == 0) { return result; }
    let base = try a.clone(allocator);
    defer base.deinit();
    let exp = power;
    while (exp > 0) {
        if ((exp & 1) == 1) {
            const next_res = try matmul2D(allocator, result, base);
            result.deinit();
            result = next_res;
        }
        exp = exp >> 1;
        if (exp > 0) {
            const next_base = try matmul2D(allocator, base, base);
            base.deinit();
            base = next_base;
        }
    }
    return result;
}

pub struct EigenSymResult {
    pub eigenvalues: NdArrayF64;
    pub eigenvectors: NdArrayF64;

    pub fn deinit(*_) {
        _.eigenvalues.deinit();
        _.eigenvectors.deinit();
    }
}

// Jacobi symmetric eigenvalue solver
pub fn eighSymmetric(allocator: std.mem.Allocator, a_in: NdArrayF64, max_iters: usize): !EigenSymResult {
    if (a_in.shape.ndim != 2 || a_in.shape.dims[0] != a_in.shape.dims[1]) {
        return NumpyErr.ShapeMismatch;
    }
    const n = a_in.shape.dims[0];
    let a = try a_in.clone(allocator);
    defer a.deinit();
    let v = try NdArrayF64.identity(allocator, n);

    let iter: usize = 0;
    while (iter < max_iters) {
        let p: usize = 0;
        let q: usize = 1;
        let max_off: f64 = 0.0;
        let i: usize = 0;
        while (i < n) {
            let j: usize = i + 1;
            while (j < n) {
                const val = @abs(a.data[i * n + j]);
                if (val > max_off) {
                    max_off = val;
                    p = i;
                    q = j;
                }
                j = j + 1;
            }
            i = i + 1;
        }
        if (max_off < 1e-12) { break; }
        const app = a.data[p * n + p];
        const aqq = a.data[q * n + q];
        const apq = a.data[p * n + q];
        const tau = (aqq - app) / (2.0 * apq);
        const t: f64 = if (tau >= 0.0)
            1.0 / (tau + @sqrt(1.0 + tau * tau))
        else
            -1.0 / (-tau + @sqrt(1.0 + tau * tau));
        const c = 1.0 / @sqrt(1.0 + t * t);
        const s = t * c;

        a.data[p * n + p] = app - t * apq;
        a.data[q * n + q] = aqq + t * apq;
        a.data[p * n + q] = 0.0;
        a.data[q * n + p] = 0.0;

        let k: usize = 0;
        while (k < n) {
            if (k != p && k != q) {
                const akp = a.data[k * n + p];
                const akq = a.data[k * n + q];
                a.data[k * n + p] = c * akp - s * akq;
                a.data[p * n + k] = a.data[k * n + p];
                a.data[k * n + q] = s * akp + c * akq;
                a.data[q * n + k] = a.data[k * n + q];
            }
            const vkp = v.data[k * n + p];
            const vkq = v.data[k * n + q];
            v.data[k * n + p] = c * vkp - s * vkq;
            v.data[k * n + q] = s * vkp + c * vkq;
            k = k + 1;
        }
        iter = iter + 1;
    }

    let evals = try NdArrayF64.zeros(allocator, Shape.d1(n));
    let i: usize = 0;
    while (i < n) {
        evals.data[i] = a.data[i * n + i];
        i = i + 1;
    }
    return EigenSymResult { eigenvalues: evals, eigenvectors: v };
}

// Special matrices: Vandermonde, Hilbert, Toeplitz
pub fn vander(allocator: std.mem.Allocator, x: []const f64, n_cols: usize, increasing: bool): !NdArrayF64 {
    let out = try NdArrayF64.zeros(allocator, Shape.d2(x.len, n_cols));
    let r: usize = 0;
    while (r < x.len) {
        let c: usize = 0;
        while (c < n_cols) {
            const p: usize = if (increasing) c else (n_cols - 1 - c);
            out.data[r * n_cols + c] = std.math.pow(f64, x[r], @as(f64, @floatFromInt(p)));
            c = c + 1;
        }
        r = r + 1;
    }
    return out;
}

pub fn hilbert(allocator: std.mem.Allocator, n: usize): !NdArrayF64 {
    let out = try NdArrayF64.zeros(allocator, Shape.d2(n, n));
    let r: usize = 0;
    while (r < n) {
        let c: usize = 0;
        while (c < n) {
            out.data[r * n + c] = 1.0 / @as(f64, @floatFromInt(r + c + 1));
            c = c + 1;
        }
        r = r + 1;
    }
    return out;
}

pub fn toeplitz(allocator: std.mem.Allocator, col: []const f64, row: []const f64): !NdArrayF64 {
    if (col.len == 0 || row.len == 0) {
        return NumpyErr.InvalidValue;
    }
    const m = col.len;
    const n = row.len;
    let out = try NdArrayF64.zeros(allocator, Shape.d2(m, n));
    let r: usize = 0;
    while (r < m) {
        let c: usize = 0;
        while (c < n) {
            if (r >= c) {
                out.data[r * n + c] = col[r - c];
            } else {
                out.data[r * n + c] = row[c - r];
            }
            c = c + 1;
        }
        r = r + 1;
    }
    return out;
}

pub fn matrixRank(allocator: std.mem.Allocator, a: NdArrayF64, tol: f64): !usize {
    let qr = try qrDecompose(allocator, a);
    defer qr.deinit();
    const n = qr.r.shape.dims[0];
    let rank: usize = 0;
    let i: usize = 0;
    while (i < n) {
        if (@abs(qr.r.data[i * n + i]) > tol) {
            rank = rank + 1;
        }
        i = i + 1;
    }
    return rank;
}

pub fn outerProductSum(a: NdArrayF64, b: NdArrayF64): !f64 {
    if (a.shape.ndim != 1 || b.shape.ndim != 1) {
        return NumpyErr.DimensionMismatch;
    }
    return a.sum() * b.sum();
}

pub fn frobeniusNorm(a: NdArrayF64): f64 {
    let acc: f64 = 0.0;
    let i: usize = 0;
    while (i < a.data.len) {
        acc = acc + a.data[i] * a.data[i];
        i = i + 1;
    }
    return @sqrt(acc);
}

pub fn isSymmetric(a: NdArrayF64, tol: f64): bool {
    if (a.shape.ndim != 2 || a.shape.dims[0] != a.shape.dims[1]) {
        return false;
    }
    const n = a.shape.dims[0];
    let r: usize = 0;
    while (r < n) {
        let c: usize = r + 1;
        while (c < n) {
            if (@abs(a.data[r * n + c] - a.data[c * n + r]) > tol) {
                return false;
            }
            c = c + 1;
        }
        r = r + 1;
    }
    return true;
}

pub fn isOrthogonal(allocator: std.mem.Allocator, a: NdArrayF64, tol: f64): !bool {
    if (a.shape.ndim != 2 || a.shape.dims[0] != a.shape.dims[1]) {
        return false;
    }
    let at = try a.transpose2D(allocator);
    defer at.deinit();
    let prod = try matmul2D(allocator, at, a);
    defer prod.deinit();
    let eye = try NdArrayF64.identity(allocator, a.shape.dims[0]);
    defer eye.deinit();
    return prod.allClose(eye, tol, tol);
}

pub fn traceProduct(a: NdArrayF64, b: NdArrayF64): !f64 {
    if (a.shape.ndim != 2 || b.shape.ndim != 2) {
        return NumpyErr.DimensionMismatch;
    }
    if (a.shape.dims[0] != b.shape.dims[1] || a.shape.dims[1] != b.shape.dims[0]) {
        return NumpyErr.ShapeMismatch;
    }
    const m = a.shape.dims[0];
    const n = a.shape.dims[1];
    let acc: f64 = 0.0;
    let i: usize = 0;
    while (i < m) {
        let j: usize = 0;
        while (j < n) {
            acc = acc + a.data[i * n + j] * b.data[j * m + i];
            j = j + 1;
        }
        i = i + 1;
    }
    return acc;
}

pub fn isPositiveDefinite(allocator: std.mem.Allocator, a: NdArrayF64): !bool {
    if (!isSymmetric(a, 1e-9)) { return false; }
    let eig = try eighSymmetric(allocator, a, 200);
    defer eig.deinit();
    let i: usize = 0;
    while (i < eig.eigenvalues.data.len) {
        if (eig.eigenvalues.data[i] <= 0.0) { return false; }
        i = i + 1;
    }
    return true;
}

pub fn conditionNumberEstimate(allocator: std.mem.Allocator, a: NdArrayF64): !f64 {
    let inv = try invNxN(allocator, a);
    defer inv.deinit();
    return frobeniusNorm(a) * frobeniusNorm(inv);
}

pub fn spectralRadius(allocator: std.mem.Allocator, a: NdArrayF64): !f64 {
    let eig = try eighSymmetric(allocator, a, 200);
    defer eig.deinit();
    let best: f64 = 0.0;
    let i: usize = 0;
    while (i < eig.eigenvalues.data.len) {
        const v = @abs(eig.eigenvalues.data[i]);
        if (v > best) { best = v; }
        i = i + 1;
    }
    return best;
}

pub fn gramMatrix(allocator: std.mem.Allocator, a: NdArrayF64): !NdArrayF64 {
    let at = try a.transpose2D(allocator);
    defer at.deinit();
    return matmul2D(allocator, at, a);
}

pub fn traceOfSquare(a: NdArrayF64): !f64 {
    return traceProduct(a, a);
}

pub fn diagDominant(a: NdArrayF64): bool {
    if (a.shape.ndim != 2 || a.shape.dims[0] != a.shape.dims[1]) {
        return false;
    }
    const n = a.shape.dims[0];
    let r: usize = 0;
    while (r < n) {
        const diag = @abs(a.data[r * n + r]);
        let off: f64 = 0.0;
        let c: usize = 0;
        while (c < n) {
            if (c != r) { off = off + @abs(a.data[r * n + c]); }
            c = c + 1;
        }
        if (diag < off) { return false; }
        r = r + 1;
    }
    return true;
}

pub fn nuclearNormEstimate(allocator: std.mem.Allocator, a: NdArrayF64): !f64 {
    let g = try gramMatrix(allocator, a);
    defer g.deinit();
    let eig = try eighSymmetric(allocator, g, 200);
    defer eig.deinit();
    let acc: f64 = 0.0;
    let i: usize = 0;
    while (i < eig.eigenvalues.data.len) {
        if (eig.eigenvalues.data[i] > 0.0) {
            acc = acc + @sqrt(eig.eigenvalues.data[i]);
        }
        i = i + 1;
    }
    return acc;
}
