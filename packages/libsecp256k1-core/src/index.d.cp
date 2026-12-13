// Type definitions for CP

export error SecpError { InvalidSignature, InvalidPublicKey, InvalidSecretKey, InvalidRecoveryId, InvalidMessage, InvalidInputLength, TweakOutOfRange, InvalidAffine }

export enum Error {
    InvalidSignature,
    InvalidPublicKey,
    InvalidSecretKey,
    InvalidRecoveryId,
    InvalidMessage,
    InvalidInputLength,
    TweakOutOfRange,
    InvalidAffine
}

export class FieldSqrtResult {
    val: Field,
    ok: bool,
}

export enum Ordering {
    Less,
    Equal,
    Greater
}

export class FieldStorage {
    n: [8]u32,
    fn default(): FieldStorage;
    fn new(d7: u32, d6: u32, d5: u32, d4: u32, d3: u32, d2: u32, d1: u32, d0: u32): FieldStorage;
    fn cmov(_: auto, other: FieldStorage, flag: bool);
    fn toField(): Field;
    fn eq(other: FieldStorage): bool;
}

export class Field {
    n: [10]u32,
    magnitude: u32,
    normalized: bool,
    fn default(): Field;
    fn newRaw(d9: u32, d8: u32, d7: u32, d6: u32, d5: u32, d4: u32, d3: u32, d2: u32, d1: u32, d0: u32): Field;
    fn new(d7: u32, d6: u32, d5: u32, d4: u32, d3: u32, d2: u32, d1: u32, d0: u32): Field;
    fn fromInt(a: u32): Field;
    fn fromStorage(s: FieldStorage): Field;
    fn toStorage(): FieldStorage;
    fn verify(): bool;
    fn normalize(_: auto);
    fn normalizeWeak(_: auto);
    fn normalizeVar(_: auto);
    fn normalizesToZero(): bool;
    fn normalizesToZeroVar(): bool;
    fn setInt(_: auto, a: u32);
    fn isZero(): bool;
    fn isOdd(): bool;
    fn clear(_: auto);
    fn setB32(_: auto, a: [32]u8): bool;
    fn fillB32(r: &mut [32]u8);
    fn b32(): [32]u8;
    fn negInPlace(_: auto, other: Field, m: u32);
    fn neg(m: u32): Field;
    fn mulInt(_: auto, a: u32);
    fn addAssign(_: auto, other: Field);
    fn add(other: Field): Field;
    fn cmpVar(other: Field): Ordering;
    fn eqVar(other: Field): bool;
    fn eq(other: Field): bool;
    fn mulInner(_: auto, a: Field, b: Field);
    fn sqrInner(_: auto, a: Field);
    fn mulInPlace(_: auto, a: Field, b: Field);
    fn mul(other: Field): Field;
    fn mulAssign(_: auto, other: Field);
    fn sqrInPlace(_: auto, a: Field);
    fn sqr(): Field;
    fn sqrt(): FieldSqrtResult;
    fn inv(): Field;
    fn invVar(): Field;
    fn isQuadVar(): bool;
    fn cmov(_: auto, other: Field, flag: bool);
}

export class Scalar {
    d: [8]u32,
    fn default(): Scalar;
    fn fromInt(v: u32): Scalar;
    fn clear(_: auto);
    fn setInt(_: auto, v: u32);
    fn bits(offset: usize, count: usize): u32;
    fn bitsVar(offset: usize, count: usize): u32;
    fn checkOverflow(): u8;
    fn reduce(_: auto, overflow: u8);
    fn caddBit(_: auto, bit_in: usize, flag: bool);
    fn setB32(_: auto, bytes: [32]u8): bool;
    fn fillB32(bin: &mut [32]u8);
    fn b32(): [32]u8;
    fn isZero(): bool;
    fn isOne(): bool;
    fn isEven(): bool;
    fn isHigh(): bool;
    fn condNegAssign(_: auto, flag: bool);
    fn neg(): Scalar;
    fn addAssign(_: auto, other: Scalar);
    fn add(other: Scalar): Scalar;
    fn eq(other: Scalar): bool;
    fn reduce512(_: auto, l: [16]u32);
    fn mul512(b: Scalar, l: &mut [16]u32);
    fn sqr512(l: &mut [16]u32);
    fn mulInPlace(_: auto, a: Scalar, b: Scalar);
    fn mul(other: Scalar): Scalar;
    fn mulAssign(_: auto, other: Scalar);
    fn shrInt(_: auto, n: usize): u32;
    fn sqrInPlace(_: auto, a: Scalar);
    fn sqr(): Scalar;
    fn invInPlace(_: auto, x: Scalar);
    fn inv(): Scalar;
    fn invVar(): Scalar;
}

