// Type definitions for CP

import { SignatoryErr, ErrorKind, SignatoryError } from "./error.cp";
import { OID_ED25519_STR, OID_EC_PUBLIC_KEY_STR, OID_NIST_P256_STR, OID_NIST_P384_STR, OID_SECP256K1_STR, Algorithm } from "./algorithm.cp";
import { MAX_KEY_NAME_LEN, KeyName, KeyInfo, KeyHandleTag, KeyHandle, StoredKeyEntry, FsKeyStore } from "./key.cp";
import { ED25519_SIGNATURE_LEN, ED25519_PUBLIC_KEY_LEN, ED25519_SEED_LEN, Ed25519Signature, Ed25519VerifyingKey, Ed25519SigningKey, Ed25519KeyRing } from "./ed25519.cp";
import { NistP256Signature, NistP256VerifyingKey, NistP256SigningKey, NistP256KeyRing, NistP384Signature, NistP384VerifyingKey, NistP384SigningKey, NistP384KeyRing, Secp256k1Signature, Secp256k1VerifyingKey, Secp256k1SigningKey, Secp256k1KeyRing, EcdsaKeyRing } from "./ecdsa.cp";
import { KeyRing } from "./keyring.cp";
