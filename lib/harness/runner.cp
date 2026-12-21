// Origin: Pure-CP Stdlib (cap:harness Phase 2 — Executable HarnessRunner with ZstdWarmPool & ToolRegistry)
// Zero external C/FFI dependencies, deterministic RAII (~init) cleanup.
// Bridges cap:harness (HarnessGraph, BudgetGuard, LoopGuard) with cap:agent (ZstdWarmPool, ToolRegistry)
// for end-to-end Plan -> Execute -> Critique -> Verify execution and 0B-hibernation Zstd checkpoints.

const std = @import("std");
import {
    HarnessError,
    HarnessPhase,
    StepStatus,
    GuardVerdict,
    HarnessBudget,
    BudgetGuard,
    LoopGuard,
    PlanStep,
    HarnessGraph,
    serializeCheckpointJson,
    restoreCheckpointJson,
} from "./index.cp";
import {
    ZstdWarmPool,
    ToolRegistry,
    WARM_POOL_DEFAULT_LEVEL,
} from "cap:agent";

// ============================================================================
// 1. Runner Errors, Step Outcome, Handler Signature & Stop Reason
// ============================================================================

pub err RunnerError {
    OutOfMemory,
    InvalidCheckpointKey,
    CheckpointNotFound,
    CheckpointCompressFailed,
    CheckpointDecompressFailed,
    ToolDispatchFailed,
}

/// Structured outcome returned by a `StepHandlerFn` invocation.
pub enum StepExecOutcome {
    Ok: []const u8,
    RetryableErr: []const u8,
    FatalErr: []const u8,
    NeedsApproval: []const u8,

    pub fn isOk(): bool {
        match (_) {
            StepExecOutcome.Ok => return true,
            else => return false,
        }
    }

    pub fn isNeedsApproval(): bool {
        match (_) {
            StepExecOutcome.NeedsApproval => return true,
            else => return false,
        }
    }
}

/// Zero-`anyopaque` step execution callback invoked by `HarnessRunner.runUntilPause`.
/// Parameters: `(ctx, step_id, tool_or_agent, alloc)`.
/// Allocations made via `alloc` are scoped to the step's arena and freed automatically
/// after `HarnessRunner` copies the returned output/message into `HarnessGraph`.
pub type StepHandlerFn = *const fn(
    ctx: usize,
    step_id: []const u8,
    tool_or_agent: []const u8,
    alloc: std.mem.Allocator,
): StepExecOutcome;

/// Terminal or pause reason returned by `HarnessRunner.runUntilPause`.
pub enum RunStopReason: u8 {
    Completed = 0,
    PausedForApproval = 1,
    HaltedByGuard = 2,
    Failed = 3,
}

pub fn runStopReasonName(r: RunStopReason): []const u8 {
    return switch (r) {
        RunStopReason.Completed => "Completed",
        RunStopReason.PausedForApproval => "PausedForApproval",
        RunStopReason.HaltedByGuard => "HaltedByGuard",
        RunStopReason.Failed => "Failed",
    };
}

/// Byte metrics returned by `HarnessRunner.hibernateToCheckpoint`.
pub struct CheckpointBytes {
    raw_bytes: usize = 0,
    compressed_bytes: usize = 0,

    /// Returns compressed-to-raw percentage (`0..=100+`; e.g., `25` means 4x smaller).
    pub fn ratioPct(): u32 {
        if (_.raw_bytes == 0) {
            return 100;
        }
        return @as(u32, @intCast((_.compressed_bytes * 100) / _.raw_bytes));
    }
}

// ============================================================================
// 2. Internal Helpers
// ============================================================================

fn formatU32Decimal(val: u32, buf: []u8): []const u8 {
    if (val == 0) {
        buf[0] = '0';
        return buf[0..1];
    }
    let tmp: [16]u8 = [0; 16];
    let n: usize = 0;
    let v = val;
    while (v > 0) {
        tmp[n] = '0' + @as(u8, @intCast(v % 10));
        v = v / 10;
        n += 1;
    }
    let i: usize = 0;
    while (i < n) {
        buf[i] = tmp[n - 1 - i];
        i += 1;
    }
    return buf[0..n];
}

// ============================================================================
// 3. ToolRegistry Bridge (cap:agent ToolRegistry -> StepHandlerFn)
// ============================================================================

