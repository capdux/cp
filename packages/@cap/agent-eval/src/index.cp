// @cap/agent-eval — Pure-CP offline Agent trajectory evaluator, declarative assertion grader,
// unbiased pass@k calculator, and CI Markdown/JSON scorecard generator.
// Zero external C/FFI deps, deterministic `~init()` / `deinit()` RAII.

const std = @import("std");

pub const AGENT_EVAL_SCHEMA_VERSION: u32 = 1;

const EMPTY_STR_LIST_BUF: [1][]const u8 = [""];
pub const EMPTY_STR_LIST: []const []const u8 = EMPTY_STR_LIST_BUF[0..0];

pub err AgentEvalError {
    OutOfMemory,
    InvalidPercentile,
}

// ============================================================================
// 1. Internal Formatting & Escaping Helpers
// ============================================================================

fn appendU64(out: *std.ArrayListUnmanaged(u8), alloc: std.mem.Allocator, value: u64): void! {
    let tmp: [32]u8 = undefined;
    const rendered = std.fmt.bufPrint(tmp[0..], "{d}", .{value}) catch return AgentEvalError.OutOfMemory;
    out.appendSlice(alloc, rendered) catch return AgentEvalError.OutOfMemory;
}

fn appendU32(out: *std.ArrayListUnmanaged(u8), alloc: std.mem.Allocator, value: u32): void! {
    appendU64(out, alloc, value as u64)?;
}

fn appendF64Fixed2(out: *std.ArrayListUnmanaged(u8), alloc: std.mem.Allocator, value: f64): void! {
    if (std.math.isNan(value) || std.math.isInf(value)) {
        out.appendSlice(alloc, "0.00") catch return AgentEvalError.OutOfMemory;
        return;
    }
    let tmp: [64]u8 = undefined;
    const rendered = std.fmt.bufPrint(tmp[0..], "{d:.2}", .{value}) catch return AgentEvalError.OutOfMemory;
    out.appendSlice(alloc, rendered) catch return AgentEvalError.OutOfMemory;
}

fn appendF64Fixed4(out: *std.ArrayListUnmanaged(u8), alloc: std.mem.Allocator, value: f64): void! {
    if (std.math.isNan(value) || std.math.isInf(value)) {
        out.appendSlice(alloc, "0.0000") catch return AgentEvalError.OutOfMemory;
        return;
    }
    let tmp: [64]u8 = undefined;
    const rendered = std.fmt.bufPrint(tmp[0..], "{d:.4}", .{value}) catch return AgentEvalError.OutOfMemory;
    out.appendSlice(alloc, rendered) catch return AgentEvalError.OutOfMemory;
}

fn appendJsonEscaped(out: *std.ArrayListUnmanaged(u8), alloc: std.mem.Allocator, s: []const u8): void! {
    out.append(alloc, '"') catch return AgentEvalError.OutOfMemory;
    let i: usize = 0;
    while (i < s.len) {
        const ch = s[i];
        if (ch == '"') {
            out.appendSlice(alloc, "\\\"") catch return AgentEvalError.OutOfMemory;
        } else if (ch == '\\') {
            out.appendSlice(alloc, "\\\\") catch return AgentEvalError.OutOfMemory;
        } else if (ch == 0x08) {
            out.appendSlice(alloc, "\\b") catch return AgentEvalError.OutOfMemory;
        } else if (ch == 0x0c) {
            out.appendSlice(alloc, "\\f") catch return AgentEvalError.OutOfMemory;
        } else if (ch == '\n') {
            out.appendSlice(alloc, "\\n") catch return AgentEvalError.OutOfMemory;
        } else if (ch == '\r') {
            out.appendSlice(alloc, "\\r") catch return AgentEvalError.OutOfMemory;
        } else if (ch == '\t') {
            out.appendSlice(alloc, "\\t") catch return AgentEvalError.OutOfMemory;
        } else if (ch < 0x20) {
            let esc: [6]u8 = undefined;
            const rendered = std.fmt.bufPrint(esc[0..], "\\u{x:0>4}", .{ch}) catch return AgentEvalError.OutOfMemory;
            out.appendSlice(alloc, rendered) catch return AgentEvalError.OutOfMemory;
        } else {
            out.append(alloc, ch) catch return AgentEvalError.OutOfMemory;
        }
        i += 1;
    }
    out.append(alloc, '"') catch return AgentEvalError.OutOfMemory;
}

fn appendMarkdownCellEscaped(out: *std.ArrayListUnmanaged(u8), alloc: std.mem.Allocator, s: []const u8): void! {
    let i: usize = 0;
    while (i < s.len) {
        const ch = s[i];
        if (ch == '|') {
            out.appendSlice(alloc, "\\|") catch return AgentEvalError.OutOfMemory;
        } else if (ch == '\n' || ch == '\r') {
            out.append(alloc, ' ') catch return AgentEvalError.OutOfMemory;
        } else {
            out.append(alloc, ch) catch return AgentEvalError.OutOfMemory;
        }
        i += 1;
    }
}

