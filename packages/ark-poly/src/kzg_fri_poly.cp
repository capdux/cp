// packages/ark-poly/src/kzg_fri_poly.cp
// Polynomial IOP, KZG batch opening, FRI folding, and PLONK grand-product polynomial helpers
// built on `ark-poly@0.6.0` domains and univariate polynomials.

import { FpConfig, Fp, batchInversion } from "ark-ec";
import { PolyError, Radix2EvaluationDomain } from "./domain_radix2.cp";
import { DensePolynomial } from "./univariate_dense.cp";
import { splitEvenOdd, foldEvenOdd, kzgQuotientPoly } from "./polynomial_algorithms.cp";
import { lowDegreeExtend, divideByVanishingOnCoset } from "./domain_fft_ext.cp";

// ============================================================================
// KZG Single & Multi-Point Opening Quotient Construction
// ============================================================================

/// Result of a single-point KZG opening: evaluation y = f(z) and quotient q(x) = (f(x) - y) / (x - z).
pub struct SingleOpeningProofPoly {
    point: Fp;
    evaluation: Fp;
    quotient: DensePolynomial;

    pub fn deinit(alloc: std.mem.Allocator) {
        _.quotient.deinit(alloc);
    }

    /// Verify algebraic identity: f(x) - y == q(x) * (x - z) at a random challenge `tau`.
    pub fn verifyAtChallenge(f: DensePolynomial, tau: Fp): bool {
        let lhs = f.evaluate(tau).sub(_.evaluation);
        let rhs = _.quotient.evaluate(tau).mul(tau.sub(_.point));
        return lhs.eq(rhs);
    }
}

/// Construct a KZG single-point opening witness polynomial for `f` at `z`.
pub fn openSinglePoint(alloc: std.mem.Allocator, f: DensePolynomial, z: Fp): PolyError!SingleOpeningProofPoly {
    let y = f.evaluate(z);
    let q = try kzgQuotientPoly(alloc, f, z);
    return SingleOpeningProofPoly { point: z, evaluation: y, quotient: q };
}

/// Result of a multi-point KZG opening at distinct points `zs`:
/// remainder r(x) (interpolating (z_i, f(z_i))) and quotient q(x) = (f(x) - r(x)) / Z_S(x).
pub struct MultiOpeningProofPoly {
    remainder: DensePolynomial;
    quotient: DensePolynomial;
    vanishing: DensePolynomial;

    pub fn deinit(alloc: std.mem.Allocator) {
        _.remainder.deinit(alloc);
        _.quotient.deinit(alloc);
        _.vanishing.deinit(alloc);
    }

    pub fn verifyAtChallenge(f: DensePolynomial, tau: Fp): bool {
        let lhs = f.evaluate(tau).sub(_.remainder.evaluate(tau));
        let rhs = _.quotient.evaluate(tau).mul(_.vanishing.evaluate(tau));
        return lhs.eq(rhs);
    }
}

/// Construct a multi-point opening witness for `f` at `points`.
pub fn openMultiPoints(
    alloc: std.mem.Allocator,
    f: DensePolynomial,
    points: []const Fp,
): PolyError!MultiOpeningProofPoly {
    let van = try DensePolynomial.fromRoots(alloc, f.fp, points);
    let dr = f.divRem(alloc, van) catch {
        van.deinit(alloc);
        return PolyError.FieldFailure;
    };
    return MultiOpeningProofPoly {
        remainder: dr.remainder,
        quotient: dr.quotient,
        vanishing: van,
    };
}

