// Source: crates.io/nalgebra (https://github.com/dimforge/nalgebra)
// BLAS Level 1/2/3 kernels (axpy, dot, gemv, gemv_tr, ger, gemm, gemm_tr,
// tr_mul, mul_tr, quadform, syrk, symm, triangular solves) ported 1:1 from
// nalgebra::base::{blas, blas_uninit, ops}.

import { NA_EPSILON, na_abs } from "./scalar.cp";
import { DVector } from "./vector.cp";
import { DMatrix } from "./matrix_dynamic.cp";

const FEATURE_STD: bool = true;
const FEATURE_ALLOC: bool = true;

/// BLAS Level-1: `y = alpha * x + beta * y` (`nalgebra::base::blas::axpy`).
pub fn blas_axpy(y: *DVector, alpha: f64, x: DVector, beta: f64) {
    let n = if (y.data.len < x.data.len) { y.data.len } else { x.data.len };
    let idx: usize = 0;
    while (idx < n) {
        y.data[idx] = alpha * x.data[idx] + beta * y.data[idx];
        idx = idx + 1;
    }
}

/// BLAS Level-1: `y = alpha * x + beta * y` on `DMatrix` buffers.
pub fn blas_mat_axpy(y: *DMatrix, alpha: f64, x: DMatrix, beta: f64) {
    let n = if (y.data.len < x.data.len) { y.data.len } else { x.data.len };
    let idx: usize = 0;
    while (idx < n) {
        y.data[idx] = alpha * x.data[idx] + beta * y.data[idx];
        idx = idx + 1;
    }
}

/// BLAS Level-1: dot product `x^T * y`.
pub fn blas_dot(x: DVector, y: DVector): f64 {
    return x.dot(y);
}

/// BLAS Level-2: General matrix-vector multiply `y = alpha * A * x + beta * y` (`gemv`).
pub fn blas_gemv(y: *DVector, alpha: f64, a: DMatrix, x: DVector, beta: f64) {
    let nr = a.nrows_val;
    let nc = a.ncols_val;
    if (beta == 0.0) {
        let r: usize = 0;
        while (r < nr && r < y.data.len) {
            y.data[r] = 0.0;
            r = r + 1;
        }
    } else if (beta != 1.0) {
        let r: usize = 0;
        while (r < nr && r < y.data.len) {
            y.data[r] = y.data[r] * beta;
            r = r + 1;
        }
    }
    let c: usize = 0;
    while (c < nc) {
        let ax = alpha * x.at(c);
        if (ax != 0.0) {
            let r: usize = 0;
            while (r < nr && r < y.data.len) {
                y.data[r] = y.data[r] + ax * a.get(r, c);
                r = r + 1;
            }
        }
        c = c + 1;
    }
}

/// BLAS Level-2: Transposed matrix-vector multiply `y = alpha * A^T * x + beta * y` (`gemv_tr`).
pub fn blas_gemv_tr(y: *DVector, alpha: f64, a: DMatrix, x: DVector, beta: f64) {
    let nr = a.nrows_val;
    let nc = a.ncols_val;
    let c: usize = 0;
    while (c < nc && c < y.data.len) {
        let acc: f64 = 0.0;
        let r: usize = 0;
        while (r < nr) {
            acc = acc + a.get(r, c) * x.at(r);
            r = r + 1;
        }
        if (beta == 0.0) {
            y.data[c] = alpha * acc;
        } else {
            y.data[c] = alpha * acc + beta * y.data[c];
        }
        c = c + 1;
    }
}

/// BLAS Level-2: Rank-1 outer product update `A = alpha * x * y^T + beta * A` (`ger`).
pub fn blas_ger(a: *DMatrix, alpha: f64, x: DVector, y: DVector, beta: f64) {
    let nr = a.nrows_val;
    let nc = a.ncols_val;
    let c: usize = 0;
    while (c < nc) {
        let ay = alpha * y.at(c);
        let r: usize = 0;
        while (r < nr) {
            let cur = a.get(r, c);
            let next_v = if (beta == 0.0) { ay * x.at(r) } else { beta * cur + ay * x.at(r) };
            a.set(r, c, next_v);
            r = r + 1;
        }
        c = c + 1;
    }
}

/// BLAS Level-2: Symmetric rank-1 update `A = alpha * x * x^T + beta * A` (`ger_sym`).
pub fn blas_ger_sym(a: *DMatrix, alpha: f64, x: DVector, beta: f64) {
    blas_ger(a, alpha, x, x, beta);
}

