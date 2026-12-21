// @agent/eventBus — Pure-CP, zero-FFI multi-tenant AI Agent wildcard topic event bus,
// independent consumer-group cursors, idempotency deduplication, tenant backpressure & safe
// log compaction, dead-letter queue replay, and RFC 8878 Zstd ("EVB1") cold archive engine
// for Capdux / CapClaw / CapCode internal asynchronous decoupling.
//
// Architecture:
//   1. AMQP/NATS-Style Wildcard Topic Validation & Matching (`matchTopicPattern`):
//      - Dot-delimited hierarchical topics (e.g. `agent.coder.completed`, `billing.usage.recorded`).
//      - `*` matches exactly one segment (`agent.*.completed`); `#` matches zero or more
//        segments (`billing.#`, `#.error`, `a.#.b.*.c`).
//      - Strict topic & pattern validation rejecting empty segments, leading/trailing dots,
//        whitespace/control bytes, illegal wildcards in concrete topics, or hybrid wildcard
//        tokens (e.g. `foo*`) in patterns.
//      - Deterministic zero-allocation iterative backtracking matcher (no recursion overflow).
//   2. Multi-Tenant Partitioned Event Log & Independent Consumer Groups (`EventBusHub`):
//      - Per-tenant isolated event logs with monotonic 64-bit offsets (`1, 2, 3, ...`).
//      - `publish` with sliding-window `idempotency_key` deduplication (returning the original
//        `event_seq` with `deduplicated = true`) and hard per-tenant queue-depth (`TenantQueueFull`)
//        and memory-budget (`TenantMemoryExceeded`) backpressure guards.
//      - Multiple consumer groups per tenant (`subscribeGroup`) each subscribing to one or more
//        wildcard patterns with independent `read_offset` / `acked_offset` cursors (`pollGroup`,
//        `ackGroup`), historical replay via `seekGroupOffset`, and poison-pill isolation via
//        `nackToDlq` / `listDeadLetters` / `replayDeadLetter`.
//      - Safe memory reclamation via `compactAcknowledged` (computes the minimum acknowledged
//        offset across all consumer groups in a tenant and drops acknowledged events, freeing
//        their heap buffers and advancing `floor_offset`).
//   3. RFC 8878 Zstd ("EVB1") Cold Archive & Lossless Cross-Instance Restore:
//      - 36-byte dual FNV-1a64 self-verifying `"EVB1"` binary frame compressed via `cap:pack`
//        `zstdCompressWithLevel`/`zstdDecompress`.
//      - Supports full-hub and single-tenant privacy-isolated export, single-bit tamper detection
//        (`ChecksumMismatch`), and atomic staged cross-instance restore with 0-leak `errdefer`.
//
// Zero external C/FFI deps, explicit `std.mem.Allocator`, deterministic `~init()`/`deinit()` RAII.

const std = @import("std");
import { zstdCompressWithLevel, zstdDecompress } from "cap:pack";
import { OwnedBytes, ManagedVec } from "cap:col";

pub const EVB_MAGIC: []const u8 = "EVB1";
pub const EVB_VERSION: u8 = 1;
pub const EVB_HEADER_SIZE: usize = 36;
pub const EVB_FLAG_ZSTD: u8 = 1;

pub const DEFAULT_MAX_TENANTS: usize = 1_024;
pub const DEFAULT_MAX_EVENTS_PER_TENANT: usize = 16_384;
pub const DEFAULT_MAX_BYTES_PER_TENANT: usize = 16 * 1024 * 1024;
pub const DEFAULT_MAX_GROUPS_PER_TENANT: usize = 64;
pub const DEFAULT_MAX_PATTERNS_PER_GROUP: usize = 16;
pub const DEFAULT_MAX_IDEMPOTENCY_WINDOW: usize = 4_096;
pub const DEFAULT_MAX_DLQ_PER_TENANT: usize = 4_096;
pub const DEFAULT_MAX_TOPIC_LEN: usize = 256;
pub const DEFAULT_MAX_PAYLOAD_BYTES: usize = 1024 * 1024;
pub const DEFAULT_MAX_HEADERS_PER_EVENT: usize = 16;
pub const DEFAULT_ZSTD_LEVEL: i32 = 3;
pub const DEFAULT_MAX_ARCHIVE_BYTES: usize = 64 * 1024 * 1024;

const FNV_OFFSET_BASIS: u64 = 0xcbf29ce484222325;
const FNV_PRIME: u64 = 0x100000001b3;
const MAX_TOPIC_SEGMENTS: usize = 64;

// ============================================================================
// 1. Errors, Enums & Configuration
// ============================================================================

pub err EventBusError {
    OutOfMemory,
    InvalidConfig,
    EmptyTenantId,
    EmptyGroupId,
    EmptyTopic,
    InvalidTopic,
    InvalidTopicPattern,
    PayloadTooLarge,
    TooManyHeaders,
    EmptyHeaderKey,
    TenantNotFound,
    TenantCapacityExceeded,
    TenantQueueFull,
    TenantMemoryExceeded,
    GroupAlreadyExists,
    GroupNotFound,
    GroupCapacityExceeded,
    PatternCapacityExceeded,
    DuplicatePattern,
    EmptyPatterns,
    InvalidOffset,
    OffsetCompacted,
    EventNotFound,
    DlqNotFound,
    DlqCapacityExceeded,
    InvalidLimit,
    ArchiveTooSmall,
    ArchiveTooLarge,
    InvalidArchiveMagic,
    UnsupportedArchiveVersion,
    UnsupportedArchiveFlags,
    ChecksumMismatch,
    CorruptArchive,
    ZstdError,
}

pub enum EventPriority: u8 {
    Low = 0,
    Normal = 1,
    High = 2,
    Critical = 3,

    pub fn asStr(): []const u8 {
        return switch (_) {
            EventPriority.Low => "low",
            EventPriority.Normal => "normal",
            EventPriority.High => "high",
            EventPriority.Critical => "critical",
        };
    }

    pub static fn fromU8(v: u8): EventPriority! {
        return switch (v) {
            0 => EventPriority.Low,
            1 => EventPriority.Normal,
            2 => EventPriority.High,
            3 => EventPriority.Critical,
            else => error.CorruptArchive,
        };
    }
}

pub enum DeliveryStatus: u8 {
    Pending = 0,
    Delivered = 1,
    Acknowledged = 2,
    DeadLettered = 3,
    Replayed = 4,

    pub fn asStr(): []const u8 {
        return switch (_) {
            DeliveryStatus.Pending => "pending",
            DeliveryStatus.Delivered => "delivered",
            DeliveryStatus.Acknowledged => "acknowledged",
            DeliveryStatus.DeadLettered => "dead_lettered",
            DeliveryStatus.Replayed => "replayed",
        };
    }

    pub static fn fromU8(v: u8): DeliveryStatus! {
        return switch (v) {
            0 => DeliveryStatus.Pending,
            1 => DeliveryStatus.Delivered,
            2 => DeliveryStatus.Acknowledged,
            3 => DeliveryStatus.DeadLettered,
            4 => DeliveryStatus.Replayed,
            else => error.CorruptArchive,
        };
    }
}

pub struct EventBusConfig {
    pub max_tenants: usize = DEFAULT_MAX_TENANTS,
    pub default_max_events_per_tenant: usize = DEFAULT_MAX_EVENTS_PER_TENANT,
    pub default_max_bytes_per_tenant: usize = DEFAULT_MAX_BYTES_PER_TENANT,
    pub max_groups_per_tenant: usize = DEFAULT_MAX_GROUPS_PER_TENANT,
    pub max_patterns_per_group: usize = DEFAULT_MAX_PATTERNS_PER_GROUP,
    pub default_idempotency_window: usize = DEFAULT_MAX_IDEMPOTENCY_WINDOW,
    pub default_max_dlq_per_tenant: usize = DEFAULT_MAX_DLQ_PER_TENANT,
    pub max_payload_bytes: usize = DEFAULT_MAX_PAYLOAD_BYTES,
    pub max_headers_per_event: usize = DEFAULT_MAX_HEADERS_PER_EVENT,
    pub default_zstd_level: i32 = DEFAULT_ZSTD_LEVEL,
    pub max_archive_bytes: usize = DEFAULT_MAX_ARCHIVE_BYTES,

    pub fn validate(): void! {
        if (_.max_tenants == 0 or
            _.default_max_events_per_tenant == 0 or
            _.default_max_bytes_per_tenant == 0 or
            _.max_groups_per_tenant == 0 or
            _.max_patterns_per_group == 0 or
            _.default_max_dlq_per_tenant == 0 or
            _.max_payload_bytes == 0 or
            _.max_archive_bytes < EVB_HEADER_SIZE)
        {
            return error.InvalidConfig;
        }
        if (_.default_zstd_level < 1 or _.default_zstd_level > 19) {
            return error.InvalidConfig;
        }
    }
}

pub struct TenantQuota {
    pub max_events: usize = DEFAULT_MAX_EVENTS_PER_TENANT,
    pub max_bytes: usize = DEFAULT_MAX_BYTES_PER_TENANT,
    pub max_dlq: usize = DEFAULT_MAX_DLQ_PER_TENANT,
    pub idempotency_window: usize = DEFAULT_MAX_IDEMPOTENCY_WINDOW,

    pub fn validate(): void! {
        if (_.max_events == 0 or _.max_bytes == 0 or _.max_dlq == 0) {
            return error.InvalidConfig;
        }
    }
}

// ============================================================================
// 2. Public Input & Output View Types
// ============================================================================

pub struct EventHeader {
    pub key: []const u8,
    pub value: []const u8,
}

pub struct PublishInput {
    pub tenant_id: []const u8,
    pub topic: []const u8,
    pub payload: []const u8,
    pub idempotency_key: []const u8 = "",
    pub correlation_id: []const u8 = "",
    pub source_agent: []const u8 = "",
    pub priority: EventPriority = EventPriority.Normal,
    pub headers: []const EventHeader = &.{},
    pub timestamp_ms: i64 = 0,
}

pub struct PublishReceipt {
    pub event_seq: u64,
    pub topic_hash: u64,
    pub deduplicated: bool,
    pub stored_bytes: usize,
    pub tenant_queue_depth: usize,
    pub tenant_used_bytes: usize,
}

pub struct GroupSubscribeInput {
    pub tenant_id: []const u8,
    pub group_id: []const u8,
    pub patterns: []const []const u8,
    pub start_from_earliest: bool = true,
    pub description: []const u8 = "",
    pub now_ms: i64 = 0,
}

pub struct EventHeaderOwned {
    pub key: []u8,
    pub value: []u8,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        unsafe {
            if (_.key.len > 0) alloc.free(_.key);
            if (_.value.len > 0) alloc.free(_.value);
        }
        _.key = &.{};
        _.value = &.{};
    }
}

pub struct EventRecordView {
    pub alloc: std.mem.Allocator,
    pub event_seq: u64,
    pub tenant_id: []u8,
    pub topic: []u8,
    pub topic_hash: u64,
    pub payload: []u8,
    pub idempotency_key: []u8,
    pub correlation_id: []u8,
    pub source_agent: []u8,
    pub priority: EventPriority,
    pub timestamp_ms: i64,
    pub headers: []EventHeaderOwned,
    pub replay_of_dlq_id: u64,

    pub fn deinit(*_) {
        unsafe {
            if (_.tenant_id.len > 0) _.alloc.free(_.tenant_id);
            if (_.topic.len > 0) _.alloc.free(_.topic);
            if (_.payload.len > 0) _.alloc.free(_.payload);
            if (_.idempotency_key.len > 0) _.alloc.free(_.idempotency_key);
            if (_.correlation_id.len > 0) _.alloc.free(_.correlation_id);
            if (_.source_agent.len > 0) _.alloc.free(_.source_agent);
        }
        let i: usize = 0;
        while (i < _.headers.len) {
            _.headers[i].deinit(_.alloc);
            i += 1;
        }
        if (_.headers.len > 0) unsafe { _.alloc.free(_.headers); }
        _.tenant_id = &.{};
        _.topic = &.{};
        _.payload = &.{};
        _.idempotency_key = &.{};
        _.correlation_id = &.{};
        _.source_agent = &.{};
        _.headers = &.{};
    }

    ~init() {
        _.deinit();
    }
}

pub struct EventRecordList {
    pub alloc: std.mem.Allocator,
    pub items: []EventRecordView,

    pub fn len(): usize {
        return _.items.len;
    }

    pub fn deinit(*_) {
        let i: usize = 0;
        while (i < _.items.len) {
            _.items[i].deinit();
            i += 1;
        }
        if (_.items.len > 0) unsafe { _.alloc.free(_.items); }
        _.items = &.{};
    }

    ~init() {
        _.deinit();
    }
}

pub struct DeadLetterView {
    pub alloc: std.mem.Allocator,
    pub dlq_id: u64,
    pub event_seq: u64,
    pub tenant_id: []u8,
    pub group_id: []u8,
    pub topic: []u8,
    pub payload: []u8,
    pub correlation_id: []u8,
    pub source_agent: []u8,
    pub priority: EventPriority,
    pub reason: []u8,
    pub failed_at_ms: i64,
    pub retry_count: u32,
    pub replayed: bool,
    pub replayed_event_seq: u64,
    pub headers: []EventHeaderOwned,

