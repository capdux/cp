// Type definitions for CP

import { zstdCompressWithLevel, zstdDecompress } from "cap:pack";
export error QuotaError { OutOfMemory, EmptyTenantId, InvalidQuotaLimits, InvalidClusterPolicy, InvalidLeaseTtl, InvalidZstdLevel, TenantNotFound, LeaseNotFound, TenantSuspended, ConcurrencyLimitExceeded, RateLimitExceeded, MemoryQuotaExceeded, StorageQuotaExceeded, DailyCostQuotaExceeded, ClusterOverloaded, CompressionFailed, DecompressionFailed, InvalidArchive, UnsupportedArchiveVersion, ChecksumMismatch }

export enum TenantTier {
    Free,
    Pro,
    Enterprise,
    Custom
}

export class QuotaLimits {
    max_concurrent_runs: u32,
    lease_ttl_ms: u64,
    max_rpm: u32,
    max_memory_bytes: u64,
    max_storage_bytes: u64,
    max_daily_cost_micros: u64,
    fn validate(): !void;
    fn equals(other: QuotaLimits): bool;
}

export class ClusterAdmissionPolicy {
    max_total_concurrent_runs: u32,
    max_total_memory_bytes: u64,
    pro_reserve_bps: u32,
    enterprise_reserve_bps: u32,
    fn unlimited(): ClusterAdmissionPolicy;
    fn validate(): !void;
    fn equals(other: ClusterAdmissionPolicy): bool;
}

export class TenantQuotaHubConfig {
    cluster_policy: ClusterAdmissionPolicy,
    zstd_level: i32,
    max_archive_bytes: usize,
}

export class LeaseAcquireOptions {
    requested_memory_bytes: u64,
    estimated_cost_micros: u64,
    ttl_override_ms: u64?,
}

export class RunLease {
    lease_id: u64,
    acquired_at_ms: u64,
    expires_at_ms: u64,
    active_runs_after: u32,
    rpm_used_after: u32,
}

export class TenantQuotaSnapshot {
    tier: TenantTier,
    suspended: bool,
    limits: QuotaLimits,
    active_runs: u32,
    rpm_used: u32,
    memory_bytes: u64,
    storage_bytes: u64,
    daily_cost_micros: u64,
    cost_utc_day: u64,
    total_leases_granted: u64,
    total_leases_expired: u64,
    total_rejections: u64,
    concurrency_util_bps: u32,
    rpm_util_bps: u32,
    memory_util_bps: u32,
    storage_util_bps: u32,
    daily_cost_util_bps: u32,
    fn peakUtilBps(): u32;
}

export class HotTenantEntry {
    tenant_id: &[]u8,
    tier: TenantTier,
    suspended: bool,
    peak_util_bps: u32,
    active_runs: u32,
    daily_cost_micros: u64,
}

export class ClusterQuotaSnapshot {
    tenant_count: usize,
    suspended_tenant_count: usize,
    total_active_runs: u32,
    total_memory_bytes: u64,
    total_storage_bytes: u64,
    total_daily_cost_micros: u64,
    cluster_concurrency_util_bps: u32,
    cluster_memory_util_bps: u32,
    total_cluster_rejections: u64,
}

export class ArchiveHeader {
    version: u8,
    flags: u8,
    raw_size: u32,
    compressed_size: u32,
    tenant_count: u32,
    raw_fnv1a64: u64,
    comp_fnv1a64: u64,
    fn compressionRatioBps(): u32;
}

export class RestoreReport {
    tenants_restored: usize,
    suspended_tenants: usize,
    raw_size: usize,
    compressed_size: usize,
    compression_ratio_bps: u32,
}

export fn fnv1a64(data: &[]u8): u64;
export fn calcUtilBps(used: u64, limit: u64): u32;
export fn utcDayFromMs(now_ms: u64): u64;
export fn dupSlice(alloc: std.mem.Allocator, src: &[]u8): ![]u8;
export class BinWriter {
    alloc: std.mem.Allocator,
    buf: std.ArrayListUnmanaged(u8),
    fn init(alloc: std.mem.Allocator): BinWriter;
    fn deinit(_: auto);
    fn writeU8(_: auto, v: u8): !void;
    fn writeU32(_: auto, v: u32): !void;
    fn writeU64(_: auto, v: u64): !void;
    fn writeSlice(_: auto, s: &[]u8): !void;
}

export class BinReader {
    data: &[]u8,
    pos: usize,
    fn init(data: &[]u8): BinReader;
    fn readU8(_: auto): !u8;
    fn readU32(_: auto): !u32;
    fn readU64(_: auto): !u64;
    fn readSlice(_: auto): !&[]u8;
}

export class ActiveLease {
    lease_id: u64,
    acquired_at_ms: u64,
    expires_at_ms: u64,
}

