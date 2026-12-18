// End-to-end test suite for @agent/codeSession
// Covers 5 deep scenarios with `std.heap.DebugAllocator(.{})` zero-leak verification:
//   1. Multi-tenant session tree, arbitrary node forkSession & rewindTo isolation + token/cost accounting
//   2. Token-budgeted linear history extraction (`buildLinearHistory`): System prompt preservation + recent turns
//   3. Multi-tenant LSP / compiler `DiagnosticCache`: content-hash staleness detection, atomic batch replacement,
//      and `Error > Warning > Info > Hint` prioritized prompt formatting under `max_chars`
//   4. Multi-provider `ModelRouter`: OpenAI / Anthropic / DeepSeek / Ollama / Custom capability/cost routing,
//      3-strike circuit breaker failover along fallback chain, cooldown half-open recovery & reset on success
//   5. Zstd `"CSN1"` session hibernation & cross-instance thaw + continued append/fork + compression ratio
//      measurement + corrupted blob rejection & automatic `~init()` RAII zero-leak check

const std = @import("std");
import { test, expect, expect_eq } from "cap:test";
import {
    HIBERNATE_MAGIC,
    SessionError,
    MessageRole,
    MessageInput,
    SessionStore,
    DiagnosticSeverity,
    DiagnosticInput,
    DiagnosticCache,
    computeContentHash,
    ModelProvider,
    CapabilityTier,
    ModelSpec,
    RouteRequest,
    ModelRouter,
} from "@agent/codeSession";

test("1. @agent/codeSession — Multi-tenant session tree, forkSession & rewindTo isolation", () => {
    let gpa: std.heap.DebugAllocator(.{}) = .{};
    const alloc = gpa.allocator();

    {
        let store = SessionStore.init(alloc);
        defer store.deinit();

        store.createSession("tenant-a", "sess-main", "Refactor auth middleware", 1_000)?;
        store.createSession("tenant-b", "sess-main", "Isolated tenant-b session", 1_005)?;

        // Duplicate session id within same tenant must fail
        let dup_failed = false;
        store.createSession("tenant-a", "sess-main", "Dup", 1_010) catch |e| {
            if (e == SessionError.SessionAlreadyExists) dup_failed = true;
        };
        expect(dup_failed).toBe(true);

        // Append multi-role turns to tenant-a
        const n1 = store.appendMessage("tenant-a", "sess-main", MessageInput {
            role: .System,
            content: "You are CapCode, an expert CP systems engineer.",
            input_tokens: 40,
            timestamp_ms: 1_010,
        })?;
        const n2 = store.appendMessage("tenant-a", "sess-main", MessageInput {
            role: .User,
            content: "Audit src/auth.cp for token expiry edge cases.",
            input_tokens: 25,
            timestamp_ms: 1_020,
        })?;
        const n3 = store.appendMessage("tenant-a", "sess-main", MessageInput {
            role: .ToolCall,
            content: "{\"path\":\"src/auth.cp\"}",
            tool_name: "read_file",
            tool_call_id: "call_01",
            model_id: "claude-sonnet-4",
            output_tokens: 18,
            cost_micros: 120,
            timestamp_ms: 1_030,
        })?;
        const n4 = store.appendMessage("tenant-a", "sess-main", MessageInput {
            role: .ToolResult,
            content: "fn verifyToken(exp: i64, now: i64): bool { return exp > now; }",
            tool_name: "read_file",
            tool_call_id: "call_01",
            input_tokens: 32,
            timestamp_ms: 1_040,
        })?;
        const n5 = store.appendMessage("tenant-a", "sess-main", MessageInput {
            role: .Assistant,
            content: "Found off-by-one boundary when exp == now; proposing patch A.",
            model_id: "claude-sonnet-4",
            input_tokens: 115,
            output_tokens: 45,
            cost_micros: 450,
            timestamp_ms: 1_050,
        })?;
        expect_eq(n1, 1);
        expect_eq(n5, 5);

        // Fork from historical node n2 (before ToolCall)
        const fork_id = store.forkSession(alloc, "tenant-a", "sess-main", n2, "Alternative JWT rewrite")?;
        defer alloc.free(fork_id);

        // Append divergent message on forked session
        const fn3 = store.appendMessage("tenant-a", fork_id, MessageInput {
            role: .Assistant,
            content: "Let us replace custom tokens with Ed25519 signed PASETO.",
            model_id: "deepseek-r1",
            input_tokens: 65,
            output_tokens: 50,
            cost_micros: 90,
            timestamp_ms: 1_060,
        })?;
        expect_eq(fn3, 3);

        // Original session must remain completely unaffected by fork writes
        let orig_hist = store.buildLinearHistory(alloc, "tenant-a", "sess-main", 0)?;
        defer orig_hist.deinit(alloc);
        expect_eq(orig_hist.len(), 5);
        expect(std.mem.eql(u8, orig_hist.messages.items[4].content, "Found off-by-one boundary when exp == now; proposing patch A.")).toBe(true);

        // Forked session inherits n1 -> n2 cleanly and has its own divergent n3
        let fork_hist = store.buildLinearHistory(alloc, "tenant-a", fork_id, 0)?;
        defer fork_hist.deinit(alloc);
        expect_eq(fork_hist.len(), 3);
        expect_eq(fork_hist.messages.items[0].node_id, n1);
        expect_eq(fork_hist.messages.items[1].node_id, n2);
        expect(std.mem.eql(u8, fork_hist.messages.items[2].content, "Let us replace custom tokens with Ed25519 signed PASETO.")).toBe(true);

        // Rewind original session to n3 and branch in-place without losing n4/n5
        store.rewindTo("tenant-a", "sess-main", n3)?;
        const n6 = store.appendMessage("tenant-a", "sess-main", MessageInput {
            role: .ToolResult,
            content: "Retry read with offset=0",
            tool_name: "read_file",
            tool_call_id: "call_01",
            input_tokens: 12,
            timestamp_ms: 1_070,
        })?;
        expect_eq(n6, 6);

        const stats = store.getSessionStats("tenant-a", "sess-main")?;
        expect_eq(stats.node_count, 6); // n4 & n5 preserved in tree
        expect_eq(stats.active_branch_depth, 4); // n1 -> n2 -> n3 -> n6
        expect_eq(stats.head_node_id, n6);
        expect_eq(stats.total_cost_micros, 570);

        // Tenant-b cannot access tenant-a's fork or nodes
        expect_eq(store.countTenantSessions("tenant-a"), 2);
        expect_eq(store.countTenantSessions("tenant-b"), 1);
        let cross_tenant_blocked = false;
        * = store.getSessionStats("tenant-b", fork_id) catch |e| {
            if (e == SessionError.SessionNotFound) cross_tenant_blocked = true;
        };
        expect(cross_tenant_blocked).toBe(true);

        // Touch n4 node directly to verify non-destructive tree storage
        const preserved_n4 = store.getNode("tenant-a", "sess-main", n4)?;
        expect(preserved_n4.role == .ToolResult).toBe(true);
    }

    expect(gpa.deinit() == .ok).toBe(true);
});

