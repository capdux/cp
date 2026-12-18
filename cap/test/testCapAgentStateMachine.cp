// Comprehensive end-to-end test suite for @cap/agent-state-machine
// Covers 5 durable execution scenarios with `std.heap.DebugAllocator(.{})` 0-byte leak verification:
//   1. Multi-tenant workflow creation, idempotency deduplication, deterministic step execution,
//      zero-rerun `ReplayedHit` after restart, input-determinism mismatch guard, and cross-tenant isolation
//   2. Strict LIFO Saga compensating transactions: 3 steps succeed + 4th step fails ->
//      compensations execute strictly in `3 -> 2 -> 1` reverse order (with retry & out-of-order rejection)
//      and reach terminal `Compensated` (plus retry-exhaustion `CompensationFailed` verification)
//   3. External signal suspension/delivery (`awaitSignal` / `deliverSignal` including early-arriving
//      signal FIFO buffering) and timer suspension / batch wakeup (`awaitTimer` / `wakeDueTimers`)
//   4. Workflow cancellation, `max_steps` protection (`MaxStepsExceeded`), tenant metrics &
//      `renderWorkflowMarkdown` operations diagnostics report
//   5. RFC 8878 Zstd ("STM1") cold archive, single-bit tamper detection (`ChecksumMismatch`),
//      full & single-tenant privacy-isolated export, cross-instance lossless restore & real compression ratio

const std = @import("std");
import { test, expect, expect_eq } from "cap:test";
import {
    STM_MAGIC,
    STM_HEADER_SIZE,
    StateMachineError,
    WorkflowStatus,
    StepStatus,
    StepBeginOutcome,
    CompensationStatus,
    SignalWaitOutcome,
    WakeReason,
    StateMachineConfig,
    StartWorkflowInput,
    BeginStepInput,
    CompleteStepInput,
    FailStepInput,
    RegisterCompensationInput,
    AwaitSignalInput,
    DeliverSignalInput,
    AwaitTimerInput,
    AgentStateMachine,
    inspectArchiveHeader,
} from "@cap/agent-state-machine";