export class TenantRecord {
    tenant_id: []u8,
    tier: TenantTier,
    limits: QuotaLimits,
    suspended: bool,
    suspend_reason: []u8,
    memory_bytes: u64,
    storage_bytes: u64,
    daily_cost_micros: u64,
    cost_utc_day: u64,
    total_leases_granted: u64,
    total_leases_expired: u64,
    total_rejections: u64,
    active_leases: std.ArrayListUnmanaged(ActiveLease),
    rpm_timestamps: std.ArrayListUnmanaged(u64),
    rpm_head: usize,
    fn init(alloc: std.mem.Allocator, tenant_id: &[]u8, tier: TenantTier, limits: QuotaLimits): !TenantRecord;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn setSuspendReason(_: auto, alloc: std.mem.Allocator, reason: &[]u8): !void;
    fn rollUtcDayIfNeeded(_: auto, now_ms: u64);
    fn pruneRpmWindow(_: auto, now_ms: u64);
    fn currentRpmCount(): u32;
    fn activeRunCount(): u32;
    fn recordRpmHit(_: auto, alloc: std.mem.Allocator, now_ms: u64): !void;
    fn removeLeaseById(_: auto, lease_id: u64): bool;
    fn snapshotAt(_: auto, now_ms: u64): TenantQuotaSnapshot;
}

export fn inspectArchiveHeader(archive: &[]u8): !ArchiveHeader;
export class TenantQuotaHub {
    alloc: std.mem.Allocator,
    cluster_policy: ClusterAdmissionPolicy,
    zstd_level: i32,
    max_archive_bytes: usize,
    next_lease_id: u64,
    total_active_runs: u32,
    total_memory_bytes: u64,
    total_cluster_rejections: u64,
    tenants: std.ArrayListUnmanaged(TenantRecord),
    tenant_index: std.StringHashMapUnmanaged(usize),
    lease_owner: std.AutoHashMapUnmanaged(u64, usize),
    fn init(alloc: std.mem.Allocator): TenantQuotaHub;
    fn initWithConfig(alloc: std.mem.Allocator, cfg: TenantQuotaHubConfig): !TenantQuotaHub;
    fn __cp_deinit(_: &mut TenantQuotaHub);
    fn deinit(_: auto);
    fn setClusterPolicy(_: auto, policy: ClusterAdmissionPolicy): !void;
    fn getClusterPolicy(): ClusterAdmissionPolicy;
    fn tenantCount(): usize;
    fn hasTenant(tenant_id: &[]u8): bool;
    fn registerTenant(_: auto, tenant_id: &[]u8, tier: TenantTier, custom_limits: QuotaLimits?): !void;
    fn removeTenant(_: auto, tenant_id: &[]u8): bool;
    fn suspendTenant(_: auto, tenant_id: &[]u8, reason: &[]u8): !void;
    fn resumeTenant(_: auto, tenant_id: &[]u8): !void;
    fn getSuspendReason(tenant_id: &[]u8): !&[]u8;
    fn updateMemoryUsage(_: auto, tenant_id: &[]u8, bytes: u64): !void;
    fn updateStorageUsage(_: auto, tenant_id: &[]u8, bytes: u64): !void;
    fn recordCost(_: auto, tenant_id: &[]u8, cost_micros: u64, now_ms: u64): !u64;
    fn reclaimTenantExpired(_: auto, idx: usize, now_ms: u64): u32;
    fn reclaimExpiredLeases(_: auto, now_ms: u64): u32;
    fn checkClusterAdmission(_: auto, tier: TenantTier, requested_memory_bytes: u64, now_ms: u64): bool;
    fn acquireRunLease(_: auto, tenant_id: &[]u8, now_ms: u64, opts: LeaseAcquireOptions): !RunLease;
    fn releaseRunLease(_: auto, lease_id: u64): !void;
    fn renewRunLease(_: auto, lease_id: u64, now_ms: u64, extra_ttl_ms: u64?): !u64;
    fn canAdmit(tenant_id: &[]u8, now_ms: u64, opts: LeaseAcquireOptions): bool;
    fn getTenantLimits(tenant_id: &[]u8): !QuotaLimits;
    fn countTenantsByTier(tier: TenantTier): usize;
    fn listHotTenants(_: auto, min_util_bps: u32, now_ms: u64, out_alloc: std.mem.Allocator): !std.ArrayListUnmanaged(HotTenantEntry);
    fn getTenantSnapshot(_: auto, tenant_id: &[]u8, now_ms: u64): !TenantQuotaSnapshot;
    fn getClusterSnapshot(_: auto, now_ms: u64): ClusterQuotaSnapshot;
    fn exportArchive(out_alloc: std.mem.Allocator): ![]u8;
    fn importArchive(_: auto, archive: &[]u8): !RestoreReport;
}

