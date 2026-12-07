// Source: crates.io/pkcs5@0.8.1 (https://github.com/RustCrypto/formats, Apache-2.0 OR MIT) | Upstream LOC: 2077 -> CP LOC: 2049 (98.7%)
/*!
 * Pure-CP implementation of Password-Based Cryptography Specification (PKCS#5 v2.1 / RFC 8018).
 *
 * Supports:
 * - **PBES2** (RFC 8018 Section 6.2):
 *   - KDFs: `PBKDF2` (HMAC-SHA1/224/256/384/512) and `scrypt` (via `packages/scrypt`)
 *   - Ciphers: `AES-128-CBC`, `AES-256-CBC` (PKCS#7 padded), `AES-128-GCM`, `AES-256-GCM` (via `cap:crypto`)
 * - **PBES1** (RFC 8018 Section 6.1):
 *   - OID/DER parameter codecs and `PBKDF1` (MD5/SHA-1) key derivation
 * - **ASN.1 DER**: Zero-allocation `AlgorithmIdentifier` encoder/decoder for `EncryptionScheme`.
 */

const std = @import("std");
import { Pkcs5Error, pkcs5ErrorMessage, checkLen } from "./error.cp";
import {
    ObjectIdentifier,
    DerTlv,
    DerReader,
    TAG_INTEGER,
    TAG_OCTET_STRING,
    TAG_NULL,
    TAG_OID,
    TAG_SEQUENCE,
    encodeTlv,
    encodeOid,
    encodeOctetString,
    encodeUint,
    encodeNull,
    decodeOidValue,
} from "./der_codec.cp";
import {
    PBKDF2_OID,
    HMAC_WITH_SHA1_OID,
    HMAC_WITH_SHA224_OID,
    HMAC_WITH_SHA256_OID,
    HMAC_WITH_SHA384_OID,
    HMAC_WITH_SHA512_OID,
    SCRYPT_OID,
    Salt,
    Pbkdf2Prf,
    Pbkdf2Params,
    ScryptParams,
    KdfKind,
    Kdf,
} from "./pbes2_kdf.cp";
import {
    MAX_KEY_LEN,
    AES_BLOCK_SIZE,
    GCM_NONCE_SIZE,
    GCM_TAG_SIZE,
    DES_BLOCK_SIZE,
    EncryptionKey,
    pkcs7PadInPlace,
    pkcs7UnpadLen,
    aes128CbcEncryptInPlace,
    aes128CbcDecryptInPlace,
    aes256CbcEncryptInPlace,
    aes256CbcDecryptInPlace,
    aes128GcmEncryptInPlace,
    aes128GcmDecryptInPlace,
    aes256GcmEncryptInPlace,
    aes256GcmDecryptInPlace,
} from "./pbes2_encryption.cp";
import {
    PBES2_OID,
    AES_128_CBC_OID,
    AES_192_CBC_OID,
    AES_256_CBC_OID,
    AES_128_GCM_OID,
    AES_256_GCM_OID,
    DES_CBC_OID,
    DES_EDE3_CBC_OID,
    Pbes2EncryptionKind,
    Pbes2EncryptionScheme,
    Pbes2Parameters,
} from "./pbes2.cp";
import {
    PBE_WITH_MD2_AND_DES_CBC_OID,
    PBE_WITH_MD2_AND_RC2_CBC_OID,
    PBE_WITH_MD5_AND_DES_CBC_OID,
    PBE_WITH_MD5_AND_RC2_CBC_OID,
    PBE_WITH_SHA1_AND_DES_CBC_OID,
    PBE_WITH_SHA1_AND_RC2_CBC_OID,
    PBES1_SALT_LENGTH,
    DigestAlgorithm,
    SymmetricCipher,
    Pbes1EncryptionScheme,
    Pbes1Parameters,
    Pbes1Algorithm,
    pbkdf1,
} from "./pbes1.cp";

