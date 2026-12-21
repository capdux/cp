// @agent/quota — Pure-CP, zero-FFI multi-tenant resource governance gate
// for Capdux single-node 10k-tenant hard isolation.
//
// Architecture:
//   1. 5-Dimensional Multi-Tenant Quota Model (`TenantQuotaHub` / `TenantTier` / `QuotaLimits`):
//      - Preset tiers (`Free` / `Pro` / `Enterprise` / `Custom`) governing 5 hard limits:
//        (1) `max_concurrent_runs` with automatic `lease_ttl_ms` zombie-slot reclamation;
//        (2) `max_rpm` sliding 60-second request rate limit;
//        (3) `max_memory_bytes` hot/warm resident memory quota;
//        (4) `max_storage_bytes` cold archive/workspace disk quota;
//        (5) `max_daily_cost_micros` daily LLM spend cap with automatic UTC midnight rollover.
//   2. Atomic Admission & Lease Lifecycle (`acquireRunLease` / `releaseRunLease` / `reclaimExpiredLeases`):
//      - Single atomic gate checking tenant suspension, concurrency slots, sliding RPM,
//        memory/storage ceilings, daily budget, and cluster capacity before issuing `lease_id`.
//      - Real-time usage mutators (`updateMemoryUsage`, `updateStorageUsage`, `recordCost`,
//        `suspendTenant`, `resumeTenant`) and basis-point utilization snapshots (`TenantQuotaSnapshot`).
//   3. Cluster-Wide Admission Guard (`ClusterAdmissionPolicy`):
//      - Enforces global concurrent-run and memory ceilings; under overload, sheds lower-tier
//        traffic first to protect `Enterprise > Pro > Free` (`ClusterOverloaded`).
//   4. RFC 8878 Zstd ("QTA1") Configuration & State Archiving:
//      - `exportArchive` / `importArchive` / `inspectArchiveHeader` wrap a 36-byte `"QTA1"`
//        dual FNV-1a self-verifying frame compressed via `cap:pack`, losslessly restoring all
//        tenant policies, suspension states, and daily spend across hub instances.
//
// Zero external C/FFI deps, deterministic `~init()` / `deinit()` RAII.

const std = @import("std");
import { zstdCompressWithLevel, zstdDecompress } from "cap:pack";
import { OwnedBytes, ManagedVec, ManagedStringMap, ManagedAutoMap } from "cap:col";

pub const QTA_MAGIC: []const u8 = "QTA1";
pub const QTA_VERSION: u8 = 1;
pub const QTA_HEADER_SIZE: usize = 36;
pub const QTA_FLAG_ZSTD: u8 = 1;

pub const MS_PER_MINUTE: u64 = 60_000;
pub const MS_PER_DAY: u64 = 86_400_000;
pub const BPS_SCALE: u32 = 10000;

pub const DEFAULT_LEASE_TTL_MS: u64 = 30_000;
pub const DEFAULT_PRO_RESERVE_BPS: u32 = 8500;
pub const DEFAULT_ENTERPRISE_RESERVE_BPS: u32 = 9500;
pub const DEFAULT_ZSTD_LEVEL: i32 = 3;
pub const DEFAULT_MAX_ARCHIVE_BYTES: usize = 32 * 1024 * 1024;

const FNV_OFFSET_BASIS: u64 = 0xcbf29ce484222325;
const FNV_PRIME: u64 = 0x100000001b3;

pub err QuotaError {
    OutOfMemory,
    EmptyTenantId,
    InvalidQuotaLimits,
    InvalidClusterPolicy,
    InvalidLeaseTtl,
    InvalidZstdLevel,
    TenantNotFound,
    LeaseNotFound,
    TenantSuspended,
    ConcurrencyLimitExceeded,
    RateLimitExceeded,
    MemoryQuotaExceeded,
    StorageQuotaExceeded,
    DailyCostQuotaExceeded,
    ClusterOverloaded,
    CompressionFailed,
    DecompressionFailed,
    InvalidArchive,
    UnsupportedArchiveVersion,
    ChecksumMismatch,
}

// ============================================================================
// 1. Public Enums & Data Contracts
// ============================================================================

pub enum TenantTier {
    Free,
    Pro,
    Enterprise,
    Custom,

    pub fn toU8(): u8 {
        return switch (_) {
            .Free => 0,
            .Pro => 1,
            .Enterprise => 2,
            .Custom => 3,
        };
    }

    pub static fn fromU8(v: u8): TenantTier! {
        return switch (v) {
            0 => .Free,
            1 => .Pro,
            2 => .Enterprise,
            3 => .Custom,
            else => QuotaError.InvalidArchive,
        };
    }

    pub fn toString(): []const u8 {
        return switch (_) {
            .Free => "free",
            .Pro => "pro",
            .Enterprise => "enterprise",
            .Custom => "custom",
        };
    }

    // Higher value = higher admission priority under cluster overload.
    // Enterprise (3) > Pro/Custom (2) > Free (1).
    pub fn priorityRank(): u8 {
        return switch (_) {
            .Free => 1,
            .Pro => 2,
            .Custom => 2,
            .Enterprise => 3,
        };
    }

    pub fn defaultLimits(): QuotaLimits {
        return switch (_) {
            .Free => QuotaLimits {
                max_concurrent_runs: 2,
                lease_ttl_ms: 30_000,
                max_rpm: 30,
                max_memory_bytes: 128 * 1024 * 1024,
                max_storage_bytes: 1024 * 1024 * 1024,
                max_daily_cost_micros: 1_000_000,
            },
            .Pro => QuotaLimits {
                max_concurrent_runs: 16,
                lease_ttl_ms: 60_000,
                max_rpm: 300,
                max_memory_bytes: 2 * 1024 * 1024 * 1024,
                max_storage_bytes: 50 * 1024 * 1024 * 1024,
                max_daily_cost_micros: 50_000_000,
            },
            .Enterprise => QuotaLimits {
                max_concurrent_runs: 128,
                lease_ttl_ms: 120_000,
                max_rpm: 3000,
                max_memory_bytes: 32 * 1024 * 1024 * 1024,
                max_storage_bytes: 1024 * 1024 * 1024 * 1024,
                max_daily_cost_micros: 2_000_000_000,
            },
            .Custom => QuotaLimits {
                max_concurrent_runs: 16,
                lease_ttl_ms: 60_000,
                max_rpm: 300,
                max_memory_bytes: 2 * 1024 * 1024 * 1024,
                max_storage_bytes: 50 * 1024 * 1024 * 1024,
                max_daily_cost_micros: 50_000_000,
            },
        };
    }
}

pub struct QuotaLimits {
    pub max_concurrent_runs: u32 = 2,
    pub lease_ttl_ms: u64 = DEFAULT_LEASE_TTL_MS,
    pub max_rpm: u32 = 30,
    pub max_memory_bytes: u64 = 128 * 1024 * 1024,
    pub max_storage_bytes: u64 = 1024 * 1024 * 1024,
    pub max_daily_cost_micros: u64 = 1_000_000,

