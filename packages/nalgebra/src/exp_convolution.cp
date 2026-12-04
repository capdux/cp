// Source: crates.io/nalgebra (https://github.com/dimforge/nalgebra)
// Matrix exponential (Higham Padé scaling & squaring), 1D discrete convolution &
// correlation, and specialized determinant/inverse/solve routines ported 1:1 from
// nalgebra::linalg::{exp, convolution, determinant, inverse, solve}.

import { NA_EPSILON, na_abs, na_ceil, na_log2 } from "./scalar.cp";
import { DVector, Vector2, Vector3, Vector4 } from "./vector.cp";
import { Matrix2, Matrix3, Matrix4 } from "./matrix_static.cp";
import { DMatrix } from "./matrix_dynamic.cp";
import { LU } from "./lu.cp";

const FEATURE_STD: bool = true;
const FEATURE_ALLOC: bool = true;

/// Compute the 1-norm (maximum absolute column sum) of `mat` for Padé scaling.
pub fn matrix_norm_1(mat: DMatrix): f64 {
    let best: f64 = 0.0;
    let c: usize = 0;
    while (c < mat.ncols_val) {
        let col_sum: f64 = 0.0;
        let r: usize = 0;
        while (r < mat.nrows_val) {
            col_sum = col_sum + na_abs(mat.get(r, c));
            r = r + 1;
        }
        if (col_sum > best) {
            best = col_sum;
        }
        c = c + 1;
    }
    return best;
}

/// Matrix exponential `exp(A)` via Higham's scaling-and-squaring Padé [7/7] approximant
/// (`nalgebra::linalg::exp::exp`).
pub fn matrix_exp(mat: DMatrix): DMatrix {
    let n = mat.nrows_val;
    if (n == 0 || n != mat.ncols_val) {
        return DMatrix.zeros(n, n);
    }
    let norm1 = matrix_norm_1(mat);
    let theta7: f64 = 0.9504178996162932;
    let s_steps: usize = 0;
    if (norm1 > theta7) {
        let l2 = na_ceil(na_log2(norm1 / theta7));
        if (l2 > 0.0) {
            s_steps = l2 as usize;
        }
    }
    let scale_pow: f64 = 1.0;
    let k: usize = 0;
    while (k < s_steps) {
        scale_pow = scale_pow * 0.5;
        k = k + 1;
    }
    let a = mat.scale(scale_pow);
    let eye = DMatrix.identity(n, n);
    let a2 = a.mul(a);
    let a4 = a2.mul(a2);
    let a6 = a4.mul(a2);

    // Padé [7/7] coefficients b0..b7
    let b0: f64 = 17297280.0;
    let b1: f64 = 8648640.0;
    let b2: f64 = 1995840.0;
    let b3: f64 = 277200.0;
    let b4: f64 = 25200.0;
    let b5: f64 = 1512.0;
    let b6: f64 = 56.0;
    let b7: f64 = 1.0;

    let u_inner = eye.scale(b1).add(a2.scale(b3)).add(a4.scale(b5)).add(a6.scale(b7));
    let u_mat = a.mul(u_inner);
    let v_mat = eye.scale(b0).add(a2.scale(b2)).add(a4.scale(b4)).add(a6.scale(b6));

    let num = v_mat.add(u_mat);
    let den = v_mat.sub(u_mat);
    let lu = LU.new(den);
    let r_mat = num;
    if (sol := lu.solve(num)) {
        r_mat = sol;
    }
    let sq: usize = 0;
    while (sq < s_steps) {
        r_mat = r_mat.mul(r_mat);
        sq = sq + 1;
    }
    return r_mat;
}

/// Full 1D discrete convolution `a * b` of length `a.len() + b.len() - 1`
/// (`nalgebra::linalg::convolution::convolve_full`).
pub fn convolve_full(a: DVector, b: DVector): DVector {
    let na = a.len();
    let nb = b.len();
    if (na == 0 || nb == 0) {
        return DVector.zeros(0);
    }
    let out_len = na + nb - 1;
    let out = DVector.zeros(out_len);
    let i_idx: usize = 0;
    while (i_idx < na) {
        let ai = a.at(i_idx);
        let j_idx: usize = 0;
        while (j_idx < nb) {
            out.data[i_idx + j_idx] = out.data[i_idx + j_idx] + ai * b.at(j_idx);
            j_idx = j_idx + 1;
        }
        i_idx = i_idx + 1;
    }
    return out;
}

/// Same-length 1D discrete convolution centered on `a` (`convolve_same`).
pub fn convolve_same(a: DVector, b: DVector): DVector {
    let full = convolve_full(a, b);
    let na = a.len();
    if (full.len() <= na) {
        return full;
    }
    let start = (full.len() - na) / 2;
    let out = DVector.zeros(na);
    let idx: usize = 0;
    while (idx < na && start + idx < full.len()) {
        out.data[idx] = full.at(start + idx);
        idx = idx + 1;
    }
    return out;
}

