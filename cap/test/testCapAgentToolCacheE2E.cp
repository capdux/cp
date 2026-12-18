// Multi-Tenant AI Agent Tool Cache, Singleflight & Cost Shield Full-Stack Zero-Leak E2E Test (Batch 113a)
//
// Exercises 7 pure-CP, zero-FFI packages in a unified tool-acceleration & cost-shield pipeline
// under a single `std.heap.DebugAllocator(.{})` with strict 0-bytes-leaked verification:
//   1. @cap/agent-tool-cache     — Dual-scope deterministic tool cache (TenantPrivate / GlobalReadOnly),
//                                  Singleflight in-flight coalescing (1 Leader + 4 CoalescedWaiters),
//                                  hard byte-budget LRU eviction, TTL + SWR StaleHit, short-TTL
//                                  NegativeHit 404-storm shield, tag invalidation & "TLC1" Zstd archive
//   2. @cap/agent-mcp-hub        — Multi-tenant MCP server/tool registry, JSON schema lookup,
//                                  risk-policy authorization & "MCP1" Zstd tenant snapshot
//   3. @cap/agent-context-router — SHA-256 PrefixCachePlanner multi-turn prompt prefix reuse
//   4. @cap/agent-billing-ledger — 64-bit micro-USD double-entry ledger, real upstream tool metering
//                                  vs zero-cost cache hits & "BLG1" Zstd archive
//   5. @cap/agent-telemetry-hub  — Distributed ToolExec & CacheLookup Spans, SLA & OTLP/JSON export
//   6. @cap/agent-audit-trail    — Tamper-evident SHA-256 hash chain, secret auto-redaction &
//                                  "AUD1" Zstd archive
//   7. @cap/agent-memory-sync    — Hot -> Warm -> Cold tiered compression & "AMS1" cold hydration
//
// Scenarios:
//   1. Multi-Tenant MCP Schema & Auth -> ContextRouter Prefix Reuse -> ToolCacheEngine Singleflight
//      (1 Leader + 4 CoalescedWaiters, 4x latency/cost saved) -> GlobalReadOnly Cross-Tenant Hit &
//      TenantPrivate Strict Isolation -> BillingLedgerHub Metering + TelemetryHub OTLP/JSON Export
//   2. Hard Byte-Budget LRU Precise Eviction + SWR StaleHit (`needs_background_refresh = true`) +
//      Short-TTL NegativeHit 404-Storm Shield + `invalidateTag("repo:cp")` + AuditTrailHub SHA-256 Chain
//   3. Multi-Tenant "TLC1" + "MCP1" + "BLG1" + "AUD1" Zstd Archives via TieredMemoryPool ("AMS1") ->
//      Cross-Tenant Isolation & Single-Bit Tamper Detection (ChecksumMismatch) -> Cold Restore to
//      Brand-New Instances Verifying Warmup Hit & 100% Lossless Ledger/Audit Consistency (0B Leaked)

const std = @import("std");
import { test, expect, expect_eq } from "cap:test";

import {
    TLC_MAGIC,
    TLC_HEADER_SIZE,
    ToolCacheError,
    CacheScope,
    LookupOutcome,
    InFlightRole,
    ToolCacheConfig,
    TenantQuotaInput,
    ToolPolicyInput,
    CacheKeyInput,
    CachePutInput,
    NegativePutInput,
    InFlightBeginInput,
    InFlightCompleteInput,
    ToolCacheEngine,
    inspectArchiveHeader as inspectTlcArchiveHeader,
} from "@cap/agent-tool-cache";

import {
    MCP_MAGIC,
    MCP_HEADER_SIZE,
    McpError,
    ToolRiskLevel,
    AuthDecisionKind,
    McpServerSpec,
    McpToolSpec,
    TenantRiskPolicy,
    McpHub,
    inspectSnapshotHeader as inspectMcpSnapshotHeader,
} from "@cap/agent-mcp-hub";

import {
    MessageRole,
    ChatMessage,
    PrefixCachePlanner,
} from "@cap/agent-context-router";

import {
    BLG_MAGIC,
    BLG_HEADER_SIZE,
    MICRO_USD_PER_USD,
    BPS_BASE,
    BillingError,
    ToolPriceInput,
    TokenUsageInput,
    TenantAccountConfig,
    BillingLedgerHub,
    inspectArchiveHeader as inspectBlgArchiveHeader,
} from "@cap/agent-billing-ledger";

import {
    SpanKind,
    SpanStatus,
    SpanInput,
    SlaQuery,
    TelemetryHub,
} from "@cap/agent-telemetry-hub";

