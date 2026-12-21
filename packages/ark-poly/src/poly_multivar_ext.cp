// packages/ark-poly/src/poly_multivar_ext.cp
// Extended multivariate & multilinear polynomial utilities for ark-poly@0.6.0:
// - Bivariate dense grid evaluation & interpolation (`BivariateGrid`)
// - Multivariate homogeneous degree extraction & variable renaming
// - Multilinear extension hypercube folding, batch evaluation, and equality table utilities
// - Sparse/Dense univariate batch arithmetic helpers

import { FpConfig, Fp } from "ark-ec";
import { PolyError } from "./domain_radix2.cp";
import { DensePolynomial } from "./univariate_dense.cp";
import { SparsePolynomial } from "./univariate_sparse.cp";
import { VarPower, SparseTermMV, MVTerm, SparsePolynomialMV } from "./multivariate.cp";
import { DenseMultilinearExtension, SparseMultilinearExtension } from "./multilinear.cp";

// ============================================================================
// Bivariate Polynomial Grid (deg_x < nx, deg_y < ny)
// ============================================================================

/// Dense bivariate polynomial sum_{i=0}^{nx-1} sum_{j=0}^{ny-1} coeffs[i * ny + j] * x^i * y^j.
pub struct BivariatePoly {
    fp: *const FpConfig;
    nx: usize;
    ny: usize;
    coeffs: []Fp;

    pub static fn zero(alloc: std.mem.Allocator, fp: *const FpConfig, nx: usize, ny: usize): PolyError!BivariatePoly {
        let total = nx * ny;
        let buf = unsafe { alloc.alloc(Fp, total) } catch return PolyError.OutOfMemory;
        let i: usize = 0;
        while (i < total) {
            buf[i] = Fp.zero(fp);
            i += 1;
        }
        return BivariatePoly { fp: fp, nx: nx, ny: ny, coeffs: buf };
    }

    pub fn deinit(alloc: std.mem.Allocator) {
        unsafe { alloc.free(_.coeffs); }
    }

    pub fn get(ix: usize, iy: usize): Fp {
        if (ix >= _.nx || iy >= _.ny) return Fp.zero(_.fp);
        return _.coeffs[ix * _.ny + iy];
    }

    pub fn set(*_, ix: usize, iy: usize, v: Fp): PolyError!void {
        if (ix >= _.nx || iy >= _.ny) return PolyError.IndexOutOfBounds;
        _.coeffs[ix * _.ny + iy] = v;
    }

    /// Evaluate P(x, y) using nested Horner's method in O(nx * ny).
    pub fn evaluate(x: Fp, y: Fp): Fp {
        let total = Fp.zero(_.fp);
        let ix: usize = _.nx;
        while (ix > 0) {
            ix -= 1;
            let row = Fp.zero(_.fp);
            let iy: usize = _.ny;
            while (iy > 0) {
                iy -= 1;
                row = row.mul(y).add(_.coeffs[ix * _.ny + iy]);
            }
            total = total.mul(x).add(row);
        }
        return total;
    }

    /// Fix `x = x0` to obtain a univariate `DensePolynomial` in `y`.
    pub fn fixX(alloc: std.mem.Allocator, x0: Fp): PolyError!DensePolynomial {
        let row = unsafe { alloc.alloc(Fp, _.ny) } catch return PolyError.OutOfMemory;
        defer { unsafe { alloc.free(row); } }
        let iy: usize = 0;
        while (iy < _.ny) {
            let acc = Fp.zero(_.fp);
            let ix: usize = _.nx;
            while (ix > 0) {
                ix -= 1;
                acc = acc.mul(x0).add(_.coeffs[ix * _.ny + iy]);
            }
            row[iy] = acc;
            iy += 1;
        }
        return try DensePolynomial.fromCoefficientsSlice(alloc, _.fp, row);
    }

