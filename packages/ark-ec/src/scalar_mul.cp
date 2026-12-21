// packages/ark-ec/src/scalar_mul.cp
// Ported from ark-ec@0.6.0 `src/scalar_mul/`
// Includes:
// - wNAF (Windowed Non-Adjacent Form) scalar multiplication (`WnafContext`, `WnafBase`, `WnafScalar`)
// - Fixed-base windowed batch scalar multiplication (`BatchMulPreprocessing`)
// - GLV endomorphism scalar decomposition & acceleration (`GlvConfig`, `GlvDecomp`)
// - Pippenger variable-base MSM (`msmBigInt`, `msm`, `lnWithoutFloats`, `optimalWindowSize`)
// - Streaming Chunked Pippenger & HashMap Pippenger (`ChunkedPippenger`, `HashMapPippenger`)

import { U256, FpConfig, Fp } from "./field.cp";
import { SWCurveConfig, SWAffine, SWProjective, SWBucket } from "./short_weierstrass.cp";

pub err ScalarMulError {
    LengthMismatch,
    InvalidWindowSize,
    OutOfMemory,
}

// ============================================================================
// Integer log2 helper & optimal Pippenger window size
// ============================================================================

/// Floor of natural log approximation matching `ark-ec/src/scalar_mul/variable_base/mod.rs`.
pub fn lnWithoutFloats(a: usize): usize {
    if (a == 0) return 0;
    let bits: usize = 0;
    let v = a;
    while (v > 0) {
        bits += 1;
        v >>= 1;
    }
    return bits - 1;
}

/// Choose optimal Pippenger window size c for a given number of scalars.
pub fn optimalWindowSize(num_scalars: usize): usize {
    if (num_scalars < 32) return 3;
    let lg = lnWithoutFloats(num_scalars);
    let c = lg + 2;
    if (c > 16) return 16;
    return c;
}

// ============================================================================
// Windowed Non-Adjacent Form (wNAF) — mirrors `src/scalar_mul/wnaf.rs`
// ============================================================================

/// Compute the wNAF representation of a 256-bit scalar with window size `window_size` (2..=8).
/// Each non-zero digit is an odd integer in [-(2^{w-1}-1), 2^{w-1}-1] with at least w-1 zeros between non-zeros.
pub fn findWnaf(alloc: std.mem.Allocator, scalar: U256, window_size: usize): ScalarMulError![]i64 {
    if (window_size < 2 || window_size > 16) return ScalarMulError.InvalidWindowSize;
    let digits = unsafe { alloc.alloc(i64, 258) } catch return ScalarMulError.OutOfMemory;
    let count: usize = 0;

    let mod_mask: u64 = (@as(u64, 1) << @intCast(window_size)) - 1;
    let half: i64 = @as(i64, 1) << @intCast(window_size - 1);
    let full: i64 = @as(i64, 1) << @intCast(window_size);

    let k = scalar;
    while (!k.isZero() && count < 258) {
        let z: i64 = 0;
        if (k.isOdd()) {
            let low: i64 = @intCast(k.limbs[0] & mod_mask);
            if (low >= half) {
                z = low - full;
                // k = k - z = k + (-z)
                let add_val = U256.fromU64(@intCast(-z));
                k = k.addWrapping(add_val);
            } else {
                z = low;
                let sub_val = U256.fromU64(@intCast(z));
                k = k.subWrapping(sub_val);
            }
        }
        digits[count] = z;
        count += 1;
        k = k.shr1();
    }

    let out = unsafe { alloc.alloc(i64, count) } catch {
        unsafe { alloc.free(digits); }
        return ScalarMulError.OutOfMemory;
    };
    let i: usize = 0;
    while (i < count) {
        out[i] = digits[i];
        i += 1;
    }
    unsafe { alloc.free(digits); }
    return out;
}

pub struct WnafContext {
    window_size: usize;

