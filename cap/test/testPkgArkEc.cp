// cap/test/testPkgArkEc.cp — Core verification suite for ark-ec@0.6.0
import { test, expect } from "cap:test";
import {
    U256,
    FpConfig,
    Fp,
    Fp2Config,
    Fp2,
    Fp6Config,
    Fp6,
    Fp12Config,
    Fp12,
    batchInversion,
    U384,
    Fp384Config,
    Fp384,
    SWCurveConfig,
    SWAffine,
    SWProjective,
    SWBucket,
    TECurveConfig,
    TEAffine,
    TEProjective,
    DoubleOddConfig,
    DoubleOddAffine,
    DoubleOddProjective,
    WnafContext,
    BatchMulPreprocessing,
    msmBigInt,
    msmSignedBuckets,
    ChunkedPippenger,
    expandMessageXmdSha256,
    SWUConfig,
    MapToCurveBasedHasher,
    tryAndIncrementSW,
    G2CurveConfig,
    G2Affine,
    G2Projective,
    TwistType,
    BnConfig,
    Bls12Config,
    PairingOutput,
    serializeSWBatchCompressed,
    deserializeSWBatchCompressed,
} from "ark-ec";

const std = @import("std");

test("ark-ec: Fp256, Fp2, Fp6, Fp12 and batch inversion", () => {
    const alloc = std.testing.allocator;
    // Small prime p = 101 (p == 1 mod 4) and BN254-style prime p = 21888242871839275222246405745257275088696311157297823662689037894645226208583
    let bn_p = U256.fromLimbs(0x3C208C16D87CFD47, 0x97816A916871CA8D, 0xB85045B68181585D, 0x30644E72E131A029);
    let fp_cfg = FpConfig.init(bn_p, 3);

    let a = Fp.fromU64(&fp_cfg, 123456789);
    let b = Fp.fromU64(&fp_cfg, 987654321);
    let a_inv = try a.inverse();
    expect(a.mul(a_inv).isOne()).toBe(true);
    expect(a.add(b).sub(b).eq(a)).toBe(true);

    // Square root roundtrip
    let sq = a.square();
    let rt = try sq.sqrt();
    expect(rt.square().eq(sq)).toBe(true);

    // Batch inversion
    let elems: [4]Fp = [Fp.fromU64(&fp_cfg, 3), Fp.fromU64(&fp_cfg, 7), Fp.zero(&fp_cfg), Fp.fromU64(&fp_cfg, 19)];
    let orig: [4]Fp = [elems[0], elems[1], elems[2], elems[3]];
    try batchInversion(alloc, elems[0..4]);
    expect(elems[0].mul(orig[0]).isOne()).toBe(true);
    expect(elems[1].mul(orig[1]).isOne()).toBe(true);
    expect(elems[2].isZero()).toBe(true);
    expect(elems[3].mul(orig[3]).isOne()).toBe(true);

    // Fp2, Fp6, Fp12 tower invertibility
    let fp2_cfg = Fp2Config.initStandardNegOne(&fp_cfg);
    let x2 = Fp2.new(&fp2_cfg, Fp.fromU64(&fp_cfg, 5), Fp.fromU64(&fp_cfg, 11));
    let x2_inv = try x2.inverse();
    expect(x2.mul(x2_inv).isOne()).toBe(true);

    let fp6_cfg = Fp6Config.init(&fp2_cfg, Fp2.new(&fp2_cfg, Fp.fromU64(&fp_cfg, 9), Fp.one(&fp_cfg)));
    let x6 = Fp6.new(&fp6_cfg, x2, Fp2.one(&fp2_cfg), x2.double());
    let x6_inv = try x6.inverse();
    expect(x6.mul(x6_inv).isOne()).toBe(true);

    let fp12_cfg = Fp12Config.init(&fp6_cfg);
    let x12 = Fp12.new(&fp12_cfg, x6, Fp6.one(&fp6_cfg));
    let x12_inv = try x12.inverse();
    expect(x12.mul(x12_inv).isOne()).toBe(true);
});

