// packages/ark-poly/src/domain_radix2.cp
// Ported from ark-poly@0.6.0 `src/domain/radix2/{mod,fft}.rs` and `src/domain/utils.rs`
// Radix-2 FFT Evaluation Domain over prime fields Fp (from `ark-ec`):
// - Primitive 2^k-th root of unity computation
// - Bit-reversal permutation & Cooley-Tukey DIT / Gentleman-Sande DIF FFT & IFFT
// - Coset FFT / IFFT, Lagrange basis evaluation, vanishing polynomial division, subdomain reindexing

import { U256, FpConfig, Fp, FieldError, batchInversion } from "ark-ec";

pub err PolyError {
    DomainTooLarge,
    InvalidDomainSize,
    DivisionByZero,
    IncompatibleDomains,
    InvalidNumVars,
    InvalidPointLength,
    IndexOutOfBounds,
    FieldFailure,
    OutOfMemory,
}

/// Compute the smallest power of two >= `n` (minimum 1).
pub fn nextPowerOfTwo(n: usize): usize {
    if (n <= 1) return 1;
    let p: usize = 1;
    while (p < n) {
        p <<= 1;
    }
    return p;
}

/// Compute exact log2 of a power-of-two `n`.
pub fn log2Exact(n: usize): u32 {
    let k: u32 = 0;
    let v = n;
    while (v > 1) {
        v >>= 1;
        k += 1;
    }
    return k;
}

/// Bit-reverse `n` within `log_n` bits.
pub fn bitreverse(n: usize, log_n: u32): usize {
    let res: usize = 0;
    let v = n;
    let i: u32 = 0;
    while (i < log_n) {
        res = (res << 1) | (v & 1);
        v >>= 1;
        i += 1;
    }
    return res;
}

/// In-place bit-reversal permutation (`derange`) on a slice of length `2^log_len`.
pub fn derange(a: []Fp, log_len: u32) {
    let idx: usize = 0;
    while (idx < a.len) {
        let ridx = bitreverse(idx, log_len);
        if (idx < ridx && ridx < a.len) {
            let tmp = a[idx];
            a[idx] = a[ridx];
            a[ridx] = tmp;
        }
        idx += 1;
    }
}

/// Compute [1, base, base^2, ..., base^{size-1}] in `out`.
pub fn computePowersSerial(alloc: std.mem.Allocator, size: usize, base: Fp): PolyError![]Fp {
    let out = unsafe { alloc.alloc(Fp, size) } catch return PolyError.OutOfMemory;
    let acc = Fp.one(base.cfg);
    let i: usize = 0;
    while (i < size) {
        out[i] = acc;
        acc = acc.mul(base);
        i += 1;
    }
    return out;
}

/// Multiply each element `a[i]` by `g^i` in-place.
pub fn distributePowers(a: []Fp, g: Fp) {
    distributePowersAndMulByConst(a, g, Fp.one(g.cfg));
}

/// Multiply each element `a[i]` by `c * g^i` in-place.
pub fn distributePowersAndMulByConst(a: []Fp, g: Fp, c: Fp) {
    let cur = c;
    let i: usize = 0;
    while (i < a.len) {
        a[i] = a[i].mul(cur);
        cur = cur.mul(g);
        i += 1;
    }
}

/// Compute a primitive `2^k`-th root of unity in F_p (requires `k <= fp.two_adicity`).
pub fn getRootOfUnity2Adic(fp: *const FpConfig, log_size: u32): PolyError!Fp {
    if (log_size > fp.two_adicity) return PolyError.DomainTooLarge;
    // Two-adic root of unity omega_{2^s} = generator^trace
    let g = Fp.fromU256(fp, fp.generator);
    let omega = g.pow(fp.trace);
    let diff: u32 = fp.two_adicity - log_size;
    let i: u32 = 0;
    while (i < diff) {
        omega = omega.square();
        i += 1;
    }
    return omega;
}

/// Power-of-two evaluation domain H = { offset * omega^i : 0 <= i < size }.
pub struct Radix2EvaluationDomain {
    fp: *const FpConfig;
    size: u64;
    log_size_of_group: u32;
    size_as_field_element: Fp;
    size_inv: Fp;
    group_gen: Fp;
    group_gen_inv: Fp;
    offset: Fp;
    offset_inv: Fp;
    offset_pow_size: Fp;

    /// Construct a Radix-2 domain of size >= `num_coeffs`.
    pub static fn new(fp: *const FpConfig, num_coeffs: usize): PolyError!Radix2EvaluationDomain {
        let size = nextPowerOfTwo(num_coeffs);
        let log_size = log2Exact(size);
        let group_gen = try getRootOfUnity2Adic(fp, log_size);
        let group_gen_inv = group_gen.inverse() catch return PolyError.FieldFailure;
        let size_fe = Fp.fromU64(fp, @intCast(size));
        let size_inv = size_fe.inverse() catch return PolyError.FieldFailure;
        let one = Fp.one(fp);
        return Radix2EvaluationDomain {
            fp: fp,
            size: @intCast(size),
            log_size_of_group: log_size,
            size_as_field_element: size_fe,
            size_inv: size_inv,
            group_gen: group_gen,
            group_gen_inv: group_gen_inv,
            offset: one,
            offset_inv: one,
            offset_pow_size: one,
        };
    }

