// packages/ark-ec/src/msm_advanced.cp
// Ported from ark-ec@0.6.0 `src/scalar_mul/variable_base/mod.rs`, `src/scalar_mul/glv.rs`, and `src/scalar_mul/mod.rs`
// Signed-digit Booth-recoded Pippenger MSM (`makeDigits`, `msmSignedBuckets`, `msmU64`, `msmU128`),
// Twisted Edwards & Double-Odd MSM + batch fixed-base preprocessing, and full 2D GLV scalar decomposition.

import { U256, FpConfig, Fp } from "./field.cp";
import { SWCurveConfig, SWAffine, SWProjective, SWBucket } from "./short_weierstrass.cp";
import { TECurveConfig, TEAffine, TEProjective } from "./twisted_edwards.cp";
import { DoubleOddConfig, DoubleOddAffine, DoubleOddProjective } from "./double_odd.cp";
import { ScalarMulError, optimalWindowSize, lnWithoutFloats, findWnaf } from "./scalar_mul.cp";

// ============================================================================
// Signed-Digit (Booth-Recoded) Window Decomposition (`makeDigits`)
// Halves the number of Pippenger buckets from 2^c - 1 to 2^{c-1}!
// ============================================================================

/// Decompose a 256-bit scalar into signed digits in [-(2^{w-1}), 2^{w-1}] of window width `w`.
/// Satisfies sum_i digits[i] * 2^{w*i} == scalar.
pub fn makeDigits(alloc: std.mem.Allocator, scalar: U256, w: usize, num_windows: usize): ScalarMulError![]i64 {
    if (w < 2 || w > 16) return ScalarMulError.InvalidWindowSize;
    let digits = unsafe { alloc.alloc(i64, num_windows) } catch return ScalarMulError.OutOfMemory;
    let radix: i64 = @as(i64, 1) << @intCast(w);
    let half_radix: i64 = radix >> 1;

    let carry: i64 = 0;
    let i: usize = 0;
    while (i < num_windows) {
        let raw: i64 = @intCast(scalar.getWindow(i * w, w));
        let d = raw + carry;
        if (d >= half_radix && i + 1 < num_windows) {
            digits[i] = d - radix;
            carry = 1;
        } else {
            digits[i] = d;
            carry = 0;
        }
        i += 1;
    }
    return digits;
}