test("ark-ec: Short Weierstrass BN254 G1 arithmetic, XYZZ buckets, serialization & MSM", () => {
    const alloc = std.testing.allocator;
    let bn_p = U256.fromLimbs(0x3C208C16D87CFD47, 0x97816A916871CA8D, 0xB85045B68181585D, 0x30644E72E131A029);
    let bn_r = U256.fromLimbs(0x43E1F593F0000001, 0x2833E84879B97091, 0xB85045B68181585D, 0x30644E72E131A029);
    let fp_cfg = FpConfig.init(bn_p, 3);
    let fr_cfg = FpConfig.init(bn_r, 5);

    // BN254 G1: y^2 = x^3 + 3, generator (1, 2)
    let curve = SWCurveConfig.init(
        &fp_cfg,
        &fr_cfg,
        Fp.zero(&fp_cfg),
        Fp.fromU64(&fp_cfg, 3),
        Fp.one(&fp_cfg),
        Fp.fromU64(&fp_cfg, 2),
        U256.one(),
    );

    let g = SWAffine.generator(&curve);
    expect(g.isOnCurve()).toBe(true);
    let g_proj = g.intoGroup();
    let g2 = g_proj.double();
    let g3 = g2.addMixed(g);
    let g3_mul = g_proj.mulBigInt(U256.fromU64(3));
    expect(g3.eq(g3_mul)).toBe(true);
    expect(g3.intoAffine().isOnCurve()).toBe(true);

    // XYZZ bucket check
    let bkt = SWBucket.fromAffine(g).addAffine(g).addAffine(g);
    expect(bkt.intoAffine().eq(g3.intoAffine())).toBe(true);

    // Compressed serialization roundtrip
    let comp = g3.intoAffine().serializeCompressed();
    let decoded = try SWAffine.deserializeCompressed(&curve, comp[0..32]);
    expect(decoded.eq(g3.intoAffine())).toBe(true);

    // Batch serialization
    let pts: [3]SWAffine = [g, g2.intoAffine(), g3.intoAffine()];
    let raw = try serializeSWBatchCompressed(alloc, pts[0..3]);
    defer alloc.free(raw);
    let back = try deserializeSWBatchCompressed(alloc, &curve, raw, false);
    defer alloc.free(back);
    expect(back[2].eq(g3.intoAffine())).toBe(true);

    // wNAF & Pippenger MSM & Signed-bucket MSM & ChunkedPippenger consistency
    let wnaf = try WnafContext.init(4);
    let w_res = try wnaf.mul(alloc, g_proj, U256.fromU64(42));
    expect(w_res.eq(g_proj.mulBigInt(U256.fromU64(42)))).toBe(true);

    let bases: [5]SWAffine = [g, g2.intoAffine(), g3.intoAffine(), g_proj.mulBigInt(U256.fromU64(5)).intoAffine(), g_proj.mulBigInt(U256.fromU64(7)).intoAffine()];
    let scalars: [5]U256 = [U256.fromU64(2), U256.fromU64(3), U256.fromU64(4), U256.fromU64(5), U256.fromU64(6)];
    // Expected: (1*2 + 2*3 + 3*4 + 5*5 + 7*6) * G = (2 + 6 + 12 + 25 + 42) * G = 87 * G
    let expected = g_proj.mulBigInt(U256.fromU64(87));
    let msm_res = try msmBigInt(alloc, &curve, bases[0..5], scalars[0..5]);
    expect(msm_res.eq(expected)).toBe(true);

    let signed_res = try msmSignedBuckets(alloc, &curve, bases[0..5], scalars[0..5]);
    expect(signed_res.eq(expected)).toBe(true);

    let chunked = try ChunkedPippenger.withSize(alloc, &curve, 2);
    defer chunked.deinit(alloc);
    let k: usize = 0;
    while (k < 5) {
        try chunked.add(alloc, bases[k], scalars[k]);
        k += 1;
    }
    let ch_res = try chunked.finalize(alloc);
    expect(ch_res.eq(expected)).toBe(true);

    // BatchMulPreprocessing
    let prep = try BatchMulPreprocessing.init(alloc, g_proj, 16, 4);
    defer prep.deinit(alloc);
    expect(prep.mul(U256.fromU64(87)).eq(expected)).toBe(true);
});