test("1. Multi-tenant idempotent workflows, deterministic step replay (ReplayedHit) & tenant isolation", () => {
    let gpa = std.heap.DebugAllocator(.{}).init;
    defer expect(gpa.deinit() == .ok);
    const alloc = gpa.allocator();

    let sm = AgentStateMachine.init(alloc)?;
    defer sm.deinit();

    // Start workflow in tenant-acme
    let start1 = sm.startWorkflow(alloc, StartWorkflowInput {
        tenant_id: "tenant-acme",
        workflow_id: "wf-deploy-001",
        workflow_type: "code_release_agent",
        idempotency_key: "req-idem-991",
        input_payload: "{\"repo\":\"cap-lang/cp\",\"sha\":\"abc1234\"}",
        now_ms: 1_000,
    })?;
    defer start1.deinit();
    expect(start1.created);
    expect(!start1.deduplicated);
    expect(start1.status == .Running);

    // Idempotent deduplication by idempotency_key even with a different workflow_id
    let start_dup = sm.startWorkflow(alloc, StartWorkflowInput {
        tenant_id: "tenant-acme",
        workflow_id: "wf-deploy-001-retry",
        workflow_type: "code_release_agent",
        idempotency_key: "req-idem-991",
        input_payload: "{\"repo\":\"cap-lang/cp\",\"sha\":\"abc1234\"}",
        now_ms: 1_050,
    })?;
    defer start_dup.deinit();
    expect(!start_dup.created);
    expect(start_dup.deduplicated);
    expect(std.mem.eql(u8, start_dup.workflow_id, "wf-deploy-001"));

    // Cross-tenant isolation: tenant-beta can use the exact same workflow_id & idempotency_key independently
    let start_beta = sm.startWorkflow(alloc, StartWorkflowInput {
        tenant_id: "tenant-beta",
        workflow_id: "wf-deploy-001",
        workflow_type: "billing_audit_agent",
        idempotency_key: "req-idem-991",
        input_payload: "{\"invoice\":\"inv-88\"}",
        now_ms: 1_100,
    })?;
    defer start_beta.deinit();
    expect(start_beta.created);
    expect_eq(sm.tenantCount(), 2);

    // Execute Step 1 (LLM planning)
    let s1 = sm.beginStep(alloc, BeginStepInput {
        tenant_id: "tenant-acme",
        workflow_id: "wf-deploy-001",
        step_id: "step-1-plan",
        step_name: "llm_generate_plan",
        input_payload: "prompt:plan-v1",
        now_ms: 1_200,
    })?;
    defer s1.deinit();
    expect(s1.outcome == .ExecuteNew);
    expect_eq(s1.attempt, 1);

    sm.completeStep(CompleteStepInput {
        tenant_id: "tenant-acme",
        workflow_id: "wf-deploy-001",
        step_id: "step-1-plan",
        output_payload: "{\"plan\":[\"build\",\"test\",\"release\"],\"tokens\":1420}",
        now_ms: 1_500,
    })?;

    // Execute Step 2 (CI build)
    let s2 = sm.beginStep(alloc, BeginStepInput {
        tenant_id: "tenant-acme",
        workflow_id: "wf-deploy-001",
        step_id: "step-2-build",
        step_name: "run_ci_build",
        input_payload: "target:linux-x86_64",
        now_ms: 1_600,
    })?;
    defer s2.deinit();
    expect(s2.outcome == .ExecuteNew);

    sm.completeStep(CompleteStepInput {
        tenant_id: "tenant-acme",
        workflow_id: "wf-deploy-001",
        step_id: "step-2-build",
        output_payload: "{\"artifact\":\"dist/cp-v1.tar.zst\"}",
        now_ms: 2_100,
    })?;

    // Simulate node restart / replay: re-entering step-1-plan MUST hit ReplayedHit with cached output
    let s1_replay = sm.beginStep(alloc, BeginStepInput {
        tenant_id: "tenant-acme",
        workflow_id: "wf-deploy-001",
        step_id: "step-1-plan",
        step_name: "llm_generate_plan",
        input_payload: "prompt:plan-v1",
        now_ms: 2_500,
    })?;
    defer s1_replay.deinit();
    expect(s1_replay.outcome == .ReplayedHit);
    expect(std.mem.eql(u8, s1_replay.cached_output, "{\"plan\":[\"build\",\"test\",\"release\"],\"tokens\":1420}"));

    // Non-deterministic input change on replay must be rejected with StepInputMismatch
    let mismatch_err = sm.beginStep(alloc, BeginStepInput {
        tenant_id: "tenant-acme",
        workflow_id: "wf-deploy-001",
        step_id: "step-1-plan",
        step_name: "llm_generate_plan",
        input_payload: "prompt:plan-v2-mutated",
        now_ms: 2_600,
    });
    expect(mismatch_err == error.StepInputMismatch);

    // Tenant isolation check: tenant-beta cannot see tenant-acme's step-1-plan
    let beta_snap = sm.getWorkflowSnapshot(alloc, "tenant-beta", "wf-deploy-001")?;
    defer beta_snap.deinit();
    expect_eq(beta_snap.steps.len, 0);

    // Complete workflow and verify stats
    sm.completeWorkflow("tenant-acme", "wf-deploy-001", "{\"released\":true}", 3_000)?;
    let acme_stats = sm.getTenantStats(alloc, "tenant-acme")?;
    defer acme_stats.deinit();
    expect_eq(acme_stats.completed_workflows, 1);
    expect_eq(acme_stats.total_steps_executed, 2);
    expect_eq(acme_stats.total_replayed_step_hits, 1);
});