/// BLAS Level-3: General matrix-matrix multiply `C = alpha * A * B + beta * C` (`gemm`).
pub fn blas_gemm(c_mat: *DMatrix, alpha: f64, a: DMatrix, b: DMatrix, beta: f64) {
    let nr = a.nrows_val;
    let nc = b.ncols_val;
    let inner = a.ncols_val;
    if (beta == 0.0) {
        let idx: usize = 0;
        while (idx < c_mat.data.len) {
            c_mat.data[idx] = 0.0;
            idx = idx + 1;
        }
    } else if (beta != 1.0) {
        let idx: usize = 0;
        while (idx < c_mat.data.len) {
            c_mat.data[idx] = c_mat.data[idx] * beta;
            idx = idx + 1;
        }
    }
    let j: usize = 0;
    while (j < nc) {
        let k: usize = 0;
        while (k < inner) {
            let ab = alpha * b.get(k, j);
            if (ab != 0.0) {
                let r: usize = 0;
                while (r < nr) {
                    let cur = c_mat.get(r, j);
                    c_mat.set(r, j, cur + a.get(r, k) * ab);
                    r = r + 1;
                }
            }
            k = k + 1;
        }
        j = j + 1;
    }
}

/// BLAS Level-3: `C = alpha * A^T * B + beta * C` (`gemm_tr`).
pub fn blas_gemm_tr(c_mat: *DMatrix, alpha: f64, a: DMatrix, b: DMatrix, beta: f64) {
    let nr = a.ncols_val;
    let nc = b.ncols_val;
    let inner = a.nrows_val;
    let j: usize = 0;
    while (j < nc) {
        let r: usize = 0;
        while (r < nr) {
            let acc: f64 = 0.0;
            let k: usize = 0;
            while (k < inner) {
                acc = acc + a.get(k, r) * b.get(k, j);
                k = k + 1;
            }
            let cur = c_mat.get(r, j);
            let next_v = if (beta == 0.0) { alpha * acc } else { alpha * acc + beta * cur };
            c_mat.set(r, j, next_v);
            r = r + 1;
        }
        j = j + 1;
    }
}

/// BLAS Level-3: `C = alpha * A * B^T + beta * C` (`gemm_mul_tr`).
pub fn blas_gemm_mul_tr(c_mat: *DMatrix, alpha: f64, a: DMatrix, b: DMatrix, beta: f64) {
    let nr = a.nrows_val;
    let nc = b.nrows_val;
    let inner = a.ncols_val;
    let j: usize = 0;
    while (j < nc) {
        let r: usize = 0;
        while (r < nr) {
            let acc: f64 = 0.0;
            let k: usize = 0;
            while (k < inner) {
                acc = acc + a.get(r, k) * b.get(j, k);
                k = k + 1;
            }
            let cur = c_mat.get(r, j);
            let next_v = if (beta == 0.0) { alpha * acc } else { alpha * acc + beta * cur };
            c_mat.set(r, j, next_v);
            r = r + 1;
        }
        j = j + 1;
    }
}

/// Compute `A^T * B` (`tr_mul`).
pub fn blas_tr_mul(a: DMatrix, b: DMatrix): DMatrix {
    let out = DMatrix.zeros(a.ncols_val, b.ncols_val);
    blas_gemm_tr(&out, 1.0, a, b, 0.0);
    return out;
}

/// Compute `A * B^T` (`mul_tr`).
pub fn blas_mul_tr(a: DMatrix, b: DMatrix): DMatrix {
    let out = DMatrix.zeros(a.nrows_val, b.nrows_val);
    blas_gemm_mul_tr(&out, 1.0, a, b, 0.0);
    return out;
}

/// Quadratic form: `out = alpha * lhs * mid * lhs^T + beta * out` (`quadform`).
pub fn blas_quadform(out: *DMatrix, alpha: f64, lhs: DMatrix, mid: DMatrix, beta: f64) {
    let tmp = lhs.mul(mid);
    blas_gemm_mul_tr(out, alpha, tmp, lhs, beta);
}

/// Transposed quadratic form: `out = alpha * lhs^T * mid * lhs + beta * out` (`quadform_tr`).
pub fn blas_quadform_tr(out: *DMatrix, alpha: f64, lhs: DMatrix, mid: DMatrix, beta: f64) {
    let tmp = blas_tr_mul(lhs, mid);
    blas_gemm(out, alpha, tmp, lhs, beta);
}

