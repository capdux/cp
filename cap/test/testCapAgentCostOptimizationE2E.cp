// Multi-Tenant LLM Cost & Context Optimization Full-Pipeline E2E Test (Batch 82a)
// Exercises 4 pure-CP, zero-FFI packages in a single unified workflow under
// `std.heap.DebugAllocator(.{})` with strict 0-bytes-leaked verification:
//   1. @cap/agent-context-router — Adaptive token-budget context compactor, SHA-256
//                                  prompt prefix cache planner, multi-tenant exact +
//                                  3-gram Jaccard semantic cache, and RFC 8878 Zstd ("CTX1") archive
//   2. @cap/usage-ledger         — Integer micro-USD multi-tenant billing & monthly budget cap
//   3. @cap/agent-audit-trail    — Tamper-evident SHA-256 hash chain, automatic secret redaction,
//                                  and RFC 8878 Zstd ("AUD1") compliance archive
//   4. @cap/agent-memory-sync    — Hot -> Warm -> Cold tiered compression & "AMS1" cold hydration
//
// Scenarios:
//   1. Adaptive Context Compaction + Prefix Cache Alignment + Exact/Semantic Cache Cost-Saving Loop
//   2. Multi-Tenant Cache Isolation + Monthly Budget Block + Auto-Redacted Audit Chain
//   3. "CTX1" + "AUD1" Archives -> TieredMemoryPool Hot/Warm/Cold -> Cross-Instance Hydration

const std = @import("std");
import { test, expect, expect_eq } from "cap:test";

import {
    CTX_MAGIC,
    BPS_SCALE,
    RouterError,
    MessageRole,
    ChatMessage,
    PrefixBustReason,
    CacheHitKind,
    CachePutInput,
    CompactionPolicy,
    PrefixCachePlanner,
    ContextRouterHub,
    compactContextToBudget,
    inspectArchiveHeader as inspectCtxArchiveHeader,
} from "@cap/agent-context-router";

import {
    UsageLedgerError,
    ModelPrice,
    UsageLedger,
} from "@cap/usage-ledger";

