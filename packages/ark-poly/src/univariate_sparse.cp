// packages/ark-poly/src/univariate_sparse.cp
// Ported from ark-poly@0.6.0 `src/polynomial/univariate/{sparse,mod}.rs` and `src/evaluations/univariate/mod.rs`
// Sparse univariate polynomials, DenseOrSparsePolynomial wrapper, and Evaluations over Radix2EvaluationDomain.

import { U256, FpConfig, Fp, FieldError } from "ark-ec";
import { PolyError, Radix2EvaluationDomain } from "./domain_radix2.cp";
import { DensePolynomial, DivRemResult } from "./univariate_dense.cp";

/// A single sparse univariate term: coeff * x^degree.
pub struct SparseTerm {
    degree: usize;
    coeff: Fp;
}

/// Sparse univariate polynomial stored as sorted (ascending degree), non-zero `SparseTerm`s.
pub struct SparsePolynomial {
    fp: *const FpConfig;
    terms: []SparseTerm;

    pub static fn zero(alloc: std.mem.Allocator, fp: *const FpConfig): PolyError!SparsePolynomial {
        let empty = unsafe { alloc.alloc(SparseTerm, 0) } catch return PolyError.OutOfMemory;
        return SparsePolynomial { fp: fp, terms: empty };
    }

    /// Build a canonical sorted, deduplicated, zero-stripped sparse polynomial.
    pub static fn fromCoefficientsSlice(
        alloc: std.mem.Allocator,
        fp: *const FpConfig,
        raw: []const SparseTerm,
    ): PolyError!SparsePolynomial {
        if (raw.len == 0) return try SparsePolynomial.zero(alloc, fp);
        let copy = unsafe { alloc.alloc(SparseTerm, raw.len) } catch return PolyError.OutOfMemory;
        defer { unsafe { alloc.free(copy); } }
        let i: usize = 0;
        while (i < raw.len) {
            copy[i] = raw[i];
            i += 1;
        }
        // Insertion sort by degree ascending
        i = 1;
        while (i < copy.len) {
            let key = copy[i];
            let j = i;
            while (j > 0 && copy[j - 1].degree > key.degree) {
                copy[j] = copy[j - 1];
                j -= 1;
            }
            copy[j] = key;
            i += 1;
        }
        // Merge equal degrees and strip zeros
        let merged = unsafe { alloc.alloc(SparseTerm, copy.len) } catch return PolyError.OutOfMemory;
        defer { unsafe { alloc.free(merged); } }
        let count: usize = 0;
        i = 0;
        while (i < copy.len) {
            let deg = copy[i].degree;
            let acc = copy[i].coeff;
            i += 1;
            while (i < copy.len && copy[i].degree == deg) {
                acc = acc.add(copy[i].coeff);
                i += 1;
            }
            if (!acc.isZero()) {
                merged[count] = SparseTerm { degree: deg, coeff: acc };
                count += 1;
            }
        }
        let out = unsafe { alloc.alloc(SparseTerm, count) } catch return PolyError.OutOfMemory;
        i = 0;
        while (i < count) {
            out[i] = merged[i];
            i += 1;
        }
        return SparsePolynomial { fp: fp, terms: out };
    }

    pub static fn fromDense(alloc: std.mem.Allocator, dense: DensePolynomial): PolyError!SparsePolynomial {
        let count: usize = 0;
        let i: usize = 0;
        while (i < dense.coeffs.len) {
            if (!dense.coeffs[i].isZero()) count += 1;
            i += 1;
        }
        let out = unsafe { alloc.alloc(SparseTerm, count) } catch return PolyError.OutOfMemory;
        let pos: usize = 0;
        i = 0;
        while (i < dense.coeffs.len) {
            if (!dense.coeffs[i].isZero()) {
                out[pos] = SparseTerm { degree: i, coeff: dense.coeffs[i] };
                pos += 1;
            }
            i += 1;
        }
        return SparsePolynomial { fp: dense.fp, terms: out };
    }

    pub fn deinit(alloc: std.mem.Allocator) {
        unsafe { alloc.free(_.terms); }
    }

    pub fn isZero(): bool {
        return _.terms.len == 0;
    }

    pub fn degree(): usize {
        if (_.terms.len == 0) return 0;
        return _.terms[_.terms.len - 1].degree;
    }

    pub fn eq(other: SparsePolynomial): bool {
        if (_.terms.len != other.terms.len) return false;
        let i: usize = 0;
        while (i < _.terms.len) {
            if (_.terms[i].degree != other.terms[i].degree) return false;
            if (!_.terms[i].coeff.eq(other.terms[i].coeff)) return false;
            i += 1;
        }
        return true;
    }