    pub fn validate(): void! {
        if (_.max_concurrent_runs == 0) return QuotaError.InvalidQuotaLimits;
        if (_.lease_ttl_ms == 0) return QuotaError.InvalidLeaseTtl;
        if (_.max_rpm == 0) return QuotaError.InvalidQuotaLimits;
        if (_.max_memory_bytes == 0) return QuotaError.InvalidQuotaLimits;
        if (_.max_storage_bytes == 0) return QuotaError.InvalidQuotaLimits;
        if (_.max_daily_cost_micros == 0) return QuotaError.InvalidQuotaLimits;
    }

    pub fn equals(other: QuotaLimits): bool {
        return _.max_concurrent_runs == other.max_concurrent_runs &&
            _.lease_ttl_ms == other.lease_ttl_ms &&
            _.max_rpm == other.max_rpm &&
            _.max_memory_bytes == other.max_memory_bytes &&
            _.max_storage_bytes == other.max_storage_bytes &&
            _.max_daily_cost_micros == other.max_daily_cost_micros;
    }
}

pub struct ClusterAdmissionPolicy {
    // 0 means unlimited for that global dimension.
    pub max_total_concurrent_runs: u32 = 0,
    pub max_total_memory_bytes: u64 = 0,
    // When cluster utilization (in bps) reaches >= pro_reserve_bps, Free tier is shed.
    pub pro_reserve_bps: u32 = DEFAULT_PRO_RESERVE_BPS,
    // When cluster utilization (in bps) reaches >= enterprise_reserve_bps, Free & Pro are shed.
    pub enterprise_reserve_bps: u32 = DEFAULT_ENTERPRISE_RESERVE_BPS,

    pub static fn unlimited(): ClusterAdmissionPolicy {
        return ClusterAdmissionPolicy {
            max_total_concurrent_runs: 0,
            max_total_memory_bytes: 0,
            pro_reserve_bps: DEFAULT_PRO_RESERVE_BPS,
            enterprise_reserve_bps: DEFAULT_ENTERPRISE_RESERVE_BPS,
        };
    }

    pub fn validate(): void! {
        if (_.pro_reserve_bps == 0 || _.pro_reserve_bps > BPS_SCALE) {
            return QuotaError.InvalidClusterPolicy;
        }
        if (_.enterprise_reserve_bps == 0 || _.enterprise_reserve_bps > BPS_SCALE) {
            return QuotaError.InvalidClusterPolicy;
        }
        if (_.pro_reserve_bps > _.enterprise_reserve_bps) {
            return QuotaError.InvalidClusterPolicy;
        }
    }

    pub fn equals(other: ClusterAdmissionPolicy): bool {
        return _.max_total_concurrent_runs == other.max_total_concurrent_runs &&
            _.max_total_memory_bytes == other.max_total_memory_bytes &&
            _.pro_reserve_bps == other.pro_reserve_bps &&
            _.enterprise_reserve_bps == other.enterprise_reserve_bps;
    }
}

pub struct TenantQuotaHubConfig {
    pub cluster_policy: ClusterAdmissionPolicy = ClusterAdmissionPolicy.unlimited(),
    pub zstd_level: i32 = DEFAULT_ZSTD_LEVEL,
    pub max_archive_bytes: usize = DEFAULT_MAX_ARCHIVE_BYTES,
}

pub struct LeaseAcquireOptions {
    pub requested_memory_bytes: u64 = 0,
    pub estimated_cost_micros: u64 = 0,
    pub ttl_override_ms: u64? = null,
}

pub struct RunLease {
    pub lease_id: u64,
    pub acquired_at_ms: u64,
    pub expires_at_ms: u64,
    pub active_runs_after: u32,
    pub rpm_used_after: u32,
}

pub struct TenantQuotaSnapshot {
    pub tier: TenantTier,
    pub suspended: bool,
    pub limits: QuotaLimits,
    pub active_runs: u32,
    pub rpm_used: u32,
    pub memory_bytes: u64,
    pub storage_bytes: u64,
    pub daily_cost_micros: u64,
    pub cost_utc_day: u64,
    pub total_leases_granted: u64,
    pub total_leases_expired: u64,
    pub total_rejections: u64,
    pub concurrency_util_bps: u32,
    pub rpm_util_bps: u32,
    pub memory_util_bps: u32,
    pub storage_util_bps: u32,
    pub daily_cost_util_bps: u32,

    pub fn peakUtilBps(): u32 {
        let m = _.concurrency_util_bps;
        if (_.rpm_util_bps > m) m = _.rpm_util_bps;
        if (_.memory_util_bps > m) m = _.memory_util_bps;
        if (_.storage_util_bps > m) m = _.storage_util_bps;
        if (_.daily_cost_util_bps > m) m = _.daily_cost_util_bps;
        return m;
    }
}

pub struct HotTenantEntry {
    pub tenant_id: []const u8,
    pub tier: TenantTier,
    pub suspended: bool,
    pub peak_util_bps: u32,
    pub active_runs: u32,
    pub daily_cost_micros: u64,
}

pub struct ClusterQuotaSnapshot {
    pub tenant_count: usize,
    pub suspended_tenant_count: usize,
    pub total_active_runs: u32,
    pub total_memory_bytes: u64,
    pub total_storage_bytes: u64,
    pub total_daily_cost_micros: u64,
    pub cluster_concurrency_util_bps: u32,
    pub cluster_memory_util_bps: u32,
    pub total_cluster_rejections: u64,
}

pub struct ArchiveHeader {
    pub version: u8,
    pub flags: u8,
    pub raw_size: u32,
    pub compressed_size: u32,
    pub tenant_count: u32,
    pub raw_fnv1a64: u64,
    pub comp_fnv1a64: u64,

    pub fn compressionRatioBps(): u32 {
        if (_.raw_size == 0) return BPS_SCALE;
        const num: u64 = (_.compressed_size as u64) * (BPS_SCALE as u64);
        return (num / (_.raw_size as u64)) as u32;
    }
}

pub struct RestoreReport {
    pub tenants_restored: usize,
    pub suspended_tenants: usize,
    pub raw_size: usize,
    pub compressed_size: usize,
    pub compression_ratio_bps: u32,
}

// ============================================================================
// 2. Internal Utilities (FNV-1a, Utilization Math, Binary Codec)
// ============================================================================

fn fnv1a64(data: []const u8): u64 {
    let h: u64 = FNV_OFFSET_BASIS;
    let i: usize = 0;
    while (i < data.len) {
        h ^= data[i] as u64;
        h = h *% FNV_PRIME;
        i += 1;
    }
    return h;
}

fn calcUtilBps(used: u64, limit: u64): u32 {
    if (limit == 0 || used == 0) return 0;
    if (used >= limit) return BPS_SCALE;
    const prod: u128 = (used as u128) * (BPS_SCALE as u128);
    const ratio: u128 = prod / (limit as u128);
    if (ratio > (BPS_SCALE as u128)) return BPS_SCALE;
    return ratio as u32;
}

fn utcDayFromMs(now_ms: u64): u64 {
    return now_ms / MS_PER_DAY;
}

