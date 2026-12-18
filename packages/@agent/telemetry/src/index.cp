// @agent/telemetry — Pure-CP, zero-FFI multi-tenant AI agent telemetry hub
// with distributed Trace/Span trees, bounded per-tenant ring buffers, exact P50/P95/P99
// latency percentiles, multi-dimensional SLA alert rule engine, OTLP-compatible JSON
// export, and RFC 8878 Zstd ("TEL1") lossless tenant archive/restore.
//
// Architecture:
//   1. Multi-Tenant Distributed Trace/Span Tree (`TelemetryHub` / `SpanRecord`):
//      - Strictly isolated by `tenant_id`, storing rich spans across the AI agent
//        execution lifecycle (`GatewayIngress`, `LlmCall`, `ToolExec`, `RagRetrieve`,
//        `HarnessNode`, `CacheLookup`) with token, TTFT, cost, and status telemetry.
//      - Bounded per-tenant ring buffer (`max_spans_per_tenant`) prevents unbounded
//        memory growth while preserving chronological ordering and eviction counters.
//      - Deterministic pre-order call-tree reconstruction (`getTraceSpans`).
//   2. Exact Latency Percentiles & Windowed SLA Engine (`computeTenantSla`):
//      - Filters by `tenant_id`, optional `SpanKind`, and time window `[from_ms, to_ms]`.
//      - Computes exact nearest-rank P50/P95/P99 via in-place O(N log N) heapsort,
//        error rate in basis points (`error_rate_bps`), average TTFT, token sums,
//        and total cost in micro-dollars.
//   3. SLA Alert Rule Engine (`AlertRule` / `AlertSeverity` / `evaluateAlerts`):
//      - Supports both global (`tenant_id == ""`) and per-tenant threshold rules
//        (`max_error_rate_bps`, `max_p99_ms`, `max_window_cost_micros`, `min_sample_count`).
//      - Emits structured `AlertEvent` records (`Warning` / `Critical`) when thresholds
//        are breached and remains silent when sample count is below `min_sample_count`.
//   4. OTLP-Compatible JSON Export & RFC 8878 Zstd ("TEL1") Archiving:
//      - `exportTraceOtlpJson` produces OTLP/JSON (`resourceSpans -> scopeSpans -> spans`)
//        ready for Grafana Tempo / Jaeger / OpenTelemetry Collector.
//      - `exportTenantArchive` / `importTenantArchive` / `inspectArchiveHeader` wrap a
//        36-byte `"TEL1"` dual FNV-1a self-verifying frame compressed via `cap:pack`,
//        losslessly restoring spans and tenant alert rules across hub instances.
//
// Zero external C/FFI deps, deterministic `~init()` / `deinit()` RAII.

const std = @import("std");
import { zstdCompressWithLevel, zstdDecompress } from "cap:pack";
import { TraceRollup, TraceRollupBuilder } from "./rollup.cp";

pub const TEL_MAGIC: []const u8 = "TEL1";
pub const TEL_VERSION: u8 = 1;
pub const TEL_HEADER_SIZE: usize = 36;
pub const TEL_FLAG_ZSTD: u8 = 1;

pub const GLOBAL_TENANT_ID: []const u8 = "";

pub const DEFAULT_MAX_SPANS_PER_TENANT: usize = 4096;
pub const DEFAULT_ZSTD_LEVEL: i32 = 3;
pub const DEFAULT_MAX_ARCHIVE_BYTES: usize = 32 * 1024 * 1024;
pub const BPS_SCALE: u32 = 10000;

const FNV_OFFSET_BASIS: u64 = 0xcbf29ce484222325;
const FNV_PRIME: u64 = 0x100000001b3;

pub err TelemetryError {
    OutOfMemory,
    EmptyTenantId,
    EmptyTraceId,
    EmptySpanId,
    EmptySpanName,
    EmptyRuleId,
    InvalidCapacity,
    InvalidZstdLevel,
    InvalidTimeWindow,
    InvalidAlertRule,
    TenantNotFound,
    TraceNotFound,
    RuleNotFound,
    CompressionFailed,
    DecompressionFailed,
    InvalidArchive,
    UnsupportedArchiveVersion,
    ChecksumMismatch,
    TenantMismatch,
}

// ============================================================================
// 1. Public Enums & Data Contracts
// ============================================================================

pub enum SpanKind {
    GatewayIngress,
    LlmCall,
    ToolExec,
    RagRetrieve,
    HarnessNode,
    CacheLookup,

    pub fn toU8(): u8 {
        return switch (_) {
            .GatewayIngress => 0,
            .LlmCall => 1,
            .ToolExec => 2,
            .RagRetrieve => 3,
            .HarnessNode => 4,
            .CacheLookup => 5,
        };
    }

    pub static fn fromU8(v: u8): SpanKind! {
        return switch (v) {
            0 => .GatewayIngress,
            1 => .LlmCall,
            2 => .ToolExec,
            3 => .RagRetrieve,
            4 => .HarnessNode,
            5 => .CacheLookup,
            else => TelemetryError.InvalidArchive,
        };
    }

    pub fn toString(): []const u8 {
        return switch (_) {
            .GatewayIngress => "gateway_ingress",
            .LlmCall => "llm_call",
            .ToolExec => "tool_exec",
            .RagRetrieve => "rag_retrieve",
            .HarnessNode => "harness_node",
            .CacheLookup => "cache_lookup",
        };
    }

    pub fn otlpKindCode(): u8 {
        // OTLP SpanKind: 1=INTERNAL, 2=SERVER, 3=CLIENT
        return switch (_) {
            .GatewayIngress => 2,
            .LlmCall => 3,
            .ToolExec => 3,
            .RagRetrieve => 3,
            .HarnessNode => 1,
            .CacheLookup => 1,
        };
    }
}

pub enum SpanStatus {
    Ok,
    Error,
    Timeout,

    pub fn toU8(): u8 {
        return switch (_) {
            .Ok => 0,
            .Error => 1,
            .Timeout => 2,
        };
    }

    pub static fn fromU8(v: u8): SpanStatus! {
        return switch (v) {
            0 => .Ok,
            1 => .Error,
            2 => .Timeout,
            else => TelemetryError.InvalidArchive,
        };
    }

    pub fn toString(): []const u8 {
        return switch (_) {
            .Ok => "ok",
            .Error => "error",
            .Timeout => "timeout",
        };
    }

    pub fn otlpStatusCode(): u8 {
        // OTLP StatusCode: 1=OK, 2=ERROR
        return switch (_) {
            .Ok => 1,
            .Error => 2,
            .Timeout => 2,
        };
    }
}

pub enum AlertSeverity {
    Warning,
    Critical,

    pub fn toU8(): u8 {
        return switch (_) {
            .Warning => 0,
            .Critical => 1,
        };
    }

    pub static fn fromU8(v: u8): AlertSeverity! {
        return switch (v) {
            0 => .Warning,
            1 => .Critical,
            else => TelemetryError.InvalidArchive,
        };
    }

    pub fn toString(): []const u8 {
        return switch (_) {
            .Warning => "warning",
            .Critical => "critical",
        };
    }
}

pub enum AlertMetric {
    ErrorRateBps,
    P99LatencyMs,
    WindowCostMicros,

    pub fn toString(): []const u8 {
        return switch (_) {
            .ErrorRateBps => "error_rate_bps",
            .P99LatencyMs => "p99_ms",
            .WindowCostMicros => "window_cost_micros",
        };
    }
}

pub struct SpanInput {
    pub tenant_id: []const u8,
    pub trace_id: []const u8,
    pub span_id: []const u8,
    pub parent_span_id: []const u8 = "",
    pub kind: SpanKind,
    pub name: []const u8,
    pub start_ms: u64,
    pub duration_ms: u64,
    pub ttft_ms: u64 = 0,
    pub input_tokens: u64 = 0,
    pub output_tokens: u64 = 0,
    pub cost_micros: u64 = 0,
    pub status: SpanStatus = .Ok,
    pub error_msg: []const u8 = "",
}

