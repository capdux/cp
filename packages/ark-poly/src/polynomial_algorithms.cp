// packages/ark-poly/src/polynomial_algorithms.cp
// Advanced univariate polynomial algorithms for ark-poly@0.6.0:
// - `DenseOrSparsePolynomial` unified enum wrapper (`ark-poly/src/polynomial/univariate/mod.rs`)
// - `extendedGcd` (Bezout identity a*s + b*t = gcd), `polyModInverse`, `polyPowMod`
// - `BarycentricWeights` & O(n) `barycentricEval`
// - `taylorShift` f(x + c), `reciprocal` x^d f(1/x), `splitEvenOdd`, `foldEvenOdd` (FRI folding)
// - `SubproductTree` & fast multi-point evaluation, `vanishingOnPoints`, `resultant`

import { FpConfig, Fp, batchInversion } from "ark-ec";
import { PolyError } from "./domain_radix2.cp";
import { DensePolynomial, DivRemResult, ExtendedGcdResult } from "./univariate_dense.cp";
import { SparsePolynomial } from "./univariate_sparse.cp";

// ============================================================================
// DenseOrSparsePolynomial (`src/polynomial/univariate/mod.rs`)
// ============================================================================

pub enum PolyReprKind {
    Dense,
    Sparse,
}

pub struct DenseOrSparsePolynomial {
    kind: PolyReprKind;
    dense: DensePolynomial;
    sparse: SparsePolynomial;

    pub static fn fromDense(alloc: std.mem.Allocator, d: DensePolynomial): PolyError!DenseOrSparsePolynomial {
        let sp = try SparsePolynomial.zero(alloc, d.fp);
        return DenseOrSparsePolynomial {
            kind: PolyReprKind.Dense,
            dense: d,
            sparse: sp,
        };
    }

    pub static fn fromSparse(alloc: std.mem.Allocator, s: SparsePolynomial): PolyError!DenseOrSparsePolynomial {
        let dn = try DensePolynomial.zero(alloc, s.fp);
        return DenseOrSparsePolynomial {
            kind: PolyReprKind.Sparse,
            dense: dn,
            sparse: s,
        };
    }

    pub fn deinit(alloc: std.mem.Allocator) {
        _.dense.deinit(alloc);
        _.sparse.deinit(alloc);
    }

    pub fn isZero(): bool {
        switch (_.kind) {
            PolyReprKind.Dense => return _.dense.isZero(),
            PolyReprKind.Sparse => return _.sparse.isZero(),
        }
    }

    pub fn degree(): usize {
        switch (_.kind) {
            PolyReprKind.Dense => return _.dense.degree(),
            PolyReprKind.Sparse => return _.sparse.degree(),
        }
    }

    pub fn evaluate(point: Fp): Fp {
        switch (_.kind) {
            PolyReprKind.Dense => return _.dense.evaluate(point),
            PolyReprKind.Sparse => return _.sparse.evaluate(point),
        }
    }

    pub fn toDense(alloc: std.mem.Allocator): PolyError!DensePolynomial {
        switch (_.kind) {
            PolyReprKind.Dense => return try _.dense.clone(alloc),
            PolyReprKind.Sparse => return try _.sparse.toDense(alloc),
        }
    }

    pub fn divideWithQAndR(alloc: std.mem.Allocator, divisor: DenseOrSparsePolynomial): PolyError!DivRemResult {
        let a = try _.toDense(alloc);
        defer a.deinit(alloc);
        let b = try divisor.toDense(alloc);
        defer b.deinit(alloc);
        return try a.divRem(alloc, b);
    }
}

// ============================================================================
// Extended Euclidean GCD, Modular Inverse, and Modular Exponentiation
// ============================================================================