    pub fn deinit(*_) {
        unsafe {
            if (_.tenant_id.len > 0) _.alloc.free(_.tenant_id);
            if (_.group_id.len > 0) _.alloc.free(_.group_id);
            if (_.topic.len > 0) _.alloc.free(_.topic);
            if (_.payload.len > 0) _.alloc.free(_.payload);
            if (_.correlation_id.len > 0) _.alloc.free(_.correlation_id);
            if (_.source_agent.len > 0) _.alloc.free(_.source_agent);
            if (_.reason.len > 0) _.alloc.free(_.reason);
        }
        let i: usize = 0;
        while (i < _.headers.len) {
            _.headers[i].deinit(_.alloc);
            i += 1;
        }
        if (_.headers.len > 0) unsafe { _.alloc.free(_.headers); }
        _.tenant_id = &.{};
        _.group_id = &.{};
        _.topic = &.{};
        _.payload = &.{};
        _.correlation_id = &.{};
        _.source_agent = &.{};
        _.reason = &.{};
        _.headers = &.{};
    }

    ~init() {
        _.deinit();
    }
}

pub struct DeadLetterList {
    pub alloc: std.mem.Allocator,
    pub items: []DeadLetterView,

    pub fn len(): usize {
        return _.items.len;
    }

    pub fn deinit(*_) {
        let i: usize = 0;
        while (i < _.items.len) {
            _.items[i].deinit();
            i += 1;
        }
        if (_.items.len > 0) unsafe { _.alloc.free(_.items); }
        _.items = &.{};
    }

    ~init() {
        _.deinit();
    }
}

pub struct GroupCursorView {
    pub alloc: std.mem.Allocator,
    pub group_id: []u8,
    pub description: []u8,
    pub patterns: [][]u8,
    pub read_offset: u64,
    pub acked_offset: u64,
    pub lag_events: u64,
    pub delivered_count: u64,
    pub acked_count: u64,
    pub nacked_count: u64,
    pub replayed_count: u64,
    pub created_at_ms: i64,
    pub updated_at_ms: i64,

    pub fn deinit(*_) {
        unsafe {
            if (_.group_id.len > 0) _.alloc.free(_.group_id);
            if (_.description.len > 0) _.alloc.free(_.description);
            let i: usize = 0;
            while (i < _.patterns.len) {
                if (_.patterns[i].len > 0) _.alloc.free(_.patterns[i]);
                i += 1;
            }
            if (_.patterns.len > 0) _.alloc.free(_.patterns);
        }
        _.group_id = &.{};
        _.description = &.{};
        _.patterns = &.{};
    }

    ~init() {
        _.deinit();
    }
}

pub struct GroupCursorList {
    pub alloc: std.mem.Allocator,
    pub items: []GroupCursorView,

    pub fn len(): usize {
        return _.items.len;
    }

    pub fn deinit(*_) {
        let i: usize = 0;
        while (i < _.items.len) {
            _.items[i].deinit();
            i += 1;
        }
        if (_.items.len > 0) unsafe { _.alloc.free(_.items); }
        _.items = &.{};
    }

    ~init() {
        _.deinit();
    }
}

pub struct CompactionReport {
    pub compacted_events: usize,
    pub freed_bytes: usize,
    pub old_floor_offset: u64,
    pub new_floor_offset: u64,
    pub min_acked_offset: u64,
    pub remaining_events: usize,
    pub remaining_bytes: usize,
}

pub struct TenantStatsView {
    pub alloc: std.mem.Allocator,
    pub tenant_id: []u8,
    pub queue_depth: usize,
    pub max_events: usize,
    pub used_bytes: usize,
    pub max_bytes: usize,
    pub floor_offset: u64,
    pub next_offset: u64,
    pub group_count: usize,
    pub dlq_active_count: usize,
    pub dlq_total_count: usize,
    pub idempotency_cached: usize,
    pub total_published: u64,
    pub total_deduplicated: u64,
    pub total_backpressure_rejected: u64,
    pub total_compacted_events: u64,
    pub total_compacted_bytes: u64,
    pub total_dlq_enqueued: u64,
    pub total_dlq_replayed: u64,

    pub fn deinit(*_) {
        if (_.tenant_id.len > 0) unsafe { _.alloc.free(_.tenant_id); }
        _.tenant_id = &.{};
    }

    ~init() {
        _.deinit();
    }
}

pub struct BusMetrics {
    pub tenant_count: usize,
    pub total_queued_events: usize,
    pub total_used_bytes: usize,
    pub total_groups: usize,
    pub total_dlq_active: usize,
    pub total_dlq_entries: usize,
    pub total_published: u64,
    pub total_deduplicated: u64,
    pub total_backpressure_rejected: u64,
    pub total_compacted_events: u64,
    pub total_compacted_bytes: u64,
    pub total_dlq_enqueued: u64,
    pub total_dlq_replayed: u64,
}

pub struct ArchiveHeader {
    pub version: u8,
    pub flags: u8,
    pub raw_len: u32,
    pub compressed_len: u32,
    pub tenant_count: u32,
    pub raw_fnv64: u64,
    pub compressed_fnv64: u64,

    pub fn compressionRatioBps(): u32 {
        if (_.raw_len == 0) return 10_000;
        const num: u64 = @as(u64, _.compressed_len) * 10_000;
        return @as(u32, @intCast(num / @as(u64, _.raw_len)));
    }
}

pub struct ArchiveImportReport {
    pub tenants_restored: usize,
    pub events_restored: usize,
    pub groups_restored: usize,
    pub dlq_entries_restored: usize,
    pub idempotency_entries_restored: usize,
    pub raw_bytes: u32,
    pub compressed_bytes: u32,
}

// ============================================================================
// 3. FNV-1a64 Hashing & AMQP/NATS Wildcard Topic Matching Engine
// ============================================================================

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

pub fn computeTopicHash(topic: []const u8): u64 {
    return computeFnv1a64(topic);
}

fn isAllowedTopicChar(c: u8): bool {
    if (c >= 'a' and c <= 'z') return true;
    if (c >= 'A' and c <= 'Z') return true;
    if (c >= '0' and c <= '9') return true;
    if (c == '_' or c == '-' or c == ':' or c == '/') return true;
    return false;
}

/// Validates a concrete dot-delimited topic name (e.g. `agent.coder.completed`).
/// Rejects empty strings, wildcards (`*`, `#`), leading/trailing dots, empty segments (`..`),
/// excessive length (> 256), excessive segment count (> 64), or disallowed characters.
pub fn validateTopic(topic: []const u8): void! {
    if (topic.len == 0) return error.EmptyTopic;
    if (topic.len > DEFAULT_MAX_TOPIC_LEN) return error.InvalidTopic;
    if (topic[0] == '.' or topic[topic.len - 1] == '.') return error.InvalidTopic;

    let seg_count: usize = 1;
    let seg_len: usize = 0;
    let i: usize = 0;
    while (i < topic.len) {
        const c = topic[i];
        if (c == '.') {
            if (seg_len == 0) return error.InvalidTopic;
            seg_count += 1;
            if (seg_count > MAX_TOPIC_SEGMENTS) return error.InvalidTopic;
            seg_len = 0;
        } else {
            if (!isAllowedTopicChar(c)) return error.InvalidTopic;
            seg_len += 1;
        }
        i += 1;
    }
    if (seg_len == 0) return error.InvalidTopic;
}

/// Validates an AMQP/NATS-style wildcard topic pattern (e.g. `agent.*.completed`, `billing.#`).
/// Each dot-separated segment must be either `*` (single segment), `#` (zero or more segments),
/// or a valid literal segment. Mixed tokens like `agent*` or `#foo` are rejected.
pub fn validateTopicPattern(pattern: []const u8): void! {
    if (pattern.len == 0) return error.InvalidTopicPattern;
    if (pattern.len > DEFAULT_MAX_TOPIC_LEN) return error.InvalidTopicPattern;
    if (pattern[0] == '.' or pattern[pattern.len - 1] == '.') return error.InvalidTopicPattern;

    let seg_count: usize = 0;
    let pos: usize = 0;
    while (pos < pattern.len) {
        let end = pos;
        while (end < pattern.len and pattern[end] != '.') {
            end += 1;
        }
        const seg = pattern[pos..end];
        if (seg.len == 0) return error.InvalidTopicPattern;
        seg_count += 1;
        if (seg_count > MAX_TOPIC_SEGMENTS) return error.InvalidTopicPattern;

        if (seg.len == 1 and (seg[0] == '*' or seg[0] == '#')) {
            // valid wildcard token
        } else {
            let k: usize = 0;
            while (k < seg.len) {
                if (!isAllowedTopicChar(seg[k])) return error.InvalidTopicPattern;
                k += 1;
            }
        }

        if (end == pattern.len) {
            break;
        }
        pos = end + 1;
        if (pos == pattern.len) return error.InvalidTopicPattern;
    }
}

fn splitSegments(input: []const u8, out_buf: *[MAX_TOPIC_SEGMENTS][]const u8): usize {
    let count: usize = 0;
    let pos: usize = 0;
    while (pos < input.len and count < MAX_TOPIC_SEGMENTS) {
        let end = pos;
        while (end < input.len and input[end] != '.') {
            end += 1;
        }
        out_buf[count] = input[pos..end];
        count += 1;
        if (end == input.len) break;
        pos = end + 1;
    }
    return count;
}

/// Internal zero-allocation iterative segment matcher supporting arbitrary `*` and `#` combinations.
/// Assumes `pattern` and `topic` are already validated.
fn matchSegmentsValidated(pattern: []const u8, topic: []const u8): bool {
    let p_segs: [MAX_TOPIC_SEGMENTS][]const u8 = undefined;
    let t_segs: [MAX_TOPIC_SEGMENTS][]const u8 = undefined;
    const p_len = splitSegments(pattern, &p_segs);
    const t_len = splitSegments(topic, &t_segs);

    let pi: usize = 0;
    let ti: usize = 0;
    let star_pi: usize? = null;
    let star_ti: usize = 0;

    while (ti < t_len) {
        if (pi < p_len and p_segs[pi].len == 1 and p_segs[pi][0] == '#') {
            star_pi = pi;
            star_ti = ti;
            pi += 1;
        } else if (pi < p_len and ((p_segs[pi].len == 1 and p_segs[pi][0] == '*') or std.mem.eql(u8, p_segs[pi], t_segs[ti]))) {
            pi += 1;
            ti += 1;
        } else if (sp := star_pi) {
            star_ti += 1;
            ti = star_ti;
            pi = sp + 1;
        } else {
            return false;
        }
    }

    while (pi < p_len and p_segs[pi].len == 1 and p_segs[pi][0] == '#') {
        pi += 1;
    }
    return pi == p_len;
}

/// Validates and matches a concrete topic against an AMQP/NATS wildcard pattern.
pub fn matchTopicPattern(pattern: []const u8, topic: []const u8): bool! {
    validateTopicPattern(pattern)?;
    validateTopic(topic)?;
    return matchSegmentsValidated(pattern, topic);
}

// ============================================================================
// 4. Internal Storage Structures
// ============================================================================

struct StoredEvent {
    offset: u64,
    topic: []u8,
    topic_hash: u64,
    payload: []u8,
    idempotency_key: []u8,
    correlation_id: []u8,
    source_agent: []u8,
    priority: EventPriority,
    timestamp_ms: i64,
    headers: []EventHeaderOwned,
    replay_of_dlq_id: u64,
    approx_bytes: usize,

    fn deinit(*_, alloc: std.mem.Allocator) {
        unsafe {
            if (_.topic.len > 0) alloc.free(_.topic);
            if (_.payload.len > 0) alloc.free(_.payload);
            if (_.idempotency_key.len > 0) alloc.free(_.idempotency_key);
            if (_.correlation_id.len > 0) alloc.free(_.correlation_id);
            if (_.source_agent.len > 0) alloc.free(_.source_agent);
        }
        let i: usize = 0;
        while (i < _.headers.len) {
            _.headers[i].deinit(alloc);
            i += 1;
        }
        if (_.headers.len > 0) unsafe { alloc.free(_.headers); }
        _.topic = &.{};
        _.payload = &.{};
        _.idempotency_key = &.{};
        _.correlation_id = &.{};
        _.source_agent = &.{};
        _.headers = &.{};
    }
}

struct IdempotencyEntry {
    key: []u8,
    event_seq: u64,
    topic_hash: u64,
    stored_bytes: usize,
    timestamp_ms: i64,

    fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.key.len > 0) unsafe { alloc.free(_.key); }
        _.key = &.{};
    }
}

struct ConsumerGroup {
    group_id: []u8,
    description: []u8,
    patterns: ManagedVec<[]u8>,
    read_offset: u64,
    acked_offset: u64,
    delivered_count: u64,
    acked_count: u64,
    nacked_count: u64,
    replayed_count: u64,
    created_at_ms: i64,
    updated_at_ms: i64,

    fn matchesTopic(topic: []const u8): bool {
        let i: usize = 0;
        while (i < _.patterns.items.len) {
            if (matchSegmentsValidated(_.patterns.items[i], topic)) {
                return true;
            }
            i += 1;
        }
        return false;
    }

    fn deinit(*_, alloc: std.mem.Allocator) {
        unsafe {
            if (_.group_id.len > 0) alloc.free(_.group_id);
            if (_.description.len > 0) alloc.free(_.description);
            let i: usize = 0;
            while (i < _.patterns.items.len) {
                if (_.patterns.items[i].len > 0) alloc.free(_.patterns.items[i]);
                i += 1;
            }
        }
        _.patterns.deinit();
        _.group_id = &.{};
        _.description = &.{};
    }
}

struct DeadLetterEntry {
    dlq_id: u64,
    event_seq: u64,
    group_id: []u8,
    topic: []u8,
    payload: []u8,
    correlation_id: []u8,
    source_agent: []u8,
    priority: EventPriority,
    reason: []u8,
    failed_at_ms: i64,
    retry_count: u32,
    replayed: bool,
    replayed_event_seq: u64,
    headers: []EventHeaderOwned,