fn formatReasonPair(alloc: std.mem.Allocator, prefix: []const u8, value: []const u8): []const u8! {
    let buf: std.ArrayListUnmanaged(u8) = .empty;
    errdefer buf.deinit(alloc);
    buf.appendSlice(alloc, prefix) catch return AgentEvalError.OutOfMemory;
    buf.appendSlice(alloc, value) catch return AgentEvalError.OutOfMemory;
    const owned = buf.toOwnedSlice(alloc) catch return AgentEvalError.OutOfMemory;
    return owned;
}

fn formatReasonExceeded(
    alloc: std.mem.Allocator,
    metric: []const u8,
    actual: u64,
    limit: u64,
): []const u8! {
    let buf: std.ArrayListUnmanaged(u8) = .empty;
    errdefer buf.deinit(alloc);
    buf.appendSlice(alloc, metric) catch return AgentEvalError.OutOfMemory;
    buf.appendSlice(alloc, " ") catch return AgentEvalError.OutOfMemory;
    appendU64(&buf, alloc, actual)?;
    buf.appendSlice(alloc, " exceeded limit ") catch return AgentEvalError.OutOfMemory;
    appendU64(&buf, alloc, limit)?;
    const owned = buf.toOwnedSlice(alloc) catch return AgentEvalError.OutOfMemory;
    return owned;
}

fn sortU64Ascending(values: []u64) {
    // Insertion sort: deterministic, allocation-free, optimal for small/medium CI suites.
    let i: usize = 1;
    while (i < values.len) {
        const key = values[i];
        let j = i;
        while (j > 0 && values[j - 1] > key) {
            values[j] = values[j - 1];
            j -= 1;
        }
        values[j] = key;
        i += 1;
    }
}

// ============================================================================
// 2. Trajectory Recorder (`TrajectoryStep`, `AgentTrajectory`)
// ============================================================================

/// A single recorded reasoning / tool-invocation step inside an Agent trajectory.
pub struct TrajectoryStep {
    step_index: u32 = 0,
    thought: []const u8 = "",
    tool_name: []const u8 = "",
    tool_args_json: []const u8 = "",
    tool_output: []const u8 = "",
    tool_ok: bool = true,
    input_tokens: u32 = 0,
    output_tokens: u32 = 0,
    cost_micro_usd: u64 = 0,
    latency_ms: u64 = 0,

    pub fn totalTokens(): u64 {
        return (_.input_tokens as u64) + (_.output_tokens as u64);
    }

    fn freeOwned(*_, alloc: std.mem.Allocator) {
        alloc.free(_.thought);
        alloc.free(_.tool_name);
        alloc.free(_.tool_args_json);
        alloc.free(_.tool_output);
    }
}

/// Complete recorded offline Agent execution trajectory with deterministic RAII ownership.
pub struct AgentTrajectory {
    alloc: std.mem.Allocator,
    case_id: []const u8 = "",
    final_output: []const u8 = "",
    steps: std.ArrayListUnmanaged(TrajectoryStep) = .empty,
    active: bool = true,

    pub static fn init(alloc: std.mem.Allocator, case_id: []const u8): AgentTrajectory! {
        const owned_case_id = alloc.dupe(u8, case_id) catch return AgentEvalError.OutOfMemory;
        errdefer alloc.free(owned_case_id);
        const owned_output = alloc.dupe(u8, "") catch return AgentEvalError.OutOfMemory;
        return AgentTrajectory {
            alloc: alloc,
            case_id: owned_case_id,
            final_output: owned_output,
            steps: .empty,
            active: true,
        };
    }

    ~init() {
        if (_.active) {
            let i: usize = 0;
            while (i < _.steps.items.len) {
                _.steps.items[i].freeOwned(_.alloc);
                i += 1;
            }
            _.steps.deinit(_.alloc);
            _.alloc.free(_.case_id);
            _.alloc.free(_.final_output);
            _.case_id = "";
            _.final_output = "";
            _.active = false;
        }
    }

    pub fn deinit(*_) {
        _.~init();
    }

    /// Replaces the recorded final output string (owning an internal copy).
    pub fn setFinalOutput(*_, output: []const u8): void! {
        const owned = _.alloc.dupe(u8, output) catch return AgentEvalError.OutOfMemory;
        _.alloc.free(_.final_output);
        _.final_output = owned;
    }