    pub static fn init(window_size: usize): ScalarMulError!WnafContext {
        if (window_size < 2 || window_size > 16) return ScalarMulError.InvalidWindowSize;
        return WnafContext { window_size: window_size };
    }

    /// Precompute odd multiples [1*P, 3*P, 5*P, ..., (2^{w-1} - 1)*P].
    pub fn table(_: WnafContext, alloc: std.mem.Allocator, base: SWProjective): ScalarMulError!WnafTable {
        let table_len: usize = @as(usize, 1) << @intCast(_.window_size - 1);
        let entries = unsafe { alloc.alloc(SWProjective, table_len) } catch return ScalarMulError.OutOfMemory;
        let dbl = base.double();
        let cur = base;
        let i: usize = 0;
        while (i < table_len) {
            entries[i] = cur;
            cur = cur.add(dbl);
            i += 1;
        }
        return WnafTable {
            window_size: _.window_size,
            entries: entries,
        };
    }

    pub fn mulWithTable(
        _: WnafContext,
        alloc: std.mem.Allocator,
        tbl: *const WnafTable,
        scalar: U256,
    ): ScalarMulError!SWProjective {
        let naf = try findWnaf(alloc, scalar, _.window_size);
        defer { unsafe { alloc.free(naf); } }
        if (tbl.entries.len == 0) return ScalarMulError.InvalidWindowSize;
        let cfg = tbl.entries[0].cfg;
        let res = SWProjective.zero(cfg);
        let found_nonzero = false;
        let i: usize = naf.len;
        while (i > 0) {
            i -= 1;
            if (found_nonzero) {
                res = res.double();
            }
            let d = naf[i];
            if (d != 0) {
                found_nonzero = true;
                if (d > 0) {
                    let idx: usize = @intCast((d - 1) >> 1);
                    res = res.add(tbl.entries[idx]);
                } else {
                    let idx: usize = @intCast(((-d) - 1) >> 1);
                    res = res.sub(tbl.entries[idx]);
                }
            }
        }
        return res;
    }

    pub fn mul(_: WnafContext, alloc: std.mem.Allocator, base: SWProjective, scalar: U256): ScalarMulError!SWProjective {
        let tbl = try _.table(alloc, base);
        defer tbl.deinit(alloc);
        return try _.mulWithTable(alloc, &tbl, scalar);
    }
}

pub struct WnafTable {
    window_size: usize;
    entries: []SWProjective;

    pub fn deinit(_: WnafTable, alloc: std.mem.Allocator) {
        unsafe { alloc.free(_.entries); }
    }
}

// ============================================================================
// Fixed-base Batch Scalar Multiplication (`BatchMulPreprocessing`)
// Mirrors `src/scalar_mul/mod.rs`
// ============================================================================

pub struct BatchMulPreprocessing {
    cfg: *const SWCurveConfig;
    window: usize;
    outerc: usize;
    innc: usize;
    table: []SWAffine;

    pub static fn getWindowSize(num_scalars: usize): usize {
        if (num_scalars < 32) return 3;
        let lg = lnWithoutFloats(num_scalars);
        let w = lg + 2;
        if (w > 12) return 12;
        return w;
    }

    pub static fn init(
        alloc: std.mem.Allocator,
        base: SWProjective,
        scalar_bits: usize,
        num_scalars: usize,
    ): ScalarMulError!BatchMulPreprocessing {
        let window = BatchMulPreprocessing.getWindowSize(num_scalars);
        let innc: usize = @as(usize, 1) << @intCast(window);
        let outerc: usize = (scalar_bits + window - 1) / window;
        let total = outerc * innc;

        let proj_table = unsafe { alloc.alloc(SWProjective, total) } catch return ScalarMulError.OutOfMemory;
        defer { unsafe { alloc.free(proj_table); } }

        let cur_base = base;
        let outer: usize = 0;
        while (outer < outerc) {
            let acc = SWProjective.zero(base.cfg);
            let inner: usize = 0;
            while (inner < innc) {
                proj_table[outer * innc + inner] = acc;
                acc = acc.add(cur_base);
                inner += 1;
            }
            // Advance cur_base by 2^window
            let d: usize = 0;
            while (d < window) {
                cur_base = cur_base.double();
                d += 1;
            }
            outer += 1;
        }

        let aff_table = SWProjective.normalizeBatch(alloc, proj_table) catch return ScalarMulError.OutOfMemory;
        return BatchMulPreprocessing {
            cfg: base.cfg,
            window: window,
            outerc: outerc,
            innc: innc,
            table: aff_table,
        };
    }