    fn deinit(*_, alloc: std.mem.Allocator) {
        unsafe {
            if (_.group_id.len > 0) alloc.free(_.group_id);
            if (_.topic.len > 0) alloc.free(_.topic);
            if (_.payload.len > 0) alloc.free(_.payload);
            if (_.correlation_id.len > 0) alloc.free(_.correlation_id);
            if (_.source_agent.len > 0) alloc.free(_.source_agent);
            if (_.reason.len > 0) alloc.free(_.reason);
        }
        let i: usize = 0;
        while (i < _.headers.len) {
            _.headers[i].deinit(alloc);
            i += 1;
        }
        if (_.headers.len > 0) unsafe { alloc.free(_.headers); }
        _.group_id = &.{};
        _.topic = &.{};
        _.payload = &.{};
        _.correlation_id = &.{};
        _.source_agent = &.{};
        _.reason = &.{};
        _.headers = &.{};
    }
}

struct TenantPartition {
    tenant_id: []u8,
    quota: TenantQuota,
    next_offset: u64,
    floor_offset: u64,
    next_dlq_id: u64,
    used_bytes: usize,
    events: ManagedVec<StoredEvent>,
    idempotency_ring: ManagedVec<IdempotencyEntry>,
    groups: ManagedVec<ConsumerGroup>,
    dlq: ManagedVec<DeadLetterEntry>,
    total_published: u64,
    total_deduplicated: u64,
    total_backpressure_rejected: u64,
    total_compacted_events: u64,
    total_compacted_bytes: u64,
    total_dlq_enqueued: u64,
    total_dlq_replayed: u64,

    fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.tenant_id.len > 0) unsafe { alloc.free(_.tenant_id); }
        _.tenant_id = &.{};

        let ei: usize = 0;
        while (ei < _.events.items.len) {
            _.events.items[ei].deinit(alloc);
            ei += 1;
        }
        _.events.deinit();

        let ii: usize = 0;
        while (ii < _.idempotency_ring.items.len) {
            _.idempotency_ring.items[ii].deinit(alloc);
            ii += 1;
        }
        _.idempotency_ring.deinit();

        let gi: usize = 0;
        while (gi < _.groups.items.len) {
            _.groups.items[gi].deinit(alloc);
            gi += 1;
        }
        _.groups.deinit();

        let di: usize = 0;
        while (di < _.dlq.items.len) {
            _.dlq.items[di].deinit(alloc);
            di += 1;
        }
        _.dlq.deinit();
    }

    fn findGroupIndex(group_id: []const u8): usize? {
        let i: usize = 0;
        while (i < _.groups.items.len) {
            if (std.mem.eql(u8, _.groups.items[i].group_id, group_id)) return i;
            i += 1;
        }
        return null;
    }

    fn findEventIndex(event_seq: u64): usize? {
        // Events are strictly ordered by ascending `offset`; binary search in O(log N)
        let lo: usize = 0;
        let hi: usize = _.events.items.len;
        while (lo < hi) {
            const mid = lo + (hi - lo) / 2;
            const cur = _.events.items[mid].offset;
            if (cur == event_seq) return mid;
            if (cur < event_seq) {
                lo = mid + 1;
            } else {
                hi = mid;
            }
        }
        return null;
    }

    fn findDlqIndex(dlq_id: u64): usize? {
        let i: usize = 0;
        while (i < _.dlq.items.len) {
            if (_.dlq.items[i].dlq_id == dlq_id) return i;
            i += 1;
        }
        return null;
    }

    fn findIdempotencyIndex(key: []const u8): usize? {
        let i: usize = 0;
        while (i < _.idempotency_ring.items.len) {
            if (std.mem.eql(u8, _.idempotency_ring.items[i].key, key)) return i;
            i += 1;
        }
        return null;
    }

    fn activeDlqCount(): usize {
        let cnt: usize = 0;
        let i: usize = 0;
        while (i < _.dlq.items.len) {
            if (!_.dlq.items[i].replayed) cnt += 1;
            i += 1;
        }
        return cnt;
    }

    fn countGroupLag(grp: *const ConsumerGroup): u64 {
        let lag: u64 = 0;
        let i: usize = 0;
        while (i < _.events.items.len) {
            const ev = &_.events.items[i];
            if (ev.offset > grp.acked_offset and grp.matchesTopic(ev.topic)) {
                lag += 1;
            }
            i += 1;
        }
        return lag;
    }
}

// ============================================================================
// 5. Internal Helper Utilities & Binary Codec ("EVB1")
// ============================================================================

fn dupSlice(alloc: std.mem.Allocator, src: []const u8): []u8! {
    if (src.len == 0) return &.{};
    return unsafe { alloc.dupe(u8, src) } catch return error.OutOfMemory;
}

fn cloneHeadersInput(alloc: std.mem.Allocator, src: []const EventHeader): []EventHeaderOwned! {
    if (src.len == 0) return &.{};
    let out = unsafe { alloc.alloc(EventHeaderOwned, src.len) } catch return error.OutOfMemory;
    let built: usize = 0;
    errdefer {
        let k: usize = 0;
        while (k < built) {
            out[k].deinit(alloc);
            k += 1;
        }
        unsafe { alloc.free(out); }
    }
    let i: usize = 0;
    while (i < src.len) {
        if (src[i].key.len == 0) return error.EmptyHeaderKey;
        const kd = dupSlice(alloc, src[i].key)?;
        errdefer { if (kd.len > 0) unsafe { alloc.free(kd); } }
        const vd = dupSlice(alloc, src[i].value)?;
        out[i] = EventHeaderOwned { key: kd, value: vd };
        built += 1;
        i += 1;
    }
    return out;
}

fn cloneHeadersOwned(alloc: std.mem.Allocator, src: []const EventHeaderOwned): []EventHeaderOwned! {
    if (src.len == 0) return &.{};
    let out = unsafe { alloc.alloc(EventHeaderOwned, src.len) } catch return error.OutOfMemory;
    let built: usize = 0;
    errdefer {
        let k: usize = 0;
        while (k < built) {
            out[k].deinit(alloc);
            k += 1;
        }
        unsafe { alloc.free(out); }
    }
    let i: usize = 0;
    while (i < src.len) {
        const kd = dupSlice(alloc, src[i].key)?;
        errdefer { if (kd.len > 0) unsafe { alloc.free(kd); } }
        const vd = dupSlice(alloc, src[i].value)?;
        out[i] = EventHeaderOwned { key: kd, value: vd };
        built += 1;
        i += 1;
    }
    return out;
}

fn estimateEventBytes(
    topic_len: usize,
    payload_len: usize,
    idem_len: usize,
    corr_len: usize,
    agent_len: usize,
    headers: []const EventHeader,
): usize {
    let total: usize = 64 + topic_len + payload_len + idem_len + corr_len + agent_len;
    let i: usize = 0;
    while (i < headers.len) {
        total += 16 + headers[i].key.len + headers[i].value.len;
        i += 1;
    }
    return total;
}

fn estimateEventBytesOwned(
    topic_len: usize,
    payload_len: usize,
    idem_len: usize,
    corr_len: usize,
    agent_len: usize,
    headers: []const EventHeaderOwned,
): usize {
    let total: usize = 64 + topic_len + payload_len + idem_len + corr_len + agent_len;
    let i: usize = 0;
    while (i < headers.len) {
        total += 16 + headers[i].key.len + headers[i].value.len;
        i += 1;
    }
    return total;
}

fn cloneEventView(alloc: std.mem.Allocator, tenant_id: []const u8, ev: *const StoredEvent): EventRecordView! {
    const tid = dupSlice(alloc, tenant_id)?;
    errdefer { if (tid.len > 0) unsafe { alloc.free(tid); } }
    const top = dupSlice(alloc, ev.topic)?;
    errdefer { if (top.len > 0) unsafe { alloc.free(top); } }
    const pay = dupSlice(alloc, ev.payload)?;
    errdefer { if (pay.len > 0) unsafe { alloc.free(pay); } }
    const idk = dupSlice(alloc, ev.idempotency_key)?;
    errdefer { if (idk.len > 0) unsafe { alloc.free(idk); } }
    const cid = dupSlice(alloc, ev.correlation_id)?;
    errdefer { if (cid.len > 0) unsafe { alloc.free(cid); } }
    const ag = dupSlice(alloc, ev.source_agent)?;
    errdefer { if (ag.len > 0) unsafe { alloc.free(ag); } }
    const hdrs = cloneHeadersOwned(alloc, ev.headers)?;

    return EventRecordView {
        alloc: alloc,
        event_seq: ev.offset,
        tenant_id: tid,
        topic: top,
        topic_hash: ev.topic_hash,
        payload: pay,
        idempotency_key: idk,
        correlation_id: cid,
        source_agent: ag,
        priority: ev.priority,
        timestamp_ms: ev.timestamp_ms,
        headers: hdrs,
        replay_of_dlq_id: ev.replay_of_dlq_id,
    };
}

fn cloneDeadLetterView(alloc: std.mem.Allocator, tenant_id: []const u8, entry: *const DeadLetterEntry): DeadLetterView! {
    const tid = dupSlice(alloc, tenant_id)?;
    errdefer { if (tid.len > 0) unsafe { alloc.free(tid); } }
    const gid = dupSlice(alloc, entry.group_id)?;
    errdefer { if (gid.len > 0) unsafe { alloc.free(gid); } }
    const top = dupSlice(alloc, entry.topic)?;
    errdefer { if (top.len > 0) unsafe { alloc.free(top); } }
    const pay = dupSlice(alloc, entry.payload)?;
    errdefer { if (pay.len > 0) unsafe { alloc.free(pay); } }
    const cid = dupSlice(alloc, entry.correlation_id)?;
    errdefer { if (cid.len > 0) unsafe { alloc.free(cid); } }
    const ag = dupSlice(alloc, entry.source_agent)?;
    errdefer { if (ag.len > 0) unsafe { alloc.free(ag); } }
    const rsn = dupSlice(alloc, entry.reason)?;
    errdefer { if (rsn.len > 0) unsafe { alloc.free(rsn); } }
    const hdrs = cloneHeadersOwned(alloc, entry.headers)?;

    return DeadLetterView {
        alloc: alloc,
        dlq_id: entry.dlq_id,
        event_seq: entry.event_seq,
        tenant_id: tid,
        group_id: gid,
        topic: top,
        payload: pay,
        correlation_id: cid,
        source_agent: ag,
        priority: entry.priority,
        reason: rsn,
        failed_at_ms: entry.failed_at_ms,
        retry_count: entry.retry_count,
        replayed: entry.replayed,
        replayed_event_seq: entry.replayed_event_seq,
        headers: hdrs,
    };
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
        _.buf.appendByte(v) catch return error.OutOfMemory;
    }

    fn writeBool(*_, v: bool): void! {
        _.writeU8(if (v) @as(u8, 1) else @as(u8, 0))?;
    }

    fn writeU32Le(*_, v: u32): void! {
        let tmp: [4]u8 = undefined;
        std.mem.writeInt(u32, &tmp, v, .little);
        _.buf.appendSlice(&tmp) catch return error.OutOfMemory;
    }

    fn writeU64Le(*_, v: u64): void! {
        let tmp: [8]u8 = undefined;
        std.mem.writeInt(u64, &tmp, v, .little);
        _.buf.appendSlice(&tmp) catch return error.OutOfMemory;
    }

    fn writeI64Le(*_, v: i64): void! {
        let tmp: [8]u8 = undefined;
        std.mem.writeInt(i64, &tmp, v, .little);
        _.buf.appendSlice(&tmp) catch return error.OutOfMemory;
    }

    fn writeBytes(*_, data: []const u8): void! {
        if (data.len > 0x7FFF_FFFF) return error.ArchiveTooLarge;
        _.writeU32Le(@as(u32, @intCast(data.len)))?;
        if (data.len > 0) {
            _.buf.appendSlice(data) catch return error.OutOfMemory;
        }
    }

    fn writeHeaders(*_, headers: []const EventHeaderOwned): void! {
        _.writeU32Le(@as(u32, @intCast(headers.len)))?;
        let i: usize = 0;
        while (i < headers.len) {
            _.writeBytes(headers[i].key)?;
            _.writeBytes(headers[i].value)?;
            i += 1;
        }
    }
}

struct BinReader {
    data: []const u8,
    pos: usize,

    static fn init(data: []const u8): BinReader {
        return BinReader { data: data, pos: 0 };
    }

    fn readU8(*_): u8! {
        if (_.pos + 1 > _.data.len) return error.CorruptArchive;
        const v = _.data[_.pos];
        _.pos += 1;
        return v;
    }

    fn readBool(*_): bool! {
        const v = _.readU8()?;
        if (v == 0) return false;
        if (v == 1) return true;
        return error.CorruptArchive;
    }

    fn readU32Le(*_): u32! {
        if (_.pos + 4 > _.data.len) return error.CorruptArchive;
        const v = std.mem.readInt(u32, _.data[_.pos .. _.pos + 4][0..4], .little);
        _.pos += 4;
        return v;
    }

    fn readU64Le(*_): u64! {
        if (_.pos + 8 > _.data.len) return error.CorruptArchive;
        const v = std.mem.readInt(u64, _.data[_.pos .. _.pos + 8][0..8], .little);
        _.pos += 8;
        return v;
    }

    fn readI64Le(*_): i64! {
        if (_.pos + 8 > _.data.len) return error.CorruptArchive;
        const v = std.mem.readInt(i64, _.data[_.pos .. _.pos + 8][0..8], .little);
        _.pos += 8;
        return v;
    }

    fn readBytesDup(*_, alloc: std.mem.Allocator): []u8! {
        const len = @as(usize, _.readU32Le()?);
        if (_.pos + len > _.data.len) return error.CorruptArchive;
        const slice = _.data[_.pos .. _.pos + len];
        _.pos += len;
        return dupSlice(alloc, slice);
    }

