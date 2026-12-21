// @agent/toolCache — Pure-CP, zero-FFI multi-tenant AI Agent deterministic
// tool-call cache, hard byte-budget LRU eviction, TTL + Stale-While-Revalidate
// (SWR) + negative caching + tag invalidation, Singleflight in-flight request
// coalescing, and RFC 8878 Zstd ("TLC1") warm-start archive.
//
// Architecture:
//   1. Canonical Cache Keys & Dual-Scope Isolation (`CacheScope`):
//      - `TenantPrivate`: strictly isolated per `(tenant_id, tool_name, canonical_args_hash)`.
//      - `GlobalReadOnly`: shared across tenants for deterministic read-only public
//        queries (e.g. web search, public docs, immutable repo snapshots).
//      - Whitespace-insensitive JSON argument canonicalizer (`canonicalizeArgs` &
//        `computeCanonicalArgsHash`) with deterministic FNV-1a64 digests.
//   2. Hard Byte-Budget LRU Eviction & Per-Tenant Quotas:
//      - Exact byte accounting for every entry (key + metadata + payload + tags +
//        fixed record overhead).
//      - Rejects oversized entries upfront (`EntryTooLarge`) before mutating state.
//      - Enforces per-tenant byte/entry caps first, then global byte/entry caps,
//        evicting strictly least-recently-accessed entries via monotonic `lru_clock`.
//   3. TTL + Stale-While-Revalidate (SWR) + Negative Cache + Tag Invalidation:
//      - Fresh window (`now_ms < fresh_until_ms`) -> `FreshHit`.
//      - SWR grace window (`fresh_until_ms <= now_ms < stale_until_ms`) -> `StaleHit`
//        with `needs_background_refresh = true` so callers serve immediately and
//        schedule async refresh.
//      - Short-TTL negative entries (`putNegative`) -> `NegativeHit` to stop
//        repeated 404 / invalid-symbol error storms.
//      - Bulk invalidation by tag (`invalidateTag`), by tool (`invalidateTool`),
//        by tenant (`invalidateTenant`), and active expiration sweep (`sweepExpired`).
//   4. Singleflight In-Flight Request Coalescing:
//      - `beginInFlight`: first concurrent caller becomes `Leader`; subsequent
//        callers for the same canonical key join as `CoalescedWaiter` with zero
//        duplicate upstream tool execution.
//      - `completeInFlight`: populates cache (positive or negative), clears the
//        in-flight lock, returns coalesced waiter list, and credits saved latency.
//      - `failInFlight` & `reclaimExpiredInFlight`: releases lock immediately on
//        upstream failure or lease timeout so subsequent callers can retry cleanly.
//   5. RFC 8878 Zstd ("TLC1") Warm-Start Archive & Cold Restore:
//      - 36-byte dual FNV-1a64 self-verifying `"TLC1"` frame compressed via `cap:pack`,
//        supporting full or per-tenant export, single-bit tamper detection
//        (`ChecksumMismatch`), and atomic lossless cross-instance warm-start restore.
//
// Zero external C/FFI deps, deterministic `~init()` / `deinit()` RAII.

const std = @import("std");
import { zstdCompressWithLevel, zstdDecompress } from "cap:pack";
import { OwnedBytes, ManagedVec } from "cap:col";

pub const TLC_MAGIC: []const u8 = "TLC1";
pub const TLC_VERSION: u8 = 1;
pub const TLC_HEADER_SIZE: usize = 36;
pub const TLC_FLAG_ZSTD: u8 = 1;

pub const GLOBAL_TENANT_BUCKET: []const u8 = "__global__";

pub const DEFAULT_ZSTD_LEVEL: i32 = 3;
pub const DEFAULT_MAX_ARCHIVE_BYTES: usize = 32 * 1024 * 1024;
pub const DEFAULT_MAX_GLOBAL_BYTES: usize = 64 * 1024 * 1024;
pub const DEFAULT_MAX_TENANT_BYTES: usize = 8 * 1024 * 1024;
pub const DEFAULT_MAX_ENTRY_BYTES: usize = 2 * 1024 * 1024;
pub const DEFAULT_MAX_ENTRIES: usize = 65_536;
pub const DEFAULT_MAX_ENTRIES_PER_TENANT: usize = 8_192;
pub const DEFAULT_MAX_TENANTS: usize = 4_096;
pub const DEFAULT_MAX_TAGS_PER_ENTRY: usize = 32;
pub const DEFAULT_MAX_INFLIGHT_KEYS: usize = 4_096;
pub const DEFAULT_MAX_INFLIGHT_WAITERS: usize = 256;
pub const DEFAULT_MAX_AUDIT_EVENTS: usize = 4_096;
pub const DEFAULT_TTL_MS: i64 = 60_000;
pub const DEFAULT_SWR_WINDOW_MS: i64 = 30_000;
pub const DEFAULT_NEGATIVE_TTL_MS: i64 = 5_000;
pub const DEFAULT_INFLIGHT_LEASE_MS: i64 = 30_000;

/// Fixed per-entry accounting overhead (struct fields + slice headers).
pub const ENTRY_METADATA_OVERHEAD_BYTES: usize = 128;

const FNV_OFFSET_BASIS: u64 = 0xcbf29ce484222325;
const FNV_PRIME: u64 = 0x100000001b3;

// ============================================================================
// 1. Errors, Enums & Public Data Structures
// ============================================================================

pub err ToolCacheError {
    OutOfMemory,
    InvalidConfig,
    EmptyTenantId,
    EmptyToolName,
    EmptyCallerId,
    EmptyTag,
    EmptyCacheKey,
    InvalidTtl,
    InvalidSwrWindow,
    InvalidBudget,
    InvalidEntryLimit,
    TenantNotFound,
    TenantCapacityExceeded,
    EntryTooLarge,
    EntryNotFound,
    EntryCapacityExceeded,
    TooManyTags,
    InFlightNotFound,
    InFlightCapacityExceeded,
    InFlightWaiterCapacityExceeded,
    InFlightLeaderMismatch,
    InFlightAlreadyCompleted,
    InvalidArchive,
    UnsupportedArchiveVersion,
    ChecksumMismatch,
    CompressionFailed,
    DecompressionFailed,
}

pub enum CacheScope {
    TenantPrivate,
    GlobalReadOnly,

    pub fn toU8(): u8 {
        return switch (_) {
            .TenantPrivate => 0,
            .GlobalReadOnly => 1,
        };
    }

    pub static fn fromU8(v: u8): CacheScope! {
        return switch (v) {
            0 => .TenantPrivate,
            1 => .GlobalReadOnly,
            else => ToolCacheError.InvalidArchive,
        };
    }

    pub fn toStr(): []const u8 {
        return switch (_) {
            .TenantPrivate => "TenantPrivate",
            .GlobalReadOnly => "GlobalReadOnly",
        };
    }
}

pub enum LookupOutcome {
    FreshHit,
    StaleHit,
    NegativeHit,
    Miss,

    pub fn toStr(): []const u8 {
        return switch (_) {
            .FreshHit => "FreshHit",
            .StaleHit => "StaleHit",
            .NegativeHit => "NegativeHit",
            .Miss => "Miss",
        };
    }
}

pub enum InFlightRole {
    Leader,
    CoalescedWaiter,

    pub fn toStr(): []const u8 {
        return switch (_) {
            .Leader => "Leader",
            .CoalescedWaiter => "CoalescedWaiter",
        };
    }
}

pub enum EvictionReason {
    GlobalByteBudget,
    TenantByteBudget,
    GlobalEntryLimit,
    TenantEntryLimit,
    Expired,
    TagInvalidated,
    ManualDelete,
    Replaced,

    pub fn toStr(): []const u8 {
        return switch (_) {
            .GlobalByteBudget => "GlobalByteBudget",
            .TenantByteBudget => "TenantByteBudget",
            .GlobalEntryLimit => "GlobalEntryLimit",
            .TenantEntryLimit => "TenantEntryLimit",
            .Expired => "Expired",
            .TagInvalidated => "TagInvalidated",
            .ManualDelete => "ManualDelete",
            .Replaced => "Replaced",
        };
    }
}

pub enum CacheAuditKind {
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
    ArchiveRestore,

    pub fn toU8(): u8 {
        return switch (_) {
            .Put => 0,
            .NegativePut => 1,
            .HitFresh => 2,
            .HitStale => 3,
            .HitNegative => 4,
            .Miss => 5,
            .EvictLru => 6,
            .ExpireSweep => 7,
            .InvalidateTag => 8,
            .InvalidateTool => 9,
            .InvalidateTenant => 10,
            .InFlightStart => 11,
            .InFlightCoalesce => 12,
            .InFlightComplete => 13,
            .InFlightFail => 14,
            .ArchiveExport => 15,
            .ArchiveRestore => 16,
        };
    }

    pub fn toStr(): []const u8 {
        return switch (_) {
            .Put => "Put",
            .NegativePut => "NegativePut",
            .HitFresh => "HitFresh",
            .HitStale => "HitStale",
            .HitNegative => "HitNegative",
            .Miss => "Miss",
            .EvictLru => "EvictLru",
            .ExpireSweep => "ExpireSweep",
            .InvalidateTag => "InvalidateTag",
            .InvalidateTool => "InvalidateTool",
            .InvalidateTenant => "InvalidateTenant",
            .InFlightStart => "InFlightStart",
            .InFlightCoalesce => "InFlightCoalesce",
            .InFlightComplete => "InFlightComplete",
            .InFlightFail => "InFlightFail",
            .ArchiveExport => "ArchiveExport",
            .ArchiveRestore => "ArchiveRestore",
        };
    }
}

pub struct ToolCacheConfig {
    pub max_global_bytes: usize = DEFAULT_MAX_GLOBAL_BYTES,
    pub default_tenant_max_bytes: usize = DEFAULT_MAX_TENANT_BYTES,
    pub max_entry_bytes: usize = DEFAULT_MAX_ENTRY_BYTES,
    pub max_entries: usize = DEFAULT_MAX_ENTRIES,
    pub default_tenant_max_entries: usize = DEFAULT_MAX_ENTRIES_PER_TENANT,
    pub max_tenants: usize = DEFAULT_MAX_TENANTS,
    pub max_tags_per_entry: usize = DEFAULT_MAX_TAGS_PER_ENTRY,
    pub max_inflight_keys: usize = DEFAULT_MAX_INFLIGHT_KEYS,
    pub max_inflight_waiters: usize = DEFAULT_MAX_INFLIGHT_WAITERS,
    pub max_audit_events: usize = DEFAULT_MAX_AUDIT_EVENTS,
    pub default_ttl_ms: i64 = DEFAULT_TTL_MS,
    pub default_swr_window_ms: i64 = DEFAULT_SWR_WINDOW_MS,
    pub default_negative_ttl_ms: i64 = DEFAULT_NEGATIVE_TTL_MS,
    pub default_inflight_lease_ms: i64 = DEFAULT_INFLIGHT_LEASE_MS,
    pub zstd_level: i32 = DEFAULT_ZSTD_LEVEL,
    pub max_archive_bytes: usize = DEFAULT_MAX_ARCHIVE_BYTES,

    pub fn validate(): void! {
        if (_.max_global_bytes == 0 || _.default_tenant_max_bytes == 0 || _.max_entry_bytes == 0) {
            return ToolCacheError.InvalidConfig;
        }
        if (_.max_entries == 0 || _.default_tenant_max_entries == 0 || _.max_tenants == 0) {
            return ToolCacheError.InvalidConfig;
        }
        if (_.max_inflight_keys == 0 || _.max_inflight_waiters == 0) {
            return ToolCacheError.InvalidConfig;
        }
        if (_.default_ttl_ms <= 0 || _.default_negative_ttl_ms <= 0 || _.default_inflight_lease_ms <= 0) {
            return ToolCacheError.InvalidConfig;
        }
        if (_.default_swr_window_ms < 0) {
            return ToolCacheError.InvalidConfig;
        }
        if (_.max_archive_bytes < TLC_HEADER_SIZE) {
            return ToolCacheError.InvalidConfig;
        }
    }
}

pub struct TenantQuotaInput {
    pub max_bytes: usize,
    pub max_entries: usize,
}

pub struct TenantQuotaView {
    pub alloc: std.mem.Allocator,
    pub tenant_id: []u8,
    pub max_bytes: usize,
    pub max_entries: usize,
    pub used_bytes: usize,
    pub entry_count: usize,
    freed: bool = false,

    pub fn deinit(*_) {
        if (_.freed) return;
        _.freed = true;
        unsafe { _.alloc.free(_.tenant_id); }
    }

    ~init() {
        _.deinit();
    }
}

pub struct ToolPolicyInput {
    pub tool_name: []const u8,
    pub default_scope: CacheScope = .TenantPrivate,
    pub ttl_ms: i64 = DEFAULT_TTL_MS,
    pub swr_window_ms: i64 = DEFAULT_SWR_WINDOW_MS,
    pub negative_ttl_ms: i64 = DEFAULT_NEGATIVE_TTL_MS,
    pub allow_negative_cache: bool = true,
    pub allow_singleflight: bool = true,
    pub max_entry_bytes: usize = 0,
    pub estimated_cost_micros: u64 = 0,
}

pub struct ToolPolicyView {
    pub alloc: std.mem.Allocator,
    pub tool_name: []u8,
    pub default_scope: CacheScope,
    pub ttl_ms: i64,
    pub swr_window_ms: i64,
    pub negative_ttl_ms: i64,
    pub allow_negative_cache: bool,
    pub allow_singleflight: bool,
    pub max_entry_bytes: usize,
    pub estimated_cost_micros: u64,
    freed: bool = false,

    pub fn deinit(*_) {
        if (_.freed) return;
        _.freed = true;
        unsafe { _.alloc.free(_.tool_name); }
    }

    ~init() {
        _.deinit();
    }
}

pub struct CacheKeyInput {
    pub scope: CacheScope = .TenantPrivate,
    pub tenant_id: []const u8,
    pub tool_name: []const u8,
    pub canonical_args: []const u8 = "",
    pub args_hash_override: u64 = 0,
}

pub struct CachePutInput {
    pub scope: CacheScope = .TenantPrivate,
    pub tenant_id: []const u8,
    pub tool_name: []const u8,
    pub canonical_args: []const u8 = "",
    pub args_hash_override: u64 = 0,
    pub payload: []const u8,
    pub content_type: []const u8 = "application/json",
    pub tags: []const []const u8 = &.{},
    pub ttl_ms_override: i64 = 0,
    pub swr_window_ms_override: i64 = -1,
    pub origin_latency_ms: u64 = 0,
    pub now_ms: i64,
}

pub struct NegativePutInput {
    pub scope: CacheScope = .TenantPrivate,
    pub tenant_id: []const u8,
    pub tool_name: []const u8,
    pub canonical_args: []const u8 = "",
    pub args_hash_override: u64 = 0,
    pub error_code: []const u8,
    pub error_message: []const u8 = "",
    pub tags: []const []const u8 = &.{},
    pub negative_ttl_ms_override: i64 = 0,
    pub origin_latency_ms: u64 = 0,
    pub now_ms: i64,
}

pub struct LookupResult {
    pub alloc: std.mem.Allocator,
    pub outcome: LookupOutcome,
    pub cache_key: []u8,
    pub scope: CacheScope,
    pub tenant_id: []u8,
    pub tool_name: []u8,
    pub payload: []u8,
    pub content_type: []u8,
    pub error_code: []u8,
    pub error_message: []u8,
    pub is_negative: bool,
    pub needs_background_refresh: bool,
    pub version: u64,
    pub hit_count: u64,
    pub created_at_ms: i64,
    pub fresh_until_ms: i64,
    pub stale_until_ms: i64,
    pub remaining_fresh_ms: i64,
    pub remaining_stale_ms: i64,
    pub entry_bytes: usize,
    pub origin_latency_ms: u64,
    pub payload_hash: u64,
    freed: bool = false,

