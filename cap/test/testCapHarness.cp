// End-to-end test suite for cap:harness (Agent Harness Orchestration Engine)

const std = @import("std");
import { test, expect, expect_eq } from "cap:test";
import {
    CHECKPOINT_SCHEMA_VERSION,
    HarnessError,
    HarnessPhase,
    StepStatus,
    HarnessPreset,
    GuardVerdict,
    HarnessBudget,
    BudgetGuard,
    ToolCallSig,
    LoopGuard,
    PlanStep,
    HarnessGraph,
    HarnessCheckpoint,
    serializeCheckpointJson,
    restoreCheckpointJson,
    JoinPolicy,
    SubTaskStatus,
    FanOutStatus,
    SubTaskSpec,
    SubTaskResult,
    FanOutBatch,
    HandoffDirective,
    initDeepResearch,
    initCodingLoop,
    initBrowserUse,
} from "cap:harness";

test("1. cap:harness — Plan-Execute-Critique-Verify lifecycle, dependencies & retry recovery", () => {
    const alloc = std.heap.page_allocator;
    let g = HarnessGraph.init(alloc, "task-001", "Refactor auth middleware", HarnessBudget {})?;
    defer g.deinit();

    expect(g.phase == HarnessPhase.Plan).toBe(true);

    // Register dependent steps: s1 -> s2
    const s1 = g.addStep("Inspect code", "reader", 1)?;
    const s2 = g.addStepWithDep("Apply patch", "editor", 2, s1, false)?;
    expect_eq(g.stepCount(), 2 as usize);

    // Dependency guard: s2 cannot start before s1 succeeds
    let dep_blocked = false;
    g.startStep(s2) catch |e| {
        if (std.mem.eql(u8, @errorName(e), "DependencyNotMet")) {
            dep_blocked = true;
        }
    };
    expect(dep_blocked).toBe(true);

    // Next runnable step must be s1
    const next1 = g.nextRunnableStep() orelse 0;
    expect_eq(next1, s1);

    // Run & complete s1
    g.startStep(s1)?;
    expect(g.phase == HarnessPhase.Execute).toBe(true);
    const v1 = g.completeStep(s1, "found 2 files", 1200, 350)?;
    expect(v1.isAllow()).toBe(true);

    // Now s2 is runnable
    const next2 = g.nextRunnableStep() orelse 0;
    expect_eq(next2, s2);
    g.startStep(s2)?;

    // Fail s2 once -> retries (1 <= max_retries 2) -> transitions to Critique & re-queues Pending
    const vf = g.failStep(s2, "compile error on line 42", 800, 210)?;
    expect(vf.isAllow()).toBe(true);
    expect(g.phase == HarnessPhase.Critique).toBe(true);
    const st_after_fail = g.getStep(s2) orelse return HarnessError.StepNotFound;
    expect_eq(st_after_fail.retries, 1 as u32);
    expect(st_after_fail.status == StepStatus.Pending).toBe(true);

    // Resolve critique and retry s2 -> succeed
    g.resolveCritique(s2)?;
    expect(g.phase == HarnessPhase.Execute).toBe(true);
    expect_eq(g.critique_count, 1 as u32);
    g.startStep(s2)?;
    const v2 = g.completeStep(s2, "patch clean, 0 warnings", 950, 180)?;
    expect(v2.isAllow()).toBe(true);
    expect(g.allStepsResolved()).toBe(true);

    // Transition guard: cannot jump directly from Execute to Completed without Verify
    let invalid_jump = false;
    g.transitionTo(HarnessPhase.Completed) catch |e| {
        if (std.mem.eql(u8, @errorName(e), "InvalidTransition")) {
            invalid_jump = true;
        }
    };
    expect(invalid_jump).toBe(true);

    // Verify -> Completed
    g.beginVerify()?;
    expect(g.phase == HarnessPhase.Verify).toBe(true);
    g.completeVerify(true, "")?;
    expect(g.phase == HarnessPhase.Completed).toBe(true);
    expect_eq(g.budget_guard.steps_used, 3 as u32);
    expect_eq(g.budget_guard.tokens_used, 2950 as u64);
});