    /// Construct a coset Radix-2 domain with coset offset `offset != 0`.
    pub static fn newCoset(fp: *const FpConfig, num_coeffs: usize, offset: Fp): PolyError!Radix2EvaluationDomain {
        if (offset.isZero()) return PolyError.InvalidDomainSize;
        let dom = try Radix2EvaluationDomain.new(fp, num_coeffs);
        let offset_inv = offset.inverse() catch return PolyError.FieldFailure;
        let offset_pow = offset.powU64(dom.size);
        return Radix2EvaluationDomain {
            fp: dom.fp,
            size: dom.size,
            log_size_of_group: dom.log_size_of_group,
            size_as_field_element: dom.size_as_field_element,
            size_inv: dom.size_inv,
            group_gen: dom.group_gen,
            group_gen_inv: dom.group_gen_inv,
            offset: offset,
            offset_inv: offset_inv,
            offset_pow_size: offset_pow,
        };
    }

    pub fn getCoset(offset: Fp): PolyError!Radix2EvaluationDomain {
        if (offset.isZero()) return PolyError.InvalidDomainSize;
        let new_offset = _.offset.mul(offset);
        let offset_inv = new_offset.inverse() catch return PolyError.FieldFailure;
        return Radix2EvaluationDomain {
            fp: _.fp,
            size: _.size,
            log_size_of_group: _.log_size_of_group,
            size_as_field_element: _.size_as_field_element,
            size_inv: _.size_inv,
            group_gen: _.group_gen,
            group_gen_inv: _.group_gen_inv,
            offset: new_offset,
            offset_inv: offset_inv,
            offset_pow_size: new_offset.powU64(_.size),
        };
    }

    pub fn domainSize(): usize {
        return @intCast(_.size);
    }

    pub fn logSize(): u32 {
        return _.log_size_of_group;
    }

    pub fn element(i: usize): Fp {
        let g_i = _.group_gen.powU64(@intCast(i));
        return _.offset.mul(g_i);
    }

    pub fn elements(alloc: std.mem.Allocator): PolyError![]Fp {
        let n: usize = @intCast(_.size);
        let out = unsafe { alloc.alloc(Fp, n) } catch return PolyError.OutOfMemory;
        let cur = _.offset;
        let i: usize = 0;
        while (i < n) {
            out[i] = cur;
            cur = cur.mul(_.group_gen);
            i += 1;
        }
        return out;
    }

    /// Cooley-Tukey radix-2 decimation-in-time in-place FFT with root `omega`.
    pub fn radix2FftHelper(a: []Fp, omega: Fp) {
        let n = a.len;
        if (n <= 1) return;
        let log_n = log2Exact(n);
        derange(a, log_n);

        let m: usize = 2;
        while (m <= n) {
            let half = m >> 1;
            let step_exp: u64 = @intCast(n / m);
            let w_m = omega.powU64(step_exp);
            let k: usize = 0;
            while (k < n) {
                let w = Fp.one(_.fp);
                let j: usize = 0;
                while (j < half) {
                    let t_val = w.mul(a[k + j + half]);
                    let u_val = a[k + j];
                    a[k + j] = u_val.add(t_val);
                    a[k + j + half] = u_val.sub(t_val);
                    w = w.mul(w_m);
                    j += 1;
                }
                k += m;
            }
            m <<= 1;
        }
    }

    /// Gentleman-Sande radix-2 decimation-in-frequency in-place FFT (output in bit-reversed order).
    pub fn radix2DifHelper(a: []Fp, omega: Fp) {
        let n = a.len;
        if (n <= 1) return;
        let m = n;
        while (m >= 2) {
            let half = m >> 1;
            let step_exp: u64 = @intCast(n / m);
            let w_m = omega.powU64(step_exp);
            let k: usize = 0;
            while (k < n) {
                let w = Fp.one(_.fp);
                let j: usize = 0;
                while (j < half) {
                    let u_val = a[k + j];
                    let v_val = a[k + j + half];
                    a[k + j] = u_val.add(v_val);
                    a[k + j + half] = u_val.sub(v_val).mul(w);
                    w = w.mul(w_m);
                    j += 1;
                }
                k += m;
            }
            m >>= 1;
        }
        let log_n = log2Exact(n);
        derange(a, log_n);
    }

    /// Evaluate polynomial coefficients over this domain (allocating output of length `self.size`).
    pub fn fft(alloc: std.mem.Allocator, coeffs: []const Fp): PolyError![]Fp {
        let n: usize = @intCast(_.size);
        let buf = unsafe { alloc.alloc(Fp, n) } catch return PolyError.OutOfMemory;
        let i: usize = 0;
        while (i < n) {
            if (i < coeffs.len) {
                buf[i] = coeffs[i];
            } else {
                buf[i] = Fp.zero(_.fp);
            }
            i += 1;
        }
        if (!_.offset.isOne()) {
            distributePowers(buf, _.offset);
        }
        _.radix2FftHelper(buf, _.group_gen);
        return buf;
    }

