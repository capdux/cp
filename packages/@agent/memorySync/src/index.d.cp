// Type definitions for CP

import { zstdCompressWithLevel, zstdDecompress } from "cap:pack";
import { ManagedVec, ManagedStringMap } from "cap:col";
export error MemorySyncError { OutOfMemory, EmptyTenantId, EmptyKey, PayloadTooLarge, EntryNotFound, TenantNotFound, InvalidZstdLevel, CompressionFailed, DecompressionFailed, InvalidColdFrame, UnsupportedFrameVersion, ChecksumMismatch, TenantMismatch }

export enum MemoryTier {
    Hot = 0,
    Warm = 1,
    Cold = 2
}

export enum EntryPriority {
    Low = 0,
    Normal = 1,
    High = 2,
    Pinned = 3
}

export class PoolConfig {
    hot_budget_bytes: usize,
    warm_budget_bytes: usize,
    hot_idle_ttl_ms: i64,
    warm_idle_ttl_ms: i64,
    zstd_level: i32,
    cold_zstd_level: i32,
    max_payload_bytes: usize,
    auto_enforce_budgets_on_put: bool,
}

export class TenantPolicy {
    warm_zstd_level: i32,
    cold_zstd_level: i32,
    hot_idle_ttl_ms: i64,
    warm_idle_ttl_ms: i64,
}

export fn fnv1a64(data: &[]u8): u64;
export fn fnv1a64Update(seed: u64, data: &[]u8): u64;
export fn dupeOrEmpty(alloc: std.mem.Allocator, src: &[]u8): ![]u8;
export fn freeIfNonEmpty(alloc: std.mem.Allocator, slice: []u8);
export fn validateZstdLevel(level: i32): !void;
export fn buildCompositeKey(alloc: std.mem.Allocator, tenant_id: &[]u8, entry_key: &[]u8): ![]u8;
export fn writeU32LeAt(dst: []u8, offset: usize, v: u32);
export fn writeU64LeAt(dst: []u8, offset: usize, v: u64);
export fn writeI64LeAt(dst: []u8, offset: usize, v: i64);
export fn readU32LeAt(src: &[]u8, offset: usize): u32;
export fn readU64LeAt(src: &[]u8, offset: usize): u64;
export fn readI64LeAt(src: &[]u8, offset: usize): i64;
export class ColdFrameHeader {
    version: u8,
    priority: EntryPriority,
    zstd_level: i32,
    flags: u8,
    entry_version: u64,
    created_at_ms: i64,
    last_access_ms: i64,
    raw_len: usize,
    raw_checksum: u64,
    tenant_id: &[]u8,
    entry_key: &[]u8,
    compressed_payload: &[]u8,
    frame_checksum: u64,
}