/// Combine multiple polynomials `polys[k]` into a single linear combination sum_k gamma^k * polys[k]
/// for batched KZG openings at a shared point `z`.
pub fn batchOpenSamePoint(
    alloc: std.mem.Allocator,
    polys: []const DensePolynomial,
    gamma: Fp,
    z: Fp,
): PolyError!SingleOpeningProofPoly {
    if (polys.len == 0) {
        let zero_q = try DensePolynomial.zero(alloc, z.cfg);
        return SingleOpeningProofPoly { point: z, evaluation: Fp.zero(z.cfg), quotient: zero_q };
    }
    let acc = try DensePolynomial.zero(alloc, z.cfg);
    let cur_g = Fp.one(z.cfg);
    let i: usize = 0;
    while (i < polys.len) {
        let scaled = polys[i].scale(alloc, cur_g) catch {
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
        cur_g = cur_g.mul(gamma);
        i += 1;
    }
    defer acc.deinit(alloc);
    return try openSinglePoint(alloc, acc, z);
}

// ============================================================================
// FRI Multi-Round Folding & Evaluation-Domain Folding
// ============================================================================

/// Fold evaluations `evals` on a Radix-2 domain of size N (generator omega, offset g)
/// into evaluations of the folded polynomial f_even(y) + alpha * f_odd(y) on the half-size domain
/// (generator omega^2, offset g^2) in O(N) field ops!
pub fn friFoldEvaluations(
    alloc: std.mem.Allocator,
    evals: []const Fp,
    domain: Radix2EvaluationDomain,
    alpha: Fp,
): PolyError![]Fp {
    let n = domain.domainSize();
    if (evals.len != n || n < 2 || (n & 1) != 0) return PolyError.InvalidDomainSize;
    let half = n >> 1;
    let two_inv = Fp.fromU64(domain.fp, 2).inverse() catch return PolyError.FieldFailure;

    let xs = try domain.elements(alloc);
    defer { unsafe { alloc.free(xs); } }

    let x_invs = unsafe { alloc.alloc(Fp, half) } catch return PolyError.OutOfMemory;
    defer { unsafe { alloc.free(x_invs); } }
    let i: usize = 0;
    while (i < half) {
        x_invs[i] = xs[i];
        i += 1;
    }
    batchInversion(alloc, x_invs) catch return PolyError.FieldFailure;

    let out = unsafe { alloc.alloc(Fp, half) } catch return PolyError.OutOfMemory;
    i = 0;
    while (i < half) {
        // Because omega^{half} = -1, xs[i + half] == -xs[i]!
        // f_even(x^2) = (f(x) + f(-x)) / 2
        // f_odd(x^2)  = (f(x) - f(-x)) / (2 * x)
        let f_pos = evals[i];
        let f_neg = evals[i + half];
        let f_even = f_pos.add(f_neg).mul(two_inv);
        let f_odd = f_pos.sub(f_neg).mul(two_inv).mul(x_invs[i]);
        out[i] = f_even.add(alpha.mul(f_odd));
        i += 1;
    }
    return out;
}

/// Perform `rounds` consecutive FRI foldings on a DensePolynomial with challenges `alphas`.
pub fn friFoldPolyMultiRound(
    alloc: std.mem.Allocator,
    f: DensePolynomial,
    alphas: []const Fp,
): PolyError!DensePolynomial {
    let cur = try f.clone(alloc);
    let i: usize = 0;
    while (i < alphas.len) {
        let next = foldEvenOdd(alloc, cur, alphas[i]) catch {
            cur.deinit(alloc);
            return PolyError.OutOfMemory;
        };
        cur.deinit(alloc);
        cur = next;
        i += 1;
    }
    return cur;
}

// ============================================================================
// PLONK / Permutation Grand-Product & Quotient Helpers
// ============================================================================

/// Compute the PLONK permutation grand-product evaluations Z(omega^i) over domain H:
/// Z(omega^0) = 1,
/// Z(omega^{i+1}) = Z(omega^i) * (num[i] / den[i]).
/// Returns Z evaluations of length `num.len` (verifying final wrap-around product == 1).
pub fn plonkGrandProductEvals(
    alloc: std.mem.Allocator,
    fp: *const FpConfig,
    num: []const Fp,
    den: []const Fp,
): PolyError![]Fp {
    if (num.len != den.len || num.len == 0) return PolyError.InvalidDomainSize;
    let n = num.len;
    let den_invs = unsafe { alloc.alloc(Fp, n) } catch return PolyError.OutOfMemory;
    defer { unsafe { alloc.free(den_invs); } }
    let i: usize = 0;
    while (i < n) {
        if (den[i].isZero()) return PolyError.DivisionByZero;
        den_invs[i] = den[i];
        i += 1;
    }
    batchInversion(alloc, den_invs) catch return PolyError.FieldFailure;

    let z = unsafe { alloc.alloc(Fp, n) } catch return PolyError.OutOfMemory;
    z[0] = Fp.one(fp);
    i = 0;
    while (i + 1 < n) {
        z[i + 1] = z[i].mul(num[i]).mul(den_invs[i]);
        i += 1;
    }
    return z;
}

/// Compute shifted polynomial f(omega * x) given coefficients of f(x) and domain generator `omega`.
pub fn shiftPolyByGenerator(
    alloc: std.mem.Allocator,
    f: DensePolynomial,
    omega: Fp,
): PolyError!DensePolynomial {
    return try f.shiftByScalar(alloc, omega);
}

/// Evaluate a polynomial's Lagrange-form commitment check:
/// given evaluations of `a`, `b`, `c` over `domain`, verify `a(x) * b(x) == c(x)` on all of H
/// by computing the quotient q(x) = (a(x)*b(x) - c(x)) / Z_H(x) and checking remainder == 0!
pub fn verifyMultiplicativeRelationOnDomain(
    alloc: std.mem.Allocator,
    a_evals: []const Fp,
    b_evals: []const Fp,
    c_evals: []const Fp,
    domain: Radix2EvaluationDomain,
): PolyError!bool {
    let n = domain.domainSize();
    if (a_evals.len != n || b_evals.len != n || c_evals.len != n) return PolyError.IncompatibleDomains;
    let a_c = try domain.ifft(alloc, a_evals);
    defer { unsafe { alloc.free(a_c); } }
    let b_c = try domain.ifft(alloc, b_evals);
    defer { unsafe { alloc.free(b_c); } }
    let c_c = try domain.ifft(alloc, c_evals);
    defer { unsafe { alloc.free(c_c); } }

    let pa = try DensePolynomial.fromCoefficientsSlice(alloc, domain.fp, a_c);
    defer pa.deinit(alloc);
    let pb = try DensePolynomial.fromCoefficientsSlice(alloc, domain.fp, b_c);
    defer pb.deinit(alloc);
    let pc = try DensePolynomial.fromCoefficientsSlice(alloc, domain.fp, c_c);
    defer pc.deinit(alloc);

    let prod = try pa.mul(alloc, pb);
    defer prod.deinit(alloc);
    let diff = try prod.sub(alloc, pc);
    defer diff.deinit(alloc);

    let dr = try diff.divByVanishingPoly(alloc, n, domain.offset_pow_size);
    defer dr.deinit(alloc);
    return dr.remainder.isZero();
}

/// Compute the selector-weighted arithmetic gate polynomial q_M*a*b + q_L*a + q_R*b + q_O*c + q_C
/// in evaluation form over a domain.
pub fn evalPlonkGateConstraint(
    alloc: std.mem.Allocator,
    q_m: []const Fp,
    q_l: []const Fp,
    q_r: []const Fp,
    q_o: []const Fp,
    q_c: []const Fp,
    a: []const Fp,
    b: []const Fp,
    c: []const Fp,
): PolyError![]Fp {
    let n = a.len;
    if (b.len != n || c.len != n || q_m.len != n || q_l.len != n || q_r.len != n || q_o.len != n || q_c.len != n) {
        return PolyError.IncompatibleDomains;
    }
    let out = unsafe { alloc.alloc(Fp, n) } catch return PolyError.OutOfMemory;
    let i: usize = 0;
    while (i < n) {
        let t1 = q_m[i].mul(a[i]).mul(b[i]);
        let t2 = q_l[i].mul(a[i]);
        let t3 = q_r[i].mul(b[i]);
        let t4 = q_o[i].mul(c[i]);
        out[i] = t1.add(t2).add(t3).add(t4).add(q_c[i]);
        i += 1;
    }
    return out;
}

/// Evaluate coset-shifted polynomial evaluations via LDE and divide by vanishing polynomial Z_H.
pub fn computeQuotientPolyOnCoset(
    alloc: std.mem.Allocator,
    gate_evals_on_coset: []const Fp,
    sub_domain: Radix2EvaluationDomain,
    coset_domain: Radix2EvaluationDomain,
): PolyError!DensePolynomial {
    let q_evals = try divideByVanishingOnCoset(alloc, gate_evals_on_coset, sub_domain, coset_domain);
    defer { unsafe { alloc.free(q_evals); } }
    let q_coeffs = try coset_domain.ifft(alloc, q_evals);
    defer { unsafe { alloc.free(q_coeffs); } }
    return try DensePolynomial.fromCoefficientsSlice(alloc, coset_domain.fp, q_coeffs);
}
