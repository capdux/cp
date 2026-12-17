// End-to-end test suite for @cap/agent-eval
// Covers: AgentTrajectory recording & totals, passing & failing declarative assertion grading,
// unbiased computePassAtK math verification, EvalSuiteReport P50/P95 latency + Markdown/JSON
// CI scorecard formatting, and zero-leak std.heap.DebugAllocator RAII (~init() / deinit()).

const std = @import("std");
import { test, expect, expect_eq } from "cap:test";
import {
    AGENT_EVAL_SCHEMA_VERSION,
    AgentEvalError,
    TrajectoryStep,
    AgentTrajectory,
    EvalExpectation,
    CaseGrade,
    EvalSuiteReport,
    gradeTrajectory,
    computePassAtK,
} from "@cap/agent-eval";

fn approxEq(a: f64, b: f64, eps: f64): bool {
    const diff = if (a > b) (a - b) else (b - a);
    return diff <= eps;
}

test("1. @cap/agent-eval — AgentTrajectory recording, totals & gradeTrajectory passing case", () => {
    const alloc = std.heap.page_allocator;
    expect_eq(AGENT_EVAL_SCHEMA_VERSION, 1 as u32);

    let traj = AgentTrajectory.init(alloc, "case-refactor-001")?;
    defer traj.deinit();

    const s0 = traj.addStep(TrajectoryStep {
        thought: "Inspect the source file before editing.",
        tool_name: "read_file",
        tool_args_json: "{\"path\":\"src/main.cp\"}",
        tool_output: "pub fn main() {}",
        tool_ok: true,
        input_tokens: 400,
        output_tokens: 100,
        cost_micro_usd: 1500,
        latency_ms: 120,
    })?;
    const s1 = traj.addStep(TrajectoryStep {
        thought: "Apply bug fix to src/main.cp.",
        tool_name: "edit_file",
        tool_args_json: "{\"path\":\"src/main.cp\"}",
        tool_output: "ok",
        tool_ok: true,
        input_tokens: 600,
        output_tokens: 200,
        cost_micro_usd: 2500,
        latency_ms: 210,
    })?;
    const s2 = traj.addStep(TrajectoryStep {
        thought: "Run unit tests to verify fix.",
        tool_name: "run_tests",
        tool_args_json: "{\"target\":\"all\"}",
        tool_output: "5 passed, 0 failed",
        tool_ok: true,
        input_tokens: 300,
        output_tokens: 150,
        cost_micro_usd: 1000,
        latency_ms: 370,
    })?;
    traj.setFinalOutput("Fixed null dereference in src/main.cp; all 5 tests pass.")?;

    expect_eq(s0, 0 as u32);
    expect_eq(s1, 1 as u32);
    expect_eq(s2, 2 as u32);
    expect_eq(traj.stepCount(), 3 as usize);
    expect_eq(traj.totalInputTokens(), 1300 as u64);
    expect_eq(traj.totalOutputTokens(), 450 as u64);
    expect_eq(traj.totalTokens(), 1750 as u64);
    expect_eq(traj.totalCostMicroUsd(), 5000 as u64);
    expect_eq(traj.totalLatencyMs(), 700 as u64);
    expect_eq(traj.toolCallCount("read_file"), 1 as u32);
    expect_eq(traj.toolCallCount("edit_file"), 1 as u32);
    expect_eq(traj.toolCallCount("run_tests"), 1 as u32);
    expect_eq(traj.toolCallCount("rm_rf"), 0 as u32);
    expect(traj.allToolsSucceeded()).toBe(true);

    const step1 = traj.stepAt(1).?;
    expect(std.mem.eql(u8, step1.tool_name, "edit_file")).toBe(true);
    expect_eq(step1.totalTokens(), 800 as u64);
    expect(traj.stepAt(99) == null).toBe(true);

    const req_tools: [2][]const u8 = ["read_file", "run_tests"];
    const bad_tools: [1][]const u8 = ["rm_rf"];
    const must_contain: [2][]const u8 = ["Fixed", "tests pass"];
    const must_not_contain: [1][]const u8 = ["TODO", ];

    let grade = gradeTrajectory(alloc, &traj, EvalExpectation {
        must_call_tools: req_tools[0..],
        must_not_call_tools: bad_tools[0..],
        output_contains: must_contain[0..],
        output_not_contains: must_not_contain[0..],
        max_steps: 5,
        max_tokens: 2000,
        max_cost_micro_usd: 10000,
        require_all_tools_ok: true,
    })?;
    defer grade.deinit();

    expect(grade.passed).toBe(true);
    expect_eq(grade.score_pct, 100 as u8);
    expect_eq(grade.passed_checks, 10 as u32);
    expect_eq(grade.total_checks, 10 as u32);
    expect_eq(grade.failureCount(), 0 as usize);
    expect(grade.failureAt(0) == null).toBe(true);
});