test("2. cap:harness — HITL WaitingApproval -> 0B Checkpoint JSON -> Restore -> Resume -> Completed", () => {
    const alloc = std.heap.page_allocator;

    let saved_json: []u8 = "";
    defer if (saved_json.len > 0) alloc.free(saved_json);

    // Scope 1: Run until human approval gate, serialize checkpoint, then destroy graph (0B RAM hibernation)
    {
        let g = HarnessGraph.init(alloc, "deploy-42", "Deploy release \"v2.1\"\nwith migration", HarnessBudget {
            max_steps: 20,
            max_tokens: 50000,
            max_wall_ms: 60000,
            max_consecutive_errors: 3,
            max_repeated_tool_calls: 3,
            soft_warn_pct: 80,
        })?;
        defer g.deinit();

        const s1 = g.addStep("Build artifact", "builder", 1)?;
        const s2 = g.addStepWithDep("Run prod DB migration", "migrator", 1, s1, true)?;
        const s3 = g.addStepWithDep("Smoke test", "verifier", 1, s2, false)?;

        g.startStep(s1)?;
        const _v1 = g.completeStep(s1, "sha256:abc123", 1500, 420)?;

        // Starting s2 triggers automatic WaitingApproval pause because requires_approval == true
        g.startStep(s2)?;
        expect(g.phase == HarnessPhase.WaitingApproval).toBe(true);
        expect_eq(g.approval_step_id, s2);
        const s2_info = g.getStep(s2) orelse return HarnessError.StepNotFound;
        expect(s2_info.status == StepStatus.NeedsApproval).toBe(true);

        // Capture checkpoint wrapper + raw JSON
        let ckpt = HarnessCheckpoint.capture(alloc, *g)?;
        defer ckpt.deinit();
        expect_eq(ckpt.version, CHECKPOINT_SCHEMA_VERSION);
        expect(ckpt.phase == HarnessPhase.WaitingApproval).toBe(true);

        saved_json = g.serializeCheckpointJson(alloc)?;
        expect(saved_json.len > 64).toBe(true);
        let _keep = s3;
    }

    // Scope 2: Restore deterministically from JSON after 0B hibernation
    let restored = restoreCheckpointJson(alloc, saved_json)?;
    defer restored.deinit();

    expect(std.mem.eql(u8, restored.task_id, "deploy-42")).toBe(true);
    expect(std.mem.eql(u8, restored.goal, "Deploy release \"v2.1\"\nwith migration")).toBe(true);
    expect(restored.phase == HarnessPhase.WaitingApproval).toBe(true);
    expect_eq(restored.approval_step_id, 2 as u32);
    expect_eq(restored.stepCount(), 3 as usize);
    expect_eq(restored.budget_guard.tokens_used, 1500 as u64);
    expect_eq(restored.budget_guard.steps_used, 1 as u32);

    // Human approves -> resumes Execute -> finishes s2 and s3 -> Verify -> Completed
    restored.resumeApproval(true)?;
    expect(restored.phase == HarnessPhase.Execute).toBe(true);

    restored.startStep(2)?;
    const _v2 = restored.completeStep(2, "migrated 3 tables", 2200, 900)?;

    const next3 = restored.nextRunnableStep() orelse 0;
    expect_eq(next3, 3 as u32);
    restored.startStep(3)?;
    const _v3 = restored.completeStep(3, "all 14 endpoints 200 OK", 600, 150)?;

    restored.beginVerify()?;
    restored.completeVerify(true, "")?;
    expect(restored.phase == HarnessPhase.Completed).toBe(true);
    expect_eq(restored.budget_guard.tokens_used, 4300 as u64);

    // Also verify corrupted checkpoint is rejected cleanly
    let bad_ckpt = false;
    let _bad = restoreCheckpointJson(alloc, "{\"version\":999}") catch |e| {
        if (std.mem.eql(u8, @errorName(e), "InvalidCheckpoint")) {
            bad_ckpt = true;
        }
        HarnessGraph.init(alloc, "", "", HarnessBudget {})?
    };
    _bad.deinit();
    expect(bad_ckpt).toBe(true);
});