test("2. Strict LIFO Saga compensating transactions (3 -> 2 -> 1 rollback, retry & CompensationFailed)", () => {
    let gpa = std.heap.DebugAllocator(.{}).init;
    defer expect(gpa.deinit() == .ok);
    const alloc = gpa.allocator();

    let sm = AgentStateMachine.init(alloc)?;
    defer sm.deinit();

    let start = sm.startWorkflow(alloc, StartWorkflowInput {
        tenant_id: "tenant-fin",
        workflow_id: "wf-saga-order-42",
        workflow_type: "autonomous_purchase_saga",
        now_ms: 10_000,
    })?;
    defer start.deinit();

    // Step 1: Reserve inventory -> register comp-1
    let st1 = sm.beginStep(alloc, BeginStepInput {
        tenant_id: "tenant-fin",
        workflow_id: "wf-saga-order-42",
        step_id: "step-1-reserve",
        step_name: "reserve_inventory",
        now_ms: 10_100,
    })?;
    defer st1.deinit();
    sm.completeStep(CompleteStepInput {
        tenant_id: "tenant-fin",
        workflow_id: "wf-saga-order-42",
        step_id: "step-1-reserve",
        output_payload: "resv-101",
        now_ms: 10_200,
    })?;
    const seq1 = sm.registerCompensation(RegisterCompensationInput {
        tenant_id: "tenant-fin",
        workflow_id: "wf-saga-order-42",
        step_id: "step-1-reserve",
        compensation_id: "comp-1-release-inventory",
        action_name: "release_inventory",
        payload: "resv-101",
        now_ms: 10_205,
    })?;
    expect_eq(seq1, 1);

    // Step 2: Pre-authorize card -> register comp-2
    let st2 = sm.beginStep(alloc, BeginStepInput {
        tenant_id: "tenant-fin",
        workflow_id: "wf-saga-order-42",
        step_id: "step-2-preauth",
        step_name: "preauth_payment",
        now_ms: 10_300,
    })?;
    defer st2.deinit();
    sm.completeStep(CompleteStepInput {
        tenant_id: "tenant-fin",
        workflow_id: "wf-saga-order-42",
        step_id: "step-2-preauth",
        output_payload: "auth-202",
        now_ms: 10_400,
    })?;
    const seq2 = sm.registerCompensation(RegisterCompensationInput {
        tenant_id: "tenant-fin",
        workflow_id: "wf-saga-order-42",
        step_id: "step-2-preauth",
        compensation_id: "comp-2-refund-preauth",
        action_name: "refund_preauth",
        payload: "auth-202",
        now_ms: 10_405,
    })?;
    expect_eq(seq2, 2);

    // Step 3: Create temp git branch & draft PR -> register comp-3
    let st3 = sm.beginStep(alloc, BeginStepInput {
        tenant_id: "tenant-fin",
        workflow_id: "wf-saga-order-42",
        step_id: "step-3-pr",
        step_name: "open_draft_pr",
        now_ms: 10_500,
    })?;
    defer st3.deinit();
    sm.completeStep(CompleteStepInput {
        tenant_id: "tenant-fin",
        workflow_id: "wf-saga-order-42",
        step_id: "step-3-pr",
        output_payload: "pr-303",
        now_ms: 10_600,
    })?;
    const seq3 = sm.registerCompensation(RegisterCompensationInput {
        tenant_id: "tenant-fin",
        workflow_id: "wf-saga-order-42",
        step_id: "step-3-pr",
        compensation_id: "comp-3-close-pr",
        action_name: "close_pr_and_delete_branch",
        payload: "pr-303",
        now_ms: 10_605,
    })?;
    expect_eq(seq3, 3);

    // Step 4 fails!
    let st4 = sm.beginStep(alloc, BeginStepInput {
        tenant_id: "tenant-fin",
        workflow_id: "wf-saga-order-42",
        step_id: "step-4-ship",
        step_name: "dispatch_shipment",
        now_ms: 10_700,
    })?;
    defer st4.deinit();
    sm.failStep(FailStepInput {
        tenant_id: "tenant-fin",
        workflow_id: "wf-saga-order-42",
        step_id: "step-4-ship",
        error_code: "CARRIER_REJECTED",
        error_message: "Destination warehouse offline",
        now_ms: 10_800,
    })?;

    // Trigger Saga rollback -> MUST schedule comp-3 FIRST (strict LIFO)
    let rb = sm.beginSagaRollback(
        alloc,
        "tenant-fin",
        "wf-saga-order-42",
        "step-4-ship failed: CARRIER_REJECTED",
        10_850,
    )?;
    defer rb.deinit();
    expect(rb.workflow_status == .Compensating);
    expect_eq(rb.total_compensations, 3);
    expect(rb.has_next_task);
    expect(std.mem.eql(u8, rb.next_task.?.compensation_id, "comp-3-close-pr"));
    expect_eq(rb.next_task.?.sequence, 3);

    // Out-of-order completion attempt (trying comp-1 before comp-3) MUST fail with CompensationOrderViolation
    const ooo_err = sm.completeCompensation(alloc, "tenant-fin", "wf-saga-order-42", "comp-1-release-inventory", 10_900);
    expect(ooo_err == error.CompensationOrderViolation);

    // Simulate transient failure on comp-3 -> should retry (attempt 2/3)
    let fail3 = sm.failCompensation(alloc, "tenant-fin", "wf-saga-order-42", "comp-3-close-pr", "GitHub 502", 10_950)?;
    defer fail3.deinit();
    expect(fail3.can_retry);
    expect_eq(fail3.attempt, 2);
    expect(fail3.workflow_status == .Compensating);

    // Complete comp-3 -> MUST advance to comp-2
    let c3 = sm.completeCompensation(alloc, "tenant-fin", "wf-saga-order-42", "comp-3-close-pr", 11_000)?;
    defer c3.deinit();
    expect(c3.workflow_status == .Compensating);
    expect_eq(c3.remaining_count, 2);
    expect(c3.has_next_task);
    expect(std.mem.eql(u8, c3.next_task.?.compensation_id, "comp-2-refund-preauth"));
    expect_eq(c3.next_task.?.sequence, 2);

    // Complete comp-2 -> MUST advance to comp-1
    let c2 = sm.completeCompensation(alloc, "tenant-fin", "wf-saga-order-42", "comp-2-refund-preauth", 11_100)?;
    defer c2.deinit();
    expect(c2.workflow_status == .Compensating);
    expect_eq(c2.remaining_count, 1);
    expect(c2.has_next_task);
    expect(std.mem.eql(u8, c2.next_task.?.compensation_id, "comp-1-release-inventory"));
    expect_eq(c2.next_task.?.sequence, 1);

    // Complete comp-1 -> MUST transition workflow to terminal Compensated
    let c1 = sm.completeCompensation(alloc, "tenant-fin", "wf-saga-order-42", "comp-1-release-inventory", 11_200)?;
    defer c1.deinit();
    expect(c1.workflow_status == .Compensated);
    expect_eq(c1.completed_count, 3);
    expect_eq(c1.remaining_count, 0);
    expect(!c1.has_next_task);

    // Also verify CompensationFailed terminal state when max_attempts is exhausted
    let start2 = sm.startWorkflow(alloc, StartWorkflowInput {
        tenant_id: "tenant-fin",
        workflow_id: "wf-saga-exhaust",
        workflow_type: "billing_saga",
        now_ms: 12_000,
    })?;
    defer start2.deinit();
    * = sm.registerCompensation(RegisterCompensationInput {
        tenant_id: "tenant-fin",
        workflow_id: "wf-saga-exhaust",
        step_id: "s1",
        compensation_id: "comp-hard-fail",
        action_name: "void_wire_transfer",
        max_attempts: 1,
        now_ms: 12_100,
    })?;
    let rb2 = sm.beginSagaRollback(alloc, "tenant-fin", "wf-saga-exhaust", "abort", 12_200)?;
    defer rb2.deinit();
    let f_hard = sm.failCompensation(alloc, "tenant-fin", "wf-saga-exhaust", "comp-hard-fail", "bank rejected", 12_300)?;
    defer f_hard.deinit();
    expect(!f_hard.can_retry);
    expect(f_hard.workflow_status == .CompensationFailed);
});