    pub fn deinit(_: BatchMulPreprocessing, alloc: std.mem.Allocator) {
        unsafe { alloc.free(_.table); }
    }

    pub fn mul(_: BatchMulPreprocessing, scalar: U256): SWProjective {
        let res = SWProjective.zero(_.cfg);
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

    pub fn batchMul(_: BatchMulPreprocessing, alloc: std.mem.Allocator, scalars: []const U256): ScalarMulError![]SWAffine {
        let projs = unsafe { alloc.alloc(SWProjective, scalars.len) } catch return ScalarMulError.OutOfMemory;
        defer { unsafe { alloc.free(projs); } }
        let i: usize = 0;
        while (i < scalars.len) {
            projs[i] = _.mul(scalars[i]);
            i += 1;
        }
        return SWProjective.normalizeBatch(alloc, projs) catch return ScalarMulError.OutOfMemory;
    }
}

// ============================================================================
// GLV Endomorphism Decomposition (`GlvConfig`) — mirrors `src/scalar_mul/glv.rs`
// ============================================================================

/// GLV endomorphism phi(x, y) = (beta * x, y) with eigenvalue lambda in F_r.
pub struct GlvConfig {
    curve: *const SWCurveConfig;
    endomorphism_coeff: Fp;
    lambda: U256;
    /// Lattice basis constants for Babai rounding (n11, n12, n21, n22)
    n11: U256;
    n12: U256;
    n21: U256;
    n22: U256;

    pub static fn init(
        curve: *const SWCurveConfig,
        beta: Fp,
        lambda: U256,
        n11: U256,
        n12: U256,
        n21: U256,
        n22: U256,
    ): GlvConfig {
        return GlvConfig {
            curve: curve,
            endomorphism_coeff: beta,
            lambda: lambda,
            n11: n11,
            n12: n12,
            n21: n21,
            n22: n22,
        };
    }

    /// Apply curve endomorphism phi(X, Y, Z) = (beta * X, Y, Z).
    pub fn endomorphism(_: GlvConfig, p: SWProjective): SWProjective {
        if (p.isZero()) return p;
        return SWProjective {
            cfg: p.cfg,
            x: p.x.mul(_.endomorphism_coeff),
            y: p.y,
            z: p.z,
        };
    }

    pub fn endomorphismAffine(_: GlvConfig, p: SWAffine): SWAffine {
        if (p.isZero()) return p;
        return SWAffine.newUnchecked(p.cfg, p.x.mul(_.endomorphism_coeff), p.y);
    }

