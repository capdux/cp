// Type definitions for CP

import { zstdCompressWithLevel, zstdDecompress } from "cap:pack";
export error ArtifactVaultError { OutOfMemory, InvalidConfig, EmptyTenantId, EmptyArtifactId, EmptyContentType, EmptyTag, EmptyUploadId, EmptySigningSecret, EmptyToken, InvalidQuota, InvalidTtl, InvalidPartNumber, InvalidByteRange, InvalidPermission, InvalidTokenFormat, TenantNotFound, TenantCapacityExceeded, TenantQuotaExceeded, ArtifactNotFound, ArtifactAlreadyExists, ArtifactImmutable, ArtifactExpired, ObjectTooLarge, TooManyTags, BlobNotFound, BlobCapacityExceeded, BlobCorrupted, UploadNotFound, UploadCapacityExceeded, UploadPartLimitExceeded, UploadEmpty, UploadTenantMismatch, InvalidTokenSignature, TokenExpired, TokenTenantMismatch, TokenArtifactMismatch, TokenPermissionDenied, ArchiveTooSmall, ArchiveTooLarge, InvalidArchiveMagic, UnsupportedArchiveVersion, ChecksumMismatch, CorruptedArchive, CompressionFailed, DecompressionFailed }

export enum StorageEncoding {
    Raw = 0,
    Zstd = 1
}

export enum CompressionMode {
    Auto = 0,
    AlwaysZstd = 1,
    Disabled = 2
}

export enum AccessPermission {
    Read = 1,
    Write = 2,
    Delete = 4,
    ReadWrite = 3,
    Full = 7
}

export class VaultConfig {
    default_max_tenant_bytes: u64,
    default_max_tenant_objects: usize,
    max_tenants: usize,
    max_object_bytes: usize,
    max_blobs: usize,
    max_tags_per_artifact: usize,
    max_active_uploads: usize,
    max_parts_per_upload: usize,
    compression_min_bytes: usize,
    compression_min_savings_bytes: usize,
    zstd_level: i32,
    max_archive_bytes: usize,
    max_token_ttl_ms: i64,
    auto_gc: bool,
    signing_secret: &[]u8,
    fn validate(): !void;
}

export class TenantQuotaInput {
    tenant_id: &[]u8,
    max_bytes: u64,
    max_objects: usize,
}

export class TenantUsageReport {
    alloc: std.mem.Allocator,
    tenant_id: []u8,
    max_bytes: u64,
    max_objects: usize,
    used_logical_bytes: u64,
    object_count: usize,
    immutable_count: usize,
    active_uploads: usize,
    freed: bool,
    fn deinit(_: auto);
    fn __cp_deinit(_: &mut TenantUsageReport);
}

export class PutArtifactInput {
    tenant_id: &[]u8,
    artifact_id: &[]u8,
    filename: &[]u8,
    content_type: &[]u8,
    payload: &[]u8,
    tags: &[]&[]u8,
    metadata_json: &[]u8,
    ttl_ms: i64,
    immutable: bool,
    overwrite: bool,
    compression_mode: CompressionMode,
    now_ms: i64,
}

export class ArtifactMetaView {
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
    freed: bool,
    fn deinit(_: auto);
    fn __cp_deinit(_: &mut ArtifactMetaView);
}

export class ArtifactMetaList {
    alloc: std.mem.Allocator,
    items: []ArtifactMetaView,
    freed: bool,
    fn deinit(_: auto);
    fn __cp_deinit(_: &mut ArtifactMetaList);
}

export class ArtifactPayload {
    alloc: std.mem.Allocator,
    meta: ArtifactMetaView,
    data: []u8,
    freed: bool,
    fn deinit(_: auto);
    fn __cp_deinit(_: &mut ArtifactPayload);
}

export class ByteRangeResult {
    alloc: std.mem.Allocator,
    tenant_id: []u8,
    artifact_id: []u8,
    sha256_hex: [64]u8,
    offset: u64,
    total_size: u64,
    encoding: StorageEncoding,
    data: []u8,
    freed: bool,
    fn deinit(_: auto);
    fn __cp_deinit(_: &mut ByteRangeResult);
}

