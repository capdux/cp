// End-to-end test suite for @cap/harness-orchestrator
// Covers 5 deep scenarios with `std.heap.DebugAllocator(.{})` zero-leak verification:
//   1. Multi-stage DAG topology, MissingDependency/SelfDependency/CycleDetected validation &
//      priority-ordered parallel Fan-Out dispatch + failTask retry recovery
//   2. Critique & Verify loop (`Revise` feedback injection + `max_revisions` auto-escalation to
//      `NeedsHuman` HITL + `resolveHumanIntervention` & `Reject` downstream cascade cancellation)
//   3. Strict multi-tenant isolation (`tenant_id` namespacing, cross-tenant lookup isolation,
//      `cancelRun` preserving Verified outputs, and `deleteTenant` cleanup)
//   4. Hard Step / Token / Cost budget breaker (`BudgetExceeded` -> `BudgetHalted`, completed
//      outputs preserved, and `expandBudget` seamless continuation)
//   5. RFC 8878 Zstd ("HRN1") self-verifying checkpoint archive: corruption/tenant-mismatch
//      rejection, cross-instance lossless resume of remaining DAG nodes, and real Zstd ratio report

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

test("1. @cap/harness-orchestrator — DAG topology, cycle detection, parallel Fan-Out & retry", () => {
    let gpa: std.heap.DebugAllocator(.{}) = .{};
    const alloc = gpa.allocator();

    {
        let orch = HarnessOrchestrator.init(alloc);
        defer orch.deinit();

        orch.createRun(
            "tenant-alpha",
            "run-research-01",
            "Long-horizon market & architecture synthesis",
            RunBudget {
                max_steps: 50,
                max_tokens: 500_000,
                max_cost_micros: 10_000_000,
            },
            1_000,
        )?;

        // Unknown dependency rejected
        const bad_deps: [1][]const u8 = ["does_not_exist"];
        const missing_res = orch.addNode(
            "tenant-alpha",
            "run-research-01",
            TaskNodeSpec {
                node_id: "orphan",
                role: "researcher",
                prompt: "Should fail",
                deps: &bad_deps,
            },
            1_001,
        );
        expect(missing_res == HarnessError.MissingDependency).toBe(true);

        // Self-dependency rejected
        const self_deps: [1][]const u8 = ["self_loop"];
        const self_res = orch.addNode(
            "tenant-alpha",
            "run-research-01",
            TaskNodeSpec {
                node_id: "self_loop",
                role: "researcher",
                prompt: "Should fail",
                deps: &self_deps,
            },
            1_002,
        );
        expect(self_res == HarnessError.SelfDependency).toBe(true);

        // Build diamond DAG:
        //   plan -> [web_a (prio 10), web_b (prio 30), web_c (prio 20)] -> synthesize
        const plan_dep: [1][]const u8 = ["plan"];
        const all_web_deps: [3][]const u8 = [ "web_a", "web_b", "web_c" ];
        orch.addNode(
            "tenant-alpha",
            "run-research-01",
            TaskNodeSpec {
                node_id: "plan",
                role: "planner",
                prompt: "Decompose research plan",
                max_retries: 1,
            },
            1_010,
        )?;
        orch.addNode(
            "tenant-alpha",
            "run-research-01",
            TaskNodeSpec {
                node_id: "web_a",
                role: "researcher",
                prompt: "Survey Paper A",
                deps: &plan_dep,
                priority: 10,
            },
            1_011,
        )?;
        orch.addNode(
            "tenant-alpha",
            "run-research-01",
            TaskNodeSpec {
                node_id: "web_b",
                role: "researcher",
                prompt: "Survey Paper B",
                deps: &plan_dep,
                priority: 30,
            },
            1_012,
        )?;
        orch.addNode(
            "tenant-alpha",
            "run-research-01",
            TaskNodeSpec {
                node_id: "web_c",
                role: "researcher",
                prompt: "Survey Paper C",
                deps: &plan_dep,
                priority: 20,
            },
            1_013,
        )?;
        orch.addNode(
            "tenant-alpha",
            "run-research-01",
            TaskNodeSpec {
                node_id: "synthesize",
                role: "writer",
                prompt: "Synthesize final report",
                deps: &all_web_deps,
            },
            1_014,
        )?;

        // Attempting to add back-edge plan -> synthesize must detect cycle
        const cyc_res = orch.addDependency(
            "tenant-alpha",
            "run-research-01",
            "plan",
            "synthesize",
            1_015,
        );
        expect(cyc_res == HarnessError.CycleDetected).toBe(true);

        // Claim first ready task: only `plan` is ready
        let b1 = orch.claimReadyTasks(alloc, "tenant-alpha", "run-research-01", 4, 1_100)?;
        defer b1.deinit(alloc);
        expect_eq(b1.len(), 1);
        expect(std.mem.eql(u8, b1.tasks.items[0].node_id, "plan")).toBe(true);

        // Simulate transient worker failure -> automatic retry returns to Pending
        const fail_st = orch.failTask(
            "tenant-alpha",
            "run-research-01",
            "plan",
            "upstream timeout",
            UsageDelta { steps: 1, tokens: 500, cost_micros: 1_000 },
            1_150,
        )?;
        expect(fail_st == .Pending).toBe(true);

        // Re-claim `plan` (retries == 1), submit & approve
        let b1_retry = orch.claimReadyTasks(alloc, "tenant-alpha", "run-research-01", 4, 1_200)?;
        defer b1_retry.deinit(alloc);
        expect_eq(b1_retry.len(), 1);
        expect_eq(b1_retry.tasks.items[0].retries, 1);
        expect(std.mem.eql(u8, b1_retry.tasks.items[0].last_feedback, "upstream timeout")).toBe(true);

        orch.submitOutput(
            "tenant-alpha",
            "run-research-01",
            "plan",
            "Plan v1: 3 parallel tracks",
            UsageDelta { steps: 1, tokens: 1_200, cost_micros: 2_500 },
            1_300,
        )?;
        const plan_st = orch.submitCritique(
            "tenant-alpha",
            "run-research-01",
            "plan",
            .Approve,
            "Solid decomposition",
            9_500,
            UsageDelta { steps: 1, tokens: 300, cost_micros: 600 },
            1_350,
        )?;
        expect(plan_st == .Verified).toBe(true);

        // Parallel Fan-Out with max_parallel=2 -> picks highest priorities: web_b (30), web_c (20)
        let b2 = orch.claimReadyTasks(alloc, "tenant-alpha", "run-research-01", 2, 1_400)?;
        defer b2.deinit(alloc);
        expect_eq(b2.len(), 2);
        expect(std.mem.eql(u8, b2.tasks.items[0].node_id, "web_b")).toBe(true);
        expect(std.mem.eql(u8, b2.tasks.items[1].node_id, "web_c")).toBe(true);

        // Claim remaining fan-out track: web_a (10)
        let b3 = orch.claimReadyTasks(alloc, "tenant-alpha", "run-research-01", 2, 1_410)?;
        defer b3.deinit(alloc);
        expect_eq(b3.len(), 1);
        expect(std.mem.eql(u8, b3.tasks.items[0].node_id, "web_a")).toBe(true);

        // Complete & verify all 3 parallel tracks
        const tracks: [3][]const u8 = [ "web_b", "web_c", "web_a" ];
        let ti: usize = 0;
        while (ti < tracks.len) {
            orch.submitOutput(
                "tenant-alpha",
                "run-research-01",
                tracks[ti],
                "Verified empirical evidence",
                UsageDelta { steps: 1, tokens: 2_000, cost_micros: 4_000 },
                1_500 + (ti as i64) * 10,
            )?;
            const st = orch.submitCritique(
                "tenant-alpha",
                "run-research-01",
                tracks[ti],
                .Approve,
                "Citations checked",
                9_800,
                UsageDelta { steps: 1, tokens: 400, cost_micros: 800 },
                1_550 + (ti as i64) * 10,
            )?;
            expect(st == .Verified).toBe(true);
            ti += 1;
        }

        // Now `synthesize` is unlocked
        let b4 = orch.claimReadyTasks(alloc, "tenant-alpha", "run-research-01", 4, 1_700)?;
        defer b4.deinit(alloc);
        expect_eq(b4.len(), 1);
        expect(std.mem.eql(u8, b4.tasks.items[0].node_id, "synthesize")).toBe(true);

        orch.submitOutput(
            "tenant-alpha",
            "run-research-01",
            "synthesize",
            "Final Executive Report",
            UsageDelta { steps: 1, tokens: 3_000, cost_micros: 6_000 },
            1_800,
        )?;
        * = orch.submitCritique(
            "tenant-alpha",
            "run-research-01",
            "synthesize",
            .Approve,
            "Ready for publication",
            10_000,
            UsageDelta { steps: 1, tokens: 500, cost_micros: 1_000 },
            1_850,
        )?;

        const prog = orch.getProgress("tenant-alpha", "run-research-01")?;
        expect(prog.status == .Completed).toBe(true);
        expect_eq(prog.total_nodes, 5);
        expect_eq(prog.verified_nodes, 5);
        expect_eq(prog.completion_bps, 10_000);
    }

    expect(gpa.deinit() == .ok).toBe(true);
});