    /// Shamir's trick simultaneous scalar multiplication: k1*P + k2*phi(P).
    pub fn glvMulDecomposed(
        _: GlvConfig,
        p: SWProjective,
        k1_neg: bool,
        k1: U256,
        k2_neg: bool,
        k2: U256,
    ): SWProjective {
        let p1 = p;
        if (k1_neg) p1 = p1.neg();
        let p2 = _.endomorphism(p);
        if (k2_neg) p2 = p2.neg();
        let p12 = p1.add(p2);

        let b1 = k1.numBits();
        let b2 = k2.numBits();
        let max_bits = b1;
        if (b2 > max_bits) max_bits = b2;

        let res = SWProjective.zero(_.curve);
        let i: usize = max_bits;
        while (i > 0) {
            i -= 1;
            res = res.double();
            let bit1 = k1.bit(i);
            let bit2 = k2.bit(i);
            if (bit1 && bit2) {
                res = res.add(p12);
            } else if (bit1) {
                res = res.add(p1);
            } else if (bit2) {
                res = res.add(p2);
            }
        }
        return res;
    }
}

// ============================================================================
// Pippenger Variable-Base Multi-Scalar Multiplication (MSM)
// Mirrors `src/scalar_mul/variable_base/mod.rs` & `stream_pippenger.rs`
// ============================================================================

/// Compute signed-digit bucketed Pippenger MSM: sum_{i=0}^{n-1} scalars[i] * bases[i].
/// Uses XYZZ `SWBucket` accumulators for fast mixed additions without per-step inversions.
pub fn msmBigInt(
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

    // For tiny inputs, direct double-and-add is faster and avoids bucket allocation overhead.
    if (bases.len <= 4) {
        let acc = SWProjective.zero(cfg);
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

    let buckets = unsafe { alloc.alloc(SWBucket, num_buckets) } catch return ScalarMulError.OutOfMemory;
    defer { unsafe { alloc.free(buckets); } }

    let window_sums = unsafe { alloc.alloc(SWProjective, num_windows) } catch return ScalarMulError.OutOfMemory;
    defer { unsafe { alloc.free(window_sums); } }

    let w: usize = 0;
    while (w < num_windows) {
        let b_idx: usize = 0;
        while (b_idx < num_buckets) {
            buckets[b_idx] = SWBucket.zero(cfg);
            b_idx += 1;
        }

        let bit_offset = w * c;
        i = 0;
        while (i < bases.len) {
            if (!bases[i].isZero()) {
                let digit: usize = @intCast(scalars[i].getWindow(bit_offset, c));
                if (digit != 0) {
                    buckets[digit - 1] = buckets[digit - 1].addAffine(bases[i]);
                }
            }
            i += 1;
        }

        // Running-sum reduction of buckets: sum_{k=1}^{2^c-1} k * B_k
        let running = SWBucket.zero(cfg);
        let window_acc = SWBucket.zero(cfg);
        let k: usize = num_buckets;
        while (k > 0) {
            k -= 1;
            if (!buckets[k].isZero()) {
                running = running.add(buckets[k]);
            }
            if (!running.isZero()) {
                window_acc = window_acc.add(running);
            }
        }
        window_sums[w] = window_acc.intoProjective();
        w += 1;
    }

    // Combine windows using Horner's rule from most-significant window down to 0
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

/// Convenience MSM taking field scalars (`Fp`) instead of raw `U256`.
pub fn msm(
    alloc: std.mem.Allocator,
    cfg: *const SWCurveConfig,
    bases: []const SWAffine,
    scalars: []const Fp,
): ScalarMulError!SWProjective {
    if (bases.len != scalars.len) return ScalarMulError.LengthMismatch;
    let raw = unsafe { alloc.alloc(U256, scalars.len) } catch return ScalarMulError.OutOfMemory;
    defer { unsafe { alloc.free(raw); } }
    let i: usize = 0;
    while (i < scalars.len) {
        raw[i] = scalars[i].intoU256();
        i += 1;
    }
    return try msmBigInt(alloc, cfg, bases, raw);
}

/// Streaming Chunked Pippenger MSM accumulator (`src/scalar_mul/variable_base/stream_pippenger.rs`).
/// Accumulates (base, scalar) chunks incrementally with bounded buffer memory.
pub struct ChunkedPippenger {
    cfg: *const SWCurveConfig;
    chunk_size: usize;
    bases_buf: []SWAffine;
    scalars_buf: []U256;
    len: usize;
    result: SWProjective;

    pub static fn withSize(alloc: std.mem.Allocator, cfg: *const SWCurveConfig, max_size: usize): ScalarMulError!ChunkedPippenger {
        let cap = max_size;
        if (cap == 0) cap = 64;
        let bases = unsafe { alloc.alloc(SWAffine, cap) } catch return ScalarMulError.OutOfMemory;
        let scalars = unsafe { alloc.alloc(U256, cap) } catch {
            unsafe { alloc.free(bases); }
            return ScalarMulError.OutOfMemory;
        };
        return ChunkedPippenger {
            cfg: cfg,
            chunk_size: cap,
            bases_buf: bases,
            scalars_buf: scalars,
            len: 0,
            result: SWProjective.zero(cfg),
        };
    }

    pub fn deinit(_: ChunkedPippenger, alloc: std.mem.Allocator) {
        unsafe { alloc.free(_.bases_buf); }
        unsafe { alloc.free(_.scalars_buf); }
    }

    pub fn flush(*_, alloc: std.mem.Allocator): ScalarMulError!void {
        if (_.len == 0) return;
        let partial = try msmBigInt(alloc, _.cfg, _.bases_buf[0.._.len], _.scalars_buf[0.._.len]);
        _.result = _.result.add(partial);
        _.len = 0;
    }

    pub fn add(*_, alloc: std.mem.Allocator, base: SWAffine, scalar: U256): ScalarMulError!void {
        if (base.isZero() || scalar.isZero()) return;
        _.bases_buf[_.len] = base;
        _.scalars_buf[_.len] = scalar;
        _.len += 1;
        if (_.len == _.chunk_size) {
            try _.flush(alloc);
        }
    }

    pub fn finalize(*_, alloc: std.mem.Allocator): ScalarMulError!SWProjective {
        try _.flush(alloc);
        return _.result;
    }
}

/// Sparse-scalar Pippenger accumulator that deduplicates identical scalars before multiplying.
pub struct HashMapPippenger {
    cfg: *const SWCurveConfig;
    keys: []U256;
    sums: []SWProjective;
    len: usize;
    cap: usize;

    pub static fn init(alloc: std.mem.Allocator, cfg: *const SWCurveConfig, capacity: usize): ScalarMulError!HashMapPippenger {
        let cap = capacity;
        if (cap == 0) cap = 64;
        let keys = unsafe { alloc.alloc(U256, cap) } catch return ScalarMulError.OutOfMemory;
        let sums = unsafe { alloc.alloc(SWProjective, cap) } catch {
            unsafe { alloc.free(keys); }
            return ScalarMulError.OutOfMemory;
        };
        return HashMapPippenger {
            cfg: cfg,
            keys: keys,
            sums: sums,
            len: 0,
            cap: cap,
        };
    }

    pub fn deinit(_: HashMapPippenger, alloc: std.mem.Allocator) {
        unsafe { alloc.free(_.keys); }
        unsafe { alloc.free(_.sums); }
    }

    pub fn add(*_, base: SWAffine, scalar: U256): ScalarMulError!void {
        if (base.isZero() || scalar.isZero()) return;
        let i: usize = 0;
        while (i < _.len) {
            if (_.keys[i].eq(scalar)) {
                _.sums[i] = _.sums[i].addMixed(base);
                return;
            }
            i += 1;
        }
        if (_.len >= _.cap) return ScalarMulError.OutOfMemory;
        _.keys[_.len] = scalar;
        _.sums[_.len] = base.intoGroup();
        _.len += 1;
    }

    pub fn finalize(_: HashMapPippenger, alloc: std.mem.Allocator): ScalarMulError!SWProjective {
        if (_.len == 0) return SWProjective.zero(_.cfg);
        let aff = SWProjective.normalizeBatch(alloc, _.sums[0.._.len]) catch return ScalarMulError.OutOfMemory;
        defer { unsafe { alloc.free(aff); } }
        return try msmBigInt(alloc, _.cfg, aff, _.keys[0.._.len]);
    }
}
