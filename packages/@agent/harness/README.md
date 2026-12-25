# `@agent/harness`

Pure-CP, zero-FFI multi-tenant long-horizon **Agent Harness** orchestration engine with DAG planning, parallel Fan-Out dispatch, Critique & Verify review loop, HITL escalation, hard step/token/cost budget circuit breakers, and RFC 8878 Zstd (`"HRN1"`) self-verifying checkpoint/resume — built for Capdux.

## Features

- **Multi-Tenant DAG Planning & Parallel Fan-Out (`HarnessOrchestrator` / `PlanRun` / `TaskNode`)**:
  - Strict `tenant_id` isolation across runs, nodes, progress queries, cancellation (`cancelRun`), and tenant cleanup (`deleteTenant`).
  - Real-time dependency integrity (`MissingDependency`, `SelfDependency`) and graph cycle detection (`CycleDetected`) across `addNode` and `addDependency`.
  - `claimReadyTasks(alloc, tenant_id, run_id, max_parallel, now_ms)` dispatches up to `max_parallel` `Pending` nodes whose dependencies are all `Verified`, stably ordered by `priority`.
  - Automatic transient retry (`failTask` up to `max_retries`) and live topological progress snapshots (`RunProgress`).
- **Critique & Verify Review Loop + HITL Escalation (`CritiqueDecision`)**:
  - Workers submit artifacts via `submitOutput` -> node enters `InReview`.
  - Reviewers call `submitCritique`:
    - `Approve`: transitions node to `Verified`, unlocking downstream dependents and completing the Run when all nodes are verified.
    - `Revise`: injects `feedback`, increments `revision`, and returns the node to `Pending`. Exceeding `max_revisions` automatically escalates both node and Run to `NeedsHuman` (Human-in-the-Loop).
    - `Reject`: marks the node `Failed` and optionally cascades `Cancelled` to all transitive downstream dependents.
  - Human operators resolve escalations with `resolveHumanIntervention`.
- **Hard Step / Token / Cost Budget Breakers (`RunBudget` / `UsageDelta`)**:
  - Every `submitOutput`, `failTask`, and `submitCritique` checks and accumulates `steps_used`, `tokens_used`, and `cost_micros`.
  - Exceeding `max_steps`, `max_tokens`, or `max_cost_micros` returns `BudgetExceeded` and halts the Run (`BudgetHalted`) while preserving all completed outputs.
  - `expandBudget` raises limits and automatically resumes `BudgetHalted` runs.
- **RFC 8878 Zstd (`"HRN1"`) Self-Verifying Checkpoint & Cross-Instance Resume**:
  - `checkpointRun` serializes the complete `PlanRun` (nodes, edges, outputs, critique history, budgets) and compresses it via `cap:pack` Zstd into a 36-byte `"HRN1"` header frame with raw & full-frame FNV-1a checksums.
  - `resumeRun` validates magic, version, checksums, and `tenant_id` binding before losslessly restoring the Run in any fresh `HarnessOrchestrator` instance.
- **DeepSeek Harness Modular Kernel (`pluginKernel.cp`)**:
  - Everything-is-a-Plugin slot lifecycle container (`PluginKernel`, `PluginSlotKind`, `SlotConflictPolicy`, `HookPhase`, `HookVerdict`) with dependency cycle detection, topological activation, priority hook short-circuiting (`PauseForHuman`/`Abort`), hot enable/disable, and reverse-order disposal.
- **Context Compaction & Tool Output Spill Vault (`compactionSpill.cp`)**:
  - `stripCotLeakage` strips `<think>`/`<reasoning>`/`<scratchpad>` blocks; `ContextCompactor` folds mid-run turns under token budgets while preserving pinned system/goal prompts and recent turns; `ToolSpillVault` spills oversized tool outputs to content-addressed `spill_<fnv1a64>` records with head/tail previews and paginated slice reads.
- **Zero-Trust Pre-Tool Guard & Structured HITL Broker (`guardInteraction.cp`)**:
  - `ToolGuardPipeline` evaluates prioritized wildcard tool/arg rules (`Deny > AskHuman > Allow`) with session-scoped approval caching; `InteractionBroker` manages `AskUser`/`ApprovalPrompt`/`BrowserTakeover`/`SecretInput` tickets with constant-time anti-replay `continuation_token` verification and TTL expiry.
- **Dynamic Goal Re-planner, Deliverables & Budget-Capped Subagent Team (`subagentTeam.cp`)**:
  - `GoalTracker` supports mid-run `insertTodoAfter` and `replanSupersede`; `DeliverableVault` tracks FNV-1a64 verified output artifacts; `SubagentTeamHub` enforces max recursion depth, carves child budgets from parent remaining quotas, halts overspending children (`BudgetHalted`), and rolls up usage to the parent run.

## Quick Example

```cp
const std = @import("std");
import {
    HarnessOrchestrator,
    RunBudget,
    TaskNodeSpec,
    UsageDelta,
} from "@agent/harness";

const alloc = std.heap.page_allocator;
let orch = HarnessOrchestrator.init(alloc);
defer orch.deinit();

orch.createRun("tenant-acme", "run-01", "Deep architecture research", RunBudget {
    max_steps: 50,
    max_tokens: 200_000,
    max_cost_micros: 5_000_000,
}, 1_000)?;

orch.addNode("tenant-acme", "run-01", TaskNodeSpec {
    node_id: "plan",
    role: "planner",
    prompt: "Create research DAG",
}, 1_001)?;

let batch = orch.claimReadyTasks(alloc, "tenant-acme", "run-01", 4, 1_010)?;
defer batch.deinit(alloc);

orch.submitOutput("tenant-acme", "run-01", "plan", "3 parallel tracks", UsageDelta {
    steps: 1,
    tokens: 1_200,
    cost_micros: 2_400,
}, 1_020)?;

* = orch.submitCritique("tenant-acme", "run-01", "plan", .Approve, "Verified", 9_800, UsageDelta {
    steps: 1,
    tokens: 300,
    cost_micros: 600,
}, 1_030)?;

let ckpt = orch.checkpointRun(alloc, "tenant-acme", "run-01")?;
defer ckpt.deinit(alloc);
```

## License

MIT
