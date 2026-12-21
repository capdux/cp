// packages/ark-poly/src/univariate_dense.cp
// Ported from ark-poly@0.6.0 `src/polynomial/univariate/dense.rs`
// Dense univariate polynomials over prime fields Fp:
// - Construction, degree, normalization, Horner evaluation, multi-point evaluation
// - Addition, subtraction, negation, scaling, schoolbook & FFT multiplication
// - Long division with quotient & remainder, division by vanishing polynomial X^n - c
// - Formal derivative, integral, Euclidean GCD & Extended GCD, composition, Lagrange interpolation

import { U256, FpConfig, Fp, FieldError, batchInversion } from "ark-ec";
import { PolyError, Radix2EvaluationDomain } from "./domain_radix2.cp";

pub struct DivRemResult {
    quotient: DensePolynomial;
    remainder: DensePolynomial;

    pub fn deinit(alloc: std.mem.Allocator) {
        _.quotient.deinit(alloc);
        _.remainder.deinit(alloc);
    }
}

pub struct ExtendedGcdResult {
    gcd: DensePolynomial;
    s: DensePolynomial;
    t: DensePolynomial;

    pub fn deinit(alloc: std.mem.Allocator) {
        _.gcd.deinit(alloc);
        _.s.deinit(alloc);
        _.t.deinit(alloc);
    }
}

/// Dense univariate polynomial sum_{i=0}^{d} coeffs[i] * x^i with no trailing zeros.
pub struct DensePolynomial {
    fp: *const FpConfig;
    coeffs: []Fp;

    pub static fn zero(alloc: std.mem.Allocator, fp: *const FpConfig): PolyError!DensePolynomial {
        let empty = unsafe { alloc.alloc(Fp, 0) } catch return PolyError.OutOfMemory;
        return DensePolynomial { fp: fp, coeffs: empty };
    }

    pub static fn constant(alloc: std.mem.Allocator, c: Fp): PolyError!DensePolynomial {
        if (c.isZero()) return try DensePolynomial.zero(alloc, c.cfg);
        let arr = unsafe { alloc.alloc(Fp, 1) } catch return PolyError.OutOfMemory;
        arr[0] = c;
        return DensePolynomial { fp: c.cfg, coeffs: arr };
    }

    pub static fn fromCoefficientsSlice(
        alloc: std.mem.Allocator,
        fp: *const FpConfig,
        coeffs: []const Fp,
    ): PolyError!DensePolynomial {
        let len = coeffs.len;
        while (len > 0 && coeffs[len - 1].isZero()) {
            len -= 1;
        }
        let buf = unsafe { alloc.alloc(Fp, len) } catch return PolyError.OutOfMemory;
        let i: usize = 0;
        while (i < len) {
            buf[i] = coeffs[i];
            i += 1;
        }
        return DensePolynomial { fp: fp, coeffs: buf };
    }

    /// Construct linear polynomial (x - root).
    pub static fn linear(alloc: std.mem.Allocator, root: Fp): PolyError!DensePolynomial {
        let arr = unsafe { alloc.alloc(Fp, 2) } catch return PolyError.OutOfMemory;
        arr[0] = root.neg();
        arr[1] = Fp.one(root.cfg);
        return DensePolynomial { fp: root.cfg, coeffs: arr };
    }

    /// Construct vanishing polynomial X^n - c.
    pub static fn vanishing(alloc: std.mem.Allocator, fp: *const FpConfig, n: usize, c: Fp): PolyError!DensePolynomial {
        let arr = unsafe { alloc.alloc(Fp, n + 1) } catch return PolyError.OutOfMemory;
        let i: usize = 0;
        while (i <= n) {
            arr[i] = Fp.zero(fp);
            i += 1;
        }
        arr[0] = c.neg();
        arr[n] = Fp.one(fp);
        return DensePolynomial { fp: fp, coeffs: arr };
    }

    pub fn deinit(alloc: std.mem.Allocator) {
        unsafe { alloc.free(_.coeffs); }
    }

    pub fn clone(alloc: std.mem.Allocator): PolyError!DensePolynomial {
        return try DensePolynomial.fromCoefficientsSlice(alloc, _.fp, _.coeffs);
    }

    pub fn isZero(): bool {
        return _.coeffs.len == 0;
    }

    pub fn degree(): usize {
        if (_.coeffs.len == 0) return 0;
        return _.coeffs.len - 1;
    }

    pub fn leadingCoeff(): Fp {
        if (_.coeffs.len == 0) return Fp.zero(_.fp);
        return _.coeffs[_.coeffs.len - 1];
    }

