// packages/ark-poly/src/sumcheck_mle.cp
// Sumcheck & Multilinear Extension utilities + Multivariate polynomial helpers for ark-poly@0.6.0.

import { FpConfig, Fp } from "ark-ec";
import { PolyError } from "./domain_radix2.cp";
import { DensePolynomial } from "./univariate_dense.cp";
import { DenseMultilinearExtension, SparseMultilinearExtension, SparseMleEntry } from "./multilinear.cp";
import { VarPower, SparseTermMV, MVTerm, SparsePolynomialMV } from "./multivariate.cp";

/// Degree-2 univariate round polynomial g(X) = c0 + c1*X + c2*X^2 produced by a Sumcheck prover round
/// for a product of two multilinear extensions f(x) * h(x).
pub struct SumcheckQuadPoly {
    c0: Fp;
    c1: Fp;
    c2: Fp;

    /// Construct from evaluations at X = 0, X = 1, and X = 2.
    pub static fn fromEvals012(e0: Fp, e1: Fp, e2: Fp): PolyError!SumcheckQuadPoly {
        let two_inv = Fp.fromU64(e0.cfg, 2).inverse() catch return PolyError.FieldFailure;
        // c0 = e0
        // c2 = (e2 - 2*e1 + e0) / 2
        // c1 = e1 - e0 - c2
        let c0 = e0;
        let c2 = e2.sub(e1.double()).add(e0).mul(two_inv);
        let c1 = e1.sub(e0).sub(c2);
        return SumcheckQuadPoly { c0: c0, c1: c1, c2: c2 };
    }

    pub fn evaluate(x: Fp): Fp {
        return _.c2.mul(x).add(_.c1).mul(x).add(_.c0);
    }

    pub fn sum01(): Fp {
        // g(0) + g(1) = 2*c0 + c1 + c2
        return _.c0.double().add(_.c1).add(_.c2);
    }
}

/// Compute a single Sumcheck round polynomial g(X) = sum_{b in {0,1}^{n-1}} f(X, b) * h(X, b).
pub fn sumcheckProductRound(
    f: DenseMultilinearExtension,
    h: DenseMultilinearExtension,
): PolyError!SumcheckQuadPoly {
    if (f.num_vars != h.num_vars || f.num_vars == 0) return PolyError.InvalidNumVars;
    let half = f.evaluations.len >> 1;
    let e0 = Fp.zero(f.fp);
    let e1 = Fp.zero(f.fp);
    let e2 = Fp.zero(f.fp);

    let b: usize = 0;
    while (b < half) {
        let f0 = f.evaluations[2 * b];
        let f1 = f.evaluations[2 * b + 1];
        let h0 = h.evaluations[2 * b];
        let h1 = h.evaluations[2 * b + 1];

        e0 = e0.add(f0.mul(h0));
        e1 = e1.add(f1.mul(h1));

        // Linear extrapolation at X = 2: f(2) = 2*f1 - f0, h(2) = 2*h1 - h0
        let f2 = f1.double().sub(f0);
        let h2 = h1.double().sub(h0);
        e2 = e2.add(f2.mul(h2));
        b += 1;
    }
    return try SumcheckQuadPoly.fromEvals012(e0, e1, e2);
}

/// Compute inner product <f, h> = sum_{b in {0,1}^n} f(b) * h(b) over the Boolean hypercube.
pub fn mleInnerProduct(f: DenseMultilinearExtension, h: DenseMultilinearExtension): PolyError!Fp {
    if (f.num_vars != h.num_vars) return PolyError.InvalidNumVars;
    let acc = Fp.zero(f.fp);
    let i: usize = 0;
    while (i < f.evaluations.len) {
        acc = acc.add(f.evaluations[i].mul(h.evaluations[i]));
        i += 1;
    }
    return acc;
}

