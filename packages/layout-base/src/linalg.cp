// packages/layout-base/src/linalg.cp
// 1D/2D Matrix operations and Singular Value Decomposition (SVD)
// Faithful port of util/Matrix.js and util/SVD.js (JamaJS Golub-Reinsch SVD)

const std = @import("std");
import { LayoutError } from "./constants.cp";

/// Dense row-major 2D matrix backed by a flat heap slice.
pub struct Matrix2D {
    pub rows: usize = 0,
    pub cols: usize = 0,
    pub data: []f64,

    pub static fn zeros(alloc: std.mem.Allocator, rows: usize, cols: usize): Matrix2D! {
        const total = rows * cols;
        const buf = try unsafe { alloc.alloc(f64, total) };
        @memset(buf, 0.0);
        return Matrix2D{ rows: rows, cols: cols, data: buf };
    }

    pub static fn fromSlice(alloc: std.mem.Allocator, rows: usize, cols: usize, vals: []const f64): Matrix2D! {
        if (vals.len != rows * cols) return LayoutError.InvalidMatrixDimensions;
        const buf = try unsafe { alloc.dupe(f64, vals) };
        return Matrix2D{ rows: rows, cols: cols, data: buf };
    }

    pub static fn identity(alloc: std.mem.Allocator, n: usize): Matrix2D! {
        let m = try Matrix2D.zeros(alloc, n, n);
        let i: usize = 0;
        while (i < n) {
            m.set(i, i, 1.0);
            i += 1;
        }
        return m;
    }

    pub fn clone(alloc: std.mem.Allocator): Matrix2D! {
        const buf = try unsafe { alloc.dupe(f64, _.data) };
        return Matrix2D{ rows: _.rows, cols: _.cols, data: buf };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.data.len > 0) {
            unsafe { alloc.free(_.data); }
            _.data = &.{};
        }
        _.rows = 0;
        _.cols = 0;
    }

    pub fn get(r: usize, c: usize): f64 {
        return _.data[r * _.cols + c];
    }

    pub fn set(*_, r: usize, c: usize, val: f64) {
        _.data[r * _.cols + c] = val;
    }

    pub fn addAt(*_, r: usize, c: usize, delta: f64) {
        _.data[r * _.cols + c] += delta;
    }

    pub fn scaleAt(*_, r: usize, c: usize, factor: f64) {
        _.data[r * _.cols + c] *= factor;
    }
}

/// Static matrix & vector operations matching util/Matrix.js
pub struct Matrix {
    /// Matrix multiplication: result = array1 * array2
    pub static fn multMat(alloc: std.mem.Allocator, a: Matrix2D, b: Matrix2D): Matrix2D! {
        if (a.cols != b.rows) return LayoutError.InvalidMatrixDimensions;
        let result = try Matrix2D.zeros(alloc, a.rows, b.cols);
        let i: usize = 0;
        while (i < a.rows) {
            let j: usize = 0;
            while (j < b.cols) {
                let sum: f64 = 0.0;
                let k: usize = 0;
                while (k < a.cols) {
                    sum += a.get(i, k) * b.get(k, j);
                    k += 1;
                }
                result.set(i, j, sum);
                j += 1;
            }
            i += 1;
        }
        return result;
    }

    /// Matrix transpose: result[j][i] = a[i][j]
    pub static fn transpose(alloc: std.mem.Allocator, a: Matrix2D): Matrix2D! {
        let result = try Matrix2D.zeros(alloc, a.cols, a.rows);
        let i: usize = 0;
        while (i < a.cols) {
            let j: usize = 0;
            while (j < a.rows) {
                result.set(i, j, a.get(j, i));
                j += 1;
            }
            i += 1;
        }
        return result;
    }

    /// Multiply 1D vector by a scalar constant
    pub static fn multCons(alloc: std.mem.Allocator, array: []const f64, constant: f64): []f64! {
        let result = try unsafe { alloc.alloc(f64, array.len) };
        let i: usize = 0;
        while (i < array.len) {
            result[i] = array[i] * constant;
            i += 1;
        }
        return result;
    }