test("2. @agent/codeSession — Token-budgeted buildLinearHistory preserves System + newest turns", () => {
    let gpa: std.heap.DebugAllocator(.{}) = .{};
    const alloc = gpa.allocator();

    {
        let store = SessionStore.init(alloc);
        defer store.deinit();

        store.createSession("tenant-ctx", "sess-budget", "Long coding session", 2_000)?;
        * = store.appendMessage("tenant-ctx", "sess-budget", MessageInput {
            role: .System,
            content: "System rules: zero FFI, strict RAII.",
            input_tokens: 100,
            timestamp_ms: 2_001,
        })?;
        * = store.appendMessage("tenant-ctx", "sess-budget", MessageInput {
            role: .User,
            content: "Turn 1 user question",
            input_tokens: 120,
            timestamp_ms: 2_002,
        })?;
        * = store.appendMessage("tenant-ctx", "sess-budget", MessageInput {
            role: .Assistant,
            content: "Turn 1 assistant answer",
            output_tokens: 150,
            timestamp_ms: 2_003,
        })?;
        * = store.appendMessage("tenant-ctx", "sess-budget", MessageInput {
            role: .User,
            content: "Turn 2 user follow-up",
            input_tokens: 80,
            timestamp_ms: 2_004,
        })?;
        * = store.appendMessage("tenant-ctx", "sess-budget", MessageInput {
            role: .Assistant,
            content: "Turn 2 assistant patch",
            output_tokens: 90,
            timestamp_ms: 2_005,
        })?;
        * = store.appendMessage("tenant-ctx", "sess-budget", MessageInput {
            role: .User,
            content: "Turn 3 latest instruction",
            input_tokens: 60,
            timestamp_ms: 2_006,
        })?;

        // Budget = 260 tokens: System (100) + Turn 3 User (60) + Turn 2 Assistant (90) = 250 <= 260
        // Turn 2 User (80) would push to 330 > 260 so older turns are dropped.
        let budgeted = store.buildLinearHistory(alloc, "tenant-ctx", "sess-budget", 260)?;
        defer budgeted.deinit(alloc);

        expect(budgeted.truncated).toBe(true);
        expect_eq(budgeted.total_branch_nodes, 6);
        expect_eq(budgeted.dropped_nodes, 3);
        expect_eq(budgeted.len(), 3);
        expect_eq(budgeted.used_tokens, 250);
        expect(budgeted.used_tokens <= 260).toBe(true);

        // Verify chronological order: System -> Turn 2 Assistant -> Turn 3 User
        expect(budgeted.messages.items[0].role == .System).toBe(true);
        expect(std.mem.eql(u8, budgeted.messages.items[1].content, "Turn 2 assistant patch")).toBe(true);
        expect(std.mem.eql(u8, budgeted.messages.items[2].content, "Turn 3 latest instruction")).toBe(true);
    }

    expect(gpa.deinit() == .ok).toBe(true);
});

