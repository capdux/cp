// cap/test/testPkgP521.cp — Core verification suite for p521@0.14.1 (NIST P-521 / secp521r1)
import { test, expect } from "cap:test";
import {
    U576,
    FieldElement,
    FieldElement32,
    Scalar,
    NonZeroScalar,
    AffinePoint,
    ProjectivePoint,
    BasepointTable,
    SecretKey,
    PublicKey,
    diffieHellman,
    SigningKey,
    VerifyingKey,
    Signature,
    hashToCurve,
    encodeToCurve,
    hashToScalar,
    P521_OID_STR,
    P521_OPRF_ID,
} from "p521";

const std = @import("std");

test("p521: Mersenne field F_{2^521-1}, 32-bit limbs, inversion & square root", () => {
    let a = FieldElement.fromU64(0x123456789ABCDEF0);
    let b = FieldElement.fromU64(0xFEDCBA9876543210);

    // Additive & multiplicative identities
    expect(a.add(b).sub(b).eq(a)).toBe(true);
    expect(a.add(a.neg()).isZero()).toBe(true);

    // Fast Mersenne Fermat inversion: a * a^{-1} == 1
    let a_inv = try a.invert();
    expect(a.mul(a_inv).isOne()).toBe(true);

    // Fast Mersenne square root: sqrt(a^2)^2 == a^2
    let sq = a.square();
    let rt = try sq.sqrt();
    expect(rt.square().eq(sq)).toBe(true);

    // 66-byte big-endian roundtrip
    let bytes = a.toBytes();
    let decoded = try FieldElement.fromBytes(bytes[0..66]);
    expect(decoded.eq(a)).toBe(true);

    // 19-limb 32-bit representation roundtrip
    let f32 = FieldElement32.fromFieldElement(a);
    let back = f32.toFieldElement();
    expect(back.eq(a)).toBe(true);
});

test("p521: Scalar field F_n, Curve arithmetic, SEC1 codec & BasepointTable", () => {
    const alloc = std.testing.allocator;
    let s1 = Scalar.fromU64(123456789012345);
    let s2 = Scalar.fromU64(987654321098765);
    let s1_inv = try s1.invert();
    expect(s1.mul(s1_inv).isOne()).toBe(true);
    expect(s1.add(s2).sub(s2).eq(s1)).toBe(true);

    // Generator on curve, complete addition & doubling
    let g_aff = AffinePoint.generator();
    expect(g_aff.isOnCurve()).toBe(true);
    let g = ProjectivePoint.generator();
    let g2 = g.double();
    let g3 = g2.add(g);
    let g3_mul = g.mul(Scalar.fromU64(3));
    expect(g3.eq(g3_mul)).toBe(true);
    expect(g3.toAffine().isOnCurve()).toBe(true);

    // Complete addition edge cases: P + O == P, P + (-P) == O, P + P == 2P
    expect(g.add(ProjectivePoint.identity()).eq(g)).toBe(true);
    expect(g.add(g.neg()).isIdentity()).toBe(true);
    expect(g.add(g).eq(g2)).toBe(true);

    // SEC1 compressed (67B) & uncompressed (133B) roundtrip
    let p_aff = g3.toAffine();
    let comp = try p_aff.toSec1Compressed();
    let dec_comp = try AffinePoint.fromSec1Bytes(comp[0..67]);
    expect(dec_comp.eq(p_aff)).toBe(true);

    let uncomp = try p_aff.toSec1Uncompressed();
    let dec_uncomp = try AffinePoint.fromSec1Bytes(uncomp[0..133]);
    expect(dec_uncomp.eq(p_aff)).toBe(true);

    // BasepointTable matches direct scalar multiplication
    let tbl = try BasepointTable.init(alloc);
    defer tbl.deinit(alloc);
    let k = Scalar.fromU64(777777);
    expect(tbl.mul(k).eq(g.mul(k))).toBe(true);
});

test("p521: ECDH, ECDSA-SHA-512 (RFC 6979 + DER), and RFC 9380 Hash-to-Curve", () => {
    const alloc = std.testing.allocator;
    expect(P521_OID_STR).toBe("1.3.132.0.35");
    expect(P521_OPRF_ID).toBe("P521-SHA512");

    // ECDH key agreement: Alice * Bob_pub == Bob * Alice_pub
    let alice_nz = try NonZeroScalar.new(Scalar.fromU64(0x1122334455667788));
    let bob_nz = try NonZeroScalar.new(Scalar.fromU64(0x8877665544332211));
    let alice_sk = SecretKey.fromScalar(alice_nz);
    let bob_sk = SecretKey.fromScalar(bob_nz);
    let alice_pk = alice_sk.publicKey();
    let bob_pk = bob_sk.publicKey();

    let ss_ab = try diffieHellman(alice_nz, bob_pk.point);
    let ss_ba = try diffieHellman(bob_nz, alice_pk.point);
    expect(ss_ab.eq(ss_ba)).toBe(true);

    // ECDSA-SHA-512 sign, DER roundtrip, verify, and tamper rejection
    let sk = SigningKey.fromSecretKey(alice_sk);
    let vk = sk.verifyingKey();
    let msg = "NIST P-521 deterministic ECDSA-SHA-512 test message";
    let sig = try sk.sign(alloc, msg);
    expect(vk.verify(msg, sig)).toBe(true);
    expect(vk.verify("tampered message", sig)).toBe(false);

    // ASN.1 DER encode/decode roundtrip
    let der = try sig.toDer(alloc);
    defer alloc.free(der);
    let sig_from_der = try Signature.fromDer(der);
    expect(sig_from_der.eq(sig)).toBe(true);

    // RFC 9380 hash_to_curve, encode_to_curve, hash_to_scalar
    let h_pt = try hashToCurve(alloc, "hello p521", "P521_XMD:SHA-512_SSWU_RO_TEST");
    expect(h_pt.isIdentity()).toBe(false);
    expect(h_pt.toAffine().isOnCurve()).toBe(true);

    let e_pt = try encodeToCurve(alloc, "hello p521", "P521_XMD:SHA-512_SSWU_NU_TEST");
    expect(e_pt.toAffine().isOnCurve()).toBe(true);

    let h_sc = try hashToScalar(alloc, "hello p521", "P521_SCALAR_DST");
    expect(h_sc.isZero()).toBe(false);
});