export class BeginMultipartInput {
    tenant_id: &[]u8,
    artifact_id: &[]u8,
    filename: &[]u8,
    content_type: &[]u8,
    tags: &[]&[]u8,
    metadata_json: &[]u8,
    ttl_ms: i64,
    immutable: bool,
    overwrite: bool,
    compression_mode: CompressionMode,
    now_ms: i64,
}

export class UploadPartInput {
    tenant_id: &[]u8,
    upload_id: &[]u8,
    part_number: u32,
    data: &[]u8,
    now_ms: i64,
}

export class UploadPartReceipt {
    part_number: u32,
    part_size: u64,
    part_sha256_hex: [64]u8,
    total_parts: usize,
    total_staged_bytes: u64,
    replaced_existing: bool,
}

export class CompleteMultipartInput {
    tenant_id: &[]u8,
    upload_id: &[]u8,
    now_ms: i64,
}

export class MultipartSessionView {
    alloc: std.mem.Allocator,
    upload_id: []u8,
    tenant_id: []u8,
    artifact_id: []u8,
    part_count: usize,
    staged_bytes: u64,
    created_at_ms: i64,
    updated_at_ms: i64,
    freed: bool,
    fn deinit(_: auto);
    fn __cp_deinit(_: &mut MultipartSessionView);
}

export class SignTokenInput {
    tenant_id: &[]u8,
    artifact_id: &[]u8,
    permission: AccessPermission,
    ttl_ms: i64,
    now_ms: i64,
}

export class VerifyTokenInput {
    token: &[]u8,
    expected_tenant_id: &[]u8,
    expected_artifact_id: &[]u8,
    required_permission: AccessPermission,
    now_ms: i64,
}

export class AccessTokenClaims {
    alloc: std.mem.Allocator,
    tenant_id: []u8,
    artifact_id: []u8,
    permission: AccessPermission,
    expires_at_ms: i64,
    nonce: u64,
    freed: bool,
    fn deinit(_: auto);
    fn __cp_deinit(_: &mut AccessTokenClaims);
}

export class SweepExpiredResult {
    expired_artifacts: u64,
    freed_logical_bytes: u64,
    skipped_immutable: u64,
}

export class GcResult {
    reclaimed_blobs: u64,
    reclaimed_stored_bytes: u64,
    reclaimed_raw_bytes: u64,
    live_blobs: u64,
}

export class VaultStats {
    total_tenants: usize,
    total_artifacts: usize,
    total_blobs: usize,
    live_blobs: usize,
    unreferenced_blobs: usize,
    active_uploads: usize,
    total_logical_bytes: u64,
    total_unique_raw_bytes: u64,
    total_stored_bytes: u64,
    dedup_saved_bytes: u64,
    compression_saved_bytes: u64,
    total_saved_bytes: u64,
    dedup_hits: u64,
    put_count: u64,
    get_count: u64,
    range_read_count: u64,
    delete_count: u64,
    multipart_completed: u64,
    multipart_aborted: u64,
    tokens_issued: u64,
    tokens_verified: u64,
    tokens_rejected: u64,
    expired_swept: u64,
    gc_blobs_reclaimed: u64,
}

export class ArchiveHeader {
    version: u8,
    flags: u8,
    raw_len: u64,
    compressed_len: u64,
    raw_checksum: u64,
    frame_checksum: u64,
}

export class ArchiveImportReport {
    tenants_imported: usize,
    blobs_imported: usize,
    artifacts_imported: usize,
}