pub struct SpanRecord {
    pub seq: u64,
    pub tenant_id: []u8,
    pub trace_id: []u8,
    pub span_id: []u8,
    pub parent_span_id: []u8,
    pub kind: SpanKind,
    pub name: []u8,
    pub start_ms: u64,
    pub duration_ms: u64,
    pub ttft_ms: u64,
    pub input_tokens: u64,
    pub output_tokens: u64,
    pub cost_micros: u64,
    pub status: SpanStatus,
    pub error_msg: []u8,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.tenant_id.len > 0) alloc.free(_.tenant_id);
        if (_.trace_id.len > 0) alloc.free(_.trace_id);
        if (_.span_id.len > 0) alloc.free(_.span_id);
        if (_.parent_span_id.len > 0) alloc.free(_.parent_span_id);
        if (_.name.len > 0) alloc.free(_.name);
        if (_.error_msg.len > 0) alloc.free(_.error_msg);
        _.tenant_id = &.{};
        _.trace_id = &.{};
        _.span_id = &.{};
        _.parent_span_id = &.{};
        _.name = &.{};
        _.error_msg = &.{};
    }

    pub fn clone(out_alloc: std.mem.Allocator): SpanRecord! {
        const tid = dupSlice(out_alloc, _.tenant_id)?;
        errdefer if (tid.len > 0) out_alloc.free(tid);
        const tr = dupSlice(out_alloc, _.trace_id)?;
        errdefer if (tr.len > 0) out_alloc.free(tr);
        const sp = dupSlice(out_alloc, _.span_id)?;
        errdefer if (sp.len > 0) out_alloc.free(sp);
        const psp = dupSlice(out_alloc, _.parent_span_id)?;
        errdefer if (psp.len > 0) out_alloc.free(psp);
        const nm = dupSlice(out_alloc, _.name)?;
        errdefer if (nm.len > 0) out_alloc.free(nm);
        const em = dupSlice(out_alloc, _.error_msg)?;

        return SpanRecord {
            seq: _.seq,
            tenant_id: tid,
            trace_id: tr,
            span_id: sp,
            parent_span_id: psp,
            kind: _.kind,
            name: nm,
            start_ms: _.start_ms,
            duration_ms: _.duration_ms,
            ttft_ms: _.ttft_ms,
            input_tokens: _.input_tokens,
            output_tokens: _.output_tokens,
            cost_micros: _.cost_micros,
            status: _.status,
            error_msg: em,
        };
    }
}

pub struct SpanList {
    pub items: []SpanRecord,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        let i: usize = 0;
        while (i < _.items.len) {
            _.items[i].deinit(alloc);
            i += 1;
        }
        if (_.items.len > 0) alloc.free(_.items);
        _.items = &.{};
    }
}

pub struct SlaQuery {
    pub kind_filter: SpanKind? = null,
    pub from_ms: u64 = 0,
    pub to_ms: u64 = 0,
}

pub struct TenantSlaReport {
    pub total_spans: usize,
    pub ok_spans: usize,
    pub error_spans: usize,
    pub timeout_spans: usize,
    pub error_rate_bps: u32,
    pub p50_ms: u64,
    pub p95_ms: u64,
    pub p99_ms: u64,
    pub min_ms: u64,
    pub max_ms: u64,
    pub avg_ttft_ms: u64,
    pub total_input_tokens: u64,
    pub total_output_tokens: u64,
    pub total_tokens: u64,
    pub total_cost_micros: u64,
}

pub struct AlertRule {
    pub rule_id: []const u8,
    pub tenant_id: []const u8 = "",
    pub kind_filter: SpanKind? = null,
    pub severity: AlertSeverity = .Warning,
    pub max_error_rate_bps: u32? = null,
    pub max_p99_ms: u64? = null,
    pub max_window_cost_micros: u64? = null,
    pub min_sample_count: usize = 1,
    pub enabled: bool = true,
}

pub struct AlertEvent {
    pub rule_id: []u8,
    pub tenant_id: []u8,
    pub severity: AlertSeverity,
    pub metric: AlertMetric,
    pub threshold_value: u64,
    pub actual_value: u64,
    pub sample_count: usize,
    pub message: []u8,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.rule_id.len > 0) alloc.free(_.rule_id);
        if (_.tenant_id.len > 0) alloc.free(_.tenant_id);
        if (_.message.len > 0) alloc.free(_.message);
        _.rule_id = &.{};
        _.tenant_id = &.{};
        _.message = &.{};
    }
}

pub struct AlertEventList {
    pub items: []AlertEvent,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        let i: usize = 0;
        while (i < _.items.len) {
            _.items[i].deinit(alloc);
            i += 1;
        }
        if (_.items.len > 0) alloc.free(_.items);
        _.items = &.{};
    }
}

pub struct TelemetryHubConfig {
    pub max_spans_per_tenant: usize = DEFAULT_MAX_SPANS_PER_TENANT,
    pub zstd_level: i32 = DEFAULT_ZSTD_LEVEL,
    pub max_archive_bytes: usize = DEFAULT_MAX_ARCHIVE_BYTES,
}

pub struct TenantTelemetryStats {
    pub retained_spans: usize,
    pub capacity: usize,
    pub total_recorded: u64,
    pub evicted_spans: u64,
    pub rule_count: usize,
}

pub struct ArchiveHeader {
    pub version: u8,
    pub flags: u8,
    pub raw_size: u32,
    pub compressed_size: u32,
    pub span_count: u32,
    pub raw_fnv1a: u64,
    pub compressed_fnv1a: u64,

    pub fn compressionRatioBps(): u32 {
        if (_.raw_size == 0) return 0;
        const saved: i64 = (_.raw_size as i64) - (_.compressed_size as i64);
        if (saved <= 0) return 0;
        return (((saved as u64) * (BPS_SCALE as u64)) / (_.raw_size as u64)) as u32;
    }
}

pub struct RestoreReport {
    pub spans_restored: usize,
    pub rules_restored: usize,
    pub raw_size: usize,
    pub compressed_size: usize,
    pub compression_ratio_bps: u32,
}

// ============================================================================
// 2. Internal Utilities (FNV-1a, Memory Helpers, Heapsort, Binary & JSON Codec)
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

fn dupSlice(alloc: std.mem.Allocator, src: []const u8): []u8! {
    if (src.len == 0) return &.{};
    const buf = alloc.alloc(u8, src.len) catch return TelemetryError.OutOfMemory;
    @memcpy(buf, src);
    return buf;
}

fn siftDownU64(arr: []u64, start: usize, end_idx: usize) {
    let root = start;
    while (root * 2 + 1 <= end_idx) {
        const child = root * 2 + 1;
        let swap_idx = root;
        if (arr[swap_idx] < arr[child]) {
            swap_idx = child;
        }
        if (child + 1 <= end_idx && arr[swap_idx] < arr[child + 1]) {
            swap_idx = child + 1;
        }
        if (swap_idx == root) return;
        const tmp = arr[root];
        arr[root] = arr[swap_idx];
        arr[swap_idx] = tmp;
        root = swap_idx;
    }
}

fn sortU64Asc(arr: []u64) {
    if (arr.len < 2) return;
    let start: usize = (arr.len - 2) / 2;
    while (true) {
        siftDownU64(arr, start, arr.len - 1);
        if (start == 0) break;
        start -= 1;
    }
    let end_idx: usize = arr.len - 1;
    while (end_idx > 0) {
        const tmp = arr[end_idx];
        arr[end_idx] = arr[0];
        arr[0] = tmp;
        end_idx -= 1;
        siftDownU64(arr, 0, end_idx);
    }
}

fn percentileNearestRank(sorted: []const u64, p: u64): u64 {
    if (sorted.len == 0) return 0;
    const n: u64 = sorted.len as u64;
    const rank: u64 = (n * p + 99) / 100;
    const idx: usize = if (rank == 0)
        0
    else if (rank > n)
        sorted.len - 1
    else
        (rank - 1) as usize;
    return sorted[idx];
}

struct BinWriter {
    alloc: std.mem.Allocator,
    buf: std.ArrayListUnmanaged(u8),

    static fn init(alloc: std.mem.Allocator): BinWriter {
        return BinWriter {
            alloc: alloc,
            buf: .empty,
        };
    }

    fn deinit(*_) {
        _.buf.deinit(_.alloc);
        _.buf = .empty;
    }

    fn writeU8(*_, v: u8): void! {
        _.buf.append(_.alloc, v) catch return TelemetryError.OutOfMemory;
    }

    fn writeU32(*_, v: u32): void! {
        let tmp: [4]u8 = undefined;
        std.mem.writeInt(u32, &tmp, v, .little);
        _.buf.appendSlice(_.alloc, &tmp) catch return TelemetryError.OutOfMemory;
    }

