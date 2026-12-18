// Type definitions for CP

import { zstdCompressWithLevel, zstdDecompress } from "cap:pack";
export error ToolCacheError { OutOfMemory, InvalidConfig, EmptyTenantId, EmptyToolName, EmptyCallerId, EmptyTag, EmptyCacheKey, InvalidTtl, InvalidSwrWindow, InvalidBudget, InvalidEntryLimit, TenantNotFound, TenantCapacityExceeded, EntryTooLarge, EntryNotFound, EntryCapacityExceeded, TooManyTags, InFlightNotFound, InFlightCapacityExceeded, InFlightWaiterCapacityExceeded, InFlightLeaderMismatch, InFlightAlreadyCompleted, InvalidArchive, UnsupportedArchiveVersion, ChecksumMismatch, CompressionFailed, DecompressionFailed }

export enum CacheScope {
    TenantPrivate,
    GlobalReadOnly
}

export enum LookupOutcome {
    FreshHit,
    StaleHit,
    NegativeHit,
    Miss
}

export enum InFlightRole {
    Leader,
    CoalescedWaiter
}

export enum EvictionReason {
    GlobalByteBudget,
    TenantByteBudget,
    GlobalEntryLimit,
    TenantEntryLimit,
    Expired,
    TagInvalidated,
    ManualDelete,
    Replaced
}

export enum CacheAuditKind {
    Put,
    NegativePut,
    HitFresh,
    HitStale,
    HitNegative,
    Miss,
    EvictLru,
    ExpireSweep,
    InvalidateTag,
    InvalidateTool,
    InvalidateTenant,
    InFlightStart,
    InFlightCoalesce,
    InFlightComplete,
    InFlightFail,
    ArchiveExport,
    ArchiveRestore
}

export class ToolCacheConfig {
    max_global_bytes: usize,
    default_tenant_max_bytes: usize,
    max_entry_bytes: usize,
    max_entries: usize,
    default_tenant_max_entries: usize,
    max_tenants: usize,
    max_tags_per_entry: usize,
    max_inflight_keys: usize,
    max_inflight_waiters: usize,
    max_audit_events: usize,
    default_ttl_ms: i64,
    default_swr_window_ms: i64,
    default_negative_ttl_ms: i64,
    default_inflight_lease_ms: i64,
    zstd_level: i32,
    max_archive_bytes: usize,
    fn validate(): !void;
}

export class TenantQuotaInput {
    max_bytes: usize,
    max_entries: usize,
}

export class TenantQuotaView {
    alloc: std.mem.Allocator,
    tenant_id: []u8,
    max_bytes: usize,
    max_entries: usize,
    used_bytes: usize,
    entry_count: usize,
    freed: bool,
    fn deinit(_: auto);
    fn __cp_deinit(_: &mut TenantQuotaView);
}

export class ToolPolicyInput {
    tool_name: &[]u8,
    default_scope: CacheScope,
    ttl_ms: i64,
    swr_window_ms: i64,
    negative_ttl_ms: i64,
    allow_negative_cache: bool,
    allow_singleflight: bool,
    max_entry_bytes: usize,
    estimated_cost_micros: u64,
}

export class ToolPolicyView {
    alloc: std.mem.Allocator,
    tool_name: []u8,
    default_scope: CacheScope,
    ttl_ms: i64,
    swr_window_ms: i64,
    negative_ttl_ms: i64,
    allow_negative_cache: bool,
    allow_singleflight: bool,
    max_entry_bytes: usize,
    estimated_cost_micros: u64,
    freed: bool,
    fn deinit(_: auto);
    fn __cp_deinit(_: &mut ToolPolicyView);
}

export class CacheKeyInput {
    scope: CacheScope,
    tenant_id: &[]u8,
    tool_name: &[]u8,
    canonical_args: &[]u8,
    args_hash_override: u64,
}

