// Type definitions for CP

import { zstdCompressWithLevel, zstdDecompress } from "cap:pack";
export error SecretsError { OutOfMemory, InvalidMasterKey, InvalidConfig, EmptyTenantId, EmptySecretName, EmptySubjectId, EmptySecretValue, InvalidScopeMask, InvalidTtl, SecretAlreadyExists, SecretNotFound, SecretVersionNotFound, SecretVersionExpired, DecryptionFailed, InvalidTokenFormat, InvalidTokenSignature, TokenExpired, TokenRevoked, TenantMismatch, InsufficientScope, InvalidZstdLevel, CompressionFailed, DecompressionFailed, InvalidArchive, UnsupportedArchiveVersion, ChecksumMismatch }

export class SecretsBrokerConfig {
    default_grace_window_ms: u64,
    default_token_ttl_ms: u64,
    max_token_ttl_ms: u64,
    zstd_level: i32,
    max_archive_bytes: usize,
    fn validate(): !void;
}

export class SecretVersionMeta {
    version: u32,
    created_at_ms: u64,
    retire_at_ms: u64,
    ciphertext_len: usize,
}

export class RotateResult {
    previous_version: u32,
    new_version: u32,
    previous_retire_at_ms: u64,
    active_versions: usize,
}

export class PruneReport {
    expired_versions_pruned: usize,
    bytes_zeroed: usize,
}

export class SecretMetadata {
    current_version: u32,
    total_versions: usize,
    active_versions: usize,
    expired_versions: usize,
}

export class TenantStats {
    secret_count: usize,
    version_count: usize,
    revoked_token_count: usize,
    token_epoch: u64,
    nonce_counter: u64,
}

export class DecryptedSecret {
    alloc: std.mem.Allocator,
    version: u32,
    created_at_ms: u64,
    retire_at_ms: u64,
    plaintext: []u8,
    fn __cp_deinit(_: &mut DecryptedSecret);
    fn deinit(_: auto);
    fn asSlice(): &[]u8;
}

export class IssueTokenRequest {
    tenant_id: &[]u8,
    subject_id: &[]u8,
    scope_mask: u64,
    now_ms: u64,
    ttl_ms: u64,
}

export class IssuedToken {
    alloc: std.mem.Allocator,
    token: []u8,
    token_id: []u8,
    tenant_id: []u8,
    subject_id: []u8,
    scope_mask: u64,
    iat_ms: u64,
    exp_ms: u64,
    token_epoch: u64,
    fn __cp_deinit(_: &mut IssuedToken);
    fn deinit(_: auto);
}

export class VerifiedTokenClaims {
    alloc: std.mem.Allocator,
    token_id: []u8,
    tenant_id: []u8,
    subject_id: []u8,
    scope_mask: u64,
    iat_ms: u64,
    exp_ms: u64,
    token_epoch: u64,
    fn __cp_deinit(_: &mut VerifiedTokenClaims);
    fn deinit(_: auto);
    fn hasScope(required_scope: u64): bool;
}

export class ArchiveHeader {
    version: u8,
    flags: u8,
    raw_size: u32,
    compressed_size: u32,
    secret_count: u16,
    version_count: u16,
    raw_fnv1a64: u64,
    comp_fnv1a64: u64,
    fn compressionRatioBps(): u32;
}

export class RestoreReport {
    secrets_restored: usize,
    versions_restored: usize,
    revoked_tokens_restored: usize,
    raw_size: usize,
    compressed_size: usize,
    compression_ratio_bps: u32,
}

export fn fnv1a64Update(seed: u64, data: &[]u8): u64;
export fn fnv1a64(data: &[]u8): u64;
export fn dupSlice(alloc: std.mem.Allocator, src: &[]u8): ![]u8;
export fn freeSlice(alloc: std.mem.Allocator, buf: []u8);
export fn zeroAndFreeSlice(alloc: std.mem.Allocator, buf: []u8);
export fn constantTimeEql(a: &[]u8, b: &[]u8): bool;
export fn hexEncode(dst: []u8, src: &[]u8);
export fn hexNibble(ch: u8): u8?;
export fn hexDecodeAlloc(alloc: std.mem.Allocator, hex_str: &[]u8): ![]u8;
export fn formatU64Hex(buf: &mut [16]u8, value: u64): &[]u8;
export fn parseU64Hex(s: &[]u8): !u64;
export fn formatU32Dec(buf: &mut [16]u8, value: u32): &[]u8;
export fn buildAadAlloc(alloc: std.mem.Allocator, tenant_id: &[]u8, secret_name: &[]u8, version: u32): ![]u8;
export fn deriveInitialTenantSalt(alloc: std.mem.Allocator, master_key: &[]u8, tenant_id: &[]u8): ![SALT_LEN]u8;
export fn deriveTenantDek(alloc: std.mem.Allocator, master_key: &[]u8, tenant_salt: &[]u8, tenant_id: &[]u8): ![KEY_LEN]u8;
export fn deriveTenantTokenKey(alloc: std.mem.Allocator, master_key: &[]u8, tenant_salt: &[]u8, tenant_id: &[]u8): ![KEY_LEN]u8;
export fn deriveUniqueNonce(alloc: std.mem.Allocator, dek: [KEY_LEN]u8, nonce_counter: u64, version: u32, secret_name: &[]u8): ![NONCE_LEN]u8;
export class BinWriter {
    alloc: std.mem.Allocator,
    buf: std.ArrayListUnmanaged(u8),
    fn init(alloc: std.mem.Allocator): BinWriter;
    fn deinit(_: auto);
    fn writeU8(_: auto, v: u8): !void;
    fn writeU16(_: auto, v: u16): !void;
    fn writeU32(_: auto, v: u32): !void;
    fn writeU64(_: auto, v: u64): !void;
    fn writeFixed(_: auto, data: &[]u8): !void;
    fn writeSlice(_: auto, data: &[]u8): !void;
}

