// PBES2 parameters, encryption schemes, and DER codecs mirroring `pkcs5/src/pbes2.rs`.

const std = @import("std");
import { Pkcs5Error } from "./error.cp";
import {
    ObjectIdentifier,
    DerReader,
    TAG_SEQUENCE,
    encodeTlv,
    encodeOid,
    encodeOctetString,
    encodeUint,
} from "./der_codec.cp";
import { Kdf, Pbkdf2Params, ScryptParams } from "./pbes2_kdf.cp";
import {
    AES_BLOCK_SIZE,
    GCM_NONCE_SIZE,
    GCM_TAG_SIZE,
    DES_BLOCK_SIZE,
    EncryptionKey,
    aes128CbcEncryptInPlace,
    aes128CbcDecryptInPlace,
    aes256CbcEncryptInPlace,
    aes256CbcDecryptInPlace,
    aes128GcmEncryptInPlace,
    aes128GcmDecryptInPlace,
    aes256GcmEncryptInPlace,
    aes256GcmDecryptInPlace,
} from "./pbes2_encryption.cp";

/// `id-PBES2` (`1.2.840.113549.1.5.13`, RFC 8018).
pub const PBES2_OID: ObjectIdentifier = ObjectIdentifier.new("1.2.840.113549.1.5.13");

/// `aes128-CBC-PAD` (`2.16.840.1.101.3.4.1.2`).
pub const AES_128_CBC_OID: ObjectIdentifier = ObjectIdentifier.new("2.16.840.1.101.3.4.1.2");

/// `aes192-CBC-PAD` (`2.16.840.1.101.3.4.1.22`).
pub const AES_192_CBC_OID: ObjectIdentifier = ObjectIdentifier.new("2.16.840.1.101.3.4.1.22");

/// `aes256-CBC-PAD` (`2.16.840.1.101.3.4.1.42`).
pub const AES_256_CBC_OID: ObjectIdentifier = ObjectIdentifier.new("2.16.840.1.101.3.4.1.42");

/// `aes128-GCM` (`2.16.840.1.101.3.4.1.6`).
pub const AES_128_GCM_OID: ObjectIdentifier = ObjectIdentifier.new("2.16.840.1.101.3.4.1.6");

/// `aes256-GCM` (`2.16.840.1.101.3.4.1.46`).
pub const AES_256_GCM_OID: ObjectIdentifier = ObjectIdentifier.new("2.16.840.1.101.3.4.1.46");

/// `desCBC` (`1.3.14.3.2.7`).
pub const DES_CBC_OID: ObjectIdentifier = ObjectIdentifier.new("1.3.14.3.2.7");

/// `des-EDE3-CBC` (`1.2.840.113549.3.7`).
pub const DES_EDE3_CBC_OID: ObjectIdentifier = ObjectIdentifier.new("1.2.840.113549.3.7");

/// Discriminator for PBES2 symmetric encryption algorithms.
pub enum Pbes2EncryptionKind {
    Aes128Cbc,
    Aes192Cbc,
    Aes256Cbc,
    Aes128Gcm,
    Aes256Gcm,
    DesCbc,
    DesEde3Cbc,
}

/// PBES2 symmetric encryption scheme with its IV/nonce parameters.
pub struct Pbes2EncryptionScheme {
    pub kind: Pbes2EncryptionKind,
    /// IV (16 bytes for AES-CBC, 8 bytes for DES/3DES-CBC) or nonce (12 bytes for AES-GCM).
    pub iv: [16]u8,
    pub iv_len: usize,

    /// Constructs an `AES-128-CBC` scheme with a 16-byte IV.
    pub static fn aes128Cbc(iv: [AES_BLOCK_SIZE]u8): Pbes2EncryptionScheme {
        return Pbes2EncryptionScheme { kind: .Aes128Cbc, iv: iv, iv_len: AES_BLOCK_SIZE };
    }

    /// Constructs an `AES-192-CBC` scheme with a 16-byte IV.
    pub static fn aes192Cbc(iv: [AES_BLOCK_SIZE]u8): Pbes2EncryptionScheme {
        return Pbes2EncryptionScheme { kind: .Aes192Cbc, iv: iv, iv_len: AES_BLOCK_SIZE };
    }

    /// Constructs an `AES-256-CBC` scheme with a 16-byte IV.
    pub static fn aes256Cbc(iv: [AES_BLOCK_SIZE]u8): Pbes2EncryptionScheme {
        return Pbes2EncryptionScheme { kind: .Aes256Cbc, iv: iv, iv_len: AES_BLOCK_SIZE };
    }

