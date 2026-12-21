// @agent/secrets — Pure-CP, zero-FFI multi-tenant secrets envelope broker.
//
// Architecture:
//   1. Tenant-Isolated Envelope Encryption (`SecretsBroker`):
//      - Uses Zig 0.17 native `std.crypto.kdf.hkdf.HkdfSha256` to derive an independent 32-byte
//        Data Encryption Key (DEK) per `tenant_id` (`info = "cap:secrets:dek:v1:" + tenant_id`)
//        and domain-separated 32-byte token signing keys (`info = "cap:secrets:tok:v1:" + tenant_id`).
//      - Encrypts every secret version with `std.crypto.aead.chacha_poly.ChaCha20Poly1305` using
//        `AAD = tenant_id + ":" + secret_name + ":v" + version`. No plaintext is ever stored in
//        vault memory or exported archives.
//      - Deterministically wipes all key material, nonces, tags, ciphertexts, and decrypted copies
//        via `std.crypto.secureZero` inside `~init()` / `deinit()`.
//   2. Zero-Downtime Dual-Version Secret Rotation (`putSecret` / `rotateSecret` / `getSecret` /
//      `getSecretVersion` / `pruneExpiredVersions`):
//      - `rotateSecret` mints `version + 1` and stamps `retire_at_ms = now_ms + grace_window_ms`
//        on the previous active version.
//      - During the grace window, callers may read either the latest version (`getSecret`) or a
//        specific prior version (`getSecretVersion`). Once `now_ms > retire_at_ms`, reads fail
//        with `SecretsError.SecretVersionExpired` and `pruneExpiredVersions` securely zeroes and
//        reclaims expired versions.
//   3. Short-Lived Least-Privilege Capability Tokens (`issueScopedToken` / `verifyScopedToken` /
//      `revokeToken` / `revokeTenantTokens` / `verifyAndGetSecret`):
//      - Issues compact self-verifying HMAC-SHA256 tokens (`capsec1.<token_id>.<tenant_hex>.
//        <subject_hex>.<scope_hex>.<iat_hex>.<exp_hex>.<epoch_hex>.<mac_hex>`) carrying
//        `token_id`, `tenant_id`, `subject_id`, `scope_mask: u64`, `iat_ms`, `exp_ms`, and
//        `token_epoch`.
//      - `verifyScopedToken` strictly validates format, tenant binding (`TenantMismatch`),
//        branchless constant-time HMAC-SHA256 signature (`InvalidTokenSignature`), expiration
//        (`TokenExpired`), per-token & tenant-epoch revocation (`TokenRevoked`), and required
//        capability bits (`InsufficientScope`).
//   4. RFC 8878 Zstd ("SEC1") Ciphertext-Only Vault Archive (`exportTenantArchive` /
//      `importTenantArchive` / `inspectArchiveHeader`):
//      - Wraps a 36-byte `"SEC1"` dual FNV-1a self-verifying frame compressed via `cap:pack`,
//        containing only ciphertext envelopes, public salts, revocation state, and metadata.
//      - Losslessly restores a tenant's encrypted vault across broker instances sharing the same
//        master key while rejecting tampered frames or wrong master keys.
//
// Zero external C/FFI deps, deterministic `~init()` / `deinit()` RAII.

const std = @import("std");
import { zstdCompressWithLevel, zstdDecompress } from "cap:pack";
import { OwnedBytes, ManagedVec } from "cap:col";

pub const SEC_MAGIC: []const u8 = "SEC1";
pub const SEC_VERSION: u8 = 1;
pub const SEC_HEADER_SIZE: usize = 36;
pub const SEC_FLAG_ZSTD: u8 = 1;

pub const KEY_LEN: usize = 32;
pub const SALT_LEN: usize = 32;
pub const NONCE_LEN: usize = 12;
pub const TAG_LEN: usize = 16;
pub const MAC_LEN: usize = 32;
pub const MIN_MASTER_KEY_LEN: usize = 16;

pub const TOKEN_PREFIX: []const u8 = "capsec1";

pub const BPS_SCALE: u32 = 10000;
pub const DEFAULT_GRACE_WINDOW_MS: u64 = 300_000;
pub const DEFAULT_TOKEN_TTL_MS: u64 = 900_000;
pub const DEFAULT_MAX_TOKEN_TTL_MS: u64 = 86_400_000;
pub const DEFAULT_ZSTD_LEVEL: i32 = 3;
pub const DEFAULT_MAX_ARCHIVE_BYTES: usize = 32 * 1024 * 1024;

// Standard capability scope bitmask constants for short-lived agent/skill tokens.
pub const SCOPE_SECRET_READ: u64 = 1 << 0;
pub const SCOPE_SECRET_WRITE: u64 = 1 << 1;
pub const SCOPE_SECRET_ROTATE: u64 = 1 << 2;
pub const SCOPE_SECRET_LIST: u64 = 1 << 3;
pub const SCOPE_ARCHIVE_EXPORT: u64 = 1 << 4;
pub const SCOPE_ARCHIVE_IMPORT: u64 = 1 << 5;
pub const SCOPE_TOKEN_REVOKE: u64 = 1 << 6;
pub const SCOPE_ALL: u64 = 0x7f;

const FNV_OFFSET_BASIS: u64 = 0xcbf29ce484222325;
const FNV_PRIME: u64 = 0x100000001b3;
const HEX_LOWER: []const u8 = "0123456789abcdef";

const HKDF_DEK_PREFIX: []const u8 = "cap:secrets:dek:v1:";
const HKDF_TOK_PREFIX: []const u8 = "cap:secrets:tok:v1:";
const HKDF_SALT_PREFIX: []const u8 = "cap:secrets:salt:v1:";
const HKDF_NONCE_PREFIX: []const u8 = "cap:secrets:nonce:v1:";

pub err SecretsError {
    OutOfMemory,
    InvalidMasterKey,
    InvalidConfig,
    EmptyTenantId,
    EmptySecretName,
    EmptySubjectId,
    EmptySecretValue,
    InvalidScopeMask,
    InvalidTtl,
    SecretAlreadyExists,
    SecretNotFound,
    SecretVersionNotFound,
    SecretVersionExpired,
    DecryptionFailed,
    InvalidTokenFormat,
    InvalidTokenSignature,
    TokenExpired,
    TokenRevoked,
    TenantMismatch,
    InsufficientScope,
    InvalidZstdLevel,
    CompressionFailed,
    DecompressionFailed,
    InvalidArchive,
    UnsupportedArchiveVersion,
    ChecksumMismatch,
}

// ============================================================================
// 1. Public Configuration, Metadata & Result Contracts
// ============================================================================

pub struct SecretsBrokerConfig {
    pub default_grace_window_ms: u64 = DEFAULT_GRACE_WINDOW_MS,
    pub default_token_ttl_ms: u64 = DEFAULT_TOKEN_TTL_MS,
    pub max_token_ttl_ms: u64 = DEFAULT_MAX_TOKEN_TTL_MS,
    pub zstd_level: i32 = DEFAULT_ZSTD_LEVEL,
    pub max_archive_bytes: usize = DEFAULT_MAX_ARCHIVE_BYTES,

    pub fn validate(): void! {
        if (_.default_grace_window_ms == 0) return SecretsError.InvalidConfig;
        if (_.default_token_ttl_ms == 0) return SecretsError.InvalidConfig;
        if (_.max_token_ttl_ms < _.default_token_ttl_ms) return SecretsError.InvalidConfig;
        if (_.zstd_level < 1 || _.zstd_level > 22) return SecretsError.InvalidZstdLevel;
        if (_.max_archive_bytes < SEC_HEADER_SIZE) return SecretsError.InvalidConfig;
    }
}

pub struct SecretVersionMeta {
    pub version: u32,
    pub created_at_ms: u64,
    pub retire_at_ms: u64,
    pub ciphertext_len: usize,
}

pub struct RotateResult {
    pub previous_version: u32,
    pub new_version: u32,
    pub previous_retire_at_ms: u64,
    pub active_versions: usize,
}

pub struct PruneReport {
    pub expired_versions_pruned: usize,
    pub bytes_zeroed: usize,
}

pub struct SecretMetadata {
    pub current_version: u32,
    pub total_versions: usize,
    pub active_versions: usize,
    pub expired_versions: usize,
}

pub struct TenantStats {
    pub secret_count: usize,
    pub version_count: usize,
    pub revoked_token_count: usize,
    pub token_epoch: u64,
    pub nonce_counter: u64,
}

pub struct DecryptedSecret {
    alloc: std.mem.Allocator,
    pub version: u32,
    pub created_at_ms: u64,
    pub retire_at_ms: u64,
    pub plaintext: []u8,

    ~init() {
        _.deinit();
    }