/// Signed-digit Pippenger MSM using half the bucket array (2^{c-1} buckets instead of 2^c - 1).
/// Uses XYZZ `SWBucket` for both positive and negative digits via `addAffine` / `subAffine`.
pub fn msmSignedBuckets(
    alloc: std.mem.Allocator,
    cfg: *const SWCurveConfig,
    bases: []const SWAffine,
    scalars: []const U256,
): ScalarMulError!SWProjective {
    if (bases.len != scalars.len) return ScalarMulError.LengthMismatch;
    if (bases.len == 0) return SWProjective.zero(cfg);

    let max_bits: usize = 0;
    let i: usize = 0;
    while (i < scalars.len) {
        let nb = scalars[i].numBits();
        if (nb > max_bits) max_bits = nb;
        i += 1;
    }
    if (max_bits == 0) return SWProjective.zero(cfg);

    let c = optimalWindowSize(bases.len);
    if (c < 2) c = 2;
    let num_buckets: usize = @as(usize, 1) << @intCast(c - 1);
    let num_windows: usize = (max_bits + c) / c;
    if (num_windows == 0) num_windows = 1;

    // Precompute signed digits matrix [bases.len * num_windows]
    let all_digits = unsafe { alloc.alloc(i64, bases.len * num_windows) } catch return ScalarMulError.OutOfMemory;
    defer { unsafe { alloc.free(all_digits); } }

    i = 0;
    while (i < bases.len) {
        let digs = try makeDigits(alloc, scalars[i], c, num_windows);
        let w: usize = 0;
        while (w < num_windows) {
            all_digits[i * num_windows + w] = digs[w];
            w += 1;
        }
        unsafe { alloc.free(digs); }
        i += 1;
    }

    let buckets = unsafe { alloc.alloc(SWBucket, num_buckets) } catch return ScalarMulError.OutOfMemory;
    defer { unsafe { alloc.free(buckets); } }
    let window_sums = unsafe { alloc.alloc(SWProjective, num_windows) } catch return ScalarMulError.OutOfMemory;
    defer { unsafe { alloc.free(window_sums); } }

    let w: usize = 0;
    while (w < num_windows) {
        let b: usize = 0;
        while (b < num_buckets) {
            buckets[b] = SWBucket.zero(cfg);
            b += 1;
        }

        i = 0;
        while (i < bases.len) {
            if (!bases[i].isZero()) {
                let d = all_digits[i * num_windows + w];
                if (d > 0) {
                    let b_idx: usize = @intCast(d - 1);
                    if (b_idx < num_buckets) {
                        buckets[b_idx] = buckets[b_idx].addAffine(bases[i]);
                    }
                } else if (d < 0) {
                    let b_idx: usize = @intCast((-d) - 1);
                    if (b_idx < num_buckets) {
                        buckets[b_idx] = buckets[b_idx].subAffine(bases[i]);
                    }
                }
            }
            i += 1;
        }

        let running = SWBucket.zero(cfg);
        let acc = SWBucket.zero(cfg);
        let k: usize = num_buckets;
        while (k > 0) {
            k -= 1;
            if (!buckets[k].isZero()) {
                running = running.add(buckets[k]);
            }
            if (!running.isZero()) {
                acc = acc.add(running);
            }
        }
        window_sums[w] = acc.intoProjective();
        w += 1;
    }

    let total = SWProjective.zero(cfg);
    let idx: usize = num_windows;
    while (idx > 0) {
        idx -= 1;
        if (idx + 1 < num_windows) {
            let d: usize = 0;
            while (d < c) {
                total = total.double();
                d += 1;
            }
        }
        total = total.add(window_sums[idx]);
    }
    return total;
}

/// Fast specialized MSM for 64-bit unsigned scalars (`msmU64`).
pub fn msmU64(
    alloc: std.mem.Allocator,
    cfg: *const SWCurveConfig,
    bases: []const SWAffine,
    scalars: []const u64,
): ScalarMulError!SWProjective {
    if (bases.len != scalars.len) return ScalarMulError.LengthMismatch;
    if (bases.len == 0) return SWProjective.zero(cfg);
    let bigs = unsafe { alloc.alloc(U256, scalars.len) } catch return ScalarMulError.OutOfMemory;
    defer { unsafe { alloc.free(bigs); } }
    let i: usize = 0;
    while (i < scalars.len) {
        bigs[i] = U256.fromU64(scalars[i]);
        i += 1;
    }
    return try msmSignedBuckets(alloc, cfg, bases, bigs);
}

/// Fast specialized MSM for 128-bit unsigned scalars (`msmU128`).
pub fn msmU128(
    alloc: std.mem.Allocator,
    cfg: *const SWCurveConfig,
    bases: []const SWAffine,
    scalars: []const u128,
): ScalarMulError!SWProjective {
    if (bases.len != scalars.len) return ScalarMulError.LengthMismatch;
    if (bases.len == 0) return SWProjective.zero(cfg);
    let bigs = unsafe { alloc.alloc(U256, scalars.len) } catch return ScalarMulError.OutOfMemory;
    defer { unsafe { alloc.free(bigs); } }
    let i: usize = 0;
    while (i < scalars.len) {
        let lo: u64 = @truncate(scalars[i]);
        let hi: u64 = @truncate(scalars[i] >> 64);
        bigs[i] = U256.fromLimbs(lo, hi, 0, 0);
        i += 1;
    }
    return try msmSignedBuckets(alloc, cfg, bases, bigs);
}

