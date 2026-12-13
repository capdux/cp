// Type definitions for CP

export error P521Error { InvalidLength, InvalidEncoding, OutOfRange, NotInvertible, NoSquareRoot, NotOnCurve, InvalidSignature, InvalidSecretKey, InvalidPublicKey, HashToCurveFailed, OutOfMemory }

export class U576 {
    limbs: [9]u64,
    fn zero(): U576;
    fn one(): U576;
    fn fromU64(v: u64): U576;
    fn fromLimbs(limbs: [9]u64): U576;
    fn fromBeBytes66(bytes: &[]u8): U576 ! P521Error;
    fn toBeBytes66(): [66]u8;
    fn fromLeBytes72(bytes: &[]u8): U576 ! P521Error;
    fn toLeBytes72(): [72]u8;
    fn fromHex(hex_str: &[]u8): U576 ! P521Error;
    fn isZero(): bool;
    fn isOdd(): bool;
    fn eq(other: U576): bool;
    fn ctSelect(other: U576, choice: bool): U576;
    fn cmp(other: U576): i8;
    fn lt(other: U576): bool;
    fn le(other: U576): bool;
    fn gt(other: U576): bool;
    fn ge(other: U576): bool;
    fn bit(idx: usize): bool;
    fn numBits(): usize;
    fn shl1(): U576;
    fn shr1(): U576;
    fn shr(shift: usize): U576;
    fn getWindow(bit_offset: usize, width: usize): u64;
    fn addWithCarry(other: U576): AddResult576;
    fn subWithBorrow(other: U576): SubResult576;
    fn addWrapping(other: U576): U576;
    fn subWrapping(other: U576): U576;
    fn mulWide(other: U576): [18]u64;
    fn reduceBeBytesMod(bytes: &[]u8, modulus: U576): U576;
}

export class AddResult576 {
    value: U576,
    carry: bool,
}

export class SubResult576 {
    value: U576,
    borrow: bool,
}

export fn p521PrimeModulus(): U576;
export class FieldElement {
    val: U576,
    fn zero(): FieldElement;
    fn one(): FieldElement;
    fn fromU64(v: u64): FieldElement;
    fn fromHex(hex_str: &[]u8): FieldElement ! P521Error;
    fn fromBytes(bytes: &[]u8): FieldElement ! P521Error;
    fn fromBeBytesReduced(bytes: &[]u8): FieldElement;
    fn toBytes(): [66]u8;
    fn reduceU576(x: U576): FieldElement;
    fn reduceWide(wide: [18]u64): FieldElement;
    fn isZero(): bool;
    fn isOne(): bool;
    fn isOdd(): bool;
    fn eq(other: FieldElement): bool;
    fn ctSelect(other: FieldElement, choice: bool): FieldElement;
    fn add(other: FieldElement): FieldElement;
    fn sub(other: FieldElement): FieldElement;
    fn neg(): FieldElement;
    fn double(): FieldElement;
    fn mul(other: FieldElement): FieldElement;
    fn square(): FieldElement;
    fn squareN(n: usize): FieldElement;
    fn invert(): FieldElement ! P521Error;
    fn sqrt(): FieldElement ! P521Error;
    fn sqrtRatio(num: FieldElement, den: FieldElement): SqrtRatioResult;
    fn toLoose(): LooseFieldElement;
}

export class SqrtRatioResult {
    is_square: bool,
    value: FieldElement,
}

export class LooseFieldElement {
    val: U576,
    fn fromTight(fe: FieldElement): LooseFieldElement;
    fn add(other: LooseFieldElement): LooseFieldElement;
    fn relax(): FieldElement;
    fn mul(other: LooseFieldElement): FieldElement;
}

export class FieldElement32 {
    limbs: [19]u32,
    fn fromFieldElement(fe: FieldElement): FieldElement32;
    fn toFieldElement(): FieldElement;
    fn add(other: FieldElement32): FieldElement32;
}

