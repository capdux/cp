// packages/ark-ec/src/curve_serialization.cp
// Canonical batch serialization/deserialization (compressed & uncompressed), G2 serialization,
// multi-pairing product verification, and affine/projective utility conversions for ark-ec@0.6.0.

import { U256, FpConfig, Fp, Fp2Config, Fp2, Fp12Config, Fp12 } from "./field.cp";
import { SWCurveConfig, SWAffine, SWProjective, SWError, SWFlags, swFlagsFromByte, swFlagsToByte, swFlagsIsInfinity, swFlagsIsNegative } from "./short_weierstrass.cp";
import { TECurveConfig, TEAffine, TEProjective, TEError } from "./twisted_edwards.cp";
import { DoubleOddConfig, DoubleOddAffine, DoubleOddProjective, DoubleOddError } from "./double_odd.cp";
import { G2CurveConfig, G2Affine, G2Projective, BnConfig, Bls12Config, PairingOutput, PairingError } from "./pairing.cp";

pub err SerializationError {
    InvalidLength,
    InvalidPoint,
    InvalidFlags,
    NotInSubgroup,
    OutOfMemory,
}

/// Serialize a slice of Short Weierstrass affine points in compressed format (32 bytes each).
pub fn serializeSWBatchCompressed(alloc: std.mem.Allocator, points: []const SWAffine): SerializationError![]u8 {
    let out = unsafe { alloc.alloc(u8, points.len * 32) } catch return SerializationError.OutOfMemory;
    let i: usize = 0;
    while (i < points.len) {
        let bytes = points[i].serializeCompressed();
        let j: usize = 0;
        while (j < 32) {
            out[i * 32 + j] = bytes[j];
            j += 1;
        }
        i += 1;
    }
    return out;
}

/// Deserialize a contiguous byte buffer into a slice of Short Weierstrass affine points (compressed).
pub fn deserializeSWBatchCompressed(
    alloc: std.mem.Allocator,
    cfg: *const SWCurveConfig,
    bytes: []const u8,
    check_subgroup: bool,
): SerializationError![]SWAffine {
    if ((bytes.len % 32) != 0) return SerializationError.InvalidLength;
    let count = bytes.len / 32;
    let out = unsafe { alloc.alloc(SWAffine, count) } catch return SerializationError.OutOfMemory;
    let i: usize = 0;
    while (i < count) {
        let pt = SWAffine.deserializeCompressed(cfg, bytes[i * 32 .. (i + 1) * 32]) catch {
            unsafe { alloc.free(out); }
            return SerializationError.InvalidPoint;
        };
        if (check_subgroup && !pt.isInCorrectSubgroupAssumingOnCurve()) {
            unsafe { alloc.free(out); }
            return SerializationError.NotInSubgroup;
        }
        out[i] = pt;
        i += 1;
    }
    return out;
}

/// Serialize a slice of Short Weierstrass affine points in uncompressed format (64 bytes each).
pub fn serializeSWBatchUncompressed(alloc: std.mem.Allocator, points: []const SWAffine): SerializationError![]u8 {
    let out = unsafe { alloc.alloc(u8, points.len * 64) } catch return SerializationError.OutOfMemory;
    let i: usize = 0;
    while (i < points.len) {
        let bytes = points[i].serializeUncompressed();
        let j: usize = 0;
        while (j < 64) {
            out[i * 64 + j] = bytes[j];
            j += 1;
        }
        i += 1;
    }
    return out;
}

/// Deserialize uncompressed Short Weierstrass affine points (64 bytes each).
pub fn deserializeSWBatchUncompressed(
    alloc: std.mem.Allocator,
    cfg: *const SWCurveConfig,
    bytes: []const u8,
    check_subgroup: bool,
): SerializationError![]SWAffine {
    if ((bytes.len % 64) != 0) return SerializationError.InvalidLength;
    let count = bytes.len / 64;
    let out = unsafe { alloc.alloc(SWAffine, count) } catch return SerializationError.OutOfMemory;
    let i: usize = 0;
    while (i < count) {
        let pt = SWAffine.deserializeUncompressed(cfg, bytes[i * 64 .. (i + 1) * 64]) catch {
            unsafe { alloc.free(out); }
            return SerializationError.InvalidPoint;
        };
        if (check_subgroup && !pt.isInCorrectSubgroupAssumingOnCurve()) {
            unsafe { alloc.free(out); }
            return SerializationError.NotInSubgroup;
        }
        out[i] = pt;
        i += 1;
    }
    return out;
}