    /// Subtract two 1D vectors: result[i] = array1[i] - array2[i]
    pub static fn minusOp(alloc: std.mem.Allocator, array1: []const f64, array2: []const f64): []f64! {
        if (array1.len != array2.len) return LayoutError.InvalidMatrixDimensions;
        let result = try unsafe { alloc.alloc(f64, array1.len) };
        let i: usize = 0;
        while (i < array1.len) {
            result[i] = array1[i] - array2[i];
            i += 1;
        }
        return result;
    }

    /// Dot product of two 1D vectors of equal length
    pub static fn dotProduct(array1: []const f64, array2: []const f64): f64 {
        const n = @min(array1.len, array2.len);
        let product: f64 = 0.0;
        let i: usize = 0;
        while (i < n) {
            product += array1[i] * array2[i];
            i += 1;
        }
        return product;
    }

    /// Euclidean magnitude (L2 norm) of a 1D vector
    pub static fn mag(array: []const f64): f64 {
        return std.math.sqrt(Matrix.dotProduct(array, array));
    }

    /// Normalize a 1D vector to unit length
    pub static fn normalize(alloc: std.mem.Allocator, array: []const f64): []f64! {
        let result = try unsafe { alloc.alloc(f64, array.len) };
        const magnitude = Matrix.mag(array);
        let i: usize = 0;
        while (i < array.len) {
            result[i] = if (magnitude != 0.0) array[i] / magnitude else 0.0;
            i += 1;
        }
        return result;
    }

    /// Multiply a 1D vector by the centering matrix Gamma (subtract mean)
    pub static fn multGamma(alloc: std.mem.Allocator, array: []const f64): []f64! {
        let result = try unsafe { alloc.alloc(f64, array.len) };
        if (array.len == 0) return result;
        let sum: f64 = 0.0;
        let i: usize = 0;
        while (i < array.len) {
            sum += array[i];
            i += 1;
        }
        const neg_mean = (-1.0 / @as(f64, @floatFromInt(array.len))) * sum;
        i = 0;
        while (i < array.len) {
            result[i] = neg_mean + array[i];
            i += 1;
        }
        return result;
    }

    /// Special matrix multiplication: result = -0.5 * C * INV * C^T * array
    /// Matches util/Matrix.js Matrix.multL
    pub static fn multL(
        alloc: std.mem.Allocator,
        array: []const f64,
        c_mat: Matrix2D,
        inv_mat: Matrix2D,
    ): []f64! {
        if (c_mat.rows != array.len || inv_mat.rows != c_mat.cols || inv_mat.cols != c_mat.cols) {
            return LayoutError.InvalidMatrixDimensions;
        }

        let temp1 = try unsafe { alloc.alloc(f64, c_mat.cols) };
        defer { unsafe { alloc.free(temp1); } }
        let temp2 = try unsafe { alloc.alloc(f64, inv_mat.rows) };
        defer { unsafe { alloc.free(temp2); } }
        let result = try unsafe { alloc.alloc(f64, c_mat.rows) };

        // Multiply by -0.5 * C^T
        let i: usize = 0;
        while (i < c_mat.cols) {
            let sum: f64 = 0.0;
            let j: usize = 0;
            while (j < c_mat.rows) {
                sum += -0.5 * c_mat.get(j, i) * array[j];
                j += 1;
            }
            temp1[i] = sum;
            i += 1;
        }

        // Multiply by INV
        i = 0;
        while (i < inv_mat.rows) {
            let sum: f64 = 0.0;
            let j: usize = 0;
            while (j < inv_mat.cols) {
                sum += inv_mat.get(i, j) * temp1[j];
                j += 1;
            }
            temp2[i] = sum;
            i += 1;
        }

        // Multiply by C
        i = 0;
        while (i < c_mat.rows) {
            let sum: f64 = 0.0;
            let j: usize = 0;
            while (j < c_mat.cols) {
                sum += c_mat.get(i, j) * temp2[j];
                j += 1;
            }
            result[i] = sum;
            i += 1;
        }

        return result;
    }
}

