// Origin: Pure-CP Stdlib (cap:harness — Agent Harness Orchestration Engine)
// Zero external C/FFI dependencies, deterministic RAII (~init) cleanup,
// designed for standalone CP agents and Capdux 0B-hibernation multi-tenant runtimes.

const std = @import("std");

pub const CHECKPOINT_SCHEMA_VERSION: u32 = 1;

const FNV1A_OFFSET_BASIS: u64 = 0xCBF29CE484222325;
const FNV1A_PRIME: u64 = 0x00000100000001B3;
const LOOP_RING_CAPACITY: usize = 64;

pub err HarnessError {
    OutOfMemory,
    InvalidTransition,
    StepNotFound,
    DependencyNotMet,
    InvalidApprovalState,
    InvalidCheckpoint,
    DuplicateTaskId,
    TaskNotFound,
    InvalidHandoff,
}

// ============================================================================
// Internal Utility Helpers
// ============================================================================

fn satAddU64(a: u64, b: u64): u64 {
    if (a > 0xFFFFFFFFFFFFFFFF - b) {
        return 0xFFFFFFFFFFFFFFFF;
    }
    return a + b;
}

fn satAddU32(a: u32, b: u32): u32 {
    if (a > 0xFFFFFFFF - b) {
        return 0xFFFFFFFF;
    }
    return a + b;
}

pub fn fnv1a64(data: []const u8): u64 {
    let h: u64 = FNV1A_OFFSET_BASIS;
    let i: usize = 0;
    while (i < data.len) {
        h = (h ^ (data[i] as u64)) *% FNV1A_PRIME;
        i += 1;
    }
    return h;
}

fn dupeBytes(alloc: std.mem.Allocator, src: []const u8): []u8! {
    if (src.len == 0) {
        return "";
    }
    return alloc.dupe(u8, src) catch return HarnessError.OutOfMemory;
}

fn freeBytes(alloc: std.mem.Allocator, buf: []u8) {
    if (buf.len > 0) {
        alloc.free(buf);
    }
}

fn replaceBytes(alloc: std.mem.Allocator, old: []u8, src: []const u8): []u8! {
    const next = dupeBytes(alloc, src)?;
    freeBytes(alloc, old);
    return next;
}

fn appendStr(alloc: std.mem.Allocator, out: *std.ArrayListUnmanaged(u8), s: []const u8): void! {
    out.appendSlice(alloc, s) catch return HarnessError.OutOfMemory;
}

fn appendByte(alloc: std.mem.Allocator, out: *std.ArrayListUnmanaged(u8), c: u8): void! {
    out.append(alloc, c) catch return HarnessError.OutOfMemory;
}

fn appendU64Decimal(alloc: std.mem.Allocator, out: *std.ArrayListUnmanaged(u8), val: u64): void! {
    if (val == 0) {
        appendByte(alloc, out, '0')?;
        return;
    }
    let tmp: [24]u8 = [0; 24];
    let n: usize = 0;
    let v = val;
    while (v > 0) {
        tmp[n] = ('0' + ((v % 10) as u8));
        v = v / 10;
        n += 1;
    }
    while (n > 0) {
        n -= 1;
        appendByte(alloc, out, tmp[n])?;
    }
}

fn appendJsonString(alloc: std.mem.Allocator, out: *std.ArrayListUnmanaged(u8), s: []const u8): void! {
    appendByte(alloc, out, '"')?;
    let i: usize = 0;
    while (i < s.len) {
        const c = s[i];
        if (c == '"') {
            appendStr(alloc, out, "\\\"")?;
        } else if (c == '\\') {
            appendStr(alloc, out, "\\\\")?;
        } else if (c == '\n') {
            appendStr(alloc, out, "\\n")?;
        } else if (c == '\r') {
            appendStr(alloc, out, "\\r")?;
        } else if (c == '\t') {
            appendStr(alloc, out, "\\t")?;
        } else if (c < 0x20) {
            const hex = "0123456789abcdef";
            appendStr(alloc, out, "\\u00")?;
            appendByte(alloc, out, hex[(c >> 4) & 0x0F])?;
            appendByte(alloc, out, hex[c & 0x0F])?;
        } else {
            appendByte(alloc, out, c)?;
        }
        i += 1;
    }
    appendByte(alloc, out, '"')?;
}

fn appendBoolJson(alloc: std.mem.Allocator, out: *std.ArrayListUnmanaged(u8), v: bool): void! {
    if (v) {
        appendStr(alloc, out, "true")?;
    } else {
        appendStr(alloc, out, "false")?;
    }
}

// ============================================================================
// 1. Guardrails & Loop / Budget Circuit Breakers
// ============================================================================

/// Structured circuit-breaker verdict returned by `BudgetGuard` and `LoopGuard`.
pub enum GuardVerdict {
    Allow,
    Warn,
    Halt: []const u8,

    pub fn isAllow(): bool {
        match (_) {
            GuardVerdict.Allow => return true,
            else => return false,
        }
    }

    pub fn isWarn(): bool {
        match (_) {
            GuardVerdict.Warn => return true,
            else => return false,
        }
    }

    pub fn isHalt(): bool {
        match (_) {
            GuardVerdict.Halt => return true,
            else => return false,
        }
    }

    pub fn haltReason(): ([]const u8)? {
        match (_) {
            GuardVerdict.Halt(reason) => return reason,
            else => return null,
        }
    }
}

/// Multi-dimensional execution budget for a Harness run (`0` disables a dimension).
pub struct HarnessBudget {
    max_steps: u32 = 50,
    max_tokens: u64 = 200000,
    max_wall_ms: u64 = 300000,
    max_consecutive_errors: u32 = 5,
    max_repeated_tool_calls: u32 = 3,
    soft_warn_pct: u8 = 80,
}

fn reachedSoftThreshold(used: u64, limit: u64, pct: u8): bool {
    if (limit == 0 || pct == 0 || pct >= 100) {
        return false;
    }
    const p = pct as u64;
    const threshold = (limit / 100) * p + ((limit % 100) * p + 99) / 100;
    return used >= threshold;
}

/// Tracks step, token, wall-clock, and consecutive error ceilings with Warn/Halt circuit breaking.
pub struct BudgetGuard {
    budget: HarnessBudget,
    steps_used: u32 = 0,
    tokens_used: u64 = 0,
    wall_ms_used: u64 = 0,
    consecutive_errors: u32 = 0,

    pub static fn init(budget: HarnessBudget): BudgetGuard {
        return BudgetGuard {
            budget: budget,
            steps_used: 0,
            tokens_used: 0,
            wall_ms_used: 0,
            consecutive_errors: 0,
        };
    }

    pub fn reset(*_) {
        _.steps_used = 0;
        _.tokens_used = 0;
        _.wall_ms_used = 0;
        _.consecutive_errors = 0;
    }

    pub fn recordSuccess(*_) {
        _.consecutive_errors = 0;
    }

    pub fn recordError(*_): GuardVerdict {
        _.consecutive_errors = satAddU32(_.consecutive_errors, 1);
        return _.check();
    }

    /// Records a single harness step's resource consumption and evaluates guardrails.
    pub fn recordStep(*_, tokens: u64, elapsed_ms: u64, is_error: bool): GuardVerdict {
        _.steps_used = satAddU32(_.steps_used, 1);
        _.tokens_used = satAddU64(_.tokens_used, tokens);
        _.wall_ms_used = satAddU64(_.wall_ms_used, elapsed_ms);
        if (is_error) {
            _.consecutive_errors = satAddU32(_.consecutive_errors, 1);
        } else {
            _.consecutive_errors = 0;
        }
        return _.check();
    }

    /// Evaluates all hard ceilings and soft warning thresholds.
    pub fn check(): GuardVerdict {
        if (_.budget.max_consecutive_errors > 0 && _.consecutive_errors >= _.budget.max_consecutive_errors) {
            return GuardVerdict.Halt("consecutive_error_storm");
        }
        if (_.budget.max_steps > 0 && _.steps_used >= _.budget.max_steps) {
            return GuardVerdict.Halt("step_budget_exhausted");
        }
        if (_.budget.max_tokens > 0 && _.tokens_used >= _.budget.max_tokens) {
            return GuardVerdict.Halt("token_budget_exhausted");
        }
        if (_.budget.max_wall_ms > 0 && _.wall_ms_used >= _.budget.max_wall_ms) {
            return GuardVerdict.Halt("wall_time_budget_exhausted");
        }

        const pct = _.budget.soft_warn_pct;
        if (
            reachedSoftThreshold(_.steps_used as u64, _.budget.max_steps as u64, pct) ||
            reachedSoftThreshold(_.tokens_used, _.budget.max_tokens, pct) ||
            reachedSoftThreshold(_.wall_ms_used, _.budget.max_wall_ms, pct)
        ) {
            return GuardVerdict.Warn;
        }
        if (_.budget.max_consecutive_errors >= 2 && _.consecutive_errors + 1 == _.budget.max_consecutive_errors) {
            return GuardVerdict.Warn;
        }
        return GuardVerdict.Allow;
    }

