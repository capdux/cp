// Comprehensive End-to-End Integration Test for the 7 Pure-CP Multi-Tenant Agent Platform Packages:
//   1. @agent/oauthVault   — Multi-tenant ChaCha20-Poly1305 encrypted OAuth token vault + PKCE
//   2. @cap/llm-router    — Priority failover router (429/5xx) + TenantQuotaGuard micro-USD spend
//   3. @cap/json-schema   — Draft 2020-12 tool-call argument validator + LLM self-healing diagnostics
//   4. @cap/agent-memory  — Hybrid BM25 + dense vector RRF memory store + Zstd 0B-hibernation snapshot
//   5. @cap/agent-sse     — WHATWG SSE codec + typed Agent events + Last-Event-ID replay bus
//   6. @cap/deep-research — Multi-angle ResearchPlan + EvidenceStore + citation hallucination audit
//   7. @cap/browser-use   — Indexed DOM observation + RFC 8259 action codec + stuck-page loop guard

const std = @import("std");
import { test, expect, expect_eq } from "cap:test";

import {
    OAuthVaultError,
    OAuthTokenSet,
    OAuthProviderPreset,
    TenantTokenVault,
    generatePkceS256,
} from "@agent/oauthVault";

import {
    CircuitState,
    FailureKind,
    QuotaVerdict,
    ProviderRoute,
    LlmRouter,
    TenantQuotaConfig,
    TenantQuotaGuard,
} from "@cap/llm-router";

import {
    validateJsonAgainstSchema,
} from "@cap/json-schema";

import {
    MemoryKind,
    SearchOptions,
    MemoryStore,
} from "@cap/agent-memory";

import {
    SseStreamDecoder,
    AgentEventKind,
    buildToolCallJson,
    buildToolResultJson,
    buildErrorOccurredJson,
    buildMessagePartDeltaJson,
    TenantEventBus,
} from "@cap/agent-sse";

import {
    QueryAngle,
    decomposeTopic,
    EvidenceStore,
    verifyCitations,
    appendBibliography,
} from "@cap/deep-research";

import {
    DomRole,
    DomElement,
    PageObservation,
    buildElementMap,
    formatObservationForLlm,
    BrowserActionKind,
    validateActionAgainstObservation,
    parseBrowserActionJson,
    LoopCheckResult,
    BrowserLoopTracker,
} from "@cap/browser-use";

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

fn isQuotaAllow(v: QuotaVerdict): bool {
    return switch (v) {
        .Allow => true,
        else => false,
    };
}

fn expectUnsealRejected(
    vault: *const TenantTokenVault,
    alloc: std.mem.Allocator,
    tenant_id: []const u8,
    provider: []const u8,
    blob: []const u8,
): bool {
    let tok = vault.unsealToken(alloc, tenant_id, provider, blob) catch |e| {
        return e == OAuthVaultError.DecryptionFailed;
    };
    tok.deinit();
    return false;
}

