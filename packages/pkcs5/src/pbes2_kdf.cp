// PBES2 Key Derivation Functions (PBKDF2 & scrypt) mirroring `pkcs5/src/pbes2/kdf.rs` & `salt.rs`.

const std = @import("std");
import { scrypt as scryptDerive, Params as ScryptCoreParams, ScryptError } from "scrypt";
import { Pkcs5Error } from "./error.cp";
import {
    ObjectIdentifier,
    DerReader,
    TAG_SEQUENCE,
    TAG_INTEGER,
    encodeTlv,
    encodeOid,
    encodeOctetString,
    encodeUint,
    encodeNull,
} from "./der_codec.cp";

/// PBKDF2 OID (`1.2.840.113549.1.5.12`, RFC 8018).
pub const PBKDF2_OID: ObjectIdentifier = ObjectIdentifier.new("1.2.840.113549.1.5.12");

/// `id-hmacWithSHA1` (`1.2.840.113549.2.7`).
pub const HMAC_WITH_SHA1_OID: ObjectIdentifier = ObjectIdentifier.new("1.2.840.113549.2.7");

/// `id-hmacWithSHA224` (`1.2.840.113549.2.8`).
pub const HMAC_WITH_SHA224_OID: ObjectIdentifier = ObjectIdentifier.new("1.2.840.113549.2.8");

/// `id-hmacWithSHA256` (`1.2.840.113549.2.9`).
pub const HMAC_WITH_SHA256_OID: ObjectIdentifier = ObjectIdentifier.new("1.2.840.113549.2.9");

/// `id-hmacWithSHA384` (`1.2.840.113549.2.10`).
pub const HMAC_WITH_SHA384_OID: ObjectIdentifier = ObjectIdentifier.new("1.2.840.113549.2.10");

/// `id-hmacWithSHA512` (`1.2.840.113549.2.11`).
pub const HMAC_WITH_SHA512_OID: ObjectIdentifier = ObjectIdentifier.new("1.2.840.113549.2.11");

/// scrypt OID (`1.3.6.1.4.1.11591.4.11`, RFC 7914).
pub const SCRYPT_OID: ObjectIdentifier = ObjectIdentifier.new("1.3.6.1.4.1.11591.4.11");

/// Stack-allocated salt buffer (up to 64 bytes), mirroring `pkcs5::pbes2::Salt`.
pub struct Salt {
    pub bytes: [64]u8,
    pub len: usize,

    /// Maximum supported salt length in bytes.
    pub const MAX_LENGTH: usize = 64;

    /// Constructs a `Salt` from a byte slice (fails with `SaltTooLong` if > 64 bytes).
    pub static fn new(slice: []const u8): Pkcs5Error!Salt {
        if (slice.len > Salt.MAX_LENGTH) {
            return Pkcs5Error.SaltTooLong;
        }
        let s = Salt {
            bytes: std.mem.zeroes([64]u8),
            len: slice.len,
        };
        @memcpy(s.bytes[0..slice.len], slice);
        return s;
    }

    /// Returns the active salt bytes as a slice.
    pub fn asBytes(*_): []const u8 {
        return _.bytes[0.._.len];
    }

    /// Returns the salt length in bytes.
    pub fn length(): usize {
        return _.len;
    }

    /// Returns true if the salt is empty.
    pub fn isEmpty(): bool {
        return _.len == 0;
    }

    /// Constant-time equality comparison between two salts.
    pub fn eql(other: Salt): bool {
        if (_.len != other.len) return false;
        let diff: u8 = 0;
        for (i of 0.._.len) {
            diff |= _.bytes[i] ^ other.bytes[i];
        }
        return diff == 0;
    }
}

/// PBKDF2 pseudorandom function (PRF) algorithm identifier.
pub enum Pbkdf2Prf {
    /// HMAC with SHA-1 (`1.2.840.113549.2.7`, RFC 8018 default).
    HmacWithSha1,
    /// HMAC with SHA-224 (`1.2.840.113549.2.8`).
    HmacWithSha224,
    /// HMAC with SHA-256 (`1.2.840.113549.2.9`).
    HmacWithSha256,
    /// HMAC with SHA-384 (`1.2.840.113549.2.10`).
    HmacWithSha384,
    /// HMAC with SHA-512 (`1.2.840.113549.2.11`).
    HmacWithSha512,