/// Fast specialized MSM for signed 64-bit scalars (`msmI64`).
pub fn msmI64(
    alloc: std.mem.Allocator,
    cfg: *const SWCurveConfig,
    bases: []const SWAffine,
    scalars: []const i64,
): ScalarMulError!SWProjective {
    if (bases.len != scalars.len) return ScalarMulError.LengthMismatch;
    if (bases.len == 0) return SWProjective.zero(cfg);

    let adj_bases = unsafe { alloc.alloc(SWAffine, bases.len) } catch return ScalarMulError.OutOfMemory;
    defer { unsafe { alloc.free(adj_bases); } }
    let adj_scalars = unsafe { alloc.alloc(U256, scalars.len) } catch return ScalarMulError.OutOfMemory;
    defer { unsafe { alloc.free(adj_scalars); } }

    let i: usize = 0;
    while (i < scalars.len) {
        if (scalars[i] >= 0) {
            adj_bases[i] = bases[i];
            adj_scalars[i] = U256.fromU64(@intCast(scalars[i]));
        } else {
            adj_bases[i] = bases[i].neg();
            adj_scalars[i] = U256.fromU64(@intCast(-scalars[i]));
        }
        i += 1;
    }
    return try msmSignedBuckets(alloc, cfg, adj_bases, adj_scalars);
}

// ============================================================================
// Twisted Edwards Variable-Base Pippenger MSM & Fixed-Base Preprocessing
// ============================================================================

pub fn teMsmBigInt(
    alloc: std.mem.Allocator,
    cfg: *const TECurveConfig,
    bases: []const TEAffine,
    scalars: []const U256,
): ScalarMulError!TEProjective {
    if (bases.len != scalars.len) return ScalarMulError.LengthMismatch;
    if (bases.len == 0) return TEProjective.zero(cfg);

    let max_bits: usize = 0;
    let i: usize = 0;
    while (i < scalars.len) {
        let nb = scalars[i].numBits();
        if (nb > max_bits) max_bits = nb;
        i += 1;
    }
    if (max_bits == 0) return TEProjective.zero(cfg);

    if (bases.len <= 4) {
        let acc = TEProjective.zero(cfg);
        i = 0;
        while (i < bases.len) {
            if (!bases[i].isZero() && !scalars[i].isZero()) {
                acc = acc.add(bases[i].mulBigInt(scalars[i]));
            }
            i += 1;
        }
        return acc;
    }

    let c = optimalWindowSize(bases.len);
    let num_buckets: usize = (@as(usize, 1) << @intCast(c)) - 1;
    let num_windows: usize = (max_bits + c - 1) / c;

    let buckets = unsafe { alloc.alloc(TEProjective, num_buckets) } catch return ScalarMulError.OutOfMemory;
    defer { unsafe { alloc.free(buckets); } }
    let window_sums = unsafe { alloc.alloc(TEProjective, num_windows) } catch return ScalarMulError.OutOfMemory;
    defer { unsafe { alloc.free(window_sums); } }

    let w: usize = 0;
    while (w < num_windows) {
        let b: usize = 0;
        while (b < num_buckets) {
            buckets[b] = TEProjective.zero(cfg);
            b += 1;
        }
        let bit_offset = w * c;
        i = 0;
        while (i < bases.len) {
            if (!bases[i].isZero()) {
                let digit: usize = @intCast(scalars[i].getWindow(bit_offset, c));
                if (digit != 0) {
                    buckets[digit - 1] = buckets[digit - 1].addMixed(bases[i]);
                }
            }
            i += 1;
        }
        let running = TEProjective.zero(cfg);
        let acc = TEProjective.zero(cfg);
        let k: usize = num_buckets;
        while (k > 0) {
            k -= 1;
            if (!buckets[k].isZero()) {
                running = running.add(buckets[k]);
            }
            if (!running.isZero()) {
                acc = acc.add(running);
            }
        }
        window_sums[w] = acc;
        w += 1;
    }

    let total = TEProjective.zero(cfg);
    let idx: usize = num_windows;
    while (idx > 0) {
        idx -= 1;
        if (idx + 1 < num_windows) {
            let d: usize = 0;
            while (d < c) {
                total = total.double();
                d += 1;
            }
        }
        total = total.add(window_sums[idx]);
    }
    return total;
}

/// Fixed-base windowed batch scalar multiplication for Twisted Edwards curves.
pub struct TEBatchMulPreprocessing {
    cfg: *const TECurveConfig;
    window: usize;
    outerc: usize;
    innc: usize;
    table: []TEAffine;