export class CachePutInput {
    scope: CacheScope,
    tenant_id: &[]u8,
    tool_name: &[]u8,
    canonical_args: &[]u8,
    args_hash_override: u64,
    payload: &[]u8,
    content_type: &[]u8,
    tags: &[]&[]u8,
    ttl_ms_override: i64,
    swr_window_ms_override: i64,
    origin_latency_ms: u64,
    now_ms: i64,
}

export class NegativePutInput {
    scope: CacheScope,
    tenant_id: &[]u8,
    tool_name: &[]u8,
    canonical_args: &[]u8,
    args_hash_override: u64,
    error_code: &[]u8,
    error_message: &[]u8,
    tags: &[]&[]u8,
    negative_ttl_ms_override: i64,
    origin_latency_ms: u64,
    now_ms: i64,
}

export class LookupResult {
    alloc: std.mem.Allocator,
    outcome: LookupOutcome,
    cache_key: []u8,
    scope: CacheScope,
    tenant_id: []u8,
    tool_name: []u8,
    payload: []u8,
    content_type: []u8,
    error_code: []u8,
    error_message: []u8,
    is_negative: bool,
    needs_background_refresh: bool,
    version: u64,
    hit_count: u64,
    created_at_ms: i64,
    fresh_until_ms: i64,
    stale_until_ms: i64,
    remaining_fresh_ms: i64,
    remaining_stale_ms: i64,
    entry_bytes: usize,
    origin_latency_ms: u64,
    payload_hash: u64,
    freed: bool,
    fn deinit(_: auto);
    fn __cp_deinit(_: &mut LookupResult);
}

export class PutReceipt {
    alloc: std.mem.Allocator,
    cache_key: []u8,
    entry_bytes: usize,
    version: u64,
    replaced: bool,
    evicted_count: usize,
    evicted_bytes: usize,
    fresh_until_ms: i64,
    stale_until_ms: i64,
    freed: bool,
    fn deinit(_: auto);
    fn __cp_deinit(_: &mut PutReceipt);
}

export class InvalidationReport {
    removed_entries: usize,
    reclaimed_bytes: usize,
}

export class SweepReport {
    expired_entries: usize,
    reclaimed_bytes: usize,
    reclaimed_inflight: usize,
}

export class InFlightBeginInput {
    scope: CacheScope,
    tenant_id: &[]u8,
    tool_name: &[]u8,
    canonical_args: &[]u8,
    args_hash_override: u64,
    caller_id: &[]u8,
    lease_ttl_ms: i64,
    now_ms: i64,
}

export class InFlightTicket {
    alloc: std.mem.Allocator,
    role: InFlightRole,
    flight_id: u64,
    cache_key: []u8,
    leader_caller_id: []u8,
    waiter_position: usize,
    total_waiters: usize,
    started_at_ms: i64,
    lease_expires_at_ms: i64,
    freed: bool,
    fn deinit(_: auto);
    fn __cp_deinit(_: &mut InFlightTicket);
}

export class InFlightCompleteInput {
    cache_key: &[]u8,
    leader_caller_id: &[]u8,
    payload: &[]u8,
    content_type: &[]u8,
    tags: &[]&[]u8,
    ttl_ms_override: i64,
    swr_window_ms_override: i64,
    origin_latency_ms: u64,
    is_negative: bool,
    error_code: &[]u8,
    error_message: &[]u8,
    now_ms: i64,
}

export class InFlightCompleteReceipt {
    alloc: std.mem.Allocator,
    flight_id: u64,
    cache_key: []u8,
    coalesced_waiters: usize,
    waiter_ids: [][]u8,
    put_entry_bytes: usize,
    evicted_count: usize,
    evicted_bytes: usize,
    freed: bool,
    fn deinit(_: auto);
    fn __cp_deinit(_: &mut InFlightCompleteReceipt);
}

export class InFlightFailReceipt {
    alloc: std.mem.Allocator,
    flight_id: u64,
    cache_key: []u8,
    released_waiters: usize,
    waiter_ids: [][]u8,
    reason: []u8,
    freed: bool,
    fn deinit(_: auto);
    fn __cp_deinit(_: &mut InFlightFailReceipt);
}

