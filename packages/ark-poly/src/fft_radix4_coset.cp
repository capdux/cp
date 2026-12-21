// packages/ark-poly/src/fft_radix4_coset.cp
// Radix-4 FFT, Bluestein Chirp-Z Transform (arbitrary-size DFT), Polynomial Square-Free Decomposition,
// Formal Resultant & Discriminant, and Polynomial Root Finding for ark-poly@0.6.0.

import { U256, FpConfig, Fp } from "ark-ec";
import { PolyError, Radix2EvaluationDomain, nextPowerOfTwo, log2Exact } from "./domain_radix2.cp";
import { DensePolynomial } from "./univariate_dense.cp";
import { polyPowMod, extendedGcd } from "./polynomial_algorithms.cp";

// ============================================================================
// Radix-4 In-Place FFT (for sizes N = 4^k)
// ============================================================================

/// Base-4 digit reversal of `x` across `num_digits` base-4 digits.
pub fn digitReverse4(x: usize, num_digits: u32): usize {
    let res: usize = 0;
    let v = x;
    let i: u32 = 0;
    while (i < num_digits) {
        res = (res << 2) | (v & 3);
        v >>= 2;
        i += 1;
    }
    return res;
}

/// In-place Radix-4 FFT for power-of-four length `N = 4^k` with primitive N-th root `omega`.
pub fn radix4FftInPlace(a: []Fp, omega: Fp): PolyError!void {
    let n = a.len;
    if (n <= 1) return;
    let log2_n = log2Exact(n);
    if (((@as(usize, 1) << @intCast(log2_n)) != n) || ((log2_n & 1) != 0)) {
        return PolyError.InvalidDomainSize;
    }
    let digits: u32 = log2_n >> 1;
    let idx: usize = 0;
    while (idx < n) {
        let rev = digitReverse4(idx, digits);
        if (idx < rev) {
            let tmp = a[idx];
            a[idx] = a[rev];
            a[rev] = tmp;
        }
        idx += 1;
    }

    let fp = omega.cfg;
    // j_root = omega^{n/4}, a primitive 4th root of unity (j_root^2 = -1)
    let j_root = omega.powU64(@intCast(n >> 2));
    let m: usize = 4;
    while (m <= n) {
        let q = m >> 2;
        let w_step = omega.powU64(@intCast(n / m));
        let k: usize = 0;
        while (k < n) {
            let w1 = Fp.one(fp);
            let i: usize = 0;
            while (i < q) {
                let w2 = w1.square();
                let w3 = w2.mul(w1);

                let a0 = a[k + i];
                let a1 = a[k + i + q].mul(w1);
                let a2 = a[k + i + 2 * q].mul(w2);
                let a3 = a[k + i + 3 * q].mul(w3);

                let t0 = a0.add(a2);
                let t1 = a0.sub(a2);
                let t2 = a1.add(a3);
                let t3 = a1.sub(a3).mul(j_root);

                a[k + i] = t0.add(t2);
                a[k + i + q] = t1.add(t3);
                a[k + i + 2 * q] = t0.sub(t2);
                a[k + i + 3 * q] = t1.sub(t3);

                w1 = w1.mul(w_step);
                i += 1;
            }
            k += m;
        }
        m <<= 2;
    }
}

/// In-place Radix-4 IFFT for power-of-four length `N = 4^k`.
pub fn radix4IfftInPlace(a: []Fp, omega: Fp): PolyError!void {
    let n = a.len;
    if (n <= 1) return;
    let omega_inv = omega.inverse() catch return PolyError.FieldFailure;
    try radix4FftInPlace(a, omega_inv);
    let n_inv = Fp.fromU64(omega.cfg, @intCast(n)).inverse() catch return PolyError.FieldFailure;
    let i: usize = 0;
    while (i < n) {
        a[i] = a[i].mul(n_inv);
        i += 1;
    }
}

// ============================================================================
// Chirp-Z Transform (Bluestein Algorithm for Arbitrary Geometric Progressions)
// Evaluates f(offset * ratio^k) for k = 0..m-1 in O((n + m) log(n + m)) time!
// ============================================================================