    pub fn remainingSteps(): u32 {
        if (_.budget.max_steps == 0 || _.steps_used >= _.budget.max_steps) {
            return 0;
        }
        return _.budget.max_steps - _.steps_used;
    }

    pub fn remainingTokens(): u64 {
        if (_.budget.max_tokens == 0 || _.tokens_used >= _.budget.max_tokens) {
            return 0;
        }
        return _.budget.max_tokens - _.tokens_used;
    }
}

/// Compact 128-bit signature of a tool call `(tool_hash, args_hash)`.
pub struct ToolCallSig {
    tool_hash: u64 = 0,
    args_hash: u64 = 0,

    pub static fn fromBytes(tool: []const u8, args: []const u8): ToolCallSig {
        return ToolCallSig {
            tool_hash: fnv1a64(tool),
            args_hash: fnv1a64(args),
        };
    }

    pub static fn fromHash(tool: []const u8, args_hash: u64): ToolCallSig {
        return ToolCallSig {
            tool_hash: fnv1a64(tool),
            args_hash: args_hash,
        };
    }

    pub fn eql(other: ToolCallSig): bool {
        return _.tool_hash == other.tool_hash && _.args_hash == other.args_hash;
    }
}

/// Zero-alloc fixed ring-buffer loop guard detecting repeated identical `(tool, args_hash)`
/// calls (`A-A-A`) and ping-pong deadlocks (`A-B-A-B`).
pub struct LoopGuard {
    ring: [64]ToolCallSig = [ToolCallSig {}; 64],
    write_pos: usize = 0,
    count: usize = 0,
    max_repeated_tool_calls: u32 = 3,
    max_ping_pong_cycles: u32 = 2,

    pub static fn init(max_repeated_tool_calls: u32): LoopGuard {
        const clamped_rep = if (max_repeated_tool_calls < 2) 2 as u32 else max_repeated_tool_calls;
        return LoopGuard {
            ring: [ToolCallSig {}; 64],
            write_pos: 0,
            count: 0,
            max_repeated_tool_calls: clamped_rep,
            max_ping_pong_cycles: 2,
        };
    }

    pub static fn initWithPingPong(max_repeated_tool_calls: u32, max_ping_pong_cycles: u32): LoopGuard {
        const clamped_rep = if (max_repeated_tool_calls < 2) 2 as u32 else max_repeated_tool_calls;
        const clamped_pp = if (max_ping_pong_cycles < 2) 2 as u32 else max_ping_pong_cycles;
        return LoopGuard {
            ring: [ToolCallSig {}; 64],
            write_pos: 0,
            count: 0,
            max_repeated_tool_calls: clamped_rep,
            max_ping_pong_cycles: clamped_pp,
        };
    }

    pub fn reset(*_) {
        _.write_pos = 0;
        _.count = 0;
    }

    fn recentAt(back: usize): ToolCallSig {
        const idx = (_.write_pos + LOOP_RING_CAPACITY - 1 - back) % LOOP_RING_CAPACITY;
        return _.ring[idx];
    }

    pub fn recordCall(*_, tool: []const u8, args: []const u8): GuardVerdict {
        return _.recordSig(ToolCallSig.fromBytes(tool, args));
    }

    pub fn recordCallHash(*_, tool: []const u8, args_hash: u64): GuardVerdict {
        return _.recordSig(ToolCallSig.fromHash(tool, args_hash));
    }

    pub fn recordSig(*_, sig: ToolCallSig): GuardVerdict {
        _.ring[_.write_pos] = sig;
        _.write_pos = (_.write_pos + 1) % LOOP_RING_CAPACITY;
        if (_.count < LOOP_RING_CAPACITY) {
            _.count += 1;
        }

        // 1. Check consecutive identical (tool, args_hash) repeats
        let consecutive: u32 = 1;
        let back: usize = 1;
        while (back < _.count && consecutive < _.max_repeated_tool_calls) {
            if (_.recentAt(back).eql(sig)) {
                consecutive += 1;
                back += 1;
            } else {
                break;
            }
        }
        if (consecutive >= _.max_repeated_tool_calls) {
            return GuardVerdict.Halt("repeated_tool_call_loop");
        }

        // 2. Check A-B-A-B ping-pong cycles
        const needed: usize = (_.max_ping_pong_cycles as usize) * 2;
        if (_.count >= needed && needed >= 4) {
            const b = _.recentAt(0);
            const a = _.recentAt(1);
            if (!a.eql(b)) {
                let is_pp = true;
                let k: usize = 2;
                while (k < needed) {
                    const expected = if ((k % 2) == 0) b else a;
                    if (!_.recentAt(k).eql(expected)) {
                        is_pp = false;
                        break;
                    }
                    k += 1;
                }
                if (is_pp) {
                    return GuardVerdict.Halt("ping_pong_tool_loop");
                }
            }
        }

        // 3. Soft warning one call before hitting the repeat ceiling
        if (_.max_repeated_tool_calls >= 3 && consecutive + 1 == _.max_repeated_tool_calls) {
            return GuardVerdict.Warn;
        }

        return GuardVerdict.Allow;
    }
}

// ============================================================================
// 2. StateGraph / Plan-Execute-Verify Engine
// ============================================================================

/// High-level orchestration phase of a `HarnessGraph`.
pub enum HarnessPhase: u8 {
    Plan = 0,
    Execute = 1,
    Critique = 2,
    Verify = 3,
    WaitingApproval = 4,
    Completed = 5,
    Failed = 6,
    Halted = 7,
}

pub fn harnessPhaseName(p: HarnessPhase): []const u8 {
    return switch (p) {
        HarnessPhase.Plan => "Plan",
        HarnessPhase.Execute => "Execute",
        HarnessPhase.Critique => "Critique",
        HarnessPhase.Verify => "Verify",
        HarnessPhase.WaitingApproval => "WaitingApproval",
        HarnessPhase.Completed => "Completed",
        HarnessPhase.Failed => "Failed",
        HarnessPhase.Halted => "Halted",
    };
}

pub fn harnessPhaseFromName(name: []const u8): HarnessPhase? {
    if (std.mem.eql(u8, name, "Plan")) return HarnessPhase.Plan;
    if (std.mem.eql(u8, name, "Execute")) return HarnessPhase.Execute;
    if (std.mem.eql(u8, name, "Critique")) return HarnessPhase.Critique;
    if (std.mem.eql(u8, name, "Verify")) return HarnessPhase.Verify;
    if (std.mem.eql(u8, name, "WaitingApproval")) return HarnessPhase.WaitingApproval;
    if (std.mem.eql(u8, name, "Completed")) return HarnessPhase.Completed;
    if (std.mem.eql(u8, name, "Failed")) return HarnessPhase.Failed;
    if (std.mem.eql(u8, name, "Halted")) return HarnessPhase.Halted;
    return null;
}

/// Execution status of an individual `PlanStep`.
pub enum StepStatus: u8 {
    Pending = 0,
    Running = 1,
    Succeeded = 2,
    Failed = 3,
    Skipped = 4,
    NeedsApproval = 5,
}

pub fn stepStatusName(s: StepStatus): []const u8 {
    return switch (s) {
        StepStatus.Pending => "Pending",
        StepStatus.Running => "Running",
        StepStatus.Succeeded => "Succeeded",
        StepStatus.Failed => "Failed",
        StepStatus.Skipped => "Skipped",
        StepStatus.NeedsApproval => "NeedsApproval",
    };
}

pub fn stepStatusFromName(name: []const u8): StepStatus? {
    if (std.mem.eql(u8, name, "Pending")) return StepStatus.Pending;
    if (std.mem.eql(u8, name, "Running")) return StepStatus.Running;
    if (std.mem.eql(u8, name, "Succeeded")) return StepStatus.Succeeded;
    if (std.mem.eql(u8, name, "Failed")) return StepStatus.Failed;
    if (std.mem.eql(u8, name, "Skipped")) return StepStatus.Skipped;
    if (std.mem.eql(u8, name, "NeedsApproval")) return StepStatus.NeedsApproval;
    return null;
}

/// Built-in Harness workflow preset identifier.
pub enum HarnessPreset: u8 {
    Custom = 0,
    DeepResearch = 1,
    CodingLoop = 2,
    BrowserUse = 3,
}

pub fn harnessPresetName(p: HarnessPreset): []const u8 {
    return switch (p) {
        HarnessPreset.Custom => "Custom",
        HarnessPreset.DeepResearch => "DeepResearch",
        HarnessPreset.CodingLoop => "CodingLoop",
        HarnessPreset.BrowserUse => "BrowserUse",
    };
}

pub fn harnessPresetFromName(name: []const u8): HarnessPreset? {
    if (std.mem.eql(u8, name, "Custom")) return HarnessPreset.Custom;
    if (std.mem.eql(u8, name, "DeepResearch")) return HarnessPreset.DeepResearch;
    if (std.mem.eql(u8, name, "CodingLoop")) return HarnessPreset.CodingLoop;
    if (std.mem.eql(u8, name, "BrowserUse")) return HarnessPreset.BrowserUse;
    return null;
}