    /// Fix `y = y0` to obtain a univariate `DensePolynomial` in `x`.
    pub fn fixY(alloc: std.mem.Allocator, y0: Fp): PolyError!DensePolynomial {
        let col = unsafe { alloc.alloc(Fp, _.nx) } catch return PolyError.OutOfMemory;
        defer { unsafe { alloc.free(col); } }
        let ix: usize = 0;
        while (ix < _.nx) {
            let acc = Fp.zero(_.fp);
            let iy: usize = _.ny;
            while (iy > 0) {
                iy -= 1;
                acc = acc.mul(y0).add(_.coeffs[ix * _.ny + iy]);
            }
            col[ix] = acc;
            ix += 1;
        }
        return try DensePolynomial.fromCoefficientsSlice(alloc, _.fp, col);
    }

    pub fn add(alloc: std.mem.Allocator, other: BivariatePoly): PolyError!BivariatePoly {
        let max_x = _.nx;
        if (other.nx > max_x) max_x = other.nx;
        let max_y = _.ny;
        if (other.ny > max_y) max_y = other.ny;
        let res = try BivariatePoly.zero(alloc, _.fp, max_x, max_y);
        let ix: usize = 0;
        while (ix < max_x) {
            let iy: usize = 0;
            while (iy < max_y) {
                res.coeffs[ix * max_y + iy] = _.get(ix, iy).add(other.get(ix, iy));
                iy += 1;
            }
            ix += 1;
        }
        return res;
    }
}

// ============================================================================
// Multivariate Polynomial Homogeneous Decomposition & Variable Remapping
// ============================================================================

/// Extract the homogeneous component of exact total degree `target_deg` from `poly`.
pub fn mvHomogeneousPart(
    alloc: std.mem.Allocator,
    poly: SparsePolynomialMV,
    target_deg: usize,
): PolyError!SparsePolynomialMV {
    if (poly.isZero()) return try SparsePolynomialMV.zero(alloc, poly.fp, poly.num_vars);
    let raw = unsafe { alloc.alloc(MVTerm, poly.terms.len) } catch return PolyError.OutOfMemory;
    defer { unsafe { alloc.free(raw); } }
    let count: usize = 0;
    let i: usize = 0;
    while (i < poly.terms.len) {
        if (poly.terms[i].term.degree() == target_deg) {
            raw[count] = poly.terms[i];
            count += 1;
        }
        i += 1;
    }
    return try SparsePolynomialMV.fromTermsSlice(alloc, poly.fp, poly.num_vars, raw[0..count]);
}

/// Evaluate a multivariate polynomial along a line `p(t) = a + t * b`, returning a univariate polynomial.
pub fn mvRestrictToLine(
    alloc: std.mem.Allocator,
    poly: SparsePolynomialMV,
    a: []const Fp,
    b: []const Fp,
): PolyError!DensePolynomial {
    if (a.len < poly.num_vars || b.len < poly.num_vars) return PolyError.InvalidPointLength;
    let deg = poly.degree();
    let num_pts = deg + 1;
    let xs = unsafe { alloc.alloc(Fp, num_pts) } catch return PolyError.OutOfMemory;
    defer { unsafe { alloc.free(xs); } }
    let ys = unsafe { alloc.alloc(Fp, num_pts) } catch return PolyError.OutOfMemory;
    defer { unsafe { alloc.free(ys); } }
    let pt = unsafe { alloc.alloc(Fp, poly.num_vars) } catch return PolyError.OutOfMemory;
    defer { unsafe { alloc.free(pt); } }

    let k: usize = 0;
    while (k < num_pts) {
        let t_val = Fp.fromU64(poly.fp, @intCast(k));
        xs[k] = t_val;
        let v: usize = 0;
        while (v < poly.num_vars) {
            pt[v] = a[v].add(t_val.mul(b[v]));
            v += 1;
        }
        ys[k] = try poly.evaluate(pt);
        k += 1;
    }
    return try DensePolynomial.lagrangeInterpolate(alloc, poly.fp, xs, ys);
}

// ============================================================================
// Multilinear Extension Batch Evaluation & Variable-Order Helpers
// ============================================================================