export class InFlightView {
    alloc: std.mem.Allocator,
    flight_id: u64,
    cache_key: []u8,
    scope: CacheScope,
    tenant_id: []u8,
    tool_name: []u8,
    leader_caller_id: []u8,
    waiter_count: usize,
    started_at_ms: i64,
    lease_expires_at_ms: i64,
    freed: bool,
    fn deinit(_: auto);
    fn __cp_deinit(_: &mut InFlightView);
}

export class InFlightList {
    alloc: std.mem.Allocator,
    items: []InFlightView,
    freed: bool,
    fn deinit(_: auto);
    fn __cp_deinit(_: &mut InFlightList);
}

export class CacheEntrySummary {
    alloc: std.mem.Allocator,
    cache_key: []u8,
    scope: CacheScope,
    tenant_id: []u8,
    tool_name: []u8,
    is_negative: bool,
    entry_bytes: usize,
    version: u64,
    hit_count: u64,
    last_access_seq: u64,
    created_at_ms: i64,
    fresh_until_ms: i64,
    stale_until_ms: i64,
    tag_count: usize,
    freed: bool,
    fn deinit(_: auto);
    fn __cp_deinit(_: &mut CacheEntrySummary);
}

export class CacheEntryList {
    alloc: std.mem.Allocator,
    items: []CacheEntrySummary,
    freed: bool,
    fn deinit(_: auto);
    fn __cp_deinit(_: &mut CacheEntryList);
}

export class CacheStats {
    tenant_count: usize,
    policy_count: usize,
    entry_count: usize,
    global_entry_count: usize,
    negative_entry_count: usize,
    used_bytes: usize,
    max_global_bytes: usize,
    fresh_hits: u64,
    stale_hits: u64,
    negative_hits: u64,
    misses: u64,
    total_lookups: u64,
    hit_rate_bps: u32,
    evictions_lru: u64,
    evictions_expired: u64,
    invalidations_tag: u64,
    invalidations_manual: u64,
    inflight_active: usize,
    inflight_leaders: u64,
    inflight_coalesced_waiters: u64,
    inflight_failures: u64,
    saved_latency_ms: u64,
    saved_cost_micros: u64,
}

export class TenantCacheStats {
    alloc: std.mem.Allocator,
    tenant_id: []u8,
    entry_count: usize,
    negative_entry_count: usize,
    used_bytes: usize,
    max_bytes: usize,
    max_entries: usize,
    fresh_hits: u64,
    stale_hits: u64,
    negative_hits: u64,
    misses: u64,
    evictions_lru: u64,
    invalidations: u64,
    saved_latency_ms: u64,
    saved_cost_micros: u64,
    freed: bool,
    fn deinit(_: auto);
    fn __cp_deinit(_: &mut TenantCacheStats);
}

export class CacheAuditEvent {
    alloc: std.mem.Allocator,
    seq: u64,
    timestamp_ms: i64,
    kind: CacheAuditKind,
    tenant_id: []u8,
    tool_name: []u8,
    cache_key: []u8,
    detail: []u8,
    freed: bool,
    fn deinit(_: auto);
    fn __cp_deinit(_: &mut CacheAuditEvent);
}

export class CacheAuditList {
    alloc: std.mem.Allocator,
    items: []CacheAuditEvent,
    freed: bool,
    fn deinit(_: auto);
    fn __cp_deinit(_: &mut CacheAuditList);
}

export class ArchiveHeader {
    version: u8,
    flags: u8,
    tenant_count: u16,
    policy_count: u16,
    entry_count: u16,
    raw_size: u32,
    compressed_size: u32,
    raw_fnv1a64: u64,
    compressed_fnv1a64: u64,
}

export class RestoreReport {
    tenants_restored: usize,
    policies_restored: usize,
    entries_restored: usize,
    entries_skipped_expired: usize,
    restored_bytes: usize,
    raw_size: u32,
    compressed_size: u32,
}

