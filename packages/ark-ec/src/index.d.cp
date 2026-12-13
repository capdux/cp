// Type definitions for CP

export error FieldError { NotInvertible, NoSquareRoot, InvalidModulus, InvalidEncoding, OutOfRange, OutOfMemory }

export class U256 {
    limbs: [4]u64,
    fn zero(): U256;
    fn one(): U256;
    fn fromU64(v: u64): U256;
    fn fromLimbs(l0: u64, l1: u64, l2: u64, l3: u64): U256;
    fn fromBeBytes(bytes: &[]u8): U256 ! FieldError;
    fn fromLeBytes(bytes: &[]u8): U256 ! FieldError;
    fn toBeBytes(_: U256): [32]u8;
    fn toLeBytes(_: U256): [32]u8;
    fn isZero(_: U256): bool;
    fn isOdd(_: U256): bool;
    fn isEven(_: U256): bool;
    fn eq(_: U256, other: U256): bool;
    fn cmp(_: U256, other: U256): i8;
    fn lt(_: U256, other: U256): bool;
    fn le(_: U256, other: U256): bool;
    fn gt(_: U256, other: U256): bool;
    fn ge(_: U256, other: U256): bool;
    fn bit(_: U256, idx: usize): bool;
    fn numBits(_: U256): usize;
    fn trailingZeros(_: U256): usize;
    fn shr1(_: U256): U256;
    fn shl1(_: U256): U256;
    fn shr(_: U256, shift: usize): U256;
    fn addWithCarry(_: U256, other: U256): AddResult256;
    fn subWithBorrow(_: U256, other: U256): SubResult256;
    fn addWrapping(_: U256, other: U256): U256;
    fn subWrapping(_: U256, other: U256): U256;
    fn mulWide(_: U256, other: U256): [8]u64;
    fn getWindow(_: U256, bit_offset: usize, width: usize): u64;
}

export class AddResult256 {
    value: U256,
    carry: bool,
}

export class SubResult256 {
    value: U256,
    borrow: bool,
}

export class FpConfig {
    modulus: U256,
    inv: u64,
    r: U256,
    r2: U256,
    modulus_minus_one_div_two: U256,
    two_adicity: u32,
    trace: U256,
    generator: U256,
    fn computeMontInv(m0: u64): u64;
    fn modReduceWide(wide: [8]u64, modulus: U256): U256;
    fn init(modulus: U256, generator_u64: u64): FpConfig;
    fn montReduce(_: FpConfig, t_in: [8]u64): U256;
    fn toMont(_: FpConfig, a: U256): U256;
    fn fromMont(_: FpConfig, a_mont: U256): U256;
    fn addMont(_: FpConfig, a: U256, b: U256): U256;
    fn subMont(_: FpConfig, a: U256, b: U256): U256;
    fn negMont(_: FpConfig, a: U256): U256;
    fn mulMont(_: FpConfig, a: U256, b: U256): U256;
    fn squareMont(_: FpConfig, a: U256): U256;
    fn doubleMont(_: FpConfig, a: U256): U256;
    fn powMont(_: FpConfig, base: U256, exp: U256): U256;
    fn invMont(_: FpConfig, a: U256): U256 ! FieldError;
}

export class Fp {
    cfg: &FpConfig,
    val: U256,
    fn zero(cfg: &FpConfig): Fp;
    fn one(cfg: &FpConfig): Fp;
    fn fromU64(cfg: &FpConfig, v: u64): Fp;
    fn fromU256(cfg: &FpConfig, v: U256): Fp;
    fn fromBeBytesModOrder(cfg: &FpConfig, bytes: &[]u8): Fp;
    fn fromLeBytesModOrder(cfg: &FpConfig, bytes: &[]u8): Fp;
    fn intoU256(_: Fp): U256;
    fn isZero(_: Fp): bool;
    fn isOne(_: Fp): bool;
    fn eq(_: Fp, other: Fp): bool;
    fn add(_: Fp, other: Fp): Fp;
    fn sub(_: Fp, other: Fp): Fp;
    fn neg(_: Fp): Fp;
    fn mul(_: Fp, other: Fp): Fp;
    fn square(_: Fp): Fp;
    fn double(_: Fp): Fp;
    fn pow(_: Fp, exp: U256): Fp;
    fn powU64(_: Fp, exp: u64): Fp;
    fn inverse(_: Fp): Fp ! FieldError;
    fn div(_: Fp, other: Fp): Fp ! FieldError;
    fn legendre(_: Fp): i8;
    fn sqrt(_: Fp): Fp ! FieldError;
    fn isLexicographicallyLargest(_: Fp): bool;
    fn sgn0(_: Fp): bool;
}

export fn batchInversion(alloc: std.mem.Allocator, elements: []Fp): void ! FieldError;
export class Fp2Config {
    fp: &FpConfig,
    non_residue: Fp,
    frobenius_coeff_c1: [2]Fp,
    fn init(fp: &FpConfig, non_residue: Fp): Fp2Config;
    fn initStandardNegOne(fp: &FpConfig): Fp2Config;
}

export class Fp2 {
    cfg: &Fp2Config,
    c0: Fp,
    c1: Fp,
    fn zero(cfg: &Fp2Config): Fp2;
    fn one(cfg: &Fp2Config): Fp2;
    fn new(cfg: &Fp2Config, c0: Fp, c1: Fp): Fp2;
    fn isZero(_: Fp2): bool;
    fn isOne(_: Fp2): bool;
    fn eq(_: Fp2, other: Fp2): bool;
    fn add(_: Fp2, other: Fp2): Fp2;
    fn sub(_: Fp2, other: Fp2): Fp2;
    fn neg(_: Fp2): Fp2;
    fn double(_: Fp2): Fp2;
    fn mulByFp(_: Fp2, s: Fp): Fp2;
    fn mul(_: Fp2, other: Fp2): Fp2;
    fn square(_: Fp2): Fp2;
    fn conjugate(_: Fp2): Fp2;
    fn frobeniusMap(_: Fp2, power: usize): Fp2;
    fn norm(_: Fp2): Fp;
    fn inverse(_: Fp2): Fp2 ! FieldError;
    fn pow(_: Fp2, exp: U256): Fp2;
    fn isLexicographicallyLargest(_: Fp2): bool;
}

export class Fp6Config {
    fp2: &Fp2Config,
    non_residue: Fp2,
    fn init(fp2: &Fp2Config, non_residue: Fp2): Fp6Config;
}

export class Fp6 {
    cfg: &Fp6Config,
    c0: Fp2,
    c1: Fp2,
    c2: Fp2,
    fn zero(cfg: &Fp6Config): Fp6;
    fn one(cfg: &Fp6Config): Fp6;
    fn new(cfg: &Fp6Config, c0: Fp2, c1: Fp2, c2: Fp2): Fp6;
    fn isZero(_: Fp6): bool;
    fn isOne(_: Fp6): bool;
    fn eq(_: Fp6, other: Fp6): bool;
    fn add(_: Fp6, other: Fp6): Fp6;
    fn sub(_: Fp6, other: Fp6): Fp6;
    fn neg(_: Fp6): Fp6;
    fn double(_: Fp6): Fp6;
    fn mulByNonResidue(_: Fp6): Fp6;
    fn mul(_: Fp6, other: Fp6): Fp6;
    fn square(_: Fp6): Fp6;
    fn inverse(_: Fp6): Fp6 ! FieldError;
    fn mulBy01(_: Fp6, b0: Fp2, b1: Fp2): Fp6;
}

