// Type definitions for CP

import { zstdCompressWithLevel, zstdDecompress } from "cap:pack";
export error EventBusError { OutOfMemory, InvalidConfig, EmptyTenantId, EmptyGroupId, EmptyTopic, InvalidTopic, InvalidTopicPattern, PayloadTooLarge, TooManyHeaders, EmptyHeaderKey, TenantNotFound, TenantCapacityExceeded, TenantQueueFull, TenantMemoryExceeded, GroupAlreadyExists, GroupNotFound, GroupCapacityExceeded, PatternCapacityExceeded, DuplicatePattern, EmptyPatterns, InvalidOffset, OffsetCompacted, EventNotFound, DlqNotFound, DlqCapacityExceeded, InvalidLimit, ArchiveTooSmall, ArchiveTooLarge, InvalidArchiveMagic, UnsupportedArchiveVersion, UnsupportedArchiveFlags, ChecksumMismatch, CorruptArchive, ZstdError }

export enum EventPriority {
    Low = 0,
    Normal = 1,
    High = 2,
    Critical = 3
}

export enum DeliveryStatus {
    Pending = 0,
    Delivered = 1,
    Acknowledged = 2,
    DeadLettered = 3,
    Replayed = 4
}

export class EventBusConfig {
    max_tenants: usize,
    default_max_events_per_tenant: usize,
    default_max_bytes_per_tenant: usize,
    max_groups_per_tenant: usize,
    max_patterns_per_group: usize,
    default_idempotency_window: usize,
    default_max_dlq_per_tenant: usize,
    max_payload_bytes: usize,
    max_headers_per_event: usize,
    default_zstd_level: i32,
    max_archive_bytes: usize,
    fn validate(): !void;
}

export class TenantQuota {
    max_events: usize,
    max_bytes: usize,
    max_dlq: usize,
    idempotency_window: usize,
    fn validate(): !void;
}

export class EventHeader {
    key: &[]u8,
    value: &[]u8,
}

export class PublishInput {
    tenant_id: &[]u8,
    topic: &[]u8,
    payload: &[]u8,
    idempotency_key: &[]u8,
    correlation_id: &[]u8,
    source_agent: &[]u8,
    priority: EventPriority,
    headers: &[]EventHeader,
    timestamp_ms: i64,
}

export class PublishReceipt {
    event_seq: u64,
    topic_hash: u64,
    deduplicated: bool,
    stored_bytes: usize,
    tenant_queue_depth: usize,
    tenant_used_bytes: usize,
}

export class GroupSubscribeInput {
    tenant_id: &[]u8,
    group_id: &[]u8,
    patterns: &[]&[]u8,
    start_from_earliest: bool,
    description: &[]u8,
    now_ms: i64,
}