export fn fnv1a64(data: &[]u8): u64;
export fn computePayloadHash(data: &[]u8): u64;
export fn canonicalizeArgs(alloc: std.mem.Allocator, raw_args: &[]u8): ![]u8;
export fn computeCanonicalArgsHash(raw_args: &[]u8): u64;
export fn buildCanonicalCacheKey(alloc: std.mem.Allocator, scope: CacheScope, tenant_id: &[]u8, tool_name: &[]u8, args_hash: u64): ![]u8;
export fn dupStr(alloc: std.mem.Allocator, s: &[]u8): ![]u8;
export fn dupStrSlice(alloc: std.mem.Allocator, src: &[]&[]u8): ![][]u8;
export fn dupOwnedStrSlice(alloc: std.mem.Allocator, src: &[][]u8): ![][]u8;
export fn computeEntryBytes(cache_key: &[]u8, tenant_id: &[]u8, tool_name: &[]u8, payload: &[]u8, content_type: &[]u8, error_code: &[]u8, error_message: &[]u8, tags: &[]&[]u8): usize;
export fn computeOwnedEntryBytes(cache_key: &[]u8, tenant_id: &[]u8, tool_name: &[]u8, payload: &[]u8, content_type: &[]u8, error_code: &[]u8, error_message: &[]u8, tags: &[][]u8): usize;
export class BinWriter {
    alloc: std.mem.Allocator,
    buf: std.ArrayListUnmanaged(u8),
    fn init(alloc: std.mem.Allocator): BinWriter;
    fn deinit(_: auto);
    fn writeU8(_: auto, v: u8): !void;
    fn writeBool(_: auto, v: bool): !void;
    fn writeU32LE(_: auto, v: u32): !void;
    fn writeU64LE(_: auto, v: u64): !void;
    fn writeI64LE(_: auto, v: i64): !void;
    fn writeStr(_: auto, s: &[]u8): !void;
    fn toOwnedSlice(_: auto): ![]u8;
}

export class BinReader {
    data: &[]u8,
    pos: usize,
    fn readU8(_: auto): !u8;
    fn readBool(_: auto): !bool;
    fn readU32LE(_: auto): !u32;
    fn readU64LE(_: auto): !u64;
    fn readI64LE(_: auto): !i64;
    fn readStrOwned(_: auto, alloc: std.mem.Allocator): ![]u8;
}

