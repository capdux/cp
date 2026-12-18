// Multi-Tenant AI Agent Platform Full-Stack Telemetry & Alerting E2E Test (Batch 86a)
// Exercises 6 pure-CP, zero-FFI packages in a unified observability & billing workflow
// under `std.heap.DebugAllocator(.{})` with strict 0-bytes-leaked verification:
//   1. @cap/agent-gateway        — Multi-tenant ingress rate limiting & sticky session routing
//   2. @cap/agent-rag-index      — Locked global KB + tenant private KB RRF hybrid retrieval
//   3. @cap/agent-context-router — Multi-tenant exact + semantic response cache
//   4. @cap/usage-ledger         — Overflow-safe 128-bit micro-USD metering & tenant billing rollup
//   5. @cap/agent-telemetry-hub  — Distributed Trace/Span call trees, exact P50/P95/P99 SLA,
//                                  multi-dimensional alert rules, OTLP/JSON export, and "TEL1" Zstd archive
//   6. @cap/agent-memory-sync    — Hot -> Warm -> Cold tiered compression & "AMS1" cold hydration
//
// Scenarios:
//   1. Gateway -> RAG -> ContextRouter -> LLM Distributed Parent-Child Trace Tree + OTLP JSON Export
//   2. Multi-Tenant Exact P50/P95/P99 SLA + Fault Injection Critical Alerts + UsageLedger Reconciliation
//   3. "TEL1" Telemetry Archive -> TieredMemoryPool Hot/Warm/Cold -> Cross-Instance Lossless Restore

const std = @import("std");
import { test, expect, expect_eq } from "cap:test";

import {
    ChannelKind,
    InboundEnvelope,
    GatewayRouter,
} from "@cap/agent-gateway";

import {
    DocumentChunk,
    HybridSearchOptions,
    RagIndexHub,
} from "@cap/agent-rag-index";

import {
    CacheHitKind,
    CachePutInput,
    ContextRouterHub,
} from "@cap/agent-context-router";

import {
    ModelPrice,
    UsageLedger,
} from "@cap/usage-ledger";

import {
    TEL_MAGIC,
    GLOBAL_TENANT_ID,
    TelemetryError,
    SpanKind,
    SpanStatus,
    AlertSeverity,
    AlertMetric,
    SpanInput,
    SlaQuery,
    AlertRule,
    TelemetryHub,
    inspectArchiveHeader as inspectTelArchiveHeader,
} from "@cap/agent-telemetry-hub";

import {
    AMS_MAGIC,
    MemorySyncError,
    MemoryTier,
    EntryPriority,
    PoolConfig,
    ColdFrameBatch,
    TieredMemoryPool,
    inspectColdFrameHeader,
} from "@cap/agent-memory-sync";

fn containsSubstr(haystack: []const u8, needle: []const u8): bool {
    if (needle.len == 0) return true;
    if (needle.len > haystack.len) return false;
    let i: usize = 0;
    const limit = haystack.len - needle.len;
    while (i <= limit) {
        if (std.mem.eql(u8, haystack[i .. i + needle.len], needle)) {
            return true;
        }
        i += 1;
    }
    return false;
}