/// A single planned step inside `HarnessGraph`.
pub struct PlanStep {
    id: u32 = 0,
    title: []u8 = "",
    tool_or_agent: []u8 = "",
    status: StepStatus = StepStatus.Pending,
    retries: u32 = 0,
    max_retries: u32 = 1,
    output: []u8 = "",
    error_msg: []u8 = "",
    depends_on_id: u32 = 0,
    requires_approval: bool = false,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        freeBytes(alloc, _.title);
        _.title = "";
        freeBytes(alloc, _.tool_or_agent);
        _.tool_or_agent = "";
        freeBytes(alloc, _.output);
        _.output = "";
        freeBytes(alloc, _.error_msg);
        _.error_msg = "";
    }
}

/// Plan-Execute-Critique-Verify StateGraph with transition guards, retry loops,
/// human-in-the-loop approval pause, budget/loop circuit breakers, and RAII cleanup.
pub struct HarnessGraph {
    alloc: std.mem.Allocator,
    task_id: []u8 = "",
    goal: []u8 = "",
    preset: HarnessPreset = HarnessPreset.Custom,
    phase: HarnessPhase = HarnessPhase.Plan,
    cursor: usize = 0,
    next_step_id: u32 = 1,
    critique_count: u32 = 0,
    max_critiques: u32 = 3,
    approval_step_id: u32 = 0,
    approval_reason: []u8 = "",
    halt_reason: []u8 = "",
    budget_guard: BudgetGuard = BudgetGuard.init(HarnessBudget {}),
    loop_guard: LoopGuard = LoopGuard.init(3),
    steps: std.ArrayListUnmanaged(PlanStep) = .empty,
    active: bool = false,

    pub static fn init(
        alloc: std.mem.Allocator,
        task_id: []const u8,
        goal: []const u8,
        budget: HarnessBudget,
    ): HarnessGraph! {
        const owned_id = dupeBytes(alloc, task_id)?;
        errdefer freeBytes(alloc, owned_id);
        const owned_goal = dupeBytes(alloc, goal)?;
        errdefer freeBytes(alloc, owned_goal);

        return HarnessGraph {
            alloc: alloc,
            task_id: owned_id,
            goal: owned_goal,
            preset: HarnessPreset.Custom,
            phase: HarnessPhase.Plan,
            cursor: 0,
            next_step_id: 1,
            critique_count: 0,
            max_critiques: 3,
            approval_step_id: 0,
            approval_reason: "",
            halt_reason: "",
            budget_guard: BudgetGuard.init(budget),
            loop_guard: LoopGuard.init(budget.max_repeated_tool_calls),
            steps: .empty,
            active: true,
        };
    }

    ~init() {
        if (_.active) {
            let i: usize = 0;
            while (i < _.steps.items.len) {
                let s = *_.steps.items[i];
                s.deinit(_.alloc);
                i += 1;
            }
            _.steps.deinit(_.alloc);
            freeBytes(_.alloc, _.task_id);
            _.task_id = "";
            freeBytes(_.alloc, _.goal);
            _.goal = "";
            freeBytes(_.alloc, _.approval_reason);
            _.approval_reason = "";
            freeBytes(_.alloc, _.halt_reason);
            _.halt_reason = "";
            _.active = false;
        }
    }

    pub fn deinit(*_) {
        _.~init();
    }

    pub fn stepCount(): usize {
        return _.steps.items.len;
    }

    fn findStepIndex(step_id: u32): usize? {
        let i: usize = 0;
        while (i < _.steps.items.len) {
            if (_.steps.items[i].id == step_id) {
                return i;
            }
            i += 1;
        }
        return null;
    }

    pub fn getStep(step_id: u32): PlanStep? {
        const idx = _.findStepIndex(step_id) orelse return null;
        return _.steps.items[idx];
    }

    /// Registers a new step with no dependency and returns its assigned `step_id`.
    pub fn addStep(
        *_,
        title: []const u8,
        tool_or_agent: []const u8,
        max_retries: u32,
    ): u32! {
        return _.addStepWithDep(title, tool_or_agent, max_retries, 0, false);
    }

    /// Registers a new step with an optional upstream `depends_on_id` (`0` = none) and approval gate.
    pub fn addStepWithDep(
        *_,
        title: []const u8,
        tool_or_agent: []const u8,
        max_retries: u32,
        depends_on_id: u32,
        requires_approval: bool,
    ): u32! {
        if (depends_on_id != 0 && _.findStepIndex(depends_on_id) == null) {
            return HarnessError.StepNotFound;
        }
        const owned_title = dupeBytes(_.alloc, title)?;
        errdefer freeBytes(_.alloc, owned_title);
        const owned_tool = dupeBytes(_.alloc, tool_or_agent)?;
        errdefer freeBytes(_.alloc, owned_tool);

        const id = _.next_step_id;
        _.next_step_id = satAddU32(_.next_step_id, 1);

        const step = PlanStep {
            id: id,
            title: owned_title,
            tool_or_agent: owned_tool,
            status: StepStatus.Pending,
            retries: 0,
            max_retries: max_retries,
            output: "",
            error_msg: "",
            depends_on_id: depends_on_id,
            requires_approval: requires_approval,
        };
        _.steps.append(_.alloc, step) catch return HarnessError.OutOfMemory;
        return id;
    }

    /// Transition guard defining valid phase edges in the Harness state machine.
    pub fn canTransition(target: HarnessPhase): bool {
        if (_.phase == target) {
            return true;
        }
        // Terminal states cannot transition elsewhere
        if (
            _.phase == HarnessPhase.Completed ||
            _.phase == HarnessPhase.Failed ||
            _.phase == HarnessPhase.Halted
        ) {
            return false;
        }
        // Any non-terminal state may transition to Halted or Failed
        if (target == HarnessPhase.Halted || target == HarnessPhase.Failed) {
            return true;
        }
        return switch (_.phase) {
            HarnessPhase.Plan => target == HarnessPhase.Execute || target == HarnessPhase.WaitingApproval,
            HarnessPhase.Execute => target == HarnessPhase.Critique || target == HarnessPhase.Verify || target == HarnessPhase.WaitingApproval || target == HarnessPhase.Plan,
            HarnessPhase.Critique => target == HarnessPhase.Execute || target == HarnessPhase.Plan || target == HarnessPhase.Verify,
            HarnessPhase.Verify => target == HarnessPhase.Completed || target == HarnessPhase.Critique,
            HarnessPhase.WaitingApproval => target == HarnessPhase.Execute,
            else => false,
        };
    }

    /// Transitions to `target` if permitted by `canTransition`, else returns `InvalidTransition`.
    pub fn transitionTo(*_, target: HarnessPhase): void! {
        if (!_.canTransition(target)) {
            return HarnessError.InvalidTransition;
        }
        _.phase = target;
    }

    fn isDependencyMet(step: PlanStep): bool {
        if (step.depends_on_id == 0) {
            return true;
        }
        const dep_idx = _.findStepIndex(step.depends_on_id) orelse return false;
        const dep_st = _.steps.items[dep_idx].status;
        return dep_st == StepStatus.Succeeded || dep_st == StepStatus.Skipped;
    }

    /// Returns the `id` of the first `Pending` step whose dependency is satisfied, or `null`.
    pub fn nextRunnableStep(): u32? {
        let i: usize = 0;
        while (i < _.steps.items.len) {
            const s = _.steps.items[i];
            if (s.status == StepStatus.Pending && _.isDependencyMet(s)) {
                return s.id;
            }
            i += 1;
        }
        return null;
    }

    /// Returns true if every registered step is either `Succeeded` or `Skipped`.
    pub fn allStepsResolved(): bool {
        let i: usize = 0;
        while (i < _.steps.items.len) {
            const st = _.steps.items[i].status;
            if (st != StepStatus.Succeeded && st != StepStatus.Skipped) {
                return false;
            }
            i += 1;
        }
        return true;
    }

    /// Starts execution of `step_id`. If the step requires human approval, pauses in `WaitingApproval`.
    pub fn startStep(*_, step_id: u32): void! {
        const idx = _.findStepIndex(step_id) orelse return HarnessError.StepNotFound;
        if (!_.isDependencyMet(_.steps.items[idx])) {
            return HarnessError.DependencyNotMet;
        }
        if (_.steps.items[idx].requires_approval) {
            _.requestApproval(step_id, "step_requires_human_approval")?;
            return;
        }
        _.transitionTo(HarnessPhase.Execute)?;
        _.steps.items[idx].status = StepStatus.Running;
        _.cursor = idx;
    }