export class Fp12Config {
    fp6: &Fp6Config,
    fn init(fp6: &Fp6Config): Fp12Config;
}

export class Fp12 {
    cfg: &Fp12Config,
    c0: Fp6,
    c1: Fp6,
    fn zero(cfg: &Fp12Config): Fp12;
    fn one(cfg: &Fp12Config): Fp12;
    fn new(cfg: &Fp12Config, c0: Fp6, c1: Fp6): Fp12;
    fn isZero(_: Fp12): bool;
    fn isOne(_: Fp12): bool;
    fn eq(_: Fp12, other: Fp12): bool;
    fn add(_: Fp12, other: Fp12): Fp12;
    fn sub(_: Fp12, other: Fp12): Fp12;
    fn neg(_: Fp12): Fp12;
    fn conjugate(_: Fp12): Fp12;
    fn mul(_: Fp12, other: Fp12): Fp12;
    fn square(_: Fp12): Fp12;
    fn cyclotomicSquare(_: Fp12): Fp12;
    fn inverse(_: Fp12): Fp12 ! FieldError;
    fn mulBy014(_: Fp12, c0: Fp2, c1: Fp2, c4: Fp2): Fp12;
    fn mulBy034(_: Fp12, c0: Fp2, c3: Fp2, c4: Fp2): Fp12;
    fn pow(_: Fp12, exp: U256): Fp12;
    fn powU64(_: Fp12, exp: u64): Fp12;
}

export class U384 {
    limbs: [6]u64,
    fn zero(): U384;
    fn one(): U384;
    fn fromU64(v: u64): U384;
    fn fromLimbs(l0: u64, l1: u64, l2: u64, l3: u64, l4: u64, l5: u64): U384;
    fn fromBeBytes(bytes: &[]u8): U384 ! FieldError;
    fn fromLeBytes(bytes: &[]u8): U384 ! FieldError;
    fn toBeBytes(_: U384): [48]u8;
    fn toLeBytes(_: U384): [48]u8;
    fn isZero(_: U384): bool;
    fn isOdd(_: U384): bool;
    fn eq(_: U384, other: U384): bool;
    fn cmp(_: U384, other: U384): i8;
    fn lt(_: U384, other: U384): bool;
    fn ge(_: U384, other: U384): bool;
    fn gt(_: U384, other: U384): bool;
    fn bit(_: U384, idx: usize): bool;
    fn numBits(_: U384): usize;
    fn trailingZeros(_: U384): usize;
    fn shr1(_: U384): U384;
    fn shl1(_: U384): U384;
    fn shr(_: U384, shift: usize): U384;
    fn addWithCarry(_: U384, other: U384): AddResult384;
    fn subWithBorrow(_: U384, other: U384): SubResult384;
    fn addWrapping(_: U384, other: U384): U384;
    fn subWrapping(_: U384, other: U384): U384;
    fn mulWide(_: U384, other: U384): [12]u64;
    fn getWindow(_: U384, bit_offset: usize, width: usize): u64;
}

export class AddResult384 {
    value: U384,
    carry: bool,
}

export class SubResult384 {
    value: U384,
    borrow: bool,
}

export class Fp384Config {
    modulus: U384,
    inv: u64,
    r: U384,
    r2: U384,
    modulus_minus_one_div_two: U384,
    two_adicity: u32,
    trace: U384,
    fn computeMontInv(m0: u64): u64;
    fn modReduceWide(wide: [12]u64, modulus: U384): U384;
    fn init(modulus: U384): Fp384Config;
    fn montReduce(_: Fp384Config, t_in: [12]u64): U384;
    fn toMont(_: Fp384Config, a: U384): U384;
    fn fromMont(_: Fp384Config, a_mont: U384): U384;
    fn addMont(_: Fp384Config, a: U384, b: U384): U384;
    fn subMont(_: Fp384Config, a: U384, b: U384): U384;
    fn negMont(_: Fp384Config, a: U384): U384;
    fn mulMont(_: Fp384Config, a: U384, b: U384): U384;
    fn squareMont(_: Fp384Config, a: U384): U384;
    fn powMont(_: Fp384Config, base: U384, exp: U384): U384;
    fn invMont(_: Fp384Config, a: U384): U384 ! FieldError;
}

export class Fp384 {
    cfg: &Fp384Config,
    val: U384,
    fn zero(cfg: &Fp384Config): Fp384;
    fn one(cfg: &Fp384Config): Fp384;
    fn fromU64(cfg: &Fp384Config, v: u64): Fp384;
    fn fromU384(cfg: &Fp384Config, v: U384): Fp384;
    fn intoU384(_: Fp384): U384;
    fn isZero(_: Fp384): bool;
    fn isOne(_: Fp384): bool;
    fn eq(_: Fp384, other: Fp384): bool;
    fn add(_: Fp384, other: Fp384): Fp384;
    fn sub(_: Fp384, other: Fp384): Fp384;
    fn neg(_: Fp384): Fp384;
    fn double(_: Fp384): Fp384;
    fn mul(_: Fp384, other: Fp384): Fp384;
    fn square(_: Fp384): Fp384;
    fn pow(_: Fp384, exp: U384): Fp384;
    fn inverse(_: Fp384): Fp384 ! FieldError;
    fn legendre(_: Fp384): i8;
    fn sqrt(_: Fp384): Fp384 ! FieldError;
}

export class SW384CurveConfig {
    base_field: &Fp384Config,
    coeff_a: Fp384,
    coeff_b: Fp384,
    coeff_a_is_zero: bool,
    gen_x: Fp384,
    gen_y: Fp384,
    fn init(base_field: &Fp384Config, coeff_a: Fp384, coeff_b: Fp384, gen_x: Fp384, gen_y: Fp384): SW384CurveConfig;
    fn evalRhs(_: SW384CurveConfig, x: Fp384): Fp384;
}

export class SW384Affine {
    cfg: &SW384CurveConfig,
    x: Fp384,
    y: Fp384,
    infinity: bool,
    fn identity(cfg: &SW384CurveConfig): SW384Affine;
    fn generator(cfg: &SW384CurveConfig): SW384Affine;
    fn isOnCurve(_: SW384Affine): bool;
    fn neg(_: SW384Affine): SW384Affine;
    fn intoProjective(_: SW384Affine): SW384Projective;
}

export class SW384Projective {
    cfg: &SW384CurveConfig,
    x: Fp384,
    y: Fp384,
    z: Fp384,
    fn zero(cfg: &SW384CurveConfig): SW384Projective;
    fn isZero(_: SW384Projective): bool;
    fn eq(_: SW384Projective, other: SW384Projective): bool;
    fn double(_: SW384Projective): SW384Projective;
    fn add(_: SW384Projective, other: SW384Projective): SW384Projective;
    fn mulBigInt(_: SW384Projective, scalar: U384): SW384Projective;
    fn intoAffine(_: SW384Projective): SW384Affine;
}

export error SWError { InvalidPoint, NotOnCurve, NotInSubgroup, InvalidFlags, InvalidLength, OutOfMemory }

export enum SWFlags {
    YIsPositive,
    YIsNegative,
    PointAtInfinity
}