/// Compute monic `gcd(a, b)` together with Bezout coefficients `(s, t)` satisfying `a*s + b*t = gcd`.
pub fn extendedGcd(alloc: std.mem.Allocator, a: DensePolynomial, b: DensePolynomial): PolyError!ExtendedGcdResult {
    let fp = a.fp;
    let old_r = try a.clone(alloc);
    let r = b.clone(alloc) catch {
        old_r.deinit(alloc);
        return PolyError.OutOfMemory;
    };
    let old_s = DensePolynomial.constant(alloc, Fp.one(fp)) catch {
        old_r.deinit(alloc);
        r.deinit(alloc);
        return PolyError.OutOfMemory;
    };
    let s = DensePolynomial.zero(alloc, fp) catch {
        old_r.deinit(alloc);
        r.deinit(alloc);
        old_s.deinit(alloc);
        return PolyError.OutOfMemory;
    };
    let old_t = DensePolynomial.zero(alloc, fp) catch {
        old_r.deinit(alloc);
        r.deinit(alloc);
        old_s.deinit(alloc);
        s.deinit(alloc);
        return PolyError.OutOfMemory;
    };
    let t = DensePolynomial.constant(alloc, Fp.one(fp)) catch {
        old_r.deinit(alloc);
        r.deinit(alloc);
        old_s.deinit(alloc);
        s.deinit(alloc);
        old_t.deinit(alloc);
        return PolyError.OutOfMemory;
    };

    while (!r.isZero()) {
        let dr = old_r.divRem(alloc, r) catch {
            old_r.deinit(alloc);
            r.deinit(alloc);
            old_s.deinit(alloc);
            s.deinit(alloc);
            old_t.deinit(alloc);
            t.deinit(alloc);
            return PolyError.FieldFailure;
        };
        let q = dr.quotient;
        let rem = dr.remainder;

        let qs = q.mul(alloc, s) catch {
            q.deinit(alloc);
            rem.deinit(alloc);
            old_r.deinit(alloc);
            r.deinit(alloc);
            old_s.deinit(alloc);
            s.deinit(alloc);
            old_t.deinit(alloc);
            t.deinit(alloc);
            return PolyError.OutOfMemory;
        };
        let next_s = old_s.sub(alloc, qs) catch {
            qs.deinit(alloc);
            q.deinit(alloc);
            rem.deinit(alloc);
            old_r.deinit(alloc);
            r.deinit(alloc);
            old_s.deinit(alloc);
            s.deinit(alloc);
            old_t.deinit(alloc);
            t.deinit(alloc);
            return PolyError.OutOfMemory;
        };
        qs.deinit(alloc);

        let qt = q.mul(alloc, t) catch {
            next_s.deinit(alloc);
            q.deinit(alloc);
            rem.deinit(alloc);
            old_r.deinit(alloc);
            r.deinit(alloc);
            old_s.deinit(alloc);
            s.deinit(alloc);
            old_t.deinit(alloc);
            t.deinit(alloc);
            return PolyError.OutOfMemory;
        };
        let next_t = old_t.sub(alloc, qt) catch {
            qt.deinit(alloc);
            next_s.deinit(alloc);
            q.deinit(alloc);
            rem.deinit(alloc);
            old_r.deinit(alloc);
            r.deinit(alloc);
            old_s.deinit(alloc);
            s.deinit(alloc);
            old_t.deinit(alloc);
            t.deinit(alloc);
            return PolyError.OutOfMemory;
        };
        qt.deinit(alloc);
        q.deinit(alloc);

        old_r.deinit(alloc);
        old_r = r;
        r = rem;

        old_s.deinit(alloc);
        old_s = s;
        s = next_s;

        old_t.deinit(alloc);
        old_t = t;
        t = next_t;
    }

    r.deinit(alloc);
    s.deinit(alloc);
    t.deinit(alloc);

    if (old_r.isZero()) {
        return ExtendedGcdResult { gcd: old_r, s: old_s, t: old_t };
    }
    let inv_lead = old_r.leadingCoeff().inverse() catch {
        old_r.deinit(alloc);
        old_s.deinit(alloc);
        old_t.deinit(alloc);
        return PolyError.FieldFailure;
    };
    let g_monic = old_r.scale(alloc, inv_lead) catch {
        old_r.deinit(alloc);
        old_s.deinit(alloc);
        old_t.deinit(alloc);
        return PolyError.OutOfMemory;
    };
    let s_scaled = old_s.scale(alloc, inv_lead) catch {
        g_monic.deinit(alloc);
        old_r.deinit(alloc);
        old_s.deinit(alloc);
        old_t.deinit(alloc);
        return PolyError.OutOfMemory;
    };
    let t_scaled = old_t.scale(alloc, inv_lead) catch {
        g_monic.deinit(alloc);
        s_scaled.deinit(alloc);
        old_r.deinit(alloc);
        old_s.deinit(alloc);
        old_t.deinit(alloc);
        return PolyError.OutOfMemory;
    };
    old_r.deinit(alloc);
    old_s.deinit(alloc);
    old_t.deinit(alloc);
    return ExtendedGcdResult { gcd: g_monic, s: s_scaled, t: t_scaled };
}

