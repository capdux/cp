// End-to-end test suite for @cap/agent-context-router
// Covers 5 deep scenarios with `std.heap.DebugAllocator(.{})` zero-leak verification:
//   1. Prompt Prefix Cache fingerprint stability, multi-turn reuse hit-rate estimation,
//      and prefix drift/bust detection (SystemPromptChanged, ToolSchemasChanged, HistoryDiverged)
//   2. Exact normalized + zero-FFI 3-gram Jaccard semantic response cache hits, TTL expiration,
//      per-tenant max-entry LRU eviction, and live token-savings telemetry
//   3. Strict multi-tenant & per-model isolation preventing cross-tenant response leakage
//   4. Adaptive token-budget context compaction with oversized tool-output head+tail truncation
//      (`[... omitted N chars ...]`) and oldest-first middle-turn folding while preserving
//      System Prompt and recent turns intact
//   5. RFC 8878 Zstd ("CTX1") tenant cache archive compression ratio, tamper & cross-tenant
//      restore rejection, and lossless cross-instance restore with live lookup continuation

const std = @import("std");
import { test, expect, expect_eq } from "cap:test";
import {
    CTX_MAGIC,
    CTX_HEADER_SIZE,
    BPS_SCALE,
    RouterError,
    MessageRole,
    ChatMessage,
    PrefixBustReason,
    PrefixCachePlanner,
    CacheHitKind,
    CachePutInput,
    HubConfig,
    ContextRouterHub,
    CompactionPolicy,
    compactContextToBudget,
    inspectArchiveHeader,
    estimateTokens,
    roleName,
    bustReasonName,
    hitKindName,
} from "@cap/agent-context-router";

// ============================================================================
// Scenario 1: Prompt Prefix Cache Fingerprint Stability & Prefix Bust Detection
// ============================================================================

