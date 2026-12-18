// CapCode Cloud Multi-Tenant Coding Agent End-to-End Integration Suite (Batch 66a)
// Verifies full-stack cooperation across all 5 pure-CP, zero-FFI @cap/* core packages:
//   1. @cap/code-workspace     — TenantPathJail, multi-tenant code sandbox, Unified Diff / SEARCH-REPLACE atomic rollback,
//                                zero-FFI RepoMap skeleton & Zstd "CWK1" hibernation
//   2. @cap/code-session       — Multi-tenant SessionStore tree & forkSession, DiagnosticCache content-hash invalidation,
//                                ModelRouter 3-strike circuit breaker failover & Zstd "CSN1" hibernation
//   3. @cap/oauth-vault        — Per-tenant HKDF + ChaCha20-Poly1305 BYO API key vault with cross-tenant isolation
//   4. @cap/agent-egress-relay — "CRLY" ChaCha20-Poly1305 AEAD tunnel framing & BYO-Edge routing
//   5. @cap/usage-ledger       — 128-bit micro-USD token metering, per-tenant budget circuit breaker & Zstd snapshot
// Every scenario runs under a single std.heap.DebugAllocator(.{}) and asserts 0 bytes leaked (deinit() == .ok).

const std = @import("std");
import { test, expect, expect_eq } from "cap:test";

import {
    SNAPSHOT_MAGIC,
    WorkspaceError,
    TenantQuota,
    RepoMapOptions,
    CodeWorkspaceHub,
} from "@cap/code-workspace";

import {
    HIBERNATE_MAGIC,
    SessionError,
    MessageInput,
    SessionStore,
    DiagnosticInput,
    DiagnosticCache,
    computeContentHash,
    ModelSpec,
    RouteRequest,
    ModelRouter,
} from "@cap/code-session";

import {
    OAuthVaultError,
    OAuthTokenSet,
    TenantTokenVault,
} from "@cap/oauth-vault";

import {
    FRAME_OVERHEAD,
    RelayError,
    RelayConfig,
    EgressRelayHub,
    encodeEncryptedFrame,
    decodeEncryptedFrame,
} from "@cap/agent-egress-relay";

import {
    MICRO_USD_PER_USD,
    UsageLedgerError,
    ModelPrice,
    UsageLedger,
} from "@cap/usage-ledger";

fn makeSecret32(seed: u8): [32]u8 {
    let out: [32]u8 = undefined;
    let i: usize = 0;
    while (i < 32) {
        out[i] = seed +% ((i * 7) as u8);
        i += 1;
    }
    return out;
}

fn makeNonce12(seed: u8): [12]u8 {
    let out: [12]u8 = undefined;
    let i: usize = 0;
    while (i < 12) {
        out[i] = seed +% ((i * 11) as u8);
        i += 1;
    }
    return out;
}