/// Compute modular inverse of polynomial `a` modulo `mod_poly` (returns DivisionByZero if not coprime).
pub fn polyModInverse(alloc: std.mem.Allocator, a: DensePolynomial, mod_poly: DensePolynomial): PolyError!DensePolynomial {
    let eg = try extendedGcd(alloc, a, mod_poly);
    defer eg.deinit(alloc);
    if (eg.gcd.degree() != 0 || !eg.gcd.leadingCoeff().isOne()) {
        return PolyError.DivisionByZero;
    }
    let dr = try eg.s.divRem(alloc, mod_poly);
    dr.quotient.deinit(alloc);
    return dr.remainder;
}

/// Compute `base^exp mod mod_poly` via square-and-multiply.
pub fn polyPowMod(
    alloc: std.mem.Allocator,
    base: DensePolynomial,
    exp: u64,
    mod_poly: DensePolynomial,
): PolyError!DensePolynomial {
    if (mod_poly.isZero()) return PolyError.DivisionByZero;
    let res = try DensePolynomial.constant(alloc, Fp.one(base.fp));
    let cur_dr = base.divRem(alloc, mod_poly) catch {
        res.deinit(alloc);
        return PolyError.FieldFailure;
    };
    cur_dr.quotient.deinit(alloc);
    let cur = cur_dr.remainder;

    let e = exp;
    while (e > 0) {
        if ((e & 1) == 1) {
            let prod = res.mul(alloc, cur) catch {
                res.deinit(alloc);
                cur.deinit(alloc);
                return PolyError.OutOfMemory;
            };
            res.deinit(alloc);
            let dr = prod.divRem(alloc, mod_poly) catch {
                prod.deinit(alloc);
                cur.deinit(alloc);
                return PolyError.FieldFailure;
            };
            prod.deinit(alloc);
            dr.quotient.deinit(alloc);
            res = dr.remainder;
        }
        e >>= 1;
        if (e > 0) {
            let sq = cur.mul(alloc, cur) catch {
                res.deinit(alloc);
                cur.deinit(alloc);
                return PolyError.OutOfMemory;
            };
            cur.deinit(alloc);
            let dr = sq.divRem(alloc, mod_poly) catch {
                sq.deinit(alloc);
                res.deinit(alloc);
                return PolyError.FieldFailure;
            };
            sq.deinit(alloc);
            dr.quotient.deinit(alloc);
            cur = dr.remainder;
        }
    }
    cur.deinit(alloc);
    return res;
}

// ============================================================================
// Barycentric Lagrange Interpolation & Evaluation
// ============================================================================

pub struct BarycentricWeights {
    fp: *const FpConfig;
    xs: []Fp;
    weights: []Fp;

    pub static fn init(alloc: std.mem.Allocator, fp: *const FpConfig, xs: []const Fp): PolyError!BarycentricWeights {
        let n = xs.len;
        let x_copy = unsafe { alloc.alloc(Fp, n) } catch return PolyError.OutOfMemory;
        let denoms = unsafe { alloc.alloc(Fp, n) } catch {
            unsafe { alloc.free(x_copy); }
            return PolyError.OutOfMemory;
        };
        let i: usize = 0;
        while (i < n) {
            x_copy[i] = xs[i];
            let prod = Fp.one(fp);
            let j: usize = 0;
            while (j < n) {
                if (j != i) {
                    prod = prod.mul(xs[i].sub(xs[j]));
                }
                j += 1;
            }
            denoms[i] = prod;
            i += 1;
        }
        batchInversion(alloc, denoms) catch {
            unsafe { alloc.free(x_copy); }
            unsafe { alloc.free(denoms); }
            return PolyError.FieldFailure;
        };
        return BarycentricWeights { fp: fp, xs: x_copy, weights: denoms };
    }