test("1. @cap/agent-context-router — PrefixCachePlanner multi-turn reuse & prefix bust detection", () => {
    let gpa: std.heap.DebugAllocator(.{}) = .{};
    const alloc = gpa.allocator();

    {
        let planner = PrefixCachePlanner.init(alloc);
        defer planner.deinit();

        const sys_v1 = "You are CapCode, a deterministic systems engineering assistant. Follow strict zero-leak RAII guidelines, write clean modular CP code, and always verify tests before finishing.";
        const tools_v1: []const []const u8 = &.{
            "{\"name\":\"read_file\",\"parameters\":{\"path\":\"string\",\"start_line\":\"integer\"}}",
            "{\"name\":\"edit_file\",\"parameters\":{\"path\":\"string\",\"target\":\"string\",\"replacement\":\"string\"}}",
            "{\"name\":\"run_tests\",\"parameters\":{\"suite\":\"string\",\"timeout_ms\":\"integer\"}}",
        };

        // Turn 1: Cold start (first turn populates prefix cache)
        const msgs_t1: []const ChatMessage = &.{
            ChatMessage { role: .User, content: "Inspect parser.cp and locate the token precedence table." },
        };
        const p1 = planner.plan("tenant-acme:sess-01", sys_v1, tools_v1, msgs_t1)?;
        expect(!p1.prefix_reused);
        expect(!p1.prefix_busted);
        expect_eq(p1.bust_reason, PrefixBustReason.FirstTurn);
        expect_eq(p1.cached_prefix_tokens, 0);
        expect_eq(p1.uncached_suffix_tokens, p1.total_tokens);
        expect_eq(p1.estimated_cache_hit_bps, 0);
        expect_eq(bustReasonName(p1.bust_reason), "FIRST_TURN");

        // Turn 2: Strict append -> system + tools + turn 1 message all hit prefix cache
        const msgs_t2: []const ChatMessage = &.{
            ChatMessage { role: .User, content: "Inspect parser.cp and locate the token precedence table." },
            ChatMessage { role: .Assistant, content: "Found operator precedence table at lines 210-265 in parser.cp." },
            ChatMessage { role: .User, content: "Add null-coalescing operator precedence above ternary." },
        };
        const p2 = planner.plan("tenant-acme:sess-01", sys_v1, tools_v1, msgs_t2)?;
        expect(p2.prefix_reused);
        expect(!p2.prefix_busted);
        expect_eq(p2.bust_reason, PrefixBustReason.None);
        expect_eq(p2.shared_prefix_messages, 1);
        expect(std.mem.eql(u8, &p2.base_prefix_sha256_hex, &p1.base_prefix_sha256_hex));
        expect(p2.cached_prefix_tokens > 0);
        expect(p2.cached_prefix_tokens == p1.total_tokens);
        expect(p2.estimated_cache_hit_bps >= 5000);

        // Turn 3: Another strict append -> higher cache hit ratio (3 shared messages)
        const msgs_t3: []const ChatMessage = &.{
            ChatMessage { role: .User, content: "Inspect parser.cp and locate the token precedence table." },
            ChatMessage { role: .Assistant, content: "Found operator precedence table at lines 210-265 in parser.cp." },
            ChatMessage { role: .User, content: "Add null-coalescing operator precedence above ternary." },
            ChatMessage { role: .Assistant, content: "Updated precedence table and added unit tests." },
            ChatMessage { role: .User, content: "Run full regression." },
        };
        const p3 = planner.plan("tenant-acme:sess-01", sys_v1, tools_v1, msgs_t3)?;
        expect(p3.prefix_reused);
        expect(!p3.prefix_busted);
        expect_eq(p3.shared_prefix_messages, 3);
        expect(p3.cached_prefix_tokens == p2.total_tokens);
        expect(p3.estimated_cache_hit_bps > p2.estimated_cache_hit_bps);

        // Turn 4: Mutating an earlier message triggers HistoryDiverged bust (base prefix still reused)
        const msgs_diverged: []const ChatMessage = &.{
            ChatMessage { role: .User, content: "EDITED: Inspect lexer.cp instead." },
            ChatMessage { role: .Assistant, content: "Found operator precedence table at lines 210-265 in parser.cp." },
            ChatMessage { role: .User, content: "Run full regression." },
        };
        const p4 = planner.plan("tenant-acme:sess-01", sys_v1, tools_v1, msgs_diverged)?;
        expect(p4.prefix_reused); // base prefix (system+tools) still matched
        expect(p4.prefix_busted);
        expect_eq(p4.bust_reason, PrefixBustReason.HistoryDiverged);
        expect_eq(p4.shared_prefix_messages, 0);

        // Turn 5: Changing system prompt busts the entire prefix cache
        const sys_v2 = "You are CapCode v2. Always respond in concise JSON format.";
        const p5 = planner.plan("tenant-acme:sess-01", sys_v2, tools_v1, msgs_diverged)?;
        expect(!p5.prefix_reused);
        expect(p5.prefix_busted);
        expect_eq(p5.bust_reason, PrefixBustReason.SystemPromptChanged);
        expect_eq(p5.cached_prefix_tokens, 0);
        expect(!std.mem.eql(u8, &p5.base_prefix_sha256_hex, &p1.base_prefix_sha256_hex));

        // Turn 6: Changing tool schemas busts the entire prefix cache
        const tools_v2: []const []const u8 = &.{
            "{\"name\":\"read_file\",\"parameters\":{\"path\":\"string\"}}",
        };
        const p6 = planner.plan("tenant-acme:sess-01", sys_v2, tools_v2, msgs_diverged)?;
        expect(!p6.prefix_reused);
        expect(p6.prefix_busted);
        expect_eq(p6.bust_reason, PrefixBustReason.ToolSchemasChanged);
        expect_eq(p6.cached_prefix_tokens, 0);

        const st = planner.stats();
        expect_eq(st.tracked_sessions, 1);
        expect_eq(st.total_plans, 6);
        expect_eq(st.reused_plans, 3);
        expect_eq(st.busted_plans, 3);
        expect(st.total_cached_tokens > 0);
        expect_eq(roleName(.Tool), "tool");
    }

    expect(gpa.deinit() == .ok);
});