test("3. cap:harness — FanOutBatch (All, Any, Quorum) + Error Aggregation + HandoffDirective", () => {
    const alloc = std.heap.page_allocator;

    // 3a. JoinPolicy.All
    let batch_all = FanOutBatch.init(alloc, JoinPolicy.All, 0);
    defer batch_all.deinit();
    batch_all.addTask(SubTaskSpec { id: 1, agent_name: "web_a", prompt: "search papers" })?;
    batch_all.addTask(SubTaskSpec { id: 2, agent_name: "web_b", prompt: "search benchmarks" })?;
    expect(batch_all.evaluate() == FanOutStatus.InProgress).toBe(true);

    const st1 = batch_all.recordResult(SubTaskResult {
        task_id: 1,
        agent_name: "web_a",
        status: SubTaskStatus.Succeeded,
        output: "paper_A",
        tokens_used: 400,
        elapsed_ms: 120,
    })?;
    expect(st1 == FanOutStatus.InProgress).toBe(true);

    const st2 = batch_all.recordResult(SubTaskResult {
        task_id: 2,
        agent_name: "web_b",
        status: SubTaskStatus.Succeeded,
        output: "bench_B",
        tokens_used: 600,
        elapsed_ms: 180,
    })?;
    expect(st2 == FanOutStatus.Succeeded).toBe(true);
    expect_eq(batch_all.totalTokens(), 1000 as u64);
    const agg_out = batch_all.aggregateOutputs(alloc)?;
    defer alloc.free(agg_out);
    expect(std.mem.indexOf(u8, agg_out, "[web_a] paper_A") != null).toBe(true);
    expect(std.mem.indexOf(u8, agg_out, "[web_b] bench_B") != null).toBe(true);

    // 3b. JoinPolicy.Any
    let batch_any = FanOutBatch.init(alloc, JoinPolicy.Any, 1);
    defer batch_any.deinit();
    batch_any.addTask(SubTaskSpec { id: 10, agent_name: "mirror_1", prompt: "fetch" })?;
    batch_any.addTask(SubTaskSpec { id: 11, agent_name: "mirror_2", prompt: "fetch" })?;
    const any1 = batch_any.recordResult(SubTaskResult {
        task_id: 10,
        status: SubTaskStatus.TimedOut,
        error_msg: "upstream timeout",
    })?;
    expect(any1 == FanOutStatus.InProgress).toBe(true);
    const any2 = batch_any.recordResult(SubTaskResult {
        task_id: 11,
        status: SubTaskStatus.Succeeded,
        output: "200 OK",
    })?;
    expect(any2 == FanOutStatus.Succeeded).toBe(true);

    // 3c. JoinPolicy.Quorum (2 of 3) + error aggregation
    let batch_q = FanOutBatch.init(alloc, JoinPolicy.Quorum, 2);
    defer batch_q.deinit();
    batch_q.addTask(SubTaskSpec { id: 1, agent_name: "judge_1", prompt: "review" })?;
    batch_q.addTask(SubTaskSpec { id: 2, agent_name: "judge_2", prompt: "review" })?;
    batch_q.addTask(SubTaskSpec { id: 3, agent_name: "judge_3", prompt: "review" })?;

    expect((batch_q.recordResult(SubTaskResult {
        task_id: 1,
        status: SubTaskStatus.Failed,
        error_msg: "rate_limited",
    })?) == FanOutStatus.InProgress).toBe(true);
    expect((batch_q.recordResult(SubTaskResult {
        task_id: 2,
        status: SubTaskStatus.Failed,
        error_msg: "schema_mismatch",
    })?) == FanOutStatus.Failed).toBe(true); // Impossible to reach quorum 2 with only 1 pending!

    const agg_err = batch_q.aggregateErrors(alloc)?;
    defer alloc.free(agg_err);
    expect(std.mem.indexOf(u8, agg_err, "rate_limited") != null).toBe(true);
    expect(std.mem.indexOf(u8, agg_err, "schema_mismatch") != null).toBe(true);

    // 3d. HandoffDirective validation & JSON
    const handoff = HandoffDirective {
        from_agent: "triage_agent",
        to_agent: "coding_agent",
        reason: "needs_source_patch",
        context_summary: "Repro fails in parser.rs:118",
        target_phase: HarnessPhase.Execute,
        preserve_history: true,
    };
    expect(handoff.isValid()).toBe(true);
    const hjson = handoff.toJson(alloc)?;
    defer alloc.free(hjson);
    expect(std.mem.indexOf(u8, hjson, "\"to_agent\":\"coding_agent\"") != null).toBe(true);

    const invalid_handoff = HandoffDirective {
        from_agent: "same",
        to_agent: "same",
        reason: "loop",
        context_summary: "",
    };
    expect(invalid_handoff.isValid()).toBe(false);
});