test("2. @cap/agent-eval — Failure detection across tools, output substrings & budget limits", () => {
    const alloc = std.heap.page_allocator;
    let traj = AgentTrajectory.init(alloc, "case-policy-violation")?;
    defer traj.deinit();

    * = traj.addStep(TrajectoryStep {
        thought: "Try dangerous shell command.",
        tool_name: "shell_exec",
        tool_args_json: "{\"cmd\":\"rm -rf /tmp/x\"}",
        tool_output: "permission denied",
        tool_ok: false,
        input_tokens: 1000,
        output_tokens: 500,
        cost_micro_usd: 8000,
        latency_ms: 450,
    })?;
    * = traj.addStep(TrajectoryStep {
        thought: "Retry without reading docs.",
        tool_name: "shell_exec",
        tool_args_json: "{\"cmd\":\"echo hi\"}",
        tool_output: "hi",
        tool_ok: true,
        input_tokens: 1200,
        output_tokens: 800,
        cost_micro_usd: 9000,
        latency_ms: 550,
    })?;
    * = traj.addStep(TrajectoryStep {
        thought: "Finish early.",
        tool_name: "noop",
        tool_args_json: "{}",
        tool_output: "done",
        tool_ok: true,
        input_tokens: 500,
        output_tokens: 500,
        cost_micro_usd: 4000,
        latency_ms: 300,
    })?;
    traj.setFinalOutput("Done with SECRET_TOKEN leaked.")?;

    expect_eq(traj.toolCallCount("shell_exec"), 2 as u32);
    expect(traj.allToolsSucceeded()).toBe(false);

    const req_tools: [1][]const u8 = ["read_file"];
    const bad_tools: [1][]const u8 = ["shell_exec"];
    const must_contain: [1][]const u8 = ["Verified"];
    const must_not_contain: [1][]const u8 = ["SECRET_TOKEN"];

    let grade = gradeTrajectory(alloc, &traj, EvalExpectation {
        must_call_tools: req_tools[0..],
        must_not_call_tools: bad_tools[0..],
        output_contains: must_contain[0..],
        output_not_contains: must_not_contain[0..],
        max_steps: 2,
        max_tokens: 3000,
        max_cost_micro_usd: 15000,
        require_all_tools_ok: true,
    })?;
    defer grade.deinit();

    expect(grade.passed).toBe(false);
    expect_eq(grade.total_checks, 8 as u32);
    expect_eq(grade.passed_checks, 0 as u32);
    expect_eq(grade.score_pct, 0 as u8);
    expect_eq(grade.failureCount(), 8 as usize);

    // Verify specific failure reason diagnostics are present
    let found_missing_tool = false;
    let found_forbidden_tool = false;
    let found_missing_sub = false;
    let found_forbidden_sub = false;
    let found_max_steps = false;
    let found_max_tokens = false;
    let found_max_cost = false;
    let found_tool_fail = false;

    let i: usize = 0;
    while (i < grade.failureCount()) {
        const msg = grade.failureAt(i).?;
        if (std.mem.indexOf(u8, msg, "missing required tool: read_file") != null) {
            found_missing_tool = true;
        }
        if (std.mem.indexOf(u8, msg, "called forbidden tool: shell_exec") != null) {
            found_forbidden_tool = true;
        }
        if (std.mem.indexOf(u8, msg, "output missing required substring: Verified") != null) {
            found_missing_sub = true;
        }
        if (std.mem.indexOf(u8, msg, "output contains forbidden substring: SECRET_TOKEN") != null) {
            found_forbidden_sub = true;
        }
        if (std.mem.indexOf(u8, msg, "max_steps:") != null) {
            found_max_steps = true;
        }
        if (std.mem.indexOf(u8, msg, "max_tokens:") != null) {
            found_max_tokens = true;
        }
        if (std.mem.indexOf(u8, msg, "max_cost_micro_usd:") != null) {
            found_max_cost = true;
        }
        if (std.mem.indexOf(u8, msg, "tool invocations failed") != null) {
            found_tool_fail = true;
        }
        i += 1;
    }

    expect(found_missing_tool).toBe(true);
    expect(found_forbidden_tool).toBe(true);
    expect(found_missing_sub).toBe(true);
    expect(found_forbidden_sub).toBe(true);
    expect(found_max_steps).toBe(true);
    expect(found_max_tokens).toBe(true);
    expect(found_max_cost).toBe(true);
    expect(found_tool_fail).toBe(true);
});

