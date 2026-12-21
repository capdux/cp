// packages/p521/src/hash2curve.cp
// Ported from p521@0.14.1 `src/arithmetic/hash2curve.rs`
// RFC 9380 Hash-to-Curve for NIST P-521 (suite `P521_XMD:SHA-512_SSWU_RO_` and `P521_XMD:SHA-512_SSWU_NU_`):
// - `expandMessageXmdSha512` (reusing `cap:crypto` `sha512Raw`)
// - `hashToFieldP521` (L = 98 bytes per field element for 256-bit security level)
// - `mapToCurveSimpleSwu` (Simplified SWU with Z = -4 for P-521)
// - `hashToCurve`, `encodeToCurve`, `hashToScalar`
// - OPRF `P521-SHA512` (RFC 9497) and PKCS#8 / SPKI OID `1.3.132.0.35` helpers

import { sha512Raw } from "cap:crypto";
import { P521Error, U576 } from "./u576.cp";
import { FieldElement, SqrtRatioResult } from "./field.cp";
import { Scalar } from "./scalar.cp";
import { AffinePoint, ProjectivePoint, p521CoeffA, p521CoeffB, evalCurveRhs } from "./point.cp";

/// RFC 9380 security parameter L = ceil((ceil(log2(p)) + k) / 8) = ceil((521 + 256) / 8) = 98 bytes.
pub const P521_HASH_TO_FIELD_L: usize = 98;

/// RFC 9497 OPRF suite identifier for P-521.
pub const P521_OPRF_ID: string = "P521-SHA512";

/// SEC 2 / RFC 5480 OID for secp521r1 (1.3.132.0.35).
pub const P521_OID_STR: string = "1.3.132.0.35";

/// DER encoding of OID 1.3.132.0.35: `06 05 2B 81 04 00 23`.
pub const P521_OID_DER: [7]u8 = [0x06, 0x05, 0x2B, 0x81, 0x04, 0x00, 0x23];

