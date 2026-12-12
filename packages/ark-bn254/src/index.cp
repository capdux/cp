// Source: crates.io/ark-bn254@0.6.0 (https://github.com/arkworks-rs/algebra, MIT OR Apache-2.0) | Upstream LOC: 781 -> CP LOC: 692 (88.6%)
//
// Pure CP implementation of the BN254 (alt_bn128) pairing-friendly elliptic curve
// ported from `crates.io/ark-bn254@0.6.0`, reusing `ark-ec`:
// - `fields.cp`:      BN254 Fq, Fr moduli & generators, Fq2/Fq6/Fq12 tower configs, Fq2 sqrt & Frobenius
// - `curves.cp`:      G1, G2 curve configs, GLV endomorphism, fast G2 subgroup check, Optimal Ate pairing
// - `constraints.cp`: R1CS circuit variable wrappers (`FqVar`, `Fq2Var`, `G1Var`, `G2Var`, `PairingVar`)

export {
    U256,
    FpConfig,
    Fp,
    Fp2Config,
    Fp2,
    Fp6Config,
    Fp6,
    Fp12Config,
    Fp12,
    FieldError,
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

export {
    bn254FqModulus,
    bn254FrModulus,
    BN254_FQ_GENERATOR,
    BN254_FR_GENERATOR,
    BN254_FR_SMALL_SUBGROUP_BASE,
    BN254_FR_SMALL_SUBGROUP_POWER,
    initFqConfig,
    initFrConfig,
    initFq2Config,
    initFq6Config,
    initFq12Config,
    Bn254FieldTower,
    mulFq2ByNonResidue,
    mulFq2ByNonResidueInv,
    fq2Frobenius,
    fq2Norm,
    fq2Sqrt,
} from "./fields.cp";

export {
    BN254_X,
    BN254_X_IS_NEGATIVE,
    BN254_ATE_LOOP_COUNT,
    bn254SixXSquared,
    bn254G2Cofactor,
    bn254G2CofactorInv,
    bn254G1EndoCoeff,
    bn254G1Lambda,
    bn254G2Lambda,
    initBn254G1Config,
    initBn254G1GlvConfig,
    bn254G2CoeffB,
    bn254G2GeneratorX,
    bn254G2GeneratorY,
    initBn254G2Config,
    bn254TwistMulByQX,
    bn254TwistMulByQY,
    initBn254FrobeniusParams,
    g2PPowerEndomorphism,
    g2IsInCorrectSubgroupAssumingOnCurve,
    g2ClearCofactor,
    initBn254PairingConfig,
} from "./curves.cp";

export {
    AllocationMode,
    FqVar,
    Fq2Var,
    G1Var,
    G2Var,
    PairingVar,
} from "./constraints.cp";