test("1. CapCode E2E — Multi-tenant code sandbox, zero-FFI RepoMap & TenantPathJail defense", () => {
    let gpa: std.heap.DebugAllocator(.{}) = .{};
    const alloc = gpa.allocator();

    {
        let hub = CodeWorkspaceHub.initWithQuota(alloc, TenantQuota {
            max_files: 32,
            max_total_bytes: 65_536,
            max_file_bytes: 16_384,
            zstd_level: 3,
        });
        defer hub.deinit();

        // Populate independent multi-language repositories (.cp / .ts / .rs) for tenant-alice & tenant-bob
        * = hub.writeFile("tenant-alice", "src/auth/jwt.cp",
            "// Alice JWT authentication module\n" ++
            "pub struct JwtVerifier {\n" ++
            "    issuer: []const u8,\n" ++
            "}\n" ++
            "pub fn verifyJwtToken(token: []const u8, now_sec: i64): bool {\n" ++
            "    return token.len > 0 && now_sec > 0;\n" ++
            "}\n", 1_000)?;

        * = hub.writeFile("tenant-alice", "web/session_client.ts",
            "export interface SessionClientConfig {\n" ++
            "    endpoint: string;\n" ++
            "}\n" ++
            "export async function refreshAuthSession(token: string): Promise<boolean> {\n" ++
            "    return token.length > 0;\n" ++
            "}\n", 1_010)?;

        * = hub.writeFile("tenant-alice", "compiler/parser.rs",
            "pub struct ExprParser {\n" ++
            "    cursor: usize,\n" ++
            "}\n" ++
            "pub fn parse_module(source: &str) -> usize {\n" ++
            "    source.len()\n" ++
            "}\n", 1_020)?;

        * = hub.writeFile("tenant-alice", "src/config.cp",
            "pub struct AppConfig {\n" ++
            "    tenant: []const u8,\n" ++
            "}\n", 1_030)?;

        // tenant-bob has its own independent files, including a same-path src/config.cp
        * = hub.writeFile("tenant-bob", "src/config.cp",
            "pub struct BobSecretConfig {\n" ++
            "    billing_tier: []const u8,\n" ++
            "}\n", 1_040)?;

        * = hub.writeFile("tenant-bob", "web/billing_ui.ts",
            "export function renderBobInvoice(id: string): string {\n" ++
            "    return id;\n" ++
            "}\n", 1_050)?;

        * = hub.writeFile("tenant-bob", "engine/ledger_core.rs",
            "pub fn compute_bob_settlement(cents: u64) -> u64 {\n" ++
            "    cents\n" ++
            "}\n", 1_060)?;

        // Verify strict cross-tenant isolation
        expect(hub.fileExists("tenant-alice", "src/auth/jwt.cp")).toBe(true);
        expect(hub.fileExists("tenant-bob", "src/auth/jwt.cp")).toBe(false);
        expect(hub.fileExists("tenant-alice", "engine/ledger_core.rs")).toBe(false);
        expect(std.mem.indexOf(u8, hub.readFile("tenant-alice", "src/config.cp")?, "AppConfig") != null).toBe(true);
        expect(std.mem.indexOf(u8, hub.readFile("tenant-bob", "src/config.cp")?, "BobSecretConfig") != null).toBe(true);

        let cross_read_missing = false;
        * = hub.readFile("tenant-bob", "src/auth/jwt.cp") catch |e| {
            if (e == WorkspaceError.FileNotFound) cross_read_missing = true;
        };
        expect(cross_read_missing).toBe(true);

        // TenantPathJail must block path traversal (../.env) and sensitive files (.git/config)
        let traversal_blocked = false;
        * = hub.writeFile("tenant-alice", "../.env", "API_KEY=leak", 1_070) catch |e| {
            if (e == WorkspaceError.PathTraversal) traversal_blocked = true;
        };
        expect(traversal_blocked).toBe(true);

        let git_config_blocked = false;
        * = hub.writeFile("tenant-alice", ".git/config", "[core]\n", 1_080) catch |e| {
            if (e == WorkspaceError.SensitivePathBlocked) git_config_blocked = true;
        };
        expect(git_config_blocked).toBe(true);

        let dot_env_blocked = false;
        * = hub.writeFile("tenant-bob", "deploy/.env", "SECRET=1", 1_090) catch |e| {
            if (e == WorkspaceError.SensitivePathBlocked) dot_env_blocked = true;
        };
        expect(dot_env_blocked).toBe(true);

        // Build full RepoMap for tenant-alice with query prioritizing "jwt verify"
        let full_map = hub.buildRepoMap(alloc, "tenant-alice", RepoMapOptions {
            query: "jwt verify",
            max_chars: 4096,
            max_tokens_est: 0,
        })?;
        defer full_map.deinit(alloc);

        expect_eq(full_map.files_scanned, 4 as usize);
        expect_eq(full_map.files_included, 4 as usize);
        expect(full_map.truncated).toBe(false);

        // All 3 languages (.cp, .ts, .rs) must appear, and ZERO tenant-bob symbols may leak
        expect(std.mem.indexOf(u8, full_map.text, "src/auth/jwt.cp:") != null).toBe(true);
        expect(std.mem.indexOf(u8, full_map.text, "pub fn verifyJwtToken") != null).toBe(true);
        expect(std.mem.indexOf(u8, full_map.text, "export async function refreshAuthSession") != null).toBe(true);
        expect(std.mem.indexOf(u8, full_map.text, "pub fn parse_module") != null).toBe(true);
        expect(std.mem.indexOf(u8, full_map.text, "BobSecretConfig") == null).toBe(true);
        expect(std.mem.indexOf(u8, full_map.text, "compute_bob_settlement") == null).toBe(true);

        // Keyword weighting must rank src/auth/jwt.cp strictly ahead of compiler/parser.rs
        const jwt_pos = std.mem.indexOf(u8, full_map.text, "src/auth/jwt.cp:").?;
        const parser_pos = std.mem.indexOf(u8, full_map.text, "compiler/parser.rs:").?;
        expect(jwt_pos < parser_pos).toBe(true);

        // Token-budgeted RepoMap (max_tokens_est = 40 -> <= 160 chars) must truncate while preserving top-ranked file
        let tight_map = hub.buildRepoMap(alloc, "tenant-alice", RepoMapOptions {
            query: "jwt verify",
            max_chars: 2048,
            max_tokens_est: 40,
        })?;
        defer tight_map.deinit(alloc);

        expect(tight_map.truncated).toBe(true);
        expect(tight_map.text.len <= 160).toBe(true);
        expect(std.mem.indexOf(u8, tight_map.text, "src/auth/jwt.cp:") != null).toBe(true);
    }

    expect(gpa.deinit() == .ok).toBe(true);
});