fn dupSlice(alloc: std.mem.Allocator, src: []const u8): []u8! {
    let out = unsafe { alloc.alloc(u8, src.len) } catch return QuotaError.OutOfMemory;
    if (src.len > 0) {
        @memcpy(out, src);
    }
    return out;
}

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
        _.buf.appendByte(v) catch return QuotaError.OutOfMemory;
    }

    fn writeU32(*_, v: u32): void! {
        let tmp: [4]u8 = undefined;
        std.mem.writeInt(u32, &tmp, v, .little);
        _.buf.appendSlice(&tmp) catch return QuotaError.OutOfMemory;
    }

    fn writeU64(*_, v: u64): void! {
        let tmp: [8]u8 = undefined;
        std.mem.writeInt(u64, &tmp, v, .little);
        _.buf.appendSlice(&tmp) catch return QuotaError.OutOfMemory;
    }

    fn writeSlice(*_, s: []const u8): void! {
        _.writeU32(s.len as u32)?;
        if (s.len > 0) {
            _.buf.appendSlice(s) catch return QuotaError.OutOfMemory;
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
        if (_.pos + 1 > _.data.len) return QuotaError.InvalidArchive;
        const v = _.data[_.pos];
        _.pos += 1;
        return v;
    }

    fn readU32(*_): u32! {
        if (_.pos + 4 > _.data.len) return QuotaError.InvalidArchive;
        const v = std.mem.readInt(u32, _.data[_.pos .. _.pos + 4][0..4], .little);
        _.pos += 4;
        return v;
    }

    fn readU64(*_): u64! {
        if (_.pos + 8 > _.data.len) return QuotaError.InvalidArchive;
        const v = std.mem.readInt(u64, _.data[_.pos .. _.pos + 8][0..8], .little);
        _.pos += 8;
        return v;
    }

    fn readSlice(*_): []const u8! {
        const len = (_.readU32()?) as usize;
        if (_.pos + len > _.data.len) return QuotaError.InvalidArchive;
        const s = _.data[_.pos .. _.pos + len];
        _.pos += len;
        return s;
    }
}

// ============================================================================
// 3. Internal Tenant State & Active Lease Storage
// ============================================================================

struct ActiveLease {
    lease_id: u64,
    acquired_at_ms: u64,
    expires_at_ms: u64,
}

struct TenantRecord {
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

    active_leases: ManagedVec<ActiveLease>,
    rpm_timestamps: ManagedVec<u64>,
    rpm_head: usize,

    static fn init(
        alloc: std.mem.Allocator,
        tenant_id: []const u8,
        tier: TenantTier,
        limits: QuotaLimits,
    ): TenantRecord! {
        const id_copy = dupSlice(alloc, tenant_id)?;
        errdefer {
            unsafe {
                alloc.free(id_copy);
            }
        }
        const reason_copy = dupSlice(alloc, "")?;
        return TenantRecord {
            tenant_id: id_copy,
            tier: tier,
            limits: limits,
            suspended: false,
            suspend_reason: reason_copy,
            memory_bytes: 0,
            storage_bytes: 0,
            daily_cost_micros: 0,
            cost_utc_day: 0,
            total_leases_granted: 0,
            total_leases_expired: 0,
            total_rejections: 0,
            active_leases: ManagedVec<ActiveLease>.init(alloc),
            rpm_timestamps: ManagedVec<u64>.init(alloc),
            rpm_head: 0,
        };
    }

    fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.tenant_id.len > 0) {
            unsafe {
                alloc.free(_.tenant_id);
            }
        }
        if (_.suspend_reason.len > 0) {
            unsafe {
                alloc.free(_.suspend_reason);
            }
        }
        _.tenant_id = &.{};
        _.suspend_reason = &.{};
        _.active_leases.deinit();
        _.rpm_timestamps.deinit();
        _.rpm_head = 0;
    }

    fn setSuspendReason(*_, alloc: std.mem.Allocator, reason: []const u8): void! {
        const new_reason = dupSlice(alloc, reason)?;
        if (_.suspend_reason.len > 0) {
            unsafe {
                alloc.free(_.suspend_reason);
            }
        }
        _.suspend_reason = new_reason;
    }

    fn rollUtcDayIfNeeded(*_, now_ms: u64) {
        const day = utcDayFromMs(now_ms);
        if (day > _.cost_utc_day) {
            _.daily_cost_micros = 0;
            _.cost_utc_day = day;
        }
    }

    fn pruneRpmWindow(*_, now_ms: u64) {
        const cutoff: u64 = if (now_ms > MS_PER_MINUTE) now_ms - MS_PER_MINUTE else 0;
        while (_.rpm_head < _.rpm_timestamps.items.len) {
            const ts = _.rpm_timestamps.items[_.rpm_head];
            if (ts <= cutoff && now_ms >= ts + MS_PER_MINUTE) {
                _.rpm_head += 1;
            } else {
                break;
            }
        }
        if (_.rpm_head == _.rpm_timestamps.items.len) {
            _.rpm_timestamps.clearRetainingCapacity();
            _.rpm_head = 0;
        } else if (_.rpm_head >= 64 && _.rpm_head * 2 >= _.rpm_timestamps.items.len) {
            const rem = _.rpm_timestamps.items.len - _.rpm_head;
            std.mem.copyForwards(u64, _.rpm_timestamps.items[0..rem], _.rpm_timestamps.items[_.rpm_head..]);
            _.rpm_timestamps.len = rem;
            _.rpm_timestamps.items = _.rpm_timestamps.buf[0..rem];
            _.rpm_head = 0;
        }
    }

    fn currentRpmCount(): u32 {
        return (_.rpm_timestamps.items.len - _.rpm_head) as u32;
    }

    fn activeRunCount(): u32 {
        return _.active_leases.items.len as u32;
    }

    fn recordRpmHit(*_, alloc: std.mem.Allocator, now_ms: u64): void! {
        * = alloc;
        _.rpm_timestamps.push(now_ms) catch return QuotaError.OutOfMemory;
    }

    fn removeLeaseById(*_, lease_id: u64): bool {
        let i: usize = 0;
        while (i < _.active_leases.items.len) {
            if (_.active_leases.items[i].lease_id == lease_id) {
                * = _.active_leases.swapRemove(i);
                return true;
            }
            i += 1;
        }
        return false;
    }

    fn snapshotAt(*_, now_ms: u64): TenantQuotaSnapshot {
        _.rollUtcDayIfNeeded(now_ms);
        _.pruneRpmWindow(now_ms);
        const active = _.activeRunCount();
        const rpm = _.currentRpmCount();
        return TenantQuotaSnapshot {
            tier: _.tier,
            suspended: _.suspended,
            limits: _.limits,
            active_runs: active,
            rpm_used: rpm,
            memory_bytes: _.memory_bytes,
            storage_bytes: _.storage_bytes,
            daily_cost_micros: _.daily_cost_micros,
            cost_utc_day: _.cost_utc_day,
            total_leases_granted: _.total_leases_granted,
            total_leases_expired: _.total_leases_expired,
            total_rejections: _.total_rejections,
            concurrency_util_bps: calcUtilBps(active as u64, _.limits.max_concurrent_runs as u64),
            rpm_util_bps: calcUtilBps(rpm as u64, _.limits.max_rpm as u64),
            memory_util_bps: calcUtilBps(_.memory_bytes, _.limits.max_memory_bytes),
            storage_util_bps: calcUtilBps(_.storage_bytes, _.limits.max_storage_bytes),
            daily_cost_util_bps: calcUtilBps(_.daily_cost_micros, _.limits.max_daily_cost_micros),
        };
    }
}