// ============================================================================
// Scenario 2: Exact + 3-Gram Jaccard Semantic Cache, TTL Expiration & LRU Eviction
// ============================================================================

test("2. @cap/agent-context-router — Exact + 3-gram Jaccard semantic cache, TTL & LRU eviction", () => {
    let gpa: std.heap.DebugAllocator(.{}) = .{};
    const alloc = gpa.allocator();

    {
        let hub = ContextRouterHub.initWithConfig(alloc, HubConfig {
            max_entries_per_tenant: 3,
            default_min_similarity_bps: 5500,
            zstd_level: 3,
        })?;
        defer hub.deinit();

        // Insert 3 entries for tenant-alpha at t=1000ms
        const id1 = hub.putCache(CachePutInput {
            tenant_id: "tenant-alpha",
            model_id: "gpt-4o",
            query_text: "How do I configure Zstd compression level in Cap pack module?",
            response_text: "Call zstdCompressWithLevel(alloc, data, 3, true) from cap:pack.",
            prompt_tokens: 420,
            completion_tokens: 180,
            now_ms: 1000,
            ttl_ms: 5000, // expires at 6000
        })?;
        const id2 = hub.putCache(CachePutInput {
            tenant_id: "tenant-alpha",
            model_id: "gpt-4o",
            query_text: "Explain deterministic RAII memory cleanup with DebugAllocator in CP language.",
            response_text: "Use ~init() or defer deinit() and verify zero leaks via std.heap.DebugAllocator.",
            prompt_tokens: 510,
            completion_tokens: 220,
            now_ms: 1000,
            ttl_ms: 2000, // expires at 3000
        })?;
        * = hub.putCache(CachePutInput {
            tenant_id: "tenant-alpha",
            model_id: "gpt-4o",
            query_text: "List HTTP status codes for rate limiting and gateway timeout.",
            response_text: "429 Too Many Requests and 504 Gateway Timeout.",
            prompt_tokens: 300,
            completion_tokens: 90,
            now_ms: 1000,
            ttl_ms: 0, // no expiry
        })?;

        // 1. Exact normalized hit (case + punctuation differences normalize identically)
        const r_exact = hub.lookupCache(
            "tenant-alpha",
            "gpt-4o",
            "  how do i configure zstd compression level in cap pack module?!  ",
            1500,
            0,
            alloc,
        )?;
        defer r_exact.deinit(alloc);
        expect_eq(r_exact.kind, CacheHitKind.ExactHit);
        expect_eq(r_exact.matched_entry_id, id1);
        expect_eq(r_exact.similarity_bps, BPS_SCALE);
        expect_eq(r_exact.saved_prompt_tokens, 420);
        expect_eq(r_exact.saved_completion_tokens, 180);
        expect_eq(r_exact.response_text, "Call zstdCompressWithLevel(alloc, data, 3, true) from cap:pack.");
        expect_eq(hitKindName(r_exact.kind), "EXACT_HIT");

        // 2. Near-duplicate semantic hit via 3-gram Jaccard similarity
        const r_sem = hub.lookupCache(
            "tenant-alpha",
            "gpt-4o",
            "How do I configure Zstd compression level in Cap pack library",
            1600,
            5500,
            alloc,
        )?;
        defer r_sem.deinit(alloc);
        expect_eq(r_sem.kind, CacheHitKind.SemanticHit);
        expect_eq(r_sem.matched_entry_id, id1);
        expect(r_sem.similarity_bps >= 5500);
        expect(r_sem.similarity_bps < BPS_SCALE);
        expect_eq(r_sem.response_text, "Call zstdCompressWithLevel(alloc, data, 3, true) from cap:pack.");
        expect_eq(hitKindName(r_sem.kind), "SEMANTIC_HIT");

        // 3. Unrelated query -> Miss
        const r_miss = hub.lookupCache(
            "tenant-alpha",
            "gpt-4o",
            "Calculate SHA-512 hash of an arbitrary elliptic curve public key",
            1700,
            5500,
            alloc,
        )?;
        defer r_miss.deinit(alloc);
        expect_eq(r_miss.kind, CacheHitKind.Miss);
        expect_eq(r_miss.response_text.len, 0);

        // 4. Touch id2 at t=1800 so entry #3 becomes the LRU candidate
        const r_touch = hub.lookupCache(
            "tenant-alpha",
            "gpt-4o",
            "Explain deterministic RAII memory cleanup with DebugAllocator in CP language.",
            1800,
            0,
            alloc,
        )?;
        defer r_touch.deinit(alloc);
        expect_eq(r_touch.kind, CacheHitKind.ExactHit);
        expect_eq(r_touch.matched_entry_id, id2);

        // 5. Insert 4th entry at t=2000 (capacity=3) -> must evict entry #3 (LRU), keeping id1 & id2
        * = hub.putCache(CachePutInput {
            tenant_id: "tenant-alpha",
            model_id: "gpt-4o",
            query_text: "Write a Zig slice sorting comparator in ascending order.",
            response_text: "Use std.mem.sort(u64, slice, {}, std.sort.asc(u64)).",
            prompt_tokens: 260,
            completion_tokens: 110,
            now_ms: 2000,
            ttl_ms: 10000,
        })?;

        const r_evicted = hub.lookupCache(
            "tenant-alpha",
            "gpt-4o",
            "List HTTP status codes for rate limiting and gateway timeout.",
            2100,
            5500,
            alloc,
        )?;
        defer r_evicted.deinit(alloc);
        expect_eq(r_evicted.kind, CacheHitKind.Miss);

        // 6. Advance clock past id2 TTL (expires at 3000) -> id2 must expire and miss
        const r_expired = hub.lookupCache(
            "tenant-alpha",
            "gpt-4o",
            "Explain deterministic RAII memory cleanup with DebugAllocator in CP language.",
            3500,
            5500,
            alloc,
        )?;
        defer r_expired.deinit(alloc);
        expect_eq(r_expired.kind, CacheHitKind.Miss);

        const st = hub.tenantStats("tenant-alpha")?;
        expect_eq(st.active_entries, 2);
        expect_eq(st.exact_hits, 2);
        expect_eq(st.semantic_hits, 1);
        expect_eq(st.misses, 3);
        expect_eq(st.evictions, 1);
        expect_eq(st.expired_evictions, 1);
        expect_eq(st.saved_prompt_tokens, 420 + 420 + 510);
        expect_eq(st.saved_completion_tokens, 180 + 180 + 220);
    }

    expect(gpa.deinit() == .ok);
});

