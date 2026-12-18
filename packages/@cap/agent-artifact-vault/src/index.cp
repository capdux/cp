// @cap/agent-artifact-vault — Pure-CP, zero-FFI multi-tenant AI Agent content-addressed
// artifact vault, multipart streaming upload, byte-range reader, HMAC-SHA256 pre-signed
// access tokens, and RFC 8878 Zstd ("AVT1") cold archive.
//
// Architecture:
//   1. SHA-256 Content-Addressed Storage (CAS) & Auto RFC 8878 Zstd Compression:
//      - All binary payloads (code patches, PDF/HTML reports, screenshots, TTS audio,
//        logs, IM attachments) are content-addressed by lowercase 64-char SHA-256 hex.
//      - Identical content across objects or tenants shares a single ref-counted Blob
//        record, tracking exact logical vs. unique raw vs. stored bytes.
//      - Auto compression mode runs RFC 8878 Zstd (`cap:pack`) when payload size meets
//        the threshold and persists Zstd only if savings >= `compression_min_savings_bytes`;
//        incompressible payloads (JPEG/MP3/ZIP) remain `StorageEncoding.Raw`.
//   2. Hard Multi-Tenant Quotas, Immutability, TTL Lifecycle & Refcount GC:
//      - Enforces strict per-tenant byte and object caps (`TenantQuotaExceeded`),
//        per-object max size (`ObjectTooLarge`), and strict tenant namespace isolation.
//      - Supports `immutable` WORM protection against overwrite or manual deletion
//        (`ArtifactImmutable`), arbitrary `tags`, TTL expiration scanning (`sweepExpired`),
//        and explicit zero-refcount Blob garbage collection (`gcUnreferencedBlobs`).
//   3. Multipart Streaming Upload & Byte-Range Reads:
//      - `beginMultipart` -> `uploadPart` (out-of-order & part overwrite safe) ->
//        `completeMultipart` / `abortMultipart`.
//      - `readRange(tenant_id, artifact_id, offset, len, now_ms)` slices `Raw` blobs
//        without whole-payload allocation and cleanly extracts exact byte ranges from
//        `Zstd` blobs with strict bounds validation (`InvalidByteRange`).
//   4. HMAC-SHA256 Pre-Signed Time-Limited Access Tokens:
//      - `signAccessToken` / `verifyAccessToken` bind `(tenant_id, artifact_id,
//        permission, expires_at_ms, nonce)` using `std.crypto.auth.hmac.sha2.HmacSha256`
//        and constant-time comparison to defeat forgery, replay after expiry,
//        cross-tenant escalation, and privilege escalation.
//      - Signing secret memory is wiped via `std.crypto.secureZero` on rotation/deinit.
//   5. RFC 8878 Zstd ("AVT1") Cold Archive & Lossless Restore:
//      - 36-byte dual FNV-1a64 self-verifying `"AVT1"` frame compressed via `cap:pack`,
//        supporting full and single-tenant export, single-bit tamper detection
//        (`ChecksumMismatch`), and atomic cross-instance cold restore.
//
// Zero external C/FFI deps, deterministic `~init()` / `deinit()` RAII.

const std = @import("std");
import { zstdCompressWithLevel, zstdDecompress } from "cap:pack";

pub const AVT_MAGIC: []const u8 = "AVT1";
pub const AVT_VERSION: u8 = 1;
pub const AVT_HEADER_SIZE: usize = 36;
pub const AVT_FLAG_ZSTD: u8 = 1;

pub const TOKEN_PREFIX: []const u8 = "avt1";

pub const DEFAULT_ZSTD_LEVEL: i32 = 3;
pub const DEFAULT_COMPRESSION_MIN_BYTES: usize = 256;
pub const DEFAULT_COMPRESSION_MIN_SAVINGS_BYTES: usize = 16;
pub const DEFAULT_MAX_TENANTS: usize = 4_096;
pub const DEFAULT_MAX_TENANT_BYTES: u64 = 128 * 1024 * 1024;
pub const DEFAULT_MAX_TENANT_OBJECTS: usize = 8_192;
pub const DEFAULT_MAX_OBJECT_BYTES: usize = 32 * 1024 * 1024;
pub const DEFAULT_MAX_BLOBS: usize = 65_536;
pub const DEFAULT_MAX_TAGS_PER_ARTIFACT: usize = 32;
pub const DEFAULT_MAX_ACTIVE_UPLOADS: usize = 1_024;
pub const DEFAULT_MAX_PARTS_PER_UPLOAD: usize = 1_024;
pub const DEFAULT_MAX_ARCHIVE_BYTES: usize = 64 * 1024 * 1024;
pub const DEFAULT_TOKEN_TTL_MS: i64 = 300_000;
pub const DEFAULT_MAX_TOKEN_TTL_MS: i64 = 86_400_000;
pub const DEFAULT_SIGNING_SECRET: []const u8 = "cap-agent-artifact-vault-default-signing-key-v1";

const FNV_OFFSET_BASIS: u64 = 0xcbf29ce484222325;
const FNV_PRIME: u64 = 0x100000001b3;

// ============================================================================
// 1. Errors, Enums & Public Data Structures
// ============================================================================

pub err ArtifactVaultError {
    OutOfMemory,
    InvalidConfig,
    EmptyTenantId,
    EmptyArtifactId,
    EmptyContentType,
    EmptyTag,
    EmptyUploadId,
    EmptySigningSecret,
    EmptyToken,
    InvalidQuota,
    InvalidTtl,
    InvalidPartNumber,
    InvalidByteRange,
    InvalidPermission,
    InvalidTokenFormat,
    TenantNotFound,
    TenantCapacityExceeded,
    TenantQuotaExceeded,
    ArtifactNotFound,
    ArtifactAlreadyExists,
    ArtifactImmutable,
    ArtifactExpired,
    ObjectTooLarge,
    TooManyTags,
    BlobNotFound,
    BlobCapacityExceeded,
    BlobCorrupted,
    UploadNotFound,
    UploadCapacityExceeded,
    UploadPartLimitExceeded,
    UploadEmpty,
    UploadTenantMismatch,
    InvalidTokenSignature,
    TokenExpired,
    TokenTenantMismatch,
    TokenArtifactMismatch,
    TokenPermissionDenied,
    ArchiveTooSmall,
    ArchiveTooLarge,
    InvalidArchiveMagic,
    UnsupportedArchiveVersion,
    ChecksumMismatch,
    CorruptedArchive,
    CompressionFailed,
    DecompressionFailed,
}

pub enum StorageEncoding: u8 {
    Raw = 0,
    Zstd = 1,
}

pub enum CompressionMode: u8 {
    Auto = 0,
    AlwaysZstd = 1,
    Disabled = 2,
}

pub enum AccessPermission: u8 {
    Read = 1,
    Write = 2,
    Delete = 4,
    ReadWrite = 3,
    Full = 7,
}

pub struct VaultConfig {
    default_max_tenant_bytes: u64 = DEFAULT_MAX_TENANT_BYTES,
    default_max_tenant_objects: usize = DEFAULT_MAX_TENANT_OBJECTS,
    max_tenants: usize = DEFAULT_MAX_TENANTS,
    max_object_bytes: usize = DEFAULT_MAX_OBJECT_BYTES,
    max_blobs: usize = DEFAULT_MAX_BLOBS,
    max_tags_per_artifact: usize = DEFAULT_MAX_TAGS_PER_ARTIFACT,
    max_active_uploads: usize = DEFAULT_MAX_ACTIVE_UPLOADS,
    max_parts_per_upload: usize = DEFAULT_MAX_PARTS_PER_UPLOAD,
    compression_min_bytes: usize = DEFAULT_COMPRESSION_MIN_BYTES,
    compression_min_savings_bytes: usize = DEFAULT_COMPRESSION_MIN_SAVINGS_BYTES,
    zstd_level: i32 = DEFAULT_ZSTD_LEVEL,
    max_archive_bytes: usize = DEFAULT_MAX_ARCHIVE_BYTES,
    max_token_ttl_ms: i64 = DEFAULT_MAX_TOKEN_TTL_MS,
    auto_gc: bool = false,
    signing_secret: []const u8 = DEFAULT_SIGNING_SECRET,

    pub fn validate(): void! {
        if (_.default_max_tenant_bytes == 0 || _.default_max_tenant_objects == 0) {
            return ArtifactVaultError.InvalidConfig;
        }
        if (_.max_tenants == 0 || _.max_object_bytes == 0 || _.max_blobs == 0) {
            return ArtifactVaultError.InvalidConfig;
        }
        if (_.max_tags_per_artifact == 0 || _.max_active_uploads == 0 || _.max_parts_per_upload == 0) {
            return ArtifactVaultError.InvalidConfig;
        }
        if (_.max_archive_bytes < AVT_HEADER_SIZE) {
            return ArtifactVaultError.InvalidConfig;
        }
        if (_.max_token_ttl_ms <= 0) {
            return ArtifactVaultError.InvalidConfig;
        }
        if (_.zstd_level < 1 || _.zstd_level > 22) {
            return ArtifactVaultError.InvalidConfig;
        }
        if (_.signing_secret.len == 0) {
            return ArtifactVaultError.EmptySigningSecret;
        }
    }
}

pub struct TenantQuotaInput {
    tenant_id: []const u8,
    max_bytes: u64,
    max_objects: usize,
}

pub struct TenantUsageReport {
    alloc: std.mem.Allocator,
    tenant_id: []u8,
    max_bytes: u64,
    max_objects: usize,
    used_logical_bytes: u64,
    object_count: usize,
    immutable_count: usize,
    active_uploads: usize,
    freed: bool = false,

    pub fn deinit(*_) {
        if (_.freed) return;
        _.freed = true;
        if (_.tenant_id.len > 0) {
            _.alloc.free(_.tenant_id);
        }
        _.tenant_id = &.{};
    }

    ~init() {
        _.deinit();
    }
}

pub struct PutArtifactInput {
    tenant_id: []const u8,
    artifact_id: []const u8 = "",
    filename: []const u8 = "",
    content_type: []const u8 = "application/octet-stream",
    payload: []const u8,
    tags: []const []const u8 = &.{},
    metadata_json: []const u8 = "{}",
    ttl_ms: i64 = 0,
    immutable: bool = false,
    overwrite: bool = false,
    compression_mode: CompressionMode = .Auto,
    now_ms: i64 = 0,
}

pub struct ArtifactMetaView {
    alloc: std.mem.Allocator,
    tenant_id: []u8,
    artifact_id: []u8,
    sha256_hex: [64]u8,
    filename: []u8,
    content_type: []u8,
    metadata_json: []u8,
    tags: [][]u8,
    raw_size: u64,
    stored_size: u64,
    encoding: StorageEncoding,
    version: u32,
    immutable: bool,
    created_at_ms: i64,
    updated_at_ms: i64,
    expires_at_ms: i64,
    deduplicated: bool,
    blob_ref_count: u32,
    freed: bool = false,

    pub fn deinit(*_) {
        if (_.freed) return;
        _.freed = true;
        if (_.tenant_id.len > 0) _.alloc.free(_.tenant_id);
        if (_.artifact_id.len > 0) _.alloc.free(_.artifact_id);
        if (_.filename.len > 0) _.alloc.free(_.filename);
        if (_.content_type.len > 0) _.alloc.free(_.content_type);
        if (_.metadata_json.len > 0) _.alloc.free(_.metadata_json);
        let i: usize = 0;
        while (i < _.tags.len) {
            if (_.tags[i].len > 0) _.alloc.free(_.tags[i]);
            i += 1;
        }
        if (_.tags.len > 0) _.alloc.free(_.tags);
        _.tenant_id = &.{};
        _.artifact_id = &.{};
        _.filename = &.{};
        _.content_type = &.{};
        _.metadata_json = &.{};
        _.tags = &.{};
    }

    ~init() {
        _.deinit();
    }
}

pub struct ArtifactMetaList {
    alloc: std.mem.Allocator,
    items: []ArtifactMetaView,
    freed: bool = false,

    pub fn deinit(*_) {
        if (_.freed) return;
        _.freed = true;
        let i: usize = 0;
        while (i < _.items.len) {
            _.items[i].deinit();
            i += 1;
        }
        if (_.items.len > 0) _.alloc.free(_.items);
        _.items = &.{};
    }

    ~init() {
        _.deinit();
    }
}

pub struct ArtifactPayload {
    alloc: std.mem.Allocator,
    meta: ArtifactMetaView,
    data: []u8,
    freed: bool = false,

