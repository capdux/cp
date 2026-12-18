// cap/test/testPkgArkBn254.cp — Core verification suite for ark-bn254@0.6.0
import { test, expect } from "cap:test";
import {
    U256,
    Fp,
    Fp2,
    Fp6,
    Fp12,
    SWAffine,
    G2Affine,
    Bn254FieldTower,
    initFqConfig,
    initFrConfig,
    initFq2Config,
    initFq6Config,
    initFq12Config,
    initBn254G1Config,
    initBn254G1GlvConfig,
    initBn254G2Config,
    initBn254FrobeniusParams,
    initBn254PairingConfig,
    g2PPowerEndomorphism,
    g2IsInCorrectSubgroupAssumingOnCurve,
    mulFq2ByNonResidue,
    fq2Sqrt,
    BN254_X,
    BN254_ATE_LOOP_COUNT,
    BnG1Prepared,
    BnG2Prepared,
    bnMultiMillerLoopPrepared,
} from "ark-bn254";

const std = @import("std");

test("ark-bn254: Fq, Fr, Fq2, Fq6, Fq12 tower & Fq2 sqrt", () => {
    let fq_cfg = initFqConfig();
    let fr_cfg = initFrConfig();
    let fq2_cfg = initFq2Config(&fq_cfg);
    let fq6_cfg = initFq6Config(&fq2_cfg);
    let fq12_cfg = initFq12Config(&fq6_cfg);

    let tower = Bn254FieldTower.init();
    let a = tower.fqFromU64(42);
    let a_inv = try a.inverse();
    expect(a.mul(a_inv).isOne()).toBe(true);

    let s = tower.frFromU64(99999);
    let s_inv = try s.inverse();
    expect(s.mul(s_inv).isOne()).toBe(true);

    // Fq2 non-residue multiplication & sqrt
    let z = Fp2.new(&fq2_cfg, Fp.fromU64(&fq_cfg, 7), Fp.fromU64(&fq_cfg, 13));
    let z_sq = z.square();
    let z_rt = try fq2Sqrt(z_sq);
    expect(z_rt.square().eq(z_sq)).toBe(true);

    let nr = Fp2.new(&fq2_cfg, Fp.fromU64(&fq_cfg, 9), Fp.one(&fq_cfg));
    expect(mulFq2ByNonResidue(z).eq(z.mul(nr))).toBe(true);

    // Fq12 inverse
    let f6 = Fp6.new(&fq6_cfg, z, Fp2.one(&fq2_cfg), Fp2.zero(&fq2_cfg));
    let f12 = Fp12.new(&fq12_cfg, f6, Fp6.one(&fq6_cfg));
    let f12_inv = try f12.inverse();
    expect(f12.mul(f12_inv).isOne()).toBe(true);
});

test("ark-bn254: G1, G2 generators, GLV endomorphism, fast G2 subgroup check & pairing", () => {
    const alloc = std.testing.allocator;
    let fq_cfg = initFqConfig();
    let fr_cfg = initFrConfig();
    let fq2_cfg = initFq2Config(&fq_cfg);
    let fq6_cfg = initFq6Config(&fq2_cfg);
    let fq12_cfg = initFq12Config(&fq6_cfg);

    let g1_cfg = initBn254G1Config(&fq_cfg, &fr_cfg);
    let g2_cfg = initBn254G2Config(&fq2_cfg, &fr_cfg);

    // G1 generator (1, 2) on y^2 = x^3 + 3
    let g1 = SWAffine.generator(&g1_cfg);
    expect(g1.isOnCurve()).toBe(true);

    // G1 GLV endomorphism: phi(G1) == lambda * G1 (or cube root check: phi^3(G1) == G1)
    let glv = initBn254G1GlvConfig(&g1_cfg);
    let p1 = glv.endomorphism(g1.intoGroup());
    let p2 = glv.endomorphism(p1);
    let p3 = glv.endomorphism(p2);
    expect(p3.eq(g1.intoGroup())).toBe(true);
    expect(p1.intoAffine().isOnCurve()).toBe(true);

    // G2 generator on E'(Fq2) & fast subgroup check [6x^2]G2 == psi(G2)
    let g2 = G2Affine.generator(&g2_cfg);
    expect(g2.isOnCurve()).toBe(true);
    let psi_g2 = g2PPowerEndomorphism(g2);
    expect(psi_g2.isOnCurve()).toBe(true);
    expect(g2IsInCorrectSubgroupAssumingOnCurve(g2)).toBe(true);

    // BN254 pairing engine & prepared multi-Miller loop
    expect(BN254_X).toBe(@as(u64, 4965661367192848881));
    expect(BN254_ATE_LOOP_COUNT.len).toBe(@as(usize, 65));

    let bn_cfg = initBn254PairingConfig(&fq_cfg, &fq2_cfg, &fq6_cfg, &fq12_cfg, &g1_cfg, &g2_cfg);
    let frob = initBn254FrobeniusParams(&fq2_cfg);
    let p_prep = BnG1Prepared.fromAffine(g1);
    let q_prep = try BnG2Prepared.fromAffine(alloc, &bn_cfg, &frob, g2);
    defer q_prep.deinit(alloc);
    expect(q_prep.isZero()).toBe(false);
    expect(q_prep.numCoeffs() > 60).toBe(true);

    let ps: [1]BnG1Prepared = [p_prep];
    let qs: [1]BnG2Prepared = [q_prep];
    let ml = try bnMultiMillerLoopPrepared(alloc, &bn_cfg, ps[0..1], qs[0..1]);
    expect(ml.val.isZero()).toBe(false);

    // Pairing with identity yields target identity
    let pair_zero = try bn_cfg.pairing(SWAffine.identity(&g1_cfg), g2);
    expect(pair_zero.isZero()).toBe(true);
});
