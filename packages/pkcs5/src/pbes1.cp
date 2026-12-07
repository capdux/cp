// PBES1 parameters, OIDs, PBKDF1, and DER codecs mirroring `pkcs5/src/pbes1.rs`.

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

/// `pbeWithMD2AndDES-CBC` (`1.2.840.113549.1.5.1`).
pub const PBE_WITH_MD2_AND_DES_CBC_OID: ObjectIdentifier = ObjectIdentifier.new("1.2.840.113549.1.5.1");

/// `pbeWithMD2AndRC2-CBC` (`1.2.840.113549.1.5.4`).
pub const PBE_WITH_MD2_AND_RC2_CBC_OID: ObjectIdentifier = ObjectIdentifier.new("1.2.840.113549.1.5.4");

/// `pbeWithMD5AndDES-CBC` (`1.2.840.113549.1.5.3`).
pub const PBE_WITH_MD5_AND_DES_CBC_OID: ObjectIdentifier = ObjectIdentifier.new("1.2.840.113549.1.5.3");

/// `pbeWithMD5AndRC2-CBC` (`1.2.840.113549.1.5.6`).
pub const PBE_WITH_MD5_AND_RC2_CBC_OID: ObjectIdentifier = ObjectIdentifier.new("1.2.840.113549.1.5.6");

/// `pbeWithSHA1AndDES-CBC` (`1.2.840.113549.1.5.10`).
pub const PBE_WITH_SHA1_AND_DES_CBC_OID: ObjectIdentifier = ObjectIdentifier.new("1.2.840.113549.1.5.10");

/// `pbeWithSHA1AndRC2-CBC` (`1.2.840.113549.1.5.11`).
pub const PBE_WITH_SHA1_AND_RC2_CBC_OID: ObjectIdentifier = ObjectIdentifier.new("1.2.840.113549.1.5.11");

/// Fixed salt length for PBES1 (8 bytes / 64 bits per RFC 8018 Section 6.1).
pub const PBES1_SALT_LENGTH: usize = 8;

/// Digest algorithm used by PBKDF1 in PBES1.
pub enum DigestAlgorithm {
    Md2,
    Md5,
    Sha1,

    /// Returns the digest output size in bytes.
    pub fn outputSize(): usize {
        switch (_) {
            .Md2, .Md5 => return 16,
            .Sha1 => return 20,
        }
    }
}

/// Symmetric cipher used by PBES1.
pub enum SymmetricCipher {
    DesCbc,
    Rc2Cbc,

    /// Returns the cipher block size in bytes (always 8 bytes for DES/RC2).
    pub fn blockSize(): usize {
        return 8;
    }
}

/// PBES1 encryption scheme identifier (RFC 8018 Appendix A.3).
pub enum Pbes1EncryptionScheme {
    PbeWithMd2AndDesCbc,
    PbeWithMd2AndRc2Cbc,
    PbeWithMd5AndDesCbc,
    PbeWithMd5AndRc2Cbc,
    PbeWithSha1AndDesCbc,
    PbeWithSha1AndRc2Cbc,

    /// Returns the canonical OID for this PBES1 scheme.
    pub fn oid(): ObjectIdentifier {
        switch (_) {
            .PbeWithMd2AndDesCbc => return PBE_WITH_MD2_AND_DES_CBC_OID,
            .PbeWithMd2AndRc2Cbc => return PBE_WITH_MD2_AND_RC2_CBC_OID,
            .PbeWithMd5AndDesCbc => return PBE_WITH_MD5_AND_DES_CBC_OID,
            .PbeWithMd5AndRc2Cbc => return PBE_WITH_MD5_AND_RC2_CBC_OID,
            .PbeWithSha1AndDesCbc => return PBE_WITH_SHA1_AND_DES_CBC_OID,
            .PbeWithSha1AndRc2Cbc => return PBE_WITH_SHA1_AND_RC2_CBC_OID,
        }
    }

    /// Parses a `Pbes1EncryptionScheme` from a dotted-decimal OID string.
    pub static fn fromOid(oid_str: []const u8): Pkcs5Error!Pbes1EncryptionScheme {
        if (PBE_WITH_MD2_AND_DES_CBC_OID.eqlStr(oid_str)) return .PbeWithMd2AndDesCbc;
        if (PBE_WITH_MD2_AND_RC2_CBC_OID.eqlStr(oid_str)) return .PbeWithMd2AndRc2Cbc;
        if (PBE_WITH_MD5_AND_DES_CBC_OID.eqlStr(oid_str)) return .PbeWithMd5AndDesCbc;
        if (PBE_WITH_MD5_AND_RC2_CBC_OID.eqlStr(oid_str)) return .PbeWithMd5AndRc2Cbc;
        if (PBE_WITH_SHA1_AND_DES_CBC_OID.eqlStr(oid_str)) return .PbeWithSha1AndDesCbc;
        if (PBE_WITH_SHA1_AND_RC2_CBC_OID.eqlStr(oid_str)) return .PbeWithSha1AndRc2Cbc;
        return Pkcs5Error.UnsupportedAlgorithmOid;
    }

    /// Returns the underlying PBKDF1 digest algorithm.
    pub fn digest(): DigestAlgorithm {
        switch (_) {
            .PbeWithMd2AndDesCbc, .PbeWithMd2AndRc2Cbc => return .Md2,
            .PbeWithMd5AndDesCbc, .PbeWithMd5AndRc2Cbc => return .Md5,
            .PbeWithSha1AndDesCbc, .PbeWithSha1AndRc2Cbc => return .Sha1,
        }
    }

