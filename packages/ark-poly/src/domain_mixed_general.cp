// packages/ark-poly/src/domain_mixed_general.cp
// Ported from ark-poly@0.6.0 `src/domain/mixed_radix.rs` and `src/domain/general.rs`
// Mixed-Radix Evaluation Domain (size = 2^a * 3^b) and GeneralEvaluationDomain dispatcher.

import { U256, FpConfig, Fp, FieldError, batchInversion } from "ark-ec";
import {
    PolyError,
    Radix2EvaluationDomain,
    nextPowerOfTwo,
    log2Exact,
    getRootOfUnity2Adic,
    distributePowers,
    distributePowersAndMulByConst,
} from "./domain_radix2.cp";

/// Compute the smallest mixed-radix size `2^a * 3^b >= num_coeffs` within field limits.
pub struct MixedRadixSizeInfo {
    size: usize;
    power_of_two: u32;
    power_of_three: u32;
}

pub fn bestMixedRadixSize(num_coeffs: usize, max_two_adicity: u32, max_three_adicity: u32): PolyError!MixedRadixSizeInfo {
    let target = num_coeffs;
    if (target <= 1) {
        return MixedRadixSizeInfo { size: 1, power_of_two: 0, power_of_three: 0 };
    }
    let best_size: usize = 0;
    let best_a: u32 = 0;
    let best_b: u32 = 0;

    let pow3: usize = 1;
    let b: u32 = 0;
    while (b <= max_three_adicity) {
        let pow2: usize = 1;
        let a: u32 = 0;
        while (a <= max_two_adicity) {
            let cand = pow2 * pow3;
            if (cand >= target) {
                if (best_size == 0 || cand < best_size) {
                    best_size = cand;
                    best_a = a;
                    best_b = b;
                }
                break;
            }
            if (pow2 > (target * 2)) break;
            pow2 <<= 1;
            a += 1;
        }
        if (pow3 > target) break;
        pow3 *= 3;
        b += 1;
    }
    if (best_size == 0) return PolyError.DomainTooLarge;
    return MixedRadixSizeInfo { size: best_size, power_of_two: best_a, power_of_three: best_b };
}

/// Mixed-radix evaluation domain of size N = 2^a * 3^b (e.g., BN254 Fr supports 3^2 = 9).
pub struct MixedRadixEvaluationDomain {
    fp: *const FpConfig;
    size: u64;
    power_of_two: u32;
    power_of_three: u32;
    size_as_field_element: Fp;
    size_inv: Fp;
    group_gen: Fp;
    group_gen_inv: Fp;
    offset: Fp;
    offset_inv: Fp;
    offset_pow_size: Fp;

    /// Construct a mixed-radix domain from an explicit primitive N-th root of unity `group_gen`.
    pub static fn fromRoot(
        fp: *const FpConfig,
        size: usize,
        power_of_two: u32,
        power_of_three: u32,
        group_gen: Fp,
        offset: Fp,
    ): PolyError!MixedRadixEvaluationDomain {
        if (size == 0 || offset.isZero()) return PolyError.InvalidDomainSize;
        let group_gen_inv = group_gen.inverse() catch return PolyError.FieldFailure;
        let size_fe = Fp.fromU64(fp, @intCast(size));
        let size_inv = size_fe.inverse() catch return PolyError.FieldFailure;
        let offset_inv = offset.inverse() catch return PolyError.FieldFailure;
        return MixedRadixEvaluationDomain {
            fp: fp,
            size: @intCast(size),
            power_of_two: power_of_two,
            power_of_three: power_of_three,
            size_as_field_element: size_fe,
            size_inv: size_inv,
            group_gen: group_gen,
            group_gen_inv: group_gen_inv,
            offset: offset,
            offset_inv: offset_inv,
            offset_pow_size: offset.powU64(@intCast(size)),
        };
    }

    /// Construct a mixed-radix domain automatically when `p - 1` is divisible by `size = 2^a * 3^b`.
    pub static fn new(fp: *const FpConfig, num_coeffs: usize, max_three_adicity: u32): PolyError!MixedRadixEvaluationDomain {
        let info = try bestMixedRadixSize(num_coeffs, fp.two_adicity, max_three_adicity);
        // Compute (p - 1) / info.size by checking divisibility via trial division of p - 1
        let pm1 = fp.modulus.subWrapping(U256.one());
        let exp = pm1.shr(@as(usize, info.power_of_two));
        // Divide exp by 3^{info.power_of_three}
        let k: u32 = 0;
        while (k < info.power_of_three) {
            exp = try divU256BySmall(exp, 3);
            k += 1;
        }
        let gen = Fp.fromU256(fp, fp.generator);
        let omega = gen.pow(exp);
        return try MixedRadixEvaluationDomain.fromRoot(
            fp,
            info.size,
            info.power_of_two,
            info.power_of_three,
            omega,
            Fp.one(fp),
        );
    }

    pub fn domainSize(): usize {
        return @intCast(_.size);
    }

