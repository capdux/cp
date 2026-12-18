// Enterprise Multi-Tenant Agent Security Governance E2E Integration Test (Batch 75a)
// Exercises 5 pure-CP, zero-FFI packages in a single unified workflow under
// `std.heap.DebugAllocator(.{})` with strict 0-bytes-leaked verification:
//   1. @cap/agent-mcp-hub       — Shared read-only tool schema pool, 3-tier risk & HITL gate,
//                                 JSON-RPC 2.0 codec, and RFC 8878 Zstd ("MCP1") snapshot
//   2. @cap/agent-audit-trail   — Tamper-evident SHA-256 hash chain, automatic secret redaction,
//                                 and RFC 8878 Zstd ("AUD1") compliance archive
//   3. @cap/harness-orchestrator— Multi-tenant DAG planning, fan-out, Critique & Verify loop
//   4. @cap/usage-ledger        — Integer micro-USD multi-tenant billing & monthly budget guard
//   5. @cap/agent-memory-sync   — Hot -> Warm -> Cold tiered compression & "AMS1" cold hydration
//
// Scenarios:
//   1. MCP Risk Gate + JSON-RPC 2.0 Tenant Isolation + Auto-Redacted SHA-256 Audit Chain
//   2. Harness DAG + MCP Authorization Gate + UsageLedger Budget Control Closed Loop
//   3. "MCP1" + "AUD1" Archives -> TieredMemoryPool Hot/Warm/Cold -> Cross-Instance Hydration

const std = @import("std");
import { test, expect, expect_eq } from "cap:test";

import {
    MCP_MAGIC,
    McpError,
    ToolRiskLevel,
    AuthDecisionKind,
    McpServerSpec,
    McpToolSpec,
    TenantRiskPolicy,
    McpHub,
    encodeToolCallRequest,
    encodeJsonRpcError,
    parseToolCallRequest,
    inspectSnapshotHeader,
} from "@cap/agent-mcp-hub";

import {
    AUD_MAGIC,
    REDACTED_MARKER,
    AuditError,
    AuditCategory,
    VerifyFailureReason,
    AuditEventInput,
    AuditTrailHub,
    hashEql,
    inspectArchiveHeader,
} from "@cap/agent-audit-trail";

import {
    RunStatus,
    NodeStatus,
    CritiqueDecision,
    RunBudget,
    UsageDelta,
    TaskNodeSpec,
    HarnessOrchestrator,
} from "@cap/harness-orchestrator";

import {
    UsageLedgerError,
    ModelPrice,
    UsageLedger,
} from "@cap/usage-ledger";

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

fn seedCoreTools(hub: *McpHub): void! {
    * = hub.registerSharedServer(McpServerSpec {
        name: "core-tools",
        version: "2.1.0",
        description: "Shared enterprise read-only MCP tool catalog for multi-tenant agents",
    })?;
    * = hub.registerSharedTool("core-tools", McpToolSpec {
        name: "core-tools/read_ledger",
        description: "Query read-only financial ledger rows with bounded pagination",
        input_schema_json: "{\"type\":\"object\",\"properties\":{\"account\":{\"type\":\"string\"},\"limit\":{\"type\":\"integer\"}},\"required\":[\"account\"]}",
        risk_level: .ReadOnly,
    })?;
    * = hub.registerSharedTool("core-tools", McpToolSpec {
        name: "core-tools/update_tag",
        description: "Update compliance classification tag on an existing workspace record",
        input_schema_json: "{\"type\":\"object\",\"properties\":{\"record_id\":{\"type\":\"string\"},\"tag\":{\"type\":\"string\"}},\"required\":[\"record_id\",\"tag\"]}",
        risk_level: .Mutating,
    })?;
    * = hub.registerSharedTool("core-tools", McpToolSpec {
        name: "core-tools/purge_archive",
        description: "Irreversibly purge an archived compliance partition",
        input_schema_json: "{\"type\":\"object\",\"properties\":{\"partition\":{\"type\":\"string\"},\"confirm\":{\"type\":\"boolean\"}},\"required\":[\"partition\",\"confirm\"]}",
        risk_level: .Destructive,
    })?;
}

// ============================================================================
// Scenario 1: MCP Risk Gate + JSON-RPC 2.0 + Auto-Redacted SHA-256 Audit Chain
// ============================================================================

