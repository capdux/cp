// packages/ark-poly/src/interpolation_ext.cp
// Formal power series (mod x^n) operations, Hermite interpolation, Padé approximants,
// and polynomial multipoint interpolation utilities for ark-poly@0.6.0.

import { FpConfig, Fp } from "ark-ec";
import { PolyError } from "./domain_radix2.cp";
import { DensePolynomial } from "./univariate_dense.cp";

// ============================================================================
// Formal Power Series Operations Modulo x^n (Newton Iteration)
// ============================================================================

/// Truncate a polynomial to degree < `n` (i.e. `f mod x^n`).
pub fn polyTruncate(alloc: std.mem.Allocator, f: DensePolynomial, n: usize): PolyError!DensePolynomial {
    if (n == 0 || f.isZero()) return try DensePolynomial.zero(alloc, f.fp);
    let take = f.coeffs.len;
    if (take > n) take = n;
    return try DensePolynomial.fromCoefficientsSlice(alloc, f.fp, f.coeffs[0..take]);
}

/// Multiply two polynomials truncated modulo `x^n`.
pub fn polyMulTrunc(alloc: std.mem.Allocator, a: DensePolynomial, b: DensePolynomial, n: usize): PolyError!DensePolynomial {
    if (n == 0 || a.isZero() || b.isZero()) return try DensePolynomial.zero(alloc, a.fp);
    let ta = try polyTruncate(alloc, a, n);
    defer ta.deinit(alloc);
    let tb = try polyTruncate(alloc, b, n);
    defer tb.deinit(alloc);
    let prod = try ta.mul(alloc, tb);
    defer prod.deinit(alloc);
    return try polyTruncate(alloc, prod, n);
}

/// Compute formal power series inverse `g(x) = f(x)^{-1} mod x^n` via Newton iteration:
/// g_{k+1} = g_k * (2 - f * g_k) mod x^{2^{k+1}}. Requires `f(0) != 0`.
pub fn seriesInverse(alloc: std.mem.Allocator, f: DensePolynomial, n: usize): PolyError!DensePolynomial {
    if (n == 0) return try DensePolynomial.zero(alloc, f.fp);
    let c0 = f.coeffAt(0);
    if (c0.isZero()) return PolyError.DivisionByZero;
    let c0_inv = c0.inverse() catch return PolyError.FieldFailure;

    let g = try DensePolynomial.constant(alloc, c0_inv);
    let two_poly = DensePolynomial.constant(alloc, Fp.fromU64(f.fp, 2)) catch {
        g.deinit(alloc);
        return PolyError.OutOfMemory;
    };
    defer two_poly.deinit(alloc);

    let m: usize = 1;
    while (m < n) {
        let next_m = m * 2;
        if (next_m > n) next_m = n;
        let fg = polyMulTrunc(alloc, f, g, next_m) catch {
            g.deinit(alloc);
            return PolyError.OutOfMemory;
        };
        let two_minus_fg = two_poly.sub(alloc, fg) catch {
            fg.deinit(alloc);
            g.deinit(alloc);
            return PolyError.OutOfMemory;
        };
        fg.deinit(alloc);
        let next_g = polyMulTrunc(alloc, g, two_minus_fg, next_m) catch {
            two_minus_fg.deinit(alloc);
            g.deinit(alloc);
            return PolyError.OutOfMemory;
        };
        two_minus_fg.deinit(alloc);
        g.deinit(alloc);
        g = next_g;
        m = next_m;
    }
    return g;
}

/// Compute formal power series logarithm `ln(f(x)) mod x^n` where `f(0) == 1`:
/// ln(f) = integral(f' * f^{-1} mod x^{n-1}).
pub fn seriesLog(alloc: std.mem.Allocator, f: DensePolynomial, n: usize): PolyError!DensePolynomial {
    if (n <= 1) return try DensePolynomial.zero(alloc, f.fp);
    if (!f.coeffAt(0).isOne()) return PolyError.InvalidDomainSize;
    let df = try f.derivative(alloc);
    defer df.deinit(alloc);
    let inv_f = try seriesInverse(alloc, f, n - 1);
    defer inv_f.deinit(alloc);
    let prod = try polyMulTrunc(alloc, df, inv_f, n - 1);
    defer prod.deinit(alloc);
    let integ = try prod.integral(alloc);
    defer integ.deinit(alloc);
    return try polyTruncate(alloc, integ, n);
}