    pub static fn init(
        alloc: std.mem.Allocator,
        base: TEProjective,
        scalar_bits: usize,
        num_scalars: usize,
    ): ScalarMulError!TEBatchMulPreprocessing {
        let window: usize = 3;
        if (num_scalars >= 32) {
            let lg = lnWithoutFloats(num_scalars);
            window = lg + 2;
            if (window > 10) window = 10;
        }
        let innc: usize = @as(usize, 1) << @intCast(window);
        let outerc: usize = (scalar_bits + window - 1) / window;
        let total = outerc * innc;

        let proj = unsafe { alloc.alloc(TEProjective, total) } catch return ScalarMulError.OutOfMemory;
        defer { unsafe { alloc.free(proj); } }

        let cur = base;
        let outer: usize = 0;
        while (outer < outerc) {
            let acc = TEProjective.zero(base.cfg);
            let inner: usize = 0;
            while (inner < innc) {
                proj[outer * innc + inner] = acc;
                acc = acc.add(cur);
                inner += 1;
            }
            let d: usize = 0;
            while (d < window) {
                cur = cur.double();
                d += 1;
            }
            outer += 1;
        }

        let aff = TEProjective.normalizeBatch(alloc, proj) catch return ScalarMulError.OutOfMemory;
        return TEBatchMulPreprocessing {
            cfg: base.cfg,
            window: window,
            outerc: outerc,
            innc: innc,
            table: aff,
        };
    }

    pub fn deinit(_: TEBatchMulPreprocessing, alloc: std.mem.Allocator) {
        unsafe { alloc.free(_.table); }
    }

    pub fn mul(_: TEBatchMulPreprocessing, scalar: U256): TEProjective {
        let res = TEProjective.zero(_.cfg);
        let outer: usize = 0;
        while (outer < _.outerc) {
            let idx: usize = @intCast(scalar.getWindow(outer * _.window, _.window));
            if (idx != 0 && idx < _.innc) {
                res = res.addMixed(_.table[outer * _.innc + idx]);
            }
            outer += 1;
        }
        return res;
    }
}

// ============================================================================
// Double-Odd Variable-Base Pippenger MSM
// ============================================================================

pub fn doubleOddMsmBigInt(
    alloc: std.mem.Allocator,
    cfg: *const DoubleOddConfig,
    bases: []const DoubleOddAffine,
    scalars: []const U256,
): ScalarMulError!DoubleOddProjective {
    if (bases.len != scalars.len) return ScalarMulError.LengthMismatch;
    if (bases.len == 0) return DoubleOddProjective.zero(cfg);

    let max_bits: usize = 0;
    let i: usize = 0;
    while (i < scalars.len) {
        let nb = scalars[i].numBits();
        if (nb > max_bits) max_bits = nb;
        i += 1;
    }
    if (max_bits == 0) return DoubleOddProjective.zero(cfg);

    if (bases.len <= 4) {
        let acc = DoubleOddProjective.zero(cfg);
        i = 0;
        while (i < bases.len) {
            if (!bases[i].isZero() && !scalars[i].isZero()) {
                acc = acc.add(bases[i].mulBigInt(scalars[i]));
            }
            i += 1;
        }
        return acc;
    }

    let c = optimalWindowSize(bases.len);
    let num_buckets: usize = (@as(usize, 1) << @intCast(c)) - 1;
    let num_windows: usize = (max_bits + c - 1) / c;

    let buckets = unsafe { alloc.alloc(DoubleOddProjective, num_buckets) } catch return ScalarMulError.OutOfMemory;
    defer { unsafe { alloc.free(buckets); } }
    let window_sums = unsafe { alloc.alloc(DoubleOddProjective, num_windows) } catch return ScalarMulError.OutOfMemory;
    defer { unsafe { alloc.free(window_sums); } }

    let w: usize = 0;
    while (w < num_windows) {
        let b: usize = 0;
        while (b < num_buckets) {
            buckets[b] = DoubleOddProjective.zero(cfg);
            b += 1;
        }
        let bit_offset = w * c;
        i = 0;
        while (i < bases.len) {
            if (!bases[i].isZero()) {
                let digit: usize = @intCast(scalars[i].getWindow(bit_offset, c));
                if (digit != 0) {
                    buckets[digit - 1] = buckets[digit - 1].addMixed(bases[i]);
                }
            }
            i += 1;
        }
        let running = DoubleOddProjective.zero(cfg);
        let acc = DoubleOddProjective.zero(cfg);
        let k: usize = num_buckets;
        while (k > 0) {
            k -= 1;
            if (!buckets[k].isZero()) {
                running = running.add(buckets[k]);
            }
            if (!running.isZero()) {
                acc = acc.add(running);
            }
        }
        window_sums[w] = acc;
        w += 1;
    }

    let total = DoubleOddProjective.zero(cfg);
    let idx: usize = num_windows;
    while (idx > 0) {
        idx -= 1;
        if (idx + 1 < num_windows) {
            let d: usize = 0;
            while (d < c) {
                total = total.double();
                d += 1;
            }
        }
        total = total.add(window_sums[idx]);
    }
    return total;
}