test("1. Governance E2E — MCP Risk Gate + JSON-RPC 2.0 Isolation + Auto-Redacted SHA-256 Audit Chain", () => {
    let gpa: std.heap.DebugAllocator(.{}) = .init;
    const alloc = gpa.allocator();

    {
        let hub = McpHub.init(alloc);
        defer hub.deinit();

        let audit = AuditTrailHub.init(alloc);
        defer audit.deinit();
        expect(audit.isAutoRedact()).toBe(true);

        // Register shared read-only MCP servers with ReadOnly / Mutating / Destructive tools
        * = hub.registerSharedServer(McpServerSpec {
            name: "finance-db",
            version: "1.5.0",
            description: "Shared read-only schema pool for enterprise finance database tools",
        })?;
        * = hub.registerSharedServer(McpServerSpec {
            name: "workspace-fs",
            version: "1.2.0",
            description: "Shared read-only schema pool for sandboxed workspace filesystem tools",
        })?;

        * = hub.registerSharedTool("finance-db", McpToolSpec {
            name: "finance-db/query_ledger",
            description: "Run read-only analytical query on tenant ledger",
            input_schema_json: "{\"type\":\"object\",\"properties\":{\"sql\":{\"type\":\"string\"}},\"required\":[\"sql\"]}",
            risk_level: .ReadOnly,
        })?;
        * = hub.registerSharedTool("finance-db", McpToolSpec {
            name: "finance-db/post_journal",
            description: "Append an accounting journal entry",
            input_schema_json: "{\"type\":\"object\",\"properties\":{\"entry_id\":{\"type\":\"string\"}},\"required\":[\"entry_id\"]}",
            risk_level: .Mutating,
        })?;
        * = hub.registerSharedTool("finance-db", McpToolSpec {
            name: "finance-db/drop_partition",
            description: "Permanently drop a historical ledger partition",
            input_schema_json: "{\"type\":\"object\",\"properties\":{\"partition\":{\"type\":\"string\"}},\"required\":[\"partition\"]}",
            risk_level: .Destructive,
        })?;

        * = hub.registerSharedTool("workspace-fs", McpToolSpec {
            name: "workspace-fs/read_file",
            description: "Read a UTF-8 file from tenant workspace",
            input_schema_json: "{\"type\":\"object\",\"properties\":{\"path\":{\"type\":\"string\"}},\"required\":[\"path\"]}",
            risk_level: .ReadOnly,
        })?;
        * = hub.registerSharedTool("workspace-fs", McpToolSpec {
            name: "workspace-fs/write_file",
            description: "Write a file into tenant workspace",
            input_schema_json: "{\"type\":\"object\",\"properties\":{\"path\":{\"type\":\"string\"},\"content\":{\"type\":\"string\"}},\"required\":[\"path\",\"content\"]}",
            risk_level: .Mutating,
        })?;
        * = hub.registerSharedTool("workspace-fs", McpToolSpec {
            name: "workspace-fs/delete_tree",
            description: "Recursively delete a directory tree",
            input_schema_json: "{\"type\":\"object\",\"properties\":{\"path\":{\"type\":\"string\"}},\"required\":[\"path\"]}",
            risk_level: .Destructive,
        })?;

        // Bind tenant-fin and tenant-dev with distinct policies
        * = hub.registerTenant("tenant-fin", TenantRiskPolicy {
            enabled: true,
            allow_read_only: true,
            mutating_requires_hitl: true,
            destructive_requires_hitl: true,
            deny_destructive: false,
            use_allowlist: false,
            max_calls_per_min: 30,
        })?;
        hub.bindSharedServer("tenant-fin", "finance-db")?;
        * = hub.registerPrivateTool("tenant-fin", McpToolSpec {
            name: "tenant-fin/compliance_check",
            description: "Private SOC2 compliance pre-flight validator",
            input_schema_json: "{\"type\":\"object\",\"properties\":{\"scope\":{\"type\":\"string\"}}}",
            risk_level: .ReadOnly,
        })?;

        * = hub.registerTenant("tenant-dev", TenantRiskPolicy {
            enabled: true,
            allow_read_only: true,
            mutating_requires_hitl: false,
            destructive_requires_hitl: true,
            deny_destructive: true,
            use_allowlist: true,
            max_calls_per_min: 10,
        })?;
        hub.bindSharedServer("tenant-dev", "workspace-fs")?;
        hub.allowTool("tenant-dev", "workspace-fs/read_file")?;
        hub.allowTool("tenant-dev", "workspace-fs/write_file")?;

        // Verify strict tenant isolation in JSON-RPC 2.0 tools/list responses
        const fin_list_json = hub.encodeToolsListResponse(alloc, "tenant-fin", "req-list-fin")?;
        defer alloc.free(fin_list_json);
        expect(containsSubstr(fin_list_json, "\"jsonrpc\":\"2.0\"")).toBe(true);
        expect(containsSubstr(fin_list_json, "\"finance-db/query_ledger\"")).toBe(true);
        expect(containsSubstr(fin_list_json, "\"finance-db/drop_partition\"")).toBe(true);
        expect(containsSubstr(fin_list_json, "\"tenant-fin/compliance_check\"")).toBe(true);
        expect(containsSubstr(fin_list_json, "\"workspace-fs/read_file\"")).toBe(false);

        const dev_list_json = hub.encodeToolsListResponse(alloc, "tenant-dev", "req-list-dev")?;
        defer alloc.free(dev_list_json);
        expect(containsSubstr(dev_list_json, "\"workspace-fs/read_file\"")).toBe(true);
        expect(containsSubstr(dev_list_json, "\"workspace-fs/write_file\"")).toBe(true);
        expect(containsSubstr(dev_list_json, "\"workspace-fs/delete_tree\"")).toBe(false);
        expect(containsSubstr(dev_list_json, "\"finance-db/query_ledger\"")).toBe(false);
        expect(containsSubstr(dev_list_json, "\"tenant-fin/compliance_check\"")).toBe(false);

        // JSON-RPC 2.0 tools/call round-trip for a Destructive tool on tenant-fin
        const call_req_json = encodeToolCallRequest(
            alloc,
            "rpc-drop-001",
            "finance-db/drop_partition",
            "{\"partition\":\"ledger_2025_q1\"}",
        )?;
        defer alloc.free(call_req_json);

        let parsed = parseToolCallRequest(alloc, call_req_json)?;
        defer parsed.deinit(alloc);
        expect(std.mem.eql(u8, parsed.id, "rpc-drop-001")).toBe(true);
        expect(std.mem.eql(u8, parsed.tool_name, "finance-db/drop_partition")).toBe(true);

        const now_ms: i64 = 1_760_000_000_000;
        const fin_read_dec = hub.authorizeCall("tenant-fin", "finance-db/query_ledger", now_ms)?;
        expect(fin_read_dec.kind == .Allow).toBe(true);

        const fin_drop_dec = hub.authorizeCall("tenant-fin", parsed.tool_name, now_ms + 100)?;
        expect(fin_drop_dec.kind == .RequireHitl).toBe(true);
        expect(fin_drop_dec.risk_level == .Destructive).toBe(true);
        expect(std.mem.eql(u8, fin_drop_dec.reason, "destructive_requires_hitl")).toBe(true);

        // Cross-tenant call from tenant-dev to finance-db must be denied
        const cross_dec = hub.authorizeCall("tenant-dev", "finance-db/query_ledger", now_ms + 200)?;
        expect(cross_dec.kind == .DenyPolicy).toBe(true);
        const rpc_err = encodeJsonRpcError(alloc, "rpc-cross-403", -32001, cross_dec.reason)?;
        defer alloc.free(rpc_err);
        expect(containsSubstr(rpc_err, "\"code\":-32001")).toBe(true);
        expect(containsSubstr(rpc_err, "tool_not_bound")).toBe(true);

        // Record audit events containing raw secret tokens; verify automatic redaction to [REDACTED]
        const seq0 = audit.recordEvent("tenant-fin", AuditEventInput {
            ts_ms: now_ms,
            category: .ToolExec,
            actor_id: "agent-fin-01",
            action: "mcp:finance-db/query_ledger",
            summary: "allowed query with api_key=sk-live-9f8e7d6c5b4a3210abcdef123456",
        })?;
        expect_eq(seq0, 1 as u64);

        const seq1 = audit.recordEvent("tenant-fin", AuditEventInput {
            ts_ms: now_ms + 100,
            category: .HitlDecision,
            actor_id: "agent-fin-01",
            action: "mcp:finance-db/drop_partition",
            summary: "require_hitl token=sk-live-9f8e7d6c5b4a3210abcdef123456 auth=Bearer eyJhbGciOiJIUzI1NiJ9.payload.sig",
        })?;
        expect_eq(seq1, 2 as u64);

        const seq2 = audit.recordEvent("tenant-fin", AuditEventInput {
            ts_ms: now_ms + 250,
            category: .AuthEvent,
            actor_id: "reviewer-alice",
            action: "hitl:approved",
            summary: "approved partition maintenance after ticket SEC-7501 review",
        })?;
        expect_eq(seq2, 3 as u64);

        const ev1 = audit.getEvent("tenant-fin", 1)?;
        expect(containsSubstr(ev1.summary, REDACTED_MARKER)).toBe(true);
        expect(containsSubstr(ev1.summary, "sk-live-9f8e7d6c5b4a3210")).toBe(false);
        expect(containsSubstr(ev1.summary, "eyJhbGciOiJIUzI1NiJ9")).toBe(false);
        expect(ev1.redacted_count >= 2).toBe(true);

        // Verify SHA-256 chain integrity
        const vrep = audit.verifyTenantChain("tenant-fin")?;
        expect(vrep.ok).toBe(true);
        expect_eq(vrep.verified_events, 3 as usize);

        // Single-byte tamper must immediately trigger TamperDetected & pinpoint index 1
        let ev1_mut = audit.getEventMut("tenant-fin", 1)?;
        const orig_byte = ev1_mut.summary[0];
        ev1_mut.summary[0] = orig_byte ^ 0x01;

        expect(audit.verifyTenantChain("tenant-fin") == AuditError.TamperDetected).toBe(true);
        const irep = audit.inspectTenantChain("tenant-fin")?;
        expect(irep.ok).toBe(false);
        expect(irep.failed_index != null).toBe(true);
        expect_eq(irep.failed_index.?, 1 as usize);
        expect(irep.reason == .EntryHashMismatch).toBe(true);

        // Restore mutated byte and verify chain passes again
        ev1_mut.summary[0] = orig_byte;
        const vrep_restored = audit.verifyTenantChain("tenant-fin")?;
        expect(vrep_restored.ok).toBe(true);
    }

    expect(gpa.deinit() == .ok).toBe(true);
});

