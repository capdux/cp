// End-to-end test suite for cap:harness Phase 2 (HarnessRunner + ZstdWarmPool + ToolRegistry)

const std = @import("std");
import { test, expect, expect_eq } from "cap:test";
import {
    HarnessError,
    HarnessPhase,
    StepStatus,
    HarnessBudget,
    HarnessGraph,
    initCodingLoop,
    RunnerError,
    StepExecOutcome,
    StepHandlerFn,
    RunStopReason,
    CheckpointBytes,
    ToolRegistryBridge,
    HarnessRunner,
} from "cap:harness";
import { ToolRegistry, ToolError } from "cap:agent";

// ============================================================================
// Test Contexts & Step Handlers
// ============================================================================

struct RetryCtx {
    step2_attempts: u32 = 0,
    total_calls: u32 = 0,
}

fn retryWorkflowHandler(
    ctx: usize,
    step_id: []const u8,
    tool_or_agent: []const u8,
    alloc: std.mem.Allocator,
): StepExecOutcome {
    const state: *RetryCtx = unsafe { @ptrFromInt(ctx) };
    state.total_calls += 1;

    if (std.mem.eql(u8, step_id, "1")) {
        return StepExecOutcome.Ok("plan_ready: 3 steps");
    }
    if (std.mem.eql(u8, step_id, "2")) {
        state.step2_attempts += 1;
        if (state.step2_attempts == 1) {
            return StepExecOutcome.RetryableErr("transient compile error on line 42");
        }
        // Dynamically allocate output via per-step arena to verify zero-leak arena cleanup
        const msg = std.fmt.allocPrint(alloc, "patched by {s} on attempt {d}", .{
            tool_or_agent,
            state.step2_attempts,
        }) catch return StepExecOutcome.FatalErr("fmt_oom");
        return StepExecOutcome.Ok(msg);
    }
    if (std.mem.eql(u8, step_id, "3")) {
        return StepExecOutcome.Ok("all checks green");
    }
    return StepExecOutcome.FatalErr("unexpected_step");
}

struct HitlCtx {
    approved_once: bool = false,
    executed_steps: u32 = 0,
}

fn hitlHandler(
    ctx: usize,
    step_id: []const u8,
    tool_or_agent: []const u8,
    alloc: std.mem.Allocator,
): StepExecOutcome {
    const state: *HitlCtx = unsafe { @ptrFromInt(ctx) };
    state.executed_steps += 1;

    if (std.mem.eql(u8, step_id, "2") && !state.approved_once) {
        state.approved_once = true;
        return StepExecOutcome.NeedsApproval("confirm production database migration v2.1");
    }

    const msg = std.fmt.allocPrint(alloc, "ok:{s}:{s}", .{ step_id, tool_or_agent }) catch {
        return StepExecOutcome.FatalErr("fmt_oom");
    };
    return StepExecOutcome.Ok(msg);
}

fn alwaysOkHandler(
    _ctx: usize,
    _step_id: []const u8,
    _tool_or_agent: []const u8,
    _alloc: std.mem.Allocator,
): StepExecOutcome {
    return StepExecOutcome.Ok("ok");
}

fn customEchoTool(
    _alloc: std.mem.Allocator,
    _userdata: usize,
    args_json: string,
    out_buf: []u8,
): usize ! ToolError {
    const prefix = "tool_echo:";
    if (prefix.len + args_json.len > out_buf.len) {
        return ToolError.OutputBufferTooSmall;
    }
    @memcpy(out_buf[0..prefix.len], prefix);
    @memcpy(out_buf[prefix.len..(prefix.len + args_json.len)], args_json);
    return prefix.len + args_json.len;
}

// ============================================================================
// E2E Tests
// ============================================================================

test("1. cap:harness E2E — Multi-step Plan -> Execute -> Critique -> Verify with retry recovery", () => {
    const alloc = std.heap.page_allocator;
    let runner = HarnessRunner.init(alloc, "e2e-retry-01", "Plan, patch, and verify auth module", HarnessBudget {
        max_steps: 20,
        max_tokens: 100000,
        max_wall_ms: 60000,
        max_consecutive_errors: 4,
        max_repeated_tool_calls: 3,
        soft_warn_pct: 80,
    })?;
    defer runner.deinit();

    const s1 = runner.addStep("Plan refactor", "planner", 1)?;
    const s2 = runner.addStepWithDep("Apply patch", "editor", 2, s1, false)?;
    const s3 = runner.addStepWithDep("Verify tests", "verifier", 1, s2, false)?;

    let retry_state = RetryCtx {};
    const stop = runner.runUntilPause(retryWorkflowHandler, unsafe { @intFromPtr(&retry_state) }, alloc)?;

    expect(stop == RunStopReason.Completed).toBe(true);
    expect(runner.graph.phase == HarnessPhase.Completed).toBe(true);
    expect_eq(retry_state.step2_attempts, 2 as u32);
    expect_eq(retry_state.total_calls, 4 as u32);
    expect_eq(runner.graph.critique_count, 1 as u32);
    expect(runner.auto_checkpoint_count >= 3).toBe(true);

    const st2 = runner.graph.getStep(s2) orelse return HarnessError.StepNotFound;
    expect(st2.status == StepStatus.Succeeded).toBe(true);
    expect_eq(st2.retries, 1 as u32);
    expect(std.mem.eql(u8, st2.output, "patched by editor on attempt 2")).toBe(true);

    const st3 = runner.graph.getStep(s3) orelse return HarnessError.StepNotFound;
    expect(st3.status == StepStatus.Succeeded).toBe(true);
    expect(std.mem.eql(u8, st3.output, "all checks green")).toBe(true);
});