export class EventHeaderOwned {
    key: []u8,
    value: []u8,
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class EventRecordView {
    alloc: std.mem.Allocator,
    event_seq: u64,
    tenant_id: []u8,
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
    fn deinit(_: auto);
    fn __cp_deinit(_: &mut EventRecordView);
}

export class EventRecordList {
    alloc: std.mem.Allocator,
    items: []EventRecordView,
    fn len(): usize;
    fn deinit(_: auto);
    fn __cp_deinit(_: &mut EventRecordList);
}

export class DeadLetterView {
    alloc: std.mem.Allocator,
    dlq_id: u64,
    event_seq: u64,
    tenant_id: []u8,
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
    fn deinit(_: auto);
    fn __cp_deinit(_: &mut DeadLetterView);
}

export class DeadLetterList {
    alloc: std.mem.Allocator,
    items: []DeadLetterView,
    fn len(): usize;
    fn deinit(_: auto);
    fn __cp_deinit(_: &mut DeadLetterList);
}

export class GroupCursorView {
    alloc: std.mem.Allocator,
    group_id: []u8,
    description: []u8,
    patterns: [][]u8,
    read_offset: u64,
    acked_offset: u64,
    lag_events: u64,
    delivered_count: u64,
    acked_count: u64,
    nacked_count: u64,
    replayed_count: u64,
    created_at_ms: i64,
    updated_at_ms: i64,
    fn deinit(_: auto);
    fn __cp_deinit(_: &mut GroupCursorView);
}

export class GroupCursorList {
    alloc: std.mem.Allocator,
    items: []GroupCursorView,
    fn len(): usize;
    fn deinit(_: auto);
    fn __cp_deinit(_: &mut GroupCursorList);
}

export class CompactionReport {
    compacted_events: usize,
    freed_bytes: usize,
    old_floor_offset: u64,
    new_floor_offset: u64,
    min_acked_offset: u64,
    remaining_events: usize,
    remaining_bytes: usize,
}

export class TenantStatsView {
    alloc: std.mem.Allocator,
    tenant_id: []u8,
    queue_depth: usize,
    max_events: usize,
    used_bytes: usize,
    max_bytes: usize,
    floor_offset: u64,
    next_offset: u64,
    group_count: usize,
    dlq_active_count: usize,
    dlq_total_count: usize,
    idempotency_cached: usize,
    total_published: u64,
    total_deduplicated: u64,
    total_backpressure_rejected: u64,
    total_compacted_events: u64,
    total_compacted_bytes: u64,
    total_dlq_enqueued: u64,
    total_dlq_replayed: u64,
    fn deinit(_: auto);
    fn __cp_deinit(_: &mut TenantStatsView);
}

export class BusMetrics {
    tenant_count: usize,
    total_queued_events: usize,
    total_used_bytes: usize,
    total_groups: usize,
    total_dlq_active: usize,
    total_dlq_entries: usize,
    total_published: u64,
    total_deduplicated: u64,
    total_backpressure_rejected: u64,
    total_compacted_events: u64,
    total_compacted_bytes: u64,
    total_dlq_enqueued: u64,
    total_dlq_replayed: u64,
}

export class ArchiveHeader {
    version: u8,
    flags: u8,
    raw_len: u32,
    compressed_len: u32,
    tenant_count: u32,
    raw_fnv64: u64,
    compressed_fnv64: u64,
    fn compressionRatioBps(): u32;
}

export class ArchiveImportReport {
    tenants_restored: usize,
    events_restored: usize,
    groups_restored: usize,
    dlq_entries_restored: usize,
    idempotency_entries_restored: usize,
    raw_bytes: u32,
    compressed_bytes: u32,
}

export fn computeFnv1a64(data: &[]u8): u64;
export fn computeTopicHash(topic: &[]u8): u64;
export fn isAllowedTopicChar(c: u8): bool;
export fn validateTopic(topic: &[]u8): !void;
export fn validateTopicPattern(pattern: &[]u8): !void;
export fn splitSegments(input: &[]u8, out_buf: &mut [MAX_TOPIC_SEGMENTS]&[]u8): usize;
export fn matchSegmentsValidated(pattern: &[]u8, topic: &[]u8): bool;
export fn matchTopicPattern(pattern: &[]u8, topic: &[]u8): !bool;
export class StoredEvent {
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
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class IdempotencyEntry {
    key: []u8,
    event_seq: u64,
    topic_hash: u64,
    stored_bytes: usize,
    timestamp_ms: i64,
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class ConsumerGroup {
    group_id: []u8,
    description: []u8,
    patterns: std.ArrayListUnmanaged([]u8),
    read_offset: u64,
    acked_offset: u64,
    delivered_count: u64,
    acked_count: u64,
    nacked_count: u64,
    replayed_count: u64,
    created_at_ms: i64,
    updated_at_ms: i64,
    fn matchesTopic(topic: &[]u8): bool;
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class DeadLetterEntry {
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
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class TenantPartition {
    tenant_id: []u8,
    quota: TenantQuota,
    next_offset: u64,
    floor_offset: u64,
    next_dlq_id: u64,
    used_bytes: usize,
    events: std.ArrayListUnmanaged(StoredEvent),
    idempotency_ring: std.ArrayListUnmanaged(IdempotencyEntry),
    groups: std.ArrayListUnmanaged(ConsumerGroup),
    dlq: std.ArrayListUnmanaged(DeadLetterEntry),
    total_published: u64,
    total_deduplicated: u64,
    total_backpressure_rejected: u64,
    total_compacted_events: u64,
    total_compacted_bytes: u64,
    total_dlq_enqueued: u64,
    total_dlq_replayed: u64,
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn findGroupIndex(group_id: &[]u8): usize?;
    fn findEventIndex(event_seq: u64): usize?;
    fn findDlqIndex(dlq_id: u64): usize?;
    fn findIdempotencyIndex(key: &[]u8): usize?;
    fn activeDlqCount(): usize;
    fn countGroupLag(grp: &ConsumerGroup): u64;
}

export fn dupSlice(alloc: std.mem.Allocator, src: &[]u8): ![]u8;
export fn cloneHeadersInput(alloc: std.mem.Allocator, src: &[]EventHeader): ![]EventHeaderOwned;
export fn cloneHeadersOwned(alloc: std.mem.Allocator, src: &[]EventHeaderOwned): ![]EventHeaderOwned;
export fn estimateEventBytes(topic_len: usize, payload_len: usize, idem_len: usize, corr_len: usize, agent_len: usize, headers: &[]EventHeader): usize;
export fn estimateEventBytesOwned(topic_len: usize, payload_len: usize, idem_len: usize, corr_len: usize, agent_len: usize, headers: &[]EventHeaderOwned): usize;
export fn cloneEventView(alloc: std.mem.Allocator, tenant_id: &[]u8, ev: &StoredEvent): !EventRecordView;
export fn cloneDeadLetterView(alloc: std.mem.Allocator, tenant_id: &[]u8, entry: &DeadLetterEntry): !DeadLetterView;
export class BinWriter {
    alloc: std.mem.Allocator,
    buf: std.ArrayListUnmanaged(u8),
    fn init(alloc: std.mem.Allocator): BinWriter;
    fn deinit(_: auto);
    fn writeU8(_: auto, v: u8): !void;
    fn writeBool(_: auto, v: bool): !void;
    fn writeU32Le(_: auto, v: u32): !void;
    fn writeU64Le(_: auto, v: u64): !void;
    fn writeI64Le(_: auto, v: i64): !void;
    fn writeBytes(_: auto, data: &[]u8): !void;
    fn writeHeaders(_: auto, headers: &[]EventHeaderOwned): !void;
}

export class BinReader {
    data: &[]u8,
    pos: usize,
    fn init(data: &[]u8): BinReader;
    fn readU8(_: auto): !u8;
    fn readBool(_: auto): !bool;
    fn readU32Le(_: auto): !u32;
    fn readU64Le(_: auto): !u64;
    fn readI64Le(_: auto): !i64;
    fn readBytesDup(_: auto, alloc: std.mem.Allocator): ![]u8;
    fn readHeadersDup(_: auto, alloc: std.mem.Allocator, max_headers: usize): ![]EventHeaderOwned;
}

export fn inspectArchiveHeader(archive: &[]u8): !ArchiveHeader;
export class EventBusHub {
    alloc: std.mem.Allocator,
    config: EventBusConfig,
    tenants: std.ArrayListUnmanaged(TenantPartition),
    deinitialized: bool,
    fn init(alloc: std.mem.Allocator): !EventBusHub;
    fn initWithConfig(alloc: std.mem.Allocator, config: EventBusConfig): !EventBusHub;
    fn deinit(_: auto);
    fn __cp_deinit(_: &mut EventBusHub);
    fn findTenantIndex(tenant_id: &[]u8): usize?;
    fn hasTenant(tenant_id: &[]u8): bool;
    fn tenantCount(): usize;
    fn ensureTenantIndex(_: auto, tenant_id: &[]u8): !usize;
    fn ensureTenant(_: auto, tenant_id: &[]u8): !void;
    fn setTenantQuota(_: auto, tenant_id: &[]u8, quota: TenantQuota): !void;
    fn removeTenant(_: auto, tenant_id: &[]u8): !void;
    fn recordIdempotency(_: auto, part: &mut TenantPartition, key: &[]u8, seq: u64, topic_hash: u64, stored_bytes: usize, ts: i64): !void;
    fn publish(_: auto, input: PublishInput): !PublishReceipt;
    fn peekTenantEvent(alloc: std.mem.Allocator, tenant_id: &[]u8, event_seq: u64): !EventRecordView;
    fn subscribeGroup(_: auto, input: GroupSubscribeInput): !void;
    fn addGroupPattern(_: auto, tenant_id: &[]u8, group_id: &[]u8, pattern: &[]u8, now_ms: i64): !void;
    fn removeGroupPattern(_: auto, tenant_id: &[]u8, group_id: &[]u8, pattern: &[]u8, now_ms: i64): !bool;
    fn unsubscribeGroup(_: auto, tenant_id: &[]u8, group_id: &[]u8): !void;
    fn hasGroup(tenant_id: &[]u8, group_id: &[]u8): bool;
    fn listGroups(alloc: std.mem.Allocator, tenant_id: &[]u8): !GroupCursorList;
    fn pollGroup(_: auto, alloc: std.mem.Allocator, tenant_id: &[]u8, group_id: &[]u8, max_events: usize, now_ms: i64): !EventRecordList;
    fn ackGroup(_: auto, tenant_id: &[]u8, group_id: &[]u8, offset: u64, now_ms: i64): !void;
    fn seekGroupOffset(_: auto, tenant_id: &[]u8, group_id: &[]u8, target_offset: u64, now_ms: i64): !void;
    fn compactAcknowledged(_: auto, tenant_id: &[]u8, now_ms: i64): !CompactionReport;
    fn compactBeforeOffset(_: auto, tenant_id: &[]u8, up_to_offset: u64, now_ms: i64): !CompactionReport;
    fn compactPartitionUpTo(_: auto, part: &mut TenantPartition, up_to_offset: u64, now_ms: i64): CompactionReport;
    fn compactAllTenants(_: auto, now_ms: i64): CompactionReport;
    fn nackToDlq(_: auto, tenant_id: &[]u8, group_id: &[]u8, event_seq: u64, reason: &[]u8, now_ms: i64): !u64;
    fn listDeadLetters(alloc: std.mem.Allocator, tenant_id: &[]u8, group_id_filter: &[]u8, include_replayed: bool): !DeadLetterList;
    fn replayDeadLetter(_: auto, tenant_id: &[]u8, dlq_id: u64, now_ms: i64): !u64;
    fn purgeDeadLetters(_: auto, tenant_id: &[]u8, only_replayed: bool): !usize;
    fn getTenantStats(alloc: std.mem.Allocator, tenant_id: &[]u8): !TenantStatsView;
    fn getMetrics(): BusMetrics;
    fn renderMarkdownReport(alloc: std.mem.Allocator, title: &[]u8): ![]u8;
    fn serializeTenant(w: &mut BinWriter, part: &TenantPartition): !void;
    fn exportFilteredInternal(alloc: std.mem.Allocator, tenant_filter: (&[]u8)?, level: i32): ![]u8;
    fn exportArchive(alloc: std.mem.Allocator): ![]u8;
    fn exportArchiveWithLevel(alloc: std.mem.Allocator, level: i32): ![]u8;
    fn exportTenantArchive(alloc: std.mem.Allocator, tenant_id: &[]u8): ![]u8;
    fn exportTenantArchiveWithLevel(alloc: std.mem.Allocator, tenant_id: &[]u8, level: i32): ![]u8;
    fn deserializeTenant(_: auto, r: &mut BinReader): !TenantPartition;
    fn importArchive(_: auto, archive: &[]u8): !ArchiveImportReport;
}