    /// Returns the canonical OID for this PRF.
    pub fn oid(): ObjectIdentifier {
        switch (_) {
            .HmacWithSha1 => return HMAC_WITH_SHA1_OID,
            .HmacWithSha224 => return HMAC_WITH_SHA224_OID,
            .HmacWithSha256 => return HMAC_WITH_SHA256_OID,
            .HmacWithSha384 => return HMAC_WITH_SHA384_OID,
            .HmacWithSha512 => return HMAC_WITH_SHA512_OID,
        }
    }

    /// Parses a `Pbkdf2Prf` from its dotted-decimal OID string.
    pub static fn fromOid(oid_str: []const u8): Pkcs5Error!Pbkdf2Prf {
        if (HMAC_WITH_SHA1_OID.eqlStr(oid_str)) return .HmacWithSha1;
        if (HMAC_WITH_SHA224_OID.eqlStr(oid_str)) return .HmacWithSha224;
        if (HMAC_WITH_SHA256_OID.eqlStr(oid_str)) return .HmacWithSha256;
        if (HMAC_WITH_SHA384_OID.eqlStr(oid_str)) return .HmacWithSha384;
        if (HMAC_WITH_SHA512_OID.eqlStr(oid_str)) return .HmacWithSha512;
        return Pkcs5Error.UnsupportedAlgorithmOid;
    }

    /// Encodes the PRF as an ASN.1 `AlgorithmIdentifier` (`SEQUENCE { OID, NULL }`).
    pub fn encodeDer(out: []u8, pos: usize): Pkcs5Error!usize {
        let body: [64]u8 = undefined;
        let bp = try encodeOid(&body, 0, _.oid().dotted);
        bp = try encodeNull(&body, bp);
        return try encodeTlv(out, pos, TAG_SEQUENCE, body[0..bp]);
    }

    /// Decodes a PRF `AlgorithmIdentifier` from a `DerReader`.
    pub static fn decodeDer(reader: *DerReader): Pkcs5Error!Pbkdf2Prf {
        let seq = try reader.readSequence();
        let oid_buf: [64]u8 = undefined;
        const oid_str = try seq.readOid(&oid_buf);
        if (!seq.isEmpty()) {
            try seq.readNull();
        }
        try seq.finish();
        return try Pbkdf2Prf.fromOid(oid_str);
    }
}

/// PBKDF2-params as defined in RFC 8018 Appendix A.2:
/// ```asn1
/// PBKDF2-params ::= SEQUENCE {
///     salt CHOICE { specified OCTET STRING, ... },
///     iterationCount INTEGER (1..MAX),
///     keyLength INTEGER (1..MAX) OPTIONAL,
///     prf AlgorithmIdentifier DEFAULT algid-hmacWithSHA1
/// }
/// ```
pub struct Pbkdf2Params {
    pub salt: Salt,
    pub iteration_count: u32,
    pub key_length: u16?,
    pub prf: Pbkdf2Prf,

    /// Recommended PBKDF2-HMAC-SHA256 iteration count (OWASP 2023: 600,000).
    pub const RECOMMENDED_ROUNDS: u32 = 600000;

    /// Initialize PBKDF2-HMAC-SHA256 with recommended iteration count.
    pub static fn hmacWithSha256(rounds: u32, salt: []const u8): Pkcs5Error!Pbkdf2Params {
        return Pbkdf2Params {
            salt: try Salt.new(salt),
            iteration_count: rounds,
            key_length: null,
            prf: .HmacWithSha256,
        };
    }

    /// Initialize PBKDF2-HMAC-SHA1.
    pub static fn hmacWithSha1(rounds: u32, salt: []const u8): Pkcs5Error!Pbkdf2Params {
        return Pbkdf2Params {
            salt: try Salt.new(salt),
            iteration_count: rounds,
            key_length: null,
            prf: .HmacWithSha1,
        };
    }

