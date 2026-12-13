// Type definitions for CP

export class HmacDrbgSha256 {
    k: [32]u8,
    v: [32]u8,
    fn new(entropy: &[]u8, nonce: &[]u8): HmacDrbgSha256;
    fn newWithExtra(entropy: &[]u8, nonce: &[]u8, extra: &[]u8): HmacDrbgSha256;
    fn update(_: auto, d1: (&[]u8)?, d2: (&[]u8)?, d3: (&[]u8)?);
    fn generate(_: auto, out: &mut [32]u8);
    fn nextBlock(_: auto): [32]u8;
    fn clear(_: auto);
}

export enum PublicKeyFormat {
    Compressed,
    Full,
    Raw
}

export class SecretKey {
    scalar: Scalar,
    fn default(): SecretKey;
    fn parse(p: [SECRET_KEY_SIZE]u8): SecretKey ! SecpError;
    fn parseSlice(p: &[]u8): SecretKey ! SecpError;
    fn random(): SecretKey;
    fn tryFromScalar(s: Scalar): SecretKey ! SecpError;
    fn toScalar(): Scalar;
    fn serialize(): [SECRET_KEY_SIZE]u8;
    fn tweakAddAssign(_: auto, tweak: SecretKey): void ! SecpError;
    fn tweakMulAssign(_: auto, tweak: SecretKey): void ! SecpError;
    fn inv(): SecretKey;
    fn clear(_: auto);
    fn isZero(): bool;
    fn eq(other: SecretKey): bool;
}

export class PublicKey {
    point: Affine,
    fn fromSecretKeyWithContext(seckey: SecretKey, context: ECMultGenContext): PublicKey;
    fn tryFromAffine(value: Affine): PublicKey ! SecpError;
    fn parse(p: [FULL_PUBLIC_KEY_SIZE]u8): PublicKey ! SecpError;
    fn parseCompressed(p: [COMPRESSED_PUBLIC_KEY_SIZE]u8): PublicKey ! SecpError;
    fn parseRaw(p: [RAW_PUBLIC_KEY_SIZE]u8): PublicKey ! SecpError;
    fn parseSlice(p: &[]u8, format: PublicKeyFormat?): PublicKey ! SecpError;
    fn serialize(): [FULL_PUBLIC_KEY_SIZE]u8;
    fn serializeCompressed(): [COMPRESSED_PUBLIC_KEY_SIZE]u8;
    fn tweakAddAssignWithContext(_: auto, tweak: SecretKey, context: ECMultContext): void ! SecpError;
    fn tweakMulAssignWithContext(_: auto, tweak: SecretKey, context: ECMultContext): void ! SecpError;
    fn combine(keys: &[]PublicKey): PublicKey ! SecpError;
    fn toAffine(): Affine;
    fn eq(other: PublicKey): bool;
}

export class SecpMessage {
    scalar: Scalar,
    fn parse(p: [MESSAGE_SIZE]u8): SecpMessage;
    fn parseSlice(p: &[]u8): SecpMessage ! SecpError;
    fn serialize(): [MESSAGE_SIZE]u8;
    fn eq(other: SecpMessage): bool;
}

export class RecoveryId {
    id: u8,
    fn parse(p: u8): RecoveryId ! SecpError;
    fn parseRpc(p: u8): RecoveryId ! SecpError;
    fn serialize(): u8;
    fn toU8(): u8;
    fn toI32(): i32;
    fn eq(other: RecoveryId): bool;
}

export class Signature {
    r: Scalar,
    s: Scalar,
    fn parseOverflowing(p: [SIGNATURE_SIZE]u8): Signature;
    fn parseStandard(p: [SIGNATURE_SIZE]u8): Signature ! SecpError;
    fn parseOverflowingSlice(p: &[]u8): Signature ! SecpError;
    fn parseStandardSlice(p: &[]u8): Signature ! SecpError;
    fn parseDer(p: &[]u8): Signature ! SecpError;
    fn parseDerLax(p: &[]u8): Signature ! SecpError;
    fn normalizeS(_: auto);
    fn serialize(): [SIGNATURE_SIZE]u8;
    fn serializeDer(): SignatureArray;
    fn eq(other: Signature): bool;
}

export class SharedSecret {
    bytes: [32]u8,
    fn newWithContext(pubkey: PublicKey, seckey: SecretKey, context: ECMultContext): SharedSecret ! SecpError;
    fn asSlice(): &[]u8;
    fn eq(other: SharedSecret): bool;
}

export class SignOutput {
    signature: Signature,
    recovery_id: RecoveryId,
}

export fn verifyWithContext(message: SecpMessage, signature: Signature, pubkey: PublicKey, context: ECMultContext): bool;
export fn recoverWithContext(message: SecpMessage, signature: Signature, recovery_id: RecoveryId, context: ECMultContext): PublicKey ! SecpError;
export fn signWithContext(message: SecpMessage, seckey: SecretKey, context: ECMultGenContext): SignOutput;
export { SecpError, Error, Field, FieldStorage, Scalar, Affine, AffineStorage, Jacobian, ECMultContext, ECMultGenContext, SignatureArray, Decoder, TAG_PUBKEY_EVEN, TAG_PUBKEY_ODD, TAG_PUBKEY_FULL, TAG_PUBKEY_HYBRID_EVEN, TAG_PUBKEY_HYBRID_ODD, MESSAGE_SIZE, SECRET_KEY_SIZE, RAW_PUBLIC_KEY_SIZE, FULL_PUBLIC_KEY_SIZE, COMPRESSED_PUBLIC_KEY_SIZE, SIGNATURE_SIZE, DER_MAX_SIGNATURE_SIZE } from "libsecp256k1-core";
