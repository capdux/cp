// Full-Stack Multi-Tenant E2E Integration & Acceptance Test Suite (Batch 72a)
// Unifies all three Capdux Agent pillars + billing ledger under a single
// `std.heap.DebugAllocator(.{})` per scenario with strict 0-byte leak verification:
//   - @cap/harness-orchestrator (DAG Fan-Out, Critique/Verify, HITL, Budget Breaker, "HRN1" Zstd)
//   - @cap/code-workspace       (Tenant Path Jail, Atomic Unified Diff Patch, "CWK1" Zstd)
//   - @cap/agent-memory-sync    (Hot/Warm/Cold Tiered Memory Pool, "AMS1" Zstd Cold Archive)
//   - @cap/usage-ledger         (Deterministic 128-bit micro-USD Multi-Tenant Cost Ledger)
//
// Scenarios:
//   1. Multi-Tenant DAG Fan-Out Autonomous Coding + Critique Revise Loop + Cost Ledger Rollup
//   2. Long-Horizon Hot/Warm/Cold Hibernation ("HRN1"+"CWK1" -> "AMS1") & Cross-Instance Resume
//   3. Hard Budget Breaker + HITL Human Intervention Escalation + Cross-Tenant Zero Leakage

const std = @import("std");
import { test, expect, expect_eq } from "cap:test";

import {
    HRN_MAGIC,
    HarnessError,
    RunStatus,
    NodeStatus,
    CritiqueDecision,
    RunBudget,
    UsageDelta,
    TaskNodeSpec,
    HarnessOrchestrator,
    inspectCheckpointHeader,
} from "@cap/harness-orchestrator";

import {
    SNAPSHOT_MAGIC,
    CodeWorkspaceHub,
} from "@cap/code-workspace";

import {
    AMS_MAGIC,
    MemorySyncError,
    MemoryTier,
    EntryPriority,
    PoolConfig,
    TieredMemoryPool,
    inspectColdFrameHeader,
} from "@cap/agent-memory-sync";

import {
    ModelPrice,
    UsageLedger,
} from "@cap/usage-ledger";

fn recordStepCost(
    ledger: *UsageLedger,
    tenant_id: []const u8,
    agent_id: []const u8,
    model: []const u8,
    input_tokens: u64,
    cached_tokens: u64,
    output_tokens: u64,
    ts_sec: i64,
): UsageDelta! {
    const entry_id = ledger.recordUsage(
        tenant_id,
        agent_id,
        model,
        input_tokens,
        cached_tokens,
        output_tokens,
        ts_sec,
    )?;
    const entry = ledger.getEntry(entry_id).?;
    return UsageDelta {
        steps: 1,
        tokens: input_tokens + cached_tokens + output_tokens,
        cost_micros: entry.cost_micro_usd,
    };
}