    pub fn evaluate(point: Fp): Fp {
        if (_.terms.len == 0) return Fp.zero(_.fp);
        if (point.isZero()) {
            if (_.terms[0].degree == 0) return _.terms[0].coeff;
            return Fp.zero(_.fp);
        }
        let total = Fp.zero(_.fp);
        let i: usize = 0;
        while (i < _.terms.len) {
            let term_val = _.terms[i].coeff.mul(point.powU64(@intCast(_.terms[i].degree)));
            total = total.add(term_val);
            i += 1;
        }
        return total;
    }

    pub fn toDense(alloc: std.mem.Allocator): PolyError!DensePolynomial {
        if (_.isZero()) return try DensePolynomial.zero(alloc, _.fp);
        let len = _.degree() + 1;
        let coeffs = unsafe { alloc.alloc(Fp, len) } catch return PolyError.OutOfMemory;
        let i: usize = 0;
        while (i < len) {
            coeffs[i] = Fp.zero(_.fp);
            i += 1;
        }
        i = 0;
        while (i < _.terms.len) {
            coeffs[_.terms[i].degree] = _.terms[i].coeff;
            i += 1;
        }
        return DensePolynomial { fp: _.fp, coeffs: coeffs };
    }

    pub fn neg(alloc: std.mem.Allocator): PolyError!SparsePolynomial {
        let out = unsafe { alloc.alloc(SparseTerm, _.terms.len) } catch return PolyError.OutOfMemory;
        let i: usize = 0;
        while (i < _.terms.len) {
            out[i] = SparseTerm { degree: _.terms[i].degree, coeff: _.terms[i].coeff.neg() };
            i += 1;
        }
        return SparsePolynomial { fp: _.fp, terms: out };
    }

    pub fn scale(alloc: std.mem.Allocator, s: Fp): PolyError!SparsePolynomial {
        if (s.isZero() || _.isZero()) return try SparsePolynomial.zero(alloc, _.fp);
        let out = unsafe { alloc.alloc(SparseTerm, _.terms.len) } catch return PolyError.OutOfMemory;
        let i: usize = 0;
        while (i < _.terms.len) {
            out[i] = SparseTerm { degree: _.terms[i].degree, coeff: _.terms[i].coeff.mul(s) };
            i += 1;
        }
        return SparsePolynomial { fp: _.fp, terms: out };
    }

    pub fn add(alloc: std.mem.Allocator, other: SparsePolynomial): PolyError!SparsePolynomial {
        let combined = unsafe { alloc.alloc(SparseTerm, _.terms.len + other.terms.len) } catch return PolyError.OutOfMemory;
        defer { unsafe { alloc.free(combined); } }
        let i: usize = 0;
        while (i < _.terms.len) {
            combined[i] = _.terms[i];
            i += 1;
        }
        let j: usize = 0;
        while (j < other.terms.len) {
            combined[_.terms.len + j] = other.terms[j];
            j += 1;
        }
        return try SparsePolynomial.fromCoefficientsSlice(alloc, _.fp, combined);
    }

    pub fn sub(alloc: std.mem.Allocator, other: SparsePolynomial): PolyError!SparsePolynomial {
        let neg_other = try other.neg(alloc);
        defer neg_other.deinit(alloc);
        return try _.add(alloc, neg_other);
    }

    pub fn mul(alloc: std.mem.Allocator, other: SparsePolynomial): PolyError!SparsePolynomial {
        if (_.isZero() || other.isZero()) return try SparsePolynomial.zero(alloc, _.fp);
        let total = _.terms.len * other.terms.len;
        let prods = unsafe { alloc.alloc(SparseTerm, total) } catch return PolyError.OutOfMemory;
        defer { unsafe { alloc.free(prods); } }
        let pos: usize = 0;
        let i: usize = 0;
        while (i < _.terms.len) {
            let j: usize = 0;
            while (j < other.terms.len) {
                prods[pos] = SparseTerm {
                    degree: _.terms[i].degree + other.terms[j].degree,
                    coeff: _.terms[i].coeff.mul(other.terms[j].coeff),
                };
                pos += 1;
                j += 1;
            }
            i += 1;
        }
        return try SparsePolynomial.fromCoefficientsSlice(alloc, _.fp, prods);
    }

    pub fn derivative(alloc: std.mem.Allocator): PolyError!SparsePolynomial {
        let raw = unsafe { alloc.alloc(SparseTerm, _.terms.len) } catch return PolyError.OutOfMemory;
        defer { unsafe { alloc.free(raw); } }
        let count: usize = 0;
        let i: usize = 0;
        while (i < _.terms.len) {
            if (_.terms[i].degree > 0) {
                let d = _.terms[i].degree;
                raw[count] = SparseTerm {
                    degree: d - 1,
                    coeff: _.terms[i].coeff.mul(Fp.fromU64(_.fp, @intCast(d))),
                };
                count += 1;
            }
            i += 1;
        }
        return try SparsePolynomial.fromCoefficientsSlice(alloc, _.fp, raw[0..count]);
    }
}

