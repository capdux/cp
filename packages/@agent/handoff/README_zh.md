# `@agent/handoff`

100% 纯 CP、零 FFI、确定性 `~init()` / `deinit()` RAII 的多租户 AI Agent **多智能体蜂群交接总线、防环能力路由器、乐观并发共享黑板、加权共识投票引擎与 RFC 8878 Zstd (`"HNB1"`) 归档休眠库**。

专为 Capdux 多智能体协同编排（如 `Planner -> Coder -> Reviewer -> Security Auditor`）及 CapClaw 智能客服路由（`客服路由 -> 账务专家 -> 技术专家`）设计，通过显式 `std.mem.Allocator` 与幂等 RAII 确保 **0 bytes leaked**。

## 核心特性

1. **多租户能力目录与负载均衡择优路由（`HandoffBusHub`）**
   - 按租户注册 Agent，声明能力标签（`capabilities`）、专家权重（`weight`）、最大并发上限（`max_inflight`）与在线状态（`Online` / `Draining` / `Offline`）。
   - 支持按 `target_capability` 自动择优路由：自动过滤 `Online`、未满载且未出现在当前交接 `hop_chain` 中的候选节点，按「空闲率 -> 绝对负载 -> 专家权重 -> 字典序 `agent_id`」确定性择优。
   - 严格多租户隔离，跨租户路由与查询不可见。

2. **防环交接总线与租约超时回收**
   - 支持显式目标（`to_agent_id`）与按能力自动路由交接，通过 `parent_handoff_id` 和 `escalateHandoff` 自动继承完整 `hop_chain` 与 `correlation_id`。
   - 内置**环路检测（`HandoffCycleDetected`）**与**最大跳数拦截（`MaxHopsExceeded`）**，触发前不污染容量计数。
   - 完整租约生命周期（`acceptHandoff` 签收、`completeHandoff` 完成回传、`escalateHandoff` 升级转交、`cancelHandoff` 取消），以及 `reclaimExpiredHandoffs` 超时自动回收释放卡死并发槽位。

3. **乐观并发共享黑板（Optimistic-CAS Blackboard）**
   - 按 `(tenant_id, namespace, key)` 存储多智能体共享工件与中间结论。
   - 支持基于 `expected_version` 的 CAS 乐观锁校验（版本不匹配返回 `VersionConflict`）与严格单调递增版本号。
   - 支持条目级 TTL 过期、主动清扫（`sweepExpiredBlackboard`）以及单调递增变更日志（`listBlackboardHistory`）与 FNV-1a64 摘要。

4. **多智能体加权共识投票引擎（Weighted Consensus）**
   - 内置 `Majority`（> 50% 简单多数）、`SuperMajority`（>= 2/3 绝对多数）、`Unanimous`（全票通过）与 `WeightedQuorum`（自定义权重阈值）四种共识策略。
   - 自动校验已注册投票者（`VoterNotRegistered`）、投票资格（`VoterNotEligible`）、防重复刷票（`DuplicateVote`），按 Agent 专家权重计票，并在剩余权重无法改变结果时自动早停标记 `Deadlocked`。

5. **RFC 8878 Zstd (`"HNB1"`) 归档休眠与原子冷恢复**
   - 基于 `cap:pack` `zstdCompressWithLevel` / `zstdDecompress` 与 36 字节双 FNV-1a64 自校验 `"HNB1"` 帧头，支持多租户协作态 0B 休眠。
   - 支持全量导出（`exportArchive`）、单租户导出（`exportTenantArchive`）、单比特篡改校验（`ChecksumMismatch`）与原子分阶段跨实例无损冷恢复（`importArchive`）。

6. **零分配并行 Fan-Out 汇聚与 Borda 排序共识（`src/fanOut.cp`、`src/borda.cp`）**
   - `FanOutAggregator`（`FanOutSlot`、`FanOutStatus`、`FanOutTaskState`、`FanOutSummary`）：零堆分配多智能体并行扇出/扇入法定人数汇聚器。
   - `resolveConsensus` 与 `resolveBordaRanking`（`AgentVote`、`VoteConsensusStatus`、`ConsensusResult`、`BordaResult`）：零分配自洽多数共识与 Borda 计数排名仲裁器。

## 快速上手

```cp
const std = @import("std");
import {
    HandoffBusHub,
    AgentRegistrationInput,
    HandoffRequestInput,
    BlackboardPutInput,
    ConsensusRoundInput,
    ConsensusVoteInput,
} from "@agent/handoff";

pub fn main(): void! {
    let gpa: std.heap.DebugAllocator(.{}) = .{};
    const alloc = gpa.allocator();
    defer * = gpa.deinit();

    let hub = HandoffBusHub.init(alloc);
    defer hub.deinit();

    // 1. 注册多智能体能力目录
    hub.registerAgent("tenant-capdux", AgentRegistrationInput {
        agent_id: "planner",
        role: "Planner",
        capabilities: &.{ "plan", "review" },
        weight: 3,
        max_inflight: 4,
        now_ms: 1_000,
    })?;
    hub.registerAgent("tenant-capdux", AgentRegistrationInput {
        agent_id: "coder",
        role: "Senior Coder",
        capabilities: &.{ "code", "review" },
        weight: 5,
        max_inflight: 2,
        now_ms: 1_000,
    })?;

    // 2. 按能力自动路由交接并完成
    let receipt = hub.handoff("tenant-capdux", HandoffRequestInput {
        from_agent_id: "planner",
        target_capability: "code",
        context_summary: "实现 HNB1 归档编解码",
        payload_json: "{\"module\":\"codec\"}",
        now_ms: 1_100,
    }, alloc)?;
    defer receipt.deinit();

    hub.acceptHandoff("tenant-capdux", receipt.handoff_id, receipt.to_agent_id, 1_150, 30_000)?;
    hub.completeHandoff("tenant-capdux", receipt.handoff_id, receipt.to_agent_id, "已完成", "{\"ok\":true}", 1_500)?;

    // 3. 乐观锁黑板写入
    * = hub.putBlackboard("tenant-capdux", BlackboardPutInput {
        namespace: "sprint-1",
        key: "design_doc",
        value: "v1-approved",
        author_agent_id: "planner",
        expected_version: 0,
        now_ms: 1_600,
    })?;

    // 4. 发起加权共识投票
    let round = hub.openConsensusRound("tenant-capdux", ConsensusRoundInput {
        round_id: "rnd-ship",
        topic: "是否发布新版本",
        policy: .Majority,
        options: &.{ "ship", "hold" },
        required_capability: "review",
        now_ms: 1_700,
    }, alloc)?;
    defer round.deinit();

    let res = hub.castConsensusVote("tenant-capdux", ConsensusVoteInput {
        round_id: "rnd-ship",
        voter_agent_id: "coder", // 权重 5 / 8 > 50% -> 立即通过
        option_id: "ship",
        now_ms: 1_750,
    }, alloc)?;
    defer res.deinit();

    // 5. 导出 "HNB1" Zstd 休眠归档
    const archive = hub.exportArchive(alloc)?;
    defer alloc.free(archive);
}
```

## 运行测试

```bash
cap test -m cap/test/testCapAgentHandoffBus.cp
```

## 许可证

MIT