    pub fn deinit(*_) {
        if (_.plaintext.len > 0) {
            std.crypto.secureZero(u8, _.plaintext);
            unsafe {
                _.alloc.free(_.plaintext);
            }
            _.plaintext = &.{};
        }
    }

    pub fn asSlice(): []const u8 {
        return _.plaintext;
    }
}

pub struct IssueTokenRequest {
    pub tenant_id: []const u8,
    pub subject_id: []const u8,
    pub scope_mask: u64,
    pub now_ms: u64,
    pub ttl_ms: u64 = 0,
}

pub struct IssuedToken {
    alloc: std.mem.Allocator,
    pub token: []u8,
    pub token_id: []u8,
    pub tenant_id: []u8,
    pub subject_id: []u8,
    pub scope_mask: u64,
    pub iat_ms: u64,
    pub exp_ms: u64,
    pub token_epoch: u64,

    ~init() {
        _.deinit();
    }

    pub fn deinit(*_) {
        if (_.token.len > 0) {
            std.crypto.secureZero(u8, _.token);
            unsafe {
                _.alloc.free(_.token);
            }
            _.token = &.{};
        }
        if (_.token_id.len > 0) {
            unsafe {
                _.alloc.free(_.token_id);
            }
            _.token_id = &.{};
        }
        if (_.tenant_id.len > 0) {
            unsafe {
                _.alloc.free(_.tenant_id);
            }
            _.tenant_id = &.{};
        }
        if (_.subject_id.len > 0) {
            unsafe {
                _.alloc.free(_.subject_id);
            }
            _.subject_id = &.{};
        }
    }
}

pub struct VerifiedTokenClaims {
    alloc: std.mem.Allocator,
    pub token_id: []u8,
    pub tenant_id: []u8,
    pub subject_id: []u8,
    pub scope_mask: u64,
    pub iat_ms: u64,
    pub exp_ms: u64,
    pub token_epoch: u64,

    ~init() {
        _.deinit();
    }

    pub fn deinit(*_) {
        if (_.token_id.len > 0) {
            unsafe {
                _.alloc.free(_.token_id);
            }
            _.token_id = &.{};
        }
        if (_.tenant_id.len > 0) {
            unsafe {
                _.alloc.free(_.tenant_id);
            }
            _.tenant_id = &.{};
        }
        if (_.subject_id.len > 0) {
            unsafe {
                _.alloc.free(_.subject_id);
            }
            _.subject_id = &.{};
        }
    }

    pub fn hasScope(required_scope: u64): bool {
        return (_.scope_mask & required_scope) == required_scope;
    }
}

pub struct ArchiveHeader {
    pub version: u8,
    pub flags: u8,
    pub raw_size: u32,
    pub compressed_size: u32,
    pub secret_count: u16,
    pub version_count: u16,
    pub raw_fnv1a64: u64,
    pub comp_fnv1a64: u64,

    pub fn compressionRatioBps(): u32 {
        if (_.raw_size == 0) return BPS_SCALE;
        const num: u64 = (_.compressed_size as u64) * (BPS_SCALE as u64);
        return (num / (_.raw_size as u64)) as u32;
    }
}

pub struct RestoreReport {
    pub secrets_restored: usize,
    pub versions_restored: usize,
    pub revoked_tokens_restored: usize,
    pub raw_size: usize,
    pub compressed_size: usize,
    pub compression_ratio_bps: u32,
}

// ============================================================================
// 2. Cryptographic, Encoding & Binary Serialization Helpers
// ============================================================================

fn fnv1a64Update(seed: u64, data: []const u8): u64 {
    let h: u64 = seed;
    let i: usize = 0;
    while (i < data.len) {
        h ^= data[i] as u64;
        h = h *% FNV_PRIME;
        i += 1;
    }
    return h;
}

fn fnv1a64(data: []const u8): u64 {
    return fnv1a64Update(FNV_OFFSET_BASIS, data);
}

fn dupSlice(alloc: std.mem.Allocator, src: []const u8): []u8! {
    if (src.len == 0) return &.{};
    const out = unsafe { alloc.alloc(u8, src.len) } catch return SecretsError.OutOfMemory;
    @memcpy(out, src);
    return out;
}

fn freeSlice(alloc: std.mem.Allocator, buf: []u8) {
    if (buf.len > 0) {
        unsafe {
            alloc.free(buf);
        }
    }
}

fn zeroAndFreeSlice(alloc: std.mem.Allocator, buf: []u8) {
    if (buf.len > 0) {
        std.crypto.secureZero(u8, buf);
        unsafe {
            alloc.free(buf);
        }
    }
}

fn constantTimeEql(a: []const u8, b: []const u8): bool {
    if (a.len != b.len) return false;
    let diff: u8 = 0;
    let i: usize = 0;
    while (i < a.len) {
        diff |= a[i] ^ b[i];
        i += 1;
    }
    return diff == 0;
}

fn hexEncode(dst: []u8, src: []const u8) {
    let i: usize = 0;
    while (i < src.len) {
        const b = src[i];
        dst[i * 2] = HEX_LOWER[(b >> 4) as usize];
        dst[i * 2 + 1] = HEX_LOWER[(b & 0x0f) as usize];
        i += 1;
    }
}

fn hexNibble(ch: u8): u8? {
    if (ch >= '0' && ch <= '9') return ch - '0';
    if (ch >= 'a' && ch <= 'f') return ch - 'a' + 10;
    if (ch >= 'A' && ch <= 'F') return ch - 'A' + 10;
    return null;
}

fn hexDecodeAlloc(alloc: std.mem.Allocator, hex_str: []const u8): OwnedBytes! {
    if ((hex_str.len & 1) != 0) return SecretsError.InvalidTokenFormat;
    const out_len = hex_str.len / 2;
    let out = OwnedBytes.init(alloc);
    errdefer out.deinit();
    if (out_len == 0) return out;
    out.reserve(out_len) catch return SecretsError.OutOfMemory;
    let i: usize = 0;
    while (i < out_len) {
        const hi = hexNibble(hex_str[i * 2]) orelse return SecretsError.InvalidTokenFormat;
        const lo = hexNibble(hex_str[i * 2 + 1]) orelse return SecretsError.InvalidTokenFormat;
        out.appendByte((hi << 4) | lo) catch return SecretsError.OutOfMemory;
        i += 1;
    }
    return out;
}

fn formatU64Hex(buf: *[16]u8, value: u64): []const u8 {
    let tmp: [16]u8 = undefined;
    let v = value;
    let idx: usize = 16;
    if (v == 0) {
        buf[0] = '0';
        return buf[0..1];
    }
    while (v > 0) {
        idx -= 1;
        tmp[idx] = HEX_LOWER[(v & 0x0f) as usize];
        v = v >> 4;
    }
    const len = 16 - idx;
    @memcpy(buf[0..len], tmp[idx..16]);
    return buf[0..len];
}

fn parseU64Hex(s: []const u8): u64! {
    if (s.len == 0 || s.len > 16) return SecretsError.InvalidTokenFormat;
    let acc: u64 = 0;
    let i: usize = 0;
    while (i < s.len) {
        const nib = hexNibble(s[i]) orelse return SecretsError.InvalidTokenFormat;
        acc = (acc << 4) | (nib as u64);
        i += 1;
    }
    return acc;
}

fn formatU32Dec(buf: *[16]u8, value: u32): []const u8 {
    let tmp: [16]u8 = undefined;
    let v = value;
    let idx: usize = 16;
    if (v == 0) {
        buf[0] = '0';
        return buf[0..1];
    }
    while (v > 0) {
        idx -= 1;
        tmp[idx] = ('0' as u8) + ((v % 10) as u8);
        v = v / 10;
    }
    const len = 16 - idx;
    @memcpy(buf[0..len], tmp[idx..16]);
    return buf[0..len];
}

// Build AEAD Associated Data: tenant_id + ":" + secret_name + ":v" + version
fn buildAadAlloc(
    alloc: std.mem.Allocator,
    tenant_id: []const u8,
    secret_name: []const u8,
    version: u32,
): OwnedBytes! {
    let vbuf: [16]u8 = undefined;
    const vstr = formatU32Dec(&vbuf, version);
    const total = tenant_id.len + 1 + secret_name.len + 2 + vstr.len;
    let aad = OwnedBytes.init(alloc);
    errdefer aad.deinit();
    aad.reserve(total) catch return SecretsError.OutOfMemory;
    aad.appendSlice(tenant_id) catch return SecretsError.OutOfMemory;
    aad.appendByte(':') catch return SecretsError.OutOfMemory;
    aad.appendSlice(secret_name) catch return SecretsError.OutOfMemory;
    aad.appendSlice(":v") catch return SecretsError.OutOfMemory;
    aad.appendSlice(vstr) catch return SecretsError.OutOfMemory;
    return aad;
}