    fn writeU64(*_, v: u64): void! {
        let tmp: [8]u8 = undefined;
        std.mem.writeInt(u64, &tmp, v, .little);
        _.buf.appendSlice(_.alloc, &tmp) catch return TelemetryError.OutOfMemory;
    }

    fn writeSlice(*_, s: []const u8): void! {
        _.writeU32(s.len as u32)?;
        if (s.len > 0) {
            _.buf.appendSlice(_.alloc, s) catch return TelemetryError.OutOfMemory;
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
        if (_.pos + 1 > _.data.len) return TelemetryError.InvalidArchive;
        const v = _.data[_.pos];
        _.pos += 1;
        return v;
    }

    fn readU32(*_): u32! {
        if (_.pos + 4 > _.data.len) return TelemetryError.InvalidArchive;
        const v = std.mem.readInt(u32, _.data[_.pos .. _.pos + 4][0..4], .little);
        _.pos += 4;
        return v;
    }

    fn readU64(*_): u64! {
        if (_.pos + 8 > _.data.len) return TelemetryError.InvalidArchive;
        const v = std.mem.readInt(u64, _.data[_.pos .. _.pos + 8][0..8], .little);
        _.pos += 8;
        return v;
    }

    fn readSlice(*_): []const u8! {
        const len = (_.readU32()?) as usize;
        if (_.pos + len > _.data.len) return TelemetryError.InvalidArchive;
        const s = _.data[_.pos .. _.pos + len];
        _.pos += len;
        return s;
    }
}

fn appendJsonEscaped(buf: *std.ArrayListUnmanaged(u8), alloc: std.mem.Allocator, s: []const u8): void! {
    buf.append(alloc, '"') catch return TelemetryError.OutOfMemory;
    let i: usize = 0;
    while (i < s.len) {
        const c = s[i];
        if (c == '"') {
            buf.appendSlice(alloc, "\\\"") catch return TelemetryError.OutOfMemory;
        } else if (c == '\\') {
            buf.appendSlice(alloc, "\\\\") catch return TelemetryError.OutOfMemory;
        } else if (c == '\n') {
            buf.appendSlice(alloc, "\\n") catch return TelemetryError.OutOfMemory;
        } else if (c == '\r') {
            buf.appendSlice(alloc, "\\r") catch return TelemetryError.OutOfMemory;
        } else if (c == '\t') {
            buf.appendSlice(alloc, "\\t") catch return TelemetryError.OutOfMemory;
        } else if (c < 0x20) {
            let esc: [6]u8 = undefined;
            const hex = "0123456789abcdef";
            esc[0] = '\\';
            esc[1] = 'u';
            esc[2] = '0';
            esc[3] = '0';
            esc[4] = hex[(c >> 4) & 0x0f];
            esc[5] = hex[c & 0x0f];
            buf.appendSlice(alloc, &esc) catch return TelemetryError.OutOfMemory;
        } else {
            buf.append(alloc, c) catch return TelemetryError.OutOfMemory;
        }
        i += 1;
    }
    buf.append(alloc, '"') catch return TelemetryError.OutOfMemory;
}

fn appendU64Str(buf: *std.ArrayListUnmanaged(u8), alloc: std.mem.Allocator, v: u64): void! {
    let tmp: [24]u8 = undefined;
    const s = std.fmt.bufPrint(&tmp, "{d}", .{v}) catch return TelemetryError.OutOfMemory;
    buf.appendSlice(alloc, s) catch return TelemetryError.OutOfMemory;
}

fn appendOtlpStringAttr(
    buf: *std.ArrayListUnmanaged(u8),
    alloc: std.mem.Allocator,
    key: []const u8,
    val: []const u8,
    comma: bool,
): void! {
    if (comma) {
        buf.append(alloc, ',') catch return TelemetryError.OutOfMemory;
    }
    buf.appendSlice(alloc, "{\"key\":") catch return TelemetryError.OutOfMemory;
    appendJsonEscaped(buf, alloc, key)?;
    buf.appendSlice(alloc, ",\"value\":{\"stringValue\":") catch return TelemetryError.OutOfMemory;
    appendJsonEscaped(buf, alloc, val)?;
    buf.appendSlice(alloc, "}}") catch return TelemetryError.OutOfMemory;
}

fn appendOtlpIntAttr(
    buf: *std.ArrayListUnmanaged(u8),
    alloc: std.mem.Allocator,
    key: []const u8,
    val: u64,
    comma: bool,
): void! {
    if (comma) {
        buf.append(alloc, ',') catch return TelemetryError.OutOfMemory;
    }
    buf.appendSlice(alloc, "{\"key\":") catch return TelemetryError.OutOfMemory;
    appendJsonEscaped(buf, alloc, key)?;
    buf.appendSlice(alloc, ",\"value\":{\"intValue\":\"") catch return TelemetryError.OutOfMemory;
    appendU64Str(buf, alloc, val)?;
    buf.appendSlice(alloc, "\"}}") catch return TelemetryError.OutOfMemory;
}

// ============================================================================
// 3. RFC 8878 Zstd ("TEL1") Archive Header Inspection
// ============================================================================

pub fn inspectArchiveHeader(archive: []const u8): ArchiveHeader! {
    if (archive.len < TEL_HEADER_SIZE) return TelemetryError.InvalidArchive;
    if (!std.mem.eql(u8, archive[0..4], TEL_MAGIC)) return TelemetryError.InvalidArchive;

    const version = archive[4];
    if (version != TEL_VERSION) return TelemetryError.UnsupportedArchiveVersion;

    const flags = archive[5];
    if ((flags & TEL_FLAG_ZSTD) == 0) return TelemetryError.InvalidArchive;

    const raw_size = std.mem.readInt(u32, archive[8..12], .little);
    const compressed_size = std.mem.readInt(u32, archive[12..16], .little);
    const span_count = std.mem.readInt(u32, archive[16..20], .little);
    const raw_fnv1a = std.mem.readInt(u64, archive[20..28], .little);
    const compressed_fnv1a = std.mem.readInt(u64, archive[28..36], .little);

    if (archive.len != TEL_HEADER_SIZE + (compressed_size as usize)) {
        return TelemetryError.InvalidArchive;
    }

    const payload = archive[TEL_HEADER_SIZE..];
    if (fnv1a64(payload) != compressed_fnv1a) {
        return TelemetryError.ChecksumMismatch;
    }

    return ArchiveHeader {
        version: version,
        flags: flags,
        raw_size: raw_size,
        compressed_size: compressed_size,
        span_count: span_count,
        raw_fnv1a: raw_fnv1a,
        compressed_fnv1a: compressed_fnv1a,
    };
}

// ============================================================================
// 4. Internal Storage Structures (StoredAlertRule & TenantTelemetryBucket)
// ============================================================================

struct StoredAlertRule {
    rule_id: []u8,
    tenant_id: []u8,
    kind_filter: SpanKind?,
    severity: AlertSeverity,
    max_error_rate_bps: u32?,
    max_p99_ms: u64?,
    max_window_cost_micros: u64?,
    min_sample_count: usize,
    enabled: bool,

    fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.rule_id.len > 0) alloc.free(_.rule_id);
        if (_.tenant_id.len > 0) alloc.free(_.tenant_id);
        _.rule_id = &.{};
        _.tenant_id = &.{};
    }

    static fn fromInput(alloc: std.mem.Allocator, rule: AlertRule): StoredAlertRule! {
        if (rule.rule_id.len == 0) return TelemetryError.EmptyRuleId;
        if (rule.max_error_rate_bps == null && rule.max_p99_ms == null && rule.max_window_cost_micros == null) {
            return TelemetryError.InvalidAlertRule;
        }
        if (bps := rule.max_error_rate_bps) {
            if (bps > BPS_SCALE) return TelemetryError.InvalidAlertRule;
        }

        const rid = dupSlice(alloc, rule.rule_id)?;
        errdefer if (rid.len > 0) alloc.free(rid);
        const tid = dupSlice(alloc, rule.tenant_id)?;

        return StoredAlertRule {
            rule_id: rid,
            tenant_id: tid,
            kind_filter: rule.kind_filter,
            severity: rule.severity,
            max_error_rate_bps: rule.max_error_rate_bps,
            max_p99_ms: rule.max_p99_ms,
            max_window_cost_micros: rule.max_window_cost_micros,
            min_sample_count: rule.min_sample_count,
            enabled: rule.enabled,
        };
    }
}