    /// Marks `step_id` as `Succeeded`, stores its output, updates budget, and halts if budget exhausted.
    pub fn completeStep(
        *_,
        step_id: u32,
        output: []const u8,
        tokens: u64,
        elapsed_ms: u64,
    ): GuardVerdict! {
        const idx = _.findStepIndex(step_id) orelse return HarnessError.StepNotFound;
        _.steps.items[idx].output = replaceBytes(_.alloc, _.steps.items[idx].output, output)?;
        _.steps.items[idx].error_msg = replaceBytes(_.alloc, _.steps.items[idx].error_msg, "")?;
        _.steps.items[idx].status = StepStatus.Succeeded;
        _.cursor = idx + 1;

        const verdict = _.budget_guard.recordStep(tokens, elapsed_ms, false);
        if (reason := verdict.haltReason()) {
            _.halt(reason)?;
        }
        return verdict;
    }

    /// Records a step failure. If `retries < max_retries`, increments `retries`, resets step to `Pending`,
    /// and enters `Critique` for recovery; otherwise marks step `Failed` and transitions graph to `Failed`.
    pub fn failStep(
        *_,
        step_id: u32,
        err_msg: []const u8,
        tokens: u64,
        elapsed_ms: u64,
    ): GuardVerdict! {
        const idx = _.findStepIndex(step_id) orelse return HarnessError.StepNotFound;
        _.steps.items[idx].error_msg = replaceBytes(_.alloc, _.steps.items[idx].error_msg, err_msg)?;
        _.steps.items[idx].retries = satAddU32(_.steps.items[idx].retries, 1);

        const verdict = _.budget_guard.recordStep(tokens, elapsed_ms, true);
        if (reason := verdict.haltReason()) {
            _.steps.items[idx].status = StepStatus.Failed;
            _.halt(reason)?;
            return verdict;
        }

        if (_.steps.items[idx].retries <= _.steps.items[idx].max_retries) {
            _.steps.items[idx].status = StepStatus.Pending;
            _.transitionTo(HarnessPhase.Critique)?;
        } else {
            _.steps.items[idx].status = StepStatus.Failed;
            _.transitionTo(HarnessPhase.Failed)?;
        }
        return verdict;
    }

    /// Marks `step_id` as `Skipped` with an explanatory note.
    pub fn skipStep(*_, step_id: u32, reason: []const u8): void! {
        const idx = _.findStepIndex(step_id) orelse return HarnessError.StepNotFound;
        _.steps.items[idx].output = replaceBytes(_.alloc, _.steps.items[idx].output, reason)?;
        _.steps.items[idx].status = StepStatus.Skipped;
    }

    /// Checks a tool invocation against `LoopGuard`; automatically halts the graph if a loop is detected.
    pub fn recordToolCall(*_, tool: []const u8, args: []const u8): GuardVerdict! {
        const verdict = _.loop_guard.recordCall(tool, args);
        if (reason := verdict.haltReason()) {
            _.halt(reason)?;
        }
        return verdict;
    }

    /// Resolves a `Critique` phase and re-enters `Execute` to retry `retry_step_id`.
    pub fn resolveCritique(*_, retry_step_id: u32): void! {
        if (_.phase != HarnessPhase.Critique) {
            return HarnessError.InvalidTransition;
        }
        const idx = _.findStepIndex(retry_step_id) orelse return HarnessError.StepNotFound;
        _.critique_count = satAddU32(_.critique_count, 1);
        if (_.critique_count > _.max_critiques) {
            _.steps.items[idx].status = StepStatus.Failed;
            _.transitionTo(HarnessPhase.Failed)?;
            return;
        }
        _.steps.items[idx].status = StepStatus.Pending;
        _.cursor = idx;
        _.transitionTo(HarnessPhase.Execute)?;
    }

    /// Pauses execution in `WaitingApproval` (ready for 0B Capdux hibernation) for `step_id`.
    pub fn requestApproval(*_, step_id: u32, reason: []const u8): void! {
        const idx = _.findStepIndex(step_id) orelse return HarnessError.StepNotFound;
        _.transitionTo(HarnessPhase.WaitingApproval)?;
        _.steps.items[idx].status = StepStatus.NeedsApproval;
        _.approval_step_id = step_id;
        _.cursor = idx;
        _.approval_reason = replaceBytes(_.alloc, _.approval_reason, reason)?;
    }

    /// Resumes from `WaitingApproval`. If `approved == true`, unlocks the step and returns to `Execute`;
    /// if `approved == false`, marks the step `Failed` and halts the graph.
    pub fn resumeApproval(*_, approved: bool): void! {
        if (_.phase != HarnessPhase.WaitingApproval) {
            return HarnessError.InvalidApprovalState;
        }
        const step_id = _.approval_step_id;
        const idx = _.findStepIndex(step_id) orelse return HarnessError.StepNotFound;
        _.approval_step_id = 0;
        _.approval_reason = replaceBytes(_.alloc, _.approval_reason, "")?;

        if (approved) {
            _.steps.items[idx].requires_approval = false;
            _.steps.items[idx].status = StepStatus.Pending;
            _.transitionTo(HarnessPhase.Execute)?;
        } else {
            _.steps.items[idx].status = StepStatus.Failed;
            _.steps.items[idx].error_msg = replaceBytes(_.alloc, _.steps.items[idx].error_msg, "approval_rejected")?;
            _.halt("approval_rejected")?;
        }
    }

    /// Enters `Verify` phase once all steps are resolved (`Succeeded` or `Skipped`).
    pub fn beginVerify(*_): void! {
        if (!_.allStepsResolved()) {
            return HarnessError.InvalidTransition;
        }
        _.transitionTo(HarnessPhase.Verify)?;
    }

    /// Completes `Verify` phase: `passed == true` -> `Completed`; `passed == false` -> `Critique` or `Failed`.
    pub fn completeVerify(*_, passed: bool, critique_note: []const u8): void! {
        if (_.phase != HarnessPhase.Verify) {
            return HarnessError.InvalidTransition;
        }
        if (passed) {
            _.transitionTo(HarnessPhase.Completed)?;
        } else if (_.critique_count < _.max_critiques) {
            _.halt_reason = replaceBytes(_.alloc, _.halt_reason, critique_note)?;
            _.transitionTo(HarnessPhase.Critique)?;
        } else {
            _.halt_reason = replaceBytes(_.alloc, _.halt_reason, critique_note)?;
            _.transitionTo(HarnessPhase.Failed)?;
        }
    }

    /// Immediately halts the harness with `reason`.
    pub fn halt(*_, reason: []const u8): void! {
        _.halt_reason = replaceBytes(_.alloc, _.halt_reason, reason)?;
        _.phase = HarnessPhase.Halted;
    }

    /// Serializes the full graph, steps, cursor, approval state, and budget to JSON for 0B hibernation.
    pub fn serializeCheckpointJson(alloc: std.mem.Allocator): []u8! {
        return encodeGraphCheckpointJson(alloc, _);
    }

    /// Restores a `HarnessGraph` deterministically from a checkpoint JSON payload.
    pub static fn restoreCheckpointJson(alloc: std.mem.Allocator, json: []const u8): HarnessGraph! {
        return decodeGraphCheckpointJson(alloc, json);
    }
}

// ============================================================================
// 3. Checkpoint Serialization (0B Capdux Hibernation & SQLite Resume)
// ============================================================================

/// Owned checkpoint container holding metadata and serialized JSON snapshot with `~init()` RAII.
pub struct HarnessCheckpoint {
    alloc: std.mem.Allocator,
    version: u32 = CHECKPOINT_SCHEMA_VERSION,
    task_id: []u8 = "",
    phase: HarnessPhase = HarnessPhase.Plan,
    cursor: usize = 0,
    payload_json: []u8 = "",
    active: bool = false,

    pub static fn capture(alloc: std.mem.Allocator, graph: *const HarnessGraph): HarnessCheckpoint! {
        const json = serializeCheckpointJson(alloc, graph)?;
        errdefer freeBytes(alloc, json);
        const owned_id = dupeBytes(alloc, graph.task_id)?;
        errdefer freeBytes(alloc, owned_id);

        return HarnessCheckpoint {
            alloc: alloc,
            version: CHECKPOINT_SCHEMA_VERSION,
            task_id: owned_id,
            phase: graph.phase,
            cursor: graph.cursor,
            payload_json: json,
            active: true,
        };
    }

    pub fn restore(alloc: std.mem.Allocator): HarnessGraph! {
        return restoreCheckpointJson(alloc, _.payload_json);
    }

    ~init() {
        if (_.active) {
            freeBytes(_.alloc, _.task_id);
            _.task_id = "";
            freeBytes(_.alloc, _.payload_json);
            _.payload_json = "";
            _.active = false;
        }
    }

    pub fn deinit(*_) {
        _.~init();
    }
}

/// Serializes full `HarnessGraph` state to a deterministic, self-contained JSON document.
pub fn serializeCheckpointJson(alloc: std.mem.Allocator, graph: *const HarnessGraph): []u8! {
    return encodeGraphCheckpointJson(alloc, graph);
}