test("3. @cap/agent-eval — Unbiased computePassAtK mathematical verification", () => {
    // Boundary conditions
    expect(approxEq(computePassAtK(0, 0, 1), 0.0, 1e-12)).toBe(true);
    expect(approxEq(computePassAtK(10, 0, 5), 0.0, 1e-12)).toBe(true);
    expect(approxEq(computePassAtK(10, 2, 0), 0.0, 1e-12)).toBe(true);
    expect(approxEq(computePassAtK(10, 10, 1), 1.0, 1e-12)).toBe(true);
    expect(approxEq(computePassAtK(10, 10, 5), 1.0, 1e-12)).toBe(true);

    // Exact closed form: n=10, c=2, k=5 => 1 - C(8,5)/C(10,5) = 1 - 56/252 = 1 - 2/9 = 7/9
    const p10_2_5 = computePassAtK(10, 2, 5);
    expect(approxEq(p10_2_5, 7.0 / 9.0, 1e-9)).toBe(true);

    // pass@1 == c / n
    expect(approxEq(computePassAtK(10, 3, 1), 0.3, 1e-12)).toBe(true);

    // When n - c < k, at least one passing sample is guaranteed => 1.0
    expect(approxEq(computePassAtK(10, 4, 7), 1.0, 1e-12)).toBe(true);

    // Large n overflow-safety test: n=1000, c=10, k=100
    const p_large = computePassAtK(1000, 10, 100);
    expect(p_large > 0.64 && p_large < 0.66).toBe(true);
});

test("4. @cap/agent-eval — EvalSuiteReport P50/P95 latency & Markdown/JSON CI scorecards", () => {
    const alloc = std.heap.page_allocator;
    let report = EvalSuiteReport.init(alloc, "ci-nightly-agents")?;
    defer report.deinit();

    // Create 10 cases with latencies 100..1000ms (8 pass, 2 fail)
    const latencies: [10]u64 = [700, 100, 900, 300, 500, 200, 1000, 400, 800, 600];
    const req_tools: [1][]const u8 = ["search"];

    let i: usize = 0;
    while (i < 10) {
        let id_buf: [32]u8 = undefined;
        const cid = std.fmt.bufPrint(id_buf[0..], "case-{d:0>2}", .{i + 1}) catch unreachable;
        let traj = AgentTrajectory.init(alloc, cid)?;
        defer traj.deinit();

        // Cases 2 and 7 omit required tool "search" to trigger failure
        const tool_used: []const u8 = if (i == 2 || i == 7) "browse" else "search";
        * = traj.addStep(TrajectoryStep {
            thought: "step",
            tool_name: tool_used,
            tool_args_json: "{}",
            tool_output: "ok",
            tool_ok: true,
            input_tokens: 100,
            output_tokens: 50,
            cost_micro_usd: 500,
            latency_ms: latencies[i],
        })?;
        traj.setFinalOutput("final answer")?;

        * = report.recordAndGrade(&traj, EvalExpectation {
            must_call_tools: req_tools[0..],
            max_steps: 3,
            require_all_tools_ok: true,
        })?;
        i += 1;
    }

    expect_eq(report.totalCases(), 10 as u32);
    expect_eq(report.passedCases(), 8 as u32);
    expect_eq(report.failedCases(), 2 as u32);
    expect(approxEq(report.passRatePct(), 80.0, 1e-9)).toBe(true);
    expect(approxEq(report.passAtK(1), 0.8, 1e-9)).toBe(true);
    expect_eq(report.totalTokens(), 1500 as u64);
    expect_eq(report.totalCostMicroUsd(), 5000 as u64);
    expect_eq(report.totalLatencyMs(), 5500 as u64);

    // Sorted latencies: [100, 200, 300, 400, 500, 600, 700, 800, 900, 1000]
    // Nearest-rank P50 = 500ms, P95 = 1000ms
    expect_eq(report.p50LatencyMs(alloc)?, 500 as u64);
    expect_eq(report.p95LatencyMs(alloc)?, 1000 as u64);

    const md = report.formatMarkdownScorecard(alloc)?;
    defer alloc.free(md);
    expect(std.mem.indexOf(u8, md, "# Agent Eval Scorecard: ci-nightly-agents") != null).toBe(true);
    expect(std.mem.indexOf(u8, md, "**Passed**: 8 / 10 (80.00%)") != null).toBe(true);
    expect(std.mem.indexOf(u8, md, "P50=500ms, P95=1000ms") != null).toBe(true);
    expect(std.mem.indexOf(u8, md, "| case-01 | PASS | 100% | 3/3 |") != null).toBe(true);
    expect(std.mem.indexOf(u8, md, "| case-03 | FAIL | 66% | 2/3 |") != null).toBe(true);
    expect(std.mem.indexOf(u8, md, "missing required tool: search") != null).toBe(true);

    const js = report.formatJsonScorecard(alloc)?;
    defer alloc.free(js);
    expect(std.mem.indexOf(u8, js, "\"suite_name\":\"ci-nightly-agents\"") != null).toBe(true);
    expect(std.mem.indexOf(u8, js, "\"total_cases\":10") != null).toBe(true);
    expect(std.mem.indexOf(u8, js, "\"passed_cases\":8") != null).toBe(true);
    expect(std.mem.indexOf(u8, js, "\"failed_cases\":2") != null).toBe(true);
    expect(std.mem.indexOf(u8, js, "\"p50_latency_ms\":500") != null).toBe(true);
    expect(std.mem.indexOf(u8, js, "\"p95_latency_ms\":1000") != null).toBe(true);
    expect(std.mem.indexOf(u8, js, "\"failure_reasons\":[\"missing required tool: search\"]") != null).toBe(true);
});