    pub fn deinit(*_) {
        if (_.freed) return;
        _.freed = true;
        _.meta.deinit();
        if (_.data.len > 0) _.alloc.free(_.data);
        _.data = &.{};
    }

    ~init() {
        _.deinit();
    }
}

pub struct ByteRangeResult {
    alloc: std.mem.Allocator,
    tenant_id: []u8,
    artifact_id: []u8,
    sha256_hex: [64]u8,
    offset: u64,
    total_size: u64,
    encoding: StorageEncoding,
    data: []u8,
    freed: bool = false,

    pub fn deinit(*_) {
        if (_.freed) return;
        _.freed = true;
        if (_.tenant_id.len > 0) _.alloc.free(_.tenant_id);
        if (_.artifact_id.len > 0) _.alloc.free(_.artifact_id);
        if (_.data.len > 0) _.alloc.free(_.data);
        _.tenant_id = &.{};
        _.artifact_id = &.{};
        _.data = &.{};
    }

    ~init() {
        _.deinit();
    }
}

pub struct BeginMultipartInput {
    tenant_id: []const u8,
    artifact_id: []const u8 = "",
    filename: []const u8 = "",
    content_type: []const u8 = "application/octet-stream",
    tags: []const []const u8 = &.{},
    metadata_json: []const u8 = "{}",
    ttl_ms: i64 = 0,
    immutable: bool = false,
    overwrite: bool = false,
    compression_mode: CompressionMode = .Auto,
    now_ms: i64 = 0,
}

pub struct UploadPartInput {
    tenant_id: []const u8,
    upload_id: []const u8,
    part_number: u32,
    data: []const u8,
    now_ms: i64 = 0,
}

pub struct UploadPartReceipt {
    part_number: u32,
    part_size: u64,
    part_sha256_hex: [64]u8,
    total_parts: usize,
    total_staged_bytes: u64,
    replaced_existing: bool,
}

pub struct CompleteMultipartInput {
    tenant_id: []const u8,
    upload_id: []const u8,
    now_ms: i64 = 0,
}

pub struct MultipartSessionView {
    alloc: std.mem.Allocator,
    upload_id: []u8,
    tenant_id: []u8,
    artifact_id: []u8,
    part_count: usize,
    staged_bytes: u64,
    created_at_ms: i64,
    updated_at_ms: i64,
    freed: bool = false,

    pub fn deinit(*_) {
        if (_.freed) return;
        _.freed = true;
        if (_.upload_id.len > 0) _.alloc.free(_.upload_id);
        if (_.tenant_id.len > 0) _.alloc.free(_.tenant_id);
        if (_.artifact_id.len > 0) _.alloc.free(_.artifact_id);
        _.upload_id = &.{};
        _.tenant_id = &.{};
        _.artifact_id = &.{};
    }

    ~init() {
        _.deinit();
    }
}

pub struct SignTokenInput {
    tenant_id: []const u8,
    artifact_id: []const u8,
    permission: AccessPermission = .Read,
    ttl_ms: i64 = DEFAULT_TOKEN_TTL_MS,
    now_ms: i64 = 0,
}

pub struct VerifyTokenInput {
    token: []const u8,
    expected_tenant_id: []const u8 = "",
    expected_artifact_id: []const u8 = "",
    required_permission: AccessPermission = .Read,
    now_ms: i64 = 0,
}

pub struct AccessTokenClaims {
    alloc: std.mem.Allocator,
    tenant_id: []u8,
    artifact_id: []u8,
    permission: AccessPermission,
    expires_at_ms: i64,
    nonce: u64,
    freed: bool = false,

    pub fn deinit(*_) {
        if (_.freed) return;
        _.freed = true;
        if (_.tenant_id.len > 0) _.alloc.free(_.tenant_id);
        if (_.artifact_id.len > 0) _.alloc.free(_.artifact_id);
        _.tenant_id = &.{};
        _.artifact_id = &.{};
    }

    ~init() {
        _.deinit();
    }
}

pub struct SweepExpiredResult {
    expired_artifacts: u64 = 0,
    freed_logical_bytes: u64 = 0,
    skipped_immutable: u64 = 0,
}

pub struct GcResult {
    reclaimed_blobs: u64 = 0,
    reclaimed_stored_bytes: u64 = 0,
    reclaimed_raw_bytes: u64 = 0,
    live_blobs: u64 = 0,
}

pub struct VaultStats {
    total_tenants: usize = 0,
    total_artifacts: usize = 0,
    total_blobs: usize = 0,
    live_blobs: usize = 0,
    unreferenced_blobs: usize = 0,
    active_uploads: usize = 0,
    total_logical_bytes: u64 = 0,
    total_unique_raw_bytes: u64 = 0,
    total_stored_bytes: u64 = 0,
    dedup_saved_bytes: u64 = 0,
    compression_saved_bytes: u64 = 0,
    total_saved_bytes: u64 = 0,
    dedup_hits: u64 = 0,
    put_count: u64 = 0,
    get_count: u64 = 0,
    range_read_count: u64 = 0,
    delete_count: u64 = 0,
    multipart_completed: u64 = 0,
    multipart_aborted: u64 = 0,
    tokens_issued: u64 = 0,
    tokens_verified: u64 = 0,
    tokens_rejected: u64 = 0,
    expired_swept: u64 = 0,
    gc_blobs_reclaimed: u64 = 0,
}

pub struct ArchiveHeader {
    version: u8,
    flags: u8,
    raw_len: u64,
    compressed_len: u64,
    raw_checksum: u64,
    frame_checksum: u64,
}

pub struct ArchiveImportReport {
    tenants_imported: usize = 0,
    blobs_imported: usize = 0,
    artifacts_imported: usize = 0,
}

// ============================================================================
// 2. Standalone Crypto, Encoding & Hashing Utilities
// ============================================================================

const HEX_LOWER: []const u8 = "0123456789abcdef";

pub fn computeFnv1a64(data: []const u8): u64 {
    let h: u64 = FNV_OFFSET_BASIS;
    let i: usize = 0;
    while (i < data.len) {
        h ^= @as(u64, data[i]);
        h = h *% FNV_PRIME;
        i += 1;
    }
    return h;
}

pub fn computeSha256Hex(data: []const u8): [64]u8 {
    let digest: [32]u8 = undefined;
    std.crypto.hash.sha2.Sha256.hash(data, &digest, .{});
    let out: [64]u8 = undefined;
    let i: usize = 0;
    while (i < 32) {
        const b = digest[i];
        out[i * 2] = HEX_LOWER[b >> 4];
        out[i * 2 + 1] = HEX_LOWER[b & 0x0f];
        i += 1;
    }
    return out;
}

pub fn computeHmacSha256Hex(secret: []const u8, payload: []const u8): [64]u8 {
    let mac: [32]u8 = undefined;
    std.crypto.auth.hmac.sha2.HmacSha256.create(&mac, payload, secret);
    let out: [64]u8 = undefined;
    let i: usize = 0;
    while (i < 32) {
        const b = mac[i];
        out[i * 2] = HEX_LOWER[b >> 4];
        out[i * 2 + 1] = HEX_LOWER[b & 0x0f];
        i += 1;
    }
    return out;
}

pub fn constantTimeEql(a: []const u8, b: []const u8): bool {
    if (a.len != b.len) return false;
    let diff: u8 = 0;
    let i: usize = 0;
    while (i < a.len) {
        diff |= a[i] ^ b[i];
        i += 1;
    }
    return diff == 0;
}

pub fn hasPermission(granted: AccessPermission, required: AccessPermission): bool {
    const g: u8 = @intFromEnum(granted);
    const r: u8 = @intFromEnum(required);
    return (g & r) == r;
}

fn permissionFromU8(v: u8): AccessPermission! {
    if (v == 1) return .Read;
    if (v == 2) return .Write;
    if (v == 3) return .ReadWrite;
    if (v == 4) return .Delete;
    if (v == 7) return .Full;
    return ArtifactVaultError.InvalidPermission;
}

fn encodingFromU8(v: u8): StorageEncoding! {
    if (v == 0) return .Raw;
    if (v == 1) return .Zstd;
    return ArtifactVaultError.CorruptedArchive;
}

fn hexNibble(c: u8): u8! {
    if (c >= '0' && c <= '9') return c - '0';
    if (c >= 'a' && c <= 'f') return 10 + (c - 'a');
    if (c >= 'A' && c <= 'F') return 10 + (c - 'A');
    return ArtifactVaultError.InvalidTokenFormat;
}

fn encodeHexAlloc(alloc: std.mem.Allocator, data: []const u8): []u8! {
    let out = alloc.alloc(u8, data.len * 2) catch return ArtifactVaultError.OutOfMemory;
    let i: usize = 0;
    while (i < data.len) {
        const b = data[i];
        out[i * 2] = HEX_LOWER[b >> 4];
        out[i * 2 + 1] = HEX_LOWER[b & 0x0f];
        i += 1;
    }
    return out;
}

fn decodeHexAlloc(alloc: std.mem.Allocator, hex_str: []const u8): []u8! {
    if ((hex_str.len & 1) != 0) return ArtifactVaultError.InvalidTokenFormat;
    const n = hex_str.len / 2;
    let out = alloc.alloc(u8, n) catch return ArtifactVaultError.OutOfMemory;
    errdefer alloc.free(out);
    let i: usize = 0;
    while (i < n) {
        const hi = hexNibble(hex_str[i * 2])?;
        const lo = hexNibble(hex_str[i * 2 + 1])?;
        out[i] = (hi << 4) | lo;
        i += 1;
    }
    return out;
}

fn dupSlice(alloc: std.mem.Allocator, src: []const u8): []u8! {
    if (src.len == 0) return &.{};
    const out = alloc.alloc(u8, src.len) catch return ArtifactVaultError.OutOfMemory;
    @memcpy(out, src);
    return out;
}

fn dupTags(alloc: std.mem.Allocator, src: []const []const u8, max_tags: usize): [][]u8! {
    if (src.len > max_tags) return ArtifactVaultError.TooManyTags;
    if (src.len == 0) return &.{};
    let out = alloc.alloc([]u8, src.len) catch return ArtifactVaultError.OutOfMemory;
    let copied: usize = 0;
    errdefer {
        let j: usize = 0;
        while (j < copied) {
            if (out[j].len > 0) alloc.free(out[j]);
            j += 1;
        }
        alloc.free(out);
    }
    while (copied < src.len) {
        if (src[copied].len == 0) return ArtifactVaultError.EmptyTag;
        out[copied] = dupSlice(alloc, src[copied])?;
        copied += 1;
    }
    return out;
}

fn cloneOwnedTags(alloc: std.mem.Allocator, src: []const []u8): [][]u8! {
    if (src.len == 0) return &.{};
    let out = alloc.alloc([]u8, src.len) catch return ArtifactVaultError.OutOfMemory;
    let copied: usize = 0;
    errdefer {
        let j: usize = 0;
        while (j < copied) {
            if (out[j].len > 0) alloc.free(out[j]);
            j += 1;
        }
        alloc.free(out);
    }
    while (copied < src.len) {
        out[copied] = dupSlice(alloc, src[copied])?;
        copied += 1;
    }
    return out;
}

fn freeOwnedTags(alloc: std.mem.Allocator, tags: [][]u8) {
    let i: usize = 0;
    while (i < tags.len) {
        if (tags[i].len > 0) alloc.free(tags[i]);
        i += 1;
    }
    if (tags.len > 0) alloc.free(tags);
}

fn writeU32Le(buf: *std.ArrayListUnmanaged(u8), alloc: std.mem.Allocator, v: u32): void! {
    let tmp: [4]u8 = undefined;
    std.mem.writeInt(u32, &tmp, v, .little);
    buf.appendSlice(alloc, &tmp) catch return ArtifactVaultError.OutOfMemory;
}

fn writeU64Le(buf: *std.ArrayListUnmanaged(u8), alloc: std.mem.Allocator, v: u64): void! {
    let tmp: [8]u8 = undefined;
    std.mem.writeInt(u64, &tmp, v, .little);
    buf.appendSlice(alloc, &tmp) catch return ArtifactVaultError.OutOfMemory;
}

fn writeI64Le(buf: *std.ArrayListUnmanaged(u8), alloc: std.mem.Allocator, v: i64): void! {
    let tmp: [8]u8 = undefined;
    std.mem.writeInt(i64, &tmp, v, .little);
    buf.appendSlice(alloc, &tmp) catch return ArtifactVaultError.OutOfMemory;
}

fn writeBytesLp(buf: *std.ArrayListUnmanaged(u8), alloc: std.mem.Allocator, data: []const u8): void! {
    writeU32Le(buf, alloc, @intCast(data.len))?;
    if (data.len > 0) {
        buf.appendSlice(alloc, data) catch return ArtifactVaultError.OutOfMemory;
    }
}