export fn swFlagsFromByte(b: u8): SWFlags ! SWError;
export fn swFlagsToByte(flags: SWFlags): u8;
export fn swFlagsIsInfinity(flags: SWFlags): bool;
export fn swFlagsIsNegative(flags: SWFlags): bool;
export class SWCurveConfig {
    base_field: &FpConfig,
    scalar_field: &FpConfig,
    coeff_a: Fp,
    coeff_b: Fp,
    coeff_a_is_zero: bool,
    generator_x: Fp,
    generator_y: Fp,
    cofactor: U256,
    cofactor_is_one: bool,
    fn init(base_field: &FpConfig, scalar_field: &FpConfig, coeff_a: Fp, coeff_b: Fp, gen_x: Fp, gen_y: Fp, cofactor: U256): SWCurveConfig;
    fn evalRhs(_: SWCurveConfig, x: Fp): Fp;
    fn mulByA(_: SWCurveConfig, elem: Fp): Fp;
}

export class SWAffine {
    cfg: &SWCurveConfig,
    x: Fp,
    y: Fp,
    infinity: bool,
    fn identity(cfg: &SWCurveConfig): SWAffine;
    fn zero(cfg: &SWCurveConfig): SWAffine;
    fn generator(cfg: &SWCurveConfig): SWAffine;
    fn newUnchecked(cfg: &SWCurveConfig, x: Fp, y: Fp): SWAffine;
    fn new(cfg: &SWCurveConfig, x: Fp, y: Fp): SWAffine ! SWError;
    fn getPointFromXUnchecked(cfg: &SWCurveConfig, x: Fp, greatest: bool): SWAffine ! SWError;
    fn isZero(_: SWAffine): bool;
    fn isOnCurve(_: SWAffine): bool;
    fn isInCorrectSubgroupAssumingOnCurve(_: SWAffine): bool;
    fn eq(_: SWAffine, other: SWAffine): bool;
    fn neg(_: SWAffine): SWAffine;
    fn intoGroup(_: SWAffine): SWProjective;
    fn clearCofactor(_: SWAffine): SWAffine;
    fn mulByCofactorToGroup(_: SWAffine): SWProjective;
    fn mulBigInt(_: SWAffine, scalar: U256): SWProjective;
    fn serializeCompressed(_: SWAffine): [32]u8;
    fn deserializeCompressed(cfg: &SWCurveConfig, bytes: &[]u8): SWAffine ! SWError;
    fn serializeUncompressed(_: SWAffine): [64]u8;
    fn deserializeUncompressed(cfg: &SWCurveConfig, bytes: &[]u8): SWAffine ! SWError;
}

export class SWProjective {
    cfg: &SWCurveConfig,
    x: Fp,
    y: Fp,
    z: Fp,
    fn zero(cfg: &SWCurveConfig): SWProjective;
    fn generator(cfg: &SWCurveConfig): SWProjective;
    fn new(cfg: &SWCurveConfig, x: Fp, y: Fp, z: Fp): SWProjective;
    fn isZero(_: SWProjective): bool;
    fn isNormalized(_: SWProjective): bool;
    fn eq(_: SWProjective, other: SWProjective): bool;
    fn neg(_: SWProjective): SWProjective;
    fn double(_: SWProjective): SWProjective;
    fn add(_: SWProjective, other: SWProjective): SWProjective;
    fn sub(_: SWProjective, other: SWProjective): SWProjective;
    fn addMixed(_: SWProjective, other: SWAffine): SWProjective;
    fn subMixed(_: SWProjective, other: SWAffine): SWProjective;
    fn intoAffine(_: SWProjective): SWAffine;
    fn mulBigInt(_: SWProjective, scalar: U256): SWProjective;
    fn mulScalar(_: SWProjective, scalar: Fp): SWProjective;
    fn normalizeBatch(alloc: std.mem.Allocator, points: &[]SWProjective): []SWAffine ! SWError;
}

export class SWBucket {
    cfg: &SWCurveConfig,
    x: Fp,
    y: Fp,
    zz: Fp,
    zzz: Fp,
    fn zero(cfg: &SWCurveConfig): SWBucket;
    fn fromAffine(p: SWAffine): SWBucket;
    fn isZero(_: SWBucket): bool;
    fn neg(_: SWBucket): SWBucket;
    fn double(_: SWBucket): SWBucket;
    fn addAffine(_: SWBucket, other: SWAffine): SWBucket;
    fn subAffine(_: SWBucket, other: SWAffine): SWBucket;
    fn add(_: SWBucket, other: SWBucket): SWBucket;
    fn intoProjective(_: SWBucket): SWProjective;
    fn intoAffine(_: SWBucket): SWAffine;
}

export error TEError { InvalidPoint, NotOnCurve, NotInSubgroup, InvalidFlags, InvalidLength, OutOfMemory }

export enum TEFlags {
    XIsPositive,
    XIsNegative
}

export fn teFlagsFromByte(b: u8): TEFlags ! TEError;
export fn teFlagsToByte(flags: TEFlags): u8;
export fn teFlagsIsNegative(flags: TEFlags): bool;
export class TECurveConfig {
    base_field: &FpConfig,
    scalar_field: &FpConfig,
    coeff_a: Fp,
    coeff_d: Fp,
    generator_x: Fp,
    generator_y: Fp,
    cofactor: U256,
    cofactor_is_one: bool,
    fn init(base_field: &FpConfig, scalar_field: &FpConfig, coeff_a: Fp, coeff_d: Fp, gen_x: Fp, gen_y: Fp, cofactor: U256): TECurveConfig;
    fn mulByA(_: TECurveConfig, elem: Fp): Fp;
    fn mulByD(_: TECurveConfig, elem: Fp): Fp;
}

export class TEAffine {
    cfg: &TECurveConfig,
    x: Fp,
    y: Fp,
    fn zero(cfg: &TECurveConfig): TEAffine;
    fn identity(cfg: &TECurveConfig): TEAffine;
    fn generator(cfg: &TECurveConfig): TEAffine;
    fn newUnchecked(cfg: &TECurveConfig, x: Fp, y: Fp): TEAffine;
    fn new(cfg: &TECurveConfig, x: Fp, y: Fp): TEAffine ! TEError;
    fn getPointFromYUnchecked(cfg: &TECurveConfig, y: Fp, greatest: bool): TEAffine ! TEError;
    fn isZero(_: TEAffine): bool;
    fn isOnCurve(_: TEAffine): bool;
    fn isInCorrectSubgroupAssumingOnCurve(_: TEAffine): bool;
    fn eq(_: TEAffine, other: TEAffine): bool;
    fn neg(_: TEAffine): TEAffine;
    fn intoGroup(_: TEAffine): TEProjective;
    fn clearCofactor(_: TEAffine): TEAffine;
    fn mulBigInt(_: TEAffine, scalar: U256): TEProjective;
    fn serializeCompressed(_: TEAffine): [32]u8;
    fn deserializeCompressed(cfg: &TECurveConfig, bytes: &[]u8): TEAffine ! TEError;
    fn serializeUncompressed(_: TEAffine): [64]u8;
    fn deserializeUncompressed(cfg: &TECurveConfig, bytes: &[]u8): TEAffine ! TEError;
}

