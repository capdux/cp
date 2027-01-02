// Type definitions for CP

import { zstdCompressWithLevel, zstdDecompress } from "cap:pack";
import { OwnedBytes, ManagedVec, ManagedStringMap } from "cap:col";
export error TelemetryError { OutOfMemory, EmptyTenantId, EmptyTraceId, EmptySpanId, EmptySpanName, EmptyRuleId, InvalidCapacity, InvalidZstdLevel, InvalidTimeWindow, InvalidAlertRule, TenantNotFound, TraceNotFound, RuleNotFound, CompressionFailed, DecompressionFailed, InvalidArchive, UnsupportedArchiveVersion, ChecksumMismatch, TenantMismatch }

export enum SpanKind {
    GatewayIngress,
    LlmCall,
    ToolExec,
    RagRetrieve,
    HarnessNode,
    CacheLookup
}

export enum SpanStatus {
    Ok,
    Error,
    Timeout
}

export enum AlertSeverity {
    Warning,
    Critical
}

export enum AlertMetric {
    ErrorRateBps,
    P99LatencyMs,
    WindowCostMicros
}

export class SpanInput {
    tenant_id: &[]u8,
    trace_id: &[]u8,
    span_id: &[]u8,
    parent_span_id: &[]u8,
    kind: SpanKind,
    name: &[]u8,
    start_ms: u64,
    duration_ms: u64,
    ttft_ms: u64,
    input_tokens: u64,
    output_tokens: u64,
    cost_micros: u64,
    status: SpanStatus,
    error_msg: &[]u8,
}

export class SpanRecord {
    seq: u64,
    tenant_id: []u8,
    trace_id: []u8,
    span_id: []u8,
    parent_span_id: []u8,
    kind: SpanKind,
    name: []u8,
    start_ms: u64,
    duration_ms: u64,
    ttft_ms: u64,
    input_tokens: u64,
    output_tokens: u64,
    cost_micros: u64,
    status: SpanStatus,
    error_msg: []u8,
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn clone(out_alloc: std.mem.Allocator): !SpanRecord;
}