export class AffineStorage {
    x: FieldStorage,
    y: FieldStorage,
    fn default(): AffineStorage;
    fn new(x: FieldStorage, y: FieldStorage): AffineStorage;
    fn cmov(_: auto, a: AffineStorage, flag: bool);
    fn toAffine(): Affine;
    fn eq(other: AffineStorage): bool;
}

export class Affine {
    x: Field,
    y: Field,
    infinity: bool,
    fn default(): Affine;
    fn new(x: Field, y: Field): Affine;
    fn infinityPoint(): Affine;
    fn generator(): Affine;
    fn fromGej(a: Jacobian): Affine;
    fn fromStorage(s: AffineStorage): Affine;
    fn toStorage(): AffineStorage;
    fn setXy(_: auto, x: Field, y: Field);
    fn setXquad(_: auto, x: Field): bool;
    fn setXoVar(_: auto, x: Field, odd: bool): bool;
    fn isInfinity(): bool;
    fn isValidVar(): bool;
    fn negInPlace(_: auto, other: Affine);
    fn neg(): Affine;
    fn setGej(_: auto, a: Jacobian);
    fn setGejVar(_: auto, a: Jacobian);
    fn setGejZinv(_: auto, a: Jacobian, zi: Field);
    fn clear(_: auto);
    fn eq(other: Affine): bool;
}

export class Jacobian {
    x: Field,
    y: Field,
    z: Field,
    infinity: bool,
    fn default(): Jacobian;
    fn new(x: Field, y: Field): Jacobian;
    fn infinityPoint(): Jacobian;
    fn fromGe(a: Affine): Jacobian;
    fn setInfinity(_: auto);
    fn setGe(_: auto, a: Affine);
    fn eqXVar(x: Field): bool;
    fn negInPlace(_: auto, a: Jacobian);
    fn neg(): Jacobian;
    fn isInfinity(): bool;
    fn hasQuadYVar(): bool;
    fn doubleNonzeroInPlace(_: auto, a: Jacobian, rzr: (&mut Field)?);
    fn doubleVarInPlace(_: auto, a: Jacobian, rzr: (&mut Field)?);
    fn doubleVar(rzr: (&mut Field)?): Jacobian;
    fn addVarInPlace(_: auto, a: Jacobian, b: Jacobian, rzr: (&mut Field)?);
    fn addVar(b: Jacobian, rzr: (&mut Field)?): Jacobian;
    fn addGeInPlace(_: auto, a: Jacobian, b: Affine);
    fn addGe(b: Affine): Jacobian;
    fn addGeVarInPlace(_: auto, a: Jacobian, b: Affine, rzr: (&mut Field)?);
    fn addGeVar(b: Affine, rzr: (&mut Field)?): Jacobian;
    fn addZinvVarInPlace(_: auto, a: Jacobian, b: Affine, bzinv: Field);
    fn addZinvVar(b: Affine, bzinv: Field): Jacobian;
    fn clear(_: auto);
    fn rescale(_: auto, s: Field);
}