// ============================================================================
// Scenario 1:
// Gateway -> RAG -> ContextRouter -> LLM Distributed Parent-Child Trace Tree
// + OTLP/JSON Export + Cost Consistency
// ============================================================================
test("Scenario 1: Gateway -> RAG -> ContextRouter -> LLM Trace Tree + OTLP JSON Export", () => {
    let gpa = std.heap.DebugAllocator(.{}){};
    const alloc = gpa.allocator();

    {
        const tenant = "tenant-a";
        const trace_id = "trace-e2e-gw-rag-ctx-llm-001";
        const model_id = "claude-sonnet-4";
        const base_ms: u64 = 1_700_000_000_000;

        // 1. Gateway ingress routing
        let gw = GatewayRouter.init(alloc);
        defer gw.deinit();

        gw.registerTenant(tenant, 100, 100, 16)?;
        const route_dec = gw.routeInbound(InboundEnvelope {
            tenant_id: tenant,
            channel: ChannelKind.WebChat,
            channel_user_id: "usr-sre-01",
            thread_id: "thread-obs-001",
            message_id: "msg-001",
            text: "How do we enforce p99 latency SLO across multi-tenant RAG pipelines?",
            timestamp_ms: base_ms as i64,
            idempotency_key: "idem-obs-001",
        }, base_ms as i64)?;
        expect(route_dec.is_new_session).toBe(true);
        expect(route_dec.actor_slot_id > 0).toBe(true);

        // 2. Hybrid RAG retrieval (locked global KB + tenant-a private runbook)
        let rag = RagIndexHub.init(alloc);
        defer rag.deinit();

        const v_global: [8]f32 = [0.92, 0.85, 0.20, 0.10, 0.05, 0.04, 0.02, 0.01];
        const v_private: [8]f32 = [0.95, 0.88, 0.24, 0.12, 0.06, 0.03, 0.02, 0.01];

        * = rag.upsertSharedChunk(
            "global-slo-guide",
            0,
            "sre",
            "Global SLO policy: enforce p99 latency under 500ms and export OTLP traces per tenant.",
            &v_global,
        )?;
        rag.lockSharedKnowledge();

        * = rag.upsertChunk(DocumentChunk {
            tenant_id: tenant,
            doc_id: "tenant-a-rag-runbook",
            chunk_idx: 0,
            namespace: "sre",
            text: "Tenant A RAG pipeline runbook: track GatewayIngress, RagRetrieve, CacheLookup, and LlmCall spans with cost reconciliation.",
            embedding: &v_private,
        })?;

        const q_vec: [8]f32 = [0.94, 0.87, 0.22, 0.11, 0.05, 0.03, 0.02, 0.01];
        let rag_hits = rag.searchHybrid(
            tenant,
            "p99 latency SLO multi-tenant RAG pipeline",
            &q_vec,
            HybridSearchOptions {
                namespace: "sre",
                top_k: 2,
                include_shared: true,
            },
            alloc,
        )?;
        defer rag_hits.deinit(alloc);
        expect_eq(rag_hits.items.len, 2 as usize);

        // 3. ContextRouter semantic/exact cache lookup (cold miss -> populate after LLM)
        let ctx_router = ContextRouterHub.init(alloc);
        defer ctx_router.deinit();

        const query_text = "How do we enforce p99 latency SLO across multi-tenant RAG pipelines?";
        let cache_lookup = ctx_router.lookupCache(
            tenant,
            model_id,
            query_text,
            (base_ms + 30) as i64,
            0,
            alloc,
        )?;
        defer cache_lookup.deinit(alloc);
        expect(cache_lookup.kind == .Miss).toBe(true);

        // 4. LLM metering via UsageLedger (128-bit exact integer micro-USD)
        let ledger = UsageLedger.init(alloc);
        defer ledger.deinit();

        ledger.setModelPrice(ModelPrice {
            model: model_id,
            input_micro_usd_per_1k: 3_000,
            cached_input_micro_usd_per_1k: 300,
            output_micro_usd_per_1k: 15_000,
        })?;

        const llm_entry_id = ledger.recordUsage(
            tenant,
            "agent-sre-01",
            model_id,
            1_200,
            0,
            400,
            (base_ms / 1000) as i64,
        )?;
        const llm_entry = ledger.getEntry(llm_entry_id).?;
        // (1200 * 3000 + 400 * 15000) / 1000 = 3600 + 6000 = 9600 micro-USD
        expect_eq(llm_entry.cost_micro_usd, 9_600 as u64);

        // Populate context cache for subsequent requests
        * = ctx_router.putCache(CachePutInput {
            tenant_id: tenant,
            model_id: model_id,
            query_text: query_text,
            response_text: "Enforce per-tenant p99 SLO under 500ms with distributed OTLP spans and UsageLedger reconciliation.",
            prompt_tokens: 1_200,
            completion_tokens: 400,
            now_ms: (base_ms + 454) as i64,
            ttl_ms: 3_600_000,
        })?;

        // 5. Record distributed parent-child spans into TelemetryHub deliberately out-of-order
        //    to verify deterministic pre-order call-tree reconstruction:
        //      span-gw (GatewayIngress, root)
        //        ├── span-rag (RagRetrieve, start +12ms)
        //        └── span-cache (CacheLookup, start +30ms)
        //              └── span-llm (LlmCall, start +34ms)
        let hub = TelemetryHub.init(alloc);
        defer hub.deinit();

        const rag_cost_micros: u64 = 25;

        * = hub.recordSpan(SpanInput {
            tenant_id: tenant,
            trace_id: trace_id,
            span_id: "span-llm",
            parent_span_id: "span-cache",
            kind: SpanKind.LlmCall,
            name: "llm.claude_sonnet_4",
            start_ms: base_ms + 34,
            duration_ms: 420,
            ttft_ms: 85,
            input_tokens: 1_200,
            output_tokens: 400,
            cost_micros: llm_entry.cost_micro_usd,
            status: SpanStatus.Ok,
        })?;

        * = hub.recordSpan(SpanInput {
            tenant_id: tenant,
            trace_id: trace_id,
            span_id: "span-rag",
            parent_span_id: "span-gw",
            kind: SpanKind.RagRetrieve,
            name: "rag.search_hybrid",
            start_ms: base_ms + 12,
            duration_ms: 18,
            cost_micros: rag_cost_micros,
            status: SpanStatus.Ok,
        })?;

        * = hub.recordSpan(SpanInput {
            tenant_id: tenant,
            trace_id: trace_id,
            span_id: "span-gw",
            parent_span_id: "",
            kind: SpanKind.GatewayIngress,
            name: "gateway.route_inbound",
            start_ms: base_ms,
            duration_ms: 454,
            cost_micros: 0,
            status: SpanStatus.Ok,
        })?;

        * = hub.recordSpan(SpanInput {
            tenant_id: tenant,
            trace_id: trace_id,
            span_id: "span-cache",
            parent_span_id: "span-gw",
            kind: SpanKind.CacheLookup,
            name: "context.cache_lookup",
            start_ms: base_ms + 30,
            duration_ms: 4,
            cost_micros: 0,
            status: SpanStatus.Ok,
        })?;

        // Verify deterministic pre-order trace tree: GatewayIngress -> RagRetrieve -> CacheLookup -> LlmCall
        let tree = hub.getTraceSpans(tenant, trace_id, alloc)?;
        defer tree.deinit(alloc);

        expect_eq(tree.items.len, 4 as usize);
        expect(std.mem.eql(u8, tree.items[0].span_id, "span-gw")).toBe(true);
        expect(tree.items[0].kind == .GatewayIngress).toBe(true);
        expect(std.mem.eql(u8, tree.items[0].parent_span_id, "")).toBe(true);

        expect(std.mem.eql(u8, tree.items[1].span_id, "span-rag")).toBe(true);
        expect(tree.items[1].kind == .RagRetrieve).toBe(true);
        expect(std.mem.eql(u8, tree.items[1].parent_span_id, "span-gw")).toBe(true);

        expect(std.mem.eql(u8, tree.items[2].span_id, "span-cache")).toBe(true);
        expect(tree.items[2].kind == .CacheLookup).toBe(true);
        expect(std.mem.eql(u8, tree.items[2].parent_span_id, "span-gw")).toBe(true);

        expect(std.mem.eql(u8, tree.items[3].span_id, "span-llm")).toBe(true);
        expect(tree.items[3].kind == .LlmCall).toBe(true);
        expect(std.mem.eql(u8, tree.items[3].parent_span_id, "span-cache")).toBe(true);
        expect_eq(tree.items[3].cost_micros, llm_entry.cost_micro_usd);

        // Verify OTLP/JSON export contains full trace/span hierarchy and telemetry attributes
        const otlp_json = hub.exportTraceOtlpJson(tenant, trace_id, alloc)?;
        defer alloc.free(otlp_json);

        expect(containsSubstr(otlp_json, "\"resourceSpans\"")).toBe(true);
        expect(containsSubstr(otlp_json, "\"scopeSpans\"")).toBe(true);
        expect(containsSubstr(otlp_json, "\"tenant.id\",\"value\":{\"stringValue\":\"tenant-a\"}")).toBe(true);
        expect(containsSubstr(otlp_json, trace_id)).toBe(true);
        expect(containsSubstr(otlp_json, "\"spanId\":\"span-gw\"")).toBe(true);
        expect(containsSubstr(otlp_json, "\"spanId\":\"span-rag\"")).toBe(true);
        expect(containsSubstr(otlp_json, "\"spanId\":\"span-cache\"")).toBe(true);
        expect(containsSubstr(otlp_json, "\"spanId\":\"span-llm\"")).toBe(true);
        expect(containsSubstr(otlp_json, "\"parentSpanId\":\"span-cache\"")).toBe(true);
        expect(containsSubstr(otlp_json, "\"gateway_ingress\"")).toBe(true);
        expect(containsSubstr(otlp_json, "\"rag_retrieve\"")).toBe(true);
        expect(containsSubstr(otlp_json, "\"cache_lookup\"")).toBe(true);
        expect(containsSubstr(otlp_json, "\"llm_call\"")).toBe(true);
        expect(containsSubstr(otlp_json, "\"gen_ai.usage.input_tokens\",\"value\":{\"intValue\":\"1200\"}")).toBe(true);
        expect(containsSubstr(otlp_json, "\"gen_ai.usage.output_tokens\",\"value\":{\"intValue\":\"400\"}")).toBe(true);
        expect(containsSubstr(otlp_json, "\"agent.cost_micros\",\"value\":{\"intValue\":\"9600\"}")).toBe(true);

        // Verify total cost consistency between TelemetryHub and UsageLedger
        const llm_sla = hub.computeTenantSla(tenant, SlaQuery { kind_filter: SpanKind.LlmCall })?;
        const all_sla = hub.computeTenantSla(tenant, SlaQuery {})?;
        const ledger_rollup = ledger.rollupTenant(tenant, 0, ((base_ms / 1000) + 60) as i64);

        expect_eq(llm_sla.total_cost_micros, ledger_rollup.total_cost_micro_usd);
        expect_eq(llm_sla.total_input_tokens, ledger_rollup.total_input_tokens);
        expect_eq(llm_sla.total_output_tokens, ledger_rollup.total_output_tokens);
        expect_eq(all_sla.total_cost_micros, ledger_rollup.total_cost_micro_usd + rag_cost_micros);
    }

    expect(gpa.deinit() == .ok).toBe(true);
});