    /// Appends a `TrajectoryStep`, cloning all string slices into trajectory-owned memory.
    /// If `step.step_index == 0`, assigns the sequential index automatically.
    /// Returns the assigned `step_index`.
    pub fn addStep(*_, step: TrajectoryStep): u32! {
        const owned_thought = _.alloc.dupe(u8, step.thought) catch return AgentEvalError.OutOfMemory;
        errdefer _.alloc.free(owned_thought);
        const owned_tool = _.alloc.dupe(u8, step.tool_name) catch return AgentEvalError.OutOfMemory;
        errdefer _.alloc.free(owned_tool);
        const owned_args = _.alloc.dupe(u8, step.tool_args_json) catch return AgentEvalError.OutOfMemory;
        errdefer _.alloc.free(owned_args);
        const owned_out = _.alloc.dupe(u8, step.tool_output) catch return AgentEvalError.OutOfMemory;
        errdefer _.alloc.free(owned_out);

        const assigned_idx: u32 = if (step.step_index == 0)
            (_.steps.items.len as u32)
        else
            step.step_index;

        _.steps.append(_.alloc, TrajectoryStep {
            step_index: assigned_idx,
            thought: owned_thought,
            tool_name: owned_tool,
            tool_args_json: owned_args,
            tool_output: owned_out,
            tool_ok: step.tool_ok,
            input_tokens: step.input_tokens,
            output_tokens: step.output_tokens,
            cost_micro_usd: step.cost_micro_usd,
            latency_ms: step.latency_ms,
        }) catch return AgentEvalError.OutOfMemory;

        return assigned_idx;
    }

    pub fn stepCount(): usize {
        return _.steps.items.len;
    }

    pub fn stepAt(idx: usize): TrajectoryStep? {
        if (idx >= _.steps.items.len) {
            return null;
        }
        return _.steps.items[idx];
    }

    pub fn totalInputTokens(): u64 {
        let sum: u64 = 0;
        let i: usize = 0;
        while (i < _.steps.items.len) {
            sum += _.steps.items[i].input_tokens as u64;
            i += 1;
        }
        return sum;
    }

    pub fn totalOutputTokens(): u64 {
        let sum: u64 = 0;
        let i: usize = 0;
        while (i < _.steps.items.len) {
            sum += _.steps.items[i].output_tokens as u64;
            i += 1;
        }
        return sum;
    }

    pub fn totalTokens(): u64 {
        let sum: u64 = 0;
        let i: usize = 0;
        while (i < _.steps.items.len) {
            sum += _.steps.items[i].totalTokens();
            i += 1;
        }
        return sum;
    }

    pub fn totalCostMicroUsd(): u64 {
        let sum: u64 = 0;
        let i: usize = 0;
        while (i < _.steps.items.len) {
            sum += _.steps.items[i].cost_micro_usd;
            i += 1;
        }
        return sum;
    }

    pub fn totalLatencyMs(): u64 {
        let sum: u64 = 0;
        let i: usize = 0;
        while (i < _.steps.items.len) {
            sum += _.steps.items[i].latency_ms;
            i += 1;
        }
        return sum;
    }

    pub fn toolCallCount(name: []const u8): u32 {
        let count: u32 = 0;
        let i: usize = 0;
        while (i < _.steps.items.len) {
            if (std.mem.eql(u8, _.steps.items[i].tool_name, name)) {
                count += 1;
            }
            i += 1;
        }
        return count;
    }

    pub fn allToolsSucceeded(): bool {
        let i: usize = 0;
        while (i < _.steps.items.len) {
            if (!_.steps.items[i].tool_ok) {
                return false;
            }
            i += 1;
        }
        return true;
    }
}

// ============================================================================
// 3. Declarative Assertion Grader (`EvalExpectation`, `CaseGrade`, `gradeTrajectory`)
// ============================================================================

/// Declarative expectations for grading an `AgentTrajectory`.
/// Zero values for `max_steps`, `max_tokens`, and `max_cost_micro_usd` mean unlimited.
pub struct EvalExpectation {
    must_call_tools: []const []const u8 = EMPTY_STR_LIST,
    must_not_call_tools: []const []const u8 = EMPTY_STR_LIST,
    output_contains: []const []const u8 = EMPTY_STR_LIST,
    output_not_contains: []const []const u8 = EMPTY_STR_LIST,
    max_steps: u32 = 0,
    max_tokens: u64 = 0,
    max_cost_micro_usd: u64 = 0,
    require_all_tools_ok: bool = false,
}

/// Deterministic grading result for a single `AgentTrajectory`.
pub struct CaseGrade {
    alloc: std.mem.Allocator,
    case_id: []const u8 = "",
    passed: bool = false,
    score_pct: u8 = 0,
    passed_checks: u32 = 0,
    total_checks: u32 = 0,
    total_steps: u32 = 0,
    total_tokens: u64 = 0,
    total_cost_micro_usd: u64 = 0,
    total_latency_ms: u64 = 0,
    failure_reasons: std.ArrayListUnmanaged([]const u8) = .empty,
    active: bool = true,

    ~init() {
        if (_.active) {
            let i: usize = 0;
            while (i < _.failure_reasons.items.len) {
                _.alloc.free(_.failure_reasons.items[i]);
                i += 1;
            }
            _.failure_reasons.deinit(_.alloc);
            _.alloc.free(_.case_id);
            _.case_id = "";
            _.active = false;
        }
    }

    pub fn deinit(*_) {
        _.~init();
    }

    pub fn failureCount(): usize {
        return _.failure_reasons.items.len;
    }

    pub fn failureAt(idx: usize): ([]const u8)? {
        if (idx >= _.failure_reasons.items.len) {
            return null;
        }
        return _.failure_reasons.items[idx];
    }
}