/// Pointwise Hadamard product of two dense MLEs over the hypercube.
pub fn mleHadamardProduct(
    alloc: std.mem.Allocator,
    f: DenseMultilinearExtension,
    h: DenseMultilinearExtension,
): PolyError!DenseMultilinearExtension {
    if (f.num_vars != h.num_vars) return PolyError.InvalidNumVars;
    let out = unsafe { alloc.alloc(Fp, f.evaluations.len) } catch return PolyError.OutOfMemory;
    let i: usize = 0;
    while (i < f.evaluations.len) {
        out[i] = f.evaluations[i].mul(h.evaluations[i]);
        i += 1;
    }
    return DenseMultilinearExtension { fp: f.fp, num_vars: f.num_vars, evaluations: out };
}

/// Tensor product of two dense MLEs: (f (x) h)(x, y) = f(x) * h(y) with `f.num_vars + h.num_vars` vars.
pub fn mleTensorProduct(
    alloc: std.mem.Allocator,
    f: DenseMultilinearExtension,
    h: DenseMultilinearExtension,
): PolyError!DenseMultilinearExtension {
    let total_vars = f.num_vars + h.num_vars;
    if (total_vars > 24) return PolyError.InvalidNumVars;
    let total_len = f.evaluations.len * h.evaluations.len;
    let out = unsafe { alloc.alloc(Fp, total_len) } catch return PolyError.OutOfMemory;
    let j: usize = 0;
    while (j < h.evaluations.len) {
        let i: usize = 0;
        while (i < f.evaluations.len) {
            out[j * f.evaluations.len + i] = f.evaluations[i].mul(h.evaluations[j]);
            i += 1;
        }
        j += 1;
    }
    return DenseMultilinearExtension { fp: f.fp, num_vars: total_vars, evaluations: out };
}

/// Convert a dense MLE into its sparse representation (retaining only non-zero hypercube entries).
pub fn denseMleToSparse(alloc: std.mem.Allocator, dense: DenseMultilinearExtension): PolyError!SparseMultilinearExtension {
    let nnz: usize = 0;
    let i: usize = 0;
    while (i < dense.evaluations.len) {
        if (!dense.evaluations[i].isZero()) nnz += 1;
        i += 1;
    }
    let entries = unsafe { alloc.alloc(SparseMleEntry, nnz) } catch return PolyError.OutOfMemory;
    let pos: usize = 0;
    i = 0;
    while (i < dense.evaluations.len) {
        if (!dense.evaluations[i].isZero()) {
            entries[pos] = SparseMleEntry { index: i, value: dense.evaluations[i] };
            pos += 1;
        }
        i += 1;
    }
    return SparseMultilinearExtension { fp: dense.fp, num_vars: dense.num_vars, entries: entries };
}

/// Fix a single variable `x_{var_idx} = val` in a multivariate sparse polynomial.
pub fn mvFixVariable(
    alloc: std.mem.Allocator,
    poly: SparsePolynomialMV,
    var_idx: usize,
    val: Fp,
): PolyError!SparsePolynomialMV {
    if (poly.isZero()) return try SparsePolynomialMV.zero(alloc, poly.fp, poly.num_vars);
    let raw = unsafe { alloc.alloc(MVTerm, poly.terms.len) } catch return PolyError.OutOfMemory;
    let built: usize = 0;

    let i: usize = 0;
    while (i < poly.terms.len) {
        let t = poly.terms[i].term;
        let factor = Fp.one(poly.fp);
        let vp_buf = unsafe { alloc.alloc(VarPower, t.vars.len) } catch {
            let c: usize = 0;
            while (c < built) {
                raw[c].term.deinit(alloc);
                c += 1;
            }
            unsafe { alloc.free(raw); }
            return PolyError.OutOfMemory;
        };
        let keep: usize = 0;
        let k: usize = 0;
        while (k < t.vars.len) {
            if (t.vars[k].var_idx == var_idx) {
                factor = factor.mul(val.powU64(@intCast(t.vars[k].power)));
            } else {
                vp_buf[keep] = t.vars[k];
                keep += 1;
            }
            k += 1;
        }
        let new_term = SparseTermMV.fromSlice(alloc, vp_buf[0..keep]) catch {
            unsafe { alloc.free(vp_buf); }
            let c: usize = 0;
            while (c < built) {
                raw[c].term.deinit(alloc);
                c += 1;
            }
            unsafe { alloc.free(raw); }
            return PolyError.OutOfMemory;
        };
        unsafe { alloc.free(vp_buf); }
        raw[built] = MVTerm {
            coeff: poly.terms[i].coeff.mul(factor),
            term: new_term,
        };
        built += 1;
        i += 1;
    }

    let res = SparsePolynomialMV.fromTermsSlice(alloc, poly.fp, poly.num_vars, raw[0..built]) catch {
        let c: usize = 0;
        while (c < built) {
            raw[c].term.deinit(alloc);
            c += 1;
        }
        unsafe { alloc.free(raw); }
        return PolyError.OutOfMemory;
    };
    let c: usize = 0;
    while (c < built) {
        raw[c].term.deinit(alloc);
        c += 1;
    }
    unsafe { alloc.free(raw); }
    return res;
}