    pub fn deinit(alloc: std.mem.Allocator) {
        unsafe { alloc.free(_.xs); }
        unsafe { alloc.free(_.weights); }
    }

    /// Evaluate the unique interpolating polynomial through `(xs[i], ys[i])` at `tau` in O(n).
    pub fn evaluate(alloc: std.mem.Allocator, ys: []const Fp, tau: Fp): PolyError!Fp {
        if (ys.len != _.xs.len) return PolyError.InvalidPointLength;
        let n = _.xs.len;
        if (n == 0) return Fp.zero(_.fp);
        let i: usize = 0;
        while (i < n) {
            if (tau.eq(_.xs[i])) return ys[i];
            i += 1;
        }
        let diffs = unsafe { alloc.alloc(Fp, n) } catch return PolyError.OutOfMemory;
        defer { unsafe { alloc.free(diffs); } }
        i = 0;
        while (i < n) {
            diffs[i] = tau.sub(_.xs[i]);
            i += 1;
        }
        batchInversion(alloc, diffs) catch return PolyError.FieldFailure;
        let num = Fp.zero(_.fp);
        let den = Fp.zero(_.fp);
        i = 0;
        while (i < n) {
            let term = _.weights[i].mul(diffs[i]);
            num = num.add(term.mul(ys[i]));
            den = den.add(term);
            i += 1;
        }
        let den_inv = den.inverse() catch return PolyError.FieldFailure;
        return num.mul(den_inv);
    }
}

// ============================================================================
// FRI / STARK Polynomial Utilities: Split Even/Odd, Fold, Taylor Shift, Reciprocal
// ============================================================================

pub struct EvenOddSplit {
    even: DensePolynomial;
    odd: DensePolynomial;

    pub fn deinit(alloc: std.mem.Allocator) {
        _.even.deinit(alloc);
        _.odd.deinit(alloc);
    }
}

/// Split f(x) = f_even(x^2) + x * f_odd(x^2).
pub fn splitEvenOdd(alloc: std.mem.Allocator, f: DensePolynomial): PolyError!EvenOddSplit {
    let even_len = (f.coeffs.len + 1) / 2;
    let odd_len = f.coeffs.len / 2;
    let ev = unsafe { alloc.alloc(Fp, even_len) } catch return PolyError.OutOfMemory;
    defer { unsafe { alloc.free(ev); } }
    let od = unsafe { alloc.alloc(Fp, odd_len) } catch return PolyError.OutOfMemory;
    defer { unsafe { alloc.free(od); } }

    let i: usize = 0;
    while (i < even_len) {
        ev[i] = f.coeffs[2 * i];
        i += 1;
    }
    i = 0;
    while (i < odd_len) {
        od[i] = f.coeffs[2 * i + 1];
        i += 1;
    }
    let e_poly = try DensePolynomial.fromCoefficientsSlice(alloc, f.fp, ev);
    let o_poly = DensePolynomial.fromCoefficientsSlice(alloc, f.fp, od) catch {
        e_poly.deinit(alloc);
        return PolyError.OutOfMemory;
    };
    return EvenOddSplit { even: e_poly, odd: o_poly };
}

/// FRI single-round folding: f_folded(y) = f_even(y) + alpha * f_odd(y).
pub fn foldEvenOdd(alloc: std.mem.Allocator, f: DensePolynomial, alpha: Fp): PolyError!DensePolynomial {
    let sp = try splitEvenOdd(alloc, f);
    defer sp.deinit(alloc);
    let scaled_odd = try sp.odd.scale(alloc, alpha);
    defer scaled_odd.deinit(alloc);
    return try sp.even.add(alloc, scaled_odd);
}

/// Taylor shift: compute g(x) = f(x + c).
pub fn taylorShift(alloc: std.mem.Allocator, f: DensePolynomial, c: Fp): PolyError!DensePolynomial {
    let lin_coeffs = [c, Fp.one(f.fp)];
    let g = try DensePolynomial.fromCoefficientsSlice(alloc, f.fp, lin_coeffs[0..2]);
    defer g.deinit(alloc);
    return try f.compose(alloc, g);
}