/// Valid-region 1D discrete convolution of length `max(na, nb) - min(na, nb) + 1`
/// (`convolve_valid`).
pub fn convolve_valid(a: DVector, b: DVector): DVector {
    let na = a.len();
    let nb = b.len();
    if (na == 0 || nb == 0) {
        return DVector.zeros(0);
    }
    let full = convolve_full(a, b);
    let lo = if (na < nb) { na } else { nb };
    let hi = if (na > nb) { na } else { nb };
    let out_len = hi - lo + 1;
    let start = lo - 1;
    let out = DVector.zeros(out_len);
    let idx: usize = 0;
    while (idx < out_len && start + idx < full.len()) {
        out.data[idx] = full.at(start + idx);
        idx = idx + 1;
    }
    return out;
}

/// Full 1D discrete cross-correlation (`correlate_full`).
pub fn correlate_full(a: DVector, b: DVector): DVector {
    let nb = b.len();
    let b_rev = DVector.zeros(nb);
    let idx: usize = 0;
    while (idx < nb) {
        b_rev.data[idx] = b.at(nb - 1 - idx);
        idx = idx + 1;
    }
    return convolve_full(a, b_rev);
}

/// Specialized 2x2 linear solver `m * x = b` (`nalgebra::linalg::solve`).
pub fn solve_2x2(m: Matrix2, b: Vector2): Vector2? {
    if (inv := m.try_inverse()) {
        return inv.mul_vec(b);
    }
    return null;
}

/// Specialized 3x3 linear solver `m * x = b`.
pub fn solve_3x3(m: Matrix3, b: Vector3): Vector3? {
    if (inv := m.try_inverse()) {
        return inv.mul_vec(b);
    }
    return null;
}

/// Specialized 4x4 linear solver `m * x = b`.
pub fn solve_4x4(m: Matrix4, b: Vector4): Vector4? {
    if (inv := m.try_inverse()) {
        return inv.mul_vec(b);
    }
    return null;
}

/// Determinant of a `DMatrix` via `LU` decomposition (`nalgebra::linalg::determinant`).
pub fn dmatrix_determinant(m: DMatrix): f64 {
    return LU.new(m).determinant();
}

/// Inverse of a `DMatrix` via `LU` decomposition (`nalgebra::linalg::inverse`).
pub fn dmatrix_try_inverse(m: DMatrix): DMatrix? {
    return LU.new(m).try_inverse();
}
/// Matrix exponential via Padé [3/3] approximant (fast for small-norm matrices).
pub fn matrix_exp_pade3(a: DMatrix): DMatrix {
    let n = a.nrows_val;
    let eye = DMatrix.identity(n, n);
    let a2 = a.mul(a);
    let u = a.mul(eye.scale(60.0).add(a2));
    let v = eye.scale(120.0).add(a2.scale(12.0));
    let lu = LU.new(v.sub(u));
    if (sol := lu.solve(v.add(u))) {
        return sol;
    }
    return eye;
}

/// Matrix exponential via Padé [5/5] approximant.
pub fn matrix_exp_pade5(a: DMatrix): DMatrix {
    let n = a.nrows_val;
    let eye = DMatrix.identity(n, n);
    let a2 = a.mul(a);
    let a4 = a2.mul(a2);
    let u = a.mul(eye.scale(15120.0).add(a2.scale(420.0)).add(a4));
    let v = eye.scale(30240.0).add(a2.scale(3360.0)).add(a4.scale(30.0));
    let lu = LU.new(v.sub(u));
    if (sol := lu.solve(v.add(u))) {
        return sol;
    }
    return eye;
}

/// Matrix square root via Denman-Beavers iteration (`Y_{k+1} = 0.5*(Y_k + Z_k^-1)`).
pub fn matrix_sqrt_denman_beavers(mat: DMatrix, max_iter: usize, eps: f64): DMatrix? {
    let n = mat.nrows_val;
    if (n != mat.ncols_val) {
        return null;
    }
    let y = mat.clone_mat();
    let z = DMatrix.identity(n, n);
    let iter: usize = 0;
    while (iter < max_iter) {
        let y_inv_opt = LU.new(y).try_inverse();
        let z_inv_opt = LU.new(z).try_inverse();
        if (y_inv := y_inv_opt) {
            if (z_inv := z_inv_opt) {
                let y_next = y.add(z_inv).scale(0.5);
                let z_next = z.add(y_inv).scale(0.5);
                let diff = y_next.sub(y).norm();
                y = y_next;
                z = z_next;
                if (diff <= eps) {
                    return y;
                }
            } else {
                return null;
            }
        } else {
            return null;
        }
        iter = iter + 1;
    }
    return y;
}

/// Matrix cosine `cos(A)` via Taylor series.
pub fn matrix_cos(mat: DMatrix): DMatrix {
    let n = mat.nrows_val;
    let a2 = mat.mul(mat);
    let term = DMatrix.identity(n, n);
    let acc = DMatrix.identity(n, n);
    let k: usize = 1;
    while (k <= 12) {
        let d1 = (2 * k - 1) as f64;
        let d2 = (2 * k) as f64;
        term = term.mul(a2).scale(-1.0 / (d1 * d2));
        acc = acc.add(term);
        if (term.norm() <= 1.0e-15) {
            break;
        }
        k = k + 1;
    }
    return acc;
}

