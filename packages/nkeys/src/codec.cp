// Prefix bytes, KeyPairType, and strict RFC 4648 Base32 + CRC16-XMODEM codec for nkeys.
const std = @import("std");
import { base32Encode, base32Decode } from "data-encoding";
import { NKeyError } from "./error.cp";
import { appendCrcInPlace, verifyAndStripCrc } from "./crc.cp";

/// Exact Base32-encoded length of an NKey seed (`S<type>...`).
pub const ENCODED_SEED_LENGTH: usize = 58;
/// Exact Base32-encoded length of an NKey public key (or `P...` private key).
pub const ENCODED_PUBKEY_LENGTH: usize = 56;
/// Ed25519 signature length in bytes.
pub const SIGNATURE_LENGTH: usize = 64;

/// Prefix byte for Seed (`S` = 18 << 3 = 144).
pub const PREFIX_BYTE_SEED: u8 = 18 << 3;
/// Prefix byte for Private key (`P` = 15 << 3 = 120).
pub const PREFIX_BYTE_PRIVATE: u8 = 15 << 3;
/// Prefix byte for Server (`N` = 13 << 3 = 104).
pub const PREFIX_BYTE_SERVER: u8 = 13 << 3;
/// Prefix byte for Cluster (`C` = 2 << 3 = 16).
pub const PREFIX_BYTE_CLUSTER: u8 = 2 << 3;
/// Prefix byte for Operator (`O` = 14 << 3 = 112).
pub const PREFIX_BYTE_OPERATOR: u8 = 14 << 3;
/// Prefix byte for Module (`M` = 12 << 3 = 96).
pub const PREFIX_BYTE_MODULE: u8 = 12 << 3;
/// Prefix byte for Account (`A` = 0 << 3 = 0).
pub const PREFIX_BYTE_ACCOUNT: u8 = 0;
/// Prefix byte for User (`U` = 20 << 3 = 160).
pub const PREFIX_BYTE_USER: u8 = 20 << 3;
/// Prefix byte for Service (`V` = 21 << 3 = 168).
pub const PREFIX_BYTE_SERVICE: u8 = 21 << 3;
/// Prefix byte for Curve (`X` = 23 << 3 = 184).
pub const PREFIX_BYTE_CURVE: u8 = 23 << 3;
/// Prefix byte for Unknown (`Z` = 25 << 3 = 200).
pub const PREFIX_BYTE_UNKNOWN: u8 = 25 << 3;

/// List of all 8 valid NKey public key prefix bytes.
pub const PUBLIC_KEY_PREFIXES: [8]u8 = [
    PREFIX_BYTE_ACCOUNT,
    PREFIX_BYTE_CLUSTER,
    PREFIX_BYTE_OPERATOR,
    PREFIX_BYTE_SERVER,
    PREFIX_BYTE_USER,
    PREFIX_BYTE_MODULE,
    PREFIX_BYTE_SERVICE,
    PREFIX_BYTE_CURVE,
];

/// Valid NKey identity types.
pub enum KeyPairType {
    Server,
    Cluster,
    Operator,
    Account,
    User,
    Module,
    Service,
    Curve,

    /// Parse a key pair type from case-insensitive string (`"server"`, `"user"`, `"curve"`, ...).
    pub static fn fromStr(s: []const u8): NKeyError!KeyPairType {
        if (std.ascii.eqlIgnoreCase(s, "SERVER")) return .Server;
        if (std.ascii.eqlIgnoreCase(s, "CLUSTER")) return .Cluster;
        if (std.ascii.eqlIgnoreCase(s, "OPERATOR")) return .Operator;
        if (std.ascii.eqlIgnoreCase(s, "ACCOUNT")) return .Account;
        if (std.ascii.eqlIgnoreCase(s, "USER")) return .User;
        if (std.ascii.eqlIgnoreCase(s, "SERVICE")) return .Service;
        if (std.ascii.eqlIgnoreCase(s, "MODULE")) return .Module;
        if (std.ascii.eqlIgnoreCase(s, "CURVE")) return .Curve;
        return NKeyError.IncorrectKeyType;
    }

    /// Map a prefix byte to `KeyPairType` (defaults to `.Operator` for unknown bytes, matching upstream `From<u8>`).
    pub static fn fromPrefixByte(prefix_byte: u8): KeyPairType {
        return switch (prefix_byte) {
            PREFIX_BYTE_SERVER => .Server,
            PREFIX_BYTE_CLUSTER => .Cluster,
            PREFIX_BYTE_OPERATOR => .Operator,
            PREFIX_BYTE_ACCOUNT => .Account,
            PREFIX_BYTE_USER => .User,
            PREFIX_BYTE_MODULE => .Module,
            PREFIX_BYTE_SERVICE => .Service,
            PREFIX_BYTE_CURVE => .Curve,
            else => .Operator,
        };
    }

    /// Return the NKey prefix byte for this `KeyPairType`.
    pub fn prefixByte(): u8 {
        return switch (_) {
            .Server => PREFIX_BYTE_SERVER,
            .Account => PREFIX_BYTE_ACCOUNT,
            .Cluster => PREFIX_BYTE_CLUSTER,
            .Operator => PREFIX_BYTE_OPERATOR,
            .User => PREFIX_BYTE_USER,
            .Module => PREFIX_BYTE_MODULE,
            .Service => PREFIX_BYTE_SERVICE,
            .Curve => PREFIX_BYTE_CURVE,
        };
    }

    /// Return the single leading Base32 character for public keys of this type (`'N'`, `'C'`, `'O'`, `'A'`, `'U'`, `'M'`, `'V'`, `'X'`).
    pub fn prefixChar(): u8 {
        return switch (_) {
            .Server => 'N',
            .Account => 'A',
            .Cluster => 'C',
            .Operator => 'O',
            .User => 'U',
            .Module => 'M',
            .Service => 'V',
            .Curve => 'X',
        };
    }