/// Evaluate polynomial `coeffs[0..n]` at `m` geometric points `offset * ratio^k` (k = 0..m-1)
/// using Bluestein's identity: k*j = (k^2 + j^2 - (k - j)^2) / 2.
pub fn chirpZTransform(
    alloc: std.mem.Allocator,
    fp: *const FpConfig,
    coeffs: []const Fp,
    m: usize,
    offset: Fp,
    ratio: Fp,
): PolyError![]Fp {
    let out = unsafe { alloc.alloc(Fp, m) } catch return PolyError.OutOfMemory;
    if (m == 0) return out;
    if (coeffs.len == 0) {
        let i: usize = 0;
        while (i < m) {
            out[i] = Fp.zero(fp);
            i += 1;
        }
        return out;
    }

    // Use direct Horner evaluation if ratio is zero or sizes are small
    let n = coeffs.len;
    if (ratio.isZero() || n + m <= 16) {
        let cur = offset;
        let k: usize = 0;
        while (k < m) {
            let acc = Fp.zero(fp);
            let j: usize = n;
            while (j > 0) {
                j -= 1;
                acc = acc.mul(cur).add(coeffs[j]);
            }
            out[k] = acc;
            cur = cur.mul(ratio);
            k += 1;
        }
        return out;
    }

    // Compute square root of ratio if available; otherwise fall back to Horner
    let w_half = ratio.sqrt() catch {
        let cur = offset;
        let k: usize = 0;
        while (k < m) {
            let acc = Fp.zero(fp);
            let j: usize = n;
            while (j > 0) {
                j -= 1;
                acc = acc.mul(cur).add(coeffs[j]);
            }
            out[k] = acc;
            cur = cur.mul(ratio);
            k += 1;
        }
        return out;
    };
    let w_half_inv = w_half.inverse() catch {
        unsafe { alloc.free(out); }
        return PolyError.FieldFailure;
    };

    // Build convolution polynomials A(x) of length n and B(x) of length n + m - 1:
    // A[j] = coeffs[j] * offset^j * w_half^{j^2}
    // B[idx] = w_half_inv^{(idx - (n - 1))^2}
    let conv_len = n + m - 1;
    let a_buf = unsafe { alloc.alloc(Fp, n) } catch {
        unsafe { alloc.free(out); }
        return PolyError.OutOfMemory;
    };
    defer { unsafe { alloc.free(a_buf); } }
    let b_buf = unsafe { alloc.alloc(Fp, conv_len) } catch {
        unsafe { alloc.free(out); }
        return PolyError.OutOfMemory;
    };
    defer { unsafe { alloc.free(b_buf); } }

    let off_pow = Fp.one(fp);
    let j: usize = 0;
    while (j < n) {
        let j2: u64 = @intCast(j * j);
        a_buf[j] = coeffs[j].mul(off_pow).mul(w_half.powU64(j2));
        off_pow = off_pow.mul(offset);
        j += 1;
    }

    let idx: usize = 0;
    while (idx < conv_len) {
        let diff: usize = if (idx >= n - 1) (idx - (n - 1)) else ((n - 1) - idx);
        let d2: u64 = @intCast(diff * diff);
        b_buf[idx] = w_half_inv.powU64(d2);
        idx += 1;
    }

    let pa = DensePolynomial.fromCoefficientsSlice(alloc, fp, a_buf) catch {
        unsafe { alloc.free(out); }
        return PolyError.OutOfMemory;
    };
    defer pa.deinit(alloc);
    let pb = DensePolynomial.fromCoefficientsSlice(alloc, fp, b_buf) catch {
        unsafe { alloc.free(out); }
        return PolyError.OutOfMemory;
    };
    defer pb.deinit(alloc);

    let prod = pa.mul(alloc, pb) catch {
        unsafe { alloc.free(out); }
        return PolyError.OutOfMemory;
    };
    defer prod.deinit(alloc);

    let k: usize = 0;
    while (k < m) {
        let k2: u64 = @intCast(k * k);
        let c_val = prod.coeffAt(k + n - 1);
        out[k] = c_val.mul(w_half.powU64(k2));
        k += 1;
    }
    return out;
}

// ============================================================================
// Polynomial Square-Free Check, Yun's Decomposition & Small-Field Root Finding
// ============================================================================

/// Check whether `f` is square-free (i.e., gcd(f, f') == 1).
pub fn isSquareFree(alloc: std.mem.Allocator, f: DensePolynomial): PolyError!bool {
    if (f.isZero()) return false;
    if (f.degree() <= 1) return true;
    let df = try f.derivative(alloc);
    defer df.deinit(alloc);
    if (df.isZero()) return false;
    let g = try DensePolynomial.gcd(alloc, f, df);
    defer g.deinit(alloc);
    return g.degree() == 0;
}

/// Extract the square-free part of `f`: f / gcd(f, f').
pub fn squareFreePart(alloc: std.mem.Allocator, f: DensePolynomial): PolyError!DensePolynomial {
    if (f.isZero() || f.degree() <= 1) return try f.makeMonic(alloc);
    let df = try f.derivative(alloc);
    defer df.deinit(alloc);
    if (df.isZero()) return try f.makeMonic(alloc);
    let g = try DensePolynomial.gcd(alloc, f, df);
    defer g.deinit(alloc);
    let dr = try f.divRem(alloc, g);
    dr.remainder.deinit(alloc);
    let monic = try dr.quotient.makeMonic(alloc);
    dr.quotient.deinit(alloc);
    return monic;
}