/// Internal owned case summary stored inside `EvalSuiteReport` (freed by `EvalSuiteReport.~init()`).
struct StoredCaseGrade {
    case_id: []const u8 = "",
    passed: bool = false,
    score_pct: u8 = 0,
    passed_checks: u32 = 0,
    total_checks: u32 = 0,
    total_steps: u32 = 0,
    total_tokens: u64 = 0,
    total_cost_micro_usd: u64 = 0,
    total_latency_ms: u64 = 0,
    failure_reasons: std.ArrayListUnmanaged([]const u8) = .empty,

    fn freeOwned(*_, alloc: std.mem.Allocator) {
        let i: usize = 0;
        while (i < _.failure_reasons.items.len) {
            alloc.free(_.failure_reasons.items[i]);
            i += 1;
        }
        _.failure_reasons.deinit(alloc);
        alloc.free(_.case_id);
        _.case_id = "";
    }

    static fn cloneFromCaseGrade(alloc: std.mem.Allocator, grade: *const CaseGrade): StoredCaseGrade! {
        const owned_case_id = alloc.dupe(u8, grade.case_id) catch return AgentEvalError.OutOfMemory;
        errdefer alloc.free(owned_case_id);

        let reasons: std.ArrayListUnmanaged([]const u8) = .empty;
        errdefer {
            let r: usize = 0;
            while (r < reasons.items.len) {
                alloc.free(reasons.items[r]);
                r += 1;
            }
            reasons.deinit(alloc);
        }

        let i: usize = 0;
        while (i < grade.failure_reasons.items.len) {
            const duped = alloc.dupe(u8, grade.failure_reasons.items[i]) catch return AgentEvalError.OutOfMemory;
            errdefer alloc.free(duped);
            reasons.append(alloc, duped) catch return AgentEvalError.OutOfMemory;
            i += 1;
        }

        return StoredCaseGrade {
            case_id: owned_case_id,
            passed: grade.passed,
            score_pct: grade.score_pct,
            passed_checks: grade.passed_checks,
            total_checks: grade.total_checks,
            total_steps: grade.total_steps,
            total_tokens: grade.total_tokens,
            total_cost_micro_usd: grade.total_cost_micro_usd,
            total_latency_ms: grade.total_latency_ms,
            failure_reasons: reasons,
        };
    }
}