    pub fn deinit(*_) {
        if (_.freed) return;
        _.freed = true;
        unsafe { _.alloc.free(_.cache_key); }
        unsafe { _.alloc.free(_.tenant_id); }
        unsafe { _.alloc.free(_.tool_name); }
        unsafe { _.alloc.free(_.payload); }
        unsafe { _.alloc.free(_.content_type); }
        unsafe { _.alloc.free(_.error_code); }
        unsafe { _.alloc.free(_.error_message); }
    }

    ~init() {
        _.deinit();
    }
}

pub struct PutReceipt {
    pub alloc: std.mem.Allocator,
    pub cache_key: []u8,
    pub entry_bytes: usize,
    pub version: u64,
    pub replaced: bool,
    pub evicted_count: usize,
    pub evicted_bytes: usize,
    pub fresh_until_ms: i64,
    pub stale_until_ms: i64,
    freed: bool = false,

    pub fn deinit(*_) {
        if (_.freed) return;
        _.freed = true;
        unsafe { _.alloc.free(_.cache_key); }
    }

    ~init() {
        _.deinit();
    }
}

pub struct InvalidationReport {
    pub removed_entries: usize,
    pub reclaimed_bytes: usize,
}

pub struct SweepReport {
    pub expired_entries: usize,
    pub reclaimed_bytes: usize,
    pub reclaimed_inflight: usize,
}

pub struct InFlightBeginInput {
    pub scope: CacheScope = .TenantPrivate,
    pub tenant_id: []const u8,
    pub tool_name: []const u8,
    pub canonical_args: []const u8 = "",
    pub args_hash_override: u64 = 0,
    pub caller_id: []const u8,
    pub lease_ttl_ms: i64 = 0,
    pub now_ms: i64,
}

pub struct InFlightTicket {
    pub alloc: std.mem.Allocator,
    pub role: InFlightRole,
    pub flight_id: u64,
    pub cache_key: []u8,
    pub leader_caller_id: []u8,
    pub waiter_position: usize,
    pub total_waiters: usize,
    pub started_at_ms: i64,
    pub lease_expires_at_ms: i64,
    freed: bool = false,

    pub fn deinit(*_) {
        if (_.freed) return;
        _.freed = true;
        unsafe { _.alloc.free(_.cache_key); }
        unsafe { _.alloc.free(_.leader_caller_id); }
    }

    ~init() {
        _.deinit();
    }
}

pub struct InFlightCompleteInput {
    pub cache_key: []const u8,
    pub leader_caller_id: []const u8,
    pub payload: []const u8 = "",
    pub content_type: []const u8 = "application/json",
    pub tags: []const []const u8 = &.{},
    pub ttl_ms_override: i64 = 0,
    pub swr_window_ms_override: i64 = -1,
    pub origin_latency_ms: u64 = 0,
    pub is_negative: bool = false,
    pub error_code: []const u8 = "",
    pub error_message: []const u8 = "",
    pub now_ms: i64,
}

pub struct InFlightCompleteReceipt {
    pub alloc: std.mem.Allocator,
    pub flight_id: u64,
    pub cache_key: []u8,
    pub coalesced_waiters: usize,
    pub waiter_ids: [][]u8,
    pub put_entry_bytes: usize,
    pub evicted_count: usize,
    pub evicted_bytes: usize,
    freed: bool = false,

    pub fn deinit(*_) {
        if (_.freed) return;
        _.freed = true;
        unsafe { _.alloc.free(_.cache_key); }
        let i: usize = 0;
        while (i < _.waiter_ids.len) {
            unsafe { _.alloc.free(_.waiter_ids[i]); }
            i += 1;
        }
        unsafe { _.alloc.free(_.waiter_ids); }
    }

    ~init() {
        _.deinit();
    }
}

pub struct InFlightFailReceipt {
    pub alloc: std.mem.Allocator,
    pub flight_id: u64,
    pub cache_key: []u8,
    pub released_waiters: usize,
    pub waiter_ids: [][]u8,
    pub reason: []u8,
    freed: bool = false,

    pub fn deinit(*_) {
        if (_.freed) return;
        _.freed = true;
        unsafe { _.alloc.free(_.cache_key); }
        let i: usize = 0;
        while (i < _.waiter_ids.len) {
            unsafe { _.alloc.free(_.waiter_ids[i]); }
            i += 1;
        }
        unsafe { _.alloc.free(_.waiter_ids); }
        unsafe { _.alloc.free(_.reason); }
    }

    ~init() {
        _.deinit();
    }
}

pub struct InFlightView {
    pub alloc: std.mem.Allocator,
    pub flight_id: u64,
    pub cache_key: []u8,
    pub scope: CacheScope,
    pub tenant_id: []u8,
    pub tool_name: []u8,
    pub leader_caller_id: []u8,
    pub waiter_count: usize,
    pub started_at_ms: i64,
    pub lease_expires_at_ms: i64,
    freed: bool = false,

    pub fn deinit(*_) {
        if (_.freed) return;
        _.freed = true;
        unsafe { _.alloc.free(_.cache_key); }
        unsafe { _.alloc.free(_.tenant_id); }
        unsafe { _.alloc.free(_.tool_name); }
        unsafe { _.alloc.free(_.leader_caller_id); }
    }

    ~init() {
        _.deinit();
    }
}

pub struct InFlightList {
    pub alloc: std.mem.Allocator,
    pub items: []InFlightView,
    freed: bool = false,

    pub fn deinit(*_) {
        if (_.freed) return;
        _.freed = true;
        let i: usize = 0;
        while (i < _.items.len) {
            _.items[i].deinit();
            i += 1;
        }
        unsafe { _.alloc.free(_.items); }
    }

    ~init() {
        _.deinit();
    }
}

pub struct CacheEntrySummary {
    pub alloc: std.mem.Allocator,
    pub cache_key: []u8,
    pub scope: CacheScope,
    pub tenant_id: []u8,
    pub tool_name: []u8,
    pub is_negative: bool,
    pub entry_bytes: usize,
    pub version: u64,
    pub hit_count: u64,
    pub last_access_seq: u64,
    pub created_at_ms: i64,
    pub fresh_until_ms: i64,
    pub stale_until_ms: i64,
    pub tag_count: usize,
    freed: bool = false,

    pub fn deinit(*_) {
        if (_.freed) return;
        _.freed = true;
        unsafe { _.alloc.free(_.cache_key); }
        unsafe { _.alloc.free(_.tenant_id); }
        unsafe { _.alloc.free(_.tool_name); }
    }

    ~init() {
        _.deinit();
    }
}

pub struct CacheEntryList {
    pub alloc: std.mem.Allocator,
    pub items: []CacheEntrySummary,
    freed: bool = false,

    pub fn deinit(*_) {
        if (_.freed) return;
        _.freed = true;
        let i: usize = 0;
        while (i < _.items.len) {
            _.items[i].deinit();
            i += 1;
        }
        unsafe { _.alloc.free(_.items); }
    }

    ~init() {
        _.deinit();
    }
}

pub struct CacheStats {
    pub tenant_count: usize,
    pub policy_count: usize,
    pub entry_count: usize,
    pub global_entry_count: usize,
    pub negative_entry_count: usize,
    pub used_bytes: usize,
    pub max_global_bytes: usize,
    pub fresh_hits: u64,
    pub stale_hits: u64,
    pub negative_hits: u64,
    pub misses: u64,
    pub total_lookups: u64,
    pub hit_rate_bps: u32,
    pub evictions_lru: u64,
    pub evictions_expired: u64,
    pub invalidations_tag: u64,
    pub invalidations_manual: u64,
    pub inflight_active: usize,
    pub inflight_leaders: u64,
    pub inflight_coalesced_waiters: u64,
    pub inflight_failures: u64,
    pub saved_latency_ms: u64,
    pub saved_cost_micros: u64,
}

pub struct TenantCacheStats {
    pub alloc: std.mem.Allocator,
    pub tenant_id: []u8,
    pub entry_count: usize,
    pub negative_entry_count: usize,
    pub used_bytes: usize,
    pub max_bytes: usize,
    pub max_entries: usize,
    pub fresh_hits: u64,
    pub stale_hits: u64,
    pub negative_hits: u64,
    pub misses: u64,
    pub evictions_lru: u64,
    pub invalidations: u64,
    pub saved_latency_ms: u64,
    pub saved_cost_micros: u64,
    freed: bool = false,

    pub fn deinit(*_) {
        if (_.freed) return;
        _.freed = true;
        unsafe { _.alloc.free(_.tenant_id); }
    }

    ~init() {
        _.deinit();
    }
}

pub struct CacheAuditEvent {
    pub alloc: std.mem.Allocator,
    pub seq: u64,
    pub timestamp_ms: i64,
    pub kind: CacheAuditKind,
    pub tenant_id: []u8,
    pub tool_name: []u8,
    pub cache_key: []u8,
    pub detail: []u8,
    freed: bool = false,

    pub fn deinit(*_) {
        if (_.freed) return;
        _.freed = true;
        unsafe { _.alloc.free(_.tenant_id); }
        unsafe { _.alloc.free(_.tool_name); }
        unsafe { _.alloc.free(_.cache_key); }
        unsafe { _.alloc.free(_.detail); }
    }

    ~init() {
        _.deinit();
    }
}

pub struct CacheAuditList {
    pub alloc: std.mem.Allocator,
    pub items: []CacheAuditEvent,
    freed: bool = false,

    pub fn deinit(*_) {
        if (_.freed) return;
        _.freed = true;
        let i: usize = 0;
        while (i < _.items.len) {
            _.items[i].deinit();
            i += 1;
        }
        unsafe { _.alloc.free(_.items); }
    }

    ~init() {
        _.deinit();
    }
}

pub struct ArchiveHeader {
    pub version: u8,
    pub flags: u8,
    pub tenant_count: u16,
    pub policy_count: u16,
    pub entry_count: u16,
    pub raw_size: u32,
    pub compressed_size: u32,
    pub raw_fnv1a64: u64,
    pub compressed_fnv1a64: u64,
}

pub struct RestoreReport {
    pub tenants_restored: usize,
    pub policies_restored: usize,
    pub entries_restored: usize,
    pub entries_skipped_expired: usize,
    pub restored_bytes: usize,
    pub raw_size: u32,
    pub compressed_size: u32,
}

// ============================================================================
// 2. Hashing, Canonical Key Construction, Binary Codec & Archive Inspection
// ============================================================================

fn fnv1a64(data: []const u8): u64 {
    let h: u64 = FNV_OFFSET_BASIS;
    let i: usize = 0;
    while (i < data.len) {
        h ^= (data[i] as u64);
        h = h *% FNV_PRIME;
        i += 1;
    }
    return h;
}

/// Computes a deterministic FNV-1a64 digest for tool payloads or raw buffers.
pub fn computePayloadHash(data: []const u8): u64 {
    return fnv1a64(data);
}

/// Strips insignificant JSON whitespace outside quoted string literals so
/// semantically identical tool argument objects hash to the exact same key.
pub fn canonicalizeArgs(alloc: std.mem.Allocator, raw_args: []const u8): []u8! {
    let buf = OwnedBytes.init(alloc);
    errdefer buf.deinit();

    let in_string: bool = false;
    let escaped: bool = false;
    let i: usize = 0;
    while (i < raw_args.len) {
        const ch = raw_args[i];
        if (in_string) {
            buf.appendByte(ch) catch return ToolCacheError.OutOfMemory;
            if (escaped) {
                escaped = false;
            } else if (ch == '\\') {
                escaped = true;
            } else if (ch == '"') {
                in_string = false;
            }
        } else {
            if (ch == ' ' || ch == '\t' || ch == '\r' || ch == '\n') {
                i += 1;
                continue;
            }
            if (ch == '"') {
                in_string = true;
            }
            buf.appendByte(ch) catch return ToolCacheError.OutOfMemory;
        }
        i += 1;
    }
    return buf.toOwnedSlice() catch return ToolCacheError.OutOfMemory;
}

/// Computes a deterministic FNV-1a64 hash over whitespace-canonicalized tool arguments.
pub fn computeCanonicalArgsHash(raw_args: []const u8): u64 {
    let h: u64 = FNV_OFFSET_BASIS;
    let in_string: bool = false;
    let escaped: bool = false;
    let i: usize = 0;
    while (i < raw_args.len) {
        const ch = raw_args[i];
        if (in_string) {
            h ^= (ch as u64);
            h = h *% FNV_PRIME;
            if (escaped) {
                escaped = false;
            } else if (ch == '\\') {
                escaped = true;
            } else if (ch == '"') {
                in_string = false;
            }
        } else {
            if (ch == ' ' || ch == '\t' || ch == '\r' || ch == '\n') {
                i += 1;
                continue;
            }
            if (ch == '"') {
                in_string = true;
            }
            h ^= (ch as u64);
            h = h *% FNV_PRIME;
        }
        i += 1;
    }
    return h;
}

/// Builds a deterministic canonical cache key string:
///   - `TenantPrivate`:  `priv:<tenant_id>:<tool_name>:<16-hex-hash>`
///   - `GlobalReadOnly`: `glob:__global__:<tool_name>:<16-hex-hash>`
pub fn buildCanonicalCacheKey(
    alloc: std.mem.Allocator,
    scope: CacheScope,
    tenant_id: []const u8,
    tool_name: []const u8,
    args_hash: u64,
): []u8! {
    if (tool_name.len == 0) return ToolCacheError.EmptyToolName;
    if (scope == .TenantPrivate && tenant_id.len == 0) {
        return ToolCacheError.EmptyTenantId;
    }
    const prefix: []const u8 = if (scope == .GlobalReadOnly) "glob" else "priv";
    const bucket: []const u8 = if (scope == .GlobalReadOnly) GLOBAL_TENANT_BUCKET else tenant_id;
    let out = OwnedBytes.init(alloc);
    errdefer out.deinit();
    out.appendFmt("{s}:{s}:{s}:{x:0>16}", .{ prefix, bucket, tool_name, args_hash }) catch return ToolCacheError.OutOfMemory;
    return out.toOwnedSlice() catch return ToolCacheError.OutOfMemory;
}

fn dupStr(alloc: std.mem.Allocator, s: []const u8): []u8! {
    return unsafe { alloc.dupe(u8, s) } catch return ToolCacheError.OutOfMemory;
}

fn freeBytes(alloc: std.mem.Allocator, s: []u8) {
    unsafe {
        unsafe { alloc.free(s); }
    }
}

fn freeBytesSlice(alloc: std.mem.Allocator, s: [][]u8) {
    unsafe {
        unsafe { alloc.free(s); }
    }
}

fn dupStrSlice(alloc: std.mem.Allocator, src: []const []const u8): [][]u8! {
    let out = unsafe { alloc.alloc([]u8, src.len) } catch return ToolCacheError.OutOfMemory;
    let i: usize = 0;
    errdefer {
        let j: usize = 0;
        while (j < i) {
            freeBytes(alloc, out[j]);
            j += 1;
        }
        freeBytesSlice(alloc, out);
    }
    while (i < src.len) {
        out[i] = dupStr(alloc, src[i])?;
        i += 1;
    }
    return out;
}

fn dupOwnedStrSlice(alloc: std.mem.Allocator, src: []const []u8): [][]u8! {
    let out = unsafe { alloc.alloc([]u8, src.len) } catch return ToolCacheError.OutOfMemory;
    let i: usize = 0;
    errdefer {
        let j: usize = 0;
        while (j < i) {
            freeBytes(alloc, out[j]);
            j += 1;
        }
        freeBytesSlice(alloc, out);
    }
    while (i < src.len) {
        out[i] = dupStr(alloc, src[i])?;
        i += 1;
    }
    return out;
}

