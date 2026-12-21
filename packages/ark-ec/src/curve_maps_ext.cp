// packages/ark-ec/src/curve_maps_ext.cp
// Extended curve maps, G2 hash-to-curve over Fp2, cofactor clearing & subgroup verification,
// batch point operations, and curve isomorphism utilities for ark-ec@0.6.0.

import { sha256Raw, sha512Raw } from "cap:crypto";
import { U256, FpConfig, Fp, Fp2Config, Fp2, FieldError } from "./field.cp";
import { SWCurveConfig, SWAffine, SWProjective, SWError } from "./short_weierstrass.cp";
import { TECurveConfig, TEAffine, TEProjective } from "./twisted_edwards.cp";
import { DoubleOddConfig, DoubleOddAffine, DoubleOddProjective } from "./double_odd.cp";
import { G2CurveConfig, G2Affine, G2Projective } from "./pairing.cp";
import { HashToCurveError, expandMessageXmdSha256, Elligator2Config } from "./hashing.cp";

// ============================================================================
// RFC 9380 expand_message_xmd with SHA-512 (b_in_bytes = 64, r_in_bytes = 128)
// ============================================================================

pub fn expandMessageXmdSha512(
    alloc: std.mem.Allocator,
    msg: []const u8,
    dst: []const u8,
    len_in_bytes: usize,
): HashToCurveError![]u8 {
    if (len_in_bytes == 0 || len_in_bytes > 65535) return HashToCurveError.InvalidParameter;
    let b_in_bytes: usize = 64;
    let r_in_bytes: usize = 128;
    let ell: usize = (len_in_bytes + b_in_bytes - 1) / b_in_bytes;
    if (ell > 255) return HashToCurveError.InvalidParameter;

    let dst_buf: [256]u8 = undefined;
    let dst_len: usize = 0;
    if (dst.len > 255) {
        let prefix = "H2C-OVERSIZE-DST-";
        let tmp = unsafe { alloc.alloc(u8, prefix.len + dst.len) } catch return HashToCurveError.OutOfMemory;
        defer { unsafe { alloc.free(tmp); } }
        let i: usize = 0;
        while (i < prefix.len) {
            tmp[i] = prefix[i];
            i += 1;
        }
        i = 0;
        while (i < dst.len) {
            tmp[prefix.len + i] = dst[i];
            i += 1;
        }
        let hashed: [64]u8 = undefined;
        sha512Raw(&hashed, tmp);
        i = 0;
        while (i < 64) {
            dst_buf[i] = hashed[i];
            i += 1;
        }
        dst_buf[64] = 64;
        dst_len = 65;
    } else {
        let i: usize = 0;
        while (i < dst.len) {
            dst_buf[i] = dst[i];
            i += 1;
        }
        dst_buf[dst.len] = @intCast(dst.len);
        dst_len = dst.len + 1;
    }

    let msg_prime_len = r_in_bytes + msg.len + 3 + dst_len;
    let msg_prime = unsafe { alloc.alloc(u8, msg_prime_len) } catch return HashToCurveError.OutOfMemory;
    defer { unsafe { alloc.free(msg_prime); } }
    let pos: usize = 0;
    while (pos < r_in_bytes) {
        msg_prime[pos] = 0;
        pos += 1;
    }
    let j: usize = 0;
    while (j < msg.len) {
        msg_prime[pos] = msg[j];
        pos += 1;
        j += 1;
    }
    msg_prime[pos] = @truncate(len_in_bytes >> 8);
    msg_prime[pos + 1] = @truncate(len_in_bytes & 0xFF);
    msg_prime[pos + 2] = 0;
    pos += 3;
    j = 0;
    while (j < dst_len) {
        msg_prime[pos] = dst_buf[j];
        pos += 1;
        j += 1;
    }

    let b0: [64]u8 = undefined;
    sha512Raw(&b0, msg_prime);

    let out = unsafe { alloc.alloc(u8, len_in_bytes) } catch return HashToCurveError.OutOfMemory;
    let block_in = unsafe { alloc.alloc(u8, b_in_bytes + 1 + dst_len) } catch {
        unsafe { alloc.free(out); }
        return HashToCurveError.OutOfMemory;
    };
    defer { unsafe { alloc.free(block_in); } }

    let prev: [64]u8 = undefined;
    let copied: usize = 0;
    let idx: usize = 1;
    while (idx <= ell) {
        if (idx == 1) {
            let k: usize = 0;
            while (k < 64) {
                block_in[k] = b0[k];
                k += 1;
            }
        } else {
            let k: usize = 0;
            while (k < 64) {
                block_in[k] = b0[k] ^ prev[k];
                k += 1;
            }
        }
        block_in[64] = @intCast(idx);
        let k: usize = 0;
        while (k < dst_len) {
            block_in[65 + k] = dst_buf[k];
            k += 1;
        }
        sha512Raw(&prev, block_in);

        k = 0;
        while (k < 64 && copied < len_in_bytes) {
            out[copied] = prev[k];
            copied += 1;
            k += 1;
        }
        idx += 1;
    }
    return out;
}