export class BinReader {
    data: &[]u8,
    pos: usize,
    fn init(data: &[]u8): BinReader;
    fn readU8(_: auto): !u8;
    fn readU16(_: auto): !u16;
    fn readU32(_: auto): !u32;
    fn readU64(_: auto): !u64;
    fn readFixed(_: auto, len: usize): !&[]u8;
    fn readSlice(_: auto): !&[]u8;
}

export class SecretVersionRecord {
    version: u32,
    nonce: [NONCE_LEN]u8,
    tag: [TAG_LEN]u8,
    ciphertext: []u8,
    created_at_ms: u64,
    retire_at_ms: u64,
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn isExpired(now_ms: u64): bool;
}

export class SecretEntry {
    tenant_id: []u8,
    name: []u8,
    current_version: u32,
    versions: std.ArrayListUnmanaged(SecretVersionRecord),
    fn init(alloc: std.mem.Allocator, tenant_id: &[]u8, name: &[]u8, current_version: u32): !SecretEntry;
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class TenantVault {
    tenant_id: []u8,
    tenant_salt: [SALT_LEN]u8,
    nonce_counter: u64,
    token_epoch: u64,
    next_token_seq: u64,
    fn init(alloc: std.mem.Allocator, tenant_id: &[]u8, salt: [SALT_LEN]u8): !TenantVault;
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class RevokedTokenEntry {
    tenant_id: []u8,
    token_id: []u8,
    revoked_at_ms: u64,
    fn init(alloc: std.mem.Allocator, tenant_id: &[]u8, token_id: &[]u8, revoked_at_ms: u64): !RevokedTokenEntry;
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export fn inspectArchiveHeader(archive: &[]u8): !ArchiveHeader;
export class SecretsBroker {
    alloc: std.mem.Allocator,
    master_key: []u8,
    default_grace_window_ms: u64,
    default_token_ttl_ms: u64,
    max_token_ttl_ms: u64,
    zstd_level: i32,
    max_archive_bytes: usize,
    tenants: std.ArrayListUnmanaged(TenantVault),
    secrets: std.ArrayListUnmanaged(SecretEntry),
    revoked_tokens: std.ArrayListUnmanaged(RevokedTokenEntry),
    fn init(alloc: std.mem.Allocator, master_key: &[]u8, cfg: SecretsBrokerConfig): !SecretsBroker;
    fn __cp_deinit(_: &mut SecretsBroker);
    fn deinit(_: auto);
    fn findTenantIndex(tenant_id: &[]u8): usize?;
    fn ensureTenantIndex(_: auto, tenant_id: &[]u8): !usize;
    fn findSecretIndex(tenant_id: &[]u8, name: &[]u8): usize?;
    fn isTokenRevoked(tenant_id: &[]u8, token_id: &[]u8): bool;
    fn encryptVersionRecord(_: auto, tenant_idx: usize, tenant_id: &[]u8, secret_name: &[]u8, version: u32, plaintext: &[]u8, now_ms: u64): !SecretVersionRecord;
    fn decryptVersionRecord(out_alloc: std.mem.Allocator, tenant_idx: usize, tenant_id: &[]u8, secret_name: &[]u8, rec: SecretVersionRecord): !DecryptedSecret;
    fn putSecret(_: auto, tenant_id: &[]u8, name: &[]u8, plaintext: &[]u8, now_ms: u64): !SecretVersionMeta;
    fn rotateSecret(_: auto, tenant_id: &[]u8, name: &[]u8, new_plaintext: &[]u8, now_ms: u64, grace_window_ms: u64): !RotateResult;
    fn getSecret(out_alloc: std.mem.Allocator, tenant_id: &[]u8, name: &[]u8, now_ms: u64): !DecryptedSecret;
    fn getSecretVersion(out_alloc: std.mem.Allocator, tenant_id: &[]u8, name: &[]u8, version: u32, now_ms: u64): !DecryptedSecret;
    fn pruneExpiredVersions(_: auto, tenant_id: &[]u8, now_ms: u64): PruneReport;
    fn deleteSecret(_: auto, tenant_id: &[]u8, name: &[]u8): !void;
    fn getSecretMetadata(tenant_id: &[]u8, name: &[]u8, now_ms: u64): !SecretMetadata;
    fn tenantStats(tenant_id: &[]u8): TenantStats;
    fn issueScopedToken(_: auto, out_alloc: std.mem.Allocator, req: IssueTokenRequest): !IssuedToken;
    fn verifyScopedToken(out_alloc: std.mem.Allocator, token: &[]u8, expected_tenant_id: &[]u8, required_scope_mask: u64, now_ms: u64): !VerifiedTokenClaims;
    fn revokeToken(_: auto, tenant_id: &[]u8, token_id: &[]u8, now_ms: u64): !void;
    fn revokeTenantTokens(_: auto, tenant_id: &[]u8): !u64;
    fn verifyAndGetSecret(out_alloc: std.mem.Allocator, token: &[]u8, tenant_id: &[]u8, secret_name: &[]u8, now_ms: u64): !DecryptedSecret;
    fn exportTenantArchive(out_alloc: std.mem.Allocator, tenant_id: &[]u8): ![]u8;
    fn importTenantArchive(_: auto, archive: &[]u8): !RestoreReport;
}