// ============================================================================
// Scenario 2: Harness DAG + MCP Gate + UsageLedger Budget Control Closed Loop
// ============================================================================

test("2. Governance E2E — Harness DAG + MCP Authorization Gate + UsageLedger Budget Loop", () => {
    let gpa: std.heap.DebugAllocator(.{}) = .init;
    const alloc = gpa.allocator();

    {
        let orch = HarnessOrchestrator.init(alloc);
        defer orch.deinit();

        let hub = McpHub.init(alloc);
        defer hub.deinit();

        let ledger = UsageLedger.init(alloc);
        defer ledger.deinit();

        let audit = AuditTrailHub.init(alloc);
        defer audit.deinit();

        const tenant = "tenant-ops";
        const run_id = "run-deploy-75a";
        const month_start_sec: i64 = 1_760_000_000;
        const monthly_limit_micro_usd: u64 = 500_000; // $0.50 budget cap

        // 1. Configure UsageLedger model pricing
        ledger.setModelPrice(ModelPrice {
            model: "claude-sonnet-4",
            input_micro_usd_per_1k: 3_000,
            cached_input_micro_usd_per_1k: 300,
            output_micro_usd_per_1k: 15_000,
        })?;

        // 2. Configure MCP catalog & tenant policy
        * = hub.registerSharedServer(McpServerSpec {
            name: "deploy-ops",
            version: "1.0.0",
            description: "Production rollout planning and deployment MCP server",
        })?;
        * = hub.registerSharedTool("deploy-ops", McpToolSpec {
            name: "deploy-ops/plan_diff",
            description: "Generate read-only infrastructure diff plan",
            input_schema_json: "{\"type\":\"object\",\"properties\":{\"env\":{\"type\":\"string\"}}}",
            risk_level: .ReadOnly,
        })?;
        * = hub.registerSharedTool("deploy-ops", McpToolSpec {
            name: "deploy-ops/apply_prod",
            description: "Apply production deployment mutation",
            input_schema_json: "{\"type\":\"object\",\"properties\":{\"release\":{\"type\":\"string\"}}}",
            risk_level: .Destructive,
        })?;

        * = hub.registerTenant(tenant, TenantRiskPolicy {
            enabled: true,
            allow_read_only: true,
            mutating_requires_hitl: false,
            destructive_requires_hitl: true,
            deny_destructive: false,
            use_allowlist: false,
            max_calls_per_min: 20,
        })?;
        hub.bindSharedServer(tenant, "deploy-ops")?;

        // 3. Build 2-stage Harness DAG: node-plan -> node-apply
        const t0_ms: i64 = 1_760_001_000_000;
        orch.createRun(
            tenant,
            run_id,
            "Plan and apply audited production release v2.4.0",
            RunBudget {
                max_steps: 10,
                max_tokens: 50_000,
                max_cost_micros: monthly_limit_micro_usd,
            },
            t0_ms,
        )?;
        orch.addNode(tenant, run_id, TaskNodeSpec {
            node_id: "node-plan",
            role: "planner",
            prompt: "Run deploy-ops/plan_diff for production",
            priority: 10,
        }, t0_ms)?;
        const apply_deps: [1][]const u8 = ["node-plan"];
        orch.addNode(tenant, run_id, TaskNodeSpec {
            node_id: "node-apply",
            role: "deployer",
            prompt: "Run deploy-ops/apply_prod after HITL approval",
            deps: &apply_deps,
            priority: 5,
        }, t0_ms)?;

        // 4. Dispatch Stage 1: node-plan
        let batch1 = orch.claimReadyTasks(alloc, tenant, run_id, 4, t0_ms + 100)?;
        defer batch1.deinit(alloc);
        expect_eq(batch1.len(), 1 as usize);
        expect(std.mem.eql(u8, batch1.tasks.items[0].node_id, "node-plan")).toBe(true);

        // Pre-execution MCP gate + monthly budget check
        const dec1 = hub.authorizeCall(tenant, "deploy-ops/plan_diff", t0_ms + 120)?;
        expect(dec1.kind == .Allow).toBe(true);
        const rem_before1 = ledger.checkMonthlyLimit(tenant, month_start_sec, monthly_limit_micro_usd)?;
        expect_eq(rem_before1, monthly_limit_micro_usd);

        // Execute & bill Stage 1 (4000 in + 1000 out = 12,000 + 15,000 = 27,000 micro-USD)
        const usage_id1 = ledger.recordUsage(
            tenant,
            "agent-planner",
            "claude-sonnet-4",
            4_000,
            0,
            1_000,
            month_start_sec + 10,
        )?;
        const entry1 = ledger.getEntry(usage_id1).?;
        expect_eq(entry1.cost_micro_usd, 27_000 as u64);

        * = audit.recordEvent(tenant, AuditEventInput {
            ts_ms: t0_ms + 150,
            category: .ToolExec,
            actor_id: "agent-planner",
            action: "mcp:deploy-ops/plan_diff",
            summary: "plan_diff allowed and executed; cost_micro_usd=27000",
        })?;

        orch.submitOutput(
            tenant,
            run_id,
            "node-plan",
            "diff: 2 services updated, 0 breaking schema changes",
            UsageDelta { steps: 1, tokens: 5_000, cost_micros: entry1.cost_micro_usd },
            t0_ms + 200,
        )?;
        const st1 = orch.submitCritique(
            tenant,
            run_id,
            "node-plan",
            .Approve,
            "diff verified clean",
            9800,
            UsageDelta { steps: 1, tokens: 500, cost_micros: 0 },
            t0_ms + 250,
        )?;
        expect(st1 == .Verified).toBe(true);

        // 5. Dispatch Stage 2: node-apply (unblocked after node-plan verified)
        let batch2 = orch.claimReadyTasks(alloc, tenant, run_id, 4, t0_ms + 300)?;
        defer batch2.deinit(alloc);
        expect_eq(batch2.len(), 1 as usize);
        expect(std.mem.eql(u8, batch2.tasks.items[0].node_id, "node-apply")).toBe(true);

        // Pre-execution MCP gate triggers RequireHitl for Destructive tool
        const dec2 = hub.authorizeCall(tenant, "deploy-ops/apply_prod", t0_ms + 320)?;
        expect(dec2.kind == .RequireHitl).toBe(true);
        const rem_before2 = ledger.checkMonthlyLimit(tenant, month_start_sec, monthly_limit_micro_usd)?;
        expect_eq(rem_before2, monthly_limit_micro_usd - 27_000);

        // Human operator approves HITL; record HitlDecision + ToolExec + BudgetEvent to audit chain
        * = audit.recordEvent(tenant, AuditEventInput {
            ts_ms: t0_ms + 350,
            category: .HitlDecision,
            actor_id: "sre-lead-bob",
            action: "hitl:deploy-ops/apply_prod",
            summary: "HITL approved for release v2.4.0 after plan_diff review",
        })?;

        const usage_id2 = ledger.recordUsage(
            tenant,
            "agent-deployer",
            "claude-sonnet-4",
            6_000,
            2_000,
            2_000,
            month_start_sec + 25,
        )?;
        const entry2 = ledger.getEntry(usage_id2).?;
        // 6000*3000/1000 + 2000*300/1000 + 2000*15000/1000 = 18000 + 600 + 30000 = 48600
        expect_eq(entry2.cost_micro_usd, 48_600 as u64);

        * = audit.recordEvent(tenant, AuditEventInput {
            ts_ms: t0_ms + 400,
            category: .BudgetEvent,
            actor_id: "billing-guard",
            action: "ledger:record_usage",
            summary: "cumulative spend 75600 micro-USD within 500000 monthly cap",
        })?;

        orch.submitOutput(
            tenant,
            run_id,
            "node-apply",
            "release v2.4.0 deployed cleanly",
            UsageDelta { steps: 1, tokens: 10_000, cost_micros: entry2.cost_micro_usd },
            t0_ms + 450,
        )?;
        const st2 = orch.submitCritique(
            tenant,
            run_id,
            "node-apply",
            .Approve,
            "health checks green",
            10_000,
            UsageDelta { steps: 1, tokens: 500, cost_micros: 0 },
            t0_ms + 500,
        )?;
        expect(st2 == .Verified).toBe(true);

        // 6. Verify DAG Completed + Budget Accounting + Audit Chain Integrity
        const prog = orch.getProgress(tenant, run_id)?;
        expect(prog.status == .Completed).toBe(true);
        expect_eq(prog.verified_nodes, 2 as usize);
        expect_eq(prog.total_nodes, 2 as usize);
        expect_eq(prog.cost_micros, 75_600 as u64);

        const rem_final = ledger.checkMonthlyLimit(tenant, month_start_sec, monthly_limit_micro_usd)?;
        expect_eq(rem_final, monthly_limit_micro_usd - 75_600);
        // Tighter cap must return UsageLedgerError.Exceeded
        expect(ledger.checkMonthlyLimit(tenant, month_start_sec, 50_000) == UsageLedgerError.Exceeded).toBe(true);

        const audit_rep = audit.verifyTenantChain(tenant)?;
        expect(audit_rep.ok).toBe(true);
        expect_eq(audit_rep.verified_events, 3 as usize);
    }

    expect(gpa.deinit() == .ok).toBe(true);
});