/// Lightweight zero-`anyopaque` adapter allowing any `cap:agent` `ToolRegistry`
/// to serve directly as a `StepHandlerFn` for `HarnessRunner.runUntilPause`.
pub struct ToolRegistryBridge {
    registry: *ToolRegistry,
    default_args_json: []const u8 = "{}",
    max_output_bytes: usize = 4096,

    pub static fn init(registry: *ToolRegistry): ToolRegistryBridge {
        return ToolRegistryBridge {
            registry: registry,
            default_args_json: "{}",
            max_output_bytes: 4096,
        };
    }

    pub static fn initWithArgs(
        registry: *ToolRegistry,
        default_args_json: []const u8,
        max_output_bytes: usize,
    ): ToolRegistryBridge {
        return ToolRegistryBridge {
            registry: registry,
            default_args_json: default_args_json,
            max_output_bytes: if (max_output_bytes == 0) 4096 as usize else max_output_bytes,
        };
    }

    /// `StepHandlerFn` implementation that dispatches `tool_or_agent` via `ToolRegistry.dispatch`.
    /// Pass `@intFromPtr(&bridge)` as `ctx`.
    pub static fn stepHandler(
        ctx: usize,
        _step_id: []const u8,
        tool_or_agent: []const u8,
        alloc: std.mem.Allocator,
    ): StepExecOutcome {
        if (ctx == 0) {
            return StepExecOutcome.FatalErr("null_tool_registry_bridge");
        }
        const bridge: *ToolRegistryBridge = unsafe { @ptrFromInt(ctx) };
        const out_buf = unsafe { alloc.alloc(u8, bridge.max_output_bytes) } catch {
            return StepExecOutcome.FatalErr("out_of_memory");
        };
        const written = bridge.registry.dispatch(
            alloc,
            tool_or_agent,
            bridge.default_args_json,
            out_buf,
        ) catch {
            return StepExecOutcome.RetryableErr("tool_dispatch_failed");
        };
        return StepExecOutcome.Ok(out_buf[0..written]);
    }
}

// ============================================================================
// 4. Executable HarnessRunner with ZstdWarmPool 0B-Hibernation Checkpoints
// ============================================================================

/// End-to-end executable Harness orchestrator combining `HarnessGraph`,
/// `BudgetGuard`, `LoopGuard`, and `ZstdWarmPool` (Zstd level 3 + optional
/// shared read-only dictionary) with deterministic `~init()` RAII cleanup.
pub struct HarnessRunner {
    alloc: std.mem.Allocator,
    graph: HarnessGraph,
    budget_guard: BudgetGuard,
    loop_guard: LoopGuard,
    checkpoint_pool: ZstdWarmPool,
    auto_checkpoint: bool = true,
    checkpoint_seq: i64 = 0,
    auto_checkpoint_count: u64 = 0,
    last_checkpoint_raw_bytes: usize = 0,
    last_checkpoint_compressed_bytes: usize = 0,
    default_step_tokens: u64 = 500,
    default_step_wall_ms: u64 = 100,
    active: bool = false,

    /// Creates a new `HarnessRunner` with a fresh `HarnessGraph` and Zstd level 3 warm pool.
    pub static fn init(
        alloc: std.mem.Allocator,
        task_id: []const u8,
        goal: []const u8,
        budget: HarnessBudget,
    ): HarnessRunner! {
        return HarnessRunner.initWithDict(alloc, task_id, goal, budget, "");
    }

    /// Creates a new `HarnessRunner` with Zstd level 3 warm pool and an optional
    /// shared read-only Zstd dictionary (`dict`, non-owning) for ultra-compact checkpoints.
    pub static fn initWithDict(
        alloc: std.mem.Allocator,
        task_id: []const u8,
        goal: []const u8,
        budget: HarnessBudget,
        dict: []const u8,
    ): HarnessRunner! {
        let g = HarnessGraph.init(alloc, task_id, goal, budget)?;
        const bg = g.budget_guard;
        const lg = g.loop_guard;
        return HarnessRunner {
            alloc: alloc,
            graph: move g,
            budget_guard: bg,
            loop_guard: lg,
            checkpoint_pool: ZstdWarmPool.initWithDict(WARM_POOL_DEFAULT_LEVEL, dict),
            auto_checkpoint: true,
            checkpoint_seq: 0,
            auto_checkpoint_count: 0,
            last_checkpoint_raw_bytes: 0,
            last_checkpoint_compressed_bytes: 0,
            default_step_tokens: 500,
            default_step_wall_ms: 100,
            active: true,
        };
    }