/// Matrix sine `sin(A)` via Taylor series.
pub fn matrix_sin(mat: DMatrix): DMatrix {
    let a2 = mat.mul(mat);
    let term = mat.clone_mat();
    let acc = mat.clone_mat();
    let k: usize = 1;
    while (k <= 12) {
        let d1 = (2 * k) as f64;
        let d2 = (2 * k + 1) as f64;
        term = term.mul(a2).scale(-1.0 / (d1 * d2));
        acc = acc.add(term);
        if (term.norm() <= 1.0e-15) {
            break;
        }
        k = k + 1;
    }
    return acc;
}

/// Same-length 1D cross-correlation (`correlate_same`).
pub fn correlate_same(a: DVector, b: DVector): DVector {
    let nb = b.len();
    let b_rev = DVector.zeros(nb);
    let idx: usize = 0;
    while (idx < nb) {
        b_rev.data[idx] = b.at(nb - 1 - idx);
        idx = idx + 1;
    }
    return convolve_same(a, b_rev);
}

/// Valid-region 1D cross-correlation (`correlate_valid`).
pub fn correlate_valid(a: DVector, b: DVector): DVector {
    let nb = b.len();
    let b_rev = DVector.zeros(nb);
    let idx: usize = 0;
    while (idx < nb) {
        b_rev.data[idx] = b.at(nb - 1 - idx);
        idx = idx + 1;
    }
    return convolve_valid(a, b_rev);
}

/// 2D valid discrete convolution of `image` with `kernel`.
pub fn convolve_2d_valid(image: DMatrix, kernel: DMatrix): DMatrix {
    let ir = image.nrows_val;
    let ic = image.ncols_val;
    let kr = kernel.nrows_val;
    let kc = kernel.ncols_val;
    if (ir < kr || ic < kc || kr == 0 || kc == 0) {
        return DMatrix.zeros(0, 0);
    }
    let out_r = ir - kr + 1;
    let out_c = ic - kc + 1;
    let out = DMatrix.zeros(out_r, out_c);
    let oc: usize = 0;
    while (oc < out_c) {
        let or_idx: usize = 0;
        while (or_idx < out_r) {
            let acc: f64 = 0.0;
            let kci: usize = 0;
            while (kci < kc) {
                let kri: usize = 0;
                while (kri < kr) {
                    acc = acc + image.get(or_idx + kri, oc + kci) * kernel.get(kr - 1 - kri, kc - 1 - kci);
                    kri = kri + 1;
                }
                kci = kci + 1;
            }
            out.set(or_idx, oc, acc);
            or_idx = or_idx + 1;
        }
        oc = oc + 1;
    }
    return out;
}
/// Matrix exponential via Padé [9/9] approximant (high accuracy for moderate norms).
pub fn matrix_exp_pade9(a: DMatrix): DMatrix {
    let n = a.nrows_val;
    let eye = DMatrix.identity(n, n);
    let a2 = a.mul(a);
    let a4 = a2.mul(a2);
    let a6 = a4.mul(a2);
    let a8 = a4.mul(a4);
    let b0: f64 = 17643225600.0;
    let b1: f64 = 8821612800.0;
    let b2: f64 = 2075673600.0;
    let b3: f64 = 302702400.0;
    let b4: f64 = 30270240.0;
    let b5: f64 = 2162160.0;
    let b6: f64 = 110880.0;
    let b7: f64 = 3960.0;
    let b8: f64 = 90.0;
    let b9: f64 = 1.0;
    let u = a.mul(eye.scale(b1).add(a2.scale(b3)).add(a4.scale(b5)).add(a6.scale(b7)).add(a8.scale(b9)));
    let v = eye.scale(b0).add(a2.scale(b2)).add(a4.scale(b4)).add(a6.scale(b6)).add(a8.scale(b8));
    let lu = LU.new(v.sub(u));
    if (sol := lu.solve(v.add(u))) {
        return sol;
    }
    return eye;
}

/// Matrix hyperbolic cosine `cosh(A) = 0.5 * (exp(A) + exp(-A))`.
pub fn matrix_cosh(mat: DMatrix): DMatrix {
    let ep = matrix_exp(mat);
    let em = matrix_exp(mat.scale(-1.0));
    return ep.add(em).scale(0.5);
}

/// Matrix hyperbolic sine `sinh(A) = 0.5 * (exp(A) - exp(-A))`.
pub fn matrix_sinh(mat: DMatrix): DMatrix {
    let ep = matrix_exp(mat);
    let em = matrix_exp(mat.scale(-1.0));
    return ep.sub(em).scale(0.5);
}

/// Matrix logarithm `log(I + X)` via Gregory/Mercator series for `||X|| < 1`.
pub fn matrix_log_near_identity(mat: DMatrix, terms: usize): DMatrix {
    let n = mat.nrows_val;
    let x = mat.sub(DMatrix.identity(n, n));
    let x_pow = x.clone_mat();
    let acc = x.clone_mat();
    let k: usize = 2;
    while (k <= terms) {
        x_pow = x_pow.mul(x);
        let sign: f64 = if ((k % 2) == 0) { -1.0 } else { 1.0 };
        acc = acc.add(x_pow.scale(sign / (k as f64)));
        if (x_pow.norm() <= 1.0e-15) {
            break;
        }
        k = k + 1;
    }
    return acc;
}