/// Evaluates an `AgentTrajectory` against a declarative `EvalExpectation`.
pub fn gradeTrajectory(
    alloc: std.mem.Allocator,
    traj: *const AgentTrajectory,
    exp: EvalExpectation,
): CaseGrade! {
    const owned_case_id = alloc.dupe(u8, traj.case_id) catch return AgentEvalError.OutOfMemory;
    errdefer alloc.free(owned_case_id);

    let reasons: std.ArrayListUnmanaged([]const u8) = .empty;
    errdefer {
        let r: usize = 0;
        while (r < reasons.items.len) {
            alloc.free(reasons.items[r]);
            r += 1;
        }
        reasons.deinit(alloc);
    }

    let passed_checks: u32 = 0;
    let total_checks: u32 = 0;

    // 1. Required tools
    let i: usize = 0;
    while (i < exp.must_call_tools.len) {
        total_checks += 1;
        const req_tool = exp.must_call_tools[i];
        if (traj.toolCallCount(req_tool) > 0) {
            passed_checks += 1;
        } else {
            const msg = formatReasonPair(alloc, "missing required tool: ", req_tool)?;
            errdefer alloc.free(msg);
            reasons.append(alloc, msg) catch return AgentEvalError.OutOfMemory;
        }
        i += 1;
    }

    // 2. Forbidden tools
    i = 0;
    while (i < exp.must_not_call_tools.len) {
        total_checks += 1;
        const bad_tool = exp.must_not_call_tools[i];
        if (traj.toolCallCount(bad_tool) == 0) {
            passed_checks += 1;
        } else {
            const msg = formatReasonPair(alloc, "called forbidden tool: ", bad_tool)?;
            errdefer alloc.free(msg);
            reasons.append(alloc, msg) catch return AgentEvalError.OutOfMemory;
        }
        i += 1;
    }

    // 3. Required output substrings
    i = 0;
    while (i < exp.output_contains.len) {
        total_checks += 1;
        const needle = exp.output_contains[i];
        if (std.mem.indexOf(u8, traj.final_output, needle) != null) {
            passed_checks += 1;
        } else {
            const msg = formatReasonPair(alloc, "output missing required substring: ", needle)?;
            errdefer alloc.free(msg);
            reasons.append(alloc, msg) catch return AgentEvalError.OutOfMemory;
        }
        i += 1;
    }

    // 4. Forbidden output substrings
    i = 0;
    while (i < exp.output_not_contains.len) {
        total_checks += 1;
        const forbidden = exp.output_not_contains[i];
        if (std.mem.indexOf(u8, traj.final_output, forbidden) == null) {
            passed_checks += 1;
        } else {
            const msg = formatReasonPair(alloc, "output contains forbidden substring: ", forbidden)?;
            errdefer alloc.free(msg);
            reasons.append(alloc, msg) catch return AgentEvalError.OutOfMemory;
        }
        i += 1;
    }

    const total_steps = traj.stepCount() as u32;
    const total_tokens = traj.totalTokens();
    const total_cost = traj.totalCostMicroUsd();
    const total_latency = traj.totalLatencyMs();

    // 5. Step budget
    if (exp.max_steps > 0) {
        total_checks += 1;
        if (total_steps <= exp.max_steps) {
            passed_checks += 1;
        } else {
            const msg = formatReasonExceeded(alloc, "max_steps:", total_steps as u64, exp.max_steps as u64)?;
            errdefer alloc.free(msg);
            reasons.append(alloc, msg) catch return AgentEvalError.OutOfMemory;
        }
    }

    // 6. Token budget
    if (exp.max_tokens > 0) {
        total_checks += 1;
        if (total_tokens <= exp.max_tokens) {
            passed_checks += 1;
        } else {
            const msg = formatReasonExceeded(alloc, "max_tokens:", total_tokens, exp.max_tokens)?;
            errdefer alloc.free(msg);
            reasons.append(alloc, msg) catch return AgentEvalError.OutOfMemory;
        }
    }

    // 7. Cost budget
    if (exp.max_cost_micro_usd > 0) {
        total_checks += 1;
        if (total_cost <= exp.max_cost_micro_usd) {
            passed_checks += 1;
        } else {
            const msg = formatReasonExceeded(alloc, "max_cost_micro_usd:", total_cost, exp.max_cost_micro_usd)?;
            errdefer alloc.free(msg);
            reasons.append(alloc, msg) catch return AgentEvalError.OutOfMemory;
        }
    }

    // 8. Tool execution health
    if (exp.require_all_tools_ok) {
        total_checks += 1;
        if (traj.allToolsSucceeded()) {
            passed_checks += 1;
        } else {
            const msg = alloc.dupe(u8, "one or more tool invocations failed") catch return AgentEvalError.OutOfMemory;
            errdefer alloc.free(msg);
            reasons.append(alloc, msg) catch return AgentEvalError.OutOfMemory;
        }
    }

    const score_pct: u8 = if (total_checks == 0)
        (100 as u8)
    else
        ((((passed_checks as u64) * 100) / (total_checks as u64)) as u8);

    const passed = reasons.items.len == 0;

    return CaseGrade {
        alloc: alloc,
        case_id: owned_case_id,
        passed: passed,
        score_pct: score_pct,
        passed_checks: passed_checks,
        total_checks: total_checks,
        total_steps: total_steps,
        total_tokens: total_tokens,
        total_cost_micro_usd: total_cost,
        total_latency_ms: total_latency,
        failure_reasons: reasons,
        active: true,
    };
}

// ============================================================================
// 4. Suite Metrics, Unbiased `pass@k` & CI Scorecard (`EvalSuiteReport`)
// ============================================================================

/// Exact unbiased `pass@k` estimator: `1 - C(n - c, k) / C(n, k)`.
/// Computed via safe multiplicative ratios without factorial overflow.
pub fn computePassAtK(n: u32, c: u32, k: u32): f64 {
    if (n == 0 || k == 0 || c == 0) {
        return 0.0;
    }
    if (c >= n) {
        return 1.0;
    }
    const fail_count = n - c;
    if (fail_count < k) {
        return 1.0;
    }

    // Compute C(n - c, k) / C(n, k) = prod_{i=0}^{k-1} (n - c - i) / (n - i)
    let ratio: f64 = 1.0;
    let i: u32 = 0;
    while (i < k) {
        const numer = (fail_count - i) as f64;
        const denom = (n - i) as f64;
        ratio *= numer / denom;
        i += 1;
    }

    let result = 1.0 - ratio;
    if (result < 0.0) {
        result = 0.0;
    }
    if (result > 1.0) {
        result = 1.0;
    }
    return result;
}

/// Aggregated evaluation suite report with P50/P95 latency, `pass@k`, and CI Markdown/JSON scorecards.
pub struct EvalSuiteReport {
    alloc: std.mem.Allocator,
    suite_name: []const u8 = "",
    cases: std.ArrayListUnmanaged(StoredCaseGrade) = .empty,
    active: bool = true,

    pub static fn init(alloc: std.mem.Allocator, suite_name: []const u8): EvalSuiteReport! {
        const owned_name = alloc.dupe(u8, suite_name) catch return AgentEvalError.OutOfMemory;
        return EvalSuiteReport {
            alloc: alloc,
            suite_name: owned_name,
            cases: .empty,
            active: true,
        };
    }

    ~init() {
        if (_.active) {
            let i: usize = 0;
            while (i < _.cases.items.len) {
                _.cases.items[i].freeOwned(_.alloc);
                i += 1;
            }
            _.cases.deinit(_.alloc);
            _.alloc.free(_.suite_name);
            _.suite_name = "";
            _.active = false;
        }
    }

