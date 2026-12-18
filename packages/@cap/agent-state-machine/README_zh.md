# `@cap/agent-state-machine`

100% 纯 CP、零 FFI、确定性 `~init()`/`deinit()` RAII 的多租户 AI Agent **持久化 Saga 补偿事务、确定性步骤日志与外部信号/定时挂起恢复引擎**，将 Temporal / Restate 级别的 Durable Execution 原生带入 **Capdux / CapClaw / CapCode**。

## 核心能力

1. **确定性步骤日志与零重跑回放（`beginStep` / `completeStep` / `failStep`）**
   - 长程 Agent 工作流跨越数小时/数天休眠或节点重启时，完整记录每个步骤的 `step_id`、FNV-1a64 `input_hash`、尝试次数、回放命中数与输出载荷。
   - 再次进入已完成步骤时校验输入确定性（防分叉 `StepInputMismatch`），幂等命中日志直接返回 `StepBeginOutcome.ReplayedHit` 与缓存输出，绝不重复调用大模型或扣费 API。
2. **严格 LIFO 逆序 Saga 补偿事务（`registerCompensation` / `beginSagaRollback` / `nextCompensation` / `completeCompensation` / `failCompensation`）**
   - 为每个已成功步骤注册带单调递增序号的补偿动作（如撤销 PR、退还预授权、删除临时分支）。
   - 下游失败触发回滚后，严格按 `step N -> ... -> step 1` 逆序调度，拒绝乱序完成（`CompensationOrderViolation`），支持补偿失败有界重试，并驱动工作流收敛至 `Compensated` 或 `CompensationFailed` 终态。
3. **外部信号与定时挂起/批量唤醒（`awaitSignal` / `deliverSignal` / `awaitTimer` / `wakeDueTimers`）**
   - 等待人工审批信号、Webhook 回调或定时冷却时进入 `SuspendedSignal` / `SuspendedTimer` 态，支持 Capdux 0B 休眠。
   - 支持**提前到达信号 FIFO 缓冲**：信号先于 `awaitSignal` 到达时自动入队，后续等待即刻返回 `DeliveredImmediately` 不挂起。
   - 支持按租户或全量扫描批量唤醒到期定时器与超时信号等待（`wakeDueTimers`）。
4. **RFC 8878 Zstd `"STM1"` 冷归档与跨实例无损恢复**
   - 36 字节双 FNV-1a64 自校验 `"STM1"` 帧头 + `cap:pack` Zstd 压缩。
   - 支持全量导出与单租户隐私隔离导出、单比特篡改检测（`ChecksumMismatch`）及分阶段原子恢复，`std.heap.DebugAllocator(.{})` 验证 **0 bytes leaked**。
5. **运维诊断与 Markdown 报表（`renderWorkflowMarkdown` / `getTenantStats` / `getMetrics`）**
   - 内置工作流 Markdown 诊断报表，直观展示步骤回放日志表、LIFO Saga 补偿栈与挂起/失败上下文。

## 快速上手（Durable Saga 示例）

```cp
const std = @import("std");
import {
    AgentStateMachine,
    StartWorkflowInput,
    BeginStepInput,
    CompleteStepInput,
    RegisterCompensationInput,
} from "@cap/agent-state-machine";

pub fn runOrderSaga(alloc: std.mem.Allocator): void! {
    let sm = AgentStateMachine.init(alloc)?;
    defer sm.deinit();

    let start = sm.startWorkflow(alloc, StartWorkflowInput {
        tenant_id: "tenant-acme",
        workflow_id: "wf-order-1001",
        workflow_type: "autonomous_checkout_saga",
        idempotency_key: "order-1001",
        now_ms: 1_000,
    })?;
    defer start.deinit();

    // 步骤 1：锁定库存并注册 LIFO 补偿动作
    let s1 = sm.beginStep(alloc, BeginStepInput {
        tenant_id: "tenant-acme",
        workflow_id: "wf-order-1001",
        step_id: "step-1-reserve",
        step_name: "reserve_inventory",
        input_payload: "sku:gpu-h100",
        now_ms: 1_100,
    })?;
    defer s1.deinit();

    if (s1.outcome != .ReplayedHit) {
        sm.completeStep(CompleteStepInput {
            tenant_id: "tenant-acme",
            workflow_id: "wf-order-1001",
            step_id: "step-1-reserve",
            output_payload: "resv-9001",
            now_ms: 1_200,
        })?;
        * = sm.registerCompensation(RegisterCompensationInput {
            tenant_id: "tenant-acme",
            workflow_id: "wf-order-1001",
            step_id: "step-1-reserve",
            compensation_id: "comp-1-release",
            action_name: "release_inventory",
            payload: "resv-9001",
            now_ms: 1_210,
        })?;
    }

    // 若后续步骤失败 -> 触发严格 LIFO 逆序回滚
    let rb = sm.beginSagaRollback(alloc, "tenant-acme", "wf-order-1001", "payment_declined", 1_500)?;
    defer rb.deinit();
    if (rb.has_next_task) {
        let done = sm.completeCompensation(
            alloc,
            "tenant-acme",
            "wf-order-1001",
            rb.next_task.?.compensation_id,
            1_600,
        )?;
        defer done.deinit();
    }
}
```

## 许可协议

MIT