test("2. CapCode E2E — Multi-model routing, OAuth vault, CRLY BYO-Edge tunnel & 3-strike failover billing", () => {
    let gpa: std.heap.DebugAllocator(.{}) = .{};
    const alloc = gpa.allocator();

    {
        const t0: i64 = 1_740_000_000_000;
        const t0_sec: i64 = 1_740_000_000;

        // 1) Initialize ModelRouter with 3-strike circuit breaker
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
        })?;

        // 2) Initialize per-tenant OAuth vault and seal Alice's BYO keys
        let vault = TenantTokenVault.init(alloc, "capcode-vault-master-key-32byte!")?;
        defer vault.deinit();

        let alice_ant = OAuthTokenSet.initOwned(
            alloc,
            "sk-ant-alice-byo-secret-001",
            "rt-ant-alice",
            "Bearer",
            "coding:invoke",
            t0_sec + 86_400,
        )?;
        defer alice_ant.deinit();

        let alice_oai = OAuthTokenSet.initOwned(
            alloc,
            "sk-oai-alice-byo-secret-002",
            "rt-oai-alice",
            "Bearer",
            "coding:invoke",
            t0_sec + 86_400,
        )?;
        defer alice_oai.deinit();

        const sealed_ant = vault.sealToken(alloc, "tenant-alice", "anthropic", &alice_ant)?;
        defer alloc.free(sealed_ant);
        const sealed_oai = vault.sealToken(alloc, "tenant-alice", "openai", &alice_oai)?;
        defer alloc.free(sealed_oai);

        // Cross-tenant unseal must fail cleanly
        let cross_unseal_blocked = false;
        * = vault.unsealToken(alloc, "tenant-bob", "anthropic", sealed_ant) catch |e| {
            if (e == OAuthVaultError.DecryptionFailed) cross_unseal_blocked = true;
        };
        expect(cross_unseal_blocked).toBe(true);

        // 3) Initialize BYO-Edge EgressRelayHub & UsageLedger
        let relay = EgressRelayHub.initWithConfig(alloc, RelayConfig {
            heartbeat_stale_ms: 30_000,
            circuit_fail_threshold: 3,
            circuit_cooldown_ms: 60_000,
            ewma_alpha: 0.3,
            zstd_level: 3,
        });
        defer relay.deinit();

        const alice_edge_key = makeSecret32(0x41);
        const bob_edge_key = makeSecret32(0x42);
        relay.registerNode("tenant-alice", "alice-macbook-edge", .DesktopDaemon, "us-west", alice_edge_key, 8, t0)?;
        relay.heartbeat("tenant-alice", "alice-macbook-edge", 14.0, t0 + 100)?;

        let ledger = UsageLedger.init(alloc);
        defer ledger.deinit();
        ledger.setModelPrice(ModelPrice {
            model: "claude-sonnet-4",
            input_micro_usd_per_1k: 3_000,
            cached_input_micro_usd_per_1k: 300,
            output_micro_usd_per_1k: 15_000,
        })?;
        ledger.setModelPrice(ModelPrice {
            model: "gpt-4.1",
            input_micro_usd_per_1k: 2_000,
            cached_input_micro_usd_per_1k: 500,
            output_micro_usd_per_1k: 8_000,
        })?;

        // 4) Primary route selection picks claude-sonnet-4 for Coding + 100k context
        let d_primary = router.selectModel(alloc, RouteRequest {
            min_context_window: 100_000,
            require_tools: true,
            min_tier: .Coding,
            preferred_model_id: "claude-sonnet-4",
            now_ms: t0 + 200,
        })?;
        defer d_primary.deinit(alloc);
        expect(std.mem.eql(u8, d_primary.model_id, "claude-sonnet-4")).toBe(true);
        expect(d_primary.used_fallback).toBe(false);

        // Unseal tenant-alice's Anthropic key & wrap upstream payload in a "CRLY" AEAD tunnel frame
        let cred_ant = vault.unsealToken(alloc, "tenant-alice", "anthropic", sealed_ant)?;
        defer cred_ant.deinit();
        expect(std.mem.eql(u8, cred_ant.access_token, "sk-ant-alice-byo-secret-001")).toBe(true);

        const edge_route = relay.selectRoute("tenant-alice", "us-west", t0 + 250, false)?;
        expect(edge_route.decision == .EdgeNode).toBe(true);
        expect(std.mem.eql(u8, edge_route.node_id, "alice-macbook-edge")).toBe(true);

        let payload_buf: [256]u8 = undefined;
        const primary_payload = std.fmt.bufPrint(
            &payload_buf,
            "{{\"model\":\"{s}\",\"auth\":\"Bearer {s}\",\"task\":\"fix_jwt\"}}",
            .{ d_primary.model_id, cred_ant.access_token },
        ) catch unreachable;

        const wire_frame = encodeEncryptedFrame(
            alloc,
            alice_edge_key,
            .HttpRequest,
            2001,
            1,
            makeNonce12(0x10),
            primary_payload,
        )?;
        defer alloc.free(wire_frame);
        expect_eq(wire_frame.len, FRAME_OVERHEAD + primary_payload.len);
        expect(std.mem.eql(u8, wire_frame[0..4], "CRLY")).toBe(true);
        expect(std.mem.indexOf(u8, wire_frame, "sk-ant-alice-byo-secret") == null).toBe(true);

        let decoded_frame = decodeEncryptedFrame(alloc, alice_edge_key, wire_frame)?;
        defer decoded_frame.deinit(alloc);
        expect(decoded_frame.kind == .HttpRequest).toBe(true);
        expect(std.mem.eql(u8, decoded_frame.payload, primary_payload)).toBe(true);

        // Another tenant's edge key MUST fail AEAD authentication
        let wrong_key_rejected = false;
        * = decodeEncryptedFrame(alloc, bob_edge_key, wire_frame) catch |e| {
            if (e == RelayError.AuthFailed) wrong_key_rejected = true;
        };
        expect(wrong_key_rejected).toBe(true);

        // 5) Simulate 3 consecutive upstream failures on claude-sonnet-4 -> circuit trips open
        expect(router.recordFailure("claude-sonnet-4", t0 + 300)?).toBe(false);
        expect(router.recordFailure("claude-sonnet-4", t0 + 400)?).toBe(false);
        expect(router.recordFailure("claude-sonnet-4", t0 + 500)?).toBe(true);
        expect(router.isModelHealthy("claude-sonnet-4", t0 + 600)?).toBe(false);

        // 6) Next selection automatically fails over to backup model gpt-4.1
        let d_fallback = router.selectModel(alloc, RouteRequest {
            min_context_window: 100_000,
            require_tools: true,
            min_tier: .Coding,
            preferred_model_id: "claude-sonnet-4",
            now_ms: t0 + 600,
        })?;
        defer d_fallback.deinit(alloc);
        expect(std.mem.eql(u8, d_fallback.model_id, "gpt-4.1")).toBe(true);
        expect(d_fallback.used_fallback).toBe(true);
        expect_eq(d_fallback.skipped_unhealthy, 1);

        // Unseal Alice's OpenAI key, tunnel over BYO-Edge, mark success & meter inference cost
        let cred_oai = vault.unsealToken(alloc, "tenant-alice", "openai", sealed_oai)?;
        defer cred_oai.deinit();
        expect(std.mem.eql(u8, cred_oai.access_token, "sk-oai-alice-byo-secret-002")).toBe(true);

        let fb_buf: [256]u8 = undefined;
        const fb_payload = std.fmt.bufPrint(
            &fb_buf,
            "{{\"model\":\"{s}\",\"auth\":\"Bearer {s}\",\"task\":\"fix_jwt_retry\"}}",
            .{ d_fallback.model_id, cred_oai.access_token },
        ) catch unreachable;

        const fb_frame = encodeEncryptedFrame(
            alloc,
            alice_edge_key,
            .HttpRequest,
            2002,
            1,
            makeNonce12(0x20),
            fb_payload,
        )?;
        defer alloc.free(fb_frame);
        let fb_decoded = decodeEncryptedFrame(alloc, alice_edge_key, fb_frame)?;
        defer fb_decoded.deinit(alloc);
        expect(std.mem.eql(u8, fb_decoded.payload, fb_payload)).toBe(true);

        relay.recordSuccess("tenant-alice", "alice-macbook-edge", 22.5, t0 + 650)?;
        router.recordSuccess("gpt-4.1", 310)?;

        // Record fallback inference usage: 40k input ($0.08) + 10k cached ($0.005) + 5k output ($0.04) = 125_000 uUSD
        * = ledger.recordUsage(
            "tenant-alice",
            "capcode-agent-alice",
            d_fallback.model_id,
            40_000,
            10_000,
            5_000,
            t0_sec + 1,
        )?;

        const rollup = ledger.rollupTenant("tenant-alice", t0_sec, t0_sec + 60);
        expect_eq(rollup.total_requests, 1 as u64);
        expect_eq(rollup.total_cost_micro_usd, 125_000 as u64);
    }

    expect(gpa.deinit() == .ok).toBe(true);
});

