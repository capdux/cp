// Type definitions for CP

export { U256, FpConfig, Fp, Fp2Config, Fp2, Fp6Config, Fp6, Fp12Config, Fp12, FieldError, SWCurveConfig, SWAffine, SWProjective, G2CurveConfig, G2Affine, G2Projective, TwistType, BnConfig, BnG1Prepared, BnG2Prepared, BnFrobeniusParams, MillerLoopOutput, PairingOutput, PairingError, bnMultiMillerLoopPrepared, bnFinalExponentiationFull, GlvConfig } from "ark-ec";
export fn bn254FqModulus(): U256;
export fn bn254FrModulus(): U256;
export fn initFqConfig(): FpConfig;
export fn initFrConfig(): FpConfig;
export fn initFq2Config(fq: &FpConfig): Fp2Config;
export fn initFq6Config(fq2: &Fp2Config): Fp6Config;
export fn initFq12Config(fq6: &Fp6Config): Fp12Config;
export class Bn254FieldTower {
    fq: FpConfig,
    fr: FpConfig,
    fn init(): Bn254FieldTower;
    fn fqZero(_: auto): Fp;
    fn fqOne(_: auto): Fp;
    fn fqFromU64(_: auto, v: u64): Fp;
    fn fqFromU256(_: auto, v: U256): Fp;
    fn frZero(_: auto): Fp;
    fn frOne(_: auto): Fp;
    fn frFromU64(_: auto, v: u64): Fp;
    fn frFromU256(_: auto, v: U256): Fp;
    fn frFromBeBytesModOrder(_: auto, bytes: &[]u8): Fp;
    fn fqFromBeBytesModOrder(_: auto, bytes: &[]u8): Fp;
}

export fn mulFq2ByNonResidue(a: Fp2): Fp2;
export fn mulFq2ByNonResidueInv(a: Fp2): Fp2 ! FieldError;
export fn fq2Frobenius(a: Fp2, power: usize): Fp2;
export fn fq2Norm(a: Fp2): Fp;
export fn fq2Sqrt(a: Fp2): Fp2 ! FieldError;
export fn bn254SixXSquared(): U256;
export fn bn254G2Cofactor(): U256;
export fn bn254G2CofactorInv(): U256;
export fn bn254G1EndoCoeff(fq: &FpConfig): Fp;
export fn bn254G1Lambda(): U256;
export fn bn254G2Lambda(): U256;
export fn initBn254G1Config(fq: &FpConfig, fr: &FpConfig): SWCurveConfig;
export fn initBn254G1GlvConfig(g1: &SWCurveConfig): GlvConfig;
export fn bn254G2CoeffB(fq2: &Fp2Config): Fp2;
export fn bn254G2GeneratorX(fq2: &Fp2Config): Fp2;
export fn bn254G2GeneratorY(fq2: &Fp2Config): Fp2;
export fn initBn254G2Config(fq2: &Fp2Config, fr: &FpConfig): G2CurveConfig;
export fn bn254TwistMulByQX(fq2: &Fp2Config): Fp2;
export fn bn254TwistMulByQY(fq2: &Fp2Config): Fp2;
export fn initBn254FrobeniusParams(fq2: &Fp2Config): BnFrobeniusParams;
export fn g2PPowerEndomorphism(q: G2Affine): G2Affine;
export fn g2IsInCorrectSubgroupAssumingOnCurve(q: G2Affine): bool;
export fn g2ClearCofactor(q: G2Affine): G2Affine;
export fn initBn254PairingConfig(fq: &FpConfig, fq2: &Fp2Config, fq6: &Fp6Config, fq12: &Fp12Config, g1: &SWCurveConfig, g2: &G2CurveConfig): BnConfig;
export enum AllocationMode {
    Constant,
    Input,
    Witness
}

export class FqVar {
    value: Fp,
    mode: AllocationMode,
    fn constant(v: Fp): FqVar;
    fn newWitness(v: Fp): FqVar;
    fn newInput(v: Fp): FqVar;
    fn add(other: FqVar): FqVar;
    fn sub(other: FqVar): FqVar;
    fn mul(other: FqVar): FqVar;
    fn square(): FqVar;
    fn enforceEqual(other: FqVar): bool;
}

export class Fq2Var {
    c0: FqVar,
    c1: FqVar,
    fn new(c0: FqVar, c1: FqVar): Fq2Var;
    fn fromValue(v: Fp2, mode: AllocationMode): Fq2Var;
    fn toValue(cfg: &Fp2Config): Fp2;
    fn enforceEqual(other: Fq2Var): bool;
}

export class G1Var {
    point: SWProjective,
    mode: AllocationMode,
    fn constant(p: SWAffine): G1Var;
    fn newWitness(p: SWAffine): G1Var;
    fn add(other: G1Var): G1Var;
    fn double(): G1Var;
    fn scalarMul(scalar: U256): G1Var;
    fn enforceEqual(other: G1Var): bool;
}

export class G2Var {
    point: G2Projective,
    mode: AllocationMode,
    fn constant(p: G2Affine): G2Var;
    fn newWitness(p: G2Affine): G2Var;
    fn add(other: G2Var): G2Var;
    fn double(): G2Var;
    fn scalarMul(scalar: U256): G2Var;
    fn enforceEqual(other: G2Var): bool;
}

export class PairingVar {
    curve_x: u64,
    x_is_negative: bool,
    fn init(): PairingVar;
    fn prepareG1(p: G1Var): SWAffine;
    fn prepareG2(q: G2Var): G2Affine;
}