/// Serialize a slice of Twisted Edwards affine points in compressed format (32 bytes each).
pub fn serializeTEBatchCompressed(alloc: std.mem.Allocator, points: []const TEAffine): SerializationError![]u8 {
    let out = unsafe { alloc.alloc(u8, points.len * 32) } catch return SerializationError.OutOfMemory;
    let i: usize = 0;
    while (i < points.len) {
        let bytes = points[i].serializeCompressed();
        let j: usize = 0;
        while (j < 32) {
            out[i * 32 + j] = bytes[j];
            j += 1;
        }
        i += 1;
    }
    return out;
}

/// Deserialize compressed Twisted Edwards affine points (32 bytes each).
pub fn deserializeTEBatchCompressed(
    alloc: std.mem.Allocator,
    cfg: *const TECurveConfig,
    bytes: []const u8,
    check_subgroup: bool,
): SerializationError![]TEAffine {
    if ((bytes.len % 32) != 0) return SerializationError.InvalidLength;
    let count = bytes.len / 32;
    let out = unsafe { alloc.alloc(TEAffine, count) } catch return SerializationError.OutOfMemory;
    let i: usize = 0;
    while (i < count) {
        let pt = TEAffine.deserializeCompressed(cfg, bytes[i * 32 .. (i + 1) * 32]) catch {
            unsafe { alloc.free(out); }
            return SerializationError.InvalidPoint;
        };
        if (check_subgroup && !pt.isInCorrectSubgroupAssumingOnCurve()) {
            unsafe { alloc.free(out); }
            return SerializationError.NotInSubgroup;
        }
        out[i] = pt;
        i += 1;
    }
    return out;
}

/// Serialize a slice of Double-Odd affine points in compressed format (32 bytes each).
pub fn serializeDoubleOddBatchCompressed(alloc: std.mem.Allocator, points: []const DoubleOddAffine): SerializationError![]u8 {
    let out = unsafe { alloc.alloc(u8, points.len * 32) } catch return SerializationError.OutOfMemory;
    let i: usize = 0;
    while (i < points.len) {
        let bytes = points[i].serializeCompressed();
        let j: usize = 0;
        while (j < 32) {
            out[i * 32 + j] = bytes[j];
            j += 1;
        }
        i += 1;
    }
    return out;
}

/// Deserialize compressed Double-Odd affine points (32 bytes each).
pub fn deserializeDoubleOddBatchCompressed(
    alloc: std.mem.Allocator,
    cfg: *const DoubleOddConfig,
    bytes: []const u8,
): SerializationError![]DoubleOddAffine {
    if ((bytes.len % 32) != 0) return SerializationError.InvalidLength;
    let count = bytes.len / 32;
    let out = unsafe { alloc.alloc(DoubleOddAffine, count) } catch return SerializationError.OutOfMemory;
    let i: usize = 0;
    while (i < count) {
        let pt = DoubleOddAffine.deserializeCompressed(cfg, bytes[i * 32 .. (i + 1) * 32]) catch {
            unsafe { alloc.free(out); }
            return SerializationError.InvalidPoint;
        };
        out[i] = pt;
        i += 1;
    }
    return out;
}