import {
    AUD_MAGIC,
    REDACTED_MARKER,
    AuditCategory,
    AuditEventInput,
    AuditTrailHub,
    hashEql,
    inspectArchiveHeader as inspectAuditArchiveHeader,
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

fn buildLargeToolLog(alloc: std.mem.Allocator, tag: []const u8, lines: usize): []u8! {
    let buf: std.ArrayListUnmanaged(u8) = .empty;
    errdefer buf.deinit(alloc);

    let i: usize = 0;
    while (i < lines) {
        let line_buf: [160]u8 = undefined;
        const line = std.fmt.bufPrint(
            &line_buf,
            "[{s}] row={d:0>3} service=billing-worker latency_ms=42 status=200 payload=metrics_window_snapshot_ok\n",
            .{ tag, i },
        ) catch unreachable;
        buf.appendSlice(alloc, line) catch return error.OutOfMemory;
        i += 1;
    }
    return buf.toOwnedSlice(alloc) catch return error.OutOfMemory;
}

// ============================================================================
// Scenario 1: Adaptive Compaction + Prefix Cache Alignment + Cache Cost Loop
// ============================================================================

test("1. Cost Optimization E2E — Context Compaction + Prefix Cache Alignment + Exact/Semantic Cache Loop", () => {
    let gpa: std.heap.DebugAllocator(.{}) = .init;
    const alloc = gpa.allocator();

    {
        // --------------------------------------------------------------------
        // Part A: 8-turn conversation with oversized historical tool outputs ->
        //         adaptive token-budget compaction preserves System + recent turns
        // --------------------------------------------------------------------
        const sys_prompt = "You are a production SRE and cost-optimization agent. Always cite exact metrics and keep answers concise.";
        const big_tool_1 = buildLargeToolLog(alloc, "kubectl-logs-turn1", 28)?;
        defer alloc.free(big_tool_1);
        const big_tool_2 = buildLargeToolLog(alloc, "promql-dump-turn3", 28)?;
        defer alloc.free(big_tool_2);
        const big_tool_3 = buildLargeToolLog(alloc, "trace-export-turn5", 24)?;
        defer alloc.free(big_tool_3);

        const conv: [20]ChatMessage = [
            // Leading System Prompt
            ChatMessage { role: .System, content: sys_prompt, name: "" },
            // Turn 1 (with huge tool output)
            ChatMessage { role: .User, content: "Turn 1: inspect ingress gateway error spikes in cluster us-east-1.", name: "" },
            ChatMessage { role: .Tool, content: big_tool_1, name: "kubectl_logs" },
            ChatMessage { role: .Assistant, content: "Turn 1 summary: ingress error rate stayed under 0.1%.", name: "" },
            // Turn 2
            ChatMessage { role: .User, content: "Turn 2: check database connection pool saturation for billing.", name: "" },
            ChatMessage { role: .Assistant, content: "Turn 2 summary: pgbouncer pool is at 62% utilization.", name: "" },
            // Turn 3 (with huge tool output)
            ChatMessage { role: .User, content: "Turn 3: fetch Prometheus p99 latency histograms across payment workers.", name: "" },
            ChatMessage { role: .Tool, content: big_tool_2, name: "promql_query" },
            ChatMessage { role: .Assistant, content: "Turn 3 summary: payment worker p99 is 48ms, within SLO.", name: "" },
            // Turn 4
            ChatMessage { role: .User, content: "Turn 4: review Redis cache eviction rate over the past hour.", name: "" },
            ChatMessage { role: .Assistant, content: "Turn 4 summary: Redis evictions are zero with 71% memory used.", name: "" },
            // Turn 5 (with huge tool output)
            ChatMessage { role: .User, content: "Turn 5: export slow distributed traces from checkout pipeline.", name: "" },
            ChatMessage { role: .Tool, content: big_tool_3, name: "trace_dump" },
            ChatMessage { role: .Assistant, content: "Turn 5 summary: checkout spans show 12ms spent in fraud check.", name: "" },
            // Turn 6
            ChatMessage { role: .User, content: "Turn 6: check Kafka consumer lag for ledger-events topic.", name: "" },
            ChatMessage { role: .Assistant, content: "Turn 6 summary: consumer lag is steady at 14 messages.", name: "" },
            // Turn 7 (recent protected turn)
            ChatMessage { role: .User, content: "Turn 7: compare current token spend against yesterday's baseline.", name: "" },
            ChatMessage { role: .Assistant, content: "Turn 7 summary: token spend dropped 38% after prefix alignment.", name: "" },
            // Turn 8 (latest protected turn)
            ChatMessage { role: .User, content: "Turn 8: produce the final executive cost optimization checklist.", name: "" },
            ChatMessage { role: .Assistant, content: "Turn 8 summary: enable prefix caching, compact tool outputs, and enforce tenant caps.", name: "" },
        ];

        let compacted = compactContextToBudget(alloc, &conv, CompactionPolicy {
            max_context_tokens: 420,
            keep_recent_turns: 2,
            max_tool_output_chars: 320,
            tool_head_chars: 120,
            tool_tail_chars: 120,
        })?;
        defer compacted.deinit(alloc);

        expect(compacted.saved_tokens > 0).toBe(true);
        expect(compacted.final_tokens <= 420).toBe(true);
        expect(compacted.original_tokens > compacted.final_tokens).toBe(true);
        expect(compacted.truncated_messages >= 1).toBe(true);
        expect(compacted.dropped_turns >= 1).toBe(true);

        // Leading System Prompt must remain completely intact
        expect(compacted.messages.len >= 5).toBe(true);
        expect(compacted.messages[0].role == .System).toBe(true);
        expect(std.mem.eql(u8, compacted.messages[0].content, sys_prompt)).toBe(true);

        // Most recent 2 turns (Turn 7 & Turn 8) must remain completely intact at tail
        const n = compacted.messages.len;
        expect(compacted.messages[n - 4].role == .User).toBe(true);
        expect(containsSubstr(compacted.messages[n - 4].content, "Turn 7:")).toBe(true);
        expect(compacted.messages[n - 3].role == .Assistant).toBe(true);
        expect(containsSubstr(compacted.messages[n - 3].content, "Turn 7 summary:")).toBe(true);
        expect(compacted.messages[n - 2].role == .User).toBe(true);
        expect(containsSubstr(compacted.messages[n - 2].content, "Turn 8:")).toBe(true);
        expect(compacted.messages[n - 1].role == .Assistant).toBe(true);
        expect(containsSubstr(compacted.messages[n - 1].content, "Turn 8 summary:")).toBe(true);

        // --------------------------------------------------------------------
        // Part B: PrefixCachePlanner — multi-turn prefix reuse + SystemPromptChanged drift
        // --------------------------------------------------------------------
        let planner = PrefixCachePlanner.init(alloc);
        defer planner.deinit();

        const tools: [2][]const u8 = [
            "{\"name\":\"kubectl_logs\",\"parameters\":{\"type\":\"object\",\"properties\":{\"pod\":{\"type\":\"string\"}}}}",
            "{\"name\":\"promql_query\",\"parameters\":{\"type\":\"object\",\"properties\":{\"expr\":{\"type\":\"string\"}}}}",
        ];

        const turn1_msgs: [2]ChatMessage = [
            ChatMessage { role: .User, content: "Inspect ingress error rates in cluster us-east-1.", name: "" },
            ChatMessage { role: .Assistant, content: "Ingress error rate is 0.04% across all 6 replicas.", name: "" },
        ];
        const plan1 = planner.plan("sess-cost-e2e", sys_prompt, &tools, &turn1_msgs)?;
        expect(plan1.prefix_reused).toBe(false);
        expect(plan1.prefix_busted).toBe(false);
        expect(plan1.bust_reason == .FirstTurn).toBe(true);
        expect_eq(plan1.cached_prefix_tokens, 0 as u64);
        expect_eq(plan1.uncached_suffix_tokens, plan1.total_tokens);

        // Turn 2 appends a new user message with identical system prompt + tools -> prefix hit!
        const turn2_msgs: [3]ChatMessage = [
            turn1_msgs[0],
            turn1_msgs[1],
            ChatMessage { role: .User, content: "Now check p99 latency for the billing-worker deployment.", name: "" },
        ];
        const plan2 = planner.plan("sess-cost-e2e", sys_prompt, &tools, &turn2_msgs)?;
        expect(plan2.prefix_reused).toBe(true);
        expect(plan2.prefix_busted).toBe(false);
        expect(plan2.bust_reason == .None).toBe(true);
        expect_eq(plan2.shared_prefix_messages, 2 as usize);
        expect_eq(plan2.cached_prefix_tokens, plan1.total_tokens);
        expect(plan2.estimated_cache_hit_bps > 5000).toBe(true);
        expect(std.mem.eql(u8, &plan2.base_prefix_sha256_hex, &plan1.base_prefix_sha256_hex)).toBe(true);

        // Turn 3 mutates system prompt (e.g. injecting a timestamp) -> SystemPromptChanged drift!
        const drifted_sys = "You are a production SRE agent. Current UTC timestamp: 2026-12-18T01:33:05Z.";
        const plan3 = planner.plan("sess-cost-e2e", drifted_sys, &tools, &turn2_msgs)?;
        expect(plan3.prefix_reused).toBe(false);
        expect(plan3.prefix_busted).toBe(true);
        expect(plan3.bust_reason == .SystemPromptChanged).toBe(true);
        expect_eq(plan3.cached_prefix_tokens, 0 as u64);
        expect(!std.mem.eql(u8, &plan3.base_prefix_sha256_hex, &plan1.base_prefix_sha256_hex)).toBe(true);

        const pstats = planner.stats();
        expect_eq(pstats.tracked_sessions, 1 as usize);
        expect_eq(pstats.total_plans, 3 as u64);
        expect_eq(pstats.reused_plans, 1 as u64);
        expect_eq(pstats.busted_plans, 1 as u64);

        // --------------------------------------------------------------------
        // Part C: ExactHit & SemanticHit zero-upstream loop + UsageLedger miss-only billing
        // --------------------------------------------------------------------
        let hub = ContextRouterHub.init(alloc);
        defer hub.deinit();

        let ledger = UsageLedger.init(alloc);
        defer ledger.deinit();

        ledger.setModelPrice(ModelPrice {
            model: "claude-sonnet-4",
            input_micro_usd_per_1k: 3_000,
            cached_input_micro_usd_per_1k: 300,
            output_micro_usd_per_1k: 15_000,
        })?;

        const tenant = "tenant-cost-opt";
        const model = "claude-sonnet-4";
        const month_start_sec: i64 = 1_760_000_000;
        const monthly_cap: u64 = 200_000;
        const now_ms: i64 = 1_760_000_010_000;
        let upstream_calls: u64 = 0;

        const q1 = "How do we enable multi tenant prompt prefix caching for production AI agents?";
        const cached_answer = "Keep system prompt and tool schemas immutable, append messages monotonically, and route repeated queries through ContextRouterHub.";

        // Request 1: Cache Miss -> invoke upstream + bill UsageLedger + populate cache
        let r1 = hub.lookupCache(tenant, model, q1, now_ms, 0, alloc)?;
        defer r1.deinit(alloc);
        expect(r1.kind == .Miss).toBe(true);

        upstream_calls += 1;
        // Bill only on Miss: 2000 uncached in (6000) + 1000 cached in (300) + 500 out (7500) = 13800 micro-USD
        const u1 = ledger.recordUsage(tenant, "router-gw", model, 2_000, 1_000, 500, month_start_sec + 10)?;
        const e1 = ledger.getEntry(u1).?;
        expect_eq(e1.cost_micro_usd, 13_800 as u64);

        * = hub.putCache(CachePutInput {
            tenant_id: tenant,
            model_id: model,
            query_text: q1,
            response_text: cached_answer,
            prompt_tokens: 3_000,
            completion_tokens: 500,
            now_ms: now_ms,
            ttl_ms: 600_000,
        })?;

        // Request 2: Case/punctuation variant -> ExactHit (0 upstream calls, 0 UsageLedger charges)
        const q2 = "  HOW DO WE ENABLE multi tenant prompt prefix caching for production AI agents!!! ";
        let r2 = hub.lookupCache(tenant, model, q2, now_ms + 500, 0, alloc)?;
        defer r2.deinit(alloc);
        expect(r2.kind == .ExactHit).toBe(true);
        expect_eq(r2.similarity_bps, BPS_SCALE);
        expect(std.mem.eql(u8, r2.response_text, cached_answer)).toBe(true);
        expect_eq(r2.saved_prompt_tokens, 3_000 as u64);
        expect_eq(r2.saved_completion_tokens, 500 as u64);

        // Request 3: Near-duplicate phrasing -> SemanticHit (0 upstream calls, 0 UsageLedger charges)
        const q3 = "How do we enable multi tenant prompt prefix caching for production enterprise AI agents?";
        let r3 = hub.lookupCache(tenant, model, q3, now_ms + 1_000, 0, alloc)?;
        defer r3.deinit(alloc);
        expect(r3.kind == .SemanticHit).toBe(true);
        expect(r3.similarity_bps >= 6500).toBe(true);
        expect(std.mem.eql(u8, r3.response_text, cached_answer)).toBe(true);
        expect_eq(r3.saved_prompt_tokens, 3_000 as u64);
        expect_eq(r3.saved_completion_tokens, 500 as u64);

        // Verify strictly 1 upstream call and 1 UsageLedger charge across all 3 requests
        expect_eq(upstream_calls, 1 as u64);
        const rem_budget = ledger.checkMonthlyLimit(tenant, month_start_sec, monthly_cap)?;
        expect_eq(rem_budget, monthly_cap - 13_800);

        const tstats = hub.tenantStats(tenant)?;
        expect_eq(tstats.active_entries, 1 as usize);
        expect_eq(tstats.exact_hits, 1 as u64);
        expect_eq(tstats.semantic_hits, 1 as u64);
        expect_eq(tstats.saved_prompt_tokens, 6_000 as u64);
        expect_eq(tstats.saved_completion_tokens, 1_000 as u64);
    }

    expect(gpa.deinit() == .ok).toBe(true);
});

// ============================================================================
// Scenario 2: Multi-Tenant Cache Isolation + Monthly Budget Block + Audit
// ============================================================================

test("2. Cost Optimization E2E — Multi-Tenant Cache Isolation + Monthly Budget Block + Redacted Audit Chain", () => {
    let gpa: std.heap.DebugAllocator(.{}) = .init;
    const alloc = gpa.allocator();

    {
        let hub = ContextRouterHub.init(alloc);
        defer hub.deinit();

        let ledger = UsageLedger.init(alloc);
        defer ledger.deinit();

        let audit = AuditTrailHub.init(alloc);
        defer audit.deinit();
        expect(audit.isAutoRedact()).toBe(true);

        ledger.setModelPrice(ModelPrice {
            model: "claude-sonnet-4",
            input_micro_usd_per_1k: 3_000,
            cached_input_micro_usd_per_1k: 300,
            output_micro_usd_per_1k: 15_000,
        })?;

        const model = "claude-sonnet-4";
        const now_ms: i64 = 1_760_100_000_000;
        const month_start_sec: i64 = 1_760_000_000;
        const sensitive_query = "Summarize Q4 board revenue projection and confidential enterprise margin targets";
        const tenant_a_secret_resp = "CONFIDENTIAL tenant-a: projected ARR $48.2M, gross margin 81.4%, pending M&A close.";

        // 1. tenant-a caches a sensitive business response
        * = hub.putCache(CachePutInput {
            tenant_id: "tenant-a",
            model_id: model,
            query_text: sensitive_query,
            response_text: tenant_a_secret_resp,
            prompt_tokens: 4_000,
            completion_tokens: 1_000,
            now_ms: now_ms,
            ttl_ms: 3_600_000,
        })?;

        // tenant-a gets ExactHit on its own cached entry
        let hit_a = hub.lookupCache("tenant-a", model, sensitive_query, now_ms + 100, 0, alloc)?;
        defer hit_a.deinit(alloc);
        expect(hit_a.kind == .ExactHit).toBe(true);
        expect(std.mem.eql(u8, hit_a.response_text, tenant_a_secret_resp)).toBe(true);

        // 2. Physical tenant isolation: tenant-b asking the EXACT SAME query MUST Miss
        let miss_b_exact = hub.lookupCache("tenant-b", model, sensitive_query, now_ms + 200, 0, alloc)?;
        defer miss_b_exact.deinit(alloc);
        expect(miss_b_exact.kind == .Miss).toBe(true);
        expect_eq(miss_b_exact.response_text.len, 0 as usize);

        // Even after tenant-b has its own active bucket, tenant-b STILL cannot match tenant-a
        * = hub.putCache(CachePutInput {
            tenant_id: "tenant-b",
            model_id: model,
            query_text: "List public holidays for EMEA support rotation schedule",
            response_text: "Public holiday calendar for EMEA Q4 rotation.",
            prompt_tokens: 500,
            completion_tokens: 100,
            now_ms: now_ms + 250,
            ttl_ms: 3_600_000,
        })?;

        let miss_b_again = hub.lookupCache("tenant-b", model, sensitive_query, now_ms + 300, 0, alloc)?;
        defer miss_b_again.deinit(alloc);
        expect(miss_b_again.kind == .Miss).toBe(true);
        expect_eq(miss_b_again.response_text.len, 0 as usize);

        // 3. Monthly budget enforcement for tenant-a (cap = 25,000 micro-USD)
        const tenant_a_cap: u64 = 25_000;
        const rem0 = ledger.checkMonthlyLimit("tenant-a", month_start_sec, tenant_a_cap)?;
        expect_eq(rem0, tenant_a_cap);

        // Record Miss #1: 4000 in (12,000) + 0 cached + 1000 out (15,000) = 27,000 micro-USD (> 25,000 cap)
        const u_a = ledger.recordUsage("tenant-a", "agent-fin", model, 4_000, 0, 1_000, month_start_sec + 60)?;
        const e_a = ledger.getEntry(u_a).?;
        expect_eq(e_a.cost_micro_usd, 27_000 as u64);

        // Budget guard must return UsageLedgerError.Exceeded
        const limit_res = ledger.checkMonthlyLimit("tenant-a", month_start_sec, tenant_a_cap);
        expect(limit_res == UsageLedgerError.Exceeded).toBe(true);

        // 4. Record blocked budget event with embedded credentials into AuditTrailHub (auto-redacted)
        * = audit.recordEvent("tenant-a", AuditEventInput {
            ts_ms: now_ms + 400,
            category: .BudgetEvent,
            actor_id: "cost-guard",
            action: "budget:monthly_limit_exceeded",
            summary: "blocked upstream call for tenant-a spend=27000 cap=25000 auth=Bearer eyJhbGciOiJIUzI1NiJ9.secretpayload.sig api_key=sk-live-9876543210abcdef9876543210abcdef",
        })?;

        * = audit.recordEvent("tenant-a", AuditEventInput {
            ts_ms: now_ms + 500,
            category: .BudgetEvent,
            actor_id: "cost-guard",
            action: "router:cache_only_fallback",
            summary: "switched tenant-a to cache-only fallback mode until monthly quota reset",
        })?;

        // Verify redaction removed raw credentials while preserving audit chain integrity
        const ev0 = audit.getEvent("tenant-a", 0)?;
        expect(containsSubstr(ev0.summary, REDACTED_MARKER)).toBe(true);
        expect(containsSubstr(ev0.summary, "sk-live-9876543210abcdef")).toBe(false);
        expect(containsSubstr(ev0.summary, "eyJhbGciOiJIUzI1NiJ9")).toBe(false);

        const verify_rep = audit.verifyTenantChain("tenant-a")?;
        expect(verify_rep.ok).toBe(true);
        expect_eq(verify_rep.verified_events, 2 as usize);
    }

    expect(gpa.deinit() == .ok).toBe(true);
});

// ============================================================================
// Scenario 3: "CTX1" + "AUD1" -> TieredMemoryPool Cold Sleep -> Fresh Hydrate
// ============================================================================

test("3. Cost Optimization E2E — CTX1 + AUD1 Archives via TieredMemoryPool Cold Sleep & Cross-Instance Hydrate", () => {
    let gpa: std.heap.DebugAllocator(.{}) = .init;
    const alloc = gpa.allocator();

    {
        const tenant = "tenant-cost-vault";
        const model = "claude-sonnet-4";
        let orig_head_hash: [32]u8 = undefined;
        let cold_frames: ColdFrameBatch = ColdFrameBatch.empty();
        let ctx_raw_bytes: usize = 0;
        let ctx_frame_bytes: usize = 0;
        let aud_raw_bytes: usize = 0;
        let aud_frame_bytes: usize = 0;
        let ams_total_raw: usize = 0;
        let ams_total_frame: usize = 0;

        const target_query = "How should we configure zero downtime rolling upgrades for multi tenant agent workers?";
        const target_resp = "Use blue-green worker pools, drain in-flight Actor mailboxes, checkpoint CTX1/AUD1 state into TieredMemoryPool cold frames, and switch ingress traffic gradually.";

        // --------------------------------------------------------------------
        // Phase A: Instance A builds ContextRouterHub cache + 10-event AuditTrailHub,
        // exports "CTX1" & "AUD1", pushes through Hot -> Warm -> Cold ("AMS1")
        // --------------------------------------------------------------------
        {
            let hub_a = ContextRouterHub.init(alloc);
            defer hub_a.deinit();

            const t0: i64 = 1_760_200_000_000;
            * = hub_a.putCache(CachePutInput {
                tenant_id: tenant,
                model_id: model,
                query_text: target_query,
                response_text: target_resp,
                prompt_tokens: 2_400,
                completion_tokens: 600,
                now_ms: t0,
                ttl_ms: 86_400_000,
            })?;

            // Populate 7 additional rich structured entries so Zstd compression ratio is realistic
            let k: usize = 0;
            while (k < 7) {
                let q_buf: [192]u8 = undefined;
                let a_buf: [320]u8 = undefined;
                const q_str = std.fmt.bufPrint(
                    &q_buf,
                    "Explain multi tenant cost optimization runbook step {d} for cluster region us-east-1 production agents",
                    .{k + 1},
                ) catch unreachable;
                const a_str = std.fmt.bufPrint(
                    &a_buf,
                    "Runbook step {d}: align immutable system prompt prefix, compact historical tool logs beyond 320 chars, enforce tenant UsageLedger monthly budget cap, and archive idle CTX1/AUD1 frames to cold storage.",
                    .{k + 1},
                ) catch unreachable;
                * = hub_a.putCache(CachePutInput {
                    tenant_id: tenant,
                    model_id: model,
                    query_text: q_str,
                    response_text: a_str,
                    prompt_tokens: 1_800,
                    completion_tokens: 400,
                    now_ms: t0 + ((k as i64) * 100),
                    ttl_ms: 86_400_000,
                })?;
                k += 1;
            }

            // Exercise one exact hit before archiving to verify telemetry persists across restore
            let pre_hit = hub_a.lookupCache(tenant, model, target_query, t0 + 1_000, 0, alloc)?;
            defer pre_hit.deinit(alloc);
            expect(pre_hit.kind == .ExactHit).toBe(true);

            const ctx_archive = hub_a.exportTenantArchive(tenant, alloc)?;
            defer alloc.free(ctx_archive);
            expect(std.mem.eql(u8, ctx_archive[0..4], CTX_MAGIC)).toBe(true);
            const ctx_hdr = inspectCtxArchiveHeader(ctx_archive)?;
            expect_eq(ctx_hdr.entry_count, 8 as u32);
            ctx_raw_bytes = ctx_hdr.raw_size as usize;
            ctx_frame_bytes = ctx_archive.len;

            // Build 10-event SHA-256 audit chain with auto-redacted credentials
            let audit_a = AuditTrailHub.init(alloc);
            defer audit_a.deinit();

            let i: usize = 0;
            while (i < 10) {
                let sum_buf: [256]u8 = undefined;
                const sum_str = std.fmt.bufPrint(
                    &sum_buf,
                    "cost-opt-audit-{d}: tenant={s} cache_hit=true saved_tokens=3000 auth=Bearer eyJhbGciOiJIUzI1NiJ9.vault{d}.sig key=sk-live-00112233445566778899aabbccddeeff",
                    .{ i, tenant, i },
                ) catch unreachable;
                * = audit_a.recordEvent(tenant, AuditEventInput {
                    ts_ms: t0 + ((i as i64) * 1_000),
                    category: if ((i % 2) == 0) .BudgetEvent else .ToolExec,
                    actor_id: "context-router",
                    action: "router:cache_hit",
                    summary: sum_str,
                })?;
                i += 1;
            }
            orig_head_hash = audit_a.tenantHeadHash(tenant)?;

            let aud_arch = audit_a.exportArchive(alloc, tenant)?;
            defer aud_arch.deinit(alloc);
            expect(std.mem.eql(u8, aud_arch.bytes[0..4], AUD_MAGIC)).toBe(true);
            const aud_hdr = inspectAuditArchiveHeader(aud_arch.bytes)?;
            expect_eq(aud_hdr.raw_size as usize, aud_arch.raw_size);
            expect_eq(aud_arch.event_count, 10 as usize);
            aud_raw_bytes = aud_arch.raw_size;
            aud_frame_bytes = aud_arch.bytes.len;

            // Push both "CTX1" and "AUD1" into TieredMemoryPool and transition Hot -> Warm -> Cold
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
            * = pool_a.put(tenant, "ctx_archive", ctx_archive, t_put, .High)?;
            * = pool_a.put(tenant, "aud_archive", aud_arch.bytes, t_put, .High)?;
            expect(pool_a.peekTier(tenant, "ctx_archive").? == .Hot).toBe(true);
            expect(pool_a.peekTier(tenant, "aud_archive").? == .Hot).toBe(true);

            // Hot -> Warm via idle TTL
            const tick_warm = pool_a.tick(t_put + 2_000)?;
            expect_eq(tick_warm.demoted_hot_to_warm, 2 as usize);
            expect(pool_a.peekTier(tenant, "ctx_archive").? == .Warm).toBe(true);
            expect(pool_a.peekTier(tenant, "aud_archive").? == .Warm).toBe(true);

            // Warm -> Cold via idle TTL
            const tick_cold = pool_a.tick(t_put + 10_000)?;
            expect_eq(tick_cold.evicted_warm_to_cold, 2 as usize);
            expect(pool_a.exists(tenant, "ctx_archive")).toBe(false);
            expect(pool_a.exists(tenant, "aud_archive")).toBe(false);
            expect_eq(pool_a.pendingColdFrameCount(tenant), 2 as usize);

            // Export "AMS1" cold archive frames before Instance A shuts down
            cold_frames = pool_a.exportColdFrames(alloc, tenant)?;
            ams_total_raw = cold_frames.totalRawBytes();
            ams_total_frame = cold_frames.totalFrameBytes();
        }
        defer cold_frames.deinit(alloc);

        expect_eq(cold_frames.len(), 2 as usize);
        expect(std.mem.eql(u8, cold_frames.frames.items[0].frame_bytes[0..4], AMS_MAGIC)).toBe(true);
        expect(std.mem.eql(u8, cold_frames.frames.items[1].frame_bytes[0..4], AMS_MAGIC)).toBe(true);

        const hdr0 = inspectColdFrameHeader(cold_frames.frames.items[0].frame_bytes)?;
        const hdr1 = inspectColdFrameHeader(cold_frames.frames.items[1].frame_bytes)?;
        expect(std.mem.eql(u8, hdr0.tenant_id, tenant)).toBe(true);
        expect(std.mem.eql(u8, hdr1.tenant_id, tenant)).toBe(true);

        // --------------------------------------------------------------------
        // Phase B: Brand-new Instance B hydrates "AMS1" frames, restores "CTX1"
        // cache & "AUD1" SHA-256 chain, and immediately serves exact + semantic hits
        // --------------------------------------------------------------------
        {
            let pool_b = TieredMemoryPool.init(alloc);
            defer pool_b.deinit();

            // Cross-tenant hydration must be rejected
            expect(
                pool_b.hydrateColdFrameForTenant(
                    alloc,
                    "tenant-other",
                    cold_frames.frames.items[0].frame_bytes,
                    600_000,
                ) == MemorySyncError.TenantMismatch,
            ).toBe(true);

            let fi: usize = 0;
            while (fi < cold_frames.len()) {
                let hsum = pool_b.hydrateColdFrameForTenant(
                    alloc,
                    tenant,
                    cold_frames.frames.items[fi].frame_bytes,
                    600_000,
                )?;
                hsum.deinit(alloc);
                fi += 1;
            }
            expect(pool_b.peekTier(tenant, "ctx_archive").? == .Hot).toBe(true);
            expect(pool_b.peekTier(tenant, "aud_archive").? == .Hot).toBe(true);

            let ctx_get = pool_b.get(alloc, tenant, "ctx_archive", 600_100)?;
            defer ctx_get.deinit(alloc);
            let aud_get = pool_b.get(alloc, tenant, "aud_archive", 600_100)?;
            defer aud_get.deinit(alloc);

            // Restore CTX1 cache archive into brand-new ContextRouterHub
            let hub_b = ContextRouterHub.init(alloc);
            defer hub_b.deinit();

            // Cross-tenant CTX1 restore must be rejected
            expect(hub_b.importTenantArchive("tenant-other", ctx_get.payload) == RouterError.TenantMismatch).toBe(true);

            const rrep = hub_b.importTenantArchive(tenant, ctx_get.payload)?;
            expect_eq(rrep.entries_restored, 8 as usize);
            expect_eq(rrep.raw_size, ctx_raw_bytes);

            // Immediate ExactHit after cross-instance wake-up
            const t_wake: i64 = 1_760_200_100_000;
            let wake_exact = hub_b.lookupCache(tenant, model, target_query, t_wake, 0, alloc)?;
            defer wake_exact.deinit(alloc);
            expect(wake_exact.kind == .ExactHit).toBe(true);
            expect(std.mem.eql(u8, wake_exact.response_text, target_resp)).toBe(true);

            // Immediate SemanticHit after cross-instance wake-up (shingles rebuilt automatically)
            const near_query = "How should we configure zero downtime rolling upgrades for multi tenant production agent workers?";
            let wake_sem = hub_b.lookupCache(tenant, model, near_query, t_wake + 100, 0, alloc)?;
            defer wake_sem.deinit(alloc);
            expect(wake_sem.kind == .SemanticHit).toBe(true);
            expect(wake_sem.similarity_bps >= 6500).toBe(true);
            expect(std.mem.eql(u8, wake_sem.response_text, target_resp)).toBe(true);

            // Telemetry carried over seamlessly (1 pre-archive exact + 1 post-wake exact + 1 post-wake semantic)
            const b_stats = hub_b.tenantStats(tenant)?;
            expect_eq(b_stats.active_entries, 8 as usize);
            expect_eq(b_stats.exact_hits, 2 as u64);
            expect_eq(b_stats.semantic_hits, 1 as u64);
            expect_eq(b_stats.saved_prompt_tokens, 7_200 as u64);
            expect_eq(b_stats.saved_completion_tokens, 1_800 as u64);

            // Restore AUD1 archive in brand-new AuditTrailHub & verify SHA-256 chain
            let audit_b = AuditTrailHub.init(alloc);
            defer audit_b.deinit();

            const imp_rep = audit_b.importArchive(tenant, aud_get.payload, false)?;
            expect(imp_rep.ok).toBe(true);
            expect_eq(imp_rep.verified_events, 10 as usize);

            const verify_b = audit_b.verifyTenantChain(tenant)?;
            expect(verify_b.ok).toBe(true);
            expect_eq(verify_b.verified_events, 10 as usize);
            expect(hashEql(verify_b.head_hash, orig_head_hash)).toBe(true);

            const ev0 = audit_b.getEvent(tenant, 0)?;
            expect(containsSubstr(ev0.summary, REDACTED_MARKER)).toBe(true);
            expect(containsSubstr(ev0.summary, "sk-live-0011223344556677")).toBe(false);
            expect(containsSubstr(ev0.summary, "eyJhbGciOiJIUzI1NiJ9")).toBe(false);
        }

        const ctx_ratio = (ctx_raw_bytes as f64) / (ctx_frame_bytes as f64);
        const aud_ratio = (aud_raw_bytes as f64) / (aud_frame_bytes as f64);
        const combined_raw = ctx_raw_bytes + aud_raw_bytes;
        const combined_ratio = (combined_raw as f64) / (ams_total_frame as f64);
        std.debug.print(
            "[CostOptE2E] CTX1: {d}B->{d}B ({d:.2}x), AUD1: {d}B->{d}B ({d:.2}x), AMS1-Cold: {d}B->{d}B (end-to-end {d:.2}x)\n",
            .{ ctx_raw_bytes, ctx_frame_bytes, ctx_ratio, aud_raw_bytes, aud_frame_bytes, aud_ratio, ams_total_raw, ams_total_frame, combined_ratio },
        );
    }

    expect(gpa.deinit() == .ok).toBe(true);
});