// Derive per-tenant deterministic public salt using HKDF-SHA256 from master_key & tenant_id.
fn deriveInitialTenantSalt(
    alloc: std.mem.Allocator,
    master_key: []const u8,
    tenant_id: []const u8,
): [SALT_LEN]u8! {
    let prk: [KEY_LEN]u8 = std.crypto.kdf.hkdf.HkdfSha256.extract(HKDF_SALT_PREFIX, master_key);
    defer std.crypto.secureZero(u8, &prk);

    let info = OwnedBytes.init(alloc);
    defer info.deinit();
    info.appendSlice(HKDF_SALT_PREFIX) catch return SecretsError.OutOfMemory;
    info.appendSlice(tenant_id) catch return SecretsError.OutOfMemory;

    let salt: [SALT_LEN]u8 = undefined;
    std.crypto.kdf.hkdf.HkdfSha256.expand(&salt, info.asSlice(), prk);
    return salt;
}

// Derive 32-byte per-tenant Data Encryption Key (DEK) using HKDF-SHA256.
fn deriveTenantDek(
    alloc: std.mem.Allocator,
    master_key: []const u8,
    tenant_salt: []const u8,
    tenant_id: []const u8,
): [KEY_LEN]u8! {
    let prk: [KEY_LEN]u8 = std.crypto.kdf.hkdf.HkdfSha256.extract(tenant_salt, master_key);
    defer std.crypto.secureZero(u8, &prk);

    let info = OwnedBytes.init(alloc);
    defer info.deinit();
    info.appendSlice(HKDF_DEK_PREFIX) catch return SecretsError.OutOfMemory;
    info.appendSlice(tenant_id) catch return SecretsError.OutOfMemory;

    let dek: [KEY_LEN]u8 = undefined;
    std.crypto.kdf.hkdf.HkdfSha256.expand(&dek, info.asSlice(), prk);
    return dek;
}

// Derive 32-byte domain-separated per-tenant HMAC-SHA256 token signing key.
fn deriveTenantTokenKey(
    alloc: std.mem.Allocator,
    master_key: []const u8,
    tenant_salt: []const u8,
    tenant_id: []const u8,
): [KEY_LEN]u8! {
    let prk: [KEY_LEN]u8 = std.crypto.kdf.hkdf.HkdfSha256.extract(tenant_salt, master_key);
    defer std.crypto.secureZero(u8, &prk);

    let info = OwnedBytes.init(alloc);
    defer info.deinit();
    info.appendSlice(HKDF_TOK_PREFIX) catch return SecretsError.OutOfMemory;
    info.appendSlice(tenant_id) catch return SecretsError.OutOfMemory;

    let tok_key: [KEY_LEN]u8 = undefined;
    std.crypto.kdf.hkdf.HkdfSha256.expand(&tok_key, info.asSlice(), prk);
    return tok_key;
}

// Derive a unique 12-byte ChaCha20-Poly1305 nonce from DEK, monotonic counter, version, and secret name.
fn deriveUniqueNonce(
    alloc: std.mem.Allocator,
    dek: [KEY_LEN]u8,
    nonce_counter: u64,
    version: u32,
    secret_name: []const u8,
): [NONCE_LEN]u8! {
    let ctr_bytes: [12]u8 = undefined;
    std.mem.writeInt(u64, ctr_bytes[0..8], nonce_counter, .little);
    std.mem.writeInt(u32, ctr_bytes[8..12], version, .little);

    let prk: [KEY_LEN]u8 = std.crypto.kdf.hkdf.HkdfSha256.extract(&ctr_bytes, &dek);
    defer std.crypto.secureZero(u8, &prk);

    let info = OwnedBytes.init(alloc);
    defer info.deinit();
    info.appendSlice(HKDF_NONCE_PREFIX) catch return SecretsError.OutOfMemory;
    info.appendSlice(secret_name) catch return SecretsError.OutOfMemory;

    let nonce: [NONCE_LEN]u8 = undefined;
    std.crypto.kdf.hkdf.HkdfSha256.expand(&nonce, info.asSlice(), prk);
    return nonce;
}

// Binary Writer / Reader for SEC1 vault archives.
struct BinWriter {
    alloc: std.mem.Allocator,
    buf: OwnedBytes,

    static fn init(alloc: std.mem.Allocator): BinWriter {
        return BinWriter {
            alloc: alloc,
            buf: OwnedBytes.init(alloc),
        };
    }

    fn deinit(*_) {
        _.buf.deinit();
    }

    fn writeU8(*_, v: u8): void! {
        _.buf.appendByte(v) catch return SecretsError.OutOfMemory;
    }

    fn writeU16(*_, v: u16): void! {
        let b: [2]u8 = undefined;
        std.mem.writeInt(u16, &b, v, .little);
        _.buf.appendSlice(&b) catch return SecretsError.OutOfMemory;
    }

    fn writeU32(*_, v: u32): void! {
        let b: [4]u8 = undefined;
        std.mem.writeInt(u32, &b, v, .little);
        _.buf.appendSlice(&b) catch return SecretsError.OutOfMemory;
    }

    fn writeU64(*_, v: u64): void! {
        let b: [8]u8 = undefined;
        std.mem.writeInt(u64, &b, v, .little);
        _.buf.appendSlice(&b) catch return SecretsError.OutOfMemory;
    }

    fn writeFixed(*_, data: []const u8): void! {
        _.buf.appendSlice(data) catch return SecretsError.OutOfMemory;
    }

    fn writeSlice(*_, data: []const u8): void! {
        if (data.len > 0xffff_ffff) return SecretsError.InvalidArchive;
        _.writeU32(data.len as u32)?;
        if (data.len > 0) {
            _.buf.appendSlice(data) catch return SecretsError.OutOfMemory;
        }
    }
}

struct BinReader {
    data: []const u8,
    pos: usize,

    static fn init(data: []const u8): BinReader {
        return BinReader {
            data: data,
            pos: 0,
        };
    }

    fn readU8(*_): u8! {
        if (_.pos + 1 > _.data.len) return SecretsError.InvalidArchive;
        const v = _.data[_.pos];
        _.pos += 1;
        return v;
    }

    fn readU16(*_): u16! {
        if (_.pos + 2 > _.data.len) return SecretsError.InvalidArchive;
        let b: [2]u8 = undefined;
        @memcpy(&b, _.data[_.pos.._.pos + 2]);
        _.pos += 2;
        return std.mem.readInt(u16, &b, .little);
    }

    fn readU32(*_): u32! {
        if (_.pos + 4 > _.data.len) return SecretsError.InvalidArchive;
        let b: [4]u8 = undefined;
        @memcpy(&b, _.data[_.pos.._.pos + 4]);
        _.pos += 4;
        return std.mem.readInt(u32, &b, .little);
    }

    fn readU64(*_): u64! {
        if (_.pos + 8 > _.data.len) return SecretsError.InvalidArchive;
        let b: [8]u8 = undefined;
        @memcpy(&b, _.data[_.pos.._.pos + 8]);
        _.pos += 8;
        return std.mem.readInt(u64, &b, .little);
    }

    fn readFixed(*_, len: usize): []const u8! {
        if (_.pos + len > _.data.len) return SecretsError.InvalidArchive;
        const slice = _.data[_.pos.._.pos + len];
        _.pos += len;
        return slice;
    }

    fn readSlice(*_): []const u8! {
        const len = (_.readU32()?) as usize;
        if (_.pos + len > _.data.len) return SecretsError.InvalidArchive;
        const slice = _.data[_.pos.._.pos + len];
        _.pos += len;
        return slice;
    }
}

// ============================================================================
// 3. Internal Vault Records
// ============================================================================

struct SecretVersionRecord {
    version: u32,
    nonce: [NONCE_LEN]u8,
    tag: [TAG_LEN]u8,
    ciphertext: []u8,
    created_at_ms: u64,
    retire_at_ms: u64,

    fn deinit(*_, alloc: std.mem.Allocator) {
        std.crypto.secureZero(u8, &_.nonce);
        std.crypto.secureZero(u8, &_.tag);
        zeroAndFreeSlice(alloc, _.ciphertext);
        _.ciphertext = &.{};
    }

    fn isExpired(now_ms: u64): bool {
        return _.retire_at_ms != 0 && now_ms > _.retire_at_ms;
    }
}

struct SecretEntry {
    tenant_id: []u8,
    name: []u8,
    current_version: u32,
    versions: ManagedVec<SecretVersionRecord>,

    static fn init(alloc: std.mem.Allocator, tenant_id: []const u8, name: []const u8, current_version: u32): SecretEntry! {
        const tid = dupSlice(alloc, tenant_id)?;
        errdefer freeSlice(alloc, tid);
        const nm = dupSlice(alloc, name)?;
        return SecretEntry {
            tenant_id: tid,
            name: nm,
            current_version: current_version,
            versions: ManagedVec<SecretVersionRecord>.init(alloc),
        };
    }