/// Lift a univariate dense polynomial f(x) into a 1-variable `SparsePolynomialMV` in variable `var_idx`.
pub fn mvFromUnivariate(
    alloc: std.mem.Allocator,
    uni: DensePolynomial,
    num_vars: usize,
    var_idx: usize,
): PolyError!SparsePolynomialMV {
    if (uni.isZero()) return try SparsePolynomialMV.zero(alloc, uni.fp, num_vars);
    let raw = unsafe { alloc.alloc(MVTerm, uni.coeffs.len) } catch return PolyError.OutOfMemory;
    let built: usize = 0;
    let i: usize = 0;
    while (i < uni.coeffs.len) {
        if (!uni.coeffs[i].isZero()) {
            let term = if (i == 0)
                SparseTermMV.constant(alloc) catch {
                    let c: usize = 0;
                    while (c < built) {
                        raw[c].term.deinit(alloc);
                        c += 1;
                    }
                    unsafe { alloc.free(raw); }
                    return PolyError.OutOfMemory;
                }
            else blk: {
                let vps = [VarPower { var_idx: var_idx, power: i }];
                break :blk SparseTermMV.fromSlice(alloc, vps[0..1]) catch {
                    let c: usize = 0;
                    while (c < built) {
                        raw[c].term.deinit(alloc);
                        c += 1;
                    }
                    unsafe { alloc.free(raw); }
                    return PolyError.OutOfMemory;
                };
            };
            raw[built] = MVTerm { coeff: uni.coeffs[i], term: term };
            built += 1;
        }
        i += 1;
    }
    let res = SparsePolynomialMV.fromTermsSlice(alloc, uni.fp, num_vars, raw[0..built]) catch {
        let c: usize = 0;
        while (c < built) {
            raw[c].term.deinit(alloc);
            c += 1;
        }
        unsafe { alloc.free(raw); }
        return PolyError.OutOfMemory;
    };
    let c: usize = 0;
    while (c < built) {
        raw[c].term.deinit(alloc);
        c += 1;
    }
    unsafe { alloc.free(raw); }
    return res;
}

/// Compute the maximum individual degree of variable `var_idx` in a multivariate sparse polynomial.
pub fn mvDegreeInVar(poly: SparsePolynomialMV, var_idx: usize): usize {
    let max_d: usize = 0;
    let i: usize = 0;
    while (i < poly.terms.len) {
        let t = poly.terms[i].term;
        let k: usize = 0;
        while (k < t.vars.len) {
            if (t.vars[k].var_idx == var_idx && t.vars[k].power > max_d) {
                max_d = t.vars[k].power;
            }
            k += 1;
        }
        i += 1;
    }
    return max_d;
}
