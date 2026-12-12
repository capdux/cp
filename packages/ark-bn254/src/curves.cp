// packages/ark-bn254/src/curves.cp
// Ported from ark-bn254@0.6.0 `src/curves/{mod,g1,g2}.rs`
// Complete BN254 G1, G2, GLV endomorphisms, fast G2 subgroup check ([p]P == [6x^2]P),
// Frobenius twist parameters, and Optimal Ate pairing configuration.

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
    SWCurveConfig,
    SWAffine,
    SWProjective,
    G2CurveConfig,
    G2Affine,
    G2Projective,
    TwistType,
    BnConfig,
    BnG1Prepared,
    BnG2Prepared,
    BnFrobeniusParams,
    MillerLoopOutput,
    PairingOutput,
    PairingError,
    bnMultiMillerLoopPrepared,
    bnFinalExponentiationFull,
    GlvConfig,
} from "ark-ec";

/// BN254 curve parameter x = 4965661367192848881 (positive).
pub const BN254_X: u64 = 4965661367192848881;
pub const BN254_X_IS_NEGATIVE: bool = false;

/// 6x + 2 NAF loop count (65 signed digits) matching `ark-bn254/src/curves/mod.rs`.
pub const BN254_ATE_LOOP_COUNT: [65]i8 = [
    0, 0, 0, 1, 0, 1, 0, -1, 0, 0, -1, 0, 0, 0, 1, 0, 0, -1, 0, -1, 0, 0, 0, 1, 0, -1, 0, 0, 0,
    0, -1, 0, 0, 1, 0, -1, 0, 0, 1, 0, 0, 0, 0, 0, -1, 0, 0, -1, 0, 1, 0, -1, 0, 0, 0, -1, 0,
    -1, 0, 0, 0, 1, 0, 1, 1,
];

/// Integer representation of 6*x^2 = t - 1 used in the fast G2 subgroup check.
pub fn bn254SixXSquared(): U256 {
    return U256.fromLimbs(17887900258952609094, 8020209761171036667, 0, 0);
}

/// G2 cofactor: (36*x^4 + 36*x^3 + 30*x^2 + 6*x + 1).
pub fn bn254G2Cofactor(): U256 {
    return U256.fromLimbs(
        0x345F2299C0F9FA8D,
        0x06CEECDA572A2489,
        0xB85045B68181585E,
        0x30644E72E131A029,
    );
}

/// G2 cofactor inverse mod r.
pub fn bn254G2CofactorInv(): U256 {
    return U256.fromLimbs(
        0x2E783E9D1C866389,
        0x316596F1725BE799,
        0x360A8EA9E19537DB,
        0x183227397098D015,
    );
}

/// G1 GLV endomorphism beta in Fq (cube root of unity).
pub fn bn254G1EndoCoeff(fq: *const FpConfig): Fp {
    return Fp.fromU256(
        fq,
        U256.fromLimbs(
            0xE4BD44E5607CFD48,
            0xC28F069FBB966E3D,
            0x5E6DD9E7E0ACCCB0,
            0x30644E72E131A029,
        ),
    );
}

/// G1 GLV eigenvalue lambda in Fr.
pub fn bn254G1Lambda(): U256 {
    return U256.fromLimbs(
        0xB8CA0B2D36636F23,
        0xCC37A73FEC2BC5E9,
        0x048B6E193FD84104,
        0x30644E72E131A029,
    );
}

/// G2 GLV eigenvalue lambda in Fr.
pub fn bn254G2Lambda(): U256 {
    return U256.fromLimbs(
        0x8B17EA66B99C90DD,
        0x5BFC41088D8DAAA7,
        0xB3C4D79D41A91758,
        0x0000000000000000,
    );
}

/// BN254 G1 curve configuration: y^2 = x^3 + 3 over Fq, generator (1, 2), cofactor 1.
pub fn initBn254G1Config(fq: *const FpConfig, fr: *const FpConfig): SWCurveConfig {
    return SWCurveConfig.init(
        fq,
        fr,
        Fp.zero(fq),
        Fp.fromU64(fq, 3),
        Fp.one(fq),
        Fp.fromU64(fq, 2),
        U256.one(),
    );
}

/// BN254 G1 GLV configuration.
pub fn initBn254G1GlvConfig(g1: *const SWCurveConfig): GlvConfig {
    let beta = bn254G1EndoCoeff(g1.base_field);
    let lambda = bn254G1Lambda();
    let n11 = U256.fromLimbs(0x6F4D8248EEB859FC, 0x0000000000000006, 0, 0);
    let n12 = U256.fromU64(9931322734385697763);
    let n21 = U256.fromU64(9931322734385697763);
    let n22 = U256.fromLimbs(0xF932C78E7B4A0E5F, 0x0000000000000006, 0, 0);
    return GlvConfig.init(g1, beta, lambda, n11, n12, n21, n22);
}

/// BN254 G2 curve coefficient b' = 3 / (9 + u) in Fq2.
pub fn bn254G2CoeffB(fq2: *const Fp2Config): Fp2 {
    let c0 = Fp.fromU256(
        fq2.fp,
        U256.fromLimbs(0x3267E6DC24A138E5, 0xB5B4C5E559DBEFA3, 0x81BE18991BE06AC3, 0x2B149D40CEB8AAAE),
    );
    let c1 = Fp.fromU256(
        fq2.fp,
        U256.fromLimbs(0xE4A2BD0685C315D2, 0xA74FA084E52D1852, 0xCD2CAFADEED8FDF4, 0x009713B03AF0FED4),
    );
    return Fp2.new(fq2, c0, c1);
}

