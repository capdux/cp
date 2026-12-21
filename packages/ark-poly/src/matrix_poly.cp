// packages/ark-poly/src/matrix_poly.cp
// Reed-Solomon coding, Berlekamp-Massey minimal polynomial synthesis, Newton divided differences,
// Vandermonde evaluation, and linear recurrence helpers built on `ark-poly@0.6.0`.

import { FpConfig, Fp, batchInversion } from "ark-ec";
import { PolyError, Radix2EvaluationDomain } from "./domain_radix2.cp";
import { DensePolynomial } from "./univariate_dense.cp";

// ============================================================================
// Newton Divided Differences Interpolation
// ============================================================================

/// Compute Newton basis coefficients `c[0..n]` such that
/// f(x) = c[0] + c[1]*(x - x_0) + c[2]*(x - x_0)*(x - x_1) + ...
pub struct NewtonPoly {
    fp: *const FpConfig;
    xs: []Fp;
    coeffs: []Fp;

    pub static fn interpolate(
        alloc: std.mem.Allocator,
        fp: *const FpConfig,
        xs: []const Fp,
        ys: []const Fp,
    ): PolyError!NewtonPoly {
        if (xs.len != ys.len) return PolyError.InvalidPointLength;
        let n = xs.len;
        let x_copy = unsafe { alloc.alloc(Fp, n) } catch return PolyError.OutOfMemory;
        let dd = unsafe { alloc.alloc(Fp, n) } catch {
            unsafe { alloc.free(x_copy); }
            return PolyError.OutOfMemory;
        };
        let i: usize = 0;
        while (i < n) {
            x_copy[i] = xs[i];
            dd[i] = ys[i];
            i += 1;
        }
        let j: usize = 1;
        while (j < n) {
            let k: usize = n;
            while (k > j) {
                k -= 1;
                let denom = x_copy[k].sub(x_copy[k - j]);
                let denom_inv = denom.inverse() catch {
                    unsafe { alloc.free(x_copy); }
                    unsafe { alloc.free(dd); }
                    return PolyError.FieldFailure;
                };
                dd[k] = dd[k].sub(dd[k - 1]).mul(denom_inv);
            }
            j += 1;
        }
        return NewtonPoly { fp: fp, xs: x_copy, coeffs: dd };
    }

    pub fn deinit(alloc: std.mem.Allocator) {
        unsafe { alloc.free(_.xs); }
        unsafe { alloc.free(_.coeffs); }
    }

    /// Evaluate Newton polynomial at `tau` in O(n) via nested Horner form.
    pub fn evaluate(tau: Fp): Fp {
        if (_.coeffs.len == 0) return Fp.zero(_.fp);
        let acc = _.coeffs[_.coeffs.len - 1];
        let i: usize = _.coeffs.len - 1;
        while (i > 0) {
            i -= 1;
            acc = acc.mul(tau.sub(_.xs[i])).add(_.coeffs[i]);
        }
        return acc;
    }