test("1. Agent Platform E2E — Multi-Tenant Auth + Failover Routing + Schema Tool Guard + SSE Streaming", () => {
    const alloc = std.heap.page_allocator;
    const tenant_alpha = "tenant_alpha";
    const tenant_beta = "tenant_beta";
    const session_id = "sess_e2e_001";

    // -------------------------------------------------------------------------
    // Stage 1A: @agent/oauthVault — Seal & unseal tenant OAuth credentials + cross-tenant isolation
    // -------------------------------------------------------------------------
    let vault = TenantTokenVault.init(alloc, "e2e-platform-master-secret-32bytes!")?;
    defer vault.deinit();

    let alpha_tok = OAuthTokenSet.initOwned(
        alloc,
        "sk-alpha-live-oauth-token-9988",
        "rt-alpha-refresh-4455",
        "Bearer",
        "openid profile offline_access",
        1800003600,
    )?;
    defer alpha_tok.deinit();

    const sealed_blob = vault.sealTokenForPreset(alloc, tenant_alpha, OAuthProviderPreset.OpenAI, &alpha_tok)?;
    defer alloc.free(sealed_blob);
    expect(std.mem.startsWith(u8, sealed_blob, "v1:")).toBe(true);
    expect(!containsSubstr(sealed_blob, "sk-alpha-live-oauth-token-9988")).toBe(true);

    // Matching tenant + preset unseals cleanly
    let unsealed = vault.unsealTokenForPreset(alloc, tenant_alpha, OAuthProviderPreset.OpenAI, sealed_blob)?;
    defer unsealed.deinit();
    expect(std.mem.eql(u8, unsealed.access_token, alpha_tok.access_token)).toBe(true);
    expect(std.mem.eql(u8, unsealed.refresh_token, alpha_tok.refresh_token)).toBe(true);

    // Cross-tenant and cross-provider isolation: Tenant B cannot decrypt Tenant A's token
    expect(expectUnsealRejected(&vault, alloc, tenant_beta, "openai", sealed_blob)).toBe(true);
    expect(expectUnsealRejected(&vault, alloc, tenant_alpha, "anthropic", sealed_blob)).toBe(true);

    // -------------------------------------------------------------------------
    // Stage 1B: @cap/llm-router — TenantQuotaGuard + 429 failover Primary -> Secondary + micro-USD spend
    // -------------------------------------------------------------------------
    let guard = TenantQuotaGuard.init(alloc);
    defer guard.deinit();
    guard.configureTenant(tenant_alpha, TenantQuotaConfig {
        rpm_limit: 60,
        burst_capacity: 5,
        max_micro_usd: 100000,
        window_ms: 60000,
    }, 1000)?;

    const quota_v = guard.checkAndConsume(tenant_alpha, 15000, 1000)?;
    expect(isQuotaAllow(quota_v)).toBe(true);

    let router = LlmRouter.initWithBackoff(alloc, 1000, 16000);
    defer router.deinit();

    const primary_id = router.addRoute(ProviderRoute {
        id: "openai-gpt4o",
        provider_name: "openai",
        model: "gpt-4o",
        priority: 1,
        weight: 100,
        max_failures: 3,
        open_cooldown_ms: 30000,
        input_micro_usd_per_1k: 2500,
        output_micro_usd_per_1k: 10000,
        enabled: true,
    })?;
    const secondary_id = router.addRoute(ProviderRoute {
        id: "anthropic-sonnet",
        provider_name: "anthropic",
        model: "claude-sonnet-4",
        priority: 2,
        weight: 100,
        max_failures: 3,
        open_cooldown_ms: 30000,
        input_micro_usd_per_1k: 3000,
        output_micro_usd_per_1k: 15000,
        enabled: true,
    })?;

    // First attempt selects primary (OpenAI)
    expect_eq(router.selectNextRoute(1000, 0).?, primary_id);

    // Primary returns HTTP 429 with Retry-After: 5 -> enters 5s cooldown
    const fail_429 = router.recordFailure(primary_id, 429, "5", 1000)?;
    expect(fail_429.kind == FailureKind.RateLimited429).toBe(true);
    expect(fail_429.circuit_state == CircuitState.Closed).toBe(true);
    expect_eq(fail_429.cooldown_until_ms, 6000 as i64);

    // Immediate retry at t=1100 fails over automatically to Secondary (Anthropic)
    const failover_route = router.selectNextRoute(1100, 0).?;
    expect_eq(failover_route, secondary_id);

    // Secondary succeeds with 2000 input tokens & 500 output tokens -> 6000 + 7500 = 13500 micro-USD
    const spent_micro_usd = router.recordSuccess(secondary_id, 240, 2000, 500)?;
    expect_eq(spent_micro_usd, 13500 as u64);
    guard.recordSpend(tenant_alpha, spent_micro_usd, 1340)?;

    const usage = guard.getTenantUsage(tenant_alpha).?;
    expect_eq(usage.spent_micro_usd, 13500 as u64);
    expect_eq(usage.total_requests, 1 as u64);

    // -------------------------------------------------------------------------
    // Stage 1C: @cap/json-schema — Malformed LLM tool-call -> formatErrorsForLlm -> self-healed retry
    // -------------------------------------------------------------------------
    const tool_schema =
        "{" ++
        "\"type\":\"object\"," ++
        "\"required\":[\"query\",\"max_results\"]," ++
        "\"additionalProperties\":false," ++
        "\"properties\":{" ++
        "  \"query\":{\"type\":\"string\",\"minLength\":3}," ++
        "  \"max_results\":{\"type\":\"integer\",\"minimum\":1,\"maximum\":20}" ++
        "}" ++
        "}";

    const malformed_tool_args = "{\"query\":\"ai\",\"max_results\":500,\"hallucinated\":true}";
    let bad_report = validateJsonAgainstSchema(alloc, tool_schema, malformed_tool_args)?;
    defer bad_report.deinit();
    expect(bad_report.isValid()).toBe(false);
    expect_eq(bad_report.errorCount(), 3 as usize);

    const repair_prompt = bad_report.formatErrorsForLlm(alloc, 512)?;
    defer alloc.free(repair_prompt);
    expect(containsSubstr(repair_prompt, "Validation failed (3 errors):")).toBe(true);
    expect(containsSubstr(repair_prompt, "$.query")).toBe(true);
    expect(containsSubstr(repair_prompt, "$.max_results")).toBe(true);

    // LLM self-heals on retry using `repair_prompt`
    const healed_tool_args = "{\"query\":\"zero-gc agent runtime\",\"max_results\":5}";
    let ok_report = validateJsonAgainstSchema(alloc, tool_schema, healed_tool_args)?;
    defer ok_report.deinit();
    expect(ok_report.isValid()).toBe(true);
    expect_eq(ok_report.errorCount(), 0 as usize);

    // -------------------------------------------------------------------------
    // Stage 1D: @cap/agent-sse — Publish typed Agent events, replay via Last-Event-ID, decode wire frames
    // -------------------------------------------------------------------------
    let bus = TenantEventBus.initWithConfig(alloc, 16, 2000)?;
    defer bus.deinit();

    const ev1_json = buildErrorOccurredJson(alloc, session_id, "E_RATE_LIMIT", "Primary 429; failed over to secondary", true)?;
    defer alloc.free(ev1_json);
    const id1 = bus.publishAgentEvent(tenant_alpha, session_id, AgentEventKind.ErrorOccurred, ev1_json)?;

    const ev2_json = buildToolCallJson(alloc, session_id, "call_1", "web_search", healed_tool_args)?;
    defer alloc.free(ev2_json);
    const id2 = bus.publishAgentEvent(tenant_alpha, session_id, AgentEventKind.ToolCall, ev2_json)?;

    const ev3_json = buildToolResultJson(alloc, session_id, "call_1", "web_search", true, "5 verified results", 142)?;
    defer alloc.free(ev3_json);
    const id3 = bus.publishAgentEvent(tenant_alpha, session_id, AgentEventKind.ToolResult, ev3_json)?;

    expect_eq(id1, 1 as u64);
    expect_eq(id2, 2 as u64);
    expect_eq(id3, 3 as u64);

    // Client reconnects with Last-Event-ID: "1" -> replays events 2 and 3
    let replayed = bus.replaySinceHeader(alloc, tenant_alpha, session_id, "1")?;
    defer replayed.deinit();
    expect_eq(replayed.len(), 2 as usize);
    expect_eq(replayed.items()[0].event_id, 2 as u64);
    expect_eq(replayed.items()[1].event_id, 3 as u64);

    // Decode wire SSE frames via SseStreamDecoder
    let decoder = SseStreamDecoder.init(alloc);
    defer decoder.deinit();
    expect_eq(decoder.feed(replayed.items()[0].sse_frame)?, 1 as usize);
    expect_eq(decoder.feed(replayed.items()[1].sse_frame)?, 1 as usize);
    expect_eq(decoder.pendingCount(), 2 as usize);

    let decoded_call = decoder.nextEvent().?;
    defer decoded_call.deinit(alloc);
    expect(std.mem.eql(u8, decoded_call.id, "2")).toBe(true);
    expect(std.mem.eql(u8, decoded_call.event, "tool.call")).toBe(true);
    expect(containsSubstr(decoded_call.data, "zero-gc agent runtime")).toBe(true);

    let decoded_res = decoder.nextEvent().?;
    defer decoded_res.deinit(alloc);
    expect(std.mem.eql(u8, decoded_res.id, "3")).toBe(true);
    expect(std.mem.eql(u8, decoded_res.event, "tool.result")).toBe(true);
    expect(containsSubstr(decoded_res.data, "5 verified results")).toBe(true);

    // Cross-tenant SSE isolation: tenant_beta sees 0 events from tenant_alpha
    let beta_batch = bus.replaySince(alloc, tenant_beta, "", 0)?;
    defer beta_batch.deinit();
    expect_eq(beta_batch.len(), 0 as usize);
});