/// Result of Singular Value Decomposition: A = U * diag(S) * V^T
pub struct SVDResult {
    pub u: Matrix2D,
    pub v: Matrix2D,
    pub s: []f64,
    pub m: usize,
    pub n: usize,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.u.deinit(alloc);
        _.v.deinit(alloc);
        if (_.s.len > 0) {
            unsafe { alloc.free(_.s); }
            _.s = &.{};
        }
    }

    /// Reconstruct A_hat = U * diag(S) * V^T for verification
    pub fn reconstruct(alloc: std.mem.Allocator): Matrix2D! {
        let out = try Matrix2D.zeros(alloc, _.m, _.n);
        const nu = @min(_.m, _.n);
        let i: usize = 0;
        while (i < _.m) {
            let j: usize = 0;
            while (j < _.n) {
                let sum: f64 = 0.0;
                let k: usize = 0;
                while (k < nu) {
                    sum += _.u.get(i, k) * _.s[k] * _.v.get(j, k);
                    k += 1;
                }
                out.set(i, j, sum);
                j += 1;
            }
            i += 1;
        }
        return out;
    }

    /// Effective numerical rank (singular values > tol)
    pub fn rank(tol: f64): usize {
        let r: usize = 0;
        let i: usize = 0;
        while (i < _.s.len) {
            if (_.s[i] > tol) r += 1;
            i += 1;
        }
        return r;
    }
}

/// Singular Value Decomposition matching util/SVD.js (JamaJS Golub-Reinsch algorithm)
pub struct SVD {
    /// sqrt(a^2 + b^2) without under/overflow
    pub static fn hypot(a: f64, b: f64): f64 {
        const abs_a = @abs(a);
        const abs_b = @abs(b);
        if (abs_a > abs_b) {
            const r = b / a;
            return abs_a * std.math.sqrt(1.0 + r * r);
        } else if (b != 0.0) {
            const r = a / b;
            return abs_b * std.math.sqrt(1.0 + r * r);
        } else {
            return 0.0;
        }
    }