test("1. Full-Stack E2E — Multi-tenant DAG Fan-Out coding, Unified Diff patch, Critique Revise loop & UsageLedger", () => {
    let gpa: std.heap.DebugAllocator(.{}) = .{};
    const alloc = gpa.allocator();

    {
        let orch = HarnessOrchestrator.init(alloc);
        defer orch.deinit();

        let ws = CodeWorkspaceHub.init(alloc);
        defer ws.deinit();

        let ledger = UsageLedger.init(alloc);
        defer ledger.deinit();

        // Register realistic Claude Sonnet pricing (micro-USD per 1k tokens: $3/M in, $0.3/M cached, $15/M out)
        ledger.setModelPrice(ModelPrice {
            model: "claude-sonnet-4",
            input_micro_usd_per_1k: 3_000,
            cached_input_micro_usd_per_1k: 300,
            output_micro_usd_per_1k: 15_000,
        })?;

        const tenant = "tenant-research";
        const run_id = "run-autonomous-coding-01";

        // Seed isolated tenant workspace files
        const init_code =
            "pub struct RateLimiter {\n" ++
            "    pub window_ms: u64,\n" ++
            "    pub max_requests: u64,\n" ++
            "}\n" ++
            "pub fn allowRequest(lim: RateLimiter, count: u64): bool {\n" ++
            "    return count <= lim.max_requests;\n" ++
            "}\n";
        * = ws.writeFile(tenant, "src/rate_limiter.cp", init_code, 1_000)?;
        * = ws.writeFile(
            tenant,
            "docs/rate_limiter.md",
            "# RateLimiter Design\n\nSupports fixed-window request admission.\n",
            1_001,
        )?;
        ws.markTenantClean(tenant)?;

        // Create DAG: plan -> [code_patch, doc_audit] -> final_verify
        orch.createRun(
            tenant,
            run_id,
            "Implement burst-safe rate limiter with strict bounds validation",
            RunBudget {
                max_steps: 20,
                max_tokens: 200_000,
                max_cost_micros: 5_000_000,
            },
            1_010,
        )?;

        const dep_plan: [1][]const u8 = ["plan"];
        const dep_fanout: [2][]const u8 = [ "code_patch", "doc_audit" ];

        orch.addNode(tenant, run_id, TaskNodeSpec {
            node_id: "plan",
            role: "architect",
            prompt: "Design burst_limit field and bounds guard for RateLimiter",
        }, 1_011)?;
        orch.addNode(tenant, run_id, TaskNodeSpec {
            node_id: "code_patch",
            role: "coder",
            prompt: "Apply Unified Diff patch to src/rate_limiter.cp",
            deps: &dep_plan,
            max_revisions: 2,
            priority: 20,
        }, 1_012)?;
        orch.addNode(tenant, run_id, TaskNodeSpec {
            node_id: "doc_audit",
            role: "tech_writer",
            prompt: "Audit and update docs/rate_limiter.md",
            deps: &dep_plan,
            priority: 10,
        }, 1_013)?;
        orch.addNode(tenant, run_id, TaskNodeSpec {
            node_id: "final_verify",
            role: "verifier",
            prompt: "Verify patched code, changeset, and documentation consistency",
            deps: &dep_fanout,
        }, 1_014)?;

        // Step 1: Execute and verify `plan`
        {
            let b = orch.claimReadyTasks(alloc, tenant, run_id, 4, 2_000)?;
            defer b.deinit(alloc);
            expect_eq(b.len(), 1);
            expect(std.mem.eql(u8, b.tasks.items[0].node_id, "plan")).toBe(true);

            const u_plan = recordStepCost(&ledger, tenant, "architect", "claude-sonnet-4", 2_000, 500, 800, 100)?;
            orch.submitOutput(tenant, run_id, "plan", "Plan: add burst_limit and guard window_ms == 0", u_plan, 2_100)?;

            const u_plan_rev = recordStepCost(&ledger, tenant, "reviewer", "claude-sonnet-4", 1_000, 500, 300, 101)?;
            const st = orch.submitCritique(tenant, run_id, "plan", .Approve, "Solid plan", 9_500, u_plan_rev, 2_200)?;
            expect(st == .Verified).toBe(true);
        }

        // Step 2: Fan-Out claims both `code_patch` (prio 20) and `doc_audit` (prio 10) concurrently
        {
            let b = orch.claimReadyTasks(alloc, tenant, run_id, 4, 3_000)?;
            defer b.deinit(alloc);
            expect_eq(b.len(), 2);
            expect(std.mem.eql(u8, b.tasks.items[0].node_id, "code_patch")).toBe(true);
            expect(std.mem.eql(u8, b.tasks.items[1].node_id, "doc_audit")).toBe(true);
        }

        // `doc_audit` updates docs and gets Approved
        {
            * = ws.writeFile(
                tenant,
                "docs/rate_limiter.md",
                "# RateLimiter Design\n\nSupports fixed-window + burst_limit admission with zero-window guard.\n",
                3_100,
            )?;
            const u_doc = recordStepCost(&ledger, tenant, "tech_writer", "claude-sonnet-4", 1_500, 0, 500, 102)?;
            orch.submitOutput(tenant, run_id, "doc_audit", "Updated docs/rate_limiter.md", u_doc, 3_200)?;

            const u_doc_rev = recordStepCost(&ledger, tenant, "reviewer", "claude-sonnet-4", 800, 200, 200, 103)?;
            const st = orch.submitCritique(tenant, run_id, "doc_audit", .Approve, "Docs accurate", 9_600, u_doc_rev, 3_300)?;
            expect(st == .Verified).toBe(true);
        }

        // `code_patch` v1: applies Unified Diff adding `burst_limit`, but misses `window_ms == 0` guard
        {
            const diff_v1 =
                "@@ -1,7 +1,8 @@\n" ++
                " pub struct RateLimiter {\n" ++
                "     pub window_ms: u64,\n" ++
                "     pub max_requests: u64,\n" ++
                "+    pub burst_limit: u64,\n" ++
                " }\n" ++
                " pub fn allowRequest(lim: RateLimiter, count: u64): bool {\n" ++
                "-    return count <= lim.max_requests;\n" ++
                "+    return count <= (lim.max_requests + lim.burst_limit);\n" ++
                " }\n";
            * = ws.applyUnifiedPatch(tenant, "src/rate_limiter.cp", diff_v1, 3_400)?;

            const u_code1 = recordStepCost(&ledger, tenant, "coder", "claude-sonnet-4", 3_000, 1_000, 1_200, 104)?;
            orch.submitOutput(tenant, run_id, "code_patch", "Applied diff_v1: added burst_limit", u_code1, 3_500)?;

            // First Critique rejects with Revise and injects actionable feedback
            const u_crit1 = recordStepCost(&ledger, tenant, "reviewer", "claude-sonnet-4", 1_800, 500, 400, 105)?;
            const st = orch.submitCritique(
                tenant,
                run_id,
                "code_patch",
                .Revise,
                "Missing zero-window guard: return false when lim.window_ms == 0",
                5_200,
                u_crit1,
                3_600,
            )?;
            expect(st == .Pending).toBe(true);

            // `final_verify` must still be blocked while `code_patch` is under revision
            const prog_mid = orch.getProgress(tenant, run_id)?;
            expect_eq(prog_mid.verified_nodes, 2);
            expect_eq(prog_mid.ready_nodes, 1); // only code_patch is ready
        }

        // `code_patch` v2: re-claimed with feedback injected, applies second Unified Diff, then Approved
        {
            let b = orch.claimReadyTasks(alloc, tenant, run_id, 4, 4_000)?;
            defer b.deinit(alloc);
            expect_eq(b.len(), 1);
            expect(std.mem.eql(u8, b.tasks.items[0].node_id, "code_patch")).toBe(true);
            expect_eq(b.tasks.items[0].revision, 1);
            expect(std.mem.indexOf(u8, b.tasks.items[0].last_feedback, "lim.window_ms == 0") != null).toBe(true);

            const diff_v2 =
                "@@ -5,4 +5,5 @@\n" ++
                " }\n" ++
                " pub fn allowRequest(lim: RateLimiter, count: u64): bool {\n" ++
                "+    if (lim.window_ms == 0) { return false; }\n" ++
                "     return count <= (lim.max_requests + lim.burst_limit);\n" ++
                " }\n";
            * = ws.applyUnifiedPatch(tenant, "src/rate_limiter.cp", diff_v2, 4_100)?;

            const u_code2 = recordStepCost(&ledger, tenant, "coder", "claude-sonnet-4", 3_200, 1_500, 900, 106)?;
            orch.submitOutput(tenant, run_id, "code_patch", "Applied diff_v2: added window_ms == 0 guard", u_code2, 4_200)?;

            const u_crit2 = recordStepCost(&ledger, tenant, "reviewer", "claude-sonnet-4", 1_500, 500, 250, 107)?;
            const st = orch.submitCritique(
                tenant,
                run_id,
                "code_patch",
                .Approve,
                "Bounds guard verified",
                9_800,
                u_crit2,
                4_300,
            )?;
            expect(st == .Verified).toBe(true);
        }

        // Step 3: `final_verify` is now unlocked; verify workspace state & complete DAG
        {
            let b = orch.claimReadyTasks(alloc, tenant, run_id, 4, 5_000)?;
            defer b.deinit(alloc);
            expect_eq(b.len(), 1);
            expect(std.mem.eql(u8, b.tasks.items[0].node_id, "final_verify")).toBe(true);

            const final_src = ws.readFile(tenant, "src/rate_limiter.cp")?;
            expect(std.mem.indexOf(u8, final_src, "burst_limit: u64") != null).toBe(true);
            expect(std.mem.indexOf(u8, final_src, "if (lim.window_ms == 0) { return false; }") != null).toBe(true);

            let cs = ws.exportChangeset(alloc, tenant)?;
            defer cs.deinit(alloc);
            expect_eq(cs.len(), 2);

            const u_ver = recordStepCost(&ledger, tenant, "verifier", "claude-sonnet-4", 2_000, 1_000, 400, 108)?;
            orch.submitOutput(tenant, run_id, "final_verify", "All checks passed across 2 modified files", u_ver, 5_100)?;

            const u_ver_rev = recordStepCost(&ledger, tenant, "reviewer", "claude-sonnet-4", 600, 200, 150, 109)?;
            const st = orch.submitCritique(tenant, run_id, "final_verify", .Approve, "Ready to ship", 10_000, u_ver_rev, 5_200)?;
            expect(st == .Verified).toBe(true);
        }

        // Verify DAG completion & exact parity with UsageLedger rollup
        const prog = orch.getProgress(tenant, run_id)?;
        expect(prog.status == .Completed).toBe(true);
        expect_eq(prog.verified_nodes, 4);
        expect_eq(prog.completion_bps, 10_000);
        expect_eq(prog.steps_used, 10);

        const rollup = ledger.rollupTenant(tenant, 0, 1_000);
        expect_eq(rollup.total_requests, 10);
        const ledger_total_tokens = rollup.total_input_tokens + rollup.total_cached_tokens + rollup.total_output_tokens;
        expect_eq(prog.tokens_used, ledger_total_tokens);
        expect_eq(prog.cost_micros, rollup.total_cost_micro_usd);
        expect(rollup.total_cost_micro_usd > 0).toBe(true);
    }

    expect(gpa.deinit() == .ok).toBe(true);
});