fn computeEntryBytes(
    cache_key: []const u8,
    tenant_id: []const u8,
    tool_name: []const u8,
    payload: []const u8,
    content_type: []const u8,
    error_code: []const u8,
    error_message: []const u8,
    tags: []const []const u8,
): usize {
    let total: usize = ENTRY_METADATA_OVERHEAD_BYTES;
    total += cache_key.len;
    total += tenant_id.len;
    total += tool_name.len;
    total += payload.len;
    total += content_type.len;
    total += error_code.len;
    total += error_message.len;
    let i: usize = 0;
    while (i < tags.len) {
        total += tags[i].len + 16;
        i += 1;
    }
    return total;
}

fn computeOwnedEntryBytes(
    cache_key: []const u8,
    tenant_id: []const u8,
    tool_name: []const u8,
    payload: []const u8,
    content_type: []const u8,
    error_code: []const u8,
    error_message: []const u8,
    tags: []const []u8,
): usize {
    let total: usize = ENTRY_METADATA_OVERHEAD_BYTES;
    total += cache_key.len;
    total += tenant_id.len;
    total += tool_name.len;
    total += payload.len;
    total += content_type.len;
    total += error_code.len;
    total += error_message.len;
    let i: usize = 0;
    while (i < tags.len) {
        total += tags[i].len + 16;
        i += 1;
    }
    return total;
}

struct BinWriter {
    alloc: std.mem.Allocator,
    buf: OwnedBytes,

    static fn init(alloc: std.mem.Allocator): BinWriter {
        return BinWriter { alloc: alloc, buf: OwnedBytes.init(alloc) };
    }

    fn deinit(*_) {
        _.buf.deinit();
    }

    fn writeU8(*_, v: u8): void! {
        _.buf.appendByte(v) catch return ToolCacheError.OutOfMemory;
    }

    fn writeBool(*_, v: bool): void! {
        _.writeU8(if (v) 1 else 0)?;
    }

    fn writeU32LE(*_, v: u32): void! {
        let tmp: [4]u8 = undefined;
        std.mem.writeInt(u32, tmp[0..4], v, .little);
        _.buf.appendSlice(tmp[0..4]) catch return ToolCacheError.OutOfMemory;
    }

    fn writeU64LE(*_, v: u64): void! {
        let tmp: [8]u8 = undefined;
        std.mem.writeInt(u64, tmp[0..8], v, .little);
        _.buf.appendSlice(tmp[0..8]) catch return ToolCacheError.OutOfMemory;
    }

    fn writeI64LE(*_, v: i64): void! {
        let tmp: [8]u8 = undefined;
        std.mem.writeInt(i64, tmp[0..8], v, .little);
        _.buf.appendSlice(tmp[0..8]) catch return ToolCacheError.OutOfMemory;
    }

    fn writeStr(*_, s: []const u8): void! {
        if (s.len > std.math.maxInt(u32)) return ToolCacheError.InvalidArchive;
        _.writeU32LE(@intCast(s.len))?;
        _.buf.appendSlice(s) catch return ToolCacheError.OutOfMemory;
    }

    fn toOwnedSlice(*_): []u8! {
        return _.buf.toOwnedSlice() catch return ToolCacheError.OutOfMemory;
    }
}

struct BinReader {
    data: []const u8,
    pos: usize,

    fn readU8(*_): u8! {
        if (_.pos + 1 > _.data.len) return ToolCacheError.InvalidArchive;
        const v = _.data[_.pos];
        _.pos += 1;
        return v;
    }

    fn readBool(*_): bool! {
        const v = _.readU8()?;
        if (v == 0) return false;
        if (v == 1) return true;
        return ToolCacheError.InvalidArchive;
    }

    fn readU32LE(*_): u32! {
        if (_.pos + 4 > _.data.len) return ToolCacheError.InvalidArchive;
        const v = std.mem.readInt(u32, _.data[_.pos .. _.pos + 4][0..4], .little);
        _.pos += 4;
        return v;
    }

    fn readU64LE(*_): u64! {
        if (_.pos + 8 > _.data.len) return ToolCacheError.InvalidArchive;
        const v = std.mem.readInt(u64, _.data[_.pos .. _.pos + 8][0..8], .little);
        _.pos += 8;
        return v;
    }

    fn readI64LE(*_): i64! {
        if (_.pos + 8 > _.data.len) return ToolCacheError.InvalidArchive;
        const v = std.mem.readInt(i64, _.data[_.pos .. _.pos + 8][0..8], .little);
        _.pos += 8;
        return v;
    }

    fn readStrOwned(*_, alloc: std.mem.Allocator): []u8! {
        const len = (_.readU32LE()?) as usize;
        if (_.pos + len > _.data.len) return ToolCacheError.InvalidArchive;
        const s = dupStr(alloc, _.data[_.pos .. _.pos + len])?;
        _.pos += len;
        return s;
    }
}

/// Validates and parses the 36-byte `"TLC1"` Zstd archive header, verifying
/// magic bytes, version, flags, payload length, and compressed FNV-1a64 checksum.
pub fn inspectArchiveHeader(archive: []const u8): ArchiveHeader! {
    if (archive.len < TLC_HEADER_SIZE) {
        return ToolCacheError.InvalidArchive;
    }
    if (!std.mem.eql(u8, archive[0..4], TLC_MAGIC)) {
        return ToolCacheError.InvalidArchive;
    }
    const version = archive[4];
    if (version != TLC_VERSION) {
        return ToolCacheError.UnsupportedArchiveVersion;
    }
    const flags = archive[5];
    if ((flags & TLC_FLAG_ZSTD) == 0) {
        return ToolCacheError.InvalidArchive;
    }
    const tenant_count = std.mem.readInt(u16, archive[6..8], .little);
    const policy_count = std.mem.readInt(u16, archive[8..10], .little);
    const entry_count = std.mem.readInt(u16, archive[10..12], .little);
    const raw_size = std.mem.readInt(u32, archive[12..16], .little);
    const compressed_size = std.mem.readInt(u32, archive[16..20], .little);
    const raw_fnv1a64 = std.mem.readInt(u64, archive[20..28], .little);
    const compressed_fnv1a64 = std.mem.readInt(u64, archive[28..36], .little);

    if (archive.len != TLC_HEADER_SIZE + (compressed_size as usize)) {
        return ToolCacheError.InvalidArchive;
    }
    const comp_payload = archive[TLC_HEADER_SIZE..];
    if (fnv1a64(comp_payload) != compressed_fnv1a64) {
        return ToolCacheError.ChecksumMismatch;
    }
    return ArchiveHeader {
        version: version,
        flags: flags,
        tenant_count: tenant_count,
        policy_count: policy_count,
        entry_count: entry_count,
        raw_size: raw_size,
        compressed_size: compressed_size,
        raw_fnv1a64: raw_fnv1a64,
        compressed_fnv1a64: compressed_fnv1a64,
    };
}

// ============================================================================
// 3. Internal Owned Storage Records
// ============================================================================

struct ToolPolicyRecord {
    tool_name: []u8,
    default_scope: CacheScope,
    ttl_ms: i64,
    swr_window_ms: i64,
    negative_ttl_ms: i64,
    allow_negative_cache: bool,
    allow_singleflight: bool,
    max_entry_bytes: usize,
    estimated_cost_micros: u64,

    fn deinit(*_, alloc: std.mem.Allocator) {
        unsafe { alloc.free(_.tool_name); }
    }
}

struct TenantBucketRecord {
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

    fn deinit(*_, alloc: std.mem.Allocator) {
        unsafe { alloc.free(_.tenant_id); }
    }
}

struct CacheEntryRecord {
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

    fn deinit(*_, alloc: std.mem.Allocator) {
        unsafe { alloc.free(_.cache_key); }
        unsafe { alloc.free(_.tenant_id); }
        unsafe { alloc.free(_.tool_name); }
        unsafe { alloc.free(_.payload); }
        unsafe { alloc.free(_.content_type); }
        unsafe { alloc.free(_.error_code); }
        unsafe { alloc.free(_.error_message); }
        let i: usize = 0;
        while (i < _.tags.len) {
            unsafe { alloc.free(_.tags[i]); }
            i += 1;
        }
        unsafe { alloc.free(_.tags); }
    }

    fn hasTag(tag: []const u8): bool {
        let i: usize = 0;
        while (i < _.tags.len) {
            if (std.mem.eql(u8, _.tags[i], tag)) return true;
            i += 1;
        }
        return false;
    }
}

struct InFlightRecord {
    flight_id: u64,
    cache_key: []u8,
    scope: CacheScope,
    tenant_id: []u8,
    tool_name: []u8,
    args_hash: u64,
    leader_caller_id: []u8,
    waiters: ManagedVec<[]u8>,
    started_at_ms: i64,
    lease_expires_at_ms: i64,

    fn deinit(*_, alloc: std.mem.Allocator) {
        unsafe { alloc.free(_.cache_key); }
        unsafe { alloc.free(_.tenant_id); }
        unsafe { alloc.free(_.tool_name); }
        unsafe { alloc.free(_.leader_caller_id); }
        let i: usize = 0;
        while (i < _.waiters.items.len) {
            unsafe { alloc.free(_.waiters.items[i]); }
            i += 1;
        }
        _.waiters.deinit();
    }
}

struct AuditEventRecord {
    seq: u64,
    timestamp_ms: i64,
    kind: CacheAuditKind,
    tenant_id: []u8,
    tool_name: []u8,
    cache_key: []u8,
    detail: []u8,

    fn deinit(*_, alloc: std.mem.Allocator) {
        unsafe { alloc.free(_.tenant_id); }
        unsafe { alloc.free(_.tool_name); }
        unsafe { alloc.free(_.cache_key); }
        unsafe { alloc.free(_.detail); }
    }
}

// ============================================================================
// 4. Core Multi-Tenant Engine: ToolCacheEngine
// ============================================================================

pub struct ToolCacheEngine {
    alloc: std.mem.Allocator,
    config: ToolCacheConfig,
    tenants: ManagedVec<TenantBucketRecord>,
    policies: ManagedVec<ToolPolicyRecord>,
    entries: ManagedVec<CacheEntryRecord>,
    inflights: ManagedVec<InFlightRecord>,
    audits: ManagedVec<AuditEventRecord>,

    used_bytes: usize = 0,
    lru_clock: u64 = 1,
    next_version: u64 = 1,
    next_flight_id: u64 = 1,
    next_audit_seq: u64 = 1,

    fresh_hits: u64 = 0,
    stale_hits: u64 = 0,
    negative_hits: u64 = 0,
    misses: u64 = 0,
    evictions_lru: u64 = 0,
    evictions_expired: u64 = 0,
    invalidations_tag: u64 = 0,
    invalidations_manual: u64 = 0,
    inflight_leaders: u64 = 0,
    inflight_coalesced_waiters: u64 = 0,
    inflight_failures: u64 = 0,
    saved_latency_ms: u64 = 0,
    saved_cost_micros: u64 = 0,

    freed: bool = false,

    pub static fn init(alloc: std.mem.Allocator): ToolCacheEngine {
        return ToolCacheEngine {
            alloc: alloc,
            config: ToolCacheConfig {},
            tenants: ManagedVec<TenantBucketRecord>.init(alloc),
            policies: ManagedVec<ToolPolicyRecord>.init(alloc),
            entries: ManagedVec<CacheEntryRecord>.init(alloc),
            inflights: ManagedVec<InFlightRecord>.init(alloc),
            audits: ManagedVec<AuditEventRecord>.init(alloc),
            freed: false,
        };
    }

    pub static fn initWithConfig(alloc: std.mem.Allocator, config: ToolCacheConfig): ToolCacheEngine! {
        config.validate()?;
        return ToolCacheEngine {
            alloc: alloc,
            config: config,
            tenants: ManagedVec<TenantBucketRecord>.init(alloc),
            policies: ManagedVec<ToolPolicyRecord>.init(alloc),
            entries: ManagedVec<CacheEntryRecord>.init(alloc),
            inflights: ManagedVec<InFlightRecord>.init(alloc),
            audits: ManagedVec<AuditEventRecord>.init(alloc),
            freed: false,
        };
    }

    pub fn deinit(*_) {
        if (_.freed) return;
        _.freed = true;
        _.clearAllInternal();
        _.tenants.deinit();
        _.policies.deinit();
        _.entries.deinit();
        _.inflights.deinit();
        _.audits.deinit();
    }

    ~init() {
        _.deinit();
    }

    fn clearAllInternal(*_) {
        let i: usize = 0;
        while (i < _.entries.items.len) {
            _.entries.items[i].deinit(_.alloc);
            i += 1;
        }
        _.entries.clearRetainingCapacity();

        i = 0;
        while (i < _.inflights.items.len) {
            _.inflights.items[i].deinit(_.alloc);
            i += 1;
        }
        _.inflights.clearRetainingCapacity();

        i = 0;
        while (i < _.policies.items.len) {
            _.policies.items[i].deinit(_.alloc);
            i += 1;
        }
        _.policies.clearRetainingCapacity();

        i = 0;
        while (i < _.tenants.items.len) {
            _.tenants.items[i].deinit(_.alloc);
            i += 1;
        }
        _.tenants.clearRetainingCapacity();

        i = 0;
        while (i < _.audits.items.len) {
            _.audits.items[i].deinit(_.alloc);
            i += 1;
        }
        _.audits.clearRetainingCapacity();

        _.used_bytes = 0;
    }

    // ------------------------------------------------------------------------
    // 4.1 Internal Lookup Helpers & Accounting
    // ------------------------------------------------------------------------

    fn findTenantIndex(tenant_id: []const u8): usize? {
        let i: usize = 0;
        while (i < _.tenants.items.len) {
            if (std.mem.eql(u8, _.tenants.items[i].tenant_id, tenant_id)) return i;
            i += 1;
        }
        return null;
    }

    fn ensureTenantIndex(*_, tenant_id: []const u8): usize! {
        if (tenant_id.len == 0) return ToolCacheError.EmptyTenantId;
        if (idx := _.findTenantIndex(tenant_id)) {
            return idx;
        }
        if (_.tenants.items.len >= _.config.max_tenants) {
            return ToolCacheError.TenantCapacityExceeded;
        }
        const tid = dupStr(_.alloc, tenant_id)?;
        errdefer { unsafe { _.alloc.free(tid); } }
        const default_bytes = if (std.mem.eql(u8, tenant_id, GLOBAL_TENANT_BUCKET))
            _.config.max_global_bytes
        else
            _.config.default_tenant_max_bytes;
        const default_entries = if (std.mem.eql(u8, tenant_id, GLOBAL_TENANT_BUCKET))
            _.config.max_entries
        else
            _.config.default_tenant_max_entries;

        _.tenants.push(TenantBucketRecord {
            tenant_id: tid,
            max_bytes: default_bytes,
            max_entries: default_entries,
            used_bytes: 0,
            entry_count: 0,
            negative_entry_count: 0,
            fresh_hits: 0,
            stale_hits: 0,
            negative_hits: 0,
            misses: 0,
            evictions_lru: 0,
            invalidations: 0,
            saved_latency_ms: 0,
            saved_cost_micros: 0,
        }) catch return ToolCacheError.OutOfMemory;
        return _.tenants.items.len - 1;
    }

    fn findPolicyIndex(tool_name: []const u8): usize? {
        let i: usize = 0;
        while (i < _.policies.items.len) {
            if (std.mem.eql(u8, _.policies.items[i].tool_name, tool_name)) return i;
            i += 1;
        }
        return null;
    }

    fn findEntryIndex(cache_key: []const u8): usize? {
        let i: usize = 0;
        while (i < _.entries.items.len) {
            if (std.mem.eql(u8, _.entries.items[i].cache_key, cache_key)) return i;
            i += 1;
        }
        return null;
    }

    fn findInFlightIndex(cache_key: []const u8): usize? {
        let i: usize = 0;
        while (i < _.inflights.items.len) {
            if (std.mem.eql(u8, _.inflights.items[i].cache_key, cache_key)) return i;
            i += 1;
        }
        return null;
    }