test("2. @cap/harness-orchestrator — Critique Revise loop, max_revisions HITL & Reject cascade", () => {
    let gpa: std.heap.DebugAllocator(.{}) = .{};
    const alloc = gpa.allocator();

    {
        let orch = HarnessOrchestrator.init(alloc);
        defer orch.deinit();

        orch.createRun("tenant-beta", "run-hitl", "Strict legal audit", RunBudget {}, 2_000)?;
        orch.addNode(
            "tenant-beta",
            "run-hitl",
            TaskNodeSpec {
                node_id: "draft",
                role: "drafter",
                prompt: "Draft compliance clause",
                max_revisions: 2,
            },
            2_001,
        )?;
        const draft_dep: [1][]const u8 = ["draft"];
        orch.addNode(
            "tenant-beta",
            "run-hitl",
            TaskNodeSpec {
                node_id: "publish",
                role: "publisher",
                prompt: "Publish clause",
                deps: &draft_dep,
            },
            2_002,
        )?;

        // Revision 0 -> Revise (revision becomes 1, back to Pending)
        let c0 = orch.claimReadyTasks(alloc, "tenant-beta", "run-hitl", 2, 2_100)?;
        defer c0.deinit(alloc);
        expect_eq(c0.len(), 1);
        orch.submitOutput("tenant-beta", "run-hitl", "draft", "Draft v0", UsageDelta {}, 2_110)?;
        const s1 = orch.submitCritique(
            "tenant-beta",
            "run-hitl",
            "draft",
            .Revise,
            "Missing GDPR section",
            5_500,
            UsageDelta {},
            2_120,
        )?;
        expect(s1 == .Pending).toBe(true);

        // Revision 1 -> Revise (revision becomes 2, still <= max_revisions=2 -> Pending)
        let c1 = orch.claimReadyTasks(alloc, "tenant-beta", "run-hitl", 2, 2_200)?;
        defer c1.deinit(alloc);
        expect_eq(c1.len(), 1);
        expect_eq(c1.tasks.items[0].revision, 1);
        expect(std.mem.eql(u8, c1.tasks.items[0].last_feedback, "Missing GDPR section")).toBe(true);
        orch.submitOutput("tenant-beta", "run-hitl", "draft", "Draft v1", UsageDelta {}, 2_210)?;
        const s2 = orch.submitCritique(
            "tenant-beta",
            "run-hitl",
            "draft",
            .Revise,
            "Clarify retention window",
            6_800,
            UsageDelta {},
            2_220,
        )?;
        expect(s2 == .Pending).toBe(true);

        // Revision 2 -> Revise (revision becomes 3 > max_revisions=2 -> auto NeedsHuman!)
        let c2 = orch.claimReadyTasks(alloc, "tenant-beta", "run-hitl", 2, 2_300)?;
        defer c2.deinit(alloc);
        expect_eq(c2.len(), 1);
        expect_eq(c2.tasks.items[0].revision, 2);
        orch.submitOutput("tenant-beta", "run-hitl", "draft", "Draft v2", UsageDelta {}, 2_310)?;
        const s3 = orch.submitCritique(
            "tenant-beta",
            "run-hitl",
            "draft",
            .Revise,
            "Still ambiguous on breach SLA",
            7_100,
            UsageDelta {},
            2_320,
        )?;
        expect(s3 == .NeedsHuman).toBe(true);

        const p_hitl = orch.getProgress("tenant-beta", "run-hitl")?;
        expect(p_hitl.status == .NeedsHuman).toBe(true);
        expect_eq(p_hitl.needs_human_nodes, 1);

        // Human approves with edited output -> unlocks `publish` and returns Run to Active
        const h_st = orch.resolveHumanIntervention(
            "tenant-beta",
            "run-hitl",
            "draft",
            .Approve,
            "Human legal counsel finalized SLA to 72h",
            "Final Human-Approved Clause (72h breach SLA)",
            2_400,
        )?;
        expect(h_st == .Verified).toBe(true);

        let snap = orch.getNodeSnapshot(alloc, "tenant-beta", "run-hitl", "draft")?;
        defer snap.deinit(alloc);
        expect_eq(snap.critique_count, 4);
        expect(std.mem.eql(u8, snap.output, "Final Human-Approved Clause (72h breach SLA)")).toBe(true);

        // Now test Reject cascade on a second run: root -> mid -> leaf
        const root_dep: [1][]const u8 = ["root"];
        const mid_dep: [1][]const u8 = ["mid"];
        orch.createRun("tenant-beta", "run-reject", "Reject cascade test", RunBudget {}, 3_000)?;
        orch.addNode("tenant-beta", "run-reject", TaskNodeSpec { node_id: "root", role: "w", prompt: "r" }, 3_001)?;
        orch.addNode("tenant-beta", "run-reject", TaskNodeSpec { node_id: "mid", role: "w", prompt: "m", deps: &root_dep }, 3_002)?;
        orch.addNode("tenant-beta", "run-reject", TaskNodeSpec { node_id: "leaf", role: "w", prompt: "l", deps: &mid_dep }, 3_003)?;

        let cr = orch.claimReadyTasks(alloc, "tenant-beta", "run-reject", 2, 3_010)?;
        defer cr.deinit(alloc);
        orch.submitOutput("tenant-beta", "run-reject", "root", "Bad artifact", UsageDelta {}, 3_020)?;
        const rej_st = orch.submitCritique(
            "tenant-beta",
            "run-reject",
            "root",
            .Reject,
            "Policy violation",
            0,
            UsageDelta {},
            3_030,
        )?;
        expect(rej_st == .Failed).toBe(true);

        const p_rej = orch.getProgress("tenant-beta", "run-reject")?;
        expect(p_rej.status == .Failed).toBe(true);
        expect_eq(p_rej.failed_nodes, 1);
        expect_eq(p_rej.cancelled_nodes, 2);
    }

    expect(gpa.deinit() == .ok).toBe(true);
});

