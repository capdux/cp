// packages/ark-poly/src/domain_fft_ext.cp
// Extended FFT & Evaluation Domain operations for ark-poly@0.6.0:
// - `FftPlan` with precomputed twiddle factors for repeated fast radix-2 transforms
// - Low-Degree Extension (LDE) blowup for STARKs/FRI
// - Coset vanishing polynomial division in evaluation form
// - Polynomial multiplication in evaluation form & Lagrange commitment folding

import { FpConfig, Fp, batchInversion } from "ark-ec";
import { PolyError, Radix2EvaluationDomain, derange, log2Exact, distributePowers, distributePowersAndMulByConst } from "./domain_radix2.cp";
import { DensePolynomial } from "./univariate_dense.cp";
import { Evaluations } from "./univariate_sparse.cp";

/// Precomputed radix-2 FFT twiddle table for repeated transforms of a fixed size `N = 2^k`.
pub struct FftPlan {
    domain: Radix2EvaluationDomain;
    twiddles_fwd: []Fp;
    twiddles_inv: []Fp;

    pub static fn init(alloc: std.mem.Allocator, domain: Radix2EvaluationDomain): PolyError!FftPlan {
        let n = domain.domainSize();
        let half = n >> 1;
        if (half == 0) {
            let e1 = unsafe { alloc.alloc(Fp, 0) } catch return PolyError.OutOfMemory;
            let e2 = unsafe { alloc.alloc(Fp, 0) } catch {
                unsafe { alloc.free(e1); }
                return PolyError.OutOfMemory;
            };
            return FftPlan { domain: domain, twiddles_fwd: e1, twiddles_inv: e2 };
        }
        let fwd = unsafe { alloc.alloc(Fp, half) } catch return PolyError.OutOfMemory;
        let inv = unsafe { alloc.alloc(Fp, half) } catch {
            unsafe { alloc.free(fwd); }
            return PolyError.OutOfMemory;
        };
        let cur_f = Fp.one(domain.fp);
        let cur_i = Fp.one(domain.fp);
        let i: usize = 0;
        while (i < half) {
            fwd[i] = cur_f;
            inv[i] = cur_i;
            cur_f = cur_f.mul(domain.group_gen);
            cur_i = cur_i.mul(domain.group_gen_inv);
            i += 1;
        }
        return FftPlan { domain: domain, twiddles_fwd: fwd, twiddles_inv: inv };
    }

    pub fn deinit(alloc: std.mem.Allocator) {
        unsafe { alloc.free(_.twiddles_fwd); }
        unsafe { alloc.free(_.twiddles_inv); }
    }

    fn executeWithTwiddles(a: []Fp, twiddles: []const Fp) {
        let n = a.len;
        if (n <= 1) return;
        derange(a, log2Exact(n));
        let m: usize = 2;
        while (m <= n) {
            let half = m >> 1;
            let stride = n / m;
            let k: usize = 0;
            while (k < n) {
                let j: usize = 0;
                while (j < half) {
                    let w = twiddles[j * stride];
                    let t_val = w.mul(a[k + j + half]);
                    let u_val = a[k + j];
                    a[k + j] = u_val.add(t_val);
                    a[k + j + half] = u_val.sub(t_val);
                    j += 1;
                }
                k += m;
            }
            m <<= 1;
        }
    }

    pub fn fftInPlace(buf: []Fp): PolyError!void {
        if (buf.len != _.domain.domainSize()) return PolyError.InvalidDomainSize;
        if (!_.domain.offset.isOne()) {
            distributePowers(buf, _.domain.offset);
        }
        _.executeWithTwiddles(buf, _.twiddles_fwd);
    }

    pub fn ifftInPlace(buf: []Fp): PolyError!void {
        if (buf.len != _.domain.domainSize()) return PolyError.InvalidDomainSize;
        _.executeWithTwiddles(buf, _.twiddles_inv);
        if (!_.domain.offset.isOne()) {
            distributePowersAndMulByConst(buf, _.domain.offset_inv, _.domain.size_inv);
        } else {
            let i: usize = 0;
            while (i < buf.len) {
                buf[i] = buf[i].mul(_.domain.size_inv);
                i += 1;
            }
        }
    }
}

/// Low-Degree Extension (LDE): given evaluations over `src_domain`, interpolate and evaluate over
/// a larger (optionally coset-shifted) `dst_domain` of size `blowup * src_domain.size`.
pub fn lowDegreeExtend(
    alloc: std.mem.Allocator,
    src_evals: []const Fp,
    src_domain: Radix2EvaluationDomain,
    dst_domain: Radix2EvaluationDomain,
): PolyError![]Fp {
    if (dst_domain.domainSize() < src_domain.domainSize()) return PolyError.InvalidDomainSize;
    let coeffs = try src_domain.ifft(alloc, src_evals);
    defer { unsafe { alloc.free(coeffs); } }
    return try dst_domain.fft(alloc, coeffs);
}