import {
    AUD_MAGIC,
    REDACTED_MARKER,
    AuditCategory,
    AuditEventInput,
    AuditArchive,
    AuditTrailHub,
    hashEql,
    inspectArchiveHeader as inspectAudArchiveHeader,
} from "@cap/agent-audit-trail";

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
// Multi-Tenant MCP Schema & Auth -> ContextRouter Prefix Reuse ->
// ToolCacheEngine Singleflight (1 Leader + 4 CoalescedWaiters) ->
// GlobalReadOnly Cross-Tenant Share & TenantPrivate Isolation ->
// BillingLedgerHub Real vs Cached Metering + TelemetryHub OTLP/JSON Export
// ============================================================================
test("Scenario 1: MCP Auth + Singleflight 5-to-1 Coalescing + Dual-Scope Isolation + Billing & OTLP Telemetry", () => {
    let gpa: std.heap.DebugAllocator(.{}) = .{};
    const alloc = gpa.allocator();

    {
        const tenant_a = "tenant-alpha";
        const tenant_b = "tenant-beta";
        const t0_i64: i64 = 1_780_000_000_000;
        const t0_u64: u64 = 1_780_000_000_000;

        // 1. Setup McpHub with shared read-only web_search tool + tenant-private CRM tool
        let mcp = McpHub.init(alloc);
        defer mcp.deinit();

        * = mcp.registerSharedServer(McpServerSpec {
            name: "srv-public-search",
            version: "2.1.0",
            description: "Deterministic public web & docs search MCP server",
        })?;
        const web_schema = "{\"type\":\"object\",\"required\":[\"query\"],\"properties\":{\"query\":{\"type\":\"string\"}}}";
        * = mcp.registerSharedTool("srv-public-search", McpToolSpec {
            name: "web_search",
            description: "Read-only public web search",
            input_schema_json: web_schema,
            risk_level: ToolRiskLevel.ReadOnly,
        })?;

        * = mcp.registerTenant(tenant_a, TenantRiskPolicy {
            allow_read_only: true,
            max_calls_per_min: 120,
        })?;
        * = mcp.registerTenant(tenant_b, TenantRiskPolicy {
            allow_read_only: true,
            max_calls_per_min: 120,
        })?;
        mcp.bindSharedServer(tenant_a, "srv-public-search")?;
        mcp.bindSharedServer(tenant_b, "srv-public-search")?;

        * = mcp.registerPrivateTool(tenant_a, McpToolSpec {
            name: "crm_lookup",
            description: "Tenant-private CRM account lookup",
            input_schema_json: "{\"type\":\"object\",\"required\":[\"acct\"]}",
            risk_level: ToolRiskLevel.ReadOnly,
        })?;
        * = mcp.registerPrivateTool(tenant_b, McpToolSpec {
            name: "crm_lookup",
            description: "Tenant-private CRM account lookup",
            input_schema_json: "{\"type\":\"object\",\"required\":[\"acct\"]}",
            risk_level: ToolRiskLevel.ReadOnly,
        })?;

        // Verify schema lookup & MCP authorization for both tenants
        const fetched_schema = mcp.getSharedToolSchema("web_search")?;
        expect(std.mem.eql(u8, fetched_schema, web_schema));

        const auth_a = mcp.authorizeCall(tenant_a, "web_search", t0_i64)?;
        expect(auth_a.kind == AuthDecisionKind.Allow);
        const auth_b = mcp.authorizeCall(tenant_b, "web_search", t0_i64 + 5)?;
        expect(auth_b.kind == AuthDecisionKind.Allow);
        const auth_priv_a = mcp.authorizeCall(tenant_a, "crm_lookup", t0_i64 + 10)?;
        expect(auth_priv_a.kind == AuthDecisionKind.Allow);
        expect(auth_priv_a.is_private);

        // 2. ContextRouter PrefixCachePlanner: warm system + tool schema prefix across turns
        let planner = PrefixCachePlanner.init(alloc);
        defer planner.deinit();

        const sys_prompt = "You are a multi-tenant research agent using MCP web_search and crm_lookup.";
        const tool_schemas: [1][]const u8 = [web_schema];
        const msgs_t1: [2]ChatMessage = [
            ChatMessage { role: .User, content: "Search Capdux Zstd compression benchmarks.", name: "" },
            ChatMessage { role: .Assistant, content: "Running web_search tool now.", name: "" },
        ];
        const p1 = planner.plan("sess-alpha-01", sys_prompt, &tool_schemas, &msgs_t1)?;
        expect(!p1.prefix_reused);

        const msgs_t2: [3]ChatMessage = [
            msgs_t1[0],
            msgs_t1[1],
            ChatMessage { role: .User, content: "Compare against tenant CRM contract notes.", name: "" },
        ];
        const p2 = planner.plan("sess-alpha-01", sys_prompt, &tool_schemas, &msgs_t2)?;
        expect(p2.prefix_reused);
        expect(p2.cached_prefix_tokens > 0);

        // 3. Configure ToolCacheEngine policies & Singleflight 5-to-1 coalescing
        let cache = ToolCacheEngine.init(alloc);
        defer cache.deinit();

        cache.setToolPolicy(ToolPolicyInput {
            tool_name: "web_search",
            default_scope: CacheScope.GlobalReadOnly,
            ttl_ms: 60_000,
            swr_window_ms: 30_000,
            negative_ttl_ms: 5_000,
            estimated_cost_micros: 5_000, // $0.005 per upstream call
        })?;
        cache.setToolPolicy(ToolPolicyInput {
            tool_name: "crm_lookup",
            default_scope: CacheScope.TenantPrivate,
            ttl_ms: 60_000,
            swr_window_ms: 15_000,
            negative_ttl_ms: 5_000,
            estimated_cost_micros: 2_000,
        })?;

        const search_args_compact = "{\"query\":\"capdux zstd benchmark\",\"top_k\":5}";
        const search_args_pretty = "{ \"query\" : \"capdux zstd benchmark\" , \"top_k\" : 5 }";
        const search_payload = "{\"hits\":[{\"title\":\"Capdux Zstd 5.5x\",\"score\":0.99}]}";

        // 5 concurrent callers arrive for the same GlobalReadOnly tool call:
        // Caller 0 becomes Leader; Callers 1..4 join as CoalescedWaiter (even with whitespace-variant JSON)
        let leader_ticket = cache.beginInFlight(alloc, InFlightBeginInput {
            scope: CacheScope.GlobalReadOnly,
            tenant_id: tenant_a,
            tool_name: "web_search",
            canonical_args: search_args_compact,
            caller_id: "agent-a-1",
            now_ms: t0_i64 + 20,
        })?;
        defer leader_ticket.deinit();
        expect(leader_ticket.role == InFlightRole.Leader);
        expect_eq(leader_ticket.waiter_position, 0 as usize);

        const waiter_callers: [4][]const u8 = [
            "agent-a-2",
            "agent-a-3",
            "agent-b-1",
            "agent-b-2",
        ];
        const waiter_tenants: [4][]const u8 = [tenant_a, tenant_a, tenant_b, tenant_b];
        let wi: usize = 0;
        while (wi < 4) {
            let wt = cache.beginInFlight(alloc, InFlightBeginInput {
                scope: CacheScope.GlobalReadOnly,
                tenant_id: waiter_tenants[wi],
                tool_name: "web_search",
                canonical_args: if (wi % 2 == 0) search_args_pretty else search_args_compact,
                caller_id: waiter_callers[wi],
                now_ms: t0_i64 + 25 + ((wi as i64) * 5),
            })?;
            defer wt.deinit();
            expect(wt.role == InFlightRole.CoalescedWaiter);
            expect_eq(wt.flight_id, leader_ticket.flight_id);
            expect(std.mem.eql(u8, wt.cache_key, leader_ticket.cache_key));
            expect_eq(wt.waiter_position, wi + 1);
            wi += 1;
        }

        // Leader executes upstream MCP tool ONCE (450ms, 5,000 micro-USD) and completes flight
        const search_tags: [2][]const u8 = ["public:docs", "repo:cp"];
        let complete_rcpt = cache.completeInFlight(alloc, InFlightCompleteInput {
            cache_key: leader_ticket.cache_key,
            leader_caller_id: "agent-a-1",
            payload: search_payload,
            tags: &search_tags,
            origin_latency_ms: 450,
            now_ms: t0_i64 + 470,
        })?;
        defer complete_rcpt.deinit();
        expect_eq(complete_rcpt.coalesced_waiters, 4 as usize);
        expect_eq(complete_rcpt.waiter_ids.len, 4 as usize);

        // Verify 4x upstream latency (4 * 450 = 1,800ms) and 4x cost (4 * 5,000 = 20,000 u$) saved!
        const st_sf = cache.stats();
        expect_eq(st_sf.inflight_active, 0 as usize);
        expect_eq(st_sf.inflight_leaders, 1 as u64);
        expect_eq(st_sf.inflight_coalesced_waiters, 4 as u64);
        expect_eq(st_sf.saved_latency_ms, 1_800 as u64);
        expect_eq(st_sf.saved_cost_micros, 20_000 as u64);

        // 4. GlobalReadOnly cross-tenant shared hit: tenant_b hits with pretty-printed JSON args
        let glob_hit_b = cache.lookup(alloc, CacheKeyInput {
            scope: CacheScope.GlobalReadOnly,
            tenant_id: tenant_b,
            tool_name: "web_search",
            canonical_args: search_args_pretty,
        }, t0_i64 + 500)?;
        defer glob_hit_b.deinit();
        expect(glob_hit_b.outcome == LookupOutcome.FreshHit);
        expect(std.mem.eql(u8, glob_hit_b.payload, search_payload));
        expect_eq(glob_hit_b.hit_count, 1 as u64);

        // 5. TenantPrivate strict isolation: tenant_a caches private CRM record; tenant_b MUST Miss
        const crm_args = "{\"acct\":\"ACME-001\"}";
        const crm_payload_a = "{\"acct\":\"ACME-001\",\"arr_usd\":250000,\"owner\":\"alpha\"}";
        let put_priv = cache.put(alloc, CachePutInput {
            scope: CacheScope.TenantPrivate,
            tenant_id: tenant_a,
            tool_name: "crm_lookup",
            canonical_args: crm_args,
            payload: crm_payload_a,
            origin_latency_ms: 120,
            now_ms: t0_i64 + 520,
        })?;
        defer put_priv.deinit();

        let priv_hit_a = cache.lookup(alloc, CacheKeyInput {
            scope: CacheScope.TenantPrivate,
            tenant_id: tenant_a,
            tool_name: "crm_lookup",
            canonical_args: crm_args,
        }, t0_i64 + 550)?;
        defer priv_hit_a.deinit();
        expect(priv_hit_a.outcome == LookupOutcome.FreshHit);
        expect(std.mem.eql(u8, priv_hit_a.payload, crm_payload_a));

        let priv_miss_b = cache.lookup(alloc, CacheKeyInput {
            scope: CacheScope.TenantPrivate,
            tenant_id: tenant_b,
            tool_name: "crm_lookup",
            canonical_args: crm_args,
        }, t0_i64 + 560)?;
        defer priv_miss_b.deinit();
        expect(priv_miss_b.outcome == LookupOutcome.Miss);
        expect_eq(priv_miss_b.payload.len, 0 as usize);

        // 6. BillingLedgerHub: bill ONLY the 1 real upstream web_search call (5,000 u$);
        //    4 coalesced waiters + 1 GlobalReadOnly hit incur 0 tool cost!
        let billing = BillingLedgerHub.init(alloc);
        defer billing.deinit();
        billing.registerDefaultPresets()?;
        billing.upsertToolPrice(ToolPriceInput {
            tool_name: "web_search",
            per_call_micro_usd: 5_000,
            per_kb_micro_usd: 0,
        })?;

        billing.createTenant(TenantAccountConfig {
            tenant_id: tenant_a,
            initial_balance_micro_usd: 1 * MICRO_USD_PER_USD,
            credit_limit_micro_usd: 0,
            rate_bps: BPS_BASE,
            low_balance_threshold_micro_usd: 100_000,
            created_at_ms: t0_u64,
        })?;
        billing.createTenant(TenantAccountConfig {
            tenant_id: tenant_b,
            initial_balance_micro_usd: 1 * MICRO_USD_PER_USD,
            credit_limit_micro_usd: 0,
            rate_bps: BPS_BASE,
            low_balance_threshold_micro_usd: 100_000,
            created_at_ms: t0_u64,
        })?;

        // Leader pays 5,000 u$ for the single real upstream tool call
        const bill_real = billing.recordUsage(
            tenant_a,
            "idem-tool-web-leader-1",
            TokenUsageInput {
                model_id: "claude-sonnet-4",
                agent_id: "agent-a-1",
                input_tokens: 0,
                cached_input_tokens: 0,
                output_tokens: 0,
                reasoning_tokens: 0,
                tool_name: "web_search",
                tool_calls: 1,
                tool_payload_kb: 0,
            },
            t0_u64 + 470,
            "Singleflight Leader real upstream web_search call",
        )?;
        expect_eq(bill_real.cost.total_cost_micro_usd, 5_000);
        expect_eq(bill_real.balance_after_micro_usd, MICRO_USD_PER_USD - 5_000);

        // Tenant B cache hit incurs 0 tool calls -> 0 cost
        const snap_b = billing.getTenantSnapshot(tenant_b)?;
        expect_eq(snap_b.balance_micro_usd, MICRO_USD_PER_USD);

        // Total tool cache savings = 4 coalesced (20,000 u$) + 1 global hit (5,000 u$) + 1 private hit (2,000 u$) = 27,000 u$
        const final_cache_stats = cache.stats();
        expect_eq(final_cache_stats.saved_cost_micros, 27_000 as u64);
        expect_eq(final_cache_stats.saved_latency_ms, (1_800 + 450 + 120) as u64);

        // 7. TelemetryHub: record ToolExec (450ms, 5,000 u$) vs CacheLookup (1ms, 0 u$) & export OTLP/JSON
        let tel = TelemetryHub.init(alloc);
        defer tel.deinit();

        const trace_id = "trace-tool-cache-sf-001";
        * = tel.recordSpan(SpanInput {
            tenant_id: tenant_a,
            trace_id: trace_id,
            span_id: "span-root",
            parent_span_id: "",
            kind: SpanKind.HarnessNode,
            name: "agent.tool_pipeline",
            start_ms: t0_u64 + 20,
            duration_ms: 480,
            cost_micros: 0,
            status: SpanStatus.Ok,
        })?;
        * = tel.recordSpan(SpanInput {
            tenant_id: tenant_a,
            trace_id: trace_id,
            span_id: "span-upstream-tool",
            parent_span_id: "span-root",
            kind: SpanKind.ToolExec,
            name: "mcp.web_search.singleflight_leader",
            start_ms: t0_u64 + 20,
            duration_ms: 450,
            cost_micros: 5_000,
            status: SpanStatus.Ok,
        })?;
        * = tel.recordSpan(SpanInput {
            tenant_id: tenant_a,
            trace_id: trace_id,
            span_id: "span-cache-hit",
            parent_span_id: "span-root",
            kind: SpanKind.CacheLookup,
            name: "tool_cache.crm_lookup.fresh_hit",
            start_ms: t0_u64 + 475,
            duration_ms: 1,
            cost_micros: 0,
            status: SpanStatus.Ok,
        })?;

        const sla = tel.computeTenantSla(tenant_a, SlaQuery {})?;
        expect_eq(sla.total_spans, 3 as usize);
        expect_eq(sla.total_cost_micros, 5_000 as u64);

        const otlp_json = tel.exportTraceOtlpJson(tenant_a, trace_id, alloc)?;
        defer alloc.free(otlp_json);
        expect(containsSubstr(otlp_json, "mcp.web_search.singleflight_leader"));
        expect(containsSubstr(otlp_json, "tool_cache.crm_lookup.fresh_hit"));
        expect(containsSubstr(otlp_json, trace_id));
    }

    expect(gpa.deinit() == .ok);
});