// ============================================================================
// Scenario 3: Strict Multi-Tenant & Per-Model Isolation (Zero Leakage)
// ============================================================================

test("3. @cap/agent-context-router — Strict multi-tenant & per-model isolation", () => {
    let gpa: std.heap.DebugAllocator(.{}) = .{};
    const alloc = gpa.allocator();

    {
        let hub = ContextRouterHub.init(alloc);
        defer hub.deinit();

        * = hub.putCache(CachePutInput {
            tenant_id: "tenant-bank-a",
            model_id: "claude-sonnet-4",
            query_text: "Summarize quarterly confidential liquidity forecast for internal treasury desk.",
            response_text: "CONFIDENTIAL-BANK-A-FORECAST: Reserve ratio 18.4%.",
            prompt_tokens: 900,
            completion_tokens: 250,
            now_ms: 1000,
            ttl_ms: 60000,
        })?;

        // Different tenant with identical query and identical model -> MUST MISS (zero cross-tenant leak)
        const cross_tenant = hub.lookupCache(
            "tenant-bank-b",
            "claude-sonnet-4",
            "Summarize quarterly confidential liquidity forecast for internal treasury desk.",
            1200,
            4000,
            alloc,
        )?;
        defer cross_tenant.deinit(alloc);
        expect_eq(cross_tenant.kind, CacheHitKind.Miss);
        expect_eq(cross_tenant.response_text.len, 0);

        // Same tenant, different model_id -> MUST MISS (zero cross-model pollution)
        const cross_model = hub.lookupCache(
            "tenant-bank-a",
            "gpt-4o-mini",
            "Summarize quarterly confidential liquidity forecast for internal treasury desk.",
            1200,
            4000,
            alloc,
        )?;
        defer cross_model.deinit(alloc);
        expect_eq(cross_model.kind, CacheHitKind.Miss);
        expect_eq(cross_model.response_text.len, 0);

        // Same tenant + same model -> ExactHit
        const valid_hit = hub.lookupCache(
            "tenant-bank-a",
            "claude-sonnet-4",
            "Summarize quarterly confidential liquidity forecast for internal treasury desk.",
            1200,
            4000,
            alloc,
        )?;
        defer valid_hit.deinit(alloc);
        expect_eq(valid_hit.kind, CacheHitKind.ExactHit);
        expect_eq(valid_hit.response_text, "CONFIDENTIAL-BANK-A-FORECAST: Reserve ratio 18.4%.");
    }

    expect(gpa.deinit() == .ok);
});