    pub fn element(i: usize): Fp {
        return _.offset.mul(_.group_gen.powU64(@intCast(i)));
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

    /// Mixed-radix recursive Cooley-Tukey DFT for arbitrary size `n = 2^a * 3^b`.
    fn mixedRadixDftRecursive(alloc: std.mem.Allocator, a: []const Fp, omega: Fp): PolyError![]Fp {
        let n = a.len;
        let out = unsafe { alloc.alloc(Fp, n) } catch return PolyError.OutOfMemory;
        if (n <= 1) {
            if (n == 1) out[0] = a[0];
            return out;
        }

        // Factor out radix 2 or radix 3
        let radix: usize = 2;
        if ((n % 2) != 0) {
            if ((n % 3) == 0) {
                radix = 3;
            } else {
                // Direct O(n^2) fallback for small prime remainder
                let i: usize = 0;
                while (i < n) {
                    let sum = Fp.zero(_.fp);
                    let w_i = omega.powU64(@intCast(i));
                    let cur = Fp.one(_.fp);
                    let j: usize = 0;
                    while (j < n) {
                        sum = sum.add(a[j].mul(cur));
                        cur = cur.mul(w_i);
                        j += 1;
                    }
                    out[i] = sum;
                    i += 1;
                }
                return out;
            }
        }

        let sub_n = n / radix;
        let omega_r = omega.powU64(@intCast(radix));

        // Split into `radix` strided sub-arrays
        let sub_in = unsafe { alloc.alloc(Fp, sub_n) } catch {
            unsafe { alloc.free(out); }
            return PolyError.OutOfMemory;
        };
        defer { unsafe { alloc.free(sub_in); } }

        let sub_outs = unsafe { alloc.alloc([]Fp, radix) } catch {
            unsafe { alloc.free(out); }
            return PolyError.OutOfMemory;
        };
        let done: usize = 0;
        let r: usize = 0;
        while (r < radix) {
            let j: usize = 0;
            while (j < sub_n) {
                sub_in[j] = a[j * radix + r];
                j += 1;
            }
            sub_outs[r] = _.mixedRadixDftRecursive(alloc, sub_in, omega_r) catch {
                let c: usize = 0;
                while (c < done) {
                    unsafe { alloc.free(sub_outs[c]); }
                    c += 1;
                }
                unsafe { alloc.free(sub_outs); }
                unsafe { alloc.free(out); }
                return PolyError.OutOfMemory;
            };
            done += 1;
            r += 1;
        }

        if (radix == 2) {
            let w = Fp.one(_.fp);
            let k: usize = 0;
            while (k < sub_n) {
                let even = sub_outs[0][k];
                let odd = w.mul(sub_outs[1][k]);
                out[k] = even.add(odd);
                out[k + sub_n] = even.sub(odd);
                w = w.mul(omega);
                k += 1;
            }
        } else {
            // Radix-3 butterfly: zeta3 = omega^{n/3}
            let zeta3 = omega.powU64(@intCast(sub_n));
            let zeta3_sq = zeta3.square();
            let w1 = Fp.one(_.fp);
            let k: usize = 0;
            while (k < sub_n) {
                let w2 = w1.square();
                let x0 = sub_outs[0][k];
                let x1 = w1.mul(sub_outs[1][k]);
                let x2 = w2.mul(sub_outs[2][k]);
                out[k] = x0.add(x1).add(x2);
                out[k + sub_n] = x0.add(x1.mul(zeta3)).add(x2.mul(zeta3_sq));
                out[k + 2 * sub_n] = x0.add(x1.mul(zeta3_sq)).add(x2.mul(zeta3));
                w1 = w1.mul(omega);
                k += 1;
            }
        }

        let c: usize = 0;
        while (c < radix) {
            unsafe { alloc.free(sub_outs[c]); }
            c += 1;
        }
        unsafe { alloc.free(sub_outs); }
        return out;
    }

    pub fn fft(alloc: std.mem.Allocator, coeffs: []const Fp): PolyError![]Fp {
        let n: usize = @intCast(_.size);
        let padded = unsafe { alloc.alloc(Fp, n) } catch return PolyError.OutOfMemory;
        defer { unsafe { alloc.free(padded); } }
        let i: usize = 0;
        while (i < n) {
            padded[i] = if (i < coeffs.len) coeffs[i] else Fp.zero(_.fp);
            i += 1;
        }
        if (!_.offset.isOne()) {
            distributePowers(padded, _.offset);
        }
        return try _.mixedRadixDftRecursive(alloc, padded, _.group_gen);
    }

    pub fn ifft(alloc: std.mem.Allocator, evals: []const Fp): PolyError![]Fp {
        let n: usize = @intCast(_.size);
        let padded = unsafe { alloc.alloc(Fp, n) } catch return PolyError.OutOfMemory;
        defer { unsafe { alloc.free(padded); } }
        let i: usize = 0;
        while (i < n) {
            padded[i] = if (i < evals.len) evals[i] else Fp.zero(_.fp);
            i += 1;
        }
        let res = try _.mixedRadixDftRecursive(alloc, padded, _.group_gen_inv);
        if (!_.offset.isOne()) {
            distributePowersAndMulByConst(res, _.offset_inv, _.size_inv);
        } else {
            i = 0;
            while (i < n) {
                res[i] = res[i].mul(_.size_inv);
                i += 1;
            }
        }
        return res;
    }

    pub fn evaluateVanishingPolynomial(tau: Fp): Fp {
        return tau.powU64(_.size).sub(_.offset_pow_size);
    }

    pub fn evaluateAllLagrangeCoefficients(alloc: std.mem.Allocator, tau: Fp): PolyError![]Fp {
        let n: usize = @intCast(_.size);
        let out = unsafe { alloc.alloc(Fp, n) } catch return PolyError.OutOfMemory;
        let z_h = _.evaluateVanishingPolynomial(tau);
        if (z_h.isZero()) {
            let cur = _.offset;
            let i: usize = 0;
            while (i < n) {
                out[i] = if (cur.eq(tau)) Fp.one(_.fp) else Fp.zero(_.fp);
                cur = cur.mul(_.group_gen);
                i += 1;
            }
            return out;
        }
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
}

/// Exact division of U256 by a small u64 divisor (returns error if remainder != 0).
pub fn divU256BySmall(val: U256, d: u64): PolyError!U256 {
    if (d == 0) return PolyError.DivisionByZero;
    let out: [4]u64 = [0, 0, 0, 0];
    let rem: u128 = 0;
    let i: usize = 4;
    while (i > 0) {
        i -= 1;
        let cur: u128 = (rem << 64) | @as(u128, val.limbs[i]);
        out[i] = @truncate(cur / @as(u128, d));
        rem = cur % @as(u128, d);
    }
    if (rem != 0) return PolyError.InvalidDomainSize;
    return U256 { limbs: out };
}

// ============================================================================
// GeneralEvaluationDomain — automatic dispatch between Radix2 and MixedRadix
// ============================================================================

pub enum GeneralDomainKind {
    Radix2,
    MixedRadix,
}

pub struct GeneralEvaluationDomain {
    kind: GeneralDomainKind;
    radix2: Radix2EvaluationDomain;
    mixed: MixedRadixEvaluationDomain;

    pub static fn new(fp: *const FpConfig, num_coeffs: usize): PolyError!GeneralEvaluationDomain {
        let r2 = Radix2EvaluationDomain.new(fp, num_coeffs) catch {
            let mr = try MixedRadixEvaluationDomain.new(fp, num_coeffs, 2);
            let dummy = try Radix2EvaluationDomain.new(fp, 1);
            return GeneralEvaluationDomain {
                kind: GeneralDomainKind.MixedRadix,
                radix2: dummy,
                mixed: mr,
            };
        };
        let dummy_m = try MixedRadixEvaluationDomain.fromRoot(fp, 1, 0, 0, Fp.one(fp), Fp.one(fp));
        return GeneralEvaluationDomain {
            kind: GeneralDomainKind.Radix2,
            radix2: r2,
            mixed: dummy_m,
        };
    }

    pub fn domainSize(): usize {
        switch (_.kind) {
            GeneralDomainKind.Radix2 => return _.radix2.domainSize(),
            GeneralDomainKind.MixedRadix => return _.mixed.domainSize(),
        }
    }

    pub fn element(i: usize): Fp {
        switch (_.kind) {
            GeneralDomainKind.Radix2 => return _.radix2.element(i),
            GeneralDomainKind.MixedRadix => return _.mixed.element(i),
        }
    }

    pub fn fft(alloc: std.mem.Allocator, coeffs: []const Fp): PolyError![]Fp {
        switch (_.kind) {
            GeneralDomainKind.Radix2 => return try _.radix2.fft(alloc, coeffs),
            GeneralDomainKind.MixedRadix => return try _.mixed.fft(alloc, coeffs),
        }
    }

    pub fn ifft(alloc: std.mem.Allocator, evals: []const Fp): PolyError![]Fp {
        switch (_.kind) {
            GeneralDomainKind.Radix2 => return try _.radix2.ifft(alloc, evals),
            GeneralDomainKind.MixedRadix => return try _.mixed.ifft(alloc, evals),
        }
    }

    pub fn evaluateVanishingPolynomial(tau: Fp): Fp {
        switch (_.kind) {
            GeneralDomainKind.Radix2 => return _.radix2.evaluateVanishingPolynomial(tau),
            GeneralDomainKind.MixedRadix => return _.mixed.evaluateVanishingPolynomial(tau),
        }
    }

    pub fn evaluateAllLagrangeCoefficients(alloc: std.mem.Allocator, tau: Fp): PolyError![]Fp {
        switch (_.kind) {
            GeneralDomainKind.Radix2 => return try _.radix2.evaluateAllLagrangeCoefficients(alloc, tau),
            GeneralDomainKind.MixedRadix => return try _.mixed.evaluateAllLagrangeCoefficients(alloc, tau),
        }
    }
}