test("2. cap:harness E2E — HITL Pause -> Zstd Hibernate -> Wake -> Approve -> Completed", () => {
    const alloc = std.heap.page_allocator;

    // Shared read-only Zstd dictionary trained on common HarnessGraph JSON keys
    const harness_dict =
        "{\"version\":1,\"task_id\":\"\",\"goal\":\"\",\"preset\":\"Custom\",\"phase\":\"WaitingApproval\"," ++
        "\"cursor\":0,\"next_step_id\":1,\"critique_count\":0,\"max_critiques\":3,\"approval_step_id\":0," ++
        "\"approval_reason\":\"\",\"halt_reason\":\"\",\"budget\":{\"max_steps\":50,\"max_tokens\":200000," ++
        "\"max_wall_ms\":300000,\"max_consecutive_errors\":5,\"max_repeated_tool_calls\":3,\"soft_warn_pct\":80," ++
        "\"steps_used\":0,\"tokens_used\":0,\"wall_ms_used\":0,\"consecutive_errors\":0},\"steps\":[" ++
        "{\"id\":1,\"title\":\"\",\"tool_or_agent\":\"\",\"status\":\"Succeeded\",\"retries\":0,\"max_retries\":1," ++
        "\"depends_on_id\":0,\"requires_approval\":false,\"output\":\"\",\"error_msg\":\"\"}]}";

    let runner = HarnessRunner.initWithDict(
        alloc,
        "e2e-hitl-deploy-42",
        "Deploy release v2.1 across 3 regions with database schema migration and post-deploy smoke verification",
        HarnessBudget {
            max_steps: 20,
            max_tokens: 100000,
            max_wall_ms: 120000,
            max_consecutive_errors: 3,
            max_repeated_tool_calls: 3,
            soft_warn_pct: 80,
        },
        harness_dict,
    )?;
    defer runner.deinit();

    const s1 = runner.addStep("Build release artifact and upload to artifact registry", "builder", 1)?;
    const s2 = runner.addStepWithDep("Run production database migration v2.1", "migrator", 1, s1, false)?;
    const s3 = runner.addStepWithDep("Run regional smoke tests and health probes", "verifier", 1, s2, false)?;
    const _s4 = runner.addStepWithDep("Publish deployment audit report to ops channel", "reporter", 1, s3, false)?;

    // Phase 1: Run until dynamic NeedsApproval pause on step 2
    let hitl_state = HitlCtx {};
    const pause_reason = runner.runUntilPause(hitlHandler, unsafe { @intFromPtr(&hitl_state) }, alloc)?;
    expect(pause_reason == RunStopReason.PausedForApproval).toBe(true);
    expect(runner.graph.phase == HarnessPhase.WaitingApproval).toBe(true);
    expect_eq(runner.graph.approval_step_id, s2);
    expect(std.mem.eql(u8, runner.graph.approval_reason, "confirm production database migration v2.1")).toBe(true);

    // Phase 2: Hibernate to ZstdWarmPool (level 3 + shared dict)
    const metrics = runner.hibernateToCheckpoint(alloc, "hitl-ckpt-42")?;
    std.debug.print(
        "[cap:harness E2E] Zstd checkpoint: raw={d}B -> compressed={d}B ({d}% of raw)\n",
        .{ metrics.raw_bytes, metrics.compressed_bytes, metrics.ratioPct() },
    );
    expect(metrics.raw_bytes > 400).toBe(true);
    expect(metrics.compressed_bytes > 0).toBe(true);
    expect(metrics.compressed_bytes < metrics.raw_bytes).toBe(true);
    expect(runner.checkpoint_pool.contains("hitl-ckpt-42")).toBe(true);

    // Phase 3: Wake deterministically from ZstdWarmPool checkpoint
    runner.wakeFromCheckpoint(alloc, "hitl-ckpt-42")?;
    expect(runner.graph.phase == HarnessPhase.WaitingApproval).toBe(true);
    expect_eq(runner.graph.approval_step_id, s2);
    expect(std.mem.eql(u8, runner.graph.task_id, "e2e-hitl-deploy-42")).toBe(true);
    const s1_restored = runner.graph.getStep(s1) orelse return HarnessError.StepNotFound;
    expect(s1_restored.status == StepStatus.Succeeded).toBe(true);

    // Phase 4: Human approves -> resume and run to Completed
    runner.resumeApproval(true)?;
    expect(runner.graph.phase == HarnessPhase.Execute).toBe(true);
    const done_reason = runner.runUntilPause(hitlHandler, unsafe { @intFromPtr(&hitl_state) }, alloc)?;
    expect(done_reason == RunStopReason.Completed).toBe(true);
    expect(runner.graph.phase == HarnessPhase.Completed).toBe(true);
    expect(runner.graph.allStepsResolved()).toBe(true);
});