/// RFC 9380 Section 5.3.1 `expand_message_xmd` using SHA-512 (b_in_bytes = 64, r_in_bytes = 128).
pub fn expandMessageXmdSha512(
    alloc: std.mem.Allocator,
    msg: []const u8,
    dst: []const u8,
    len_in_bytes: usize,
): P521Error![]u8 {
    if (len_in_bytes == 0 || len_in_bytes > 65535) return P521Error.InvalidLength;
    let b_in_bytes: usize = 64;
    let r_in_bytes: usize = 128;
    let ell: usize = (len_in_bytes + b_in_bytes - 1) / b_in_bytes;
    if (ell > 255) return P521Error.InvalidLength;

    let dst_buf: [256]u8 = undefined;
    let dst_len: usize = 0;
    if (dst.len > 255) {
        let prefix = "H2C-OVERSIZE-DST-";
        let tmp = unsafe { alloc.alloc(u8, prefix.len + dst.len) } catch return P521Error.OutOfMemory;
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
        let h: [64]u8 = undefined;
        sha512Raw(&h, tmp);
        i = 0;
        while (i < 64) {
            dst_buf[i] = h[i];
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
    let msg_prime = unsafe { alloc.alloc(u8, msg_prime_len) } catch return P521Error.OutOfMemory;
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

    let out = unsafe { alloc.alloc(u8, len_in_bytes) } catch return P521Error.OutOfMemory;
    let block_in = unsafe { alloc.alloc(u8, b_in_bytes + 1 + dst_len) } catch {
        unsafe { alloc.free(out); }
        return P521Error.OutOfMemory;
    };
    defer { unsafe { alloc.free(block_in); } }

    let prev: [64]u8 = undefined;
    let copied: usize = 0;
    let idx: usize = 1;
    while (idx <= ell) {
        let k: usize = 0;
        if (idx == 1) {
            while (k < 64) {
                block_in[k] = b0[k];
                k += 1;
            }
        } else {
            while (k < 64) {
                block_in[k] = b0[k] ^ prev[k];
                k += 1;
            }
        }
        block_in[64] = @intCast(idx);
        k = 0;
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

/// RFC 9380 `hash_to_field` for NIST P-521 (produces `count` elements in F_p with L = 98).
pub fn hashToFieldP521(
    alloc: std.mem.Allocator,
    msg: []const u8,
    dst: []const u8,
    count: usize,
): P521Error![]FieldElement {
    let total = count * P521_HASH_TO_FIELD_L;
    let uniform = try expandMessageXmdSha512(alloc, msg, dst, total);
    defer { unsafe { alloc.free(uniform); } }

    let out = unsafe { alloc.alloc(FieldElement, count) } catch return P521Error.OutOfMemory;
    let i: usize = 0;
    while (i < count) {
        let start = i * P521_HASH_TO_FIELD_L;
        out[i] = FieldElement.fromBeBytesReduced(uniform[start .. start + P521_HASH_TO_FIELD_L]);
        i += 1;
    }
    return out;
}

/// RFC 9380 Section 6.6.2 Simplified SWU map for NIST P-521 with Z = -4.
/// Straight-line constant-time formula matching `p521/src/arithmetic/hash2curve.rs`.
pub fn mapToCurveSimpleSwu(u: FieldElement): AffinePoint {
    let a = p521CoeffA();
    let b = p521CoeffB();
    let z = FieldElement.fromU64(4).neg(); // Z = -4
    let one = FieldElement.one();

    // tv1 = Z * u^2
    let tv1 = z.mul(u.square());
    // tv2 = tv1^2 + tv1
    let tv2 = tv1.square().add(tv1);
    // tv3 = B * (tv2 + 1)
    let tv3 = b.mul(tv2.add(one));
    // tv4 = A * (if tv2 == 0 { Z } else { -tv2 })
    let tv4 = a.mul(tv2.neg().ctSelect(z, tv2.isZero()));
    // tv2 = tv4^2
    tv2 = tv4.square();
    // tv6 = tv4 * tv2 = tv4^3
    let tv6 = tv4.mul(tv2);
    // tv5 = A * tv2
    let tv5 = a.mul(tv2);
    // tv2 = tv3^2 + tv5 (so tv2 * tv3 = tv3^3 + A * tv4^2 * tv3)
    let tv2_b = tv3.square().add(tv5);
    // tv2 = tv2 * tv3 + B * tv6  (gx1 numerator)
    let gx1_num = tv2_b.mul(tv3).add(b.mul(tv6));

    // x1 = tv3 / tv4, x2 = tv1 * x1
    let sr = FieldElement.sqrtRatio(gx1_num, tv6);
    let y1 = sr.value;
    let y2 = tv1.mul(u).mul(y1);

    let x_num = tv3.ctSelect(tv1.mul(tv3), !sr.is_square);
    let y_cand = y1.ctSelect(y2, !sr.is_square);
    let y_final = y_cand.ctSelect(y_cand.neg(), u.isOdd() != y_cand.isOdd());

    let tv4_inv = tv4.invert() catch FieldElement.zero();
    let x_final = x_num.mul(tv4_inv);
    return AffinePoint.newUnchecked(x_final, y_final);
}

/// RFC 9380 `P521_XMD:SHA-512_SSWU_RO_` (random oracle hash-to-curve: 2 field elements + point addition).
pub fn hashToCurve(alloc: std.mem.Allocator, msg: []const u8, dst: []const u8): P521Error!ProjectivePoint {
    let us = try hashToFieldP521(alloc, msg, dst, 2);
    defer { unsafe { alloc.free(us); } }
    let p0 = mapToCurveSimpleSwu(us[0]).toProjective();
    let p1 = mapToCurveSimpleSwu(us[1]).toProjective();
    return p0.add(p1);
}

/// RFC 9380 `P521_XMD:SHA-512_SSWU_NU_` (non-uniform encode-to-curve: 1 field element).
pub fn encodeToCurve(alloc: std.mem.Allocator, msg: []const u8, dst: []const u8): P521Error!ProjectivePoint {
    let us = try hashToFieldP521(alloc, msg, dst, 1);
    defer { unsafe { alloc.free(us); } }
    return mapToCurveSimpleSwu(us[0]).toProjective();
}

/// RFC 9380 `hash_to_scalar` for NIST P-521 (produces a uniform scalar in F_n).
pub fn hashToScalar(alloc: std.mem.Allocator, msg: []const u8, dst: []const u8): P521Error!Scalar {
    let uniform = try expandMessageXmdSha512(alloc, msg, dst, P521_HASH_TO_FIELD_L);
    defer { unsafe { alloc.free(uniform); } }
    return Scalar.fromBytesReduced(uniform);
}