export fn computeFnv1a64(data: &[]u8): u64;
export fn computeSha256Hex(data: &[]u8): [64]u8;
export fn computeHmacSha256Hex(secret: &[]u8, payload: &[]u8): [64]u8;
export fn constantTimeEql(a: &[]u8, b: &[]u8): bool;
export fn hasPermission(granted: AccessPermission, required: AccessPermission): bool;
export fn permissionFromU8(v: u8): !AccessPermission;
export fn encodingFromU8(v: u8): !StorageEncoding;
export fn hexNibble(c: u8): !u8;
export fn encodeHexAlloc(alloc: std.mem.Allocator, data: &[]u8): ![]u8;
export fn decodeHexAlloc(alloc: std.mem.Allocator, hex_str: &[]u8): ![]u8;
export fn dupSlice(alloc: std.mem.Allocator, src: &[]u8): ![]u8;
export fn dupTags(alloc: std.mem.Allocator, src: &[]&[]u8, max_tags: usize): ![][]u8;
export fn cloneOwnedTags(alloc: std.mem.Allocator, src: &[][]u8): ![][]u8;
export fn freeOwnedTags(alloc: std.mem.Allocator, tags: [][]u8);
export fn writeU32Le(buf: &mut std.ArrayListUnmanaged(u8), alloc: std.mem.Allocator, v: u32): !void;
export fn writeU64Le(buf: &mut std.ArrayListUnmanaged(u8), alloc: std.mem.Allocator, v: u64): !void;
export fn writeI64Le(buf: &mut std.ArrayListUnmanaged(u8), alloc: std.mem.Allocator, v: i64): !void;
export fn writeBytesLp(buf: &mut std.ArrayListUnmanaged(u8), alloc: std.mem.Allocator, data: &[]u8): !void;
export fn readU32LeAt(buf: &[]u8, off: usize): u32;
export fn readU64LeAt(buf: &[]u8, off: usize): u64;
export fn writeU32LeAt(buf: []u8, off: usize, v: u32);
export fn writeU64LeAt(buf: []u8, off: usize, v: u64);
export class BinaryReader {
    data: &[]u8,
    pos: usize,
    fn readU8(_: auto): !u8;
    fn readU32Le(_: auto): !u32;
    fn readU64Le(_: auto): !u64;
    fn readI64Le(_: auto): !i64;
    fn readFixed64(_: auto): ![64]u8;
    fn readSliceLp(_: auto): !&[]u8;
}