    fn readHeadersDup(*_, alloc: std.mem.Allocator, max_headers: usize): []EventHeaderOwned! {
        const cnt = @as(usize, _.readU32Le()?);
        if (cnt > max_headers) return error.CorruptArchive;
        if (cnt == 0) return &.{};
        let out = unsafe { alloc.alloc(EventHeaderOwned, cnt) } catch return error.OutOfMemory;
        let built: usize = 0;
        errdefer {
            let k: usize = 0;
            while (k < built) {
                out[k].deinit(alloc);
                k += 1;
            }
            unsafe { alloc.free(out); }
        }
        let i: usize = 0;
        while (i < cnt) {
            const kd = _.readBytesDup(alloc)?;
            errdefer { if (kd.len > 0) unsafe { alloc.free(kd); } }
            if (kd.len == 0) return error.CorruptArchive;
            const vd = _.readBytesDup(alloc)?;
            out[i] = EventHeaderOwned { key: kd, value: vd };
            built += 1;
            i += 1;
        }
        return out;
    }
}

/// Inspects and validates the 36-byte `"EVB1"` binary archive header and compressed-payload
/// FNV-1a64 checksum without decompressing.
pub fn inspectArchiveHeader(archive: []const u8): ArchiveHeader! {
    if (archive.len < EVB_HEADER_SIZE) return error.ArchiveTooSmall;
    if (!std.mem.eql(u8, archive[0..4], EVB_MAGIC)) return error.InvalidArchiveMagic;

    const version = archive[4];
    if (version != EVB_VERSION) return error.UnsupportedArchiveVersion;

    const flags = archive[5];
    if (flags != EVB_FLAG_ZSTD) return error.UnsupportedArchiveFlags;

    const raw_len = std.mem.readInt(u32, archive[8..12][0..4], .little);
    const comp_len = std.mem.readInt(u32, archive[12..16][0..4], .little);
    const tenant_count = std.mem.readInt(u32, archive[16..20][0..4], .little);
    const raw_fnv64 = std.mem.readInt(u64, archive[20..28][0..8], .little);
    const comp_fnv64 = std.mem.readInt(u64, archive[28..36][0..8], .little);

    if (EVB_HEADER_SIZE + @as(usize, comp_len) != archive.len) {
        return error.CorruptArchive;
    }

    const comp_payload = archive[EVB_HEADER_SIZE..];
    if (computeFnv1a64(comp_payload) != comp_fnv64) {
        return error.ChecksumMismatch;
    }

    return ArchiveHeader {
        version: version,
        flags: flags,
        raw_len: raw_len,
        compressed_len: comp_len,
        tenant_count: tenant_count,
        raw_fnv64: raw_fnv64,
        compressed_fnv64: comp_fnv64,
    };
}

// ============================================================================
// 6. EventBusHub — Multi-Tenant Event Log, Consumer Groups, DLQ & EVB1 Archive
// ============================================================================

pub struct EventBusHub {
    alloc: std.mem.Allocator,
    config: EventBusConfig,
    tenants: ManagedVec<TenantPartition>,
    deinitialized: bool,

    pub static fn init(alloc: std.mem.Allocator): EventBusHub! {
        return EventBusHub.initWithConfig(alloc, EventBusConfig {});
    }

    pub static fn initWithConfig(alloc: std.mem.Allocator, config: EventBusConfig): EventBusHub! {
        config.validate()?;
        return EventBusHub {
            alloc: alloc,
            config: config,
            tenants: ManagedVec<TenantPartition>.init(alloc),
            deinitialized: false,
        };
    }

    pub fn deinit(*_) {
        if (_.deinitialized) return;
        let i: usize = 0;
        while (i < _.tenants.items.len) {
            _.tenants.items[i].deinit(_.alloc);
            i += 1;
        }
        _.tenants.deinit();
        _.deinitialized = true;
    }

    ~init() {
        _.deinit();
    }

    // ------------------------------------------------------------------------
    // 6.1 Tenant Partition Management
    // ------------------------------------------------------------------------

    fn findTenantIndex(tenant_id: []const u8): usize? {
        let i: usize = 0;
        while (i < _.tenants.items.len) {
            if (std.mem.eql(u8, _.tenants.items[i].tenant_id, tenant_id)) return i;
            i += 1;
        }
        return null;
    }

    pub fn hasTenant(tenant_id: []const u8): bool {
        return _.findTenantIndex(tenant_id) != null;
    }

    pub fn tenantCount(): usize {
        return _.tenants.items.len;
    }

    fn ensureTenantIndex(*_, tenant_id: []const u8): usize! {
        if (tenant_id.len == 0) return error.EmptyTenantId;
        if (idx := _.findTenantIndex(tenant_id)) {
            return idx;
        }
        if (_.tenants.items.len >= _.config.max_tenants) {
            return error.TenantCapacityExceeded;
        }

        const tid_dup = dupSlice(_.alloc, tenant_id)?;
        errdefer { if (tid_dup.len > 0) unsafe { _.alloc.free(tid_dup); } }

        _.tenants.push(TenantPartition {
            tenant_id: tid_dup,
            quota: TenantQuota {
                max_events: _.config.default_max_events_per_tenant,
                max_bytes: _.config.default_max_bytes_per_tenant,
                max_dlq: _.config.default_max_dlq_per_tenant,
                idempotency_window: _.config.default_idempotency_window,
            },
            next_offset: 1,
            floor_offset: 1,
            next_dlq_id: 1,
            used_bytes: 0,
            events: ManagedVec<StoredEvent>.init(_.alloc),
            idempotency_ring: ManagedVec<IdempotencyEntry>.init(_.alloc),
            groups: ManagedVec<ConsumerGroup>.init(_.alloc),
            dlq: ManagedVec<DeadLetterEntry>.init(_.alloc),
            total_published: 0,
            total_deduplicated: 0,
            total_backpressure_rejected: 0,
            total_compacted_events: 0,
            total_compacted_bytes: 0,
            total_dlq_enqueued: 0,
            total_dlq_replayed: 0,
        }) catch return error.OutOfMemory;

        return _.tenants.items.len - 1;
    }

    pub fn ensureTenant(*_, tenant_id: []const u8): void! {
        * = _.ensureTenantIndex(tenant_id)?;
    }

    pub fn setTenantQuota(*_, tenant_id: []const u8, quota: TenantQuota): void! {
        quota.validate()?;
        const idx = _.ensureTenantIndex(tenant_id)?;
        let part = &_.tenants.items[idx];
        part.quota = quota;

        // Trim idempotency window immediately if shrunk
        while (part.idempotency_ring.items.len > quota.idempotency_window) {
            let evicted = part.idempotency_ring.orderedRemove(0).?;
            evicted.deinit(_.alloc);
        }
    }

    pub fn removeTenant(*_, tenant_id: []const u8): void! {
        if (tenant_id.len == 0) return error.EmptyTenantId;
        const idx = _.findTenantIndex(tenant_id) orelse return error.TenantNotFound;
        let removed = _.tenants.orderedRemove(idx).?;
        removed.deinit(_.alloc);
    }

    // ------------------------------------------------------------------------
    // 6.2 Event Publishing, Idempotency Deduplication & Backpressure Guards
    // ------------------------------------------------------------------------

    fn recordIdempotency(*_, part: *TenantPartition, key: []const u8, seq: u64, topic_hash: u64, stored_bytes: usize, ts: i64): void! {
        if (key.len == 0 or part.quota.idempotency_window == 0) return;
        const kdup = dupSlice(_.alloc, key)?;
        errdefer { if (kdup.len > 0) unsafe { _.alloc.free(kdup); } }

        if (part.idempotency_ring.items.len >= part.quota.idempotency_window) {
            let oldest = part.idempotency_ring.orderedRemove(0).?;
            oldest.deinit(_.alloc);
        }

        part.idempotency_ring.push(IdempotencyEntry {
            key: kdup,
            event_seq: seq,
            topic_hash: topic_hash,
            stored_bytes: stored_bytes,
            timestamp_ms: ts,
        }) catch return error.OutOfMemory;
    }

    pub fn publish(*_, input: PublishInput): PublishReceipt! {
        if (input.tenant_id.len == 0) return error.EmptyTenantId;
        validateTopic(input.topic)?;
        if (input.payload.len > _.config.max_payload_bytes) return error.PayloadTooLarge;
        if (input.headers.len > _.config.max_headers_per_event) return error.TooManyHeaders;

        const t_idx = _.ensureTenantIndex(input.tenant_id)?;
        let part = &_.tenants.items[t_idx];

        // 1. Sliding-window idempotency deduplication check
        if (input.idempotency_key.len > 0) {
            if (i_idx := part.findIdempotencyIndex(input.idempotency_key)) {
                const hit = &part.idempotency_ring.items[i_idx];
                part.total_deduplicated += 1;
                return PublishReceipt {
                    event_seq: hit.event_seq,
                    topic_hash: hit.topic_hash,
                    deduplicated: true,
                    stored_bytes: hit.stored_bytes,
                    tenant_queue_depth: part.events.items.len,
                    tenant_used_bytes: part.used_bytes,
                };
            }
        }

        // 2. Hard per-tenant backpressure checks (event count & byte budget)
        const approx = estimateEventBytes(
            input.topic.len,
            input.payload.len,
            input.idempotency_key.len,
            input.correlation_id.len,
            input.source_agent.len,
            input.headers,
        );

        if (part.events.items.len >= part.quota.max_events) {
            part.total_backpressure_rejected += 1;
            return error.TenantQueueFull;
        }
        if (part.used_bytes + approx > part.quota.max_bytes) {
            part.total_backpressure_rejected += 1;
            return error.TenantMemoryExceeded;
        }

        // 3. Allocate owned fields with complete errdefer guards
        const top_dup = dupSlice(_.alloc, input.topic)?;
        errdefer { if (top_dup.len > 0) unsafe { _.alloc.free(top_dup); } }
        const pay_dup = dupSlice(_.alloc, input.payload)?;
        errdefer { if (pay_dup.len > 0) unsafe { _.alloc.free(pay_dup); } }
        const idem_dup = dupSlice(_.alloc, input.idempotency_key)?;
        errdefer { if (idem_dup.len > 0) unsafe { _.alloc.free(idem_dup); } }
        const corr_dup = dupSlice(_.alloc, input.correlation_id)?;
        errdefer { if (corr_dup.len > 0) unsafe { _.alloc.free(corr_dup); } }
        const ag_dup = dupSlice(_.alloc, input.source_agent)?;
        errdefer { if (ag_dup.len > 0) unsafe { _.alloc.free(ag_dup); } }
        const hdrs_dup = cloneHeadersInput(_.alloc, input.headers)?;
        errdefer {
            let hi: usize = 0;
            while (hi < hdrs_dup.len) {
                hdrs_dup[hi].deinit(_.alloc);
                hi += 1;
            }
            if (hdrs_dup.len > 0) unsafe { _.alloc.free(hdrs_dup); }
        }

        const seq = part.next_offset;
        const thash = computeTopicHash(input.topic);

        // Pre-record idempotency before committing event so OOM leaves partition unchanged
        if (input.idempotency_key.len > 0 and part.quota.idempotency_window > 0) {
            _.recordIdempotency(part, input.idempotency_key, seq, thash, approx, input.timestamp_ms)?;
        }

        part.events.push(StoredEvent {
            offset: seq,
            topic: top_dup,
            topic_hash: thash,
            payload: pay_dup,
            idempotency_key: idem_dup,
            correlation_id: corr_dup,
            source_agent: ag_dup,
            priority: input.priority,
            timestamp_ms: input.timestamp_ms,
            headers: hdrs_dup,
            replay_of_dlq_id: 0,
            approx_bytes: approx,
        }) catch {
            // Roll back idempotency entry if event append failed
            if (input.idempotency_key.len > 0 and part.idempotency_ring.items.len > 0) {
                const last_idx = part.idempotency_ring.items.len - 1;
                if (part.idempotency_ring.items[last_idx].event_seq == seq) {
                    let rolled = part.idempotency_ring.orderedRemove(last_idx).?;
                    rolled.deinit(_.alloc);
                }
            }
            return error.OutOfMemory;
        };

        part.next_offset += 1;
        part.used_bytes += approx;
        part.total_published += 1;

        return PublishReceipt {
            event_seq: seq,
            topic_hash: thash,
            deduplicated: false,
            stored_bytes: approx,
            tenant_queue_depth: part.events.items.len,
            tenant_used_bytes: part.used_bytes,
        };
    }

    pub fn peekTenantEvent(alloc: std.mem.Allocator, tenant_id: []const u8, event_seq: u64): EventRecordView! {
        if (tenant_id.len == 0) return error.EmptyTenantId;
        const t_idx = _.findTenantIndex(tenant_id) orelse return error.TenantNotFound;
        const part = &_.tenants.items[t_idx];
        if (event_seq == 0) return error.InvalidOffset;
        if (event_seq < part.floor_offset) return error.OffsetCompacted;
        const e_idx = part.findEventIndex(event_seq) orelse return error.EventNotFound;
        return cloneEventView(alloc, part.tenant_id, &part.events.items[e_idx]);
    }

    // ------------------------------------------------------------------------
    // 6.3 Consumer Group Subscriptions & Pattern Management
    // ------------------------------------------------------------------------