    /// Wraps an already-constructed `HarnessGraph` (e.g., from `initDeepResearch` / `initCodingLoop` /
    /// `initBrowserUse`) into an executable `HarnessRunner`, transferring ownership from `graph`.
    pub static fn fromGraph(
        alloc: std.mem.Allocator,
        graph: *HarnessGraph,
        dict: []const u8 = "",
    ): HarnessRunner {
        const bg = graph.budget_guard;
        const lg = graph.loop_guard;
        graph.active = false;
        let runner = HarnessRunner {
            alloc: alloc,
            graph: graph.*,
            budget_guard: bg,
            loop_guard: lg,
            checkpoint_pool: ZstdWarmPool.initWithDict(WARM_POOL_DEFAULT_LEVEL, dict),
            auto_checkpoint: true,
            checkpoint_seq: 0,
            auto_checkpoint_count: 0,
            last_checkpoint_raw_bytes: 0,
            last_checkpoint_compressed_bytes: 0,
            default_step_tokens: 500,
            default_step_wall_ms: 100,
            active: true,
        };
        runner.graph.active = true;
        return runner;
    }

    ~init() {
        if (_.active) {
            _.graph.deinit();
            _.checkpoint_pool.deinit(_.alloc);
            _.active = false;
        }
    }

    pub fn deinit(*_) {
        _.~init();
    }

    /// Attaches or replaces the shared read-only Zstd dictionary (non-owning) on `checkpoint_pool`.
    pub fn setCheckpointDict(*_, dict: []const u8) {
        _.checkpoint_pool.setSharedDict(dict);
    }

    /// Convenience passthrough to `HarnessGraph.addStep`.
    pub fn addStep(
        *_,
        title: []const u8,
        tool_or_agent: []const u8,
        max_retries: u32,
    ): u32! {
        return _.graph.addStep(title, tool_or_agent, max_retries);
    }

    /// Convenience passthrough to `HarnessGraph.addStepWithDep`.
    pub fn addStepWithDep(
        *_,
        title: []const u8,
        tool_or_agent: []const u8,
        max_retries: u32,
        depends_on_id: u32,
        requires_approval: bool,
    ): u32! {
        return _.graph.addStepWithDep(title, tool_or_agent, max_retries, depends_on_id, requires_approval);
    }

    /// Convenience passthrough to `HarnessGraph.resumeApproval`.
    pub fn resumeApproval(*_, approved: bool): void! {
        _.graph.resumeApproval(approved)?;
    }

    fn effectiveAutoKey(): []const u8 {
        if (_.graph.task_id.len > 0) {
            return _.graph.task_id;
        }
        return "default";
    }

    fn saveAutoCheckpoint(*_, alloc: std.mem.Allocator): void! {
        if (!_.auto_checkpoint) {
            return;
        }
        const key = _.effectiveAutoKey();
        const _metrics = _.hibernateToCheckpoint(alloc, key)?;
        _.auto_checkpoint_count += 1;
    }

    /// Serializes `HarnessGraph` to deterministic JSON, compresses it via `checkpoint_pool`
    /// (Zstd level 3 + optional shared dictionary), and stores it under `key`.
    /// Returns `CheckpointBytes { raw_bytes, compressed_bytes }`.
    pub fn hibernateToCheckpoint(
        *_,
        alloc: std.mem.Allocator,
        key: []const u8,
    ): CheckpointBytes! {
        if (key.len == 0) {
            return RunnerError.InvalidCheckpointKey;
        }
        // Keep graph budget_guard synchronized before serialization
        _.graph.budget_guard = _.budget_guard;
        _.graph.loop_guard = _.loop_guard;

        const raw_json = serializeCheckpointJson(alloc, *_.graph)?;
        defer if (raw_json.len > 0) unsafe { alloc.free(raw_json); }

        _.checkpoint_seq += 1;
        const comp_len = _.checkpoint_pool.put(_.alloc, key, raw_json, _.checkpoint_seq) catch {
            return RunnerError.CheckpointCompressFailed;
        };

        _.last_checkpoint_raw_bytes = raw_json.len;
        _.last_checkpoint_compressed_bytes = comp_len;
        return CheckpointBytes {
            raw_bytes: raw_json.len,
            compressed_bytes: comp_len,
        };
    }