    fn deinit(*_, alloc: std.mem.Allocator) {
        let i: usize = 0;
        while (i < _.versions.items.len) {
            _.versions.items[i].deinit(alloc);
            i += 1;
        }
        _.versions.deinit();
        freeSlice(alloc, _.tenant_id);
        freeSlice(alloc, _.name);
        _.tenant_id = &.{};
        _.name = &.{};
    }
}

struct TenantVault {
    tenant_id: []u8,
    tenant_salt: [SALT_LEN]u8,
    nonce_counter: u64,
    token_epoch: u64,
    next_token_seq: u64,

    static fn init(alloc: std.mem.Allocator, tenant_id: []const u8, salt: [SALT_LEN]u8): TenantVault! {
        const tid = dupSlice(alloc, tenant_id)?;
        return TenantVault {
            tenant_id: tid,
            tenant_salt: salt,
            nonce_counter: 1,
            token_epoch: 1,
            next_token_seq: 1,
        };
    }

    fn deinit(*_, alloc: std.mem.Allocator) {
        std.crypto.secureZero(u8, &_.tenant_salt);
        freeSlice(alloc, _.tenant_id);
        _.tenant_id = &.{};
    }
}

struct RevokedTokenEntry {
    tenant_id: []u8,
    token_id: []u8,
    revoked_at_ms: u64,

    static fn init(alloc: std.mem.Allocator, tenant_id: []const u8, token_id: []const u8, revoked_at_ms: u64): RevokedTokenEntry! {
        const tid = dupSlice(alloc, tenant_id)?;
        errdefer freeSlice(alloc, tid);
        const tkid = dupSlice(alloc, token_id)?;
        return RevokedTokenEntry {
            tenant_id: tid,
            token_id: tkid,
            revoked_at_ms: revoked_at_ms,
        };
    }

    fn deinit(*_, alloc: std.mem.Allocator) {
        freeSlice(alloc, _.tenant_id);
        freeSlice(alloc, _.token_id);
        _.tenant_id = &.{};
        _.token_id = &.{};
    }
}

// ============================================================================
// 4. Standalone Archive Header Inspector
// ============================================================================

pub fn inspectArchiveHeader(archive: []const u8): ArchiveHeader! {
    if (archive.len < SEC_HEADER_SIZE) {
        return SecretsError.InvalidArchive;
    }
    if (!std.mem.eql(u8, archive[0..4], SEC_MAGIC)) {
        return SecretsError.InvalidArchive;
    }
    const version = archive[4];
    if (version != SEC_VERSION) {
        return SecretsError.UnsupportedArchiveVersion;
    }
    const flags = archive[5];
    if ((flags & SEC_FLAG_ZSTD) == 0) {
        return SecretsError.InvalidArchive;
    }

    const raw_size = std.mem.readInt(u32, archive[8..12], .little);
    const compressed_size = std.mem.readInt(u32, archive[12..16], .little);
    const secret_count = std.mem.readInt(u16, archive[16..18], .little);
    const version_count = std.mem.readInt(u16, archive[18..20], .little);
    const raw_fnv1a64 = std.mem.readInt(u64, archive[20..28], .little);
    const comp_fnv1a64 = std.mem.readInt(u64, archive[28..36], .little);

    if ((compressed_size as usize) != (archive.len - SEC_HEADER_SIZE)) {
        return SecretsError.InvalidArchive;
    }
    const actual_comp_hash = fnv1a64(archive[SEC_HEADER_SIZE..]);
    if (actual_comp_hash != comp_fnv1a64) {
        return SecretsError.ChecksumMismatch;
    }

    return ArchiveHeader {
        version: version,
        flags: flags,
        raw_size: raw_size,
        compressed_size: compressed_size,
        secret_count: secret_count,
        version_count: version_count,
        raw_fnv1a64: raw_fnv1a64,
        comp_fnv1a64: comp_fnv1a64,
    };
}

// ============================================================================
// 5. Multi-Tenant SecretsBroker
// ============================================================================

pub struct SecretsBroker {
    alloc: std.mem.Allocator,
    master_key: []u8,
    default_grace_window_ms: u64,
    default_token_ttl_ms: u64,
    max_token_ttl_ms: u64,
    zstd_level: i32,
    max_archive_bytes: usize,
    tenants: ManagedVec<TenantVault>,
    secrets: ManagedVec<SecretEntry>,
    revoked_tokens: ManagedVec<RevokedTokenEntry>,

    pub static fn init(
        alloc: std.mem.Allocator,
        master_key: []const u8,
        cfg: SecretsBrokerConfig,
    ): SecretsBroker! {
        if (master_key.len < MIN_MASTER_KEY_LEN) {
            return SecretsError.InvalidMasterKey;
        }
        cfg.validate()?;

        const mk = dupSlice(alloc, master_key)?;
        return SecretsBroker {
            alloc: alloc,
            master_key: mk,
            default_grace_window_ms: cfg.default_grace_window_ms,
            default_token_ttl_ms: cfg.default_token_ttl_ms,
            max_token_ttl_ms: cfg.max_token_ttl_ms,
            zstd_level: cfg.zstd_level,
            max_archive_bytes: cfg.max_archive_bytes,
            tenants: ManagedVec<TenantVault>.init(alloc),
            secrets: ManagedVec<SecretEntry>.init(alloc),
            revoked_tokens: ManagedVec<RevokedTokenEntry>.init(alloc),
        };
    }

    ~init() {
        _.deinit();
    }

    pub fn deinit(*_) {
        zeroAndFreeSlice(_.alloc, _.master_key);
        _.master_key = &.{};

        let ti: usize = 0;
        while (ti < _.tenants.items.len) {
            _.tenants.items[ti].deinit(_.alloc);
            ti += 1;
        }
        _.tenants.deinit();

        let si: usize = 0;
        while (si < _.secrets.items.len) {
            _.secrets.items[si].deinit(_.alloc);
            si += 1;
        }
        _.secrets.deinit();

        let ri: usize = 0;
        while (ri < _.revoked_tokens.items.len) {
            _.revoked_tokens.items[ri].deinit(_.alloc);
            ri += 1;
        }
        _.revoked_tokens.deinit();
    }

    // ------------------------------------------------------------------------
    // 5.1 Internal Lookup & Envelope Crypto Primitives
    // ------------------------------------------------------------------------

    fn findTenantIndex(tenant_id: []const u8): usize? {
        let i: usize = 0;
        while (i < _.tenants.items.len) {
            if (std.mem.eql(u8, _.tenants.items[i].tenant_id, tenant_id)) {
                return i;
            }
            i += 1;
        }
        return null;
    }

    fn ensureTenantIndex(*_, tenant_id: []const u8): usize! {
        if (tenant_id.len == 0) return SecretsError.EmptyTenantId;
        if (idx := _.findTenantIndex(tenant_id)) {
            return idx;
        }
        const salt = deriveInitialTenantSalt(_.alloc, _.master_key, tenant_id)?;
        let tv = TenantVault.init(_.alloc, tenant_id, salt)?;
        errdefer tv.deinit(_.alloc);
        _.tenants.push(tv) catch return SecretsError.OutOfMemory;
        return _.tenants.items.len - 1;
    }

    fn findSecretIndex(tenant_id: []const u8, name: []const u8): usize? {
        let i: usize = 0;
        while (i < _.secrets.items.len) {
            const s = _.secrets.items[i];
            if (std.mem.eql(u8, s.tenant_id, tenant_id) && std.mem.eql(u8, s.name, name)) {
                return i;
            }
            i += 1;
        }
        return null;
    }

    fn isTokenRevoked(tenant_id: []const u8, token_id: []const u8): bool {
        let i: usize = 0;
        while (i < _.revoked_tokens.items.len) {
            const r = _.revoked_tokens.items[i];
            if (std.mem.eql(u8, r.tenant_id, tenant_id) && std.mem.eql(u8, r.token_id, token_id)) {
                return true;
            }
            i += 1;
        }
        return false;
    }