export class SpanList {
    items: []SpanRecord,
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class SlaQuery {
    kind_filter: SpanKind?,
    from_ms: u64,
    to_ms: u64,
}

export class TenantSlaReport {
    total_spans: usize,
    ok_spans: usize,
    error_spans: usize,
    timeout_spans: usize,
    error_rate_bps: u32,
    p50_ms: u64,
    p95_ms: u64,
    p99_ms: u64,
    min_ms: u64,
    max_ms: u64,
    avg_ttft_ms: u64,
    total_input_tokens: u64,
    total_output_tokens: u64,
    total_tokens: u64,
    total_cost_micros: u64,
}

export class AlertRule {
    rule_id: &[]u8,
    tenant_id: &[]u8,
    kind_filter: SpanKind?,
    severity: AlertSeverity,
    max_error_rate_bps: u32?,
    max_p99_ms: u64?,
    max_window_cost_micros: u64?,
    min_sample_count: usize,
    enabled: bool,
}

export class AlertEvent {
    rule_id: []u8,
    tenant_id: []u8,
    severity: AlertSeverity,
    metric: AlertMetric,
    threshold_value: u64,
    actual_value: u64,
    sample_count: usize,
    message: []u8,
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class AlertEventList {
    items: []AlertEvent,
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class TelemetryHubConfig {
    max_spans_per_tenant: usize,
    zstd_level: i32,
    max_archive_bytes: usize,
}

export class TenantTelemetryStats {
    retained_spans: usize,
    capacity: usize,
    total_recorded: u64,
    evicted_spans: u64,
    rule_count: usize,
}

export class ArchiveHeader {
    version: u8,
    flags: u8,
    raw_size: u32,
    compressed_size: u32,
    span_count: u32,
    raw_fnv1a: u64,
    compressed_fnv1a: u64,
    fn compressionRatioBps(): u32;
}

export class RestoreReport {
    spans_restored: usize,
    rules_restored: usize,
    raw_size: usize,
    compressed_size: usize,
    compression_ratio_bps: u32,
}

export fn fnv1a64(data: &[]u8): u64;
export fn freeSlice(alloc: std.mem.Allocator, s: []u8);
export fn dupSlice(alloc: std.mem.Allocator, src: &[]u8): ![]u8;
export fn siftDownU64(arr: []u64, start: usize, end_idx: usize);
export fn sortU64Asc(arr: []u64);
export fn percentileNearestRank(sorted: &[]u64, p: u64): u64;
export class BinWriter {
    alloc: std.mem.Allocator,
    buf: OwnedBytes,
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

export fn appendJsonEscaped(buf: &mut OwnedBytes, s: &[]u8): !void;
export fn appendU64Str(buf: &mut OwnedBytes, v: u64): !void;
export fn appendOtlpStringAttr(buf: &mut OwnedBytes, key: &[]u8, val: &[]u8, comma: bool): !void;
export fn appendOtlpIntAttr(buf: &mut OwnedBytes, key: &[]u8, val: u64, comma: bool): !void;
export fn inspectArchiveHeader(archive: &[]u8): !ArchiveHeader;
export class StoredAlertRule {
    rule_id: []u8,
    tenant_id: []u8,
    kind_filter: SpanKind?,
    severity: AlertSeverity,
    max_error_rate_bps: u32?,
    max_p99_ms: u64?,
    max_window_cost_micros: u64?,
    min_sample_count: usize,
    enabled: bool,
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn fromInput(alloc: std.mem.Allocator, rule: AlertRule): !StoredAlertRule;
}

export class TenantTelemetryBucket {
    tenant_id: []u8,
    slots: ManagedVec<SpanRecord>,
    head: usize,
    cap: usize,
    next_seq: u64,
    total_recorded: u64,
    evicted_spans: u64,
    rules: ManagedVec<StoredAlertRule>,
    fn init(alloc: std.mem.Allocator, tenant_id: &[]u8, cap: usize): !TenantTelemetryBucket;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn len(): usize;
    fn slotIndexAt(chronological_pos: usize): usize;
    fn pushSpan(_: auto, alloc: std.mem.Allocator, rec: SpanRecord): !void;
    fn upsertRule(_: auto, alloc: std.mem.Allocator, stored: StoredAlertRule): !void;
    fn removeRule(_: auto, alloc: std.mem.Allocator, rule_id: &[]u8): bool;
}

export fn spanComesBefore(a: &SpanRecord, b: &SpanRecord): bool;
export fn findSpanById(spans: &[]&SpanRecord, span_id: &[]u8): usize?;
export fn appendSubtreePreOrder(alloc: std.mem.Allocator, candidates: &[]&SpanRecord, visited: []bool, out_order: &mut ManagedVec<usize>, node_idx: usize): !void;
export fn buildOrderedTraceIndices(alloc: std.mem.Allocator, candidates: &[]&SpanRecord): !ManagedVec<usize>;
export class TelemetryHub {
    alloc: std.mem.Allocator,
    max_spans_per_tenant: usize,
    zstd_level: i32,
    max_archive_bytes: usize,
    tenants: ManagedVec<TenantTelemetryBucket>,
    tenant_index: ManagedStringMap<usize>,
    global_rules: ManagedVec<StoredAlertRule>,
    fn init(alloc: std.mem.Allocator): TelemetryHub;
    fn initWithConfig(alloc: std.mem.Allocator, cfg: TelemetryHubConfig): !TelemetryHub;
    fn __cp_deinit(_: &mut TelemetryHub);
    fn deinit(_: auto);
    fn getOrCreateTenantIndex(_: auto, tenant_id: &[]u8): !usize;
    fn tenantCount(): usize;
    fn getTenantStats(tenant_id: &[]u8): !TenantTelemetryStats;
    fn deleteTenant(_: auto, tenant_id: &[]u8): !bool;
    fn recordSpan(_: auto, input: SpanInput): !u64;
    fn getTraceSpans(tenant_id: &[]u8, trace_id: &[]u8, out_alloc: std.mem.Allocator): !SpanList;
    fn computeTenantSla(tenant_id: &[]u8, query: SlaQuery): !TenantSlaReport;
    fn upsertAlertRule(_: auto, rule: AlertRule): !void;
    fn removeAlertRule(_: auto, tenant_id: &[]u8, rule_id: &[]u8): !bool;
    fn emitAlertEvent(events: &mut ManagedVec<AlertEvent>, out_alloc: std.mem.Allocator, rule: &StoredAlertRule, tenant_id: &[]u8, metric: AlertMetric, threshold_val: u64, actual_val: u64, sample_count: usize): !void;
    fn evaluateRuleList(tenant_id: &[]u8, rules: &[]StoredAlertRule, from_ms: u64, to_ms: u64, events: &mut ManagedVec<AlertEvent>, out_alloc: std.mem.Allocator): !void;
    fn evaluateAlerts(tenant_id: &[]u8, from_ms: u64, to_ms: u64, out_alloc: std.mem.Allocator): !AlertEventList;
    fn exportTraceOtlpJson(tenant_id: &[]u8, trace_id: &[]u8, out_alloc: std.mem.Allocator): ![]u8;
    fn exportTenantArchive(tenant_id: &[]u8, out_alloc: std.mem.Allocator): ![]u8;
    fn importTenantArchive(_: auto, expected_tenant_id: &[]u8, archive: &[]u8): !RestoreReport;
}

export fn buildTraceRollup(spans: &[]SpanRecord): TraceRollup;
export { TraceRollup, TraceRollupBuilder } from "./rollup.cp";
export * from "./otelGenAi.cp";