    pub fn subscribeGroup(*_, input: GroupSubscribeInput): void! {
        if (input.tenant_id.len == 0) return error.EmptyTenantId;
        if (input.group_id.len == 0) return error.EmptyGroupId;
        if (input.patterns.len == 0) return error.EmptyPatterns;
        if (input.patterns.len > _.config.max_patterns_per_group) return error.PatternCapacityExceeded;

        // Validate all patterns and check duplicates upfront
        let i: usize = 0;
        while (i < input.patterns.len) {
            validateTopicPattern(input.patterns[i])?;
            let j: usize = i + 1;
            while (j < input.patterns.len) {
                if (std.mem.eql(u8, input.patterns[i], input.patterns[j])) {
                    return error.DuplicatePattern;
                }
                j += 1;
            }
            i += 1;
        }

        const t_idx = _.ensureTenantIndex(input.tenant_id)?;
        let part = &_.tenants.items[t_idx];

        if (part.findGroupIndex(input.group_id) != null) {
            return error.GroupAlreadyExists;
        }
        if (part.groups.items.len >= _.config.max_groups_per_tenant) {
            return error.GroupCapacityExceeded;
        }

        const gid_dup = dupSlice(_.alloc, input.group_id)?;
        errdefer { if (gid_dup.len > 0) unsafe { _.alloc.free(gid_dup); } }
        const desc_dup = dupSlice(_.alloc, input.description)?;
        errdefer { if (desc_dup.len > 0) unsafe { _.alloc.free(desc_dup); } }

        let pat_list = ManagedVec<[]u8>.init(_.alloc);
        errdefer {
            let k: usize = 0;
            while (k < pat_list.items.len) {
                unsafe { _.alloc.free(pat_list.items[k]); }
                k += 1;
            }
            pat_list.deinit();
        }

        let pi: usize = 0;
        while (pi < input.patterns.len) {
            const pd = dupSlice(_.alloc, input.patterns[pi])?;
            errdefer { if (pd.len > 0) unsafe { _.alloc.free(pd); } }
            pat_list.push(pd) catch return error.OutOfMemory;
            pi += 1;
        }

        const start_read = if (input.start_from_earliest) part.floor_offset else part.next_offset;
        const start_acked = if (start_read > 0) start_read - 1 else 0;

        part.groups.push(ConsumerGroup {
            group_id: gid_dup,
            description: desc_dup,
            patterns: pat_list,
            read_offset: start_read,
            acked_offset: start_acked,
            delivered_count: 0,
            acked_count: 0,
            nacked_count: 0,
            replayed_count: 0,
            created_at_ms: input.now_ms,
            updated_at_ms: input.now_ms,
        }) catch return error.OutOfMemory;
    }

    pub fn addGroupPattern(*_, tenant_id: []const u8, group_id: []const u8, pattern: []const u8, now_ms: i64): void! {
        if (tenant_id.len == 0) return error.EmptyTenantId;
        if (group_id.len == 0) return error.EmptyGroupId;
        validateTopicPattern(pattern)?;

        const t_idx = _.findTenantIndex(tenant_id) orelse return error.TenantNotFound;
        let part = &_.tenants.items[t_idx];
        const g_idx = part.findGroupIndex(group_id) orelse return error.GroupNotFound;
        let grp = &part.groups.items[g_idx];

        let i: usize = 0;
        while (i < grp.patterns.items.len) {
            if (std.mem.eql(u8, grp.patterns.items[i], pattern)) return error.DuplicatePattern;
            i += 1;
        }
        if (grp.patterns.items.len >= _.config.max_patterns_per_group) {
            return error.PatternCapacityExceeded;
        }

        const pd = dupSlice(_.alloc, pattern)?;
        errdefer { if (pd.len > 0) unsafe { _.alloc.free(pd); } }
        grp.patterns.push(pd) catch return error.OutOfMemory;
        grp.updated_at_ms = now_ms;
    }

    pub fn removeGroupPattern(*_, tenant_id: []const u8, group_id: []const u8, pattern: []const u8, now_ms: i64): bool! {
        if (tenant_id.len == 0) return error.EmptyTenantId;
        if (group_id.len == 0) return error.EmptyGroupId;

        const t_idx = _.findTenantIndex(tenant_id) orelse return error.TenantNotFound;
        let part = &_.tenants.items[t_idx];
        const g_idx = part.findGroupIndex(group_id) orelse return error.GroupNotFound;
        let grp = &part.groups.items[g_idx];

        let i: usize = 0;
        while (i < grp.patterns.items.len) {
            if (std.mem.eql(u8, grp.patterns.items[i], pattern)) {
                if (grp.patterns.items.len == 1) return error.EmptyPatterns;
                const removed = grp.patterns.orderedRemove(i).?;
                unsafe { _.alloc.free(removed); }
                grp.updated_at_ms = now_ms;
                return true;
            }
            i += 1;
        }
        return false;
    }

    pub fn unsubscribeGroup(*_, tenant_id: []const u8, group_id: []const u8): void! {
        if (tenant_id.len == 0) return error.EmptyTenantId;
        if (group_id.len == 0) return error.EmptyGroupId;

        const t_idx = _.findTenantIndex(tenant_id) orelse return error.TenantNotFound;
        let part = &_.tenants.items[t_idx];
        const g_idx = part.findGroupIndex(group_id) orelse return error.GroupNotFound;
        let removed = part.groups.orderedRemove(g_idx).?;
        removed.deinit(_.alloc);
    }

    pub fn hasGroup(tenant_id: []const u8, group_id: []const u8): bool {
        const t_idx = _.findTenantIndex(tenant_id) orelse return false;
        return _.tenants.items[t_idx].findGroupIndex(group_id) != null;
    }

    pub fn listGroups(alloc: std.mem.Allocator, tenant_id: []const u8): GroupCursorList! {
        if (tenant_id.len == 0) return error.EmptyTenantId;
        const t_idx = _.findTenantIndex(tenant_id) orelse return error.TenantNotFound;
        const part = &_.tenants.items[t_idx];

        const cnt = part.groups.items.len;
        if (cnt == 0) {
            return GroupCursorList { alloc: alloc, items: &.{} };
        }

        let out = unsafe { alloc.alloc(GroupCursorView, cnt) } catch return error.OutOfMemory;
        let built: usize = 0;
        errdefer {
            let k: usize = 0;
            while (k < built) {
                out[k].deinit();
                k += 1;
            }
            unsafe { alloc.free(out); }
        }

        let i: usize = 0;
        while (i < cnt) {
            const grp = &part.groups.items[i];
            const gid = dupSlice(alloc, grp.group_id)?;
            errdefer { if (gid.len > 0) unsafe { alloc.free(gid); } }
            const desc = dupSlice(alloc, grp.description)?;
            errdefer { if (desc.len > 0) unsafe { alloc.free(desc); } }

            let pats = unsafe { alloc.alloc([]u8, grp.patterns.items.len) } catch return error.OutOfMemory;
            let p_built: usize = 0;
            errdefer {
                let pk: usize = 0;
                while (pk < p_built) {
                    if (pats[pk].len > 0) unsafe { alloc.free(pats[pk]); }
                    pk += 1;
                }
                unsafe { alloc.free(pats); }
            }
            let pi: usize = 0;
            while (pi < grp.patterns.items.len) {
                pats[pi] = dupSlice(alloc, grp.patterns.items[pi])?;
                p_built += 1;
                pi += 1;
            }

            out[i] = GroupCursorView {
                alloc: alloc,
                group_id: gid,
                description: desc,
                patterns: pats,
                read_offset: grp.read_offset,
                acked_offset: grp.acked_offset,
                lag_events: part.countGroupLag(grp),
                delivered_count: grp.delivered_count,
                acked_count: grp.acked_count,
                nacked_count: grp.nacked_count,
                replayed_count: grp.replayed_count,
                created_at_ms: grp.created_at_ms,
                updated_at_ms: grp.updated_at_ms,
            };
            built += 1;
            i += 1;
        }

        return GroupCursorList { alloc: alloc, items: out };
    }

    // ------------------------------------------------------------------------
    // 6.4 Polling, Acknowledging & Historical Offset Seek / Replay
    // ------------------------------------------------------------------------

    /// Polls up to `max_events` matching events for `(tenant_id, group_id)` starting from
    /// the group's current `read_offset`. Advances `read_offset` past scanned events so
    /// independent consumer groups never interfere with each other.
    pub fn pollGroup(
        *_,
        alloc: std.mem.Allocator,
        tenant_id: []const u8,
        group_id: []const u8,
        max_events: usize,
        now_ms: i64,
    ): EventRecordList! {
        if (tenant_id.len == 0) return error.EmptyTenantId;
        if (group_id.len == 0) return error.EmptyGroupId;
        if (max_events == 0) return error.InvalidLimit;

        const t_idx = _.findTenantIndex(tenant_id) orelse return error.TenantNotFound;
        let part = &_.tenants.items[t_idx];
        const g_idx = part.findGroupIndex(group_id) orelse return error.GroupNotFound;
        let grp = &part.groups.items[g_idx];

        // If group cursor fell behind floor_offset due to compaction, fast-forward to floor
        if (grp.read_offset < part.floor_offset) {
            grp.read_offset = part.floor_offset;
        }

        // First collect matching indices
        let matched_indices = ManagedVec<usize>.init(alloc);
        defer matched_indices.deinit();

        let last_scanned_offset: u64 = grp.read_offset;
        let scanned_any: bool = false;

        let i: usize = 0;
        while (i < part.events.items.len and matched_indices.items.len < max_events) {
            const ev = &part.events.items[i];
            if (ev.offset >= grp.read_offset) {
                last_scanned_offset = ev.offset + 1;
                scanned_any = true;
                if (grp.matchesTopic(ev.topic)) {
                    matched_indices.push(i) catch return error.OutOfMemory;
                }
            }
            i += 1;
        }

        if (matched_indices.items.len == 0) {
            if (scanned_any) {
                grp.read_offset = last_scanned_offset;
                grp.updated_at_ms = now_ms;
            }
            return EventRecordList { alloc: alloc, items: &.{} };
        }

        let out = unsafe { alloc.alloc(EventRecordView, matched_indices.items.len) } catch return error.OutOfMemory;
        let built: usize = 0;
        errdefer {
            let k: usize = 0;
            while (k < built) {
                out[k].deinit();
                k += 1;
            }
            unsafe { alloc.free(out); }
        }

        let mi: usize = 0;
        while (mi < matched_indices.items.len) {
            const ev = &part.events.items[matched_indices.items[mi]];
            out[mi] = cloneEventView(alloc, part.tenant_id, ev)?;
            built += 1;
            mi += 1;
        }

        // Advance read_offset past the last delivered event
        const last_ev = &part.events.items[matched_indices.items[matched_indices.items.len - 1]];
        grp.read_offset = last_ev.offset + 1;
        grp.delivered_count += @as(u64, @intCast(matched_indices.items.len));
        grp.updated_at_ms = now_ms;

        return EventRecordList { alloc: alloc, items: out };
    }

    /// Acknowledges all events up through `offset` for `(tenant_id, group_id)`.
    pub fn ackGroup(*_, tenant_id: []const u8, group_id: []const u8, offset: u64, now_ms: i64): void! {
        if (tenant_id.len == 0) return error.EmptyTenantId;
        if (group_id.len == 0) return error.EmptyGroupId;

        const t_idx = _.findTenantIndex(tenant_id) orelse return error.TenantNotFound;
        let part = &_.tenants.items[t_idx];
        const g_idx = part.findGroupIndex(group_id) orelse return error.GroupNotFound;
        let grp = &part.groups.items[g_idx];

        const max_published: u64 = if (part.next_offset > 1) part.next_offset - 1 else 0;
        if (offset == 0 or offset > max_published) return error.InvalidOffset;

        if (offset > grp.acked_offset) {
            grp.acked_offset = offset;
            grp.acked_count += 1;
        }
        if (grp.read_offset <= offset) {
            grp.read_offset = offset + 1;
        }
        grp.updated_at_ms = now_ms;
    }

    /// Seeks `(tenant_id, group_id)` cursor to `target_offset` for historical replay.
    /// Rejects offsets that have already been reclaimed by `compactAcknowledged` (`OffsetCompacted`)
    /// or offsets beyond `next_offset` (`InvalidOffset`).
    pub fn seekGroupOffset(*_, tenant_id: []const u8, group_id: []const u8, target_offset: u64, now_ms: i64): void! {
        if (tenant_id.len == 0) return error.EmptyTenantId;
        if (group_id.len == 0) return error.EmptyGroupId;

        const t_idx = _.findTenantIndex(tenant_id) orelse return error.TenantNotFound;
        let part = &_.tenants.items[t_idx];
        const g_idx = part.findGroupIndex(group_id) orelse return error.GroupNotFound;
        let grp = &part.groups.items[g_idx];

        if (target_offset == 0 or target_offset > part.next_offset) {
            return error.InvalidOffset;
        }
        if (target_offset < part.floor_offset) {
            return error.OffsetCompacted;
        }

        grp.read_offset = target_offset;
        if (grp.acked_offset >= target_offset) {
            grp.acked_offset = target_offset - 1;
        }
        grp.replayed_count += 1;
        grp.updated_at_ms = now_ms;
    }

    // ------------------------------------------------------------------------
    // 6.5 Safe Log Compaction (Minimum Acknowledged Offset Reclamation)
    // ------------------------------------------------------------------------

    /// Reclaims all events with `offset <= min_acked_offset` across every consumer group
    /// registered in `tenant_id`, freeing their heap buffers and advancing `floor_offset`.
    /// If the tenant has no consumer groups, no events are dropped so late subscribers can
    /// still consume from earliest (use `compactBeforeOffset` for explicit pruning).
    pub fn compactAcknowledged(*_, tenant_id: []const u8, now_ms: i64): CompactionReport! {
        if (tenant_id.len == 0) return error.EmptyTenantId;
        const t_idx = _.findTenantIndex(tenant_id) orelse return error.TenantNotFound;
        let part = &_.tenants.items[t_idx];

        const old_floor = part.floor_offset;
        if (part.groups.items.len == 0) {
            return CompactionReport {
                compacted_events: 0,
                freed_bytes: 0,
                old_floor_offset: old_floor,
                new_floor_offset: old_floor,
                min_acked_offset: 0,
                remaining_events: part.events.items.len,
                remaining_bytes: part.used_bytes,
            };
        }

        let min_acked: u64 = part.groups.items[0].acked_offset;
        let gi: usize = 1;
        while (gi < part.groups.items.len) {
            if (part.groups.items[gi].acked_offset < min_acked) {
                min_acked = part.groups.items[gi].acked_offset;
            }
            gi += 1;
        }

        return _.compactPartitionUpTo(part, min_acked, now_ms);
    }