/// Evaluate multiple dense MLEs at the same point `r` in O(2^n + k * 2^n) using a shared `eq(b, r)` table!
pub fn batchEvaluateMles(
    alloc: std.mem.Allocator,
    mles: []const DenseMultilinearExtension,
    point: []const Fp,
): PolyError![]Fp {
    let out = unsafe { alloc.alloc(Fp, mles.len) } catch return PolyError.OutOfMemory;
    if (mles.len == 0) return out;
    let eq_table = DenseMultilinearExtension.eqPolyEvals(alloc, mles[0].fp, point) catch {
        unsafe { alloc.free(out); }
        return PolyError.OutOfMemory;
    };
    defer eq_table.deinit(alloc);

    let k: usize = 0;
    while (k < mles.len) {
        if (mles[k].num_vars != point.len) {
            unsafe { alloc.free(out); }
            return PolyError.InvalidPointLength;
        }
        let acc = Fp.zero(mles[0].fp);
        let i: usize = 0;
        while (i < eq_table.evaluations.len) {
            acc = acc.add(mles[k].evaluations[i].mul(eq_table.evaluations[i]));
            i += 1;
        }
        out[k] = acc;
        k += 1;
    }
    return out;
}

/// Bind the HIGHEST-index variable `x_{n-1} = r` on a dense MLE (big-endian folding),
/// returning a new MLE with `num_vars - 1` variables.
pub fn mleFixLastVariable(
    alloc: std.mem.Allocator,
    mle: DenseMultilinearExtension,
    r: Fp,
): PolyError!DenseMultilinearExtension {
    if (mle.num_vars == 0) return PolyError.InvalidNumVars;
    let half = mle.evaluations.len >> 1;
    let out = unsafe { alloc.alloc(Fp, half) } catch return PolyError.OutOfMemory;
    let i: usize = 0;
    while (i < half) {
        let low = mle.evaluations[i];
        let high = mle.evaluations[i + half];
        out[i] = low.add(r.mul(high.sub(low)));
        i += 1;
    }
    return DenseMultilinearExtension {
        fp: mle.fp,
        num_vars: mle.num_vars - 1,
        evaluations: out,
    };
}

/// Pad a dense MLE from `num_vars` to `target_vars` (repeating evaluations as independent of new vars).
pub fn mlePadVariables(
    alloc: std.mem.Allocator,
    mle: DenseMultilinearExtension,
    target_vars: usize,
): PolyError!DenseMultilinearExtension {
    if (target_vars < mle.num_vars || target_vars > 24) return PolyError.InvalidNumVars;
    let new_len: usize = @as(usize, 1) << @intCast(target_vars);
    let out = unsafe { alloc.alloc(Fp, new_len) } catch return PolyError.OutOfMemory;
    let old_len = mle.evaluations.len;
    let i: usize = 0;
    while (i < new_len) {
        out[i] = mle.evaluations[i % old_len];
        i += 1;
    }
    return DenseMultilinearExtension {
        fp: mle.fp,
        num_vars: target_vars,
        evaluations: out,
    };
}

/// Combine a slice of dense univariate polynomials via random challenge `alpha`:
/// sum_k alpha^k * polys[k].
pub fn combineDensePolys(
    alloc: std.mem.Allocator,
    fp: *const FpConfig,
    polys: []const DensePolynomial,
    alpha: Fp,
): PolyError!DensePolynomial {
    let acc = try DensePolynomial.zero(alloc, fp);
    let cur = Fp.one(fp);
    let i: usize = 0;
    while (i < polys.len) {
        let scaled = polys[i].scale(alloc, cur) catch {
            acc.deinit(alloc);
            return PolyError.OutOfMemory;
        };
        let next = acc.add(alloc, scaled) catch {
            scaled.deinit(alloc);
            acc.deinit(alloc);
            return PolyError.OutOfMemory;
        };
        scaled.deinit(alloc);
        acc.deinit(alloc);
        acc = next;
        cur = cur.mul(alpha);
        i += 1;
    }
    return acc;
}
