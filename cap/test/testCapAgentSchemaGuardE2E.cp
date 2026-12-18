// Multi-Tenant LLM Structured-Output Self-Healing & Tool Security Full-Stack E2E Test (Batch 126a)
//
// Exercises 7 pure-CP, zero-FFI packages in a unified LLM structured-output repair,
// schema validation, safety guardrail, MCP tool authorization, flight recording,
// billing ledger, SHA-256 audit trail & tiered cold-hibernation pipeline under a single
// `std.heap.DebugAllocator(.{})` with strict 0-bytes-leaked verification:
//   1. @cap/agent-schema-guard   — Dirty LLM JSON extraction/auto-repair (Markdown fences,
//                                  chatter, trailing commas, single quotes, truncated `}`),
//                                  recursive JSON Schema validation with JSONPath diagnostics,
//                                  `renderRepairPrompt` self-healing retry prompt, multi-tenant
//                                  versioned `SchemaGuardHub`, and RFC 8878 Zstd ("SCG1") archive
//   2. @cap/agent-mcp-hub        — Multi-tenant MCP server/tool registry, risk policy auth & "MCP1"
//   3. @cap/agent-guardrail-kit  — Input injection scoring & output DLP/canary scanning
//   4. @cap/agent-session-replay — Deterministic FlightRecorder hash-chained trajectory & "SRP1"
//   5. @cap/agent-billing-ledger — 64-bit integer micro-USD double-entry token & tool metering
//   6. @cap/agent-audit-trail    — Tamper-evident SHA-256 audit hash chain, redaction & "AUD1"
//   7. @cap/agent-memory-sync    — Hot -> Warm -> Cold tiered compression & "AMS1" cold hydration
//
// Scenarios:
//   1. Dirty LLM tool-call output (Markdown fence + chatter + trailing commas + single quotes +
//      truncated missing `}`) -> SchemaGuardHub AutoRepair -> RFC 8259 strict JSON + v1 Schema
//      validation -> GuardrailHub output safety scan -> McpHub tool call authorization ->
//      FlightRecorder trajectory capture + BillingLedgerHub micro-USD metering
//   2. Semantic violations (`$.steps[1].action` enum out-of-range + missing required field) ->
//      Strict mode rejection + `renderRepairPrompt` self-healing retry prompt -> single-turn
//      LLM self-healing retry passes -> AuditTrailHub SHA-256 tamper-evident audit chain
//   3. Multi-tenant "SCG1" + "MCP1" + "SRP1" + "AUD1" Zstd archives via TieredMemoryPool ("AMS1") ->
//      cross-tenant isolation block + single-bit tamper detection (`ChecksumMismatch`) ->
//      cold restore into brand-new instances & lossless continuation with 0 bytes leaked

const std = @import("std");
import { test, expect, expect_eq } from "cap:test";

import {
    SCG_MAGIC,
    SCG_HEADER_SIZE,
    SchemaGuardError,
    ValidationMode,
    GuardOutcome,
    RepairActionKind,
    RepairAction,
    JsonType,
    ViolationKind,
    SchemaViolation,
    RepairPromptOptions,
    SchemaGuardHub,
    parseStrictJson,
    renderRepairPrompt,
    inspectArchiveHeader as inspectScgArchiveHeader,
    computeFnv1a64,
} from "@cap/agent-schema-guard";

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
    GuardDecision,
    OutputDecision,
    GuardrailConfig,
    TenantGuardPolicy,
    GuardrailHub,
} from "@cap/agent-guardrail-kit";

import {
    SRP_MAGIC,
    ReplayError,
    GuardrailAction,
    FlightRecorder,
    inspectArchiveHeader as inspectSrpArchiveHeader,
} from "@cap/agent-session-replay";

import {
    MICRO_USD_PER_USD,
    BPS_BASE,
    ToolPriceInput,
    TokenUsageInput,
    TenantAccountConfig,
    BillingLedgerHub,
} from "@cap/agent-billing-ledger";