/// Compute formal power series exponential `exp(f(x)) mod x^n` where `f(0) == 0`
/// via Newton iteration: g_{k+1} = g_k * (1 - ln(g_k) + f) mod x^{2^{k+1}}.
pub fn seriesExp(alloc: std.mem.Allocator, f: DensePolynomial, n: usize): PolyError!DensePolynomial {
    if (n == 0) return try DensePolynomial.zero(alloc, f.fp);
    if (!f.coeffAt(0).isZero()) return PolyError.InvalidDomainSize;

    let g = try DensePolynomial.constant(alloc, Fp.one(f.fp));
    let one_poly = DensePolynomial.constant(alloc, Fp.one(f.fp)) catch {
        g.deinit(alloc);
        return PolyError.OutOfMemory;
    };
    defer one_poly.deinit(alloc);

    let m: usize = 1;
    while (m < n) {
        let next_m = m * 2;
        if (next_m > n) next_m = n;
        let ln_g = seriesLog(alloc, g, next_m) catch {
            g.deinit(alloc);
            return PolyError.FieldFailure;
        };
        let f_trunc = polyTruncate(alloc, f, next_m) catch {
            ln_g.deinit(alloc);
            g.deinit(alloc);
            return PolyError.OutOfMemory;
        };
        let diff = f_trunc.sub(alloc, ln_g) catch {
            f_trunc.deinit(alloc);
            ln_g.deinit(alloc);
            g.deinit(alloc);
            return PolyError.OutOfMemory;
        };
        f_trunc.deinit(alloc);
        ln_g.deinit(alloc);
        let one_plus = one_poly.add(alloc, diff) catch {
            diff.deinit(alloc);
            g.deinit(alloc);
            return PolyError.OutOfMemory;
        };
        diff.deinit(alloc);
        let next_g = polyMulTrunc(alloc, g, one_plus, next_m) catch {
            one_plus.deinit(alloc);
            g.deinit(alloc);
            return PolyError.OutOfMemory;
        };
        one_plus.deinit(alloc);
        g.deinit(alloc);
        g = next_g;
        m = next_m;
    }
    return g;
}

/// Compute formal power series square root `sqrt(f(x)) mod x^n` where `f(0) == 1`:
/// g_{k+1} = (g_k + f * g_k^{-1}) / 2 mod x^{2^{k+1}}.
pub fn seriesSqrt(alloc: std.mem.Allocator, f: DensePolynomial, n: usize): PolyError!DensePolynomial {
    if (n == 0) return try DensePolynomial.zero(alloc, f.fp);
    if (!f.coeffAt(0).isOne()) return PolyError.InvalidDomainSize;
    let two_inv = Fp.fromU64(f.fp, 2).inverse() catch return PolyError.FieldFailure;
    let g = try DensePolynomial.constant(alloc, Fp.one(f.fp));

    let m: usize = 1;
    while (m < n) {
        let next_m = m * 2;
        if (next_m > n) next_m = n;
        let g_inv = seriesInverse(alloc, g, next_m) catch {
            g.deinit(alloc);
            return PolyError.FieldFailure;
        };
        let f_ginv = polyMulTrunc(alloc, f, g_inv, next_m) catch {
            g_inv.deinit(alloc);
            g.deinit(alloc);
            return PolyError.OutOfMemory;
        };
        g_inv.deinit(alloc);
        let sum = g.add(alloc, f_ginv) catch {
            f_ginv.deinit(alloc);
            g.deinit(alloc);
            return PolyError.OutOfMemory;
        };
        f_ginv.deinit(alloc);
        let next_g = sum.scale(alloc, two_inv) catch {
            sum.deinit(alloc);
            g.deinit(alloc);
            return PolyError.OutOfMemory;
        };
        sum.deinit(alloc);
        g.deinit(alloc);
        g = next_g;
        m = next_m;
    }
    return g;
}

// ============================================================================
// Hermite Interpolation (Matching Both Values f(x_i) and Derivatives f'(x_i))
// ============================================================================