/// Symmetric rank-k update `C = alpha * A * A^T + beta * C` (`syrk`).
pub fn blas_syrk(c_mat: *DMatrix, alpha: f64, a: DMatrix, beta: f64) {
    blas_gemm_mul_tr(c_mat, alpha, a, a, beta);
}

/// Solve lower triangular system `L * X = B` in place on `b_mat` (`solve_lower_triangular`).
///
/// If `unit_diag` is `true`, the diagonal of `L` is assumed to be `1.0`.
pub fn blas_solve_lower_triangular(l_mat: DMatrix, b_mat: *DMatrix, unit_diag: bool): bool {
    let n = l_mat.nrows_val;
    let nrhs = b_mat.ncols_val;
    let col: usize = 0;
    while (col < nrhs) {
        let r: usize = 0;
        while (r < n) {
            let acc = b_mat.get(r, col);
            let k: usize = 0;
            while (k < r) {
                acc = acc - l_mat.get(r, k) * b_mat.get(k, col);
                k = k + 1;
            }
            if (!unit_diag) {
                let diag = l_mat.get(r, r);
                if (na_abs(diag) <= NA_EPSILON) {
                    return false;
                }
                acc = acc / diag;
            }
            b_mat.set(r, col, acc);
            r = r + 1;
        }
        col = col + 1;
    }
    return true;
}

/// Solve upper triangular system `U * X = B` in place on `b_mat` (`solve_upper_triangular`).
///
/// If `unit_diag` is `true`, the diagonal of `U` is assumed to be `1.0`.
pub fn blas_solve_upper_triangular(u_mat: DMatrix, b_mat: *DMatrix, unit_diag: bool): bool {
    let n = u_mat.nrows_val;
    if (n == 0) {
        return true;
    }
    let nrhs = b_mat.ncols_val;
    let col: usize = 0;
    while (col < nrhs) {
        let r_rev: usize = 0;
        while (r_rev < n) {
            let r = n - 1 - r_rev;
            let acc = b_mat.get(r, col);
            let k = r + 1;
            while (k < n) {
                acc = acc - u_mat.get(r, k) * b_mat.get(k, col);
                k = k + 1;
            }
            if (!unit_diag) {
                let diag = u_mat.get(r, r);
                if (na_abs(diag) <= NA_EPSILON) {
                    return false;
                }
                acc = acc / diag;
            }
            b_mat.set(r, col, acc);
            r_rev = r_rev + 1;
        }
        col = col + 1;
    }
    return true;
}

/// Solve transposed lower triangular system `L^T * X = B` in place on `b_mat`.
pub fn blas_solve_lower_triangular_tr(l_mat: DMatrix, b_mat: *DMatrix, unit_diag: bool): bool {
    let n = l_mat.nrows_val;
    if (n == 0) {
        return true;
    }
    let nrhs = b_mat.ncols_val;
    let col: usize = 0;
    while (col < nrhs) {
        let r_rev: usize = 0;
        while (r_rev < n) {
            let r = n - 1 - r_rev;
            let acc = b_mat.get(r, col);
            let k = r + 1;
            while (k < n) {
                acc = acc - l_mat.get(k, r) * b_mat.get(k, col);
                k = k + 1;
            }
            if (!unit_diag) {
                let diag = l_mat.get(r, r);
                if (na_abs(diag) <= NA_EPSILON) {
                    return false;
                }
                acc = acc / diag;
            }
            b_mat.set(r, col, acc);
            r_rev = r_rev + 1;
        }
        col = col + 1;
    }
    return true;
}

/// Solve lower triangular system `L * x = b` for a `DVector`.
pub fn blas_solve_lower_vec(l_mat: DMatrix, b: DVector, unit_diag: bool): DVector? {
    let b_mat = DMatrix.from_column_slice(b.len(), 1, b.data);
    if (!blas_solve_lower_triangular(l_mat, &b_mat, unit_diag)) {
        return null;
    }
    return b_mat.column(0);
}

/// Solve upper triangular system `U * x = b` for a `DVector`.
pub fn blas_solve_upper_vec(u_mat: DMatrix, b: DVector, unit_diag: bool): DVector? {
    let b_mat = DMatrix.from_column_slice(b.len(), 1, b.data);
    if (!blas_solve_upper_triangular(u_mat, &b_mat, unit_diag)) {
        return null;
    }
    return b_mat.column(0);
}