    pub fn deinit(*_) {
        _.~init();
    }

    /// Deep-clones a `CaseGrade` into the suite report.
    pub fn addGrade(*_, grade: *const CaseGrade): void! {
        let stored = StoredCaseGrade.cloneFromCaseGrade(_.alloc, grade)?;
        errdefer stored.freeOwned(_.alloc);
        _.cases.append(_.alloc, stored) catch return AgentEvalError.OutOfMemory;
    }

    /// Convenience helper: grades `traj` against `exp`, stores the grade, and returns `passed`.
    pub fn recordAndGrade(*_, traj: *const AgentTrajectory, exp: EvalExpectation): bool! {
        let grade = gradeTrajectory(_.alloc, traj, exp)?;
        defer grade.deinit();
        _.addGrade(&grade)?;
        return grade.passed;
    }

    pub fn totalCases(): u32 {
        return _.cases.items.len as u32;
    }

    pub fn passedCases(): u32 {
        let count: u32 = 0;
        let i: usize = 0;
        while (i < _.cases.items.len) {
            if (_.cases.items[i].passed) {
                count += 1;
            }
            i += 1;
        }
        return count;
    }

    pub fn failedCases(): u32 {
        return _.totalCases() - _.passedCases();
    }

    pub fn passRatePct(): f64 {
        const total = _.totalCases();
        if (total == 0) {
            return 0.0;
        }
        return ((_.passedCases() as f64) * 100.0) / (total as f64);
    }

    pub fn passAtK(k: u32): f64 {
        return computePassAtK(_.totalCases(), _.passedCases(), k);
    }

    pub fn averageScorePct(): f64 {
        const total = _.cases.items.len;
        if (total == 0) {
            return 0.0;
        }
        let sum: u64 = 0;
        let i: usize = 0;
        while (i < total) {
            sum += _.cases.items[i].score_pct as u64;
            i += 1;
        }
        return (sum as f64) / (total as f64);
    }

    pub fn totalTokens(): u64 {
        let sum: u64 = 0;
        let i: usize = 0;
        while (i < _.cases.items.len) {
            sum += _.cases.items[i].total_tokens;
            i += 1;
        }
        return sum;
    }

    pub fn totalCostMicroUsd(): u64 {
        let sum: u64 = 0;
        let i: usize = 0;
        while (i < _.cases.items.len) {
            sum += _.cases.items[i].total_cost_micro_usd;
            i += 1;
        }
        return sum;
    }

    pub fn totalLatencyMs(): u64 {
        let sum: u64 = 0;
        let i: usize = 0;
        while (i < _.cases.items.len) {
            sum += _.cases.items[i].total_latency_ms;
            i += 1;
        }
        return sum;
    }

    /// Computes nearest-rank percentile latency (pct in 1..100) across all graded cases.
    pub fn percentileLatencyMs(alloc: std.mem.Allocator, pct: u8): u64! {
        if (pct == 0 || pct > 100) {
            return AgentEvalError.InvalidPercentile;
        }
        const n = _.cases.items.len;
        if (n == 0) {
            return 0;
        }
        let buf = alloc.alloc(u64, n) catch return AgentEvalError.OutOfMemory;
        defer alloc.free(buf);

        let i: usize = 0;
        while (i < n) {
            buf[i] = _.cases.items[i].total_latency_ms;
            i += 1;
        }
        sortU64Ascending(buf);

        // Nearest-rank index: ceil(pct / 100 * n) - 1
        let rank = ((pct as usize) * n + 99) / 100;
        if (rank == 0) {
            rank = 1;
        }
        if (rank > n) {
            rank = n;
        }
        return buf[rank - 1];
    }

    pub fn p50LatencyMs(alloc: std.mem.Allocator): u64! {
        return _.percentileLatencyMs(alloc, 50);
    }

    pub fn p95LatencyMs(alloc: std.mem.Allocator): u64! {
        return _.percentileLatencyMs(alloc, 95);
    }