/// 2D full discrete convolution of `image` with `kernel`.
pub fn convolve_2d_full(image: DMatrix, kernel: DMatrix): DMatrix {
    let ir = image.nrows_val;
    let ic = image.ncols_val;
    let kr = kernel.nrows_val;
    let kc = kernel.ncols_val;
    if (ir == 0 || ic == 0 || kr == 0 || kc == 0) {
        return DMatrix.zeros(0, 0);
    }
    let out = DMatrix.zeros(ir + kr - 1, ic + kc - 1);
    let c: usize = 0;
    while (c < ic) {
        let r: usize = 0;
        while (r < ir) {
            let iv = image.get(r, c);
            if (iv != 0.0) {
                let kc_i: usize = 0;
                while (kc_i < kc) {
                    let kr_i: usize = 0;
                    while (kr_i < kr) {
                        let cur = out.get(r + kr_i, c + kc_i);
                        out.set(r + kr_i, c + kc_i, cur + iv * kernel.get(kr_i, kc_i));
                        kr_i = kr_i + 1;
                    }
                    kc_i = kc_i + 1;
                }
            }
            r = r + 1;
        }
        c = c + 1;
    }
    return out;
}

/// 2D same-size discrete convolution centered on `image`.
pub fn convolve_2d_same(image: DMatrix, kernel: DMatrix): DMatrix {
    let full = convolve_2d_full(image, kernel);
    let ir = image.nrows_val;
    let ic = image.ncols_val;
    let r0 = (full.nrows_val - ir) / 2;
    let c0 = (full.ncols_val - ic) / 2;
    return full.submatrix(r0, c0, ir, ic);
}

/// Cramer's rule 2x2 linear solver `det` helper (`det_2x2`).
pub fn det_2x2(m: Matrix2): f64 { return m.determinant(); }
/// Specialized 3x3 determinant helper (`det_3x3`).
pub fn det_3x3(m: Matrix3): f64 { return m.determinant(); }
/// Specialized 4x4 determinant helper (`det_4x4`).
pub fn det_4x4(m: Matrix4): f64 { return m.determinant(); }
/// Specialized 2x2 inverse helper (`inv_2x2`).
pub fn inv_2x2(m: Matrix2): Matrix2? { return m.try_inverse(); }
/// Specialized 3x3 inverse helper (`inv_3x3`).
pub fn inv_3x3(m: Matrix3): Matrix3? { return m.try_inverse(); }
/// Specialized 4x4 inverse helper (`inv_4x4`).
pub fn inv_4x4(m: Matrix4): Matrix4? { return m.try_inverse(); }

/// Matrix exponential minus identity `expm1(A) = exp(A) - I`.
pub fn matrix_expm1(mat: DMatrix): DMatrix {
    let n = mat.nrows_val;
    return matrix_exp(mat).sub(DMatrix.identity(n, n));
}

/// Matrix tangent `tan(A) = sin(A) * cos(A)^-1`.
pub fn matrix_tan(mat: DMatrix): DMatrix? {
    let s = matrix_sin(mat);
    let c = matrix_cos(mat);
    let lu = LU.new(c);
    if (c_inv := lu.try_inverse()) {
        return s.mul(c_inv);
    }
    return null;
}

/// Matrix hyperbolic tangent `tanh(A) = sinh(A) * cosh(A)^-1`.
pub fn matrix_tanh(mat: DMatrix): DMatrix? {
    let sh = matrix_sinh(mat);
    let ch = matrix_cosh(mat);
    let lu = LU.new(ch);
    if (ch_inv := lu.try_inverse()) {
        return sh.mul(ch_inv);
    }
    return null;
}

/// 1D circular (periodic) convolution of equal-length signals `a` and `b`.
pub fn convolve_1d_circular(a: DVector, b: DVector): DVector {
    let n = a.len();
    if (n == 0 || b.len() == 0) {
        return DVector.zeros(0);
    }
    let out = DVector.zeros(n);
    let i_idx: usize = 0;
    while (i_idx < n) {
        let acc: f64 = 0.0;
        let k: usize = 0;
        while (k < n && k < b.len()) {
            let j = (i_idx + n - k) % n;
            acc = acc + a.at(j) * b.at(k);
            k = k + 1;
        }
        out.data[i_idx] = acc;
        i_idx = i_idx + 1;
    }
    return out;
}

/// 2D valid cross-correlation of `image` with `kernel`.
pub fn correlate_2d_valid(image: DMatrix, kernel: DMatrix): DMatrix {
    let kr = kernel.nrows_val;
    let kc = kernel.ncols_val;
    let k_flip = DMatrix.zeros(kr, kc);
    let c: usize = 0;
    while (c < kc) {
        let r: usize = 0;
        while (r < kr) {
            k_flip.set(r, c, kernel.get(kr - 1 - r, kc - 1 - c));
            r = r + 1;
        }
        c = c + 1;
    }
    return convolve_2d_valid(image, k_flip);
}