/// Reciprocal polynomial: rev_d(f)(x) = x^d * f(1/x).
pub fn reciprocalPoly(alloc: std.mem.Allocator, f: DensePolynomial): PolyError!DensePolynomial {
    if (f.isZero()) return try DensePolynomial.zero(alloc, f.fp);
    let n = f.coeffs.len;
    let rev = unsafe { alloc.alloc(Fp, n) } catch return PolyError.OutOfMemory;
    defer { unsafe { alloc.free(rev); } }
    let i: usize = 0;
    while (i < n) {
        rev[i] = f.coeffs[n - 1 - i];
        i += 1;
    }
    return try DensePolynomial.fromCoefficientsSlice(alloc, f.fp, rev);
}

/// Compute KZG quotient witness polynomial q(x) = (f(x) - f(z)) / (x - z) in O(d) synthetic division.
pub fn kzgQuotientPoly(alloc: std.mem.Allocator, f: DensePolynomial, z: Fp): PolyError!DensePolynomial {
    if (f.coeffs.len <= 1) return try DensePolynomial.zero(alloc, f.fp);
    let n = f.coeffs.len;
    let q = unsafe { alloc.alloc(Fp, n - 1) } catch return PolyError.OutOfMemory;
    defer { unsafe { alloc.free(q); } }
    // Ruffini synthetic division from highest degree down
    q[n - 2] = f.coeffs[n - 1];
    let i: usize = n - 2;
    while (i > 0) {
        i -= 1;
        q[i] = f.coeffs[i + 1].add(q[i + 1].mul(z));
    }
    return try DensePolynomial.fromCoefficientsSlice(alloc, f.fp, q);
}

/// Evaluate f(x) at multiple points using a recursive divide-and-conquer subproduct tree.
pub fn multiPointEvalSubproduct(
    alloc: std.mem.Allocator,
    f: DensePolynomial,
    points: []const Fp,
): PolyError![]Fp {
    let out = unsafe { alloc.alloc(Fp, points.len) } catch return PolyError.OutOfMemory;
    if (points.len == 0) return out;
    if (points.len <= 8) {
        let i: usize = 0;
        while (i < points.len) {
            out[i] = f.evaluate(points[i]);
            i += 1;
        }
        return out;
    }
    let mid = points.len / 2;
    let left_van = DensePolynomial.fromRoots(alloc, f.fp, points[0..mid]) catch {
        unsafe { alloc.free(out); }
        return PolyError.OutOfMemory;
    };
    defer left_van.deinit(alloc);
    let right_van = DensePolynomial.fromRoots(alloc, f.fp, points[mid..points.len]) catch {
        unsafe { alloc.free(out); }
        return PolyError.OutOfMemory;
    };
    defer right_van.deinit(alloc);

    let dr_left = f.divRem(alloc, left_van) catch {
        unsafe { alloc.free(out); }
        return PolyError.FieldFailure;
    };
    dr_left.quotient.deinit(alloc);
    defer dr_left.remainder.deinit(alloc);

    let dr_right = f.divRem(alloc, right_van) catch {
        unsafe { alloc.free(out); }
        return PolyError.FieldFailure;
    };
    dr_right.quotient.deinit(alloc);
    defer dr_right.remainder.deinit(alloc);

    let left_vals = multiPointEvalSubproduct(alloc, dr_left.remainder, points[0..mid]) catch {
        unsafe { alloc.free(out); }
        return PolyError.OutOfMemory;
    };
    defer { unsafe { alloc.free(left_vals); } }
    let right_vals = multiPointEvalSubproduct(alloc, dr_right.remainder, points[mid..points.len]) catch {
        unsafe { alloc.free(out); }
        return PolyError.OutOfMemory;
    };
    defer { unsafe { alloc.free(right_vals); } }

    let i: usize = 0;
    while (i < mid) {
        out[i] = left_vals[i];
        i += 1;
    }
    i = 0;
    while (i < right_vals.len) {
        out[mid + i] = right_vals[i];
        i += 1;
    }
    return out;
}