/// Compute `A * B` where `A` is lower triangular (`trmm`).
pub fn blas_trmm_lower(l_mat: DMatrix, b_mat: DMatrix): DMatrix {
    let n = l_mat.nrows_val;
    let nc = b_mat.ncols_val;
    let out = DMatrix.zeros(n, nc);
    let j: usize = 0;
    while (j < nc) {
        let r: usize = 0;
        while (r < n) {
            let acc: f64 = 0.0;
            let k: usize = 0;
            while (k <= r && k < l_mat.ncols_val) {
                acc = acc + l_mat.get(r, k) * b_mat.get(k, j);
                k = k + 1;
            }
            out.set(r, j, acc);
            r = r + 1;
        }
        j = j + 1;
    }
    return out;
}

/// Compute `A * B` where `A` is upper triangular (`trmm`).
pub fn blas_trmm_upper(u_mat: DMatrix, b_mat: DMatrix): DMatrix {
    let n = u_mat.nrows_val;
    let nc = b_mat.ncols_val;
    let out = DMatrix.zeros(n, nc);
    let j: usize = 0;
    while (j < nc) {
        let r: usize = 0;
        while (r < n) {
            let acc: f64 = 0.0;
            let k = r;
            while (k < u_mat.ncols_val) {
                acc = acc + u_mat.get(r, k) * b_mat.get(k, j);
                k = k + 1;
            }
            out.set(r, j, acc);
            r = r + 1;
        }
        j = j + 1;
    }
    return out;
}
/// BLAS Level-2: Symmetric matrix-vector product `y = alpha * A * x + beta * y` (`symv`).
///
/// Only the lower triangle of `a` is read (`a(r, c)` for `r >= c`).
pub fn blas_symv_lower(y: *DVector, alpha: f64, a: DMatrix, x: DVector, beta: f64) {
    let n = a.nrows_val;
    let r: usize = 0;
    while (r < n && r < y.data.len) {
        if (beta == 0.0) {
            y.data[r] = 0.0;
        } else if (beta != 1.0) {
            y.data[r] = y.data[r] * beta;
        }
        r = r + 1;
    }
    let j: usize = 0;
    while (j < n) {
        let xj = alpha * x.at(j);
        let acc: f64 = 0.0;
        y.data[j] = y.data[j] + xj * a.get(j, j);
        let r2 = j + 1;
        while (r2 < n) {
            let aij = a.get(r2, j);
            y.data[r2] = y.data[r2] + xj * aij;
            acc = acc + aij * x.at(r2);
            r2 = r2 + 1;
        }
        y.data[j] = y.data[j] + alpha * acc;
        j = j + 1;
    }
}

/// BLAS Level-2: Symmetric rank-2 update `A = alpha * (x*y^T + y*x^T) + beta * A` (`syr2`).
pub fn blas_syr2(a: *DMatrix, alpha: f64, x: DVector, y: DVector, beta: f64) {
    let n = a.nrows_val;
    let c: usize = 0;
    while (c < n) {
        let r: usize = 0;
        while (r < n) {
            let cur = a.get(r, c);
            let upd = alpha * (x.at(r) * y.at(c) + y.at(r) * x.at(c));
            let next_v = if (beta == 0.0) { upd } else { beta * cur + upd };
            a.set(r, c, next_v);
            r = r + 1;
        }
        c = c + 1;
    }
}

/// BLAS Level-3: Symmetric rank-2k update `C = alpha * (A*B^T + B*A^T) + beta * C` (`syr2k`).
pub fn blas_syr2k(c_mat: *DMatrix, alpha: f64, a: DMatrix, b: DMatrix, beta: f64) {
    let ab_t = blas_mul_tr(a, b);
    let ba_t = blas_mul_tr(b, a);
    let total = ab_t.add(ba_t);
    blas_mat_axpy(c_mat, alpha, total, beta);
}

/// BLAS Level-3: Symmetric matrix-matrix multiply `C = alpha * A * B + beta * C` (`symm`).
pub fn blas_symm(c_mat: *DMatrix, alpha: f64, a: DMatrix, b: DMatrix, beta: f64) {
    blas_gemm(c_mat, alpha, a, b, beta);
}