struct TenantTelemetryBucket {
    tenant_id: []u8,
    slots: std.ArrayListUnmanaged(SpanRecord),
    head: usize,
    cap: usize,
    next_seq: u64,
    total_recorded: u64,
    evicted_spans: u64,
    rules: std.ArrayListUnmanaged(StoredAlertRule),

    static fn init(alloc: std.mem.Allocator, tenant_id: []const u8, cap: usize): TenantTelemetryBucket! {
        const tid = dupSlice(alloc, tenant_id)?;
        return TenantTelemetryBucket {
            tenant_id: tid,
            slots: .empty,
            head: 0,
            cap: cap,
            next_seq: 1,
            total_recorded: 0,
            evicted_spans: 0,
            rules: .empty,
        };
    }

    fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.tenant_id.len > 0) alloc.free(_.tenant_id);
        let i: usize = 0;
        while (i < _.slots.items.len) {
            _.slots.items[i].deinit(alloc);
            i += 1;
        }
        _.slots.deinit(alloc);
        let r: usize = 0;
        while (r < _.rules.items.len) {
            _.rules.items[r].deinit(alloc);
            r += 1;
        }
        _.rules.deinit(alloc);
        _.tenant_id = &.{};
        _.slots = .empty;
        _.rules = .empty;
        _.head = 0;
    }

    fn len(): usize {
        return _.slots.items.len;
    }

    fn slotIndexAt(chronological_pos: usize): usize {
        if (_.slots.items.len < _.cap) {
            return chronological_pos;
        }
        return (_.head + chronological_pos) % _.cap;
    }

    fn pushSpan(*_, alloc: std.mem.Allocator, rec: SpanRecord): void! {
        if (_.slots.items.len < _.cap) {
            _.slots.append(alloc, rec) catch return TelemetryError.OutOfMemory;
        } else {
            _.slots.items[_.head].deinit(alloc);
            _.slots.items[_.head] = rec;
            _.head = (_.head + 1) % _.cap;
            _.evicted_spans += 1;
        }
        _.total_recorded += 1;
    }

    fn upsertRule(*_, alloc: std.mem.Allocator, stored: StoredAlertRule): void! {
        let i: usize = 0;
        while (i < _.rules.items.len) {
            if (std.mem.eql(u8, _.rules.items[i].rule_id, stored.rule_id)) {
                _.rules.items[i].deinit(alloc);
                _.rules.items[i] = stored;
                return;
            }
            i += 1;
        }
        _.rules.append(alloc, stored) catch return TelemetryError.OutOfMemory;
    }

    fn removeRule(*_, alloc: std.mem.Allocator, rule_id: []const u8): bool {
        let i: usize = 0;
        while (i < _.rules.items.len) {
            if (std.mem.eql(u8, _.rules.items[i].rule_id, rule_id)) {
                _.rules.items[i].deinit(alloc);
                * = _.rules.orderedRemove(i);
                return true;
            }
            i += 1;
        }
        return false;
    }
}

// ============================================================================
// 5. Trace Call-Tree Pre-Order Helper
// ============================================================================

fn spanComesBefore(a: *const SpanRecord, b: *const SpanRecord): bool {
    if (a.start_ms != b.start_ms) return a.start_ms < b.start_ms;
    return a.seq < b.seq;
}

fn findSpanById(spans: []const *const SpanRecord, span_id: []const u8): usize? {
    if (span_id.len == 0) return null;
    let i: usize = 0;
    while (i < spans.len) {
        if (std.mem.eql(u8, spans[i].span_id, span_id)) return i;
        i += 1;
    }
    return null;
}

fn appendSubtreePreOrder(
    alloc: std.mem.Allocator,
    candidates: []const *const SpanRecord,
    visited: []bool,
    out_order: *std.ArrayListUnmanaged(usize),
    node_idx: usize,
): void! {
    if (visited[node_idx]) return;
    visited[node_idx] = true;
    out_order.append(alloc, node_idx) catch return TelemetryError.OutOfMemory;

    const parent_id = candidates[node_idx].span_id;
    // Collect direct children sorted by (start_ms, seq)
    let children: std.ArrayListUnmanaged(usize) = .empty;
    defer children.deinit(alloc);

    let i: usize = 0;
    while (i < candidates.len) {
        if (!visited[i] && candidates[i].parent_span_id.len > 0 && std.mem.eql(u8, candidates[i].parent_span_id, parent_id)) {
            children.append(alloc, i) catch return TelemetryError.OutOfMemory;
        }
        i += 1;
    }

    // Insertion sort children by (start_ms, seq)
    let ci: usize = 1;
    while (ci < children.items.len) {
        const key = children.items[ci];
        let j: usize = ci;
        while (j > 0 && spanComesBefore(candidates[key], candidates[children.items[j - 1]])) {
            children.items[j] = children.items[j - 1];
            j -= 1;
        }
        children.items[j] = key;
        ci += 1;
    }

    let k: usize = 0;
    while (k < children.items.len) {
        appendSubtreePreOrder(alloc, candidates, visited, out_order, children.items[k])?;
        k += 1;
    }
}

fn buildOrderedTraceIndices(
    alloc: std.mem.Allocator,
    candidates: []const *const SpanRecord,
): []usize! {
    let visited = alloc.alloc(bool, candidates.len) catch return TelemetryError.OutOfMemory;
    defer alloc.free(visited);
    @memset(visited, false);

    let roots: std.ArrayListUnmanaged(usize) = .empty;
    defer roots.deinit(alloc);

    let i: usize = 0;
    while (i < candidates.len) {
        const p_opt = findSpanById(candidates, candidates[i].parent_span_id);
        if (p_opt == null) {
            roots.append(alloc, i) catch return TelemetryError.OutOfMemory;
        }
        i += 1;
    }

    // Sort roots by (start_ms, seq)
    let ri: usize = 1;
    while (ri < roots.items.len) {
        const key = roots.items[ri];
        let j: usize = ri;
        while (j > 0 && spanComesBefore(candidates[key], candidates[roots.items[j - 1]])) {
            roots.items[j] = roots.items[j - 1];
            j -= 1;
        }
        roots.items[j] = key;
        ri += 1;
    }

    let order: std.ArrayListUnmanaged(usize) = .empty;
    errdefer order.deinit(alloc);

    let r: usize = 0;
    while (r < roots.items.len) {
        appendSubtreePreOrder(alloc, candidates, visited, &order, roots.items[r])?;
        r += 1;
    }

    // Handle any cyclic or orphan spans defensively
    let u: usize = 0;
    while (u < candidates.len) {
        if (!visited[u]) {
            appendSubtreePreOrder(alloc, candidates, visited, &order, u)?;
        }
        u += 1;
    }

    return order.toOwnedSlice(alloc) catch return TelemetryError.OutOfMemory;
}

// ============================================================================
// 6. Multi-Tenant TelemetryHub (Deterministic ~init() / deinit() RAII)
// ============================================================================

pub struct TelemetryHub {
    alloc: std.mem.Allocator,
    max_spans_per_tenant: usize,
    zstd_level: i32,
    max_archive_bytes: usize,
    tenants: std.ArrayListUnmanaged(TenantTelemetryBucket),
    tenant_index: std.StringHashMapUnmanaged(usize),
    global_rules: std.ArrayListUnmanaged(StoredAlertRule),

    pub static fn init(alloc: std.mem.Allocator): TelemetryHub {
        return TelemetryHub {
            alloc: alloc,
            max_spans_per_tenant: DEFAULT_MAX_SPANS_PER_TENANT,
            zstd_level: DEFAULT_ZSTD_LEVEL,
            max_archive_bytes: DEFAULT_MAX_ARCHIVE_BYTES,
            tenants: .empty,
            tenant_index: .empty,
            global_rules: .empty,
        };
    }