export fn inspectArchiveHeader(archive: &[]u8): !ArchiveHeader;
export class BlobRecord {
    sha256_hex: [64]u8,
    raw_size: u64,
    stored_size: u64,
    encoding: StorageEncoding,
    ref_count: u32,
    data: []u8,
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class ArtifactRecord {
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
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn hasTag(tag: &[]u8): bool;
    fn isExpired(now_ms: i64): bool;
}

export class TenantState {
    tenant_id: []u8,
    max_bytes: u64,
    max_objects: usize,
    used_logical_bytes: u64,
    artifacts: std.ArrayListUnmanaged(ArtifactRecord),
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class UploadPart {
    part_number: u32,
    sha256_hex: [64]u8,
    data: []u8,
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class MultipartUpload {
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
    staged_bytes: u64,
    parts: std.ArrayListUnmanaged(UploadPart),
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class ArtifactVault {
    alloc: std.mem.Allocator,
    config: VaultConfig,
    signing_secret: []u8,
    blobs: std.ArrayListUnmanaged(BlobRecord),
    tenants: std.ArrayListUnmanaged(TenantState),
    uploads: std.ArrayListUnmanaged(MultipartUpload),
    next_artifact_seq: u64,
    next_upload_seq: u64,
    next_token_nonce: u64,
    dedup_hits: u64,
    put_count: u64,
    get_count: u64,
    range_read_count: u64,
    delete_count: u64,
    multipart_completed: u64,
    multipart_aborted: u64,
    tokens_issued: u64,
    tokens_verified: u64,
    tokens_rejected: u64,
    expired_swept: u64,
    gc_blobs_reclaimed: u64,
    freed: bool,
    fn init(alloc: std.mem.Allocator): !ArtifactVault;
    fn initWithConfig(alloc: std.mem.Allocator, config: VaultConfig): !ArtifactVault;
    fn deinit(_: auto);
    fn __cp_deinit(_: &mut ArtifactVault);
    fn clearAllInternal(_: auto);
    fn rotateSigningSecret(_: auto, new_secret: &[]u8): !void;
    fn findTenantIndex(tenant_id: &[]u8): usize?;
    fn ensureTenantIndex(_: auto, tenant_id: &[]u8): !usize;
    fn findBlobIndex(sha256_hex: &[64]u8): usize?;
    fn findArtifactIndex(tenant_idx: usize, artifact_id: &[]u8): usize?;
    fn findUploadIndex(upload_id: &[]u8): usize?;
    fn decrementBlobRef(_: auto, sha256_hex: &[64]u8);
    fn setTenantQuota(_: auto, input: TenantQuotaInput): !void;
    fn getTenantUsage(out_alloc: std.mem.Allocator, tenant_id: &[]u8): !TenantUsageReport;
    fn acquireOrStoreBlob(_: auto, payload: &[]u8, mode: CompressionMode): !struct { blob_idx: usize, deduplicated: bool };
    fn materializeBlobPayload(out_alloc: std.mem.Allocator, blob: &BlobRecord): ![]u8;
    fn buildMetaView(out_alloc: std.mem.Allocator, tenant_id: &[]u8, rec: &ArtifactRecord, blob: &BlobRecord, deduplicated: bool): !ArtifactMetaView;
    fn generateArtifactId(_: auto, sha256_hex: &[64]u8): ![]u8;
    fn putArtifact(_: auto, out_alloc: std.mem.Allocator, input: PutArtifactInput): !ArtifactMetaView;
    fn headArtifact(out_alloc: std.mem.Allocator, tenant_id: &[]u8, artifact_id: &[]u8, now_ms: i64): !ArtifactMetaView;
    fn getArtifact(_: auto, out_alloc: std.mem.Allocator, tenant_id: &[]u8, artifact_id: &[]u8, now_ms: i64): !ArtifactPayload;
    fn readRange(_: auto, out_alloc: std.mem.Allocator, tenant_id: &[]u8, artifact_id: &[]u8, offset: u64, len: usize, now_ms: i64): !ByteRangeResult;
    fn setArtifactImmutable(_: auto, tenant_id: &[]u8, artifact_id: &[]u8, immutable: bool): !void;
    fn deleteArtifact(_: auto, tenant_id: &[]u8, artifact_id: &[]u8): !void;
    fn listArtifactsByTenant(out_alloc: std.mem.Allocator, tenant_id: &[]u8, tag_filter: &[]u8, now_ms: i64): !ArtifactMetaList;
    fn sweepExpired(_: auto, now_ms: i64): SweepExpiredResult;
    fn gcUnreferencedBlobs(_: auto): GcResult;
    fn beginMultipart(_: auto, out_alloc: std.mem.Allocator, input: BeginMultipartInput): ![]u8;
    fn uploadPart(_: auto, input: UploadPartInput): !UploadPartReceipt;
    fn getMultipartStatus(out_alloc: std.mem.Allocator, tenant_id: &[]u8, upload_id: &[]u8): !MultipartSessionView;
    fn completeMultipart(_: auto, out_alloc: std.mem.Allocator, input: CompleteMultipartInput): !ArtifactMetaView;
    fn abortMultipart(_: auto, tenant_id: &[]u8, upload_id: &[]u8): !void;
    fn signAccessToken(_: auto, out_alloc: std.mem.Allocator, input: SignTokenInput): ![]u8;
    fn verifyAccessToken(_: auto, out_alloc: std.mem.Allocator, input: VerifyTokenInput): !AccessTokenClaims;
    fn getArtifactWithToken(_: auto, out_alloc: std.mem.Allocator, token: &[]u8, expected_tenant_id: &[]u8, expected_artifact_id: &[]u8, now_ms: i64): !ArtifactPayload;
    fn stats(): VaultStats;
    fn renderMarkdownReport(out_alloc: std.mem.Allocator): ![]u8;
    fn serializeVaultPayload(out_alloc: std.mem.Allocator, tenant_filter: &[]u8): !struct { raw: []u8, artifact_count: u32 };
    fn buildArchiveFrame(out_alloc: std.mem.Allocator, tenant_filter: &[]u8): ![]u8;
    fn exportArchive(out_alloc: std.mem.Allocator): ![]u8;
    fn exportTenantArchive(out_alloc: std.mem.Allocator, tenant_id: &[]u8): ![]u8;
    fn importArchive(_: auto, archive: &[]u8): !ArchiveImportReport;
}