fn encodeGraphCheckpointJson(alloc: std.mem.Allocator, graph: *const HarnessGraph): []u8! {
    let out: std.ArrayListUnmanaged(u8) = .empty;
    errdefer out.deinit(alloc);

    appendStr(alloc, *out, "{\"version\":")?;
    appendU64Decimal(alloc, *out, CHECKPOINT_SCHEMA_VERSION as u64)?;
    appendStr(alloc, *out, ",\"task_id\":")?;
    appendJsonString(alloc, *out, graph.task_id)?;
    appendStr(alloc, *out, ",\"goal\":")?;
    appendJsonString(alloc, *out, graph.goal)?;
    appendStr(alloc, *out, ",\"preset\":")?;
    appendJsonString(alloc, *out, harnessPresetName(graph.preset))?;
    appendStr(alloc, *out, ",\"phase\":")?;
    appendJsonString(alloc, *out, harnessPhaseName(graph.phase))?;
    appendStr(alloc, *out, ",\"cursor\":")?;
    appendU64Decimal(alloc, *out, graph.cursor as u64)?;
    appendStr(alloc, *out, ",\"next_step_id\":")?;
    appendU64Decimal(alloc, *out, graph.next_step_id as u64)?;
    appendStr(alloc, *out, ",\"critique_count\":")?;
    appendU64Decimal(alloc, *out, graph.critique_count as u64)?;
    appendStr(alloc, *out, ",\"max_critiques\":")?;
    appendU64Decimal(alloc, *out, graph.max_critiques as u64)?;
    appendStr(alloc, *out, ",\"approval_step_id\":")?;
    appendU64Decimal(alloc, *out, graph.approval_step_id as u64)?;
    appendStr(alloc, *out, ",\"approval_reason\":")?;
    appendJsonString(alloc, *out, graph.approval_reason)?;
    appendStr(alloc, *out, ",\"halt_reason\":")?;
    appendJsonString(alloc, *out, graph.halt_reason)?;

    // Budget + usage snapshot
    const b = graph.budget_guard.budget;
    const bg = graph.budget_guard;
    appendStr(alloc, *out, ",\"budget\":{\"max_steps\":")?;
    appendU64Decimal(alloc, *out, b.max_steps as u64)?;
    appendStr(alloc, *out, ",\"max_tokens\":")?;
    appendU64Decimal(alloc, *out, b.max_tokens)?;
    appendStr(alloc, *out, ",\"max_wall_ms\":")?;
    appendU64Decimal(alloc, *out, b.max_wall_ms)?;
    appendStr(alloc, *out, ",\"max_consecutive_errors\":")?;
    appendU64Decimal(alloc, *out, b.max_consecutive_errors as u64)?;
    appendStr(alloc, *out, ",\"max_repeated_tool_calls\":")?;
    appendU64Decimal(alloc, *out, b.max_repeated_tool_calls as u64)?;
    appendStr(alloc, *out, ",\"soft_warn_pct\":")?;
    appendU64Decimal(alloc, *out, b.soft_warn_pct as u64)?;
    appendStr(alloc, *out, ",\"steps_used\":")?;
    appendU64Decimal(alloc, *out, bg.steps_used as u64)?;
    appendStr(alloc, *out, ",\"tokens_used\":")?;
    appendU64Decimal(alloc, *out, bg.tokens_used)?;
    appendStr(alloc, *out, ",\"wall_ms_used\":")?;
    appendU64Decimal(alloc, *out, bg.wall_ms_used)?;
    appendStr(alloc, *out, ",\"consecutive_errors\":")?;
    appendU64Decimal(alloc, *out, bg.consecutive_errors as u64)?;
    appendByte(alloc, *out, '}')?;

    // Steps array
    appendStr(alloc, *out, ",\"steps\":[")?;
    let i: usize = 0;
    while (i < graph.steps.items.len) {
        if (i > 0) {
            appendByte(alloc, *out, ',')?;
        }
        const s = graph.steps.items[i];
        appendStr(alloc, *out, "{\"id\":")?;
        appendU64Decimal(alloc, *out, s.id as u64)?;
        appendStr(alloc, *out, ",\"title\":")?;
        appendJsonString(alloc, *out, s.title)?;
        appendStr(alloc, *out, ",\"tool_or_agent\":")?;
        appendJsonString(alloc, *out, s.tool_or_agent)?;
        appendStr(alloc, *out, ",\"status\":")?;
        appendJsonString(alloc, *out, stepStatusName(s.status))?;
        appendStr(alloc, *out, ",\"retries\":")?;
        appendU64Decimal(alloc, *out, s.retries as u64)?;
        appendStr(alloc, *out, ",\"max_retries\":")?;
        appendU64Decimal(alloc, *out, s.max_retries as u64)?;
        appendStr(alloc, *out, ",\"depends_on_id\":")?;
        appendU64Decimal(alloc, *out, s.depends_on_id as u64)?;
        appendStr(alloc, *out, ",\"requires_approval\":")?;
        appendBoolJson(alloc, *out, s.requires_approval)?;
        appendStr(alloc, *out, ",\"output\":")?;
        appendJsonString(alloc, *out, s.output)?;
        appendStr(alloc, *out, ",\"error_msg\":")?;
        appendJsonString(alloc, *out, s.error_msg)?;
        appendByte(alloc, *out, '}')?;
        i += 1;
    }
    appendStr(alloc, *out, "]}")?;

    return out.toOwnedSlice(alloc) catch return HarnessError.OutOfMemory;
}

// Minimal, strict, zero-dep JSON cursor for deterministic checkpoint restoration.
struct JsonCursor {
    src: []const u8,
    pos: usize = 0,

    fn skipWs(*_) {
        while (_.pos < _.src.len) {
            const c = _.src[_.pos];
            if (c == ' ' || c == '\t' || c == '\n' || c == '\r') {
                _.pos += 1;
            } else {
                break;
            }
        }
    }

    fn peek(*_): u8? {
        _.skipWs();
        if (_.pos >= _.src.len) {
            return null;
        }
        return _.src[_.pos];
    }

    fn expectByte(*_, expected: u8): void! {
        _.skipWs();
        if (_.pos >= _.src.len || _.src[_.pos] != expected) {
            return HarnessError.InvalidCheckpoint;
        }
        _.pos += 1;
    }

    fn parseU64(*_): u64! {
        _.skipWs();
        if (_.pos >= _.src.len) {
            return HarnessError.InvalidCheckpoint;
        }
        const start = _.pos;
        let val: u64 = 0;
        while (_.pos < _.src.len) {
            const c = _.src[_.pos];
            if (c >= '0' && c <= '9') {
                const digit = (c - '0') as u64;
                if (val > (0xFFFFFFFFFFFFFFFF - digit) / 10) {
                    return HarnessError.InvalidCheckpoint;
                }
                val = val * 10 + digit;
                _.pos += 1;
            } else {
                break;
            }
        }
        if (_.pos == start) {
            return HarnessError.InvalidCheckpoint;
        }
        return val;
    }

    fn parseBool(*_): bool! {
        _.skipWs();
        if (_.pos + 4 <= _.src.len && std.mem.eql(u8, _.src[_.pos..(_.pos + 4)], "true")) {
            _.pos += 4;
            return true;
        }
        if (_.pos + 5 <= _.src.len && std.mem.eql(u8, _.src[_.pos..(_.pos + 5)], "false")) {
            _.pos += 5;
            return false;
        }
        return HarnessError.InvalidCheckpoint;
    }

    fn parseHexNibble(c: u8): u8? {
        if (c >= '0' && c <= '9') return c - '0';
        if (c >= 'a' && c <= 'f') return c - 'a' + 10;
        if (c >= 'A' && c <= 'F') return c - 'A' + 10;
        return null;
    }

    fn parseString(*_, alloc: std.mem.Allocator): []u8! {
        _.expectByte('"')?;
        let out: std.ArrayListUnmanaged(u8) = .empty;
        errdefer out.deinit(alloc);

        while (_.pos < _.src.len) {
            const c = _.src[_.pos];
            _.pos += 1;
            if (c == '"') {
                if (out.items.len == 0) {
                    out.deinit(alloc);
                    return "";
                }
                return out.toOwnedSlice(alloc) catch return HarnessError.OutOfMemory;
            }
            if (c == '\\') {
                if (_.pos >= _.src.len) {
                    return HarnessError.InvalidCheckpoint;
                }
                const esc = _.src[_.pos];
                _.pos += 1;
                if (esc == '"') {
                    appendByte(alloc, *out, '"')?;
                } else if (esc == '\\') {
                    appendByte(alloc, *out, '\\')?;
                } else if (esc == '/') {
                    appendByte(alloc, *out, '/')?;
                } else if (esc == 'n') {
                    appendByte(alloc, *out, '\n')?;
                } else if (esc == 'r') {
                    appendByte(alloc, *out, '\r')?;
                } else if (esc == 't') {
                    appendByte(alloc, *out, '\t')?;
                } else if (esc == 'u') {
                    if (_.pos + 4 > _.src.len) {
                        return HarnessError.InvalidCheckpoint;
                    }
                    const n0 = parseHexNibble(_.src[_.pos]) orelse return HarnessError.InvalidCheckpoint;
                    const n1 = parseHexNibble(_.src[_.pos + 1]) orelse return HarnessError.InvalidCheckpoint;
                    const n2 = parseHexNibble(_.src[_.pos + 2]) orelse return HarnessError.InvalidCheckpoint;
                    const n3 = parseHexNibble(_.src[_.pos + 3]) orelse return HarnessError.InvalidCheckpoint;
                    _.pos += 4;
                    const code: u16 = ((n0 as u16) << 12) | ((n1 as u16) << 8) | ((n2 as u16) << 4) | (n3 as u16);
                    appendByte(alloc, *out, (code & 0xFF) as u8)?;
                } else {
                    return HarnessError.InvalidCheckpoint;
                }
            } else {
                appendByte(alloc, *out, c)?;
            }
        }
        return HarnessError.InvalidCheckpoint;
    }