/// Serialize a G2 affine point uncompressed (128 bytes: x.c0 || x.c1 || y.c0 || y.c1, flag in byte 127).
pub fn serializeG2Uncompressed(p: G2Affine): [128]u8 {
    let out: [128]u8 = undefined;
    let i: usize = 0;
    while (i < 128) {
        out[i] = 0;
        i += 1;
    }
    if (p.isZero()) {
        out[127] = swFlagsToByte(SWFlags.PointAtInfinity);
        return out;
    }
    let x0 = p.x.c0.intoU256().toLeBytes();
    let x1 = p.x.c1.intoU256().toLeBytes();
    let y0 = p.y.c0.intoU256().toLeBytes();
    let y1 = p.y.c1.intoU256().toLeBytes();
    i = 0;
    while (i < 32) {
        out[i] = x0[i];
        out[32 + i] = x1[i];
        out[64 + i] = y0[i];
        out[96 + i] = y1[i];
        i += 1;
    }
    return out;
}

/// Deserialize an uncompressed G2 affine point (128 bytes).
pub fn deserializeG2Uncompressed(cfg: *const G2CurveConfig, bytes: []const u8): SerializationError!G2Affine {
    if (bytes.len != 128) return SerializationError.InvalidLength;
    let flags = swFlagsFromByte(bytes[127]) catch return SerializationError.InvalidFlags;
    if (swFlagsIsInfinity(flags)) {
        return G2Affine.identity(cfg);
    }
    let y1_buf: [32]u8 = undefined;
    let i: usize = 0;
    while (i < 32) {
        y1_buf[i] = bytes[96 + i];
        i += 1;
    }
    y1_buf[31] &= 0x3F;

    let x0_u = U256.fromLeBytes(bytes[0..32]) catch return SerializationError.InvalidPoint;
    let x1_u = U256.fromLeBytes(bytes[32..64]) catch return SerializationError.InvalidPoint;
    let y0_u = U256.fromLeBytes(bytes[64..96]) catch return SerializationError.InvalidPoint;
    let y1_u = U256.fromLeBytes(y1_buf[0..32]) catch return SerializationError.InvalidPoint;

    let mod = cfg.fp2.fp.modulus;
    if (x0_u.ge(mod) || x1_u.ge(mod) || y0_u.ge(mod) || y1_u.ge(mod)) {
        return SerializationError.InvalidPoint;
    }
    let x = Fp2.new(cfg.fp2, Fp.fromU256(cfg.fp2.fp, x0_u), Fp.fromU256(cfg.fp2.fp, x1_u));
    let y = Fp2.new(cfg.fp2, Fp.fromU256(cfg.fp2.fp, y0_u), Fp.fromU256(cfg.fp2.fp, y1_u));
    let pt = G2Affine.newUnchecked(cfg, x, y);
    if (!pt.isOnCurve()) return SerializationError.InvalidPoint;
    return pt;
}

/// Batch convert Short Weierstrass affine points into projective coordinates.
pub fn swAffineBatchToProjective(alloc: std.mem.Allocator, points: []const SWAffine): SerializationError![]SWProjective {
    let out = unsafe { alloc.alloc(SWProjective, points.len) } catch return SerializationError.OutOfMemory;
    let i: usize = 0;
    while (i < points.len) {
        out[i] = points[i].intoGroup();
        i += 1;
    }
    return out;
}

/// Batch convert Twisted Edwards affine points into extended projective coordinates.
pub fn teAffineBatchToProjective(alloc: std.mem.Allocator, points: []const TEAffine): SerializationError![]TEProjective {
    let out = unsafe { alloc.alloc(TEProjective, points.len) } catch return SerializationError.OutOfMemory;
    let i: usize = 0;
    while (i < points.len) {
        out[i] = points[i].intoGroup();
        i += 1;
    }
    return out;
}

/// Batch convert Double-Odd affine points into extended projective coordinates.
pub fn doubleOddAffineBatchToProjective(alloc: std.mem.Allocator, points: []const DoubleOddAffine): SerializationError![]DoubleOddProjective {
    let out = unsafe { alloc.alloc(DoubleOddProjective, points.len) } catch return SerializationError.OutOfMemory;
    let i: usize = 0;
    while (i < points.len) {
        out[i] = points[i].intoGroup();
        i += 1;
    }
    return out;
}