export class TEProjective {
    cfg: &TECurveConfig,
    x: Fp,
    y: Fp,
    t: Fp,
    z: Fp,
    fn zero(cfg: &TECurveConfig): TEProjective;
    fn generator(cfg: &TECurveConfig): TEProjective;
    fn new(cfg: &TECurveConfig, x: Fp, y: Fp, t: Fp, z: Fp): TEProjective;
    fn isZero(_: TEProjective): bool;
    fn eq(_: TEProjective, other: TEProjective): bool;
    fn neg(_: TEProjective): TEProjective;
    fn double(_: TEProjective): TEProjective;
    fn add(_: TEProjective, other: TEProjective): TEProjective;
    fn sub(_: TEProjective, other: TEProjective): TEProjective;
    fn addMixed(_: TEProjective, other: TEAffine): TEProjective;
    fn subMixed(_: TEProjective, other: TEAffine): TEProjective;
    fn intoAffine(_: TEProjective): TEAffine;
    fn mulBigInt(_: TEProjective, scalar: U256): TEProjective;
    fn mulScalar(_: TEProjective, scalar: Fp): TEProjective;
    fn normalizeBatch(alloc: std.mem.Allocator, points: &[]TEProjective): []TEAffine ! TEError;
}

export class MontgomeryConfig {
    base_field: &FpConfig,
    coeff_a: Fp,
    coeff_b: Fp,
    fn fromTwistedEdwards(te: &TECurveConfig): MontgomeryConfig ! TEError;
    fn mapFromTE(_: MontgomeryConfig, p: TEAffine): MontgomeryPoint ! TEError;
}

export class MontgomeryPoint {
    u: Fp,
    v: Fp,
}

export error DoubleOddError { InvalidPoint, NotOnCurve, InvalidEncoding, OutOfMemory }

export class DoubleOddConfig {
    base_field: &FpConfig,
    scalar_field: &FpConfig,
    coeff_a: Fp,
    coeff_b: Fp,
    delta: Fp,
    generator_e: Fp,
    generator_u: Fp,
    fn init(base_field: &FpConfig, scalar_field: &FpConfig, coeff_a: Fp, coeff_b: Fp, gen_e: Fp, gen_u: Fp): DoubleOddConfig;
    fn checkJacobiEquation(_: DoubleOddConfig, e: Fp, u: Fp): bool;
}

export class DoubleOddAffine {
    cfg: &DoubleOddConfig,
    e: Fp,
    u: Fp,
    fn identity(cfg: &DoubleOddConfig): DoubleOddAffine;
    fn zero(cfg: &DoubleOddConfig): DoubleOddAffine;
    fn generator(cfg: &DoubleOddConfig): DoubleOddAffine;
    fn newUnchecked(cfg: &DoubleOddConfig, e: Fp, u: Fp): DoubleOddAffine;
    fn new(cfg: &DoubleOddConfig, e: Fp, u: Fp): DoubleOddAffine ! DoubleOddError;
    fn decodeFromW(cfg: &DoubleOddConfig, w: Fp): DoubleOddAffine ! DoubleOddError;
    fn encodeToW(_: DoubleOddAffine): Fp;
    fn isZero(_: DoubleOddAffine): bool;
    fn isOnCurve(_: DoubleOddAffine): bool;
    fn eq(_: DoubleOddAffine, other: DoubleOddAffine): bool;
    fn neg(_: DoubleOddAffine): DoubleOddAffine;
    fn intoGroup(_: DoubleOddAffine): DoubleOddProjective;
    fn mulBigInt(_: DoubleOddAffine, scalar: U256): DoubleOddProjective;
    fn serializeCompressed(_: DoubleOddAffine): [32]u8;
    fn deserializeCompressed(cfg: &DoubleOddConfig, bytes: &[]u8): DoubleOddAffine ! DoubleOddError;
}

export class DoubleOddProjective {
    cfg: &DoubleOddConfig,
    e: Fp,
    z: Fp,
    u: Fp,
    t: Fp,
    fn zero(cfg: &DoubleOddConfig): DoubleOddProjective;
    fn generator(cfg: &DoubleOddConfig): DoubleOddProjective;
    fn new(cfg: &DoubleOddConfig, e: Fp, z: Fp, u: Fp, t: Fp): DoubleOddProjective;
    fn isZero(_: DoubleOddProjective): bool;
    fn eq(_: DoubleOddProjective, other: DoubleOddProjective): bool;
    fn neg(_: DoubleOddProjective): DoubleOddProjective;
    fn add(_: DoubleOddProjective, other: DoubleOddProjective): DoubleOddProjective;
    fn sub(_: DoubleOddProjective, other: DoubleOddProjective): DoubleOddProjective;
    fn double(_: DoubleOddProjective): DoubleOddProjective;
    fn addMixed(_: DoubleOddProjective, other: DoubleOddAffine): DoubleOddProjective;
    fn subMixed(_: DoubleOddProjective, other: DoubleOddAffine): DoubleOddProjective;
    fn intoAffine(_: DoubleOddProjective): DoubleOddAffine;
    fn mulBigInt(_: DoubleOddProjective, scalar: U256): DoubleOddProjective;
    fn mulScalar(_: DoubleOddProjective, scalar: Fp): DoubleOddProjective;
    fn normalizeBatch(alloc: std.mem.Allocator, points: &[]DoubleOddProjective): []DoubleOddAffine ! DoubleOddError;
}

export error ScalarMulError { LengthMismatch, InvalidWindowSize, OutOfMemory }

export fn lnWithoutFloats(a: usize): usize;
export fn optimalWindowSize(num_scalars: usize): usize;
export fn findWnaf(alloc: std.mem.Allocator, scalar: U256, window_size: usize): []i64 ! ScalarMulError;
export class WnafContext {
    window_size: usize,
    fn init(window_size: usize): WnafContext ! ScalarMulError;
    fn table(_: WnafContext, alloc: std.mem.Allocator, base: SWProjective): WnafTable ! ScalarMulError;
    fn mulWithTable(_: WnafContext, alloc: std.mem.Allocator, tbl: &WnafTable, scalar: U256): SWProjective ! ScalarMulError;
    fn mul(_: WnafContext, alloc: std.mem.Allocator, base: SWProjective, scalar: U256): SWProjective ! ScalarMulError;
}

export class WnafTable {
    window_size: usize,
    entries: []SWProjective,
    fn deinit(_: WnafTable, alloc: std.mem.Allocator);
}

export class BatchMulPreprocessing {
    cfg: &SWCurveConfig,
    window: usize,
    outerc: usize,
    innc: usize,
    table: []SWAffine,
    fn getWindowSize(num_scalars: usize): usize;
    fn init(alloc: std.mem.Allocator, base: SWProjective, scalar_bits: usize, num_scalars: usize): BatchMulPreprocessing ! ScalarMulError;
    fn deinit(_: BatchMulPreprocessing, alloc: std.mem.Allocator);
    fn mul(_: BatchMulPreprocessing, scalar: U256): SWProjective;
    fn batchMul(_: BatchMulPreprocessing, alloc: std.mem.Allocator, scalars: &[]U256): []SWAffine ! ScalarMulError;
}

export class GlvConfig {
    curve: &SWCurveConfig,
    endomorphism_coeff: Fp,
    lambda: U256,
    n11: U256,
    n12: U256,
    n21: U256,
    n22: U256,
    fn init(curve: &SWCurveConfig, beta: Fp, lambda: U256, n11: U256, n12: U256, n21: U256, n22: U256): GlvConfig;
    fn endomorphism(_: GlvConfig, p: SWProjective): SWProjective;
    fn endomorphismAffine(_: GlvConfig, p: SWAffine): SWAffine;
    fn glvMulDecomposed(_: GlvConfig, p: SWProjective, k1_neg: bool, k1: U256, k2_neg: bool, k2: U256): SWProjective;
}