    fn recordAudit(
        *_,
        timestamp_ms: i64,
        kind: CacheAuditKind,
        tenant_id: []const u8,
        tool_name: []const u8,
        cache_key: []const u8,
        detail: []const u8,
    ) {
        if (_.config.max_audit_events == 0) return;
        const tid = unsafe { _.alloc.dupe(u8, tenant_id) } catch return;
        const tn = unsafe { _.alloc.dupe(u8, tool_name) } catch {
            unsafe { _.alloc.free(tid); }
            return;
        };
        const ck = unsafe { _.alloc.dupe(u8, cache_key) } catch {
            unsafe { _.alloc.free(tid); }
            unsafe { _.alloc.free(tn); }
            return;
        };
        const dt = unsafe { _.alloc.dupe(u8, detail) } catch {
            unsafe { _.alloc.free(tid); }
            unsafe { _.alloc.free(tn); }
            unsafe { _.alloc.free(ck); }
            return;
        };

        if (_.audits.items.len >= _.config.max_audit_events) {
            _.audits.items[0].deinit(_.alloc);
            * = _.audits.orderedRemove(0);
        }

        const seq = _.next_audit_seq;
        _.next_audit_seq += 1;
        _.audits.push(AuditEventRecord {
            seq: seq,
            timestamp_ms: timestamp_ms,
            kind: kind,
            tenant_id: tid,
            tool_name: tn,
            cache_key: ck,
            detail: dt,
        }) catch {
            unsafe { _.alloc.free(tid); }
            unsafe { _.alloc.free(tn); }
            unsafe { _.alloc.free(ck); }
            unsafe { _.alloc.free(dt); }
        };
    }

    fn resolveArgsHash(canonical_args: []const u8, args_hash_override: u64): u64 {
        if (args_hash_override != 0) return args_hash_override;
        return computeCanonicalArgsHash(canonical_args);
    }

    fn resolveBucketTenant(scope: CacheScope, tenant_id: []const u8): []const u8! {
        if (scope == .GlobalReadOnly) return GLOBAL_TENANT_BUCKET;
        if (tenant_id.len == 0) return ToolCacheError.EmptyTenantId;
        return tenant_id;
    }

    fn removeEntryAt(*_, idx: usize): usize {
        const entry_bytes = _.entries.items[idx].entry_bytes;
        const is_neg = _.entries.items[idx].is_negative;
        if (t_idx := _.findTenantIndex(_.entries.items[idx].tenant_id)) {
            let tb = &_.tenants.items[t_idx];
            if (tb.used_bytes >= entry_bytes) {
                tb.used_bytes -= entry_bytes;
            } else {
                tb.used_bytes = 0;
            }
            if (tb.entry_count > 0) tb.entry_count -= 1;
            if (is_neg && tb.negative_entry_count > 0) tb.negative_entry_count -= 1;
        }
        if (_.used_bytes >= entry_bytes) {
            _.used_bytes -= entry_bytes;
        } else {
            _.used_bytes = 0;
        }
        _.entries.items[idx].deinit(_.alloc);
        * = _.entries.swapRemove(idx);
        return entry_bytes;
    }

    fn findLruVictimForTenant(tenant_id: []const u8): usize? {
        let best_idx: usize? = null;
        let best_seq: u64 = std.math.maxInt(u64);
        let i: usize = 0;
        while (i < _.entries.items.len) {
            const e = &_.entries.items[i];
            if (std.mem.eql(u8, e.tenant_id, tenant_id)) {
                if (best_idx == null || e.last_access_seq < best_seq) {
                    best_idx = i;
                    best_seq = e.last_access_seq;
                }
            }
            i += 1;
        }
        return best_idx;
    }

    fn findLruVictimGlobal(): usize? {
        if (_.entries.items.len == 0) return null;
        let best_idx: usize = 0;
        let best_seq: u64 = _.entries.items[0].last_access_seq;
        let i: usize = 1;
        while (i < _.entries.items.len) {
            if (_.entries.items[i].last_access_seq < best_seq) {
                best_idx = i;
                best_seq = _.entries.items[i].last_access_seq;
            }
            i += 1;
        }
        return best_idx;
    }

    fn evictForTenantBudget(
        *_,
        tenant_id: []const u8,
        needed_bytes: usize,
        now_ms: i64,
        evicted_count: *usize,
        evicted_bytes: *usize,
    ) {
        const t_idx = _.findTenantIndex(tenant_id) orelse return;
        while (true) {
            const tb = &_.tenants.items[t_idx];
            const over_bytes = (tb.used_bytes + needed_bytes) > tb.max_bytes;
            const over_entries = (tb.entry_count + 1) > tb.max_entries;
            if (!over_bytes && !over_entries) break;

            if (victim_idx := _.findLruVictimForTenant(tenant_id)) {
                const v_key = _.entries.items[victim_idx].cache_key;
                const v_tool = _.entries.items[victim_idx].tool_name;
                _.recordAudit(now_ms, .EvictLru, tenant_id, v_tool, v_key, "tenant-budget-lru");
                const freed = _.removeEntryAt(victim_idx);
                evicted_count.* += 1;
                evicted_bytes.* += freed;
                _.evictions_lru += 1;
                _.tenants.items[t_idx].evictions_lru += 1;
            } else {
                break;
            }
        }
    }

    fn evictForGlobalBudget(
        *_,
        needed_bytes: usize,
        now_ms: i64,
        evicted_count: *usize,
        evicted_bytes: *usize,
    ) {
        while (true) {
            const over_bytes = (_.used_bytes + needed_bytes) > _.config.max_global_bytes;
            const over_entries = (_.entries.items.len + 1) > _.config.max_entries;
            if (!over_bytes && !over_entries) break;

            if (victim_idx := _.findLruVictimGlobal()) {
                const v_tid = _.entries.items[victim_idx].tenant_id;
                const v_tool = _.entries.items[victim_idx].tool_name;
                const v_key = _.entries.items[victim_idx].cache_key;
                const victim_t_idx = _.findTenantIndex(v_tid);
                _.recordAudit(now_ms, .EvictLru, v_tid, v_tool, v_key, "global-budget-lru");
                const freed = _.removeEntryAt(victim_idx);
                evicted_count.* += 1;
                evicted_bytes.* += freed;
                _.evictions_lru += 1;
                if (ti := victim_t_idx) {
                    _.tenants.items[ti].evictions_lru += 1;
                }
            } else {
                break;
            }
        }
    }

    // ------------------------------------------------------------------------
    // 4.2 Tenant Quotas & Per-Tool Policies
    // ------------------------------------------------------------------------

    /// Sets custom byte and entry quota caps for a tenant. If the tenant already
    /// holds more bytes/entries than the new cap, LRU eviction runs immediately.
    pub fn setTenantQuota(*_, tenant_id: []const u8, quota: TenantQuotaInput, now_ms: i64): usize! {
        if (tenant_id.len == 0) return ToolCacheError.EmptyTenantId;
        if (quota.max_bytes == 0) return ToolCacheError.InvalidBudget;
        if (quota.max_entries == 0) return ToolCacheError.InvalidEntryLimit;

        const t_idx = _.ensureTenantIndex(tenant_id)?;
        _.tenants.items[t_idx].max_bytes = quota.max_bytes;
        _.tenants.items[t_idx].max_entries = quota.max_entries;

        let evicted_count: usize = 0;
        while (_.tenants.items[t_idx].used_bytes > quota.max_bytes || _.tenants.items[t_idx].entry_count > quota.max_entries) {
            if (victim_idx := _.findLruVictimForTenant(tenant_id)) {
                const v_tool = _.entries.items[victim_idx].tool_name;
                const v_key = _.entries.items[victim_idx].cache_key;
                _.recordAudit(now_ms, .EvictLru, tenant_id, v_tool, v_key, "quota-tighten-lru");
                * = _.removeEntryAt(victim_idx);
                evicted_count += 1;
                _.evictions_lru += 1;
                _.tenants.items[t_idx].evictions_lru += 1;
            } else {
                break;
            }
        }
        return evicted_count;
    }

    pub fn getTenantQuota(out_alloc: std.mem.Allocator, tenant_id: []const u8): TenantQuotaView! {
        const t_idx = _.findTenantIndex(tenant_id) orelse return ToolCacheError.TenantNotFound;
        const tb = &_.tenants.items[t_idx];
        return TenantQuotaView {
            alloc: out_alloc,
            tenant_id: dupStr(out_alloc, tb.tenant_id)?,
            max_bytes: tb.max_bytes,
            max_entries: tb.max_entries,
            used_bytes: tb.used_bytes,
            entry_count: tb.entry_count,
            freed: false,
        };
    }

    /// Registers or updates a per-tool caching policy (TTL, SWR window, negative
    /// TTL, max entry size, estimated cost savings).
    pub fn setToolPolicy(*_, input: ToolPolicyInput): void! {
        if (input.tool_name.len == 0) return ToolCacheError.EmptyToolName;
        if (input.ttl_ms <= 0) return ToolCacheError.InvalidTtl;
        if (input.swr_window_ms < 0) return ToolCacheError.InvalidSwrWindow;
        if (input.negative_ttl_ms <= 0) return ToolCacheError.InvalidTtl;

        if (idx := _.findPolicyIndex(input.tool_name)) {
            let p = &_.policies.items[idx];
            p.default_scope = input.default_scope;
            p.ttl_ms = input.ttl_ms;
            p.swr_window_ms = input.swr_window_ms;
            p.negative_ttl_ms = input.negative_ttl_ms;
            p.allow_negative_cache = input.allow_negative_cache;
            p.allow_singleflight = input.allow_singleflight;
            p.max_entry_bytes = input.max_entry_bytes;
            p.estimated_cost_micros = input.estimated_cost_micros;
            return;
        }

        const name = dupStr(_.alloc, input.tool_name)?;
        errdefer { unsafe { _.alloc.free(name); } }
        _.policies.push(ToolPolicyRecord {
            tool_name: name,
            default_scope: input.default_scope,
            ttl_ms: input.ttl_ms,
            swr_window_ms: input.swr_window_ms,
            negative_ttl_ms: input.negative_ttl_ms,
            allow_negative_cache: input.allow_negative_cache,
            allow_singleflight: input.allow_singleflight,
            max_entry_bytes: input.max_entry_bytes,
            estimated_cost_micros: input.estimated_cost_micros,
        }) catch return ToolCacheError.OutOfMemory;
    }

    pub fn getToolPolicy(out_alloc: std.mem.Allocator, tool_name: []const u8): ToolPolicyView? {
        const idx = _.findPolicyIndex(tool_name) orelse return null;
        const p = &_.policies.items[idx];
        const name = unsafe { out_alloc.dupe(u8, p.tool_name) } catch return null;
        return ToolPolicyView {
            alloc: out_alloc,
            tool_name: name,
            default_scope: p.default_scope,
            ttl_ms: p.ttl_ms,
            swr_window_ms: p.swr_window_ms,
            negative_ttl_ms: p.negative_ttl_ms,
            allow_negative_cache: p.allow_negative_cache,
            allow_singleflight: p.allow_singleflight,
            max_entry_bytes: p.max_entry_bytes,
            estimated_cost_micros: p.estimated_cost_micros,
            freed: false,
        };
    }

    pub fn removeToolPolicy(*_, tool_name: []const u8): bool {
        if (idx := _.findPolicyIndex(tool_name)) {
            _.policies.items[idx].deinit(_.alloc);
            * = _.policies.swapRemove(idx);
            return true;
        }
        return false;
    }

    // ------------------------------------------------------------------------
    // 4.3 Cache Put, Negative Put & Deterministic Lookup (TTL + SWR)
    // ------------------------------------------------------------------------

    fn effectiveMaxEntryBytes(tool_name: []const u8): usize {
        if (p_idx := _.findPolicyIndex(tool_name)) {
            const cap_bytes = _.policies.items[p_idx].max_entry_bytes;
            if (cap_bytes > 0 && cap_bytes < _.config.max_entry_bytes) {
                return cap_bytes;
            }
        }
        return _.config.max_entry_bytes;
    }

    fn effectiveTtlAndSwr(tool_name: []const u8, ttl_override: i64, swr_override: i64): struct { ttl_ms: i64, swr_ms: i64 } {
        let ttl: i64 = _.config.default_ttl_ms;
        let swr: i64 = _.config.default_swr_window_ms;
        if (p_idx := _.findPolicyIndex(tool_name)) {
            ttl = _.policies.items[p_idx].ttl_ms;
            swr = _.policies.items[p_idx].swr_window_ms;
        }
        if (ttl_override > 0) ttl = ttl_override;
        if (swr_override >= 0) swr = swr_override;
        return .{ ttl_ms: ttl, swr_ms: swr };
    }

    fn effectiveNegativeTtl(tool_name: []const u8, neg_override: i64): i64 {
        let neg_ttl: i64 = _.config.default_negative_ttl_ms;
        if (p_idx := _.findPolicyIndex(tool_name)) {
            neg_ttl = _.policies.items[p_idx].negative_ttl_ms;
        }
        if (neg_override > 0) neg_ttl = neg_override;
        return neg_ttl;
    }

    fn effectiveCostMicros(tool_name: []const u8): u64 {
        if (p_idx := _.findPolicyIndex(tool_name)) {
            return _.policies.items[p_idx].estimated_cost_micros;
        }
        return 0;
    }

    fn insertOrReplaceEntry(
        *_,
        out_alloc: std.mem.Allocator,
        scope: CacheScope,
        bucket_tenant: []const u8,
        tool_name: []const u8,
        args_hash: u64,
        cache_key: []const u8,
        payload: []const u8,
        content_type: []const u8,
        is_negative: bool,
        error_code: []const u8,
        error_message: []const u8,
        tags: []const []const u8,
        ttl_ms: i64,
        swr_window_ms: i64,
        origin_latency_ms: u64,
        now_ms: i64,
    ): PutReceipt! {
        if (tags.len > _.config.max_tags_per_entry) {
            return ToolCacheError.TooManyTags;
        }
        let ti: usize = 0;
        while (ti < tags.len) {
            if (tags[ti].len == 0) return ToolCacheError.EmptyTag;
            ti += 1;
        }
        if (ttl_ms <= 0) return ToolCacheError.InvalidTtl;
        if (swr_window_ms < 0) return ToolCacheError.InvalidSwrWindow;

        const t_idx = _.ensureTenantIndex(bucket_tenant)?;
        const entry_bytes = computeEntryBytes(
            cache_key,
            bucket_tenant,
            tool_name,
            payload,
            content_type,
            error_code,
            error_message,
            tags,
        );

        const max_entry = _.effectiveMaxEntryBytes(tool_name);
        if (entry_bytes > max_entry || entry_bytes > _.tenants.items[t_idx].max_bytes || entry_bytes > _.config.max_global_bytes) {
            return ToolCacheError.EntryTooLarge;
        }

        // Remove any existing entry for the exact same key before budget check
        let replaced: bool = false;
        if (old_idx := _.findEntryIndex(cache_key)) {
            * = _.removeEntryAt(old_idx);
            replaced = true;
        }

        // Enforce per-tenant budget first, then global budget (strict LRU)
        let evicted_count: usize = 0;
        let evicted_bytes: usize = 0;
        _.evictForTenantBudget(bucket_tenant, entry_bytes, now_ms, &evicted_count, &evicted_bytes);
        _.evictForGlobalBudget(entry_bytes, now_ms, &evicted_count, &evicted_bytes);

        // Allocate owned record fields
        const ck_owned = dupStr(_.alloc, cache_key)?;
        errdefer { unsafe { _.alloc.free(ck_owned); } }
        const tid_owned = dupStr(_.alloc, bucket_tenant)?;
        errdefer { unsafe { _.alloc.free(tid_owned); } }
        const tn_owned = dupStr(_.alloc, tool_name)?;
        errdefer { unsafe { _.alloc.free(tn_owned); } }
        const pay_owned = dupStr(_.alloc, payload)?;
        errdefer { unsafe { _.alloc.free(pay_owned); } }
        const ct_owned = dupStr(_.alloc, content_type)?;
        errdefer { unsafe { _.alloc.free(ct_owned); } }
        const ec_owned = dupStr(_.alloc, error_code)?;
        errdefer { unsafe { _.alloc.free(ec_owned); } }
        const em_owned = dupStr(_.alloc, error_message)?;
        errdefer { unsafe { _.alloc.free(em_owned); } }
        const tags_owned = dupStrSlice(_.alloc, tags)?;
        errdefer {
            let k: usize = 0;
            while (k < tags_owned.len) {
                unsafe { _.alloc.free(tags_owned[k]); }
                k += 1;
            }
            unsafe { _.alloc.free(tags_owned); }
        }

        const version = _.next_version;
        _.next_version += 1;
        const access_seq = _.lru_clock;
        _.lru_clock += 1;
        const fresh_until_ms = now_ms + ttl_ms;
        const stale_until_ms = if (is_negative) fresh_until_ms else (fresh_until_ms + swr_window_ms);
        const payload_hash = fnv1a64(payload);

        _.entries.push(CacheEntryRecord {
            cache_key: ck_owned,
            scope: scope,
            tenant_id: tid_owned,
            tool_name: tn_owned,
            args_hash: args_hash,
            payload: pay_owned,
            content_type: ct_owned,
            is_negative: is_negative,
            error_code: ec_owned,
            error_message: em_owned,
            tags: tags_owned,
            version: version,
            hit_count: 0,
            last_access_seq: access_seq,
            created_at_ms: now_ms,
            fresh_until_ms: fresh_until_ms,
            stale_until_ms: stale_until_ms,
            entry_bytes: entry_bytes,
            origin_latency_ms: origin_latency_ms,
            payload_hash: payload_hash,
        }) catch return ToolCacheError.OutOfMemory;

        // Update exact byte & entry accounting
        const tb_idx = _.findTenantIndex(bucket_tenant) orelse t_idx;
        _.tenants.items[tb_idx].used_bytes += entry_bytes;
        _.tenants.items[tb_idx].entry_count += 1;
        if (is_negative) {
            _.tenants.items[tb_idx].negative_entry_count += 1;
        }
        _.used_bytes += entry_bytes;

        _.recordAudit(
            now_ms,
            if (is_negative) .NegativePut else .Put,
            bucket_tenant,
            tool_name,
            cache_key,
            if (replaced) "replaced" else "inserted",
        );

        const receipt_key = dupStr(out_alloc, cache_key)?;
        return PutReceipt {
            alloc: out_alloc,
            cache_key: receipt_key,
            entry_bytes: entry_bytes,
            version: version,
            replaced: replaced,
            evicted_count: evicted_count,
            evicted_bytes: evicted_bytes,
            fresh_until_ms: fresh_until_ms,
            stale_until_ms: stale_until_ms,
            freed: false,
        };
    }