test("2. Agent Platform E2E — Hybrid Memory + DeepResearch Citation Audit + Browser-Use Loop Guard", () => {
    const alloc = std.heap.page_allocator;
    const tenant_id = "tenant_research_corp";

    // -------------------------------------------------------------------------
    // Stage 2A: @cap/agent-memory — Hybrid BM25 + vector RRF search + Zstd hibernation round-trip
    // -------------------------------------------------------------------------
    let mem = MemoryStore.init(alloc);
    defer mem.deinit();

    const emb_target: [4]f32 = [ 0.95, 0.31, 0.0, 0.0 ];
    const emb_other: [4]f32 = [ 0.4, 0.91, 0.0, 0.0 ];

    const m1 = mem.add(
        tenant_id,
        "research",
        MemoryKind.Fact,
        "CP language compiles into Zig CPS state machines with zero GC pauses and deterministic RAII.",
        "cp,zig,cps,raii",
        emb_target[0..],
        0.95,
        1700000000,
        0,
    )?;
    const _m2 = mem.add(
        tenant_id,
        "research",
        MemoryKind.Procedural,
        "Always verify citations against EvidenceStore before returning final synthesis reports.",
        "research,citations",
        emb_other[0..],
        0.8,
        1700000060,
        0,
    )?;
    // Unrelated tenant with matching keywords must NEVER leak
    const _m_other_tenant = mem.add(
        "tenant_rival",
        "research",
        MemoryKind.Fact,
        "CONFIDENTIAL RIVAL: Zig CPS state machines zero GC pauses.",
        "secret",
        emb_target[0..],
        1.0,
        1700000000,
        0,
    )?;

    const q_emb: [4]f32 = [ 1.0, 0.0, 0.0, 0.0 ];
    const hits = mem.searchHybrid(alloc, SearchOptions {
        tenant_id: tenant_id,
        namespace: "research",
        query_text: "Zig CPS state machines RAII",
        query_embedding: q_emb[0..],
        top_k: 3,
        now_sec: 1700000100,
    })?;
    defer alloc.free(hits);
    expect_eq(hits.len, 2 as usize);
    expect_eq(hits[0].id, m1);
    expect(hits[0].bm25_score > 0.0).toBe(true);
    expect(hits[0].vector_score > 0.9).toBe(true);

    // Zstd hibernation snapshot round-trip
    const snapshot_zstd = mem.exportZstdSnapshot(alloc, 3)?;
    defer alloc.free(snapshot_zstd);
    expect(snapshot_zstd.len > 0).toBe(true);

    let restored_mem = MemoryStore.importZstdSnapshot(alloc, snapshot_zstd)?;
    defer restored_mem.deinit();
    expect_eq(restored_mem.count(), mem.count());
    expect_eq(restored_mem.tenantCount(tenant_id), 2 as usize);

    const restored_hits = restored_mem.searchHybrid(alloc, SearchOptions {
        tenant_id: tenant_id,
        namespace: "research",
        query_text: "Zig CPS state machines",
        query_embedding: q_emb[0..],
        top_k: 2,
        now_sec: 1700000100,
    })?;
    defer alloc.free(restored_hits);
    expect_eq(restored_hits[0].id, m1);

    // -------------------------------------------------------------------------
    // Stage 2B: @cap/deep-research — ResearchPlan + EvidenceStore + verifyCitations + bibliography
    // -------------------------------------------------------------------------
    let plan = decomposeTopic(alloc, "Zero-GC Agent Runtimes")?;
    defer plan.deinit();
    expect_eq(plan.queryCount(), 5 as usize);
    expect((plan.getQuery(1) orelse unreachable).angle == QueryAngle.Overview).toBe(true);

    let evidence = EvidenceStore.init(alloc);
    defer evidence.deinit();
    const c1 = evidence.addEvidence(
        "https://ziglang.org/documentation/master/?utm_source=e2e",
        "Zig Language Reference",
        "Explicit Allocator interface and deterministic resource cleanup.",
        95,
        1,
    )?;
    const c2 = evidence.addEvidence(
        "https://erlang.org/doc/efficiency_guide/processes.html/",
        "BEAM Process Efficiency Guide",
        "Preemptive reduction-based scheduling for millions of lightweight actors.",
        92,
        2,
    )?;
    expect_eq(c1, 1 as u32);
    expect_eq(c2, 2 as u32);
    plan.markCompleted(1)?;
    plan.markCompleted(2)?;
    expect_eq(plan.completedCount(), 2 as usize);

    // Catch hallucinated citation [99]
    const hallucinated_draft = "Zero-GC runtimes rely on explicit allocators [1] and fabricated benchmarks [99].";
    let bad_audit = verifyCitations(alloc, hallucinated_draft, &evidence)?;
    defer bad_audit.deinit();
    expect(bad_audit.hasHallucinations()).toBe(true);
    expect(bad_audit.isFullyGrounded()).toBe(false);
    expect_eq(bad_audit.validCount(), 1 as usize);
    expect_eq(bad_audit.invalidCount(), 1 as usize);
    expect_eq(bad_audit.invalid_citations.items[0], 99 as u32);

    // Re-synthesize clean grounded report & append References bibliography
    const clean_draft = "CP pairs explicit Zig allocators [1] with BEAM preemptive scheduling [2].\n";
    let good_audit = verifyCitations(alloc, clean_draft, &evidence)?;
    defer good_audit.deinit();
    expect(good_audit.hasHallucinations()).toBe(false);
    expect(good_audit.isFullyGrounded()).toBe(true);
    expect_eq(good_audit.grounding_score_pct, 100 as u8);

    const final_report = appendBibliography(alloc, clean_draft, &evidence)?;
    defer alloc.free(final_report);
    expect(containsSubstr(final_report, "## References")).toBe(true);
    expect(containsSubstr(final_report, "- [1] Zig Language Reference")).toBe(true);
    expect(containsSubstr(final_report, "- [2] BEAM Process Efficiency Guide")).toBe(true);

    // -------------------------------------------------------------------------
    // Stage 2C: @cap/browser-use — Observe synthetic page, format for LLM, parse/validate Click, detect stuck loop
    // -------------------------------------------------------------------------
    const raw_dom: [3]DomElement = [
        DomElement {
            role: DomRole.Input,
            tag: "input",
            placeholder: "Search papers",
            selector: "#q",
            visible: true,
            enabled: true,
        },
        DomElement {
            role: DomRole.Button,
            tag: "button",
            text: "Download PDF",
            selector: "#dl-btn",
            visible: true,
            enabled: true,
        },
        DomElement {
            role: DomRole.Button,
            tag: "button",
            text: "Hidden Banner",
            selector: "#hidden",
            visible: false,
            enabled: true,
        },
    ];
    const indexed_dom = buildElementMap(alloc, raw_dom[0..])?;
    defer alloc.free(indexed_dom);
    expect_eq(indexed_dom.len, 2 as usize);

    const page_obs = PageObservation {
        url: "https://papers.example.org/zero-gc",
        title: "Zero-GC Paper Portal",
        elements: indexed_dom,
        text_excerpt: "Full text available in PDF format.",
        scroll_y: 0,
        viewport_h: 900,
        doc_h: 1800,
    };

    const obs_prompt = formatObservationForLlm(alloc, &page_obs, 1024)?;
    defer alloc.free(obs_prompt);
    expect(containsSubstr(obs_prompt, "[1] <input placeholder=\"Search papers\">")).toBe(true);
    expect(containsSubstr(obs_prompt, "[2] <button> Download PDF")).toBe(true);
    expect(!containsSubstr(obs_prompt, "Hidden Banner")).toBe(true);

    // Parse & validate LLM Click action targeting [2] Download PDF
    let click_act = parseBrowserActionJson(alloc, "{\"action\":\"click\",\"element_index\":2}")?;
    defer click_act.deinit();
    expect(click_act.kind == BrowserActionKind.Click).toBe(true);
    expect_eq(click_act.element_index, 2 as u32);
    validateActionAgainstObservation(&page_obs, &click_act)?;

    // BrowserLoopTracker detects stuck page when repeated click leaves DOM unchanged
    let loop_tracker = BrowserLoopTracker.init(2);
    defer loop_tracker.deinit();
    expect(loop_tracker.recordStep(&page_obs, &click_act) == LoopCheckResult.Ok).toBe(true);
    expect(loop_tracker.recordStep(&page_obs, &click_act) == LoopCheckResult.StuckOnSameState).toBe(true);
});