/// Compute quotient evaluations q(x) = p(x) / Z_H(x) directly on a disjoint coset `coset_domain`
/// where Z_H(x) = x^{|H|} - 1 is non-zero everywhere on the coset!
pub fn divideByVanishingOnCoset(
    alloc: std.mem.Allocator,
    poly_evals_on_coset: []const Fp,
    sub_domain: Radix2EvaluationDomain,
    coset_domain: Radix2EvaluationDomain,
): PolyError![]Fp {
    let n = coset_domain.domainSize();
    if (poly_evals_on_coset.len != n) return PolyError.IncompatibleDomains;

    let z_vals = unsafe { alloc.alloc(Fp, n) } catch return PolyError.OutOfMemory;
    defer { unsafe { alloc.free(z_vals); } }

    let cur = coset_domain.offset;
    let i: usize = 0;
    while (i < n) {
        let z = sub_domain.evaluateVanishingPolynomial(cur);
        if (z.isZero()) return PolyError.DivisionByZero;
        z_vals[i] = z;
        cur = cur.mul(coset_domain.group_gen);
        i += 1;
    }
    batchInversion(alloc, z_vals) catch return PolyError.FieldFailure;

    let out = unsafe { alloc.alloc(Fp, n) } catch return PolyError.OutOfMemory;
    i = 0;
    while (i < n) {
        out[i] = poly_evals_on_coset[i].mul(z_vals[i]);
        i += 1;
    }
    return out;
}

/// Multiply two polynomials given by their evaluations on `domain` by extending to a 2x domain.
pub fn mulEvaluationsExtended(
    alloc: std.mem.Allocator,
    a_evals: []const Fp,
    b_evals: []const Fp,
    domain: Radix2EvaluationDomain,
): PolyError!DensePolynomial {
    let n = domain.domainSize();
    if (a_evals.len != n || b_evals.len != n) return PolyError.IncompatibleDomains;
    let ext_domain = try Radix2EvaluationDomain.new(domain.fp, n * 2);
    let a_ext = try lowDegreeExtend(alloc, a_evals, domain, ext_domain);
    defer { unsafe { alloc.free(a_ext); } }
    let b_ext = try lowDegreeExtend(alloc, b_evals, domain, ext_domain);
    defer { unsafe { alloc.free(b_ext); } }
    let i: usize = 0;
    while (i < a_ext.len) {
        a_ext[i] = a_ext[i].mul(b_ext[i]);
        i += 1;
    }
    let coeffs = try ext_domain.ifft(alloc, a_ext);
    defer { unsafe { alloc.free(coeffs); } }
    return try DensePolynomial.fromCoefficientsSlice(alloc, domain.fp, coeffs);
}

/// Evaluate a linear combination sum_k alpha^k * polys[k] in evaluation form.
pub fn batchLinearCombinationEvals(
    alloc: std.mem.Allocator,
    eval_slices: []const []const Fp,
    alpha: Fp,
): PolyError![]Fp {
    if (eval_slices.len == 0) {
        return unsafe { alloc.alloc(Fp, 0) } catch return PolyError.OutOfMemory;
    }
    let n = eval_slices[0].len;
    let out = unsafe { alloc.alloc(Fp, n) } catch return PolyError.OutOfMemory;
    let i: usize = 0;
    while (i < n) {
        out[i] = Fp.zero(alpha.cfg);
        i += 1;
    }
    let cur_alpha = Fp.one(alpha.cfg);
    let k: usize = 0;
    while (k < eval_slices.len) {
        if (eval_slices[k].len != n) {
            unsafe { alloc.free(out); }
            return PolyError.IncompatibleDomains;
        }
        i = 0;
        while (i < n) {
            out[i] = out[i].add(eval_slices[k][i].mul(cur_alpha));
            i += 1;
        }
        cur_alpha = cur_alpha.mul(alpha);
        k += 1;
    }
    return out;
}

/// Verify that a vector of evaluations on `domain` has degree strictly less than `max_degree`.
pub fn checkLowDegree(
    alloc: std.mem.Allocator,
    evals: []const Fp,
    domain: Radix2EvaluationDomain,
    max_degree: usize,
): PolyError!bool {
    let coeffs = try domain.ifft(alloc, evals);
    defer { unsafe { alloc.free(coeffs); } }
    let i: usize = max_degree;
    while (i < coeffs.len) {
        if (!coeffs[i].isZero()) return false;
        i += 1;
    }
    return true;
}

/// Convert a polynomial's Lagrange evaluations on a coset back to standard domain evaluations.
pub fn shiftCosetEvaluations(
    alloc: std.mem.Allocator,
    coset_evals: []const Fp,
    coset_domain: Radix2EvaluationDomain,
    target_domain: Radix2EvaluationDomain,
): PolyError![]Fp {
    let coeffs = try coset_domain.ifft(alloc, coset_evals);
    defer { unsafe { alloc.free(coeffs); } }
    return try target_domain.fft(alloc, coeffs);
}