// ============================================================================
// Scenario 4: Adaptive Token-Budget Context Compaction & Tool Output Truncation
// ============================================================================

test("4. @cap/agent-context-router — Adaptive token-budget compaction & tool head+tail truncation", () => {
    let gpa: std.heap.DebugAllocator(.{}) = .{};
    const alloc = gpa.allocator();

    {
        // Build a large synthetic tool output (> 1,200 chars)
        let big_log: std.ArrayListUnmanaged(u8) = .empty;
        defer big_log.deinit(alloc);
        big_log.appendSlice(alloc, "HEADER_MARKER: build started\n") catch unreachable;
        let line: usize = 0;
        while (line < 40) {
            big_log.appendSlice(alloc, "  [info] compiling module segment with verbose diagnostic trace output...\n") catch unreachable;
            line += 1;
        }
        big_log.appendSlice(alloc, "TAIL_MARKER: 0 errors, 1 warning\n") catch unreachable;

        const msgs: []const ChatMessage = &.{
            ChatMessage { role: .System, content: "You are a senior systems debugger. Keep answers concise." },
            // Old Turn 1
            ChatMessage { role: .User, content: "Turn 1: Check initial build status and inspect all compiler warnings across the workspace." },
            ChatMessage { role: .Tool, name: "run_build", content: big_log.items },
            ChatMessage { role: .Assistant, content: "Turn 1 summary: build succeeded with 1 minor unused variable warning in lexer." },
            // Old Turn 2
            ChatMessage { role: .User, content: "Turn 2: Inspect the dependency graph and verify no circular module imports exist." },
            ChatMessage { role: .Tool, name: "check_deps", content: big_log.items },
            ChatMessage { role: .Assistant, content: "Turn 2 summary: dependency graph is acyclic with 14 modules." },
            // Recent Turn 3 (protected by keep_recent_turns = 1)
            ChatMessage { role: .User, content: "Turn 3 (recent): Fix the unused variable warning in lexer.cp now." },
            ChatMessage { role: .Assistant, content: "Turn 3 (recent): Patched lexer.cp and verified clean build." },
        };

        // Case A: Moderate budget where tool truncation alone brings context under budget
        let total_before: u64 = 0;
        let mi: usize = 0;
        while (mi < msgs.len) {
            total_before += estimateTokens(msgs[mi].content) + 4;
            mi += 1;
        }
        expect(total_before > 500);

        const c_trunc = compactContextToBudget(alloc, msgs, CompactionPolicy {
            max_context_tokens: 420,
            keep_recent_turns: 1,
            max_tool_output_chars: 240,
            tool_head_chars: 64,
            tool_tail_chars: 64,
        })?;
        defer c_trunc.deinit(alloc);

        expect(c_trunc.final_tokens <= 420);
        expect(c_trunc.saved_tokens > 0);
        expect_eq(c_trunc.truncated_messages, 2);
        expect_eq(c_trunc.dropped_turns, 0);
        expect_eq(c_trunc.messages[0].role, MessageRole.System);
        expect(std.mem.indexOf(u8, c_trunc.messages[2].content, "HEADER_MARKER") != null);
        expect(std.mem.indexOf(u8, c_trunc.messages[2].content, "[... omitted ") != null);
        expect(std.mem.indexOf(u8, c_trunc.messages[2].content, "TAIL_MARKER") != null);

        // Case B: Tight budget forcing both tool truncation AND oldest middle-turn folding
        const c_tight = compactContextToBudget(alloc, msgs, CompactionPolicy {
            max_context_tokens: 180,
            keep_recent_turns: 1,
            max_tool_output_chars: 240,
            tool_head_chars: 64,
            tool_tail_chars: 64,
        })?;
        defer c_tight.deinit(alloc);

        expect(c_tight.final_tokens <= 180);
        expect(c_tight.truncated_messages == 2);
        expect(c_tight.dropped_turns >= 1);
        expect(c_tight.saved_tokens > c_trunc.saved_tokens);
        // System prompt preserved at index 0
        expect_eq(c_tight.messages[0].role, MessageRole.System);
        expect_eq(c_tight.messages[0].content, "You are a senior systems debugger. Keep answers concise.");
        // Recent turn preserved intact at the tail
        const last_idx = c_tight.messages.len - 1;
        expect_eq(c_tight.messages[last_idx].content, "Turn 3 (recent): Patched lexer.cp and verified clean build.");
        expect_eq(c_tight.messages[last_idx - 1].content, "Turn 3 (recent): Fix the unused variable warning in lexer.cp now.");
    }

    expect(gpa.deinit() == .ok);
});