// ============================================================================
// 4. Archive Header Inspector (Standalone)
// ============================================================================

pub fn inspectArchiveHeader(archive: []const u8): ArchiveHeader! {
    if (archive.len < QTA_HEADER_SIZE) return QuotaError.InvalidArchive;
    if (!std.mem.eql(u8, archive[0..4], QTA_MAGIC)) return QuotaError.InvalidArchive;

    const version = archive[4];
    if (version != QTA_VERSION) return QuotaError.UnsupportedArchiveVersion;

    const flags = archive[5];
    if ((flags & QTA_FLAG_ZSTD) == 0) return QuotaError.InvalidArchive;

    const raw_size = std.mem.readInt(u32, archive[8..12][0..4], .little);
    const compressed_size = std.mem.readInt(u32, archive[12..16][0..4], .little);
    const tenant_count = std.mem.readInt(u32, archive[16..20][0..4], .little);
    const raw_hash = std.mem.readInt(u64, archive[20..28][0..8], .little);
    const comp_hash = std.mem.readInt(u64, archive[28..36][0..8], .little);

    if (archive.len != QTA_HEADER_SIZE + (compressed_size as usize)) {
        return QuotaError.InvalidArchive;
    }

    const actual_comp_hash = fnv1a64(archive[QTA_HEADER_SIZE..]);
    if (actual_comp_hash != comp_hash) {
        return QuotaError.ChecksumMismatch;
    }

    return ArchiveHeader {
        version: version,
        flags: flags,
        raw_size: raw_size,
        compressed_size: compressed_size,
        tenant_count: tenant_count,
        raw_fnv1a64: raw_hash,
        comp_fnv1a64: comp_hash,
    };
}

// ============================================================================
// 5. TenantQuotaHub — Multi-Tenant Resource Governance Gate
// ============================================================================

pub struct TenantQuotaHub {
    alloc: std.mem.Allocator,
    cluster_policy: ClusterAdmissionPolicy,
    zstd_level: i32,
    max_archive_bytes: usize,

    next_lease_id: u64,
    total_active_runs: u32,
    total_memory_bytes: u64,
    total_cluster_rejections: u64,

    tenants: ManagedVec<TenantRecord>,
    tenant_index: ManagedStringMap<usize>,
    lease_owner: ManagedAutoMap<u64, usize>,

    pub static fn init(alloc: std.mem.Allocator): TenantQuotaHub {
        return TenantQuotaHub {
            alloc: alloc,
            cluster_policy: ClusterAdmissionPolicy.unlimited(),
            zstd_level: DEFAULT_ZSTD_LEVEL,
            max_archive_bytes: DEFAULT_MAX_ARCHIVE_BYTES,
            next_lease_id: 1,
            total_active_runs: 0,
            total_memory_bytes: 0,
            total_cluster_rejections: 0,
            tenants: ManagedVec<TenantRecord>.init(alloc),
            tenant_index: ManagedStringMap<usize>.init(alloc),
            lease_owner: ManagedAutoMap<u64, usize>.init(alloc),
        };
    }

    pub static fn initWithConfig(
        alloc: std.mem.Allocator,
        cfg: TenantQuotaHubConfig,
    ): TenantQuotaHub! {
        cfg.cluster_policy.validate()?;
        if (cfg.zstd_level < 1 || cfg.zstd_level > 19) return QuotaError.InvalidZstdLevel;
        if (cfg.max_archive_bytes < QTA_HEADER_SIZE) return QuotaError.InvalidArchive;
        return TenantQuotaHub {
            alloc: alloc,
            cluster_policy: cfg.cluster_policy,
            zstd_level: cfg.zstd_level,
            max_archive_bytes: cfg.max_archive_bytes,
            next_lease_id: 1,
            total_active_runs: 0,
            total_memory_bytes: 0,
            total_cluster_rejections: 0,
            tenants: ManagedVec<TenantRecord>.init(alloc),
            tenant_index: ManagedStringMap<usize>.init(alloc),
            lease_owner: ManagedAutoMap<u64, usize>.init(alloc),
        };
    }

    ~init() {
        _.deinit();
    }

    pub fn deinit(*_) {
        let i: usize = 0;
        while (i < _.tenants.items.len) {
            _.tenants.items[i].deinit(_.alloc);
            i += 1;
        }
        _.tenants.deinit();

        _.tenant_index.deinit();

        _.lease_owner.deinit();

        _.total_active_runs = 0;
        _.total_memory_bytes = 0;
    }

    // ------------------------------------------------------------------------
    // 5.1 Cluster Policy & Tenant Registry
    // ------------------------------------------------------------------------

    pub fn setClusterPolicy(*_, policy: ClusterAdmissionPolicy): void! {
        policy.validate()?;
        _.cluster_policy = policy;
    }

    pub fn getClusterPolicy(): ClusterAdmissionPolicy {
        return _.cluster_policy;
    }

    pub fn tenantCount(): usize {
        return _.tenants.items.len;
    }

    pub fn hasTenant(tenant_id: []const u8): bool {
        return _.tenant_index.get(tenant_id) != null;
    }

    pub fn registerTenant(
        *_,
        tenant_id: []const u8,
        tier: TenantTier,
        custom_limits: QuotaLimits?,
    ): void! {
        if (tenant_id.len == 0) return QuotaError.EmptyTenantId;
        const resolved_limits = custom_limits orelse tier.defaultLimits();
        resolved_limits.validate()?;

        if (idx := _.tenant_index.get(tenant_id)) {
            let t = &_.tenants.items[idx];
            t.tier = tier;
            t.limits = resolved_limits;
            return;
        }

        let rec = TenantRecord.init(_.alloc, tenant_id, tier, resolved_limits)?;
        errdefer rec.deinit(_.alloc);

        const new_idx = _.tenants.items.len;
        _.tenants.push(rec) catch return QuotaError.OutOfMemory;
        _.tenant_index.put(_.tenants.items[new_idx].tenant_id, new_idx) catch {
            let popped = _.tenants.pop().?;
            popped.deinit(_.alloc);
            return QuotaError.OutOfMemory;
        };
    }