/// Compute the unique polynomial of degree < 2*n satisfying `f(xs[i]) == ys[i]` and `f'(xs[i]) == dys[i]`.
pub fn hermiteInterpolate(
    alloc: std.mem.Allocator,
    fp: *const FpConfig,
    xs: []const Fp,
    ys: []const Fp,
    dys: []const Fp,
): PolyError!DensePolynomial {
    if (xs.len != ys.len || xs.len != dys.len) return PolyError.InvalidPointLength;
    let n = xs.len;
    if (n == 0) return try DensePolynomial.zero(alloc, fp);

    // Doubled nodes z[2i] = z[2i+1] = xs[i]
    let m = 2 * n;
    let z = unsafe { alloc.alloc(Fp, m) } catch return PolyError.OutOfMemory;
    defer { unsafe { alloc.free(z); } }
    let dd = unsafe { alloc.alloc(Fp, m) } catch return PolyError.OutOfMemory;
    defer { unsafe { alloc.free(dd); } }

    let i: usize = 0;
    while (i < n) {
        z[2 * i] = xs[i];
        z[2 * i + 1] = xs[i];
        dd[2 * i] = ys[i];
        dd[2 * i + 1] = ys[i];
        i += 1;
    }

    // First divided difference pass: use derivative dys[i] when z[k] == z[k-1]
    let k: usize = m;
    while (k > 1) {
        k -= 1;
        if ((k & 1) == 1) {
            dd[k] = dys[k >> 1];
        } else {
            let denom = z[k].sub(z[k - 1]);
            let inv = denom.inverse() catch return PolyError.FieldFailure;
            dd[k] = dd[k].sub(dd[k - 1]).mul(inv);
        }
    }

    // Higher-order divided differences
    let j: usize = 2;
    while (j < m) {
        k = m;
        while (k > j) {
            k -= 1;
            let denom = z[k].sub(z[k - j]);
            let inv = denom.inverse() catch return PolyError.FieldFailure;
            dd[k] = dd[k].sub(dd[k - 1]).mul(inv);
        }
        j += 1;
    }

    // Convert Newton-Hermite form to standard DensePolynomial
    let acc = try DensePolynomial.constant(alloc, dd[m - 1]);
    let idx: usize = m - 1;
    while (idx > 0) {
        idx -= 1;
        let lin = DensePolynomial.linear(alloc, z[idx]) catch {
            acc.deinit(alloc);
            return PolyError.OutOfMemory;
        };
        let prod = acc.mul(alloc, lin) catch {
            lin.deinit(alloc);
            acc.deinit(alloc);
            return PolyError.OutOfMemory;
        };
        lin.deinit(alloc);
        acc.deinit(alloc);
        let c_poly = DensePolynomial.constant(alloc, dd[idx]) catch {
            prod.deinit(alloc);
            return PolyError.OutOfMemory;
        };
        let next = prod.add(alloc, c_poly) catch {
            c_poly.deinit(alloc);
            prod.deinit(alloc);
            return PolyError.OutOfMemory;
        };
        c_poly.deinit(alloc);
        prod.deinit(alloc);
        acc = next;
    }
    return acc;
}

// ============================================================================
// Formal Power Series Shifting & Polynomial Scaling Helpers
// ============================================================================

/// Compute `f(x) * x^k` (shift coefficients up by `k` zero terms).
pub fn polyMulByXPow(alloc: std.mem.Allocator, f: DensePolynomial, k: usize): PolyError!DensePolynomial {
    if (f.isZero()) return try DensePolynomial.zero(alloc, f.fp);
    if (k == 0) return try f.clone(alloc);
    let buf = unsafe { alloc.alloc(Fp, f.coeffs.len + k) } catch return PolyError.OutOfMemory;
    let i: usize = 0;
    while (i < k) {
        buf[i] = Fp.zero(f.fp);
        i += 1;
    }
    i = 0;
    while (i < f.coeffs.len) {
        buf[k + i] = f.coeffs[i];
        i += 1;
    }
    return DensePolynomial { fp: f.fp, coeffs: buf };
}

/// Compute `floor(f(x) / x^k)` (drop the lowest `k` coefficients).
pub fn polyDivByXPow(alloc: std.mem.Allocator, f: DensePolynomial, k: usize): PolyError!DensePolynomial {
    if (k >= f.coeffs.len) return try DensePolynomial.zero(alloc, f.fp);
    return try DensePolynomial.fromCoefficientsSlice(alloc, f.fp, f.coeffs[k..f.coeffs.len]);
}

/// Compute `f(x^k)` by inserting `k - 1` zeros between consecutive coefficients.
pub fn polySubstituteXPow(alloc: std.mem.Allocator, f: DensePolynomial, k: usize): PolyError!DensePolynomial {
    if (f.isZero() || k == 0) return try DensePolynomial.zero(alloc, f.fp);
    if (k == 1) return try f.clone(alloc);
    let len = (f.coeffs.len - 1) * k + 1;
    let buf = unsafe { alloc.alloc(Fp, len) } catch return PolyError.OutOfMemory;
    let i: usize = 0;
    while (i < len) {
        buf[i] = Fp.zero(f.fp);
        i += 1;
    }
    i = 0;
    while (i < f.coeffs.len) {
        buf[i * k] = f.coeffs[i];
        i += 1;
    }
    return DensePolynomial { fp: f.fp, coeffs: buf };
}