    /// Inserts or updates a positive tool-call cache entry with hard byte-budget
    /// LRU eviction and TTL/SWR timestamps.
    pub fn put(*_, out_alloc: std.mem.Allocator, input: CachePutInput): PutReceipt! {
        if (input.tool_name.len == 0) return ToolCacheError.EmptyToolName;
        const bucket_tenant = _.resolveBucketTenant(input.scope, input.tenant_id)?;
        const args_hash = _.resolveArgsHash(input.canonical_args, input.args_hash_override);
        const cache_key = buildCanonicalCacheKey(_.alloc, input.scope, bucket_tenant, input.tool_name, args_hash)?;
        defer { unsafe { _.alloc.free(cache_key); } }

        const timing = _.effectiveTtlAndSwr(input.tool_name, input.ttl_ms_override, input.swr_window_ms_override);
        return _.insertOrReplaceEntry(
            out_alloc,
            input.scope,
            bucket_tenant,
            input.tool_name,
            args_hash,
            cache_key,
            input.payload,
            input.content_type,
            false,
            "",
            "",
            input.tags,
            timing.ttl_ms,
            timing.swr_ms,
            input.origin_latency_ms,
            input.now_ms,
        );
    }

    /// Inserts a short-TTL negative cache entry (e.g., 404 Not Found / Invalid Symbol)
    /// to shield upstream tools from repeated error storms.
    pub fn putNegative(*_, out_alloc: std.mem.Allocator, input: NegativePutInput): PutReceipt! {
        if (input.tool_name.len == 0) return ToolCacheError.EmptyToolName;
        const bucket_tenant = _.resolveBucketTenant(input.scope, input.tenant_id)?;
        const args_hash = _.resolveArgsHash(input.canonical_args, input.args_hash_override);
        const cache_key = buildCanonicalCacheKey(_.alloc, input.scope, bucket_tenant, input.tool_name, args_hash)?;
        defer { unsafe { _.alloc.free(cache_key); } }

        const neg_ttl = _.effectiveNegativeTtl(input.tool_name, input.negative_ttl_ms_override);
        return _.insertOrReplaceEntry(
            out_alloc,
            input.scope,
            bucket_tenant,
            input.tool_name,
            args_hash,
            cache_key,
            "",
            "application/vnd.cap.negative",
            true,
            input.error_code,
            input.error_message,
            input.tags,
            neg_ttl,
            0,
            input.origin_latency_ms,
            input.now_ms,
        );
    }

    /// Looks up a tool call by `(scope, tenant_id, tool_name, canonical_args)`.
    /// Updates LRU recency on hit, tracks hit/miss/saved latency metrics, and
    /// distinguishes `FreshHit`, `StaleHit` (SWR), `NegativeHit`, and `Miss`.
    pub fn lookup(*_, out_alloc: std.mem.Allocator, key_input: CacheKeyInput, now_ms: i64): LookupResult! {
        if (key_input.tool_name.len == 0) return ToolCacheError.EmptyToolName;
        const bucket_tenant = _.resolveBucketTenant(key_input.scope, key_input.tenant_id)?;
        const args_hash = _.resolveArgsHash(key_input.canonical_args, key_input.args_hash_override);
        const cache_key = buildCanonicalCacheKey(_.alloc, key_input.scope, bucket_tenant, key_input.tool_name, args_hash)?;
        defer { unsafe { _.alloc.free(cache_key); } }

        const caller_tenant_idx: usize? = if (key_input.tenant_id.len > 0)
            _.findTenantIndex(key_input.tenant_id)
        else
            null;

        if (idx := _.findEntryIndex(cache_key)) {
            let e = &_.entries.items[idx];
            // Check hard expiration (past stale_until_ms)
            if (now_ms >= e.stale_until_ms) {
                const e_tid = e.tenant_id;
                const e_tool = e.tool_name;
                _.recordAudit(now_ms, .ExpireSweep, e_tid, e_tool, cache_key, "lazy-expire-on-lookup");
                * = _.removeEntryAt(idx);
                _.evictions_expired += 1;
                _.misses += 1;
                if (cti := caller_tenant_idx) {
                    _.tenants.items[cti].misses += 1;
                }
                return _.buildMissResult(out_alloc, cache_key, key_input.scope, bucket_tenant, key_input.tool_name);
            }

            // Refresh LRU access clock & hit counter
            e.last_access_seq = _.lru_clock;
            _.lru_clock += 1;
            e.hit_count += 1;

            const saved_ms = e.origin_latency_ms;
            const saved_cost = _.effectiveCostMicros(e.tool_name);

            let outcome: LookupOutcome = .FreshHit;
            let needs_refresh: bool = false;
            let audit_kind: CacheAuditKind = .HitFresh;

            if (e.is_negative) {
                outcome = .NegativeHit;
                needs_refresh = false;
                audit_kind = .HitNegative;
                _.negative_hits += 1;
                if (cti := caller_tenant_idx) {
                    _.tenants.items[cti].negative_hits += 1;
                }
            } else if (now_ms < e.fresh_until_ms) {
                outcome = .FreshHit;
                needs_refresh = false;
                audit_kind = .HitFresh;
                _.fresh_hits += 1;
                if (cti := caller_tenant_idx) {
                    _.tenants.items[cti].fresh_hits += 1;
                }
            } else {
                outcome = .StaleHit;
                needs_refresh = true;
                audit_kind = .HitStale;
                _.stale_hits += 1;
                if (cti := caller_tenant_idx) {
                    _.tenants.items[cti].stale_hits += 1;
                }
            }

            _.saved_latency_ms += saved_ms;
            _.saved_cost_micros += saved_cost;
            if (cti := caller_tenant_idx) {
                _.tenants.items[cti].saved_latency_ms += saved_ms;
                _.tenants.items[cti].saved_cost_micros += saved_cost;
            }

            _.recordAudit(now_ms, audit_kind, bucket_tenant, e.tool_name, cache_key, outcome.toStr());

            const rem_fresh: i64 = if (e.fresh_until_ms > now_ms) (e.fresh_until_ms - now_ms) else 0;
            const rem_stale: i64 = if (e.stale_until_ms > now_ms) (e.stale_until_ms - now_ms) else 0;

            const ck_out = dupStr(out_alloc, e.cache_key)?;
            errdefer { unsafe { out_alloc.free(ck_out); } }
            const tid_out = dupStr(out_alloc, e.tenant_id)?;
            errdefer { unsafe { out_alloc.free(tid_out); } }
            const tn_out = dupStr(out_alloc, e.tool_name)?;
            errdefer { unsafe { out_alloc.free(tn_out); } }
            const pay_out = dupStr(out_alloc, e.payload)?;
            errdefer { unsafe { out_alloc.free(pay_out); } }
            const ct_out = dupStr(out_alloc, e.content_type)?;
            errdefer { unsafe { out_alloc.free(ct_out); } }
            const ec_out = dupStr(out_alloc, e.error_code)?;
            errdefer { unsafe { out_alloc.free(ec_out); } }
            const em_out = dupStr(out_alloc, e.error_message)?;

            return LookupResult {
                alloc: out_alloc,
                outcome: outcome,
                cache_key: ck_out,
                scope: e.scope,
                tenant_id: tid_out,
                tool_name: tn_out,
                payload: pay_out,
                content_type: ct_out,
                error_code: ec_out,
                error_message: em_out,
                is_negative: e.is_negative,
                needs_background_refresh: needs_refresh,
                version: e.version,
                hit_count: e.hit_count,
                created_at_ms: e.created_at_ms,
                fresh_until_ms: e.fresh_until_ms,
                stale_until_ms: e.stale_until_ms,
                remaining_fresh_ms: rem_fresh,
                remaining_stale_ms: rem_stale,
                entry_bytes: e.entry_bytes,
                origin_latency_ms: e.origin_latency_ms,
                payload_hash: e.payload_hash,
                freed: false,
            };
        }

        _.misses += 1;
        if (cti := caller_tenant_idx) {
            _.tenants.items[cti].misses += 1;
        }
        _.recordAudit(now_ms, .Miss, bucket_tenant, key_input.tool_name, cache_key, "miss");
        return _.buildMissResult(out_alloc, cache_key, key_input.scope, bucket_tenant, key_input.tool_name);
    }

    fn buildMissResult(
        out_alloc: std.mem.Allocator,
        cache_key: []const u8,
        scope: CacheScope,
        bucket_tenant: []const u8,
        tool_name: []const u8,
    ): LookupResult! {
        const ck_out = dupStr(out_alloc, cache_key)?;
        errdefer { unsafe { out_alloc.free(ck_out); } }
        const tid_out = dupStr(out_alloc, bucket_tenant)?;
        errdefer { unsafe { out_alloc.free(tid_out); } }
        const tn_out = dupStr(out_alloc, tool_name)?;
        errdefer { unsafe { out_alloc.free(tn_out); } }
        const pay_out = dupStr(out_alloc, "")?;
        errdefer { unsafe { out_alloc.free(pay_out); } }
        const ct_out = dupStr(out_alloc, "")?;
        errdefer { unsafe { out_alloc.free(ct_out); } }
        const ec_out = dupStr(out_alloc, "")?;
        errdefer { unsafe { out_alloc.free(ec_out); } }
        const em_out = dupStr(out_alloc, "")?;

        return LookupResult {
            alloc: out_alloc,
            outcome: .Miss,
            cache_key: ck_out,
            scope: scope,
            tenant_id: tid_out,
            tool_name: tn_out,
            payload: pay_out,
            content_type: ct_out,
            error_code: ec_out,
            error_message: em_out,
            is_negative: false,
            needs_background_refresh: false,
            version: 0,
            hit_count: 0,
            created_at_ms: 0,
            fresh_until_ms: 0,
            stale_until_ms: 0,
            remaining_fresh_ms: 0,
            remaining_stale_ms: 0,
            entry_bytes: 0,
            origin_latency_ms: 0,
            payload_hash: 0,
            freed: false,
        };
    }

    // ------------------------------------------------------------------------
    // 4.4 Invalidation, Sweeping & Inspection
    // ------------------------------------------------------------------------

    /// Deletes a specific cache entry by canonical cache key.
    pub fn deleteKey(*_, cache_key: []const u8, now_ms: i64): bool {
        if (idx := _.findEntryIndex(cache_key)) {
            const tid = _.entries.items[idx].tenant_id;
            const tn = _.entries.items[idx].tool_name;
            const t_idx = _.findTenantIndex(tid);
            _.recordAudit(now_ms, .InvalidateTool, tid, tn, cache_key, "manual-delete");
            * = _.removeEntryAt(idx);
            _.invalidations_manual += 1;
            if (ti := t_idx) {
                _.tenants.items[ti].invalidations += 1;
            }
            return true;
        }
        return false;
    }

    /// Bulk-invalidates all entries carrying `tag`. Pass empty `tenant_id` (`""`)
    /// to invalidate across all tenants and global scope, or a specific tenant ID
    /// to scope invalidation strictly to that tenant.
    pub fn invalidateTag(*_, tag: []const u8, tenant_id: []const u8, now_ms: i64): InvalidationReport! {
        if (tag.len == 0) return ToolCacheError.EmptyTag;
        let removed: usize = 0;
        let reclaimed: usize = 0;
        let i: usize = 0;
        while (i < _.entries.items.len) {
            const e = &_.entries.items[i];
            const tenant_match = (tenant_id.len == 0) || std.mem.eql(u8, e.tenant_id, tenant_id);
            if (tenant_match && e.hasTag(tag)) {
                const t_idx = _.findTenantIndex(e.tenant_id);
                const freed = _.removeEntryAt(i);
                removed += 1;
                reclaimed += freed;
                _.invalidations_tag += 1;
                if (ti := t_idx) {
                    _.tenants.items[ti].invalidations += 1;
                }
            } else {
                i += 1;
            }
        }
        if (removed > 0) {
            _.recordAudit(now_ms, .InvalidateTag, tenant_id, "*", "", tag);
        }
        return InvalidationReport {
            removed_entries: removed,
            reclaimed_bytes: reclaimed,
        };
    }

    /// Bulk-invalidates all entries belonging to `tool_name` (optionally scoped
    /// to `tenant_id`; pass `""` for all tenants).
    pub fn invalidateTool(*_, tool_name: []const u8, tenant_id: []const u8, now_ms: i64): InvalidationReport! {
        if (tool_name.len == 0) return ToolCacheError.EmptyToolName;
        let removed: usize = 0;
        let reclaimed: usize = 0;
        let i: usize = 0;
        while (i < _.entries.items.len) {
            const e = &_.entries.items[i];
            const tenant_match = (tenant_id.len == 0) || std.mem.eql(u8, e.tenant_id, tenant_id);
            if (tenant_match && std.mem.eql(u8, e.tool_name, tool_name)) {
                const t_idx = _.findTenantIndex(e.tenant_id);
                const freed = _.removeEntryAt(i);
                removed += 1;
                reclaimed += freed;
                _.invalidations_manual += 1;
                if (ti := t_idx) {
                    _.tenants.items[ti].invalidations += 1;
                }
            } else {
                i += 1;
            }
        }
        if (removed > 0) {
            _.recordAudit(now_ms, .InvalidateTool, tenant_id, tool_name, "", "invalidate-tool");
        }
        return InvalidationReport {
            removed_entries: removed,
            reclaimed_bytes: reclaimed,
        };
    }

