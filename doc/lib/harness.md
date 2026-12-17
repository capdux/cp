# `cap:harness` — 轻量级纯 CP 通用智能体编排标准库

> 源码：[lib/harness/index.cp](file:///data/dev/cp/lib/harness/index.cp) · 测试：[cap/test/testCapHarness.cp](file:///data/dev/cp/cap/test/testCapHarness.cp)  
> 定位：位于 `cap:agent`（L0 开源底座）与 Capdux（L0 0B 休眠容器）之上的 L1 通用编排层，纯 CP 零外部依赖，确定性 `~init()` RAII 释放。

## 核心原语

1. **StateGraph / Plan-Execute-Verify 状态机**：`HarnessPhase`、`StepStatus`、`PlanStep`、`HarnessGraph`（支持依赖步骤推进、失败重试、Critique 反思与 HITL `requestApproval` / `resumeApproval`）。
2. **0B 休眠 Checkpoint 序列化**：`HarnessCheckpoint`、`serializeCheckpointJson(alloc, graph)`、`restoreCheckpointJson(alloc, json)`，支持长任务在等待人工审批或外部回调期间落盘/压入 `ZstdWarmPool` 实现 0 B 内存休眠与秒级恢复。
3. **Sub-Agent Fan-Out / Join 与 Handoff**：`JoinPolicy`（`All` / `Any` / `Quorum`）、`FanOutBatch`、`HandoffDirective`。
4. **Loop & Budget 熔断护栏**：`HarnessBudget`、`BudgetGuard`（步数/Token/耗时/连续错误风暴限制）、`LoopGuard`（64 槽环形缓冲区检测重复 `(tool, args_hash)` 与 A-B-A-B 乒乓死循环）。
5. **内置三套预设**：`initDeepResearch`（Plan → FanOut → Synthesize → Critique → Verify）、`initCodingLoop`（Read → Plan → Patch → Test/LSP → Verify）、`initBrowserUse`（Observe → Plan → Act → Verify）。