    pub fn coeffAt(idx: usize): Fp {
        if (idx >= _.coeffs.len) return Fp.zero(_.fp);
        return _.coeffs[idx];
    }

    pub fn eq(other: DensePolynomial): bool {
        if (_.coeffs.len != other.coeffs.len) return false;
        let i: usize = 0;
        while (i < _.coeffs.len) {
            if (!_.coeffs[i].eq(other.coeffs[i])) return false;
            i += 1;
        }
        return true;
    }

    /// Evaluate polynomial at `point` using Horner's rule.
    pub fn evaluate(point: Fp): Fp {
        if (_.coeffs.len == 0) return Fp.zero(_.fp);
        if (point.isZero()) return _.coeffs[0];
        let acc = Fp.zero(_.fp);
        let i: usize = _.coeffs.len;
        while (i > 0) {
            i -= 1;
            acc = acc.mul(point).add(_.coeffs[i]);
        }
        return acc;
    }

    pub fn evaluateBatch(alloc: std.mem.Allocator, points: []const Fp): PolyError![]Fp {
        let out = unsafe { alloc.alloc(Fp, points.len) } catch return PolyError.OutOfMemory;
        let i: usize = 0;
        while (i < points.len) {
            out[i] = _.evaluate(points[i]);
            i += 1;
        }
        return out;
    }

    pub fn neg(alloc: std.mem.Allocator): PolyError!DensePolynomial {
        let buf = unsafe { alloc.alloc(Fp, _.coeffs.len) } catch return PolyError.OutOfMemory;
        let i: usize = 0;
        while (i < _.coeffs.len) {
            buf[i] = _.coeffs[i].neg();
            i += 1;
        }
        return DensePolynomial { fp: _.fp, coeffs: buf };
    }

    pub fn scale(alloc: std.mem.Allocator, s: Fp): PolyError!DensePolynomial {
        if (s.isZero() || _.isZero()) return try DensePolynomial.zero(alloc, _.fp);
        let buf = unsafe { alloc.alloc(Fp, _.coeffs.len) } catch return PolyError.OutOfMemory;
        let i: usize = 0;
        while (i < _.coeffs.len) {
            buf[i] = _.coeffs[i].mul(s);
            i += 1;
        }
        return DensePolynomial { fp: _.fp, coeffs: buf };
    }

    pub fn add(alloc: std.mem.Allocator, other: DensePolynomial): PolyError!DensePolynomial {
        let max_len = _.coeffs.len;
        if (other.coeffs.len > max_len) max_len = other.coeffs.len;
        let raw = unsafe { alloc.alloc(Fp, max_len) } catch return PolyError.OutOfMemory;
        defer { unsafe { alloc.free(raw); } }
        let i: usize = 0;
        while (i < max_len) {
            raw[i] = _.coeffAt(i).add(other.coeffAt(i));
            i += 1;
        }
        return try DensePolynomial.fromCoefficientsSlice(alloc, _.fp, raw);
    }

    pub fn sub(alloc: std.mem.Allocator, other: DensePolynomial): PolyError!DensePolynomial {
        let max_len = _.coeffs.len;
        if (other.coeffs.len > max_len) max_len = other.coeffs.len;
        let raw = unsafe { alloc.alloc(Fp, max_len) } catch return PolyError.OutOfMemory;
        defer { unsafe { alloc.free(raw); } }
        let i: usize = 0;
        while (i < max_len) {
            raw[i] = _.coeffAt(i).sub(other.coeffAt(i));
            i += 1;
        }
        return try DensePolynomial.fromCoefficientsSlice(alloc, _.fp, raw);
    }

    /// Schoolbook O(d1 * d2) multiplication.
    pub fn mulNaive(alloc: std.mem.Allocator, other: DensePolynomial): PolyError!DensePolynomial {
        if (_.isZero() || other.isZero()) return try DensePolynomial.zero(alloc, _.fp);
        let res_len = _.coeffs.len + other.coeffs.len - 1;
        let raw = unsafe { alloc.alloc(Fp, res_len) } catch return PolyError.OutOfMemory;
        defer { unsafe { alloc.free(raw); } }
        let i: usize = 0;
        while (i < res_len) {
            raw[i] = Fp.zero(_.fp);
            i += 1;
        }
        i = 0;
        while (i < _.coeffs.len) {
            let j: usize = 0;
            while (j < other.coeffs.len) {
                raw[i + j] = raw[i + j].add(_.coeffs[i].mul(other.coeffs[j]));
                j += 1;
            }
            i += 1;
        }
        return try DensePolynomial.fromCoefficientsSlice(alloc, _.fp, raw);
    }