/// Compute the Sylvester resultant Res(a, b) in F_p using Euclidean reduction.
pub fn polyResultant(alloc: std.mem.Allocator, a: DensePolynomial, b: DensePolynomial): PolyError!Fp {
    let fp = a.fp;
    if (a.isZero() || b.isZero()) return Fp.zero(fp);
    let r0 = try a.clone(alloc);
    let r1 = b.clone(alloc) catch {
        r0.deinit(alloc);
        return PolyError.OutOfMemory;
    };
    let res = Fp.one(fp);

    while (!r1.isZero()) {
        let d0 = r0.degree();
        let d1 = r1.degree();
        if (d1 == 0) {
            res = res.mul(r1.leadingCoeff().powU64(@intCast(d0)));
            r0.deinit(alloc);
            r1.deinit(alloc);
            return res;
        }
        let dr = r0.divRem(alloc, r1) catch {
            r0.deinit(alloc);
            r1.deinit(alloc);
            return PolyError.FieldFailure;
        };
        dr.quotient.deinit(alloc);
        if (dr.remainder.isZero()) {
            dr.remainder.deinit(alloc);
            r0.deinit(alloc);
            r1.deinit(alloc);
            return Fp.zero(fp);
        }
        let d_rem = dr.remainder.degree();
        if (((d0 & 1) == 1) && ((d1 & 1) == 1)) {
            res = res.neg();
        }
        res = res.mul(r1.leadingCoeff().powU64(@intCast(d0 - d_rem)));
        r0.deinit(alloc);
        r0 = r1;
        r1 = dr.remainder;
    }
    r0.deinit(alloc);
    r1.deinit(alloc);
    return Fp.zero(fp);
}

/// Compute the discriminant of a univariate polynomial `f` of degree d >= 1:
/// Disc(f) = (-1)^{d(d-1)/2} * Res(f, f') / lc(f).
pub fn polyDiscriminant(alloc: std.mem.Allocator, f: DensePolynomial): PolyError!Fp {
    let fp = f.fp;
    if (f.isZero() || f.degree() == 0) return Fp.zero(fp);
    let d = f.degree();
    let df = try f.derivative(alloc);
    defer df.deinit(alloc);
    let res = try polyResultant(alloc, f, df);
    let lc_inv = f.leadingCoeff().inverse() catch return PolyError.FieldFailure;
    let disc = res.mul(lc_inv);
    if ((((d * (d - 1)) / 2) & 1) == 1) {
        return disc.neg();
    }
    return disc;
}

/// Find all roots of `f` lying inside a given `Radix2EvaluationDomain` in O(N log N) via FFT!
pub fn findRootsInDomain(
    alloc: std.mem.Allocator,
    f: DensePolynomial,
    domain: Radix2EvaluationDomain,
): PolyError![]Fp {
    let evals = try domain.fft(alloc, f.coeffs);
    defer { unsafe { alloc.free(evals); } }

    let count: usize = 0;
    let i: usize = 0;
    while (i < evals.len) {
        if (evals[i].isZero()) count += 1;
        i += 1;
    }
    let roots = unsafe { alloc.alloc(Fp, count) } catch return PolyError.OutOfMemory;
    let pos: usize = 0;
    let cur = domain.offset;
    i = 0;
    while (i < evals.len) {
        if (evals[i].isZero()) {
            roots[pos] = cur;
            pos += 1;
        }
        cur = cur.mul(domain.group_gen);
        i += 1;
    }
    return roots;
}

/// Compute the monic polynomial `x^k mod f(x)` for arbitrary u64 `k`.
pub fn xPowModPoly(alloc: std.mem.Allocator, fp: *const FpConfig, k: u64, mod_poly: DensePolynomial): PolyError!DensePolynomial {
    let x_coeffs = [Fp.zero(fp), Fp.one(fp)];
    let x_poly = try DensePolynomial.fromCoefficientsSlice(alloc, fp, x_coeffs[0..2]);
    defer x_poly.deinit(alloc);
    return try polyPowMod(alloc, x_poly, k, mod_poly);
}

/// Evaluate a polynomial at `n` consecutive integers [0, 1, 2, ..., n-1] in F_p.
pub fn evaluateOnRange(alloc: std.mem.Allocator, f: DensePolynomial, count: usize): PolyError![]Fp {
    let out = unsafe { alloc.alloc(Fp, count) } catch return PolyError.OutOfMemory;
    let i: usize = 0;
    while (i < count) {
        out[i] = f.evaluate(Fp.fromU64(f.fp, @intCast(i)));
        i += 1;
    }
    return out;
}

/// Compute the formal k-th derivative of `f`.
pub fn nthDerivative(alloc: std.mem.Allocator, f: DensePolynomial, k: usize): PolyError!DensePolynomial {
    let cur = try f.clone(alloc);
    let step: usize = 0;
    while (step < k) {
        if (cur.isZero()) return cur;
        let next = cur.derivative(alloc) catch {
            cur.deinit(alloc);
            return PolyError.OutOfMemory;
        };
        cur.deinit(alloc);
        cur = next;
        step += 1;
    }
    return cur;
}

/// Check whether `divisor` evenly divides `dividend` (remainder == 0).
pub fn polyDivides(alloc: std.mem.Allocator, dividend: DensePolynomial, divisor: DensePolynomial): PolyError!bool {
    if (divisor.isZero()) return false;
    let dr = try dividend.divRem(alloc, divisor);
    defer dr.deinit(alloc);
    return dr.remainder.isZero();
}
