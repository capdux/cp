// Source: crates.io/libsecp256k1@0.7.2 (https://github.com/paritytech/libsecp256k1, Apache-2.0) | Upstream LOC: 903 -> CP LOC: 828 (91.7%)
// Pure CP implementation of the secp256k1 curve and fast ECDSA signatures.

export { HmacDrbgSha256 } from "./drbg.cp";
export { PublicKeyFormat, SecretKey, PublicKey } from "./keys.cp";
export {
    SecpMessage,
    RecoveryId,
    Signature,
    SharedSecret,
    SignOutput,
    verifyWithContext,
    recoverWithContext,
    signWithContext,
} from "./sig.cp";

// Re-export core types and constants from libsecp256k1-core
export {
    SecpError,
    Error,
    Field,
    FieldStorage,
    Scalar,
    Affine,
    AffineStorage,
    Jacobian,
    ECMultContext,
    ECMultGenContext,
    SignatureArray,
    Decoder,
    TAG_PUBKEY_EVEN,
    TAG_PUBKEY_ODD,
    TAG_PUBKEY_FULL,
    TAG_PUBKEY_HYBRID_EVEN,
    TAG_PUBKEY_HYBRID_ODD,
    MESSAGE_SIZE,
    SECRET_KEY_SIZE,
    RAW_PUBLIC_KEY_SIZE,
    FULL_PUBLIC_KEY_SIZE,
    COMPRESSED_PUBLIC_KEY_SIZE,
    SIGNATURE_SIZE,
    DER_MAX_SIGNATURE_SIZE,
} from "libsecp256k1-core";
