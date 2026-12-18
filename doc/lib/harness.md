# `cap:harness` — 轻量级纯 CP 通用智能体编排标准库

> 源码：[lib/harness/index.cp](file:///data/dev/cp/lib/harness/index.cp) · 测试：[cap/test/testCapHarness.cp](file:///data/dev/cp/cap/test/testCapHarness.cp)  
> 定位：位于 `cap:agent`（L0 开源底座）与 Capdux（L0 0B 休眠容器）之上的 L1 通用编排层，纯 CP 零外部依赖，确定性 `~init()` RAII 释放。

## 核心原语

1. **StateGraph / Plan-Execute-Verify 状态机**：`HarnessError`、`HarnessPhase`（`harnessPhaseName`/`harnessPhaseFromName`）、`StepStatus`（`stepStatusName`/`stepStatusFromName`）、`PlanStep`、`HarnessGraph`（支持依赖步骤推进、失败重试、Critique 反思与 HITL `requestApproval` / `resumeApproval`）。
2. **0B 休眠 Checkpoint 序列化**：`CHECKPOINT_SCHEMA_VERSION`、`HarnessCheckpoint`、`serializeCheckpointJson(alloc, graph)`、`restoreCheckpointJson(alloc, json)`，支持长任务在等待人工审批或外部回调期间落盘/压入 `ZstdWarmPool` 实现 0 B 内存休眠与秒级恢复。
3. **Sub-Agent Fan-Out / Join 与 Handoff**：`JoinPolicy`（`All` / `Any` / `Quorum`）、`SubTaskStatus`、`FanOutStatus`、`SubTaskSpec`、`SubTaskResult`、`FanOutBatch`、`HandoffDirective`。
4. **Loop & Budget 熔断护栏**：`fnv1a64`、`GuardVerdict`（`Allow`/`Warn`/`Halt`）、`HarnessBudget`、`BudgetGuard`（步数/Token/耗时/连续错误风暴限制）、`ToolCallSig`、`LoopGuard`（64 槽环形缓冲区检测重复 `(tool, args_hash)` 与 A-B-A-B 乒乓死循环）。
5. **内置三套预设**：`HarnessPreset`（`harnessPresetName`/`harnessPresetFromName`）、`initDeepResearch`（Plan → FanOut → Synthesize → Critique → Verify）、`initCodingLoop`（Read → Plan → Patch → Test/LSP → Verify）、`initBrowserUse`（Observe → Plan → Act → Verify）。

## Phase 2：可执行 `HarnessRunner` 与 Zstd 0B 休眠检查点（`lib/harness/runner.cp`）

- **`HarnessRunner`**：聚合 `HarnessGraph`、`BudgetGuard`、`LoopGuard` 与 `cap:agent` 的 `ZstdWarmPool`（默认 Zstd Level 3 + 可选共享只读字典），提供 `runUntilPause(handler, ctx, alloc)`、`hibernateToCheckpoint(alloc, key)`、`wakeFromCheckpoint(alloc, key)` 与 `resumeApproval(approved)`。
- **核心类型与错误集**：`RunnerError`、`StepExecOutcome`、`StepHandlerFn`、`RunStopReason`（`runStopReasonName`）、`CheckpointBytes`。
- **`ToolRegistryBridge`**：零 `anyopaque` 桥接器，将 `cap:agent` 的 `ToolRegistry.dispatch` 直接适配为 `StepHandlerFn`。
- **实测结果**（[cap/test/testCapHarnessE2E.cp](file:///data/dev/cp/cap/test/testCapHarnessE2E.cp)，5/5 PASS，零泄漏 `DebugAllocator`）：HITL 暂停时 Zstd 检查点 `1,451 B → 435 B`（**29% / 3.34x**）。