    /// Compute thin SVD of matrix inputA (does not mutate inputA).
    /// Requires m >= n (or any m, n with nu = min(m, n), matching JamaJS).
    pub static fn svd(alloc: std.mem.Allocator, inputA: Matrix2D): SVDResult! {
        if (inputA.rows == 0 || inputA.cols == 0) {
            return LayoutError.SingularOrEmptyMatrix;
        }

        let a = try inputA.clone(alloc);
        defer a.deinit(alloc);

        const m = a.rows;
        const n = a.cols;
        const nu = @min(m, n);
        const s_len = @min(m + 1, n);

        let s = try unsafe { alloc.alloc(f64, s_len) };
        @memset(s, 0.0);
        errdefer { unsafe { alloc.free(s); } }

        let u = try Matrix2D.zeros(alloc, m, nu);
        errdefer u.deinit(alloc);

        let v = try Matrix2D.zeros(alloc, n, n);
        errdefer v.deinit(alloc);

        let e = try unsafe { alloc.alloc(f64, n) };
        defer { unsafe { alloc.free(e); } }
        @memset(e, 0.0);

        let work = try unsafe { alloc.alloc(f64, m) };
        defer { unsafe { alloc.free(work); } }
        @memset(work, 0.0);

        const wantu = true;
        const wantv = true;

        // Reduce A to bidiagonal form, storing the diagonal elements in s
        // and the super-diagonal elements in e.
        const nct: usize = if (m > 0) @min(m - 1, n) else 0;
        const nrt: usize = if (n >= 2) @min(n - 2, m) else 0;
        const max_nct_nrt = @max(nct, nrt);

        let k_u: usize = 0;
        while (k_u < max_nct_nrt) {
            if (k_u < nct) {
                s[k_u] = 0.0;
                let i: usize = k_u;
                while (i < m) {
                    s[k_u] = SVD.hypot(s[k_u], a.get(i, k_u));
                    i += 1;
                }
                if (s[k_u] != 0.0) {
                    if (a.get(k_u, k_u) < 0.0) {
                        s[k_u] = -s[k_u];
                    }
                    i = k_u;
                    while (i < m) {
                        a.set(i, k_u, a.get(i, k_u) / s[k_u]);
                        i += 1;
                    }
                    a.addAt(k_u, k_u, 1.0);
                }
                s[k_u] = -s[k_u];
            }

            let j: usize = k_u + 1;
            while (j < n) {
                if (k_u < nct && s[k_u] != 0.0) {
                    let t: f64 = 0.0;
                    let i: usize = k_u;
                    while (i < m) {
                        t += a.get(i, k_u) * a.get(i, j);
                        i += 1;
                    }
                    t = -t / a.get(k_u, k_u);
                    i = k_u;
                    while (i < m) {
                        a.addAt(i, j, t * a.get(i, k_u));
                        i += 1;
                    }
                }
                e[j] = a.get(k_u, j);
                j += 1;
            }

            if (wantu && k_u < nct) {
                let i: usize = k_u;
                while (i < m) {
                    u.set(i, k_u, a.get(i, k_u));
                    i += 1;
                }
            }

            if (k_u < nrt) {
                e[k_u] = 0.0;
                let i: usize = k_u + 1;
                while (i < n) {
                    e[k_u] = SVD.hypot(e[k_u], e[i]);
                    i += 1;
                }
                if (e[k_u] != 0.0) {
                    if (e[k_u + 1] < 0.0) {
                        e[k_u] = -e[k_u];
                    }
                    i = k_u + 1;
                    while (i < n) {
                        e[i] /= e[k_u];
                        i += 1;
                    }
                    e[k_u + 1] += 1.0;
                }
                e[k_u] = -e[k_u];
                if (k_u + 1 < m && e[k_u] != 0.0) {
                    i = k_u + 1;
                    while (i < m) {
                        work[i] = 0.0;
                        i += 1;
                    }
                    let j2: usize = k_u + 1;
                    while (j2 < n) {
                        i = k_u + 1;
                        while (i < m) {
                            work[i] += e[j2] * a.get(i, j2);
                            i += 1;
                        }
                        j2 += 1;
                    }
                    j2 = k_u + 1;
                    while (j2 < n) {
                        const t = -e[j2] / e[k_u + 1];
                        i = k_u + 1;
                        while (i < m) {
                            a.addAt(i, j2, t * work[i]);
                            i += 1;
                        }
                        j2 += 1;
                    }
                }
                if (wantv) {
                    i = k_u + 1;
                    while (i < n) {
                        v.set(i, k_u, e[i]);
                        i += 1;
                    }
                }
            }

            k_u += 1;
        }

        // Set up the final bidiagonal matrix of order p
        let p: isize = @intCast(@min(n, m + 1));
        if (nct < n) {
            s[nct] = a.get(nct, nct);
        }
        if (@as(isize, @intCast(m)) < p) {
            s[@as(usize, @intCast(p - 1))] = 0.0;
        }
        if (@as(isize, @intCast(nrt + 1)) < p) {
            e[nrt] = a.get(nrt, @as(usize, @intCast(p - 1)));
        }
        e[@as(usize, @intCast(p - 1))] = 0.0;

        // Generate U
        if (wantu) {
            let j: usize = nct;
            while (j < nu) {
                let i: usize = 0;
                while (i < m) {
                    u.set(i, j, 0.0);
                    i += 1;
                }
                u.set(j, j, 1.0);
                j += 1;
            }
            let k: isize = @as(isize, @intCast(nct)) - 1;
            while (k >= 0) {
                const ku: usize = @intCast(k);
                if (s[ku] != 0.0) {
                    let j2: usize = ku + 1;
                    while (j2 < nu) {
                        let t: f64 = 0.0;
                        let i: usize = ku;
                        while (i < m) {
                            t += u.get(i, ku) * u.get(i, j2);
                            i += 1;
                        }
                        t = -t / u.get(ku, ku);
                        i = ku;
                        while (i < m) {
                            u.addAt(i, j2, t * u.get(i, ku));
                            i += 1;
                        }
                        j2 += 1;
                    }
                    let i: usize = ku;
                    while (i < m) {
                        u.set(i, ku, -u.get(i, ku));
                        i += 1;
                    }
                    u.set(ku, ku, 1.0 + u.get(ku, ku));
                    if (ku > 0) {
                        i = 0;
                        while (i < ku - 1) {
                            u.set(i, ku, 0.0);
                            i += 1;
                        }
                    }
                } else {
                    let i: usize = 0;
                    while (i < m) {
                        u.set(i, ku, 0.0);
                        i += 1;
                    }
                    u.set(ku, ku, 1.0);
                }
                k -= 1;
            }
        }

        // Generate V
        if (wantv) {
            let k: isize = @as(isize, @intCast(n)) - 1;
            while (k >= 0) {
                const ku: usize = @intCast(k);
                if (ku < nrt && e[ku] != 0.0) {
                    let j: usize = ku + 1;
                    while (j < nu) {
                        let t: f64 = 0.0;
                        let i: usize = ku + 1;
                        while (i < n) {
                            t += v.get(i, ku) * v.get(i, j);
                            i += 1;
                        }
                        t = -t / v.get(ku + 1, ku);
                        i = ku + 1;
                        while (i < n) {
                            v.addAt(i, j, t * v.get(i, ku));
                            i += 1;
                        }
                        j += 1;
                    }
                }
                let i: usize = 0;
                while (i < n) {
                    v.set(i, ku, 0.0);
                    i += 1;
                }
                v.set(ku, ku, 1.0);
                k -= 1;
            }
        }

        // Main iteration loop for the singular values
        const pp: isize = p - 1;
        let iter: usize = 0;
        let eps: f64 = std.math.pow(f64, 2.0, -52.0);
        const tiny: f64 = std.math.pow(f64, 2.0, -966.0);

        while (p > 0) {
            let k: isize = p - 2;
            while (k >= -1) {
                if (k == -1) {
                    break;
                }
                const ku: usize = @intCast(k);
                if (@abs(e[ku]) <= tiny + eps * (@abs(s[ku]) + @abs(s[ku + 1]))) {
                    e[ku] = 0.0;
                    break;
                }
                k -= 1;
            }

            let kase: i32 = 0;
            if (k == p - 2) {
                kase = 4;
            } else {
                let ks: isize = p - 1;
                while (ks >= k) {
                    if (ks == k) {
                        break;
                    }
                    const ksu: usize = @intCast(ks);
                    const t1: f64 = if (ks != p) @abs(e[ksu]) else 0.0;
                    const t2: f64 = if (ks != k + 1) @abs(e[ksu - 1]) else 0.0;
                    const t = t1 + t2;
                    if (@abs(s[ksu]) <= tiny + eps * t) {
                        s[ksu] = 0.0;
                        break;
                    }
                    ks -= 1;
                }
                if (ks == k) {
                    kase = 3;
                } else if (ks == p - 1) {
                    kase = 1;
                } else {
                    kase = 2;
                    k = ks;
                }
            }
            k += 1;

            if (kase == 1) {
                // Deflate negligible s(p)
                let f = e[@as(usize, @intCast(p - 2))];
                e[@as(usize, @intCast(p - 2))] = 0.0;
                let j: isize = p - 2;
                while (j >= k) {
                    const ju: usize = @intCast(j);
                    let t = SVD.hypot(s[ju], f);
                    const cs = s[ju] / t;
                    let sn = f / t;
                    s[ju] = t;
                    if (j != k) {
                        f = -sn * e[ju - 1];
                        e[ju - 1] = cs * e[ju - 1];
                    }
                    if (wantv) {
                        const pm1: usize = @intCast(p - 1);
                        let i: usize = 0;
                        while (i < n) {
                            t = cs * v.get(i, ju) + sn * v.get(i, pm1);
                            v.set(i, pm1, -sn * v.get(i, ju) + cs * v.get(i, pm1));
                            v.set(i, ju, t);
                            i += 1;
                        }
                    }
                    j -= 1;
                }
            } else if (kase == 2) {
                // Split at negligible s(k)
                const km1: usize = @intCast(k - 1);
                let f = e[km1];
                e[km1] = 0.0;
                let j: isize = k;
                while (j < p) {
                    const ju: usize = @intCast(j);
                    let t = SVD.hypot(s[ju], f);
                    const cs = s[ju] / t;
                    let sn = f / t;
                    s[ju] = t;
                    f = -sn * e[ju];
                    e[ju] = cs * e[ju];
                    if (wantu) {
                        let i: usize = 0;
                        while (i < m) {
                            t = cs * u.get(i, ju) + sn * u.get(i, km1);
                            u.set(i, km1, -sn * u.get(i, ju) + cs * u.get(i, km1));
                            u.set(i, ju, t);
                            i += 1;
                        }
                    }
                    j += 1;
                }
            } else if (kase == 3) {
                // Perform one QR step
                const pm1: usize = @intCast(p - 1);
                const pm2: usize = @intCast(p - 2);
                const ku: usize = @intCast(k);

                const scale = @max(
                    @max(@max(@max(@abs(s[pm1]), @abs(s[pm2])), @abs(e[pm2])), @abs(s[ku])),
                    @abs(e[ku]),
                );
                const sp = s[pm1] / scale;
                const spm1 = s[pm2] / scale;
                const epm1 = e[pm2] / scale;
                let sk = s[ku] / scale;
                let ek = e[ku] / scale;
                const b = ((spm1 + sp) * (spm1 - sp) + epm1 * epm1) / 2.0;
                const c = (sp * epm1) * (sp * epm1);
                let shift: f64 = 0.0;
                if (b != 0.0 || c != 0.0) {
                    shift = std.math.sqrt(b * b + c);
                    if (b < 0.0) {
                        shift = -shift;
                    }
                    shift = c / (b + shift);
                }
                let f = (sk + sp) * (sk - sp) + shift;
                let g = sk * ek;

                let j: isize = k;
                while (j < p - 1) {
                    const ju: usize = @intCast(j);
                    let t = SVD.hypot(f, g);
                    let cs = f / t;
                    let sn = g / t;
                    if (j != k) {
                        e[ju - 1] = t;
                    }
                    f = cs * s[ju] + sn * e[ju];
                    e[ju] = cs * e[ju] - sn * s[ju];
                    g = sn * s[ju + 1];
                    s[ju + 1] = cs * s[ju + 1];
                    if (wantv) {
                        let i: usize = 0;
                        while (i < n) {
                            t = cs * v.get(i, ju) + sn * v.get(i, ju + 1);
                            v.set(i, ju + 1, -sn * v.get(i, ju) + cs * v.get(i, ju + 1));
                            v.set(i, ju, t);
                            i += 1;
                        }
                    }
                    t = SVD.hypot(f, g);
                    cs = f / t;
                    sn = g / t;
                    s[ju] = t;
                    f = cs * e[ju] + sn * s[ju + 1];
                    s[ju + 1] = -sn * e[ju] + cs * s[ju + 1];
                    g = sn * e[ju + 1];
                    e[ju + 1] = cs * e[ju + 1];
                    if (wantu && ju < m - 1) {
                        let i: usize = 0;
                        while (i < m) {
                            t = cs * u.get(i, ju) + sn * u.get(i, ju + 1);
                            u.set(i, ju + 1, -sn * u.get(i, ju) + cs * u.get(i, ju + 1));
                            u.set(i, ju, t);
                            i += 1;
                        }
                    }
                    j += 1;
                }
                e[pm2] = f;
                iter += 1;
            } else if (kase == 4) {
                // Convergence: make singular value positive and order descending
                let ku: usize = @intCast(k);
                if (s[ku] <= 0.0) {
                    s[ku] = if (s[ku] < 0.0) -s[ku] else 0.0;
                    if (wantv) {
                        let i: isize = 0;
                        while (i <= pp) {
                            const iu: usize = @intCast(i);
                            v.set(iu, ku, -v.get(iu, ku));
                            i += 1;
                        }
                    }
                }
                while (k < pp) {
                    ku = @intCast(k);
                    if (s[ku] >= s[ku + 1]) {
                        break;
                    }
                    const tmp = s[ku];
                    s[ku] = s[ku + 1];
                    s[ku + 1] = tmp;
                    if (wantv && ku < n - 1) {
                        let i: usize = 0;
                        while (i < n) {
                            const tv = v.get(i, ku + 1);
                            v.set(i, ku + 1, v.get(i, ku));
                            v.set(i, ku, tv);
                            i += 1;
                        }
                    }
                    if (wantu && ku < m - 1) {
                        let i: usize = 0;
                        while (i < m) {
                            const tu = u.get(i, ku + 1);
                            u.set(i, ku + 1, u.get(i, ku));
                            u.set(i, ku, tu);
                            i += 1;
                        }
                    }
                    k += 1;
                }
                iter = 0;
                p -= 1;
            }
        }

        return SVDResult{
            u: u,
            v: v,
            s: s,
            m: m,
            n: n,
        };
    }
}