export fn msmBigInt(alloc: std.mem.Allocator, cfg: &SWCurveConfig, bases: &[]SWAffine, scalars: &[]U256): SWProjective ! ScalarMulError;
export fn msm(alloc: std.mem.Allocator, cfg: &SWCurveConfig, bases: &[]SWAffine, scalars: &[]Fp): SWProjective ! ScalarMulError;
export class ChunkedPippenger {
    cfg: &SWCurveConfig,
    chunk_size: usize,
    bases_buf: []SWAffine,
    scalars_buf: []U256,
    len: usize,
    result: SWProjective,
    fn withSize(alloc: std.mem.Allocator, cfg: &SWCurveConfig, max_size: usize): ChunkedPippenger ! ScalarMulError;
    fn deinit(_: ChunkedPippenger, alloc: std.mem.Allocator);
    fn flush(_: auto, alloc: std.mem.Allocator): void ! ScalarMulError;
    fn add(_: auto, alloc: std.mem.Allocator, base: SWAffine, scalar: U256): void ! ScalarMulError;
    fn finalize(_: auto, alloc: std.mem.Allocator): SWProjective ! ScalarMulError;
}

export class HashMapPippenger {
    cfg: &SWCurveConfig,
    keys: []U256,
    sums: []SWProjective,
    len: usize,
    cap: usize,
    fn init(alloc: std.mem.Allocator, cfg: &SWCurveConfig, capacity: usize): HashMapPippenger ! ScalarMulError;
    fn deinit(_: HashMapPippenger, alloc: std.mem.Allocator);
    fn add(_: auto, base: SWAffine, scalar: U256): void ! ScalarMulError;
    fn finalize(_: HashMapPippenger, alloc: std.mem.Allocator): SWProjective ! ScalarMulError;
}

export fn makeDigits(alloc: std.mem.Allocator, scalar: U256, w: usize, num_windows: usize): []i64 ! ScalarMulError;
export fn msmSignedBuckets(alloc: std.mem.Allocator, cfg: &SWCurveConfig, bases: &[]SWAffine, scalars: &[]U256): SWProjective ! ScalarMulError;
export fn msmU64(alloc: std.mem.Allocator, cfg: &SWCurveConfig, bases: &[]SWAffine, scalars: &[]u64): SWProjective ! ScalarMulError;
export fn msmU128(alloc: std.mem.Allocator, cfg: &SWCurveConfig, bases: &[]SWAffine, scalars: &[]u128): SWProjective ! ScalarMulError;
export fn msmI64(alloc: std.mem.Allocator, cfg: &SWCurveConfig, bases: &[]SWAffine, scalars: &[]i64): SWProjective ! ScalarMulError;
export fn teMsmBigInt(alloc: std.mem.Allocator, cfg: &TECurveConfig, bases: &[]TEAffine, scalars: &[]U256): TEProjective ! ScalarMulError;
export class TEBatchMulPreprocessing {
    cfg: &TECurveConfig,
    window: usize,
    outerc: usize,
    innc: usize,
    table: []TEAffine,
    fn init(alloc: std.mem.Allocator, base: TEProjective, scalar_bits: usize, num_scalars: usize): TEBatchMulPreprocessing ! ScalarMulError;
    fn deinit(_: TEBatchMulPreprocessing, alloc: std.mem.Allocator);
    fn mul(_: TEBatchMulPreprocessing, scalar: U256): TEProjective;
}

export fn doubleOddMsmBigInt(alloc: std.mem.Allocator, cfg: &DoubleOddConfig, bases: &[]DoubleOddAffine, scalars: &[]U256): DoubleOddProjective ! ScalarMulError;
export class GlvDecomposition {
    k1_neg: bool,
    k1: U256,
    k2_neg: bool,
    k2: U256,
}

export fn glvDecomposeSimple(scalar_cfg: &FpConfig, k: Fp, lambda: Fp, split_k2: Fp): GlvDecomposition;
export fn teWnafMul(alloc: std.mem.Allocator, base: TEProjective, scalar: U256, window_size: usize): TEProjective ! ScalarMulError;
export error HashToCurveError { UnsupportedDomain, MapToCurveError, InvalidParameter, OutOfMemory }

export fn evalPolyHorner(coeffs: &[]Fp, x: Fp): Fp;
export fn expandMessageXmdSha256(alloc: std.mem.Allocator, msg: &[]u8, dst: &[]u8, len_in_bytes: usize): []u8 ! HashToCurveError;
export fn hashToField(alloc: std.mem.Allocator, fp: &FpConfig, msg: &[]u8, dst: &[]u8, count: usize, l_bytes: usize): []Fp ! HashToCurveError;
export class SWUConfig {
    curve: &SWCurveConfig,
    zeta: Fp,
    fn init(curve: &SWCurveConfig, zeta: Fp): SWUConfig ! HashToCurveError;
    fn mapToCurveSimpleSwu(_: SWUConfig, u: Fp): SWAffine ! HashToCurveError;
}

export class IsogenyMap {
    x_map_numerator: &[]Fp,
    x_map_denominator: &[]Fp,
    y_map_numerator: &[]Fp,
    y_map_denominator: &[]Fp,
    fn apply(_: IsogenyMap, target_curve: &SWCurveConfig, p: SWAffine): SWAffine ! HashToCurveError;
}

export class WBConfig {
    target_curve: &SWCurveConfig,
    isogenous_swu: SWUConfig,
    isogeny: IsogenyMap,
    fn init(target_curve: &SWCurveConfig, isogenous_swu: SWUConfig, isogeny: IsogenyMap): WBConfig;
    fn mapToCurve(_: WBConfig, u: Fp): SWAffine ! HashToCurveError;
}

export class Elligator2Config {
    fp: &FpConfig,
    mont_a: Fp,
    mont_b: Fp,
    zeta: Fp,
    fn init(fp: &FpConfig, mont_a: Fp, mont_b: Fp, zeta: Fp): Elligator2Config ! HashToCurveError;
    fn mapToMontgomery(_: Elligator2Config, u: Fp): Elligator2Point ! HashToCurveError;
    fn mapToTwistedEdwards(_: Elligator2Config, te_cfg: &TECurveConfig, u: Fp): TEAffine ! HashToCurveError;
}

export class Elligator2Point {
    x: Fp,
    y: Fp,
}

export class MapToCurveBasedHasher {
    swu: SWUConfig,
    dst: &[]u8,
    l_bytes: usize,
    fn init(swu: SWUConfig, dst: &[]u8, l_bytes: usize): MapToCurveBasedHasher;
    fn hash(_: MapToCurveBasedHasher, alloc: std.mem.Allocator, msg: &[]u8): SWAffine ! HashToCurveError;
    fn encodeToCurve(_: MapToCurveBasedHasher, alloc: std.mem.Allocator, msg: &[]u8): SWAffine ! HashToCurveError;
}