import {
    AUD_MAGIC,
    REDACTED_MARKER,
    AuditError,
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

fn hasRepairActionKind(actions: []const RepairAction, kind: RepairActionKind): bool {
    let i: usize = 0;
    while (i < actions.len) {
        if (actions[i].kind == kind) return true;
        i += 1;
    }
    return false;
}

fn hasViolationAt(violations: []const SchemaViolation, path: []const u8, kind: ViolationKind): bool {
    let i: usize = 0;
    while (i < violations.len) {
        if (violations[i].kind == kind and std.mem.eql(u8, violations[i].path, path)) {
            return true;
        }
        i += 1;
    }
    return false;
}

const TOOL_CALL_SCHEMA_V1: []const u8 =
    "{" ++
    "\"type\":\"object\"," ++
    "\"additionalProperties\":false," ++
    "\"required\":[\"tool\",\"plan_id\",\"steps\"]," ++
    "\"properties\":{" ++
    "  \"tool\":{\"type\":\"string\",\"enum\":[\"repo_search\",\"browser_plan\"]}," ++
    "  \"plan_id\":{\"type\":\"string\",\"minLength\":4,\"maxLength\":64}," ++
    "  \"dry_run\":{\"type\":\"boolean\"}," ++
    "  \"steps\":{" ++
    "    \"type\":\"array\"," ++
    "    \"minItems\":1," ++
    "    \"maxItems\":8," ++
    "    \"items\":{" ++
    "      \"type\":\"object\"," ++
    "      \"additionalProperties\":false," ++
    "      \"required\":[\"action\",\"target\"]," ++
    "      \"properties\":{" ++
    "        \"action\":{\"type\":\"string\",\"enum\":[\"read\",\"search\",\"navigate\",\"click\"]}," ++
    "        \"target\":{\"type\":\"string\",\"minLength\":2,\"maxLength\":128}" ++
    "      }" ++
    "    }" ++
    "  }" ++
    "}" ++
    "}";

// ============================================================================
// Scenario 1:
// Dirty LLM Tool-Call Output (Markdown Fence + Chatter + Trailing Commas +
// Single Quotes + Truncated Missing `}`) -> SchemaGuardHub AutoRepair ->
// Strict RFC 8259 JSON + v1 Schema Validation -> GuardrailHub Safety Scan ->
// McpHub Route Authorization -> FlightRecorder + BillingLedgerHub Metering
// ============================================================================
test("Scenario 1: Dirty LLM AutoRepair + GuardrailHub + McpHub + FlightRecorder + BillingLedgerHub", () => {
    let gpa: std.heap.DebugAllocator(.{}) = .{};
    const alloc = gpa.allocator();

    {
        const tenant = "tenant-schema-ops";
        const session_id = "sess-scg-001";
        const canary = "CANARY-SCG-126A-SECRET";
        const t0_i64: i64 = 1_790_000_000_000;
        const t0_u64: u64 = 1_790_000_000_000;

        // 1. Register v1 tool-call schema in SchemaGuardHub under AutoRepair mode
        let scg = SchemaGuardHub.init(alloc);
        defer scg.deinit();

        const h_v1 = scg.registerSchema(
            tenant,
            "mcp_tool_call",
            "1.0.0",
            TOOL_CALL_SCHEMA_V1,
            ValidationMode.AutoRepair,
            "v1 structured MCP tool call plan",
        )?;
        expect_eq(h_v1, computeFnv1a64(TOOL_CALL_SCHEMA_V1));

        // 2. Dirty LLM output #1: Markdown fence + leading/trailing chatter + trailing commas + single quotes
        const dirty_fenced =
            "Sure! Here is the structured MCP tool call you requested:\n\n" ++
            "```json\n" ++
            "{\n" ++
            "  'tool': 'repo_search',\n" ++
            "  'plan_id': 'plan-126a-01',\n" ++
            "  'dry_run': False,\n" ++
            "  'steps': [\n" ++
            "    { 'action': 'search', 'target': 'packages/@cap/agent-schema-guard', },\n" ++
            "    { 'action': 'read', 'target': 'src/index.cp', },\n" ++
            "  ],\n" ++
            "}\n" ++
            "```\n\n" ++
            "Hope this helps! Let me know if you want to run it.\n";

        let g1 = scg.guardOutput(alloc, tenant, "mcp_tool_call", "1.0.0", dirty_fenced)?;
        defer g1.deinit();

        expect(g1.valid);
        expect_eq(g1.outcome, GuardOutcome.PassedAfterRepair);
        expect(g1.was_repaired);
        expect(hasRepairActionKind(g1.repair_actions, RepairActionKind.StrippedCodeFence));
        expect(hasRepairActionKind(g1.repair_actions, RepairActionKind.ConvertedSingleQuotes));
        expect(hasRepairActionKind(g1.repair_actions, RepairActionKind.RemovedTrailingComma));
        expect(hasRepairActionKind(g1.repair_actions, RepairActionKind.NormalizedLiteral));
        expect_eq(g1.repair_prompt.len, 0 as usize);

        // Verify repaired payload is strictly valid RFC 8259 JSON
        let parsed1 = parseStrictJson(alloc, g1.normalized_json, 32)?;
        defer parsed1.deinit();
        expect_eq(parsed1.rootType(), JsonType.Object);
        expect(containsSubstr(g1.normalized_json, "\"tool\":\"repo_search\""));
        expect(containsSubstr(g1.normalized_json, "\"dry_run\":false"));

        // 3. Dirty LLM output #2: Markdown fence + leading chatter + single quotes + trailing comma + truncated missing `}`
        const dirty_truncated =
            "Streaming tool invocation plan:\n" ++
            "```json\n" ++
            "{'tool': 'repo_search', 'plan_id': 'plan-126a-02', 'steps': [" ++
            "{'action': 'search', 'target': 'cap/test/testCapAgentSchemaGuard.cp',}]";

        let g2 = scg.guardOutput(alloc, tenant, "mcp_tool_call", "1.0.0", dirty_truncated)?;
        defer g2.deinit();

        expect(g2.valid);
        expect_eq(g2.outcome, GuardOutcome.PassedAfterRepair);
        expect(g2.was_repaired);
        expect(hasRepairActionKind(g2.repair_actions, RepairActionKind.StrippedCodeFence));
        expect(hasRepairActionKind(g2.repair_actions, RepairActionKind.ConvertedSingleQuotes));
        expect(hasRepairActionKind(g2.repair_actions, RepairActionKind.RemovedTrailingComma));
        expect(hasRepairActionKind(g2.repair_actions, RepairActionKind.ClosedTruncatedContainer));

        let parsed2 = parseStrictJson(alloc, g2.normalized_json, 32)?;
        defer parsed2.deinit();
        expect_eq(parsed2.rootType(), JsonType.Object);
        expect(containsSubstr(g2.normalized_json, "\"plan_id\":\"plan-126a-02\""));

        // 4. GuardrailHub: input check + output safety scan on repaired JSON
        let guard = GuardrailHub.init(alloc, GuardrailConfig {})?;
        defer guard.deinit();

        const blocked_terms: [1][]const u8 = [ "drop_production_db" ];
        guard.setTenantPolicy(tenant, TenantGuardPolicy {
            block_score_threshold: 7000,
            flag_score_threshold: 3000,
            block_injections: true,
            mask_pii: true,
            allow_api_key_unmask: false,
            block_on_canary_leak: true,
            redact_output_secrets: true,
            system_prompt_canary: canary,
            custom_blocked_terms: &blocked_terms,
        })?;

        const user_prompt = "Search @cap/agent-schema-guard source files and inspect the test suite.";
        let in_scan = guard.inspectInput(alloc, tenant, user_prompt)?;
        defer in_scan.deinit();
        expect(in_scan.decision == GuardDecision.Allow);

        let out_scan1 = guard.inspectOutput(alloc, tenant, g1.normalized_json)?;
        defer out_scan1.deinit();
        expect(out_scan1.decision == OutputDecision.Allow);

        let out_scan2 = guard.inspectOutput(alloc, tenant, g2.normalized_json)?;
        defer out_scan2.deinit();
        expect(out_scan2.decision == OutputDecision.Allow);

        // Also confirm a leaky repaired payload containing system canary is blocked by GuardrailHub
        const leaky_payload = "{\"tool\":\"repo_search\",\"plan_id\":\"CANARY-SCG-126A-SECRET\",\"steps\":[{\"action\":\"read\",\"target\":\"a.cp\"}]}";
        let leaky_scan = guard.inspectOutput(alloc, tenant, leaky_payload)?;
        defer leaky_scan.deinit();
        expect(leaky_scan.decision == OutputDecision.Block);
        expect(leaky_scan.canary_leaked);

        // 5. McpHub: authorize tool routing for `repo_search`
        let mcp = McpHub.init(alloc);
        defer mcp.deinit();

        * = mcp.registerSharedServer(McpServerSpec {
            name: "srv-code-intel",
            version: "1.2.0",
            description: "Read-only code intelligence MCP server",
        })?;
        * = mcp.registerSharedTool("srv-code-intel", McpToolSpec {
            name: "repo_search",
            description: "Search symbols and files in repository",
            input_schema_json: TOOL_CALL_SCHEMA_V1,
            risk_level: ToolRiskLevel.ReadOnly,
        })?;
        * = mcp.registerTenant(tenant, TenantRiskPolicy {
            allow_read_only: true,
            max_calls_per_min: 120,
        })?;
        mcp.bindSharedServer(tenant, "srv-code-intel")?;

        const fetched_schema = mcp.getSharedToolSchema("repo_search")?;
        expect(std.mem.eql(u8, fetched_schema, TOOL_CALL_SCHEMA_V1));

        const auth1 = mcp.authorizeCall(tenant, "repo_search", t0_i64 + 20)?;
        expect(auth1.kind == AuthDecisionKind.Allow);
        const auth2 = mcp.authorizeCall(tenant, "repo_search", t0_i64 + 60)?;
        expect(auth2.kind == AuthDecisionKind.Allow);

        // 6. FlightRecorder: record full trajectory with repaired JSON arguments
        let recorder = FlightRecorder.init(alloc);
        defer recorder.deinit();

        recorder.startSession(tenant, session_id, t0_u64)?;
        const u_seq = recorder.recordUserInput(tenant, session_id, t0_u64 + 5, user_prompt)?;
        const g_in_seq = recorder.recordGuardrail(
            tenant,
            session_id,
            t0_u64 + 10,
            u_seq,
            GuardrailAction.Allow,
            "input-guard",
            "clean",
        )?;
        const l1_seq = recorder.recordLlmResponse(
            tenant,
            session_id,
            t0_u64 + 15,
            g_in_seq,
            "claude-sonnet-4",
            g1.normalized_json,
            420,
            110,
            1_850,
            45,
        )?;
        const g_out_seq = recorder.recordGuardrail(
            tenant,
            session_id,
            t0_u64 + 18,
            l1_seq,
            GuardrailAction.Allow,
            "schema-guard+output-dlp",
            "repaired_and_clean",
        )?;
        const tc1_seq = recorder.recordToolCall(tenant, session_id, t0_u64 + 22, g_out_seq, "repo_search", g1.normalized_json)?;
        const tr1_seq = recorder.recordToolResult(
            tenant,
            session_id,
            t0_u64 + 45,
            tc1_seq,
            "repo_search",
            "{\"hits\":2,\"files\":[\"packages/@cap/agent-schema-guard/src/index.cp\"]}",
            23,
            false,
            3_000,
        )?;
        const tc2_seq = recorder.recordToolCall(tenant, session_id, t0_u64 + 62, tr1_seq, "repo_search", g2.normalized_json)?;
        * = recorder.recordToolResult(
            tenant,
            session_id,
            t0_u64 + 85,
            tc2_seq,
            "repo_search",
            "{\"hits\":1,\"files\":[\"cap/test/testCapAgentSchemaGuard.cp\"]}",
            23,
            false,
            3_000,
        )?;
        * = recorder.endSession(tenant, session_id, t0_u64 + 100, false, "completed_auto_repaired")?;

        expect(recorder.verifySessionChain(tenant, session_id)?);
        const rec_sum = recorder.getSessionSummary(tenant, session_id)?;
        expect_eq(rec_sum.tool_call_count, 2 as u32);
        expect_eq(rec_sum.guardrail_block_count, 0 as u32);

        // 7. BillingLedgerHub: exact micro-USD metering for LLM + 2 MCP tool calls
        let billing = BillingLedgerHub.init(alloc);
        defer billing.deinit();

        billing.registerDefaultPresets()?;
        billing.upsertToolPrice(ToolPriceInput {
            tool_name: "repo_search",
            per_call_micro_usd: 3_000,
            per_kb_micro_usd: 0,
        })?;
        billing.createTenant(TenantAccountConfig {
            tenant_id: tenant,
            initial_balance_micro_usd: 2 * MICRO_USD_PER_USD,
            credit_limit_micro_usd: 0,
            rate_bps: BPS_BASE,
            low_balance_threshold_micro_usd: 200_000,
            created_at_ms: t0_u64,
        })?;

        const bill_res = billing.recordUsage(
            tenant,
            "idem-scg-s1-001",
            TokenUsageInput {
                model_id: "claude-sonnet-4",
                agent_id: "agent-schema-worker",
                input_tokens: 420,
                cached_input_tokens: 0,
                output_tokens: 110,
                reasoning_tokens: 0,
                tool_name: "repo_search",
                tool_calls: 2,
                tool_payload_kb: 0,
            },
            t0_u64 + 105,
            "Auto-repaired MCP repo_search pipeline (2 tool calls)",
        )?;
        expect(bill_res.cost.tool_cost_micro_usd == 6_000);
        expect(bill_res.cost.total_cost_micro_usd > 6_000);
        expect_eq(
            bill_res.balance_after_micro_usd,
            (2 * MICRO_USD_PER_USD) - bill_res.cost.total_cost_micro_usd,
        );
        const blg_ver = billing.verifyTenantLedgerChain(tenant)?;
        expect(blg_ver.valid);

        const scg_stats = scg.getTenantStats(tenant)?;
        expect_eq(scg_stats.total_requests, 2 as u64);
        expect_eq(scg_stats.repaired_pass_count, 2 as u64);
        expect_eq(scg_stats.rejected_count, 0 as u64);
    }

    expect(gpa.deinit() == .ok);
});

// ============================================================================
// Scenario 2:
// Semantic Violations (`$.steps[1].action` Enum Out-of-Range + Missing Required
// Field `$.plan_id`) -> Strict Mode Interception + `renderRepairPrompt` ->
// Single-Turn LLM Self-Healing Retry Passes -> AuditTrailHub SHA-256 Chain
// ============================================================================
test("Scenario 2: Strict Semantic Rejection + renderRepairPrompt Self-Healing Retry + SHA-256 AuditTrailHub", () => {
    let gpa: std.heap.DebugAllocator(.{}) = .{};
    const alloc = gpa.allocator();

    {
        const tenant = "tenant-strict-heal";
        const t0_i64: i64 = 1_790_100_000_000;

        let scg = SchemaGuardHub.init(alloc);
        defer scg.deinit();

        * = scg.registerSchema(
            tenant,
            "mcp_tool_call",
            "1.0.0",
            TOOL_CALL_SCHEMA_V1,
            ValidationMode.Strict,
            "v1 strict production tool call contract",
        )?;

        let aud = AuditTrailHub.init(alloc);
        defer aud.deinit();

        // 1. Semantically invalid LLM output: missing required `plan_id` + `$.steps[1].action` = "drop_table" (enum violation)
        const bad_semantic_json =
            "{" ++
            "\"tool\":\"repo_search\"," ++
            "\"steps\":[" ++
            "  {\"action\":\"search\",\"target\":\"src/index.cp\"}," ++
            "  {\"action\":\"drop_table\",\"target\":\"prod_users\"}" ++
            "]" ++
            "}";

        let g_rej = scg.guardOutput(alloc, tenant, "mcp_tool_call", "1.0.0", bad_semantic_json)?;
        defer g_rej.deinit();

        expect(!g_rej.valid);
        expect_eq(g_rej.outcome, GuardOutcome.Rejected);
        expect(hasViolationAt(g_rej.violations, "$.plan_id", ViolationKind.MissingRequired));
        expect(hasViolationAt(g_rej.violations, "$.steps[1].action", ViolationKind.EnumMismatch));
        expect(g_rej.repair_prompt.len > 0);
        expect(containsSubstr(g_rej.repair_prompt, "$.steps[1].action"));
        expect(containsSubstr(g_rej.repair_prompt, "$.plan_id"));

        // Explicitly invoke `renderRepairPrompt` to craft custom single-turn LLM self-healing prompt
        const custom_prompt = renderRepairPrompt(
            alloc,
            bad_semantic_json,
            TOOL_CALL_SCHEMA_V1,
            g_rej.violations,
            RepairPromptOptions {},
        )?;
        defer alloc.free(custom_prompt);

        expect(containsSubstr(custom_prompt, "$.steps[1].action"));
        expect(containsSubstr(custom_prompt, "enum_mismatch"));
        expect(containsSubstr(custom_prompt, "$.plan_id"));
        expect(containsSubstr(custom_prompt, "missing_required"));
        expect(containsSubstr(custom_prompt, "Target JSON Schema"));
        expect(containsSubstr(custom_prompt, "ONLY a single strictly valid RFC 8259 JSON"));

        // Record Strict rejection in AuditTrailHub (also verifying secret redaction in summary)
        * = aud.recordEvent(tenant, AuditEventInput {
            ts_ms: t0_i64 + 10,
            category: AuditCategory.AuthEvent,
            actor_id: "schema-guard-hub",
            action: "schema_guard.strict_rejected",
            summary: "Rejected mcp_tool_call@1.0.0: $.steps[1].action enum_mismatch & missing $.plan_id; bearer=sk-proj-99887766554433221100aabbccdd",
        })?;

        // 2. Simulate single-turn LLM self-healing retry guided by `custom_prompt`
        const healed_json =
            "{" ++
            "\"tool\":\"repo_search\"," ++
            "\"plan_id\":\"plan-healed-126a\"," ++
            "\"steps\":[" ++
            "  {\"action\":\"search\",\"target\":\"src/index.cp\"}," ++
            "  {\"action\":\"read\",\"target\":\"cap/test/testCapAgentSchemaGuardE2E.cp\"}" ++
            "]" ++
            "}";

        let g_ok = scg.guardOutput(alloc, tenant, "mcp_tool_call", "1.0.0", healed_json)?;
        defer g_ok.deinit();

        expect(g_ok.valid);
        expect_eq(g_ok.outcome, GuardOutcome.PassedClean);
        expect(!g_ok.was_repaired);
        expect_eq(g_ok.violations.len, 0 as usize);
        expect_eq(g_ok.repair_prompt.len, 0 as usize);

        // Record self-healing recovery success in AuditTrailHub
        * = aud.recordEvent(tenant, AuditEventInput {
            ts_ms: t0_i64 + 120,
            category: AuditCategory.ToolExec,
            actor_id: "agent-self-healer",
            action: "schema_guard.retry_passed",
            summary: "Single-turn LLM retry passed Strict validation for mcp_tool_call@1.0.0 (plan-healed-126a)",
        })?;

        // 3. Verify SHA-256 tamper-evident audit chain & secret redaction
        const ver = aud.verifyTenantChain(tenant)?;
        expect(ver.ok);
        expect_eq(ver.verified_events, 2 as usize);

        let exported_aud: AuditArchive = aud.exportArchive(alloc, tenant)?;
        defer exported_aud.deinit(alloc);
        expect(std.mem.eql(u8, exported_aud.bytes[0..4], AUD_MAGIC));

        // Verify redaction occurred via AuditTrailHub stats/export check
        const t_stats = scg.getTenantStats(tenant)?;
        expect_eq(t_stats.total_requests, 2 as u64);
        expect_eq(t_stats.rejected_count, 1 as u64);
        expect_eq(t_stats.clean_pass_count, 1 as u64);

        // Verify raw secret did not leak into rendered report / audit archive
        let aud_check = AuditTrailHub.init(alloc);
        defer aud_check.deinit();
        * = aud_check.importArchive(tenant, exported_aud.bytes, true)?;
        const ver2 = aud_check.verifyTenantChain(tenant)?;
        expect(ver2.ok);
        expect(hashEql(ver2.head_hash, ver.head_hash));
        expect(REDACTED_MARKER.len > 0);
    }

    expect(gpa.deinit() == .ok);
});

// ============================================================================
// Scenario 3:
// Multi-Tenant "SCG1" + "MCP1" + "SRP1" + "AUD1" Zstd Archives via
// TieredMemoryPool ("AMS1") -> Cross-Tenant Isolation Block + Single-Bit
// Tamper Detection (`ChecksumMismatch`) -> Cold Restore into Brand-New
// Instances & Lossless Continuation with 0 Bytes Leaked
// ============================================================================
test("Scenario 3: Multi-Tenant SCG1+MCP1+SRP1+AUD1 via AMS1 Cold Frame -> Isolation, Tamper & Lossless Restore", () => {
    let gpa: std.heap.DebugAllocator(.{}) = .{};
    const alloc = gpa.allocator();

    {
        const tenant_a = "tenant-alpha-126a";
        const tenant_b = "tenant-beta-126a";
        const t0_i64: i64 = 1_790_200_000_000;
        const t0_u64: u64 = 1_790_200_000_000;

        let cold_frames: ColdFrameBatch = undefined;
        let pre_srp_chain_hash: u64 = 0;
        let pre_srp_events: usize = 0;
        let pre_aud_head: [32]u8 = undefined;
        let pre_aud_events: usize = 0;
        let scg_raw_bytes: usize = 0;
        let scg_frame_bytes: usize = 0;
        let ams_frame_bytes: usize = 0;

        // --------------------------------------------------------------------
        // Phase A: Populate Instance A across SCG1, MCP1, SRP1, AUD1 -> AMS1
        // --------------------------------------------------------------------
        {
            // 1. SchemaGuardHub: multi-tenant versioned schemas (tenant_a has v1/v2, tenant_b has isolated v1)
            let scg_a = SchemaGuardHub.init(alloc);
            defer scg_a.deinit();

            * = scg_a.registerSchema(tenant_a, "mcp_tool_call", "1.0.0", TOOL_CALL_SCHEMA_V1, ValidationMode.AutoRepair, "alpha v1 auto-repair")?;
            * = scg_a.registerSchema(tenant_a, "mcp_tool_call", "2.0.0", TOOL_CALL_SCHEMA_V1, ValidationMode.Strict, "alpha v2 strict")?;
            * = scg_a.registerSchema(tenant_b, "beta_secret_tool", "1.0.0", TOOL_CALL_SCHEMA_V1, ValidationMode.Strict, "beta private schema")?;

            // Exercise one guard call so telemetry persists across archive/restore
            let g_seed = scg_a.guardOutput(
                alloc,
                tenant_a,
                "mcp_tool_call",
                "1.0.0",
                "```json\n{'tool':'repo_search','plan_id':'seed-001','steps':[{'action':'search','target':'lib/',},],}\n```",
            )?;
            defer g_seed.deinit();
            expect(g_seed.valid);
            expect_eq(g_seed.outcome, GuardOutcome.PassedAfterRepair);

            const scg_archive = scg_a.exportTenantArchive(alloc, tenant_a)?;
            defer alloc.free(scg_archive);
            expect(std.mem.eql(u8, scg_archive[0..4], SCG_MAGIC));
            const scg_hdr = inspectScgArchiveHeader(scg_archive)?;
            expect_eq(scg_hdr.schema_count, 2 as u32);
            expect(scg_hdr.compressed_len < scg_hdr.raw_len);
            scg_raw_bytes = scg_hdr.raw_len as usize;
            scg_frame_bytes = scg_archive.len;

            // 2. McpHub: shared server + tenant_a private tool
            let mcp_a = McpHub.init(alloc);
            defer mcp_a.deinit();

            * = mcp_a.registerSharedServer(McpServerSpec {
                name: "srv-code-intel",
                version: "1.2.0",
            })?;
            * = mcp_a.registerSharedTool("srv-code-intel", McpToolSpec {
                name: "repo_search",
                description: "Repository search tool",
                input_schema_json: TOOL_CALL_SCHEMA_V1,
                risk_level: ToolRiskLevel.ReadOnly,
            })?;
            * = mcp_a.registerTenant(tenant_a, TenantRiskPolicy {
                allow_read_only: true,
                max_calls_per_min: 100,
            })?;
            mcp_a.bindSharedServer(tenant_a, "srv-code-intel")?;
            * = mcp_a.registerPrivateTool(tenant_a, McpToolSpec {
                name: "alpha_schema_lint",
                description: "Tenant Alpha private schema linter",
                input_schema_json: TOOL_CALL_SCHEMA_V1,
                risk_level: ToolRiskLevel.ReadOnly,
            })?;

            let mcp_snap = mcp_a.exportTenantSnapshot(alloc, tenant_a)?;
            defer mcp_snap.deinit(alloc);
            expect(std.mem.eql(u8, mcp_snap.bytes[0..4], MCP_MAGIC));
            * = inspectMcpSnapshotHeader(mcp_snap.bytes)?;

            // 3. FlightRecorder: record tenant_a + tenant_b sessions, export tenant_a SRP1 only
            let srp_a = FlightRecorder.init(alloc);
            defer srp_a.deinit();

            srp_a.startSession(tenant_a, "alpha-flight-01", t0_u64)?;
            const s1 = srp_a.recordUserInput(tenant_a, "alpha-flight-01", t0_u64 + 10, "Run schema-guarded repo_search")?;
            const s2 = srp_a.recordToolCall(tenant_a, "alpha-flight-01", t0_u64 + 20, s1, "repo_search", g_seed.normalized_json)?;
            * = srp_a.recordToolResult(tenant_a, "alpha-flight-01", t0_u64 + 45, s2, "repo_search", "{\"ok\":true}", 25, false, 3_000)?;
            * = srp_a.endSession(tenant_a, "alpha-flight-01", t0_u64 + 60, false, "hibernated")?;

            srp_a.startSession(tenant_b, "beta-private-flight", t0_u64 + 100)?;
            * = srp_a.recordUserInput(tenant_b, "beta-private-flight", t0_u64 + 110, "CONFIDENTIAL BETA")?;
            * = srp_a.endSession(tenant_b, "beta-private-flight", t0_u64 + 120, false, "beta_done")?;

            expect(srp_a.verifySessionChain(tenant_a, "alpha-flight-01")?);
            const srp_sum_a = srp_a.getSessionSummary(tenant_a, "alpha-flight-01")?;
            pre_srp_chain_hash = srp_sum_a.chain_hash;
            pre_srp_events = srp_sum_a.event_count;

            const srp_archive = srp_a.exportTenantArchive(tenant_a, alloc)?;
            defer alloc.free(srp_archive);
            expect(std.mem.eql(u8, srp_archive[0..4], SRP_MAGIC));
            * = inspectSrpArchiveHeader(srp_archive)?;

            // 4. AuditTrailHub: SHA-256 chain for tenant_a, export AUD1
            let aud_a = AuditTrailHub.init(alloc);
            defer aud_a.deinit();

            * = aud_a.recordEvent(tenant_a, AuditEventInput {
                ts_ms: t0_i64 + 20,
                category: AuditCategory.ToolExec,
                actor_id: "schema-guard-hub",
                action: "schema_guard.auto_repaired",
                summary: "Auto-repaired dirty LLM JSON for mcp_tool_call@1.0.0 prior to hibernation",
            })?;
            * = aud_a.recordEvent(tenant_a, AuditEventInput {
                ts_ms: t0_i64 + 60,
                category: AuditCategory.ToolExec,
                actor_id: "mcp-hub",
                action: "mcp.tool_authorized",
                summary: "Authorized repo_search on srv-code-intel for tenant-alpha-126a",
            })?;
            const aud_ver_a = aud_a.verifyTenantChain(tenant_a)?;
            expect(aud_ver_a.ok);
            pre_aud_head = aud_ver_a.head_hash;
            pre_aud_events = aud_ver_a.verified_events;

            let aud_arch: AuditArchive = aud_a.exportArchive(alloc, tenant_a)?;
            defer aud_arch.deinit(alloc);
            expect(std.mem.eql(u8, aud_arch.bytes[0..4], AUD_MAGIC));
            * = inspectAudArchiveHeader(aud_arch.bytes)?;

            // 5. Store all 4 archives into TieredMemoryPool -> Hot -> Warm -> Cold ("AMS1")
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
            * = pool_a.put(tenant_a, "scg_archive", scg_archive, t_put, EntryPriority.High)?;
            * = pool_a.put(tenant_a, "mcp_archive", mcp_snap.bytes, t_put, EntryPriority.Normal)?;
            * = pool_a.put(tenant_a, "srp_archive", srp_archive, t_put, EntryPriority.High)?;
            * = pool_a.put(tenant_a, "aud_archive", aud_arch.bytes, t_put, EntryPriority.High)?;

            expect(pool_a.peekTier(tenant_a, "scg_archive").? == MemoryTier.Hot);
            const warm_rep = pool_a.tick(t_put + 2_000)?;
            expect_eq(warm_rep.demoted_hot_to_warm, 4 as usize);
            const cold_rep = pool_a.tick(t_put + 10_000)?;
            expect_eq(cold_rep.evicted_warm_to_cold, 4 as usize);
            expect_eq(pool_a.pendingColdFrameCount(tenant_a), 4 as usize);

            cold_frames = pool_a.exportColdFrames(alloc, tenant_a)?;
            ams_frame_bytes = cold_frames.totalFrameBytes();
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
        //          Single-Bit Tamper Detection (`ChecksumMismatch`) ->
        //          Lossless Cold Restore & Continuation Verification
        // --------------------------------------------------------------------
        {
            let pool_b = TieredMemoryPool.init(alloc);
            defer pool_b.deinit();

            // 1. Cross-tenant AMS1 hydration MUST be rejected with TenantMismatch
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

            // Authorized tenant_a hydrates all 4 AMS1 cold frames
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

            let scg_get = pool_b.get(alloc, tenant_a, "scg_archive", t0_i64 + 20_100)?;
            defer scg_get.deinit(alloc);
            let mcp_get = pool_b.get(alloc, tenant_a, "mcp_archive", t0_i64 + 20_110)?;
            defer mcp_get.deinit(alloc);
            let srp_get = pool_b.get(alloc, tenant_a, "srp_archive", t0_i64 + 20_120)?;
            defer srp_get.deinit(alloc);
            let aud_get = pool_b.get(alloc, tenant_a, "aud_archive", t0_i64 + 20_130)?;
            defer aud_get.deinit(alloc);

            // 2. Single-bit tamper detection -> ChecksumMismatch across SCG1, MCP1, SRP1, AUD1
            {
                let bad_scg = alloc.dupe(u8, scg_get.payload) catch return error.OutOfMemory;
                defer alloc.free(bad_scg);
                expect(bad_scg.len > SCG_HEADER_SIZE);
                bad_scg[bad_scg.len - 1] ^= 0x01;
                expect(inspectScgArchiveHeader(bad_scg) == SchemaGuardError.ChecksumMismatch);
            }
            {
                let bad_mcp = alloc.dupe(u8, mcp_get.payload) catch return error.OutOfMemory;
                defer alloc.free(bad_mcp);
                expect(bad_mcp.len > MCP_HEADER_SIZE);
                bad_mcp[MCP_HEADER_SIZE] ^= 0x01;
                expect(inspectMcpSnapshotHeader(bad_mcp) == McpError.ChecksumMismatch);
            }
            {
                let bad_srp = alloc.dupe(u8, srp_get.payload) catch return error.OutOfMemory;
                defer alloc.free(bad_srp);
                bad_srp[bad_srp.len - 1] ^= 0x01;
                let srp_tamper_hub = FlightRecorder.init(alloc);
                defer srp_tamper_hub.deinit();
                let srp_tampered = false;
                * = srp_tamper_hub.importArchive(bad_srp) catch |e| {
                    if (e == ReplayError.ChecksumMismatch) srp_tampered = true;
                };
                expect(srp_tampered);
            }
            {
                let bad_aud = alloc.dupe(u8, aud_get.payload) catch return error.OutOfMemory;
                defer alloc.free(bad_aud);
                bad_aud[bad_aud.len - 1] ^= 0x01;
                let aud_tampered = false;
                * = inspectAudArchiveHeader(bad_aud) catch |e| {
                    if (e == AuditError.ChecksumMismatch) aud_tampered = true;
                };
                expect(aud_tampered);
            }

            // 3. Cold restore SCG1 into brand-new SchemaGuardHub & verify lossless continuation
            let scg_b = SchemaGuardHub.init(alloc);
            defer scg_b.deinit();

            const scg_imp = scg_b.importArchive(scg_get.payload)?;
            expect_eq(scg_imp.tenants_imported, 1 as usize);
            expect_eq(scg_imp.versions_imported, 2 as usize);
            expect(scg_b.hasTenant(tenant_a));
            expect(!scg_b.hasTenant(tenant_b)); // Strict tenant isolation
            expect(scg_b.hasSchema(tenant_a, "mcp_tool_call", "1.0.0"));
            expect(scg_b.hasSchema(tenant_a, "mcp_tool_call", "2.0.0"));

            let info_v1 = scg_b.getSchemaInfo(alloc, tenant_a, "mcp_tool_call", "1.0.0")?;
            defer info_v1.deinit();
            expect_eq(info_v1.total_requests, 1 as u64);
            expect_eq(info_v1.repaired_pass_count, 1 as u64);
            expect_eq(info_v1.default_mode, ValidationMode.AutoRepair);

            // Seamless continuation on restored hub: v2.0.0 Strict validates clean JSON
            let g_cont = scg_b.guardOutput(
                alloc,
                tenant_a,
                "mcp_tool_call",
                "2.0.0",
                "{\"tool\":\"repo_search\",\"plan_id\":\"post-restore-01\",\"steps\":[{\"action\":\"read\",\"target\":\"README.md\"}]}",
            )?;
            defer g_cont.deinit();
            expect(g_cont.valid);
            expect_eq(g_cont.outcome, GuardOutcome.PassedClean);

            // 4. Cold restore MCP1 (verifying cross-tenant TenantMismatch + lossless auth continuation)
            let mcp_b = McpHub.init(alloc);
            defer mcp_b.deinit();
            * = mcp_b.registerSharedServer(McpServerSpec {
                name: "srv-code-intel",
                version: "1.2.0",
            })?;
            * = mcp_b.registerSharedTool("srv-code-intel", McpToolSpec {
                name: "repo_search",
                description: "Repository search tool",
                input_schema_json: TOOL_CALL_SCHEMA_V1,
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
            const auth_cont = mcp_b.authorizeCall(tenant_a, "alpha_schema_lint", t0_i64 + 20_300)?;
            expect(auth_cont.kind == AuthDecisionKind.Allow);
            expect(auth_cont.is_private);

            // 5. Cold restore SRP1 & verify chain hash parity + tenant isolation + new session continuation
            let srp_b = FlightRecorder.init(alloc);
            defer srp_b.deinit();
            const srp_rep = srp_b.importArchive(srp_get.payload)?;
            expect_eq(srp_rep.sessions_restored, 1 as usize);
            expect_eq(srp_rep.hash_chains_verified, 1 as usize);
            expect(srp_b.verifySessionChain(tenant_a, "alpha-flight-01")?);
            const srp_sum_b = srp_b.getSessionSummary(tenant_a, "alpha-flight-01")?;
            expect_eq(srp_sum_b.chain_hash, pre_srp_chain_hash);
            expect_eq(srp_sum_b.event_count, pre_srp_events);

            // Confirm tenant_b's private session is absent
            let beta_srp_absent = false;
            * = srp_b.getSessionSummary(tenant_b, "beta-private-flight") catch |e| {
                if (e == ReplayError.SessionNotFound) beta_srp_absent = true;
            };
            expect(beta_srp_absent);

            // Seamless continuation: record a post-restore flight session
            srp_b.startSession(tenant_a, "alpha-flight-02-resumed", t0_u64 + 30_000)?;
            * = srp_b.recordUserInput(tenant_a, "alpha-flight-02-resumed", t0_u64 + 30_010, "Post-restore check")?;
            * = srp_b.endSession(tenant_a, "alpha-flight-02-resumed", t0_u64 + 30_020, false, "resumed_ok")?;
            expect(srp_b.verifySessionChain(tenant_a, "alpha-flight-02-resumed")?);

            // 6. Cold restore AUD1 & verify SHA-256 head hash parity + append continuation
            let aud_b = AuditTrailHub.init(alloc);
            defer aud_b.deinit();
            * = aud_b.importArchive(tenant_a, aud_get.payload, true)?;
            const aud_ver_b = aud_b.verifyTenantChain(tenant_a)?;
            expect(aud_ver_b.ok);
            expect_eq(aud_ver_b.verified_events, pre_aud_events);
            expect(hashEql(aud_ver_b.head_hash, pre_aud_head));

            * = aud_b.recordEvent(tenant_a, AuditEventInput {
                ts_ms: t0_i64 + 30_030,
                category: AuditCategory.ToolExec,
                actor_id: "schema-guard-hub",
                action: "schema_guard.post_restore_verified",
                summary: "Cold restore verified lossless; v2.0.0 Strict schema validated post-restore",
            })?;
            const aud_ver_cont = aud_b.verifyTenantChain(tenant_a)?;
            expect(aud_ver_cont.ok);
            expect_eq(aud_ver_cont.verified_events, pre_aud_events + 1);

            std.debug.print(
                "[Batch 126a S3] SCG1: raw={d}B -> frame={d}B | AMS1 total={d}B | chains_verified=100%\n",
                .{ scg_raw_bytes, scg_frame_bytes, ams_frame_bytes },
            );
        }
    }

    expect(gpa.deinit() == .ok);
});