/// Hash arbitrary bytes to `count` elements of Fp2 using SHA-256 XMD expansion.
pub fn hashToFp2(
    alloc: std.mem.Allocator,
    fp2: *const Fp2Config,
    msg: []const u8,
    dst: []const u8,
    count: usize,
    l_bytes: usize,
): HashToCurveError![]Fp2 {
    let total_bytes = count * 2 * l_bytes;
    let uniform = try expandMessageXmdSha256(alloc, msg, dst, total_bytes);
    defer { unsafe { alloc.free(uniform); } }

    let elems = unsafe { alloc.alloc(Fp2, count) } catch return HashToCurveError.OutOfMemory;
    let i: usize = 0;
    while (i < count) {
        let off0 = (i * 2) * l_bytes;
        let off1 = (i * 2 + 1) * l_bytes;
        let c0 = Fp.fromBeBytesModOrder(fp2.fp, uniform[off0 .. off0 + l_bytes]);
        let c1 = Fp.fromBeBytesModOrder(fp2.fp, uniform[off1 .. off1 + l_bytes]);
        elems[i] = Fp2.new(fp2, c0, c1);
        i += 1;
    }
    return elems;
}

// ============================================================================
// Try-and-Increment Hash-to-Curve (Fallback for arbitrary Short Weierstrass curves)
// ============================================================================

/// Deterministic hash-and-check (try-and-increment) mapping onto any Short Weierstrass curve.
/// Hashes `msg || counter` via SHA-256 until x gives a valid curve point, then clears cofactor.
pub fn tryAndIncrementSW(
    alloc: std.mem.Allocator,
    curve: *const SWCurveConfig,
    msg: []const u8,
    dst: []const u8,
): HashToCurveError!SWAffine {
    let buf = unsafe { alloc.alloc(u8, dst.len + msg.len + 4) } catch return HashToCurveError.OutOfMemory;
    defer { unsafe { alloc.free(buf); } }
    let i: usize = 0;
    while (i < dst.len) {
        buf[i] = dst[i];
        i += 1;
    }
    i = 0;
    while (i < msg.len) {
        buf[dst.len + i] = msg[i];
        i += 1;
    }

    let counter: u32 = 0;
    while (counter < 65536) {
        buf[dst.len + msg.len + 0] = @truncate(counter >> 24);
        buf[dst.len + msg.len + 1] = @truncate(counter >> 16);
        buf[dst.len + msg.len + 2] = @truncate(counter >> 8);
        buf[dst.len + msg.len + 3] = @truncate(counter & 0xFF);

        let digest: [32]u8 = undefined;
        sha256Raw(&digest, buf);
        let x = Fp.fromBeBytesModOrder(curve.base_field, digest[0..32]);
        let greatest = (digest[0] & 1) == 1;
        let maybe_pt = SWAffine.getPointFromXUnchecked(curve, x, greatest) catch {
            counter += 1;
            continue;
        };
        return maybe_pt.clearCofactor();
    }
    return HashToCurveError.MapToCurveError;
}

// ============================================================================
// Twisted Edwards Hash-to-Curve via Elligator 2
// ============================================================================

pub struct TEHasher {
    te_cfg: *const TECurveConfig;
    elligator: Elligator2Config;
    dst: []const u8;
    l_bytes: usize;

    pub static fn init(
        te_cfg: *const TECurveConfig,
        elligator: Elligator2Config,
        dst: []const u8,
        l_bytes: usize,
    ): TEHasher {
        return TEHasher {
            te_cfg: te_cfg,
            elligator: elligator,
            dst: dst,
            l_bytes: l_bytes,
        };
    }