    fn encryptVersionRecord(
        *_,
        tenant_idx: usize,
        tenant_id: []const u8,
        secret_name: []const u8,
        version: u32,
        plaintext: []const u8,
        now_ms: u64,
    ): SecretVersionRecord! {
        let dek = deriveTenantDek(_.alloc, _.master_key, &_.tenants.items[tenant_idx].tenant_salt, tenant_id)?;
        defer std.crypto.secureZero(u8, &dek);

        const ctr = _.tenants.items[tenant_idx].nonce_counter;
        _.tenants.items[tenant_idx].nonce_counter = ctr + 1;

        const nonce = deriveUniqueNonce(_.alloc, dek, ctr, version, secret_name)?;
        let aad = buildAadAlloc(_.alloc, tenant_id, secret_name, version)?;
        defer aad.deinit();

        const ct = unsafe { _.alloc.alloc(u8, plaintext.len) } catch return SecretsError.OutOfMemory;
        errdefer zeroAndFreeSlice(_.alloc, ct);

        let tag: [TAG_LEN]u8 = undefined;
        std.crypto.aead.chacha_poly.ChaCha20Poly1305.encrypt(ct, &tag, plaintext, aad.asSlice(), nonce, dek);

        return SecretVersionRecord {
            version: version,
            nonce: nonce,
            tag: tag,
            ciphertext: ct,
            created_at_ms: now_ms,
            retire_at_ms: 0,
        };
    }

    fn decryptVersionRecord(
        out_alloc: std.mem.Allocator,
        tenant_idx: usize,
        tenant_id: []const u8,
        secret_name: []const u8,
        rec: SecretVersionRecord,
    ): DecryptedSecret! {
        let dek = deriveTenantDek(_.alloc, _.master_key, &_.tenants.items[tenant_idx].tenant_salt, tenant_id)?;
        defer std.crypto.secureZero(u8, &dek);

        let aad = buildAadAlloc(_.alloc, tenant_id, secret_name, rec.version)?;
        defer aad.deinit();

        const pt = unsafe { out_alloc.alloc(u8, rec.ciphertext.len) } catch return SecretsError.OutOfMemory;
        errdefer zeroAndFreeSlice(out_alloc, pt);

        std.crypto.aead.chacha_poly.ChaCha20Poly1305.decrypt(
            pt,
            rec.ciphertext,
            rec.tag,
            aad.asSlice(),
            rec.nonce,
            dek,
        ) catch {
            return SecretsError.DecryptionFailed;
        };

        return DecryptedSecret {
            alloc: out_alloc,
            version: rec.version,
            created_at_ms: rec.created_at_ms,
            retire_at_ms: rec.retire_at_ms,
            plaintext: pt,
        };
    }

    // ------------------------------------------------------------------------
    // 5.2 Secret Lifecycle & Zero-Downtime Dual-Version Rotation
    // ------------------------------------------------------------------------

    pub fn putSecret(
        *_,
        tenant_id: []const u8,
        name: []const u8,
        plaintext: []const u8,
        now_ms: u64,
    ): SecretVersionMeta! {
        if (tenant_id.len == 0) return SecretsError.EmptyTenantId;
        if (name.len == 0) return SecretsError.EmptySecretName;
        if (plaintext.len == 0) return SecretsError.EmptySecretValue;

        if (_.findSecretIndex(tenant_id, name) != null) {
            return SecretsError.SecretAlreadyExists;
        }

        const tenant_idx = _.ensureTenantIndex(tenant_id)?;
        let entry = SecretEntry.init(_.alloc, tenant_id, name, 1)?;
        errdefer entry.deinit(_.alloc);

        let rec = _.encryptVersionRecord(tenant_idx, tenant_id, name, 1, plaintext, now_ms)?;
        errdefer rec.deinit(_.alloc);

        const ct_len = rec.ciphertext.len;
        entry.versions.push(rec) catch return SecretsError.OutOfMemory;
        _.secrets.push(entry) catch return SecretsError.OutOfMemory;

        return SecretVersionMeta {
            version: 1,
            created_at_ms: now_ms,
            retire_at_ms: 0,
            ciphertext_len: ct_len,
        };
    }

    pub fn rotateSecret(
        *_,
        tenant_id: []const u8,
        name: []const u8,
        new_plaintext: []const u8,
        now_ms: u64,
        grace_window_ms: u64,
    ): RotateResult! {
        if (tenant_id.len == 0) return SecretsError.EmptyTenantId;
        if (name.len == 0) return SecretsError.EmptySecretName;
        if (new_plaintext.len == 0) return SecretsError.EmptySecretValue;

        const sec_idx = _.findSecretIndex(tenant_id, name) orelse return SecretsError.SecretNotFound;
        const tenant_idx = _.findTenantIndex(tenant_id) orelse return SecretsError.SecretNotFound;

        const effective_grace = if (grace_window_ms > 0) grace_window_ms else _.default_grace_window_ms;
        const prev_version = _.secrets.items[sec_idx].current_version;
        const next_version = prev_version + 1;
        const retire_at = now_ms +| effective_grace;

        let new_rec = _.encryptVersionRecord(tenant_idx, tenant_id, name, next_version, new_plaintext, now_ms)?;
        errdefer new_rec.deinit(_.alloc);

        _.secrets.items[sec_idx].versions.push(new_rec) catch return SecretsError.OutOfMemory;

        // Stamp grace window expiration on previous active version
        let i: usize = 0;
        let active_count: usize = 0;
        while (i < _.secrets.items[sec_idx].versions.items.len) {
            const v = _.secrets.items[sec_idx].versions.items[i].version;
            if (v == prev_version && _.secrets.items[sec_idx].versions.items[i].retire_at_ms == 0) {
                _.secrets.items[sec_idx].versions.items[i].retire_at_ms = retire_at;
            }
            if (!_.secrets.items[sec_idx].versions.items[i].isExpired(now_ms)) {
                active_count += 1;
            }
            i += 1;
        }
        _.secrets.items[sec_idx].current_version = next_version;

        return RotateResult {
            previous_version: prev_version,
            new_version: next_version,
            previous_retire_at_ms: retire_at,
            active_versions: active_count,
        };
    }

    pub fn getSecret(
        out_alloc: std.mem.Allocator,
        tenant_id: []const u8,
        name: []const u8,
        now_ms: u64,
    ): DecryptedSecret! {
        if (tenant_id.len == 0) return SecretsError.EmptyTenantId;
        if (name.len == 0) return SecretsError.EmptySecretName;

        const sec_idx = _.findSecretIndex(tenant_id, name) orelse return SecretsError.SecretNotFound;
        const cur_ver = _.secrets.items[sec_idx].current_version;
        return _.getSecretVersion(out_alloc, tenant_id, name, cur_ver, now_ms);
    }

    pub fn getSecretVersion(
        out_alloc: std.mem.Allocator,
        tenant_id: []const u8,
        name: []const u8,
        version: u32,
        now_ms: u64,
    ): DecryptedSecret! {
        if (tenant_id.len == 0) return SecretsError.EmptyTenantId;
        if (name.len == 0) return SecretsError.EmptySecretName;

        const sec_idx = _.findSecretIndex(tenant_id, name) orelse return SecretsError.SecretNotFound;
        const tenant_idx = _.findTenantIndex(tenant_id) orelse return SecretsError.SecretNotFound;

        let i: usize = 0;
        while (i < _.secrets.items[sec_idx].versions.items.len) {
            const rec = _.secrets.items[sec_idx].versions.items[i];
            if (rec.version == version) {
                if (rec.isExpired(now_ms)) {
                    return SecretsError.SecretVersionExpired;
                }
                return _.decryptVersionRecord(out_alloc, tenant_idx, tenant_id, name, rec);
            }
            i += 1;
        }
        return SecretsError.SecretVersionNotFound;
    }

    pub fn pruneExpiredVersions(*_, tenant_id: []const u8, now_ms: u64): PruneReport {
        let pruned: usize = 0;
        let bytes_zeroed: usize = 0;

        let si: usize = 0;
        while (si < _.secrets.items.len) {
            const match_tenant = tenant_id.len == 0 || std.mem.eql(u8, _.secrets.items[si].tenant_id, tenant_id);
            if (match_tenant) {
                let vi: usize = 0;
                while (vi < _.secrets.items[si].versions.items.len) {
                    const rec = _.secrets.items[si].versions.items[vi];
                    if (rec.version != _.secrets.items[si].current_version && rec.isExpired(now_ms)) {
                        bytes_zeroed += rec.ciphertext.len + NONCE_LEN + TAG_LEN;
                        if (removed := _.secrets.items[si].versions.orderedRemove(vi)) {
                            let mut_rem = removed;
                            mut_rem.deinit(_.alloc);
                        }
                        pruned += 1;
                    } else {
                        vi += 1;
                    }
                }
            }
            si += 1;
        }

        return PruneReport {
            expired_versions_pruned: pruned,
            bytes_zeroed: bytes_zeroed,
        };
    }

    pub fn deleteSecret(*_, tenant_id: []const u8, name: []const u8): void! {
        const sec_idx = _.findSecretIndex(tenant_id, name) orelse return SecretsError.SecretNotFound;
        if (removed := _.secrets.orderedRemove(sec_idx)) {
            let mut_rem = removed;
            mut_rem.deinit(_.alloc);
        }
    }