    fn skipValue(*_, alloc: std.mem.Allocator): void! {
        const ch = _.peek() orelse return HarnessError.InvalidCheckpoint;
        if (ch == '"') {
            const tmp = _.parseString(alloc)?;
            freeBytes(alloc, tmp);
            return;
        }
        if (ch == 't' || ch == 'f') {
            const _b = _.parseBool()?;
            return;
        }
        if (ch == 'n') {
            if (_.pos + 4 <= _.src.len && std.mem.eql(u8, _.src[_.pos..(_.pos + 4)], "null")) {
                _.pos += 4;
                return;
            }
            return HarnessError.InvalidCheckpoint;
        }
        if (ch == '{') {
            _.pos += 1;
            if ((_.peek() orelse 0) == '}') {
                _.pos += 1;
                return;
            }
            while (true) {
                const k = _.parseString(alloc)?;
                freeBytes(alloc, k);
                _.expectByte(':')?;
                _.skipValue(alloc)?;
                const next = _.peek() orelse return HarnessError.InvalidCheckpoint;
                if (next == ',') {
                    _.pos += 1;
                } else if (next == '}') {
                    _.pos += 1;
                    return;
                } else {
                    return HarnessError.InvalidCheckpoint;
                }
            }
        }
        if (ch == '[') {
            _.pos += 1;
            if ((_.peek() orelse 0) == ']') {
                _.pos += 1;
                return;
            }
            while (true) {
                _.skipValue(alloc)?;
                const next = _.peek() orelse return HarnessError.InvalidCheckpoint;
                if (next == ',') {
                    _.pos += 1;
                } else if (next == ']') {
                    _.pos += 1;
                    return;
                } else {
                    return HarnessError.InvalidCheckpoint;
                }
            }
        }
        const _num = _.parseU64()?;
    }
}

fn parseBudgetObject(cur: *JsonCursor, alloc: std.mem.Allocator, bg: *BudgetGuard): void! {
    cur.expectByte('{')?;
    if ((cur.peek() orelse 0) == '}') {
        cur.pos += 1;
        return;
    }
    while (true) {
        const key = cur.parseString(alloc)?;
        defer freeBytes(alloc, key);
        cur.expectByte(':')?;

        if (std.mem.eql(u8, key, "max_steps")) {
            bg.budget.max_steps = (cur.parseU64()?) as u32;
        } else if (std.mem.eql(u8, key, "max_tokens")) {
            bg.budget.max_tokens = cur.parseU64()?;
        } else if (std.mem.eql(u8, key, "max_wall_ms")) {
            bg.budget.max_wall_ms = cur.parseU64()?;
        } else if (std.mem.eql(u8, key, "max_consecutive_errors")) {
            bg.budget.max_consecutive_errors = (cur.parseU64()?) as u32;
        } else if (std.mem.eql(u8, key, "max_repeated_tool_calls")) {
            bg.budget.max_repeated_tool_calls = (cur.parseU64()?) as u32;
        } else if (std.mem.eql(u8, key, "soft_warn_pct")) {
            bg.budget.soft_warn_pct = (cur.parseU64()?) as u8;
        } else if (std.mem.eql(u8, key, "steps_used")) {
            bg.steps_used = (cur.parseU64()?) as u32;
        } else if (std.mem.eql(u8, key, "tokens_used")) {
            bg.tokens_used = cur.parseU64()?;
        } else if (std.mem.eql(u8, key, "wall_ms_used")) {
            bg.wall_ms_used = cur.parseU64()?;
        } else if (std.mem.eql(u8, key, "consecutive_errors")) {
            bg.consecutive_errors = (cur.parseU64()?) as u32;
        } else {
            cur.skipValue(alloc)?;
        }

        const next = cur.peek() orelse return HarnessError.InvalidCheckpoint;
        if (next == ',') {
            cur.pos += 1;
        } else if (next == '}') {
            cur.pos += 1;
            return;
        } else {
            return HarnessError.InvalidCheckpoint;
        }
    }
}

fn parsePlanStepObject(cur: *JsonCursor, alloc: std.mem.Allocator): PlanStep! {
    cur.expectByte('{')?;
    let step = PlanStep {};
    errdefer step.deinit(alloc);

    if ((cur.peek() orelse 0) == '}') {
        cur.pos += 1;
        return step;
    }
    while (true) {
        const key = cur.parseString(alloc)?;
        defer freeBytes(alloc, key);
        cur.expectByte(':')?;

        if (std.mem.eql(u8, key, "id")) {
            step.id = (cur.parseU64()?) as u32;
        } else if (std.mem.eql(u8, key, "title")) {
            const v = cur.parseString(alloc)?;
            freeBytes(alloc, step.title);
            step.title = v;
        } else if (std.mem.eql(u8, key, "tool_or_agent")) {
            const v = cur.parseString(alloc)?;
            freeBytes(alloc, step.tool_or_agent);
            step.tool_or_agent = v;
        } else if (std.mem.eql(u8, key, "status")) {
            const v = cur.parseString(alloc)?;
            defer freeBytes(alloc, v);
            step.status = stepStatusFromName(v) orelse return HarnessError.InvalidCheckpoint;
        } else if (std.mem.eql(u8, key, "retries")) {
            step.retries = (cur.parseU64()?) as u32;
        } else if (std.mem.eql(u8, key, "max_retries")) {
            step.max_retries = (cur.parseU64()?) as u32;
        } else if (std.mem.eql(u8, key, "depends_on_id")) {
            step.depends_on_id = (cur.parseU64()?) as u32;
        } else if (std.mem.eql(u8, key, "requires_approval")) {
            step.requires_approval = cur.parseBool()?;
        } else if (std.mem.eql(u8, key, "output")) {
            const v = cur.parseString(alloc)?;
            freeBytes(alloc, step.output);
            step.output = v;
        } else if (std.mem.eql(u8, key, "error_msg")) {
            const v = cur.parseString(alloc)?;
            freeBytes(alloc, step.error_msg);
            step.error_msg = v;
        } else {
            cur.skipValue(alloc)?;
        }

        const next = cur.peek() orelse return HarnessError.InvalidCheckpoint;
        if (next == ',') {
            cur.pos += 1;
        } else if (next == '}') {
            cur.pos += 1;
            return step;
        } else {
            return HarnessError.InvalidCheckpoint;
        }
    }
}

/// Restores a `HarnessGraph` deterministically from a checkpoint JSON document.
pub fn restoreCheckpointJson(alloc: std.mem.Allocator, json: []const u8): HarnessGraph! {
    return decodeGraphCheckpointJson(alloc, json);
}