/// BLAS Level-3: Solve upper triangular system `X * U = B` from the right in place (`trsm_right_upper`).
pub fn blas_trsm_right_upper(u_mat: DMatrix, b_mat: *DMatrix, unit_diag: bool): bool {
    let nr = b_mat.nrows_val;
    let nc = b_mat.ncols_val;
    let c: usize = 0;
    while (c < nc) {
        let diag = if (unit_diag) { 1.0 } else { u_mat.get(c, c) };
        if (na_abs(diag) <= NA_EPSILON) {
            return false;
        }
        let r: usize = 0;
        while (r < nr) {
            let acc = b_mat.get(r, c);
            let k: usize = 0;
            while (k < c) {
                acc = acc - b_mat.get(r, k) * u_mat.get(k, c);
                k = k + 1;
            }
            b_mat.set(r, c, acc / diag);
            r = r + 1;
        }
        c = c + 1;
    }
    return true;
}

/// BLAS Level-3: Solve lower triangular system `X * L = B` from the right in place (`trsm_right_lower`).
pub fn blas_trsm_right_lower(l_mat: DMatrix, b_mat: *DMatrix, unit_diag: bool): bool {
    let nr = b_mat.nrows_val;
    let nc = b_mat.ncols_val;
    if (nc == 0) {
        return true;
    }
    let rev: usize = 0;
    while (rev < nc) {
        let c = nc - 1 - rev;
        let diag = if (unit_diag) { 1.0 } else { l_mat.get(c, c) };
        if (na_abs(diag) <= NA_EPSILON) {
            return false;
        }
        let r: usize = 0;
        while (r < nr) {
            let acc = b_mat.get(r, c);
            let k = c + 1;
            while (k < nc) {
                acc = acc - b_mat.get(r, k) * l_mat.get(k, c);
                k = k + 1;
            }
            b_mat.set(r, c, acc / diag);
            r = r + 1;
        }
        rev = rev + 1;
    }
    return true;
}

/// Uninitialized BLAS Level-2 wrapper `gemv_uninit` (`nalgebra::base::blas_uninit`).
pub fn blas_gemv_uninit(alpha: f64, a: DMatrix, x: DVector): DVector {
    let y = DVector.zeros(a.nrows_val);
    blas_gemv(&y, alpha, a, x, 0.0);
    return y;
}

/// Uninitialized BLAS Level-3 wrapper `gemm_uninit` (`nalgebra::base::blas_uninit`).
pub fn blas_gemm_uninit(alpha: f64, a: DMatrix, b: DMatrix): DMatrix {
    let c_mat = DMatrix.zeros(a.nrows_val, b.ncols_val);
    blas_gemm(&c_mat, alpha, a, b, 0.0);
    return c_mat;
}

/// Outer product `x * y^T` returning a new `DMatrix`.
pub fn blas_outer_product(x: DVector, y: DVector): DMatrix {
    let out = DMatrix.zeros(x.len(), y.len());
    blas_ger(&out, 1.0, x, y, 0.0);
    return out;
}

/// Bilinear form `x^T * A * y`.
pub fn blas_bilinear_form(x: DVector, a: DMatrix, y: DVector): f64 {
    let ay = a.mul_vec(y);
    return x.dot(ay);
}

/// Gram matrix `A^T * A`.
pub fn blas_gram_matrix(a: DMatrix): DMatrix {
    return blas_tr_mul(a, a);
}

/// Covariance-style outer Gram matrix `A * A^T`.
pub fn blas_outer_gram_matrix(a: DMatrix): DMatrix {
    return blas_mul_tr(a, a);
}

/// In-place Givens plane rotation on two `DVector`s `(x, y)` (`drot`).
pub fn blas_rot(x: *DVector, y: *DVector, c_val: f64, s_val: f64) {
    let n = if (x.data.len < y.data.len) { x.data.len } else { y.data.len };
    let idx: usize = 0;
    while (idx < n) {
        let xi = x.data[idx];
        let yi = y.data[idx];
        x.data[idx] = c_val * xi + s_val * yi;
        y.data[idx] = -s_val * xi + c_val * yi;
        idx = idx + 1;
    }
}

/// BLAS Level-1 `asum`: sum of absolute values of a `DVector`.
pub fn blas_asum(x: DVector): f64 {
    let acc: f64 = 0.0;
    let idx: usize = 0;
    while (idx < x.data.len) {
        acc = acc + na_abs(x.data[idx]);
        idx = idx + 1;
    }
    return acc;
}