export fn setTableGejVar(r: []Affine, a: &[]Jacobian, zr: &[]Field);
export fn globalzSetTableGej(r: []Affine, globalz: &mut Field, a: &[]Jacobian, zr: &[]Field);
export fn invAllVar(allocator: std.mem.Allocator, fields: &[]Field): ![]Field;
export fn setAllGejVar(allocator: std.mem.Allocator, a: &[]Jacobian): ![]Affine;
export fn oddMultiplesTable(prej: []Jacobian, zr: []Field, a: Jacobian);
export fn ecmultWnaf(wnaf: []i32, a: Scalar, w: usize): i32;
export fn ecmultWnafConst(wnaf: []i32, a: Scalar, w: usize): i32;
export class ECMultContext {
    pre_g: []AffineStorage,
    window_g: usize,
    fn initWithWindow(allocator: std.mem.Allocator, window_g: usize): !ECMultContext;
    fn newBoxed(allocator: std.mem.Allocator): !ECMultContext;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn ecmult(r: &mut Jacobian, a: Jacobian, na: Scalar, ng: Scalar);
    fn ecmultConst(r: &mut Jacobian, a: Affine, scalar: Scalar);
}

export fn genBlind(): Scalar;
export fn genInitial(): Jacobian;
export class ECMultGenContext {
    prec: []AffineStorage,
    blind: Scalar,
    initial: Jacobian,
    fn newBoxed(allocator: std.mem.Allocator): !ECMultGenContext;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn ecmultGen(r: &mut Jacobian, gn: Scalar);
}

export class SignatureArray {
    buf: [72]u8,
    length: usize,
    fn new(size: usize): SignatureArray;
    fn len(): usize;
    fn isEmpty(): bool;
    fn asSlice(): &[]u8;
}

export class Decoder {
    data: &[]u8,
    pos: usize,
    fn new(arr: &[]u8): Decoder;
    fn remainingLen(): usize;
    fn read(_: auto): u8 ! SecpError;
    fn peek(forward: usize): u8 ! SecpError;
    fn peekSlice(len: usize): &[]u8 ! SecpError;
    fn skip(_: auto, len: usize): void ! SecpError;
    fn readConstructedSequence(_: auto): void ! SecpError;
    fn readLen(_: auto): usize ! SecpError;
    fn readInteger(_: auto): Scalar ! SecpError;
    fn readSeqLenLax(_: auto): usize ! SecpError;
    fn readLenLax(_: auto): usize ! SecpError;
    fn readIntegerLax(_: auto): Scalar ! SecpError;
}

export fn encodeDerSignature(r: Scalar, s: Scalar): SignatureArray;
export fn pMinusOrder(): Field;
export fn orderAsFe(): Field;
export class RawSignResult {
    r: Scalar,
    s: Scalar,
    rec_id: u8,
}

export fn verifyRaw(ctx: ECMultContext, sigr: Scalar, sigs: Scalar, pubkey: Affine, message: Scalar): bool;
export fn recoverRaw(ctx: ECMultContext, sigr: Scalar, sigs: Scalar, rec_id: u8, message: Scalar): Affine ! SecpError;
export fn signRaw(ctx: ECMultGenContext, seckey: Scalar, message: Scalar, nonce: Scalar): RawSignResult ! SecpError;
export fn ecdhRawSha256(ctx: ECMultContext, point: Affine, scalar: Scalar): [32]u8?;
export fn glvBeta(): Field;
export fn glvLambda(): Scalar;
export fn applyEndomorphism(p: Affine): Affine;
export fn applyEndomorphismJacobian(p: Jacobian): Jacobian;
export fn serializeCompressed(p: Affine): [33]u8 ! SecpError;
export fn serializeUncompressed(p: Affine): [65]u8 ! SecpError;
export fn parseSec1Point(bytes: &[]u8): Affine ! SecpError;
export fn hexToB32(hex: &[]u8): [32]u8 ! SecpError;
export fn b32ToHex(bytes: [32]u8): [64]u8;
export fn scalarFromHex(hex: &[]u8): Scalar ! SecpError;
export fn fieldFromHex(hex: &[]u8): Field ! SecpError;
export class RawVerifyItem {
    sigr: Scalar,
    sigs: Scalar,
    pubkey: Affine,
    message: Scalar,
}

export fn verifyBatchRaw(ctx: ECMultContext, items: &[]RawVerifyItem): bool;
export fn scalarSub(a: Scalar, b: Scalar): Scalar;
export fn fieldSub(a: Field, b: Field): Field;