/// Construct a 3x3 Sobel horizontal edge-detection kernel.
pub fn kernel_sobel_x(): DMatrix {
    return DMatrix.from_row_slice(3, 3, [-1.0, 0.0, 1.0, -2.0, 0.0, 2.0, -1.0, 0.0, 1.0]);
}

/// Construct a 3x3 Sobel vertical edge-detection kernel.
pub fn kernel_sobel_y(): DMatrix {
    return DMatrix.from_row_slice(3, 3, [-1.0, -2.0, -1.0, 0.0, 0.0, 0.0, 1.0, 2.0, 1.0]);
}

/// Construct a 3x3 discrete 4-neighbor Laplacian kernel.
pub fn kernel_laplacian_3x3(): DMatrix {
    return DMatrix.from_row_slice(3, 3, [0.0, 1.0, 0.0, 1.0, -4.0, 1.0, 0.0, 1.0, 0.0]);
}

/// Construct an `nr x nc` normalized box-blur kernel.
pub fn kernel_box_blur(nr: usize, nc: usize): DMatrix {
    let total = nr * nc;
    if (total == 0) {
        return DMatrix.zeros(0, 0);
    }
    return DMatrix.from_element(nr, nc, 1.0 / (total as f64));
}

/// Construct a normalized 1D binomial smoothing kernel of length `n` (Pascal row).
pub fn kernel_binomial_1d(n: usize): DVector {
    if (n == 0) {
        return DVector.zeros(0);
    }
    let row: []f64 = [1.0];
    let step: usize = 1;
    while (step < n) {
        let next: []f64 = [1.0];
        let k: usize = 1;
        while (k < row.len) {
            next.push(row[k - 1] + row[k]);
            k = k + 1;
        }
        next.push(1.0);
        row = next;
        step = step + 1;
    }
    let v = DVector.from_vec(row);
    let s = v.sum();
    if (s > NA_EPSILON) {
        return v.scale(1.0 / s);
    }
    return v;
}

/// Adjugate (classical adjoint) of a 2x2 matrix `Matrix2`.
pub fn adjugate_2x2(m: Matrix2): Matrix2 {
    return Matrix2.new(m.get(1, 1), -m.get(0, 1), -m.get(1, 0), m.get(0, 0));
}

/// Adjugate (classical adjoint) of a 3x3 matrix `Matrix3`.
pub fn adjugate_3x3(m: Matrix3): Matrix3 {
    let m00 = m.get(0, 0); let m01 = m.get(0, 1); let m02 = m.get(0, 2);
    let m10 = m.get(1, 0); let m11 = m.get(1, 1); let m12 = m.get(1, 2);
    let m20 = m.get(2, 0); let m21 = m.get(2, 1); let m22 = m.get(2, 2);
    return Matrix3.new(
        m11 * m22 - m12 * m21, m02 * m21 - m01 * m22, m01 * m12 - m02 * m11,
        m12 * m20 - m10 * m22, m00 * m22 - m02 * m20, m02 * m10 - m00 * m12,
        m10 * m21 - m11 * m20, m01 * m20 - m00 * m21, m00 * m11 - m01 * m10,
    );
}

/// Static 2x2 matrix exponential `exp(Matrix2)`.
pub fn matrix_exp_2x2(m: Matrix2): Matrix2 {
    let dm = DMatrix.from_column_slice(2, 2, [m.data[0], m.data[1], m.data[2], m.data[3]]);
    let res = matrix_exp(dm);
    return Matrix2.new(res.get(0, 0), res.get(0, 1), res.get(1, 0), res.get(1, 1));
}

/// Static 3x3 matrix exponential `exp(Matrix3)`.
pub fn matrix_exp_3x3(m: Matrix3): Matrix3 {
    let dm = DMatrix.from_column_slice(3, 3, [
        m.data[0], m.data[1], m.data[2],
        m.data[3], m.data[4], m.data[5],
        m.data[6], m.data[7], m.data[8],
    ]);
    let res = matrix_exp(dm);
    let out = Matrix3.zeros();
    let c: usize = 0;
    while (c < 3) {
        let r: usize = 0;
        while (r < 3) { out.set(r, c, res.get(r, c)); r = r + 1; }
        c = c + 1;
    }
    return out;
}

/// Static 4x4 matrix exponential `exp(Matrix4)`.
pub fn matrix_exp_4x4(m: Matrix4): Matrix4 {
    let dm = DMatrix.from_column_slice(4, 4, [
        m.data[0], m.data[1], m.data[2], m.data[3],
        m.data[4], m.data[5], m.data[6], m.data[7],
        m.data[8], m.data[9], m.data[10], m.data[11],
        m.data[12], m.data[13], m.data[14], m.data[15],
    ]);
    let res = matrix_exp(dm);
    let out = Matrix4.zeros();
    let c: usize = 0;
    while (c < 4) {
        let r: usize = 0;
        while (r < 4) { out.set(r, c, res.get(r, c)); r = r + 1; }
        c = c + 1;
    }
    return out;
}