    pub fn hash(_: TEHasher, alloc: std.mem.Allocator, msg: []const u8): HashToCurveError!TEAffine {
        let uniform = try expandMessageXmdSha256(alloc, msg, _.dst, 2 * _.l_bytes);
        defer { unsafe { alloc.free(uniform); } }
        let u_zero = Fp.fromBeBytesModOrder(_.te_cfg.base_field, uniform[0.._.l_bytes]);
        let u_one = Fp.fromBeBytesModOrder(_.te_cfg.base_field, uniform[_.l_bytes .. 2 * _.l_bytes]);
        let p0 = try _.elligator.mapToTwistedEdwards(_.te_cfg, u_zero);
        let p1 = try _.elligator.mapToTwistedEdwards(_.te_cfg, u_one);
        return p0.intoGroup().addMixed(p1).intoAffine().clearCofactor();
    }
}

// ============================================================================
// Batch Group Utilities & Curve Validation Helpers
// ============================================================================

/// Sum a slice of Short Weierstrass affine points into a single projective accumulator.
pub fn sumSWAffine(cfg: *const SWCurveConfig, points: []const SWAffine): SWProjective {
    let acc = SWProjective.zero(cfg);
    let i: usize = 0;
    while (i < points.len) {
        acc = acc.addMixed(points[i]);
        i += 1;
    }
    return acc;
}

/// Sum a slice of Short Weierstrass projective points.
pub fn sumSWProjective(cfg: *const SWCurveConfig, points: []const SWProjective): SWProjective {
    let acc = SWProjective.zero(cfg);
    let i: usize = 0;
    while (i < points.len) {
        acc = acc.add(points[i]);
        i += 1;
    }
    return acc;
}

/// Sum a slice of Twisted Edwards affine points.
pub fn sumTEAffine(cfg: *const TECurveConfig, points: []const TEAffine): TEProjective {
    let acc = TEProjective.zero(cfg);
    let i: usize = 0;
    while (i < points.len) {
        acc = acc.addMixed(points[i]);
        i += 1;
    }
    return acc;
}

/// Sum a slice of Double-Odd affine points.
pub fn sumDoubleOddAffine(cfg: *const DoubleOddConfig, points: []const DoubleOddAffine): DoubleOddProjective {
    let acc = DoubleOddProjective.zero(cfg);
    let i: usize = 0;
    while (i < points.len) {
        acc = acc.addMixed(points[i]);
        i += 1;
    }
    return acc;
}

/// Verify that every point in a slice lies on the curve and in the prime-order subgroup.
pub fn validateSWSubgroupBatch(points: []const SWAffine): bool {
    let i: usize = 0;
    while (i < points.len) {
        if (!points[i].isOnCurve()) return false;
        if (!points[i].isInCorrectSubgroupAssumingOnCurve()) return false;
        i += 1;
    }
    return true;
}

/// Verify that every point in a Twisted Edwards slice lies on the curve and in the prime-order subgroup.
pub fn validateTESubgroupBatch(points: []const TEAffine): bool {
    let i: usize = 0;
    while (i < points.len) {
        if (!points[i].isOnCurve()) return false;
        if (!points[i].isInCorrectSubgroupAssumingOnCurve()) return false;
        i += 1;
    }
    return true;
}

/// Verify that every point in a Double-Odd slice satisfies the Jacobi quartic equation.
pub fn validateDoubleOddBatch(points: []const DoubleOddAffine): bool {
    let i: usize = 0;
    while (i < points.len) {
        if (!points[i].isOnCurve()) return false;
        i += 1;
    }
    return true;
}

/// Compute powers of a Short Weierstrass point: [P, 2*P, 4*P, ..., 2^{count-1}*P].
pub fn swDoublingChain(alloc: std.mem.Allocator, base: SWProjective, count: usize): SWError![]SWProjective {
    let out = unsafe { alloc.alloc(SWProjective, count) } catch return SWError.OutOfMemory;
    let cur = base;
    let i: usize = 0;
    while (i < count) {
        out[i] = cur;
        cur = cur.double();
        i += 1;
    }
    return out;
}

/// Compute multiples [0*P, 1*P, 2*P, ..., (count-1)*P] and batch-normalize to affine.
pub fn swMultiplesAffine(alloc: std.mem.Allocator, base: SWProjective, count: usize): SWError![]SWAffine {
    let projs = unsafe { alloc.alloc(SWProjective, count) } catch return SWError.OutOfMemory;
    defer { unsafe { alloc.free(projs); } }
    let cur = SWProjective.zero(base.cfg);
    let i: usize = 0;
    while (i < count) {
        projs[i] = cur;
        cur = cur.add(base);
        i += 1;
    }
    return try SWProjective.normalizeBatch(alloc, projs);
}