export class ColdArchiveFrame {
    tenant_id: []u8,
    entry_key: []u8,
    version: u64,
    raw_bytes: usize,
    compressed_bytes: usize,
    frame_bytes: []u8,
    fn compressionRatio(): f64;
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class ColdFrameBatch {
    frames: ManagedVec<ColdArchiveFrame>,
    fn init(alloc: std.mem.Allocator): ColdFrameBatch;
    fn empty(): ColdFrameBatch;
    fn len(): usize;
    fn totalRawBytes(): usize;
    fn totalFrameBytes(): usize;
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class DecodedColdFrame {
    tenant_id: []u8,
    entry_key: []u8,
    payload: []u8,
    entry_version: u64,
    priority: EntryPriority,
    created_at_ms: i64,
    last_access_ms: i64,
    raw_checksum: u64,
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export fn buildAms1FrameBytes(alloc: std.mem.Allocator, tenant_id: &[]u8, entry_key: &[]u8, entry_version: u64, priority: EntryPriority, zstd_level: i32, created_at_ms: i64, last_access_ms: i64, raw_len: usize, raw_checksum: u64, compressed_payload: &[]u8): ![]u8;
export fn encodeColdFrame(alloc: std.mem.Allocator, tenant_id: &[]u8, entry_key: &[]u8, payload: &[]u8, entry_version: u64, priority: EntryPriority, created_at_ms: i64, last_access_ms: i64, zstd_level: i32): !ColdArchiveFrame;
export fn inspectColdFrameHeader(frame_bytes: &[]u8): !ColdFrameHeader;
export fn decodeColdFramePayload(alloc: std.mem.Allocator, frame_bytes: &[]u8, max_payload_bytes: usize): !DecodedColdFrame;
export class GetResult {
    payload: []u8,
    version: u64,
    previous_tier: MemoryTier,
    promoted_from_warm: bool,
    priority: EntryPriority,
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class HydrateSummary {
    tenant_id: []u8,
    entry_key: []u8,
    version: u64,
    raw_bytes: usize,
    frame_bytes: usize,
    priority: EntryPriority,
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class TickReport {
    demoted_hot_to_warm: usize,
    evicted_warm_to_cold: usize,
    bytes_compressed_from_hot: usize,
    bytes_saved_in_warm: usize,
    bytes_freed_to_cold: usize,
}

export class PoolMetrics {
    hot_entries: usize,
    warm_entries: usize,
    cold_evicted_entries: usize,
    pending_cold_frames: usize,
    total_tenants: usize,
    hot_bytes: usize,
    warm_raw_bytes: usize,
    warm_compressed_bytes: usize,
    cold_raw_bytes: usize,
    cold_archived_bytes: usize,
    ram_saved_bytes: usize,
    effective_compression_ratio: f64,
    ram_savings_percent: f64,
    total_puts: u64,
    total_hot_hits: u64,
    total_warm_hits: u64,
    total_warm_promotions: u64,
    total_hot_to_warm: u64,
    total_warm_to_cold: u64,
    total_cold_hydrations: u64,
}

export class TenantTierStats {
    hot_entries: usize,
    warm_entries: usize,
    cold_evicted_entries: usize,
    pending_cold_frames: usize,
    hot_bytes: usize,
    warm_raw_bytes: usize,
    warm_compressed_bytes: usize,
    cold_raw_bytes: usize,
    ram_saved_bytes: usize,
    effective_compression_ratio: f64,
}

export class KeyList {
    keys: ManagedVec<[]u8>,
    fn empty(): KeyList;
    fn len(): usize;
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class MemoryEntry {
    composite_key: []u8,
    tenant_id: []u8,
    entry_key: []u8,
    tier: MemoryTier,
    priority: EntryPriority,
    version: u64,
    created_at_ms: i64,
    last_access_ms: i64,
    raw_len: usize,
    raw_checksum: u64,
    hot_data: []u8,
    warm_data: []u8,
    warm_zstd_level: i32,
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class TenantColdCounter {
    tenant_id: []u8,
    cold_evicted_entries: usize,
    cold_raw_bytes: usize,
    cold_archived_bytes: usize,
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class TenantPolicyEntry {
    tenant_id: []u8,
    policy: TenantPolicy,
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class DemoteCandidate {
    idx: usize,
    priority_rank: u8,
    last_access_ms: i64,
}

export fn candidateLessThan(_ctx: void, a: DemoteCandidate, b: DemoteCandidate): bool;
export class TieredMemoryPool {
    alloc: std.mem.Allocator,
    config: PoolConfig,
    entries: ManagedVec<MemoryEntry>,
    index_map: ManagedStringMap<usize>,
    pending_cold: ManagedVec<ColdArchiveFrame>,
    cold_counters: ManagedVec<TenantColdCounter>,
    cold_counter_map: ManagedStringMap<usize>,
    tenant_policies: ManagedVec<TenantPolicyEntry>,
    policy_map: ManagedStringMap<usize>,
    hot_entries: usize,
    warm_entries: usize,
    cold_evicted_entries: usize,
    hot_bytes: usize,
    warm_raw_bytes: usize,
    warm_compressed_bytes: usize,
    cold_raw_bytes: usize,
    cold_archived_bytes: usize,
    total_puts: u64,
    total_hot_hits: u64,
    total_warm_hits: u64,
    total_warm_promotions: u64,
    total_hot_to_warm: u64,
    total_warm_to_cold: u64,
    total_cold_hydrations: u64,
    active: bool,
    fn init(alloc: std.mem.Allocator): TieredMemoryPool;
    fn initWithConfig(alloc: std.mem.Allocator, config: PoolConfig): !TieredMemoryPool;
    fn __cp_deinit(_: &mut TieredMemoryPool);
    fn deinit(_: auto);
    fn setTenantPolicy(_: auto, tenant_id: &[]u8, policy: TenantPolicy): !void;
    fn getTenantPolicy(tenant_id: &[]u8): TenantPolicy;
    fn effectiveWarmLevel(tenant_id: &[]u8): i32;
    fn effectiveColdLevel(tenant_id: &[]u8): i32;
    fn effectiveHotTtlMs(tenant_id: &[]u8): i64;
    fn effectiveWarmTtlMs(tenant_id: &[]u8): i64;
    fn findEntryIndex(tenant_id: &[]u8, entry_key: &[]u8): usize?;
    fn getOrCreateColdCounter(_: auto, tenant_id: &[]u8): !usize;
    fn removeEntryAt(_: auto, idx: usize);
    fn demoteIndexToWarm(_: auto, idx: usize): !usize;
    fn evictIndexToCold(_: auto, idx: usize): !usize;
    fn put(_: auto, tenant_id: &[]u8, key: &[]u8, payload: &[]u8, now_ms: i64, priority: EntryPriority): !u64;
    fn get(_: auto, alloc: std.mem.Allocator, tenant_id: &[]u8, key: &[]u8, now_ms: i64): !GetResult;
    fn peekTier(tenant_id: &[]u8, key: &[]u8): MemoryTier?;
    fn exists(tenant_id: &[]u8, key: &[]u8): bool;
    fn demoteEntryToWarm(_: auto, tenant_id: &[]u8, key: &[]u8): !bool;
    fn evictEntryToCold(_: auto, tenant_id: &[]u8, key: &[]u8): !bool;
    fn delete(_: auto, tenant_id: &[]u8, key: &[]u8): bool;
    fn deleteTenant(_: auto, tenant_id: &[]u8): usize;
    fn enforceBudgets(_: auto, now_ms: i64, protect_tenant: &[]u8, protect_key: &[]u8): !TickReport;
    fn tick(_: auto, now_ms: i64): !TickReport;
    fn exportColdFrames(_: auto, alloc: std.mem.Allocator, tenant_id: &[]u8): !ColdFrameBatch;
    fn exportAllColdFrames(_: auto, alloc: std.mem.Allocator): !ColdFrameBatch;
    fn pendingColdFrameCount(tenant_id: &[]u8): usize;
    fn hydrateColdFrame(_: auto, alloc: std.mem.Allocator, frame_bytes: &[]u8, now_ms: i64): !HydrateSummary;
    fn hydrateColdFrameForTenant(_: auto, alloc: std.mem.Allocator, expected_tenant_id: &[]u8, frame_bytes: &[]u8, now_ms: i64): !HydrateSummary;
    fn metrics(): PoolMetrics;
    fn tenantStats(tenant_id: &[]u8): TenantTierStats;
    fn listTenantKeys(alloc: std.mem.Allocator, tenant_id: &[]u8): !KeyList;
}