    /// FFT-accelerated O(n log n) multiplication using Radix2EvaluationDomain.
    pub fn mulFft(alloc: std.mem.Allocator, other: DensePolynomial): PolyError!DensePolynomial {
        if (_.isZero() || other.isZero()) return try DensePolynomial.zero(alloc, _.fp);
        let res_len = _.coeffs.len + other.coeffs.len - 1;
        let dom = try Radix2EvaluationDomain.new(_.fp, res_len);
        let eval_a = try dom.fft(alloc, _.coeffs);
        defer { unsafe { alloc.free(eval_a); } }
        let eval_b = try dom.fft(alloc, other.coeffs);
        defer { unsafe { alloc.free(eval_b); } }
        let i: usize = 0;
        while (i < eval_a.len) {
            eval_a[i] = eval_a[i].mul(eval_b[i]);
            i += 1;
        }
        let prod_coeffs = try dom.ifft(alloc, eval_a);
        defer { unsafe { alloc.free(prod_coeffs); } }
        return try DensePolynomial.fromCoefficientsSlice(alloc, _.fp, prod_coeffs);
    }

    /// Automatic multiplication: uses naive below degree threshold 32, FFT above when domain exists.
    pub fn mul(alloc: std.mem.Allocator, other: DensePolynomial): PolyError!DensePolynomial {
        if (_.isZero() || other.isZero()) return try DensePolynomial.zero(alloc, _.fp);
        if (_.coeffs.len < 32 || other.coeffs.len < 32) {
            return try _.mulNaive(alloc, other);
        }
        return _.mulFft(alloc, other) catch {
            return try _.mulNaive(alloc, other);
        };
    }

    /// Euclidean polynomial long division: self = quotient * divisor + remainder with deg(remainder) < deg(divisor).
    pub fn divRem(alloc: std.mem.Allocator, divisor: DensePolynomial): PolyError!DivRemResult {
        if (divisor.isZero()) return PolyError.DivisionByZero;
        if (_.isZero() || _.degree() < divisor.degree()) {
            let q = try DensePolynomial.zero(alloc, _.fp);
            let r = try _.clone(alloc);
            return DivRemResult { quotient: q, remainder: r };
        }

        let rem = unsafe { alloc.alloc(Fp, _.coeffs.len) } catch return PolyError.OutOfMemory;
        defer { unsafe { alloc.free(rem); } }
        let i: usize = 0;
        while (i < _.coeffs.len) {
            rem[i] = _.coeffs[i];
            i += 1;
        }
        let q_len = _.degree() - divisor.degree() + 1;
        let quot = unsafe { alloc.alloc(Fp, q_len) } catch return PolyError.OutOfMemory;
        defer { unsafe { alloc.free(quot); } }
        i = 0;
        while (i < q_len) {
            quot[i] = Fp.zero(_.fp);
            i += 1;
        }

        let div_deg = divisor.degree();
        let lead_inv = divisor.leadingCoeff().inverse() catch return PolyError.FieldFailure;

        let cur_deg = _.degree();
        while (true) {
            let coeff = rem[cur_deg];
            if (!coeff.isZero()) {
                let q_idx = cur_deg - div_deg;
                let factor = coeff.mul(lead_inv);
                quot[q_idx] = factor;
                let j: usize = 0;
                while (j <= div_deg) {
                    rem[q_idx + j] = rem[q_idx + j].sub(factor.mul(divisor.coeffs[j]));
                    j += 1;
                }
            }
            if (cur_deg == div_deg) break;
            cur_deg -= 1;
        }

        let q_poly = try DensePolynomial.fromCoefficientsSlice(alloc, _.fp, quot);
        let r_poly = DensePolynomial.fromCoefficientsSlice(alloc, _.fp, rem) catch {
            q_poly.deinit(alloc);
            return PolyError.OutOfMemory;
        };
        return DivRemResult { quotient: q_poly, remainder: r_poly };
    }

