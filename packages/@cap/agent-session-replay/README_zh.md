# `@cap/agent-session-replay`

100% 纯 CP、零 FFI、确定性 `~init()`/`deinit()` RAII 的多租户 AI Agent **确定性飞行记录器、时间旅行回放游标、离线工具 Stub 注入器、分叉重放引擎、双轨迹结构化差异诊断与 RFC 8878 Zstd（`"SRP1"`）防篡改归档库**。

与 `@cap/agent-eval-suite`、`@cap/agent-telemetry-hub`、`@cap/agent-audit-trail` 和 `@cap/code-session` 深度互补，面向 Capdux / CapClaw / CapCode 的生产故障回溯与零网络离线回归测试。

## 核心能力

1. **多租户飞行记录器（`FlightRecorder` / `ReplayHub`）**
   - 按 `(tenant_id, session_id)` 复合键严格隔离多租户轨迹，不同租户可使用相同 `session_id` 且互不干扰。
   - 完整录制 9 类事件：`UserInput`、`LlmRequest`、`LlmResponse`、`ToolCall`、`ToolResult`、`GuardrailDecision`、`MemoryCheckpoint`、`ErrorEvent`、`SessionEnd`。
   - 每条事件自带单调递增 `seq`、逻辑时间戳、模型名、Token 统计、微美元成本、耗时、父步索引以及链式 FNV-1a64 防篡改哈希（`verifySessionChain`）。

2. **时间旅行回放游标（`ReplayCursor` & `ReplayStateSnapshot`）**
   - 独立 RAII 时间线快照，支持单步前进（`stepForward`）、单步后退（`stepBackward`）、随机跳转（`seekTo(seq)`）与一键重置（`rewind`）。
   - 在任意历史步骤精确重建或回滚累计状态：已消耗输入/输出 Tokens、累计微美元成本、累计耗时、LLM 轮次、按工具聚合的调用统计表、护栏拦截数、错误数及最近 `MemoryCheckpoint` 状态哈希。

3. **零网络确定性工具 Stub（`DeterministicStub`）**
   - 自动从录制轨迹中配对 `(tool_name, args_hash) -> ToolResult`，在离线回放时零外部 API 调用直接返回录制结果。
   - 支持 `Strict` 模式（参数漂移时报错 `ReplayError.StubArgsDrift`）与 `RelaxedByName` 模式（返回同名录制结果并置位 `args_drifted = true` 与累加 `drift_warnings`），同时记录精确命中、降级命中、未命中与剩余条目统计。

4. **分叉重放（`forkFromStep`）**
   - 从任意历史步骤 `fork_seq` 无损克隆前缀事件到新分支会话，保留谱系信息（`parent_session_id`、`forked_from_seq`），允许注入修改后的 Prompt/Tool/Guardrail 事件独立演化对比。

5. **双轨迹结构化差异诊断与 Markdown 报告（`diffTrajectories` & `renderDiffMarkdown`）**
   - 精确定位首次分叉步骤（`first_divergence_step`）与根因说明（`divergence_reason`）。
   - 使用动态规划 LCS 对齐 Baseline 与 Candidate 的工具调用序列，准确分类 `Added` / `Removed` / `Modified` 变更。
   - 自动计算 Token、微美元成本、延迟漂移量及护栏决策变化，一键渲染可直接粘贴到 PR/排障工单的 Markdown 诊断报告。

6. **RFC 8878 Zstd（`"SRP1"`）防篡改归档与恢复**
   - 36 字节双 FNV-1a64 自校验 `"SRP1"` 帧头 + `cap:pack` Zstd 压缩。
   - 支持全量导出（`exportArchive`）、单租户导出（`exportTenantArchive`）、零分配帧头检验（`inspectArchiveHeader`）、单比特篡改拦截（`ChecksumMismatch`）与原子跨实例无损恢复（`importArchive`）。

## 快速上手

```cp
const std = @import("std");
import {
    FlightRecorder,
    StubMatchMode,
    GuardrailAction,
    diffTrajectories,
    renderDiffMarkdown,
    inspectArchiveHeader,
} from "@cap/agent-session-replay";

pub fn runReplayDemo(alloc: std.mem.Allocator): void! {
    let hub = FlightRecorder.init(alloc);
    defer hub.deinit();

    // 1. 录制 Agent 执行轨迹
    hub.startSession("tenant-acme", "sess-base", 1000)?;
    const u1 = hub.recordUserInput("tenant-acme", "sess-base", 1010, "审计发票 #42")?;
    const l1 = hub.recordLlmResponse("tenant-acme", "sess-base", 1120, u1, "claude-sonnet-4", "查询数据库", 600, 90, 1800, 110)?;
    const tc = hub.recordToolCall("tenant-acme", "sess-base", 1130, l1, "sql_query", "{\"id\":42}")?;
    * = hub.recordToolResult("tenant-acme", "sess-base", 1180, tc, "sql_query", "{\"amount\":9200}", 50, false, 0)?;
    * = hub.endSession("tenant-acme", "sess-base", 1200, false, "ok")?;

    // 2. 时间旅行游标随机跳转与状态重建
    let cursor = hub.openCursor(alloc, "tenant-acme", "sess-base")?;
    defer cursor.deinit();
    * = cursor.seekTo(4)?;
    let snap = cursor.snapshotState(alloc)?;
    defer snap.deinit();

    // 3. 离线确定性工具 Stub（零网络调用）
    let stub = hub.buildDeterministicStub(alloc, "tenant-acme", "sess-base", .Strict)?;
    defer stub.deinit();
    const res = stub.invoke("sql_query", "{\"id\":42}")?;
    _ = res;

    // 4. 分叉重放并生成双轨迹差异 Markdown 报告
    * = hub.forkFromStep("tenant-acme", "sess-base", "sess-cand", 2, 2000)?;
    const tc2 = hub.recordToolCall("tenant-acme", "sess-cand", 2010, 2, "sql_query", "{\"id\":42,\"strict\":true}")?;
    * = hub.recordToolResult("tenant-acme", "sess-cand", 2050, tc2, "sql_query", "{\"amount\":9200}", 40, false, 0)?;
    * = hub.recordGuardrail("tenant-acme", "sess-cand", 2060, 4, .Block, "dlp.iban", "拦截敏感账号")?;
    * = hub.endSession("tenant-acme", "sess-cand", 2070, true, "blocked")?;

    let diff = diffTrajectories(alloc, hub, "tenant-acme", "sess-base", "sess-cand")?;
    defer diff.deinit();
    const md = renderDiffMarkdown(alloc, diff)?;
    defer alloc.free(md);

    // 5. 导出 RFC 8878 Zstd ("SRP1") 归档并跨实例无损恢复
    const archive = hub.exportArchive(alloc)?;
    defer alloc.free(archive);
    const hdr = inspectArchiveHeader(archive)?;
    _ = hdr;

    let restored = FlightRecorder.init(alloc);
    defer restored.deinit();
    * = restored.importArchive(archive)?;
}
```

## 许可证

MIT