test("2. Full-Stack E2E — Hot/Warm/Cold hibernation (HRN1 + CWK1 -> AMS1) & cross-instance resume", () => {
    let gpa: std.heap.DebugAllocator(.{}) = .{};
    const alloc = gpa.allocator();

    {
        const tenant = "tenant-longrun";
        const run_id = "run-hibernation-42";

        let cold_frames_holder: std.ArrayListUnmanaged([]u8) = .empty;
        defer {
            let i: usize = 0;
            while (i < cold_frames_holder.items.len) {
                alloc.free(cold_frames_holder.items[i]);
                i += 1;
            }
            cold_frames_holder.deinit(alloc);
        }

        let expected_hrn_raw: usize = 0;
        let expected_cwk_raw: usize = 0;
        let expected_steps_mid: u64 = 0;

        // ---- Instance A: Execute half the DAG, snapshot HRN1 + CWK1, demote Hot -> Warm -> Cold ----
        {
            let orch1 = HarnessOrchestrator.init(alloc);
            defer orch1.deinit();

            let ws1 = CodeWorkspaceHub.init(alloc);
            defer ws1.deinit();

            let pool1 = TieredMemoryPool.initWithConfig(alloc, PoolConfig {
                hot_budget_bytes: 2 * 1024 * 1024,
                warm_budget_bytes: 4 * 1024 * 1024,
                hot_idle_ttl_ms: 10_000,
                warm_idle_ttl_ms: 60_000,
                zstd_level: 3,
                cold_zstd_level: 6,
            })?;
            defer pool1.deinit();

            // Build realistic multi-file workspace so compression ratios are meaningful
            let big_mod: std.ArrayListUnmanaged(u8) = .empty;
            defer big_mod.deinit(alloc);
            let k: usize = 0;
            while (k < 24) {
                const fn_code = std.fmt.allocPrint(
                    alloc,
                    "pub fn pipelineStage{d}(input: u64): u64 {{ return (input * {d}) + 42; }}\n",
                    .{ k, k + 1 },
                ) catch return error.OutOfMemory;
                defer alloc.free(fn_code);
                big_mod.appendSlice(alloc, fn_code) catch return error.OutOfMemory;
                k += 1;
            }
            * = ws1.writeFile(tenant, "src/pipeline.cp", big_mod.items, 1_000)?;
            * = ws1.writeFile(
                tenant,
                "src/config.cp",
                "pub const MAX_BATCH: usize = 128;\npub const ENABLE_AUDIT: bool = true;\n",
                1_005,
            )?;

            orch1.createRun(
                tenant,
                run_id,
                "Multi-stage distributed compiler pipeline refactoring with hibernation",
                RunBudget {
                    max_steps: 30,
                    max_tokens: 500_000,
                    max_cost_micros: 10_000_000,
                },
                1_010,
            )?;

            const dep_plan: [1][]const u8 = ["plan"];
            const dep_impl: [1][]const u8 = ["impl_core"];
            const dep_tests: [2][]const u8 = [ "impl_core", "impl_tests" ];

            orch1.addNode(tenant, run_id, TaskNodeSpec {
                node_id: "plan",
                role: "architect",
                prompt: "Outline 24-stage pipeline optimization plan and test invariants",
            }, 1_011)?;
            orch1.addNode(tenant, run_id, TaskNodeSpec {
                node_id: "impl_core",
                role: "coder",
                prompt: "Implement core pipeline stages in src/pipeline.cp",
                deps: &dep_plan,
            }, 1_012)?;
            orch1.addNode(tenant, run_id, TaskNodeSpec {
                node_id: "impl_tests",
                role: "tester",
                prompt: "Add unit tests in src/pipeline_test.cp verifying stage invariants",
                deps: &dep_impl,
            }, 1_013)?;
            orch1.addNode(tenant, run_id, TaskNodeSpec {
                node_id: "release_gate",
                role: "verifier",
                prompt: "Final release gate verification across code and tests",
                deps: &dep_tests,
            }, 1_014)?;

            // Complete `plan`
            {
                let b = orch1.claimReadyTasks(alloc, tenant, run_id, 2, 2_000)?;
                defer b.deinit(alloc);
                expect_eq(b.len(), 1);
                orch1.submitOutput(
                    tenant,
                    run_id,
                    "plan",
                    "Architecture plan: 24 deterministic stages, zero-copy buffer handoff, strict RAII verification.",
                    UsageDelta { steps: 1, tokens: 3_500, cost_micros: 21_000 },
                    2_100,
                )?;
                const st = orch1.submitCritique(
                    tenant,
                    run_id,
                    "plan",
                    .Approve,
                    "Plan verified against memory & latency SLOs",
                    9_700,
                    UsageDelta { steps: 1, tokens: 1_200, cost_micros: 7_200 },
                    2_200,
                )?;
                expect(st == .Verified).toBe(true);
            }

            // Complete `impl_core`
            {
                let b = orch1.claimReadyTasks(alloc, tenant, run_id, 2, 3_000)?;
                defer b.deinit(alloc);
                expect_eq(b.len(), 1);
                expect(std.mem.eql(u8, b.tasks.items[0].node_id, "impl_core")).toBe(true);

                orch1.submitOutput(
                    tenant,
                    run_id,
                    "impl_core",
                    "Implemented 24 pipeline stages in src/pipeline.cp with deterministic arithmetic.",
                    UsageDelta { steps: 1, tokens: 6_400, cost_micros: 42_000 },
                    3_100,
                )?;
                const st = orch1.submitCritique(
                    tenant,
                    run_id,
                    "impl_core",
                    .Approve,
                    "Core implementation verified",
                    9_800,
                    UsageDelta { steps: 1, tokens: 1_500, cost_micros: 9_000 },
                    3_200,
                )?;
                expect(st == .Verified).toBe(true);
            }

            const mid_prog = orch1.getProgress(tenant, run_id)?;
            expect_eq(mid_prog.verified_nodes, 2);
            expect_eq(mid_prog.pending_nodes, 2);
            expected_steps_mid = mid_prog.steps_used;

            // Export "HRN1" DAG checkpoint & "CWK1" workspace snapshot
            let hrn_arch = orch1.checkpointRun(alloc, tenant, run_id)?;
            defer hrn_arch.deinit(alloc);
            expect(std.mem.eql(u8, hrn_arch.bytes[0..4], HRN_MAGIC)).toBe(true);
            const hrn_hdr = inspectCheckpointHeader(hrn_arch.bytes)?;
            expect_eq(hrn_hdr.raw_size as usize, hrn_arch.raw_size);
            expected_hrn_raw = hrn_arch.raw_size;

            let cwk_snap = ws1.snapshotTenant(alloc, tenant)?;
            defer cwk_snap.deinit(alloc);
            expect(cwk_snap.compressed.len > 0 && cwk_snap.compressed.len < cwk_snap.raw_bytes).toBe(true);
            expect_eq(cwk_snap.file_count, 2);
            expected_cwk_raw = cwk_snap.raw_bytes;

            // Store both checkpoints into TieredMemoryPool (lands in Hot tier)
            * = pool1.put(tenant, "checkpoint:dag:hrn1", hrn_arch.bytes, 10_000, .High)?;
            * = pool1.put(tenant, "checkpoint:ws:cwk1", cwk_snap.compressed, 10_000, .High)?;
            expect(pool1.peekTier(tenant, "checkpoint:dag:hrn1").? == .Hot).toBe(true);
            expect(pool1.peekTier(tenant, "checkpoint:ws:cwk1").? == .Hot).toBe(true);

            // Advance clock past hot_idle_ttl_ms (10_000ms) -> Hot -> Warm
            const rep_warm = pool1.tick(25_000)?;
            expect_eq(rep_warm.demoted_hot_to_warm, 2);
            expect_eq(rep_warm.evicted_warm_to_cold, 0);
            expect(pool1.peekTier(tenant, "checkpoint:dag:hrn1").? == .Warm).toBe(true);
            expect(pool1.peekTier(tenant, "checkpoint:ws:cwk1").? == .Warm).toBe(true);

            // Advance clock past warm_idle_ttl_ms (60_000ms) -> Warm -> Cold ("AMS1")
            const rep_cold = pool1.tick(100_000)?;
            expect_eq(rep_cold.evicted_warm_to_cold, 2);
            expect_eq(pool1.pendingColdFrameCount(tenant), 2);
            expect(pool1.exists(tenant, "checkpoint:dag:hrn1")).toBe(false);
            expect(pool1.exists(tenant, "checkpoint:ws:cwk1")).toBe(false);

            let cold_batch = pool1.exportColdFrames(alloc, tenant)?;
            defer cold_batch.deinit(alloc);
            expect_eq(cold_batch.len(), 2);

            let fi: usize = 0;
            while (fi < cold_batch.frames.items.len) {
                const fr = &cold_batch.frames.items[fi];
                expect(std.mem.eql(u8, fr.frame_bytes[0..4], AMS_MAGIC)).toBe(true);
                const ams_hdr = inspectColdFrameHeader(fr.frame_bytes)?;
                expect(std.mem.eql(u8, ams_hdr.tenant_id, tenant)).toBe(true);

                const cloned = alloc.dupe(u8, fr.frame_bytes) catch return error.OutOfMemory;
                cold_frames_holder.append(alloc, cloned) catch {
                    alloc.free(cloned);
                    return error.OutOfMemory;
                };
                fi += 1;
            }

            std.debug.print(
                "\n[E2E Compression] HRN1: {d}B -> {d}B ({d:.2}x) | CWK1: {d}B -> {d}B ({d:.2}x) | AMS1 batch: {d}B -> {d}B\n",
                .{
                    hrn_arch.raw_size,
                    hrn_arch.bytes.len,
                    hrn_arch.compression_ratio,
                    cwk_snap.raw_bytes,
                    cwk_snap.compressed.len,
                    cwk_snap.compressionRatio(),
                    cold_batch.totalRawBytes(),
                    cold_batch.totalFrameBytes(),
                },
            );
        }

        // ---- Instance B: Completely fresh Pool + Orchestrator + WorkspaceHub transparently wakes & finishes ----
        {
            let pool2 = TieredMemoryPool.init(alloc);
            defer pool2.deinit();

            let orch2 = HarnessOrchestrator.init(alloc);
            defer orch2.deinit();

            let ws2 = CodeWorkspaceHub.init(alloc);
            defer ws2.deinit();

            // Cross-tenant cold hydration must be rejected
            const bad_hydrate = pool2.hydrateColdFrameForTenant(alloc, "tenant-attacker", cold_frames_holder.items[0], 200_000);
            expect(bad_hydrate == MemorySyncError.TenantMismatch).toBe(true);

            // Hydrate both "AMS1" cold frames into fresh pool2
            let hi: usize = 0;
            while (hi < cold_frames_holder.items.len) {
                let sum = pool2.hydrateColdFrameForTenant(alloc, tenant, cold_frames_holder.items[hi], 200_000)?;
                defer sum.deinit(alloc);
                expect(std.mem.eql(u8, sum.tenant_id, tenant)).toBe(true);
                hi += 1;
            }

            expect(pool2.peekTier(tenant, "checkpoint:dag:hrn1").? == .Hot).toBe(true);
            expect(pool2.peekTier(tenant, "checkpoint:ws:cwk1").? == .Hot).toBe(true);

            // Restore DAG into fresh orch2 & workspace into fresh ws2
            {
                let hrn_hit = pool2.get(alloc, tenant, "checkpoint:dag:hrn1", 200_100)?;
                defer hrn_hit.deinit(alloc);
                orch2.resumeRun(tenant, hrn_hit.payload, 200_200)?;

                let cwk_hit = pool2.get(alloc, tenant, "checkpoint:ws:cwk1", 200_150)?;
                defer cwk_hit.deinit(alloc);
                const rsum = ws2.restoreTenant(cwk_hit.payload)?;
                expect_eq(rsum.file_count, 2);
                expect(rsum.total_bytes > 0 && expected_cwk_raw > 0).toBe(true);
            }

            expect(expected_hrn_raw > 0).toBe(true);
            const resumed_prog = orch2.getProgress(tenant, run_id)?;
            expect(resumed_prog.status == .Active).toBe(true);
            expect_eq(resumed_prog.verified_nodes, 2);
            expect_eq(resumed_prog.steps_used, expected_steps_mid);

            // Verify restored workspace file content is lossless
            const restored_pipe = ws2.readFile(tenant, "src/pipeline.cp")?;
            expect(std.mem.indexOf(u8, restored_pipe, "pipelineStage23") != null).toBe(true);

            // Run remaining node 3: `impl_tests`
            {
                let b = orch2.claimReadyTasks(alloc, tenant, run_id, 2, 201_000)?;
                defer b.deinit(alloc);
                expect_eq(b.len(), 1);
                expect(std.mem.eql(u8, b.tasks.items[0].node_id, "impl_tests")).toBe(true);

                * = ws2.writeFile(
                    tenant,
                    "src/pipeline_test.cp",
                    "pub fn verifyAllStages(): bool { return true; }\n",
                    201_100,
                )?;
                orch2.submitOutput(
                    tenant,
                    run_id,
                    "impl_tests",
                    "Added src/pipeline_test.cp covering all 24 stages",
                    UsageDelta { steps: 1, tokens: 2_800, cost_micros: 16_000 },
                    201_200,
                )?;
                const st = orch2.submitCritique(
                    tenant,
                    run_id,
                    "impl_tests",
                    .Approve,
                    "Tests green",
                    9_900,
                    UsageDelta { steps: 1, tokens: 900, cost_micros: 5_000 },
                    201_300,
                )?;
                expect(st == .Verified).toBe(true);
            }

            // Run remaining node 4: `release_gate`
            {
                let b = orch2.claimReadyTasks(alloc, tenant, run_id, 2, 202_000)?;
                defer b.deinit(alloc);
                expect_eq(b.len(), 1);
                expect(std.mem.eql(u8, b.tasks.items[0].node_id, "release_gate")).toBe(true);

                expect(ws2.fileExists(tenant, "src/pipeline_test.cp")).toBe(true);
                orch2.submitOutput(
                    tenant,
                    run_id,
                    "release_gate",
                    "Cross-instance resumed pipeline verified end-to-end",
                    UsageDelta { steps: 1, tokens: 1_400, cost_micros: 8_000 },
                    202_100,
                )?;
                const st = orch2.submitCritique(
                    tenant,
                    run_id,
                    "release_gate",
                    .Approve,
                    "Approved for release",
                    10_000,
                    UsageDelta { steps: 1, tokens: 600, cost_micros: 3_500 },
                    202_200,
                )?;
                expect(st == .Verified).toBe(true);
            }

            const final_prog = orch2.getProgress(tenant, run_id)?;
            expect(final_prog.status == .Completed).toBe(true);
            expect_eq(final_prog.verified_nodes, 4);
            expect_eq(final_prog.completion_bps, 10_000);
            expect_eq(final_prog.steps_used, expected_steps_mid + 4);
        }
    }

    expect(gpa.deinit() == .ok).toBe(true);
});