test("3. cap:harness E2E — LoopGuard and BudgetGuard mid-run circuit breaker halts", () => {
    const alloc = std.heap.page_allocator;

    // 3a. LoopGuard halts repeated identical (tool_or_agent, title) calls
    {
        let runner = HarnessRunner.init(alloc, "e2e-loop-01", "Detect tool call loop", HarnessBudget {
            max_steps: 20,
            max_tokens: 100000,
            max_wall_ms: 60000,
            max_consecutive_errors: 5,
            max_repeated_tool_calls: 3,
            soft_warn_pct: 80,
        })?;
        defer runner.deinit();

        const s1 = runner.addStep("click #submit", "browser_click", 1)?;
        const s2 = runner.addStepWithDep("click #submit", "browser_click", 1, s1, false)?;
        const _s3 = runner.addStepWithDep("click #submit", "browser_click", 1, s2, false)?;

        const stop = runner.runUntilPause(alwaysOkHandler, 0, alloc)?;
        expect(stop == RunStopReason.HaltedByGuard).toBe(true);
        expect(runner.graph.phase == HarnessPhase.Halted).toBe(true);
        expect(std.mem.eql(u8, runner.graph.halt_reason, "repeated_tool_call_loop")).toBe(true);
    }

    // 3b. BudgetGuard halts when step budget is exhausted mid-run
    {
        let runner = HarnessRunner.init(alloc, "e2e-budget-01", "Enforce strict step budget", HarnessBudget {
            max_steps: 2,
            max_tokens: 100000,
            max_wall_ms: 60000,
            max_consecutive_errors: 5,
            max_repeated_tool_calls: 5,
            soft_warn_pct: 80,
        })?;
        defer runner.deinit();

        const s1 = runner.addStep("Step 1", "tool_a", 1)?;
        const s2 = runner.addStepWithDep("Step 2", "tool_b", 1, s1, false)?;
        const _s3 = runner.addStepWithDep("Step 3", "tool_c", 1, s2, false)?;

        const stop = runner.runUntilPause(alwaysOkHandler, 0, alloc)?;
        expect(stop == RunStopReason.HaltedByGuard).toBe(true);
        expect(runner.graph.phase == HarnessPhase.Halted).toBe(true);
        expect(std.mem.eql(u8, runner.graph.halt_reason, "step_budget_exhausted")).toBe(true);
        expect_eq(runner.budget_guard.steps_used, 2 as u32);
    }
});

test("4. cap:harness E2E — ToolRegistry bridge integration with cap:agent", () => {
    const alloc = std.heap.page_allocator;

    let registry = ToolRegistry.init();
    registry.registerTool("echo_tool", customEchoTool, 0)?;

    let bridge = ToolRegistryBridge.initWithArgs(*registry, "{\"msg\":\"hello_harness\"}", 256);

    let runner = HarnessRunner.init(alloc, "e2e-tool-bridge", "Execute via cap:agent ToolRegistry", HarnessBudget {})?;
    defer runner.deinit();

    const s1 = runner.addStep("Invoke echo tool", "echo_tool", 1)?;
    const stop = runner.runUntilPause(ToolRegistryBridge.stepHandler, unsafe { @intFromPtr(&bridge) }, alloc)?;

    expect(stop == RunStopReason.Completed).toBe(true);
    const st1 = runner.graph.getStep(s1) orelse return HarnessError.StepNotFound;
    expect(st1.status == StepStatus.Succeeded).toBe(true);
    expect(std.mem.eql(u8, st1.output, "tool_echo:{\"msg\":\"hello_harness\"}")).toBe(true);
});

test("5. cap:harness E2E — Zero-leak DebugAllocator RAII (~init) verification", () => {
    let gpa: std.heap.DebugAllocator(.{}) = .{};
    const alloc = gpa.allocator();

    {
        let base_graph = initCodingLoop(alloc, "e2e-raii-01", "Zero-leak CodingLoop run")?;
        let runner = HarnessRunner.fromGraph(alloc, *base_graph, "");
        defer runner.deinit();

        // Mark step 3 as requiring human approval
        runner.graph.steps.items[2].requires_approval = true;

        const pause = runner.runUntilPause(alwaysOkHandler, 0, alloc)?;
        expect(pause == RunStopReason.PausedForApproval).toBe(true);

        const ckpt = runner.hibernateToCheckpoint(alloc, "raii-ckpt")?;
        expect(ckpt.compressed_bytes > 0).toBe(true);

        runner.wakeFromCheckpoint(alloc, "raii-ckpt")?;
        runner.resumeApproval(true)?;

        const done = runner.runUntilPause(alwaysOkHandler, 0, alloc)?;
        expect(done == RunStopReason.Completed).toBe(true);
        expect(runner.graph.phase == HarnessPhase.Completed).toBe(true);
    }

    const leak_status = gpa.deinit();
    expect(leak_status == .ok).toBe(true);
});