/// Check BN pairing product identity: prod_i e(P_i, Q_i) == 1 in G_T.
pub fn bnPairingProductIsOne(
    bn: *const BnConfig,
    ps: []const SWAffine,
    qs: []const G2Affine,
): PairingError!bool {
    let ml = try bn.multiMillerLoop(ps, qs);
    let easy = try bn.finalExponentiationEasy(ml.val);
    let out = PairingOutput.new(easy.powU64(bn.x));
    return out.isZero();
}

/// Check BLS12 pairing equality: e(P1, Q1) == e(P2, Q2).
pub fn bls12PairingEqual(
    bls: *const Bls12Config,
    p1: SWAffine,
    q1: G2Affine,
    p2: SWAffine,
    q2: G2Affine,
): PairingError!bool {
    let e1 = try bls.pairing(p1, q1);
    let e2 = try bls.pairing(p2, q2);
    return e1.eq(e2);
}

/// Check BN pairing equality: e(P1, Q1) == e(P2, Q2).
pub fn bnPairingEqual(
    bn: *const BnConfig,
    p1: SWAffine,
    q1: G2Affine,
    p2: SWAffine,
    q2: G2Affine,
): PairingError!bool {
    let e1 = try bn.pairing(p1, q1);
    let e2 = try bn.pairing(p2, q2);
    return e1.eq(e2);
}

/// Compute scalar multiplication by big-endian boolean bit slice on SWProjective.
pub fn swMulBitsBe(base: SWProjective, bits_be: []const bool): SWProjective {
    let res = SWProjective.zero(base.cfg);
    let started = false;
    let i: usize = 0;
    while (i < bits_be.len) {
        if (started) {
            res = res.double();
        }
        if (bits_be[i]) {
            started = true;
            res = res.add(base);
        }
        i += 1;
    }
    return res;
}

/// Compute scalar multiplication by big-endian boolean bit slice on TEProjective.
pub fn teMulBitsBe(base: TEProjective, bits_be: []const bool): TEProjective {
    let res = TEProjective.zero(base.cfg);
    let started = false;
    let i: usize = 0;
    while (i < bits_be.len) {
        if (started) {
            res = res.double();
        }
        if (bits_be[i]) {
            started = true;
            res = res.add(base);
        }
        i += 1;
    }
    return res;
}

/// Compute scalar multiplication by big-endian boolean bit slice on DoubleOddProjective.
pub fn doubleOddMulBitsBe(base: DoubleOddProjective, bits_be: []const bool): DoubleOddProjective {
    let res = DoubleOddProjective.zero(base.cfg);
    let started = false;
    let i: usize = 0;
    while (i < bits_be.len) {
        if (started) {
            res = res.double();
        }
        if (bits_be[i]) {
            started = true;
            res = res.add(base);
        }
        i += 1;
    }
    return res;
}

/// Compute scalar multiplication by big-endian boolean bit slice on G2Projective.
pub fn g2MulBitsBe(base: G2Projective, bits_be: []const bool): G2Projective {
    let res = G2Projective.zero(base.cfg);
    let started = false;
    let i: usize = 0;
    while (i < bits_be.len) {
        if (started) {
            res = res.double();
        }
        if (bits_be[i]) {
            started = true;
            res = res.add(base);
        }
        i += 1;
    }
    return res;
}

/// Compute random-looking deterministic generator multiple k*G for testing & blinding.
pub fn swScalarMulU64(base: SWProjective, k: u64): SWProjective {
    return base.mulBigInt(U256.fromU64(k));
}

pub fn teScalarMulU64(base: TEProjective, k: u64): TEProjective {
    return base.mulBigInt(U256.fromU64(k));
}

pub fn doubleOddScalarMulU64(base: DoubleOddProjective, k: u64): DoubleOddProjective {
    return base.mulBigInt(U256.fromU64(k));
}

pub fn g2ScalarMulU64(base: G2Projective, k: u64): G2Projective {
    return base.mulBigInt(U256.fromU64(k));
}