    /// Returns the underlying legacy symmetric cipher.
    pub fn cipher(): SymmetricCipher {
        switch (_) {
            .PbeWithMd2AndDesCbc, .PbeWithMd5AndDesCbc, .PbeWithSha1AndDesCbc => return .DesCbc,
            .PbeWithMd2AndRc2Cbc, .PbeWithMd5AndRc2Cbc, .PbeWithSha1AndRc2Cbc => return .Rc2Cbc,
        }
    }
}

/// `PBEParameter` as defined in RFC 8018 Appendix A.3:
/// ```asn1
/// PBEParameter ::= SEQUENCE {
///     salt OCTET STRING (SIZE(8)),
///     iterationCount INTEGER
/// }
/// ```
pub struct Pbes1Parameters {
    pub salt: [PBES1_SALT_LENGTH]u8,
    pub iterations: u16,

    /// Constructs `Pbes1Parameters` from an 8-byte salt and iteration count.
    pub static fn new(salt: [PBES1_SALT_LENGTH]u8, iterations: u16): Pkcs5Error!Pbes1Parameters {
        if (iterations == 0) return Pkcs5Error.ParametersMalformed;
        return Pbes1Parameters { salt: salt, iterations: iterations };
    }

    /// Encodes `PBEParameter` as an ASN.1 DER SEQUENCE.
    pub fn encodeDer(out: []u8, pos: usize): Pkcs5Error!usize {
        let body: [64]u8 = undefined;
        let bp = try encodeOctetString(&body, 0, &_.salt);
        bp = try encodeUint(&body, bp, _.iterations);
        return try encodeTlv(out, pos, TAG_SEQUENCE, body[0..bp]);
    }

    /// Decodes `PBEParameter` from a `DerReader`.
    pub static fn decodeDer(reader: *DerReader): Pkcs5Error!Pbes1Parameters {
        let seq = try reader.readSequence();
        const salt_slice = try seq.readOctetString();
        if (salt_slice.len != PBES1_SALT_LENGTH) return Pkcs5Error.AlgorithmParametersInvalid;
        const iters_u64 = try seq.readUint();
        if (iters_u64 == 0 or iters_u64 > 0xFFFF) return Pkcs5Error.ParametersMalformed;
        try seq.finish();
        let salt: [PBES1_SALT_LENGTH]u8 = undefined;
        @memcpy(&salt, salt_slice);
        return Pbes1Parameters { salt: salt, iterations: @intCast(iters_u64) };
    }
}

/// Derives `out.len` bytes using RFC 8018 Section 5.1 PBKDF1 (MD5 or SHA-1).
pub fn pbkdf1(
    digest: DigestAlgorithm,
    password: []const u8,
    salt: *const [PBES1_SALT_LENGTH]u8,
    iterations: u16,
    out: []u8,
): Pkcs5Error!void {
    if (iterations == 0 or out.len == 0 or out.len > digest.outputSize()) {
        return Pkcs5Error.ParametersMalformed;
    }
    switch (digest) {
        .Md5 => {
            let h = std.crypto.hash.Md5.init(.{});
            h.update(password);
            h.update(salt);
            let cur: [16]u8 = undefined;
            h.final(&cur);
            let step: u16 = 1;
            while (step < iterations) {
                std.crypto.hash.Md5.hash(&cur, &cur, .{});
                step += 1;
            }
            @memcpy(out, cur[0..out.len]);
        },
        .Sha1 => {
            let h = std.crypto.hash.Sha1.init(.{});
            h.update(password);
            h.update(salt);
            let cur: [20]u8 = undefined;
            h.final(&cur);
            let step: u16 = 1;
            while (step < iterations) {
                std.crypto.hash.Sha1.hash(&cur, &cur, .{});
                step += 1;
            }
            @memcpy(out, cur[0..out.len]);
        },
        .Md2 => return Pkcs5Error.AlgorithmUnsupported,
    }
}

/// Complete PBES1 `AlgorithmIdentifier` pairing a `Pbes1EncryptionScheme` with `Pbes1Parameters`.
pub struct Pbes1Algorithm {
    pub scheme: Pbes1EncryptionScheme,
    pub params: Pbes1Parameters,

    /// Constructs a `Pbes1Algorithm`.
    pub static fn new(scheme: Pbes1EncryptionScheme, params: Pbes1Parameters): Pbes1Algorithm {
        return Pbes1Algorithm { scheme: scheme, params: params };
    }

    /// Returns the canonical OID for this PBES1 algorithm.
    pub fn oid(): ObjectIdentifier {
        return _.scheme.oid();
    }

    /// Derives 16 bytes (8-byte key + 8-byte IV) using PBKDF1.
    pub fn deriveKeyAndIv(password: []const u8, out_key_iv: *[16]u8): Pkcs5Error!void {
        try pbkdf1(_.scheme.digest(), password, &_.params.salt, _.params.iterations, out_key_iv);
    }

    /// Encodes the PBES1 `AlgorithmIdentifier` as an ASN.1 DER SEQUENCE.
    pub fn encodeDer(out: []u8, pos: usize): Pkcs5Error!usize {
        let body: [128]u8 = undefined;
        let bp = try encodeOid(&body, 0, _.scheme.oid().dotted);
        bp = try _.params.encodeDer(&body, bp);
        return try encodeTlv(out, pos, TAG_SEQUENCE, body[0..bp]);
    }

    /// Decodes a PBES1 `AlgorithmIdentifier` from a `DerReader`.
    pub static fn decodeDer(reader: *DerReader): Pkcs5Error!Pbes1Algorithm {
        let seq = try reader.readSequence();
        let oid_buf: [64]u8 = undefined;
        const oid_str = try seq.readOid(&oid_buf);
        const scheme = try Pbes1EncryptionScheme.fromOid(oid_str);
        const params = try Pbes1Parameters.decodeDer(&seq);
        try seq.finish();
        return Pbes1Algorithm { scheme: scheme, params: params };
    }
}