    /// In-place FFT on a slice of exact length `self.size`.
    pub fn fftInPlace(buf: []Fp): PolyError!void {
        if (buf.len != @as(usize, @intCast(_.size))) return PolyError.InvalidDomainSize;
        if (!_.offset.isOne()) {
            distributePowers(buf, _.offset);
        }
        _.radix2FftHelper(buf, _.group_gen);
    }

    /// Interpolate evaluations over this domain back to monomial coefficients.
    pub fn ifft(alloc: std.mem.Allocator, evals: []const Fp): PolyError![]Fp {
        let n: usize = @intCast(_.size);
        let buf = unsafe { alloc.alloc(Fp, n) } catch return PolyError.OutOfMemory;
        let i: usize = 0;
        while (i < n) {
            if (i < evals.len) {
                buf[i] = evals[i];
            } else {
                buf[i] = Fp.zero(_.fp);
            }
            i += 1;
        }
        _.radix2FftHelper(buf, _.group_gen_inv);
        if (!_.offset.isOne()) {
            distributePowersAndMulByConst(buf, _.offset_inv, _.size_inv);
        } else {
            i = 0;
            while (i < n) {
                buf[i] = buf[i].mul(_.size_inv);
                i += 1;
            }
        }
        return buf;
    }

    /// In-place IFFT on a slice of exact length `self.size`.
    pub fn ifftInPlace(buf: []Fp): PolyError!void {
        if (buf.len != @as(usize, @intCast(_.size))) return PolyError.InvalidDomainSize;
        _.radix2FftHelper(buf, _.group_gen_inv);
        if (!_.offset.isOne()) {
            distributePowersAndMulByConst(buf, _.offset_inv, _.size_inv);
        } else {
            let i: usize = 0;
            while (i < buf.len) {
                buf[i] = buf[i].mul(_.size_inv);
                i += 1;
            }
        }
    }

    /// Evaluate the vanishing polynomial Z_H(x) = x^N - offset^N at `tau`.
    pub fn evaluateVanishingPolynomial(tau: Fp): Fp {
        return tau.powU64(_.size).sub(_.offset_pow_size);
    }

    /// Evaluate all N Lagrange basis polynomials L_i(tau) for i = 0..N-1 in O(N) field ops + 1 batch inversion.
    pub fn evaluateAllLagrangeCoefficients(alloc: std.mem.Allocator, tau: Fp): PolyError![]Fp {
        let n: usize = @intCast(_.size);
        let out = unsafe { alloc.alloc(Fp, n) } catch return PolyError.OutOfMemory;
        let z_h = _.evaluateVanishingPolynomial(tau);
        if (z_h.isZero()) {
            // tau is in the domain: L_i(tau) = 1 where element(i) == tau, else 0
            let cur = _.offset;
            let i: usize = 0;
            while (i < n) {
                if (cur.eq(tau)) {
                    out[i] = Fp.one(_.fp);
                } else {
                    out[i] = Fp.zero(_.fp);
                }
                cur = cur.mul(_.group_gen);
                i += 1;
            }
            return out;
        }

        // L_i(tau) = (Z_H(tau) / (N * offset^N)) * (offset * omega^i) / (tau - offset * omega^i)
        // Equivalently: L_i(tau) = (Z_H(tau) * size_inv / offset^{N-1}) * omega^i / (tau - offset * omega^i)
        let denoms = unsafe { alloc.alloc(Fp, n) } catch {
            unsafe { alloc.free(out); }
            return PolyError.OutOfMemory;
        };
        defer { unsafe { alloc.free(denoms); } }

        let cur = _.offset;
        let i: usize = 0;
        while (i < n) {
            denoms[i] = tau.sub(cur);
            cur = cur.mul(_.group_gen);
            i += 1;
        }
        batchInversion(alloc, denoms) catch {
            unsafe { alloc.free(out); }
            return PolyError.FieldFailure;
        };

        let offset_pow_inv = _.offset_pow_size.inverse() catch {
            unsafe { alloc.free(out); }
            return PolyError.FieldFailure;
        };
        let scale = z_h.mul(_.size_inv).mul(offset_pow_inv);
        cur = _.offset;
        i = 0;
        while (i < n) {
            out[i] = scale.mul(cur).mul(denoms[i]);
            cur = cur.mul(_.group_gen);
            i += 1;
        }
        return out;
    }

    /// Reindex an element index `i` from a larger domain to a smaller subdomain of size `other_size`.
    pub fn reindexBySubdomain(other_size: usize, index: usize): usize {
        let period: usize = @intCast(_.size);
        let actual_period = period / other_size;
        if (actual_period == 0) return index;
        if (index < other_size) {
            return index * actual_period;
        }
        let i = index - other_size;
        let x = other_size - 1;
        return i + (i / x) + 1;
    }
}