    /// Formats a GitHub-Flavored Markdown CI scorecard. Caller owns returned slice.
    pub fn formatMarkdownScorecard(alloc: std.mem.Allocator): []u8! {
        const p50 = _.p50LatencyMs(alloc)?;
        const p95 = _.p95LatencyMs(alloc)?;
        const total = _.totalCases();
        const passed = _.passedCases();
        const failed = _.failedCases();

        let out: std.ArrayListUnmanaged(u8) = .empty;
        errdefer out.deinit(alloc);

        out.appendSlice(alloc, "# Agent Eval Scorecard: ") catch return AgentEvalError.OutOfMemory;
        out.appendSlice(alloc, _.suite_name) catch return AgentEvalError.OutOfMemory;
        out.appendSlice(alloc, "\n\n") catch return AgentEvalError.OutOfMemory;

        out.appendSlice(alloc, "- **Passed**: ") catch return AgentEvalError.OutOfMemory;
        appendU32(&out, alloc, passed)?;
        out.appendSlice(alloc, " / ") catch return AgentEvalError.OutOfMemory;
        appendU32(&out, alloc, total)?;
        out.appendSlice(alloc, " (") catch return AgentEvalError.OutOfMemory;
        appendF64Fixed2(&out, alloc, _.passRatePct())?;
        out.appendSlice(alloc, "%) | **Failed**: ") catch return AgentEvalError.OutOfMemory;
        appendU32(&out, alloc, failed)?;
        out.appendSlice(alloc, "\n") catch return AgentEvalError.OutOfMemory;

        out.appendSlice(alloc, "- **pass@1**: ") catch return AgentEvalError.OutOfMemory;
        appendF64Fixed4(&out, alloc, _.passAtK(1))?;
        out.appendSlice(alloc, " | **Avg Score**: ") catch return AgentEvalError.OutOfMemory;
        appendF64Fixed2(&out, alloc, _.averageScorePct())?;
        out.appendSlice(alloc, "%\n") catch return AgentEvalError.OutOfMemory;

        out.appendSlice(alloc, "- **Latency**: P50=") catch return AgentEvalError.OutOfMemory;
        appendU64(&out, alloc, p50)?;
        out.appendSlice(alloc, "ms, P95=") catch return AgentEvalError.OutOfMemory;
        appendU64(&out, alloc, p95)?;
        out.appendSlice(alloc, "ms | **Tokens**: ") catch return AgentEvalError.OutOfMemory;
        appendU64(&out, alloc, _.totalTokens())?;
        out.appendSlice(alloc, " | **Cost (micro-USD)**: ") catch return AgentEvalError.OutOfMemory;
        appendU64(&out, alloc, _.totalCostMicroUsd())?;
        out.appendSlice(alloc, "\n\n") catch return AgentEvalError.OutOfMemory;

        out.appendSlice(alloc, "| Case ID | Status | Score | Checks | Steps | Tokens | Latency (ms) | Notes |\n") catch return AgentEvalError.OutOfMemory;
        out.appendSlice(alloc, "| --- | --- | --- | --- | --- | --- | --- | --- |\n") catch return AgentEvalError.OutOfMemory;

        let i: usize = 0;
        while (i < _.cases.items.len) {
            const c = &_.cases.items[i];
            out.appendSlice(alloc, "| ") catch return AgentEvalError.OutOfMemory;
            appendMarkdownCellEscaped(&out, alloc, c.case_id)?;
            out.appendSlice(alloc, " | ") catch return AgentEvalError.OutOfMemory;
            if (c.passed) {
                out.appendSlice(alloc, "PASS") catch return AgentEvalError.OutOfMemory;
            } else {
                out.appendSlice(alloc, "FAIL") catch return AgentEvalError.OutOfMemory;
            }
            out.appendSlice(alloc, " | ") catch return AgentEvalError.OutOfMemory;
            appendU32(&out, alloc, c.score_pct as u32)?;
            out.appendSlice(alloc, "% | ") catch return AgentEvalError.OutOfMemory;
            appendU32(&out, alloc, c.passed_checks)?;
            out.appendSlice(alloc, "/") catch return AgentEvalError.OutOfMemory;
            appendU32(&out, alloc, c.total_checks)?;
            out.appendSlice(alloc, " | ") catch return AgentEvalError.OutOfMemory;
            appendU32(&out, alloc, c.total_steps)?;
            out.appendSlice(alloc, " | ") catch return AgentEvalError.OutOfMemory;
            appendU64(&out, alloc, c.total_tokens)?;
            out.appendSlice(alloc, " | ") catch return AgentEvalError.OutOfMemory;
            appendU64(&out, alloc, c.total_latency_ms)?;
            out.appendSlice(alloc, " | ") catch return AgentEvalError.OutOfMemory;
            if (c.failure_reasons.items.len == 0) {
                out.appendSlice(alloc, "-") catch return AgentEvalError.OutOfMemory;
            } else {
                let r: usize = 0;
                while (r < c.failure_reasons.items.len) {
                    if (r > 0) {
                        out.appendSlice(alloc, "; ") catch return AgentEvalError.OutOfMemory;
                    }
                    appendMarkdownCellEscaped(&out, alloc, c.failure_reasons.items[r])?;
                    r += 1;
                }
            }
            out.appendSlice(alloc, " |\n") catch return AgentEvalError.OutOfMemory;
            i += 1;
        }

        const owned = out.toOwnedSlice(alloc) catch return AgentEvalError.OutOfMemory;
        return owned;
    }