    pub fn getSecretMetadata(tenant_id: []const u8, name: []const u8, now_ms: u64): SecretMetadata! {
        const sec_idx = _.findSecretIndex(tenant_id, name) orelse return SecretsError.SecretNotFound;
        const entry = _.secrets.items[sec_idx];
        let active: usize = 0;
        let expired: usize = 0;
        let i: usize = 0;
        while (i < entry.versions.items.len) {
            if (entry.versions.items[i].isExpired(now_ms)) {
                expired += 1;
            } else {
                active += 1;
            }
            i += 1;
        }
        return SecretMetadata {
            current_version: entry.current_version,
            total_versions: entry.versions.items.len,
            active_versions: active,
            expired_versions: expired,
        };
    }

    pub fn tenantStats(tenant_id: []const u8): TenantStats {
        let sec_count: usize = 0;
        let ver_count: usize = 0;
        let i: usize = 0;
        while (i < _.secrets.items.len) {
            if (std.mem.eql(u8, _.secrets.items[i].tenant_id, tenant_id)) {
                sec_count += 1;
                ver_count += _.secrets.items[i].versions.items.len;
            }
            i += 1;
        }

        let rev_count: usize = 0;
        let r: usize = 0;
        while (r < _.revoked_tokens.items.len) {
            if (std.mem.eql(u8, _.revoked_tokens.items[r].tenant_id, tenant_id)) {
                rev_count += 1;
            }
            r += 1;
        }

        let epoch: u64 = 0;
        let nctr: u64 = 0;
        if (ti := _.findTenantIndex(tenant_id)) {
            epoch = _.tenants.items[ti].token_epoch;
            nctr = _.tenants.items[ti].nonce_counter;
        }

        return TenantStats {
            secret_count: sec_count,
            version_count: ver_count,
            revoked_token_count: rev_count,
            token_epoch: epoch,
            nonce_counter: nctr,
        };
    }

    // ------------------------------------------------------------------------
    // 5.3 Short-Lived Least-Privilege Capability Tokens
    // ------------------------------------------------------------------------

    pub fn issueScopedToken(
        *_,
        out_alloc: std.mem.Allocator,
        req: IssueTokenRequest,
    ): IssuedToken! {
        if (req.tenant_id.len == 0) return SecretsError.EmptyTenantId;
        if (req.subject_id.len == 0) return SecretsError.EmptySubjectId;
        if (req.scope_mask == 0) return SecretsError.InvalidScopeMask;

        const effective_ttl = if (req.ttl_ms > 0) req.ttl_ms else _.default_token_ttl_ms;
        if (effective_ttl == 0 || effective_ttl > _.max_token_ttl_ms) {
            return SecretsError.InvalidTtl;
        }

        const tenant_idx = _.ensureTenantIndex(req.tenant_id)?;
        const seq = _.tenants.items[tenant_idx].next_token_seq;
        _.tenants.items[tenant_idx].next_token_seq = seq + 1;
        const epoch = _.tenants.items[tenant_idx].token_epoch;
        const exp_ms = req.now_ms +| effective_ttl;

        let tok_key = deriveTenantTokenKey(
            _.alloc,
            _.master_key,
            &_.tenants.items[tenant_idx].tenant_salt,
            req.tenant_id,
        )?;
        defer std.crypto.secureZero(u8, &tok_key);

        // Deterministic compact token_id: "tk_" + 16 hex chars of HMAC(tok_key, seq || now_ms || subject_id)
        let id_mac: [MAC_LEN]u8 = undefined;
        defer std.crypto.secureZero(u8, &id_mac);
        let id_h = std.crypto.auth.hmac.sha2.HmacSha256.init(&tok_key);
        let seq_bytes: [16]u8 = undefined;
        std.mem.writeInt(u64, seq_bytes[0..8], seq, .little);
        std.mem.writeInt(u64, seq_bytes[8..16], req.now_ms, .little);
        id_h.update(&seq_bytes);
        id_h.update(req.subject_id);
        id_h.final(&id_mac);

        let tid_hex: [16]u8 = undefined;
        hexEncode(&tid_hex, id_mac[0..8]);
        const token_id = unsafe { out_alloc.alloc(u8, 3 + 16) } catch return SecretsError.OutOfMemory;
        errdefer freeSlice(out_alloc, token_id);
        @memcpy(token_id[0..3], "tk_");
        @memcpy(token_id[3..19], &tid_hex);

        // Encode variable-length strings as hex to eliminate delimiter injection
        const tenant_hex = unsafe { _.alloc.alloc(u8, req.tenant_id.len * 2) } catch return SecretsError.OutOfMemory;
        defer freeSlice(_.alloc, tenant_hex);
        hexEncode(tenant_hex, req.tenant_id);

        const subject_hex = unsafe { _.alloc.alloc(u8, req.subject_id.len * 2) } catch return SecretsError.OutOfMemory;
        defer freeSlice(_.alloc, subject_hex);
        hexEncode(subject_hex, req.subject_id);

        let scope_buf: [16]u8 = undefined;
        const scope_hex = formatU64Hex(&scope_buf, req.scope_mask);
        let iat_buf: [16]u8 = undefined;
        const iat_hex = formatU64Hex(&iat_buf, req.now_ms);
        let exp_buf: [16]u8 = undefined;
        const exp_hex = formatU64Hex(&exp_buf, exp_ms);
        let epoch_buf: [16]u8 = undefined;
        const epoch_hex = formatU64Hex(&epoch_buf, epoch);

        const signing_len = TOKEN_PREFIX.len + 1 + token_id.len + 1 + tenant_hex.len + 1 +
            subject_hex.len + 1 + scope_hex.len + 1 + iat_hex.len + 1 + exp_hex.len + 1 + epoch_hex.len;
        const total_len = signing_len + 1 + (MAC_LEN * 2);

        let token_buf = unsafe { out_alloc.alloc(u8, total_len) } catch return SecretsError.OutOfMemory;
        errdefer zeroAndFreeSlice(out_alloc, token_buf);

        let p: usize = 0;
        @memcpy(token_buf[p..p + TOKEN_PREFIX.len], TOKEN_PREFIX);
        p += TOKEN_PREFIX.len;
        token_buf[p] = '.';
        p += 1;
        @memcpy(token_buf[p..p + token_id.len], token_id);
        p += token_id.len;
        token_buf[p] = '.';
        p += 1;
        @memcpy(token_buf[p..p + tenant_hex.len], tenant_hex);
        p += tenant_hex.len;
        token_buf[p] = '.';
        p += 1;
        @memcpy(token_buf[p..p + subject_hex.len], subject_hex);
        p += subject_hex.len;
        token_buf[p] = '.';
        p += 1;
        @memcpy(token_buf[p..p + scope_hex.len], scope_hex);
        p += scope_hex.len;
        token_buf[p] = '.';
        p += 1;
        @memcpy(token_buf[p..p + iat_hex.len], iat_hex);
        p += iat_hex.len;
        token_buf[p] = '.';
        p += 1;
        @memcpy(token_buf[p..p + exp_hex.len], exp_hex);
        p += exp_hex.len;
        token_buf[p] = '.';
        p += 1;
        @memcpy(token_buf[p..p + epoch_hex.len], epoch_hex);
        p += epoch_hex.len;

        let sig_mac: [MAC_LEN]u8 = undefined;
        defer std.crypto.secureZero(u8, &sig_mac);
        std.crypto.auth.hmac.sha2.HmacSha256.create(&sig_mac, token_buf[0..p], &tok_key);

        token_buf[p] = '.';
        p += 1;
        hexEncode(token_buf[p..p + (MAC_LEN * 2)], &sig_mac);

        const tenant_copy = dupSlice(out_alloc, req.tenant_id)?;
        errdefer freeSlice(out_alloc, tenant_copy);
        const subject_copy = dupSlice(out_alloc, req.subject_id)?;

        return IssuedToken {
            alloc: out_alloc,
            token: token_buf,
            token_id: token_id,
            tenant_id: tenant_copy,
            subject_id: subject_copy,
            scope_mask: req.scope_mask,
            iat_ms: req.now_ms,
            exp_ms: exp_ms,
            token_epoch: epoch,
        };
    }