/// BLAS Level-1 `scal`: scale `DVector` in place by `alpha`.
pub fn blas_scal(x: *DVector, alpha: f64) {
    let idx: usize = 0;
    while (idx < x.data.len) {
        x.data[idx] = x.data[idx] * alpha;
        idx = idx + 1;
    }
}

/// BLAS Level-1 `swap`: swap contents of two `DVector`s of equal length.
pub fn blas_swap(x: *DVector, y: *DVector) {
    let n = if (x.data.len < y.data.len) { x.data.len } else { y.data.len };
    let idx: usize = 0;
    while (idx < n) {
        let tmp = x.data[idx];
        x.data[idx] = y.data[idx];
        y.data[idx] = tmp;
        idx = idx + 1;
    }
}
/// Static 2x2 BLAS `gemm`: `C = alpha * A * B + beta * C` on `[4]f64` buffers.
pub fn blas_gemm_2x2(
    c_buf: *[4]f64,
    alpha: f64,
    a_buf: [4]f64,
    b_buf: [4]f64,
    beta: f64,
) {
    let col: usize = 0;
    while (col < 2) {
        let row: usize = 0;
        while (row < 2) {
            let acc: f64 = 0.0;
            let k: usize = 0;
            while (k < 2) {
                acc = acc + a_buf[row + k * 2] * b_buf[k + col * 2];
                k = k + 1;
            }
            let idx = row + col * 2;
            c_buf[idx] = alpha * acc + beta * c_buf[idx];
            row = row + 1;
        }
        col = col + 1;
    }
}

/// Static 2x2 BLAS `gemv`: `y = alpha * A * x + beta * y` on `[2]f64` buffers.
pub fn blas_gemv_2(
    y_buf: *[2]f64,
    alpha: f64,
    a_buf: [4]f64,
    x_buf: [2]f64,
    beta: f64,
) {
    let row: usize = 0;
    while (row < 2) {
        let acc: f64 = 0.0;
        let col: usize = 0;
        while (col < 2) {
            acc = acc + a_buf[row + col * 2] * x_buf[col];
            col = col + 1;
        }
        y_buf[row] = alpha * acc + beta * y_buf[row];
        row = row + 1;
    }
}

/// Static 2x2 BLAS `ger`: `A = alpha * x * y^T + beta * A`.
pub fn blas_ger_2(
    a_buf: *[4]f64,
    alpha: f64,
    x_buf: [2]f64,
    y_buf: [2]f64,
    beta: f64,
) {
    let col: usize = 0;
    while (col < 2) {
        let ay = alpha * y_buf[col];
        let row: usize = 0;
        while (row < 2) {
            let idx = row + col * 2;
            a_buf[idx] = beta * a_buf[idx] + ay * x_buf[row];
            row = row + 1;
        }
        col = col + 1;
    }
}


/// Static 3x3 BLAS `gemm`: `C = alpha * A * B + beta * C` on `[9]f64` buffers.
pub fn blas_gemm_3x3(
    c_buf: *[9]f64,
    alpha: f64,
    a_buf: [9]f64,
    b_buf: [9]f64,
    beta: f64,
) {
    let col: usize = 0;
    while (col < 3) {
        let row: usize = 0;
        while (row < 3) {
            let acc: f64 = 0.0;
            let k: usize = 0;
            while (k < 3) {
                acc = acc + a_buf[row + k * 3] * b_buf[k + col * 3];
                k = k + 1;
            }
            let idx = row + col * 3;
            c_buf[idx] = alpha * acc + beta * c_buf[idx];
            row = row + 1;
        }
        col = col + 1;
    }
}

/// Static 3x3 BLAS `gemv`: `y = alpha * A * x + beta * y` on `[3]f64` buffers.
pub fn blas_gemv_3(
    y_buf: *[3]f64,
    alpha: f64,
    a_buf: [9]f64,
    x_buf: [3]f64,
    beta: f64,
) {
    let row: usize = 0;
    while (row < 3) {
        let acc: f64 = 0.0;
        let col: usize = 0;
        while (col < 3) {
            acc = acc + a_buf[row + col * 3] * x_buf[col];
            col = col + 1;
        }
        y_buf[row] = alpha * acc + beta * y_buf[row];
        row = row + 1;
    }
}