    /// Purges all cached entries owned by a specific tenant.
    pub fn invalidateTenant(*_, tenant_id: []const u8, now_ms: i64): InvalidationReport! {
        if (tenant_id.len == 0) return ToolCacheError.EmptyTenantId;
        let removed: usize = 0;
        let reclaimed: usize = 0;
        let i: usize = 0;
        while (i < _.entries.items.len) {
            if (std.mem.eql(u8, _.entries.items[i].tenant_id, tenant_id)) {
                const t_idx = _.findTenantIndex(tenant_id);
                const freed = _.removeEntryAt(i);
                removed += 1;
                reclaimed += freed;
                _.invalidations_manual += 1;
                if (ti := t_idx) {
                    _.tenants.items[ti].invalidations += 1;
                }
            } else {
                i += 1;
            }
        }
        if (removed > 0) {
            _.recordAudit(now_ms, .InvalidateTenant, tenant_id, "*", "", "invalidate-tenant");
        }
        return InvalidationReport {
            removed_entries: removed,
            reclaimed_bytes: reclaimed,
        };
    }

    /// Actively sweeps all expired cache entries (`now_ms >= stale_until_ms`)
    /// and expired Singleflight leases.
    pub fn sweepExpired(*_, now_ms: i64): SweepReport {
        let expired: usize = 0;
        let reclaimed: usize = 0;
        let i: usize = 0;
        while (i < _.entries.items.len) {
            if (now_ms >= _.entries.items[i].stale_until_ms) {
                const freed = _.removeEntryAt(i);
                expired += 1;
                reclaimed += freed;
                _.evictions_expired += 1;
            } else {
                i += 1;
            }
        }
        const reclaimed_inflight = _.reclaimExpiredInFlight(now_ms);
        if (expired > 0 || reclaimed_inflight > 0) {
            _.recordAudit(now_ms, .ExpireSweep, "*", "*", "", "active-sweep");
        }
        return SweepReport {
            expired_entries: expired,
            reclaimed_bytes: reclaimed,
            reclaimed_inflight: reclaimed_inflight,
        };
    }

    /// Lists cache entry summaries (pass empty `tenant_id` for all entries).
    pub fn listEntries(out_alloc: std.mem.Allocator, tenant_id: []const u8): CacheEntryList! {
        let count: usize = 0;
        let i: usize = 0;
        while (i < _.entries.items.len) {
            if (tenant_id.len == 0 || std.mem.eql(u8, _.entries.items[i].tenant_id, tenant_id)) {
                count += 1;
            }
            i += 1;
        }
        let items = unsafe { out_alloc.alloc(CacheEntrySummary, count) } catch return ToolCacheError.OutOfMemory;
        let out_idx: usize = 0;
        errdefer {
            let j: usize = 0;
            while (j < out_idx) {
                items[j].deinit();
                j += 1;
            }
            unsafe { out_alloc.free(items); }
        }
        i = 0;
        while (i < _.entries.items.len) {
            const e = &_.entries.items[i];
            if (tenant_id.len == 0 || std.mem.eql(u8, e.tenant_id, tenant_id)) {
                const ck = dupStr(out_alloc, e.cache_key)?;
                errdefer { unsafe { out_alloc.free(ck); } }
                const tid = dupStr(out_alloc, e.tenant_id)?;
                errdefer { unsafe { out_alloc.free(tid); } }
                const tn = dupStr(out_alloc, e.tool_name)?;
                items[out_idx] = CacheEntrySummary {
                    alloc: out_alloc,
                    cache_key: ck,
                    scope: e.scope,
                    tenant_id: tid,
                    tool_name: tn,
                    is_negative: e.is_negative,
                    entry_bytes: e.entry_bytes,
                    version: e.version,
                    hit_count: e.hit_count,
                    last_access_seq: e.last_access_seq,
                    created_at_ms: e.created_at_ms,
                    fresh_until_ms: e.fresh_until_ms,
                    stale_until_ms: e.stale_until_ms,
                    tag_count: e.tags.len,
                    freed: false,
                };
                out_idx += 1;
            }
            i += 1;
        }
        return CacheEntryList {
            alloc: out_alloc,
            items: items,
            freed: false,
        };
    }

    // ------------------------------------------------------------------------
    // 4.5 Singleflight In-Flight Request Coalescing
    // ------------------------------------------------------------------------

    /// Reclaims any expired Singleflight leases whose `lease_expires_at_ms <= now_ms`.
    pub fn reclaimExpiredInFlight(*_, now_ms: i64): usize {
        let reclaimed: usize = 0;
        let i: usize = 0;
        while (i < _.inflights.items.len) {
            if (now_ms >= _.inflights.items[i].lease_expires_at_ms) {
                _.inflights.items[i].deinit(_.alloc);
                * = _.inflights.swapRemove(i);
                reclaimed += 1;
                _.inflight_failures += 1;
            } else {
                i += 1;
            }
        }
        return reclaimed;
    }

    /// Acquires a Singleflight ticket for an uncached tool call.
    ///   - First caller receives `InFlightRole.Leader` and executes the real tool.
    ///   - Subsequent concurrent callers receive `InFlightRole.CoalescedWaiter`
    ///     and await `completeInFlight` without issuing redundant upstream calls.
    pub fn beginInFlight(*_, out_alloc: std.mem.Allocator, input: InFlightBeginInput): InFlightTicket! {
        if (input.tool_name.len == 0) return ToolCacheError.EmptyToolName;
        if (input.caller_id.len == 0) return ToolCacheError.EmptyCallerId;
        const bucket_tenant = _.resolveBucketTenant(input.scope, input.tenant_id)?;
        const args_hash = _.resolveArgsHash(input.canonical_args, input.args_hash_override);
        const cache_key = buildCanonicalCacheKey(_.alloc, input.scope, bucket_tenant, input.tool_name, args_hash)?;
        defer { unsafe { _.alloc.free(cache_key); } }

        // Reclaim any expired lease on this exact key before checking
        if (existing_idx := _.findInFlightIndex(cache_key)) {
            if (input.now_ms >= _.inflights.items[existing_idx].lease_expires_at_ms) {
                _.inflights.items[existing_idx].deinit(_.alloc);
                * = _.inflights.swapRemove(existing_idx);
                _.inflight_failures += 1;
            }
        }

        // If still active, coalesce caller as a waiter
        if (idx := _.findInFlightIndex(cache_key)) {
            let rec = &_.inflights.items[idx];
            if (rec.waiters.items.len >= _.config.max_inflight_waiters) {
                return ToolCacheError.InFlightWaiterCapacityExceeded;
            }
            const waiter_id = dupStr(_.alloc, input.caller_id)?;
            errdefer { unsafe { _.alloc.free(waiter_id); } }
            rec.waiters.push(waiter_id) catch return ToolCacheError.OutOfMemory;
            _.inflight_coalesced_waiters += 1;
            _.recordAudit(input.now_ms, .InFlightCoalesce, bucket_tenant, input.tool_name, cache_key, input.caller_id);

            const ck_out = dupStr(out_alloc, rec.cache_key)?;
            errdefer { unsafe { out_alloc.free(ck_out); } }
            const leader_out = dupStr(out_alloc, rec.leader_caller_id)?;
            return InFlightTicket {
                alloc: out_alloc,
                role: .CoalescedWaiter,
                flight_id: rec.flight_id,
                cache_key: ck_out,
                leader_caller_id: leader_out,
                waiter_position: rec.waiters.items.len,
                total_waiters: rec.waiters.items.len,
                started_at_ms: rec.started_at_ms,
                lease_expires_at_ms: rec.lease_expires_at_ms,
                freed: false,
            };
        }

        // Otherwise start a new in-flight leader record
        if (_.inflights.items.len >= _.config.max_inflight_keys) {
            return ToolCacheError.InFlightCapacityExceeded;
        }
        const lease_ms = if (input.lease_ttl_ms > 0) input.lease_ttl_ms else _.config.default_inflight_lease_ms;
        const flight_id = _.next_flight_id;
        _.next_flight_id += 1;

        const ck_owned = dupStr(_.alloc, cache_key)?;
        errdefer { unsafe { _.alloc.free(ck_owned); } }
        const tid_owned = dupStr(_.alloc, bucket_tenant)?;
        errdefer { unsafe { _.alloc.free(tid_owned); } }
        const tn_owned = dupStr(_.alloc, input.tool_name)?;
        errdefer { unsafe { _.alloc.free(tn_owned); } }
        const leader_owned = dupStr(_.alloc, input.caller_id)?;
        errdefer { unsafe { _.alloc.free(leader_owned); } }

        _.inflights.push(InFlightRecord {
            flight_id: flight_id,
            cache_key: ck_owned,
            scope: input.scope,
            tenant_id: tid_owned,
            tool_name: tn_owned,
            args_hash: args_hash,
            leader_caller_id: leader_owned,
            waiters: ManagedVec<[]u8>.init(_.alloc),
            started_at_ms: input.now_ms,
            lease_expires_at_ms: input.now_ms + lease_ms,
        }) catch return ToolCacheError.OutOfMemory;

        _.inflight_leaders += 1;
        _.recordAudit(input.now_ms, .InFlightStart, bucket_tenant, input.tool_name, cache_key, input.caller_id);

        const ck_out = dupStr(out_alloc, cache_key)?;
        errdefer { unsafe { out_alloc.free(ck_out); } }
        const leader_out = dupStr(out_alloc, input.caller_id)?;
        return InFlightTicket {
            alloc: out_alloc,
            role: .Leader,
            flight_id: flight_id,
            cache_key: ck_out,
            leader_caller_id: leader_out,
            waiter_position: 0,
            total_waiters: 0,
            started_at_ms: input.now_ms,
            lease_expires_at_ms: input.now_ms + lease_ms,
            freed: false,
        };
    }

    /// Completes an active Singleflight execution as its Leader, populating the
    /// cache (positive or negative), clearing the in-flight lock, crediting saved
    /// latency/cost for every coalesced waiter, and returning the waiter list.
    pub fn completeInFlight(*_, out_alloc: std.mem.Allocator, input: InFlightCompleteInput): InFlightCompleteReceipt! {
        if (input.cache_key.len == 0) return ToolCacheError.EmptyCacheKey;
        if (input.leader_caller_id.len == 0) return ToolCacheError.EmptyCallerId;

        const idx = _.findInFlightIndex(input.cache_key) orelse return ToolCacheError.InFlightNotFound;
        if (!std.mem.eql(u8, _.inflights.items[idx].leader_caller_id, input.leader_caller_id)) {
            return ToolCacheError.InFlightLeaderMismatch;
        }

        // Snapshot flight metadata before cache insertion
        const flight_id = _.inflights.items[idx].flight_id;
        const scope = _.inflights.items[idx].scope;
        const args_hash = _.inflights.items[idx].args_hash;
        const waiter_count = _.inflights.items[idx].waiters.items.len;

        const tid_copy = dupStr(_.alloc, _.inflights.items[idx].tenant_id)?;
        defer { unsafe { _.alloc.free(tid_copy); } }
        const tn_copy = dupStr(_.alloc, _.inflights.items[idx].tool_name)?;
        defer { unsafe { _.alloc.free(tn_copy); } }
        const waiter_ids = dupOwnedStrSlice(out_alloc, _.inflights.items[idx].waiters.items)?;
        errdefer {
            let j: usize = 0;
            while (j < waiter_ids.len) {
                unsafe { out_alloc.free(waiter_ids[j]); }
                j += 1;
            }
            unsafe { out_alloc.free(waiter_ids); }
        }

        // Populate cache entry (positive or negative)
        let receipt: PutReceipt = undefined;
        if (input.is_negative) {
            const neg_ttl = _.effectiveNegativeTtl(tn_copy, input.ttl_ms_override);
            receipt = _.insertOrReplaceEntry(
                _.alloc,
                scope,
                tid_copy,
                tn_copy,
                args_hash,
                input.cache_key,
                "",
                "application/vnd.cap.negative",
                true,
                input.error_code,
                input.error_message,
                input.tags,
                neg_ttl,
                0,
                input.origin_latency_ms,
                input.now_ms,
            )?;
        } else {
            const timing = _.effectiveTtlAndSwr(tn_copy, input.ttl_ms_override, input.swr_window_ms_override);
            receipt = _.insertOrReplaceEntry(
                _.alloc,
                scope,
                tid_copy,
                tn_copy,
                args_hash,
                input.cache_key,
                input.payload,
                input.content_type,
                false,
                "",
                "",
                input.tags,
                timing.ttl_ms,
                timing.swr_ms,
                input.origin_latency_ms,
                input.now_ms,
            )?;
        }
        defer receipt.deinit();

        // Credit saved latency & cost for all coalesced waiters that skipped upstream execution
        if (waiter_count > 0) {
            const w_u64: u64 = waiter_count as u64;
            const cost_per = _.effectiveCostMicros(tn_copy);
            _.saved_latency_ms += input.origin_latency_ms * w_u64;
            _.saved_cost_micros += cost_per * w_u64;
            if (t_idx := _.findTenantIndex(tid_copy)) {
                _.tenants.items[t_idx].saved_latency_ms += input.origin_latency_ms * w_u64;
                _.tenants.items[t_idx].saved_cost_micros += cost_per * w_u64;
            }
        }

        // Clear the in-flight record
        if (cur_idx := _.findInFlightIndex(input.cache_key)) {
            _.inflights.items[cur_idx].deinit(_.alloc);
            * = _.inflights.swapRemove(cur_idx);
        }

        _.recordAudit(input.now_ms, .InFlightComplete, tid_copy, tn_copy, input.cache_key, input.leader_caller_id);

        const ck_out = dupStr(out_alloc, input.cache_key)?;
        return InFlightCompleteReceipt {
            alloc: out_alloc,
            flight_id: flight_id,
            cache_key: ck_out,
            coalesced_waiters: waiter_count,
            waiter_ids: waiter_ids,
            put_entry_bytes: receipt.entry_bytes,
            evicted_count: receipt.evicted_count,
            evicted_bytes: receipt.evicted_bytes,
            freed: false,
        };
    }

    /// Aborts an active Singleflight execution on upstream failure, immediately
    /// releasing the lock so subsequent callers can retry cleanly.
    pub fn failInFlight(
        *_,
        out_alloc: std.mem.Allocator,
        cache_key: []const u8,
        leader_caller_id: []const u8,
        reason: []const u8,
        now_ms: i64,
    ): InFlightFailReceipt! {
        if (cache_key.len == 0) return ToolCacheError.EmptyCacheKey;
        if (leader_caller_id.len == 0) return ToolCacheError.EmptyCallerId;

        const idx = _.findInFlightIndex(cache_key) orelse return ToolCacheError.InFlightNotFound;
        if (!std.mem.eql(u8, _.inflights.items[idx].leader_caller_id, leader_caller_id)) {
            return ToolCacheError.InFlightLeaderMismatch;
        }

        const flight_id = _.inflights.items[idx].flight_id;
        const waiter_count = _.inflights.items[idx].waiters.items.len;
        const tid_copy = dupStr(_.alloc, _.inflights.items[idx].tenant_id)?;
        defer { unsafe { _.alloc.free(tid_copy); } }
        const tn_copy = dupStr(_.alloc, _.inflights.items[idx].tool_name)?;
        defer { unsafe { _.alloc.free(tn_copy); } }

        const waiter_ids = dupOwnedStrSlice(out_alloc, _.inflights.items[idx].waiters.items)?;
        errdefer {
            let j: usize = 0;
            while (j < waiter_ids.len) {
                unsafe { out_alloc.free(waiter_ids[j]); }
                j += 1;
            }
            unsafe { out_alloc.free(waiter_ids); }
        }
        const ck_out = dupStr(out_alloc, cache_key)?;
        errdefer { unsafe { out_alloc.free(ck_out); } }
        const reason_out = dupStr(out_alloc, reason)?;

        _.inflights.items[idx].deinit(_.alloc);
        * = _.inflights.swapRemove(idx);
        _.inflight_failures += 1;

        _.recordAudit(now_ms, .InFlightFail, tid_copy, tn_copy, cache_key, reason);

        return InFlightFailReceipt {
            alloc: out_alloc,
            flight_id: flight_id,
            cache_key: ck_out,
            released_waiters: waiter_count,
            waiter_ids: waiter_ids,
            reason: reason_out,
            freed: false,
        };
    }