test("3. @agent/codeSession — Multi-tenant DiagnosticCache hash invalidation & severity-sorted prompt summary", () => {
    let gpa: std.heap.DebugAllocator(.{}) = .{};
    const alloc = gpa.allocator();

    {
        let cache = DiagnosticCache.init(alloc);
        defer cache.deinit();

        const hash_a_v1 = computeContentHash("fn add(a: i32, b: i32): i32 { return a + b; }");
        const hash_a_v2 = computeContentHash("fn add(a: i32, b: i32): i32 { return a + b + 1; }");
        const hash_b = computeContentHash("pub struct Config { port: u16 }");

        const diags_a: [3]DiagnosticInput = [
            DiagnosticInput {
                severity: .Info,
                line: 2,
                col: 1,
                code: "I001",
                message: "Function can be marked inline",
            },
            DiagnosticInput {
                severity: .Error,
                line: 14,
                col: 9,
                code: "E0105",
                message: "ambiguous condition in control flow statement",
                suggestion: "wrap condition in parentheses",
            },
            DiagnosticInput {
                severity: .Warning,
                line: 8,
                col: 5,
                code: "W002",
                message: "unused local variable 'tmp'",
                suggestion: "prefix with '_' or remove",
            },
        ];
        cache.replaceFileDiagnostics("tenant-lsp", "src/router.cp", hash_a_v1, &diags_a, 3_000)?;

        const diags_b: [2]DiagnosticInput = [
            DiagnosticInput {
                severity: .Error,
                line: 4,
                col: 12,
                code: "E0301",
                message: "cannot assign to immutable borrow '*cfg'",
                suggestion: "declare parameter as '*cfg: Config'",
            },
            DiagnosticInput {
                severity: .Hint,
                line: 1,
                col: 1,
                code: "H010",
                message: "add doc comment",
            },
        ];
        cache.replaceFileDiagnostics("tenant-lsp", "src/config.cp", hash_b, &diags_b, 3_010)?;

        // Another tenant should be isolated
        const other_diags: [1]DiagnosticInput = [
            DiagnosticInput {
                severity: .Error,
                line: 1,
                col: 1,
                code: "E999",
                message: "other tenant secret error",
            },
        ];
        cache.replaceFileDiagnostics("tenant-other", "src/secret.cp", hash_b, &other_diags, 3_020)?;

        // Freshness checks
        expect(cache.isCacheFresh("tenant-lsp", "src/router.cp", hash_a_v1)).toBe(true);
        expect(cache.isCacheFresh("tenant-lsp", "src/router.cp", hash_a_v2)).toBe(false);
        expect(cache.getFileDiagnostics("tenant-lsp", "src/router.cp", hash_a_v1) != null).toBe(true);
        expect(cache.getFileDiagnostics("tenant-lsp", "src/router.cp", hash_a_v2) == null).toBe(true);

        // Full prompt summary must order Error > Warning > Info > Hint and exclude tenant-other
        let full_sum = cache.formatDiagnosticsForPrompt(alloc, "tenant-lsp", 4096)?;
        defer full_sum.deinit(alloc);

        expect_eq(full_sum.total_count, 5);
        expect_eq(full_sum.included_count, 5);
        expect_eq(full_sum.error_count, 2);
        expect_eq(full_sum.warning_count, 1);
        expect_eq(full_sum.info_count, 1);
        expect_eq(full_sum.hint_count, 1);
        expect(full_sum.truncated).toBe(false);
        expect(std.mem.indexOf(u8, full_sum.text, "other tenant secret error") == null).toBe(true);

        const pos_err = std.mem.indexOf(u8, full_sum.text, "[ERROR]") orelse 99999;
        const pos_warn = std.mem.indexOf(u8, full_sum.text, "[WARN]") orelse 99999;
        const pos_info = std.mem.indexOf(u8, full_sum.text, "[INFO]") orelse 99999;
        const pos_hint = std.mem.indexOf(u8, full_sum.text, "[HINT]") orelse 99999;
        expect(pos_err < pos_warn).toBe(true);
        expect(pos_warn < pos_info).toBe(true);
        expect(pos_info < pos_hint).toBe(true);

        // Budgeted prompt summary strictly enforces max_chars while keeping highest-priority errors
        let tight_sum = cache.formatDiagnosticsForPrompt(alloc, "tenant-lsp", 240)?;
        defer tight_sum.deinit(alloc);
        expect(tight_sum.truncated).toBe(true);
        expect(tight_sum.text.len <= 240).toBe(true);
        expect(tight_sum.included_count >= 1 && tight_sum.included_count < 5).toBe(true);
        expect(std.mem.indexOf(u8, tight_sum.text, "[ERROR]") != null).toBe(true);

        // Hash change triggers automatic stale eviction
        expect(cache.invalidateIfStale("tenant-lsp", "src/router.cp", hash_a_v1)).toBe(false);
        expect(cache.invalidateIfStale("tenant-lsp", "src/router.cp", hash_a_v2)).toBe(true);
        expect(cache.isCacheFresh("tenant-lsp", "src/router.cp", hash_a_v1)).toBe(false);
    }

    expect(gpa.deinit() == .ok).toBe(true);
});

