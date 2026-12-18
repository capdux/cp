// End-to-end test suite for @cap/agent-telemetry-hub
// Covers 5 deep scenarios with `std.heap.DebugAllocator(.{})` zero-leak verification:
//   1. Multi-tenant Trace/Span tree recording, pre-order reconstruction & bounded ring buffer
//   2. Exact P50/P95/P99 latency percentiles, SpanKind & time-window SLA statistics
//   3. Multi-dimensional SLA alert rule engine (global + tenant rules, triggering & silencing)
//   4. Strict multi-tenant isolation & OTLP-compatible JSON trace export
//   5. RFC 8878 Zstd ("TEL1") 100-span archive compression, tamper/cross-tenant rejection &
//      lossless cross-instance restore of spans and alert rules

const std = @import("std");
import { test, expect, expect_eq } from "cap:test";
import {
    TEL_MAGIC,
    TEL_HEADER_SIZE,
    BPS_SCALE,
    TelemetryError,
    SpanKind,
    SpanStatus,
    AlertSeverity,
    AlertMetric,
    SpanInput,
    SlaQuery,
    AlertRule,
    TelemetryHubConfig,
    TelemetryHub,
    inspectArchiveHeader,
} from "@cap/agent-telemetry-hub";

// ============================================================================
// Scenario 1: Trace/Span Call-Tree Reconstruction & Bounded Ring Buffer
// ============================================================================

test("1. @cap/agent-telemetry-hub — Trace/Span tree reconstruction & bounded ring buffer", () => {
    let gpa: std.heap.DebugAllocator(.{}) = .{};
    const alloc = gpa.allocator();

    {
        let hub = TelemetryHub.init(alloc);
        defer hub.deinit();

        // Record spans intentionally out of tree order (children before parent)
        * = hub.recordSpan(SpanInput {
            tenant_id: "tenant-acme",
            trace_id: "tr-001",
            span_id: "sp-tool",
            parent_span_id: "sp-harness",
            kind: .ToolExec,
            name: "tool.sql_query",
            start_ms: 1120,
            duration_ms: 45,
            cost_micros: 100,
            status: .Ok,
        })?;
        * = hub.recordSpan(SpanInput {
            tenant_id: "tenant-acme",
            trace_id: "tr-001",
            span_id: "sp-llm",
            parent_span_id: "sp-harness",
            kind: .LlmCall,
            name: "llm.claude-sonnet",
            start_ms: 1080,
            duration_ms: 180,
            ttft_ms: 52,
            input_tokens: 1200,
            output_tokens: 340,
            cost_micros: 4200,
            status: .Ok,
        })?;
        * = hub.recordSpan(SpanInput {
            tenant_id: "tenant-acme",
            trace_id: "tr-001",
            span_id: "sp-rag",
            parent_span_id: "sp-root",
            kind: .RagRetrieve,
            name: "rag.hybrid_search",
            start_ms: 1015,
            duration_ms: 25,
            status: .Ok,
        })?;
        * = hub.recordSpan(SpanInput {
            tenant_id: "tenant-acme",
            trace_id: "tr-001",
            span_id: "sp-cache",
            parent_span_id: "sp-root",
            kind: .CacheLookup,
            name: "cache.prefix_lookup",
            start_ms: 1005,
            duration_ms: 4,
            status: .Ok,
        })?;
        * = hub.recordSpan(SpanInput {
            tenant_id: "tenant-acme",
            trace_id: "tr-001",
            span_id: "sp-harness",
            parent_span_id: "sp-root",
            kind: .HarnessNode,
            name: "harness.plan_and_execute",
            start_ms: 1045,
            duration_ms: 230,
            status: .Ok,
        })?;
        * = hub.recordSpan(SpanInput {
            tenant_id: "tenant-acme",
            trace_id: "tr-001",
            span_id: "sp-root",
            parent_span_id: "",
            kind: .GatewayIngress,
            name: "POST /v1/agent/run",
            start_ms: 1000,
            duration_ms: 290,
            status: .Ok,
        })?;

        let tree = hub.getTraceSpans("tenant-acme", "tr-001", alloc)?;
        defer tree.deinit(alloc);

        // Expected pre-order tree: root -> cache (1005) -> rag (1015) -> harness (1045) -> llm (1080) -> tool (1120)
        expect_eq(tree.items.len, 6);
        expect_eq(tree.items[0].span_id, "sp-root");
        expect_eq(tree.items[1].span_id, "sp-cache");
        expect_eq(tree.items[2].span_id, "sp-rag");
        expect_eq(tree.items[3].span_id, "sp-harness");
        expect_eq(tree.items[4].span_id, "sp-llm");
        expect_eq(tree.items[5].span_id, "sp-tool");

        // Test bounded ring buffer capacity (cap = 6, record 10 spans -> 4 evicted)
        let bounded = TelemetryHub.initWithConfig(alloc, TelemetryHubConfig {
            max_spans_per_tenant: 6,
        })?;
        defer bounded.deinit();

        let i: u64 = 0;
        while (i < 10) {
            let sid_buf: [32]u8 = undefined;
            const sid = std.fmt.bufPrint(&sid_buf, "sp-{d}", .{i}) catch unreachable;
            * = bounded.recordSpan(SpanInput {
                tenant_id: "tenant-ring",
                trace_id: "tr-ring",
                span_id: sid,
                kind: .LlmCall,
                name: "llm.step",
                start_ms: 2000 + i * 10,
                duration_ms: 10 + i,
                status: .Ok,
            })?;
            i += 1;
        }

        const stats = bounded.getTenantStats("tenant-ring")?;
        expect_eq(stats.retained_spans, 6);
        expect_eq(stats.capacity, 6);
        expect_eq(stats.total_recorded, 10);
        expect_eq(stats.evicted_spans, 4);

        let ring_spans = bounded.getTraceSpans("tenant-ring", "tr-ring", alloc)?;
        defer ring_spans.deinit(alloc);
        expect_eq(ring_spans.items.len, 6);
        // Oldest 4 (sp-0..sp-3) evicted, sp-4..sp-9 retained
        expect_eq(ring_spans.items[0].span_id, "sp-4");
        expect_eq(ring_spans.items[5].span_id, "sp-9");
    }

    expect(gpa.deinit() == .ok);
});