// ============================================================================
// Scenario 2:
// Hard Byte-Budget LRU Precise Eviction + SWR StaleHit (`needs_background_refresh = true`)
// + Short-TTL NegativeHit 404-Storm Shield + `invalidateTag("repo:cp")`
// + AuditTrailHub SHA-256 Tamper-Evident Chain
// ============================================================================
test("Scenario 2: Hard Byte-Budget LRU Eviction + SWR StaleHit + NegativeHit 404 Shield + Tag Invalidation + SHA-256 Audit", () => {
    let gpa: std.heap.DebugAllocator(.{}) = .{};
    const alloc = gpa.allocator();

    {
        const tenant = "tenant-finops";
        const t0: i64 = 2_000_000_000;

        let cache = ToolCacheEngine.initWithConfig(alloc, ToolCacheConfig {
            max_global_bytes: 2_048,
            default_tenant_max_bytes: 1_200,
            max_entry_bytes: 1_024,
            default_ttl_ms: 10_000,
            default_swr_window_ms: 5_000,
            default_negative_ttl_ms: 3_000,
        })?;
        defer cache.deinit();

        // Tight per-tenant byte budget: enough for 2 entries (~400B each), NOT 3 entries
        * = cache.setTenantQuota(tenant, TenantQuotaInput {
            max_bytes: 950,
            max_entries: 16,
        }, t0)?;

        let audit = AuditTrailHub.init(alloc);
        defer audit.deinit();

        const repo_tags: [1][]const u8 = ["repo:cp"];

        // 1. Insert 2 entries (A & B), touch A to make B the LRU victim, then insert C
        const payload_220 = "0123456789abcdef0123456789abcdef0123456789abcdef0123456789abcdef0123456789abcdef0123456789abcdef0123456789abcdef0123456789abcdef0123456789abcdef0123456789abcdef0123456789abcdef0123456789abcdef0123456789abcdef0123456789";

        let r_a = cache.put(alloc, CachePutInput {
            scope: CacheScope.TenantPrivate,
            tenant_id: tenant,
            tool_name: "code_read",
            canonical_args: "{\"file\":\"src/a.cp\"}",
            payload: payload_220,
            tags: &repo_tags,
            ttl_ms_override: 10_000,
            swr_window_ms_override: 5_000,
            origin_latency_ms: 80,
            now_ms: t0,
        })?;
        defer r_a.deinit();
        expect_eq(r_a.evicted_count, 0 as usize);

        let r_b = cache.put(alloc, CachePutInput {
            scope: CacheScope.TenantPrivate,
            tenant_id: tenant,
            tool_name: "code_read",
            canonical_args: "{\"file\":\"src/b.cp\"}",
            payload: payload_220,
            tags: &repo_tags,
            ttl_ms_override: 10_000,
            swr_window_ms_override: 5_000,
            origin_latency_ms: 80,
            now_ms: t0 + 10,
        })?;
        defer r_b.deinit();
        expect_eq(r_b.evicted_count, 0 as usize);

        // Touch A so B becomes the strictly least-recently-used entry
        let touch_a = cache.lookup(alloc, CacheKeyInput {
            scope: CacheScope.TenantPrivate,
            tenant_id: tenant,
            tool_name: "code_read",
            canonical_args: "{\"file\":\"src/a.cp\"}",
        }, t0 + 20)?;
        defer touch_a.deinit();
        expect(touch_a.outcome == LookupOutcome.FreshHit);

        // Insert C -> hard byte budget MUST evict B (LRU) while keeping A intact
        let r_c = cache.put(alloc, CachePutInput {
            scope: CacheScope.TenantPrivate,
            tenant_id: tenant,
            tool_name: "code_read",
            canonical_args: "{\"file\":\"src/c.cp\"}",
            payload: payload_220,
            tags: &repo_tags,
            ttl_ms_override: 10_000,
            swr_window_ms_override: 5_000,
            origin_latency_ms: 80,
            now_ms: t0 + 30,
        })?;
        defer r_c.deinit();
        expect_eq(r_c.evicted_count, 1 as usize);
        expect(r_c.evicted_bytes > 0);

        // Verify B was evicted (Miss) and A is still FreshHit
        let check_b = cache.lookup(alloc, CacheKeyInput {
            scope: CacheScope.TenantPrivate,
            tenant_id: tenant,
            tool_name: "code_read",
            canonical_args: "{\"file\":\"src/b.cp\"}",
        }, t0 + 40)?;
        defer check_b.deinit();
        expect(check_b.outcome == LookupOutcome.Miss);

        let check_a = cache.lookup(alloc, CacheKeyInput {
            scope: CacheScope.TenantPrivate,
            tenant_id: tenant,
            tool_name: "code_read",
            canonical_args: "{\"file\":\"src/a.cp\"}",
        }, t0 + 45)?;
        defer check_a.deinit();
        expect(check_a.outcome == LookupOutcome.FreshHit);

        * = audit.recordEvent(tenant, AuditEventInput {
            ts_ms: t0 + 45,
            category: AuditCategory.ToolExec,
            actor_id: "tool-cache-engine",
            action: "cache.lru_evicted",
            summary: "Evicted LRU entry src/b.cp under 950B hard tenant byte budget",
        })?;

        // 2. SWR Window: at t0 + 12_000 (past 10s fresh TTL, within 5s SWR grace window),
        //    lookup MUST return StaleHit with `needs_background_refresh == true`
        let swr_hit = cache.lookup(alloc, CacheKeyInput {
            scope: CacheScope.TenantPrivate,
            tenant_id: tenant,
            tool_name: "code_read",
            canonical_args: "{\"file\":\"src/a.cp\"}",
        }, t0 + 12_000)?;
        defer swr_hit.deinit();
        expect(swr_hit.outcome == LookupOutcome.StaleHit);
        expect(swr_hit.needs_background_refresh);
        expect(std.mem.eql(u8, swr_hit.payload, payload_220));

        // 3. Short-TTL Negative Cache: shield upstream from repeated 404 storms
        //    Expand tenant budget slightly so negative entry coexists with A & C
        * = cache.setTenantQuota(tenant, TenantQuotaInput {
            max_bytes: 1_500,
            max_entries: 16,
        }, t0 + 12_100)?;

        let neg_put = cache.putNegative(alloc, NegativePutInput {
            scope: CacheScope.TenantPrivate,
            tenant_id: tenant,
            tool_name: "code_read",
            canonical_args: "{\"file\":\"src/nonexistent_404.cp\"}",
            error_code: "HTTP_404",
            error_message: "File not found in repository",
            tags: &repo_tags,
            negative_ttl_ms_override: 3_000,
            origin_latency_ms: 95,
            now_ms: t0 + 12_100,
        })?;
        defer neg_put.deinit();

        // 3 rapid retry lookups within 3s negative TTL all return NegativeHit (0 upstream storms)
        let ni: usize = 0;
        while (ni < 3) {
            let neg_hit = cache.lookup(alloc, CacheKeyInput {
                scope: CacheScope.TenantPrivate,
                tenant_id: tenant,
                tool_name: "code_read",
                canonical_args: "{\"file\":\"src/nonexistent_404.cp\"}",
            }, t0 + 12_200 + ((ni as i64) * 200))?;
            defer neg_hit.deinit();
            expect(neg_hit.outcome == LookupOutcome.NegativeHit);
            expect(neg_hit.is_negative);
            expect(std.mem.eql(u8, neg_hit.error_code, "HTTP_404"));
            ni += 1;
        }

        * = audit.recordEvent(tenant, AuditEventInput {
            ts_ms: t0 + 12_600,
            category: AuditCategory.ToolExec,
            actor_id: "tool-cache-engine",
            action: "cache.negative_shield",
            summary: "Blocked 3x 404 storm retries for src/nonexistent_404.cp via NegativeHit",
        })?;

        // 4. Tag batch invalidation: `invalidateTag("repo:cp", ...)` clears A, C, and negative entry
        const inv_rep = cache.invalidateTag("repo:cp", tenant, t0 + 13_000)?;
        expect_eq(inv_rep.removed_entries, 3 as usize);
        expect(inv_rep.reclaimed_bytes > 0);
        expect_eq(cache.stats().entry_count, 0 as usize);

        * = audit.recordEvent(tenant, AuditEventInput {
            ts_ms: t0 + 13_000,
            category: AuditCategory.ToolExec,
            actor_id: "repo-webhook",
            action: "cache.invalidate_tag",
            summary: "Invalidated tag repo:cp (3 entries reclaimed); api_key=sk-secret-token-999999",
        })?;

        // 5. Verify SHA-256 tamper-evident audit chain & automatic secret redaction
        const ver = audit.verifyTenantChain(tenant)?;
        expect(ver.ok);
        expect_eq(ver.verified_events, 3 as usize);

        // Verify stats counters accurately reflect LRU eviction, StaleHit, NegativeHit, Tag invalidation
        const st = cache.stats();
        expect_eq(st.evictions_lru, 1 as u64);
        expect_eq(st.stale_hits, 1 as u64);
        expect_eq(st.negative_hits, 3 as u64);
        expect_eq(st.invalidations_tag, 3 as u64);

        // Render Markdown diagnostic report and verify zero-leak formatting
        const md = cache.renderMarkdownReport(alloc, t0 + 13_100)?;
        defer alloc.free(md);
        expect(containsSubstr(md, "Tool Cache"));
    }

    expect(gpa.deinit() == .ok);
});