test("3. CapCode E2E — Session tree fork exploration, atomic patch rollback/apply & LSP DiagnosticCache loop", () => {
    let gpa: std.heap.DebugAllocator(.{}) = .{};
    const alloc = gpa.allocator();

    {
        let hub = CodeWorkspaceHub.init(alloc);
        defer hub.deinit();

        let store = SessionStore.init(alloc);
        defer store.deinit();

        let diag_cache = DiagnosticCache.init(alloc);
        defer diag_cache.deinit();

        // Initial buggy source file in tenant-alice workspace
        const buggy_src =
            "// Token expiry check\n" ++
            "pub fn isExpired(exp_sec: i64, now_sec: i64): bool {\n" ++
            "    let unused_flag: bool = false;\n" ++
            "    if (now_sec > exp_sec) {\n" ++
            "        return true;\n" ++
            "    }\n" ++
            "    return false;\n" ++
            "}\n";
        * = hub.writeFile("tenant-alice", "src/auth/verify.cp", buggy_src, 3_000)?;
        const hash_v1 = computeContentHash(buggy_src);

        // Seed initial LSP diagnostics for v1
        const init_diags: [2]DiagnosticInput = [
            DiagnosticInput {
                severity: .Warning,
                line: 3,
                col: 9,
                code: "W002",
                message: "unused local variable 'unused_flag'",
                suggestion: "remove unused variable",
            },
            DiagnosticInput {
                severity: .Info,
                line: 2,
                col: 1,
                code: "I004",
                message: "consider boundary test when now_sec == exp_sec",
            },
        ];
        diag_cache.replaceFileDiagnostics("tenant-alice", "src/auth/verify.cp", hash_v1, &init_diags, 3_005)?;
        expect(diag_cache.isCacheFresh("tenant-alice", "src/auth/verify.cp", hash_v1)).toBe(true);

        // Build base SessionStore tree for bugfix task
        store.createSession("tenant-alice", "sess-bugfix", "Fix token expiry boundary", 3_010)?;
        * = store.appendMessage("tenant-alice", "sess-bugfix", MessageInput {
            role: .System,
            content: "You are CapCode. Always apply minimal patches and verify diagnostics.",
            input_tokens: 32,
            timestamp_ms: 3_011,
        })?;
        const base_node = store.appendMessage("tenant-alice", "sess-bugfix", MessageInput {
            role: .User,
            content: "Tokens must expire when now_sec >= exp_sec, and remove unused_flag.",
            input_tokens: 28,
            timestamp_ms: 3_012,
        })?;

        // Fork Plan A & Plan B from the exact same base_node
        const fork_a = store.forkSession(alloc, "tenant-alice", "sess-bugfix", base_node, "Plan A: stale patch")?;
        defer alloc.free(fork_a);
        const fork_b = store.forkSession(alloc, "tenant-alice", "sess-bugfix", base_node, "Plan B: clean unified diff")?;
        defer alloc.free(fork_b);

        // Plan A: record exploration turn and attempt an invalid Unified Diff -> ContextMismatch atomic rollback
        * = store.appendMessage("tenant-alice", fork_a, MessageInput {
            role: .Assistant,
            content: "Plan A: applying speculative patch with outdated context.",
            model_id: "claude-sonnet-4",
            input_tokens: 60,
            output_tokens: 24,
            cost_micros: 110,
            timestamp_ms: 3_020,
        })?;

        const bad_diff =
            "--- a/src/auth/verify.cp\n" ++
            "+++ b/src/auth/verify.cp\n" ++
            "@@ -2,4 +2,3 @@\n" ++
            " pub fn isExpired(exp_sec: i64, now_sec: i64): bool {\n" ++
            "-    let nonexistent_var: i32 = 42;\n" ++
            "     if (now_sec > exp_sec) {\n" ++
            "         return true;\n";

        let rollback_triggered = false;
        * = hub.applyUnifiedPatch("tenant-alice", "src/auth/verify.cp", bad_diff, 3_025) catch |e| {
            if (e == WorkspaceError.ContextMismatch) rollback_triggered = true;
        };
        expect(rollback_triggered).toBe(true);

        // File content must remain byte-for-byte unchanged and DiagnosticCache still fresh
        const after_a = hub.readFile("tenant-alice", "src/auth/verify.cp")?;
        expect(std.mem.eql(u8, after_a, buggy_src)).toBe(true);
        expect(diag_cache.isCacheFresh("tenant-alice", "src/auth/verify.cp", computeContentHash(after_a))).toBe(true);

        // Plan B: apply valid Unified Diff patch
        * = store.appendMessage("tenant-alice", fork_b, MessageInput {
            role: .Assistant,
            content: "Plan B: removing unused_flag and tightening expiry boundary to now_sec >= exp_sec.",
            model_id: "gpt-4.1",
            input_tokens: 60,
            output_tokens: 30,
            cost_micros: 95,
            timestamp_ms: 3_030,
        })?;

        const good_diff =
            "--- a/src/auth/verify.cp\n" ++
            "+++ b/src/auth/verify.cp\n" ++
            "@@ -1,6 +1,5 @@\n" ++
            " // Token expiry check\n" ++
            " pub fn isExpired(exp_sec: i64, now_sec: i64): bool {\n" ++
            "-    let unused_flag: bool = false;\n" ++
            "-    if (now_sec > exp_sec) {\n" ++
            "+    if (now_sec >= exp_sec) {\n" ++
            "         return true;\n" ++
            "     }\n";

        const new_rev = hub.applyUnifiedPatch("tenant-alice", "src/auth/verify.cp", good_diff, 3_035)?;
        expect_eq(new_rev, 2 as u64);

        const patched_src = hub.readFile("tenant-alice", "src/auth/verify.cp")?;
        expect(std.mem.indexOf(u8, patched_src, "now_sec >= exp_sec") != null).toBe(true);
        expect(std.mem.indexOf(u8, patched_src, "unused_flag") == null).toBe(true);

        // Content hash changed -> DiagnosticCache must detect staleness & evict old diagnostics
        const hash_v2 = computeContentHash(patched_src);
        expect(hash_v2 != hash_v1).toBe(true);
        expect(diag_cache.invalidateIfStale("tenant-alice", "src/auth/verify.cp", hash_v2)).toBe(true);
        expect(diag_cache.isCacheFresh("tenant-alice", "src/auth/verify.cp", hash_v1)).toBe(false);

        // Re-populate post-patch diagnostics in unsorted order (Hint, Warning, Error, Info)
        const v2_diags: [4]DiagnosticInput = [
            DiagnosticInput {
                severity: .Hint,
                line: 1,
                col: 1,
                code: "H001",
                message: "add module doc comment",
            },
            DiagnosticInput {
                severity: .Warning,
                line: 5,
                col: 5,
                code: "W011",
                message: "redundant return branch can be simplified",
                suggestion: "return now_sec >= exp_sec;",
            },
            DiagnosticInput {
                severity: .Error,
                line: 3,
                col: 9,
                code: "E0210",
                message: "missing clock skew guard on expiry boundary",
                suggestion: "validate now_sec >= 0 before comparison",
            },
            DiagnosticInput {
                severity: .Info,
                line: 2,
                col: 1,
                code: "I002",
                message: "function is eligible for inline optimization",
            },
        ];
        diag_cache.replaceFileDiagnostics("tenant-alice", "src/auth/verify.cp", hash_v2, &v2_diags, 3_040)?;
        expect(diag_cache.isCacheFresh("tenant-alice", "src/auth/verify.cp", hash_v2)).toBe(true);

        // Verify prompt summary orders Error > Warning > Info > Hint
        let summary = diag_cache.formatDiagnosticsForPrompt(alloc, "tenant-alice", 2048)?;
        defer summary.deinit(alloc);

        expect_eq(summary.total_count, 4);
        expect_eq(summary.error_count, 1);
        expect_eq(summary.warning_count, 1);
        expect_eq(summary.info_count, 1);
        expect_eq(summary.hint_count, 1);

        const pos_err = std.mem.indexOf(u8, summary.text, "[ERROR]") orelse 99999;
        const pos_warn = std.mem.indexOf(u8, summary.text, "[WARN]") orelse 99999;
        const pos_info = std.mem.indexOf(u8, summary.text, "[INFO]") orelse 99999;
        const pos_hint = std.mem.indexOf(u8, summary.text, "[HINT]") orelse 99999;
        expect(pos_err < pos_warn).toBe(true);
        expect(pos_warn < pos_info).toBe(true);
        expect(pos_info < pos_hint).toBe(true);

        // Verify Plan A and Plan B branches remain cleanly isolated in SessionStore
        let hist_a = store.buildLinearHistory(alloc, "tenant-alice", fork_a, 0)?;
        defer hist_a.deinit(alloc);
        let hist_b = store.buildLinearHistory(alloc, "tenant-alice", fork_b, 0)?;
        defer hist_b.deinit(alloc);
        expect_eq(hist_a.len(), 3);
        expect_eq(hist_b.len(), 3);
        expect(std.mem.indexOf(u8, hist_a.messages.items[2].content, "Plan A") != null).toBe(true);
        expect(std.mem.indexOf(u8, hist_b.messages.items[2].content, "Plan B") != null).toBe(true);
    }

    expect(gpa.deinit() == .ok).toBe(true);
});