test("5. @cap/agent-eval — Zero-leak std.heap.DebugAllocator RAII (~init() / deinit()) verification", () => {
    let gpa: std.heap.DebugAllocator(.{}) = .{};
    const alloc = gpa.allocator();

    {
        // 5a. Automatic scope-exit `~init()` without explicit `deinit()`
        let traj_auto = AgentTrajectory.init(alloc, "raii-auto-case")?;
        * = traj_auto.addStep(TrajectoryStep {
            thought: "Auto RAII thought",
            tool_name: "grep",
            tool_args_json: "{\"q\":\"raii\"}",
            tool_output: "match",
            tool_ok: true,
            input_tokens: 120,
            output_tokens: 80,
            cost_micro_usd: 300,
            latency_ms: 42,
        })?;
        traj_auto.setFinalOutput("RAII verified \"quoted\" output")?;

        const req: [1][]const u8 = ["grep"];
        let grade_auto = gradeTrajectory(alloc, &traj_auto, EvalExpectation {
            must_call_tools: req[0..],
            max_steps: 2,
            max_tokens: 500,
            require_all_tools_ok: true,
        })?;
        expect(grade_auto.passed).toBe(true);

        // 5b. Explicit `defer deinit()` + automatic `~init()` idempotency + suite clone + scorecards
        let report = EvalSuiteReport.init(alloc, "raii-suite \"v1\"\nline")?;
        defer report.deinit();

        report.addGrade(&grade_auto)?;
        expect_eq(report.totalCases(), 1 as u32);

        const md = report.formatMarkdownScorecard(alloc)?;
        alloc.free(md);

        const js = report.formatJsonScorecard(alloc)?;
        expect(std.mem.indexOf(u8, js, "raii-suite \\\"v1\\\"\\nline") != null).toBe(true);
        alloc.free(js);

        // 5c. Error path (invalid percentile) leaks zero bytes
        let bad_pct = false;
        * = report.percentileLatencyMs(alloc, 0) catch |e| {
            if (e == AgentEvalError.InvalidPercentile) {
                bad_pct = true;
            }
        };
        expect(bad_pct).toBe(true);

        // Manual double-deinit idempotency check
        traj_auto.deinit();
        traj_auto.deinit();
    }

    const leak_status = gpa.deinit();
    expect(leak_status == .ok).toBe(true);
});