    /// Initialize PBKDF2-HMAC-SHA384.
    pub static fn hmacWithSha384(rounds: u32, salt: []const u8): Pkcs5Error!Pbkdf2Params {
        return Pbkdf2Params {
            salt: try Salt.new(salt),
            iteration_count: rounds,
            key_length: null,
            prf: .HmacWithSha384,
        };
    }

    /// Initialize PBKDF2-HMAC-SHA512.
    pub static fn hmacWithSha512(rounds: u32, salt: []const u8): Pkcs5Error!Pbkdf2Params {
        return Pbkdf2Params {
            salt: try Salt.new(salt),
            iteration_count: rounds,
            key_length: null,
            prf: .HmacWithSha512,
        };
    }

    /// Derives `out.len` bytes of key material from `password` using PBKDF2.
    pub fn deriveKey(*_, password: []const u8, out: []u8): Pkcs5Error!void {
        if (_.iteration_count == 0 or out.len == 0) {
            return Pkcs5Error.ParametersMalformed;
        }
        if (kl := _.key_length) {
            if (@as(usize, kl) != out.len) {
                return Pkcs5Error.AlgorithmParametersInvalid;
            }
        }
        const salt_slice = _.salt.asBytes();
        switch (_.prf) {
            .HmacWithSha1 => {
                std.crypto.pwhash.pbkdf2(out, password, salt_slice, _.iteration_count, std.crypto.auth.hmac.HmacSha1) catch return Pkcs5Error.Cryptographic;
            },
            .HmacWithSha224 => {
                std.crypto.pwhash.pbkdf2(out, password, salt_slice, _.iteration_count, std.crypto.auth.hmac.sha2.HmacSha224) catch return Pkcs5Error.Cryptographic;
            },
            .HmacWithSha256 => {
                std.crypto.pwhash.pbkdf2(out, password, salt_slice, _.iteration_count, std.crypto.auth.hmac.sha2.HmacSha256) catch return Pkcs5Error.Cryptographic;
            },
            .HmacWithSha384 => {
                std.crypto.pwhash.pbkdf2(out, password, salt_slice, _.iteration_count, std.crypto.auth.hmac.sha2.HmacSha384) catch return Pkcs5Error.Cryptographic;
            },
            .HmacWithSha512 => {
                std.crypto.pwhash.pbkdf2(out, password, salt_slice, _.iteration_count, std.crypto.auth.hmac.sha2.HmacSha512) catch return Pkcs5Error.Cryptographic;
            },
        }
    }

    /// Encodes `PBKDF2-params` as an ASN.1 DER SEQUENCE.
    pub fn encodeDer(*_, out: []u8, pos: usize): Pkcs5Error!usize {
        let body: [256]u8 = undefined;
        let bp = try encodeOctetString(&body, 0, _.salt.asBytes());
        bp = try encodeUint(&body, bp, _.iteration_count);
        if (kl := _.key_length) {
            bp = try encodeUint(&body, bp, kl);
        }
        if (_.prf != .HmacWithSha1) {
            bp = try _.prf.encodeDer(&body, bp);
        }
        return try encodeTlv(out, pos, TAG_SEQUENCE, body[0..bp]);
    }

    /// Decodes `PBKDF2-params` from a `DerReader`.
    pub static fn decodeDer(reader: *DerReader): Pkcs5Error!Pbkdf2Params {
        let seq = try reader.readSequence();
        const salt_bytes = try seq.readOctetString();
        const salt = try Salt.new(salt_bytes);
        const iters_u64 = try seq.readUint();
        if (iters_u64 == 0 or iters_u64 > 0xFFFFFFFF) {
            return Pkcs5Error.ParametersMalformed;
        }
        let key_length: u16? = null;
        let prf: Pbkdf2Prf = .HmacWithSha1;
        if (!seq.isEmpty()) {
            // Peek tag to distinguish optional keyLength (INTEGER) vs prf (SEQUENCE)
            const next_tag = seq.data[seq.pos];
            if (next_tag == TAG_INTEGER) {
                const kl_u64 = try seq.readUint();
                if (kl_u64 == 0 or kl_u64 > 0xFFFF) return Pkcs5Error.ParametersMalformed;
                key_length = @intCast(kl_u64);
            }
        }
        if (!seq.isEmpty()) {
            prf = try Pbkdf2Prf.decodeDer(&seq);
        }
        try seq.finish();
        return Pbkdf2Params {
            salt: salt,
            iteration_count: @intCast(iters_u64),
            key_length: key_length,
            prf: prf,
        };
    }
}