export fn expandMessageXmdSha512(alloc: std.mem.Allocator, msg: &[]u8, dst: &[]u8, len_in_bytes: usize): []u8 ! HashToCurveError;
export fn hashToFp2(alloc: std.mem.Allocator, fp2: &Fp2Config, msg: &[]u8, dst: &[]u8, count: usize, l_bytes: usize): []Fp2 ! HashToCurveError;
export fn tryAndIncrementSW(alloc: std.mem.Allocator, curve: &SWCurveConfig, msg: &[]u8, dst: &[]u8): SWAffine ! HashToCurveError;
export class TEHasher {
    te_cfg: &TECurveConfig,
    elligator: Elligator2Config,
    dst: &[]u8,
    l_bytes: usize,
    fn init(te_cfg: &TECurveConfig, elligator: Elligator2Config, dst: &[]u8, l_bytes: usize): TEHasher;
    fn hash(_: TEHasher, alloc: std.mem.Allocator, msg: &[]u8): TEAffine ! HashToCurveError;
}

export fn sumSWAffine(cfg: &SWCurveConfig, points: &[]SWAffine): SWProjective;
export fn sumSWProjective(cfg: &SWCurveConfig, points: &[]SWProjective): SWProjective;
export fn sumTEAffine(cfg: &TECurveConfig, points: &[]TEAffine): TEProjective;
export fn sumDoubleOddAffine(cfg: &DoubleOddConfig, points: &[]DoubleOddAffine): DoubleOddProjective;
export fn validateSWSubgroupBatch(points: &[]SWAffine): bool;
export fn validateTESubgroupBatch(points: &[]TEAffine): bool;
export fn validateDoubleOddBatch(points: &[]DoubleOddAffine): bool;
export fn swDoublingChain(alloc: std.mem.Allocator, base: SWProjective, count: usize): []SWProjective ! SWError;
export fn swMultiplesAffine(alloc: std.mem.Allocator, base: SWProjective, count: usize): []SWAffine ! SWError;
export error PairingError { LengthMismatch, NotInvertible, InvalidPoint, OutOfMemory }

export enum TwistType {
    M,
    D
}

export class MillerLoopOutput {
    val: Fp12,
    fn new(v: Fp12): MillerLoopOutput;
    fn isZero(_: MillerLoopOutput): bool;
    fn mul(_: MillerLoopOutput, other: MillerLoopOutput): MillerLoopOutput;
}

export class PairingOutput {
    val: Fp12,
    fn zero(cfg: &Fp12Config): PairingOutput;
    fn new(v: Fp12): PairingOutput;
    fn isZero(_: PairingOutput): bool;
    fn eq(_: PairingOutput, other: PairingOutput): bool;
    fn add(_: PairingOutput, other: PairingOutput): PairingOutput;
    fn double(_: PairingOutput): PairingOutput;
    fn neg(_: PairingOutput): PairingOutput;
    fn sub(_: PairingOutput, other: PairingOutput): PairingOutput;
    fn mulBigInt(_: PairingOutput, scalar: U256): PairingOutput;
}

export class G2CurveConfig {
    fp2: &Fp2Config,
    scalar_field: &FpConfig,
    coeff_b: Fp2,
    generator_x: Fp2,
    generator_y: Fp2,
    fn init(fp2: &Fp2Config, scalar_field: &FpConfig, coeff_b: Fp2, gen_x: Fp2, gen_y: Fp2): G2CurveConfig;
}

export class G2Affine {
    cfg: &G2CurveConfig,
    x: Fp2,
    y: Fp2,
    infinity: bool,
    fn identity(cfg: &G2CurveConfig): G2Affine;
    fn generator(cfg: &G2CurveConfig): G2Affine;
    fn newUnchecked(cfg: &G2CurveConfig, x: Fp2, y: Fp2): G2Affine;
    fn isZero(_: G2Affine): bool;
    fn isOnCurve(_: G2Affine): bool;
    fn eq(_: G2Affine, other: G2Affine): bool;
    fn neg(_: G2Affine): G2Affine;
    fn intoGroup(_: G2Affine): G2Projective;
    fn mulBigInt(_: G2Affine, scalar: U256): G2Projective;
}

export class G2Projective {
    cfg: &G2CurveConfig,
    x: Fp2,
    y: Fp2,
    z: Fp2,
    fn zero(cfg: &G2CurveConfig): G2Projective;
    fn generator(cfg: &G2CurveConfig): G2Projective;
    fn isZero(_: G2Projective): bool;
    fn eq(_: G2Projective, other: G2Projective): bool;
    fn neg(_: G2Projective): G2Projective;
    fn double(_: G2Projective): G2Projective;
    fn add(_: G2Projective, other: G2Projective): G2Projective;
    fn sub(_: G2Projective, other: G2Projective): G2Projective;
    fn intoAffine(_: G2Projective): G2Affine;
    fn mulBigInt(_: G2Projective, scalar: U256): G2Projective;
}

export class EllCoeff {
    c0: Fp2,
    c1: Fp2,
    c2: Fp2,
}

export class G2HomProjective {
    x: Fp2,
    y: Fp2,
    z: Fp2,
    fn fromAffine(q: G2Affine): G2HomProjective;
    fn doubleStep(_: auto, two_inv: Fp, coeff_b: Fp2, twist_type: TwistType): EllCoeff;
    fn addStep(_: auto, q: G2Affine, twist_type: TwistType): EllCoeff;
}

export fn ellEval(f: Fp12, coeff: EllCoeff, p: SWAffine, twist_type: TwistType): Fp12;
export class BnConfig {
    fp: &FpConfig,
    fp2: &Fp2Config,
    fp6: &Fp6Config,
    fp12: &Fp12Config,
    g1: &SWCurveConfig,
    g2: &G2CurveConfig,
    x: u64,
    x_is_negative: bool,
    ate_loop_count: &[]i8,
    twist_type: TwistType,
    two_inv: Fp,
    fn init(fp: &FpConfig, fp2: &Fp2Config, fp6: &Fp6Config, fp12: &Fp12Config, g1: &SWCurveConfig, g2: &G2CurveConfig, x: u64, x_is_negative: bool, ate_loop_count: &[]i8, twist_type: TwistType): BnConfig;
    fn millerLoop(_: BnConfig, p: SWAffine, q: G2Affine): MillerLoopOutput;
    fn multiMillerLoop(_: BnConfig, ps: &[]SWAffine, qs: &[]G2Affine): MillerLoopOutput ! PairingError;
    fn finalExponentiationEasy(_: BnConfig, f: Fp12): Fp12 ! PairingError;
    fn pairing(_: BnConfig, p: SWAffine, q: G2Affine): PairingOutput ! PairingError;
}

export class Bls12Config {
    fp: &FpConfig,
    fp2: &Fp2Config,
    fp6: &Fp6Config,
    fp12: &Fp12Config,
    g1: &SWCurveConfig,
    g2: &G2CurveConfig,
    x: u64,
    x_is_negative: bool,
    twist_type: TwistType,
    two_inv: Fp,
    fn init(fp: &FpConfig, fp2: &Fp2Config, fp6: &Fp6Config, fp12: &Fp12Config, g1: &SWCurveConfig, g2: &G2CurveConfig, x: u64, x_is_negative: bool, twist_type: TwistType): Bls12Config;
    fn millerLoop(_: Bls12Config, p: SWAffine, q: G2Affine): MillerLoopOutput;
    fn pairing(_: Bls12Config, p: SWAffine, q: G2Affine): PairingOutput ! PairingError;
}

export class Bw6Config {
    fp: &FpConfig,
    g1: &SWCurveConfig,
    g2: &SWCurveConfig,
    x: U256,
    x_is_negative: bool,
    twist_type: TwistType,
    fn init(fp: &FpConfig, g1: &SWCurveConfig, g2: &SWCurveConfig, x: U256, x_is_negative: bool, twist_type: TwistType): Bw6Config;
    fn ateLoopLength(_: Bw6Config): usize;
}