    /// Fast division by vanishing polynomial Z_H(X) = X^n - c in O(deg) field ops.
    pub fn divByVanishingPoly(alloc: std.mem.Allocator, domain_size: usize, offset_pow_n: Fp): PolyError!DivRemResult {
        if (domain_size == 0) return PolyError.DivisionByZero;
        if (_.isZero() || _.degree() < domain_size) {
            let q = try DensePolynomial.zero(alloc, _.fp);
            let r = try _.clone(alloc);
            return DivRemResult { quotient: q, remainder: r };
        }
        let rem = unsafe { alloc.alloc(Fp, _.coeffs.len) } catch return PolyError.OutOfMemory;
        defer { unsafe { alloc.free(rem); } }
        let i: usize = 0;
        while (i < _.coeffs.len) {
            rem[i] = _.coeffs[i];
            i += 1;
        }
        let q_len = _.coeffs.len - domain_size;
        let quot = unsafe { alloc.alloc(Fp, q_len) } catch return PolyError.OutOfMemory;
        defer { unsafe { alloc.free(quot); } }

        let k: usize = q_len;
        while (k > 0) {
            k -= 1;
            let c = rem[k + domain_size];
            quot[k] = c;
            rem[k + domain_size] = Fp.zero(_.fp);
            rem[k] = rem[k].add(c.mul(offset_pow_n));
        }
        let q_poly = try DensePolynomial.fromCoefficientsSlice(alloc, _.fp, quot);
        let r_poly = DensePolynomial.fromCoefficientsSlice(alloc, _.fp, rem[0..domain_size]) catch {
            q_poly.deinit(alloc);
            return PolyError.OutOfMemory;
        };
        return DivRemResult { quotient: q_poly, remainder: r_poly };
    }

    /// Formal derivative: d/dx sum c_i x^i = sum (i * c_i) x^{i-1}.
    pub fn derivative(alloc: std.mem.Allocator): PolyError!DensePolynomial {
        if (_.coeffs.len <= 1) return try DensePolynomial.zero(alloc, _.fp);
        let raw = unsafe { alloc.alloc(Fp, _.coeffs.len - 1) } catch return PolyError.OutOfMemory;
        defer { unsafe { alloc.free(raw); } }
        let i: usize = 1;
        while (i < _.coeffs.len) {
            raw[i - 1] = _.coeffs[i].mul(Fp.fromU64(_.fp, @intCast(i)));
            i += 1;
        }
        return try DensePolynomial.fromCoefficientsSlice(alloc, _.fp, raw);
    }

    /// Formal indefinite integral (constant term = 0): int sum c_i x^i dx = sum (c_i / (i+1)) x^{i+1}.
    pub fn integral(alloc: std.mem.Allocator): PolyError!DensePolynomial {
        if (_.isZero()) return try DensePolynomial.zero(alloc, _.fp);
        let raw = unsafe { alloc.alloc(Fp, _.coeffs.len + 1) } catch return PolyError.OutOfMemory;
        defer { unsafe { alloc.free(raw); } }
        raw[0] = Fp.zero(_.fp);
        let i: usize = 0;
        while (i < _.coeffs.len) {
            let inv = Fp.fromU64(_.fp, @intCast(i + 1)).inverse() catch return PolyError.FieldFailure;
            raw[i + 1] = _.coeffs[i].mul(inv);
            i += 1;
        }
        return try DensePolynomial.fromCoefficientsSlice(alloc, _.fp, raw);
    }

    /// Normalize to monic polynomial (leading coefficient = 1).
    pub fn makeMonic(alloc: std.mem.Allocator): PolyError!DensePolynomial {
        if (_.isZero()) return try DensePolynomial.zero(alloc, _.fp);
        let inv = _.leadingCoeff().inverse() catch return PolyError.FieldFailure;
        return try _.scale(alloc, inv);
    }

    /// Monic Euclidean GCD of two univariate polynomials.
    pub static fn gcd(alloc: std.mem.Allocator, a: DensePolynomial, b: DensePolynomial): PolyError!DensePolynomial {
        let r0 = try a.clone(alloc);
        let r1 = b.clone(alloc) catch {
            r0.deinit(alloc);
            return PolyError.OutOfMemory;
        };
        while (!r1.isZero()) {
            let dr = r0.divRem(alloc, r1) catch {
                r0.deinit(alloc);
                r1.deinit(alloc);
                return PolyError.FieldFailure;
            };
            dr.quotient.deinit(alloc);
            r0.deinit(alloc);
            r0 = r1;
            r1 = dr.remainder;
        }
        r1.deinit(alloc);
        let monic = r0.makeMonic(alloc) catch {
            r0.deinit(alloc);
            return PolyError.FieldFailure;
        };
        r0.deinit(alloc);
        return monic;
    }