    /// Explicitly compacts all events with `offset <= up_to_offset` in `tenant_id`.
    pub fn compactBeforeOffset(*_, tenant_id: []const u8, up_to_offset: u64, now_ms: i64): CompactionReport! {
        if (tenant_id.len == 0) return error.EmptyTenantId;
        const t_idx = _.findTenantIndex(tenant_id) orelse return error.TenantNotFound;
        let part = &_.tenants.items[t_idx];
        return _.compactPartitionUpTo(part, up_to_offset, now_ms);
    }

    fn compactPartitionUpTo(*_, part: *TenantPartition, up_to_offset: u64, now_ms: i64): CompactionReport {
        * = now_ms;
        const old_floor = part.floor_offset;
        if (up_to_offset == 0 or part.events.items.len == 0) {
            return CompactionReport {
                compacted_events: 0,
                freed_bytes: 0,
                old_floor_offset: old_floor,
                new_floor_offset: old_floor,
                min_acked_offset: up_to_offset,
                remaining_events: part.events.items.len,
                remaining_bytes: part.used_bytes,
            };
        }

        // Count prefix of events with offset <= up_to_offset
        let drop_cnt: usize = 0;
        let freed_bytes: usize = 0;
        while (drop_cnt < part.events.items.len and part.events.items[drop_cnt].offset <= up_to_offset) {
            freed_bytes += part.events.items[drop_cnt].approx_bytes;
            part.events.items[drop_cnt].deinit(_.alloc);
            drop_cnt += 1;
        }

        if (drop_cnt > 0) {
            const rem = part.events.items.len - drop_cnt;
            let k: usize = 0;
            while (k < rem) {
                part.events.items[k] = part.events.items[k + drop_cnt];
                k += 1;
            }
            part.events.len = rem;
            part.events.items = part.events.buf[0..rem];

            if (freed_bytes <= part.used_bytes) {
                part.used_bytes -= freed_bytes;
            } else {
                part.used_bytes = 0;
            }

            if (up_to_offset + 1 > part.floor_offset) {
                part.floor_offset = up_to_offset + 1;
            }

            // Clamp any group read_offset that lagged behind new floor
            let gi: usize = 0;
            while (gi < part.groups.items.len) {
                if (part.groups.items[gi].read_offset < part.floor_offset) {
                    part.groups.items[gi].read_offset = part.floor_offset;
                }
                gi += 1;
            }

            part.total_compacted_events += @as(u64, @intCast(drop_cnt));
            part.total_compacted_bytes += @as(u64, @intCast(freed_bytes));
        }

        return CompactionReport {
            compacted_events: drop_cnt,
            freed_bytes: freed_bytes,
            old_floor_offset: old_floor,
            new_floor_offset: part.floor_offset,
            min_acked_offset: up_to_offset,
            remaining_events: part.events.items.len,
            remaining_bytes: part.used_bytes,
        };
    }

    pub fn compactAllTenants(*_, now_ms: i64): CompactionReport {
        let total_events: usize = 0;
        let total_freed: usize = 0;
        let total_rem_events: usize = 0;
        let total_rem_bytes: usize = 0;

        let i: usize = 0;
        while (i < _.tenants.items.len) {
            let part = &_.tenants.items[i];
            if (part.groups.items.len > 0) {
                let min_acked = part.groups.items[0].acked_offset;
                let gi: usize = 1;
                while (gi < part.groups.items.len) {
                    if (part.groups.items[gi].acked_offset < min_acked) {
                        min_acked = part.groups.items[gi].acked_offset;
                    }
                    gi += 1;
                }
                const rep = _.compactPartitionUpTo(part, min_acked, now_ms);
                total_events += rep.compacted_events;
                total_freed += rep.freed_bytes;
            }
            total_rem_events += part.events.items.len;
            total_rem_bytes += part.used_bytes;
            i += 1;
        }

        return CompactionReport {
            compacted_events: total_events,
            freed_bytes: total_freed,
            old_floor_offset: 0,
            new_floor_offset: 0,
            min_acked_offset: 0,
            remaining_events: total_rem_events,
            remaining_bytes: total_rem_bytes,
        };
    }

    // ------------------------------------------------------------------------
    // 6.6 Dead-Letter Queue (DLQ) Isolation & Replay
    // ------------------------------------------------------------------------

    /// Moves a failed event (`event_seq`) from `(tenant_id, group_id)` into the tenant's
    /// Dead-Letter Queue, advancing the group's acknowledged offset past the poison pill
    /// so subsequent events are not head-of-line blocked. Returns the assigned `dlq_id`.
    pub fn nackToDlq(
        *_,
        tenant_id: []const u8,
        group_id: []const u8,
        event_seq: u64,
        reason: []const u8,
        now_ms: i64,
    ): u64! {
        if (tenant_id.len == 0) return error.EmptyTenantId;
        if (group_id.len == 0) return error.EmptyGroupId;

        const t_idx = _.findTenantIndex(tenant_id) orelse return error.TenantNotFound;
        let part = &_.tenants.items[t_idx];
        const g_idx = part.findGroupIndex(group_id) orelse return error.GroupNotFound;

        if (part.dlq.items.len >= part.quota.max_dlq) {
            return error.DlqCapacityExceeded;
        }

        const e_idx = part.findEventIndex(event_seq) orelse return error.EventNotFound;
        const ev = &part.events.items[e_idx];

        const gid_dup = dupSlice(_.alloc, group_id)?;
        errdefer { if (gid_dup.len > 0) unsafe { _.alloc.free(gid_dup); } }
        const top_dup = dupSlice(_.alloc, ev.topic)?;
        errdefer { if (top_dup.len > 0) unsafe { _.alloc.free(top_dup); } }
        const pay_dup = dupSlice(_.alloc, ev.payload)?;
        errdefer { if (pay_dup.len > 0) unsafe { _.alloc.free(pay_dup); } }
        const cid_dup = dupSlice(_.alloc, ev.correlation_id)?;
        errdefer { if (cid_dup.len > 0) unsafe { _.alloc.free(cid_dup); } }
        const ag_dup = dupSlice(_.alloc, ev.source_agent)?;
        errdefer { if (ag_dup.len > 0) unsafe { _.alloc.free(ag_dup); } }
        const rsn_dup = dupSlice(_.alloc, reason)?;
        errdefer { if (rsn_dup.len > 0) unsafe { _.alloc.free(rsn_dup); } }
        const hdrs_dup = cloneHeadersOwned(_.alloc, ev.headers)?;
        errdefer {
            let hi: usize = 0;
            while (hi < hdrs_dup.len) {
                hdrs_dup[hi].deinit(_.alloc);
                hi += 1;
            }
            if (hdrs_dup.len > 0) unsafe { _.alloc.free(hdrs_dup); }
        }

        const dlq_id = part.next_dlq_id;
        part.dlq.push(DeadLetterEntry {
            dlq_id: dlq_id,
            event_seq: ev.offset,
            group_id: gid_dup,
            topic: top_dup,
            payload: pay_dup,
            correlation_id: cid_dup,
            source_agent: ag_dup,
            priority: ev.priority,
            reason: rsn_dup,
            failed_at_ms: now_ms,
            retry_count: 0,
            replayed: false,
            replayed_event_seq: 0,
            headers: hdrs_dup,
        }) catch return error.OutOfMemory;

        part.next_dlq_id += 1;
        part.total_dlq_enqueued += 1;

        let grp = &part.groups.items[g_idx];
        grp.nacked_count += 1;
        if (ev.offset > grp.acked_offset) {
            grp.acked_offset = ev.offset;
        }
        if (grp.read_offset <= ev.offset) {
            grp.read_offset = ev.offset + 1;
        }
        grp.updated_at_ms = now_ms;

        return dlq_id;
    }

    pub fn listDeadLetters(
        alloc: std.mem.Allocator,
        tenant_id: []const u8,
        group_id_filter: []const u8,
        include_replayed: bool,
    ): DeadLetterList! {
        if (tenant_id.len == 0) return error.EmptyTenantId;
        const t_idx = _.findTenantIndex(tenant_id) orelse return error.TenantNotFound;
        const part = &_.tenants.items[t_idx];

        let count: usize = 0;
        let i: usize = 0;
        while (i < part.dlq.items.len) {
            const d = &part.dlq.items[i];
            const grp_ok = group_id_filter.len == 0 or std.mem.eql(u8, d.group_id, group_id_filter);
            const rep_ok = include_replayed or !d.replayed;
            if (grp_ok and rep_ok) count += 1;
            i += 1;
        }

        if (count == 0) {
            return DeadLetterList { alloc: alloc, items: &.{} };
        }

        let out = unsafe { alloc.alloc(DeadLetterView, count) } catch return error.OutOfMemory;
        let built: usize = 0;
        errdefer {
            let k: usize = 0;
            while (k < built) {
                out[k].deinit();
                k += 1;
            }
            unsafe { alloc.free(out); }
        }

        let di: usize = 0;
        while (di < part.dlq.items.len) {
            const d = &part.dlq.items[di];
            const grp_ok = group_id_filter.len == 0 or std.mem.eql(u8, d.group_id, group_id_filter);
            const rep_ok = include_replayed or !d.replayed;
            if (grp_ok and rep_ok) {
                out[built] = cloneDeadLetterView(alloc, part.tenant_id, d)?;
                built += 1;
            }
            di += 1;
        }

        return DeadLetterList { alloc: alloc, items: out };
    }

    /// Replays a dead-lettered event back onto the tenant's event log as a fresh monotonic
    /// event (preserving topic, payload, correlation_id, source_agent, priority, and headers,
    /// with `replay_of_dlq_id = dlq_id`). Returns the newly assigned `event_seq`.
    pub fn replayDeadLetter(*_, tenant_id: []const u8, dlq_id: u64, now_ms: i64): u64! {
        if (tenant_id.len == 0) return error.EmptyTenantId;
        const t_idx = _.findTenantIndex(tenant_id) orelse return error.TenantNotFound;
        let part = &_.tenants.items[t_idx];
        const d_idx = part.findDlqIndex(dlq_id) orelse return error.DlqNotFound;
        let dlq_entry = &part.dlq.items[d_idx];

        const approx = estimateEventBytesOwned(
            dlq_entry.topic.len,
            dlq_entry.payload.len,
            0,
            dlq_entry.correlation_id.len,
            dlq_entry.source_agent.len,
            dlq_entry.headers,
        );

        if (part.events.items.len >= part.quota.max_events) {
            part.total_backpressure_rejected += 1;
            return error.TenantQueueFull;
        }
        if (part.used_bytes + approx > part.quota.max_bytes) {
            part.total_backpressure_rejected += 1;
            return error.TenantMemoryExceeded;
        }

        const top_dup = dupSlice(_.alloc, dlq_entry.topic)?;
        errdefer { if (top_dup.len > 0) unsafe { _.alloc.free(top_dup); } }
        const pay_dup = dupSlice(_.alloc, dlq_entry.payload)?;
        errdefer { if (pay_dup.len > 0) unsafe { _.alloc.free(pay_dup); } }
        const cid_dup = dupSlice(_.alloc, dlq_entry.correlation_id)?;
        errdefer { if (cid_dup.len > 0) unsafe { _.alloc.free(cid_dup); } }
        const ag_dup = dupSlice(_.alloc, dlq_entry.source_agent)?;
        errdefer { if (ag_dup.len > 0) unsafe { _.alloc.free(ag_dup); } }
        const hdrs_dup = cloneHeadersOwned(_.alloc, dlq_entry.headers)?;
        errdefer {
            let hi: usize = 0;
            while (hi < hdrs_dup.len) {
                hdrs_dup[hi].deinit(_.alloc);
                hi += 1;
            }
            if (hdrs_dup.len > 0) unsafe { _.alloc.free(hdrs_dup); }
        }

        const seq = part.next_offset;
        const thash = computeTopicHash(dlq_entry.topic);

        part.events.push(StoredEvent {
            offset: seq,
            topic: top_dup,
            topic_hash: thash,
            payload: pay_dup,
            idempotency_key: &.{},
            correlation_id: cid_dup,
            source_agent: ag_dup,
            priority: dlq_entry.priority,
            timestamp_ms: now_ms,
            headers: hdrs_dup,
            replay_of_dlq_id: dlq_entry.dlq_id,
            approx_bytes: approx,
        }) catch return error.OutOfMemory;

        part.next_offset += 1;
        part.used_bytes += approx;
        part.total_published += 1;
        part.total_dlq_replayed += 1;

        dlq_entry.retry_count += 1;
        dlq_entry.replayed = true;
        dlq_entry.replayed_event_seq = seq;

        return seq;
    }

    pub fn purgeDeadLetters(*_, tenant_id: []const u8, only_replayed: bool): usize! {
        if (tenant_id.len == 0) return error.EmptyTenantId;
        const t_idx = _.findTenantIndex(tenant_id) orelse return error.TenantNotFound;
        let part = &_.tenants.items[t_idx];

        let purged: usize = 0;
        let i: usize = 0;
        while (i < part.dlq.items.len) {
            if (!only_replayed or part.dlq.items[i].replayed) {
                let removed = part.dlq.orderedRemove(i).?;
                removed.deinit(_.alloc);
                purged += 1;
            } else {
                i += 1;
            }
        }
        return purged;
    }

    // ------------------------------------------------------------------------
    // 6.7 Observability, Metrics & Production Markdown Status Report
    // ------------------------------------------------------------------------