fn readU32LeAt(buf: []const u8, off: usize): u32 {
    return @as(u32, buf[off]) |
        (@as(u32, buf[off + 1]) << 8) |
        (@as(u32, buf[off + 2]) << 16) |
        (@as(u32, buf[off + 3]) << 24);
}

fn readU64LeAt(buf: []const u8, off: usize): u64 {
    return @as(u64, buf[off]) |
        (@as(u64, buf[off + 1]) << 8) |
        (@as(u64, buf[off + 2]) << 16) |
        (@as(u64, buf[off + 3]) << 24) |
        (@as(u64, buf[off + 4]) << 32) |
        (@as(u64, buf[off + 5]) << 40) |
        (@as(u64, buf[off + 6]) << 48) |
        (@as(u64, buf[off + 7]) << 56);
}

fn writeU32LeAt(buf: []u8, off: usize, v: u32) {
    buf[off] = @truncate(v);
    buf[off + 1] = @truncate(v >> 8);
    buf[off + 2] = @truncate(v >> 16);
    buf[off + 3] = @truncate(v >> 24);
}

fn writeU64LeAt(buf: []u8, off: usize, v: u64) {
    buf[off] = @truncate(v);
    buf[off + 1] = @truncate(v >> 8);
    buf[off + 2] = @truncate(v >> 16);
    buf[off + 3] = @truncate(v >> 24);
    buf[off + 4] = @truncate(v >> 32);
    buf[off + 5] = @truncate(v >> 40);
    buf[off + 6] = @truncate(v >> 48);
    buf[off + 7] = @truncate(v >> 56);
}

struct BinaryReader {
    data: []const u8,
    pos: usize = 0,

    fn readU8(*_): u8! {
        if (_.pos + 1 > _.data.len) return ArtifactVaultError.CorruptedArchive;
        const v = _.data[_.pos];
        _.pos += 1;
        return v;
    }

    fn readU32Le(*_): u32! {
        if (_.pos + 4 > _.data.len) return ArtifactVaultError.CorruptedArchive;
        const v = readU32LeAt(_.data, _.pos);
        _.pos += 4;
        return v;
    }

    fn readU64Le(*_): u64! {
        if (_.pos + 8 > _.data.len) return ArtifactVaultError.CorruptedArchive;
        const v = readU64LeAt(_.data, _.pos);
        _.pos += 8;
        return v;
    }

    fn readI64Le(*_): i64! {
        if (_.pos + 8 > _.data.len) return ArtifactVaultError.CorruptedArchive;
        const v: i64 = @bitCast(readU64LeAt(_.data, _.pos));
        _.pos += 8;
        return v;
    }

    fn readFixed64(*_): [64]u8! {
        if (_.pos + 64 > _.data.len) return ArtifactVaultError.CorruptedArchive;
        let out: [64]u8 = undefined;
        @memcpy(&out, _.data[_.pos .. _.pos + 64]);
        _.pos += 64;
        return out;
    }

    fn readSliceLp(*_): []const u8! {
        const len: usize = @intCast(_.readU32Le()?);
        if (_.pos + len > _.data.len) return ArtifactVaultError.CorruptedArchive;
        const s = _.data[_.pos .. _.pos + len];
        _.pos += len;
        return s;
    }
}

pub fn inspectArchiveHeader(archive: []const u8): ArchiveHeader! {
    if (archive.len < AVT_HEADER_SIZE) {
        return ArtifactVaultError.ArchiveTooSmall;
    }
    if (!std.mem.eql(u8, archive[0..4], AVT_MAGIC)) {
        return ArtifactVaultError.InvalidArchiveMagic;
    }
    const version = archive[4];
    if (version != AVT_VERSION) {
        return ArtifactVaultError.UnsupportedArchiveVersion;
    }
    const flags = archive[5];
    // 36-byte AVT1 header layout:
    //   [0..4]   magic "AVT1"
    //   [4]      version (1)
    //   [5]      flags (AVT_FLAG_ZSTD = 1)
    //   [6..8]   reserved (0)
    //   [8..12]  raw_len (u32 LE)
    //   [12..16] compressed_len (u32 LE)
    //   [16..24] raw_checksum (FNV-1a64 u64 LE)
    //   [24..32] frame_checksum (FNV-1a64 u64 LE over full frame with [24..32] zeroed)
    //   [32..36] artifact_count (u32 LE)
    const raw_len32 = readU32LeAt(archive, 8);
    const comp_len32 = readU32LeAt(archive, 12);
    const raw_checksum = readU64LeAt(archive, 16);
    const frame_checksum = readU64LeAt(archive, 24);
    return ArchiveHeader {
        version: version,
        flags: flags,
        raw_len: @as(u64, raw_len32),
        compressed_len: @as(u64, comp_len32),
        raw_checksum: raw_checksum,
        frame_checksum: frame_checksum,
    };
}

// ============================================================================
// 3. Internal Vault Storage Records
// ============================================================================

struct BlobRecord {
    sha256_hex: [64]u8,
    raw_size: u64,
    stored_size: u64,
    encoding: StorageEncoding,
    ref_count: u32,
    data: []u8,

    fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.data.len > 0) {
            alloc.free(_.data);
            _.data = &.{};
        }
    }
}

struct ArtifactRecord {
    artifact_id: []u8,
    sha256_hex: [64]u8,
    filename: []u8,
    content_type: []u8,
    metadata_json: []u8,
    tags: [][]u8,
    raw_size: u64,
    version: u32,
    immutable: bool,
    created_at_ms: i64,
    updated_at_ms: i64,
    expires_at_ms: i64,

    fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.artifact_id.len > 0) alloc.free(_.artifact_id);
        if (_.filename.len > 0) alloc.free(_.filename);
        if (_.content_type.len > 0) alloc.free(_.content_type);
        if (_.metadata_json.len > 0) alloc.free(_.metadata_json);
        freeOwnedTags(alloc, _.tags);
        _.artifact_id = &.{};
        _.filename = &.{};
        _.content_type = &.{};
        _.metadata_json = &.{};
        _.tags = &.{};
    }

    fn hasTag(tag: []const u8): bool {
        let i: usize = 0;
        while (i < _.tags.len) {
            if (std.mem.eql(u8, _.tags[i], tag)) return true;
            i += 1;
        }
        return false;
    }

    fn isExpired(now_ms: i64): bool {
        return _.expires_at_ms > 0 && now_ms >= _.expires_at_ms;
    }
}

struct TenantState {
    tenant_id: []u8,
    max_bytes: u64,
    max_objects: usize,
    used_logical_bytes: u64 = 0,
    artifacts: std.ArrayListUnmanaged(ArtifactRecord),

    fn deinit(*_, alloc: std.mem.Allocator) {
        let i: usize = 0;
        while (i < _.artifacts.items.len) {
            _.artifacts.items[i].deinit(alloc);
            i += 1;
        }
        _.artifacts.deinit(alloc);
        if (_.tenant_id.len > 0) {
            alloc.free(_.tenant_id);
            _.tenant_id = &.{};
        }
    }
}

struct UploadPart {
    part_number: u32,
    sha256_hex: [64]u8,
    data: []u8,

    fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.data.len > 0) {
            alloc.free(_.data);
            _.data = &.{};
        }
    }
}

struct MultipartUpload {
    upload_id: []u8,
    tenant_id: []u8,
    artifact_id: []u8,
    filename: []u8,
    content_type: []u8,
    metadata_json: []u8,
    tags: [][]u8,
    ttl_ms: i64,
    immutable: bool,
    overwrite: bool,
    compression_mode: CompressionMode,
    created_at_ms: i64,
    updated_at_ms: i64,
    staged_bytes: u64 = 0,
    parts: std.ArrayListUnmanaged(UploadPart),

    fn deinit(*_, alloc: std.mem.Allocator) {
        let i: usize = 0;
        while (i < _.parts.items.len) {
            _.parts.items[i].deinit(alloc);
            i += 1;
        }
        _.parts.deinit(alloc);
        if (_.upload_id.len > 0) alloc.free(_.upload_id);
        if (_.tenant_id.len > 0) alloc.free(_.tenant_id);
        if (_.artifact_id.len > 0) alloc.free(_.artifact_id);
        if (_.filename.len > 0) alloc.free(_.filename);
        if (_.content_type.len > 0) alloc.free(_.content_type);
        if (_.metadata_json.len > 0) alloc.free(_.metadata_json);
        freeOwnedTags(alloc, _.tags);
        _.upload_id = &.{};
        _.tenant_id = &.{};
        _.artifact_id = &.{};
        _.filename = &.{};
        _.content_type = &.{};
        _.metadata_json = &.{};
        _.tags = &.{};
    }
}

// ============================================================================
// 4. ArtifactVault Core Engine
// ============================================================================

pub struct ArtifactVault {
    alloc: std.mem.Allocator,
    config: VaultConfig,
    signing_secret: []u8,

    blobs: std.ArrayListUnmanaged(BlobRecord),
    tenants: std.ArrayListUnmanaged(TenantState),
    uploads: std.ArrayListUnmanaged(MultipartUpload),

    next_artifact_seq: u64 = 1,
    next_upload_seq: u64 = 1,
    next_token_nonce: u64 = 1,

    // Telemetry counters
    dedup_hits: u64 = 0,
    put_count: u64 = 0,
    get_count: u64 = 0,
    range_read_count: u64 = 0,
    delete_count: u64 = 0,
    multipart_completed: u64 = 0,
    multipart_aborted: u64 = 0,
    tokens_issued: u64 = 0,
    tokens_verified: u64 = 0,
    tokens_rejected: u64 = 0,
    expired_swept: u64 = 0,
    gc_blobs_reclaimed: u64 = 0,

    freed: bool = false,

    pub static fn init(alloc: std.mem.Allocator): ArtifactVault! {
        return ArtifactVault.initWithConfig(alloc, VaultConfig {});
    }

    pub static fn initWithConfig(alloc: std.mem.Allocator, config: VaultConfig): ArtifactVault! {
        config.validate()?;
        const secret_copy = dupSlice(alloc, config.signing_secret)?;
        return ArtifactVault {
            alloc: alloc,
            config: config,
            signing_secret: secret_copy,
            blobs: .empty,
            tenants: .empty,
            uploads: .empty,
            freed: false,
        };
    }

    pub fn deinit(*_) {
        if (_.freed) return;
        _.freed = true;
        _.clearAllInternal();
        _.blobs.deinit(_.alloc);
        _.tenants.deinit(_.alloc);
        _.uploads.deinit(_.alloc);
        if (_.signing_secret.len > 0) {
            std.crypto.secureZero(u8, _.signing_secret);
            _.alloc.free(_.signing_secret);
            _.signing_secret = &.{};
        }
    }

    ~init() {
        _.deinit();
    }

    fn clearAllInternal(*_) {
        let i: usize = 0;
        while (i < _.uploads.items.len) {
            _.uploads.items[i].deinit(_.alloc);
            i += 1;
        }
        _.uploads.clearRetainingCapacity();

        i = 0;
        while (i < _.tenants.items.len) {
            _.tenants.items[i].deinit(_.alloc);
            i += 1;
        }
        _.tenants.clearRetainingCapacity();

        i = 0;
        while (i < _.blobs.items.len) {
            _.blobs.items[i].deinit(_.alloc);
            i += 1;
        }
        _.blobs.clearRetainingCapacity();
    }

    pub fn rotateSigningSecret(*_, new_secret: []const u8): void! {
        if (new_secret.len == 0) return ArtifactVaultError.EmptySigningSecret;
        const copy = dupSlice(_.alloc, new_secret)?;
        if (_.signing_secret.len > 0) {
            std.crypto.secureZero(u8, _.signing_secret);
            _.alloc.free(_.signing_secret);
        }
        _.signing_secret = copy;
    }