    pub fn removeTenant(*_, tenant_id: []const u8): bool {
        const idx = _.tenant_index.get(tenant_id) orelse return false;

        // Clean up active leases and cluster totals for this tenant
        {
            const t = &_.tenants.items[idx];
            let li: usize = 0;
            while (li < t.active_leases.items.len) {
                * = _.lease_owner.remove(t.active_leases.items[li].lease_id);
                li += 1;
            }
            const removed_runs = t.active_leases.items.len as u32;
            if (_.total_active_runs >= removed_runs) {
                _.total_active_runs -= removed_runs;
            } else {
                _.total_active_runs = 0;
            }
            if (_.total_memory_bytes >= t.memory_bytes) {
                _.total_memory_bytes -= t.memory_bytes;
            } else {
                _.total_memory_bytes = 0;
            }
            * = _.tenant_index.remove(t.tenant_id);
            _.tenants.items[idx].deinit(_.alloc);
        }

        const last_idx = _.tenants.items.len - 1;
        if (idx != last_idx) {
            _.tenants.items[idx] = _.tenants.items[last_idx];
            * = _.tenants.pop();

            // Re-index swapped tenant and its active leases
            const moved = &_.tenants.items[idx];
            _.tenant_index.put(moved.tenant_id, idx) catch {};
            let mi: usize = 0;
            while (mi < moved.active_leases.items.len) {
                _.lease_owner.put(moved.active_leases.items[mi].lease_id, idx) catch {};
                mi += 1;
            }
        } else {
            * = _.tenants.pop();
        }
        return true;
    }

    // ------------------------------------------------------------------------
    // 5.2 Suspension & Resource Usage Mutators
    // ------------------------------------------------------------------------

    pub fn suspendTenant(*_, tenant_id: []const u8, reason: []const u8): void! {
        if (tenant_id.len == 0) return QuotaError.EmptyTenantId;
        const idx = _.tenant_index.get(tenant_id) orelse return QuotaError.TenantNotFound;
        let t = &_.tenants.items[idx];
        t.setSuspendReason(_.alloc, reason)?;
        t.suspended = true;
    }

    pub fn resumeTenant(*_, tenant_id: []const u8): void! {
        if (tenant_id.len == 0) return QuotaError.EmptyTenantId;
        const idx = _.tenant_index.get(tenant_id) orelse return QuotaError.TenantNotFound;
        let t = &_.tenants.items[idx];
        t.setSuspendReason(_.alloc, "")?;
        t.suspended = false;
    }

    pub fn getSuspendReason(tenant_id: []const u8): []const u8! {
        if (tenant_id.len == 0) return QuotaError.EmptyTenantId;
        const idx = _.tenant_index.get(tenant_id) orelse return QuotaError.TenantNotFound;
        return _.tenants.items[idx].suspend_reason;
    }

    pub fn updateMemoryUsage(*_, tenant_id: []const u8, bytes: u64): void! {
        if (tenant_id.len == 0) return QuotaError.EmptyTenantId;
        const idx = _.tenant_index.get(tenant_id) orelse return QuotaError.TenantNotFound;
        let t = &_.tenants.items[idx];

        if (bytes > t.limits.max_memory_bytes) {
            t.total_rejections += 1;
            return QuotaError.MemoryQuotaExceeded;
        }

        const old_bytes = t.memory_bytes;
        const next_cluster_mem = (_.total_memory_bytes - old_bytes) + bytes;
        if (_.cluster_policy.max_total_memory_bytes > 0 &&
            bytes > old_bytes &&
            next_cluster_mem > _.cluster_policy.max_total_memory_bytes)
        {
            t.total_rejections += 1;
            _.total_cluster_rejections += 1;
            return QuotaError.ClusterOverloaded;
        }

        t.memory_bytes = bytes;
        _.total_memory_bytes = next_cluster_mem;
    }

    pub fn updateStorageUsage(*_, tenant_id: []const u8, bytes: u64): void! {
        if (tenant_id.len == 0) return QuotaError.EmptyTenantId;
        const idx = _.tenant_index.get(tenant_id) orelse return QuotaError.TenantNotFound;
        let t = &_.tenants.items[idx];

        if (bytes > t.limits.max_storage_bytes) {
            t.total_rejections += 1;
            return QuotaError.StorageQuotaExceeded;
        }
        t.storage_bytes = bytes;
    }

    pub fn recordCost(*_, tenant_id: []const u8, cost_micros: u64, now_ms: u64): u64! {
        if (tenant_id.len == 0) return QuotaError.EmptyTenantId;
        const idx = _.tenant_index.get(tenant_id) orelse return QuotaError.TenantNotFound;
        let t = &_.tenants.items[idx];
        t.rollUtcDayIfNeeded(now_ms);
        t.daily_cost_micros = t.daily_cost_micros +| cost_micros;
        return t.daily_cost_micros;
    }

    // ------------------------------------------------------------------------
    // 5.3 Atomic Admission Control & Lease Lifecycle
    // ------------------------------------------------------------------------

    fn reclaimTenantExpired(*_, idx: usize, now_ms: u64): u32 {
        let t = &_.tenants.items[idx];
        let reclaimed: u32 = 0;
        let i: usize = 0;
        while (i < t.active_leases.items.len) {
            if (t.active_leases.items[i].expires_at_ms <= now_ms) {
                const lid = t.active_leases.items[i].lease_id;
                * = _.lease_owner.remove(lid);
                * = t.active_leases.swapRemove(i);
                reclaimed += 1;
            } else {
                i += 1;
            }
        }
        if (reclaimed > 0) {
            t.total_leases_expired += reclaimed as u64;
            if (_.total_active_runs >= reclaimed) {
                _.total_active_runs -= reclaimed;
            } else {
                _.total_active_runs = 0;
            }
        }
        return reclaimed;
    }

    pub fn reclaimExpiredLeases(*_, now_ms: u64): u32 {
        let total: u32 = 0;
        let i: usize = 0;
        while (i < _.tenants.items.len) {
            total += _.reclaimTenantExpired(i, now_ms);
            i += 1;
        }
        return total;
    }

    fn checkClusterAdmission(
        *_,
        tier: TenantTier,
        requested_memory_bytes: u64,
        now_ms: u64,
    ): bool {
        const p = _.cluster_policy;
        if (p.max_total_concurrent_runs == 0 && p.max_total_memory_bytes == 0) {
            return true;
        }

        // Fast check: if concurrency is close to any threshold, reclaim expired leases globally first
        if (p.max_total_concurrent_runs > 0) {
            const cur_bps = calcUtilBps(_.total_active_runs as u64, p.max_total_concurrent_runs as u64);
            if (cur_bps >= p.pro_reserve_bps || _.total_active_runs >= p.max_total_concurrent_runs) {
                * = _.reclaimExpiredLeases(now_ms);
            }
        }

        // Compute current cluster utilization in bps across concurrency & memory
        let max_util_bps: u32 = 0;

        if (p.max_total_concurrent_runs > 0) {
            if (_.total_active_runs >= p.max_total_concurrent_runs) {
                return false;
            }
            const c_bps = calcUtilBps(_.total_active_runs as u64, p.max_total_concurrent_runs as u64);
            if (c_bps > max_util_bps) max_util_bps = c_bps;
        }

        if (p.max_total_memory_bytes > 0) {
            const projected_mem = _.total_memory_bytes +| requested_memory_bytes;
            if (projected_mem > p.max_total_memory_bytes) {
                return false;
            }
            const m_bps = calcUtilBps(projected_mem, p.max_total_memory_bytes);
            if (m_bps > max_util_bps) max_util_bps = m_bps;
        }

        // Tiered load-shedding guard: Enterprise (3) > Pro/Custom (2) > Free (1)
        const rank = tier.priorityRank();
        if (max_util_bps >= p.enterprise_reserve_bps) {
            // Severe overload: only Enterprise traffic is admitted
            return rank >= 3;
        }
        if (max_util_bps >= p.pro_reserve_bps) {
            // Elevated load: Free traffic is shed; Pro/Custom/Enterprise admitted
            return rank >= 2;
        }
        return true;
    }

