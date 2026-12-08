// Source: crates.io/signatory@0.27.1 (https://github.com/iqlusioninc/crates/tree/main/signatory, Apache-2.0 OR MIT) | Upstream LOC: 1309 -> CP LOC: 1282 (97.9%)
// Pure CP port of crates.io/signatory — multi-algorithm cryptographic signing keyrings reusing cap:crypto, pkcs8, and ecdsa.

pub import {
    SignatoryErr,
    ErrorKind,
    SignatoryError,
} from "./error.cp";

pub import {
    OID_ED25519_STR,
    OID_EC_PUBLIC_KEY_STR,
    OID_NIST_P256_STR,
    OID_NIST_P384_STR,
    OID_SECP256K1_STR,
    Algorithm,
} from "./algorithm.cp";

pub import {
    MAX_KEY_NAME_LEN,
    KeyName,
    KeyInfo,
    KeyHandleTag,
    KeyHandle,
    StoredKeyEntry,
    FsKeyStore,
} from "./key.cp";

pub import {
    ED25519_SIGNATURE_LEN,
    ED25519_PUBLIC_KEY_LEN,
    ED25519_SEED_LEN,
    Ed25519Signature,
    Ed25519VerifyingKey,
    Ed25519SigningKey,
    Ed25519KeyRing,
} from "./ed25519.cp";

pub import {
    NistP256Signature,
    NistP256VerifyingKey,
    NistP256SigningKey,
    NistP256KeyRing,
    NistP384Signature,
    NistP384VerifyingKey,
    NistP384SigningKey,
    NistP384KeyRing,
    Secp256k1Signature,
    Secp256k1VerifyingKey,
    Secp256k1SigningKey,
    Secp256k1KeyRing,
    EcdsaKeyRing,
} from "./ecdsa.cp";

pub import {
    KeyRing,
} from "./keyring.cp";