test("3. Agent Platform E2E — Full-Platform Single std.heap.DebugAllocator Zero-Leak RAII Audit", () => {
    let gpa: std.heap.DebugAllocator(.{}) = .{};
    const alloc = gpa.allocator();

    {
        // 1. @agent/oauthVault (PKCE + TenantTokenVault + seal/unseal)
        let pkce = generatePkceS256(alloc)?;
        expect_eq(pkce.challenge().len, 43 as usize);
        let vault = TenantTokenVault.init(alloc, "single-gpa-master-key-32-bytes!!")?;
        let tok = OAuthTokenSet.initOwned(alloc, "at_gpa_1", "rt_gpa_1", "Bearer", "openid", 1800000000)?;
        const blob = vault.sealTokenForPreset(alloc, "t_gpa", OAuthProviderPreset.Anthropic, &tok)?;
        defer alloc.free(blob);
        let tok_out = vault.unsealTokenForPreset(alloc, "t_gpa", OAuthProviderPreset.Anthropic, blob)?;
        defer tok_out.deinit();
        expect(std.mem.eql(u8, tok_out.access_token, "at_gpa_1")).toBe(true);

        // 2. @cap/llm-router (LlmRouter + TenantQuotaGuard)
        let router = LlmRouter.init(alloc);
        const r0 = router.addRoute(ProviderRoute {
            id: "gpa-route-0",
            provider_name: "anthropic",
            model: "claude-sonnet-4",
            priority: 1,
            input_micro_usd_per_1k: 3000,
            output_micro_usd_per_1k: 15000,
            enabled: true,
        })?;
        const cost = router.recordSuccess(r0, 150, 1000, 200)?;
        expect_eq(cost, 6000 as u64);

        let guard = TenantQuotaGuard.init(alloc);
        guard.configureTenant("t_gpa", TenantQuotaConfig {
            rpm_limit: 60,
            burst_capacity: 4,
            max_micro_usd: 50000,
            window_ms: 60000,
        }, 0)?;
        expect(isQuotaAllow(guard.checkAndConsume("t_gpa", cost, 0)?)).toBe(true);
        guard.recordSpend("t_gpa", cost, 0)?;

        // 3. @cap/json-schema (validateJsonAgainstSchema + formatErrorsForLlm)
        const schema = "{\"type\":\"object\",\"required\":[\"x\"],\"properties\":{\"x\":{\"type\":\"integer\",\"minimum\":1}}}";
        let bad_rep = validateJsonAgainstSchema(alloc, schema, "{\"x\":0}")?;
        expect(bad_rep.isValid()).toBe(false);
        const err_str = bad_rep.formatErrorsForLlm(alloc, 128)?;
        defer alloc.free(err_str);
        expect(err_str.len > 0).toBe(true);

        let ok_rep = validateJsonAgainstSchema(alloc, schema, "{\"x\":7}")?;
        defer ok_rep.deinit();
        expect(ok_rep.isValid()).toBe(true);

        // 4. @cap/agent-memory (MemoryStore + searchHybrid + Zstd round-trip)
        let mem = MemoryStore.init(alloc);
        const emb: [3]f32 = [ 0.6, 0.8, 0.0 ];
        const mid = mem.add("t_gpa", "ns", MemoryKind.Fact, "Zero-leak platform audit", "audit", emb[0..], 0.9, 100, 0)?;
        const mhits = mem.searchHybrid(alloc, SearchOptions {
            tenant_id: "t_gpa",
            query_text: "platform audit",
            query_embedding: emb[0..],
            top_k: 2,
            now_sec: 110,
        })?;
        defer alloc.free(mhits);
        expect_eq(mhits[0].id, mid);
        const zblob = mem.exportZstdSnapshot(alloc, 3)?;
        defer alloc.free(zblob);
        let mem_restored = MemoryStore.importZstdSnapshot(alloc, zblob)?;
        expect_eq(mem_restored.count(), 1 as usize);

        // 5. @cap/agent-sse (TenantEventBus + ReplayBatch + SseStreamDecoder)
        let bus = TenantEventBus.initWithConfig(alloc, 8, 1000)?;
        const delta_json = buildMessagePartDeltaJson(alloc, "s_gpa", "m1", 0, "hello", true)?;
        defer alloc.free(delta_json);
        const _eid = bus.publishAgentEvent("t_gpa", "s_gpa", AgentEventKind.MessagePartDelta, delta_json)?;
        let batch = bus.replaySince(alloc, "t_gpa", "s_gpa", 0)?;
        expect_eq(batch.len(), 1 as usize);
        let decoder = SseStreamDecoder.init(alloc);
        expect_eq(decoder.feed(batch.items()[0].sse_frame)?, 1 as usize);
        let ev = decoder.nextEvent().?;
        defer ev.deinit(alloc);
        expect(std.mem.eql(u8, ev.id, "1")).toBe(true);

        // 6. @cap/deep-research (ResearchPlan + EvidenceStore + verifyCitations + appendBibliography)
        let plan = decomposeTopic(alloc, "Zero-Leak RAII Audit")?;
        expect_eq(plan.queryCount(), 5 as usize);
        let ev_store = EvidenceStore.init(alloc);
        const _cid = ev_store.addEvidence("https://example.org/raii", "RAII Spec", "Deterministic deinit.", 90, 1)?;
        let audit = verifyCitations(alloc, "Verified [1].", &ev_store)?;
        expect(audit.isFullyGrounded()).toBe(true);
        const bib = appendBibliography(alloc, "Verified [1].", &ev_store)?;
        defer alloc.free(bib);
        expect(containsSubstr(bib, "## References")).toBe(true);

        // 7. @cap/browser-use (buildElementMap + formatObservationForLlm + parseBrowserActionJson + BrowserLoopTracker)
        const elems: [1]DomElement = [
            DomElement { role: DomRole.Button, tag: "button", text: "Submit", visible: true, enabled: true },
        ];
        const mapped = buildElementMap(alloc, elems[0..])?;
        defer alloc.free(mapped);
        const obs = PageObservation {
            url: "https://gpa.example.org",
            title: "GPA Page",
            elements: mapped,
        };
        const formatted = formatObservationForLlm(alloc, &obs, 256)?;
        defer alloc.free(formatted);
        expect(formatted.len > 0).toBe(true);
        let act = parseBrowserActionJson(alloc, "{\"action\":\"click\",\"element_index\":1}")?;
        validateActionAgainstObservation(&obs, &act)?;
        let tracker = BrowserLoopTracker.init(2);
        expect(tracker.recordStep(&obs, &act) == LoopCheckResult.Ok).toBe(true);
        expect(tracker.recordStep(&obs, &act) == LoopCheckResult.StuckOnSameState).toBe(true);
    }

    const leak_status = gpa.deinit();
    expect(leak_status == .ok).toBe(true);
});