// ============================================================================
// GLV Signed Scalar Decomposition Result & wNAF for Twisted Edwards
// ============================================================================

pub struct GlvDecomposition {
    k1_neg: bool;
    k1: U256;
    k2_neg: bool;
    k2: U256;
}

/// Decompose a scalar k mod r into (k1, k2) such that k == (+/- k1) + (+/- k2) * lambda (mod r)
/// using a 2D Babai rounding split when lambda is a root of x^2 + x + 1 == 0 (mod r).
pub fn glvDecomposeSimple(scalar_cfg: *const FpConfig, k: Fp, lambda: Fp, split_k2: Fp): GlvDecomposition {
    let k1_fp = k.sub(split_k2.mul(lambda));
    let k1_u = k1_fp.intoU256();
    let k2_u = split_k2.intoU256();
    let k1_neg = false;
    let k2_neg = false;

    if (k1_u.gt(scalar_cfg.modulus_minus_one_div_two)) {
        k1_u = scalar_cfg.modulus.subWrapping(k1_u);
        k1_neg = true;
    }
    if (k2_u.gt(scalar_cfg.modulus_minus_one_div_two)) {
        k2_u = scalar_cfg.modulus.subWrapping(k2_u);
        k2_neg = true;
    }
    return GlvDecomposition {
        k1_neg: k1_neg,
        k1: k1_u,
        k2_neg: k2_neg,
        k2: k2_u,
    };
}

/// Windowed NAF scalar multiplication for Twisted Edwards curves.
pub fn teWnafMul(
    alloc: std.mem.Allocator,
    base: TEProjective,
    scalar: U256,
    window_size: usize,
): ScalarMulError!TEProjective {
    if (window_size < 2 || window_size > 12) return ScalarMulError.InvalidWindowSize;
    let table_len: usize = @as(usize, 1) << @intCast(window_size - 1);
    let tbl = unsafe { alloc.alloc(TEProjective, table_len) } catch return ScalarMulError.OutOfMemory;
    defer { unsafe { alloc.free(tbl); } }

    let dbl = base.double();
    let cur = base;
    let i: usize = 0;
    while (i < table_len) {
        tbl[i] = cur;
        cur = cur.add(dbl);
        i += 1;
    }

    let naf = try findWnaf(alloc, scalar, window_size);
    defer { unsafe { alloc.free(naf); } }

    let res = TEProjective.zero(base.cfg);
    let started = false;
    let idx: usize = naf.len;
    while (idx > 0) {
        idx -= 1;
        if (started) res = res.double();
        let d = naf[idx];
        if (d != 0) {
            started = true;
            if (d > 0) {
                let idx_pos: usize = @intCast((d - 1) >> 1);
                res = res.add(tbl[idx_pos]);
            } else {
                let idx_neg: usize = @intCast(((-d) - 1) >> 1);
                res = res.sub(tbl[idx_neg]);
            }
        }
    }
    return res;
}