test("3. Full-Stack E2E — Hard Budget Breaker, HITL escalation & strict multi-tenant isolation", () => {
    let gpa: std.heap.DebugAllocator(.{}) = .{};
    const alloc = gpa.allocator();

    {
        let orch = HarnessOrchestrator.init(alloc);
        defer orch.deinit();

        let ws = CodeWorkspaceHub.init(alloc);
        defer ws.deinit();

        let pool = TieredMemoryPool.init(alloc);
        defer pool.deinit();

        let ledger = UsageLedger.init(alloc);
        defer ledger.deinit();

        const tenant_a = "tenant-a";
        const tenant_b = "tenant-b";
        const shared_run_id = "run-shared-name";

        // Both tenants use the exact same run_id and overlapping node names to prove zero cross-talk
        orch.createRun(
            tenant_a,
            shared_run_id,
            "Tenant A guarded migration with tight budget and HITL gate",
            RunBudget {
                max_steps: 4,
                max_tokens: 8_000,
                max_cost_micros: 40_000,
            },
            1_000,
        )?;
        orch.createRun(
            tenant_b,
            shared_run_id,
            "Tenant B independent high-throughput feature rollout",
            RunBudget {
                max_steps: 20,
                max_tokens: 200_000,
                max_cost_micros: 2_000_000,
            },
            1_000,
        )?;

        const dep_s1: [1][]const u8 = ["step1"];
        const dep_s2: [1][]const u8 = ["step2"];

        // Tenant A DAG: step1 -> step2 (max_revisions = 1) -> step3
        orch.addNode(tenant_a, shared_run_id, TaskNodeSpec {
            node_id: "step1",
            role: "planner",
            prompt: "Tenant A step 1",
        }, 1_010)?;
        orch.addNode(tenant_a, shared_run_id, TaskNodeSpec {
            node_id: "step2",
            role: "coder",
            prompt: "Tenant A critical patch requiring strict review",
            deps: &dep_s1,
            max_revisions: 1,
        }, 1_011)?;
        orch.addNode(tenant_a, shared_run_id, TaskNodeSpec {
            node_id: "step3",
            role: "verifier",
            prompt: "Tenant A final sign-off",
            deps: &dep_s2,
        }, 1_012)?;

        // Tenant B DAG: step1 -> step2 (different topology, no step3)
        orch.addNode(tenant_b, shared_run_id, TaskNodeSpec {
            node_id: "step1",
            role: "planner",
            prompt: "Tenant B step 1",
        }, 1_013)?;
        orch.addNode(tenant_b, shared_run_id, TaskNodeSpec {
            node_id: "step2",
            role: "coder",
            prompt: "Tenant B step 2",
            deps: &dep_s1,
        }, 1_014)?;

        * = ws.writeFile(tenant_a, "src/app.cp", "pub const TENANT = \"A\";\n", 1_020)?;
        * = ws.writeFile(tenant_b, "src/app.cp", "pub const TENANT = \"B\";\n", 1_020)?;
        * = pool.put(tenant_a, "session:state", "tenant-a-secret-context", 1_030, .Normal)?;
        * = pool.put(tenant_b, "session:state", "tenant-b-secret-context", 1_030, .Normal)?;

        // Tenant A completes step1 cleanly
        {
            let b = orch.claimReadyTasks(alloc, tenant_a, shared_run_id, 2, 2_000)?;
            defer b.deinit(alloc);
            expect_eq(b.len(), 1);
            orch.submitOutput(
                tenant_a,
                shared_run_id,
                "step1",
                "tenant-a-step1-artifact-preserved",
                UsageDelta { steps: 1, tokens: 2_000, cost_micros: 15_000 },
                2_100,
            )?;
            const st = orch.submitCritique(
                tenant_a,
                shared_run_id,
                "step1",
                .Approve,
                "Step 1 OK",
                9_500,
                UsageDelta { steps: 1, tokens: 1_000, cost_micros: 8_000 },
                2_200,
            )?;
            expect(st == .Verified).toBe(true);
            * = ledger.recordUsageWithCost(tenant_a, "agent-a", "claude-sonnet-4", 2_500, 0, 500, 23_000, 200)?;
        }

        // Tenant A claims step2, then breaches hard cost budget -> BudgetExceeded & BudgetHalted
        {
            let b = orch.claimReadyTasks(alloc, tenant_a, shared_run_id, 2, 3_000)?;
            defer b.deinit(alloc);
            expect_eq(b.len(), 1);
            expect(std.mem.eql(u8, b.tasks.items[0].node_id, "step2")).toBe(true);

            const breach = orch.submitOutput(
                tenant_a,
                shared_run_id,
                "step2",
                "over-budget-draft",
                UsageDelta { steps: 1, tokens: 4_000, cost_micros: 25_000 }, // 23k + 25k = 48k > 40k
                3_100,
            );
            expect(breach == HarnessError.BudgetExceeded).toBe(true);

            const prog_halted = orch.getProgress(tenant_a, shared_run_id)?;
            expect(prog_halted.status == .BudgetHalted).toBe(true);
            expect_eq(prog_halted.verified_nodes, 1);

            // Verify completed step1 artifact is fully preserved while step2 reverted to Pending
            let snap1 = orch.getNodeSnapshot(alloc, tenant_a, shared_run_id, "step1")?;
            defer snap1.deinit(alloc);
            expect(snap1.status == .Verified).toBe(true);
            expect(std.mem.eql(u8, snap1.output, "tenant-a-step1-artifact-preserved")).toBe(true);

            let snap2 = orch.getNodeSnapshot(alloc, tenant_a, shared_run_id, "step2")?;
            defer snap2.deinit(alloc);
            expect(snap2.status == .Pending).toBe(true);
        }

        // While Tenant A is BudgetHalted, Tenant B runs independently to Completed with zero interference
        {
            let b1 = orch.claimReadyTasks(alloc, tenant_b, shared_run_id, 2, 3_500)?;
            defer b1.deinit(alloc);
            expect_eq(b1.len(), 1);
            orch.submitOutput(
                tenant_b,
                shared_run_id,
                "step1",
                "tenant-b-plan-done",
                UsageDelta { steps: 1, tokens: 2_000, cost_micros: 12_000 },
                3_600,
            )?;
            * = orch.submitCritique(
                tenant_b,
                shared_run_id,
                "step1",
                .Approve,
                "B1 OK",
                9_800,
                UsageDelta { steps: 1, tokens: 500, cost_micros: 3_000 },
                3_700,
            )?;

            let b2 = orch.claimReadyTasks(alloc, tenant_b, shared_run_id, 2, 3_800)?;
            defer b2.deinit(alloc);
            expect_eq(b2.len(), 1);
            expect(std.mem.eql(u8, b2.tasks.items[0].node_id, "step2")).toBe(true);

            * = ws.writeFile(tenant_b, "src/app.cp", "pub const TENANT = \"B-v2\";\n", 3_850)?;
            orch.submitOutput(
                tenant_b,
                shared_run_id,
                "step2",
                "tenant-b-impl-done",
                UsageDelta { steps: 1, tokens: 3_000, cost_micros: 18_000 },
                3_900,
            )?;
            * = orch.submitCritique(
                tenant_b,
                shared_run_id,
                "step2",
                .Approve,
                "B2 OK",
                9_900,
                UsageDelta { steps: 1, tokens: 600, cost_micros: 3_600 },
                4_000,
            )?;
            * = ledger.recordUsageWithCost(tenant_b, "agent-b", "claude-sonnet-4", 5_000, 0, 1_100, 36_600, 201)?;

            const prog_b = orch.getProgress(tenant_b, shared_run_id)?;
            expect(prog_b.status == .Completed).toBe(true);
            expect_eq(prog_b.verified_nodes, 2);
            expect_eq(prog_b.completion_bps, 10_000);

            // Cross-tenant isolation checks across Orchestrator, Workspace, MemoryPool & Ledger
            const cross_node = orch.getNodeSnapshot(alloc, tenant_b, shared_run_id, "step3");
            expect(cross_node == HarnessError.NodeNotFound).toBe(true);
            expect(std.mem.eql(u8, ws.readFile(tenant_a, "src/app.cp")?, "pub const TENANT = \"A\";\n")).toBe(true);
            expect(std.mem.eql(u8, ws.readFile(tenant_b, "src/app.cp")?, "pub const TENANT = \"B-v2\";\n")).toBe(true);

            let mem_a = pool.get(alloc, tenant_a, "session:state", 4_050)?;
            defer mem_a.deinit(alloc);
            let mem_b = pool.get(alloc, tenant_b, "session:state", 4_050)?;
            defer mem_b.deinit(alloc);
            expect(std.mem.eql(u8, mem_a.payload, "tenant-a-secret-context")).toBe(true);
            expect(std.mem.eql(u8, mem_b.payload, "tenant-b-secret-context")).toBe(true);
        }

        // Expand Tenant A's budget -> automatically transitions BudgetHalted -> Active
        const resumed_status = orch.expandBudget(tenant_a, shared_run_id, 20, 100_000, 500_000, 5_000)?;
        expect(resumed_status == .Active).toBe(true);

        // Tenant A exceeds max_revisions (1) on step2 -> auto-escalates to NeedsHuman (HITL)
        {
            // Attempt 1 (revision 0 -> Revise -> revision 1, Pending)
            let b1 = orch.claimReadyTasks(alloc, tenant_a, shared_run_id, 2, 5_100)?;
            defer b1.deinit(alloc);
            expect_eq(b1.len(), 1);
            orch.submitOutput(
                tenant_a,
                shared_run_id,
                "step2",
                "draft-rev-0",
                UsageDelta { steps: 1, tokens: 1_500, cost_micros: 9_000 },
                5_200,
            )?;
            const st1 = orch.submitCritique(
                tenant_a,
                shared_run_id,
                "step2",
                .Revise,
                "Revision 1 needed: handle null pointer",
                4_500,
                UsageDelta { steps: 1, tokens: 800, cost_micros: 4_800 },
                5_300,
            )?;
            expect(st1 == .Pending).toBe(true);

            // Attempt 2 (revision 1 -> Revise -> revision 2 > max_revisions(1) -> NeedsHuman)
            let b2 = orch.claimReadyTasks(alloc, tenant_a, shared_run_id, 2, 5_400)?;
            defer b2.deinit(alloc);
            expect_eq(b2.len(), 1);
            orch.submitOutput(
                tenant_a,
                shared_run_id,
                "step2",
                "draft-rev-1",
                UsageDelta { steps: 1, tokens: 1_500, cost_micros: 9_000 },
                5_500,
            )?;
            const st2 = orch.submitCritique(
                tenant_a,
                shared_run_id,
                "step2",
                .Revise,
                "Still failing edge case; escalate to human engineer",
                4_800,
                UsageDelta { steps: 1, tokens: 800, cost_micros: 4_800 },
                5_600,
            )?;
            expect(st2 == .NeedsHuman).toBe(true);

            const prog_hitl = orch.getProgress(tenant_a, shared_run_id)?;
            expect(prog_hitl.status == .NeedsHuman).toBe(true);
            expect_eq(prog_hitl.needs_human_nodes, 1);

            // Autonomous claim must fail while Run is in NeedsHuman state
            const blocked_claim = orch.claimReadyTasks(alloc, tenant_a, shared_run_id, 2, 5_650);
            expect(blocked_claim == HarnessError.RunNotActive).toBe(true);
        }

        // Human operator resolves HITL escalation via `resolveHumanIntervention` -> unlocks step3
        {
            const hitl_res = orch.resolveHumanIntervention(
                tenant_a,
                shared_run_id,
                "step2",
                .Approve,
                "Human engineer applied verified hotfix",
                "human-verified-step2-patch",
                6_000,
            )?;
            expect(hitl_res == .Verified).toBe(true);

            let snap2 = orch.getNodeSnapshot(alloc, tenant_a, shared_run_id, "step2")?;
            defer snap2.deinit(alloc);
            expect(std.mem.eql(u8, snap2.output, "human-verified-step2-patch")).toBe(true);

            // Complete final node `step3` for Tenant A
            let b3 = orch.claimReadyTasks(alloc, tenant_a, shared_run_id, 2, 6_100)?;
            defer b3.deinit(alloc);
            expect_eq(b3.len(), 1);
            expect(std.mem.eql(u8, b3.tasks.items[0].node_id, "step3")).toBe(true);

            orch.submitOutput(
                tenant_a,
                shared_run_id,
                "step3",
                "tenant-a-final-verified",
                UsageDelta { steps: 1, tokens: 1_000, cost_micros: 6_000 },
                6_200,
            )?;
            const st3 = orch.submitCritique(
                tenant_a,
                shared_run_id,
                "step3",
                .Approve,
                "Tenant A run complete",
                10_000,
                UsageDelta { steps: 1, tokens: 500, cost_micros: 3_000 },
                6_300,
            )?;
            expect(st3 == .Verified).toBe(true);
        }

        // Verify both tenants completed cleanly with isolated ledgers
        const final_a = orch.getProgress(tenant_a, shared_run_id)?;
        const final_b = orch.getProgress(tenant_b, shared_run_id)?;
        expect(final_a.status == .Completed).toBe(true);
        expect_eq(final_a.verified_nodes, 3);
        expect(final_b.status == .Completed).toBe(true);
        expect_eq(final_b.verified_nodes, 2);

        const roll_a = ledger.rollupTenant(tenant_a, 0, 1_000);
        const roll_b = ledger.rollupTenant(tenant_b, 0, 1_000);
        expect_eq(roll_a.total_cost_micro_usd, 23_000);
        expect_eq(roll_b.total_cost_micro_usd, 36_600);
    }

    expect(gpa.deinit() == .ok).toBe(true);
});
