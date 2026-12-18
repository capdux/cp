// Type definitions for CP

import { zstdCompressWithLevel, zstdDecompress } from "cap:pack";
export error AuditError { OutOfMemory, EmptyTenantId, EmptyActorId, EmptyAction, TenantNotFound, DuplicateTenant, EventIndexOutOfBounds, TamperDetected, InvalidZstdLevel, CompressionFailed, DecompressionFailed, InvalidArchive, UnsupportedArchiveVersion, ChecksumMismatch, TenantMismatch }

export enum AuditCategory {
    ToolExec = 0,
    CodePatch = 1,
    VaultAccess = 2,
    EgressRelay = 3,
    HitlDecision = 4,
    BudgetEvent = 5,
    AuthEvent = 6
}

export enum VerifyFailureReason {
    None = 0,
    SequenceGap = 1,
    PrevHashMismatch = 2,
    EntryHashMismatch = 3
}

export class AuditEventInput {
    ts_ms: i64,
    category: AuditCategory,
    actor_id: &[]u8,
    action: &[]u8,
    summary: &[]u8,
}

export class AuditEvent {
    seq: u64,
    ts_ms: i64,
    category: AuditCategory,
    actor_id: []u8,
    action: []u8,
    summary: []u8,
    redacted_count: u32,
    prev_hash: [32]u8,
    entry_hash: [32]u8,
    fn clone(alloc: std.mem.Allocator): !AuditEvent;
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class VerifyReport {
    ok: bool,
    total_events: usize,
    verified_events: usize,
    failed_index: usize?,
    failed_seq: u64?,
    reason: VerifyFailureReason,
    head_hash: [32]u8,
}

export class TenantAuditStats {
    total_events: usize,
    total_redacted: u64,
    first_ts_ms: i64,
    last_ts_ms: i64,
    head_hash: [32]u8,
}

export class AuditQuery {
    category: AuditCategory?,
    actor_id: (&[]u8)?,
    action_prefix: (&[]u8)?,
    from_ts_ms: i64?,
    to_ts_ms: i64?,
    limit: usize,
}

export class AuditQueryResult {
    events: std.ArrayListUnmanaged(AuditEvent),
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class RedactionResult {
    text: []u8,
    redacted_count: u32,
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class ArchiveHeader {
    version: u8,
    flags: u8,
    raw_size: u32,
    compressed_size: u32,
    raw_checksum: u64,
    frame_checksum: u64,
    zstd_level: i32,
    compressed_payload: &[]u8,
}

export class AuditArchive {
    bytes: []u8,
    event_count: usize,
    raw_size: usize,
    compressed_size: usize,
    compression_ratio: f64,
    raw_checksum: u64,
    frame_checksum: u64,
    head_hash: [32]u8,
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class TenantChain {
    tenant_id: []u8,
    events: std.ArrayListUnmanaged(AuditEvent),
    next_seq: u64,
    head_hash: [32]u8,
    total_redacted: u64,
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export fn hashEql(a: [32]u8, b: [32]u8): bool;
export fn hashToHex(hash: [32]u8): [64]u8;
export fn feedU32LE(hasher: &mut std.crypto.hash.sha2.Sha256, v: u32);
export fn feedU64LE(hasher: &mut std.crypto.hash.sha2.Sha256, v: u64);
export fn feedLenPrefixed(hasher: &mut std.crypto.hash.sha2.Sha256, s: &[]u8);
export fn computeEventHash(tenant_id: &[]u8, seq: u64, ts_ms: i64, category: AuditCategory, actor_id: &[]u8, action: &[]u8, summary: &[]u8, redacted_count: u32, prev_hash: [32]u8): [32]u8;
export fn fnv1a64Update(seed: u64, data: &[]u8): u64;
export fn fnv1a64(data: &[]u8): u64;
export fn validateZstdLevel(level: i32): !void;
export fn dupSlice(alloc: std.mem.Allocator, s: &[]u8): ![]u8;
export fn writeU32LE(buf: []u8, offset: usize, v: u32);
export fn writeI32LE(buf: []u8, offset: usize, v: i32);
export fn writeU64LE(buf: []u8, offset: usize, v: u64);
export fn readU32LE(buf: &[]u8, offset: usize): u32;
export fn readI32LE(buf: &[]u8, offset: usize): i32;
export fn readU64LE(buf: &[]u8, offset: usize): u64;
export fn appendU8(alloc: std.mem.Allocator, out: &mut std.ArrayListUnmanaged(u8), v: u8): !void;
export fn appendU32LE(alloc: std.mem.Allocator, out: &mut std.ArrayListUnmanaged(u8), v: u32): !void;
export fn appendU64LE(alloc: std.mem.Allocator, out: &mut std.ArrayListUnmanaged(u8), v: u64): !void;
export fn appendI64LE(alloc: std.mem.Allocator, out: &mut std.ArrayListUnmanaged(u8), v: i64): !void;
export fn appendBytes(alloc: std.mem.Allocator, out: &mut std.ArrayListUnmanaged(u8), s: &[]u8): !void;
export fn isAsciiAlpha(c: u8): bool;
export fn isAsciiUpperOrDigit(c: u8): bool;
export fn isAsciiDigit(c: u8): bool;
export fn isWordChar(c: u8): bool;
export fn isTokenChar(c: u8): bool;
export fn isBearerTokenChar(c: u8): bool;
export fn toLowerAscii(c: u8): u8;
export fn startsWithCaseInsensitive(s: &[]u8, pos: usize, needle: &[]u8): bool;
export fn startsWithExact(s: &[]u8, pos: usize, needle: &[]u8): bool;
export fn isBoundaryBefore(s: &[]u8, pos: usize): bool;
export fn scanTokenEnd(s: &[]u8, start: usize): usize;
export fn matchBearerSecret(s: &[]u8, pos: usize): usize;
export fn matchPrefixedSecret(s: &[]u8, pos: usize): usize;
export class KvSecretMatch {
    prefix_len: usize,
    total_len: usize,
}

export fn matchKeyValueSecret(s: &[]u8, pos: usize): KvSecretMatch?;
export fn redactSecrets(alloc: std.mem.Allocator, input: &[]u8): !RedactionResult;
export fn appendJsonEscaped(alloc: std.mem.Allocator, out: &mut std.ArrayListUnmanaged(u8), s: &[]u8): !void;
export fn appendU64Decimal(alloc: std.mem.Allocator, out: &mut std.ArrayListUnmanaged(u8), val: u64): !void;
export fn appendI64Decimal(alloc: std.mem.Allocator, out: &mut std.ArrayListUnmanaged(u8), val: i64): !void;
export fn appendEventNdjsonLine(alloc: std.mem.Allocator, out: &mut std.ArrayListUnmanaged(u8), tenant_id: &[]u8, ev: &AuditEvent): !void;
export class BinCursor {
    data: &[]u8,
    pos: usize,
    fn readU8(_: auto): !u8;
    fn readU32(_: auto): !u32;
    fn readU64(_: auto): !u64;
    fn readI64(_: auto): !i64;
    fn readHash(_: auto): ![32]u8;
    fn readBytesOwned(_: auto, alloc: std.mem.Allocator): ![]u8;
}

export fn serializeChainPayload(alloc: std.mem.Allocator, chain: &TenantChain): ![]u8;
export fn deserializeChainPayload(alloc: std.mem.Allocator, plain: &[]u8): !TenantChain;
export fn inspectArchiveHeader(archive_bytes: &[]u8): !ArchiveHeader;
export fn verifyChainIntegrity(chain: &TenantChain): VerifyReport;
export fn eventMatchesQuery(ev: &AuditEvent, q: AuditQuery): bool;
export class AuditTrailHub {
    alloc: std.mem.Allocator,
    auto_redact: bool,
    zstd_level: i32,
    max_archive_bytes: usize,
    chains: std.ArrayListUnmanaged(TenantChain),
    tenant_index: std.StringHashMapUnmanaged(usize),
    fn init(alloc: std.mem.Allocator): AuditTrailHub;
    fn initWithOptions(alloc: std.mem.Allocator, auto_redact: bool, zstd_level: i32, max_archive_bytes: usize): !AuditTrailHub;
    fn __cp_deinit(_: &mut AuditTrailHub);
    fn deinit(_: auto);
    fn releaseAll(_: auto);
    fn setAutoRedact(_: auto, enabled: bool);
    fn isAutoRedact(): bool;
    fn requireTenantIndex(tenant_id: &[]u8): !usize;
    fn getOrCreateTenantIndex(_: auto, tenant_id: &[]u8): !usize;
    fn recordEvent(_: auto, tenant_id: &[]u8, input: AuditEventInput): !u64;
    fn inspectTenantChain(tenant_id: &[]u8): !VerifyReport;
    fn verifyTenantChain(tenant_id: &[]u8): !VerifyReport;
    fn getEvent(tenant_id: &[]u8, index: usize): !&AuditEvent;
    fn getEventMut(_: auto, tenant_id: &[]u8, index: usize): !&mut AuditEvent;
    fn tenantEventCount(tenant_id: &[]u8): usize;
    fn tenantHeadHash(tenant_id: &[]u8): ![32]u8;
    fn tenantStats(tenant_id: &[]u8): !TenantAuditStats;
    fn totalTenants(): usize;
    fn totalEvents(): usize;
    fn deleteTenant(_: auto, tenant_id: &[]u8): bool;
    fn queryEvents(out_alloc: std.mem.Allocator, tenant_id: &[]u8, query: AuditQuery): !AuditQueryResult;
    fn exportNdjson(out_alloc: std.mem.Allocator, tenant_id: &[]u8, query: AuditQuery): ![]u8;
    fn exportArchive(out_alloc: std.mem.Allocator, tenant_id: &[]u8): !AuditArchive;
    fn importArchive(_: auto, expected_tenant_id: &[]u8, archive_bytes: &[]u8, overwrite_existing: bool): !VerifyReport;
}