// ============================================================================
// Scenario 3: "MCP1" + "AUD1" -> TieredMemoryPool Hot/Warm/Cold -> Fresh Hydrate
// ============================================================================

test("3. Governance E2E — MCP1 + AUD1 Archives via TieredMemoryPool Cold Sleep & Cross-Instance Hydrate", () => {
    let gpa: std.heap.DebugAllocator(.{}) = .init;
    const alloc = gpa.allocator();

    {
        const tenant = "tenant-vault";
        let orig_head_hash: [32]u8 = undefined;
        let cold_frames: ColdFrameBatch = ColdFrameBatch.empty();
        let mcp_raw_bytes: usize = 0;
        let mcp_frame_bytes: usize = 0;
        let aud_raw_bytes: usize = 0;
        let aud_frame_bytes: usize = 0;
        let ams_total_raw: usize = 0;
        let ams_total_frame: usize = 0;

        // --------------------------------------------------------------------
        // Phase A: Instance A builds MCP config + 12-event SHA-256 audit chain,
        // exports "MCP1" & "AUD1", pushes through Hot -> Warm -> Cold ("AMS1")
        // --------------------------------------------------------------------
        {
            let hub_a = McpHub.init(alloc);
            defer hub_a.deinit();
            seedCoreTools(&hub_a)?;

            * = hub_a.registerTenant(tenant, TenantRiskPolicy {
                enabled: true,
                allow_read_only: true,
                mutating_requires_hitl: false,
                destructive_requires_hitl: true,
                deny_destructive: false,
                use_allowlist: false,
                max_calls_per_min: 42,
            })?;
            hub_a.bindSharedServer(tenant, "core-tools")?;
            hub_a.denyTool(tenant, "core-tools/update_tag")?;
            * = hub_a.registerPrivateTool(tenant, McpToolSpec {
                name: "tenant-vault/audit_export",
                description: "Private tenant compliance export helper with deterministic schema",
                input_schema_json: "{\"type\":\"object\",\"properties\":{\"format\":{\"type\":\"string\"},\"window\":{\"type\":\"string\"}},\"required\":[\"format\"]}",
                risk_level: .ReadOnly,
            })?;

            // Exercise authorization counters before snapshot
            const d_allow = hub_a.authorizeCall(tenant, "core-tools/read_ledger", 10_000)?;
            expect(d_allow.kind == .Allow).toBe(true);
            const d_hitl = hub_a.authorizeCall(tenant, "core-tools/purge_archive", 10_100)?;
            expect(d_hitl.kind == .RequireHitl).toBe(true);
            const d_deny = hub_a.authorizeCall(tenant, "core-tools/update_tag", 10_200)?;
            expect(d_deny.kind == .DenyPolicy).toBe(true);

            let mcp_snap = hub_a.exportTenantSnapshot(alloc, tenant)?;
            defer mcp_snap.deinit(alloc);
            expect(std.mem.eql(u8, mcp_snap.bytes[0..4], MCP_MAGIC)).toBe(true);
            const mcp_hdr = inspectSnapshotHeader(mcp_snap.bytes)?;
            expect_eq(mcp_hdr.raw_size as usize, mcp_snap.raw_size);
            mcp_raw_bytes = mcp_snap.raw_size;
            mcp_frame_bytes = mcp_snap.bytes.len;

            // Build 12-event SHA-256 audit chain with auto-redacted credentials
            let audit_a = AuditTrailHub.init(alloc);
            defer audit_a.deinit();

            let i: usize = 0;
            while (i < 12) {
                let sum_buf: [256]u8 = undefined;
                const sum_str = std.fmt.bufPrint(
                    &sum_buf,
                    "governance-event-{d}: mcp tool=core-tools/read_ledger region=us-east-1 auth=Bearer eyJhbGciOiJIUzI1NiJ9.tok{d}.sig key=sk-live-abcdef0123456789abcdef01234567",
                    .{ i, i },
                ) catch unreachable;
                * = audit_a.recordEvent(tenant, AuditEventInput {
                    ts_ms: 1_760_002_000_000 + ((i as i64) * 1_000),
                    category: if ((i % 3) == 0) .HitlDecision else .ToolExec,
                    actor_id: "agent-vault-worker",
                    action: "mcp:core-tools/read_ledger",
                    summary: sum_str,
                })?;
                i += 1;
            }
            orig_head_hash = audit_a.tenantHeadHash(tenant)?;

            let aud_arch = audit_a.exportArchive(alloc, tenant)?;
            defer aud_arch.deinit(alloc);
            expect(std.mem.eql(u8, aud_arch.bytes[0..4], AUD_MAGIC)).toBe(true);
            const aud_hdr = inspectArchiveHeader(aud_arch.bytes)?;
            expect_eq(aud_hdr.raw_size as usize, aud_arch.raw_size);
            expect_eq(aud_arch.event_count, 12 as usize);
            aud_raw_bytes = aud_arch.raw_size;
            aud_frame_bytes = aud_arch.bytes.len;

            // Push both "MCP1" and "AUD1" into TieredMemoryPool and transition Hot -> Warm -> Cold
            let pool_a = TieredMemoryPool.initWithConfig(alloc, PoolConfig {
                hot_budget_bytes: 64 * 1024,
                warm_budget_bytes: 64 * 1024,
                hot_idle_ttl_ms: 1_000,
                warm_idle_ttl_ms: 5_000,
                zstd_level: 3,
                cold_zstd_level: 6,
            })?;
            defer pool_a.deinit();

            const t_put: i64 = 100_000;
            * = pool_a.put(tenant, "mcp_snapshot", mcp_snap.bytes, t_put, .Normal)?;
            * = pool_a.put(tenant, "audit_archive", aud_arch.bytes, t_put, .High)?;
            expect(pool_a.peekTier(tenant, "mcp_snapshot").? == .Hot).toBe(true);
            expect(pool_a.peekTier(tenant, "audit_archive").? == .Hot).toBe(true);

            // Hot -> Warm via idle TTL
            const tick_warm = pool_a.tick(t_put + 2_000)?;
            expect_eq(tick_warm.demoted_hot_to_warm, 2 as usize);
            expect(pool_a.peekTier(tenant, "mcp_snapshot").? == .Warm).toBe(true);
            expect(pool_a.peekTier(tenant, "audit_archive").? == .Warm).toBe(true);

            // Warm -> Cold via idle TTL
            const tick_cold = pool_a.tick(t_put + 10_000)?;
            expect_eq(tick_cold.evicted_warm_to_cold, 2 as usize);
            expect(pool_a.exists(tenant, "mcp_snapshot")).toBe(false);
            expect(pool_a.exists(tenant, "audit_archive")).toBe(false);
            expect_eq(pool_a.pendingColdFrameCount(tenant), 2 as usize);

            // Export "AMS1" cold archive frames before Instance A shuts down completely
            cold_frames = pool_a.exportColdFrames(alloc, tenant)?;
            ams_total_raw = cold_frames.totalRawBytes();
            ams_total_frame = cold_frames.totalFrameBytes();
        }
        defer cold_frames.deinit(alloc);

        expect_eq(cold_frames.len(), 2 as usize);
        expect(std.mem.eql(u8, cold_frames.frames.items[0].frame_bytes[0..4], AMS_MAGIC)).toBe(true);
        expect(std.mem.eql(u8, cold_frames.frames.items[1].frame_bytes[0..4], AMS_MAGIC)).toBe(true);

        // Verify cold frame headers
        const hdr0 = inspectColdFrameHeader(cold_frames.frames.items[0].frame_bytes)?;
        const hdr1 = inspectColdFrameHeader(cold_frames.frames.items[1].frame_bytes)?;
        expect(std.mem.eql(u8, hdr0.tenant_id, tenant)).toBe(true);
        expect(std.mem.eql(u8, hdr1.tenant_id, tenant)).toBe(true);

        // --------------------------------------------------------------------
        // Phase B: Brand-new Instance B hydrates "AMS1" frames, restores "MCP1"
        // policies & "AUD1" SHA-256 chain with 100% signature verification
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
                    200_000,
                ) == MemorySyncError.TenantMismatch,
            ).toBe(true);

            // Hydrate both cold frames into fresh pool_b
            let fi: usize = 0;
            while (fi < cold_frames.len()) {
                let hsum = pool_b.hydrateColdFrameForTenant(
                    alloc,
                    tenant,
                    cold_frames.frames.items[fi].frame_bytes,
                    200_000,
                )?;
                hsum.deinit(alloc);
                fi += 1;
            }
            expect(pool_b.peekTier(tenant, "mcp_snapshot").? == .Hot).toBe(true);
            expect(pool_b.peekTier(tenant, "audit_archive").? == .Hot).toBe(true);

            let mcp_get = pool_b.get(alloc, tenant, "mcp_snapshot", 200_100)?;
            defer mcp_get.deinit(alloc);
            let aud_get = pool_b.get(alloc, tenant, "audit_archive", 200_100)?;
            defer aud_get.deinit(alloc);

            // Restore MCP tenant snapshot in brand-new hub_b with shared catalog
            let hub_b = McpHub.init(alloc);
            defer hub_b.deinit();
            seedCoreTools(&hub_b)?;

            const rrep = hub_b.importTenantSnapshot(tenant, mcp_get.payload, false)?;
            expect_eq(rrep.bound_server_count, 1 as usize);
            expect_eq(rrep.denylist_count, 1 as usize);
            expect_eq(rrep.private_tool_count, 1 as usize);
            expect_eq(rrep.max_calls_per_min, 42 as u32);

            // Verify restored MCP policies & counters match Instance A
            const b_allow = hub_b.authorizeCall(tenant, "core-tools/read_ledger", 200_200)?;
            expect(b_allow.kind == .Allow).toBe(true);
            const b_hitl = hub_b.authorizeCall(tenant, "core-tools/purge_archive", 200_300)?;
            expect(b_hitl.kind == .RequireHitl).toBe(true);
            const b_deny = hub_b.authorizeCall(tenant, "core-tools/update_tag", 200_400)?;
            expect(b_deny.kind == .DenyPolicy).toBe(true);
            const b_priv = hub_b.authorizeCall(tenant, "tenant-vault/audit_export", 200_500)?;
            expect(b_priv.kind == .Allow).toBe(true);
            expect(b_priv.is_private).toBe(true);

            const b_stats = hub_b.tenantStats(tenant)?;
            expect_eq(b_stats.total_allowed, 3 as u64);
            expect_eq(b_stats.total_hitl, 2 as u64);
            expect_eq(b_stats.total_denied, 2 as u64);

            // Restore AUD1 archive in brand-new audit_b & verify entire SHA-256 chain
            let audit_b = AuditTrailHub.init(alloc);
            defer audit_b.deinit();

            const imp_rep = audit_b.importArchive(tenant, aud_get.payload, false)?;
            expect(imp_rep.ok).toBe(true);
            expect_eq(imp_rep.verified_events, 12 as usize);

            const verify_b = audit_b.verifyTenantChain(tenant)?;
            expect(verify_b.ok).toBe(true);
            expect_eq(verify_b.verified_events, 12 as usize);
            expect(hashEql(verify_b.head_hash, orig_head_hash)).toBe(true);

            // Verify restored events remain redacted with zero raw credentials
            const ev0 = audit_b.getEvent(tenant, 0)?;
            expect(containsSubstr(ev0.summary, REDACTED_MARKER)).toBe(true);
            expect(containsSubstr(ev0.summary, "sk-live-abcdef0123456789")).toBe(false);
            expect(containsSubstr(ev0.summary, "eyJhbGciOiJIUzI1NiJ9")).toBe(false);
        }

        const mcp_ratio = (mcp_raw_bytes as f64) / (mcp_frame_bytes as f64);
        const aud_ratio = (aud_raw_bytes as f64) / (aud_frame_bytes as f64);
        const combined_raw = mcp_raw_bytes + aud_raw_bytes;
        const combined_ratio = (combined_raw as f64) / (ams_total_frame as f64);
        std.debug.print(
            "[GovernanceE2E] MCP1: {d}B->{d}B ({d:.2}x), AUD1: {d}B->{d}B ({d:.2}x), AMS1-Cold: {d}B->{d}B (end-to-end {d:.2}x)\n",
            .{ mcp_raw_bytes, mcp_frame_bytes, mcp_ratio, aud_raw_bytes, aud_frame_bytes, aud_ratio, ams_total_raw, ams_total_frame, combined_ratio },
        );
    }

    expect(gpa.deinit() == .ok).toBe(true);
});