// ============================================================================
// Scenario 2:
// Multi-Tenant Exact P50/P95/P99 SLA + Fault Injection Warning/Critical Alerts
// + UsageLedger Cost Reconciliation + Strict Tenant Isolation
// ============================================================================
test("Scenario 2: Multi-Tenant SLA Percentiles + Critical Alerts + UsageLedger Reconciliation", () => {
    let gpa = std.heap.DebugAllocator(.{}){};
    const alloc = gpa.allocator();

    {
        const tenant_a = "tenant-a";
        const tenant_b = "tenant-b";
        const model_id = "gpt-4o-mini";
        const t0_sec: i64 = 1_700_002_000;
        const t0_ms: u64 = (t0_sec as u64) * 1000;

        let hub = TelemetryHub.init(alloc);
        defer hub.deinit();

        let ledger = UsageLedger.init(alloc);
        defer ledger.deinit();

        ledger.setModelPrice(ModelPrice {
            model: model_id,
            input_micro_usd_per_1k: 1_000,
            cached_input_micro_usd_per_1k: 100,
            output_micro_usd_per_1k: 4_000,
        })?;

        // Register global Warning rule + per-tenant Critical rules
        hub.upsertAlertRule(AlertRule {
            rule_id: "global-warn-llm-p99",
            tenant_id: GLOBAL_TENANT_ID,
            kind_filter: SpanKind.LlmCall,
            severity: AlertSeverity.Warning,
            max_p99_ms: 500,
            min_sample_count: 10,
            enabled: true,
        })?;

        hub.upsertAlertRule(AlertRule {
            rule_id: "ta-crit-sla-guard",
            tenant_id: tenant_a,
            kind_filter: SpanKind.LlmCall,
            severity: AlertSeverity.Critical,
            max_error_rate_bps: 1_000,
            max_p99_ms: 800,
            max_window_cost_micros: 50_000,
            min_sample_count: 10,
            enabled: true,
        })?;

        hub.upsertAlertRule(AlertRule {
            rule_id: "tb-crit-sla-guard",
            tenant_id: tenant_b,
            kind_filter: SpanKind.LlmCall,
            severity: AlertSeverity.Critical,
            max_error_rate_bps: 500,
            max_p99_ms: 300,
            max_window_cost_micros: 50_000,
            min_sample_count: 5,
            enabled: true,
        })?;

        // 20 unsorted durations for tenant-a whose sorted values are:
        // [100, 110, 120, 130, 140, 150, 160, 170, 180, 190,
        //  200, 220, 240, 260, 280, 320, 450, 620, 950, 1400]
        // Nearest-rank for N=20:
        //   P50 = rank 10 -> idx 9  = 190 ms
        //   P95 = rank 19 -> idx 18 = 950 ms
        //   P99 = rank 20 -> idx 19 = 1400 ms
        const ta_durs: [20]u64 = [
            240, 110, 950, 160, 140,
            1400, 180, 120, 620, 100,
            280, 190, 450, 150, 220,
            320, 130, 260, 170, 200,
        ];

        // Inject 20 mixed Ok(16) / Error(2) / Timeout(2) spans for tenant-a
        // Failed = 4 / 20 = 2000 bps (20.00%)
        let i: usize = 0;
        while (i < 20) {
            const in_tok: u64 = 1_000 + ((i as u64) * 100);
            const out_tok: u64 = 500 + ((i as u64) * 50);
            const ts_sec: i64 = t0_sec + (i as i64);

            const entry_id = ledger.recordUsage(
                tenant_a,
                "agent-ta-worker",
                model_id,
                in_tok,
                0,
                out_tok,
                ts_sec,
            )?;
            const entry = ledger.getEntry(entry_id).?;

            let st: SpanStatus = SpanStatus.Ok;
            let err_msg: []const u8 = "";
            if (i == 2 || i == 8) {
                st = SpanStatus.Error;
                err_msg = "upstream_502_bad_gateway";
            } else if (i == 5 || i == 12) {
                st = SpanStatus.Timeout;
                err_msg = "llm_generation_timeout";
            }

            let tr_buf: [48]u8 = undefined;
            let sp_buf: [48]u8 = undefined;
            const tr_str = std.fmt.bufPrint(&tr_buf, "trace-ta-{d:0>2}", .{i}) catch unreachable;
            const sp_str = std.fmt.bufPrint(&sp_buf, "span-ta-llm-{d:0>2}", .{i}) catch unreachable;

            * = hub.recordSpan(SpanInput {
                tenant_id: tenant_a,
                trace_id: tr_str,
                span_id: sp_str,
                kind: SpanKind.LlmCall,
                name: "llm.gpt_4o_mini",
                start_ms: t0_ms + ((i as u64) * 1_000),
                duration_ms: ta_durs[i],
                ttft_ms: 40 + ((i as u64) * 2),
                input_tokens: in_tok,
                output_tokens: out_tok,
                cost_micros: entry.cost_micro_usd,
                status: st,
                error_msg: err_msg,
            })?;
            i += 1;
        }

        // Inject 10 healthy, fast, low-cost spans for tenant-b (must stay isolated & alert-free)
        let j: usize = 0;
        while (j < 10) {
            const in_tok: u64 = 200;
            const out_tok: u64 = 100;
            const ts_sec: i64 = t0_sec + (j as i64);

            const entry_id = ledger.recordUsage(
                tenant_b,
                "agent-tb-worker",
                model_id,
                in_tok,
                0,
                out_tok,
                ts_sec,
            )?;
            const entry = ledger.getEntry(entry_id).?;

            let tr_buf: [48]u8 = undefined;
            let sp_buf: [48]u8 = undefined;
            const tr_str = std.fmt.bufPrint(&tr_buf, "trace-tb-{d:0>2}", .{j}) catch unreachable;
            const sp_str = std.fmt.bufPrint(&sp_buf, "span-tb-llm-{d:0>2}", .{j}) catch unreachable;

            * = hub.recordSpan(SpanInput {
                tenant_id: tenant_b,
                trace_id: tr_str,
                span_id: sp_str,
                kind: SpanKind.LlmCall,
                name: "llm.gpt_4o_mini",
                start_ms: t0_ms + ((j as u64) * 1_000),
                duration_ms: 80 + ((j as u64) * 10),
                ttft_ms: 25,
                input_tokens: in_tok,
                output_tokens: out_tok,
                cost_micros: entry.cost_micro_usd,
                status: SpanStatus.Ok,
            })?;
            j += 1;
        }

        // 1. Verify exact P50/P95/P99 & error_rate_bps for tenant-a
        const sla_a = hub.computeTenantSla(tenant_a, SlaQuery {
            kind_filter: SpanKind.LlmCall,
            from_ms: t0_ms,
            to_ms: t0_ms + 30_000,
        })?;

        expect_eq(sla_a.total_spans, 20 as usize);
        expect_eq(sla_a.ok_spans, 16 as usize);
        expect_eq(sla_a.error_spans, 2 as usize);
        expect_eq(sla_a.timeout_spans, 2 as usize);
        expect_eq(sla_a.error_rate_bps, 2_000 as u32);
        expect_eq(sla_a.p50_ms, 190 as u64);
        expect_eq(sla_a.p95_ms, 950 as u64);
        expect_eq(sla_a.p99_ms, 1_400 as u64);
        expect_eq(sla_a.min_ms, 100 as u64);
        expect_eq(sla_a.max_ms, 1_400 as u64);
        expect_eq(sla_a.total_input_tokens, 39_000 as u64);
        expect_eq(sla_a.total_output_tokens, 19_500 as u64);
        expect_eq(sla_a.total_tokens, 58_500 as u64);
        expect_eq(sla_a.total_cost_micros, 117_000 as u64);

        // 2. Reconcile tenant-a with UsageLedger.rollupTenant (100% exact micro-USD match)
        const rollup_a = ledger.rollupTenant(tenant_a, t0_sec, t0_sec + 30);
        expect_eq(rollup_a.total_requests, 20 as u64);
        expect_eq(rollup_a.total_input_tokens, sla_a.total_input_tokens);
        expect_eq(rollup_a.total_output_tokens, sla_a.total_output_tokens);
        expect_eq(rollup_a.total_cost_micro_usd, sla_a.total_cost_micros);

        // 3. Evaluate alerts for tenant-a: must fire Warning (global P99) + Critical (err/P99/cost)
        let alerts_a = hub.evaluateAlerts(tenant_a, t0_ms, t0_ms + 30_000, alloc)?;
        defer alerts_a.deinit(alloc);

        expect_eq(alerts_a.items.len, 4 as usize);

        let warn_p99_count: usize = 0;
        let crit_err_count: usize = 0;
        let crit_p99_count: usize = 0;
        let crit_cost_count: usize = 0;

        let ai: usize = 0;
        while (ai < alerts_a.items.len) {
            const ev = &alerts_a.items[ai];
            expect(std.mem.eql(u8, ev.tenant_id, tenant_a)).toBe(true);
            expect_eq(ev.sample_count, 20 as usize);
            if (ev.severity == .Warning && ev.metric == .P99LatencyMs) {
                warn_p99_count += 1;
                expect_eq(ev.threshold_value, 500 as u64);
                expect_eq(ev.actual_value, 1_400 as u64);
            } else if (ev.severity == .Critical && ev.metric == .ErrorRateBps) {
                crit_err_count += 1;
                expect_eq(ev.threshold_value, 1_000 as u64);
                expect_eq(ev.actual_value, 2_000 as u64);
            } else if (ev.severity == .Critical && ev.metric == .P99LatencyMs) {
                crit_p99_count += 1;
                expect_eq(ev.threshold_value, 800 as u64);
                expect_eq(ev.actual_value, 1_400 as u64);
            } else if (ev.severity == .Critical && ev.metric == .WindowCostMicros) {
                crit_cost_count += 1;
                expect_eq(ev.threshold_value, 50_000 as u64);
                expect_eq(ev.actual_value, 117_000 as u64);
            }
            ai += 1;
        }
        expect_eq(warn_p99_count, 1 as usize);
        expect_eq(crit_err_count, 1 as usize);
        expect_eq(crit_p99_count, 1 as usize);
        expect_eq(crit_cost_count, 1 as usize);

        // 4. Verify tenant-b complete isolation, exact ledger match, and zero false-positive alerts
        const sla_b = hub.computeTenantSla(tenant_b, SlaQuery {
            kind_filter: SpanKind.LlmCall,
            from_ms: t0_ms,
            to_ms: t0_ms + 30_000,
        })?;
        expect_eq(sla_b.total_spans, 10 as usize);
        expect_eq(sla_b.ok_spans, 10 as usize);
        expect_eq(sla_b.error_rate_bps, 0 as u32);
        expect_eq(sla_b.p99_ms, 170 as u64);
        expect_eq(sla_b.total_cost_micros, 6_000 as u64);

        const rollup_b = ledger.rollupTenant(tenant_b, t0_sec, t0_sec + 30);
        expect_eq(rollup_b.total_requests, 10 as u64);
        expect_eq(rollup_b.total_cost_micro_usd, sla_b.total_cost_micros);

        let alerts_b = hub.evaluateAlerts(tenant_b, t0_ms, t0_ms + 30_000, alloc)?;
        defer alerts_b.deinit(alloc);
        expect_eq(alerts_b.items.len, 0 as usize);
    }

    expect(gpa.deinit() == .ok).toBe(true);
});