/// scrypt-params as defined in RFC 7914 Section 7:
/// ```asn1
/// scrypt-params ::= SEQUENCE {
///     salt OCTET STRING,
///     costParameter INTEGER (1..MAX),
///     blockSize INTEGER (1..MAX),
///     parallelizationParameter INTEGER (1..MAX),
///     keyLength INTEGER (1..MAX) OPTIONAL
/// }
/// ```
pub struct ScryptParams {
    pub salt: Salt,
    pub cost_parameter: u64,
    pub block_size: u32,
    pub parallelization: u32,
    pub key_length: u16?,

    /// Constructs `ScryptParams` from `log_n` (so `N = 1 << log_n`), `r`, `p`, and `salt`.
    pub static fn fromLogN(log_n: u8, r: u32, p: u32, salt: []const u8): Pkcs5Error!ScryptParams {
        if (log_n == 0 or log_n >= 64 or r == 0 or p == 0) {
            return Pkcs5Error.InvalidScryptParams;
        }
        const shift: u6 = @intCast(log_n);
        return ScryptParams {
            salt: try Salt.new(salt),
            cost_parameter: @as(u64, 1) << shift,
            block_size: r,
            parallelization: p,
            key_length: null,
        };
    }

    /// Returns `log2(cost_parameter)` if `cost_parameter` is a power of two >= 2.
    pub fn logN(): Pkcs5Error!u8 {
        const n = _.cost_parameter;
        if (n < 2 or (n & (n - 1)) != 0) {
            return Pkcs5Error.InvalidScryptParams;
        }
        return @intCast(@ctz(n));
    }

    /// Derives `out.len` bytes of key material using `packages/scrypt`.
    pub fn deriveKey(*_, password: []const u8, out: []u8): Pkcs5Error!void {
        if (out.len == 0) return Pkcs5Error.ParametersMalformed;
        if (kl := _.key_length) {
            if (@as(usize, kl) != out.len) return Pkcs5Error.AlgorithmParametersInvalid;
        }
        const ln = try _.logN();
        const params_res = ScryptCoreParams.new(ln, _.block_size, _.parallelization, out.len);
        if (params_res.err != ScryptError.None) {
            return Pkcs5Error.InvalidScryptParams;
        }
        const rc = scryptDerive(password, _.salt.asBytes(), params_res.params, out);
        if (rc != ScryptError.None) {
            return Pkcs5Error.Cryptographic;
        }
    }

    /// Encodes `scrypt-params` as an ASN.1 DER SEQUENCE.
    pub fn encodeDer(*_, out: []u8, pos: usize): Pkcs5Error!usize {
        let body: [256]u8 = undefined;
        let bp = try encodeOctetString(&body, 0, _.salt.asBytes());
        bp = try encodeUint(&body, bp, _.cost_parameter);
        bp = try encodeUint(&body, bp, _.block_size);
        bp = try encodeUint(&body, bp, _.parallelization);
        if (kl := _.key_length) {
            bp = try encodeUint(&body, bp, kl);
        }
        return try encodeTlv(out, pos, TAG_SEQUENCE, body[0..bp]);
    }

    /// Decodes `scrypt-params` from a `DerReader`.
    pub static fn decodeDer(reader: *DerReader): Pkcs5Error!ScryptParams {
        let seq = try reader.readSequence();
        const salt_bytes = try seq.readOctetString();
        const salt = try Salt.new(salt_bytes);
        const cost = try seq.readUint();
        const r_u64 = try seq.readUint();
        const p_u64 = try seq.readUint();
        if (cost < 2 or (cost & (cost - 1)) != 0 or r_u64 == 0 or r_u64 > 0xFFFFFFFF or p_u64 == 0 or p_u64 > 0xFFFFFFFF) {
            return Pkcs5Error.InvalidScryptParams;
        }
        let key_length: u16? = null;
        if (!seq.isEmpty()) {
            const kl_u64 = try seq.readUint();
            if (kl_u64 == 0 or kl_u64 > 0xFFFF) return Pkcs5Error.ParametersMalformed;
            key_length = @intCast(kl_u64);
        }
        try seq.finish();
        return ScryptParams {
            salt: salt,
            cost_parameter: cost,
            block_size: @intCast(r_u64),
            parallelization: @intCast(p_u64),
            key_length: key_length,
        };
    }
}