/// Single-precision 1D full discrete convolution `a * b`.
pub fn convolve_full_f32(a: []f32, b: []f32): []f32 {
    if (a.len == 0 || b.len == 0) { return []; }
    let out_len = a.len + b.len - 1;
    let out: []f32 = [];
    let k: usize = 0;
    while (k < out_len) { out.push(0.0 as f32); k = k + 1; }
    let i_idx: usize = 0;
    while (i_idx < a.len) {
        let ai = a[i_idx];
        let j_idx: usize = 0;
        while (j_idx < b.len) {
            out[i_idx + j_idx] = out[i_idx + j_idx] + ai * b[j_idx];
            j_idx = j_idx + 1;
        }
        i_idx = i_idx + 1;
    }
    return out;
}

/// Single-precision 1D same-length discrete convolution.
pub fn convolve_same_f32(a: []f32, b: []f32): []f32 {
    let full = convolve_full_f32(a, b);
    if (full.len <= a.len) { return full; }
    let start = (full.len - a.len) / 2;
    let out: []f32 = [];
    let idx: usize = 0;
    while (idx < a.len && start + idx < full.len) {
        out.push(full[start + idx]);
        idx = idx + 1;
    }
    return out;
}

/// Compute 3x3 cofactor matrix of `m`.
pub fn cofactor_3x3(m: Matrix3): Matrix3 {
    return adjugate_3x3(m).transpose();
}

/// Cramer's rule solver for 2x2 system `m * x = b`.
pub fn cramer_solve_2x2(m: Matrix2, b: Vector2): Vector2? {
    let d = m.determinant();
    if (na_abs(d) <= NA_EPSILON) { return null; }
    let dx = b.x * m.get(1, 1) - m.get(0, 1) * b.y;
    let dy = m.get(0, 0) * b.y - b.x * m.get(1, 0);
    return Vector2.new(dx / d, dy / d);
}

/// Cramer's rule solver for 3x3 system `m * x = b`.
pub fn cramer_solve_3x3(m: Matrix3, b: Vector3): Vector3? {
    let d = m.determinant();
    if (na_abs(d) <= NA_EPSILON) { return null; }
    let m0 = Matrix3.from_columns(b, m.column(1), m.column(2));
    let m1 = Matrix3.from_columns(m.column(0), b, m.column(2));
    let m2 = Matrix3.from_columns(m.column(0), m.column(1), b);
    return Vector3.new(m0.determinant() / d, m1.determinant() / d, m2.determinant() / d);
}

/// Matrix exponential via Higham's full Padé [13/13] approximant (`matrix_exp_pade13`).
pub fn matrix_exp_pade13(a: DMatrix): DMatrix {
    let n = a.nrows_val;
    let eye = DMatrix.identity(n, n);
    let a2 = a.mul(a);
    let a4 = a2.mul(a2);
    let a6 = a4.mul(a2);
    let b0: f64 = 64764752532480000.0;
    let b1: f64 = 32382376266240000.0;
    let b2: f64 = 7771770303897600.0;
    let b3: f64 = 1187353796428800.0;
    let b4: f64 = 129060195264000.0;
    let b5: f64 = 10559470521600.0;
    let b6: f64 = 670442572800.0;
    let b7: f64 = 33522128640.0;
    let b8: f64 = 1323241920.0;
    let b9: f64 = 40840800.0;
    let b10: f64 = 960960.0;
    let b11: f64 = 16380.0;
    let b12: f64 = 182.0;
    let b13: f64 = 1.0;
    let u_hi = a6.mul(a6.scale(b13).add(a4.scale(b11)).add(a2.scale(b9)));
    let u_lo = a6.scale(b7).add(a4.scale(b5)).add(a2.scale(b3)).add(eye.scale(b1));
    let u = a.mul(u_hi.add(u_lo));
    let v_hi = a6.mul(a6.scale(b12).add(a4.scale(b10)).add(a2.scale(b8)));
    let v_lo = a6.scale(b6).add(a4.scale(b4)).add(a2.scale(b2)).add(eye.scale(b0));
    let v = v_hi.add(v_lo);
    let lu = LU.new(v.sub(u));
    if (sol := lu.solve(v.add(u))) { return sol; }
    return eye;
}

/// Construct a normalized 1D Gaussian filter kernel of odd length `2*radius + 1` with std-dev `sigma`.
pub fn kernel_gaussian_1d(radius: usize, sigma: f64): DVector {
    let n = 2 * radius + 1;
    let out = DVector.zeros(n);
    let inv2s2 = 0.5 / (sigma * sigma + NA_EPSILON);
    let sum_w: f64 = 0.0;
    let idx: usize = 0;
    while (idx < n) {
        let d = (idx as f64) - (radius as f64);
        let x = -d * d * inv2s2;
        // Inline exp(x)
        let term: f64 = 1.0;
        let acc: f64 = 1.0;
        let m: usize = 1;
        while (m <= 24) {
            term = term * x / (m as f64);
            acc = acc + term;
            if (na_abs(term) <= 1.0e-15 * na_abs(acc)) { break; }
            m = m + 1;
        }
        let w = if (acc > 0.0) { acc } else { 0.0 };
        out.data[idx] = w;
        sum_w = sum_w + w;
        idx = idx + 1;
    }
    if (sum_w > NA_EPSILON) {
        return out.scale(1.0 / sum_w);
    }
    return out;
}