    pub fn verifyScopedToken(
        out_alloc: std.mem.Allocator,
        token: []const u8,
        expected_tenant_id: []const u8,
        required_scope_mask: u64,
        now_ms: u64,
    ): VerifiedTokenClaims! {
        // Split into exactly 9 dot-delimited segments
        let segs: [9][]const u8 = undefined;
        let seg_count: usize = 0;
        let start: usize = 0;
        let last_dot: usize = 0;
        let i: usize = 0;
        while (i <= token.len) {
            if (i == token.len || token[i] == '.') {
                if (seg_count >= 9) return SecretsError.InvalidTokenFormat;
                segs[seg_count] = token[start..i];
                if (i < token.len) last_dot = i;
                seg_count += 1;
                start = i + 1;
            }
            i += 1;
        }
        if (seg_count != 9) return SecretsError.InvalidTokenFormat;
        if (!std.mem.eql(u8, segs[0], TOKEN_PREFIX)) return SecretsError.InvalidTokenFormat;
        if (segs[1].len == 0 || segs[8].len != (MAC_LEN * 2)) return SecretsError.InvalidTokenFormat;

        let decoded_tenant_buf = hexDecodeAlloc(_.alloc, segs[2])?;
        defer decoded_tenant_buf.deinit();
        const decoded_tenant = decoded_tenant_buf.asSlice();
        if (decoded_tenant.len == 0) return SecretsError.InvalidTokenFormat;

        let decoded_subject_buf = hexDecodeAlloc(_.alloc, segs[3])?;
        defer decoded_subject_buf.deinit();
        const decoded_subject = decoded_subject_buf.asSlice();
        if (decoded_subject.len == 0) return SecretsError.InvalidTokenFormat;

        const scope_mask = parseU64Hex(segs[4])?;
        const iat_ms = parseU64Hex(segs[5])?;
        const exp_ms = parseU64Hex(segs[6])?;
        const token_epoch = parseU64Hex(segs[7])?;

        // 1. Tenant binding check
        if (expected_tenant_id.len > 0 && !std.mem.eql(u8, decoded_tenant, expected_tenant_id)) {
            return SecretsError.TenantMismatch;
        }

        // 2. Signature verification (branchless constant-time HMAC-SHA256)
        const tenant_idx = _.findTenantIndex(decoded_tenant) orelse return SecretsError.InvalidTokenSignature;
        let tok_key = deriveTenantTokenKey(
            _.alloc,
            _.master_key,
            &_.tenants.items[tenant_idx].tenant_salt,
            decoded_tenant,
        )?;
        defer std.crypto.secureZero(u8, &tok_key);

        let expected_mac: [MAC_LEN]u8 = undefined;
        defer std.crypto.secureZero(u8, &expected_mac);
        std.crypto.auth.hmac.sha2.HmacSha256.create(&expected_mac, token[0..last_dot], &tok_key);

        let expected_hex: [MAC_LEN * 2]u8 = undefined;
        defer std.crypto.secureZero(u8, &expected_hex);
        hexEncode(&expected_hex, &expected_mac);

        if (!constantTimeEql(&expected_hex, segs[8])) {
            return SecretsError.InvalidTokenSignature;
        }

        // 3. Expiration check
        if (now_ms >= exp_ms) {
            return SecretsError.TokenExpired;
        }

        // 4. Revocation check (tenant-wide epoch + individual token_id list)
        if (token_epoch < _.tenants.items[tenant_idx].token_epoch) {
            return SecretsError.TokenRevoked;
        }
        if (_.isTokenRevoked(decoded_tenant, segs[1])) {
            return SecretsError.TokenRevoked;
        }

        // 5. Required capability scope bitmask check
        if ((scope_mask & required_scope_mask) != required_scope_mask) {
            return SecretsError.InsufficientScope;
        }

        const out_tid = dupSlice(out_alloc, segs[1])?;
        errdefer freeSlice(out_alloc, out_tid);
        const out_tenant = dupSlice(out_alloc, decoded_tenant)?;
        errdefer freeSlice(out_alloc, out_tenant);
        const out_subject = dupSlice(out_alloc, decoded_subject)?;

        return VerifiedTokenClaims {
            alloc: out_alloc,
            token_id: out_tid,
            tenant_id: out_tenant,
            subject_id: out_subject,
            scope_mask: scope_mask,
            iat_ms: iat_ms,
            exp_ms: exp_ms,
            token_epoch: token_epoch,
        };
    }

    pub fn revokeToken(
        *_,
        tenant_id: []const u8,
        token_id: []const u8,
        now_ms: u64,
    ): void! {
        if (tenant_id.len == 0) return SecretsError.EmptyTenantId;
        if (token_id.len == 0) return SecretsError.InvalidTokenFormat;
        if (_.isTokenRevoked(tenant_id, token_id)) return;

        let entry = RevokedTokenEntry.init(_.alloc, tenant_id, token_id, now_ms)?;
        errdefer entry.deinit(_.alloc);
        _.revoked_tokens.push(entry) catch return SecretsError.OutOfMemory;
    }

    pub fn revokeTenantTokens(*_, tenant_id: []const u8): u64! {
        const tenant_idx = _.ensureTenantIndex(tenant_id)?;
        _.tenants.items[tenant_idx].token_epoch += 1;
        const new_epoch = _.tenants.items[tenant_idx].token_epoch;

        // Compact per-token revocations for this tenant since epoch bump supersedes them
        let i: usize = 0;
        while (i < _.revoked_tokens.items.len) {
            if (std.mem.eql(u8, _.revoked_tokens.items[i].tenant_id, tenant_id)) {
                if (removed := _.revoked_tokens.orderedRemove(i)) {
                    let mut_rem = removed;
                    mut_rem.deinit(_.alloc);
                }
            } else {
                i += 1;
            }
        }
        return new_epoch;
    }

    // Convenience primitive: verify scoped token for SCOPE_SECRET_READ then decrypt secret.
    pub fn verifyAndGetSecret(
        out_alloc: std.mem.Allocator,
        token: []const u8,
        tenant_id: []const u8,
        secret_name: []const u8,
        now_ms: u64,
    ): DecryptedSecret! {
        let claims = _.verifyScopedToken(_.alloc, token, tenant_id, SCOPE_SECRET_READ, now_ms)?;
        defer claims.deinit();
        return _.getSecret(out_alloc, tenant_id, secret_name, now_ms);
    }

    // ------------------------------------------------------------------------
    // 5.4 RFC 8878 Zstd ("SEC1") Ciphertext-Only Tenant Vault Archive
    // ------------------------------------------------------------------------

    pub fn exportTenantArchive(
        out_alloc: std.mem.Allocator,
        tenant_id: []const u8,
    ): []u8! {
        if (tenant_id.len == 0) return SecretsError.EmptyTenantId;
        const tenant_idx = _.findTenantIndex(tenant_id) orelse return SecretsError.SecretNotFound;
        const tv = _.tenants.items[tenant_idx];

        let sec_count: usize = 0;
        let ver_count: usize = 0;
        let si: usize = 0;
        while (si < _.secrets.items.len) {
            if (std.mem.eql(u8, _.secrets.items[si].tenant_id, tenant_id)) {
                sec_count += 1;
                ver_count += _.secrets.items[si].versions.items.len;
            }
            si += 1;
        }
        if (sec_count > 0xffff || ver_count > 0xffff) {
            return SecretsError.InvalidArchive;
        }

        let rev_count: usize = 0;
        let ri: usize = 0;
        while (ri < _.revoked_tokens.items.len) {
            if (std.mem.eql(u8, _.revoked_tokens.items[ri].tenant_id, tenant_id)) {
                rev_count += 1;
            }
            ri += 1;
        }
        if (rev_count > 0xffff) {
            return SecretsError.InvalidArchive;
        }

        let w = BinWriter.init(_.alloc);
        defer w.deinit();

        // Vault header fields (public metadata + ciphertext envelopes only; zero plaintext)
        w.writeSlice(tenant_id)?;
        w.writeFixed(&tv.tenant_salt)?;
        w.writeU64(tv.nonce_counter)?;
        w.writeU64(tv.token_epoch)?;
        w.writeU64(tv.next_token_seq)?;
        w.writeU16(sec_count as u16)?;
        w.writeU16(ver_count as u16)?;
        w.writeU16(rev_count as u16)?;

        let s: usize = 0;
        while (s < _.secrets.items.len) {
            const entry = _.secrets.items[s];
            if (std.mem.eql(u8, entry.tenant_id, tenant_id)) {
                w.writeSlice(entry.name)?;
                w.writeU32(entry.current_version)?;
                w.writeU16(entry.versions.items.len as u16)?;

                let v: usize = 0;
                while (v < entry.versions.items.len) {
                    const rec = entry.versions.items[v];
                    w.writeU32(rec.version)?;
                    w.writeFixed(&rec.nonce)?;
                    w.writeFixed(&rec.tag)?;
                    w.writeU64(rec.created_at_ms)?;
                    w.writeU64(rec.retire_at_ms)?;
                    w.writeSlice(rec.ciphertext)?;
                    v += 1;
                }
            }
            s += 1;
        }

        let r: usize = 0;
        while (r < _.revoked_tokens.items.len) {
            const rev = _.revoked_tokens.items[r];
            if (std.mem.eql(u8, rev.tenant_id, tenant_id)) {
                w.writeSlice(rev.token_id)?;
                w.writeU64(rev.revoked_at_ms)?;
            }
            r += 1;
        }

        const raw = w.buf.items;
        if (raw.len > _.max_archive_bytes || raw.len > 0xffff_ffff) {
            return SecretsError.InvalidArchive;
        }

        const raw_hash = fnv1a64(raw);
        const compressed = zstdCompressWithLevel(_.alloc, raw, _.zstd_level, true) catch {
            return SecretsError.CompressionFailed;
        };
        defer {
            unsafe {
                _.alloc.free(compressed);
            }
        }

        if (compressed.len > 0xffff_ffff) {
            return SecretsError.CompressionFailed;
        }
        const comp_hash = fnv1a64(compressed);

        let frame = unsafe { out_alloc.alloc(u8, SEC_HEADER_SIZE + compressed.len) } catch {
            return SecretsError.OutOfMemory;
        };

        @memcpy(frame[0..4], SEC_MAGIC);
        frame[4] = SEC_VERSION;
        frame[5] = SEC_FLAG_ZSTD;
        frame[6] = 0;
        frame[7] = 0;
        std.mem.writeInt(u32, frame[8..12], raw.len as u32, .little);
        std.mem.writeInt(u32, frame[12..16], compressed.len as u32, .little);
        std.mem.writeInt(u16, frame[16..18], sec_count as u16, .little);
        std.mem.writeInt(u16, frame[18..20], ver_count as u16, .little);
        std.mem.writeInt(u64, frame[20..28], raw_hash, .little);
        std.mem.writeInt(u64, frame[28..36], comp_hash, .little);
        @memcpy(frame[SEC_HEADER_SIZE..], compressed);

        return frame;
    }