test("3. External signal suspension/delivery (incl. early buffering) & timer batch wakeup", () => {
    let gpa = std.heap.DebugAllocator(.{}).init;
    defer expect(gpa.deinit() == .ok);
    const alloc = gpa.allocator();

    let sm = AgentStateMachine.init(alloc)?;
    defer sm.deinit();

    // Workflow A: awaits human approval signal -> suspends -> delivered -> wakes up
    let wfa = sm.startWorkflow(alloc, StartWorkflowInput {
        tenant_id: "tenant-ops",
        workflow_id: "wf-approval-1",
        workflow_type: "prod_deploy_approval",
        now_ms: 20_000,
    })?;
    defer wfa.deinit();

    let wait_a = sm.awaitSignal(alloc, AwaitSignalInput {
        tenant_id: "tenant-ops",
        workflow_id: "wf-approval-1",
        signal_name: "human_approval",
        timeout_at_ms: 30_000,
        now_ms: 20_100,
    })?;
    defer wait_a.deinit();
    expect(wait_a.outcome == .Suspended);
    expect(wait_a.workflow_status == .SuspendedSignal);

    // Deliver approval signal -> wakes workflow immediately
    const del_a = sm.deliverSignal(DeliverSignalInput {
        tenant_id: "tenant-ops",
        workflow_id: "wf-approval-1",
        signal_name: "human_approval",
        sender_id: "cto@acme.io",
        payload: "{\"approved\":true,\"ticket\":\"OPS-77\"}",
        now_ms: 21_000,
    })?;
    expect(del_a.woke_workflow);
    expect(!del_a.buffered);
    expect(del_a.workflow_status == .Running);

    // Workflow B: early-arriving webhook signal is buffered BEFORE awaitSignal
    let wfb = sm.startWorkflow(alloc, StartWorkflowInput {
        tenant_id: "tenant-ops",
        workflow_id: "wf-webhook-early",
        workflow_type: "stripe_checkout_agent",
        now_ms: 20_000,
    })?;
    defer wfb.deinit();

    const del_early = sm.deliverSignal(DeliverSignalInput {
        tenant_id: "tenant-ops",
        workflow_id: "wf-webhook-early",
        signal_name: "payment_webhook",
        sender_id: "stripe",
        payload: "{\"paid\":9900}",
        now_ms: 20_200,
    })?;
    expect(!del_early.woke_workflow);
    expect(del_early.buffered);

    // Now awaitSignal MUST consume the buffered signal immediately without suspending
    let wait_b = sm.awaitSignal(alloc, AwaitSignalInput {
        tenant_id: "tenant-ops",
        workflow_id: "wf-webhook-early",
        signal_name: "payment_webhook",
        now_ms: 20_500,
    })?;
    defer wait_b.deinit();
    expect(wait_b.outcome == .DeliveredImmediately);
    expect(wait_b.workflow_status == .Running);
    expect(std.mem.eql(u8, wait_b.payload, "{\"paid\":9900}"));
    expect(std.mem.eql(u8, wait_b.sender_id, "stripe"));

    // Workflow C & D: timer suspension + signal timeout batch wakeup
    let wfc = sm.startWorkflow(alloc, StartWorkflowInput {
        tenant_id: "tenant-ops",
        workflow_id: "wf-cooldown-timer",
        workflow_type: "rate_limit_backoff",
        now_ms: 20_000,
    })?;
    defer wfc.deinit();
    sm.awaitTimer(AwaitTimerInput {
        tenant_id: "tenant-ops",
        workflow_id: "wf-cooldown-timer",
        timer_id: "tm-backoff-60s",
        fire_at_ms: 25_000,
        reason: "API 429 cooldown",
        now_ms: 20_300,
    })?;

    let wfd = sm.startWorkflow(alloc, StartWorkflowInput {
        tenant_id: "tenant-ops",
        workflow_id: "wf-sig-timeout",
        workflow_type: "approval_with_deadline",
        now_ms: 20_000,
    })?;
    defer wfd.deinit();
    let wait_d = sm.awaitSignal(alloc, AwaitSignalInput {
        tenant_id: "tenant-ops",
        workflow_id: "wf-sig-timeout",
        signal_name: "security_signoff",
        timeout_at_ms: 26_000,
        now_ms: 20_400,
    })?;
    defer wait_d.deinit();

    // At t=24_000: nothing is due yet
    let wake_early = sm.wakeDueTimers(alloc, "tenant-ops", 24_000)?;
    defer wake_early.deinit();
    expect_eq(wake_early.len(), 0);

    // At t=26_500: both timer (25_000) and signal timeout (26_000) wake up
    let wake_due = sm.wakeDueTimers(alloc, "tenant-ops", 26_500)?;
    defer wake_due.deinit();
    expect_eq(wake_due.len(), 2);
    expect_eq(wake_due.woken_timers, 1);
    expect_eq(wake_due.woken_signal_timeouts, 1);

    let snap_c = sm.getWorkflowSnapshot(alloc, "tenant-ops", "wf-cooldown-timer")?;
    defer snap_c.deinit();
    expect(snap_c.status == .Running);
});