test("4. @agent/codeSession — ModelRouter capability/cost routing & 3-strike circuit breaker failover", () => {
    let gpa: std.heap.DebugAllocator(.{}) = .{};
    const alloc = gpa.allocator();

    {
        let router = ModelRouter.initWithPolicy(alloc, 3, 30_000);
        defer router.deinit();

        router.registerModel(ModelSpec {
            model_id: "claude-sonnet-4",
            provider: .Anthropic,
            endpoint: "https://api.anthropic.com/v1/messages",
            context_window: 200_000,
            input_price_per_m: 300,
            output_price_per_m: 1500,
            supports_tools: true,
            capability_tier: .Coding,
            priority: 10,
            fallback_model_id: "gpt-4.1",
        })?;
        router.registerModel(ModelSpec {
            model_id: "gpt-4.1",
            provider: .OpenAI,
            endpoint: "https://api.openai.com/v1/chat/completions",
            context_window: 128_000,
            input_price_per_m: 200,
            output_price_per_m: 800,
            supports_tools: true,
            capability_tier: .Coding,
            priority: 20,
            fallback_model_id: "deepseek-reasoner",
        })?;
        router.registerModel(ModelSpec {
            model_id: "deepseek-reasoner",
            provider: .DeepSeek,
            endpoint: "https://api.deepseek.com/v1/chat/completions",
            context_window: 128_000,
            input_price_per_m: 55,
            output_price_per_m: 219,
            supports_tools: true,
            capability_tier: .Reasoning,
            priority: 30,
            fallback_model_id: "qwen2.5-coder:32b",
        })?;
        router.registerModel(ModelSpec {
            model_id: "qwen2.5-coder:32b",
            provider: .Ollama,
            endpoint: "http://127.0.0.1:11434/api/chat",
            context_window: 32_768,
            input_price_per_m: 0,
            output_price_per_m: 0,
            supports_tools: false,
            capability_tier: .Fast,
            priority: 50,
        })?;
        router.registerModel(ModelSpec {
            model_id: "internal-vllm-coder",
            provider: .Custom,
            endpoint: "http://vllm.internal:8000/v1",
            context_window: 65_536,
            input_price_per_m: 10,
            output_price_per_m: 20,
            supports_tools: true,
            capability_tier: .Coding,
            priority: 40,
        })?;

        // 1) Normal selection picks preferred primary model
        let d1 = router.selectModel(alloc, RouteRequest {
            min_context_window: 100_000,
            require_tools: true,
            min_tier: .Coding,
            preferred_model_id: "claude-sonnet-4",
            now_ms: 10_000,
        })?;
        defer d1.deinit(alloc);
        expect(std.mem.eql(u8, d1.model_id, "claude-sonnet-4")).toBe(true);
        expect(d1.used_fallback).toBe(false);

        // 2) 3-strike circuit breaker trips after 3 consecutive failures
        expect(router.recordFailure("claude-sonnet-4", 10_100)?).toBe(false);
        expect(router.recordFailure("claude-sonnet-4", 10_200)?).toBe(false);
        expect(router.recordFailure("claude-sonnet-4", 10_300)?).toBe(true);
        expect(router.isModelHealthy("claude-sonnet-4", 15_000)?).toBe(false);

        // Next route request fails over cleanly along fallback chain to gpt-4.1
        let d2 = router.selectModel(alloc, RouteRequest {
            min_context_window: 100_000,
            require_tools: true,
            min_tier: .Coding,
            preferred_model_id: "claude-sonnet-4",
            now_ms: 15_000,
        })?;
        defer d2.deinit(alloc);
        expect(std.mem.eql(u8, d2.model_id, "gpt-4.1")).toBe(true);
        expect(d2.used_fallback).toBe(true);
        expect_eq(d2.skipped_unhealthy, 1);

        // 3) Strict cost cap + tool requirement routes to low-cost Custom or DeepSeek endpoint
        let d3 = router.selectModel(alloc, RouteRequest {
            min_context_window: 64_000,
            require_tools: true,
            min_tier: .Coding,
            max_input_price_per_m: 60,
            max_output_price_per_m: 250,
            now_ms: 15_000,
        })?;
        defer d3.deinit(alloc);
        expect(std.mem.eql(u8, d3.model_id, "deepseek-reasoner")).toBe(true);
        expect(d3.provider == .DeepSeek).toBe(true);

        // 4) After cooldown (30_000ms), claude-sonnet-4 becomes half-open eligible and recovers on success
        expect(router.isModelHealthy("claude-sonnet-4", 41_000)?).toBe(true);
        let d4 = router.selectModel(alloc, RouteRequest {
            min_context_window: 100_000,
            require_tools: true,
            min_tier: .Coding,
            preferred_model_id: "claude-sonnet-4",
            now_ms: 41_000,
        })?;
        defer d4.deinit(alloc);
        expect(std.mem.eql(u8, d4.model_id, "claude-sonnet-4")).toBe(true);
        expect(d4.used_fallback).toBe(false);

        router.recordSuccess("claude-sonnet-4", 420)?;
        const health = router.getHealth("claude-sonnet-4")?;
        expect(health.circuit_open).toBe(false);
        expect_eq(health.consecutive_failures, 0);
        expect_eq(health.total_successes, 1);
        expect_eq(health.total_failures, 3);

        // 5) Impossible constraint returns NoEligibleModel
        let no_model = false;
        * = router.selectModel(alloc, RouteRequest {
            min_context_window: 1_000_000,
            require_tools: true,
            min_tier: .Reasoning,
            now_ms: 42_000,
        }) catch |e| {
            if (e == SessionError.NoEligibleModel) no_model = true;
        };
        expect(no_model).toBe(true);
    }

    expect(gpa.deinit() == .ok).toBe(true);
});