test("3. @cap/harness-orchestrator — Strict multi-tenant isolation, cancelRun & deleteTenant", () => {
    let gpa: std.heap.DebugAllocator(.{}) = .{};
    const alloc = gpa.allocator();

    {
        let orch = HarnessOrchestrator.init(alloc);
        defer orch.deinit();

        // Two tenants using the exact same run_id & node_id must never collide
        orch.createRun("tenant-a", "shared-run", "Tenant A Goal", RunBudget {}, 4_000)?;
        orch.createRun("tenant-b", "shared-run", "Tenant B Goal", RunBudget {}, 4_000)?;

        const step1_dep: [1][]const u8 = ["step1"];
        orch.addNode("tenant-a", "shared-run", TaskNodeSpec { node_id: "step1", role: "a", prompt: "A1" }, 4_001)?;
        orch.addNode("tenant-a", "shared-run", TaskNodeSpec { node_id: "step2", role: "a", prompt: "A2", deps: &step1_dep }, 4_002)?;
        orch.addNode("tenant-b", "shared-run", TaskNodeSpec { node_id: "step1", role: "b", prompt: "B1" }, 4_003)?;

        // Complete step1 in tenant-a
        let ba = orch.claimReadyTasks(alloc, "tenant-a", "shared-run", 2, 4_010)?;
        defer ba.deinit(alloc);
        orch.submitOutput("tenant-a", "shared-run", "step1", "A1 output", UsageDelta {}, 4_020)?;
        * = orch.submitCritique("tenant-a", "shared-run", "step1", .Approve, "ok", 9_000, UsageDelta {}, 4_030)?;

        // Cancel tenant-a's run: step1 stays Verified, step2 becomes Cancelled
        const cancelled = orch.cancelRun("tenant-a", "shared-run", 4_040)?;
        expect_eq(cancelled, 1);

        const pa = orch.getProgress("tenant-a", "shared-run")?;
        expect(pa.status == .Cancelled).toBe(true);
        expect_eq(pa.verified_nodes, 1);
        expect_eq(pa.cancelled_nodes, 1);

        // Tenant B is completely unaffected
        const pb = orch.getProgress("tenant-b", "shared-run")?;
        expect(pb.status == .Active).toBe(true);
        expect_eq(pb.pending_nodes, 1);
        expect_eq(pb.ready_nodes, 1);

        // Unknown tenant cannot see either run
        const cross = orch.getProgress("tenant-c", "shared-run");
        expect(cross == HarnessError.RunNotFound).toBe(true);

        // Delete tenant-a; tenant-b remains intact
        const removed = orch.deleteTenant("tenant-a")?;
        expect_eq(removed, 1);
        expect_eq(orch.totalRuns(), 1);
        expect(orch.getProgress("tenant-a", "shared-run") == HarnessError.RunNotFound).toBe(true);

        let list_b = orch.listTenantRuns(alloc, "tenant-b")?;
        defer list_b.deinit(alloc);
        expect_eq(list_b.len(), 1);
        expect(std.mem.eql(u8, list_b.run_ids.items[0], "shared-run")).toBe(true);
    }

    expect(gpa.deinit() == .ok).toBe(true);
});