test("4. Cancellation, max_steps guard (MaxStepsExceeded) & Markdown workflow report", () => {
    let gpa = std.heap.DebugAllocator(.{}).init;
    defer expect(gpa.deinit() == .ok);
    const alloc = gpa.allocator();

    let sm = AgentStateMachine.init(alloc)?;
    defer sm.deinit();

    // Workflow with strict max_steps = 2
    let start = sm.startWorkflow(alloc, StartWorkflowInput {
        tenant_id: "tenant-guard",
        workflow_id: "wf-bounded-2",
        workflow_type: "loop_guarded_agent",
        max_steps: 2,
        now_ms: 30_000,
    })?;
    defer start.deinit();

    let s1 = sm.beginStep(alloc, BeginStepInput {
        tenant_id: "tenant-guard",
        workflow_id: "wf-bounded-2",
        step_id: "s1",
        step_name: "fetch_context",
        now_ms: 30_100,
    })?;
    defer s1.deinit();
    sm.completeStep(CompleteStepInput {
        tenant_id: "tenant-guard",
        workflow_id: "wf-bounded-2",
        step_id: "s1",
        output_payload: "ok",
        now_ms: 30_200,
    })?;

    let s2 = sm.beginStep(alloc, BeginStepInput {
        tenant_id: "tenant-guard",
        workflow_id: "wf-bounded-2",
        step_id: "s2",
        step_name: "synthesize_answer",
        now_ms: 30_300,
    })?;
    defer s2.deinit();
    sm.completeStep(CompleteStepInput {
        tenant_id: "tenant-guard",
        workflow_id: "wf-bounded-2",
        step_id: "s2",
        output_payload: "ok",
        now_ms: 30_400,
    })?;

    // 3rd step MUST be blocked by MaxStepsExceeded
    const step3_err = sm.beginStep(alloc, BeginStepInput {
        tenant_id: "tenant-guard",
        workflow_id: "wf-bounded-2",
        step_id: "s3",
        step_name: "runaway_step",
        now_ms: 30_500,
    });
    expect(step3_err == error.MaxStepsExceeded);

    // Cancel workflow
    sm.cancelWorkflow("tenant-guard", "wf-bounded-2", "operator aborted after max_steps hit", 30_600)?;
    let snap = sm.getWorkflowSnapshot(alloc, "tenant-guard", "wf-bounded-2")?;
    defer snap.deinit();
    expect(snap.status == .Cancelled);

    // Render Markdown operations report
    const md = sm.renderWorkflowMarkdown(alloc, "tenant-guard", "wf-bounded-2")?;
    defer alloc.free(md);
    expect(std.mem.indexOf(u8, md, "# Durable Workflow Report: `wf-bounded-2`") != null);
    expect(std.mem.indexOf(u8, md, "`Cancelled`") != null);
    expect(std.mem.indexOf(u8, md, "fetch_context") != null);
    expect(std.mem.indexOf(u8, md, "synthesize_answer") != null);

    const metrics = sm.getMetrics();
    expect_eq(metrics.tenant_count, 1);
    expect_eq(metrics.workflow_count, 1);
    expect_eq(metrics.terminal_workflows, 1);
});