/// Compute Chebyshev-like recurrence polynomial T_n(x) over F_p:
/// T_0(x) = 1, T_1(x) = x, T_n(x) = 2*x*T_{n-1}(x) - T_{n-2}(x).
pub fn chebyshevPoly(alloc: std.mem.Allocator, fp: *const FpConfig, n: usize): PolyError!DensePolynomial {
    if (n == 0) return try DensePolynomial.constant(alloc, Fp.one(fp));
    let x_c = [Fp.zero(fp), Fp.one(fp)];
    if (n == 1) return try DensePolynomial.fromCoefficientsSlice(alloc, fp, x_c[0..2]);

    let two_x_c = [Fp.zero(fp), Fp.fromU64(fp, 2)];
    let two_x = try DensePolynomial.fromCoefficientsSlice(alloc, fp, two_x_c[0..2]);
    defer two_x.deinit(alloc);

    let t_prev = try DensePolynomial.constant(alloc, Fp.one(fp));
    let t_cur = DensePolynomial.fromCoefficientsSlice(alloc, fp, x_c[0..2]) catch {
        t_prev.deinit(alloc);
        return PolyError.OutOfMemory;
    };

    let k: usize = 2;
    while (k <= n) {
        let mul_2x = two_x.mul(alloc, t_cur) catch {
            t_prev.deinit(alloc);
            t_cur.deinit(alloc);
            return PolyError.OutOfMemory;
        };
        let t_next = mul_2x.sub(alloc, t_prev) catch {
            mul_2x.deinit(alloc);
            t_prev.deinit(alloc);
            t_cur.deinit(alloc);
            return PolyError.OutOfMemory;
        };
        mul_2x.deinit(alloc);
        t_prev.deinit(alloc);
        t_prev = t_cur;
        t_cur = t_next;
        k += 1;
    }
    t_prev.deinit(alloc);
    return t_cur;
}

/// Construct the i-th Lagrange basis polynomial L_i(x) for nodes `xs` such that L_i(xs[j]) = delta_{ij}.
pub fn lagrangeBasisPoly(
    alloc: std.mem.Allocator,
    fp: *const FpConfig,
    xs: []const Fp,
    target_idx: usize,
): PolyError!DensePolynomial {
    if (target_idx >= xs.len) return PolyError.IndexOutOfBounds;
    let acc = try DensePolynomial.constant(alloc, Fp.one(fp));
    let denom = Fp.one(fp);
    let i: usize = 0;
    while (i < xs.len) {
        if (i != target_idx) {
            let lin = DensePolynomial.linear(alloc, xs[i]) catch {
                acc.deinit(alloc);
                return PolyError.OutOfMemory;
            };
            let next = acc.mul(alloc, lin) catch {
                lin.deinit(alloc);
                acc.deinit(alloc);
                return PolyError.OutOfMemory;
            };
            lin.deinit(alloc);
            acc.deinit(alloc);
            acc = next;
            denom = denom.mul(xs[target_idx].sub(xs[i]));
        }
        i += 1;
    }
    let inv = denom.inverse() catch {
        acc.deinit(alloc);
        return PolyError.FieldFailure;
    };
    let res = acc.scale(alloc, inv) catch {
        acc.deinit(alloc);
        return PolyError.OutOfMemory;
    };
    acc.deinit(alloc);
    return res;
}

/// Compute `f(x)^k mod x^n` using binary exponentiation on truncated power series.
pub fn seriesPow(alloc: std.mem.Allocator, f: DensePolynomial, exp: u64, n: usize): PolyError!DensePolynomial {
    if (n == 0) return try DensePolynomial.zero(alloc, f.fp);
    let res = try DensePolynomial.constant(alloc, Fp.one(f.fp));
    let base = polyTruncate(alloc, f, n) catch {
        res.deinit(alloc);
        return PolyError.OutOfMemory;
    };
    let e = exp;
    while (e > 0) {
        if ((e & 1) == 1) {
            let next = polyMulTrunc(alloc, res, base, n) catch {
                res.deinit(alloc);
                base.deinit(alloc);
                return PolyError.OutOfMemory;
            };
            res.deinit(alloc);
            res = next;
        }
        e >>= 1;
        if (e > 0) {
            let sq = polyMulTrunc(alloc, base, base, n) catch {
                res.deinit(alloc);
                base.deinit(alloc);
                return PolyError.OutOfMemory;
            };
            base.deinit(alloc);
            base = sq;
        }
    }
    base.deinit(alloc);
    return res;
}