// ============================================================================
// Scenario 2: Exact P50/P95/P99 Percentiles & Windowed SLA Statistics
// ============================================================================

test("2. @cap/agent-telemetry-hub — Exact P50/P95/P99 & windowed SLA statistics", () => {
    let gpa: std.heap.DebugAllocator(.{}) = .{};
    const alloc = gpa.allocator();

    {
        let hub = TelemetryHub.init(alloc);
        defer hub.deinit();

        // Insert 100 LlmCall spans with durations 10, 20, ..., 1000 in scrambled order
        // Using permutation (k * 37) % 100 + 1 (gcd(37, 100) == 1 => exact bijection 1..100)
        let k: u64 = 0;
        while (k < 100) {
            const rank_val: u64 = ((k * 37) % 100) + 1; // 1..100
            const dur_ms: u64 = rank_val * 10;          // 10..1000
            const status: SpanStatus = if (rank_val > 95)
                .Timeout
            else if (rank_val > 85)
                .Error
            else
                .Ok;

            let sid_buf: [32]u8 = undefined;
            const sid = std.fmt.bufPrint(&sid_buf, "llm-{d}", .{k}) catch unreachable;

            * = hub.recordSpan(SpanInput {
                tenant_id: "tenant-sla",
                trace_id: "tr-sla",
                span_id: sid,
                kind: .LlmCall,
                name: "llm.generate",
                start_ms: 10000 + k * 100, // 10000 .. 19900
                duration_ms: dur_ms,
                ttft_ms: 50,
                input_tokens: 200,
                output_tokens: 100,
                cost_micros: 500,
                status: status,
                error_msg: if (status == .Ok) "" else "upstream_error",
            })?;
            k += 1;
        }

        // Insert 20 fast ToolExec spans in a different time range
        let t: u64 = 0;
        while (t < 20) {
            let sid_buf: [32]u8 = undefined;
            const sid = std.fmt.bufPrint(&sid_buf, "tool-{d}", .{t}) catch unreachable;
            * = hub.recordSpan(SpanInput {
                tenant_id: "tenant-sla",
                trace_id: "tr-sla",
                span_id: sid,
                kind: .ToolExec,
                name: "tool.fetch",
                start_ms: 30000 + t * 50,
                duration_ms: 5,
                ttft_ms: 0,
                input_tokens: 0,
                output_tokens: 0,
                cost_micros: 20,
                status: .Ok,
            })?;
            t += 1;
        }

        // Query LlmCall spans across full window
        const llm_sla = hub.computeTenantSla("tenant-sla", SlaQuery {
            kind_filter: .LlmCall,
            from_ms: 10000,
            to_ms: 20000,
        })?;
        expect_eq(llm_sla.total_spans, 100);
        expect_eq(llm_sla.ok_spans, 85);
        expect_eq(llm_sla.error_spans, 10);
        expect_eq(llm_sla.timeout_spans, 5);
        expect_eq(llm_sla.error_rate_bps, 1500); // 15 / 100 = 15% = 1500 bps
        expect_eq(llm_sla.p50_ms, 500);
        expect_eq(llm_sla.p95_ms, 950);
        expect_eq(llm_sla.p99_ms, 990);
        expect_eq(llm_sla.min_ms, 10);
        expect_eq(llm_sla.max_ms, 1000);
        expect_eq(llm_sla.avg_ttft_ms, 50);
        expect_eq(llm_sla.total_input_tokens, 20000);
        expect_eq(llm_sla.total_output_tokens, 10000);
        expect_eq(llm_sla.total_tokens, 30000);
        expect_eq(llm_sla.total_cost_micros, 50000);

        // Query ToolExec window only [30000, 35000]
        const tool_sla = hub.computeTenantSla("tenant-sla", SlaQuery {
            from_ms: 30000,
            to_ms: 35000,
        })?;
        expect_eq(tool_sla.total_spans, 20);
        expect_eq(tool_sla.error_rate_bps, 0);
        expect_eq(tool_sla.p99_ms, 5);
        expect_eq(tool_sla.total_cost_micros, 400);
    }

    expect(gpa.deinit() == .ok);
});