export {
    Pkcs5Error,
    pkcs5ErrorMessage,
    checkLen,
    ObjectIdentifier,
    DerTlv,
    DerReader,
    TAG_INTEGER,
    TAG_OCTET_STRING,
    TAG_NULL,
    TAG_OID,
    TAG_SEQUENCE,
    encodeTlv,
    encodeOid,
    encodeOctetString,
    encodeUint,
    encodeNull,
    decodeOidValue,
    PBKDF2_OID,
    HMAC_WITH_SHA1_OID,
    HMAC_WITH_SHA224_OID,
    HMAC_WITH_SHA256_OID,
    HMAC_WITH_SHA384_OID,
    HMAC_WITH_SHA512_OID,
    SCRYPT_OID,
    Salt,
    Pbkdf2Prf,
    Pbkdf2Params,
    ScryptParams,
    KdfKind,
    Kdf,
    MAX_KEY_LEN,
    AES_BLOCK_SIZE,
    GCM_NONCE_SIZE,
    GCM_TAG_SIZE,
    DES_BLOCK_SIZE,
    EncryptionKey,
    pkcs7PadInPlace,
    pkcs7UnpadLen,
    aes128CbcEncryptInPlace,
    aes128CbcDecryptInPlace,
    aes256CbcEncryptInPlace,
    aes256CbcDecryptInPlace,
    aes128GcmEncryptInPlace,
    aes128GcmDecryptInPlace,
    aes256GcmEncryptInPlace,
    aes256GcmDecryptInPlace,
    PBES2_OID,
    AES_128_CBC_OID,
    AES_192_CBC_OID,
    AES_256_CBC_OID,
    AES_128_GCM_OID,
    AES_256_GCM_OID,
    DES_CBC_OID,
    DES_EDE3_CBC_OID,
    Pbes2EncryptionKind,
    Pbes2EncryptionScheme,
    Pbes2Parameters,
    PBE_WITH_MD2_AND_DES_CBC_OID,
    PBE_WITH_MD2_AND_RC2_CBC_OID,
    PBE_WITH_MD5_AND_DES_CBC_OID,
    PBE_WITH_MD5_AND_RC2_CBC_OID,
    PBE_WITH_SHA1_AND_DES_CBC_OID,
    PBE_WITH_SHA1_AND_RC2_CBC_OID,
    PBES1_SALT_LENGTH,
    DigestAlgorithm,
    SymmetricCipher,
    Pbes1EncryptionScheme,
    Pbes1Parameters,
    Pbes1Algorithm,
    pbkdf1,
};

/// Top-level discriminator for PKCS#5 `EncryptionScheme` (PBES2 vs PBES1).
pub enum EncryptionSchemeKind {
    Pbes2,
    Pbes1,
}

/// Top-level PKCS#5 `EncryptionScheme` mirroring `pkcs5::EncryptionScheme`.
pub struct EncryptionScheme {
    pub kind: EncryptionSchemeKind,
    pub pbes2: Pbes2Parameters,
    pub pbes1: Pbes1Algorithm,

    /// Wraps `Pbes2Parameters` in a top-level `EncryptionScheme`.
    pub static fn fromPbes2(params: Pbes2Parameters): EncryptionScheme {
        return EncryptionScheme {
            kind: .Pbes2,
            pbes2: params,
            pbes1: Pbes1Algorithm {
                scheme: .PbeWithSha1AndDesCbc,
                params: Pbes1Parameters { salt: std.mem.zeroes([PBES1_SALT_LENGTH]u8), iterations: 1 },
            },
        };
    }

    /// Wraps `Pbes1Algorithm` in a top-level `EncryptionScheme`.
    pub static fn fromPbes1(alg: Pbes1Algorithm): EncryptionScheme {
        return EncryptionScheme {
            kind: .Pbes1,
            pbes2: Pbes2Parameters {
                kdf: Kdf.fromPbkdf2(Pbkdf2Params {
                    salt: Salt { bytes: std.mem.zeroes([64]u8), len: 0 },
                    iteration_count: 1,
                    key_length: null,
                    prf: .HmacWithSha256,
                }),
                encryption: Pbes2EncryptionScheme.aes256Cbc(std.mem.zeroes([AES_BLOCK_SIZE]u8)),
            },
            pbes1: alg,
        };
    }