// ============================================================================
// Evaluations over Radix2EvaluationDomain (`src/evaluations/univariate/mod.rs`)
// ============================================================================

/// Univariate polynomial stored in evaluation (Lagrange) form over a `Radix2EvaluationDomain`.
pub struct Evaluations {
    domain: Radix2EvaluationDomain;
    evals: []Fp;

    pub static fn fromSliceAndDomain(
        alloc: std.mem.Allocator,
        evals: []const Fp,
        domain: Radix2EvaluationDomain,
    ): PolyError!Evaluations {
        let n = domain.domainSize();
        let buf = unsafe { alloc.alloc(Fp, n) } catch return PolyError.OutOfMemory;
        let i: usize = 0;
        while (i < n) {
            buf[i] = if (i < evals.len) evals[i] else Fp.zero(domain.fp);
            i += 1;
        }
        return Evaluations { domain: domain, evals: buf };
    }

    pub static fn fromPolynomial(
        alloc: std.mem.Allocator,
        poly: DensePolynomial,
        domain: Radix2EvaluationDomain,
    ): PolyError!Evaluations {
        let evs = try domain.fft(alloc, poly.coeffs);
        return Evaluations { domain: domain, evals: evs };
    }

    pub fn deinit(alloc: std.mem.Allocator) {
        unsafe { alloc.free(_.evals); }
    }

    pub fn interpolate(alloc: std.mem.Allocator): PolyError!DensePolynomial {
        let coeffs = try _.domain.ifft(alloc, _.evals);
        defer { unsafe { alloc.free(coeffs); } }
        return try DensePolynomial.fromCoefficientsSlice(alloc, _.domain.fp, coeffs);
    }

    /// Evaluate the interpolated polynomial at any point `tau` without running IFFT using Lagrange basis.
    pub fn evaluateAt(alloc: std.mem.Allocator, tau: Fp): PolyError!Fp {
        let lag = try _.domain.evaluateAllLagrangeCoefficients(alloc, tau);
        defer { unsafe { alloc.free(lag); } }
        let acc = Fp.zero(_.domain.fp);
        let i: usize = 0;
        while (i < _.evals.len) {
            acc = acc.add(_.evals[i].mul(lag[i]));
            i += 1;
        }
        return acc;
    }

    pub fn add(alloc: std.mem.Allocator, other: Evaluations): PolyError!Evaluations {
        if (_.evals.len != other.evals.len) return PolyError.IncompatibleDomains;
        let buf = unsafe { alloc.alloc(Fp, _.evals.len) } catch return PolyError.OutOfMemory;
        let i: usize = 0;
        while (i < _.evals.len) {
            buf[i] = _.evals[i].add(other.evals[i]);
            i += 1;
        }
        return Evaluations { domain: _.domain, evals: buf };
    }

    pub fn sub(alloc: std.mem.Allocator, other: Evaluations): PolyError!Evaluations {
        if (_.evals.len != other.evals.len) return PolyError.IncompatibleDomains;
        let buf = unsafe { alloc.alloc(Fp, _.evals.len) } catch return PolyError.OutOfMemory;
        let i: usize = 0;
        while (i < _.evals.len) {
            buf[i] = _.evals[i].sub(other.evals[i]);
            i += 1;
        }
        return Evaluations { domain: _.domain, evals: buf };
    }

    pub fn mul(alloc: std.mem.Allocator, other: Evaluations): PolyError!Evaluations {
        if (_.evals.len != other.evals.len) return PolyError.IncompatibleDomains;
        let buf = unsafe { alloc.alloc(Fp, _.evals.len) } catch return PolyError.OutOfMemory;
        let i: usize = 0;
        while (i < _.evals.len) {
            buf[i] = _.evals[i].mul(other.evals[i]);
            i += 1;
        }
        return Evaluations { domain: _.domain, evals: buf };
    }

    pub fn scale(alloc: std.mem.Allocator, s: Fp): PolyError!Evaluations {
        let buf = unsafe { alloc.alloc(Fp, _.evals.len) } catch return PolyError.OutOfMemory;
        let i: usize = 0;
        while (i < _.evals.len) {
            buf[i] = _.evals[i].mul(s);
            i += 1;
        }
        return Evaluations { domain: _.domain, evals: buf };
    }
}
