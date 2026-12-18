# `@agent/telemetry`

Pure-CP, zero-FFI, deterministic `~init()` / `deinit()` RAII multi-tenant AI agent observability, SLA alerting, and RFC 8878 Zstd (`"TEL1"`) telemetry archiving hub.

## Core Capabilities

1. **Multi-Tenant Distributed Trace/Span Tree (`TelemetryHub` / `SpanRecord` / `SpanKind` / `SpanStatus`)**
   - Strict isolation by `tenant_id` with bounded per-tenant ring buffer (`max_spans_per_tenant`) preventing unbounded memory growth.
   - Full span schema: `trace_id`, `span_id`, `parent_span_id`, `kind` (`GatewayIngress` / `LlmCall` / `ToolExec` / `RagRetrieve` / `HarnessNode` / `CacheLookup`), `name`, `start_ms`, `duration_ms`, `ttft_ms`, `input_tokens`, `output_tokens`, `cost_micros`, `status` (`Ok` / `Error` / `Timeout`), and `error_msg`.
   - Deterministic pre-order trace call-tree reconstruction via `getTraceSpans(tenant_id, trace_id, out_alloc)`.
2. **Exact Latency Percentiles (P50/P95/P99) & Windowed SLA Statistics (`computeTenantSla` / `TenantSlaReport`)**
   - Filters by `tenant_id`, optional `SpanKind`, and time window `[from_ms, to_ms]`.
   - Computes `total_spans`, `ok_spans`, `error_spans`, `timeout_spans`, `error_rate_bps`, `p50_ms`, `p95_ms`, `p99_ms`, `min_ms`, `max_ms`, `avg_ttft_ms`, `total_input_tokens`, `total_output_tokens`, `total_tokens`, and `total_cost_micros`.
3. **Multi-Dimensional SLA Alert Rule Engine (`AlertRule` / `AlertSeverity` / `evaluateAlerts`)**
   - Supports global (`tenant_id == ""`) and per-tenant threshold rules (`max_error_rate_bps`, `max_p99_ms`, `max_window_cost_micros`, `min_sample_count`, `enabled`).
   - Emits structured `AlertEvent` records (`Warning` / `Critical`) with triggered metric, threshold, actual value, sample count, and diagnostic message.
4. **OTLP-Compatible JSON Export (`exportTraceOtlpJson`)**
   - Exports a tenant's trace call tree as OTLP/JSON (`resourceSpans -> scopeSpans -> spans`) ready for Grafana Tempo, Jaeger, or OpenTelemetry Collector ingestion.
5. **RFC 8878 Zstd (`"TEL1"`) Tenant Archiving & Cross-Instance Restore**
   - Self-verifying 36-byte `"TEL1"` frame with dual FNV-1a checksums over compressed and uncompressed payloads via `cap:pack`.
   - Losslessly restores retained spans and tenant alert rules across hub instances while rejecting tampered frames and cross-tenant restores.
6. **Lightweight Streaming Trace Rollup (`src/rollup.cp`)**
   - `TraceRollup` & `TraceRollupBuilder`: zero-allocation streaming rollup accumulator for trace-level span counts, token totals, latency, and cost summaries.

## Quick Example

```cp
import {
    TelemetryHub,
    SpanInput,
    SlaQuery,
    AlertRule,
} from "@agent/telemetry";

let hub = TelemetryHub.init(alloc);
defer hub.deinit();

* = hub.recordSpan(SpanInput {
    tenant_id: "tenant-acme",
    trace_id: "tr-001",
    span_id: "sp-root",
    kind: .GatewayIngress,
    name: "POST /v1/chat/completions",
    start_ms: 1000,
    duration_ms: 240,
    ttft_ms: 65,
    input_tokens: 512,
    output_tokens: 128,
    cost_micros: 1500,
    status: .Ok,
})?;

const sla = hub.computeTenantSla("tenant-acme", SlaQuery { from_ms: 0, to_ms: 5000 })?;
```

## Testing

```bash
cap test -m cap/test/testCapAgentTelemetryHub.cp
```