test("5. RFC 8878 Zstd (STM1) cold archive, single-bit tamper detection & cross-instance lossless restore", () => {
    let gpa = std.heap.DebugAllocator(.{}).init;
    defer expect(gpa.deinit() == .ok);
    const alloc = gpa.allocator();

    let src = AgentStateMachine.init(alloc)?;
    defer src.deinit();

    // Populate two tenants with rich workflows, steps, compensations & buffered signals
    let idx: usize = 0;
    while (idx < 6) {
        let wf_id_buf: [64]u8 = undefined;
        const wf_id = std.fmt.bufPrint(&wf_id_buf, "wf-acme-batch-{d}", .{idx}) catch unreachable;
        let st = src.startWorkflow(alloc, StartWorkflowInput {
            tenant_id: "tenant-acme",
            workflow_id: wf_id,
            workflow_type: "multi_agent_code_pipeline",
            input_payload: "{\"repo\":\"cap-lang/cp\",\"branch\":\"main\",\"mode\":\"durable-saga\"}",
            now_ms: 40_000 + @as(i64, @intCast(idx * 100)),
        })?;
        st.deinit();

        let b1 = src.beginStep(alloc, BeginStepInput {
            tenant_id: "tenant-acme",
            workflow_id: wf_id,
            step_id: "step-llm-plan",
            step_name: "generate_architecture_plan",
            input_payload: "spec:durable-state-machine-v1",
            now_ms: 40_010 + @as(i64, @intCast(idx * 100)),
        })?;
        b1.deinit();
        src.completeStep(CompleteStepInput {
            tenant_id: "tenant-acme",
            workflow_id: wf_id,
            step_id: "step-llm-plan",
            output_payload: "{\"steps\":[\"compile\",\"test\",\"deploy\"],\"cached\":true}",
            now_ms: 40_020 + @as(i64, @intCast(idx * 100)),
        })?;
        * = src.registerCompensation(RegisterCompensationInput {
            tenant_id: "tenant-acme",
            workflow_id: wf_id,
            step_id: "step-llm-plan",
            compensation_id: "comp-cleanup-branch",
            action_name: "delete_temporary_git_branch",
            payload: "{\"branch\":\"tmp/agent-run\"}",
            now_ms: 40_025 + @as(i64, @intCast(idx * 100)),
        })?;
        idx += 1;
    }

    // Second tenant for privacy-isolated single-tenant export verification
    let t2 = src.startWorkflow(alloc, StartWorkflowInput {
        tenant_id: "tenant-secret",
        workflow_id: "wf-secret-01",
        workflow_type: "private_compliance_audit",
        input_payload: "{\"classification\":\"confidential\"}",
        now_ms: 50_000,
    })?;
    t2.deinit();
    * = src.deliverSignal(DeliverSignalInput {
        tenant_id: "tenant-secret",
        workflow_id: "wf-secret-01",
        signal_name: "auditor_token",
        sender_id: "sec-ops",
        payload: "{\"token\":\"tok-999\"}",
        now_ms: 50_100,
    })?;

    // Full archive export
    const full_archive = src.exportArchive(alloc)?;
    defer alloc.free(full_archive);

    const hdr = inspectArchiveHeader(full_archive)?;
    expect_eq(hdr.tenant_count, 2);
    expect(hdr.raw_len > 0);
    expect(full_archive.len < hdr.raw_len);
    std.debug.print(
        "[STM1 Archive] raw={d}B -> compressed={d}B (ratio={d}.{d:0>2}%)\n",
        .{
            hdr.raw_len,
            full_archive.len,
            hdr.compressionRatioBps() / 100,
            hdr.compressionRatioBps() % 100,
        },
    );

    // Single-bit tamper detection (flip 1 bit in compressed payload)
    let tampered = alloc.dupe(u8, full_archive) catch return error.OutOfMemory;
    defer alloc.free(tampered);
    tampered[STM_HEADER_SIZE + 3] ^= 0x01;
    expect(inspectArchiveHeader(tampered) == error.ChecksumMismatch);

    // Full cross-instance lossless restore
    let restored = AgentStateMachine.init(alloc)?;
    defer restored.deinit();
    const imp_rep = restored.importArchive(full_archive, true)?;
    expect_eq(imp_rep.tenants_imported, 2);
    expect_eq(imp_rep.workflows_imported, 7);
    expect_eq(imp_rep.steps_imported, 6);
    expect_eq(imp_rep.compensations_imported, 6);
    expect_eq(imp_rep.buffered_signals_imported, 1);

    // Verify replayed step works identically on the cold-restored instance!
    let replay_after_cold = restored.beginStep(alloc, BeginStepInput {
        tenant_id: "tenant-acme",
        workflow_id: "wf-acme-batch-0",
        step_id: "step-llm-plan",
        step_name: "generate_architecture_plan",
        input_payload: "spec:durable-state-machine-v1",
        now_ms: 60_000,
    })?;
    defer replay_after_cold.deinit();
    expect(replay_after_cold.outcome == .ReplayedHit);
    expect(std.mem.eql(u8, replay_after_cold.cached_output, "{\"steps\":[\"compile\",\"test\",\"deploy\"],\"cached\":true}"));

    // Single-tenant privacy-isolated export & restore
    const single_archive = src.exportTenantArchive(alloc, "tenant-secret")?;
    defer alloc.free(single_archive);
    let isolated = AgentStateMachine.init(alloc)?;
    defer isolated.deinit();
    const single_rep = isolated.importArchive(single_archive, true)?;
    expect_eq(single_rep.tenants_imported, 1);
    expect(isolated.hasTenant("tenant-secret"));
    expect(!isolated.hasTenant("tenant-acme"));

    // Verify buffered signal survived single-tenant cold archive
    let consumed = isolated.awaitSignal(alloc, AwaitSignalInput {
        tenant_id: "tenant-secret",
        workflow_id: "wf-secret-01",
        signal_name: "auditor_token",
        now_ms: 61_000,
    })?;
    defer consumed.deinit();
    expect(consumed.outcome == .DeliveredImmediately);
    expect(std.mem.eql(u8, consumed.payload, "{\"token\":\"tok-999\"}"));
});
