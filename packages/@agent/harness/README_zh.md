# `@agent/harness`

100% 纯 CP、零 FFI、确定性 `~init()` / `deinit()` RAII 的多租户长程 **Agent Harness** 通用编排引擎，内置 DAG 规划、并行 Fan-Out 派发、Critique & Verify 评审闭环、HITL 人工升级、步数/Token/成本硬预算熔断与 RFC 8878 Zstd（`"HRN1"`）检查点跨实例续跑，专为 Capdux 多子智能体长程研究底座打造。

## 核心特性

- **多租户 DAG 规划与并行 Fan-Out（`HarnessOrchestrator` / `PlanRun` / `TaskNode`）**：
  - 严格按 `tenant_id` 隔离所有 Run、节点、进度统计、取消（`cancelRun`）与租户清理（`deleteTenant`）。
  - 在 `addNode` / `addDependency` 阶段实时校验未知依赖（`MissingDependency`）、自依赖（`SelfDependency`）与任意长度环依赖（`CycleDetected`）。
  - `claimReadyTasks(alloc, tenant_id, run_id, max_parallel, now_ms)` 返回所有前置依赖已 `Verified` 的就绪节点，按优先级稳定排序，支持多子智能体并行 Fan-Out 执行。
  - 支持节点瞬时失败自动重试（`failTask`）与实时拓扑进度统计（`RunProgress`）。
- **Critique & Verify 评审闭环与 HITL 人工升级（`CritiqueDecision`）**：
  - 子智能体通过 `submitOutput` 提交产出后节点进入 `InReview` 状态；
  - 评审者调用 `submitCritique`：
    - `Approve`：节点标记 `Verified`，解锁全部下游依赖；全部节点通过后自动将 Run 置为 `Completed`。
    - `Revise`：注入 `feedback`、`revision += 1` 并退回 `Pending` 重新派发；超出 `max_revisions` 后自动升级为 `NeedsHuman`（HITL 人工介入）。
    - `Reject`：标记节点 `Failed` 并按策略级联取消所有下游依赖节点。
  - 人工审核通过 `resolveHumanIntervention` 介入批准、改写产出或驳回。
- **步数 / Token / 成本硬预算熔断（`RunBudget` / `UsageDelta`）**：
  - 每次提交产出/失败/评审自动累加 `steps_used` / `tokens_used` / `cost_micros`。
  - 超出 `max_steps` / `max_tokens` / `max_cost_micros` 时返回 `BudgetExceeded` 并将 Run 置为 `BudgetHalted`，完整保留已完成节点产出。
  - 调用 `expandBudget` 扩容预算后自动恢复为 `Active` 断点续跑。
- **RFC 8878 Zstd（`"HRN1"`）自校验检查点与跨实例续跑**：
  - `checkpointRun` 基于 `cap:pack` 将整个 `PlanRun`（节点、依赖边、产出文本、Critique 历史、预算计数）压缩为带 36 字节 `"HRN1"` 魔数头与双层 FNV-1a 校验和的归档。
  - `resumeRun` 校验魔数、版本、帧校验和、原文校验和与 `tenant_id` 绑定，在全新 `HarnessOrchestrator` 实例中无损恢复并继续执行剩余 DAG 节点。
- **DeepSeek Harness 模块化插件内核（`pluginKernel.cp`）**：
  - 对标 DeepSeek Harness「Everything-is-a-Plugin」Cordis 架构：`PluginKernel`、`PluginSlotKind`、`SlotConflictPolicy`、`HookPhase`、`HookVerdict`，支持依赖拓扑激活、环检测、优先级 Hook 短路（`PauseForHuman`/`Abort`）、热启停与逆拓扑序释放。
- **上下文压缩、CoT 剥离与大工具输出溢出仓（`compactionSpill.cp`）**：
  - `stripCotLeakage` 剥离 `<think>`/`<reasoning>`/`<scratchpad>` 等思维链泄露；`ContextCompactor` 按 Token 预算滑窗折叠中间历史同时保留 pinned 系统提示与近期轮次；`ToolSpillVault` 将超大工具输出落盘为内容寻址 `spill_<fnv1a64>` 句柄与头尾预览并支持分页回读。
- **零信任前置工具守卫与结构化 HITL 接管（`guardInteraction.cp`）**：
  - `ToolGuardPipeline` 支持高优先级规则与通配匹配（故障安全 `Deny > AskHuman > Allow`）及会话级审批缓存；`InteractionBroker` 管理 `AskUser`/`ApprovalPrompt`/`BrowserTakeover`/`SecretInput` 工单，内置常量时间防重放 `continuation_token` 校验与 TTL 过期清理。
- **动态目标重规划、可验证交付物与限预算子智能体团队（`subagentTeam.cp`）**：
  - `GoalTracker` 支持运行中 `insertTodoAfter` 插单与 `replanSupersede` 动态重规划；`DeliverableVault` 提供 FNV-1a64 交付物完整性校验；`SubagentTeamHub` 强制最大递归深度与父剩余配额扣减，超额自动 `BudgetHalted` 并向父任务汇总用量。

## 快速上手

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

orch.createRun("tenant-acme", "run-01", "长程架构研究任务", RunBudget {
    max_steps: 50,
    max_tokens: 200_000,
    max_cost_micros: 5_000_000,
}, 1_000)?;

orch.addNode("tenant-acme", "run-01", TaskNodeSpec {
    node_id: "plan",
    role: "planner",
    prompt: "拆解研究 DAG 计划",
}, 1_001)?;

let batch = orch.claimReadyTasks(alloc, "tenant-acme", "run-01", 4, 1_010)?;
defer batch.deinit(alloc);

orch.submitOutput("tenant-acme", "run-01", "plan", "3 条并行研究分支", UsageDelta {
    steps: 1,
    tokens: 1_200,
    cost_micros: 2_400,
}, 1_020)?;

* = orch.submitCritique("tenant-acme", "run-01", "plan", .Approve, "计划合理", 9_800, UsageDelta {
    steps: 1,
    tokens: 300,
    cost_micros: 600,
}, 1_030)?;

let ckpt = orch.checkpointRun(alloc, "tenant-acme", "run-01")?;
defer ckpt.deinit(alloc);
```

## 许可证

MIT