/// BN254 G2 generator X coordinate in Fq2.
pub fn bn254G2GeneratorX(fq2: *const Fp2Config): Fp2 {
    let c0 = Fp.fromU256(
        fq2.fp,
        U256.fromLimbs(0x46DEBD5CD992F6ED, 0x674322D4F75EDADD, 0x426A00665E5C4479, 0x1800DEEF121F1E76),
    );
    let c1 = Fp.fromU256(
        fq2.fp,
        U256.fromLimbs(0x97E485B7AEF312C2, 0xF1AA493335A9E712, 0x7260BFB731FB5D25, 0x198E9393920D483A),
    );
    return Fp2.new(fq2, c0, c1);
}

/// BN254 G2 generator Y coordinate in Fq2.
pub fn bn254G2GeneratorY(fq2: *const Fp2Config): Fp2 {
    let c0 = Fp.fromU256(
        fq2.fp,
        U256.fromLimbs(0x4CE6CC0166FA7DAA, 0xE3D1E7690C43D37B, 0x4AAB71808DCB408F, 0x12C85EA5DB8C6DEB),
    );
    let c1 = Fp.fromU256(
        fq2.fp,
        U256.fromLimbs(0x55ACDADCD122975B, 0xBC4B313370B38EF3, 0xEC9E99AD690C3395, 0x090689D0585FF075),
    );
    return Fp2.new(fq2, c0, c1);
}

/// BN254 G2 curve configuration over Fq2.
pub fn initBn254G2Config(fq2: *const Fp2Config, fr: *const FpConfig): G2CurveConfig {
    return G2CurveConfig.init(
        fq2,
        fr,
        bn254G2CoeffB(fq2),
        bn254G2GeneratorX(fq2),
        bn254G2GeneratorY(fq2),
    );
}

/// BN254 Frobenius twist constants:
/// PSI_X = (u + 9)^{(q - 1)/3}, PSI_Y = (u + 9)^{(q - 1)/2}.
pub fn bn254TwistMulByQX(fq2: *const Fp2Config): Fp2 {
    let c0 = Fp.fromU256(
        fq2.fp,
        U256.fromLimbs(0x99E39557176F553D, 0xB78CC310C2C3330C, 0x4C0BEC3CF559B143, 0x2FB347984F7911F7),
    );
    let c1 = Fp.fromU256(
        fq2.fp,
        U256.fromLimbs(0x1665D51C640FCBA2, 0x32AE2A1D0B7C9DCE, 0x4BA4CC8BD75A0794, 0x16C9E55061EBAE20),
    );
    return Fp2.new(fq2, c0, c1);
}

pub fn bn254TwistMulByQY(fq2: *const Fp2Config): Fp2 {
    let c0 = Fp.fromU256(
        fq2.fp,
        U256.fromLimbs(0xDC54014671A0135A, 0xDBAAE0EDA9C95998, 0xDC5EC698B6E2F9B9, 0x063CF305489AF5DC),
    );
    let c1 = Fp.fromU256(
        fq2.fp,
        U256.fromLimbs(0x82D37F632623B0E3, 0x21807DC98FA25BD2, 0x0704B5A7EC796F2B, 0x07C03CBCAC41049A),
    );
    return Fp2.new(fq2, c0, c1);
}

/// Construct complete BN254 Frobenius parameters (pi and pi^2) for G2.
pub fn initBn254FrobeniusParams(fq2: *const Fp2Config): BnFrobeniusParams {
    let qx = bn254TwistMulByQX(fq2);
    let qy = bn254TwistMulByQY(fq2);
    let q2x = qx.frobeniusMap(1).mul(qx);
    let q2y = qy.frobeniusMap(1).mul(qy);
    return BnFrobeniusParams.init(qx, qy, q2x, q2y);
}

/// Untwist-Frobenius-twist endomorphism psi(P) on BN254 G2:
/// (x, y) -> (x^q * PSI_X, y^q * PSI_Y).
pub fn g2PPowerEndomorphism(q: G2Affine): G2Affine {
    if (q.isZero()) return q;
    let psi_x = bn254TwistMulByQX(q.cfg.fp2);
    let psi_y = bn254TwistMulByQY(q.cfg.fp2);
    let x = q.x.frobeniusMap(1).mul(psi_x);
    let y = q.y.frobeniusMap(1).mul(psi_y);
    return G2Affine.newUnchecked(q.cfg, x, y);
}

/// Fast G2 subgroup check (eprint 2022/352 Section 4.3):
/// Assuming P is on E'(Fq2), P is in the prime-order subgroup r iff [6*x^2]P == psi(P).
pub fn g2IsInCorrectSubgroupAssumingOnCurve(q: G2Affine): bool {
    if (q.isZero()) return true;
    let lhs = q.mulBigInt(bn254SixXSquared());
    let rhs = g2PPowerEndomorphism(q).intoGroup();
    return lhs.eq(rhs);
}

/// Clear cofactor on BN254 G2 by multiplying by the G2 cofactor.
pub fn g2ClearCofactor(q: G2Affine): G2Affine {
    if (q.isZero()) return q;
    return q.mulBigInt(bn254G2Cofactor()).intoAffine();
}

/// Construct the complete BN254 pairing engine configuration (`BnConfig`).
pub fn initBn254PairingConfig(
    fq: *const FpConfig,
    fq2: *const Fp2Config,
    fq6: *const Fp6Config,
    fq12: *const Fp12Config,
    g1: *const SWCurveConfig,
    g2: *const G2CurveConfig,
): BnConfig {
    return BnConfig.init(
        fq,
        fq2,
        fq6,
        fq12,
        g1,
        g2,
        BN254_X,
        BN254_X_IS_NEGATIVE,
        BN254_ATE_LOOP_COUNT[0..65],
        TwistType.D,
    );
}