export class Mnt4Config {
    fp: &FpConfig,
    fp2: &Fp2Config,
    g1: &SWCurveConfig,
    g2: &G2CurveConfig,
    ate_loop_count: U256,
    ate_is_loop_count_neg: bool,
    fn init(fp: &FpConfig, fp2: &Fp2Config, g1: &SWCurveConfig, g2: &G2CurveConfig, ate_loop_count: U256, ate_is_loop_count_neg: bool): Mnt4Config;
    fn ateLoopLength(_: Mnt4Config): usize;
}

export class Mnt6Config {
    fp: &FpConfig,
    fp2: &Fp2Config,
    g1: &SWCurveConfig,
    g2: &G2CurveConfig,
    ate_loop_count: U256,
    ate_is_loop_count_neg: bool,
    fn init(fp: &FpConfig, fp2: &Fp2Config, g1: &SWCurveConfig, g2: &G2CurveConfig, ate_loop_count: U256, ate_is_loop_count_neg: bool): Mnt6Config;
    fn ateLoopLength(_: Mnt6Config): usize;
}

export class BnG1Prepared {
    point: SWAffine,
    fn fromAffine(p: SWAffine): BnG1Prepared;
    fn fromProjective(p: SWProjective): BnG1Prepared;
    fn isZero(_: BnG1Prepared): bool;
}

export class BnFrobeniusParams {
    twist_mul_by_q_x: Fp2,
    twist_mul_by_q_y: Fp2,
    twist_mul_by_q2_x: Fp2,
    twist_mul_by_q2_y: Fp2,
    fn init(qx: Fp2, qy: Fp2, q2x: Fp2, q2y: Fp2): BnFrobeniusParams;
    fn mulByChar(_: BnFrobeniusParams, q: G2Affine): G2Affine;
    fn mulByChar2(_: BnFrobeniusParams, q: G2Affine): G2Affine;
}

export class BnG2Prepared {
    ell_coeffs: []EllCoeff,
    infinity: bool,
    fn identity(alloc: std.mem.Allocator): BnG2Prepared ! PairingError;
    fn fromAffine(alloc: std.mem.Allocator, bn: &BnConfig, frob: &BnFrobeniusParams, q: G2Affine): BnG2Prepared ! PairingError;
    fn deinit(_: BnG2Prepared, alloc: std.mem.Allocator);
    fn isZero(_: BnG2Prepared): bool;
    fn numCoeffs(_: BnG2Prepared): usize;
}

export fn bnMultiMillerLoopPrepared(alloc: std.mem.Allocator, bn: &BnConfig, ps: &[]BnG1Prepared, qs: &[]BnG2Prepared): MillerLoopOutput ! PairingError;
export fn cyclotomicExpByX(f: Fp12, x: u64, x_is_negative: bool): Fp12;
export fn bnFinalExponentiationFull(bn: &BnConfig, ml: MillerLoopOutput): PairingOutput ! PairingError;
export class Bls12G1Prepared {
    point: SWAffine,
    fn fromAffine(p: SWAffine): Bls12G1Prepared;
    fn fromProjective(p: SWProjective): Bls12G1Prepared;
    fn isZero(_: Bls12G1Prepared): bool;
}

export class Bls12G2Prepared {
    ell_coeffs: []EllCoeff,
    infinity: bool,
    fn identity(alloc: std.mem.Allocator): Bls12G2Prepared ! PairingError;
    fn fromAffine(alloc: std.mem.Allocator, bls: &Bls12Config, q: G2Affine): Bls12G2Prepared ! PairingError;
    fn deinit(_: Bls12G2Prepared, alloc: std.mem.Allocator);
    fn isZero(_: Bls12G2Prepared): bool;
    fn numCoeffs(_: Bls12G2Prepared): usize;
}

export fn bls12MultiMillerLoopPrepared(alloc: std.mem.Allocator, bls: &Bls12Config, ps: &[]Bls12G1Prepared, qs: &[]Bls12G2Prepared): MillerLoopOutput ! PairingError;
export fn bls12FinalExponentiationFull(bls: &Bls12Config, ml: MillerLoopOutput): PairingOutput ! PairingError;
export class Fp3Config {
    fp: &FpConfig,
    non_residue: Fp,
    fn init(fp: &FpConfig, non_residue: Fp): Fp3Config;
}

export class Fp3 {
    cfg: &Fp3Config,
    c0: Fp,
    c1: Fp,
    c2: Fp,
    fn zero(cfg: &Fp3Config): Fp3;
    fn one(cfg: &Fp3Config): Fp3;
    fn new(cfg: &Fp3Config, c0: Fp, c1: Fp, c2: Fp): Fp3;
    fn isZero(_: Fp3): bool;
    fn isOne(_: Fp3): bool;
    fn eq(_: Fp3, other: Fp3): bool;
    fn add(_: Fp3, other: Fp3): Fp3;
    fn sub(_: Fp3, other: Fp3): Fp3;
    fn neg(_: Fp3): Fp3;
    fn double(_: Fp3): Fp3;
    fn mulByFp(_: Fp3, s: Fp): Fp3;
    fn mulByNonResidue(_: Fp3): Fp3;
    fn mul(_: Fp3, other: Fp3): Fp3;
    fn square(_: Fp3): Fp3;
    fn inverse(_: Fp3): Fp3 ! FieldError;
}

export class Fp4Config {
    fp2: &Fp2Config,
    non_residue: Fp2,
    fn init(fp2: &Fp2Config, non_residue: Fp2): Fp4Config;
}

export class Fp4 {
    cfg: &Fp4Config,
    c0: Fp2,
    c1: Fp2,
    fn zero(cfg: &Fp4Config): Fp4;
    fn one(cfg: &Fp4Config): Fp4;
    fn new(cfg: &Fp4Config, c0: Fp2, c1: Fp2): Fp4;
    fn isZero(_: Fp4): bool;
    fn isOne(_: Fp4): bool;
    fn eq(_: Fp4, other: Fp4): bool;
    fn add(_: Fp4, other: Fp4): Fp4;
    fn sub(_: Fp4, other: Fp4): Fp4;
    fn conjugate(_: Fp4): Fp4;
    fn mul(_: Fp4, other: Fp4): Fp4;
    fn square(_: Fp4): Fp4;
    fn inverse(_: Fp4): Fp4 ! FieldError;
    fn pow(_: Fp4, exp: U256): Fp4;
}

export class Bw6EllCoeff {
    c0: Fp,
    c1: Fp,
    c2: Fp,
}

export class Bw6G2HomProjective {
    x: Fp,
    y: Fp,
    z: Fp,
    fn fromAffine(q: SWAffine): Bw6G2HomProjective;
    fn doubleStep(_: auto, two_inv: Fp, coeff_b: Fp, twist_type: TwistType): Bw6EllCoeff;
    fn addStep(_: auto, q: SWAffine, twist_type: TwistType): Bw6EllCoeff;
}

export class Bw6G1Prepared {
    point: SWAffine,
    fn fromAffine(p: SWAffine): Bw6G1Prepared;
    fn isZero(_: Bw6G1Prepared): bool;
}

