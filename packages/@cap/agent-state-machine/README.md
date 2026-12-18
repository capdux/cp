# `@cap/agent-state-machine`

Pure-CP, zero-FFI multi-tenant AI Agent **Durable Execution, Deterministic Step Replay Log, Strict LIFO Saga Compensating Transactions & Signal/Timer Hibernation Engine** for **Capdux / CapClaw / CapCode**.

## Key Capabilities

1. **Deterministic Step Replay Log (`beginStep` / `completeStep` / `failStep`)**
   - Every workflow step persists its `step_id`, FNV-1a64 `input_hash`, attempt count, replay hit counter, status, and output payload.
   - Across hours/days of suspension or node restarts, re-entering a completed `step_id` validates input determinism (`StepInputMismatch` guard) and immediately returns `StepBeginOutcome.ReplayedHit` with the cached output—never re-invoking expensive LLM calls or side-effecting APIs.
2. **Strict LIFO Saga Compensating Transactions (`registerCompensation` / `beginSagaRollback` / `nextCompensation` / `completeCompensation` / `failCompensation`)**
   - Binds rollback actions (revert PR, refund pre-authorization, delete temp branch) with monotonically increasing sequence numbers.
   - On downstream failure, `beginSagaRollback` enforces strict reverse LIFO execution (`step N -> ... -> step 1`), rejects out-of-order completion (`CompensationOrderViolation`), supports bounded retries, and drives workflows cleanly to `Compensated` or `CompensationFailed`.
3. **External Signal & Timer Suspension (`awaitSignal` / `deliverSignal` / `awaitTimer` / `wakeDueTimers`)**
   - Transitions workflows into `SuspendedSignal` or `SuspendedTimer` for Capdux 0B hibernation.
   - Buffers early-arriving signals in FIFO order so `awaitSignal` immediately consumes them (`DeliveredImmediately`) without blocking.
   - Batch-wakes due timers and expired signal waits via `wakeDueTimers`.
4. **RFC 8878 Zstd `"STM1"` Cold Archive & Atomic Staged Recovery**
   - 36-byte dual FNV-1a64 self-verifying `"STM1"` binary frame compressed with `cap:pack` Zstd.
   - Supports full-engine and single-tenant privacy-isolated export, single-bit tamper detection (`ChecksumMismatch`), and atomic staged cross-instance restore with `DebugAllocator` **0 bytes leaked**.
5. **Operations Diagnostics (`renderWorkflowMarkdown`, `getTenantStats`, `getMetrics`)**
   - Built-in Markdown report renderer for step replay tables, LIFO Saga compensation stacks, and suspension metadata.

## Quick Start (Durable Saga Example)

```cp
const std = @import("std");
import {
    AgentStateMachine,
    StartWorkflowInput,
    BeginStepInput,
    CompleteStepInput,
    FailStepInput,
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

    // Step 1: Reserve inventory & register LIFO compensation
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

    // Suppose Step 2 fails -> trigger strict LIFO rollback
    let rb = sm.beginSagaRollback(alloc, "tenant-acme", "wf-order-1001", "payment_declined", 1_500)?;
    defer rb.deinit();
    if (rb.has_next_task) {
        // Execute rollback action for rb.next_task.?.action_name, then mark complete:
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

## License

MIT