    /// Constructs an `AES-128-GCM` scheme with a 12-byte nonce.
    pub static fn aes128Gcm(nonce: [GCM_NONCE_SIZE]u8): Pbes2EncryptionScheme {
        let buf: [16]u8 = std.mem.zeroes([16]u8);
        @memcpy(buf[0..GCM_NONCE_SIZE], &nonce);
        return Pbes2EncryptionScheme { kind: .Aes128Gcm, iv: buf, iv_len: GCM_NONCE_SIZE };
    }

    /// Constructs an `AES-256-GCM` scheme with a 12-byte nonce.
    pub static fn aes256Gcm(nonce: [GCM_NONCE_SIZE]u8): Pbes2EncryptionScheme {
        let buf: [16]u8 = std.mem.zeroes([16]u8);
        @memcpy(buf[0..GCM_NONCE_SIZE], &nonce);
        return Pbes2EncryptionScheme { kind: .Aes256Gcm, iv: buf, iv_len: GCM_NONCE_SIZE };
    }

    /// Constructs a legacy `DES-CBC` scheme with an 8-byte IV.
    pub static fn desCbc(iv: [DES_BLOCK_SIZE]u8): Pbes2EncryptionScheme {
        let buf: [16]u8 = std.mem.zeroes([16]u8);
        @memcpy(buf[0..DES_BLOCK_SIZE], &iv);
        return Pbes2EncryptionScheme { kind: .DesCbc, iv: buf, iv_len: DES_BLOCK_SIZE };
    }

    /// Constructs a legacy `DES-EDE3-CBC` (3DES) scheme with an 8-byte IV.
    pub static fn desEde3Cbc(iv: [DES_BLOCK_SIZE]u8): Pbes2EncryptionScheme {
        let buf: [16]u8 = std.mem.zeroes([16]u8);
        @memcpy(buf[0..DES_BLOCK_SIZE], &iv);
        return Pbes2EncryptionScheme { kind: .DesEde3Cbc, iv: buf, iv_len: DES_BLOCK_SIZE };
    }

    /// Returns the canonical OID for this encryption scheme.
    pub fn oid(): ObjectIdentifier {
        switch (_.kind) {
            .Aes128Cbc => return AES_128_CBC_OID,
            .Aes192Cbc => return AES_192_CBC_OID,
            .Aes256Cbc => return AES_256_CBC_OID,
            .Aes128Gcm => return AES_128_GCM_OID,
            .Aes256Gcm => return AES_256_GCM_OID,
            .DesCbc => return DES_CBC_OID,
            .DesEde3Cbc => return DES_EDE3_CBC_OID,
        }
    }

    /// Returns the symmetric key size in bytes required by this scheme.
    pub fn keySize(): usize {
        switch (_.kind) {
            .Aes128Cbc, .Aes128Gcm => return 16,
            .Aes192Cbc, .DesEde3Cbc => return 24,
            .Aes256Cbc, .Aes256Gcm => return 32,
            .DesCbc => return 8,
        }
    }

    /// Returns the maximum overhead (padding or GCM tag) added during encryption.
    pub fn maxOverhead(): usize {
        switch (_.kind) {
            .Aes128Cbc, .Aes192Cbc, .Aes256Cbc => return AES_BLOCK_SIZE,
            .Aes128Gcm, .Aes256Gcm => return GCM_TAG_SIZE,
            .DesCbc, .DesEde3Cbc => return DES_BLOCK_SIZE,
        }
    }

    /// Returns the active IV/nonce bytes.
    pub fn ivBytes(*_): []const u8 {
        return _.iv[0.._.iv_len];
    }

    /// Encodes the encryption scheme as an ASN.1 DER `AlgorithmIdentifier`.
    pub fn encodeDer(*_, out: []u8, pos: usize): Pkcs5Error!usize {
        let body: [128]u8 = undefined;
        let bp = try encodeOid(&body, 0, _.oid().dotted);
        switch (_.kind) {
            .Aes128Gcm, .Aes256Gcm => {
                // RFC 5084 GCMParameters ::= SEQUENCE { aes-nonce OCTET STRING, aes-ICVlen INTEGER DEFAULT 12 }
                let gcm_body: [64]u8 = undefined;
                let gp = try encodeOctetString(&gcm_body, 0, _.iv[0..GCM_NONCE_SIZE]);
                gp = try encodeUint(&gcm_body, gp, GCM_TAG_SIZE);
                bp = try encodeTlv(&body, bp, TAG_SEQUENCE, gcm_body[0..gp]);
            },
            else => {
                bp = try encodeOctetString(&body, bp, _.iv[0.._.iv_len]);
            },
        }
        return try encodeTlv(out, pos, TAG_SEQUENCE, body[0..bp]);
    }