    /// Polynomial composition f(g(x)) via Horner's method.
    pub fn compose(alloc: std.mem.Allocator, g: DensePolynomial): PolyError!DensePolynomial {
        if (_.isZero()) return try DensePolynomial.zero(alloc, _.fp);
        let acc = try DensePolynomial.zero(alloc, _.fp);
        let i: usize = _.coeffs.len;
        while (i > 0) {
            i -= 1;
            let mul_g = acc.mul(alloc, g) catch {
                acc.deinit(alloc);
                return PolyError.OutOfMemory;
            };
            acc.deinit(alloc);
            let c_poly = DensePolynomial.constant(alloc, _.coeffs[i]) catch {
                mul_g.deinit(alloc);
                return PolyError.OutOfMemory;
            };
            let next = mul_g.add(alloc, c_poly) catch {
                mul_g.deinit(alloc);
                c_poly.deinit(alloc);
                return PolyError.OutOfMemory;
            };
            mul_g.deinit(alloc);
            c_poly.deinit(alloc);
            acc = next;
        }
        return acc;
    }

    /// Shift polynomial f(x) -> f(c * x) by multiplying coeff[i] by c^i.
    pub fn shiftByScalar(alloc: std.mem.Allocator, c: Fp): PolyError!DensePolynomial {
        let buf = unsafe { alloc.alloc(Fp, _.coeffs.len) } catch return PolyError.OutOfMemory;
        defer { unsafe { alloc.free(buf); } }
        let cur = Fp.one(_.fp);
        let i: usize = 0;
        while (i < _.coeffs.len) {
            buf[i] = _.coeffs[i].mul(cur);
            cur = cur.mul(c);
            i += 1;
        }
        return try DensePolynomial.fromCoefficientsSlice(alloc, _.fp, buf);
    }

    /// Construct the unique monic polynomial with given roots: prod_i (x - roots[i]).
    pub static fn fromRoots(alloc: std.mem.Allocator, fp: *const FpConfig, roots: []const Fp): PolyError!DensePolynomial {
        let acc = try DensePolynomial.constant(alloc, Fp.one(fp));
        let i: usize = 0;
        while (i < roots.len) {
            let lin = DensePolynomial.linear(alloc, roots[i]) catch {
                acc.deinit(alloc);
                return PolyError.OutOfMemory;
            };
            let next = acc.mul(alloc, lin) catch {
                acc.deinit(alloc);
                lin.deinit(alloc);
                return PolyError.OutOfMemory;
            };
            acc.deinit(alloc);
            lin.deinit(alloc);
            acc = next;
            i += 1;
        }
        return acc;
    }

    /// Lagrange interpolation through arbitrary distinct (xs[i], ys[i]) pairs in O(n^2).
    pub static fn lagrangeInterpolate(
        alloc: std.mem.Allocator,
        fp: *const FpConfig,
        xs: []const Fp,
        ys: []const Fp,
    ): PolyError!DensePolynomial {
        if (xs.len != ys.len) return PolyError.InvalidPointLength;
        let n = xs.len;
        if (n == 0) return try DensePolynomial.zero(alloc, fp);

        let acc = try DensePolynomial.zero(alloc, fp);
        let i: usize = 0;
        while (i < n) {
            if (!ys[i].isZero()) {
                let basis = DensePolynomial.constant(alloc, Fp.one(fp)) catch {
                    acc.deinit(alloc);
                    return PolyError.OutOfMemory;
                };
                let denom = Fp.one(fp);
                let j: usize = 0;
                while (j < n) {
                    if (j != i) {
                        let lin = DensePolynomial.linear(alloc, xs[j]) catch {
                            basis.deinit(alloc);
                            acc.deinit(alloc);
                            return PolyError.OutOfMemory;
                        };
                        let next_b = basis.mul(alloc, lin) catch {
                            basis.deinit(alloc);
                            lin.deinit(alloc);
                            acc.deinit(alloc);
                            return PolyError.OutOfMemory;
                        };
                        basis.deinit(alloc);
                        lin.deinit(alloc);
                        basis = next_b;
                        denom = denom.mul(xs[i].sub(xs[j]));
                    }
                    j += 1;
                }
                let denom_inv = denom.inverse() catch {
                    basis.deinit(alloc);
                    acc.deinit(alloc);
                    return PolyError.FieldFailure;
                };
                let scaled = basis.scale(alloc, ys[i].mul(denom_inv)) catch {
                    basis.deinit(alloc);
                    acc.deinit(alloc);
                    return PolyError.OutOfMemory;
                };
                basis.deinit(alloc);
                let next_acc = acc.add(alloc, scaled) catch {
                    scaled.deinit(alloc);
                    acc.deinit(alloc);
                    return PolyError.OutOfMemory;
                };
                scaled.deinit(alloc);
                acc.deinit(alloc);
                acc = next_acc;
            }
            i += 1;
        }
        return acc;
    }
}