    pub fn getTenantStats(alloc: std.mem.Allocator, tenant_id: []const u8): TenantStatsView! {
        if (tenant_id.len == 0) return error.EmptyTenantId;
        const t_idx = _.findTenantIndex(tenant_id) orelse return error.TenantNotFound;
        const part = &_.tenants.items[t_idx];

        const tid = dupSlice(alloc, part.tenant_id)?;
        return TenantStatsView {
            alloc: alloc,
            tenant_id: tid,
            queue_depth: part.events.items.len,
            max_events: part.quota.max_events,
            used_bytes: part.used_bytes,
            max_bytes: part.quota.max_bytes,
            floor_offset: part.floor_offset,
            next_offset: part.next_offset,
            group_count: part.groups.items.len,
            dlq_active_count: part.activeDlqCount(),
            dlq_total_count: part.dlq.items.len,
            idempotency_cached: part.idempotency_ring.items.len,
            total_published: part.total_published,
            total_deduplicated: part.total_deduplicated,
            total_backpressure_rejected: part.total_backpressure_rejected,
            total_compacted_events: part.total_compacted_events,
            total_compacted_bytes: part.total_compacted_bytes,
            total_dlq_enqueued: part.total_dlq_enqueued,
            total_dlq_replayed: part.total_dlq_replayed,
        };
    }

    pub fn getMetrics(): BusMetrics {
        let m = BusMetrics {
            tenant_count: _.tenants.items.len,
            total_queued_events: 0,
            total_used_bytes: 0,
            total_groups: 0,
            total_dlq_active: 0,
            total_dlq_entries: 0,
            total_published: 0,
            total_deduplicated: 0,
            total_backpressure_rejected: 0,
            total_compacted_events: 0,
            total_compacted_bytes: 0,
            total_dlq_enqueued: 0,
            total_dlq_replayed: 0,
        };

        let i: usize = 0;
        while (i < _.tenants.items.len) {
            const p = &_.tenants.items[i];
            m.total_queued_events += p.events.items.len;
            m.total_used_bytes += p.used_bytes;
            m.total_groups += p.groups.items.len;
            m.total_dlq_active += p.activeDlqCount();
            m.total_dlq_entries += p.dlq.items.len;
            m.total_published += p.total_published;
            m.total_deduplicated += p.total_deduplicated;
            m.total_backpressure_rejected += p.total_backpressure_rejected;
            m.total_compacted_events += p.total_compacted_events;
            m.total_compacted_bytes += p.total_compacted_bytes;
            m.total_dlq_enqueued += p.total_dlq_enqueued;
            m.total_dlq_replayed += p.total_dlq_replayed;
            i += 1;
        }
        return m;
    }

    pub fn renderMarkdownReport(alloc: std.mem.Allocator, title: []const u8): []u8! {
        let out = OwnedBytes.init(alloc);
        errdefer out.deinit();

        const heading = if (title.len > 0) title else "Agent Event Bus Status Report";
        const m = _.getMetrics();

        out.appendFmt(
            "# {s}\n\n" ++
                "- **Tenants**: {d}\n" ++
                "- **Queued Events**: {d} ({d} bytes)\n" ++
                "- **Consumer Groups**: {d}\n" ++
                "- **Published / Deduplicated / Backpressure Rejected**: {d} / {d} / {d}\n" ++
                "- **Compacted Events / Freed Bytes**: {d} / {d}\n" ++
                "- **Dead-Letter Queue (Active / Total / Replayed)**: {d} / {d} / {d}\n\n" ++
                "## Tenant Partitions\n\n" ++
                "| Tenant | Queue / Cap | Bytes / Cap | Floor..Next | Groups | DLQ (Active/Total) | Published | Compacted |\n" ++
                "| --- | --- | --- | --- | --- | --- | --- | --- |\n",
            .{
                heading,
                m.tenant_count,
                m.total_queued_events,
                m.total_used_bytes,
                m.total_groups,
                m.total_published,
                m.total_deduplicated,
                m.total_backpressure_rejected,
                m.total_compacted_events,
                m.total_compacted_bytes,
                m.total_dlq_active,
                m.total_dlq_entries,
                m.total_dlq_replayed,
            },
        ) catch return error.OutOfMemory;

        let ti: usize = 0;
        while (ti < _.tenants.items.len) {
            const p = &_.tenants.items[ti];
            out.appendFmt(
                "| `{s}` | {d}/{d} | {d}/{d} | {d}..{d} | {d} | {d}/{d} | {d} | {d} |\n",
                .{
                    p.tenant_id,
                    p.events.items.len,
                    p.quota.max_events,
                    p.used_bytes,
                    p.quota.max_bytes,
                    p.floor_offset,
                    p.next_offset,
                    p.groups.items.len,
                    p.activeDlqCount(),
                    p.dlq.items.len,
                    p.total_published,
                    p.total_compacted_events,
                },
            ) catch return error.OutOfMemory;
            ti += 1;
        }

        out.appendSlice("\n## Consumer Group Cursors\n\n| Tenant | Group | Patterns | Read | Acked | Lag | Delivered | Nacked |\n| --- | --- | --- | --- | --- | --- | --- | --- |\n") catch return error.OutOfMemory;

        ti = 0;
        while (ti < _.tenants.items.len) {
            const p = &_.tenants.items[ti];
            let gi: usize = 0;
            while (gi < p.groups.items.len) {
                const g = &p.groups.items[gi];
                let pat_buf = OwnedBytes.init(alloc);
                defer pat_buf.deinit();
                let pi: usize = 0;
                while (pi < g.patterns.items.len) {
                    if (pi > 0) pat_buf.appendSlice(", ") catch return error.OutOfMemory;
                    pat_buf.appendSlice(g.patterns.items[pi]) catch return error.OutOfMemory;
                    pi += 1;
                }
                out.appendFmt(
                    "| `{s}` | `{s}` | `{s}` | {d} | {d} | {d} | {d} | {d} |\n",
                    .{
                        p.tenant_id,
                        g.group_id,
                        pat_buf.items,
                        g.read_offset,
                        g.acked_offset,
                        p.countGroupLag(g),
                        g.delivered_count,
                        g.nacked_count,
                    },
                ) catch return error.OutOfMemory;
                gi += 1;
            }
            ti += 1;
        }

        return out.toOwnedSlice() catch return error.OutOfMemory;
    }

    // ------------------------------------------------------------------------
    // 6.8 RFC 8878 Zstd ("EVB1") Cold Archive & Lossless Restore
    // ------------------------------------------------------------------------

    fn serializeTenant(w: *BinWriter, part: *const TenantPartition): void! {
        w.writeBytes(part.tenant_id)?;
        w.writeU64Le(@as(u64, @intCast(part.quota.max_events)))?;
        w.writeU64Le(@as(u64, @intCast(part.quota.max_bytes)))?;
        w.writeU64Le(@as(u64, @intCast(part.quota.max_dlq)))?;
        w.writeU64Le(@as(u64, @intCast(part.quota.idempotency_window)))?;
        w.writeU64Le(part.next_offset)?;
        w.writeU64Le(part.floor_offset)?;
        w.writeU64Le(part.next_dlq_id)?;
        w.writeU64Le(part.total_published)?;
        w.writeU64Le(part.total_deduplicated)?;
        w.writeU64Le(part.total_backpressure_rejected)?;
        w.writeU64Le(part.total_compacted_events)?;
        w.writeU64Le(part.total_compacted_bytes)?;
        w.writeU64Le(part.total_dlq_enqueued)?;
        w.writeU64Le(part.total_dlq_replayed)?;

        // Events
        w.writeU32Le(@as(u32, @intCast(part.events.items.len)))?;
        let ei: usize = 0;
        while (ei < part.events.items.len) {
            const ev = &part.events.items[ei];
            w.writeU64Le(ev.offset)?;
            w.writeBytes(ev.topic)?;
            w.writeU64Le(ev.topic_hash)?;
            w.writeBytes(ev.payload)?;
            w.writeBytes(ev.idempotency_key)?;
            w.writeBytes(ev.correlation_id)?;
            w.writeBytes(ev.source_agent)?;
            w.writeU8(@intFromEnum(ev.priority))?;
            w.writeI64Le(ev.timestamp_ms)?;
            w.writeU64Le(ev.replay_of_dlq_id)?;
            w.writeHeaders(ev.headers)?;
            ei += 1;
        }

        // Idempotency ring
        w.writeU32Le(@as(u32, @intCast(part.idempotency_ring.items.len)))?;
        let ii: usize = 0;
        while (ii < part.idempotency_ring.items.len) {
            const idm = &part.idempotency_ring.items[ii];
            w.writeBytes(idm.key)?;
            w.writeU64Le(idm.event_seq)?;
            w.writeU64Le(idm.topic_hash)?;
            w.writeU64Le(@as(u64, @intCast(idm.stored_bytes)))?;
            w.writeI64Le(idm.timestamp_ms)?;
            ii += 1;
        }

        // Consumer groups
        w.writeU32Le(@as(u32, @intCast(part.groups.items.len)))?;
        let gi: usize = 0;
        while (gi < part.groups.items.len) {
            const grp = &part.groups.items[gi];
            w.writeBytes(grp.group_id)?;
            w.writeBytes(grp.description)?;
            w.writeU32Le(@as(u32, @intCast(grp.patterns.items.len)))?;
            let pi: usize = 0;
            while (pi < grp.patterns.items.len) {
                w.writeBytes(grp.patterns.items[pi])?;
                pi += 1;
            }
            w.writeU64Le(grp.read_offset)?;
            w.writeU64Le(grp.acked_offset)?;
            w.writeU64Le(grp.delivered_count)?;
            w.writeU64Le(grp.acked_count)?;
            w.writeU64Le(grp.nacked_count)?;
            w.writeU64Le(grp.replayed_count)?;
            w.writeI64Le(grp.created_at_ms)?;
            w.writeI64Le(grp.updated_at_ms)?;
            gi += 1;
        }

        // Dead-letter queue
        w.writeU32Le(@as(u32, @intCast(part.dlq.items.len)))?;
        let di: usize = 0;
        while (di < part.dlq.items.len) {
            const d = &part.dlq.items[di];
            w.writeU64Le(d.dlq_id)?;
            w.writeU64Le(d.event_seq)?;
            w.writeBytes(d.group_id)?;
            w.writeBytes(d.topic)?;
            w.writeBytes(d.payload)?;
            w.writeBytes(d.correlation_id)?;
            w.writeBytes(d.source_agent)?;
            w.writeU8(@intFromEnum(d.priority))?;
            w.writeBytes(d.reason)?;
            w.writeI64Le(d.failed_at_ms)?;
            w.writeU32Le(d.retry_count)?;
            w.writeBool(d.replayed)?;
            w.writeU64Le(d.replayed_event_seq)?;
            w.writeHeaders(d.headers)?;
            di += 1;
        }
    }

    fn exportFilteredInternal(alloc: std.mem.Allocator, tenant_filter: ([]const u8)?, level: i32): []u8! {
        if (level < 1 or level > 19) return error.InvalidConfig;

        let matched_idx: usize? = null;
        if (tf := tenant_filter) {
            if (tf.len == 0) return error.EmptyTenantId;
            matched_idx = _.findTenantIndex(tf) orelse return error.TenantNotFound;
        }

        let w = BinWriter.init(alloc);
        defer w.deinit();

        const t_cnt: u32 = if (matched_idx != null) 1 else @as(u32, @intCast(_.tenants.items.len));
        w.writeU32Le(t_cnt)?;

        if (idx := matched_idx) {
            _.serializeTenant(&w, &_.tenants.items[idx])?;
        } else {
            let i: usize = 0;
            while (i < _.tenants.items.len) {
                _.serializeTenant(&w, &_.tenants.items[i])?;
                i += 1;
            }
        }

        const raw = w.buf.items;
        if (raw.len > _.config.max_archive_bytes) return error.ArchiveTooLarge;

        const compressed = zstdCompressWithLevel(alloc, raw, level, true) catch return error.ZstdError;
        defer unsafe { alloc.free(compressed); }

        const total_len = EVB_HEADER_SIZE + compressed.len;
        if (total_len > _.config.max_archive_bytes) return error.ArchiveTooLarge;

        let out = unsafe { alloc.alloc(u8, total_len) } catch return error.OutOfMemory;
        @memcpy(out[0..4], EVB_MAGIC);
        out[4] = EVB_VERSION;
        out[5] = EVB_FLAG_ZSTD;
        out[6] = 0;
        out[7] = 0;
        std.mem.writeInt(u32, out[8..12][0..4], @as(u32, @intCast(raw.len)), .little);
        std.mem.writeInt(u32, out[12..16][0..4], @as(u32, @intCast(compressed.len)), .little);
        std.mem.writeInt(u32, out[16..20][0..4], t_cnt, .little);
        std.mem.writeInt(u64, out[20..28][0..8], computeFnv1a64(raw), .little);
        std.mem.writeInt(u64, out[28..36][0..8], computeFnv1a64(compressed), .little);
        @memcpy(out[EVB_HEADER_SIZE..], compressed);

        return out;
    }

    pub fn exportArchive(alloc: std.mem.Allocator): []u8! {
        return _.exportFilteredInternal(alloc, null, _.config.default_zstd_level);
    }

    pub fn exportArchiveWithLevel(alloc: std.mem.Allocator, level: i32): []u8! {
        return _.exportFilteredInternal(alloc, null, level);
    }

    pub fn exportTenantArchive(alloc: std.mem.Allocator, tenant_id: []const u8): []u8! {
        return _.exportFilteredInternal(alloc, tenant_id, _.config.default_zstd_level);
    }