export fn fieldBatchInvert(alloc: std.mem.Allocator, elements: []FieldElement): void ! P521Error;
export fn p521Order(): U576;
export fn p521HalfOrder(): U576;
export class ScalarMontParams {
    modulus: U576,
    inv: u64,
    r: U576,
    r2: U576,
    fn computeInv(m0: u64): u64;
    fn modReduceWide(wide: [18]u64, modulus: U576): U576;
    fn init(): ScalarMontParams;
    fn montReduce(t_in: [18]u64): U576;
    fn mul(a: U576, b: U576): U576;
    fn pow(base: U576, exp: U576): U576;
}

export class Scalar {
    val: U576,
    fn zero(): Scalar;
    fn one(): Scalar;
    fn fromU64(v: u64): Scalar;
    fn fromHex(hex_str: &[]u8): Scalar ! P521Error;
    fn fromBytes(bytes: &[]u8): Scalar ! P521Error;
    fn fromBytesReduced(bytes: &[]u8): Scalar;
    fn fromSha512Digest(digest: &[]u8): Scalar;
    fn toBytes(): [66]u8;
    fn isZero(): bool;
    fn isOne(): bool;
    fn isOdd(): bool;
    fn isHigh(): bool;
    fn eq(other: Scalar): bool;
    fn ctSelect(other: Scalar, choice: bool): Scalar;
    fn add(other: Scalar): Scalar;
    fn sub(other: Scalar): Scalar;
    fn neg(): Scalar;
    fn double(): Scalar;
    fn mul(other: Scalar): Scalar;
    fn square(): Scalar;
    fn pow(exp: U576): Scalar;
    fn invert(): Scalar ! P521Error;
    fn bit(idx: usize): bool;
    fn numBits(): usize;
    fn getWindow(bit_offset: usize, width: usize): u64;
}

export class NonZeroScalar {
    scalar: Scalar,
    fn new(s: Scalar): NonZeroScalar ! P521Error;
    fn fromBytes(bytes: &[]u8): NonZeroScalar ! P521Error;
    fn toBytes(): [66]u8;
    fn invert(): NonZeroScalar;
}

export fn p521CoeffA(): FieldElement;
export fn p521CoeffB(): FieldElement;
export fn p521GeneratorX(): FieldElement;
export fn p521GeneratorY(): FieldElement;
export fn evalCurveRhs(x: FieldElement): FieldElement;
export class AffinePoint {
    x: FieldElement,
    y: FieldElement,
    infinity: bool,
    fn identity(): AffinePoint;
    fn generator(): AffinePoint;
    fn newUnchecked(x: FieldElement, y: FieldElement): AffinePoint;
    fn new(x: FieldElement, y: FieldElement): AffinePoint ! P521Error;
    fn isIdentity(): bool;
    fn isOnCurve(): bool;
    fn eq(other: AffinePoint): bool;
    fn neg(): AffinePoint;
    fn ctSelect(other: AffinePoint, choice: bool): AffinePoint;
    fn toProjective(): ProjectivePoint;
    fn decompress(x_bytes: &[]u8, y_is_odd: bool): AffinePoint ! P521Error;
    fn toSec1Compressed(): [67]u8 ! P521Error;
    fn toSec1Uncompressed(): [133]u8 ! P521Error;
    fn fromSec1Bytes(bytes: &[]u8): AffinePoint ! P521Error;
}

export class ProjectivePoint {
    x: FieldElement,
    y: FieldElement,
    z: FieldElement,
    fn identity(): ProjectivePoint;
    fn generator(): ProjectivePoint;
    fn isIdentity(): bool;
    fn eq(other: ProjectivePoint): bool;
    fn ctSelect(other: ProjectivePoint, choice: bool): ProjectivePoint;
    fn neg(): ProjectivePoint;
    fn add(other: ProjectivePoint): ProjectivePoint;
    fn sub(other: ProjectivePoint): ProjectivePoint;
    fn double(): ProjectivePoint;
    fn addMixed(other: AffinePoint): ProjectivePoint;
    fn toAffine(): AffinePoint;
    fn mul(scalar: Scalar): ProjectivePoint;
    fn lincomb2(p1: ProjectivePoint, s1: Scalar, p2: ProjectivePoint, s2: Scalar): ProjectivePoint;
    fn batchToAffine(alloc: std.mem.Allocator, points: &[]ProjectivePoint): []AffinePoint ! P521Error;
}