/// Static 3x3 BLAS `ger`: `A = alpha * x * y^T + beta * A`.
pub fn blas_ger_3(
    a_buf: *[9]f64,
    alpha: f64,
    x_buf: [3]f64,
    y_buf: [3]f64,
    beta: f64,
) {
    let col: usize = 0;
    while (col < 3) {
        let ay = alpha * y_buf[col];
        let row: usize = 0;
        while (row < 3) {
            let idx = row + col * 3;
            a_buf[idx] = beta * a_buf[idx] + ay * x_buf[row];
            row = row + 1;
        }
        col = col + 1;
    }
}


/// Static 4x4 BLAS `gemm`: `C = alpha * A * B + beta * C` on `[16]f64` buffers.
pub fn blas_gemm_4x4(
    c_buf: *[16]f64,
    alpha: f64,
    a_buf: [16]f64,
    b_buf: [16]f64,
    beta: f64,
) {
    let col: usize = 0;
    while (col < 4) {
        let row: usize = 0;
        while (row < 4) {
            let acc: f64 = 0.0;
            let k: usize = 0;
            while (k < 4) {
                acc = acc + a_buf[row + k * 4] * b_buf[k + col * 4];
                k = k + 1;
            }
            let idx = row + col * 4;
            c_buf[idx] = alpha * acc + beta * c_buf[idx];
            row = row + 1;
        }
        col = col + 1;
    }
}

/// Static 4x4 BLAS `gemv`: `y = alpha * A * x + beta * y` on `[4]f64` buffers.
pub fn blas_gemv_4(
    y_buf: *[4]f64,
    alpha: f64,
    a_buf: [16]f64,
    x_buf: [4]f64,
    beta: f64,
) {
    let row: usize = 0;
    while (row < 4) {
        let acc: f64 = 0.0;
        let col: usize = 0;
        while (col < 4) {
            acc = acc + a_buf[row + col * 4] * x_buf[col];
            col = col + 1;
        }
        y_buf[row] = alpha * acc + beta * y_buf[row];
        row = row + 1;
    }
}

/// Static 4x4 BLAS `ger`: `A = alpha * x * y^T + beta * A`.
pub fn blas_ger_4(
    a_buf: *[16]f64,
    alpha: f64,
    x_buf: [4]f64,
    y_buf: [4]f64,
    beta: f64,
) {
    let col: usize = 0;
    while (col < 4) {
        let ay = alpha * y_buf[col];
        let row: usize = 0;
        while (row < 4) {
            let idx = row + col * 4;
            a_buf[idx] = beta * a_buf[idx] + ay * x_buf[row];
            row = row + 1;
        }
        col = col + 1;
    }
}

/// Single-precision BLAS Level-1 `axpy`: `y = alpha * x + beta * y`.
pub fn blas_axpy_f32(y: *[]f32, alpha: f32, x: []f32, beta: f32) {
    let n = if (y.len < x.len) { y.len } else { x.len };
    let idx: usize = 0;
    while (idx < n) {
        y[idx] = alpha * x[idx] + beta * y[idx];
        idx = idx + 1;
    }
}

/// Single-precision BLAS Level-1 `dot`: `sum(x_i * y_i)`.
pub fn blas_dot_f32(x: []f32, y: []f32): f32 {
    let n = if (x.len < y.len) { x.len } else { y.len };
    let acc: f32 = 0.0 as f32;
    let idx: usize = 0;
    while (idx < n) {
        acc = acc + x[idx] * y[idx];
        idx = idx + 1;
    }
    return acc;
}

/// Single-precision BLAS Level-1 `scal`: `x = alpha * x`.
pub fn blas_scal_f32(x: *[]f32, alpha: f32) {
    let idx: usize = 0;
    while (idx < x.len) {
        x[idx] = x[idx] * alpha;
        idx = idx + 1;
    }
}

/// Single-precision BLAS Level-2 `gemv`: `y = alpha * A * x + beta * y` (column-major `A`).
pub fn blas_gemv_f32(
    y: *[]f32,
    alpha: f32,
    a: []f32,
    nr: usize,
    nc: usize,
    x: []f32,
    beta: f32,
) {
    let r: usize = 0;
    while (r < nr && r < y.len) {
        y[r] = y[r] * beta;
        r = r + 1;
    }
    let c: usize = 0;
    while (c < nc && c < x.len) {
        let ax = alpha * x[c];
        if (ax != (0.0 as f32)) {
            let r2: usize = 0;
            while (r2 < nr && r2 < y.len) {
                let idx = r2 + c * nr;
                if (idx < a.len) {
                    y[r2] = y[r2] + ax * a[idx];
                }
                r2 = r2 + 1;
            }
        }
        c = c + 1;
    }
}