test("4. CapCode E2E — Full-stack Zstd hibernation/thaw, budget circuit breaker & single DebugAllocator zero-leak", () => {
    let gpa: std.heap.DebugAllocator(.{}) = .{};
    const alloc = gpa.allocator();

    {
        const base_sec: i64 = 1_740_100_000;
        const base_ms: i64 = base_sec * 1000;

        // Spin up all 5 core subsystems on a single DebugAllocator
        let hub1 = CodeWorkspaceHub.init(alloc);
        defer hub1.deinit();

        let store1 = SessionStore.init(alloc);
        defer store1.deinit();

        let router = ModelRouter.initWithPolicy(alloc, 3, 30_000);
        defer router.deinit();

        let vault = TenantTokenVault.init(alloc, "capcode-fullstack-master-32byte!")?;
        defer vault.deinit();

        let relay = EgressRelayHub.init(alloc);
        defer relay.deinit();

        let ledger = UsageLedger.init(alloc);
        defer ledger.deinit();

        // 1) Populate realistic multi-file repository & multi-turn session tree for tenant-alice
        let idx: usize = 0;
        while (idx < 10) {
            let path_buf: [64]u8 = undefined;
            const path = std.fmt.bufPrint(&path_buf, "src/service_{d}.cp", .{idx}) catch unreachable;
            let body_buf: [1024]u8 = undefined;
            const body = std.fmt.bufPrint(
                &body_buf,
                "// CapCode tenant-alice microservice {d}\n" ++
                "pub struct Worker_{d} {{\n" ++
                "    tenant_id: []const u8,\n" ++
                "    max_concurrency: u32,\n" ++
                "    timeout_ms: u64,\n" ++
                "}}\n" ++
                "pub fn executeTask_{d}(w: Worker_{d}, input: []const u8): usize {{\n" ++
                "    if (input.len == 0) return 0;\n" ++
                "    return input.len + w.max_concurrency;\n" ++
                "}}\n",
                .{ idx, idx, idx, idx },
            ) catch unreachable;
            * = hub1.writeFile("tenant-alice", path, body, base_ms + (idx as i64) * 10)?;
            idx += 1;
        }
        * = hub1.applySearchReplace("tenant-alice", "src/service_0.cp", "timeout_ms: u64,", "timeout_ms: u128,", true, base_ms + 500)?;

        store1.createSession("tenant-alice", "sess-fullstack", "CapCode full-stack hibernation", base_ms)?;
        const sys_node = store1.appendMessage("tenant-alice", "sess-fullstack", MessageInput {
            role: .System,
            content: "You are CapCode cloud coding agent. Maintain zero-FFI purity and deterministic RAII.",
            input_tokens: 45,
            timestamp_ms: base_ms + 1,
        })?;
        let turn: usize = 0;
        let anchor_node: u64 = sys_node;
        while (turn < 8) {
            const un = store1.appendMessage("tenant-alice", "sess-fullstack", MessageInput {
                role: .User,
                content: "Audit src/service_0.cp for concurrency limits, timeout overflow, and RepoMap symbol indexing.",
                input_tokens: 38,
                timestamp_ms: base_ms + 100 + (turn as i64) * 100,
            })?;
            * = store1.appendMessage("tenant-alice", "sess-fullstack", MessageInput {
                role: .Assistant,
                content: "Audited src/service_0.cp: upgraded timeout_ms to u128 and verified TenantPathJail isolation.",
                model_id: "claude-sonnet-4",
                input_tokens: 160,
                output_tokens: 58,
                cost_micros: 280,
                timestamp_ms: base_ms + 150 + (turn as i64) * 100,
            })?;
            if (turn == 3) anchor_node = un;
            turn += 1;
        }
        // Add a side branch before hibernation
        * = store1.appendMessageAt("tenant-alice", "sess-fullstack", anchor_node, MessageInput {
            role: .Assistant,
            content: "Alternative branch: keep timeout_ms as u64 with checked saturating arithmetic.",
            model_id: "gpt-4.1",
            input_tokens: 90,
            output_tokens: 40,
            cost_micros: 120,
            timestamp_ms: base_ms + 2_000,
        })?;

        const pre_sess_stats = store1.getSessionStats("tenant-alice", "sess-fullstack")?;

        // 2) Simultaneously hibernate Workspace (Zstd "CWK1") & SessionTree (Zstd "CSN1")
        let ws_snap = hub1.snapshotTenant(alloc, "tenant-alice")?;
        defer ws_snap.deinit(alloc);
        let sess_snap = store1.hibernateSession(alloc, "tenant-alice", "sess-fullstack")?;
        defer sess_snap.deinit(alloc);

        expect(std.mem.eql(u8, SNAPSHOT_MAGIC, "CWK1")).toBe(true);
        expect(std.mem.eql(u8, HIBERNATE_MAGIC, "CSN1")).toBe(true);
        expect(ws_snap.compressed_bytes > 0 && ws_snap.compressed_bytes < ws_snap.raw_bytes).toBe(true);
        expect(sess_snap.compressed_bytes > 0 && sess_snap.compressed_bytes < sess_snap.raw_bytes).toBe(true);

        const ws_ratio = ws_snap.compressionRatio();
        const sess_ratio = sess_snap.compressionRatio();
        expect(ws_ratio >= 3.0).toBe(true);
        expect(sess_ratio >= 2.5).toBe(true);

        std.debug.print(
            "[CapCode E2E Zstd] CWK1 Workspace: raw={d}B -> compressed={d}B ({d:.2}x) | CSN1 Session: raw={d}B -> compressed={d}B ({d:.2}x)\n",
            .{ ws_snap.raw_bytes, ws_snap.compressed_bytes, ws_ratio, sess_snap.raw_bytes, sess_snap.compressed_bytes, sess_ratio },
        );

        // 3) Losslessly thaw both Workspace & SessionTree into brand-new instances and continue commits
        let hub_woken = CodeWorkspaceHub.init(alloc);
        defer hub_woken.deinit();
        let store_woken = SessionStore.init(alloc);
        defer store_woken.deinit();

        const ws_woken_sum = hub_woken.restoreTenant(ws_snap.compressed)?;
        expect_eq(ws_woken_sum.file_count, 10 as usize);
        expect_eq(ws_woken_sum.revision_count, 11 as usize);
        expect(std.mem.eql(
            u8,
            hub_woken.readFile("tenant-alice", "src/service_0.cp")?,
            hub1.readFile("tenant-alice", "src/service_0.cp")?,
        )).toBe(true);

        let sess_woken_sum = store_woken.thawSession(alloc, sess_snap.compressed)?;
        defer sess_woken_sum.deinit(alloc);
        expect(std.mem.eql(u8, sess_woken_sum.tenant_id, "tenant-alice")).toBe(true);
        expect(std.mem.eql(u8, sess_woken_sum.session_id, "sess-fullstack")).toBe(true);
        expect_eq(sess_woken_sum.node_count, pre_sess_stats.node_count);
        expect_eq(sess_woken_sum.head_node_id, pre_sess_stats.head_node_id);
        expect_eq(sess_woken_sum.total_cost_micros, pre_sess_stats.total_cost_micros);

        // Continue committing edits & conversation turns on woken instances
        const post_rev = hub_woken.applySearchReplace(
            "tenant-alice",
            "src/service_9.cp",
            "max_concurrency: u32,",
            "max_concurrency: u64,",
            true,
            base_ms + 5_000,
        )?;
        expect_eq(post_rev, 12 as u64);
        expect(std.mem.indexOf(u8, hub_woken.readFile("tenant-alice", "src/service_9.cp")?, "max_concurrency: u64,") != null).toBe(true);

        const post_node = store_woken.appendMessage("tenant-alice", "sess-fullstack", MessageInput {
            role: .User,
            content: "Woken from Zstd hibernation; upgraded service_9 concurrency field.",
            input_tokens: 22,
            timestamp_ms: base_ms + 5_100,
        })?;
        expect_eq(post_node, pre_sess_stats.node_count + 1);

        // 4) Model routing + Vault + BYO-Edge + UsageLedger per-tenant budget gate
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
        })?;

        let tok_alice = OAuthTokenSet.initOwned(alloc, "sk-alice-live", "rt-a", "Bearer", "all", base_sec + 3600)?;
        defer tok_alice.deinit();
        let tok_bob = OAuthTokenSet.initOwned(alloc, "sk-bob-live", "rt-b", "Bearer", "all", base_sec + 3600)?;
        defer tok_bob.deinit();
        const blob_alice = vault.sealToken(alloc, "tenant-alice", "anthropic", &tok_alice)?;
        defer alloc.free(blob_alice);
        const blob_bob = vault.sealToken(alloc, "tenant-bob", "openai", &tok_bob)?;
        defer alloc.free(blob_bob);

        const key_alice = makeSecret32(0xAA);
        const key_bob = makeSecret32(0xBB);
        relay.registerNode("tenant-alice", "alice-edge", .HomeRouter, "us-west", key_alice, 4, base_ms)?;
        relay.registerNode("tenant-bob", "bob-edge", .HomeRouter, "eu-central", key_bob, 4, base_ms)?;
        relay.heartbeat("tenant-alice", "alice-edge", 18.0, base_ms + 5_000)?;
        relay.heartbeat("tenant-bob", "bob-edge", 15.0, base_ms + 5_000)?;

        ledger.setModelPrice(ModelPrice {
            model: "claude-sonnet-4",
            input_micro_usd_per_1k: 3_000,
            cached_input_micro_usd_per_1k: 300,
            output_micro_usd_per_1k: 15_000,
        })?;
        ledger.setModelPrice(ModelPrice {
            model: "gpt-4.1",
            input_micro_usd_per_1k: 2_000,
            cached_input_micro_usd_per_1k: 500,
            output_micro_usd_per_1k: 8_000,
        })?;

        // Budgets: tenant-alice = $1.00, tenant-bob = $5.00
        const alice_budget: u64 = 1 * MICRO_USD_PER_USD;
        const bob_budget: u64 = 5 * MICRO_USD_PER_USD;

        // tenant-alice runs 2 heavy coding turns: 2 * (100k in $0.30 + 50k cached $0.015 + 20k out $0.30) = $1.23 > $1.00
        let k: usize = 0;
        while (k < 2) {
            let route_dec = router.selectModel(alloc, RouteRequest {
                min_context_window: 100_000,
                require_tools: true,
                min_tier: .Coding,
                preferred_model_id: "claude-sonnet-4",
                now_ms: base_ms + 5_200 + (k as i64) * 100,
            })?;
            defer route_dec.deinit(alloc);
            expect(std.mem.eql(u8, route_dec.model_id, "claude-sonnet-4")).toBe(true);

            let cred = vault.unsealToken(alloc, "tenant-alice", "anthropic", blob_alice)?;
            defer cred.deinit();
            const r = relay.selectRoute("tenant-alice", "us-west", base_ms + 5_200 + (k as i64) * 100, false)?;
            expect(std.mem.eql(u8, r.node_id, "alice-edge")).toBe(true);

            const frame = encodeEncryptedFrame(
                alloc,
                key_alice,
                .HttpRequest,
                4000 + (k as u64),
                1,
                makeNonce12((0x60 + k) as u8),
                cred.access_token,
            )?;
            defer alloc.free(frame);
            let dec_frame = decodeEncryptedFrame(alloc, key_alice, frame)?;
            defer dec_frame.deinit(alloc);
            expect(std.mem.eql(u8, dec_frame.payload, "sk-alice-live")).toBe(true);
            relay.recordSuccess("tenant-alice", "alice-edge", 19.0, base_ms + 5_220 + (k as i64) * 100)?;

            * = ledger.recordUsage(
                "tenant-alice",
                "capcode-alice",
                "claude-sonnet-4",
                100_000,
                50_000,
                20_000,
                base_sec + 10 + (k as i64) * 10,
            )?;
            k += 1;
        }

        // tenant-alice MUST be intercepted by UsageLedger budget circuit breaker
        let alice_blocked = false;
        * = ledger.checkMonthlyLimit("tenant-alice", base_sec, alice_budget) catch |e| {
            if (e == UsageLedgerError.Exceeded) alice_blocked = true;
        };
        expect(alice_blocked).toBe(true);

        // tenant-bob executes cleanly, completely unaffected by tenant-alice's budget exhaustion
        let cred_b = vault.unsealToken(alloc, "tenant-bob", "openai", blob_bob)?;
        defer cred_b.deinit();
        expect(std.mem.eql(u8, cred_b.access_token, "sk-bob-live")).toBe(true);

        const rb = relay.selectRoute("tenant-bob", "eu-central", base_ms + 5_500, false)?;
        expect(std.mem.eql(u8, rb.node_id, "bob-edge")).toBe(true);
        relay.recordSuccess("tenant-bob", "bob-edge", 14.0, base_ms + 5_520)?;

        // Bob usage: 50k in ($0.10) + 10k cached ($0.005) + 10k out ($0.08) = 185_000 uUSD
        * = ledger.recordUsage("tenant-bob", "capcode-bob", "gpt-4.1", 50_000, 10_000, 10_000, base_sec + 30)?;
        const bob_remaining = ledger.checkMonthlyLimit("tenant-bob", base_sec, bob_budget)?;
        expect_eq(bob_remaining, (5_000_000 - 185_000) as u64);

        const alice_rollup = ledger.rollupTenant("tenant-alice", base_sec, base_sec + 3600);
        expect_eq(alice_rollup.total_requests, 2 as u64);
        expect_eq(alice_rollup.total_cost_micro_usd, 1_230_000 as u64);

        const bob_rollup = ledger.rollupTenant("tenant-bob", base_sec, base_sec + 3600);
        expect_eq(bob_rollup.total_requests, 1 as u64);
        expect_eq(bob_rollup.total_cost_micro_usd, 185_000 as u64);

        const ledger_snap = ledger.exportZstdSnapshot(alloc, 3)?;
        defer alloc.free(ledger_snap);
        expect(ledger_snap.len > 0).toBe(true);
    }

    // Single DebugAllocator across all 5 packages must report 0 bytes leaked
    expect(gpa.deinit() == .ok).toBe(true);
});