    /// Convert Newton form into standard monomial `DensePolynomial`.
    pub fn toDense(alloc: std.mem.Allocator): PolyError!DensePolynomial {
        if (_.coeffs.len == 0) return try DensePolynomial.zero(alloc, _.fp);
        let acc = try DensePolynomial.constant(alloc, _.coeffs[_.coeffs.len - 1]);
        let i: usize = _.coeffs.len - 1;
        while (i > 0) {
            i -= 1;
            let lin = DensePolynomial.linear(alloc, _.xs[i]) catch {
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
            let c_poly = DensePolynomial.constant(alloc, _.coeffs[i]) catch {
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
}

// ============================================================================
// Berlekamp-Massey Algorithm (Shortest LFSR / Connection Polynomial over Fp)
// ============================================================================

/// Given a field sequence `seq[0..n]`, compute the minimal connection polynomial C(x)
/// such that sum_{j=0}^{L} C_j * seq[i - j] == 0 for all i >= L, with C_0 = 1.
pub fn berlekampMassey(
    alloc: std.mem.Allocator,
    fp: *const FpConfig,
    seq: []const Fp,
): PolyError!DensePolynomial {
    let n = seq.len;
    if (n == 0) return try DensePolynomial.constant(alloc, Fp.one(fp));

    let one = Fp.one(fp);
    let zero = Fp.zero(fp);

    let c_arr = unsafe { alloc.alloc(Fp, n + 1) } catch return PolyError.OutOfMemory;
    defer { unsafe { alloc.free(c_arr); } }
    let b_arr = unsafe { alloc.alloc(Fp, n + 1) } catch return PolyError.OutOfMemory;
    defer { unsafe { alloc.free(b_arr); } }
    let t_arr = unsafe { alloc.alloc(Fp, n + 1) } catch return PolyError.OutOfMemory;
    defer { unsafe { alloc.free(t_arr); } }

    let i: usize = 0;
    while (i <= n) {
        c_arr[i] = zero;
        b_arr[i] = zero;
        t_arr[i] = zero;
        i += 1;
    }
    c_arr[0] = one;
    b_arr[0] = one;

    let l_len: usize = 0;
    let m_shift: usize = 1;
    let b_disc = one;

    let step: usize = 0;
    while (step < n) {
        let d = seq[step];
        let j: usize = 1;
        while (j <= l_len) {
            d = d.add(c_arr[j].mul(seq[step - j]));
            j += 1;
        }
        if (d.isZero()) {
            m_shift += 1;
        } else {
            let b_inv = b_disc.inverse() catch return PolyError.FieldFailure;
            let coef = d.mul(b_inv);
            let k: usize = 0;
            while (k <= n) {
                t_arr[k] = c_arr[k];
                k += 1;
            }
            k = 0;
            while (k + m_shift <= n) {
                c_arr[k + m_shift] = c_arr[k + m_shift].sub(coef.mul(b_arr[k]));
                k += 1;
            }
            if (2 * l_len <= step) {
                l_len = step + 1 - l_len;
                k = 0;
                while (k <= n) {
                    b_arr[k] = t_arr[k];
                    k += 1;
                }
                b_disc = d;
                m_shift = 1;
            } else {
                m_shift += 1;
            }
        }
        step += 1;
    }

    return try DensePolynomial.fromCoefficientsSlice(alloc, fp, c_arr[0 .. l_len + 1]);
}

// ============================================================================
// Reed-Solomon Encoding, Syndrome Computation, and Erasure Recovery
// ============================================================================

/// Encode a message vector of length `k <= domain.size` into a Reed-Solomon codeword
/// of length `domain.size` via Radix-2 FFT.
pub fn reedSolomonEncode(
    alloc: std.mem.Allocator,
    message: []const Fp,
    domain: Radix2EvaluationDomain,
): PolyError![]Fp {
    if (message.len > domain.domainSize()) return PolyError.InvalidDomainSize;
    return try domain.fft(alloc, message);
}

/// Check whether a received codeword of length `domain.size` has degree < `msg_len`
/// (i.e., zero high-order syndromes).
pub fn reedSolomonIsValidCodeword(
    alloc: std.mem.Allocator,
    codeword: []const Fp,
    domain: Radix2EvaluationDomain,
    msg_len: usize,
): PolyError!bool {
    if (codeword.len != domain.domainSize()) return PolyError.IncompatibleDomains;
    let coeffs = try domain.ifft(alloc, codeword);
    defer { unsafe { alloc.free(coeffs); } }
    let i = msg_len;
    while (i < coeffs.len) {
        if (!coeffs[i].isZero()) return false;
        i += 1;
    }
    return true;
}

/// Recover a Reed-Solomon message polynomial of degree < `k` from any `k` non-erased
/// `(position_index, value)` pairs on `domain` using Lagrange interpolation.
pub fn reedSolomonRecoverFromErasures(
    alloc: std.mem.Allocator,
    domain: Radix2EvaluationDomain,
    known_indices: []const usize,
    known_values: []const Fp,
): PolyError!DensePolynomial {
    if (known_indices.len != known_values.len) return PolyError.InvalidPointLength;
    let xs = unsafe { alloc.alloc(Fp, known_indices.len) } catch return PolyError.OutOfMemory;
    defer { unsafe { alloc.free(xs); } }
    let i: usize = 0;
    while (i < known_indices.len) {
        xs[i] = domain.element(known_indices[i]);
        i += 1;
    }
    let newton = try NewtonPoly.interpolate(alloc, domain.fp, xs, known_values);
    defer newton.deinit(alloc);
    return try newton.toDense(alloc);
}

// ============================================================================
// Polynomial Evaluation Matrix & Inner Products
// ============================================================================

/// Multiply a Vandermonde matrix V(points) by a coefficient vector `coeffs` (direct evaluation).
pub fn vandermondeMulVec(
    alloc: std.mem.Allocator,
    fp: *const FpConfig,
    points: []const Fp,
    coeffs: []const Fp,
): PolyError![]Fp {
    let poly = try DensePolynomial.fromCoefficientsSlice(alloc, fp, coeffs);
    defer poly.deinit(alloc);
    return try poly.evaluateBatch(alloc, points);
}

/// Multiply transposed Vandermonde matrix V(points)^T by weights `ws`:
/// out[j] = sum_i ws[i] * points[i]^j for j = 0..degree_bound-1.
pub fn vandermondeTransposeMulVec(
    alloc: std.mem.Allocator,
    fp: *const FpConfig,
    points: []const Fp,
    ws: []const Fp,
    degree_bound: usize,
): PolyError![]Fp {
    if (points.len != ws.len) return PolyError.InvalidPointLength;
    let out = unsafe { alloc.alloc(Fp, degree_bound) } catch return PolyError.OutOfMemory;
    let j: usize = 0;
    while (j < degree_bound) {
        out[j] = Fp.zero(fp);
        j += 1;
    }
    let i: usize = 0;
    while (i < points.len) {
        let cur = ws[i];
        j = 0;
        while (j < degree_bound) {
            out[j] = out[j].add(cur);
            cur = cur.mul(points[i]);
            j += 1;
        }
        i += 1;
    }
    return out;
}

/// Compute power-sum moments m_k = sum_i values[i]^k for k = 0..count-1.
pub fn powerSums(
    alloc: std.mem.Allocator,
    fp: *const FpConfig,
    values: []const Fp,
    count: usize,
): PolyError![]Fp {
    let ones = unsafe { alloc.alloc(Fp, values.len) } catch return PolyError.OutOfMemory;
    defer { unsafe { alloc.free(ones); } }
    let i: usize = 0;
    while (i < values.len) {
        ones[i] = Fp.one(fp);
        i += 1;
    }
    return try vandermondeTransposeMulVec(alloc, fp, values, ones, count);
}

/// Compute polynomial inner product sum_i a[i] * b[i] (padded with zeros to shorter length).
pub fn polyDotProduct(fp: *const FpConfig, a: DensePolynomial, b: DensePolynomial): Fp {
    let min_len = a.coeffs.len;
    if (b.coeffs.len < min_len) min_len = b.coeffs.len;
    let acc = Fp.zero(fp);
    let i: usize = 0;
    while (i < min_len) {
        acc = acc.add(a.coeffs[i].mul(b.coeffs[i]));
        i += 1;
    }
    return acc;
}