fn decodeGraphCheckpointJson(alloc: std.mem.Allocator, json: []const u8): HarnessGraph! {
    let cur = JsonCursor { src: json, pos: 0 };
    cur.expectByte('{')?;

    let graph = HarnessGraph.init(alloc, "", "", HarnessBudget {})?;
    errdefer graph.deinit();

    let saw_version = false;
    let version: u32 = 0;

    if ((cur.peek() orelse 0) == '}') {
        return HarnessError.InvalidCheckpoint;
    }

    while (true) {
        const key = cur.parseString(alloc)?;
        defer freeBytes(alloc, key);
        cur.expectByte(':')?;

        if (std.mem.eql(u8, key, "version")) {
            version = (cur.parseU64()?) as u32;
            saw_version = true;
        } else if (std.mem.eql(u8, key, "task_id")) {
            const v = cur.parseString(alloc)?;
            freeBytes(alloc, graph.task_id);
            graph.task_id = v;
        } else if (std.mem.eql(u8, key, "goal")) {
            const v = cur.parseString(alloc)?;
            freeBytes(alloc, graph.goal);
            graph.goal = v;
        } else if (std.mem.eql(u8, key, "preset")) {
            const v = cur.parseString(alloc)?;
            defer freeBytes(alloc, v);
            graph.preset = harnessPresetFromName(v) orelse return HarnessError.InvalidCheckpoint;
        } else if (std.mem.eql(u8, key, "phase")) {
            const v = cur.parseString(alloc)?;
            defer freeBytes(alloc, v);
            graph.phase = harnessPhaseFromName(v) orelse return HarnessError.InvalidCheckpoint;
        } else if (std.mem.eql(u8, key, "cursor")) {
            graph.cursor = (cur.parseU64()?) as usize;
        } else if (std.mem.eql(u8, key, "next_step_id")) {
            graph.next_step_id = (cur.parseU64()?) as u32;
        } else if (std.mem.eql(u8, key, "critique_count")) {
            graph.critique_count = (cur.parseU64()?) as u32;
        } else if (std.mem.eql(u8, key, "max_critiques")) {
            graph.max_critiques = (cur.parseU64()?) as u32;
        } else if (std.mem.eql(u8, key, "approval_step_id")) {
            graph.approval_step_id = (cur.parseU64()?) as u32;
        } else if (std.mem.eql(u8, key, "approval_reason")) {
            const v = cur.parseString(alloc)?;
            freeBytes(alloc, graph.approval_reason);
            graph.approval_reason = v;
        } else if (std.mem.eql(u8, key, "halt_reason")) {
            const v = cur.parseString(alloc)?;
            freeBytes(alloc, graph.halt_reason);
            graph.halt_reason = v;
        } else if (std.mem.eql(u8, key, "budget")) {
            parseBudgetObject(*cur, alloc, *graph.budget_guard)?;
            graph.loop_guard = LoopGuard.init(graph.budget_guard.budget.max_repeated_tool_calls);
        } else if (std.mem.eql(u8, key, "steps")) {
            cur.expectByte('[')?;
            if ((cur.peek() orelse 0) == ']') {
                cur.pos += 1;
            } else {
                while (true) {
                    const step = parsePlanStepObject(*cur, alloc)?;
                    graph.steps.append(alloc, step) catch {
                        let owned_step = step;
                        owned_step.deinit(alloc);
                        return HarnessError.OutOfMemory;
                    };
                    const snext = cur.peek() orelse return HarnessError.InvalidCheckpoint;
                    if (snext == ',') {
                        cur.pos += 1;
                    } else if (snext == ']') {
                        cur.pos += 1;
                        break;
                    } else {
                        return HarnessError.InvalidCheckpoint;
                    }
                }
            }
        } else {
            cur.skipValue(alloc)?;
        }

        const next = cur.peek() orelse return HarnessError.InvalidCheckpoint;
        if (next == ',') {
            cur.pos += 1;
        } else if (next == '}') {
            cur.pos += 1;
            break;
        } else {
            return HarnessError.InvalidCheckpoint;
        }
    }

    if (!saw_version || version != CHECKPOINT_SCHEMA_VERSION) {
        return HarnessError.InvalidCheckpoint;
    }
    return graph;
}

// ============================================================================
// 4. Sub-Agent Fan-Out / Join & Handoff Coordination
// ============================================================================

/// Completion policy for `FanOutBatch`.
pub enum JoinPolicy: u8 {
    All = 0,
    Any = 1,
    Quorum = 2,
}

/// Execution status of a single fan-out child task.
pub enum SubTaskStatus: u8 {
    Pending = 0,
    Running = 1,
    Succeeded = 2,
    Failed = 3,
    TimedOut = 4,
}

/// Aggregate status of a `FanOutBatch`.
pub enum FanOutStatus: u8 {
    InProgress = 0,
    Succeeded = 1,
    Failed = 2,
}

/// Caller-supplied specification for spawning a child sub-agent task.
pub struct SubTaskSpec {
    id: u32 = 0,
    agent_name: []const u8 = "",
    prompt: []const u8 = "",
    timeout_ms: u64 = 30000,
    priority: u8 = 0,
}

/// Result reported by a child sub-agent task.
pub struct SubTaskResult {
    task_id: u32 = 0,
    agent_name: []const u8 = "",
    status: SubTaskStatus = SubTaskStatus.Pending,
    output: []const u8 = "",
    error_msg: []const u8 = "",
    tokens_used: u64 = 0,
    elapsed_ms: u64 = 0,
}

struct OwnedSubTask {
    id: u32 = 0,
    agent_name: []u8 = "",
    prompt: []u8 = "",
    timeout_ms: u64 = 30000,
    priority: u8 = 0,
    status: SubTaskStatus = SubTaskStatus.Pending,
    output: []u8 = "",
    error_msg: []u8 = "",
    tokens_used: u64 = 0,
    elapsed_ms: u64 = 0,

    fn deinit(*_, alloc: std.mem.Allocator) {
        freeBytes(alloc, _.agent_name);
        _.agent_name = "";
        freeBytes(alloc, _.prompt);
        _.prompt = "";
        freeBytes(alloc, _.output);
        _.output = "";
        freeBytes(alloc, _.error_msg);
        _.error_msg = "";
    }
}

/// Tracks parallel child sub-agent tasks, evaluates `All` / `Any` / `Quorum` join policies,
/// and aggregates outputs and errors with deterministic `~init()` RAII cleanup.
pub struct FanOutBatch {
    alloc: std.mem.Allocator,
    policy: JoinPolicy = JoinPolicy.All,
    quorum_target: u32 = 1,
    tasks: std.ArrayListUnmanaged(OwnedSubTask) = .empty,
    active: bool = false,

    pub static fn init(alloc: std.mem.Allocator, policy: JoinPolicy, quorum_target: u32): FanOutBatch {
        return FanOutBatch {
            alloc: alloc,
            policy: policy,
            quorum_target: if (quorum_target == 0) 1 as u32 else quorum_target,
            tasks: .empty,
            active: true,
        };
    }

    ~init() {
        if (_.active) {
            let i: usize = 0;
            while (i < _.tasks.items.len) {
                let t = *_.tasks.items[i];
                t.deinit(_.alloc);
                i += 1;
            }
            _.tasks.deinit(_.alloc);
            _.active = false;
        }
    }

    pub fn deinit(*_) {
        _.~init();
    }

    fn findTaskIndex(task_id: u32): usize? {
        let i: usize = 0;
        while (i < _.tasks.items.len) {
            if (_.tasks.items[i].id == task_id) {
                return i;
            }
            i += 1;
        }
        return null;
    }

    pub fn addTask(*_, spec: SubTaskSpec): void! {
        if (_.findTaskIndex(spec.id) != null) {
            return HarnessError.DuplicateTaskId;
        }
        const owned_agent = dupeBytes(_.alloc, spec.agent_name)?;
        errdefer freeBytes(_.alloc, owned_agent);
        const owned_prompt = dupeBytes(_.alloc, spec.prompt)?;
        errdefer freeBytes(_.alloc, owned_prompt);

        const rec = OwnedSubTask {
            id: spec.id,
            agent_name: owned_agent,
            prompt: owned_prompt,
            timeout_ms: spec.timeout_ms,
            priority: spec.priority,
            status: SubTaskStatus.Pending,
            output: "",
            error_msg: "",
            tokens_used: 0,
            elapsed_ms: 0,
        };
        _.tasks.append(_.alloc, rec) catch return HarnessError.OutOfMemory;
    }

    pub fn recordResult(*_, res: SubTaskResult): FanOutStatus! {
        const idx = _.findTaskIndex(res.task_id) orelse return HarnessError.TaskNotFound;
        _.tasks.items[idx].status = res.status;
        _.tasks.items[idx].tokens_used = res.tokens_used;
        _.tasks.items[idx].elapsed_ms = res.elapsed_ms;
        if (res.agent_name.len > 0) {
            _.tasks.items[idx].agent_name = replaceBytes(_.alloc, _.tasks.items[idx].agent_name, res.agent_name)?;
        }
        _.tasks.items[idx].output = replaceBytes(_.alloc, _.tasks.items[idx].output, res.output)?;
        _.tasks.items[idx].error_msg = replaceBytes(_.alloc, _.tasks.items[idx].error_msg, res.error_msg)?;
        return _.evaluate();
    }

    pub fn taskCount(): usize {
        return _.tasks.items.len;
    }

    pub fn succeededCount(): usize {
        let n: usize = 0;
        let i: usize = 0;
        while (i < _.tasks.items.len) {
            if (_.tasks.items[i].status == SubTaskStatus.Succeeded) {
                n += 1;
            }
            i += 1;
        }
        return n;
    }

    pub fn failedCount(): usize {
        let n: usize = 0;
        let i: usize = 0;
        while (i < _.tasks.items.len) {
            const st = _.tasks.items[i].status;
            if (st == SubTaskStatus.Failed || st == SubTaskStatus.TimedOut) {
                n += 1;
            }
            i += 1;
        }
        return n;
    }

    pub fn pendingCount(): usize {
        let n: usize = 0;
        let i: usize = 0;
        while (i < _.tasks.items.len) {
            const st = _.tasks.items[i].status;
            if (st == SubTaskStatus.Pending || st == SubTaskStatus.Running) {
                n += 1;
            }
            i += 1;
        }
        return n;
    }

    pub fn totalTokens(): u64 {
        let sum: u64 = 0;
        let i: usize = 0;
        while (i < _.tasks.items.len) {
            sum = satAddU64(sum, _.tasks.items[i].tokens_used);
            i += 1;
        }
        return sum;
    }