    /// Returns the OID of this scheme (`PBES2_OID` or the PBES1 scheme OID).
    pub fn oid(): ObjectIdentifier {
        switch (_.kind) {
            .Pbes2 => return PBES2_OID,
            .Pbes1 => return _.pbes1.oid(),
        }
    }

    /// Returns true if this scheme is PBES2.
    pub fn isPbes2(): bool {
        return _.kind == .Pbes2;
    }

    /// Returns true if this scheme is PBES1.
    pub fn isPbes1(): bool {
        return _.kind == .Pbes1;
    }

    /// Encrypts `buf[0..pos]` in-place using `password`.
    pub fn encryptInPlace(*_, password: []const u8, buf: []u8, pos: usize): Pkcs5Error![]const u8 {
        switch (_.kind) {
            .Pbes2 => return try _.pbes2.encryptInPlace(password, buf, pos),
            .Pbes1 => return Pkcs5Error.AlgorithmUnsupported,
        }
    }

    /// Decrypts `buf` in-place using `password`.
    pub fn decryptInPlace(*_, password: []const u8, buf: []u8): Pkcs5Error![]const u8 {
        switch (_.kind) {
            .Pbes2 => return try _.pbes2.decryptInPlace(password, buf),
            .Pbes1 => return Pkcs5Error.AlgorithmUnsupported,
        }
    }

    /// Allocates and encrypts `plaintext` using `password`.
    pub fn encrypt(*_, allocator: std.mem.Allocator, password: []const u8, plaintext: []const u8): Pkcs5Error![]u8 {
        switch (_.kind) {
            .Pbes2 => return try _.pbes2.encrypt(allocator, password, plaintext),
            .Pbes1 => return Pkcs5Error.AlgorithmUnsupported,
        }
    }

    /// Allocates and decrypts `ciphertext` using `password`.
    pub fn decrypt(*_, allocator: std.mem.Allocator, password: []const u8, ciphertext: []const u8): Pkcs5Error![]u8 {
        switch (_.kind) {
            .Pbes2 => return try _.pbes2.decrypt(allocator, password, ciphertext),
            .Pbes1 => return Pkcs5Error.AlgorithmUnsupported,
        }
    }

    /// Encodes the full PKCS#5 `AlgorithmIdentifier` into DER bytes inside `out[pos..]`.
    pub fn encodeDer(*_, out: []u8, pos: usize): Pkcs5Error!usize {
        switch (_.kind) {
            .Pbes2 => {
                let body: [640]u8 = undefined;
                let bp = try encodeOid(&body, 0, PBES2_OID.dotted);
                bp = try _.pbes2.encodeDer(&body, bp);
                return try encodeTlv(out, pos, TAG_SEQUENCE, body[0..bp]);
            },
            .Pbes1 => return try _.pbes1.encodeDer(out, pos),
        }
    }

    /// Decodes a PKCS#5 `AlgorithmIdentifier` from DER bytes.
    pub static fn decodeDer(der_bytes: []const u8): Pkcs5Error!EncryptionScheme {
        let root = DerReader.new(der_bytes);
        let seq = try root.readSequence();
        try root.finish();
        let oid_buf: [64]u8 = undefined;
        const oid_str = try seq.readOid(&oid_buf);
        if (PBES2_OID.eqlStr(oid_str)) {
            const p2 = try Pbes2Parameters.decodeDer(&seq);
            try seq.finish();
            return EncryptionScheme.fromPbes2(p2);
        }
        const s1 = try Pbes1EncryptionScheme.fromOid(oid_str);
        const p1 = try Pbes1Parameters.decodeDer(&seq);
        try seq.finish();
        return EncryptionScheme.fromPbes1(Pbes1Algorithm.new(s1, p1));
    }
}