    /// Formats a machine-readable JSON CI scorecard. Caller owns returned slice.
    pub fn formatJsonScorecard(alloc: std.mem.Allocator): []u8! {
        const p50 = _.p50LatencyMs(alloc)?;
        const p95 = _.p95LatencyMs(alloc)?;

        let out: std.ArrayListUnmanaged(u8) = .empty;
        errdefer out.deinit(alloc);

        out.appendSlice(alloc, "{\"schema_version\":") catch return AgentEvalError.OutOfMemory;
        appendU32(&out, alloc, AGENT_EVAL_SCHEMA_VERSION)?;
        out.appendSlice(alloc, ",\"suite_name\":") catch return AgentEvalError.OutOfMemory;
        appendJsonEscaped(&out, alloc, _.suite_name)?;
        out.appendSlice(alloc, ",\"total_cases\":") catch return AgentEvalError.OutOfMemory;
        appendU32(&out, alloc, _.totalCases())?;
        out.appendSlice(alloc, ",\"passed_cases\":") catch return AgentEvalError.OutOfMemory;
        appendU32(&out, alloc, _.passedCases())?;
        out.appendSlice(alloc, ",\"failed_cases\":") catch return AgentEvalError.OutOfMemory;
        appendU32(&out, alloc, _.failedCases())?;
        out.appendSlice(alloc, ",\"pass_rate_pct\":") catch return AgentEvalError.OutOfMemory;
        appendF64Fixed2(&out, alloc, _.passRatePct())?;
        out.appendSlice(alloc, ",\"pass_at_1\":") catch return AgentEvalError.OutOfMemory;
        appendF64Fixed4(&out, alloc, _.passAtK(1))?;
        out.appendSlice(alloc, ",\"average_score_pct\":") catch return AgentEvalError.OutOfMemory;
        appendF64Fixed2(&out, alloc, _.averageScorePct())?;
        out.appendSlice(alloc, ",\"p50_latency_ms\":") catch return AgentEvalError.OutOfMemory;
        appendU64(&out, alloc, p50)?;
        out.appendSlice(alloc, ",\"p95_latency_ms\":") catch return AgentEvalError.OutOfMemory;
        appendU64(&out, alloc, p95)?;
        out.appendSlice(alloc, ",\"total_tokens\":") catch return AgentEvalError.OutOfMemory;
        appendU64(&out, alloc, _.totalTokens())?;
        out.appendSlice(alloc, ",\"total_cost_micro_usd\":") catch return AgentEvalError.OutOfMemory;
        appendU64(&out, alloc, _.totalCostMicroUsd())?;
        out.appendSlice(alloc, ",\"total_latency_ms\":") catch return AgentEvalError.OutOfMemory;
        appendU64(&out, alloc, _.totalLatencyMs())?;
        out.appendSlice(alloc, ",\"cases\":[") catch return AgentEvalError.OutOfMemory;

        let i: usize = 0;
        while (i < _.cases.items.len) {
            if (i > 0) {
                out.append(alloc, ',') catch return AgentEvalError.OutOfMemory;
            }
            const c = &_.cases.items[i];
            out.appendSlice(alloc, "{\"case_id\":") catch return AgentEvalError.OutOfMemory;
            appendJsonEscaped(&out, alloc, c.case_id)?;
            out.appendSlice(alloc, ",\"passed\":") catch return AgentEvalError.OutOfMemory;
            if (c.passed) {
                out.appendSlice(alloc, "true") catch return AgentEvalError.OutOfMemory;
            } else {
                out.appendSlice(alloc, "false") catch return AgentEvalError.OutOfMemory;
            }
            out.appendSlice(alloc, ",\"score_pct\":") catch return AgentEvalError.OutOfMemory;
            appendU32(&out, alloc, c.score_pct as u32)?;
            out.appendSlice(alloc, ",\"passed_checks\":") catch return AgentEvalError.OutOfMemory;
            appendU32(&out, alloc, c.passed_checks)?;
            out.appendSlice(alloc, ",\"total_checks\":") catch return AgentEvalError.OutOfMemory;
            appendU32(&out, alloc, c.total_checks)?;
            out.appendSlice(alloc, ",\"total_steps\":") catch return AgentEvalError.OutOfMemory;
            appendU32(&out, alloc, c.total_steps)?;
            out.appendSlice(alloc, ",\"total_tokens\":") catch return AgentEvalError.OutOfMemory;
            appendU64(&out, alloc, c.total_tokens)?;
            out.appendSlice(alloc, ",\"total_cost_micro_usd\":") catch return AgentEvalError.OutOfMemory;
            appendU64(&out, alloc, c.total_cost_micro_usd)?;
            out.appendSlice(alloc, ",\"total_latency_ms\":") catch return AgentEvalError.OutOfMemory;
            appendU64(&out, alloc, c.total_latency_ms)?;
            out.appendSlice(alloc, ",\"failure_reasons\":[") catch return AgentEvalError.OutOfMemory;

            let r: usize = 0;
            while (r < c.failure_reasons.items.len) {
                if (r > 0) {
                    out.append(alloc, ',') catch return AgentEvalError.OutOfMemory;
                }
                appendJsonEscaped(&out, alloc, c.failure_reasons.items[r])?;
                r += 1;
            }
            out.appendSlice(alloc, "]}") catch return AgentEvalError.OutOfMemory;
            i += 1;
        }

        out.appendSlice(alloc, "]}") catch return AgentEvalError.OutOfMemory;
        const owned = out.toOwnedSlice(alloc) catch return AgentEvalError.OutOfMemory;
        return owned;
    }
}