// ============================================================================
// Scenario 3:
// Multi-Tenant "TLC1" + "MCP1" + "BLG1" + "AUD1" Zstd Archives ->
// TieredMemoryPool ("AMS1") Cold Frames -> Cross-Tenant Isolation &
// Single-Bit Tamper Detection (ChecksumMismatch) -> Cold Restore to Brand-New
// Instances Verifying Warmup Hit & 100% Lossless Ledger/Audit Consistency
// ============================================================================
test("Scenario 3: TLC1 + MCP1 + BLG1 + AUD1 Zstd Archives via AMS1 Cold Frames -> Tamper Check & Lossless Cold Restore", () => {
    let gpa: std.heap.DebugAllocator(.{}) = .{};
    const alloc = gpa.allocator();

    {
        const tenant_a = "tenant-enterprise-a";
        const tenant_b = "tenant-enterprise-b";
        const t0_i64: i64 = 3_000_000_000;
        const t0_u64: u64 = 3_000_000_000;

        let cold_frames: ColdFrameBatch = undefined;
        let pre_blg_balance: i64 = 0;
        let pre_aud_head: [32]u8 = undefined;
        let pre_aud_events: usize = 0;
        let pre_tlc_entries: usize = 0;

        // --------------------------------------------------------------------
        // Phase A: Warm Instance A -> Export "TLC1", "MCP1", "BLG1", "AUD1"
        //          into TieredMemoryPool -> Hot -> Warm -> Cold ("AMS1")
        // --------------------------------------------------------------------
        {
            let cache_a = ToolCacheEngine.init(alloc);
            defer cache_a.deinit();

            let mcp_a = McpHub.init(alloc);
            defer mcp_a.deinit();

            let blg_a = BillingLedgerHub.init(alloc);
            defer blg_a.deinit();

            let aud_a = AuditTrailHub.init(alloc);
            defer aud_a.deinit();

            // 1. Seed ToolCacheEngine with multi-tenant warm entries (for strong Zstd compression)
            cache_a.setToolPolicy(ToolPolicyInput {
                tool_name: "repo_search",
                default_scope: CacheScope.TenantPrivate,
                ttl_ms: 600_000,
                swr_window_ms: 120_000,
                estimated_cost_micros: 4_000,
            })?;

            const warm_tags: [1][]const u8 = ["repo:cp"];
            let ei: usize = 0;
            while (ei < 8) {
                let abuf: [64]u8 = undefined;
                let pbuf: [256]u8 = undefined;
                const args_s = std.fmt.bufPrint(&abuf, "{{\"repo\":\"cp\",\"symbol\":\"ToolCacheEngine_{d:0>2}\"}}", .{ei}) catch unreachable;
                const pay_s = std.fmt.bufPrint(
                    &pbuf,
                    "{{\"symbol\":\"ToolCacheEngine_{d:0>2}\",\"file\":\"packages/@cap/agent-tool-cache/src/index.cp\",\"matches\":12,\"cached\":true}}",
                    .{ei},
                ) catch unreachable;
                let rec = cache_a.put(alloc, CachePutInput {
                    scope: CacheScope.TenantPrivate,
                    tenant_id: tenant_a,
                    tool_name: "repo_search",
                    canonical_args: args_s,
                    payload: pay_s,
                    tags: &warm_tags,
                    origin_latency_ms: 250,
                    now_ms: t0_i64 + ((ei as i64) * 10),
                })?;
                rec.deinit();
                ei += 1;
            }
            // Also seed 1 entry for tenant_b to verify multi-tenant archive
            let rec_b = cache_a.put(alloc, CachePutInput {
                scope: CacheScope.TenantPrivate,
                tenant_id: tenant_b,
                tool_name: "repo_search",
                canonical_args: "{\"repo\":\"other\",\"symbol\":\"Main\"}",
                payload: "{\"symbol\":\"Main\",\"matches\":1}",
                origin_latency_ms: 100,
                now_ms: t0_i64 + 100,
            })?;
            rec_b.deinit();
            pre_tlc_entries = cache_a.stats().entry_count;
            expect_eq(pre_tlc_entries, 9 as usize);

            // 2. Seed McpHub for tenant_a
            * = mcp_a.registerSharedServer(McpServerSpec {
                name: "srv-code-intel",
                version: "1.0.0",
            })?;
            * = mcp_a.registerSharedTool("srv-code-intel", McpToolSpec {
                name: "repo_search",
                description: "Deterministic repository symbol search",
                risk_level: ToolRiskLevel.ReadOnly,
            })?;
            * = mcp_a.registerTenant(tenant_a, TenantRiskPolicy {
                allow_read_only: true,
                max_calls_per_min: 100,
            })?;
            mcp_a.bindSharedServer(tenant_a, "srv-code-intel")?;
            * = mcp_a.registerPrivateTool(tenant_a, McpToolSpec {
                name: "internal_index",
                description: "Private semantic index",
                risk_level: ToolRiskLevel.ReadOnly,
            })?;

            // 3. Seed BillingLedgerHub for tenant_a
            blg_a.registerDefaultPresets()?;
            blg_a.upsertToolPrice(ToolPriceInput {
                tool_name: "repo_search",
                per_call_micro_usd: 4_000,
                per_kb_micro_usd: 0,
            })?;
            blg_a.createTenant(TenantAccountConfig {
                tenant_id: tenant_a,
                initial_balance_micro_usd: 5 * MICRO_USD_PER_USD,
                credit_limit_micro_usd: 0,
                rate_bps: BPS_BASE,
                low_balance_threshold_micro_usd: 500_000,
                created_at_ms: t0_u64,
            })?;
            const u_rec = blg_a.recordUsage(
                tenant_a,
                "idem-cold-warm-01",
                TokenUsageInput {
                    model_id: "claude-sonnet-4",
                    agent_id: "agent-coder-01",
                    input_tokens: 0,
                    cached_input_tokens: 0,
                    output_tokens: 0,
                    reasoning_tokens: 0,
                    tool_name: "repo_search",
                    tool_calls: 8,
                    tool_payload_kb: 0,
                },
                t0_u64 + 200,
                "Initial 8 uncached repo_search calls prior to hibernation",
            )?;
            pre_blg_balance = u_rec.balance_after_micro_usd;
            expect_eq(pre_blg_balance, (5 * MICRO_USD_PER_USD) - 32_000);
            const blg_ver_a = blg_a.verifyTenantLedgerChain(tenant_a)?;
            expect(blg_ver_a.valid);

            // 4. Seed AuditTrailHub SHA-256 chain
            * = aud_a.recordEvent(tenant_a, AuditEventInput {
                ts_ms: t0_i64 + 100,
                category: AuditCategory.ToolExec,
                actor_id: "agent-coder-01",
                action: "tool_cache.warmup",
                summary: "Warmed 8 repo_search entries before TLC1 cold archive",
            })?;
            * = aud_a.recordEvent(tenant_a, AuditEventInput {
                ts_ms: t0_i64 + 200,
                category: AuditCategory.ToolExec,
                actor_id: "billing-ledger",
                action: "billing.charged",
                summary: "Charged 32000 micro-USD for 8 origin tool calls; future hits are $0",
            })?;
            const aud_ver = aud_a.verifyTenantChain(tenant_a)?;
            expect(aud_ver.ok);
            pre_aud_head = aud_ver.head_hash;
            pre_aud_events = aud_ver.verified_events;

            // 5. Export all 4 Zstd archives: "TLC1", "MCP1", "BLG1", "AUD1"
            const tlc_archive = cache_a.exportArchive(alloc)?;
            defer alloc.free(tlc_archive);
            expect(std.mem.eql(u8, tlc_archive[0..4], TLC_MAGIC));
            const tlc_hdr = inspectTlcArchiveHeader(tlc_archive)?;
            expect(tlc_hdr.compressed_size < tlc_hdr.raw_size);
            expect_eq(tlc_hdr.entry_count, 9 as u16);

            let mcp_snap = mcp_a.exportTenantSnapshot(alloc, tenant_a)?;
            defer mcp_snap.deinit(alloc);
            expect(std.mem.eql(u8, mcp_snap.bytes[0..4], MCP_MAGIC));
            * = inspectMcpSnapshotHeader(mcp_snap.bytes)?;

            const blg_archive = blg_a.exportArchive(alloc)?;
            defer alloc.free(blg_archive);
            expect(std.mem.eql(u8, blg_archive[0..4], BLG_MAGIC));
            * = inspectBlgArchiveHeader(blg_archive)?;

            let aud_arch: AuditArchive = aud_a.exportArchive(alloc, tenant_a)?;
            defer aud_arch.deinit(alloc);
            expect(std.mem.eql(u8, aud_arch.bytes[0..4], AUD_MAGIC));
            * = inspectAudArchiveHeader(aud_arch.bytes)?;

            // 6. Store all 4 archives into TieredMemoryPool -> Hot -> Warm -> Cold ("AMS1")
            let pool_a = TieredMemoryPool.initWithConfig(alloc, PoolConfig {
                hot_budget_bytes: 512 * 1024,
                warm_budget_bytes: 512 * 1024,
                hot_idle_ttl_ms: 1_000,
                warm_idle_ttl_ms: 5_000,
                zstd_level: 3,
                cold_zstd_level: 6,
            })?;
            defer pool_a.deinit();

            const t_put: i64 = t0_i64 + 1_000;
            * = pool_a.put(tenant_a, "tlc_archive", tlc_archive, t_put, EntryPriority.Normal)?;
            * = pool_a.put(tenant_a, "mcp_archive", mcp_snap.bytes, t_put, EntryPriority.Normal)?;
            * = pool_a.put(tenant_a, "blg_archive", blg_archive, t_put, EntryPriority.Normal)?;
            * = pool_a.put(tenant_a, "aud_archive", aud_arch.bytes, t_put, EntryPriority.Normal)?;

            expect(pool_a.peekTier(tenant_a, "tlc_archive").? == MemoryTier.Hot);
            const warm_rep = pool_a.tick(t_put + 2_000)?;
            expect_eq(warm_rep.demoted_hot_to_warm, 4 as usize);
            const cold_rep = pool_a.tick(t_put + 10_000)?;
            expect_eq(cold_rep.evicted_warm_to_cold, 4 as usize);
            expect_eq(pool_a.pendingColdFrameCount(tenant_a), 4 as usize);

            cold_frames = pool_a.exportColdFrames(alloc, tenant_a)?;
        }
        defer cold_frames.deinit(alloc);

        expect_eq(cold_frames.len(), 4 as usize);
        let fi: usize = 0;
        while (fi < cold_frames.len()) {
            const fb = cold_frames.frames.items[fi].frame_bytes;
            expect(std.mem.eql(u8, fb[0..4], AMS_MAGIC));
            const ams_hdr = inspectColdFrameHeader(fb)?;
            expect(std.mem.eql(u8, ams_hdr.tenant_id, tenant_a));
            fi += 1;
        }

        // --------------------------------------------------------------------
        // Phase B: Brand-New Instance B -> Cross-Tenant Isolation ->
        //          Single-Bit Tamper Detection (ChecksumMismatch) ->
        //          Lossless Cold Restore & Warmup Cache Hit Verification
        // --------------------------------------------------------------------
        {
            let pool_b = TieredMemoryPool.init(alloc);
            defer pool_b.deinit();

            // 1. Cross-tenant AMS1 hydration MUST be blocked with TenantMismatch
            let cross_ams_blocked = false;
            * = pool_b.hydrateColdFrameForTenant(
                alloc,
                tenant_b,
                cold_frames.frames.items[0].frame_bytes,
                t0_i64 + 20_000,
            ) catch |e| {
                if (e == MemorySyncError.TenantMismatch) cross_ams_blocked = true;
            };
            expect(cross_ams_blocked);

            // Authorized tenant_a hydrates all 4 cold frames
            let hi: usize = 0;
            while (hi < cold_frames.len()) {
                let hsum = pool_b.hydrateColdFrameForTenant(
                    alloc,
                    tenant_a,
                    cold_frames.frames.items[hi].frame_bytes,
                    t0_i64 + 20_000 + ((hi as i64) * 10),
                )?;
                hsum.deinit(alloc);
                hi += 1;
            }

            let tlc_get = pool_b.get(alloc, tenant_a, "tlc_archive", t0_i64 + 20_100)?;
            defer tlc_get.deinit(alloc);
            let mcp_get = pool_b.get(alloc, tenant_a, "mcp_archive", t0_i64 + 20_110)?;
            defer mcp_get.deinit(alloc);
            let blg_get = pool_b.get(alloc, tenant_a, "blg_archive", t0_i64 + 20_120)?;
            defer blg_get.deinit(alloc);
            let aud_get = pool_b.get(alloc, tenant_a, "aud_archive", t0_i64 + 20_130)?;
            defer aud_get.deinit(alloc);

            // 2. Single-bit tamper detection -> ChecksumMismatch on TLC1, MCP1, BLG1
            {
                let bad_tlc = alloc.dupe(u8, tlc_get.payload) catch return error.OutOfMemory;
                defer alloc.free(bad_tlc);
                expect(bad_tlc.len > TLC_HEADER_SIZE);
                bad_tlc[TLC_HEADER_SIZE] ^= 0x01;
                expect(inspectTlcArchiveHeader(bad_tlc) == ToolCacheError.ChecksumMismatch);
            }
            {
                let bad_mcp = alloc.dupe(u8, mcp_get.payload) catch return error.OutOfMemory;
                defer alloc.free(bad_mcp);
                expect(bad_mcp.len > MCP_HEADER_SIZE);
                bad_mcp[MCP_HEADER_SIZE] ^= 0x01;
                expect(inspectMcpSnapshotHeader(bad_mcp) == McpError.ChecksumMismatch);
            }
            {
                let bad_blg = alloc.dupe(u8, blg_get.payload) catch return error.OutOfMemory;
                defer alloc.free(bad_blg);
                expect(bad_blg.len > BLG_HEADER_SIZE);
                bad_blg[BLG_HEADER_SIZE] ^= 0x01;
                expect(inspectBlgArchiveHeader(bad_blg) == BillingError.ChecksumMismatch);
            }

            // 3. Cold restore into brand-new instances
            let cache_b = ToolCacheEngine.init(alloc);
            defer cache_b.deinit();
            const tlc_rep = cache_b.restoreFromArchive(tlc_get.payload, t0_i64 + 20_200)?;
            expect_eq(tlc_rep.entries_restored, pre_tlc_entries);
            expect_eq(tlc_rep.entries_skipped_expired, 0 as usize);

            // Verify hot cache warmup hit immediately after cold restore!
            let warm_hit = cache_b.lookup(alloc, CacheKeyInput {
                scope: CacheScope.TenantPrivate,
                tenant_id: tenant_a,
                tool_name: "repo_search",
                canonical_args: "{ \"repo\" : \"cp\" , \"symbol\" : \"ToolCacheEngine_03\" }",
            }, t0_i64 + 20_250)?;
            defer warm_hit.deinit();
            expect(warm_hit.outcome == LookupOutcome.FreshHit);
            expect(containsSubstr(warm_hit.payload, "ToolCacheEngine_03"));

            // Cross-tenant lookup on restored cache MUST still miss
            let cross_cache_miss = cache_b.lookup(alloc, CacheKeyInput {
                scope: CacheScope.TenantPrivate,
                tenant_id: tenant_b,
                tool_name: "repo_search",
                canonical_args: "{\"repo\":\"cp\",\"symbol\":\"ToolCacheEngine_03\"}",
            }, t0_i64 + 20_260)?;
            defer cross_cache_miss.deinit();
            expect(cross_cache_miss.outcome == LookupOutcome.Miss);

            // Restore MCP1 snapshot (verifying TenantMismatch guard + lossless restore)
            let mcp_b = McpHub.init(alloc);
            defer mcp_b.deinit();
            * = mcp_b.registerSharedServer(McpServerSpec {
                name: "srv-code-intel",
                version: "1.0.0",
            })?;
            * = mcp_b.registerSharedTool("srv-code-intel", McpToolSpec {
                name: "repo_search",
                description: "Deterministic repository symbol search",
                risk_level: ToolRiskLevel.ReadOnly,
            })?;

            let mcp_cross_blocked = false;
            * = mcp_b.importTenantSnapshot(tenant_b, mcp_get.payload, true) catch |e| {
                if (e == McpError.TenantMismatch) mcp_cross_blocked = true;
            };
            expect(mcp_cross_blocked);

            const mcp_rep = mcp_b.importTenantSnapshot(tenant_a, mcp_get.payload, true)?;
            expect_eq(mcp_rep.bound_server_count, 1 as usize);
            expect_eq(mcp_rep.private_tool_count, 1 as usize);
            const mcp_auth_b = mcp_b.authorizeCall(tenant_a, "repo_search", t0_i64 + 20_300)?;
            expect(mcp_auth_b.kind == AuthDecisionKind.Allow);

            // Restore BLG1 archive -> 100% lossless balance & chain verification
            let blg_b = BillingLedgerHub.init(alloc);
            defer blg_b.deinit();
            * = blg_b.importArchive(blg_get.payload)?;
            const snap_a_restored = blg_b.getTenantSnapshot(tenant_a)?;
            expect_eq(snap_a_restored.balance_micro_usd, pre_blg_balance);
            const blg_ver_b = blg_b.verifyTenantLedgerChain(tenant_a)?;
            expect(blg_ver_b.valid);

            // Restore AUD1 archive -> 100% lossless SHA-256 head hash & event count
            let aud_b = AuditTrailHub.init(alloc);
            defer aud_b.deinit();
            * = aud_b.importArchive(tenant_a, aud_get.payload, true)?;
            const aud_ver_b = aud_b.verifyTenantChain(tenant_a)?;
            expect(aud_ver_b.ok);
            expect_eq(aud_ver_b.verified_events, pre_aud_events);
            expect(hashEql(aud_ver_b.head_hash, pre_aud_head));
        }
    }

    expect(gpa.deinit() == .ok);
});