test("4. @cap/harness-orchestrator — Hard Token/Cost budget breaker & seamless budget expansion", () => {
    let gpa: std.heap.DebugAllocator(.{}) = .{};
    const alloc = gpa.allocator();

    {
        let orch = HarnessOrchestrator.init(alloc);
        defer orch.deinit();

        orch.createRun(
            "tenant-fin",
            "run-budget",
            "Cost-capped deep research",
            RunBudget {
                max_steps: 10,
                max_tokens: 5_000,
                max_cost_micros: 10_000,
            },
            5_000,
        )?;
        const n1_dep: [1][]const u8 = ["n1"];
        orch.addNode("tenant-fin", "run-budget", TaskNodeSpec { node_id: "n1", role: "r", prompt: "Step 1" }, 5_001)?;
        orch.addNode("tenant-fin", "run-budget", TaskNodeSpec { node_id: "n2", role: "r", prompt: "Step 2", deps: &n1_dep }, 5_002)?;

        // Complete n1 within budget (tokens=3000, cost=6000)
        let b1 = orch.claimReadyTasks(alloc, "tenant-fin", "run-budget", 1, 5_010)?;
        defer b1.deinit(alloc);
        orch.submitOutput(
            "tenant-fin",
            "run-budget",
            "n1",
            "Preserved n1 output",
            UsageDelta { steps: 1, tokens: 2_500, cost_micros: 5_000 },
            5_020,
        )?;
        * = orch.submitCritique(
            "tenant-fin",
            "run-budget",
            "n1",
            .Approve,
            "Good",
            9_200,
            UsageDelta { steps: 1, tokens: 500, cost_micros: 1_000 },
            5_030,
        )?;

        // Claim n2, then submit output that breaches max_tokens (3000 + 2500 > 5000)
        let b2 = orch.claimReadyTasks(alloc, "tenant-fin", "run-budget", 1, 5_040)?;
        defer b2.deinit(alloc);
        const breach = orch.submitOutput(
            "tenant-fin",
            "run-budget",
            "n2",
            "Too expensive output",
            UsageDelta { steps: 1, tokens: 2_500, cost_micros: 5_000 },
            5_050,
        );
        expect(breach == HarnessError.BudgetExceeded).toBe(true);

        // Run is now BudgetHalted, n1 output is preserved, n2 reverted to Pending
        const p_halted = orch.getProgress("tenant-fin", "run-budget")?;
        expect(p_halted.status == .BudgetHalted).toBe(true);
        expect_eq(p_halted.verified_nodes, 1);
        expect_eq(p_halted.pending_nodes, 1);

        let n1_snap = orch.getNodeSnapshot(alloc, "tenant-fin", "run-budget", "n1")?;
        defer n1_snap.deinit(alloc);
        expect(std.mem.eql(u8, n1_snap.output, "Preserved n1 output")).toBe(true);

        // Cannot claim while BudgetHalted
        const blocked = orch.claimReadyTasks(alloc, "tenant-fin", "run-budget", 1, 5_060);
        expect(blocked == HarnessError.RunNotActive).toBe(true);

        // Expand budget -> Run automatically resumes to Active
        const resumed_st = orch.expandBudget("tenant-fin", "run-budget", 20, 20_000, 50_000, 5_070)?;
        expect(resumed_st == .Active).toBe(true);

        // Re-claim n2 and finish run
        let b3 = orch.claimReadyTasks(alloc, "tenant-fin", "run-budget", 1, 5_080)?;
        defer b3.deinit(alloc);
        expect_eq(b3.len(), 1);
        expect(std.mem.eql(u8, b3.tasks.items[0].node_id, "n2")).toBe(true);

        orch.submitOutput(
            "tenant-fin",
            "run-budget",
            "n2",
            "Completed n2 after budget expansion",
            UsageDelta { steps: 1, tokens: 2_000, cost_micros: 4_000 },
            5_090,
        )?;
        * = orch.submitCritique(
            "tenant-fin",
            "run-budget",
            "n2",
            .Approve,
            "Verified",
            9_900,
            UsageDelta { steps: 1, tokens: 400, cost_micros: 800 },
            5_100,
        )?;

        const p_done = orch.getProgress("tenant-fin", "run-budget")?;
        expect(p_done.status == .Completed).toBe(true);
        expect_eq(p_done.verified_nodes, 2);
    }

    expect(gpa.deinit() == .ok).toBe(true);
});