// ============================================================================
// Scenario 3:
// "TEL1" Telemetry Archive -> TieredMemoryPool Hot -> Warm -> Cold ("AMS1")
// -> Cross-Tenant Rejection + Cross-Instance Lossless Restore & 100% SLA/Alert Match
// ============================================================================
test("Scenario 3: TEL1 Archive -> TieredMemoryPool Hibernation -> Cross-Instance Lossless Restore", () => {
    let gpa = std.heap.DebugAllocator(.{}){};
    const alloc = gpa.allocator();

    {
        const tenant = "tenant-a";
        const other_tenant = "tenant-b";
        const t0_ms: u64 = 1_700_005_000_000;

        let cold_frames = ColdFrameBatch.empty();
        let pre_sla_total_spans: usize = 0;
        let pre_sla_error_rate_bps: u32 = 0;
        let pre_sla_p50_ms: u64 = 0;
        let pre_sla_p95_ms: u64 = 0;
        let pre_sla_p99_ms: u64 = 0;
        let pre_sla_avg_ttft_ms: u64 = 0;
        let pre_sla_total_tokens: u64 = 0;
        let pre_sla_total_cost: u64 = 0;
        let pre_alert_count: usize = 0;
        let pre_alert_0_actual: u64 = 0;
        let pre_alert_1_actual: u64 = 0;
        let tel_raw_bytes: usize = 0;
        let tel_frame_bytes: usize = 0;
        let tel_ratio_bps: u32 = 0;
        let ams_raw_bytes: usize = 0;
        let ams_frame_bytes: usize = 0;

        // --------------------------------------------------------------------
        // Phase A: Instance A builds telemetry & alert rules, exports "TEL1",
        //          demotes through TieredMemoryPool Hot -> Warm -> Cold ("AMS1")
        // --------------------------------------------------------------------
        {
            let hub_a = TelemetryHub.init(alloc);
            defer hub_a.deinit();

            hub_a.upsertAlertRule(AlertRule {
                rule_id: "ta-warn-p99-hib",
                tenant_id: tenant,
                kind_filter: SpanKind.LlmCall,
                severity: AlertSeverity.Warning,
                max_p99_ms: 400,
                min_sample_count: 8,
                enabled: true,
            })?;

            hub_a.upsertAlertRule(AlertRule {
                rule_id: "ta-crit-err-hib",
                tenant_id: tenant,
                kind_filter: SpanKind.LlmCall,
                severity: AlertSeverity.Critical,
                max_error_rate_bps: 1_000,
                min_sample_count: 8,
                enabled: true,
            })?;

            // Record 24 spans (6 traces x 4 spans each: GatewayIngress -> RagRetrieve -> CacheLookup -> LlmCall)
            // plus 12 standalone LlmCall spans for rich SLA & compression workload (total 36 spans)
            let ti: usize = 0;
            while (ti < 6) {
                let tr_buf: [48]u8 = undefined;
                let gw_buf: [48]u8 = undefined;
                let rag_buf: [48]u8 = undefined;
                let cache_buf: [48]u8 = undefined;
                let llm_buf: [48]u8 = undefined;

                const tr_id = std.fmt.bufPrint(&tr_buf, "trace-hib-{d:0>2}", .{ti}) catch unreachable;
                const gw_id = std.fmt.bufPrint(&gw_buf, "sp-gw-{d:0>2}", .{ti}) catch unreachable;
                const rag_id = std.fmt.bufPrint(&rag_buf, "sp-rag-{d:0>2}", .{ti}) catch unreachable;
                const cache_id = std.fmt.bufPrint(&cache_buf, "sp-cache-{d:0>2}", .{ti}) catch unreachable;
                const llm_id = std.fmt.bufPrint(&llm_buf, "sp-llm-{d:0>2}", .{ti}) catch unreachable;

                const base = t0_ms + ((ti as u64) * 2_000);
                const llm_dur: u64 = 180 + ((ti as u64) * 140);
                const is_fail = (ti == 4 || ti == 5);

                * = hub_a.recordSpan(SpanInput {
                    tenant_id: tenant,
                    trace_id: tr_id,
                    span_id: gw_id,
                    parent_span_id: "",
                    kind: SpanKind.GatewayIngress,
                    name: "gateway.route_inbound",
                    start_ms: base,
                    duration_ms: llm_dur + 30,
                    status: if (is_fail) SpanStatus.Error else SpanStatus.Ok,
                })?;

                * = hub_a.recordSpan(SpanInput {
                    tenant_id: tenant,
                    trace_id: tr_id,
                    span_id: rag_id,
                    parent_span_id: gw_id,
                    kind: SpanKind.RagRetrieve,
                    name: "rag.search_hybrid",
                    start_ms: base + 10,
                    duration_ms: 15,
                    cost_micros: 20,
                    status: SpanStatus.Ok,
                })?;

                * = hub_a.recordSpan(SpanInput {
                    tenant_id: tenant,
                    trace_id: tr_id,
                    span_id: cache_id,
                    parent_span_id: gw_id,
                    kind: SpanKind.CacheLookup,
                    name: "context.cache_lookup",
                    start_ms: base + 25,
                    duration_ms: 5,
                    status: SpanStatus.Ok,
                })?;

                * = hub_a.recordSpan(SpanInput {
                    tenant_id: tenant,
                    trace_id: tr_id,
                    span_id: llm_id,
                    parent_span_id: cache_id,
                    kind: SpanKind.LlmCall,
                    name: "llm.claude_sonnet_4",
                    start_ms: base + 30,
                    duration_ms: llm_dur,
                    ttft_ms: 60 + ((ti as u64) * 10),
                    input_tokens: 1_000,
                    output_tokens: 300,
                    cost_micros: 7_500,
                    status: if (ti == 4) SpanStatus.Error else if (ti == 5) SpanStatus.Timeout else SpanStatus.Ok,
                    error_msg: if (ti == 4) "upstream_503" else if (ti == 5) "timeout_exceeded" else "",
                })?;
                ti += 1;
            }

            let extra: usize = 0;
            while (extra < 12) {
                let tr_buf: [48]u8 = undefined;
                let sp_buf: [48]u8 = undefined;
                const tr_id = std.fmt.bufPrint(&tr_buf, "trace-extra-{d:0>2}", .{extra}) catch unreachable;
                const sp_id = std.fmt.bufPrint(&sp_buf, "sp-extra-llm-{d:0>2}", .{extra}) catch unreachable;

                * = hub_a.recordSpan(SpanInput {
                    tenant_id: tenant,
                    trace_id: tr_id,
                    span_id: sp_id,
                    kind: SpanKind.LlmCall,
                    name: "llm.claude_sonnet_4",
                    start_ms: t0_ms + 20_000 + ((extra as u64) * 1_000),
                    duration_ms: 150 + ((extra as u64) * 25),
                    ttft_ms: 50,
                    input_tokens: 800,
                    output_tokens: 200,
                    cost_micros: 5_400,
                    status: if (extra == 11) SpanStatus.Error else SpanStatus.Ok,
                    error_msg: if (extra == 11) "rate_limit_429" else "",
                })?;
                extra += 1;
            }

            // Capture baseline SLA & Alerts before hibernation
            const pre_sla = hub_a.computeTenantSla(tenant, SlaQuery {
                kind_filter: SpanKind.LlmCall,
                from_ms: t0_ms,
                to_ms: t0_ms + 60_000,
            })?;
            pre_sla_total_spans = pre_sla.total_spans;
            pre_sla_error_rate_bps = pre_sla.error_rate_bps;
            pre_sla_p50_ms = pre_sla.p50_ms;
            pre_sla_p95_ms = pre_sla.p95_ms;
            pre_sla_p99_ms = pre_sla.p99_ms;
            pre_sla_avg_ttft_ms = pre_sla.avg_ttft_ms;
            pre_sla_total_tokens = pre_sla.total_tokens;
            pre_sla_total_cost = pre_sla.total_cost_micros;

            expect_eq(pre_sla_total_spans, 18 as usize);
            // 3 failed out of 18 = 1666 bps
            expect_eq(pre_sla_error_rate_bps, 1_666 as u32);
            expect(pre_sla_p99_ms > 400).toBe(true);

            let pre_alerts = hub_a.evaluateAlerts(tenant, t0_ms, t0_ms + 60_000, alloc)?;
            defer pre_alerts.deinit(alloc);
            expect_eq(pre_alerts.items.len, 2 as usize);
            pre_alert_count = pre_alerts.items.len;
            pre_alert_0_actual = pre_alerts.items[0].actual_value;
            pre_alert_1_actual = pre_alerts.items[1].actual_value;

            // Export "TEL1" Zstd archive
            const tel_archive = hub_a.exportTenantArchive(tenant, alloc)?;
            defer alloc.free(tel_archive);

            expect(std.mem.eql(u8, tel_archive[0..4], TEL_MAGIC)).toBe(true);
            const tel_hdr = inspectTelArchiveHeader(tel_archive)?;
            expect_eq(tel_hdr.span_count, 36 as u32);
            tel_raw_bytes = tel_hdr.raw_size as usize;
            tel_frame_bytes = tel_archive.len;
            tel_ratio_bps = tel_hdr.compressionRatioBps();
            expect(tel_frame_bytes < tel_raw_bytes).toBe(true);

            // Push "TEL1" archive into TieredMemoryPool -> Hot -> Warm -> Cold ("AMS1")
            let pool_a = TieredMemoryPool.initWithConfig(alloc, PoolConfig {
                hot_budget_bytes: 64 * 1024,
                warm_budget_bytes: 64 * 1024,
                hot_idle_ttl_ms: 1_000,
                warm_idle_ttl_ms: 5_000,
                zstd_level: 3,
                cold_zstd_level: 6,
            })?;
            defer pool_a.deinit();

            const t_put: i64 = 500_000;
            * = pool_a.put(tenant, "telemetry_archive", tel_archive, t_put, EntryPriority.High)?;
            expect(pool_a.peekTier(tenant, "telemetry_archive").? == MemoryTier.Hot).toBe(true);

            // Hot -> Warm
            const tick_warm = pool_a.tick(t_put + 2_000)?;
            expect_eq(tick_warm.demoted_hot_to_warm, 1 as usize);
            expect(pool_a.peekTier(tenant, "telemetry_archive").? == MemoryTier.Warm).toBe(true);

            // Warm -> Cold
            const tick_cold = pool_a.tick(t_put + 10_000)?;
            expect_eq(tick_cold.evicted_warm_to_cold, 1 as usize);
            expect(pool_a.exists(tenant, "telemetry_archive")).toBe(false);
            expect_eq(pool_a.pendingColdFrameCount(tenant), 1 as usize);

            cold_frames = pool_a.exportColdFrames(alloc, tenant)?;
            ams_raw_bytes = cold_frames.totalRawBytes();
            ams_frame_bytes = cold_frames.totalFrameBytes();
        }
        defer cold_frames.deinit(alloc);

        expect_eq(cold_frames.len(), 1 as usize);
        expect(std.mem.eql(u8, cold_frames.frames.items[0].frame_bytes[0..4], AMS_MAGIC)).toBe(true);
        const ams_hdr = inspectColdFrameHeader(cold_frames.frames.items[0].frame_bytes)?;
        expect(std.mem.eql(u8, ams_hdr.tenant_id, tenant)).toBe(true);

        // --------------------------------------------------------------------
        // Phase B: Brand-new Instance B rejects cross-tenant hydration/restore,
        //          losslessly restores "TEL1", and verifies 100% SLA/Alert parity
        // --------------------------------------------------------------------
        {
            let pool_b = TieredMemoryPool.init(alloc);
            defer pool_b.deinit();

            // Cross-tenant AMS1 cold hydration must be rejected
            expect(
                pool_b.hydrateColdFrameForTenant(
                    alloc,
                    other_tenant,
                    cold_frames.frames.items[0].frame_bytes,
                    600_000,
                ) == MemorySyncError.TenantMismatch,
            ).toBe(true);

            // Legitimate tenant-a cold hydration
            let hsum = pool_b.hydrateColdFrameForTenant(
                alloc,
                tenant,
                cold_frames.frames.items[0].frame_bytes,
                600_000,
            )?;
            hsum.deinit(alloc);
            expect(pool_b.peekTier(tenant, "telemetry_archive").? == MemoryTier.Hot).toBe(true);

            let tel_get = pool_b.get(alloc, tenant, "telemetry_archive", 600_100)?;
            defer tel_get.deinit(alloc);

            let hub_b = TelemetryHub.init(alloc);
            defer hub_b.deinit();

            // Cross-tenant TEL1 restore must be rejected
            expect(
                hub_b.importTenantArchive(other_tenant, tel_get.payload) == TelemetryError.TenantMismatch,
            ).toBe(true);

            // Legitimate tenant-a TEL1 restore
            const report = hub_b.importTenantArchive(tenant, tel_get.payload)?;
            expect_eq(report.spans_restored, 36 as usize);
            expect_eq(report.rules_restored, 2 as usize);
            expect_eq(report.raw_size, tel_raw_bytes);
            expect_eq(report.compression_ratio_bps, tel_ratio_bps);

            // Verify 100% identical SLA report after cross-instance restore
            const post_sla = hub_b.computeTenantSla(tenant, SlaQuery {
                kind_filter: SpanKind.LlmCall,
                from_ms: t0_ms,
                to_ms: t0_ms + 60_000,
            })?;

            expect_eq(post_sla.total_spans, pre_sla_total_spans);
            expect_eq(post_sla.error_rate_bps, pre_sla_error_rate_bps);
            expect_eq(post_sla.p50_ms, pre_sla_p50_ms);
            expect_eq(post_sla.p95_ms, pre_sla_p95_ms);
            expect_eq(post_sla.p99_ms, pre_sla_p99_ms);
            expect_eq(post_sla.avg_ttft_ms, pre_sla_avg_ttft_ms);
            expect_eq(post_sla.total_tokens, pre_sla_total_tokens);
            expect_eq(post_sla.total_cost_micros, pre_sla_total_cost);

            // Verify 100% identical Alert evaluation results after cross-instance restore
            let post_alerts = hub_b.evaluateAlerts(tenant, t0_ms, t0_ms + 60_000, alloc)?;
            defer post_alerts.deinit(alloc);

            expect_eq(post_alerts.items.len, pre_alert_count);
            expect_eq(post_alerts.items[0].actual_value, pre_alert_0_actual);
            expect_eq(post_alerts.items[1].actual_value, pre_alert_1_actual);
            expect(post_alerts.items[0].severity == .Warning).toBe(true);
            expect(post_alerts.items[1].severity == .Critical).toBe(true);

            // Verify trace call-tree structure survived hibernation intact
            let restored_tree = hub_b.getTraceSpans(tenant, "trace-hib-00", alloc)?;
            defer restored_tree.deinit(alloc);
            expect_eq(restored_tree.items.len, 4 as usize);
            expect(restored_tree.items[0].kind == .GatewayIngress).toBe(true);
            expect(restored_tree.items[1].kind == .RagRetrieve).toBe(true);
            expect(restored_tree.items[2].kind == .CacheLookup).toBe(true);
            expect(restored_tree.items[3].kind == .LlmCall).toBe(true);

            std.debug.print(
                "[Batch 86a] TEL1 archive: raw={d}B -> frame={d}B (saved={d} bps), AMS1 cold frame: raw={d}B -> frame={d}B\n",
                .{ tel_raw_bytes, tel_frame_bytes, tel_ratio_bps, ams_raw_bytes, ams_frame_bytes },
            );
        }
    }

    expect(gpa.deinit() == .ok).toBe(true);
});