    pub fn acquireRunLease(
        *_,
        tenant_id: []const u8,
        now_ms: u64,
        opts: LeaseAcquireOptions,
    ): RunLease! {
        if (tenant_id.len == 0) return QuotaError.EmptyTenantId;
        const idx = _.tenant_index.get(tenant_id) orelse return QuotaError.TenantNotFound;

        // Validate optional TTL override before mutating any state
        const ttl_ms: u64 = opts.ttl_override_ms orelse _.tenants.items[idx].limits.lease_ttl_ms;
        if (ttl_ms == 0) return QuotaError.InvalidLeaseTtl;

        // Lazy maintenance for this tenant: reclaim zombie leases, roll UTC day, prune RPM window
        * = _.reclaimTenantExpired(idx, now_ms);
        {
            let t = &_.tenants.items[idx];
            t.rollUtcDayIfNeeded(now_ms);
            t.pruneRpmWindow(now_ms);

            // 1. Suspension gate
            if (t.suspended) {
                t.total_rejections += 1;
                return QuotaError.TenantSuspended;
            }

            // 2. Per-tenant concurrency gate
            if (t.activeRunCount() >= t.limits.max_concurrent_runs) {
                t.total_rejections += 1;
                return QuotaError.ConcurrencyLimitExceeded;
            }

            // 3. Per-tenant sliding 60s RPM gate
            if (t.currentRpmCount() >= t.limits.max_rpm) {
                t.total_rejections += 1;
                return QuotaError.RateLimitExceeded;
            }

            // 4. Per-tenant memory quota gate
            const projected_mem = t.memory_bytes +| opts.requested_memory_bytes;
            if (projected_mem > t.limits.max_memory_bytes) {
                t.total_rejections += 1;
                return QuotaError.MemoryQuotaExceeded;
            }

            // 5. Per-tenant storage quota gate
            if (t.storage_bytes > t.limits.max_storage_bytes) {
                t.total_rejections += 1;
                return QuotaError.StorageQuotaExceeded;
            }

            // 6. Per-tenant UTC daily cost quota gate
            if (t.daily_cost_micros >= t.limits.max_daily_cost_micros ||
                (t.daily_cost_micros +| opts.estimated_cost_micros) > t.limits.max_daily_cost_micros)
            {
                t.total_rejections += 1;
                return QuotaError.DailyCostQuotaExceeded;
            }
        }

        // 7. Cluster-wide capacity & tier priority guard (Enterprise > Pro > Free)
        const tier = _.tenants.items[idx].tier;
        if (!_.checkClusterAdmission(tier, opts.requested_memory_bytes, now_ms)) {
            _.tenants.items[idx].total_rejections += 1;
            _.total_cluster_rejections += 1;
            return QuotaError.ClusterOverloaded;
        }

        // All gates passed — atomically grant lease
        const lease_id = _.next_lease_id;
        const expires_at_ms = now_ms +| ttl_ms;

        let t = &_.tenants.items[idx];
        t.active_leases.push(ActiveLease {
            lease_id: lease_id,
            acquired_at_ms: now_ms,
            expires_at_ms: expires_at_ms,
        }) catch return QuotaError.OutOfMemory;

        t.recordRpmHit(_.alloc, now_ms) catch {
            * = t.active_leases.pop();
            return QuotaError.OutOfMemory;
        };

        _.lease_owner.put(lease_id, idx) catch {
            * = t.active_leases.pop();
            * = t.rpm_timestamps.pop();
            return QuotaError.OutOfMemory;
        };

        _.next_lease_id += 1;
        _.total_active_runs += 1;
        t.total_leases_granted += 1;

        return RunLease {
            lease_id: lease_id,
            acquired_at_ms: now_ms,
            expires_at_ms: expires_at_ms,
            active_runs_after: t.activeRunCount(),
            rpm_used_after: t.currentRpmCount(),
        };
    }

    pub fn releaseRunLease(*_, lease_id: u64): void! {
        const idx = _.lease_owner.get(lease_id) orelse return QuotaError.LeaseNotFound;
        * = _.lease_owner.remove(lease_id);
        let t = &_.tenants.items[idx];
        if (!t.removeLeaseById(lease_id)) {
            return QuotaError.LeaseNotFound;
        }
        if (_.total_active_runs > 0) {
            _.total_active_runs -= 1;
        }
    }

    pub fn renewRunLease(*_, lease_id: u64, now_ms: u64, extra_ttl_ms: u64?): u64! {
        const idx = _.lease_owner.get(lease_id) orelse return QuotaError.LeaseNotFound;
        let t = &_.tenants.items[idx];
        const ttl = extra_ttl_ms orelse t.limits.lease_ttl_ms;
        if (ttl == 0) return QuotaError.InvalidLeaseTtl;

        let i: usize = 0;
        while (i < t.active_leases.items.len) {
            if (t.active_leases.items[i].lease_id == lease_id) {
                if (t.active_leases.items[i].expires_at_ms <= now_ms) {
                    // Lease already expired; reclaim it cleanly
                    * = _.lease_owner.remove(lease_id);
                    * = t.active_leases.swapRemove(i);
                    t.total_leases_expired += 1;
                    if (_.total_active_runs > 0) _.total_active_runs -= 1;
                    return QuotaError.LeaseNotFound;
                }
                const new_exp = now_ms +| ttl;
                t.active_leases.items[i].expires_at_ms = new_exp;
                return new_exp;
            }
            i += 1;
        }
        return QuotaError.LeaseNotFound;
    }

    // Side-effect-free admission probe (does not consume RPM or increment rejection counters).
    pub fn canAdmit(tenant_id: []const u8, now_ms: u64, opts: LeaseAcquireOptions): bool {
        if (tenant_id.len == 0) return false;
        const idx = _.tenant_index.get(tenant_id) orelse return false;
        const t = &_.tenants.items[idx];
        if (t.suspended) return false;

        // Count live (non-expired) leases without mutating
        let live_runs: u32 = 0;
        let li: usize = 0;
        while (li < t.active_leases.items.len) {
            if (t.active_leases.items[li].expires_at_ms > now_ms) {
                live_runs += 1;
            }
            li += 1;
        }
        if (live_runs >= t.limits.max_concurrent_runs) return false;

        // Count live RPM hits in [now_ms - 60s, now_ms]
        let live_rpm: u32 = 0;
        let ri: usize = t.rpm_head;
        while (ri < t.rpm_timestamps.items.len) {
            const ts = t.rpm_timestamps.items[ri];
            if (now_ms < ts + MS_PER_MINUTE) {
                live_rpm += 1;
            }
            ri += 1;
        }
        if (live_rpm >= t.limits.max_rpm) return false;

        if ((t.memory_bytes +| opts.requested_memory_bytes) > t.limits.max_memory_bytes) return false;
        if (t.storage_bytes > t.limits.max_storage_bytes) return false;

        const day = utcDayFromMs(now_ms);
        const eff_cost: u64 = if (day > t.cost_utc_day) 0 else t.daily_cost_micros;
        if (eff_cost >= t.limits.max_daily_cost_micros) return false;
        if ((eff_cost +| opts.estimated_cost_micros) > t.limits.max_daily_cost_micros) return false;

        // Check cluster policy without mutation
        const p = _.cluster_policy;
        let max_util_bps: u32 = 0;
        if (p.max_total_concurrent_runs > 0) {
            if (_.total_active_runs >= p.max_total_concurrent_runs) return false;
            const c_bps = calcUtilBps(_.total_active_runs as u64, p.max_total_concurrent_runs as u64);
            if (c_bps > max_util_bps) max_util_bps = c_bps;
        }
        if (p.max_total_memory_bytes > 0) {
            const proj_mem = _.total_memory_bytes +| opts.requested_memory_bytes;
            if (proj_mem > p.max_total_memory_bytes) return false;
            const m_bps = calcUtilBps(proj_mem, p.max_total_memory_bytes);
            if (m_bps > max_util_bps) max_util_bps = m_bps;
        }

        const rank = t.tier.priorityRank();
        if (max_util_bps >= p.enterprise_reserve_bps) return rank >= 3;
        if (max_util_bps >= p.pro_reserve_bps) return rank >= 2;
        return true;
    }