    /// Decodes a PBES2 encryption scheme `AlgorithmIdentifier` from a `DerReader`.
    pub static fn decodeDer(reader: *DerReader): Pkcs5Error!Pbes2EncryptionScheme {
        let seq = try reader.readSequence();
        let oid_buf: [64]u8 = undefined;
        const oid_str = try seq.readOid(&oid_buf);

        if (AES_128_CBC_OID.eqlStr(oid_str)) {
            const iv = try seq.readOctetString();
            if (iv.len != AES_BLOCK_SIZE) return Pkcs5Error.AlgorithmParametersInvalid;
            try seq.finish();
            let arr: [AES_BLOCK_SIZE]u8 = undefined;
            @memcpy(&arr, iv);
            return Pbes2EncryptionScheme.aes128Cbc(arr);
        } else if (AES_192_CBC_OID.eqlStr(oid_str)) {
            const iv = try seq.readOctetString();
            if (iv.len != AES_BLOCK_SIZE) return Pkcs5Error.AlgorithmParametersInvalid;
            try seq.finish();
            let arr: [AES_BLOCK_SIZE]u8 = undefined;
            @memcpy(&arr, iv);
            return Pbes2EncryptionScheme.aes192Cbc(arr);
        } else if (AES_256_CBC_OID.eqlStr(oid_str)) {
            const iv = try seq.readOctetString();
            if (iv.len != AES_BLOCK_SIZE) return Pkcs5Error.AlgorithmParametersInvalid;
            try seq.finish();
            let arr: [AES_BLOCK_SIZE]u8 = undefined;
            @memcpy(&arr, iv);
            return Pbes2EncryptionScheme.aes256Cbc(arr);
        } else if (AES_128_GCM_OID.eqlStr(oid_str) or AES_256_GCM_OID.eqlStr(oid_str)) {
            let gcm_seq = try seq.readSequence();
            const nonce = try gcm_seq.readOctetString();
            if (nonce.len != GCM_NONCE_SIZE) return Pkcs5Error.AlgorithmParametersInvalid;
            if (!gcm_seq.isEmpty()) {
                const icv_len = try gcm_seq.readUint();
                if (icv_len != GCM_TAG_SIZE) return Pkcs5Error.AlgorithmParametersInvalid;
            }
            try gcm_seq.finish();
            try seq.finish();
            let arr: [GCM_NONCE_SIZE]u8 = undefined;
            @memcpy(&arr, nonce);
            if (AES_128_GCM_OID.eqlStr(oid_str)) {
                return Pbes2EncryptionScheme.aes128Gcm(arr);
            }
            return Pbes2EncryptionScheme.aes256Gcm(arr);
        } else if (DES_CBC_OID.eqlStr(oid_str)) {
            const iv = try seq.readOctetString();
            if (iv.len != DES_BLOCK_SIZE) return Pkcs5Error.AlgorithmParametersInvalid;
            try seq.finish();
            let arr: [DES_BLOCK_SIZE]u8 = undefined;
            @memcpy(&arr, iv);
            return Pbes2EncryptionScheme.desCbc(arr);
        } else if (DES_EDE3_CBC_OID.eqlStr(oid_str)) {
            const iv = try seq.readOctetString();
            if (iv.len != DES_BLOCK_SIZE) return Pkcs5Error.AlgorithmParametersInvalid;
            try seq.finish();
            let arr: [DES_BLOCK_SIZE]u8 = undefined;
            @memcpy(&arr, iv);
            return Pbes2EncryptionScheme.desEde3Cbc(arr);
        }
        return Pkcs5Error.UnsupportedAlgorithmOid;
    }
}

/// PBES2-params as defined in RFC 8018 Appendix A.4:
/// ```asn1
/// PBES2-params ::= SEQUENCE {
///     keyDerivationFunc AlgorithmIdentifier {{PBES2-KDFs}},
///     encryptionScheme AlgorithmIdentifier {{PBES2-Encs}}
/// }
/// ```
pub struct Pbes2Parameters {
    pub kdf: Kdf,
    pub encryption: Pbes2EncryptionScheme,

    /// Initialize PBES2 with PBKDF2-HMAC-SHA256 + AES-128-CBC.
    pub static fn pbkdf2Sha256Aes128Cbc(rounds: u32, salt: []const u8, iv: [AES_BLOCK_SIZE]u8): Pkcs5Error!Pbes2Parameters {
        return Pbes2Parameters {
            kdf: Kdf.fromPbkdf2(try Pbkdf2Params.hmacWithSha256(rounds, salt)),
            encryption: Pbes2EncryptionScheme.aes128Cbc(iv),
        };
    }

