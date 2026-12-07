// Source: crates.io/aes-gcm-siv@0.12.1 (https://github.com/RustCrypto/AEADs, MIT OR Apache-2.0) | Upstream LOC: 370 -> CP LOC: 389 (105.1%)
//
// AES-GCM-SIV: Misuse-Resistant Authenticated Encryption Cipher (RFC 8452).
// Provides Aes128GcmSiv and Aes256GcmSiv with detached, in-place, and allocating
// AEAD encryption/decryption APIs.

export {
    POLYVAL_BLOCK_SIZE,
    Polyval,
    ctEq16,
    zeroizeSlice,
} from "./polyval.cp";

export {
    A_MAX,
    P_MAX,
    C_MAX,
    NONCE_SIZE,
    TAG_SIZE,
    AesGcmSivError,
    Nonce,
    Tag,
    Aes128GcmSiv,
    Aes256GcmSiv,
} from "./cipher.cp";