    pub fn getTenantLimits(tenant_id: []const u8): QuotaLimits! {
        if (tenant_id.len == 0) return QuotaError.EmptyTenantId;
        const idx = _.tenant_index.get(tenant_id) orelse return QuotaError.TenantNotFound;
        return _.tenants.items[idx].limits;
    }

    pub fn countTenantsByTier(tier: TenantTier): usize {
        let count: usize = 0;
        let i: usize = 0;
        while (i < _.tenants.items.len) {
            if (_.tenants.items[i].tier.toU8() == tier.toU8()) {
                count += 1;
            }
            i += 1;
        }
        return count;
    }

    // Returns tenants whose peak utilization across all 5 dimensions is >= min_util_bps,
    // sorted descending by peak_util_bps (caller owns returned ManagedVec).
    pub fn listHotTenants(
        *_,
        min_util_bps: u32,
        now_ms: u64,
        out_alloc: std.mem.Allocator,
    ): ManagedVec<HotTenantEntry>! {
        let out = ManagedVec<HotTenantEntry>.init(out_alloc);
        errdefer out.deinit();

        let i: usize = 0;
        while (i < _.tenants.items.len) {
            * = _.reclaimTenantExpired(i, now_ms);
            const snap = _.tenants.items[i].snapshotAt(now_ms);
            const peak = snap.peakUtilBps();
            if (peak >= min_util_bps) {
                out.push(HotTenantEntry {
                    tenant_id: _.tenants.items[i].tenant_id,
                    tier: snap.tier,
                    suspended: snap.suspended,
                    peak_util_bps: peak,
                    active_runs: snap.active_runs,
                    daily_cost_micros: snap.daily_cost_micros,
                }) catch return QuotaError.OutOfMemory;
            }
            i += 1;
        }

        // Insertion sort descending by peak_util_bps, tie-breaking by tenant_id ascending
        let si: usize = 1;
        while (si < out.items.len) {
            const key = out.items[si];
            let j: usize = si;
            while (j > 0) {
                const prev = out.items[j - 1];
                const should_swap = (key.peak_util_bps > prev.peak_util_bps) ||
                    (key.peak_util_bps == prev.peak_util_bps &&
                        std.mem.order(u8, key.tenant_id, prev.tenant_id) == .lt);
                if (!should_swap) break;
                out.items[j] = prev;
                j -= 1;
            }
            out.items[j] = key;
            si += 1;
        }

        return out;
    }

    // ------------------------------------------------------------------------
    // 5.4 Real-Time Snapshots (Tenant & Cluster)
    // ------------------------------------------------------------------------

    pub fn getTenantSnapshot(*_, tenant_id: []const u8, now_ms: u64): TenantQuotaSnapshot! {
        if (tenant_id.len == 0) return QuotaError.EmptyTenantId;
        const idx = _.tenant_index.get(tenant_id) orelse return QuotaError.TenantNotFound;
        * = _.reclaimTenantExpired(idx, now_ms);
        return _.tenants.items[idx].snapshotAt(now_ms);
    }

    pub fn getClusterSnapshot(*_, now_ms: u64): ClusterQuotaSnapshot {
        * = _.reclaimExpiredLeases(now_ms);

        let suspended_count: usize = 0;
        let total_storage: u64 = 0;
        let total_cost: u64 = 0;

        let i: usize = 0;
        while (i < _.tenants.items.len) {
            let t = &_.tenants.items[i];
            t.rollUtcDayIfNeeded(now_ms);
            if (t.suspended) suspended_count += 1;
            total_storage = total_storage +| t.storage_bytes;
            total_cost = total_cost +| t.daily_cost_micros;
            i += 1;
        }

        const c_util = calcUtilBps(
            _.total_active_runs as u64,
            _.cluster_policy.max_total_concurrent_runs as u64,
        );
        const m_util = calcUtilBps(
            _.total_memory_bytes,
            _.cluster_policy.max_total_memory_bytes,
        );

        return ClusterQuotaSnapshot {
            tenant_count: _.tenants.items.len,
            suspended_tenant_count: suspended_count,
            total_active_runs: _.total_active_runs,
            total_memory_bytes: _.total_memory_bytes,
            total_storage_bytes: total_storage,
            total_daily_cost_micros: total_cost,
            cluster_concurrency_util_bps: c_util,
            cluster_memory_util_bps: m_util,
            total_cluster_rejections: _.total_cluster_rejections,
        };
    }

    // ------------------------------------------------------------------------
    // 5.5 RFC 8878 Zstd ("QTA1") State Archive & Cross-Instance Restore
    // ------------------------------------------------------------------------