export class BasepointTable {
    entries: []AffinePoint,
    fn init(alloc: std.mem.Allocator): BasepointTable ! P521Error;
    fn deinit(alloc: std.mem.Allocator);
    fn mul(scalar: Scalar): ProjectivePoint;
}

export fn hmacSha512(alloc: std.mem.Allocator, key: &[]u8, data: &[]u8): [64]u8 ! P521Error;
export fn rfc6979GenerateK(alloc: std.mem.Allocator, secret: NonZeroScalar, msg_hash: &[]u8): NonZeroScalar ! P521Error;
export class SecretKey {
    scalar: NonZeroScalar,
    fn fromBytes(bytes: &[]u8): SecretKey ! P521Error;
    fn fromScalar(s: NonZeroScalar): SecretKey;
    fn toBytes(): [66]u8;
    fn publicKey(): PublicKey;
}

export class PublicKey {
    point: AffinePoint,
    fn fromSec1Bytes(bytes: &[]u8): PublicKey ! P521Error;
    fn fromAffine(pt: AffinePoint): PublicKey ! P521Error;
    fn toSec1Compressed(): [67]u8 ! P521Error;
    fn toSec1Uncompressed(): [133]u8 ! P521Error;
    fn eq(other: PublicKey): bool;
}

export class SharedSecret {
    raw_bytes: [66]u8,
    fn rawSecretBytes(): [66]u8;
    fn eq(other: SharedSecret): bool;
}

export fn diffieHellman(secret: NonZeroScalar, peer_public: AffinePoint): SharedSecret ! P521Error;
export class Signature {
    r: NonZeroScalar,
    s: NonZeroScalar,
    fn fromScalars(r: Scalar, s: Scalar): Signature ! P521Error;
    fn fromBytes(bytes: &[]u8): Signature ! P521Error;
    fn toBytes(): [132]u8;
    fn normalizeS(): Signature;
    fn isLowS(): bool;
    fn eq(other: Signature): bool;
    fn toDer(alloc: std.mem.Allocator): []u8 ! P521Error;
    fn fromDer(der: &[]u8): Signature ! P521Error;
}

export class SigningKey {
    secret: NonZeroScalar,
    fn fromBytes(bytes: &[]u8): SigningKey ! P521Error;
    fn fromSecretKey(sk: SecretKey): SigningKey;
    fn verifyingKey(): VerifyingKey;
    fn signPrehash(alloc: std.mem.Allocator, prehash: &[]u8): Signature ! P521Error;
    fn signPrehashWithK(prehash: &[]u8, k: NonZeroScalar): Signature ! P521Error;
    fn sign(alloc: std.mem.Allocator, msg: &[]u8): Signature ! P521Error;
}

export class VerifyingKey {
    point: AffinePoint,
    fn fromSec1Bytes(bytes: &[]u8): VerifyingKey ! P521Error;
    fn fromPublicKey(pk: PublicKey): VerifyingKey;
    fn verifyPrehash(prehash: &[]u8, sig: Signature): bool;
    fn verify(msg: &[]u8, sig: Signature): bool;
}

export fn expandMessageXmdSha512(alloc: std.mem.Allocator, msg: &[]u8, dst: &[]u8, len_in_bytes: usize): []u8 ! P521Error;
export fn hashToFieldP521(alloc: std.mem.Allocator, msg: &[]u8, dst: &[]u8, count: usize): []FieldElement ! P521Error;
export fn mapToCurveSimpleSwu(u: FieldElement): AffinePoint;
export fn hashToCurve(alloc: std.mem.Allocator, msg: &[]u8, dst: &[]u8): ProjectivePoint ! P521Error;
export fn encodeToCurve(alloc: std.mem.Allocator, msg: &[]u8, dst: &[]u8): ProjectivePoint ! P521Error;
export fn hashToScalar(alloc: std.mem.Allocator, msg: &[]u8, dst: &[]u8): Scalar ! P521Error;
export fn fiatP52132CarryAdd(out1: &mut TightFieldElement32, arg1: &TightFieldElement32, arg2: &TightFieldElement32);
export fn fiatP52132CarryMul(out1: &mut TightFieldElement32, arg1: &LooseFieldElement32, arg2: &LooseFieldElement32);
export fn fiatP52132CarrySquare(out1: &mut TightFieldElement32, arg1: &LooseFieldElement32);