// ============================================================================
// Scenario 3: Multi-Dimensional SLA Alert Rule Engine (Triggering & Silencing)
// ============================================================================

test("3. @cap/agent-telemetry-hub — SLA alert rules triggering & silencing", () => {
    let gpa: std.heap.DebugAllocator(.{}) = .{};
    const alloc = gpa.allocator();

    {
        let hub = TelemetryHub.init(alloc);
        defer hub.deinit();

        // Global Critical P99 rule (applies to all tenants when >= 5 samples)
        hub.upsertAlertRule(AlertRule {
            rule_id: "global-p99-critical",
            tenant_id: "",
            kind_filter: .LlmCall,
            severity: .Critical,
            max_p99_ms: 500,
            min_sample_count: 5,
        })?;

        // Tenant Warning error-rate & cost rule
        hub.upsertAlertRule(AlertRule {
            rule_id: "acme-err-cost-warn",
            tenant_id: "tenant-acme",
            severity: .Warning,
            max_error_rate_bps: 1000, // 10%
            max_window_cost_micros: 10000,
            min_sample_count: 4,
        })?;

        // Rule silenced by high min_sample_count
        hub.upsertAlertRule(AlertRule {
            rule_id: "acme-high-sample-silent",
            tenant_id: "tenant-acme",
            severity: .Critical,
            max_p99_ms: 1,
            min_sample_count: 50,
        })?;

        // Disabled rule must stay silent
        hub.upsertAlertRule(AlertRule {
            rule_id: "acme-disabled",
            tenant_id: "tenant-acme",
            severity: .Critical,
            max_p99_ms: 1,
            min_sample_count: 1,
            enabled: false,
        })?;

        // Record only 3 spans -> below min_sample_count (4 & 5) -> 0 alerts
        let i: u64 = 0;
        while (i < 3) {
            let sid_buf: [32]u8 = undefined;
            const sid = std.fmt.bufPrint(&sid_buf, "s-{d}", .{i}) catch unreachable;
            * = hub.recordSpan(SpanInput {
                tenant_id: "tenant-acme",
                trace_id: "tr-alert",
                span_id: sid,
                kind: .LlmCall,
                name: "llm.chat",
                start_ms: 5000 + i * 100,
                duration_ms: 900,
                cost_micros: 5000,
                status: .Error,
            })?;
            i += 1;
        }

        let silent_alerts = hub.evaluateAlerts("tenant-acme", 4000, 9000, alloc)?;
        defer silent_alerts.deinit(alloc);
        expect_eq(silent_alerts.items.len, 0);

        // Add 2 more spans -> total 5 spans (error_rate = 60% = 6000 bps, p99 = 900ms, cost = 17000)
        * = hub.recordSpan(SpanInput {
            tenant_id: "tenant-acme",
            trace_id: "tr-alert",
            span_id: "s-3",
            kind: .LlmCall,
            name: "llm.chat",
            start_ms: 5300,
            duration_ms: 200,
            cost_micros: 1000,
            status: .Ok,
        })?;
        * = hub.recordSpan(SpanInput {
            tenant_id: "tenant-acme",
            trace_id: "tr-alert",
            span_id: "s-4",
            kind: .LlmCall,
            name: "llm.chat",
            start_ms: 5400,
            duration_ms: 250,
            cost_micros: 1000,
            status: .Ok,
        })?;

        let fired = hub.evaluateAlerts("tenant-acme", 4000, 9000, alloc)?;
        defer fired.deinit(alloc);

        // Expected 3 alerts:
        //   1. global-p99-critical (Critical, P99LatencyMs, 900 > 500)
        //   2. acme-err-cost-warn (Warning, ErrorRateBps, 6000 > 1000)
        //   3. acme-err-cost-warn (Warning, WindowCostMicros, 17000 > 10000)
        expect_eq(fired.items.len, 3);
        expect_eq(fired.items[0].rule_id, "global-p99-critical");
        expect(fired.items[0].severity == .Critical);
        expect(fired.items[0].metric == .P99LatencyMs);
        expect_eq(fired.items[0].actual_value, 900);
        expect_eq(fired.items[0].threshold_value, 500);

        expect_eq(fired.items[1].rule_id, "acme-err-cost-warn");
        expect(fired.items[1].severity == .Warning);
        expect(fired.items[1].metric == .ErrorRateBps);
        expect_eq(fired.items[1].actual_value, 6000);

        expect_eq(fired.items[2].rule_id, "acme-err-cost-warn");
        expect(fired.items[2].metric == .WindowCostMicros);
        expect_eq(fired.items[2].actual_value, 17000);

        // Remove global rule and verify only tenant alerts remain
        const removed = hub.removeAlertRule("", "global-p99-critical")?;
        expect(removed);

        let after_rm = hub.evaluateAlerts("tenant-acme", 4000, 9000, alloc)?;
        defer after_rm.deinit(alloc);
        expect_eq(after_rm.items.len, 2);
    }

    expect(gpa.deinit() == .ok);
});