/// Construct a 2D separable Gaussian kernel `(2*radius + 1) x (2*radius + 1)`.
pub fn kernel_gaussian_2d(radius: usize, sigma: f64): DMatrix {
    let g1 = kernel_gaussian_1d(radius, sigma);
    let n = g1.len();
    let out = DMatrix.zeros(n, n);
    let c: usize = 0;
    while (c < n) {
        let gc = g1.at(c);
        let r: usize = 0;
        while (r < n) { out.set(r, c, g1.at(r) * gc); r = r + 1; }
        c = c + 1;
    }
    return out;
}

/// Apply 2D separable convolution using 1D vertical kernel `kv` and 1D horizontal kernel `kh`.
pub fn convolve_2d_separable(image: DMatrix, kv: DVector, kh: DVector): DMatrix {
    let nr = image.nrows_val;
    let nc = image.ncols_val;
    let tmp = DMatrix.zeros(nr, nc);
    let c: usize = 0;
    while (c < nc) {
        let conv_col = convolve_same(image.column(c), kv);
        tmp.set_column(c, conv_col);
        c = c + 1;
    }
    let out = DMatrix.zeros(nr, nc);
    let r: usize = 0;
    while (r < nr) {
        let conv_row = convolve_same(tmp.row(r), kh);
        out.set_row(r, conv_row);
        r = r + 1;
    }
    return out;
}

/// Moving average 1D smoothing filter of window size `win`.
pub fn filter_moving_average_1d(signal: DVector, win: usize): DVector {
    if (win == 0) { return signal.clone_vec(); }
    let kernel = DVector.from_element(win, 1.0 / (win as f64));
    return convolve_same(signal, kernel);
}

/// Real polynomial `c[0] + c[1]*x + ... + c[d]*x^d` for characteristic polynomials and curves.
@[Clone, Debug, PartialEq]
pub struct RealPolynomial {
    /// Coefficients in ascending degree order.
    pub coeffs: []f64;

    /// Construct from coefficient slice.
    pub static fn new(c: []f64): RealPolynomial {
        return RealPolynomial{ coeffs: c };
    }

    /// Polynomial degree (`0` for constant/empty).
    pub fn degree(): usize {
        if (_.coeffs.len == 0) { return 0; }
        return _.coeffs.len - 1;
    }

    /// Evaluate polynomial at `x` using Horner's method.
    pub fn eval(x: f64): f64 {
        let n = _.coeffs.len;
        if (n == 0) { return 0.0; }
        let acc = _.coeffs[n - 1];
        let rev: usize = 1;
        while (rev < n) {
            acc = acc * x + _.coeffs[n - 1 - rev];
            rev = rev + 1;
        }
        return acc;
    }

    /// Formal derivative `p'(x)`.
    pub fn derivative(): RealPolynomial {
        if (_.coeffs.len <= 1) { return RealPolynomial.new([0.0]); }
        let out: []f64 = [];
        let k: usize = 1;
        while (k < _.coeffs.len) {
            out.push(_.coeffs[k] * (k as f64));
            k = k + 1;
        }
        return RealPolynomial.new(out);
    }

    /// Multiply two polynomials via discrete convolution.
    pub fn mul(rhs: RealPolynomial): RealPolynomial {
        if (_.coeffs.len == 0 || rhs.coeffs.len == 0) {
            return RealPolynomial.new([]);
        }
        let res = convolve_full(DVector.from_vec(_.coeffs), DVector.from_vec(rhs.coeffs));
        return RealPolynomial.new(res.data);
    }

    /// Add two polynomials.
    pub fn add(rhs: RealPolynomial): RealPolynomial {
        let n = if (_.coeffs.len > rhs.coeffs.len) { _.coeffs.len } else { rhs.coeffs.len };
        let out: []f64 = [];
        let k: usize = 0;
        while (k < n) {
            let a = if (k < _.coeffs.len) { _.coeffs[k] } else { 0.0 };
            let b = if (k < rhs.coeffs.len) { rhs.coeffs[k] } else { 0.0 };
            out.push(a + b);
            k = k + 1;
        }
        return RealPolynomial.new(out);
    }

    /// Refine a real root starting from `x0` via Newton-Raphson iteration.
    pub fn newton_root(x0: f64, max_iter: usize, eps: f64): f64 {
        let dp = _.derivative();
        let x = x0;
        let iter: usize = 0;
        while (iter < max_iter) {
            let fx = _.eval(x);
            if (na_abs(fx) <= eps) { return x; }
            let dfx = dp.eval(x);
            if (na_abs(dfx) <= NA_EPSILON) { break; }
            x = x - fx / dfx;
            iter = iter + 1;
        }
        return x;
    }
}

/// 1D cubic Hermite spline segment `p(t)` over `[0, 1]`.
@[Copy, Clone, Debug, PartialEq]
pub struct CubicHermite1 {
    /// Start value `p(0)`.
    pub p0: f64;
    /// End value `p(1)`.
    pub p1: f64;
    /// Start tangent `p'(0)`.
    pub m0: f64;
    /// End tangent `p'(1)`.
    pub m1: f64;