// ============================================================================
// Scenario 5: RFC 8878 Zstd ("CTX1") Archive, Tamper/Tenant Guard & Cross-Instance Restore
// ============================================================================

test("5. @cap/agent-context-router — RFC 8878 Zstd (CTX1) archive, tamper/tenant guard & restore", () => {
    let gpa: std.heap.DebugAllocator(.{}) = .{};
    const alloc = gpa.allocator();

    {
        let hub1 = ContextRouterHub.init(alloc);
        defer hub1.deinit();

        // Populate 20 realistic repetitive tenant cache entries to exercise Zstd compression
        let i: usize = 0;
        while (i < 20) {
            const q = std.fmt.allocPrint(
                alloc,
                "Generate deployment manifest and healthcheck probe for microservice worker pool shard #{d} in production cluster us-east-1.",
                .{i},
            ) catch unreachable;
            defer alloc.free(q);

            const resp = std.fmt.allocPrint(
                alloc,
                "apiVersion: apps/v1\nkind: Deployment\nmetadata:\n  name: worker-shard-{d}\nspec:\n  replicas: 3\n  readinessProbe:\n    httpGet:\n      path: /healthz\n      port: 8080\n",
                .{i},
            ) catch unreachable;
            defer alloc.free(resp);

            * = hub1.putCache(CachePutInput {
                tenant_id: "tenant-cloud-prod",
                model_id: "cap-coder-v2",
                query_text: q,
                response_text: resp,
                prompt_tokens: 600,
                completion_tokens: 320,
                now_ms: 10000,
                ttl_ms: 3600000,
            })?;
            i += 1;
        }

        // Trigger 1 exact hit and 1 semantic hit so telemetry counters are non-zero before export
        const h_exact = hub1.lookupCache(
            "tenant-cloud-prod",
            "cap-coder-v2",
            "Generate deployment manifest and healthcheck probe for microservice worker pool shard #7 in production cluster us-east-1.",
            10500,
            6000,
            alloc,
        )?;
        defer h_exact.deinit(alloc);
        expect_eq(h_exact.kind, CacheHitKind.ExactHit);

        const h_sem = hub1.lookupCache(
            "tenant-cloud-prod",
            "cap-coder-v2",
            "Generate deployment manifest and healthcheck probe for microservice worker pool shard #7 in production cluster",
            10600,
            6000,
            alloc,
        )?;
        defer h_sem.deinit(alloc);
        expect_eq(h_sem.kind, CacheHitKind.SemanticHit);

        // Export RFC 8878 Zstd ("CTX1") archive
        const archive = hub1.exportTenantArchive("tenant-cloud-prod", alloc)?;
        defer alloc.free(archive);

        expect(archive.len > CTX_HEADER_SIZE);
        expect(std.mem.eql(u8, archive[0..4], CTX_MAGIC));

        const hdr = inspectArchiveHeader(archive)?;
        expect_eq(hdr.version, 1);
        expect_eq(hdr.entry_count, 20);
        expect(hdr.compressed_size < hdr.raw_size);

        // Print measured compression ratio for reporting
        const ratio_pct = ((hdr.compressed_size as u64) * 10000) / (hdr.raw_size as u64);
        std.debug.print(
            "[CTX1 Zstd] raw={d}B compressed={d}B frame={d}B ratio={d}.{d:0>2}%\n",
            .{ hdr.raw_size, hdr.compressed_size, archive.len, ratio_pct / 100, ratio_pct % 100 },
        );
        expect(ratio_pct < 3500); // Expect strong Zstd compression (<35% of raw size)

        // 1. Reject tampered frame (flip 1 byte in compressed payload)
        let tampered = alloc.alloc(u8, archive.len) catch unreachable;
        defer alloc.free(tampered);
        @memcpy(tampered, archive);
        tampered[CTX_HEADER_SIZE + 5] ^= 0xff;
        let tamper_rejected = false;
        * = inspectArchiveHeader(tampered) catch |e| {
            expect_eq(e, RouterError.ChecksumMismatch);
            tamper_rejected = true;
        };
        expect(tamper_rejected);

        // 2. Restore into a fresh instance: reject wrong tenant_id
        let hub2 = ContextRouterHub.init(alloc);
        defer hub2.deinit();

        let wrong_tenant_rejected = false;
        * = hub2.importTenantArchive("tenant-other", archive) catch |e| {
            expect_eq(e, RouterError.TenantMismatch);
            wrong_tenant_rejected = true;
        };
        expect(wrong_tenant_rejected);

        // 3. Lossless restore for the matching tenant
        const rep = hub2.importTenantArchive("tenant-cloud-prod", archive)?;
        expect_eq(rep.entries_restored, 20);
        expect_eq(rep.raw_size, hdr.raw_size as usize);
        expect_eq(rep.compressed_size, hdr.compressed_size as usize);

        // Verify restored telemetry matches hub1
        const st2_before = hub2.tenantStats("tenant-cloud-prod")?;
        expect_eq(st2_before.active_entries, 20);
        expect_eq(st2_before.exact_hits, 1);
        expect_eq(st2_before.semantic_hits, 1);
        expect_eq(st2_before.saved_prompt_tokens, 1200);
        expect_eq(st2_before.saved_completion_tokens, 640);

        // Verify exact & semantic cache lookups work seamlessly on restored instance
        const r_post_exact = hub2.lookupCache(
            "tenant-cloud-prod",
            "cap-coder-v2",
            "Generate deployment manifest and healthcheck probe for microservice worker pool shard #15 in production cluster us-east-1.",
            11000,
            6000,
            alloc,
        )?;
        defer r_post_exact.deinit(alloc);
        expect_eq(r_post_exact.kind, CacheHitKind.ExactHit);
        expect(std.mem.indexOf(u8, r_post_exact.response_text, "worker-shard-15") != null);

        const r_post_sem = hub2.lookupCache(
            "tenant-cloud-prod",
            "cap-coder-v2",
            "Generate deployment manifest and healthcheck probe for microservice worker pool shard #15 in production",
            11100,
            6000,
            alloc,
        )?;
        defer r_post_sem.deinit(alloc);
        expect_eq(r_post_sem.kind, CacheHitKind.SemanticHit);
        expect(std.mem.indexOf(u8, r_post_sem.response_text, "worker-shard-15") != null);

        const st2_after = hub2.tenantStats("tenant-cloud-prod")?;
        expect_eq(st2_after.exact_hits, 2);
        expect_eq(st2_after.semantic_hits, 2);
        expect_eq(st2_after.saved_prompt_tokens, 2400);
        expect_eq(st2_after.saved_completion_tokens, 1280);
    }

    expect(gpa.deinit() == .ok);
});