    pub fn listInFlight(out_alloc: std.mem.Allocator): InFlightList! {
        let items = unsafe { out_alloc.alloc(InFlightView, _.inflights.items.len) } catch return ToolCacheError.OutOfMemory;
        let out_idx: usize = 0;
        errdefer {
            let j: usize = 0;
            while (j < out_idx) {
                items[j].deinit();
                j += 1;
            }
            unsafe { out_alloc.free(items); }
        }
        let i: usize = 0;
        while (i < _.inflights.items.len) {
            const f = &_.inflights.items[i];
            const ck = dupStr(out_alloc, f.cache_key)?;
            errdefer { unsafe { out_alloc.free(ck); } }
            const tid = dupStr(out_alloc, f.tenant_id)?;
            errdefer { unsafe { out_alloc.free(tid); } }
            const tn = dupStr(out_alloc, f.tool_name)?;
            errdefer { unsafe { out_alloc.free(tn); } }
            const ld = dupStr(out_alloc, f.leader_caller_id)?;
            items[out_idx] = InFlightView {
                alloc: out_alloc,
                flight_id: f.flight_id,
                cache_key: ck,
                scope: f.scope,
                tenant_id: tid,
                tool_name: tn,
                leader_caller_id: ld,
                waiter_count: f.waiters.items.len,
                started_at_ms: f.started_at_ms,
                lease_expires_at_ms: f.lease_expires_at_ms,
                freed: false,
            };
            out_idx += 1;
            i += 1;
        }
        return InFlightList {
            alloc: out_alloc,
            items: items,
            freed: false,
        };
    }

    // ------------------------------------------------------------------------
    // 4.6 Stats, Audit Log & Markdown Diagnostic Report
    // ------------------------------------------------------------------------

    pub fn stats(): CacheStats {
        let global_entries: usize = 0;
        let neg_entries: usize = 0;
        let i: usize = 0;
        while (i < _.entries.items.len) {
            if (_.entries.items[i].scope == .GlobalReadOnly) global_entries += 1;
            if (_.entries.items[i].is_negative) neg_entries += 1;
            i += 1;
        }
        const total_hits = _.fresh_hits + _.stale_hits + _.negative_hits;
        const total_lookups = total_hits + _.misses;
        const hit_rate_bps: u32 = if (total_lookups == 0)
            0
        else
            @intCast((total_hits * 10_000) / total_lookups);

        return CacheStats {
            tenant_count: _.tenants.items.len,
            policy_count: _.policies.items.len,
            entry_count: _.entries.items.len,
            global_entry_count: global_entries,
            negative_entry_count: neg_entries,
            used_bytes: _.used_bytes,
            max_global_bytes: _.config.max_global_bytes,
            fresh_hits: _.fresh_hits,
            stale_hits: _.stale_hits,
            negative_hits: _.negative_hits,
            misses: _.misses,
            total_lookups: total_lookups,
            hit_rate_bps: hit_rate_bps,
            evictions_lru: _.evictions_lru,
            evictions_expired: _.evictions_expired,
            invalidations_tag: _.invalidations_tag,
            invalidations_manual: _.invalidations_manual,
            inflight_active: _.inflights.items.len,
            inflight_leaders: _.inflight_leaders,
            inflight_coalesced_waiters: _.inflight_coalesced_waiters,
            inflight_failures: _.inflight_failures,
            saved_latency_ms: _.saved_latency_ms,
            saved_cost_micros: _.saved_cost_micros,
        };
    }

    pub fn tenantStats(out_alloc: std.mem.Allocator, tenant_id: []const u8): TenantCacheStats! {
        const t_idx = _.findTenantIndex(tenant_id) orelse return ToolCacheError.TenantNotFound;
        const tb = &_.tenants.items[t_idx];
        return TenantCacheStats {
            alloc: out_alloc,
            tenant_id: dupStr(out_alloc, tb.tenant_id)?,
            entry_count: tb.entry_count,
            negative_entry_count: tb.negative_entry_count,
            used_bytes: tb.used_bytes,
            max_bytes: tb.max_bytes,
            max_entries: tb.max_entries,
            fresh_hits: tb.fresh_hits,
            stale_hits: tb.stale_hits,
            negative_hits: tb.negative_hits,
            misses: tb.misses,
            evictions_lru: tb.evictions_lru,
            invalidations: tb.invalidations,
            saved_latency_ms: tb.saved_latency_ms,
            saved_cost_micros: tb.saved_cost_micros,
            freed: false,
        };
    }

    pub fn listAuditEvents(out_alloc: std.mem.Allocator, limit: usize): CacheAuditList! {
        const total = _.audits.items.len;
        const take = if (limit == 0 || limit > total) total else limit;
        const start = total - take;

        let items = unsafe { out_alloc.alloc(CacheAuditEvent, take) } catch return ToolCacheError.OutOfMemory;
        let out_idx: usize = 0;
        errdefer {
            let j: usize = 0;
            while (j < out_idx) {
                items[j].deinit();
                j += 1;
            }
            unsafe { out_alloc.free(items); }
        }

        let i: usize = start;
        while (i < total) {
            const ev = &_.audits.items[i];
            const tid = dupStr(out_alloc, ev.tenant_id)?;
            errdefer { unsafe { out_alloc.free(tid); } }
            const tn = dupStr(out_alloc, ev.tool_name)?;
            errdefer { unsafe { out_alloc.free(tn); } }
            const ck = dupStr(out_alloc, ev.cache_key)?;
            errdefer { unsafe { out_alloc.free(ck); } }
            const dt = dupStr(out_alloc, ev.detail)?;
            items[out_idx] = CacheAuditEvent {
                alloc: out_alloc,
                seq: ev.seq,
                timestamp_ms: ev.timestamp_ms,
                kind: ev.kind,
                tenant_id: tid,
                tool_name: tn,
                cache_key: ck,
                detail: dt,
                freed: false,
            };
            out_idx += 1;
            i += 1;
        }
        return CacheAuditList {
            alloc: out_alloc,
            items: items,
            freed: false,
        };
    }

    /// Renders a human- and AI-readable Markdown operational report covering
    /// byte-budget utilization, hit rates, Singleflight savings, and tenant breakdown.
    pub fn renderMarkdownReport(out_alloc: std.mem.Allocator, now_ms: i64): []u8! {
        let buf = OwnedBytes.init(out_alloc);
        errdefer buf.deinit();
        const st = _.stats();

        buf.print(out_alloc, "# @agent/toolCache Report\n\n", .{}) catch return ToolCacheError.OutOfMemory;
        buf.print(out_alloc, "- **Snapshot Timestamp**: {d}\n", .{ now_ms }) catch return ToolCacheError.OutOfMemory;
        buf.print(out_alloc, "- **Byte Budget**: {d} / {d} bytes ({d} entries, {d} global, {d} negative)\n", .{
            st.used_bytes,
            st.max_global_bytes,
            st.entry_count,
            st.global_entry_count,
            st.negative_entry_count,
        }) catch return ToolCacheError.OutOfMemory;
        buf.print(out_alloc, "- **Lookups**: {d} total ({d} fresh, {d} stale, {d} negative, {d} miss, hit_rate={d}.{d:0>2}%)\n", .{
            st.total_lookups,
            st.fresh_hits,
            st.stale_hits,
            st.negative_hits,
            st.misses,
            st.hit_rate_bps / 100,
            st.hit_rate_bps % 100,
        }) catch return ToolCacheError.OutOfMemory;
        buf.print(out_alloc, "- **Singleflight**: {d} active, {d} leaders, {d} coalesced waiters, {d} failures\n", .{
            st.inflight_active,
            st.inflight_leaders,
            st.inflight_coalesced_waiters,
            st.inflight_failures,
        }) catch return ToolCacheError.OutOfMemory;
        buf.print(out_alloc, "- **Savings**: {d} ms latency saved, {d} micros cost saved\n\n", .{
            st.saved_latency_ms,
            st.saved_cost_micros,
        }) catch return ToolCacheError.OutOfMemory;

        buf.print(out_alloc, "## Tenants ({d})\n\n", .{ _.tenants.items.len }) catch return ToolCacheError.OutOfMemory;
        buf.print(out_alloc, "| Tenant | Entries | Used / Max Bytes | Hits (F/S/N) | Misses | LRU Evictions | Saved ms |\n", .{}) catch return ToolCacheError.OutOfMemory;
        buf.print(out_alloc, "| --- | ---: | ---: | ---: | ---: | ---: | ---: |\n", .{}) catch return ToolCacheError.OutOfMemory;

        let i: usize = 0;
        while (i < _.tenants.items.len) {
            const tb = &_.tenants.items[i];
            buf.print(out_alloc, "| `{s}` | {d}/{d} | {d}/{d} | {d}/{d}/{d} | {d} | {d} | {d} |\n", .{
                tb.tenant_id,
                tb.entry_count,
                tb.max_entries,
                tb.used_bytes,
                tb.max_bytes,
                tb.fresh_hits,
                tb.stale_hits,
                tb.negative_hits,
                tb.misses,
                tb.evictions_lru,
                tb.saved_latency_ms,
            }) catch return ToolCacheError.OutOfMemory;
            i += 1;
        }
        return buf.toOwnedSlice() catch return ToolCacheError.OutOfMemory;
    }

    // ------------------------------------------------------------------------
    // 4.7 RFC 8878 Zstd ("TLC1") Warm-Start Archive & Cold Restore
    // ------------------------------------------------------------------------

    fn encodeRawPayload(out_alloc: std.mem.Allocator, filter_tenant: []const u8): []u8! {
        let w = BinWriter.init(out_alloc);
        errdefer w.deinit();

        // Global counters & clocks
        w.writeU64LE(_.lru_clock)?;
        w.writeU64LE(_.next_version)?;
        w.writeU64LE(_.fresh_hits)?;
        w.writeU64LE(_.stale_hits)?;
        w.writeU64LE(_.negative_hits)?;
        w.writeU64LE(_.misses)?;
        w.writeU64LE(_.evictions_lru)?;
        w.writeU64LE(_.evictions_expired)?;
        w.writeU64LE(_.invalidations_tag)?;
        w.writeU64LE(_.invalidations_manual)?;
        w.writeU64LE(_.inflight_leaders)?;
        w.writeU64LE(_.inflight_coalesced_waiters)?;
        w.writeU64LE(_.inflight_failures)?;
        w.writeU64LE(_.saved_latency_ms)?;
        w.writeU64LE(_.saved_cost_micros)?;

        // Tool policies
        w.writeU32LE(@intCast(_.policies.items.len))?;
        let i: usize = 0;
        while (i < _.policies.items.len) {
            const p = &_.policies.items[i];
            w.writeStr(p.tool_name)?;
            w.writeU8(p.default_scope.toU8())?;
            w.writeI64LE(p.ttl_ms)?;
            w.writeI64LE(p.swr_window_ms)?;
            w.writeI64LE(p.negative_ttl_ms)?;
            w.writeBool(p.allow_negative_cache)?;
            w.writeBool(p.allow_singleflight)?;
            w.writeU64LE(@intCast(p.max_entry_bytes))?;
            w.writeU64LE(p.estimated_cost_micros)?;
            i += 1;
        }

        // Tenant buckets (filtered if filter_tenant is non-empty)
        let tenant_count: u32 = 0;
        i = 0;
        while (i < _.tenants.items.len) {
            if (filter_tenant.len == 0 || std.mem.eql(u8, _.tenants.items[i].tenant_id, filter_tenant)) {
                tenant_count += 1;
            }
            i += 1;
        }
        w.writeU32LE(tenant_count)?;
        i = 0;
        while (i < _.tenants.items.len) {
            const tb = &_.tenants.items[i];
            if (filter_tenant.len == 0 || std.mem.eql(u8, tb.tenant_id, filter_tenant)) {
                w.writeStr(tb.tenant_id)?;
                w.writeU64LE(@intCast(tb.max_bytes))?;
                w.writeU64LE(@intCast(tb.max_entries))?;
                w.writeU64LE(tb.fresh_hits)?;
                w.writeU64LE(tb.stale_hits)?;
                w.writeU64LE(tb.negative_hits)?;
                w.writeU64LE(tb.misses)?;
                w.writeU64LE(tb.evictions_lru)?;
                w.writeU64LE(tb.invalidations)?;
                w.writeU64LE(tb.saved_latency_ms)?;
                w.writeU64LE(tb.saved_cost_micros)?;
            }
            i += 1;
        }

        // Cache entries (filtered if filter_tenant is non-empty)
        let entry_count: u32 = 0;
        i = 0;
        while (i < _.entries.items.len) {
            if (filter_tenant.len == 0 || std.mem.eql(u8, _.entries.items[i].tenant_id, filter_tenant)) {
                entry_count += 1;
            }
            i += 1;
        }
        w.writeU32LE(entry_count)?;
        i = 0;
        while (i < _.entries.items.len) {
            const e = &_.entries.items[i];
            if (filter_tenant.len == 0 || std.mem.eql(u8, e.tenant_id, filter_tenant)) {
                w.writeStr(e.cache_key)?;
                w.writeU8(e.scope.toU8())?;
                w.writeStr(e.tenant_id)?;
                w.writeStr(e.tool_name)?;
                w.writeU64LE(e.args_hash)?;
                w.writeStr(e.payload)?;
                w.writeStr(e.content_type)?;
                w.writeBool(e.is_negative)?;
                w.writeStr(e.error_code)?;
                w.writeStr(e.error_message)?;
                w.writeU32LE(@intCast(e.tags.len))?;
                let ti: usize = 0;
                while (ti < e.tags.len) {
                    w.writeStr(e.tags[ti])?;
                    ti += 1;
                }
                w.writeU64LE(e.version)?;
                w.writeU64LE(e.hit_count)?;
                w.writeU64LE(e.last_access_seq)?;
                w.writeI64LE(e.created_at_ms)?;
                w.writeI64LE(e.fresh_until_ms)?;
                w.writeI64LE(e.stale_until_ms)?;
                w.writeU64LE(e.origin_latency_ms)?;
                w.writeU64LE(e.payload_hash)?;
            }
            i += 1;
        }

        return w.toOwnedSlice();
    }

    fn buildArchiveFrame(
        out_alloc: std.mem.Allocator,
        raw: []const u8,
        tenant_count: u16,
        policy_count: u16,
        entry_count: u16,
        zstd_level: i32,
    ): []u8! {
        if (raw.len > _.config.max_archive_bytes || raw.len > std.math.maxInt(u32)) {
            return ToolCacheError.InvalidArchive;
        }
        const comp = zstdCompressWithLevel(out_alloc, raw, zstd_level, true) catch {
            return ToolCacheError.CompressionFailed;
        };
        defer { unsafe { out_alloc.free(comp); } }

        if (comp.len > std.math.maxInt(u32)) {
            return ToolCacheError.CompressionFailed;
        }

        const raw_hash = fnv1a64(raw);
        const comp_hash = fnv1a64(comp);

        let frame = unsafe { out_alloc.alloc(u8, TLC_HEADER_SIZE + comp.len) } catch return ToolCacheError.OutOfMemory;
        @memcpy(frame[0..4], TLC_MAGIC);
        frame[4] = TLC_VERSION;
        frame[5] = TLC_FLAG_ZSTD;
        std.mem.writeInt(u16, frame[6..8], tenant_count, .little);
        std.mem.writeInt(u16, frame[8..10], policy_count, .little);
        std.mem.writeInt(u16, frame[10..12], entry_count, .little);
        std.mem.writeInt(u32, frame[12..16], @intCast(raw.len), .little);
        std.mem.writeInt(u32, frame[16..20], @intCast(comp.len), .little);
        std.mem.writeInt(u64, frame[20..28], raw_hash, .little);
        std.mem.writeInt(u64, frame[28..36], comp_hash, .little);
        @memcpy(frame[TLC_HEADER_SIZE..], comp);
        return frame;
    }