// ============================================================================
// Scenario 4: Strict Multi-Tenant Isolation & OTLP JSON Trace Export
// ============================================================================

test("4. @cap/agent-telemetry-hub — Multi-tenant isolation & OTLP JSON export", () => {
    let gpa: std.heap.DebugAllocator(.{}) = .{};
    const alloc = gpa.allocator();

    {
        let hub = TelemetryHub.init(alloc);
        defer hub.deinit();

        // Both tenants use the exact same trace_id "tr-shared"
        * = hub.recordSpan(SpanInput {
            tenant_id: "tenant-alpha",
            trace_id: "tr-shared",
            span_id: "alpha-root",
            kind: .GatewayIngress,
            name: "alpha.ingress",
            start_ms: 1000,
            duration_ms: 120,
            input_tokens: 300,
            output_tokens: 80,
            cost_micros: 900,
            status: .Ok,
        })?;
        * = hub.recordSpan(SpanInput {
            tenant_id: "tenant-alpha",
            trace_id: "tr-shared",
            span_id: "alpha-llm",
            parent_span_id: "alpha-root",
            kind: .LlmCall,
            name: "alpha.llm \"v2\"",
            start_ms: 1010,
            duration_ms: 100,
            ttft_ms: 30,
            input_tokens: 300,
            output_tokens: 80,
            cost_micros: 900,
            status: .Error,
            error_msg: "rate limit \"429\"\nretry",
        })?;

        * = hub.recordSpan(SpanInput {
            tenant_id: "tenant-beta",
            trace_id: "tr-shared",
            span_id: "beta-secret-span",
            kind: .ToolExec,
            name: "beta.confidential_tool",
            start_ms: 1000,
            duration_ms: 999,
            cost_micros: 99999,
            status: .Ok,
        })?;

        // Verify alpha only sees alpha spans
        let alpha_spans = hub.getTraceSpans("tenant-alpha", "tr-shared", alloc)?;
        defer alpha_spans.deinit(alloc);
        expect_eq(alpha_spans.items.len, 2);
        expect_eq(alpha_spans.items[0].span_id, "alpha-root");
        expect_eq(alpha_spans.items[1].span_id, "alpha-llm");

        // Verify beta only sees beta spans
        let beta_spans = hub.getTraceSpans("tenant-beta", "tr-shared", alloc)?;
        defer beta_spans.deinit(alloc);
        expect_eq(beta_spans.items.len, 1);
        expect_eq(beta_spans.items[0].span_id, "beta-secret-span");

        // Export OTLP JSON for tenant-alpha and validate structure & escaping
        const otlp = hub.exportTraceOtlpJson("tenant-alpha", "tr-shared", alloc)?;
        defer alloc.free(otlp);

        expect(std.mem.indexOf(u8, otlp, "\"resourceSpans\"") != null);
        expect(std.mem.indexOf(u8, otlp, "\"tenant-alpha\"") != null);
        expect(std.mem.indexOf(u8, otlp, "\"@cap/agent-telemetry-hub\"") != null);
        expect(std.mem.indexOf(u8, otlp, "\"alpha-root\"") != null);
        expect(std.mem.indexOf(u8, otlp, "\"alpha-llm\"") != null);
        expect(std.mem.indexOf(u8, otlp, "\"startTimeUnixNano\":\"1000000000\"") != null);
        expect(std.mem.indexOf(u8, otlp, "\"gen_ai.usage.input_tokens\"") != null);
        expect(std.mem.indexOf(u8, otlp, "rate limit \\\"429\\\"\\nretry") != null);
        // Zero cross-tenant leakage into OTLP export
        expect(std.mem.indexOf(u8, otlp, "beta-secret-span") == null);
        expect(std.mem.indexOf(u8, otlp, "tenant-beta") == null);

        // Delete tenant-beta and confirm tenant-alpha is untouched
        const deleted = hub.deleteTenant("tenant-beta")?;
        expect(deleted);
        expect_eq(hub.tenantCount(), 1);
        const alpha_sla = hub.computeTenantSla("tenant-alpha", SlaQuery {})?;
        expect_eq(alpha_sla.total_spans, 2);
    }

    expect(gpa.deinit() == .ok);
});