    /// Return the canonical lowercase name of this `KeyPairType`.
    pub fn asStr(): []const u8 {
        return switch (_) {
            .Server => "server",
            .Account => "account",
            .Cluster => "cluster",
            .Operator => "operator",
            .User => "user",
            .Module => "module",
            .Service => "service",
            .Curve => "curve",
        };
    }
}

/// Decoded prefix byte and raw 32-byte key or seed material.
pub struct DecodedKey {
    prefix: u8;
    key: [32]u8;
}

/// Returns `true` if `prefix` is one of the 8 valid NKey public key prefix bytes.
pub fn validPublicKeyPrefix(prefix: u8): bool {
    for (p of PUBLIC_KEY_PREFIXES) {
        if (p == prefix) return true;
    }
    return false;
}

/// Decode a Base32-unpadded NKey string into `out_buf`, validating and stripping the trailing CRC16-XMODEM.
pub fn decodeRawBuf(raw: []const u8, out_buf: []u8): NKeyError![]const u8 {
    for (b of raw) {
        const is_upper = b >= 'A' && b <= 'Z';
        const is_digit = b >= '2' && b <= '7';
        if (!is_upper && !is_digit) return NKeyError.CodecFailure;
    }
    const dec_res = base32Decode(raw, out_buf);
    if (!dec_res.ok) return NKeyError.CodecFailure;
    return verifyAndStripCrc(out_buf[0..dec_res.len]);
}

/// Encode `prefix || key || crc16` as unpadded Base32 into `out`. Returns number of written bytes.
pub fn encodePrefixBuf(prefix: []const u8, key: []const u8, out: []u8): usize {
    let raw: [40]u8 = undefined;
    const plen = prefix.len;
    const klen = key.len;
    @memcpy(raw[0..plen], prefix);
    @memcpy(raw[plen .. plen + klen], key);
    const total = appendCrcInPlace(raw[0..], plen + klen) catch return 0;
    return base32Encode(raw[0..total], false, out);
}

/// Encode a 32-byte public key with `kp_type` prefix into a fixed 56-byte Base32 array.
pub fn encodePublicKeyBuf(kp_type: KeyPairType, key: [32]u8): [ENCODED_PUBKEY_LENGTH]u8 {
    let out: [ENCODED_PUBKEY_LENGTH]u8 = undefined;
    const p: [1]u8 = [kp_type.prefixByte()];
    * = encodePrefixBuf(p[0..], key[0..], &out);
    return out;
}

/// Encode a 32-byte seed with `S` + `kp_type` prefix into a fixed 58-byte Base32 array.
pub fn encodeSeedBuf(kp_type: KeyPairType, seed: [32]u8): [ENCODED_SEED_LENGTH]u8 {
    const prefix_byte = kp_type.prefixByte();
    const b1: u8 = PREFIX_BYTE_SEED | (prefix_byte >> 5);
    const b2: u8 = (prefix_byte & 31) << 3;
    const p: [2]u8 = [b1, b2];
    let out: [ENCODED_SEED_LENGTH]u8 = undefined;
    * = encodePrefixBuf(p[0..], seed[0..], &out);
    return out;
}

/// Encode a 32-byte public key into an allocated Base32 string (caller owns memory).
pub fn encode(alloc: std.mem.Allocator, kp_type: KeyPairType, key: [32]u8): NKeyError![]u8 {
    const buf = encodePublicKeyBuf(kp_type, key);
    return unsafe { alloc.dupe(u8, buf[0..]) } catch return NKeyError.OutOfMemory;
}

/// Encode a 32-byte seed into an allocated Base32 string (caller owns memory).
pub fn encodeSeed(alloc: std.mem.Allocator, kp_type: KeyPairType, seed: [32]u8): NKeyError![]u8 {
    const buf = encodeSeedBuf(kp_type, seed);
    return unsafe { alloc.dupe(u8, buf[0..]) } catch return NKeyError.OutOfMemory;
}

/// Decode a 56-character Base32 NKey public key string into its prefix byte and 32-byte key.
pub fn fromPublicKey(source: []const u8): NKeyError!DecodedKey {
    if (source.len != ENCODED_PUBKEY_LENGTH) return NKeyError.InvalidKeyLength;
    let raw_buf: [64]u8 = undefined;
    const raw = try decodeRawBuf(source, &raw_buf);
    if (raw.len != 33) return NKeyError.InvalidKeyLength;

    const prefix = raw[0];
    if (!validPublicKeyPrefix(prefix)) return NKeyError.InvalidPrefix;

    let pk: [32]u8 = undefined;
    @memcpy(&pk, raw[1..33]);
    return DecodedKey { prefix: prefix, key: pk };
}

/// Decode a 58-character Base32 NKey seed string into its key-type prefix byte and 32-byte seed.
pub fn decodeSeed(source: []const u8): NKeyError!DecodedKey {
    if (source.len != ENCODED_SEED_LENGTH) return NKeyError.InvalidKeyLength;
    let raw_buf: [64]u8 = undefined;
    const raw = try decodeRawBuf(source, &raw_buf);
    if (raw.len != 34) return NKeyError.InvalidKeyLength;

    const b1: u8 = raw[0] & 248;
    if (b1 != PREFIX_BYTE_SEED) return NKeyError.InvalidPrefix;

    const b2: u8 = ((raw[0] & 7) << 5) | ((raw[1] & 248) >> 3);
    let seed: [32]u8 = undefined;
    @memcpy(&seed, raw[2..34]);
    return DecodedKey { prefix: b2, key: seed };
}