/// Tag discriminator for PBES2 KDF algorithms.
pub enum KdfKind {
    Pbkdf2,
    Scrypt,
}

/// PBES2 Key Derivation Function (PBKDF2 or scrypt).
pub struct Kdf {
    pub kind: KdfKind,
    pub pbkdf2: Pbkdf2Params,
    pub scrypt: ScryptParams,

    /// Constructs a PBKDF2 `Kdf`.
    pub static fn fromPbkdf2(params: Pbkdf2Params): Kdf {
        return Kdf {
            kind: .Pbkdf2,
            pbkdf2: params,
            scrypt: ScryptParams {
                salt: Salt { bytes: std.mem.zeroes([64]u8), len: 0 },
                cost_parameter: 0,
                block_size: 0,
                parallelization: 0,
                key_length: null,
            },
        };
    }

    /// Constructs a scrypt `Kdf`.
    pub static fn fromScrypt(params: ScryptParams): Kdf {
        return Kdf {
            kind: .Scrypt,
            pbkdf2: Pbkdf2Params {
                salt: Salt { bytes: std.mem.zeroes([64]u8), len: 0 },
                iteration_count: 0,
                key_length: null,
                prf: .HmacWithSha256,
            },
            scrypt: params,
        };
    }

    /// Returns the OID of this KDF (`PBKDF2_OID` or `SCRYPT_OID`).
    pub fn oid(): ObjectIdentifier {
        switch (_.kind) {
            .Pbkdf2 => return PBKDF2_OID,
            .Scrypt => return SCRYPT_OID,
        }
    }

    /// Returns true if this KDF is PBKDF2.
    pub fn isPbkdf2(): bool {
        return _.kind == .Pbkdf2;
    }

    /// Returns true if this KDF is scrypt.
    pub fn isScrypt(): bool {
        return _.kind == .Scrypt;
    }

    /// Derives `out.len` bytes of symmetric key material from `password`.
    pub fn deriveKey(*_, password: []const u8, out: []u8): Pkcs5Error!void {
        switch (_.kind) {
            .Pbkdf2 => try _.pbkdf2.deriveKey(password, out),
            .Scrypt => try _.scrypt.deriveKey(password, out),
        }
    }

    /// Encodes the KDF as an ASN.1 DER `AlgorithmIdentifier`.
    pub fn encodeDer(*_, out: []u8, pos: usize): Pkcs5Error!usize {
        let body: [320]u8 = undefined;
        let bp = try encodeOid(&body, 0, _.oid().dotted);
        switch (_.kind) {
            .Pbkdf2 => {
                bp = try _.pbkdf2.encodeDer(&body, bp);
            },
            .Scrypt => {
                bp = try _.scrypt.encodeDer(&body, bp);
            },
        }
        return try encodeTlv(out, pos, TAG_SEQUENCE, body[0..bp]);
    }

    /// Decodes a KDF `AlgorithmIdentifier` from a `DerReader`.
    pub static fn decodeDer(reader: *DerReader): Pkcs5Error!Kdf {
        let seq = try reader.readSequence();
        let oid_buf: [64]u8 = undefined;
        const oid_str = try seq.readOid(&oid_buf);
        if (PBKDF2_OID.eqlStr(oid_str)) {
            const p = try Pbkdf2Params.decodeDer(&seq);
            try seq.finish();
            return Kdf.fromPbkdf2(p);
        } else if (SCRYPT_OID.eqlStr(oid_str)) {
            const s = try ScryptParams.decodeDer(&seq);
            try seq.finish();
            return Kdf.fromScrypt(s);
        }
        return Pkcs5Error.UnsupportedAlgorithmOid;
    }
}