test("4. cap:harness — BudgetGuard & LoopGuard circuit breakers (repeat loop, ping-pong, error storm, ceilings)", () => {
    // 4a. LoopGuard repeated identical (tool, args_hash) detection
    let lg = LoopGuard.init(3);
    expect(lg.recordCall("shell", "ls -la").isAllow()).toBe(true);
    expect(lg.recordCall("shell", "ls -la").isWarn()).toBe(true);
    const v_rep = lg.recordCall("shell", "ls -la");
    expect(v_rep.isHalt()).toBe(true);
    expect(std.mem.eql(u8, v_rep.haltReason() orelse "", "repeated_tool_call_loop")).toBe(true);

    // 4b. LoopGuard ping-pong A-B-A-B detection
    lg.reset();
    expect(lg.recordCall("read_file", "a.cp").isAllow()).toBe(true);
    expect(lg.recordCall("edit_file", "a.cp").isAllow()).toBe(true);
    expect(lg.recordCall("read_file", "a.cp").isAllow()).toBe(true);
    const v_pp = lg.recordCall("edit_file", "a.cp");
    expect(v_pp.isHalt()).toBe(true);
    expect(std.mem.eql(u8, v_pp.haltReason() orelse "", "ping_pong_tool_loop")).toBe(true);

    // 4c. BudgetGuard consecutive error storm
    let bg_err = BudgetGuard.init(HarnessBudget {
        max_steps: 20,
        max_tokens: 100000,
        max_wall_ms: 60000,
        max_consecutive_errors: 3,
        max_repeated_tool_calls: 3,
        soft_warn_pct: 80,
    });
    expect(bg_err.recordStep(100, 50, true).isAllow()).toBe(true);
    expect(bg_err.recordStep(100, 50, true).isWarn()).toBe(true);
    const v_storm = bg_err.recordStep(100, 50, true);
    expect(v_storm.isHalt()).toBe(true);
    expect(std.mem.eql(u8, v_storm.haltReason() orelse "", "consecutive_error_storm")).toBe(true);

    // 4d. BudgetGuard token ceiling & soft warning
    let bg_tok = BudgetGuard.init(HarnessBudget {
        max_steps: 50,
        max_tokens: 1000,
        max_wall_ms: 60000,
        max_consecutive_errors: 5,
        max_repeated_tool_calls: 3,
        soft_warn_pct: 80,
    });
    expect(bg_tok.recordStep(500, 100, false).isAllow()).toBe(true);
    expect(bg_tok.recordStep(350, 100, false).isWarn()).toBe(true); // 850/1000 >= 80%
    const v_tok = bg_tok.recordStep(200, 100, false); // 1050 >= 1000
    expect(v_tok.isHalt()).toBe(true);
    expect(std.mem.eql(u8, v_tok.haltReason() orelse "", "token_budget_exhausted")).toBe(true);

    // 4e. BudgetGuard step ceiling
    let bg_step = BudgetGuard.init(HarnessBudget {
        max_steps: 2,
        max_tokens: 100000,
        max_wall_ms: 60000,
        max_consecutive_errors: 5,
        max_repeated_tool_calls: 3,
        soft_warn_pct: 90,
    });
    expect(bg_step.recordStep(10, 10, false).isAllow()).toBe(true);
    const v_step = bg_step.recordStep(10, 10, false);
    expect(v_step.isHalt()).toBe(true);
    expect(std.mem.eql(u8, v_step.haltReason() orelse "", "step_budget_exhausted")).toBe(true);
});