test("5. @agent/codeSession — Zstd CSN1 hibernation, cross-instance thaw & continued branching", () => {
    let gpa: std.heap.DebugAllocator(.{}) = .{};
    const alloc = gpa.allocator();

    {
        let store1 = SessionStore.init(alloc);
        defer store1.deinit();

        store1.createSession("tenant-hib", "sess-capcode", "CapCode multi-branch debug", 50_000)?;
        const sys_id = store1.appendMessage("tenant-hib", "sess-capcode", MessageInput {
            role: .System,
            content: "You are CapCode running on Capdux. Always verify edits with cap test and ensure deterministic zero-leak RAII.",
            input_tokens: 48,
            timestamp_ms: 50_001,
        })?;

        // Populate realistic multi-turn + multi-branch conversation for Zstd ratio measurement
        let turn: usize = 0;
        let branch_anchor: u64 = sys_id;
        while (turn < 10) {
            const uid = store1.appendMessage("tenant-hib", "sess-capcode", MessageInput {
                role: .User,
                content: "Inspect packages/@agent/codeWorkspace/src/index.cp and verify TenantPathJail canonicalization & Unified Diff rollback invariants.",
                input_tokens: 42,
                timestamp_ms: 50_010 + (turn as i64) * 100,
            })?;
            const aid = store1.appendMessage("tenant-hib", "sess-capcode", MessageInput {
                role: .Assistant,
                content: "Verified TenantPathJail rejects traversal, null bytes, and sensitive patterns (.env, .git/config, *.pem); Unified Diff applies all hunks onto a staging buffer before commit.",
                model_id: "claude-sonnet-4",
                input_tokens: 180,
                output_tokens: 64,
                cost_micros: 310,
                timestamp_ms: 50_050 + (turn as i64) * 100,
            })?;
            if (turn == 4) branch_anchor = uid;
            * = aid;
            turn += 1;
        }

        // Create an in-session side branch from turn 4 before hibernating
        const side_id = store1.appendMessageAt("tenant-hib", "sess-capcode", branch_anchor, MessageInput {
            role: .Assistant,
            content: "Side branch: benchmarking Zstd level-3 snapshot compression ratio for Capdux hibernation.",
            model_id: "deepseek-reasoner",
            input_tokens: 90,
            output_tokens: 35,
            cost_micros: 45,
            timestamp_ms: 52_000,
        })?;

        const pre_stats = store1.getSessionStats("tenant-hib", "sess-capcode")?;
        expect_eq(pre_stats.node_count, 22);
        expect_eq(pre_stats.head_node_id, side_id);

        // Hibernate to Zstd CSN1 binary blob
        let snap = store1.hibernateSession(alloc, "tenant-hib", "sess-capcode")?;
        defer snap.deinit(alloc);

        expect(std.mem.eql(u8, HIBERNATE_MAGIC, "CSN1")).toBe(true);
        expect(snap.raw_bytes > 3000).toBe(true);
        expect(snap.compressed_bytes > 0 && snap.compressed_bytes < snap.raw_bytes).toBe(true);
        const ratio = snap.compressionRatio();
        expect(ratio >= 3.0).toBe(true);
        std.debug.print(
            "[CSN1 Zstd] raw={d}B compressed={d}B ratio={d:.2}x nodes={d}\n",
            .{ snap.raw_bytes, snap.compressed_bytes, ratio, snap.node_count },
        );

        // Thaw into a brand-new SessionStore instance
        let store2 = SessionStore.init(alloc);
        defer store2.deinit();

        let summary = store2.thawSession(alloc, snap.compressed)?;
        defer summary.deinit(alloc);
        expect(std.mem.eql(u8, summary.tenant_id, "tenant-hib")).toBe(true);
        expect(std.mem.eql(u8, summary.session_id, "sess-capcode")).toBe(true);
        expect_eq(summary.node_count, pre_stats.node_count);
        expect_eq(summary.head_node_id, pre_stats.head_node_id);
        expect_eq(summary.total_cost_micros, pre_stats.total_cost_micros);

        // Continue appending & forking on the thawed instance
        const post_id = store2.appendMessage("tenant-hib", "sess-capcode", MessageInput {
            role: .User,
            content: "Resumed after hibernation; proceed to final verification.",
            input_tokens: 20,
            timestamp_ms: 60_000,
        })?;
        expect_eq(post_id, 23);

        const resumed_fork = store2.forkSession(alloc, "tenant-hib", "sess-capcode", post_id, "Post-thaw fork")?;
        defer alloc.free(resumed_fork);
        let fork_hist = store2.buildLinearHistory(alloc, "tenant-hib", resumed_fork, 0)?;
        defer fork_hist.deinit(alloc);
        expect(fork_hist.len() > 0).toBe(true);
        expect(std.mem.eql(u8, fork_hist.messages.items[fork_hist.len() - 1].content, "Resumed after hibernation; proceed to final verification.")).toBe(true);

        // Corrupted blob must fail cleanly without leaking
        let corrupt_failed = false;
        * = store2.thawSession(alloc, "NOT_A_VALID_ZSTD_CSN1_BLOB") catch |e| {
            if (e == SessionError.DecompressionFailed || e == SessionError.InvalidSnapshotBlob) {
                corrupt_failed = true;
            }
        };
        expect(corrupt_failed).toBe(true);
    }

    expect(gpa.deinit() == .ok).toBe(true);
});