    pub fn exportArchive(out_alloc: std.mem.Allocator): []u8! {
        let w = BinWriter.init(_.alloc);
        defer w.deinit();

        // Cluster policy & global counters
        w.writeU32(_.cluster_policy.max_total_concurrent_runs)?;
        w.writeU64(_.cluster_policy.max_total_memory_bytes)?;
        w.writeU32(_.cluster_policy.pro_reserve_bps)?;
        w.writeU32(_.cluster_policy.enterprise_reserve_bps)?;
        w.writeU64(_.next_lease_id)?;
        w.writeU64(_.total_cluster_rejections)?;

        const t_count = _.tenants.items.len;
        w.writeU32(t_count as u32)?;

        let i: usize = 0;
        while (i < t_count) {
            const t = &_.tenants.items[i];
            w.writeSlice(t.tenant_id)?;
            w.writeU8(t.tier.toU8())?;
            w.writeU8(if (t.suspended) 1 else 0)?;
            w.writeSlice(t.suspend_reason)?;

            // 5-dimensional QuotaLimits
            w.writeU32(t.limits.max_concurrent_runs)?;
            w.writeU64(t.limits.lease_ttl_ms)?;
            w.writeU32(t.limits.max_rpm)?;
            w.writeU64(t.limits.max_memory_bytes)?;
            w.writeU64(t.limits.max_storage_bytes)?;
            w.writeU64(t.limits.max_daily_cost_micros)?;

            // Persistent usage & daily spend state
            w.writeU64(t.memory_bytes)?;
            w.writeU64(t.storage_bytes)?;
            w.writeU64(t.daily_cost_micros)?;
            w.writeU64(t.cost_utc_day)?;
            w.writeU64(t.total_leases_granted)?;
            w.writeU64(t.total_leases_expired)?;
            w.writeU64(t.total_rejections)?;
            i += 1;
        }

        const raw = w.buf.items;
        const raw_hash = fnv1a64(raw);

        const compressed = zstdCompressWithLevel(_.alloc, raw, _.zstd_level, true) catch {
            return QuotaError.CompressionFailed;
        };
        defer {
            unsafe {
                _.alloc.free(compressed);
            }
        }

        const comp_hash = fnv1a64(compressed);
        let frame = unsafe { out_alloc.alloc(u8, QTA_HEADER_SIZE + compressed.len) } catch {
            return QuotaError.OutOfMemory;
        };

        @memcpy(frame[0..4], QTA_MAGIC);
        frame[4] = QTA_VERSION;
        frame[5] = QTA_FLAG_ZSTD;
        frame[6] = 0;
        frame[7] = 0;
        std.mem.writeInt(u32, frame[8..12], raw.len as u32, .little);
        std.mem.writeInt(u32, frame[12..16], compressed.len as u32, .little);
        std.mem.writeInt(u32, frame[16..20], t_count as u32, .little);
        std.mem.writeInt(u64, frame[20..28], raw_hash, .little);
        std.mem.writeInt(u64, frame[28..36], comp_hash, .little);
        @memcpy(frame[QTA_HEADER_SIZE..], compressed);

        return frame;
    }

    pub fn importArchive(*_, archive: []const u8): RestoreReport! {
        const hdr = inspectArchiveHeader(archive)?;
        if ((hdr.raw_size as usize) > _.max_archive_bytes) {
            return QuotaError.InvalidArchive;
        }

        const raw = zstdDecompress(_.alloc, archive[QTA_HEADER_SIZE..], _.max_archive_bytes) catch {
            return QuotaError.DecompressionFailed;
        };
        defer {
            unsafe {
                _.alloc.free(raw);
            }
        }

        if (raw.len != (hdr.raw_size as usize)) {
            return QuotaError.InvalidArchive;
        }
        if (fnv1a64(raw) != hdr.raw_fnv1a64) {
            return QuotaError.ChecksumMismatch;
        }

        let rd = BinReader.init(raw);

        const max_total_runs = rd.readU32()?;
        const max_total_mem = rd.readU64()?;
        const pro_bps = rd.readU32()?;
        const ent_bps = rd.readU32()?;
        const policy = ClusterAdmissionPolicy {
            max_total_concurrent_runs: max_total_runs,
            max_total_memory_bytes: max_total_mem,
            pro_reserve_bps: pro_bps,
            enterprise_reserve_bps: ent_bps,
        };
        policy.validate()?;

        const next_lease_id = rd.readU64()?;
        const total_cluster_rejections = rd.readU64()?;
        const t_count = (rd.readU32()?) as usize;
        if (t_count != (hdr.tenant_count as usize)) {
            return QuotaError.InvalidArchive;
        }

        // Stage restored records before mutating hub state so failure leaves hub intact
        let staged_tenants = ManagedVec<TenantRecord>.init(_.alloc);
        errdefer {
            let si: usize = 0;
            while (si < staged_tenants.items.len) {
                staged_tenants.items[si].deinit(_.alloc);
                si += 1;
            }
            staged_tenants.deinit();
        }

        let staged_index = ManagedStringMap<usize>.init(_.alloc);
        errdefer staged_index.deinit();

        let staged_total_mem: u64 = 0;
        let suspended_count: usize = 0;

        let i: usize = 0;
        while (i < t_count) {
            const tid = rd.readSlice()?;
            if (tid.len == 0) return QuotaError.InvalidArchive;
            if (staged_index.get(tid) != null) return QuotaError.InvalidArchive;

            const tier = TenantTier.fromU8(rd.readU8()?)?;
            const suspended = (rd.readU8()?) != 0;
            const reason = rd.readSlice()?;

            const limits = QuotaLimits {
                max_concurrent_runs: rd.readU32()?,
                lease_ttl_ms: rd.readU64()?,
                max_rpm: rd.readU32()?,
                max_memory_bytes: rd.readU64()?,
                max_storage_bytes: rd.readU64()?,
                max_daily_cost_micros: rd.readU64()?,
            };
            limits.validate()?;

            const mem_bytes = rd.readU64()?;
            const storage_bytes = rd.readU64()?;
            const daily_cost = rd.readU64()?;
            const cost_day = rd.readU64()?;
            const granted = rd.readU64()?;
            const expired = rd.readU64()?;
            const rejected = rd.readU64()?;

            let rec = TenantRecord.init(_.alloc, tid, tier, limits)?;
            errdefer rec.deinit(_.alloc);
            rec.suspended = suspended;
            rec.setSuspendReason(_.alloc, reason)?;
            rec.memory_bytes = mem_bytes;
            rec.storage_bytes = storage_bytes;
            rec.daily_cost_micros = daily_cost;
            rec.cost_utc_day = cost_day;
            rec.total_leases_granted = granted;
            rec.total_leases_expired = expired;
            rec.total_rejections = rejected;

            const new_idx = staged_tenants.items.len;
            staged_tenants.push(rec) catch return QuotaError.OutOfMemory;
            staged_index.put(staged_tenants.items[new_idx].tenant_id, new_idx) catch {
                let popped = staged_tenants.pop().?;
                popped.deinit(_.alloc);
                return QuotaError.OutOfMemory;
            };

            staged_total_mem = staged_total_mem +| mem_bytes;
            if (suspended) suspended_count += 1;
            i += 1;
        }

        if (rd.pos != raw.len) return QuotaError.InvalidArchive;

        // Commit staged state atomically (discard old records & transient leases)
        let old_i: usize = 0;
        while (old_i < _.tenants.items.len) {
            _.tenants.items[old_i].deinit(_.alloc);
            old_i += 1;
        }
        _.tenants.deinit();
        _.tenant_index.deinit();
        _.lease_owner.clearRetainingCapacity();

        _.tenants = staged_tenants;
        staged_tenants = ManagedVec<TenantRecord>.init(_.alloc);
        _.tenant_index = staged_index;
        staged_index = ManagedStringMap<usize>.init(_.alloc);
        _.cluster_policy = policy;
        _.next_lease_id = if (next_lease_id == 0) 1 else next_lease_id;
        _.total_active_runs = 0;
        _.total_memory_bytes = staged_total_mem;
        _.total_cluster_rejections = total_cluster_rejections;

        return RestoreReport {
            tenants_restored: t_count,
            suspended_tenants: suspended_count,
            raw_size: raw.len,
            compressed_size: hdr.compressed_size as usize,
            compression_ratio_bps: hdr.compressionRatioBps(),
        };
    }
}