// ============================================================================
// Scenario 5: RFC 8878 Zstd ("TEL1") 100-Span Archive & Cross-Instance Restore
// ============================================================================

test("5. @cap/agent-telemetry-hub — RFC 8878 Zstd TEL1 100-span archive & restore", () => {
    let gpa: std.heap.DebugAllocator(.{}) = .{};
    const alloc = gpa.allocator();

    {
        let src_hub = TelemetryHub.init(alloc);
        defer src_hub.deinit();

        // Record 100 realistic spans across 20 traces for tenant-prod
        let i: u64 = 0;
        while (i < 100) {
            let tr_buf: [32]u8 = undefined;
            let sp_buf: [32]u8 = undefined;
            let psp_buf: [32]u8 = undefined;
            const trace_idx = i / 5;
            const step_idx = i % 5;
            const tr_id = std.fmt.bufPrint(&tr_buf, "tr-prod-{d}", .{trace_idx}) catch unreachable;
            const sp_id = std.fmt.bufPrint(&sp_buf, "sp-{d}-{d}", .{ trace_idx, step_idx }) catch unreachable;
            const psp_id = if (step_idx == 0)
                ""
            else
                std.fmt.bufPrint(&psp_buf, "sp-{d}-0", .{trace_idx}) catch unreachable;

            const kind: SpanKind = switch (step_idx) {
                0 => .GatewayIngress,
                1 => .CacheLookup,
                2 => .RagRetrieve,
                3 => .LlmCall,
                else => .ToolExec,
            };
            const name: []const u8 = switch (step_idx) {
                0 => "POST /v1/agents/execute",
                1 => "cache.semantic_lookup",
                2 => "rag.hybrid_bm25_int8",
                3 => "llm.gpt-5-reasoning",
                else => "tool.sandbox_exec",
            };
            const status: SpanStatus = if (i == 98) .Timeout else if (i % 25 == 24) .Error else .Ok;

            * = src_hub.recordSpan(SpanInput {
                tenant_id: "tenant-prod",
                trace_id: tr_id,
                span_id: sp_id,
                parent_span_id: psp_id,
                kind: kind,
                name: name,
                start_ms: 1700000000000 + i * 250,
                duration_ms: 15 + ((i * 19) % 400),
                ttft_ms: if (step_idx == 3) 45 + (i % 30) else 0,
                input_tokens: if (step_idx == 3) 1024 else 0,
                output_tokens: if (step_idx == 3) 256 else 0,
                cost_micros: if (step_idx == 3) 3500 else 50,
                status: status,
                error_msg: if (status == .Ok) "" else "upstream_timeout_or_err",
            })?;
            i += 1;
        }

        // Configure 2 tenant alert rules
        src_hub.upsertAlertRule(AlertRule {
            rule_id: "prod-p99-guard",
            tenant_id: "tenant-prod",
            severity: .Critical,
            max_p99_ms: 300,
            min_sample_count: 10,
        })?;
        src_hub.upsertAlertRule(AlertRule {
            rule_id: "prod-cost-guard",
            tenant_id: "tenant-prod",
            severity: .Warning,
            max_window_cost_micros: 50000,
            min_sample_count: 10,
        })?;

        const src_sla = src_hub.computeTenantSla("tenant-prod", SlaQuery {})?;
        expect_eq(src_sla.total_spans, 100);

        const archive = src_hub.exportTenantArchive("tenant-prod", alloc)?;
        defer alloc.free(archive);

        expect(archive.len > TEL_HEADER_SIZE);
        expect(std.mem.eql(u8, archive[0..4], TEL_MAGIC));

        const hdr = inspectArchiveHeader(archive)?;
        expect_eq(hdr.span_count, 100);
        expect(hdr.compressed_size < hdr.raw_size);
        const ratio_bps = hdr.compressionRatioBps();
        // Expect strong Zstd compression (> 70% savings on structured telemetry)
        expect(ratio_bps > 7000);
        std.debug.print(
            "[TEL1 Zstd] 100 spans + 2 rules: raw={d} B -> compressed={d} B (frame={d} B, saved={d}.{d:0>2}%)\n",
            .{ hdr.raw_size, hdr.compressed_size, archive.len, ratio_bps / 100, ratio_bps % 100 },
        );

        // Tamper detection: flip 1 bit in compressed payload -> ChecksumMismatch
        let tampered = alloc.alloc(u8, archive.len) catch unreachable;
        defer alloc.free(tampered);
        @memcpy(tampered, archive);
        tampered[TEL_HEADER_SIZE + 2] ^= 0x55;
        let tamper_rejected = false;
        * = inspectArchiveHeader(tampered) catch |e| {
            if (e == TelemetryError.ChecksumMismatch) tamper_rejected = true;
        };
        expect(tamper_rejected);

        // Cross-tenant restore rejection -> TenantMismatch
        let dst_hub = TelemetryHub.init(alloc);
        defer dst_hub.deinit();

        let cross_rejected = false;
        * = dst_hub.importTenantArchive("tenant-intruder", archive) catch |e| {
            if (e == TelemetryError.TenantMismatch) cross_rejected = true;
        };
        expect(cross_rejected);

        // Lossless restore into fresh hub instance
        const report = dst_hub.importTenantArchive("tenant-prod", archive)?;
        expect_eq(report.spans_restored, 100);
        expect_eq(report.rules_restored, 2);
        expect_eq(report.raw_size, hdr.raw_size as usize);
        expect_eq(report.compressed_size, hdr.compressed_size as usize);

        // Verify restored SLA matches source bit-for-bit
        const dst_sla = dst_hub.computeTenantSla("tenant-prod", SlaQuery {})?;
        expect_eq(dst_sla.total_spans, src_sla.total_spans);
        expect_eq(dst_sla.ok_spans, src_sla.ok_spans);
        expect_eq(dst_sla.error_spans, src_sla.error_spans);
        expect_eq(dst_sla.timeout_spans, src_sla.timeout_spans);
        expect_eq(dst_sla.error_rate_bps, src_sla.error_rate_bps);
        expect_eq(dst_sla.p50_ms, src_sla.p50_ms);
        expect_eq(dst_sla.p95_ms, src_sla.p95_ms);
        expect_eq(dst_sla.p99_ms, src_sla.p99_ms);
        expect_eq(dst_sla.avg_ttft_ms, src_sla.avg_ttft_ms);
        expect_eq(dst_sla.total_tokens, src_sla.total_tokens);
        expect_eq(dst_sla.total_cost_micros, src_sla.total_cost_micros);

        // Verify restored trace tree
        let restored_trace = dst_hub.getTraceSpans("tenant-prod", "tr-prod-5", alloc)?;
        defer restored_trace.deinit(alloc);
        expect_eq(restored_trace.items.len, 5);
        expect_eq(restored_trace.items[0].span_id, "sp-5-0");

        // Verify restored alert rules fire identically on dst_hub
        let restored_alerts = dst_hub.evaluateAlerts("tenant-prod", 0, 0, alloc)?;
        defer restored_alerts.deinit(alloc);
        expect_eq(restored_alerts.items.len, 2);
        expect_eq(restored_alerts.items[0].rule_id, "prod-p99-guard");
        expect_eq(restored_alerts.items[1].rule_id, "prod-cost-guard");
    }

    expect(gpa.deinit() == .ok);
});