    pub fn exportTenantArchiveWithLevel(alloc: std.mem.Allocator, tenant_id: []const u8, level: i32): []u8! {
        return _.exportFilteredInternal(alloc, tenant_id, level);
    }

    fn deserializeTenant(*_, r: *BinReader): TenantPartition! {
        const tid = r.readBytesDup(_.alloc)?;
        errdefer { if (tid.len > 0) unsafe { _.alloc.free(tid); } }
        if (tid.len == 0) return error.CorruptArchive;

        const q_max_events = @as(usize, @intCast(r.readU64Le()?));
        const q_max_bytes = @as(usize, @intCast(r.readU64Le()?));
        const q_max_dlq = @as(usize, @intCast(r.readU64Le()?));
        const q_idem_win = @as(usize, @intCast(r.readU64Le()?));
        const quota = TenantQuota {
            max_events: q_max_events,
            max_bytes: q_max_bytes,
            max_dlq: q_max_dlq,
            idempotency_window: q_idem_win,
        };
        quota.validate() catch return error.CorruptArchive;

        const next_offset = r.readU64Le()?;
        const floor_offset = r.readU64Le()?;
        const next_dlq_id = r.readU64Le()?;
        if (next_offset == 0 or floor_offset == 0 or next_dlq_id == 0) return error.CorruptArchive;

        const total_published = r.readU64Le()?;
        const total_deduplicated = r.readU64Le()?;
        const total_bp_rejected = r.readU64Le()?;
        const total_compacted_events = r.readU64Le()?;
        const total_compacted_bytes = r.readU64Le()?;
        const total_dlq_enqueued = r.readU64Le()?;
        const total_dlq_replayed = r.readU64Le()?;

        // Events
        const ev_cnt = @as(usize, r.readU32Le()?);
        if (ev_cnt > quota.max_events) return error.CorruptArchive;
        let events = ManagedVec<StoredEvent>.init(_.alloc);
        errdefer {
            let k: usize = 0;
            while (k < events.items.len) {
                events.items[k].deinit(_.alloc);
                k += 1;
            }
            events.deinit();
        }

        let used_bytes: usize = 0;
        let ei: usize = 0;
        while (ei < ev_cnt) {
            const offset = r.readU64Le()?;
            const topic = r.readBytesDup(_.alloc)?;
            errdefer { if (topic.len > 0) unsafe { _.alloc.free(topic); } }
            validateTopic(topic) catch return error.CorruptArchive;
            const thash = r.readU64Le()?;
            const payload = r.readBytesDup(_.alloc)?;
            errdefer { if (payload.len > 0) unsafe { _.alloc.free(payload); } }
            const idem = r.readBytesDup(_.alloc)?;
            errdefer { if (idem.len > 0) unsafe { _.alloc.free(idem); } }
            const corr = r.readBytesDup(_.alloc)?;
            errdefer { if (corr.len > 0) unsafe { _.alloc.free(corr); } }
            const ag = r.readBytesDup(_.alloc)?;
            errdefer { if (ag.len > 0) unsafe { _.alloc.free(ag); } }
            const prio = EventPriority.fromU8(r.readU8()?)?;
            const ts = r.readI64Le()?;
            const replay_dlq = r.readU64Le()?;
            const hdrs = r.readHeadersDup(_.alloc, _.config.max_headers_per_event)?;
            errdefer {
                let hk: usize = 0;
                while (hk < hdrs.len) {
                    hdrs[hk].deinit(_.alloc);
                    hk += 1;
                }
                if (hdrs.len > 0) unsafe { _.alloc.free(hdrs); }
            }

            const approx = estimateEventBytesOwned(topic.len, payload.len, idem.len, corr.len, ag.len, hdrs);
            events.push(StoredEvent {
                offset: offset,
                topic: topic,
                topic_hash: thash,
                payload: payload,
                idempotency_key: idem,
                correlation_id: corr,
                source_agent: ag,
                priority: prio,
                timestamp_ms: ts,
                headers: hdrs,
                replay_of_dlq_id: replay_dlq,
                approx_bytes: approx,
            }) catch return error.OutOfMemory;
            used_bytes += approx;
            ei += 1;
        }

        // Idempotency ring
        const idem_cnt = @as(usize, r.readU32Le()?);
        if (idem_cnt > quota.idempotency_window) return error.CorruptArchive;
        let idem_ring = ManagedVec<IdempotencyEntry>.init(_.alloc);
        errdefer {
            let k: usize = 0;
            while (k < idem_ring.items.len) {
                idem_ring.items[k].deinit(_.alloc);
                k += 1;
            }
            idem_ring.deinit();
        }

        let ii: usize = 0;
        while (ii < idem_cnt) {
            const key = r.readBytesDup(_.alloc)?;
            errdefer { if (key.len > 0) unsafe { _.alloc.free(key); } }
            const eseq = r.readU64Le()?;
            const thash = r.readU64Le()?;
            const sbytes = @as(usize, @intCast(r.readU64Le()?));
            const ts = r.readI64Le()?;
            idem_ring.push(IdempotencyEntry {
                key: key,
                event_seq: eseq,
                topic_hash: thash,
                stored_bytes: sbytes,
                timestamp_ms: ts,
            }) catch return error.OutOfMemory;
            ii += 1;
        }

        // Consumer groups
        const grp_cnt = @as(usize, r.readU32Le()?);
        if (grp_cnt > _.config.max_groups_per_tenant) return error.CorruptArchive;
        let groups = ManagedVec<ConsumerGroup>.init(_.alloc);
        errdefer {
            let k: usize = 0;
            while (k < groups.items.len) {
                groups.items[k].deinit(_.alloc);
                k += 1;
            }
            groups.deinit();
        }

        let gi: usize = 0;
        while (gi < grp_cnt) {
            const gid = r.readBytesDup(_.alloc)?;
            errdefer { if (gid.len > 0) unsafe { _.alloc.free(gid); } }
            if (gid.len == 0) return error.CorruptArchive;
            const desc = r.readBytesDup(_.alloc)?;
            errdefer { if (desc.len > 0) unsafe { _.alloc.free(desc); } }

            const pat_cnt = @as(usize, r.readU32Le()?);
            if (pat_cnt == 0 or pat_cnt > _.config.max_patterns_per_group) return error.CorruptArchive;
            let pats = ManagedVec<[]u8>.init(_.alloc);
            errdefer {
                let pk: usize = 0;
                while (pk < pats.items.len) {
                    unsafe { _.alloc.free(pats.items[pk]); }
                    pk += 1;
                }
                pats.deinit();
            }
            let pi: usize = 0;
            while (pi < pat_cnt) {
                const pat = r.readBytesDup(_.alloc)?;
                errdefer { if (pat.len > 0) unsafe { _.alloc.free(pat); } }
                validateTopicPattern(pat) catch return error.CorruptArchive;
                pats.push(pat) catch return error.OutOfMemory;
                pi += 1;
            }

            const read_off = r.readU64Le()?;
            const ack_off = r.readU64Le()?;
            const deliv = r.readU64Le()?;
            const acked = r.readU64Le()?;
            const nacked = r.readU64Le()?;
            const replayed = r.readU64Le()?;
            const c_ms = r.readI64Le()?;
            const u_ms = r.readI64Le()?;

            groups.push(ConsumerGroup {
                group_id: gid,
                description: desc,
                patterns: pats,
                read_offset: read_off,
                acked_offset: ack_off,
                delivered_count: deliv,
                acked_count: acked,
                nacked_count: nacked,
                replayed_count: replayed,
                created_at_ms: c_ms,
                updated_at_ms: u_ms,
            }) catch return error.OutOfMemory;
            gi += 1;
        }

        // Dead-letter queue
        const dlq_cnt = @as(usize, r.readU32Le()?);
        if (dlq_cnt > quota.max_dlq) return error.CorruptArchive;
        let dlq = ManagedVec<DeadLetterEntry>.init(_.alloc);
        errdefer {
            let k: usize = 0;
            while (k < dlq.items.len) {
                dlq.items[k].deinit(_.alloc);
                k += 1;
            }
            dlq.deinit();
        }

        let di: usize = 0;
        while (di < dlq_cnt) {
            const did = r.readU64Le()?;
            const eseq = r.readU64Le()?;
            const gid = r.readBytesDup(_.alloc)?;
            errdefer { if (gid.len > 0) unsafe { _.alloc.free(gid); } }
            const top = r.readBytesDup(_.alloc)?;
            errdefer { if (top.len > 0) unsafe { _.alloc.free(top); } }
            validateTopic(top) catch return error.CorruptArchive;
            const pay = r.readBytesDup(_.alloc)?;
            errdefer { if (pay.len > 0) unsafe { _.alloc.free(pay); } }
            const cid = r.readBytesDup(_.alloc)?;
            errdefer { if (cid.len > 0) unsafe { _.alloc.free(cid); } }
            const ag = r.readBytesDup(_.alloc)?;
            errdefer { if (ag.len > 0) unsafe { _.alloc.free(ag); } }
            const prio = EventPriority.fromU8(r.readU8()?)?;
            const rsn = r.readBytesDup(_.alloc)?;
            errdefer { if (rsn.len > 0) unsafe { _.alloc.free(rsn); } }
            const fms = r.readI64Le()?;
            const rcnt = r.readU32Le()?;
            const rep = r.readBool()?;
            const rep_seq = r.readU64Le()?;
            const hdrs = r.readHeadersDup(_.alloc, _.config.max_headers_per_event)?;
            errdefer {
                let hk: usize = 0;
                while (hk < hdrs.len) {
                    hdrs[hk].deinit(_.alloc);
                    hk += 1;
                }
                if (hdrs.len > 0) unsafe { _.alloc.free(hdrs); }
            }

            dlq.push(DeadLetterEntry {
                dlq_id: did,
                event_seq: eseq,
                group_id: gid,
                topic: top,
                payload: pay,
                correlation_id: cid,
                source_agent: ag,
                priority: prio,
                reason: rsn,
                failed_at_ms: fms,
                retry_count: rcnt,
                replayed: rep,
                replayed_event_seq: rep_seq,
                headers: hdrs,
            }) catch return error.OutOfMemory;
            di += 1;
        }

        return TenantPartition {
            tenant_id: tid,
            quota: quota,
            next_offset: next_offset,
            floor_offset: floor_offset,
            next_dlq_id: next_dlq_id,
            used_bytes: used_bytes,
            events: events,
            idempotency_ring: idem_ring,
            groups: groups,
            dlq: dlq,
            total_published: total_published,
            total_deduplicated: total_deduplicated,
            total_backpressure_rejected: total_bp_rejected,
            total_compacted_events: total_compacted_events,
            total_compacted_bytes: total_compacted_bytes,
            total_dlq_enqueued: total_dlq_enqueued,
            total_dlq_replayed: total_dlq_replayed,
        };
    }

    /// Atomically imports a `"EVB1"` Zstd archive, verifying both compressed and decompressed
    /// FNV-1a64 checksums before replacing hub state. Existing state is untouched on any error.
    pub fn importArchive(*_, archive: []const u8): ArchiveImportReport! {
        if (archive.len > _.config.max_archive_bytes) return error.ArchiveTooLarge;
        const hdr = inspectArchiveHeader(archive)?;
        if (@as(usize, hdr.raw_len) > _.config.max_archive_bytes) return error.ArchiveTooLarge;

        const comp_payload = archive[EVB_HEADER_SIZE..];
        const raw = zstdDecompress(_.alloc, comp_payload, _.config.max_archive_bytes) catch return error.ZstdError;
        defer unsafe { _.alloc.free(raw); }

        if (raw.len != @as(usize, hdr.raw_len)) return error.CorruptArchive;
        if (computeFnv1a64(raw) != hdr.raw_fnv64) return error.ChecksumMismatch;

        let reader = BinReader.init(raw);
        const tenant_cnt = @as(usize, reader.readU32Le()?);
        if (tenant_cnt != @as(usize, hdr.tenant_count) or tenant_cnt > _.config.max_tenants) {
            return error.CorruptArchive;
        }

        let staged_tenants = ManagedVec<TenantPartition>.init(_.alloc);
        errdefer {
            let k: usize = 0;
            while (k < staged_tenants.items.len) {
                staged_tenants.items[k].deinit(_.alloc);
                k += 1;
            }
            staged_tenants.deinit();
        }

        let total_events: usize = 0;
        let total_groups: usize = 0;
        let total_dlq: usize = 0;
        let total_idem: usize = 0;

        let ti: usize = 0;
        while (ti < tenant_cnt) {
            let part = _.deserializeTenant(&reader)?;
            errdefer part.deinit(_.alloc);

            // Reject duplicate tenant IDs in archive
            let dup_check: usize = 0;
            while (dup_check < staged_tenants.items.len) {
                if (std.mem.eql(u8, staged_tenants.items[dup_check].tenant_id, part.tenant_id)) {
                    return error.CorruptArchive;
                }
                dup_check += 1;
            }

            total_events += part.events.items.len;
            total_groups += part.groups.items.len;
            total_dlq += part.dlq.items.len;
            total_idem += part.idempotency_ring.items.len;

            staged_tenants.push(part) catch return error.OutOfMemory;
            ti += 1;
        }

        if (reader.pos != raw.len) return error.CorruptArchive;

        // Atomic swap: free existing tenants and adopt staged tenants
        let old_i: usize = 0;
        while (old_i < _.tenants.items.len) {
            _.tenants.items[old_i].deinit(_.alloc);
            old_i += 1;
        }
        _.tenants.deinit();
        _.tenants = staged_tenants;

        return ArchiveImportReport {
            tenants_restored: tenant_cnt,
            events_restored: total_events,
            groups_restored: total_groups,
            dlq_entries_restored: total_dlq,
            idempotency_entries_restored: total_idem,
            raw_bytes: hdr.raw_len,
            compressed_bytes: hdr.compressed_len,
        };
    }
}