test("5. @cap/harness-orchestrator — Zstd HRN1 checkpoint, tamper rejection & cross-instance resume", () => {
    let gpa: std.heap.DebugAllocator(.{}) = .{};
    const alloc = gpa.allocator();

    {
        // Build a rich multi-node research run in Instance 1
        let orch1 = HarnessOrchestrator.initWithOptions(alloc, 3, 16 * 1024 * 1024)?;
        defer orch1.deinit();

        orch1.createRun(
            "tenant-zstd",
            "run-long-horizon",
            "Cross-region Capdux distributed runtime architecture deep dive with citations and benchmarks",
            RunBudget {
                max_steps: 200,
                max_tokens: 1_000_000,
                max_cost_micros: 50_000_000,
            },
            10_000,
        )?;

        // Add 12 nodes: 6 completed research tracks + 6 pending downstream synthesis tracks
        let i: usize = 0;
        while (i < 6) {
            const nid = std.fmt.allocPrint(alloc, "research_{d}", .{i}) catch return error.OutOfMemory;
            defer alloc.free(nid);
            const prompt = std.fmt.allocPrint(
                alloc,
                "Analyze Capdux subsystem module_{d}: evaluate RAII memory safety, zero-FFI Zstd compression, multi-tenant DAG scheduling, and critique verification invariants.",
                .{i},
            ) catch return error.OutOfMemory;
            defer alloc.free(prompt);

            orch1.addNode(
                "tenant-zstd",
                "run-long-horizon",
                TaskNodeSpec {
                    node_id: nid,
                    role: "deep_researcher",
                    prompt: prompt,
                    max_revisions: 3,
                    priority: 20,
                },
                10_010 + (i as i64),
            )?;
            i += 1;
        }

        // Add 3 downstream synthesis nodes before running the research wave
        const arch_deps: [3][]const u8 = [ "research_0", "research_1", "research_2" ];
        const bench_deps: [3][]const u8 = [ "research_3", "research_4", "research_5" ];
        const final_deps: [2][]const u8 = [ "synth_arch", "synth_bench" ];
        orch1.addNode(
            "tenant-zstd",
            "run-long-horizon",
            TaskNodeSpec {
                node_id: "synth_arch",
                role: "architect",
                prompt: "Synthesize architecture blueprint from research_0..research_2",
                deps: &arch_deps,
                priority: 10,
            },
            10_020,
        )?;
        orch1.addNode(
            "tenant-zstd",
            "run-long-horizon",
            TaskNodeSpec {
                node_id: "synth_bench",
                role: "benchmarker",
                prompt: "Synthesize performance benchmark report from research_3..research_5",
                deps: &bench_deps,
                priority: 10,
            },
            10_021,
        )?;
        orch1.addNode(
            "tenant-zstd",
            "run-long-horizon",
            TaskNodeSpec {
                node_id: "final_report",
                role: "editor",
                prompt: "Compile final Capdux whitepaper",
                deps: &final_deps,
                priority: 5,
            },
            10_022,
        )?;

        // Complete & verify all 6 research tracks with rich repetitive structured outputs
        let b_res = orch1.claimReadyTasks(alloc, "tenant-zstd", "run-long-horizon", 6, 10_100)?;
        defer b_res.deinit(alloc);
        expect_eq(b_res.len(), 6);

        let j: usize = 0;
        while (j < 6) {
            const nid = std.fmt.allocPrint(alloc, "research_{d}", .{j}) catch return error.OutOfMemory;
            defer alloc.free(nid);
            const out_text = std.fmt.allocPrint(
                alloc,
                "{{\"module\":\"subsystem_{d}\",\"summary\":\"Verified deterministic ~init()/deinit() RAII lifecycle, zero heap leaks under DebugAllocator, and strict tenant_id isolation across all DAG nodes.\",\"metrics\":{{\"p99_us\":142,\"alloc_leaks\":0,\"zstd_level\":3}},\"evidence\":[\"All dependency edges validated against cycles.\",\"All budget counters checked prior to commit.\",\"All critique records persisted in HRN1 archive.\"]}}",
                .{j},
            ) catch return error.OutOfMemory;
            defer alloc.free(out_text);

            orch1.submitOutput(
                "tenant-zstd",
                "run-long-horizon",
                nid,
                out_text,
                UsageDelta { steps: 1, tokens: 4_000, cost_micros: 8_000 },
                10_200 + (j as i64),
            )?;
            * = orch1.submitCritique(
                "tenant-zstd",
                "run-long-horizon",
                nid,
                .Approve,
                "Verified all technical invariants and citations with zero discrepancies.",
                9_700,
                UsageDelta { steps: 1, tokens: 600, cost_micros: 1_200 },
                10_250 + (j as i64),
            )?;
            j += 1;
        }

        // Export Zstd "HRN1" checkpoint
        let ckpt = orch1.checkpointRun(alloc, "tenant-zstd", "run-long-horizon")?;
        defer ckpt.deinit(alloc);

        expect(std.mem.eql(u8, ckpt.bytes[0..4], HRN_MAGIC)).toBe(true);
        expect(ckpt.raw_size > ckpt.bytes.len).toBe(true);
        expect(ckpt.compression_ratio > 2.0).toBe(true);

        const hdr = inspectCheckpointHeader(ckpt.bytes)?;
        expect_eq(hdr.raw_size as usize, ckpt.raw_size);
        expect_eq(hdr.compressed_size as usize, ckpt.compressed_size);

        std.debug.print(
            "\n[HRN1 Zstd Checkpoint] raw={d}B archive={d}B (payload={d}B) ratio={d:.2}x\n",
            .{ ckpt.raw_size, ckpt.bytes.len, ckpt.compressed_size, ckpt.compression_ratio },
        );

        // Tamper detection: bit-flip in payload must fail with ChecksumMismatch
        let tampered = alloc.dupe(u8, ckpt.bytes) catch return error.OutOfMemory;
        defer alloc.free(tampered);
        tampered[tampered.len - 1] ^= 0xFF;
        expect(inspectCheckpointHeader(tampered) == HarnessError.ChecksumMismatch).toBe(true);

        // Cross-instance resume into a brand-new HarnessOrchestrator
        let orch2 = HarnessOrchestrator.init(alloc);
        defer orch2.deinit();

        // Wrong tenant rejected
        const wrong_tenant = orch2.resumeRun("tenant-other", ckpt.bytes, 20_000);
        expect(wrong_tenant == HarnessError.TenantMismatch).toBe(true);

        // Correct tenant restores full state losslessly
        orch2.resumeRun("tenant-zstd", ckpt.bytes, 20_000)?;

        const p_resumed = orch2.getProgress("tenant-zstd", "run-long-horizon")?;
        expect(p_resumed.status == .Active).toBe(true);
        expect_eq(p_resumed.total_nodes, 9);
        expect_eq(p_resumed.verified_nodes, 6);
        expect_eq(p_resumed.ready_nodes, 2);
        expect_eq(p_resumed.steps_used, 12);
        expect_eq(p_resumed.tokens_used, 27_600);
        expect_eq(p_resumed.cost_micros, 55_200);

        // Verify restored output & critique history
        let r0 = orch2.getNodeSnapshot(alloc, "tenant-zstd", "run-long-horizon", "research_0")?;
        defer r0.deinit(alloc);
        expect_eq(r0.critique_count, 1);
        expect_eq(r0.last_score_bps, 9_700);
        expect(std.mem.indexOf(u8, r0.output, "subsystem_0") != null).toBe(true);

        // Continue executing remaining DAG nodes (`synth_arch`, `synth_bench`, then `final_report`)
        let b_synth = orch2.claimReadyTasks(alloc, "tenant-zstd", "run-long-horizon", 4, 20_100)?;
        defer b_synth.deinit(alloc);
        expect_eq(b_synth.len(), 2);

        let s_idx: usize = 0;
        while (s_idx < b_synth.len()) {
            const nid = b_synth.tasks.items[s_idx].node_id;
            orch2.submitOutput("tenant-zstd", "run-long-horizon", nid, "Synthesis output", UsageDelta { steps: 1, tokens: 1_500, cost_micros: 3_000 }, 20_200)?;
            * = orch2.submitCritique("tenant-zstd", "run-long-horizon", nid, .Approve, "Accurate", 9_800, UsageDelta { steps: 1, tokens: 300, cost_micros: 600 }, 20_250)?;
            s_idx += 1;
        }

        let b_final = orch2.claimReadyTasks(alloc, "tenant-zstd", "run-long-horizon", 4, 20_300)?;
        defer b_final.deinit(alloc);
        expect_eq(b_final.len(), 1);
        expect(std.mem.eql(u8, b_final.tasks.items[0].node_id, "final_report")).toBe(true);

        orch2.submitOutput("tenant-zstd", "run-long-horizon", "final_report", "Published Whitepaper", UsageDelta { steps: 1, tokens: 2_000, cost_micros: 4_000 }, 20_400)?;
        * = orch2.submitCritique("tenant-zstd", "run-long-horizon", "final_report", .Approve, "Ship it", 10_000, UsageDelta { steps: 1, tokens: 400, cost_micros: 800 }, 20_450)?;

        const p_final = orch2.getProgress("tenant-zstd", "run-long-horizon")?;
        expect(p_final.status == .Completed).toBe(true);
        expect_eq(p_final.verified_nodes, 9);
        expect_eq(p_final.completion_bps, 10_000);
    }

    expect(gpa.deinit() == .ok).toBe(true);
});
