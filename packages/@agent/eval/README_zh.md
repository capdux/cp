# `@agent/eval`

100% 纯 CP、零 FFI、确定性 `~init()`/`deinit()` RAII 的多租户 AI Agent 离线/在线评测基准、无偏 `Pass@k` 统计、工具调用轨迹断言、版本回归门禁、Markdown Scorecard 导出与 RFC 8878 Zstd（`"EVL1"`）自校验归档恢复包。

专为 **CapClaw** / **CapCode** / **Harness** 提供持续质量守卫与发布门禁。

## 核心特性

1. **多租户评测数据集与断言规则引擎（`EvalSuiteHub`）**：
   - 严格按 `tenant_id` 隔离私有评测集与评测运行，同时支持全局只读公共基准集（`owner_tenant_id == ""`）供多租户共享引用且防止越权篡改。
   - 内置 6 类零 FFI 确定性断言规则：`ExactMatch`、`ContainsSubstring`、`NotContains`（敏感词/拒绝词检查）、`ToolSequenceMatch`（工具调用轨迹序列精确校验）、`MaxLatencyMs`、`MaxTokens`，支持 `0..10000 bps` 归一化加权评分与必选断言约束。
2. **精确无偏 `Pass@k` 估计器（`computePassAtK` / `EvalRunReport`）**：
   - 实现标准 Codex / HumanEval 精确无偏公式 `pass@k = 1 - C(n - c, k) / C(n, k)`，采用对数空间累乘，数值稳定、零阶乘溢出。
   - 按 `(tenant_id, suite_id, model_id, prompt_version)` 聚合输出 `pass@1`、`pass@k`、平均加权分（bps）、P50/P95 延迟与平均 Token 成本。
3. **版本回归门禁对比（`compareRuns` / `RegressionVerdict`）**：
   - 对比 `baseline_run_id` 与 `candidate_run_id`，按可配置阈值（`max_pass_drop_bps`、`max_latency_increase_bps`、`max_cost_increase_bps`）输出 `Pass` / `Warn` / `BlockRelease` 判定与精确逐用例回退列表（`regressed_cases`）。
4. **Markdown Scorecard 导出与 RFC 8878 Zstd（`"EVL1"`）归档恢复**：
   - `exportMarkdownScorecard` 生成可读性强、可直接接入 CI/PR 评论的 Markdown Scorecard。
   - 基于 `cap:pack` 将完整评测集、引用的公共基准、运行记录与全部 trial 序列化压缩为 36 字节 `"EVL1"` 双 FNV-1a 64 位校验帧，支持跨实例原子无损恢复与复核对比。
5. **零泄漏确定性内存安全**：
   - 全程支持 `~init()` 与 `deinit()` 幂等释放，经 `std.heap.DebugAllocator(.{})` 严格验证 0 字节内存泄漏。
6. **零分配评测算法子模块（`textMetrics`、`abEval`、`evalGate`、`evalJudge`、`traceEval`）**：
   - `src/textMetrics.cp`：`exactMatchNormalized`、`tokenOverlapF1`（`TextF1Result`）、`scoreToolTrajectory`（`TrajectoryScore`）。
   - `src/abEval.cp`：`AgentAbEvaluator`、`computeWilsonInterval95`（`WilsonInterval`、`AbEvalGateConfig`、`AbComparisonReport`、`AbVerdictKind`）成对 A/B 显著性检验。
   - `src/evalGate.cp`：`evaluateAgentGate`、`compareWithBaselineGate`、`renderEvalGateSummary`（`EvalGateThresholds`、`EvalCaseResult` / `EvalGateInput`、`EvalGateReport`）多指标 CI 门禁。
   - `src/evalJudge.cp`：`resolvePairwiseSwap`、`PairwiseJudgeAggregator`、`RubricScorer`、`ArenaEloTable` 位置偏置消除、多维加权量表与 Arena Elo 排名。
   - `src/traceEval.cp`：`evaluateTraceContract`、`evaluateTraceBatch`、`TraceSuiteAccumulator`、`traceToolHash`（`TraceContract`、`TraceToolStep` / `TraceStep`、`TraceAssertionReport`）工具轨迹契约断言。