    /// Initialize PBES2 with PBKDF2-HMAC-SHA256 + AES-256-CBC.
    pub static fn pbkdf2Sha256Aes256Cbc(rounds: u32, salt: []const u8, iv: [AES_BLOCK_SIZE]u8): Pkcs5Error!Pbes2Parameters {
        return Pbes2Parameters {
            kdf: Kdf.fromPbkdf2(try Pbkdf2Params.hmacWithSha256(rounds, salt)),
            encryption: Pbes2EncryptionScheme.aes256Cbc(iv),
        };
    }

    /// Initialize PBES2 with PBKDF2-HMAC-SHA256 + AES-128-GCM.
    pub static fn pbkdf2Sha256Aes128Gcm(rounds: u32, salt: []const u8, nonce: [GCM_NONCE_SIZE]u8): Pkcs5Error!Pbes2Parameters {
        return Pbes2Parameters {
            kdf: Kdf.fromPbkdf2(try Pbkdf2Params.hmacWithSha256(rounds, salt)),
            encryption: Pbes2EncryptionScheme.aes128Gcm(nonce),
        };
    }

    /// Initialize PBES2 with PBKDF2-HMAC-SHA256 + AES-256-GCM.
    pub static fn pbkdf2Sha256Aes256Gcm(rounds: u32, salt: []const u8, nonce: [GCM_NONCE_SIZE]u8): Pkcs5Error!Pbes2Parameters {
        return Pbes2Parameters {
            kdf: Kdf.fromPbkdf2(try Pbkdf2Params.hmacWithSha256(rounds, salt)),
            encryption: Pbes2EncryptionScheme.aes256Gcm(nonce),
        };
    }

    /// Initialize PBES2 with scrypt + AES-128-CBC.
    pub static fn scryptAes128Cbc(log_n: u8, r: u32, p: u32, salt: []const u8, iv: [AES_BLOCK_SIZE]u8): Pkcs5Error!Pbes2Parameters {
        return Pbes2Parameters {
            kdf: Kdf.fromScrypt(try ScryptParams.fromLogN(log_n, r, p, salt)),
            encryption: Pbes2EncryptionScheme.aes128Cbc(iv),
        };
    }

    /// Initialize PBES2 with scrypt + AES-256-CBC.
    pub static fn scryptAes256Cbc(log_n: u8, r: u32, p: u32, salt: []const u8, iv: [AES_BLOCK_SIZE]u8): Pkcs5Error!Pbes2Parameters {
        return Pbes2Parameters {
            kdf: Kdf.fromScrypt(try ScryptParams.fromLogN(log_n, r, p, salt)),
            encryption: Pbes2EncryptionScheme.aes256Cbc(iv),
        };
    }

    /// Initialize PBES2 with scrypt + AES-128-GCM.
    pub static fn scryptAes128Gcm(log_n: u8, r: u32, p: u32, salt: []const u8, nonce: [GCM_NONCE_SIZE]u8): Pkcs5Error!Pbes2Parameters {
        return Pbes2Parameters {
            kdf: Kdf.fromScrypt(try ScryptParams.fromLogN(log_n, r, p, salt)),
            encryption: Pbes2EncryptionScheme.aes128Gcm(nonce),
        };
    }

    /// Initialize PBES2 with scrypt + AES-256-GCM.
    pub static fn scryptAes256Gcm(log_n: u8, r: u32, p: u32, salt: []const u8, nonce: [GCM_NONCE_SIZE]u8): Pkcs5Error!Pbes2Parameters {
        return Pbes2Parameters {
            kdf: Kdf.fromScrypt(try ScryptParams.fromLogN(log_n, r, p, salt)),
            encryption: Pbes2EncryptionScheme.aes256Gcm(nonce),
        };
    }

    /// Encrypts `buf[0..pos]` in-place using the configured KDF + symmetric cipher.
    pub fn encryptInPlace(*_, password: []const u8, buf: []u8, pos: usize): Pkcs5Error![]const u8 {
        let key = try EncryptionKey.deriveFromPassword(password, &_.kdf, _.encryption.keySize());
        defer key.deinit();
        switch (_.encryption.kind) {
            .Aes128Cbc => return try aes128CbcEncryptInPlace(key.asSlice(), &_.encryption.iv, buf, pos),
            .Aes256Cbc => return try aes256CbcEncryptInPlace(key.asSlice(), &_.encryption.iv, buf, pos),
            .Aes128Gcm => {
                let n: [GCM_NONCE_SIZE]u8 = undefined;
                @memcpy(&n, _.encryption.iv[0..GCM_NONCE_SIZE]);
                return try aes128GcmEncryptInPlace(key.asSlice(), &n, buf, pos);
            },
            .Aes256Gcm => {
                let n: [GCM_NONCE_SIZE]u8 = undefined;
                @memcpy(&n, _.encryption.iv[0..GCM_NONCE_SIZE]);
                return try aes256GcmEncryptInPlace(key.asSlice(), &n, buf, pos);
            },
            else => return Pkcs5Error.AlgorithmUnsupported,
        }
    }