test("ark-ec: Twisted Edwards, Double-Odd, Hash-to-Curve & U384", () => {
    const alloc = std.testing.allocator;
    // Small prime p = 97 for exact Twisted Edwards & Double-Odd checks
    let p97 = FpConfig.init(U256.fromU64(97), 5);
    let r_dummy = FpConfig.init(U256.fromU64(19), 2);

    // Twisted Edwards: a = 1, d = 5 over F_97: x^2 + y^2 = 1 + 5*x^2*y^2
    // Check x = 3 => 9 + y^2 = 1 + 45*y^2 => 44*y^2 = 8 => 11*y^2 = 2 (mod 97)
    // inv(11) mod 97 = 53 (11*53 = 583 = 6*97 + 1), 2*53 = 106 = 9 = 3^2 => y = 3!
    // Check: 9 + 9 = 18; 1 + 5*9*9 = 406 = 4*97 + 18 => (3, 3) is on the curve!
    let te_cfg = TECurveConfig.init(
        &p97,
        &r_dummy,
        Fp.one(&p97),
        Fp.fromU64(&p97, 5),
        Fp.fromU64(&p97, 3),
        Fp.fromU64(&p97, 3),
        U256.one(),
    );
    let tp = TEAffine.generator(&te_cfg);
    expect(tp.isOnCurve()).toBe(true);
    let tp2 = tp.intoGroup().double();
    let tp3 = tp2.addMixed(tp);
    expect(tp3.eq(tp.intoGroup().mulBigInt(U256.fromU64(3)))).toBe(true);
    expect(tp3.intoAffine().isOnCurve()).toBe(true);

    // Double-Odd Jacobi quartic over F_97: a = 1, b = 3 => delta = 1 - 12 = -11 = 86 (QNR mod 97? check neutral & point)
    let do_cfg = DoubleOddConfig.init(&p97, &r_dummy, Fp.one(&p97), Fp.fromU64(&p97, 3), Fp.one(&p97), Fp.zero(&p97));
    let id_do = DoubleOddAffine.identity(&do_cfg);
    expect(id_do.isOnCurve()).toBe(true);
    expect(id_do.intoGroup().double().isZero()).toBe(true);

    // RFC 9380 expand_message_xmd + try-and-increment hash-to-curve on BN254 G1
    let xmd = try expandMessageXmdSha256(alloc, "hello ark-ec", "ARK-EC-TEST-DST", 48);
    defer alloc.free(xmd);
    expect(xmd.len).toBe(@as(usize, 48));

    let bn_p = U256.fromLimbs(0x3C208C16D87CFD47, 0x97816A916871CA8D, 0xB85045B68181585D, 0x30644E72E131A029);
    let bn_r = U256.fromLimbs(0x43E1F593F0000001, 0x2833E84879B97091, 0xB85045B68181585D, 0x30644E72E131A029);
    let fp_cfg = FpConfig.init(bn_p, 3);
    let fr_cfg = FpConfig.init(bn_r, 5);
    let curve = SWCurveConfig.init(&fp_cfg, &fr_cfg, Fp.zero(&fp_cfg), Fp.fromU64(&fp_cfg, 3), Fp.one(&fp_cfg), Fp.fromU64(&fp_cfg, 2), U256.one());
    let h_pt = try tryAndIncrementSW(alloc, &curve, "test-message", "DST");
    expect(h_pt.isOnCurve()).toBe(true);

    // U384 prime field sanity check
    let fp384_cfg = Fp384Config.init(U384.fromU64(101));
    let u1 = Fp384.fromU64(&fp384_cfg, 17);
    let u1_inv = try u1.inverse();
    expect(u1.mul(u1_inv).isOne()).toBe(true);
});