    pub static fn initWithConfig(alloc: std.mem.Allocator, cfg: TelemetryHubConfig): TelemetryHub! {
        if (cfg.max_spans_per_tenant == 0) return TelemetryError.InvalidCapacity;
        if (cfg.zstd_level < 1 || cfg.zstd_level > 19) return TelemetryError.InvalidZstdLevel;
        if (cfg.max_archive_bytes < TEL_HEADER_SIZE) return TelemetryError.InvalidArchive;
        return TelemetryHub {
            alloc: alloc,
            max_spans_per_tenant: cfg.max_spans_per_tenant,
            zstd_level: cfg.zstd_level,
            max_archive_bytes: cfg.max_archive_bytes,
            tenants: .empty,
            tenant_index: .empty,
            global_rules: .empty,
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
        _.tenants.deinit(_.alloc);
        _.tenants = .empty;

        _.tenant_index.deinit(_.alloc);
        _.tenant_index = .empty;

        let g: usize = 0;
        while (g < _.global_rules.items.len) {
            _.global_rules.items[g].deinit(_.alloc);
            g += 1;
        }
        _.global_rules.deinit(_.alloc);
        _.global_rules = .empty;
    }

    fn getOrCreateTenantIndex(*_, tenant_id: []const u8): usize! {
        if (tenant_id.len == 0) return TelemetryError.EmptyTenantId;
        if (idx := _.tenant_index.get(tenant_id)) {
            return idx;
        }
        let bucket = TenantTelemetryBucket.init(_.alloc, tenant_id, _.max_spans_per_tenant)?;
        errdefer bucket.deinit(_.alloc);

        const new_idx = _.tenants.items.len;
        _.tenants.append(_.alloc, bucket) catch return TelemetryError.OutOfMemory;
        _.tenant_index.put(_.alloc, _.tenants.items[new_idx].tenant_id, new_idx) catch {
            let popped = _.tenants.pop().?;
            popped.deinit(_.alloc);
            return TelemetryError.OutOfMemory;
        };
        return new_idx;
    }

    pub fn tenantCount(): usize {
        return _.tenants.items.len;
    }

    pub fn getTenantStats(tenant_id: []const u8): TenantTelemetryStats! {
        if (tenant_id.len == 0) return TelemetryError.EmptyTenantId;
        const idx = _.tenant_index.get(tenant_id) orelse return TelemetryError.TenantNotFound;
        const b = &_.tenants.items[idx];
        return TenantTelemetryStats {
            retained_spans: b.len(),
            capacity: b.cap,
            total_recorded: b.total_recorded,
            evicted_spans: b.evicted_spans,
            rule_count: b.rules.items.len,
        };
    }

    pub fn deleteTenant(*_, tenant_id: []const u8): bool! {
        if (tenant_id.len == 0) return TelemetryError.EmptyTenantId;
        const idx = _.tenant_index.get(tenant_id) orelse return false;
        * = _.tenant_index.remove(_.tenants.items[idx].tenant_id);
        _.tenants.items[idx].deinit(_.alloc);

        const last_idx = _.tenants.items.len - 1;
        if (idx != last_idx) {
            _.tenants.items[idx] = _.tenants.items[last_idx];
            _.tenant_index.put(_.alloc, _.tenants.items[idx].tenant_id, idx) catch {
                return TelemetryError.OutOfMemory;
            };
        }
        * = _.tenants.pop();
        return true;
    }

    // ------------------------------------------------------------------------
    // 6.1 Distributed Trace/Span Recording & Call-Tree Reconstruction
    // ------------------------------------------------------------------------

    pub fn recordSpan(*_, input: SpanInput): u64! {
        if (input.tenant_id.len == 0) return TelemetryError.EmptyTenantId;
        if (input.trace_id.len == 0) return TelemetryError.EmptyTraceId;
        if (input.span_id.len == 0) return TelemetryError.EmptySpanId;
        if (input.name.len == 0) return TelemetryError.EmptySpanName;

        const tidx = _.getOrCreateTenantIndex(input.tenant_id)?;
        let b = &_.tenants.items[tidx];

        const tid = dupSlice(_.alloc, input.tenant_id)?;
        errdefer if (tid.len > 0) _.alloc.free(tid);
        const tr = dupSlice(_.alloc, input.trace_id)?;
        errdefer if (tr.len > 0) _.alloc.free(tr);
        const sp = dupSlice(_.alloc, input.span_id)?;
        errdefer if (sp.len > 0) _.alloc.free(sp);
        const psp = dupSlice(_.alloc, input.parent_span_id)?;
        errdefer if (psp.len > 0) _.alloc.free(psp);
        const nm = dupSlice(_.alloc, input.name)?;
        errdefer if (nm.len > 0) _.alloc.free(nm);
        const em = dupSlice(_.alloc, input.error_msg)?;
        errdefer if (em.len > 0) _.alloc.free(em);

        const seq = b.next_seq;
        b.next_seq += 1;

        const rec = SpanRecord {
            seq: seq,
            tenant_id: tid,
            trace_id: tr,
            span_id: sp,
            parent_span_id: psp,
            kind: input.kind,
            name: nm,
            start_ms: input.start_ms,
            duration_ms: input.duration_ms,
            ttft_ms: input.ttft_ms,
            input_tokens: input.input_tokens,
            output_tokens: input.output_tokens,
            cost_micros: input.cost_micros,
            status: input.status,
            error_msg: em,
        };

        b.pushSpan(_.alloc, rec)?;
        return seq;
    }

    pub fn getTraceSpans(
        tenant_id: []const u8,
        trace_id: []const u8,
        out_alloc: std.mem.Allocator,
    ): SpanList! {
        if (tenant_id.len == 0) return TelemetryError.EmptyTenantId;
        if (trace_id.len == 0) return TelemetryError.EmptyTraceId;

        const idx = _.tenant_index.get(tenant_id) orelse return SpanList { items: &.{} };
        const b = &_.tenants.items[idx];

        let cands: std.ArrayListUnmanaged(*const SpanRecord) = .empty;
        defer cands.deinit(_.alloc);

        const count = b.len();
        let i: usize = 0;
        while (i < count) {
            const s = &b.slots.items[b.slotIndexAt(i)];
            if (std.mem.eql(u8, s.trace_id, trace_id)) {
                cands.append(_.alloc, s) catch return TelemetryError.OutOfMemory;
            }
            i += 1;
        }

        if (cands.items.len == 0) {
            return SpanList { items: &.{} };
        }

        const order = buildOrderedTraceIndices(_.alloc, cands.items)?;
        defer _.alloc.free(order);

        let out = out_alloc.alloc(SpanRecord, order.len) catch return TelemetryError.OutOfMemory;
        let filled: usize = 0;
        errdefer {
            let j: usize = 0;
            while (j < filled) {
                out[j].deinit(out_alloc);
                j += 1;
            }
            out_alloc.free(out);
        }

        let k: usize = 0;
        while (k < order.len) {
            out[k] = cands.items[order[k]].clone(out_alloc)?;
            filled += 1;
            k += 1;
        }

        return SpanList { items: out };
    }

    // ------------------------------------------------------------------------
    // 6.2 Exact P50/P95/P99 Latency Percentiles & Windowed SLA Statistics
    // ------------------------------------------------------------------------

    pub fn computeTenantSla(tenant_id: []const u8, query: SlaQuery): TenantSlaReport! {
        if (tenant_id.len == 0) return TelemetryError.EmptyTenantId;
        if (query.to_ms > 0 && query.to_ms < query.from_ms) {
            return TelemetryError.InvalidTimeWindow;
        }

        const idx = _.tenant_index.get(tenant_id) orelse return TenantSlaReport {
            total_spans: 0,
            ok_spans: 0,
            error_spans: 0,
            timeout_spans: 0,
            error_rate_bps: 0,
            p50_ms: 0,
            p95_ms: 0,
            p99_ms: 0,
            min_ms: 0,
            max_ms: 0,
            avg_ttft_ms: 0,
            total_input_tokens: 0,
            total_output_tokens: 0,
            total_tokens: 0,
            total_cost_micros: 0,
        };

        const b = &_.tenants.items[idx];
        let durs: std.ArrayListUnmanaged(u64) = .empty;
        defer durs.deinit(_.alloc);

        let ok_spans: usize = 0;
        let error_spans: usize = 0;
        let timeout_spans: usize = 0;
        let ttft_sum: u64 = 0;
        let ttft_count: u64 = 0;
        let total_in: u64 = 0;
        let total_out: u64 = 0;
        let total_cost: u64 = 0;

        const count = b.len();
        let i: usize = 0;
        while (i < count) {
            const s = &b.slots.items[b.slotIndexAt(i)];
            let matched = true;
            if (s.start_ms < query.from_ms) matched = false;
            if (query.to_ms > 0 && s.start_ms > query.to_ms) matched = false;
            if (kf := query.kind_filter) {
                if (s.kind.toU8() != kf.toU8()) matched = false;
            }

            if (matched) {
                durs.append(_.alloc, s.duration_ms) catch return TelemetryError.OutOfMemory;
                switch (s.status) {
                    .Ok => { ok_spans += 1; },
                    .Error => { error_spans += 1; },
                    .Timeout => { timeout_spans += 1; },
                }
                if (s.ttft_ms > 0) {
                    ttft_sum += s.ttft_ms;
                    ttft_count += 1;
                }
                total_in += s.input_tokens;
                total_out += s.output_tokens;
                total_cost += s.cost_micros;
            }
            i += 1;
        }

        const total = durs.items.len;
        if (total == 0) {
            return TenantSlaReport {
                total_spans: 0,
                ok_spans: 0,
                error_spans: 0,
                timeout_spans: 0,
                error_rate_bps: 0,
                p50_ms: 0,
                p95_ms: 0,
                p99_ms: 0,
                min_ms: 0,
                max_ms: 0,
                avg_ttft_ms: 0,
                total_input_tokens: 0,
                total_output_tokens: 0,
                total_tokens: 0,
                total_cost_micros: 0,
            };
        }

        sortU64Asc(durs.items);

        const failed: u64 = (error_spans + timeout_spans) as u64;
        const err_bps: u32 = ((failed * (BPS_SCALE as u64)) / (total as u64)) as u32;
        const avg_ttft: u64 = if (ttft_count > 0) ttft_sum / ttft_count else 0;

        return TenantSlaReport {
            total_spans: total,
            ok_spans: ok_spans,
            error_spans: error_spans,
            timeout_spans: timeout_spans,
            error_rate_bps: err_bps,
            p50_ms: percentileNearestRank(durs.items, 50),
            p95_ms: percentileNearestRank(durs.items, 95),
            p99_ms: percentileNearestRank(durs.items, 99),
            min_ms: durs.items[0],
            max_ms: durs.items[total - 1],
            avg_ttft_ms: avg_ttft,
            total_input_tokens: total_in,
            total_output_tokens: total_out,
            total_tokens: total_in + total_out,
            total_cost_micros: total_cost,
        };
    }

    // ------------------------------------------------------------------------
    // 6.3 SLA Alert Rule Management & Evaluation Engine
    // ------------------------------------------------------------------------

    pub fn upsertAlertRule(*_, rule: AlertRule): void! {
        let stored = StoredAlertRule.fromInput(_.alloc, rule)?;
        errdefer stored.deinit(_.alloc);

        if (rule.tenant_id.len == 0) {
            let i: usize = 0;
            while (i < _.global_rules.items.len) {
                if (std.mem.eql(u8, _.global_rules.items[i].rule_id, stored.rule_id)) {
                    _.global_rules.items[i].deinit(_.alloc);
                    _.global_rules.items[i] = stored;
                    return;
                }
                i += 1;
            }
            _.global_rules.append(_.alloc, stored) catch return TelemetryError.OutOfMemory;
            return;
        }

        const tidx = _.getOrCreateTenantIndex(rule.tenant_id)?;
        _.tenants.items[tidx].upsertRule(_.alloc, stored)?;
    }

    pub fn removeAlertRule(*_, tenant_id: []const u8, rule_id: []const u8): bool! {
        if (rule_id.len == 0) return TelemetryError.EmptyRuleId;
        if (tenant_id.len == 0) {
            let i: usize = 0;
            while (i < _.global_rules.items.len) {
                if (std.mem.eql(u8, _.global_rules.items[i].rule_id, rule_id)) {
                    _.global_rules.items[i].deinit(_.alloc);
                    * = _.global_rules.orderedRemove(i);
                    return true;
                }
                i += 1;
            }
            return false;
        }
        const idx = _.tenant_index.get(tenant_id) orelse return false;
        return _.tenants.items[idx].removeRule(_.alloc, rule_id);
    }

    fn emitAlertEvent(
        events: *std.ArrayListUnmanaged(AlertEvent),
        out_alloc: std.mem.Allocator,
        rule: *const StoredAlertRule,
        tenant_id: []const u8,
        metric: AlertMetric,
        threshold_val: u64,
        actual_val: u64,
        sample_count: usize,
    ): void! {
        const rid = dupSlice(out_alloc, rule.rule_id)?;
        errdefer if (rid.len > 0) out_alloc.free(rid);
        const tid = dupSlice(out_alloc, tenant_id)?;
        errdefer if (tid.len > 0) out_alloc.free(tid);

        let msg_buf: [256]u8 = undefined;
        const msg_slice = std.fmt.bufPrint(
            &msg_buf,
            "SLA alert [{s}] rule={s} tenant={s} {s}={d} > threshold={d} (samples={d})",
            .{
                rule.severity.toString(),
                rule.rule_id,
                tenant_id,
                metric.toString(),
                actual_val,
                threshold_val,
                sample_count,
            },
        ) catch return TelemetryError.OutOfMemory;
        const msg = dupSlice(out_alloc, msg_slice)?;
        errdefer if (msg.len > 0) out_alloc.free(msg);

        events.append(out_alloc, AlertEvent {
            rule_id: rid,
            tenant_id: tid,
            severity: rule.severity,
            metric: metric,
            threshold_value: threshold_val,
            actual_value: actual_val,
            sample_count: sample_count,
            message: msg,
        }) catch return TelemetryError.OutOfMemory;
    }

    fn evaluateRuleList(
        tenant_id: []const u8,
        rules: []const StoredAlertRule,
        from_ms: u64,
        to_ms: u64,
        events: *std.ArrayListUnmanaged(AlertEvent),
        out_alloc: std.mem.Allocator,
    ): void! {
        let i: usize = 0;
        while (i < rules.len) {
            const rule = &rules[i];
            if (rule.enabled) {
                const sla = _.computeTenantSla(tenant_id, SlaQuery {
                    kind_filter: rule.kind_filter,
                    from_ms: from_ms,
                    to_ms: to_ms,
                })?;

                if (sla.total_spans >= rule.min_sample_count) {
                    if (max_err := rule.max_error_rate_bps) {
                        if (sla.error_rate_bps > max_err) {
                            _.emitAlertEvent(
                                events,
                                out_alloc,
                                rule,
                                tenant_id,
                                .ErrorRateBps,
                                max_err as u64,
                                sla.error_rate_bps as u64,
                                sla.total_spans,
                            )?;
                        }
                    }
                    if (max_p99 := rule.max_p99_ms) {
                        if (sla.p99_ms > max_p99) {
                            _.emitAlertEvent(
                                events,
                                out_alloc,
                                rule,
                                tenant_id,
                                .P99LatencyMs,
                                max_p99,
                                sla.p99_ms,
                                sla.total_spans,
                            )?;
                        }
                    }
                    if (max_cost := rule.max_window_cost_micros) {
                        if (sla.total_cost_micros > max_cost) {
                            _.emitAlertEvent(
                                events,
                                out_alloc,
                                rule,
                                tenant_id,
                                .WindowCostMicros,
                                max_cost,
                                sla.total_cost_micros,
                                sla.total_spans,
                            )?;
                        }
                    }
                }
            }
            i += 1;
        }
    }

    pub fn evaluateAlerts(
        tenant_id: []const u8,
        from_ms: u64,
        to_ms: u64,
        out_alloc: std.mem.Allocator,
    ): AlertEventList! {
        if (tenant_id.len == 0) return TelemetryError.EmptyTenantId;
        if (to_ms > 0 && to_ms < from_ms) return TelemetryError.InvalidTimeWindow;

        let events: std.ArrayListUnmanaged(AlertEvent) = .empty;
        errdefer {
            let j: usize = 0;
            while (j < events.items.len) {
                events.items[j].deinit(out_alloc);
                j += 1;
            }
            events.deinit(out_alloc);
        }

        // Evaluate global rules first
        _.evaluateRuleList(tenant_id, _.global_rules.items, from_ms, to_ms, &events, out_alloc)?;

        // Evaluate tenant-specific rules
        if (idx := _.tenant_index.get(tenant_id)) {
            _.evaluateRuleList(
                tenant_id,
                _.tenants.items[idx].rules.items,
                from_ms,
                to_ms,
                &events,
                out_alloc,
            )?;
        }

        const owned = events.toOwnedSlice(out_alloc) catch return TelemetryError.OutOfMemory;
        return AlertEventList { items: owned };
    }

    // ------------------------------------------------------------------------
    // 6.4 OTLP-Compatible JSON Export (`exportTraceOtlpJson`)
    // ------------------------------------------------------------------------

    pub fn exportTraceOtlpJson(
        tenant_id: []const u8,
        trace_id: []const u8,
        out_alloc: std.mem.Allocator,
    ): []u8! {
        let spans = _.getTraceSpans(tenant_id, trace_id, _.alloc)?;
        defer spans.deinit(_.alloc);

        if (spans.items.len == 0) return TelemetryError.TraceNotFound;

        let buf: std.ArrayListUnmanaged(u8) = .empty;
        errdefer buf.deinit(out_alloc);

        buf.appendSlice(out_alloc, "{\"resourceSpans\":[{\"resource\":{\"attributes\":[") catch return TelemetryError.OutOfMemory;
        appendOtlpStringAttr(&buf, out_alloc, "service.name", "cap-agent", false)?;
        appendOtlpStringAttr(&buf, out_alloc, "tenant.id", tenant_id, true)?;
        buf.appendSlice(out_alloc, "]},\"scopeSpans\":[{\"scope\":{\"name\":\"@agent/telemetry\",\"version\":\"0.1.0\"},\"spans\":[") catch return TelemetryError.OutOfMemory;

        let i: usize = 0;
        while (i < spans.items.len) {
            const s = &spans.items[i];
            if (i > 0) {
                buf.append(out_alloc, ',') catch return TelemetryError.OutOfMemory;
            }
            buf.appendSlice(out_alloc, "{\"traceId\":") catch return TelemetryError.OutOfMemory;
            appendJsonEscaped(&buf, out_alloc, s.trace_id)?;
            buf.appendSlice(out_alloc, ",\"spanId\":") catch return TelemetryError.OutOfMemory;
            appendJsonEscaped(&buf, out_alloc, s.span_id)?;
            buf.appendSlice(out_alloc, ",\"parentSpanId\":") catch return TelemetryError.OutOfMemory;
            appendJsonEscaped(&buf, out_alloc, s.parent_span_id)?;
            buf.appendSlice(out_alloc, ",\"name\":") catch return TelemetryError.OutOfMemory;
            appendJsonEscaped(&buf, out_alloc, s.name)?;
            buf.appendSlice(out_alloc, ",\"kind\":") catch return TelemetryError.OutOfMemory;
            appendU64Str(&buf, out_alloc, s.kind.otlpKindCode() as u64)?;

            const start_ns: u64 = s.start_ms * 1000000;
            const end_ns: u64 = (s.start_ms + s.duration_ms) * 1000000;
            buf.appendSlice(out_alloc, ",\"startTimeUnixNano\":\"") catch return TelemetryError.OutOfMemory;
            appendU64Str(&buf, out_alloc, start_ns)?;
            buf.appendSlice(out_alloc, "\",\"endTimeUnixNano\":\"") catch return TelemetryError.OutOfMemory;
            appendU64Str(&buf, out_alloc, end_ns)?;
            buf.appendSlice(out_alloc, "\",\"attributes\":[") catch return TelemetryError.OutOfMemory;

            appendOtlpStringAttr(&buf, out_alloc, "agent.span.kind", s.kind.toString(), false)?;
            appendOtlpIntAttr(&buf, out_alloc, "agent.duration_ms", s.duration_ms, true)?;
            appendOtlpIntAttr(&buf, out_alloc, "agent.ttft_ms", s.ttft_ms, true)?;
            appendOtlpIntAttr(&buf, out_alloc, "gen_ai.usage.input_tokens", s.input_tokens, true)?;
            appendOtlpIntAttr(&buf, out_alloc, "gen_ai.usage.output_tokens", s.output_tokens, true)?;
            appendOtlpIntAttr(&buf, out_alloc, "agent.cost_micros", s.cost_micros, true)?;

            buf.appendSlice(out_alloc, "],\"status\":{\"code\":") catch return TelemetryError.OutOfMemory;
            appendU64Str(&buf, out_alloc, s.status.otlpStatusCode() as u64)?;
            if (s.error_msg.len > 0) {
                buf.appendSlice(out_alloc, ",\"message\":") catch return TelemetryError.OutOfMemory;
                appendJsonEscaped(&buf, out_alloc, s.error_msg)?;
            } else {
                buf.appendSlice(out_alloc, ",\"message\":") catch return TelemetryError.OutOfMemory;
                appendJsonEscaped(&buf, out_alloc, s.status.toString())?;
            }
            buf.appendSlice(out_alloc, "}}") catch return TelemetryError.OutOfMemory;
            i += 1;
        }

        buf.appendSlice(out_alloc, "]}]}]}") catch return TelemetryError.OutOfMemory;
        return buf.toOwnedSlice(out_alloc) catch return TelemetryError.OutOfMemory;
    }

    // ------------------------------------------------------------------------
    // 6.5 RFC 8878 Zstd ("TEL1") Tenant Archive & Cross-Instance Restore
    // ------------------------------------------------------------------------

    pub fn exportTenantArchive(tenant_id: []const u8, out_alloc: std.mem.Allocator): []u8! {
        if (tenant_id.len == 0) return TelemetryError.EmptyTenantId;
        const idx = _.tenant_index.get(tenant_id) orelse return TelemetryError.TenantNotFound;
        const b = &_.tenants.items[idx];

        let w = BinWriter.init(_.alloc);
        defer w.deinit();

        w.writeSlice(b.tenant_id)?;
        w.writeU64(b.next_seq)?;
        w.writeU64(b.total_recorded)?;
        w.writeU64(b.evicted_spans)?;

        const span_count = b.len();
        w.writeU32(span_count as u32)?;

        let i: usize = 0;
        while (i < span_count) {
            const s = &b.slots.items[b.slotIndexAt(i)];
            w.writeU64(s.seq)?;
            w.writeSlice(s.trace_id)?;
            w.writeSlice(s.span_id)?;
            w.writeSlice(s.parent_span_id)?;
            w.writeU8(s.kind.toU8())?;
            w.writeSlice(s.name)?;
            w.writeU64(s.start_ms)?;
            w.writeU64(s.duration_ms)?;
            w.writeU64(s.ttft_ms)?;
            w.writeU64(s.input_tokens)?;
            w.writeU64(s.output_tokens)?;
            w.writeU64(s.cost_micros)?;
            w.writeU8(s.status.toU8())?;
            w.writeSlice(s.error_msg)?;
            i += 1;
        }

        const rule_count = b.rules.items.len;
        w.writeU32(rule_count as u32)?;

        let r: usize = 0;
        while (r < rule_count) {
            const rule = &b.rules.items[r];
            w.writeSlice(rule.rule_id)?;
            w.writeSlice(rule.tenant_id)?;
            if (kf := rule.kind_filter) {
                w.writeU8(1)?;
                w.writeU8(kf.toU8())?;
            } else {
                w.writeU8(0)?;
                w.writeU8(0)?;
            }
            w.writeU8(rule.severity.toU8())?;
            if (me := rule.max_error_rate_bps) {
                w.writeU8(1)?;
                w.writeU32(me)?;
            } else {
                w.writeU8(0)?;
                w.writeU32(0)?;
            }
            if (mp := rule.max_p99_ms) {
                w.writeU8(1)?;
                w.writeU64(mp)?;
            } else {
                w.writeU8(0)?;
                w.writeU64(0)?;
            }
            if (mc := rule.max_window_cost_micros) {
                w.writeU8(1)?;
                w.writeU64(mc)?;
            } else {
                w.writeU8(0)?;
                w.writeU64(0)?;
            }
            w.writeU64(rule.min_sample_count as u64)?;
            w.writeU8(if (rule.enabled) 1 else 0)?;
            r += 1;
        }

        const raw = w.buf.items;
        const raw_hash = fnv1a64(raw);

        const compressed = zstdCompressWithLevel(_.alloc, raw, _.zstd_level, true) catch {
            return TelemetryError.CompressionFailed;
        };
        defer _.alloc.free(compressed);

        const comp_hash = fnv1a64(compressed);
        let frame = out_alloc.alloc(u8, TEL_HEADER_SIZE + compressed.len) catch return TelemetryError.OutOfMemory;

        @memcpy(frame[0..4], TEL_MAGIC);
        frame[4] = TEL_VERSION;
        frame[5] = TEL_FLAG_ZSTD;
        frame[6] = 0;
        frame[7] = 0;
        std.mem.writeInt(u32, frame[8..12], raw.len as u32, .little);
        std.mem.writeInt(u32, frame[12..16], compressed.len as u32, .little);
        std.mem.writeInt(u32, frame[16..20], span_count as u32, .little);
        std.mem.writeInt(u64, frame[20..28], raw_hash, .little);
        std.mem.writeInt(u64, frame[28..36], comp_hash, .little);
        @memcpy(frame[TEL_HEADER_SIZE..], compressed);

        return frame;
    }

    pub fn importTenantArchive(*_, expected_tenant_id: []const u8, archive: []const u8): RestoreReport! {
        if (expected_tenant_id.len == 0) return TelemetryError.EmptyTenantId;

        const hdr = inspectArchiveHeader(archive)?;
        if ((hdr.raw_size as usize) > _.max_archive_bytes) return TelemetryError.InvalidArchive;

        const raw = zstdDecompress(_.alloc, archive[TEL_HEADER_SIZE..], _.max_archive_bytes) catch {
            return TelemetryError.DecompressionFailed;
        };
        defer _.alloc.free(raw);

        if (raw.len != (hdr.raw_size as usize)) return TelemetryError.InvalidArchive;
        if (fnv1a64(raw) != hdr.raw_fnv1a) return TelemetryError.ChecksumMismatch;

        let rd = BinReader.init(raw);
        const archived_tid = rd.readSlice()?;
        if (!std.mem.eql(u8, archived_tid, expected_tenant_id)) {
            return TelemetryError.TenantMismatch;
        }

        const next_seq = rd.readU64()?;
        const total_recorded = rd.readU64()?;
        const evicted_spans = rd.readU64()?;
        const span_count = (rd.readU32()?) as usize;
        if (span_count != (hdr.span_count as usize)) return TelemetryError.InvalidArchive;

        let staged = TenantTelemetryBucket.init(_.alloc, expected_tenant_id, _.max_spans_per_tenant)?;
        errdefer staged.deinit(_.alloc);

        let si: usize = 0;
        while (si < span_count) {
            const seq = rd.readU64()?;
            const trace_id = rd.readSlice()?;
            const span_id = rd.readSlice()?;
            const parent_span_id = rd.readSlice()?;
            const kind = SpanKind.fromU8(rd.readU8()?)?;
            const name = rd.readSlice()?;
            const start_ms = rd.readU64()?;
            const duration_ms = rd.readU64()?;
            const ttft_ms = rd.readU64()?;
            const input_tokens = rd.readU64()?;
            const output_tokens = rd.readU64()?;
            const cost_micros = rd.readU64()?;
            const status = SpanStatus.fromU8(rd.readU8()?)?;
            const error_msg = rd.readSlice()?;

            if (trace_id.len == 0 || span_id.len == 0 || name.len == 0) {
                return TelemetryError.InvalidArchive;
            }

            const tid_c = dupSlice(_.alloc, expected_tenant_id)?;
            errdefer if (tid_c.len > 0) _.alloc.free(tid_c);
            const tr_c = dupSlice(_.alloc, trace_id)?;
            errdefer if (tr_c.len > 0) _.alloc.free(tr_c);
            const sp_c = dupSlice(_.alloc, span_id)?;
            errdefer if (sp_c.len > 0) _.alloc.free(sp_c);
            const psp_c = dupSlice(_.alloc, parent_span_id)?;
            errdefer if (psp_c.len > 0) _.alloc.free(psp_c);
            const nm_c = dupSlice(_.alloc, name)?;
            errdefer if (nm_c.len > 0) _.alloc.free(nm_c);
            const em_c = dupSlice(_.alloc, error_msg)?;
            errdefer if (em_c.len > 0) _.alloc.free(em_c);

            staged.pushSpan(_.alloc, SpanRecord {
                seq: seq,
                tenant_id: tid_c,
                trace_id: tr_c,
                span_id: sp_c,
                parent_span_id: psp_c,
                kind: kind,
                name: nm_c,
                start_ms: start_ms,
                duration_ms: duration_ms,
                ttft_ms: ttft_ms,
                input_tokens: input_tokens,
                output_tokens: output_tokens,
                cost_micros: cost_micros,
                status: status,
                error_msg: em_c,
            })?;
            si += 1;
        }

        // Restore exact monotonic counters from archive
        staged.next_seq = next_seq;
        staged.total_recorded = total_recorded;
        staged.evicted_spans = evicted_spans;

        const rule_count = (rd.readU32()?) as usize;
        let ri: usize = 0;
        while (ri < rule_count) {
            const rule_id = rd.readSlice()?;
            const rule_tid = rd.readSlice()?;
            const has_kind = rd.readU8()?;
            const kind_u8 = rd.readU8()?;
            const kind_filter: SpanKind? = if (has_kind == 1) SpanKind.fromU8(kind_u8)? else null;
            const severity = AlertSeverity.fromU8(rd.readU8()?)?;

            const has_err = rd.readU8()?;
            const err_v = rd.readU32()?;
            const max_err: u32? = if (has_err == 1) err_v else null;

            const has_p99 = rd.readU8()?;
            const p99_v = rd.readU64()?;
            const max_p99: u64? = if (has_p99 == 1) p99_v else null;

            const has_cost = rd.readU8()?;
            const cost_v = rd.readU64()?;
            const max_cost: u64? = if (has_cost == 1) cost_v else null;

            const min_samples = (rd.readU64()?) as usize;
            const enabled = (rd.readU8()?) != 0;

            let stored_rule = StoredAlertRule.fromInput(_.alloc, AlertRule {
                rule_id: rule_id,
                tenant_id: rule_tid,
                kind_filter: kind_filter,
                severity: severity,
                max_error_rate_bps: max_err,
                max_p99_ms: max_p99,
                max_window_cost_micros: max_cost,
                min_sample_count: min_samples,
                enabled: enabled,
            })?;
            errdefer stored_rule.deinit(_.alloc);
            staged.upsertRule(_.alloc, stored_rule)?;
            ri += 1;
        }

        if (rd.pos != raw.len) return TelemetryError.InvalidArchive;

        // Commit staged tenant bucket atomically
        if (existing_idx := _.tenant_index.get(expected_tenant_id)) {
            * = _.tenant_index.remove(_.tenants.items[existing_idx].tenant_id);
            _.tenants.items[existing_idx].deinit(_.alloc);
            _.tenants.items[existing_idx] = staged;
            _.tenant_index.put(_.alloc, _.tenants.items[existing_idx].tenant_id, existing_idx) catch {
                return TelemetryError.OutOfMemory;
            };
        } else {
            const new_idx = _.tenants.items.len;
            _.tenants.append(_.alloc, staged) catch return TelemetryError.OutOfMemory;
            _.tenant_index.put(_.alloc, _.tenants.items[new_idx].tenant_id, new_idx) catch {
                let popped = _.tenants.pop().?;
                popped.deinit(_.alloc);
                return TelemetryError.OutOfMemory;
            };
        }

        return RestoreReport {
            spans_restored: staged.len(),
            rules_restored: rule_count,
            raw_size: raw.len,
            compressed_size: hdr.compressed_size as usize,
            compression_ratio_bps: hdr.compressionRatioBps(),
        };
    }
}

// ============================================================================
// 6. Lightweight TraceRollup Integration & Submodule Re-exports
// ============================================================================

/// Builds a lightweight `TraceRollup` summary directly from a slice of `SpanRecord`s
/// (for example, `list.items` returned by `TelemetryHub.getTraceSpans`).
pub fn buildTraceRollup(spans: []const SpanRecord): TraceRollup {
    let builder = TraceRollupBuilder.init();
    let i: usize = 0;
    while (i < spans.len) : (i += 1) {
        const sp = spans[i];
        const is_err = sp.status != .Ok;
        const is_llm = sp.kind == .LlmCall;
        const is_tool = sp.kind == .ToolExec;
        const start_i64: i64 = sp.start_ms as i64;
        const end_i64: i64 = (sp.start_ms + sp.duration_ms) as i64;
        builder.addSpan(
            is_err,
            is_llm,
            is_tool,
            sp.input_tokens,
            sp.output_tokens,
            sp.cost_micros,
            start_i64,
            end_i64,
        );
    }
    return builder.build();
}

export {
    TraceRollup,
    TraceRollupBuilder,
} from "./rollup.cp";