    /// Decrypts `buf` in-place using the configured KDF + symmetric cipher.
    pub fn decryptInPlace(*_, password: []const u8, buf: []u8): Pkcs5Error![]const u8 {
        let key = try EncryptionKey.deriveFromPassword(password, &_.kdf, _.encryption.keySize());
        defer key.deinit();
        switch (_.encryption.kind) {
            .Aes128Cbc => return try aes128CbcDecryptInPlace(key.asSlice(), &_.encryption.iv, buf),
            .Aes256Cbc => return try aes256CbcDecryptInPlace(key.asSlice(), &_.encryption.iv, buf),
            .Aes128Gcm => {
                let n: [GCM_NONCE_SIZE]u8 = undefined;
                @memcpy(&n, _.encryption.iv[0..GCM_NONCE_SIZE]);
                return try aes128GcmDecryptInPlace(key.asSlice(), &n, buf);
            },
            .Aes256Gcm => {
                let n: [GCM_NONCE_SIZE]u8 = undefined;
                @memcpy(&n, _.encryption.iv[0..GCM_NONCE_SIZE]);
                return try aes256GcmDecryptInPlace(key.asSlice(), &n, buf);
            },
            else => return Pkcs5Error.AlgorithmUnsupported,
        }
    }

    /// Allocates and returns ciphertext for `plaintext`. Caller owns the returned slice.
    pub fn encrypt(*_, allocator: std.mem.Allocator, password: []const u8, plaintext: []const u8): Pkcs5Error![]u8 {
        const cap = plaintext.len + _.encryption.maxOverhead();
        const buf = unsafe { allocator.alloc(u8, cap) } catch return Pkcs5Error.OutOfMemory;
        @memcpy(buf[0..plaintext.len], plaintext);
        const ct = _.encryptInPlace(password, buf, plaintext.len) catch |e| {
            unsafe { allocator.free(buf); }
            return e;
        };
        if (ct.len == buf.len) return buf;
        const out = unsafe { allocator.alloc(u8, ct.len) } catch {
            unsafe { allocator.free(buf); }
            return Pkcs5Error.OutOfMemory;
        };
        @memcpy(out, ct);
        unsafe { allocator.free(buf); }
        return out;
    }

    /// Allocates and returns decrypted plaintext for `ciphertext`. Caller owns the returned slice.
    pub fn decrypt(*_, allocator: std.mem.Allocator, password: []const u8, ciphertext: []const u8): Pkcs5Error![]u8 {
        const buf = unsafe { allocator.alloc(u8, ciphertext.len) } catch return Pkcs5Error.OutOfMemory;
        @memcpy(buf, ciphertext);
        const pt = _.decryptInPlace(password, buf) catch |e| {
            unsafe { allocator.free(buf); }
            return e;
        };
        const out = unsafe { allocator.alloc(u8, pt.len) } catch {
            unsafe { allocator.free(buf); }
            return Pkcs5Error.OutOfMemory;
        };
        @memcpy(out, pt);
        unsafe { allocator.free(buf); }
        return out;
    }

    /// Encodes `PBES2-params` as an ASN.1 DER SEQUENCE.
    pub fn encodeDer(*_, out: []u8, pos: usize): Pkcs5Error!usize {
        let body: [512]u8 = undefined;
        let bp = try _.kdf.encodeDer(&body, 0);
        bp = try _.encryption.encodeDer(&body, bp);
        return try encodeTlv(out, pos, TAG_SEQUENCE, body[0..bp]);
    }

    /// Decodes `PBES2-params` from a `DerReader`.
    pub static fn decodeDer(reader: *DerReader): Pkcs5Error!Pbes2Parameters {
        let seq = try reader.readSequence();
        const kdf = try Kdf.decodeDer(&seq);
        const enc = try Pbes2EncryptionScheme.decodeDer(&seq);
        try seq.finish();
        return Pbes2Parameters { kdf: kdf, encryption: enc };
    }
}