    /// Evaluates batch completion under `All`, `Any`, or `Quorum` join policy.
    pub fn evaluate(): FanOutStatus {
        const total = _.tasks.items.len;
        if (total == 0) {
            return FanOutStatus.Succeeded;
        }
        const ok = _.succeededCount();
        const fail = _.failedCount();
        const rem = _.pendingCount();

        return switch (_.policy) {
            JoinPolicy.All => {
                if (fail > 0) return FanOutStatus.Failed;
                if (ok == total) return FanOutStatus.Succeeded;
                return FanOutStatus.InProgress;
            },
            JoinPolicy.Any => {
                if (ok >= 1) return FanOutStatus.Succeeded;
                if (rem == 0) return FanOutStatus.Failed;
                return FanOutStatus.InProgress;
            },
            JoinPolicy.Quorum => {
                const target = _.quorum_target as usize;
                if (ok >= target) return FanOutStatus.Succeeded;
                if (ok + rem < target) return FanOutStatus.Failed;
                return FanOutStatus.InProgress;
            },
        };
    }

    pub fn isComplete(): bool {
        return _.evaluate() != FanOutStatus.InProgress;
    }

    /// Aggregates all failed/timed-out child task error messages into a newline-delimited summary.
    pub fn aggregateErrors(alloc: std.mem.Allocator): []u8! {
        let out: std.ArrayListUnmanaged(u8) = .empty;
        errdefer out.deinit(alloc);
        let first = true;
        let i: usize = 0;
        while (i < _.tasks.items.len) {
            const t = _.tasks.items[i];
            if (t.status == SubTaskStatus.Failed || t.status == SubTaskStatus.TimedOut) {
                if (!first) {
                    appendByte(alloc, *out, '\n')?;
                }
                first = false;
                appendByte(alloc, *out, '[')?;
                appendStr(alloc, *out, t.agent_name)?;
                appendStr(alloc, *out, "#")?;
                appendU64Decimal(alloc, *out, t.id as u64)?;
                appendStr(alloc, *out, "] ")?;
                if (t.error_msg.len > 0) {
                    appendStr(alloc, *out, t.error_msg)?;
                } else if (t.status == SubTaskStatus.TimedOut) {
                    appendStr(alloc, *out, "timed_out")?;
                } else {
                    appendStr(alloc, *out, "failed")?;
                }
            }
            i += 1;
        }
        if (out.items.len == 0) {
            out.deinit(alloc);
            return "";
        }
        return out.toOwnedSlice(alloc) catch return HarnessError.OutOfMemory;
    }

    /// Aggregates all succeeded child task outputs into a newline-delimited summary.
    pub fn aggregateOutputs(alloc: std.mem.Allocator): []u8! {
        let out: std.ArrayListUnmanaged(u8) = .empty;
        errdefer out.deinit(alloc);
        let first = true;
        let i: usize = 0;
        while (i < _.tasks.items.len) {
            const t = _.tasks.items[i];
            if (t.status == SubTaskStatus.Succeeded) {
                if (!first) {
                    appendByte(alloc, *out, '\n')?;
                }
                first = false;
                appendByte(alloc, *out, '[')?;
                appendStr(alloc, *out, t.agent_name)?;
                appendStr(alloc, *out, "] ")?;
                appendStr(alloc, *out, t.output)?;
            }
            i += 1;
        }
        if (out.items.len == 0) {
            out.deinit(alloc);
            return "";
        }
        return out.toOwnedSlice(alloc) catch return HarnessError.OutOfMemory;
    }
}

/// Explicit agent-to-agent handoff directive (Claude / OpenAI Agents SDK style).
pub struct HandoffDirective {
    from_agent: []const u8 = "",
    to_agent: []const u8 = "",
    reason: []const u8 = "",
    context_summary: []const u8 = "",
    target_phase: HarnessPhase = HarnessPhase.Execute,
    preserve_history: bool = true,

    pub fn isValid(): bool {
        if (_.from_agent.len == 0 || _.to_agent.len == 0 || _.reason.len == 0) {
            return false;
        }
        if (std.mem.eql(u8, _.from_agent, _.to_agent)) {
            return false;
        }
        return true;
    }

    pub fn toJson(alloc: std.mem.Allocator): []u8! {
        if (!_.isValid()) {
            return HarnessError.InvalidHandoff;
        }
        let out: std.ArrayListUnmanaged(u8) = .empty;
        errdefer out.deinit(alloc);

        appendStr(alloc, *out, "{\"from_agent\":")?;
        appendJsonString(alloc, *out, _.from_agent)?;
        appendStr(alloc, *out, ",\"to_agent\":")?;
        appendJsonString(alloc, *out, _.to_agent)?;
        appendStr(alloc, *out, ",\"reason\":")?;
        appendJsonString(alloc, *out, _.reason)?;
        appendStr(alloc, *out, ",\"context_summary\":")?;
        appendJsonString(alloc, *out, _.context_summary)?;
        appendStr(alloc, *out, ",\"target_phase\":")?;
        appendJsonString(alloc, *out, harnessPhaseName(_.target_phase))?;
        appendStr(alloc, *out, ",\"preserve_history\":")?;
        appendBoolJson(alloc, *out, _.preserve_history)?;
        appendByte(alloc, *out, '}')?;

        return out.toOwnedSlice(alloc) catch return HarnessError.OutOfMemory;
    }
}

// ============================================================================
// 5. Built-in Harness Presets (DeepResearch, CodingLoop, BrowserUse)
// ============================================================================

/// DeepResearch preset: Plan -> FanOut -> Synthesize -> Critique -> Verify.
pub fn initDeepResearch(
    alloc: std.mem.Allocator,
    task_id: []const u8,
    goal: []const u8,
): HarnessGraph! {
    const budget = HarnessBudget {
        max_steps: 40,
        max_tokens: 250000,
        max_wall_ms: 300000,
        max_consecutive_errors: 4,
        max_repeated_tool_calls: 3,
        soft_warn_pct: 80,
    };
    let g = HarnessGraph.init(alloc, task_id, goal, budget)?;
    errdefer g.deinit();
    g.preset = HarnessPreset.DeepResearch;
    g.max_critiques = 3;

    const s1 = g.addStepWithDep("Plan", "planner", 2, 0, false)?;
    const s2 = g.addStepWithDep("FanOut", "research_workers", 2, s1, false)?;
    const s3 = g.addStepWithDep("Synthesize", "synthesizer", 2, s2, false)?;
    const s4 = g.addStepWithDep("Critique", "critic", 2, s3, false)?;
    const _s5 = g.addStepWithDep("Verify", "verifier", 1, s4, false)?;
    return g;
}

/// CodingLoop preset: Read -> Plan -> Patch -> Test/LSP -> Verify.
pub fn initCodingLoop(
    alloc: std.mem.Allocator,
    task_id: []const u8,
    goal: []const u8,
): HarnessGraph! {
    const budget = HarnessBudget {
        max_steps: 60,
        max_tokens: 400000,
        max_wall_ms: 600000,
        max_consecutive_errors: 5,
        max_repeated_tool_calls: 3,
        soft_warn_pct: 80,
    };
    let g = HarnessGraph.init(alloc, task_id, goal, budget)?;
    errdefer g.deinit();
    g.preset = HarnessPreset.CodingLoop;
    g.max_critiques = 4;

    const s1 = g.addStepWithDep("Read", "code_reader", 1, 0, false)?;
    const s2 = g.addStepWithDep("Plan", "architect", 2, s1, false)?;
    const s3 = g.addStepWithDep("Patch", "editor", 3, s2, false)?;
    const s4 = g.addStepWithDep("Test/LSP", "test_runner", 3, s3, false)?;
    const _s5 = g.addStepWithDep("Verify", "verifier", 1, s4, false)?;
    return g;
}

/// BrowserUse preset: Observe -> Plan -> Act -> Verify with tight loop guard.
pub fn initBrowserUse(
    alloc: std.mem.Allocator,
    task_id: []const u8,
    goal: []const u8,
): HarnessGraph! {
    const budget = HarnessBudget {
        max_steps: 25,
        max_tokens: 120000,
        max_wall_ms: 120000,
        max_consecutive_errors: 3,
        max_repeated_tool_calls: 2,
        soft_warn_pct: 75,
    };
    let g = HarnessGraph.init(alloc, task_id, goal, budget)?;
    errdefer g.deinit();
    g.preset = HarnessPreset.BrowserUse;
    g.max_critiques = 2;

    const s1 = g.addStepWithDep("Observe", "dom_observer", 2, 0, false)?;
    const s2 = g.addStepWithDep("Plan", "browser_planner", 2, s1, false)?;
    const s3 = g.addStepWithDep("Act", "browser_actor", 2, s2, false)?;
    const _s4 = g.addStepWithDep("Verify", "browser_verifier", 1, s3, false)?;
    return g;
}

// ============================================================================
// 6. Phase 2 — Executable HarnessRunner & ToolRegistry Bridge Re-exports
// ============================================================================

export {
    RunnerError,
    StepExecOutcome,
    StepHandlerFn,
    RunStopReason,
    runStopReasonName,
    CheckpointBytes,
    ToolRegistryBridge,
    HarnessRunner,
} from "./runner.cp";