export class Bw6G2Prepared {
    ell_coeffs_1: []Bw6EllCoeff,
    ell_coeffs_2: []Bw6EllCoeff,
    infinity: bool,
    fn identity(alloc: std.mem.Allocator): Bw6G2Prepared ! PairingError;
    fn fromAffine(alloc: std.mem.Allocator, bw6: &Bw6Config, loop1: &[]i8, loop2: &[]i8, q: SWAffine): Bw6G2Prepared ! PairingError;
    fn computeLoopCoeffs(alloc: std.mem.Allocator, two_inv: Fp, coeff_b: Fp, twist_type: TwistType, loop_bits: &[]i8, q: SWAffine): []Bw6EllCoeff ! PairingError;
    fn deinit(_: Bw6G2Prepared, alloc: std.mem.Allocator);
    fn isZero(_: Bw6G2Prepared): bool;
}

export fn bw6EllEval(f: Fp6, coeff: Bw6EllCoeff, p: SWAffine, fp2: &Fp2Config): Fp6;
export class Mnt4G1Prepared {
    x: Fp,
    y: Fp,
    x_twist: Fp2,
    y_twist: Fp2,
    infinity: bool,
    fn fromAffine(fp2: &Fp2Config, twist: Fp2, p: SWAffine): Mnt4G1Prepared;
}

export class Mnt4AteDoubleCoeffs {
    c_h: Fp2,
    c_4c: Fp2,
    c_j: Fp2,
    c_l: Fp2,
}

export class Mnt4AteAdditionCoeffs {
    c_l1: Fp2,
    c_rz: Fp2,
}

export class Mnt4G2Projective {
    x: Fp2,
    y: Fp2,
    z: Fp2,
    z_sq: Fp2,
    fn fromAffine(fp2: &Fp2Config, x: Fp2, y: Fp2): Mnt4G2Projective;
    fn doubleStep(_: auto, twist_coeff_a: Fp2): Mnt4AteDoubleCoeffs;
    fn addStep(_: auto, qx: Fp2, qy: Fp2): Mnt4AteAdditionCoeffs;
}

export fn mnt4MillerLoop(fp4: &Fp4Config, cfg: &Mnt4Config, p: Mnt4G1Prepared, qx: Fp2, qy: Fp2, twist_coeff_a: Fp2): Fp4;
export fn mnt4FinalExponentiation(f: Fp4, hard_exp: U256): Fp4 ! PairingError;
export class Mnt6G1Prepared {
    x: Fp,
    y: Fp,
    x_twist: Fp3,
    y_twist: Fp3,
    infinity: bool,
    fn fromAffine(fp3: &Fp3Config, twist: Fp3, p: SWAffine): Mnt6G1Prepared;
}

export class Mnt6G2Projective {
    x: Fp3,
    y: Fp3,
    z: Fp3,
    z_sq: Fp3,
    fn fromAffine(fp3: &Fp3Config, x: Fp3, y: Fp3): Mnt6G2Projective;
    fn doubleStep(_: auto, twist_coeff_a: Fp3): Mnt6AteDoubleCoeffs;
    fn addStep(_: auto, qx: Fp3, qy: Fp3): Mnt6AteAdditionCoeffs;
}

export class Mnt6AteDoubleCoeffs {
    c_h: Fp3,
    c_4c: Fp3,
    c_j: Fp3,
    c_l: Fp3,
}

export class Mnt6AteAdditionCoeffs {
    c_l1: Fp3,
    c_rz: Fp3,
}

export class Mnt6PairingElement {
    c0: Fp3,
    c1: Fp3,
    fn one(fp3: &Fp3Config): Mnt6PairingElement;
    fn eq(_: Mnt6PairingElement, other: Mnt6PairingElement): bool;
    fn conjugate(_: Mnt6PairingElement): Mnt6PairingElement;
    fn mul(_: Mnt6PairingElement, other: Mnt6PairingElement): Mnt6PairingElement;
    fn square(_: Mnt6PairingElement): Mnt6PairingElement;
}

export fn mnt6MillerLoop(fp3: &Fp3Config, cfg: &Mnt6Config, p: Mnt6G1Prepared, qx: Fp3, qy: Fp3, twist_coeff_a: Fp3): Mnt6PairingElement;
export error SerializationError { InvalidLength, InvalidPoint, InvalidFlags, NotInSubgroup, OutOfMemory }

export fn serializeSWBatchCompressed(alloc: std.mem.Allocator, points: &[]SWAffine): []u8 ! SerializationError;
export fn deserializeSWBatchCompressed(alloc: std.mem.Allocator, cfg: &SWCurveConfig, bytes: &[]u8, check_subgroup: bool): []SWAffine ! SerializationError;
export fn serializeSWBatchUncompressed(alloc: std.mem.Allocator, points: &[]SWAffine): []u8 ! SerializationError;
export fn deserializeSWBatchUncompressed(alloc: std.mem.Allocator, cfg: &SWCurveConfig, bytes: &[]u8, check_subgroup: bool): []SWAffine ! SerializationError;
export fn serializeTEBatchCompressed(alloc: std.mem.Allocator, points: &[]TEAffine): []u8 ! SerializationError;
export fn deserializeTEBatchCompressed(alloc: std.mem.Allocator, cfg: &TECurveConfig, bytes: &[]u8, check_subgroup: bool): []TEAffine ! SerializationError;
export fn serializeDoubleOddBatchCompressed(alloc: std.mem.Allocator, points: &[]DoubleOddAffine): []u8 ! SerializationError;
export fn deserializeDoubleOddBatchCompressed(alloc: std.mem.Allocator, cfg: &DoubleOddConfig, bytes: &[]u8): []DoubleOddAffine ! SerializationError;
export fn serializeG2Uncompressed(p: G2Affine): [128]u8;
export fn deserializeG2Uncompressed(cfg: &G2CurveConfig, bytes: &[]u8): G2Affine ! SerializationError;
export fn swAffineBatchToProjective(alloc: std.mem.Allocator, points: &[]SWAffine): []SWProjective ! SerializationError;
export fn teAffineBatchToProjective(alloc: std.mem.Allocator, points: &[]TEAffine): []TEProjective ! SerializationError;
export fn doubleOddAffineBatchToProjective(alloc: std.mem.Allocator, points: &[]DoubleOddAffine): []DoubleOddProjective ! SerializationError;
export fn bnPairingProductIsOne(bn: &BnConfig, ps: &[]SWAffine, qs: &[]G2Affine): bool ! PairingError;
export fn bls12PairingEqual(bls: &Bls12Config, p1: SWAffine, q1: G2Affine, p2: SWAffine, q2: G2Affine): bool ! PairingError;
export fn bnPairingEqual(bn: &BnConfig, p1: SWAffine, q1: G2Affine, p2: SWAffine, q2: G2Affine): bool ! PairingError;
export fn swMulBitsBe(base: SWProjective, bits_be: &[]bool): SWProjective;
export fn teMulBitsBe(base: TEProjective, bits_be: &[]bool): TEProjective;
export fn doubleOddMulBitsBe(base: DoubleOddProjective, bits_be: &[]bool): DoubleOddProjective;
export fn g2MulBitsBe(base: G2Projective, bits_be: &[]bool): G2Projective;
export fn swScalarMulU64(base: SWProjective, k: u64): SWProjective;
export fn teScalarMulU64(base: TEProjective, k: u64): TEProjective;
export fn doubleOddScalarMulU64(base: DoubleOddProjective, k: u64): DoubleOddProjective;
export fn g2ScalarMulU64(base: G2Projective, k: u64): G2Projective;