    // ------------------------------------------------------------------------
    // 4.1 Internal Lookup Helpers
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
        if (tenant_id.len == 0) return ArtifactVaultError.EmptyTenantId;
        if (idx := _.findTenantIndex(tenant_id)) {
            return idx;
        }
        if (_.tenants.items.len >= _.config.max_tenants) {
            return ArtifactVaultError.TenantCapacityExceeded;
        }
        const id_copy = dupSlice(_.alloc, tenant_id)?;
        errdefer _.alloc.free(id_copy);
        _.tenants.append(_.alloc, TenantState {
            tenant_id: id_copy,
            max_bytes: _.config.default_max_tenant_bytes,
            max_objects: _.config.default_max_tenant_objects,
            used_logical_bytes: 0,
            artifacts: .empty,
        }) catch return ArtifactVaultError.OutOfMemory;
        return _.tenants.items.len - 1;
    }

    fn findBlobIndex(sha256_hex: *const [64]u8): usize? {
        let i: usize = 0;
        while (i < _.blobs.items.len) {
            if (std.mem.eql(u8, &_.blobs.items[i].sha256_hex, sha256_hex)) {
                return i;
            }
            i += 1;
        }
        return null;
    }

    fn findArtifactIndex(tenant_idx: usize, artifact_id: []const u8): usize? {
        const list = _.tenants.items[tenant_idx].artifacts.items;
        let i: usize = 0;
        while (i < list.len) {
            if (std.mem.eql(u8, list[i].artifact_id, artifact_id)) {
                return i;
            }
            i += 1;
        }
        return null;
    }

    fn findUploadIndex(upload_id: []const u8): usize? {
        let i: usize = 0;
        while (i < _.uploads.items.len) {
            if (std.mem.eql(u8, _.uploads.items[i].upload_id, upload_id)) {
                return i;
            }
            i += 1;
        }
        return null;
    }

    fn decrementBlobRef(*_, sha256_hex: *const [64]u8) {
        if (bidx := _.findBlobIndex(sha256_hex)) {
            if (_.blobs.items[bidx].ref_count > 0) {
                _.blobs.items[bidx].ref_count -= 1;
            }
            if (_.config.auto_gc && _.blobs.items[bidx].ref_count == 0) {
                let removed = _.blobs.swapRemove(bidx);
                removed.deinit(_.alloc);
                _.gc_blobs_reclaimed += 1;
            }
        }
    }

    // ------------------------------------------------------------------------
    // 4.2 Tenant Quota & Usage APIs
    // ------------------------------------------------------------------------

    pub fn setTenantQuota(*_, input: TenantQuotaInput): void! {
        if (input.tenant_id.len == 0) return ArtifactVaultError.EmptyTenantId;
        if (input.max_bytes == 0 || input.max_objects == 0) {
            return ArtifactVaultError.InvalidQuota;
        }
        const tidx = _.ensureTenantIndex(input.tenant_id)?;
        _.tenants.items[tidx].max_bytes = input.max_bytes;
        _.tenants.items[tidx].max_objects = input.max_objects;
    }

    pub fn getTenantUsage(out_alloc: std.mem.Allocator, tenant_id: []const u8): TenantUsageReport! {
        if (tenant_id.len == 0) return ArtifactVaultError.EmptyTenantId;
        const tidx = _.findTenantIndex(tenant_id) orelse return ArtifactVaultError.TenantNotFound;
        const t = &_.tenants.items[tidx];
        let imm_count: usize = 0;
        let i: usize = 0;
        while (i < t.artifacts.items.len) {
            if (t.artifacts.items[i].immutable) imm_count += 1;
            i += 1;
        }
        let active_up: usize = 0;
        i = 0;
        while (i < _.uploads.items.len) {
            if (std.mem.eql(u8, _.uploads.items[i].tenant_id, tenant_id)) active_up += 1;
            i += 1;
        }
        const tid_copy = dupSlice(out_alloc, t.tenant_id)?;
        return TenantUsageReport {
            alloc: out_alloc,
            tenant_id: tid_copy,
            max_bytes: t.max_bytes,
            max_objects: t.max_objects,
            used_logical_bytes: t.used_logical_bytes,
            object_count: t.artifacts.items.len,
            immutable_count: imm_count,
            active_uploads: active_up,
            freed: false,
        };
    }

    // ------------------------------------------------------------------------
    // 4.3 CAS Blob Storage & Auto RFC 8878 Zstd Compression
    // ------------------------------------------------------------------------

    fn acquireOrStoreBlob(
        *_,
        payload: []const u8,
        mode: CompressionMode,
    ): struct { blob_idx: usize, deduplicated: bool }! {
        const sha_hex = computeSha256Hex(payload);
        if (existing_idx := _.findBlobIndex(&sha_hex)) {
            _.blobs.items[existing_idx].ref_count += 1;
            _.dedup_hits += 1;
            return .{ .blob_idx = existing_idx, .deduplicated = true };
        }

        if (_.blobs.items.len >= _.config.max_blobs) {
            return ArtifactVaultError.BlobCapacityExceeded;
        }

        let stored_encoding: StorageEncoding = .Raw;
        let stored_buf = _.alloc.alloc(u8, 0) catch return ArtifactVaultError.OutOfMemory;

        const should_try_zstd = switch (mode) {
            .Disabled => false,
            .AlwaysZstd => payload.len > 0,
            .Auto => payload.len >= _.config.compression_min_bytes,
        };

        if (should_try_zstd) {
            const comp_opt = zstdCompressWithLevel(_.alloc, payload, _.config.zstd_level, true) catch null;
            if (comp := comp_opt) {
                const use_comp = switch (mode) {
                    .AlwaysZstd => true,
                    .Auto => comp.len + _.config.compression_min_savings_bytes <= payload.len,
                    .Disabled => false,
                };
                if (use_comp) {
                    stored_encoding = .Zstd;
                    stored_buf = comp;
                } else {
                    _.alloc.free(comp);
                }
            } else {
                if (mode == .AlwaysZstd) {
                    return ArtifactVaultError.CompressionFailed;
                }
            }
        }

        if (stored_encoding == .Raw && payload.len > 0) {
            stored_buf = dupSlice(_.alloc, payload)?;
        }
        errdefer {
            if (stored_buf.len > 0) _.alloc.free(stored_buf);
        }

        const stored_len: u64 = @intCast(stored_buf.len);
        _.blobs.append(_.alloc, BlobRecord {
            sha256_hex: sha_hex,
            raw_size: @intCast(payload.len),
            stored_size: stored_len,
            encoding: stored_encoding,
            ref_count: 1,
            data: stored_buf,
        }) catch return ArtifactVaultError.OutOfMemory;

        return .{ .blob_idx = _.blobs.items.len - 1, .deduplicated = false };
    }

    fn materializeBlobPayload(out_alloc: std.mem.Allocator, blob: *const BlobRecord): []u8! {
        if (blob.raw_size == 0) {
            return &.{};
        }
        let raw_buf: []u8 = undefined;
        if (blob.encoding == .Raw) {
            raw_buf = dupSlice(out_alloc, blob.data)?;
        } else {
            const max_out: usize = @intCast(blob.raw_size);
            raw_buf = zstdDecompress(out_alloc, blob.data, max_out + 64) catch {
                return ArtifactVaultError.DecompressionFailed;
            };
        }
        errdefer {
            if (raw_buf.len > 0) out_alloc.free(raw_buf);
        }

        const actual_sha = computeSha256Hex(raw_buf);
        if (!constantTimeEql(&actual_sha, &blob.sha256_hex)) {
            return ArtifactVaultError.BlobCorrupted;
        }
        return raw_buf;
    }

    fn buildMetaView(out_alloc: std.mem.Allocator,
        tenant_id: []const u8,
        rec: *const ArtifactRecord,
        blob: *const BlobRecord,
        deduplicated: bool,
    ): ArtifactMetaView! {
        const tid = dupSlice(out_alloc, tenant_id)?;
        errdefer if (tid.len > 0) out_alloc.free(tid);
        const aid = dupSlice(out_alloc, rec.artifact_id)?;
        errdefer if (aid.len > 0) out_alloc.free(aid);
        const fname = dupSlice(out_alloc, rec.filename)?;
        errdefer if (fname.len > 0) out_alloc.free(fname);
        const ctype = dupSlice(out_alloc, rec.content_type)?;
        errdefer if (ctype.len > 0) out_alloc.free(ctype);
        const mjson = dupSlice(out_alloc, rec.metadata_json)?;
        errdefer if (mjson.len > 0) out_alloc.free(mjson);
        const tags_copy = cloneOwnedTags(out_alloc, rec.tags)?;

        return ArtifactMetaView {
            alloc: out_alloc,
            tenant_id: tid,
            artifact_id: aid,
            sha256_hex: rec.sha256_hex,
            filename: fname,
            content_type: ctype,
            metadata_json: mjson,
            tags: tags_copy,
            raw_size: rec.raw_size,
            stored_size: blob.stored_size,
            encoding: blob.encoding,
            version: rec.version,
            immutable: rec.immutable,
            created_at_ms: rec.created_at_ms,
            updated_at_ms: rec.updated_at_ms,
            expires_at_ms: rec.expires_at_ms,
            deduplicated: deduplicated,
            blob_ref_count: blob.ref_count,
            freed: false,
        };
    }

    fn generateArtifactId(*_, sha256_hex: *const [64]u8): []u8! {
        const seq = _.next_artifact_seq;
        _.next_artifact_seq += 1;
        return std.fmt.allocPrint(_.alloc, "art_{d}_{s}", .{ seq, sha256_hex[0..12] }) catch {
            return ArtifactVaultError.OutOfMemory;
        };
    }

    // ------------------------------------------------------------------------
    // 4.4 Core Artifact CRUD & Byte-Range Read APIs
    // ------------------------------------------------------------------------

    pub fn putArtifact(*_, out_alloc: std.mem.Allocator, input: PutArtifactInput): ArtifactMetaView! {
        if (input.tenant_id.len == 0) return ArtifactVaultError.EmptyTenantId;
        if (input.content_type.len == 0) return ArtifactVaultError.EmptyContentType;
        if (input.ttl_ms < 0) return ArtifactVaultError.InvalidTtl;
        if (input.payload.len > _.config.max_object_bytes) {
            return ArtifactVaultError.ObjectTooLarge;
        }
        if (input.tags.len > _.config.max_tags_per_artifact) {
            return ArtifactVaultError.TooManyTags;
        }

        const tidx = _.ensureTenantIndex(input.tenant_id)?;
        const new_size: u64 = @intCast(input.payload.len);

        // Pre-compute SHA-256 to support deterministic auto-generated artifact_id
        const pre_sha = computeSha256Hex(input.payload);
        let owned_aid: []u8 = undefined;
        if (input.artifact_id.len > 0) {
            owned_aid = dupSlice(_.alloc, input.artifact_id)?;
        } else {
            owned_aid = _.generateArtifactId(&pre_sha)?;
        }
        errdefer if (owned_aid.len > 0) _.alloc.free(owned_aid);

        const existing_opt = _.findArtifactIndex(tidx, owned_aid);
        let old_size: u64 = 0;
        let next_version: u32 = 1;
        let created_ts: i64 = input.now_ms;

        if (eidx := existing_opt) {
            const existing = &_.tenants.items[tidx].artifacts.items[eidx];
            if (existing.immutable) {
                return ArtifactVaultError.ArtifactImmutable;
            }
            if (!input.overwrite) {
                return ArtifactVaultError.ArtifactAlreadyExists;
            }
            old_size = existing.raw_size;
            next_version = existing.version + 1;
            created_ts = existing.created_at_ms;
        }

        // Enforce strict per-tenant hard byte & object quotas before mutating blob pool
        const tenant = &_.tenants.items[tidx];
        const projected_objects = if (existing_opt != null) tenant.artifacts.items.len else tenant.artifacts.items.len + 1;
        if (projected_objects > tenant.max_objects) {
            return ArtifactVaultError.TenantQuotaExceeded;
        }
        const base_used = tenant.used_logical_bytes - old_size;
        if (base_used + new_size > tenant.max_bytes) {
            return ArtifactVaultError.TenantQuotaExceeded;
        }

        // Clone metadata fields upfront so no partial state on OOM
        const fname_copy = dupSlice(_.alloc, input.filename)?;
        errdefer if (fname_copy.len > 0) _.alloc.free(fname_copy);
        const ctype_copy = dupSlice(_.alloc, input.content_type)?;
        errdefer if (ctype_copy.len > 0) _.alloc.free(ctype_copy);
        const mjson_copy = dupSlice(_.alloc, input.metadata_json)?;
        errdefer if (mjson_copy.len > 0) _.alloc.free(mjson_copy);
        const tags_copy = dupTags(_.alloc, input.tags, _.config.max_tags_per_artifact)?;
        errdefer freeOwnedTags(_.alloc, tags_copy);

        // Acquire or store content-addressed blob
        const blob_res = _.acquireOrStoreBlob(input.payload, input.compression_mode)?;
        const blob_sha = _.blobs.items[blob_res.blob_idx].sha256_hex;

        const expires_at: i64 = if (input.ttl_ms > 0) input.now_ms + input.ttl_ms else 0;
        const new_rec = ArtifactRecord {
            artifact_id: owned_aid,
            sha256_hex: blob_sha,
            filename: fname_copy,
            content_type: ctype_copy,
            metadata_json: mjson_copy,
            tags: tags_copy,
            raw_size: new_size,
            version: next_version,
            immutable: input.immutable,
            created_at_ms: created_ts,
            updated_at_ms: input.now_ms,
            expires_at_ms: expires_at,
        };

        let stored_rec_idx: usize = 0;
        if (eidx := existing_opt) {
            const old_sha = _.tenants.items[tidx].artifacts.items[eidx].sha256_hex;
            _.tenants.items[tidx].artifacts.items[eidx].deinit(_.alloc);
            _.tenants.items[tidx].artifacts.items[eidx] = new_rec;
            _.tenants.items[tidx].used_logical_bytes = base_used + new_size;
            _.decrementBlobRef(&old_sha);
            stored_rec_idx = eidx;
        } else {
            _.tenants.items[tidx].artifacts.append(_.alloc, new_rec) catch {
                // Rollback blob ref_count on append OOM
                _.decrementBlobRef(&blob_sha);
                return ArtifactVaultError.OutOfMemory;
            };
            _.tenants.items[tidx].used_logical_bytes = base_used + new_size;
            stored_rec_idx = _.tenants.items[tidx].artifacts.items.len - 1;
        }

        _.put_count += 1;

        const final_bidx = _.findBlobIndex(&blob_sha) orelse return ArtifactVaultError.BlobNotFound;
        return _.buildMetaView(
            out_alloc,
            _.tenants.items[tidx].tenant_id,
            &_.tenants.items[tidx].artifacts.items[stored_rec_idx],
            &_.blobs.items[final_bidx],
            blob_res.deduplicated,
        );
    }

    pub fn headArtifact(out_alloc: std.mem.Allocator,
        tenant_id: []const u8,
        artifact_id: []const u8,
        now_ms: i64,
    ): ArtifactMetaView! {
        if (tenant_id.len == 0) return ArtifactVaultError.EmptyTenantId;
        if (artifact_id.len == 0) return ArtifactVaultError.EmptyArtifactId;
        const tidx = _.findTenantIndex(tenant_id) orelse return ArtifactVaultError.ArtifactNotFound;
        const aidx = _.findArtifactIndex(tidx, artifact_id) orelse return ArtifactVaultError.ArtifactNotFound;
        const rec = &_.tenants.items[tidx].artifacts.items[aidx];
        if (rec.isExpired(now_ms)) return ArtifactVaultError.ArtifactExpired;
        const bidx = _.findBlobIndex(&rec.sha256_hex) orelse return ArtifactVaultError.BlobNotFound;
        const view = _.buildMetaView(out_alloc, tenant_id, rec, &_.blobs.items[bidx], false)?;
        return view;
    }

    pub fn getArtifact(
        *_,
        out_alloc: std.mem.Allocator,
        tenant_id: []const u8,
        artifact_id: []const u8,
        now_ms: i64,
    ): ArtifactPayload! {
        if (tenant_id.len == 0) return ArtifactVaultError.EmptyTenantId;
        if (artifact_id.len == 0) return ArtifactVaultError.EmptyArtifactId;
        const tidx = _.findTenantIndex(tenant_id) orelse return ArtifactVaultError.ArtifactNotFound;
        const aidx = _.findArtifactIndex(tidx, artifact_id) orelse return ArtifactVaultError.ArtifactNotFound;
        const rec = &_.tenants.items[tidx].artifacts.items[aidx];
        if (rec.isExpired(now_ms)) return ArtifactVaultError.ArtifactExpired;
        const bidx = _.findBlobIndex(&rec.sha256_hex) orelse return ArtifactVaultError.BlobNotFound;
        const blob = &_.blobs.items[bidx];

        const data = _.materializeBlobPayload(out_alloc, blob)?;
        errdefer if (data.len > 0) out_alloc.free(data);
        _.get_count += 1;

        return ArtifactPayload {
            alloc: out_alloc,
            meta: _.buildMetaView(out_alloc, tenant_id, rec, blob, false)?,
            data: data,
            freed: false,
        };
    }

    pub fn readRange(
        *_,
        out_alloc: std.mem.Allocator,
        tenant_id: []const u8,
        artifact_id: []const u8,
        offset: u64,
        len: usize,
        now_ms: i64,
    ): ByteRangeResult! {
        if (tenant_id.len == 0) return ArtifactVaultError.EmptyTenantId;
        if (artifact_id.len == 0) return ArtifactVaultError.EmptyArtifactId;
        const tidx = _.findTenantIndex(tenant_id) orelse return ArtifactVaultError.ArtifactNotFound;
        const aidx = _.findArtifactIndex(tidx, artifact_id) orelse return ArtifactVaultError.ArtifactNotFound;
        const rec = &_.tenants.items[tidx].artifacts.items[aidx];
        if (rec.isExpired(now_ms)) return ArtifactVaultError.ArtifactExpired;
        const bidx = _.findBlobIndex(&rec.sha256_hex) orelse return ArtifactVaultError.BlobNotFound;
        const blob = &_.blobs.items[bidx];

        if (offset > blob.raw_size) return ArtifactVaultError.InvalidByteRange;
        const start: usize = @intCast(offset);
        const total: usize = @intCast(blob.raw_size);
        const avail = total - start;
        const actual_len = if (len > avail) avail else len;

        let slice_copy = out_alloc.alloc(u8, 0) catch return ArtifactVaultError.OutOfMemory;
        if (actual_len > 0) {
            if (blob.encoding == .Raw) {
                // Zero-whole-object allocation: slice directly from Raw blob storage
                slice_copy = dupSlice(out_alloc, blob.data[start .. start + actual_len])?;
            } else {
                const full = _.materializeBlobPayload(_.alloc, blob)?;
                defer if (full.len > 0) _.alloc.free(full);
                slice_copy = dupSlice(out_alloc, full[start .. start + actual_len])?;
            }
        }
        errdefer if (slice_copy.len > 0) out_alloc.free(slice_copy);

        const tid_copy = dupSlice(out_alloc, tenant_id)?;
        errdefer if (tid_copy.len > 0) out_alloc.free(tid_copy);
        const aid_copy = dupSlice(out_alloc, artifact_id)?;

        _.range_read_count += 1;
        return ByteRangeResult {
            alloc: out_alloc,
            tenant_id: tid_copy,
            artifact_id: aid_copy,
            sha256_hex: rec.sha256_hex,
            offset: offset,
            total_size: blob.raw_size,
            encoding: blob.encoding,
            data: slice_copy,
            freed: false,
        };
    }

    pub fn setArtifactImmutable(
        *_,
        tenant_id: []const u8,
        artifact_id: []const u8,
        immutable: bool,
    ): void! {
        if (tenant_id.len == 0) return ArtifactVaultError.EmptyTenantId;
        if (artifact_id.len == 0) return ArtifactVaultError.EmptyArtifactId;
        const tidx = _.findTenantIndex(tenant_id) orelse return ArtifactVaultError.ArtifactNotFound;
        const aidx = _.findArtifactIndex(tidx, artifact_id) orelse return ArtifactVaultError.ArtifactNotFound;
        let rec = &_.tenants.items[tidx].artifacts.items[aidx];
        if (rec.immutable && !immutable) {
            return ArtifactVaultError.ArtifactImmutable;
        }
        rec.immutable = immutable;
    }

    pub fn deleteArtifact(*_, tenant_id: []const u8, artifact_id: []const u8): void! {
        if (tenant_id.len == 0) return ArtifactVaultError.EmptyTenantId;
        if (artifact_id.len == 0) return ArtifactVaultError.EmptyArtifactId;
        const tidx = _.findTenantIndex(tenant_id) orelse return ArtifactVaultError.ArtifactNotFound;
        const aidx = _.findArtifactIndex(tidx, artifact_id) orelse return ArtifactVaultError.ArtifactNotFound;
        const rec = &_.tenants.items[tidx].artifacts.items[aidx];
        if (rec.immutable) {
            return ArtifactVaultError.ArtifactImmutable;
        }
        const sha_copy = rec.sha256_hex;
        const raw_sz = rec.raw_size;
        let removed = _.tenants.items[tidx].artifacts.swapRemove(aidx);
        removed.deinit(_.alloc);
        _.tenants.items[tidx].used_logical_bytes -= raw_sz;
        _.decrementBlobRef(&sha_copy);
        _.delete_count += 1;
    }

    pub fn listArtifactsByTenant(out_alloc: std.mem.Allocator,
        tenant_id: []const u8,
        tag_filter: []const u8,
        now_ms: i64,
    ): ArtifactMetaList! {
        if (tenant_id.len == 0) return ArtifactVaultError.EmptyTenantId;
        const tidx = _.findTenantIndex(tenant_id) orelse {
            return ArtifactMetaList {
                alloc: out_alloc,
                items: &.{},
                freed: false,
            };
        };

        let results: std.ArrayListUnmanaged(ArtifactMetaView) = .empty;
        errdefer {
            let k: usize = 0;
            while (k < results.items.len) {
                results.items[k].deinit();
                k += 1;
            }
            results.deinit(out_alloc);
        }

        const list = _.tenants.items[tidx].artifacts.items;
        let i: usize = 0;
        while (i < list.len) {
            const rec = &list[i];
            if (!rec.isExpired(now_ms)) {
                if (tag_filter.len == 0 || rec.hasTag(tag_filter)) {
                    const bidx = _.findBlobIndex(&rec.sha256_hex) orelse return ArtifactVaultError.BlobNotFound;
                    results.ensureUnusedCapacity(out_alloc, 1) catch return ArtifactVaultError.OutOfMemory;
                    results.appendAssumeCapacity(_.buildMetaView(out_alloc, tenant_id, rec, &_.blobs.items[bidx], false)?);
                }
            }
            i += 1;
        }

        const owned = results.toOwnedSlice(out_alloc) catch return ArtifactVaultError.OutOfMemory;
        return ArtifactMetaList {
            alloc: out_alloc,
            items: owned,
            freed: false,
        };
    }

    // ------------------------------------------------------------------------
    // 4.5 TTL Expiration Sweep & Refcount Garbage Collection
    // ------------------------------------------------------------------------

    pub fn sweepExpired(*_, now_ms: i64): SweepExpiredResult {
        let res = SweepExpiredResult {};
        let t: usize = 0;
        while (t < _.tenants.items.len) {
            let i: usize = 0;
            while (i < _.tenants.items[t].artifacts.items.len) {
                const rec = &_.tenants.items[t].artifacts.items[i];
                if (rec.isExpired(now_ms)) {
                    if (rec.immutable) {
                        res.skipped_immutable += 1;
                        i += 1;
                    } else {
                        const sha_copy = rec.sha256_hex;
                        const sz = rec.raw_size;
                        let removed = _.tenants.items[t].artifacts.swapRemove(i);
                        removed.deinit(_.alloc);
                        _.tenants.items[t].used_logical_bytes -= sz;
                        _.decrementBlobRef(&sha_copy);
                        res.expired_artifacts += 1;
                        res.freed_logical_bytes += sz;
                        _.expired_swept += 1;
                    }
                } else {
                    i += 1;
                }
            }
            t += 1;
        }
        return res;
    }

    pub fn gcUnreferencedBlobs(*_): GcResult {
        let res = GcResult {};
        let i: usize = 0;
        while (i < _.blobs.items.len) {
            if (_.blobs.items[i].ref_count == 0) {
                res.reclaimed_blobs += 1;
                res.reclaimed_stored_bytes += _.blobs.items[i].stored_size;
                res.reclaimed_raw_bytes += _.blobs.items[i].raw_size;
                let removed = _.blobs.swapRemove(i);
                removed.deinit(_.alloc);
                _.gc_blobs_reclaimed += 1;
            } else {
                res.live_blobs += 1;
                i += 1;
            }
        }
        return res;
    }

    // ------------------------------------------------------------------------
    // 4.6 Multipart Streaming Upload (Out-of-Order & Overwrite Safe)
    // ------------------------------------------------------------------------

    pub fn beginMultipart(*_, out_alloc: std.mem.Allocator, input: BeginMultipartInput): []u8! {
        if (input.tenant_id.len == 0) return ArtifactVaultError.EmptyTenantId;
        if (input.content_type.len == 0) return ArtifactVaultError.EmptyContentType;
        if (input.ttl_ms < 0) return ArtifactVaultError.InvalidTtl;
        if (input.tags.len > _.config.max_tags_per_artifact) {
            return ArtifactVaultError.TooManyTags;
        }
        if (_.uploads.items.len >= _.config.max_active_uploads) {
            return ArtifactVaultError.UploadCapacityExceeded;
        }

        * = _.ensureTenantIndex(input.tenant_id)?;

        const seq = _.next_upload_seq;
        _.next_upload_seq += 1;
        const uid = std.fmt.allocPrint(_.alloc, "mpu_{d}_{d}", .{ seq, input.now_ms }) catch {
            return ArtifactVaultError.OutOfMemory;
        };
        errdefer _.alloc.free(uid);

        const tid = dupSlice(_.alloc, input.tenant_id)?;
        errdefer if (tid.len > 0) _.alloc.free(tid);
        const aid = dupSlice(_.alloc, input.artifact_id)?;
        errdefer if (aid.len > 0) _.alloc.free(aid);
        const fname = dupSlice(_.alloc, input.filename)?;
        errdefer if (fname.len > 0) _.alloc.free(fname);
        const ctype = dupSlice(_.alloc, input.content_type)?;
        errdefer if (ctype.len > 0) _.alloc.free(ctype);
        const mjson = dupSlice(_.alloc, input.metadata_json)?;
        errdefer if (mjson.len > 0) _.alloc.free(mjson);
        const tags_copy = dupTags(_.alloc, input.tags, _.config.max_tags_per_artifact)?;
        errdefer freeOwnedTags(_.alloc, tags_copy);

        const uid_ret = dupSlice(out_alloc, uid)?;
        errdefer if (uid_ret.len > 0) out_alloc.free(uid_ret);

        _.uploads.append(_.alloc, MultipartUpload {
            upload_id: uid,
            tenant_id: tid,
            artifact_id: aid,
            filename: fname,
            content_type: ctype,
            metadata_json: mjson,
            tags: tags_copy,
            ttl_ms: input.ttl_ms,
            immutable: input.immutable,
            overwrite: input.overwrite,
            compression_mode: input.compression_mode,
            created_at_ms: input.now_ms,
            updated_at_ms: input.now_ms,
            staged_bytes: 0,
            parts: .empty,
        }) catch return ArtifactVaultError.OutOfMemory;

        return uid_ret;
    }

    pub fn uploadPart(*_, input: UploadPartInput): UploadPartReceipt! {
        if (input.tenant_id.len == 0) return ArtifactVaultError.EmptyTenantId;
        if (input.upload_id.len == 0) return ArtifactVaultError.EmptyUploadId;
        if (input.part_number == 0) return ArtifactVaultError.InvalidPartNumber;

        const uidx = _.findUploadIndex(input.upload_id) orelse return ArtifactVaultError.UploadNotFound;
        let up = &_.uploads.items[uidx];
        if (!std.mem.eql(u8, up.tenant_id, input.tenant_id)) {
            return ArtifactVaultError.UploadTenantMismatch;
        }

        // Check if replacing an existing part_number
        let existing_idx: usize? = null;
        let i: usize = 0;
        while (i < up.parts.items.len) {
            if (up.parts.items[i].part_number == input.part_number) {
                existing_idx = i;
                break;
            }
            i += 1;
        }

        const old_part_len: u64 = if (idx := existing_idx) @intCast(up.parts.items[idx].data.len) else 0;
        const new_part_len: u64 = @intCast(input.data.len);
        const projected_total = (up.staged_bytes - old_part_len) + new_part_len;
        if (projected_total > @as(u64, @intCast(_.config.max_object_bytes))) {
            return ArtifactVaultError.ObjectTooLarge;
        }
        if (existing_idx == null && up.parts.items.len >= _.config.max_parts_per_upload) {
            return ArtifactVaultError.UploadPartLimitExceeded;
        }

        const part_sha = computeSha256Hex(input.data);
        const data_copy = dupSlice(_.alloc, input.data)?;
        errdefer if (data_copy.len > 0) _.alloc.free(data_copy);

        let replaced = false;
        if (idx := existing_idx) {
            up.parts.items[idx].deinit(_.alloc);
            up.parts.items[idx] = UploadPart {
                part_number: input.part_number,
                sha256_hex: part_sha,
                data: data_copy,
            };
            replaced = true;
        } else {
            up.parts.append(_.alloc, UploadPart {
                part_number: input.part_number,
                sha256_hex: part_sha,
                data: data_copy,
            }) catch return ArtifactVaultError.OutOfMemory;
        }

        up.staged_bytes = projected_total;
        up.updated_at_ms = input.now_ms;

        return UploadPartReceipt {
            part_number: input.part_number,
            part_size: new_part_len,
            part_sha256_hex: part_sha,
            total_parts: up.parts.items.len,
            total_staged_bytes: up.staged_bytes,
            replaced_existing: replaced,
        };
    }

    pub fn getMultipartStatus(out_alloc: std.mem.Allocator,
        tenant_id: []const u8,
        upload_id: []const u8,
    ): MultipartSessionView! {
        if (tenant_id.len == 0) return ArtifactVaultError.EmptyTenantId;
        if (upload_id.len == 0) return ArtifactVaultError.EmptyUploadId;
        const uidx = _.findUploadIndex(upload_id) orelse return ArtifactVaultError.UploadNotFound;
        const up = &_.uploads.items[uidx];
        if (!std.mem.eql(u8, up.tenant_id, tenant_id)) {
            return ArtifactVaultError.UploadTenantMismatch;
        }
        const uid_copy = dupSlice(out_alloc, up.upload_id)?;
        errdefer if (uid_copy.len > 0) out_alloc.free(uid_copy);
        const tid_copy = dupSlice(out_alloc, up.tenant_id)?;
        errdefer if (tid_copy.len > 0) out_alloc.free(tid_copy);
        const aid_copy = dupSlice(out_alloc, up.artifact_id)?;

        return MultipartSessionView {
            alloc: out_alloc,
            upload_id: uid_copy,
            tenant_id: tid_copy,
            artifact_id: aid_copy,
            part_count: up.parts.items.len,
            staged_bytes: up.staged_bytes,
            created_at_ms: up.created_at_ms,
            updated_at_ms: up.updated_at_ms,
            freed: false,
        };
    }

    pub fn completeMultipart(
        *_,
        out_alloc: std.mem.Allocator,
        input: CompleteMultipartInput,
    ): ArtifactMetaView! {
        if (input.tenant_id.len == 0) return ArtifactVaultError.EmptyTenantId;
        if (input.upload_id.len == 0) return ArtifactVaultError.EmptyUploadId;

        const uidx = _.findUploadIndex(input.upload_id) orelse return ArtifactVaultError.UploadNotFound;
        let up = &_.uploads.items[uidx];
        if (!std.mem.eql(u8, up.tenant_id, input.tenant_id)) {
            return ArtifactVaultError.UploadTenantMismatch;
        }
        if (up.parts.items.len == 0) {
            return ArtifactVaultError.UploadEmpty;
        }

        // Sort parts in-place by ascending part_number (insertion sort, zero alloc)
        let i: usize = 1;
        while (i < up.parts.items.len) {
            const key = up.parts.items[i];
            let j: usize = i;
            while (j > 0 && up.parts.items[j - 1].part_number > key.part_number) {
                up.parts.items[j] = up.parts.items[j - 1];
                j -= 1;
            }
            up.parts.items[j] = key;
            i += 1;
        }

        // Assemble contiguous buffer
        const total_len: usize = @intCast(up.staged_bytes);
        const assembled = _.alloc.alloc(u8, total_len) catch return ArtifactVaultError.OutOfMemory;
        defer if (assembled.len > 0) _.alloc.free(assembled);

        let pos: usize = 0;
        i = 0;
        while (i < up.parts.items.len) {
            const p = up.parts.items[i].data;
            if (p.len > 0) {
                @memcpy(assembled[pos .. pos + p.len], p);
                pos += p.len;
            }
            i += 1;
        }

        // Build borrowed tag slice for putArtifact
        let tag_views = _.alloc.alloc([]const u8, up.tags.len) catch return ArtifactVaultError.OutOfMemory;
        defer if (tag_views.len > 0) _.alloc.free(tag_views);
        i = 0;
        while (i < up.tags.len) {
            tag_views[i] = up.tags[i];
            i += 1;
        }

        // Commit via putArtifact (enforces tenant quota, CAS dedup, Zstd auto-compression)
        const meta = _.putArtifact(out_alloc, PutArtifactInput {
            tenant_id: up.tenant_id,
            artifact_id: up.artifact_id,
            filename: up.filename,
            content_type: up.content_type,
            payload: assembled,
            tags: tag_views,
            metadata_json: up.metadata_json,
            ttl_ms: up.ttl_ms,
            immutable: up.immutable,
            overwrite: up.overwrite,
            compression_mode: up.compression_mode,
            now_ms: input.now_ms,
        })?;

        // Re-locate upload by id (in case arrays shifted) and remove cleanly
        if (rm_idx := _.findUploadIndex(input.upload_id)) {
            let removed = _.uploads.swapRemove(rm_idx);
            removed.deinit(_.alloc);
        }
        _.multipart_completed += 1;
        return meta;
    }

    pub fn abortMultipart(*_, tenant_id: []const u8, upload_id: []const u8): void! {
        if (tenant_id.len == 0) return ArtifactVaultError.EmptyTenantId;
        if (upload_id.len == 0) return ArtifactVaultError.EmptyUploadId;
        const uidx = _.findUploadIndex(upload_id) orelse return ArtifactVaultError.UploadNotFound;
        if (!std.mem.eql(u8, _.uploads.items[uidx].tenant_id, tenant_id)) {
            return ArtifactVaultError.UploadTenantMismatch;
        }
        let removed = _.uploads.swapRemove(uidx);
        removed.deinit(_.alloc);
        _.multipart_aborted += 1;
    }

    // ------------------------------------------------------------------------
    // 4.7 HMAC-SHA256 Pre-Signed Time-Limited Access Tokens
    // ------------------------------------------------------------------------

    pub fn signAccessToken(
        *_,
        out_alloc: std.mem.Allocator,
        input: SignTokenInput,
    ): []u8! {
        if (input.tenant_id.len == 0) return ArtifactVaultError.EmptyTenantId;
        if (input.artifact_id.len == 0) return ArtifactVaultError.EmptyArtifactId;
        if (input.ttl_ms <= 0 || input.ttl_ms > _.config.max_token_ttl_ms) {
            return ArtifactVaultError.InvalidTtl;
        }

        const tenant_hex = encodeHexAlloc(_.alloc, input.tenant_id)?;
        defer if (tenant_hex.len > 0) _.alloc.free(tenant_hex);
        const artifact_hex = encodeHexAlloc(_.alloc, input.artifact_id)?;
        defer if (artifact_hex.len > 0) _.alloc.free(artifact_hex);

        const perm_u8: u8 = @intFromEnum(input.permission);
        const expires_at_ms = input.now_ms + input.ttl_ms;
        const nonce = _.next_token_nonce;
        _.next_token_nonce += 1;

        const body = std.fmt.allocPrint(
            _.alloc,
            "{s}.{s}.{s}.{d}.{d}.{x}",
            .{ TOKEN_PREFIX, tenant_hex, artifact_hex, perm_u8, expires_at_ms, nonce },
        ) catch return ArtifactVaultError.OutOfMemory;
        defer _.alloc.free(body);

        const sig_hex = computeHmacSha256Hex(_.signing_secret, body);
        const token = std.fmt.allocPrint(
            out_alloc,
            "{s}.{s}",
            .{ body, sig_hex[0..64] },
        ) catch return ArtifactVaultError.OutOfMemory;

        _.tokens_issued += 1;
        return token;
    }

    pub fn verifyAccessToken(
        *_,
        out_alloc: std.mem.Allocator,
        input: VerifyTokenInput,
    ): AccessTokenClaims! {
        if (input.token.len == 0) {
            _.tokens_rejected += 1;
            return ArtifactVaultError.EmptyToken;
        }

        // Locate final '.' separating signed body from 64-char HMAC-SHA256 hex signature
        const last_dot = std.mem.lastIndexOfScalar(u8, input.token, '.') orelse {
            _.tokens_rejected += 1;
            return ArtifactVaultError.InvalidTokenFormat;
        };
        const body = input.token[0..last_dot];
        const sig = input.token[last_dot + 1 ..];
        if (sig.len != 64) {
            _.tokens_rejected += 1;
            return ArtifactVaultError.InvalidTokenSignature;
        }

        // Constant-time HMAC-SHA256 verification before parsing any claims
        const expected_sig = computeHmacSha256Hex(_.signing_secret, body);
        if (!constantTimeEql(sig, &expected_sig)) {
            _.tokens_rejected += 1;
            return ArtifactVaultError.InvalidTokenSignature;
        }

        // Parse 6 dot-delimited fields in body:
        //   avt1.<tenant_hex>.<artifact_hex>.<perm_u8>.<expires_at_ms>.<nonce_hex>
        let it = std.mem.splitScalar(u8, body, '.');
        const prefix = it.next() orelse {
            _.tokens_rejected += 1;
            return ArtifactVaultError.InvalidTokenFormat;
        };
        if (!std.mem.eql(u8, prefix, TOKEN_PREFIX)) {
            _.tokens_rejected += 1;
            return ArtifactVaultError.InvalidTokenFormat;
        }
        const tenant_hex = it.next() orelse {
            _.tokens_rejected += 1;
            return ArtifactVaultError.InvalidTokenFormat;
        };
        const artifact_hex = it.next() orelse {
            _.tokens_rejected += 1;
            return ArtifactVaultError.InvalidTokenFormat;
        };
        const perm_str = it.next() orelse {
            _.tokens_rejected += 1;
            return ArtifactVaultError.InvalidTokenFormat;
        };
        const exp_str = it.next() orelse {
            _.tokens_rejected += 1;
            return ArtifactVaultError.InvalidTokenFormat;
        };
        const nonce_str = it.next() orelse {
            _.tokens_rejected += 1;
            return ArtifactVaultError.InvalidTokenFormat;
        };
        if (it.next() != null) {
            _.tokens_rejected += 1;
            return ArtifactVaultError.InvalidTokenFormat;
        }

        const perm_val = std.fmt.parseInt(u8, perm_str, 10) catch {
            _.tokens_rejected += 1;
            return ArtifactVaultError.InvalidTokenFormat;
        };
        const perm = permissionFromU8(perm_val) catch {
            _.tokens_rejected += 1;
            return ArtifactVaultError.InvalidPermission;
        };
        const expires_at_ms = std.fmt.parseInt(i64, exp_str, 10) catch {
            _.tokens_rejected += 1;
            return ArtifactVaultError.InvalidTokenFormat;
        };
        const nonce = std.fmt.parseInt(u64, nonce_str, 16) catch {
            _.tokens_rejected += 1;
            return ArtifactVaultError.InvalidTokenFormat;
        };

        // Check expiration
        if (input.now_ms >= expires_at_ms) {
            _.tokens_rejected += 1;
            return ArtifactVaultError.TokenExpired;
        }

        const tenant_id = decodeHexAlloc(out_alloc, tenant_hex) catch {
            _.tokens_rejected += 1;
            return ArtifactVaultError.InvalidTokenFormat;
        };
        errdefer if (tenant_id.len > 0) out_alloc.free(tenant_id);

        const artifact_id = decodeHexAlloc(out_alloc, artifact_hex) catch {
            _.tokens_rejected += 1;
            return ArtifactVaultError.InvalidTokenFormat;
        };
        errdefer if (artifact_id.len > 0) out_alloc.free(artifact_id);

        if (input.expected_tenant_id.len > 0 && !std.mem.eql(u8, tenant_id, input.expected_tenant_id)) {
            _.tokens_rejected += 1;
            return ArtifactVaultError.TokenTenantMismatch;
        }
        if (input.expected_artifact_id.len > 0 && !std.mem.eql(u8, artifact_id, input.expected_artifact_id)) {
            _.tokens_rejected += 1;
            return ArtifactVaultError.TokenArtifactMismatch;
        }
        if (!hasPermission(perm, input.required_permission)) {
            _.tokens_rejected += 1;
            return ArtifactVaultError.TokenPermissionDenied;
        }

        _.tokens_verified += 1;
        return AccessTokenClaims {
            alloc: out_alloc,
            tenant_id: tenant_id,
            artifact_id: artifact_id,
            permission: perm,
            expires_at_ms: expires_at_ms,
            nonce: nonce,
            freed: false,
        };
    }

    pub fn getArtifactWithToken(
        *_,
        out_alloc: std.mem.Allocator,
        token: []const u8,
        expected_tenant_id: []const u8,
        expected_artifact_id: []const u8,
        now_ms: i64,
    ): ArtifactPayload! {
        let claims = _.verifyAccessToken(_.alloc, VerifyTokenInput {
            token: token,
            expected_tenant_id: expected_tenant_id,
            expected_artifact_id: expected_artifact_id,
            required_permission: .Read,
            now_ms: now_ms,
        })?;
        defer claims.deinit();
        return _.getArtifact(out_alloc, claims.tenant_id, claims.artifact_id, now_ms);
    }

    // ------------------------------------------------------------------------
    // 4.8 Telemetry Statistics & Markdown Diagnostics Report
    // ------------------------------------------------------------------------

    pub fn stats(): VaultStats {
        let s = VaultStats {
            total_tenants: _.tenants.items.len,
            total_blobs: _.blobs.items.len,
            active_uploads: _.uploads.items.len,
            dedup_hits: _.dedup_hits,
            put_count: _.put_count,
            get_count: _.get_count,
            range_read_count: _.range_read_count,
            delete_count: _.delete_count,
            multipart_completed: _.multipart_completed,
            multipart_aborted: _.multipart_aborted,
            tokens_issued: _.tokens_issued,
            tokens_verified: _.tokens_verified,
            tokens_rejected: _.tokens_rejected,
            expired_swept: _.expired_swept,
            gc_blobs_reclaimed: _.gc_blobs_reclaimed,
        };

        let i: usize = 0;
        while (i < _.tenants.items.len) {
            s.total_artifacts += _.tenants.items[i].artifacts.items.len;
            s.total_logical_bytes += _.tenants.items[i].used_logical_bytes;
            i += 1;
        }

        i = 0;
        while (i < _.blobs.items.len) {
            const b = &_.blobs.items[i];
            if (b.ref_count > 0) {
                s.live_blobs += 1;
                s.total_unique_raw_bytes += b.raw_size;
                s.total_stored_bytes += b.stored_size;
            } else {
                s.unreferenced_blobs += 1;
            }
            i += 1;
        }

        if (s.total_logical_bytes >= s.total_unique_raw_bytes) {
            s.dedup_saved_bytes = s.total_logical_bytes - s.total_unique_raw_bytes;
        }
        if (s.total_unique_raw_bytes >= s.total_stored_bytes) {
            s.compression_saved_bytes = s.total_unique_raw_bytes - s.total_stored_bytes;
        }
        if (s.total_logical_bytes >= s.total_stored_bytes) {
            s.total_saved_bytes = s.total_logical_bytes - s.total_stored_bytes;
        }
        return s;
    }

    pub fn renderMarkdownReport(out_alloc: std.mem.Allocator): []u8! {
        const s = _.stats();
        let buf: std.ArrayListUnmanaged(u8) = .empty;
        errdefer buf.deinit(out_alloc);

        const header = std.fmt.allocPrint(
            out_alloc,
            "# Agent Artifact Vault Report\n\n- Tenants: {d}\n- Artifacts: {d}\n- Live Blobs: {d} (Unreferenced: {d})\n- Active Multipart Uploads: {d}\n- Logical Bytes: {d}\n- Unique Raw Bytes: {d}\n- Stored Bytes (Post-CAS + Zstd): {d}\n- Dedup Saved Bytes: {d} (Hits: {d})\n- Compression Saved Bytes: {d}\n- Total Saved Bytes: {d}\n- Tokens Issued/Verified/Rejected: {d}/{d}/{d}\n\n| Tenant | Objects | Logical Bytes | Quota Bytes |\n|---|---:|---:|---:|\n",
            .{
                s.total_tenants,
                s.total_artifacts,
                s.live_blobs,
                s.unreferenced_blobs,
                s.active_uploads,
                s.total_logical_bytes,
                s.total_unique_raw_bytes,
                s.total_stored_bytes,
                s.dedup_saved_bytes,
                s.dedup_hits,
                s.compression_saved_bytes,
                s.total_saved_bytes,
                s.tokens_issued,
                s.tokens_verified,
                s.tokens_rejected,
            },
        ) catch return ArtifactVaultError.OutOfMemory;
        defer out_alloc.free(header);
        buf.appendSlice(out_alloc, header) catch return ArtifactVaultError.OutOfMemory;

        let i: usize = 0;
        while (i < _.tenants.items.len) {
            const t = &_.tenants.items[i];
            const row = std.fmt.allocPrint(
                out_alloc,
                "| {s} | {d} | {d} | {d} |\n",
                .{ t.tenant_id, t.artifacts.items.len, t.used_logical_bytes, t.max_bytes },
            ) catch return ArtifactVaultError.OutOfMemory;
            defer out_alloc.free(row);
            buf.appendSlice(out_alloc, row) catch return ArtifactVaultError.OutOfMemory;
            i += 1;
        }

        return buf.toOwnedSlice(out_alloc) catch return ArtifactVaultError.OutOfMemory;
    }

    // ------------------------------------------------------------------------
    // 4.9 RFC 8878 Zstd ("AVT1") Cold Archive Export & Lossless Restore
    // ------------------------------------------------------------------------

    fn serializeVaultPayload(out_alloc: std.mem.Allocator,
        tenant_filter: []const u8,
    ): struct { raw: []u8, artifact_count: u32 }! {
        let buf: std.ArrayListUnmanaged(u8) = .empty;
        errdefer buf.deinit(out_alloc);

        // Determine which tenants to include
        let tenant_indices: std.ArrayListUnmanaged(usize) = .empty;
        defer tenant_indices.deinit(out_alloc);

        if (tenant_filter.len > 0) {
            const tidx = _.findTenantIndex(tenant_filter) orelse return ArtifactVaultError.TenantNotFound;
            tenant_indices.append(out_alloc, tidx) catch return ArtifactVaultError.OutOfMemory;
        } else {
            let ti: usize = 0;
            while (ti < _.tenants.items.len) {
                tenant_indices.append(out_alloc, ti) catch return ArtifactVaultError.OutOfMemory;
                ti += 1;
            }
        }

        // Collect unique blob indices referenced by selected tenants
        let blob_indices: std.ArrayListUnmanaged(usize) = .empty;
        defer blob_indices.deinit(out_alloc);

        let total_artifacts: u32 = 0;
        let k: usize = 0;
        while (k < tenant_indices.items.len) {
            const t = &_.tenants.items[tenant_indices.items[k]];
            let ai: usize = 0;
            while (ai < t.artifacts.items.len) {
                total_artifacts += 1;
                const sha = &t.artifacts.items[ai].sha256_hex;
                if (bidx := _.findBlobIndex(sha)) {
                    let already = false;
                    let bi: usize = 0;
                    while (bi < blob_indices.items.len) {
                        if (blob_indices.items[bi] == bidx) {
                            already = true;
                            break;
                        }
                        bi += 1;
                    }
                    if (!already) {
                        blob_indices.append(out_alloc, bidx) catch return ArtifactVaultError.OutOfMemory;
                    }
                }
                ai += 1;
            }
            k += 1;
        }

        // Section 1: Blobs
        writeU32Le(&buf, out_alloc, @intCast(blob_indices.items.len))?;
        k = 0;
        while (k < blob_indices.items.len) {
            const b = &_.blobs.items[blob_indices.items[k]];
            buf.appendSlice(out_alloc, &b.sha256_hex) catch return ArtifactVaultError.OutOfMemory;
            writeU64Le(&buf, out_alloc, b.raw_size)?;
            buf.append(out_alloc, @intFromEnum(b.encoding)) catch return ArtifactVaultError.OutOfMemory;
            writeBytesLp(&buf, out_alloc, b.data)?;
            k += 1;
        }

        // Section 2: Tenants & Artifacts
        writeU32Le(&buf, out_alloc, @intCast(tenant_indices.items.len))?;
        k = 0;
        while (k < tenant_indices.items.len) {
            const t = &_.tenants.items[tenant_indices.items[k]];
            writeBytesLp(&buf, out_alloc, t.tenant_id)?;
            writeU64Le(&buf, out_alloc, t.max_bytes)?;
            writeU32Le(&buf, out_alloc, @intCast(t.max_objects))?;
            writeU32Le(&buf, out_alloc, @intCast(t.artifacts.items.len))?;

            let ai: usize = 0;
            while (ai < t.artifacts.items.len) {
                const a = &t.artifacts.items[ai];
                writeBytesLp(&buf, out_alloc, a.artifact_id)?;
                buf.appendSlice(out_alloc, &a.sha256_hex) catch return ArtifactVaultError.OutOfMemory;
                writeBytesLp(&buf, out_alloc, a.filename)?;
                writeBytesLp(&buf, out_alloc, a.content_type)?;
                writeBytesLp(&buf, out_alloc, a.metadata_json)?;
                writeU64Le(&buf, out_alloc, a.raw_size)?;
                writeU32Le(&buf, out_alloc, a.version)?;
                buf.append(out_alloc, if (a.immutable) 1 else 0) catch return ArtifactVaultError.OutOfMemory;
                writeI64Le(&buf, out_alloc, a.created_at_ms)?;
                writeI64Le(&buf, out_alloc, a.updated_at_ms)?;
                writeI64Le(&buf, out_alloc, a.expires_at_ms)?;
                writeU32Le(&buf, out_alloc, @intCast(a.tags.len))?;
                let ti: usize = 0;
                while (ti < a.tags.len) {
                    writeBytesLp(&buf, out_alloc, a.tags[ti])?;
                    ti += 1;
                }
                ai += 1;
            }
            k += 1;
        }

        const owned = buf.toOwnedSlice(out_alloc) catch return ArtifactVaultError.OutOfMemory;
        return .{ .raw = owned, .artifact_count = total_artifacts };
    }

    fn buildArchiveFrame(out_alloc: std.mem.Allocator, tenant_filter: []const u8): []u8! {
        const ser = _.serializeVaultPayload(_.alloc, tenant_filter)?;
        defer if (ser.raw.len > 0) _.alloc.free(ser.raw);

        if (ser.raw.len > _.config.max_archive_bytes) {
            return ArtifactVaultError.ArchiveTooLarge;
        }

        const raw_checksum = computeFnv1a64(ser.raw);
        const comp = zstdCompressWithLevel(_.alloc, ser.raw, _.config.zstd_level, true) catch {
            return ArtifactVaultError.CompressionFailed;
        };
        defer if (comp.len > 0) _.alloc.free(comp);

        const total_len = AVT_HEADER_SIZE + comp.len;
        if (total_len > _.config.max_archive_bytes) {
            return ArtifactVaultError.ArchiveTooLarge;
        }

        let frame = out_alloc.alloc(u8, total_len) catch return ArtifactVaultError.OutOfMemory;
        @memset(frame[0..AVT_HEADER_SIZE], 0);
        @memcpy(frame[0..4], AVT_MAGIC);
        frame[4] = AVT_VERSION;
        frame[5] = AVT_FLAG_ZSTD;
        writeU32LeAt(frame, 8, @intCast(ser.raw.len));
        writeU32LeAt(frame, 12, @intCast(comp.len));
        writeU64LeAt(frame, 16, raw_checksum);
        // Zero frame_checksum slot [24..32] while computing whole-frame FNV-1a64
        writeU64LeAt(frame, 24, 0);
        writeU32LeAt(frame, 32, ser.artifact_count);
        if (comp.len > 0) {
            @memcpy(frame[AVT_HEADER_SIZE..], comp);
        }

        const frame_checksum = computeFnv1a64(frame);
        writeU64LeAt(frame, 24, frame_checksum);
        return frame;
    }

    pub fn exportArchive(out_alloc: std.mem.Allocator): []u8! {
        return _.buildArchiveFrame(out_alloc, "");
    }

    pub fn exportTenantArchive(out_alloc: std.mem.Allocator, tenant_id: []const u8): []u8! {
        if (tenant_id.len == 0) return ArtifactVaultError.EmptyTenantId;
        return _.buildArchiveFrame(out_alloc, tenant_id);
    }

    pub fn importArchive(*_, archive: []const u8): ArchiveImportReport! {
        if (archive.len < AVT_HEADER_SIZE) {
            return ArtifactVaultError.ArchiveTooSmall;
        }
        if (archive.len > _.config.max_archive_bytes) {
            return ArtifactVaultError.ArchiveTooLarge;
        }

        const hdr = inspectArchiveHeader(archive)?;
        const comp_len: usize = @intCast(hdr.compressed_len);
        if (AVT_HEADER_SIZE + comp_len != archive.len) {
            return ArtifactVaultError.CorruptedArchive;
        }

        // Verify whole-frame FNV-1a64 checksum (with slot [24..32] zeroed)
        const verify_buf = _.alloc.alloc(u8, archive.len) catch return ArtifactVaultError.OutOfMemory;
        defer _.alloc.free(verify_buf);
        @memcpy(verify_buf, archive);
        @memset(verify_buf[24..32], 0);
        const actual_frame_ck = computeFnv1a64(verify_buf);
        if (actual_frame_ck != hdr.frame_checksum) {
            return ArtifactVaultError.ChecksumMismatch;
        }

        // Decompress Zstd payload
        const comp_payload = archive[AVT_HEADER_SIZE..];
        const raw = zstdDecompress(_.alloc, comp_payload, _.config.max_archive_bytes) catch {
            return ArtifactVaultError.DecompressionFailed;
        };
        defer if (raw.len > 0) _.alloc.free(raw);

        if (raw.len != @as(usize, @intCast(hdr.raw_len))) {
            return ArtifactVaultError.CorruptedArchive;
        }
        if (computeFnv1a64(raw) != hdr.raw_checksum) {
            return ArtifactVaultError.ChecksumMismatch;
        }

        // Decode into temporary staging lists so corrupted archive never mutates live state
        let reader = BinaryReader { data: raw, pos: 0 };

        const blob_count: usize = @intCast(reader.readU32Le()?);
        let staged_blobs: std.ArrayListUnmanaged(BlobRecord) = .empty;
        errdefer {
            let i: usize = 0;
            while (i < staged_blobs.items.len) {
                staged_blobs.items[i].deinit(_.alloc);
                i += 1;
            }
            staged_blobs.deinit(_.alloc);
        }

        let bi: usize = 0;
        while (bi < blob_count) {
            const sha = reader.readFixed64()?;
            const raw_sz = reader.readU64Le()?;
            const enc = encodingFromU8(reader.readU8()?)?;
            const data_slice = reader.readSliceLp()?;
            const data_copy = dupSlice(_.alloc, data_slice)?;
            errdefer if (data_copy.len > 0) _.alloc.free(data_copy);
            staged_blobs.append(_.alloc, BlobRecord {
                sha256_hex: sha,
                raw_size: raw_sz,
                stored_size: @intCast(data_copy.len),
                encoding: enc,
                ref_count: 0,
                data: data_copy,
            }) catch return ArtifactVaultError.OutOfMemory;
            bi += 1;
        }

        const tenant_count: usize = @intCast(reader.readU32Le()?);
        let staged_tenants: std.ArrayListUnmanaged(TenantState) = .empty;
        errdefer {
            let i: usize = 0;
            while (i < staged_tenants.items.len) {
                staged_tenants.items[i].deinit(_.alloc);
                i += 1;
            }
            staged_tenants.deinit(_.alloc);
        }

        let ti: usize = 0;
        while (ti < tenant_count) {
            const tid_slice = reader.readSliceLp()?;
            if (tid_slice.len == 0) return ArtifactVaultError.CorruptedArchive;
            const max_bytes = reader.readU64Le()?;
            const max_objects: usize = @intCast(reader.readU32Le()?);
            const art_count: usize = @intCast(reader.readU32Le()?);

            const tid_copy = dupSlice(_.alloc, tid_slice)?;
            let ts = TenantState {
                tenant_id: tid_copy,
                max_bytes: max_bytes,
                max_objects: max_objects,
                used_logical_bytes: 0,
                artifacts: .empty,
            };
            errdefer ts.deinit(_.alloc);

            let ai: usize = 0;
            while (ai < art_count) {
                const aid_s = reader.readSliceLp()?;
                const sha = reader.readFixed64()?;
                const fn_s = reader.readSliceLp()?;
                const ct_s = reader.readSliceLp()?;
                const mj_s = reader.readSliceLp()?;
                const raw_sz = reader.readU64Le()?;
                const ver = reader.readU32Le()?;
                const imm = reader.readU8()? != 0;
                const created = reader.readI64Le()?;
                const updated = reader.readI64Le()?;
                const expires = reader.readI64Le()?;
                const tag_cnt: usize = @intCast(reader.readU32Le()?);

                const aid_c = dupSlice(_.alloc, aid_s)?;
                errdefer if (aid_c.len > 0) _.alloc.free(aid_c);
                const fn_c = dupSlice(_.alloc, fn_s)?;
                errdefer if (fn_c.len > 0) _.alloc.free(fn_c);
                const ct_c = dupSlice(_.alloc, ct_s)?;
                errdefer if (ct_c.len > 0) _.alloc.free(ct_c);
                const mj_c = dupSlice(_.alloc, mj_s)?;
                errdefer if (mj_c.len > 0) _.alloc.free(mj_c);

                let tags_arr = _.alloc.alloc([]u8, tag_cnt) catch return ArtifactVaultError.OutOfMemory;
                if (tag_cnt > 0) {
                    let tc: usize = 0;
                    errdefer {
                        let k: usize = 0;
                        while (k < tc) {
                            if (tags_arr[k].len > 0) _.alloc.free(tags_arr[k]);
                            k += 1;
                        }
                        _.alloc.free(tags_arr);
                    }
                    while (tc < tag_cnt) {
                        const t_s = reader.readSliceLp()?;
                        tags_arr[tc] = dupSlice(_.alloc, t_s)?;
                        tc += 1;
                    }
                }
                errdefer freeOwnedTags(_.alloc, tags_arr);

                ts.artifacts.append(_.alloc, ArtifactRecord {
                    artifact_id: aid_c,
                    sha256_hex: sha,
                    filename: fn_c,
                    content_type: ct_c,
                    metadata_json: mj_c,
                    tags: tags_arr,
                    raw_size: raw_sz,
                    version: ver,
                    immutable: imm,
                    created_at_ms: created,
                    updated_at_ms: updated,
                    expires_at_ms: expires,
                }) catch return ArtifactVaultError.OutOfMemory;
                ts.used_logical_bytes += raw_sz;
                ai += 1;
            }

            staged_tenants.append(_.alloc, ts) catch return ArtifactVaultError.OutOfMemory;
            ti += 1;
        }

        if (reader.pos != raw.len) {
            return ArtifactVaultError.CorruptedArchive;
        }

        // Merge staged blobs into live vault (deduplicating against already-present blobs)
        let report = ArchiveImportReport {};
        let si: usize = 0;
        while (si < staged_blobs.items.len) {
            let b = staged_blobs.items[si];
            if (_.findBlobIndex(&b.sha256_hex) != null) {
                b.deinit(_.alloc);
            } else {
                _.blobs.append(_.alloc, b) catch {
                    b.deinit(_.alloc);
                    return ArtifactVaultError.OutOfMemory;
                };
                report.blobs_imported += 1;
            }
            si += 1;
        }
        staged_blobs.deinit(_.alloc);

        // Merge staged tenants & artifacts and increment blob ref_counts accurately
        ti = 0;
        while (ti < staged_tenants.items.len) {
            let st = staged_tenants.items[ti];
            const tidx = _.ensureTenantIndex(st.tenant_id)?;
            _.tenants.items[tidx].max_bytes = st.max_bytes;
            _.tenants.items[tidx].max_objects = st.max_objects;
            report.tenants_imported += 1;

            let ai: usize = 0;
            while (ai < st.artifacts.items.len) {
                let art = st.artifacts.items[ai];
                const sha_copy = art.sha256_hex;
                const art_sz = art.raw_size;

                if (eidx := _.findArtifactIndex(tidx, art.artifact_id)) {
                    const old_sha = _.tenants.items[tidx].artifacts.items[eidx].sha256_hex;
                    const old_sz = _.tenants.items[tidx].artifacts.items[eidx].raw_size;
                    _.tenants.items[tidx].artifacts.items[eidx].deinit(_.alloc);
                    _.tenants.items[tidx].artifacts.items[eidx] = art;
                    _.tenants.items[tidx].used_logical_bytes = (_.tenants.items[tidx].used_logical_bytes - old_sz) + art_sz;
                    _.decrementBlobRef(&old_sha);
                } else {
                    _.tenants.items[tidx].artifacts.append(_.alloc, art) catch {
                        art.deinit(_.alloc);
                        return ArtifactVaultError.OutOfMemory;
                    };
                    _.tenants.items[tidx].used_logical_bytes += art_sz;
                }

                if (bidx := _.findBlobIndex(&sha_copy)) {
                    _.blobs.items[bidx].ref_count += 1;
                }
                report.artifacts_imported += 1;
                ai += 1;
            }
            st.artifacts.deinit(_.alloc);
            if (st.tenant_id.len > 0) _.alloc.free(st.tenant_id);
            ti += 1;
        }
        staged_tenants.deinit(_.alloc);

        return report;
    }
}