/// Single-precision BLAS Level-3 `gemm`: `C = alpha * A * B + beta * C` (column-major).
pub fn blas_gemm_f32(
    c_buf: *[]f32,
    alpha: f32,
    a: []f32,
    b: []f32,
    m: usize,
    n: usize,
    k_dim: usize,
    beta: f32,
) {
    let idx: usize = 0;
    while (idx < c_buf.len) {
        c_buf[idx] = c_buf[idx] * beta;
        idx = idx + 1;
    }
    let j: usize = 0;
    while (j < n) {
        let k: usize = 0;
        while (k < k_dim) {
            let b_idx = k + j * k_dim;
            if (b_idx < b.len) {
                let ab = alpha * b[b_idx];
                if (ab != (0.0 as f32)) {
                    let r: usize = 0;
                    while (r < m) {
                        let a_idx = r + k * m;
                        let c_idx = r + j * m;
                        if (a_idx < a.len && c_idx < c_buf.len) {
                            c_buf[c_idx] = c_buf[c_idx] + a[a_idx] * ab;
                        }
                        r = r + 1;
                    }
                }
            }
            k = k + 1;
        }
        j = j + 1;
    }
}

/// Single-precision BLAS Level-2 `ger`: `A = alpha * x * y^T + beta * A`.
pub fn blas_ger_f32(
    a: *[]f32,
    nr: usize,
    nc: usize,
    alpha: f32,
    x: []f32,
    y: []f32,
    beta: f32,
) {
    let c: usize = 0;
    while (c < nc && c < y.len) {
        let ay = alpha * y[c];
        let r: usize = 0;
        while (r < nr && r < x.len) {
            let idx = r + c * nr;
            if (idx < a.len) {
                a[idx] = beta * a[idx] + ay * x[r];
            }
            r = r + 1;
        }
        c = c + 1;
    }
}

/// Static 2x2 lower-triangular matrix (`BlasLowerTri2`).
@[Copy, Clone, Debug, PartialEq]
pub struct BlasLowerTri2 {
    /// Column-major lower-triangular storage.
    pub data: [4]f64;

    /// Zero lower-triangular 2x2 matrix.
    pub static fn zeros(): BlasLowerTri2 {
        let d: [4]f64 = [0.0, 0.0, 0.0, 0.0];
        return BlasLowerTri2{ data: d };
    }

    /// Identity lower-triangular 2x2 matrix.
    pub static fn identity(): BlasLowerTri2 {
        let m = BlasLowerTri2.zeros();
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

/// Static 2x2 upper-triangular matrix (`BlasUpperTri2`).
@[Copy, Clone, Debug, PartialEq]
pub struct BlasUpperTri2 {
    /// Column-major upper-triangular storage.
    pub data: [4]f64;

    /// Zero upper-triangular 2x2 matrix.
    pub static fn zeros(): BlasUpperTri2 {
        let d: [4]f64 = [0.0, 0.0, 0.0, 0.0];
        return BlasUpperTri2{ data: d };
    }

    /// Identity upper-triangular 2x2 matrix.
    pub static fn identity(): BlasUpperTri2 {
        let m = BlasUpperTri2.zeros();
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


/// Static 3x3 lower-triangular matrix (`BlasLowerTri3`).
@[Copy, Clone, Debug, PartialEq]
pub struct BlasLowerTri3 {
    /// Column-major lower-triangular storage.
    pub data: [9]f64;

    /// Zero lower-triangular 3x3 matrix.
    pub static fn zeros(): BlasLowerTri3 {
        let d: [9]f64 = [0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0];
        return BlasLowerTri3{ data: d };
    }

    /// Identity lower-triangular 3x3 matrix.
    pub static fn identity(): BlasLowerTri3 {
        let m = BlasLowerTri3.zeros();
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

/// Static 3x3 upper-triangular matrix (`BlasUpperTri3`).
@[Copy, Clone, Debug, PartialEq]
pub struct BlasUpperTri3 {
    /// Column-major upper-triangular storage.
    pub data: [9]f64;

    /// Zero upper-triangular 3x3 matrix.
    pub static fn zeros(): BlasUpperTri3 {
        let d: [9]f64 = [0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0];
        return BlasUpperTri3{ data: d };
    }

    /// Identity upper-triangular 3x3 matrix.
    pub static fn identity(): BlasUpperTri3 {
        let m = BlasUpperTri3.zeros();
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