    /// Fetches and decompresses checkpoint `key` from `checkpoint_pool` and restores
    /// `HarnessGraph` (along with `BudgetGuard` & `LoopGuard`) deterministically.
    pub fn wakeFromCheckpoint(
        *_,
        alloc: std.mem.Allocator,
        key: []const u8,
    ): void! {
        if (key.len == 0) {
            return RunnerError.InvalidCheckpointKey;
        }
        const maybe_raw = _.checkpoint_pool.get(alloc, key) catch {
            return RunnerError.CheckpointDecompressFailed;
        };
        const raw_json = maybe_raw orelse return RunnerError.CheckpointNotFound;
        defer if (raw_json.len > 0) unsafe { alloc.free(raw_json); }

        let restored = restoreCheckpointJson(_.alloc, raw_json)?;
        _.graph.deinit();
        _.graph = move restored;
        _.budget_guard = _.graph.budget_guard;
        _.loop_guard = _.graph.loop_guard;
    }

    /// Loops through pending runnable steps, checking `BudgetGuard` & `LoopGuard` before each step,
    /// invoking `handler`, recording retries/errors/outputs, automatically saving a Zstd-compressed
    /// checkpoint into `checkpoint_pool` on phase transitions or `NeedsApproval` pause, and returning
    /// `RunStopReason`.
    pub fn runUntilPause(
        *_,
        handler: StepHandlerFn,
        ctx: usize,
        alloc: std.mem.Allocator,
    ): RunStopReason! {
        if (_.graph.phase == HarnessPhase.Completed) {
            return RunStopReason.Completed;
        }
        if (_.graph.phase == HarnessPhase.WaitingApproval) {
            return RunStopReason.PausedForApproval;
        }
        if (_.graph.phase == HarnessPhase.Halted) {
            return RunStopReason.HaltedByGuard;
        }
        if (_.graph.phase == HarnessPhase.Failed) {
            return RunStopReason.Failed;
        }

        while (true) {
            // 1. Recover from Critique phase before picking next runnable step
            if (_.graph.phase == HarnessPhase.Critique) {
                if (retry_id := _.graph.nextRunnableStep()) {
                    _.graph.resolveCritique(retry_id)?;
                    _.saveAutoCheckpoint(alloc)?;
                    if (_.graph.phase == HarnessPhase.Failed) {
                        return RunStopReason.Failed;
                    }
                } else {
                    _.graph.transitionTo(HarnessPhase.Failed)?;
                    _.saveAutoCheckpoint(alloc)?;
                    return RunStopReason.Failed;
                }
            }

            // 2. Find next runnable step whose dependency is satisfied
            const maybe_step_id = _.graph.nextRunnableStep();
            if (maybe_step_id == null) {
                if (_.graph.allStepsResolved()) {
                    if (_.graph.phase == HarnessPhase.Plan) {
                        _.graph.transitionTo(HarnessPhase.Execute)?;
                    }
                    if (_.graph.phase != HarnessPhase.Verify) {
                        _.graph.beginVerify()?;
                        _.saveAutoCheckpoint(alloc)?;
                    }
                    _.graph.completeVerify(true, "")?;
                    _.saveAutoCheckpoint(alloc)?;
                    return RunStopReason.Completed;
                }
                if (_.graph.phase == HarnessPhase.WaitingApproval) {
                    return RunStopReason.PausedForApproval;
                }
                if (_.graph.phase == HarnessPhase.Halted) {
                    return RunStopReason.HaltedByGuard;
                }
                _.graph.transitionTo(HarnessPhase.Failed)?;
                _.saveAutoCheckpoint(alloc)?;
                return RunStopReason.Failed;
            }

            const step_id = maybe_step_id.?;
            const step_snapshot = _.graph.getStep(step_id) orelse return HarnessError.StepNotFound;

            // 3. Pre-step BudgetGuard check
            const pre_budget = _.budget_guard.check();
            if (reason := pre_budget.haltReason()) {
                _.graph.budget_guard = _.budget_guard;
                _.graph.halt(reason)?;
                _.saveAutoCheckpoint(alloc)?;
                return RunStopReason.HaltedByGuard;
            }

            // 4. Start step (handles static requires_approval pause + Plan -> Execute transition)
            const phase_before_start = _.graph.phase;
            _.graph.startStep(step_id)?;
            if (_.graph.phase == HarnessPhase.WaitingApproval) {
                _.saveAutoCheckpoint(alloc)?;
                return RunStopReason.PausedForApproval;
            }
            if (_.graph.phase != phase_before_start) {
                _.saveAutoCheckpoint(alloc)?;
            }

            // 5. Pre-step LoopGuard check (detects repeated identical calls & A-B-A-B ping-pong)
            const loop_verdict = _.loop_guard.recordCall(
                step_snapshot.tool_or_agent,
                step_snapshot.title,
            );
            _.graph.loop_guard = _.loop_guard;
            if (reason := loop_verdict.haltReason()) {
                _.graph.halt(reason)?;
                _.saveAutoCheckpoint(alloc)?;
                return RunStopReason.HaltedByGuard;
            }

            // 6. Execute handler inside a per-step ArenaAllocator (zero-leak for dynamic outputs)
            let id_buf: [16]u8 = [0; 16];
            const step_id_str = formatU32Decimal(step_id, id_buf[0..]);

            let step_arena = std.heap.ArenaAllocator.init(alloc);
            defer step_arena.deinit();
            const outcome = handler(ctx, step_id_str, step_snapshot.tool_or_agent, step_arena.allocator());

            // 7. Apply outcome to HarnessGraph & synchronize guards
            _.graph.budget_guard = _.budget_guard;
            match (outcome) {
                StepExecOutcome.Ok(output) => {
                    const verdict = _.graph.completeStep(
                        step_id,
                        output,
                        _.default_step_tokens,
                        _.default_step_wall_ms,
                    )?;
                    _.budget_guard = _.graph.budget_guard;
                    if (verdict.isHalt() || _.graph.phase == HarnessPhase.Halted) {
                        _.saveAutoCheckpoint(alloc)?;
                        return RunStopReason.HaltedByGuard;
                    }
                },
                StepExecOutcome.RetryableErr(msg) => {
                    const phase_before_fail = _.graph.phase;
                    const verdict = _.graph.failStep(
                        step_id,
                        msg,
                        _.default_step_tokens,
                        _.default_step_wall_ms,
                    )?;
                    _.budget_guard = _.graph.budget_guard;
                    if (verdict.isHalt() || _.graph.phase == HarnessPhase.Halted) {
                        _.saveAutoCheckpoint(alloc)?;
                        return RunStopReason.HaltedByGuard;
                    }
                    if (_.graph.phase != phase_before_fail) {
                        _.saveAutoCheckpoint(alloc)?;
                    }
                    if (_.graph.phase == HarnessPhase.Failed) {
                        return RunStopReason.Failed;
                    }
                },
                StepExecOutcome.FatalErr(msg) => {
                    // Exhaust retries so failStep marks step Failed and transitions graph to Failed
                    let idx: usize = 0;
                    while (idx < _.graph.steps.items.len) {
                        if (_.graph.steps.items[idx].id == step_id) {
                            _.graph.steps.items[idx].retries = _.graph.steps.items[idx].max_retries;
                            break;
                        }
                        idx += 1;
                    }
                    const verdict = _.graph.failStep(
                        step_id,
                        msg,
                        _.default_step_tokens,
                        _.default_step_wall_ms,
                    )?;
                    _.budget_guard = _.graph.budget_guard;
                    _.saveAutoCheckpoint(alloc)?;
                    if (verdict.isHalt() || _.graph.phase == HarnessPhase.Halted) {
                        return RunStopReason.HaltedByGuard;
                    }
                    return RunStopReason.Failed;
                },
                StepExecOutcome.NeedsApproval(reason) => {
                    _.graph.requestApproval(step_id, reason)?;
                    _.saveAutoCheckpoint(alloc)?;
                    return RunStopReason.PausedForApproval;
                },
            }
        }
    }
}