export fn inspectArchiveHeader(archive: &[]u8): !ArchiveHeader;
export class ToolPolicyRecord {
    tool_name: []u8,
    default_scope: CacheScope,
    ttl_ms: i64,
    swr_window_ms: i64,
    negative_ttl_ms: i64,
    allow_negative_cache: bool,
    allow_singleflight: bool,
    max_entry_bytes: usize,
    estimated_cost_micros: u64,
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class TenantBucketRecord {
    tenant_id: []u8,
    max_bytes: usize,
    max_entries: usize,
    used_bytes: usize,
    entry_count: usize,
    negative_entry_count: usize,
    fresh_hits: u64,
    stale_hits: u64,
    negative_hits: u64,
    misses: u64,
    evictions_lru: u64,
    invalidations: u64,
    saved_latency_ms: u64,
    saved_cost_micros: u64,
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class CacheEntryRecord {
    cache_key: []u8,
    scope: CacheScope,
    tenant_id: []u8,
    tool_name: []u8,
    args_hash: u64,
    payload: []u8,
    content_type: []u8,
    is_negative: bool,
    error_code: []u8,
    error_message: []u8,
    tags: [][]u8,
    version: u64,
    hit_count: u64,
    last_access_seq: u64,
    created_at_ms: i64,
    fresh_until_ms: i64,
    stale_until_ms: i64,
    entry_bytes: usize,
    origin_latency_ms: u64,
    payload_hash: u64,
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn hasTag(tag: &[]u8): bool;
}

export class InFlightRecord {
    flight_id: u64,
    cache_key: []u8,
    scope: CacheScope,
    tenant_id: []u8,
    tool_name: []u8,
    args_hash: u64,
    leader_caller_id: []u8,
    waiters: std.ArrayListUnmanaged([]u8),
    started_at_ms: i64,
    lease_expires_at_ms: i64,
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class AuditEventRecord {
    seq: u64,
    timestamp_ms: i64,
    kind: CacheAuditKind,
    tenant_id: []u8,
    tool_name: []u8,
    cache_key: []u8,
    detail: []u8,
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class ToolCacheEngine {
    alloc: std.mem.Allocator,
    config: ToolCacheConfig,
    tenants: std.ArrayListUnmanaged(TenantBucketRecord),
    policies: std.ArrayListUnmanaged(ToolPolicyRecord),
    entries: std.ArrayListUnmanaged(CacheEntryRecord),
    inflights: std.ArrayListUnmanaged(InFlightRecord),
    audits: std.ArrayListUnmanaged(AuditEventRecord),
    used_bytes: usize,
    lru_clock: u64,
    next_version: u64,
    next_flight_id: u64,
    next_audit_seq: u64,
    fresh_hits: u64,
    stale_hits: u64,
    negative_hits: u64,
    misses: u64,
    evictions_lru: u64,
    evictions_expired: u64,
    invalidations_tag: u64,
    invalidations_manual: u64,
    inflight_leaders: u64,
    inflight_coalesced_waiters: u64,
    inflight_failures: u64,
    saved_latency_ms: u64,
    saved_cost_micros: u64,
    freed: bool,
    fn init(alloc: std.mem.Allocator): ToolCacheEngine;
    fn initWithConfig(alloc: std.mem.Allocator, config: ToolCacheConfig): !ToolCacheEngine;
    fn deinit(_: auto);
    fn __cp_deinit(_: &mut ToolCacheEngine);
    fn clearAllInternal(_: auto);
    fn findTenantIndex(tenant_id: &[]u8): usize?;
    fn ensureTenantIndex(_: auto, tenant_id: &[]u8): !usize;
    fn findPolicyIndex(tool_name: &[]u8): usize?;
    fn findEntryIndex(cache_key: &[]u8): usize?;
    fn findInFlightIndex(cache_key: &[]u8): usize?;
    fn recordAudit(_: auto, timestamp_ms: i64, kind: CacheAuditKind, tenant_id: &[]u8, tool_name: &[]u8, cache_key: &[]u8, detail: &[]u8);
    fn resolveArgsHash(canonical_args: &[]u8, args_hash_override: u64): u64;
    fn resolveBucketTenant(scope: CacheScope, tenant_id: &[]u8): !&[]u8;
    fn removeEntryAt(_: auto, idx: usize): usize;
    fn findLruVictimForTenant(tenant_id: &[]u8): usize?;
    fn findLruVictimGlobal(): usize?;
    fn evictForTenantBudget(_: auto, tenant_id: &[]u8, needed_bytes: usize, now_ms: i64, evicted_count: &mut usize, evicted_bytes: &mut usize);
    fn evictForGlobalBudget(_: auto, needed_bytes: usize, now_ms: i64, evicted_count: &mut usize, evicted_bytes: &mut usize);
    fn setTenantQuota(_: auto, tenant_id: &[]u8, quota: TenantQuotaInput, now_ms: i64): !usize;
    fn getTenantQuota(out_alloc: std.mem.Allocator, tenant_id: &[]u8): !TenantQuotaView;
    fn setToolPolicy(_: auto, input: ToolPolicyInput): !void;
    fn getToolPolicy(out_alloc: std.mem.Allocator, tool_name: &[]u8): ToolPolicyView?;
    fn removeToolPolicy(_: auto, tool_name: &[]u8): bool;
    fn effectiveMaxEntryBytes(tool_name: &[]u8): usize;
    fn effectiveTtlAndSwr(tool_name: &[]u8, ttl_override: i64, swr_override: i64): struct { ttl_ms: i64, swr_ms: i64 };
    fn effectiveNegativeTtl(tool_name: &[]u8, neg_override: i64): i64;
    fn effectiveCostMicros(tool_name: &[]u8): u64;
    fn insertOrReplaceEntry(_: auto, out_alloc: std.mem.Allocator, scope: CacheScope, bucket_tenant: &[]u8, tool_name: &[]u8, args_hash: u64, cache_key: &[]u8, payload: &[]u8, content_type: &[]u8, is_negative: bool, error_code: &[]u8, error_message: &[]u8, tags: &[]&[]u8, ttl_ms: i64, swr_window_ms: i64, origin_latency_ms: u64, now_ms: i64): !PutReceipt;
    fn put(_: auto, out_alloc: std.mem.Allocator, input: CachePutInput): !PutReceipt;
    fn putNegative(_: auto, out_alloc: std.mem.Allocator, input: NegativePutInput): !PutReceipt;
    fn lookup(_: auto, out_alloc: std.mem.Allocator, key_input: CacheKeyInput, now_ms: i64): !LookupResult;
    fn buildMissResult(out_alloc: std.mem.Allocator, cache_key: &[]u8, scope: CacheScope, bucket_tenant: &[]u8, tool_name: &[]u8): !LookupResult;
    fn deleteKey(_: auto, cache_key: &[]u8, now_ms: i64): bool;
    fn invalidateTag(_: auto, tag: &[]u8, tenant_id: &[]u8, now_ms: i64): !InvalidationReport;
    fn invalidateTool(_: auto, tool_name: &[]u8, tenant_id: &[]u8, now_ms: i64): !InvalidationReport;
    fn invalidateTenant(_: auto, tenant_id: &[]u8, now_ms: i64): !InvalidationReport;
    fn sweepExpired(_: auto, now_ms: i64): SweepReport;
    fn listEntries(out_alloc: std.mem.Allocator, tenant_id: &[]u8): !CacheEntryList;
    fn reclaimExpiredInFlight(_: auto, now_ms: i64): usize;
    fn beginInFlight(_: auto, out_alloc: std.mem.Allocator, input: InFlightBeginInput): !InFlightTicket;
    fn completeInFlight(_: auto, out_alloc: std.mem.Allocator, input: InFlightCompleteInput): !InFlightCompleteReceipt;
    fn failInFlight(_: auto, out_alloc: std.mem.Allocator, cache_key: &[]u8, leader_caller_id: &[]u8, reason: &[]u8, now_ms: i64): !InFlightFailReceipt;
    fn listInFlight(out_alloc: std.mem.Allocator): !InFlightList;
    fn stats(): CacheStats;
    fn tenantStats(out_alloc: std.mem.Allocator, tenant_id: &[]u8): !TenantCacheStats;
    fn listAuditEvents(out_alloc: std.mem.Allocator, limit: usize): !CacheAuditList;
    fn renderMarkdownReport(out_alloc: std.mem.Allocator, now_ms: i64): ![]u8;
    fn encodeRawPayload(out_alloc: std.mem.Allocator, filter_tenant: &[]u8): ![]u8;
    fn buildArchiveFrame(out_alloc: std.mem.Allocator, raw: &[]u8, tenant_count: u16, policy_count: u16, entry_count: u16, zstd_level: i32): ![]u8;
    fn exportArchive(out_alloc: std.mem.Allocator): ![]u8;
    fn exportArchiveWithLevel(out_alloc: std.mem.Allocator, zstd_level: i32): ![]u8;
    fn exportTenantArchive(out_alloc: std.mem.Allocator, tenant_id: &[]u8): ![]u8;
    fn exportTenantArchiveWithLevel(out_alloc: std.mem.Allocator, tenant_id: &[]u8, zstd_level: i32): ![]u8;
    fn restoreFromArchive(_: auto, archive: &[]u8, now_ms: i64): !RestoreReport;
}

export enum ToolSideEffectMode {
    PureReadOnly,
    IdempotentWrite,
    NonIdempotentBypass
}

export fn isSideEffectCacheable(mode: ToolSideEffectMode): bool;