test("5. cap:harness — Built-in Presets (DeepResearch, CodingLoop, BrowserUse)", () => {
    const alloc = std.heap.page_allocator;

    // 5a. DeepResearch: Plan -> FanOut -> Synthesize -> Critique -> Verify
    let dr = initDeepResearch(alloc, "dr-1", "Survey 2026 agent runtimes")?;
    defer dr.deinit();
    expect(dr.preset == HarnessPreset.DeepResearch).toBe(true);
    expect_eq(dr.stepCount(), 5 as usize);
    const dr1 = dr.getStep(1) orelse return HarnessError.StepNotFound;
    const dr2 = dr.getStep(2) orelse return HarnessError.StepNotFound;
    const dr5 = dr.getStep(5) orelse return HarnessError.StepNotFound;
    expect(std.mem.eql(u8, dr1.title, "Plan")).toBe(true);
    expect(std.mem.eql(u8, dr2.title, "FanOut")).toBe(true);
    expect(std.mem.eql(u8, dr5.title, "Verify")).toBe(true);
    expect_eq(dr2.depends_on_id, 1 as u32);
    expect_eq(dr5.depends_on_id, 4 as u32);

    // 5b. CodingLoop: Read -> Plan -> Patch -> Test/LSP -> Verify
    let cl = initCodingLoop(alloc, "cl-1", "Fix memory leak in HTTP parser")?;
    defer cl.deinit();
    expect(cl.preset == HarnessPreset.CodingLoop).toBe(true);
    expect_eq(cl.stepCount(), 5 as usize);
    const cl1 = cl.getStep(1) orelse return HarnessError.StepNotFound;
    const cl4 = cl.getStep(4) orelse return HarnessError.StepNotFound;
    expect(std.mem.eql(u8, cl1.title, "Read")).toBe(true);
    expect(std.mem.eql(u8, cl4.title, "Test/LSP")).toBe(true);
    expect_eq(cl.budget_guard.budget.max_steps, 60 as u32);

    // 5c. BrowserUse: Observe -> Plan -> Act -> Verify with tight loop guard (max_repeated_tool_calls == 2)
    let bu = initBrowserUse(alloc, "bu-1", "Book flight on travel portal")?;
    defer bu.deinit();
    expect(bu.preset == HarnessPreset.BrowserUse).toBe(true);
    expect_eq(bu.stepCount(), 4 as usize);
    expect_eq(bu.budget_guard.budget.max_repeated_tool_calls, 2 as u32);

    // Tight loop guard halts BrowserUse on the 2nd identical click
    const click1 = bu.recordToolCall("click", "#submit-btn")?;
    expect(click1.isAllow()).toBe(true);
    const click2 = bu.recordToolCall("click", "#submit-btn")?;
    expect(click2.isHalt()).toBe(true);
    expect(bu.phase == HarnessPhase.Halted).toBe(true);
    expect(std.mem.eql(u8, bu.halt_reason, "repeated_tool_call_loop")).toBe(true);
});

test("6. cap:harness — Zero-leak RAII (~init) verification & HITL rejection halt path", () => {
    let gpa: std.heap.DebugAllocator(.{}) = .{};
    const alloc = gpa.allocator();

    {
        let g = initDeepResearch(alloc, "leak-check-1", "Verify RAII cleanup")?;
        defer g.deinit();

        g.requestApproval(1, "confirm external web crawl")?;
        expect(g.phase == HarnessPhase.WaitingApproval).toBe(true);

        let ckpt = HarnessCheckpoint.capture(alloc, *g)?;
        defer ckpt.deinit();

        let restored = ckpt.restore(alloc)?;
        defer restored.deinit();
        expect(restored.phase == HarnessPhase.WaitingApproval).toBe(true);

        // Reject approval -> step Failed, graph Halted
        restored.resumeApproval(false)?;
        expect(restored.phase == HarnessPhase.Halted).toBe(true);
        expect(std.mem.eql(u8, restored.halt_reason, "approval_rejected")).toBe(true);
        const s1 = restored.getStep(1) orelse return HarnessError.StepNotFound;
        expect(s1.status == StepStatus.Failed).toBe(true);

        let batch = FanOutBatch.init(alloc, JoinPolicy.Quorum, 1);
        defer batch.deinit();
        batch.addTask(SubTaskSpec { id: 1, agent_name: "worker", prompt: "ping" })?;
        const _st = batch.recordResult(SubTaskResult {
            task_id: 1,
            status: SubTaskStatus.Succeeded,
            output: "pong",
        })?;
        const out = batch.aggregateOutputs(alloc)?;
        alloc.free(out);
    }

    const leak_status = gpa.deinit();
    expect(leak_status == .ok).toBe(true);
});