    pub fn importTenantArchive(*_, archive: []const u8): RestoreReport! {
        const hdr = inspectArchiveHeader(archive)?;
        if ((hdr.raw_size as usize) > _.max_archive_bytes) {
            return SecretsError.InvalidArchive;
        }

        const raw = zstdDecompress(_.alloc, archive[SEC_HEADER_SIZE..], _.max_archive_bytes) catch {
            return SecretsError.DecompressionFailed;
        };
        defer {
            unsafe {
                _.alloc.free(raw);
            }
        }

        if (raw.len != (hdr.raw_size as usize)) {
            return SecretsError.InvalidArchive;
        }
        if (fnv1a64(raw) != hdr.raw_fnv1a64) {
            return SecretsError.ChecksumMismatch;
        }

        let rd = BinReader.init(raw);
        const tenant_id = rd.readSlice()?;
        if (tenant_id.len == 0) return SecretsError.InvalidArchive;

        const salt_slice = rd.readFixed(SALT_LEN)?;
        let tenant_salt: [SALT_LEN]u8 = undefined;
        @memcpy(&tenant_salt, salt_slice);

        const nonce_counter = rd.readU64()?;
        const token_epoch = rd.readU64()?;
        const next_token_seq = rd.readU64()?;
        const sec_count = (rd.readU16()?) as usize;
        const ver_count_hdr = (rd.readU16()?) as usize;
        const rev_count = (rd.readU16()?) as usize;

        if (sec_count != (hdr.secret_count as usize) || ver_count_hdr != (hdr.version_count as usize)) {
            return SecretsError.InvalidArchive;
        }

        // Stage all decoded records before mutating broker state
        let staged_secrets = ManagedVec<SecretEntry>.init(_.alloc);
        errdefer {
            let si: usize = 0;
            while (si < staged_secrets.items.len) {
                staged_secrets.items[si].deinit(_.alloc);
                si += 1;
            }
            staged_secrets.deinit();
        }

        let staged_revs = ManagedVec<RevokedTokenEntry>.init(_.alloc);
        errdefer {
            let ri: usize = 0;
            while (ri < staged_revs.items.len) {
                staged_revs.items[ri].deinit(_.alloc);
                ri += 1;
            }
            staged_revs.deinit();
        }

        let total_vers: usize = 0;
        let s: usize = 0;
        while (s < sec_count) {
            const name = rd.readSlice()?;
            if (name.len == 0) return SecretsError.InvalidArchive;
            const cur_ver = rd.readU32()?;
            const v_cnt = (rd.readU16()?) as usize;

            let entry = SecretEntry.init(_.alloc, tenant_id, name, cur_ver)?;
            errdefer entry.deinit(_.alloc);

            let v: usize = 0;
            while (v < v_cnt) {
                const ver = rd.readU32()?;
                const nonce_slice = rd.readFixed(NONCE_LEN)?;
                const tag_slice = rd.readFixed(TAG_LEN)?;
                const created_at = rd.readU64()?;
                const retire_at = rd.readU64()?;
                const ct_slice = rd.readSlice()?;
                if (ct_slice.len == 0) return SecretsError.InvalidArchive;

                let nonce: [NONCE_LEN]u8 = undefined;
                @memcpy(&nonce, nonce_slice);
                let tag: [TAG_LEN]u8 = undefined;
                @memcpy(&tag, tag_slice);
                const ct = dupSlice(_.alloc, ct_slice)?;
                errdefer zeroAndFreeSlice(_.alloc, ct);

                const rec = SecretVersionRecord {
                    version: ver,
                    nonce: nonce,
                    tag: tag,
                    ciphertext: ct,
                    created_at_ms: created_at,
                    retire_at_ms: retire_at,
                };
                entry.versions.push(rec) catch return SecretsError.OutOfMemory;
                total_vers += 1;
                v += 1;
            }

            staged_secrets.push(entry) catch return SecretsError.OutOfMemory;
            s += 1;
        }

        if (total_vers != ver_count_hdr) {
            return SecretsError.InvalidArchive;
        }

        let r: usize = 0;
        while (r < rev_count) {
            const tkid = rd.readSlice()?;
            if (tkid.len == 0) return SecretsError.InvalidArchive;
            const rev_at = rd.readU64()?;
            let rev = RevokedTokenEntry.init(_.alloc, tenant_id, tkid, rev_at)?;
            errdefer rev.deinit(_.alloc);
            staged_revs.push(rev) catch return SecretsError.OutOfMemory;
            r += 1;
        }

        if (rd.pos != raw.len) return SecretsError.InvalidArchive;

        // Prepare tenant vault record
        let staged_vault = TenantVault.init(_.alloc, tenant_id, tenant_salt)?;
        errdefer staged_vault.deinit(_.alloc);
        staged_vault.nonce_counter = nonce_counter;
        staged_vault.token_epoch = token_epoch;
        staged_vault.next_token_seq = next_token_seq;

        // Pre-reserve capacities so commit is infallible
        _.tenants.ensureUnusedCapacity(1) catch return SecretsError.OutOfMemory;
        _.secrets.ensureUnusedCapacity(staged_secrets.items.len) catch return SecretsError.OutOfMemory;
        _.revoked_tokens.ensureUnusedCapacity(staged_revs.items.len) catch return SecretsError.OutOfMemory;

        // Atomic tenant-scoped replacement
        if (old_ti := _.findTenantIndex(tenant_id)) {
            if (old_tv := _.tenants.orderedRemove(old_ti)) {
                let mut_tv = old_tv;
                mut_tv.deinit(_.alloc);
            }
        }

        let rem_s: usize = 0;
        while (rem_s < _.secrets.items.len) {
            if (std.mem.eql(u8, _.secrets.items[rem_s].tenant_id, tenant_id)) {
                if (old_sec := _.secrets.orderedRemove(rem_s)) {
                    let mut_sec = old_sec;
                    mut_sec.deinit(_.alloc);
                }
            } else {
                rem_s += 1;
            }
        }

        let rem_r: usize = 0;
        while (rem_r < _.revoked_tokens.items.len) {
            if (std.mem.eql(u8, _.revoked_tokens.items[rem_r].tenant_id, tenant_id)) {
                if (old_rev := _.revoked_tokens.orderedRemove(rem_r)) {
                    let mut_rev = old_rev;
                    mut_rev.deinit(_.alloc);
                }
            } else {
                rem_r += 1;
            }
        }

        _.tenants.appendAssumeCapacity(staged_vault);

        let cs: usize = 0;
        while (cs < staged_secrets.items.len) {
            _.secrets.appendAssumeCapacity(staged_secrets.items[cs]);
            cs += 1;
        }
        staged_secrets.clear();
        staged_secrets.deinit();

        let cr: usize = 0;
        while (cr < staged_revs.items.len) {
            _.revoked_tokens.appendAssumeCapacity(staged_revs.items[cr]);
            cr += 1;
        }
        staged_revs.clear();
        staged_revs.deinit();

        return RestoreReport {
            secrets_restored: sec_count,
            versions_restored: total_vers,
            revoked_tokens_restored: rev_count,
            raw_size: raw.len,
            compressed_size: hdr.compressed_size as usize,
            compression_ratio_bps: hdr.compressionRatioBps(),
        };
    }
}