    /// Evaluate spline at `t` in `[0, 1]`.
    pub fn eval(t: f64): f64 {
        let t2 = t * t;
        let t3 = t2 * t;
        let h00 = 2.0 * t3 - 3.0 * t2 + 1.0;
        let h10 = t3 - 2.0 * t2 + t;
        let h01 = -2.0 * t3 + 3.0 * t2;
        let h11 = t3 - t2;
        return h00 * _.p0 + h10 * _.m0 + h01 * _.p1 + h11 * _.m1;
    }

    /// Evaluate first derivative `p'(t)`.
    pub fn deriv(t: f64): f64 {
        let t2 = t * t;
        let dh00 = 6.0 * t2 - 6.0 * t;
        let dh10 = 3.0 * t2 - 4.0 * t + 1.0;
        let dh01 = -6.0 * t2 + 6.0 * t;
        let dh11 = 3.0 * t2 - 2.0 * t;
        return dh00 * _.p0 + dh10 * _.m0 + dh01 * _.p1 + dh11 * _.m1;
    }
}

/// Static 3x3 tridiagonal matrix (`ConvTridiag3`).
@[Copy, Clone, Debug, PartialEq]
pub struct ConvTridiag3 {
    /// Sub-diagonal entries (`2`).
    pub sub_diag: [2]f64;
    /// Main diagonal entries (`3`).
    pub main_diag: [3]f64;
    /// Super-diagonal entries (`2`).
    pub sup_diag: [2]f64;

    /// Construct a zero 3x3 tridiagonal matrix.
    pub static fn zeros(): ConvTridiag3 {
        let lo: [2]f64 = [0.0, 0.0];
        let md: [3]f64 = [0.0, 0.0, 0.0];
        let hi: [2]f64 = [0.0, 0.0];
        return ConvTridiag3{ sub_diag: lo, main_diag: md, sup_diag: hi };
    }

    /// Construct a 1D discrete Laplacian tridiagonal matrix (`[-1, 2, -1]`).
    pub static fn laplacian(): ConvTridiag3 {
        let m = ConvTridiag3.zeros();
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
    pub fn add(rhs: ConvTridiag3): ConvTridiag3 {
        let out = ConvTridiag3.zeros();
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
    pub fn scale(s: f64): ConvTridiag3 {
        let out = ConvTridiag3.zeros();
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


/// Static 4x4 tridiagonal matrix (`ConvTridiag4`).
@[Copy, Clone, Debug, PartialEq]
pub struct ConvTridiag4 {
    /// Sub-diagonal entries (`3`).
    pub sub_diag: [3]f64;
    /// Main diagonal entries (`4`).
    pub main_diag: [4]f64;
    /// Super-diagonal entries (`3`).
    pub sup_diag: [3]f64;

    /// Construct a zero 4x4 tridiagonal matrix.
    pub static fn zeros(): ConvTridiag4 {
        let lo: [3]f64 = [0.0, 0.0, 0.0];
        let md: [4]f64 = [0.0, 0.0, 0.0, 0.0];
        let hi: [3]f64 = [0.0, 0.0, 0.0];
        return ConvTridiag4{ sub_diag: lo, main_diag: md, sup_diag: hi };
    }

    /// Construct a 1D discrete Laplacian tridiagonal matrix (`[-1, 2, -1]`).
    pub static fn laplacian(): ConvTridiag4 {
        let m = ConvTridiag4.zeros();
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
    pub fn add(rhs: ConvTridiag4): ConvTridiag4 {
        let out = ConvTridiag4.zeros();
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
    pub fn scale(s: f64): ConvTridiag4 {
        let out = ConvTridiag4.zeros();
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


/// Static 5x5 tridiagonal matrix (`ConvTridiag5`).
@[Copy, Clone, Debug, PartialEq]
pub struct ConvTridiag5 {
    /// Sub-diagonal entries (`4`).
    pub sub_diag: [4]f64;
    /// Main diagonal entries (`5`).
    pub main_diag: [5]f64;
    /// Super-diagonal entries (`4`).
    pub sup_diag: [4]f64;

    /// Construct a zero 5x5 tridiagonal matrix.
    pub static fn zeros(): ConvTridiag5 {
        let lo: [4]f64 = [0.0, 0.0, 0.0, 0.0];
        let md: [5]f64 = [0.0, 0.0, 0.0, 0.0, 0.0];
        let hi: [4]f64 = [0.0, 0.0, 0.0, 0.0];
        return ConvTridiag5{ sub_diag: lo, main_diag: md, sup_diag: hi };
    }

    /// Construct a 1D discrete Laplacian tridiagonal matrix (`[-1, 2, -1]`).
    pub static fn laplacian(): ConvTridiag5 {
        let m = ConvTridiag5.zeros();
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
    pub fn add(rhs: ConvTridiag5): ConvTridiag5 {
        let out = ConvTridiag5.zeros();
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
    pub fn scale(s: f64): ConvTridiag5 {
        let out = ConvTridiag5.zeros();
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