    /// Exports the full multi-tenant cache state (policies, quotas, entries,
    /// and counters) into a self-verifying RFC 8878 Zstd `"TLC1"` archive.
    pub fn exportArchive(out_alloc: std.mem.Allocator): []u8! {
        return _.exportArchiveWithLevel(out_alloc, _.config.zstd_level);
    }

    pub fn exportArchiveWithLevel(out_alloc: std.mem.Allocator, zstd_level: i32): []u8! {
        const raw = _.encodeRawPayload(out_alloc, "")?;
        defer { unsafe { out_alloc.free(raw); } }
        const t_u16: u16 = if (_.tenants.items.len > std.math.maxInt(u16)) std.math.maxInt(u16) else @intCast(_.tenants.items.len);
        const p_u16: u16 = if (_.policies.items.len > std.math.maxInt(u16)) std.math.maxInt(u16) else @intCast(_.policies.items.len);
        const e_u16: u16 = if (_.entries.items.len > std.math.maxInt(u16)) std.math.maxInt(u16) else @intCast(_.entries.items.len);
        return _.buildArchiveFrame(out_alloc, raw, t_u16, p_u16, e_u16, zstd_level);
    }

    /// Exports a single tenant's cache state (plus tool policies) into a
    /// self-verifying RFC 8878 Zstd `"TLC1"` archive.
    pub fn exportTenantArchive(out_alloc: std.mem.Allocator, tenant_id: []const u8): []u8! {
        return _.exportTenantArchiveWithLevel(out_alloc, tenant_id, _.config.zstd_level);
    }

    pub fn exportTenantArchiveWithLevel(
        out_alloc: std.mem.Allocator,
        tenant_id: []const u8,
        zstd_level: i32,
    ): []u8! {
        const t_idx = _.findTenantIndex(tenant_id) orelse return ToolCacheError.TenantNotFound;
        const raw = _.encodeRawPayload(out_alloc, tenant_id)?;
        defer { unsafe { out_alloc.free(raw); } }
        const p_u16: u16 = if (_.policies.items.len > std.math.maxInt(u16)) std.math.maxInt(u16) else @intCast(_.policies.items.len);
        const e_count = _.tenants.items[t_idx].entry_count;
        const e_u16: u16 = if (e_count > std.math.maxInt(u16)) std.math.maxInt(u16) else @intCast(e_count);
        return _.buildArchiveFrame(out_alloc, raw, 1, p_u16, e_u16, zstd_level);
    }

    /// Atomically verifies, decompresses, and restores a `"TLC1"` Zstd archive
    /// into this engine. Any entry already expired at `now_ms` (when `now_ms > 0`)
    /// is skipped cleanly so cold-restored instances start with zero stale garbage.
    pub fn restoreFromArchive(*_, archive: []const u8, now_ms: i64): RestoreReport! {
        const hdr = inspectArchiveHeader(archive)?;
        if ((hdr.raw_size as usize) > _.config.max_archive_bytes) {
            return ToolCacheError.InvalidArchive;
        }

        const comp_payload = archive[TLC_HEADER_SIZE..];
        const raw = zstdDecompress(_.alloc, comp_payload, _.config.max_archive_bytes) catch {
            return ToolCacheError.DecompressionFailed;
        };
        defer { unsafe { _.alloc.free(raw); } }

        if (raw.len != (hdr.raw_size as usize)) {
            return ToolCacheError.InvalidArchive;
        }
        if (fnv1a64(raw) != hdr.raw_fnv1a64) {
            return ToolCacheError.ChecksumMismatch;
        }

        let r = BinReader { data: raw, pos: 0 };

        // Decode global counters
        const dec_lru_clock = r.readU64LE()?;
        const dec_next_version = r.readU64LE()?;
        const dec_fresh_hits = r.readU64LE()?;
        const dec_stale_hits = r.readU64LE()?;
        const dec_negative_hits = r.readU64LE()?;
        const dec_misses = r.readU64LE()?;
        const dec_evictions_lru = r.readU64LE()?;
        const dec_evictions_expired = r.readU64LE()?;
        const dec_invalidations_tag = r.readU64LE()?;
        const dec_invalidations_manual = r.readU64LE()?;
        const dec_inflight_leaders = r.readU64LE()?;
        const dec_inflight_coalesced = r.readU64LE()?;
        const dec_inflight_failures = r.readU64LE()?;
        const dec_saved_latency = r.readU64LE()?;
        const dec_saved_cost = r.readU64LE()?;

        // Stage decoded policies into temporary list for atomic validation
        const policy_count = (r.readU32LE()?) as usize;
        let dec_policies = ManagedVec<ToolPolicyRecord>.init(_.alloc);
        errdefer {
            let k: usize = 0;
            while (k < dec_policies.items.len) {
                dec_policies.items[k].deinit(_.alloc);
                k += 1;
            }
            dec_policies.deinit();
        }
        let i: usize = 0;
        while (i < policy_count) {
            const name = r.readStrOwned(_.alloc)?;
            errdefer { unsafe { _.alloc.free(name); } }
            if (name.len == 0) return ToolCacheError.InvalidArchive;
            const scope = CacheScope.fromU8(r.readU8()?)?;
            const ttl_ms = r.readI64LE()?;
            const swr_ms = r.readI64LE()?;
            const neg_ttl = r.readI64LE()?;
            const allow_neg = r.readBool()?;
            const allow_sf = r.readBool()?;
            const max_eb = (r.readU64LE()?) as usize;
            const cost_m = r.readU64LE()?;
            dec_policies.push(ToolPolicyRecord {
                tool_name: name,
                default_scope: scope,
                ttl_ms: ttl_ms,
                swr_window_ms: swr_ms,
                negative_ttl_ms: neg_ttl,
                allow_negative_cache: allow_neg,
                allow_singleflight: allow_sf,
                max_entry_bytes: max_eb,
                estimated_cost_micros: cost_m,
            }) catch return ToolCacheError.OutOfMemory;
            i += 1;
        }

        // Stage decoded tenant buckets
        const tenant_count = (r.readU32LE()?) as usize;
        let dec_tenants = ManagedVec<TenantBucketRecord>.init(_.alloc);
        errdefer {
            let k: usize = 0;
            while (k < dec_tenants.items.len) {
                dec_tenants.items[k].deinit(_.alloc);
                k += 1;
            }
            dec_tenants.deinit();
        }
        i = 0;
        while (i < tenant_count) {
            const tid = r.readStrOwned(_.alloc)?;
            errdefer { unsafe { _.alloc.free(tid); } }
            if (tid.len == 0) return ToolCacheError.InvalidArchive;
            const max_b = (r.readU64LE()?) as usize;
            const max_e = (r.readU64LE()?) as usize;
            const fh = r.readU64LE()?;
            const sh = r.readU64LE()?;
            const nh = r.readU64LE()?;
            const ms = r.readU64LE()?;
            const el = r.readU64LE()?;
            const inv = r.readU64LE()?;
            const sl = r.readU64LE()?;
            const sc = r.readU64LE()?;
            dec_tenants.push(TenantBucketRecord {
                tenant_id: tid,
                max_bytes: max_b,
                max_entries: max_e,
                used_bytes: 0,
                entry_count: 0,
                negative_entry_count: 0,
                fresh_hits: fh,
                stale_hits: sh,
                negative_hits: nh,
                misses: ms,
                evictions_lru: el,
                invalidations: inv,
                saved_latency_ms: sl,
                saved_cost_micros: sc,
            }) catch return ToolCacheError.OutOfMemory;
            i += 1;
        }

        // Stage decoded cache entries
        const entry_count = (r.readU32LE()?) as usize;
        let dec_entries = ManagedVec<CacheEntryRecord>.init(_.alloc);
        errdefer {
            let k: usize = 0;
            while (k < dec_entries.items.len) {
                dec_entries.items[k].deinit(_.alloc);
                k += 1;
            }
            dec_entries.deinit();
        }
        let skipped_expired: usize = 0;
        i = 0;
        while (i < entry_count) {
            const ck = r.readStrOwned(_.alloc)?;
            errdefer { unsafe { _.alloc.free(ck); } }
            const scope = CacheScope.fromU8(r.readU8()?)?;
            const tid = r.readStrOwned(_.alloc)?;
            errdefer { unsafe { _.alloc.free(tid); } }
            const tn = r.readStrOwned(_.alloc)?;
            errdefer { unsafe { _.alloc.free(tn); } }
            const args_hash = r.readU64LE()?;
            const payload = r.readStrOwned(_.alloc)?;
            errdefer { unsafe { _.alloc.free(payload); } }
            const ct = r.readStrOwned(_.alloc)?;
            errdefer { unsafe { _.alloc.free(ct); } }
            const is_neg = r.readBool()?;
            const ec = r.readStrOwned(_.alloc)?;
            errdefer { unsafe { _.alloc.free(ec); } }
            const em = r.readStrOwned(_.alloc)?;
            errdefer { unsafe { _.alloc.free(em); } }

            const tag_count = (r.readU32LE()?) as usize;
            if (tag_count > _.config.max_tags_per_entry) {
                return ToolCacheError.InvalidArchive;
            }
            let tags = unsafe { _.alloc.alloc([]u8, tag_count) } catch return ToolCacheError.OutOfMemory;
            let ti: usize = 0;
            errdefer {
                let tj: usize = 0;
                while (tj < ti) {
                    unsafe { _.alloc.free(tags[tj]); }
                    tj += 1;
                }
                unsafe { _.alloc.free(tags); }
            }
            while (ti < tag_count) {
                tags[ti] = r.readStrOwned(_.alloc)?;
                ti += 1;
            }

            const version = r.readU64LE()?;
            const hit_count = r.readU64LE()?;
            const last_access_seq = r.readU64LE()?;
            const created_at_ms = r.readI64LE()?;
            const fresh_until_ms = r.readI64LE()?;
            const stale_until_ms = r.readI64LE()?;
            const origin_latency_ms = r.readU64LE()?;
            const payload_hash = r.readU64LE()?;

            if (fnv1a64(payload) != payload_hash) {
                return ToolCacheError.ChecksumMismatch;
            }

            if (now_ms > 0 && now_ms >= stale_until_ms) {
                unsafe { _.alloc.free(ck); }
                unsafe { _.alloc.free(tid); }
                unsafe { _.alloc.free(tn); }
                unsafe { _.alloc.free(payload); }
                unsafe { _.alloc.free(ct); }
                unsafe { _.alloc.free(ec); }
                unsafe { _.alloc.free(em); }
                let tj: usize = 0;
                while (tj < tags.len) {
                    unsafe { _.alloc.free(tags[tj]); }
                    tj += 1;
                }
                unsafe { _.alloc.free(tags); }
                skipped_expired += 1;
                i += 1;
                continue;
            }

            const eb = computeOwnedEntryBytes(ck, tid, tn, payload, ct, ec, em, tags);
            dec_entries.push(CacheEntryRecord {
                cache_key: ck,
                scope: scope,
                tenant_id: tid,
                tool_name: tn,
                args_hash: args_hash,
                payload: payload,
                content_type: ct,
                is_negative: is_neg,
                error_code: ec,
                error_message: em,
                tags: tags,
                version: version,
                hit_count: hit_count,
                last_access_seq: last_access_seq,
                created_at_ms: created_at_ms,
                fresh_until_ms: fresh_until_ms,
                stale_until_ms: stale_until_ms,
                entry_bytes: eb,
                origin_latency_ms: origin_latency_ms,
                payload_hash: payload_hash,
            }) catch return ToolCacheError.OutOfMemory;
            i += 1;
        }

        if (r.pos != raw.len) {
            return ToolCacheError.InvalidArchive;
        }

        // All validation passed — commit decoded state into engine
        if (dec_lru_clock > _.lru_clock) _.lru_clock = dec_lru_clock;
        if (dec_next_version > _.next_version) _.next_version = dec_next_version;
        if (_.entries.items.len == 0 && _.tenants.items.len == 0) {
            _.fresh_hits = dec_fresh_hits;
            _.stale_hits = dec_stale_hits;
            _.negative_hits = dec_negative_hits;
            _.misses = dec_misses;
            _.evictions_lru = dec_evictions_lru;
            _.evictions_expired = dec_evictions_expired;
            _.invalidations_tag = dec_invalidations_tag;
            _.invalidations_manual = dec_invalidations_manual;
            _.inflight_leaders = dec_inflight_leaders;
            _.inflight_coalesced_waiters = dec_inflight_coalesced;
            _.inflight_failures = dec_inflight_failures;
            _.saved_latency_ms = dec_saved_latency;
            _.saved_cost_micros = dec_saved_cost;
        }

        // Merge policies (transfer ownership from dec_policies)
        let policies_restored: usize = 0;
        while (dec_policies.items.len > 0) {
            const p = dec_policies.pop().?;
            if (p_idx := _.findPolicyIndex(p.tool_name)) {
                _.policies.items[p_idx].deinit(_.alloc);
                _.policies.items[p_idx] = p;
            } else {
                _.policies.push(p) catch {
                    let mut_p = p;
                    mut_p.deinit(_.alloc);
                    return ToolCacheError.OutOfMemory;
                };
            }
            policies_restored += 1;
        }
        dec_policies.deinit();

        // Merge tenant buckets (transfer ownership from dec_tenants)
        let tenants_restored: usize = 0;
        while (dec_tenants.items.len > 0) {
            const tb = dec_tenants.pop().?;
            if (t_idx := _.findTenantIndex(tb.tenant_id)) {
                _.tenants.items[t_idx].max_bytes = tb.max_bytes;
                _.tenants.items[t_idx].max_entries = tb.max_entries;
                let mut_tb = tb;
                mut_tb.deinit(_.alloc);
            } else {
                _.tenants.push(tb) catch {
                    let mut_tb = tb;
                    mut_tb.deinit(_.alloc);
                    return ToolCacheError.OutOfMemory;
                };
            }
            tenants_restored += 1;
        }
        dec_tenants.deinit();

        // Merge cache entries (transfer ownership from dec_entries)
        let entries_restored: usize = 0;
        let restored_bytes: usize = 0;
        while (dec_entries.items.len > 0) {
            let e = dec_entries.pop().?;
            const t_idx = _.ensureTenantIndex(e.tenant_id) catch {
                e.deinit(_.alloc);
                return ToolCacheError.TenantCapacityExceeded;
            };
            if (old_idx := _.findEntryIndex(e.cache_key)) {
                * = _.removeEntryAt(old_idx);
            }
            const eb = e.entry_bytes;
            const is_neg = e.is_negative;
            _.entries.push(e) catch {
                e.deinit(_.alloc);
                return ToolCacheError.OutOfMemory;
            };
            _.tenants.items[t_idx].used_bytes += eb;
            _.tenants.items[t_idx].entry_count += 1;
            if (is_neg) _.tenants.items[t_idx].negative_entry_count += 1;
            _.used_bytes += eb;
            entries_restored += 1;
            restored_bytes += eb;
        }
        dec_entries.deinit();

        _.recordAudit(now_ms, .ArchiveRestore, "*", "*", "", "tlc1-restore");

        return RestoreReport {
            tenants_restored: tenants_restored,
            policies_restored: policies_restored,
            entries_restored: entries_restored,
            entries_skipped_expired: skipped_expired,
            restored_bytes: restored_bytes,
            raw_size: hdr.raw_size,
            compressed_size: hdr.compressed_size,
        };
    }
}

export {
    ToolSideEffectMode,
    isSideEffectCacheable,
} from "./sideEffect.cp";

