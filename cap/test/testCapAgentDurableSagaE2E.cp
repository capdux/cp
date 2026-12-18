// Multi-Tenant Durable Saga Workflow, Human Approval, Billing Pre-Auth & Cold Hibernation E2E Test (Batch 136a)
//
// Exercises 7 pure-CP, zero-FFI packages in a unified durable long-running Agent Saga pipeline
// under a single `std.heap.DebugAllocator(.{})` per test with strict 0-bytes-leaked verification:
//   1. @cap/agent-state-machine  — Durable step memoization (`ReplayedHit`), strict LIFO Saga
//                                  compensations, external signal/timer suspension & wakeup,
//                                  Markdown diagnostics & "STM1" Zstd cold archive
//   2. @cap/agent-billing-ledger — 64-bit integer micro-USD prepaid ledger, pre-authorization
//                                  `holdEstimate` / `settleHold` / `releaseHold` & "BLG1" Zstd archive
//   3. @cap/agent-approval-gate  — Multi-tenant 2-of-2 quorum approval policy, anti-self-approval,
//                                  one-time execution grant & "APG1" Zstd archive
//   4. @cap/agent-event-bus      — AMQP/NATS wildcard topic pub/sub (`workflow.#`, `saga.#`),
//                                  independent consumer groups & idempotency deduplication
//   5. @cap/agent-cron-scheduler — 5-field POSIX Cron release-window trigger & lease completion
//   6. @cap/agent-audit-trail    — Tamper-evident SHA-256 hash chain, secret auto-redaction &
//                                  "AUD1" Zstd archive
//   7. @cap/agent-memory-sync    — Hot -> Warm -> Cold tiered compression & "AMS1" cold hydration
//
// Scenarios:
//   1. Long-Running PR Release & Billing Workflow:
//      CronSchedulerHub release window -> `startWorkflow` -> Step 1 `BillingLedgerHub.holdEstimate`
//      + `registerCompensation` -> Step 2 `awaitSignal("human_approval")` approved by
//      `ApprovalGateHub` (2-of-2 quorum) -> `deliverSignal` wakeup -> simulated node restart
//      re-running `beginStep` hits `ReplayedHit` (0ms, zero duplicate billing) -> `settleHold`
//      settlement -> `EventBusHub` publishes `workflow.completed` -> SHA-256 `AuditTrailHub`
//   2. Step 3 Deployment Failure -> Strict LIFO Saga Rollback:
//      Step 1 (`holdEstimate` + comp-1) -> Step 2 (staging + comp-2) -> Step 3 `failStep` ->
//      `beginSagaRollback` enforces strict LIFO (`comp-2` -> `comp-1`, rejects out-of-order with
//      `CompensationOrderViolation`), retries transient failure, executes `releaseHold`, converges
//      to `Compensated`, publishes `saga.compensated` via `EventBusHub` & records SHA-256 audit chain
//   3. Cold Hibernation While Suspended (`SuspendedSignal` & `SuspendedTimer`):
//      Archive "STM1" + "BLG1" + "APG1" + "AUD1" Zstd frames into `TieredMemoryPool` -> export
//      "AMS1" cold frames -> cross-tenant isolation (`TenantMismatch`) + single-bit tamper
//      detection (`ChecksumMismatch`) -> cold restore to brand-new instances -> `wakeDueTimers` &
//      final quorum approval + `deliverSignal` wakeup -> lossless settlement & completion (0B leaked)

const std = @import("std");
import { test, expect, expect_eq } from "cap:test";

import {
    STM_MAGIC,
    STM_HEADER_SIZE,
    StateMachineError,
    WorkflowStatus,
    StepBeginOutcome,
    SignalWaitOutcome,
    StartWorkflowInput,
    BeginStepInput,
    CompleteStepInput,
    FailStepInput,
    RegisterCompensationInput,
    AwaitSignalInput,
    DeliverSignalInput,
    AwaitTimerInput,
    AgentStateMachine,
    inspectArchiveHeader as inspectStmArchiveHeader,
} from "@cap/agent-state-machine";

import {
    BLG_MAGIC,
    BLG_HEADER_SIZE,
    MICRO_USD_PER_USD,
    BPS_BASE,
    BillingError,
    TokenUsageInput,
    TenantAccountConfig,
    BillingLedgerHub,
    inspectArchiveHeader as inspectBlgArchiveHeader,
} from "@cap/agent-billing-ledger";

import {
    APG_MAGIC,
    APG_HEADER_SIZE,
    ApprovalGateError,
    PolicyDecision,
    RiskTier,
    TicketStatus,
    PolicyRuleInput,
    ApprovalRequestInput,
    ConsumeGrantInput,
    ApprovalGateHub,
    computePayloadHash,
    inspectArchiveHeader as inspectApgArchiveHeader,
} from "@cap/agent-approval-gate";

import {
    EventPriority,
    EventHeader,
    PublishInput,
    GroupSubscribeInput,
    EventBusHub,
} from "@cap/agent-event-bus";

import {
    CronJobConfig,
    CronSchedulerHub,
    dateTimeToEpochSec,
} from "@cap/agent-cron-scheduler";

import {
    AUD_MAGIC,
    REDACTED_MARKER,
    AuditCategory,
    AuditEventInput,
    AuditQuery,
    AuditArchive,
    AuditTrailHub,
    hashEql,
    inspectArchiveHeader as inspectAudArchiveHeader,
} from "@cap/agent-audit-trail";

import {
    AMS_MAGIC,
    MemorySyncError,
    MemoryTier,
    EntryPriority,
    PoolConfig,
    ColdFrameBatch,
    TieredMemoryPool,
    inspectColdFrameHeader,
} from "@cap/agent-memory-sync";

fn containsSubstr(haystack: []const u8, needle: []const u8): bool {
    if (needle.len == 0) return true;
    if (needle.len > haystack.len) return false;
    let i: usize = 0;
    const limit = haystack.len - needle.len;
    while (i <= limit) {
        if (std.mem.eql(u8, haystack[i .. i + needle.len], needle)) {
            return true;
        }
        i += 1;
    }
    return false;
}

// ============================================================================
// Scenario 1:
// Long-Running PR Release & Billing Workflow:
// Cron Window -> startWorkflow -> Step 1 holdEstimate + registerCompensation
// -> Step 2 awaitSignal("human_approval") + ApprovalGateHub 2-of-2 Quorum
// -> deliverSignal wakeup -> Simulated Node Restart ReplayedHit (0 Duplicate
// Billing) -> settleHold -> EventBusHub `workflow.completed` -> AuditTrailHub
// ============================================================================

test("Scenario 1: Durable PR Release & Billing Workflow (Hold -> Approval Signal -> ReplayedHit -> Settle -> EventBus)", () => {
    let gpa: std.heap.DebugAllocator(.{}) = .{};
    const alloc = gpa.allocator();

    {
        const tenant = "tenant-saga-prod";
        const wf_id = "wf-pr-release-402";
        const hold_id = "hold-pr-402";
        const base_ms: i64 = dateTimeToEpochSec(2026, 10, 12, 9, 0, 0, 0) * 1000;
        const ten_am_ms: i64 = dateTimeToEpochSec(2026, 10, 12, 10, 0, 0, 0) * 1000;
        const base_u64: u64 = @intCast(base_ms);
        const ten_am_u64: u64 = @intCast(ten_am_ms);

        let sm = AgentStateMachine.init(alloc)?;
        defer sm.deinit();

        let billing = BillingLedgerHub.init(alloc);
        defer billing.deinit();
        billing.registerDefaultPresets()?;

        let gate = ApprovalGateHub.init(alloc);
        defer gate.deinit();

        let bus = EventBusHub.init(alloc)?;
        defer bus.deinit();

        let cron = CronSchedulerHub.init(alloc);
        defer cron.deinit();

        let audit = AuditTrailHub.init(alloc);
        defer audit.deinit();

        // 1. Provision tenant billing account ($20.00 prepaid)
        billing.createTenant(TenantAccountConfig {
            tenant_id: tenant,
            initial_balance_micro_usd: 20 * MICRO_USD_PER_USD,
            credit_limit_micro_usd: 2 * MICRO_USD_PER_USD,
            rate_bps: BPS_BASE,
            low_balance_threshold_micro_usd: 2 * MICRO_USD_PER_USD,
            created_at_ms: base_u64,
        })?;

        // 2. Register 2-of-2 Quorum approval policy for production PR releases
        const release_roles: [2][]const u8 = ["security-lead", "release-mgr"];
        gate.addPolicyRule(tenant, PolicyRuleInput {
            rule_id: "rule-pr-release-2of2",
            priority: 100,
            action_kind_pattern: "release.prod_*",
            resource_pattern: "repo/cap-lang/*",
            decision: .RequireApproval,
            risk_tier: .Critical,
            required_approvals: 2,
            allowed_roles: &release_roles,
            ttl_ms: 60 * 60 * 1000,
            grant_ttl_ms: 15 * 60 * 1000,
            allow_self_approval: false,
            reason: "Production PR release requires 2-of-2 authorized approvals",
            enabled: true,
        })?;

        // 3. Subscribe EventBusHub consumer group for workflow lifecycle events
        bus.subscribeGroup(GroupSubscribeInput {
            tenant_id: tenant,
            group_id: "release_ops_sink",
            patterns: &.{ "workflow.#" },
            description: "Production release telemetry and notification consumer",
            now_ms: base_ms,
        })?;

        // 4. Schedule & fire a 10:00 UTC release-window cron job to initiate the workflow
        cron.registerCronJob(CronJobConfig {
            tenant_id: tenant,
            job_id: "release-window-pr-402",
            agent_id: "release-orchestrator-agent",
            cron_expr: "0 10 * * *",
            payload: "{\"pr\":402,\"repo\":\"repo/cap-lang/cp\",\"sha\":\"9f8e7d6\"}",
            tz_offset_minutes: 0,
            jitter_max_ms: 0,
            misfire_policy: .CoalesceOne,
            now_ms: base_ms,
        })?;

        let due_runs = cron.pollTenantDueRuns(alloc, tenant, ten_am_ms + 1_000, 8)?;
        defer due_runs.deinit();
        expect_eq(due_runs.len(), 1 as usize);
        const cron_run = &due_runs.items[0];
        cron.completeRun(tenant, cron_run.run_id, cron_run.lease_token, ten_am_ms + 1_200)?;

        // 5. Start durable workflow with idempotency key (verify deduplication on retry)
        let wf_start = sm.startWorkflow(alloc, StartWorkflowInput {
            tenant_id: tenant,
            workflow_id: wf_id,
            workflow_type: "pr_release_billing_saga",
            idempotency_key: "idem-wf-pr-402",
            input_payload: cron_run.payload,
            now_ms: ten_am_ms + 1_300,
        })?;
        defer wf_start.deinit();
        expect(wf_start.created);
        expect(!wf_start.deduplicated);
        expect(wf_start.status == WorkflowStatus.Running);

        let wf_dup = sm.startWorkflow(alloc, StartWorkflowInput {
            tenant_id: tenant,
            workflow_id: "wf-pr-release-402-dup",
            workflow_type: "pr_release_billing_saga",
            idempotency_key: "idem-wf-pr-402",
            input_payload: cron_run.payload,
            now_ms: ten_am_ms + 1_350,
        })?;
        defer wf_dup.deinit();
        expect(!wf_dup.created);
        expect(wf_dup.deduplicated);
        expect(std.mem.eql(u8, wf_dup.workflow_id, wf_id));

        // 6. Step 1: Pre-authorize $2.50 budget hold in BillingLedgerHub & register Saga compensation
        const step1_input = "{\"hold_id\":\"hold-pr-402\",\"estimate_micro_usd\":2500000}";
        let s1 = sm.beginStep(alloc, BeginStepInput {
            tenant_id: tenant,
            workflow_id: wf_id,
            step_id: "step-1-hold-budget",
            step_name: "billing_hold_estimate",
            input_payload: step1_input,
            now_ms: ten_am_ms + 2_000,
        })?;
        defer s1.deinit();
        expect(s1.outcome == StepBeginOutcome.ExecuteNew);
        expect_eq(s1.attempt, 1 as u32);

        const hold_est_micro: i64 = 2_500_000; // $2.50
        const hold_rcpt = billing.holdEstimate(
            tenant,
            hold_id,
            "idem-hold-pr-402",
            "release-orchestrator-agent",
            "claude-sonnet-4",
            hold_est_micro,
            ten_am_u64 + 2_100,
            3_600_000,
        )?;
        expect(!hold_rcpt.idempotent_replay);
        expect_eq(hold_rcpt.held_after_micro_usd, hold_est_micro);
        expect_eq(hold_rcpt.available_after_micro_usd, (20 * MICRO_USD_PER_USD) + (2 * MICRO_USD_PER_USD) - hold_est_micro);

        const step1_cached_output = "{\"hold_id\":\"hold-pr-402\",\"held_micro_usd\":2500000,\"status\":\"active\"}";
        sm.completeStep(CompleteStepInput {
            tenant_id: tenant,
            workflow_id: wf_id,
            step_id: "step-1-hold-budget",
            output_payload: step1_cached_output,
            now_ms: ten_am_ms + 2_200,
        })?;

        const comp1_seq = sm.registerCompensation(RegisterCompensationInput {
            tenant_id: tenant,
            workflow_id: wf_id,
            step_id: "step-1-hold-budget",
            compensation_id: "comp-1-release-hold",
            action_name: "billing.releaseHold",
            payload: hold_id,
            now_ms: ten_am_ms + 2_250,
        })?;
        expect_eq(comp1_seq, 1 as u32);

        // 7. Step 2: Submit ApprovalGateHub ticket & suspend workflow on `awaitSignal("human_approval")`
        const pr_payload = "PR#402: Promote cap-lang/cp v2.9.0 with durable Saga engine";
        let s2 = sm.beginStep(alloc, BeginStepInput {
            tenant_id: tenant,
            workflow_id: wf_id,
            step_id: "step-2-human-approval",
            step_name: "await_human_quorum_approval",
            input_payload: pr_payload,
            now_ms: ten_am_ms + 3_000,
        })?;
        defer s2.deinit();
        expect(s2.outcome == StepBeginOutcome.ExecuteNew);

        let apg_sub = gate.submitApproval(alloc, ApprovalRequestInput {
            tenant_id: tenant,
            idempotency_key: "idem-apg-pr-402",
            agent_id: "release-orchestrator-agent",
            requester_id: "dev-alice",
            session_id: wf_id,
            channel_hint: "slack:#release-approvals",
            action_kind: "release.prod_pr",
            resource_target: "repo/cap-lang/cp",
            action_preview: pr_payload,
            payload_bytes: pr_payload,
            justification: "Scheduled 10:00 UTC release window for PR #402",
            now_ms: ten_am_ms + 3_100,
        })?;
        defer apg_sub.deinit();
        expect(apg_sub.decision == PolicyDecision.RequireApproval);
        expect(apg_sub.status == TicketStatus.Pending);
        expect_eq(apg_sub.required_approvals, 2 as u16);

        let sig_wait = sm.awaitSignal(alloc, AwaitSignalInput {
            tenant_id: tenant,
            workflow_id: wf_id,
            signal_name: "human_approval",
            timeout_at_ms: ten_am_ms + 1_800_000,
            now_ms: ten_am_ms + 3_200,
        })?;
        defer sig_wait.deinit();
        expect(sig_wait.outcome == SignalWaitOutcome.Suspended);
        expect(sig_wait.workflow_status == WorkflowStatus.SuspendedSignal);

        // Enforce anti-self-approval before 2-of-2 quorum completes
        expect(
            gate.approve(alloc, tenant, apg_sub.ticket_id, "dev-alice", "security-lead", "self", ten_am_ms + 4_000)
                == ApprovalGateError.SelfApprovalForbidden
        );

        let v1 = gate.approve(
            alloc,
            tenant,
            apg_sub.ticket_id,
            "approver-bob",
            "security-lead",
            "Security diff verified",
            ten_am_ms + 4_100,
        )?;
        defer v1.deinit();
        expect(!v1.quorum_reached);

        let v2 = gate.approve(
            alloc,
            tenant,
            apg_sub.ticket_id,
            "approver-carol",
            "release-mgr",
            "Release window approved",
            ten_am_ms + 4_200,
        )?;
        defer v2.deinit();
        expect(v2.quorum_reached);
        expect(v2.status == TicketStatus.Approved);
        expect(v2.grant_token.len > 10);

        // Deliver `human_approval` signal to wake the suspended workflow
        const sig_del = sm.deliverSignal(DeliverSignalInput {
            tenant_id: tenant,
            workflow_id: wf_id,
            signal_name: "human_approval",
            sender_id: "agent-approval-gate",
            payload: v2.grant_token,
            now_ms: ten_am_ms + 4_300,
        })?;
        expect(sig_del.woke_workflow);
        expect(!sig_del.buffered);
        expect(sig_del.workflow_status == WorkflowStatus.Running);

        // Consume one-time execution grant with strict payload hash verification
        let grant_rcpt = gate.consumeExecutionGrant(alloc, ConsumeGrantInput {
            tenant_id: tenant,
            ticket_id: apg_sub.ticket_id,
            grant_token: v2.grant_token,
            payload_bytes: pr_payload,
            executor_id: "release-orchestrator-agent",
            now_ms: ten_am_ms + 4_400,
        })?;
        defer grant_rcpt.deinit();

        sm.completeStep(CompleteStepInput {
            tenant_id: tenant,
            workflow_id: wf_id,
            step_id: "step-2-human-approval",
            output_payload: "{\"approved\":true,\"quorum\":\"2/2\"}",
            now_ms: ten_am_ms + 4_500,
        })?;

        // 8. Simulate Node Restart & Replay: re-running Step 1 MUST hit `ReplayedHit` with 0 duplicate billing!
        const blg_before_replay = billing.getTenantSnapshot(tenant)?;
        let s1_replay = sm.beginStep(alloc, BeginStepInput {
            tenant_id: tenant,
            workflow_id: wf_id,
            step_id: "step-1-hold-budget",
            step_name: "billing_hold_estimate",
            input_payload: step1_input,
            now_ms: ten_am_ms + 5_000,
        })?;
        defer s1_replay.deinit();
        expect(s1_replay.outcome == StepBeginOutcome.ReplayedHit);
        expect(std.mem.eql(u8, s1_replay.cached_output, step1_cached_output));

        // Non-deterministic mutated input on replay MUST be rejected with StepInputMismatch
        expect(
            sm.beginStep(alloc, BeginStepInput {
                tenant_id: tenant,
                workflow_id: wf_id,
                step_id: "step-1-hold-budget",
                step_name: "billing_hold_estimate",
                input_payload: "{\"hold_id\":\"hold-pr-402\",\"estimate_micro_usd\":9999999}",
                now_ms: ten_am_ms + 5_050,
            }) == StateMachineError.StepInputMismatch
        );

        // Confirm zero duplicate billing occurred during replay
        const blg_after_replay = billing.getTenantSnapshot(tenant)?;
        expect_eq(blg_after_replay.held_micro_usd, blg_before_replay.held_micro_usd);
        expect_eq(blg_after_replay.entry_count, blg_before_replay.entry_count);

        // 9. Step 3: Settle pre-auth hold with actual LLM token usage & complete workflow
        let s3 = sm.beginStep(alloc, BeginStepInput {
            tenant_id: tenant,
            workflow_id: wf_id,
            step_id: "step-3-settle-release",
            step_name: "billing_settle_hold_and_publish",
            input_payload: hold_id,
            now_ms: ten_am_ms + 5_500,
        })?;
        defer s3.deinit();
        expect(s3.outcome == StepBeginOutcome.ExecuteNew);

        const settle_rcpt = billing.settleHold(
            tenant,
            hold_id,
            "idem-settle-pr-402",
            TokenUsageInput {
                model_id: "claude-sonnet-4",
                agent_id: "release-orchestrator-agent",
                input_tokens: 45_000,
                cached_input_tokens: 80_000,
                output_tokens: 6_000,
            },
            ten_am_u64 + 5_600,
            "PR #402 durable release settlement",
        )?;
        expect(!settle_rcpt.idempotent_replay);
        expect_eq(settle_rcpt.held_after_micro_usd, 0 as i64);
        expect(settle_rcpt.balance_after_micro_usd < 20 * MICRO_USD_PER_USD);
        expect(settle_rcpt.balance_after_micro_usd > 18 * MICRO_USD_PER_USD);

        sm.completeStep(CompleteStepInput {
            tenant_id: tenant,
            workflow_id: wf_id,
            step_id: "step-3-settle-release",
            output_payload: "{\"settled\":true,\"released\":true}",
            now_ms: ten_am_ms + 5_700,
        })?;
        sm.completeWorkflow(tenant, wf_id, "{\"pr\":402,\"status\":\"released\"}", ten_am_ms + 5_800)?;

        // 10. Publish `workflow.completed` via EventBusHub & verify consumer group delivery
        const trace_hdrs: [1]EventHeader = [
            EventHeader { key: "x-workflow-id", value: wf_id },
        ];
        const pub_done = bus.publish(PublishInput {
            tenant_id: tenant,
            topic: "workflow.completed",
            payload: "{\"workflow_id\":\"wf-pr-release-402\",\"pr\":402,\"settled\":true}",
            idempotency_key: "idem-evb-wf-402-done",
            correlation_id: "trace-saga-136a-01",
            source_agent: "agent-state-machine",
            priority: EventPriority.High,
            headers: &trace_hdrs,
            timestamp_ms: ten_am_ms + 5_900,
        })?;
        expect(!pub_done.deduplicated);
        expect_eq(pub_done.event_seq, 1 as u64);

        let ops_batch = bus.pollGroup(alloc, tenant, "release_ops_sink", 10, ten_am_ms + 6_000)?;
        defer ops_batch.deinit();
        expect_eq(ops_batch.len(), 1 as usize);
        expect(std.mem.eql(u8, ops_batch.items[0].topic, "workflow.completed"));
        bus.ackGroup(tenant, "release_ops_sink", ops_batch.items[0].event_seq, ten_am_ms + 6_100)?;

        // 11. Record SHA-256 tamper-evident audit trail & verify ledger + audit chains
        * = audit.recordEvent(tenant, AuditEventInput {
            ts_ms: ten_am_ms + 6_200,
            category: AuditCategory.ToolExec,
            actor_id: "release-orchestrator-agent",
            action: "workflow.completed",
            summary: "PR #402 released after 2-of-2 approval, ReplayedHit verified, hold settled",
        })?;

        const blg_chain = billing.verifyTenantLedgerChain(tenant)?;
        expect(blg_chain.valid);
        expect(blg_chain.balance_invariant_ok);

        const aud_chain = audit.verifyTenantChain(tenant)?;
        expect(aud_chain.ok);
        expect_eq(aud_chain.verified_events, 1 as usize);

        let t_stats = sm.getTenantStats(alloc, tenant)?;
        defer t_stats.deinit();
        expect_eq(t_stats.completed_workflows, 1 as usize);
        expect_eq(t_stats.total_steps_executed, 3 as u64);
        expect_eq(t_stats.total_replayed_step_hits, 1 as u64);
    }

    expect(gpa.deinit() == .ok);
});

// ============================================================================
// Scenario 2:
// Step 3 Deployment Failure -> Strict LIFO Saga Rollback (`comp-2` -> `comp-1`)
// -> Out-of-Order Rejection (`CompensationOrderViolation`) + Transient Retry
// -> `BillingLedgerHub.releaseHold` -> `Compensated` + `EventBusHub`
// `saga.compensated` + `AuditTrailHub` SHA-256 Tamper-Evident Trail
// ============================================================================

test("Scenario 2: Step 3 Failure -> Strict LIFO Saga Rollback -> Billing releaseHold -> saga.compensated & SHA-256 Audit", () => {
    let gpa: std.heap.DebugAllocator(.{}) = .{};
    const alloc = gpa.allocator();

    {
        const tenant = "tenant-saga-fin";
        const wf_id = "wf-saga-deploy-fail-99";
        const hold_id = "hold-saga-99";
        const t0_ms: i64 = 1_760_200_000_000;
        const t0_u64: u64 = @intCast(t0_ms);

        let sm = AgentStateMachine.init(alloc)?;
        defer sm.deinit();

        let billing = BillingLedgerHub.init(alloc);
        defer billing.deinit();
        billing.registerDefaultPresets()?;

        let bus = EventBusHub.init(alloc)?;
        defer bus.deinit();

        let audit = AuditTrailHub.init(alloc);
        defer audit.deinit();

        // 1. Provision billing account ($15.00 prepaid, $0 credit) & EventBus saga observer
        billing.createTenant(TenantAccountConfig {
            tenant_id: tenant,
            initial_balance_micro_usd: 15 * MICRO_USD_PER_USD,
            credit_limit_micro_usd: 0,
            rate_bps: BPS_BASE,
            low_balance_threshold_micro_usd: 1 * MICRO_USD_PER_USD,
            created_at_ms: t0_u64,
        })?;

        bus.subscribeGroup(GroupSubscribeInput {
            tenant_id: tenant,
            group_id: "saga_observer",
            patterns: &.{ "saga.#" },
            description: "Saga rollback and compensation observer",
            now_ms: t0_ms,
        })?;

        // 2. Start Saga workflow
        let wf_st = sm.startWorkflow(alloc, StartWorkflowInput {
            tenant_id: tenant,
            workflow_id: wf_id,
            workflow_type: "blue_green_deploy_saga",
            idempotency_key: "idem-wf-saga-99",
            input_payload: "{\"cluster\":\"us-east-prod\",\"image\":\"cp-agent:v3.1.0\"}",
            now_ms: t0_ms + 100,
        })?;
        defer wf_st.deinit();

        // 3. Step 1: Pre-authorize $4.00 compute budget hold -> register comp-1 (seq=1)
        let s1 = sm.beginStep(alloc, BeginStepInput {
            tenant_id: tenant,
            workflow_id: wf_id,
            step_id: "step-1-budget-hold",
            step_name: "billing_hold_estimate",
            input_payload: hold_id,
            now_ms: t0_ms + 200,
        })?;
        defer s1.deinit();

        const hold_amount: i64 = 4 * MICRO_USD_PER_USD;
        const hold_rcpt = billing.holdEstimate(
            tenant,
            hold_id,
            "idem-hold-saga-99",
            "deploy-saga-agent",
            "claude-sonnet-4",
            hold_amount,
            t0_u64 + 250,
            3_600_000,
        )?;
        expect_eq(hold_rcpt.held_after_micro_usd, hold_amount);
        expect_eq(hold_rcpt.available_after_micro_usd, 11 * MICRO_USD_PER_USD);

        sm.completeStep(CompleteStepInput {
            tenant_id: tenant,
            workflow_id: wf_id,
            step_id: "step-1-budget-hold",
            output_payload: "{\"hold_id\":\"hold-saga-99\"}",
            now_ms: t0_ms + 300,
        })?;
        const seq1 = sm.registerCompensation(RegisterCompensationInput {
            tenant_id: tenant,
            workflow_id: wf_id,
            step_id: "step-1-budget-hold",
            compensation_id: "comp-1-release-hold",
            action_name: "billing.releaseHold",
            payload: hold_id,
            now_ms: t0_ms + 350,
        })?;
        expect_eq(seq1, 1 as u32);

        // 4. Step 2: Provision green staging fleet -> register comp-2 (seq=2)
        let s2 = sm.beginStep(alloc, BeginStepInput {
            tenant_id: tenant,
            workflow_id: wf_id,
            step_id: "step-2-stage-green",
            step_name: "provision_green_fleet",
            input_payload: "{\"replicas\":4}",
            now_ms: t0_ms + 400,
        })?;
        defer s2.deinit();
        sm.completeStep(CompleteStepInput {
            tenant_id: tenant,
            workflow_id: wf_id,
            step_id: "step-2-stage-green",
            output_payload: "{\"deployment_id\":\"dep-green-88\"}",
            now_ms: t0_ms + 500,
        })?;
        const seq2 = sm.registerCompensation(RegisterCompensationInput {
            tenant_id: tenant,
            workflow_id: wf_id,
            step_id: "step-2-stage-green",
            compensation_id: "comp-2-teardown-green",
            action_name: "cluster.teardownGreen",
            payload: "dep-green-88",
            now_ms: t0_ms + 550,
        })?;
        expect_eq(seq2, 2 as u32);

        // 5. Step 3: Production traffic cutover FAILS!
        let s3 = sm.beginStep(alloc, BeginStepInput {
            tenant_id: tenant,
            workflow_id: wf_id,
            step_id: "step-3-prod-cutover",
            step_name: "switch_prod_ingress",
            input_payload: "{\"weight\":100}",
            now_ms: t0_ms + 600,
        })?;
        defer s3.deinit();
        sm.failStep(FailStepInput {
            tenant_id: tenant,
            workflow_id: wf_id,
            step_id: "step-3-prod-cutover",
            error_code: "HEALTHCHECK_TIMEOUT",
            error_message: "Green pods failed readiness probe after 30s",
            now_ms: t0_ms + 700,
        })?;

        * = audit.recordEvent(tenant, AuditEventInput {
            ts_ms: t0_ms + 710,
            category: AuditCategory.ToolExec,
            actor_id: "deploy-saga-agent",
            action: "saga.step_failed",
            summary: "Step 3 switch_prod_ingress failed (token sk-ant-api03-SECRET99999999999999999999999999)",
        })?;

        // 6. Trigger Saga rollback -> MUST schedule comp-2 FIRST (strict LIFO)
        let rb = sm.beginSagaRollback(
            alloc,
            tenant,
            wf_id,
            "step-3-prod-cutover failed: HEALTHCHECK_TIMEOUT",
            t0_ms + 800,
        )?;
        defer rb.deinit();
        expect(rb.workflow_status == WorkflowStatus.Compensating);
        expect_eq(rb.total_compensations, 2 as usize);
        expect(rb.has_next_task);
        expect(std.mem.eql(u8, rb.next_task.?.compensation_id, "comp-2-teardown-green"));
        expect_eq(rb.next_task.?.sequence, 2 as u32);

        // Out-of-order attempt (completing comp-1 before comp-2) MUST fail with CompensationOrderViolation
        expect(
            sm.completeCompensation(alloc, tenant, wf_id, "comp-1-release-hold", t0_ms + 820)
                == StateMachineError.CompensationOrderViolation
        );

        // Transient failure on comp-2 -> retries automatically (attempt 2)
        let c2_retry = sm.failCompensation(
            alloc,
            tenant,
            wf_id,
            "comp-2-teardown-green",
            "control-plane 503",
            t0_ms + 850,
        )?;
        defer c2_retry.deinit();
        expect(c2_retry.can_retry);
        expect_eq(c2_retry.attempt, 2 as u32);
        expect(c2_retry.workflow_status == WorkflowStatus.Compensating);

        // Complete comp-2 -> advances to comp-1 (billing.releaseHold)
        let c2_done = sm.completeCompensation(alloc, tenant, wf_id, "comp-2-teardown-green", t0_ms + 900)?;
        defer c2_done.deinit();
        expect(c2_done.workflow_status == WorkflowStatus.Compensating);
        expect_eq(c2_done.remaining_count, 1 as usize);
        expect(c2_done.has_next_task);
        expect(std.mem.eql(u8, c2_done.next_task.?.compensation_id, "comp-1-release-hold"));
        expect_eq(c2_done.next_task.?.sequence, 1 as u32);

        * = audit.recordEvent(tenant, AuditEventInput {
            ts_ms: t0_ms + 910,
            category: AuditCategory.ToolExec,
            actor_id: "deploy-saga-agent",
            action: "saga.compensation_completed",
            summary: "LIFO comp-2-teardown-green completed for dep-green-88",
        })?;

        // Execute comp-1: release BillingLedgerHub pre-auth hold -> restores full $15.00 balance
        const rel_rcpt = billing.releaseHold(
            tenant,
            hold_id,
            "idem-release-saga-99",
            t0_u64 + 950,
            "Saga LIFO rollback released pre-auth hold",
        )?;
        expect(!rel_rcpt.idempotent_replay);
        expect_eq(rel_rcpt.held_after_micro_usd, 0 as i64);
        expect_eq(rel_rcpt.balance_after_micro_usd, 15 * MICRO_USD_PER_USD);
        expect_eq(rel_rcpt.available_after_micro_usd, 15 * MICRO_USD_PER_USD);

        let c1_done = sm.completeCompensation(alloc, tenant, wf_id, "comp-1-release-hold", t0_ms + 1_000)?;
        defer c1_done.deinit();
        expect(c1_done.workflow_status == WorkflowStatus.Compensated);
        expect_eq(c1_done.completed_count, 2 as usize);
        expect_eq(c1_done.remaining_count, 0 as usize);
        expect(!c1_done.has_next_task);

        // 7. Publish `saga.compensated` event via EventBusHub & verify observer consumes it
        const pub_comp = bus.publish(PublishInput {
            tenant_id: tenant,
            topic: "saga.compensated",
            payload: "{\"workflow_id\":\"wf-saga-deploy-fail-99\",\"compensated_steps\":2,\"hold_released\":true}",
            idempotency_key: "idem-evb-saga-comp-99",
            correlation_id: "trace-saga-136a-02",
            source_agent: "agent-state-machine",
            priority: EventPriority.High,
            timestamp_ms: t0_ms + 1_050,
        })?;
        expect_eq(pub_comp.event_seq, 1 as u64);

        let saga_events = bus.pollGroup(alloc, tenant, "saga_observer", 10, t0_ms + 1_100)?;
        defer saga_events.deinit();
        expect_eq(saga_events.len(), 1 as usize);
        expect(std.mem.eql(u8, saga_events.items[0].topic, "saga.compensated"));
        bus.ackGroup(tenant, "saga_observer", 1, t0_ms + 1_150)?;

        // 8. Finalize SHA-256 tamper-evident audit chain & verify secret redaction + Markdown report
        * = audit.recordEvent(tenant, AuditEventInput {
            ts_ms: t0_ms + 1_200,
            category: AuditCategory.BudgetEvent,
            actor_id: "deploy-saga-agent",
            action: "saga.compensated",
            summary: "LIFO comp-1-release-hold completed; workflow converged to Compensated",
        })?;

        const aud_ver = audit.verifyTenantChain(tenant)?;
        expect(aud_ver.ok);
        expect_eq(aud_ver.verified_events, 3 as usize);

        const jsonl = audit.exportNdjson(alloc, tenant, AuditQuery {})?;
        defer alloc.free(jsonl);
        expect(containsSubstr(jsonl, REDACTED_MARKER));
        expect(!containsSubstr(jsonl, "sk-ant-api03-SECRET"));

        const blg_chain = billing.verifyTenantLedgerChain(tenant)?;
        expect(blg_chain.valid);
        expect(blg_chain.balance_invariant_ok);

        const md_report = sm.renderWorkflowMarkdown(alloc, tenant, wf_id)?;
        defer alloc.free(md_report);
        expect(containsSubstr(md_report, "`Compensated`"));
        expect(containsSubstr(md_report, "comp-2-teardown-green"));
        expect(containsSubstr(md_report, "comp-1-release-hold"));
    }

    expect(gpa.deinit() == .ok);
});

// ============================================================================
// Scenario 3:
// Cold Hibernation While Workflows Are Suspended (`SuspendedSignal` &
// `SuspendedTimer`):
// Archive "STM1" + "BLG1" + "APG1" + "AUD1" Zstd into TieredMemoryPool ("AMS1")
// -> Cross-Tenant Isolation (`TenantMismatch`) + Single-Bit Tamper Detection
// (`ChecksumMismatch`) -> Cold Restore to Brand-New Instances ->
// `wakeDueTimers` & Final Quorum Approval + `deliverSignal` -> Lossless Finish
// ============================================================================

test("Scenario 3: Cold Hibernation (STM1 + BLG1 + APG1 + AUD1 -> AMS1), Tamper/Tenant Guards & Lossless Wakeup", () => {
    let gpa: std.heap.DebugAllocator(.{}) = .{};
    const alloc = gpa.allocator();

    {
        const tenant_a = "tenant-saga-alpha";
        const tenant_b = "tenant-saga-beta";
        const wf_sig_id = "wf-alpha-approval-01";
        const wf_tmr_id = "wf-alpha-timer-02";
        const hold_id = "hold-alpha-01";
        const release_payload = "PR#510: Enable zero-copy Zstd hibernation across fleet";
        const t0_ms: i64 = 1_760_300_000_000;
        const t0_u64: u64 = @intCast(t0_ms);

        let cold_frames: ColdFrameBatch = undefined;
        let pending_ticket_id_buf: [96]u8 = undefined;
        let pending_ticket_id_len: usize = 0;
        let pre_blg_balance_a: i64 = 0;
        let pre_blg_held_a: i64 = 0;
        let pre_blg_head_a: u64 = 0;
        let pre_aud_head_a: [32]u8 = undefined;
        let pre_aud_events_a: usize = 0;

        // --------------------------------------------------------------------
        // Phase A: Run workflows into SuspendedSignal & SuspendedTimer states,
        //          export STM1 + BLG1 + APG1 + AUD1 -> TieredMemoryPool AMS1,
        //          then destroy all live instances (0B idle RAM)
        // --------------------------------------------------------------------
        {
            let sm_a = AgentStateMachine.init(alloc)?;
            defer sm_a.deinit();

            let blg_a = BillingLedgerHub.init(alloc);
            defer blg_a.deinit();
            blg_a.registerDefaultPresets()?;

            let gate_a = ApprovalGateHub.init(alloc);
            defer gate_a.deinit();

            let aud_a = AuditTrailHub.init(alloc);
            defer aud_a.deinit();

            // 1. Billing setup & active pre-auth hold for wf_sig_id
            blg_a.createTenant(TenantAccountConfig {
                tenant_id: tenant_a,
                initial_balance_micro_usd: 25 * MICRO_USD_PER_USD,
                credit_limit_micro_usd: 0,
                rate_bps: BPS_BASE,
                low_balance_threshold_micro_usd: 2 * MICRO_USD_PER_USD,
                created_at_ms: t0_u64,
            })?;
            blg_a.createTenant(TenantAccountConfig {
                tenant_id: tenant_b,
                initial_balance_micro_usd: 10 * MICRO_USD_PER_USD,
                credit_limit_micro_usd: 0,
                rate_bps: BPS_BASE,
                low_balance_threshold_micro_usd: 1 * MICRO_USD_PER_USD,
                created_at_ms: t0_u64,
            })?;

            * = blg_a.holdEstimate(
                tenant_a,
                hold_id,
                "idem-alpha-hold-01",
                "alpha-release-agent",
                "claude-sonnet-4",
                3 * MICRO_USD_PER_USD,
                t0_u64 + 100,
                7_200_000,
            )?;

            // Add representative usage entries so BLG1 compresses cleanly
            let bi: usize = 0;
            while (bi < 6) {
                let kbuf: [48]u8 = undefined;
                const key = std.fmt.bufPrint(&kbuf, "idem-blg-alpha-{d}", .{bi}) catch unreachable;
                * = blg_a.recordUsage(
                    tenant_a,
                    key,
                    TokenUsageInput {
                        model_id: "claude-sonnet-4",
                        agent_id: "alpha-release-agent",
                        input_tokens: 20_000,
                        cached_input_tokens: 60_000,
                        output_tokens: 3_000,
                    },
                    t0_u64 + 200 + ((bi as u64) * 100),
                    "Pre-hibernation planning usage",
                )?;
                bi += 1;
            }
            const blg_snap_a = blg_a.getTenantSnapshot(tenant_a)?;
            pre_blg_balance_a = blg_snap_a.balance_micro_usd;
            pre_blg_held_a = blg_snap_a.held_micro_usd;
            pre_blg_head_a = blg_snap_a.chain_head_hash;
            expect_eq(pre_blg_held_a, 3 * MICRO_USD_PER_USD);

            // 2. ApprovalGateHub: 2-of-2 quorum policy, submit ticket & cast 1st vote (1/2)
            const roles: [2][]const u8 = ["sec-lead", "release-mgr"];
            gate_a.addPolicyRule(tenant_a, PolicyRuleInput {
                rule_id: "rule-alpha-2of2",
                priority: 100,
                action_kind_pattern: "release.*",
                resource_pattern: "prod/*",
                decision: .RequireApproval,
                risk_tier: .Critical,
                required_approvals: 2,
                allowed_roles: &roles,
                ttl_ms: 3_600_000,
                grant_ttl_ms: 900_000,
                allow_self_approval: false,
                reason: "Production fleet release requires 2 approvals",
                enabled: true,
            })?;

            let sub_main = gate_a.submitApproval(alloc, ApprovalRequestInput {
                tenant_id: tenant_a,
                idempotency_key: "idem-apg-alpha-main",
                agent_id: "alpha-release-agent",
                requester_id: "dev-zoe",
                session_id: wf_sig_id,
                action_kind: "release.fleet",
                resource_target: "prod/hibernation",
                action_preview: release_payload,
                payload_bytes: release_payload,
                justification: "Fleet hibernation rollout",
                now_ms: t0_ms + 1_000,
            })?;
            defer sub_main.deinit();
            expect(sub_main.ticket_id.len <= pending_ticket_id_buf.len);
            @memcpy(pending_ticket_id_buf[0..sub_main.ticket_id.len], sub_main.ticket_id);
            pending_ticket_id_len = sub_main.ticket_id.len;

            let v1 = gate_a.approve(
                alloc,
                tenant_a,
                sub_main.ticket_id,
                "approver-sec-1",
                "sec-lead",
                "First sign-off before node hibernation",
                t0_ms + 1_100,
            )?;
            defer v1.deinit();
            expect(v1.status == TicketStatus.Pending);
            expect_eq(v1.approvals_count, 1 as u16);

            // Add additional pending tickets for realistic APG1 compression density
            let ti: usize = 0;
            while (ti < 4) {
                let ikbuf: [48]u8 = undefined;
                const ik = std.fmt.bufPrint(&ikbuf, "idem-apg-extra-{d}", .{ti}) catch unreachable;
                let extra = gate_a.submitApproval(alloc, ApprovalRequestInput {
                    tenant_id: tenant_a,
                    idempotency_key: ik,
                    agent_id: "alpha-release-agent",
                    requester_id: "dev-zoe",
                    action_kind: "release.fleet",
                    resource_target: "prod/hibernation",
                    action_preview: release_payload,
                    payload_bytes: release_payload,
                    justification: "Batch rollout ticket",
                    now_ms: t0_ms + 1_200 + @as(i64, @intCast(ti * 10)),
                })?;
                extra.deinit();
                ti += 1;
            }

            // 3. AgentStateMachine:
            //    - wf_sig_id: Step 1 completed -> SuspendedSignal ("human_approval")
            //    - wf_tmr_id: SuspendedTimer (fire_at_ms = t0_ms + 60_000)
            //    - 4 background workflows + tenant_b workflow for STM1 compression & multi-tenant check
            let st_sig = sm_a.startWorkflow(alloc, StartWorkflowInput {
                tenant_id: tenant_a,
                workflow_id: wf_sig_id,
                workflow_type: "pr_release_billing_saga",
                idempotency_key: "idem-wf-alpha-sig",
                input_payload: release_payload,
                now_ms: t0_ms + 1_500,
            })?;
            st_sig.deinit();

            let b1 = sm_a.beginStep(alloc, BeginStepInput {
                tenant_id: tenant_a,
                workflow_id: wf_sig_id,
                step_id: "step-1-hold-budget",
                step_name: "billing_hold_estimate",
                input_payload: hold_id,
                now_ms: t0_ms + 1_550,
            })?;
            b1.deinit();
            sm_a.completeStep(CompleteStepInput {
                tenant_id: tenant_a,
                workflow_id: wf_sig_id,
                step_id: "step-1-hold-budget",
                output_payload: "{\"hold_id\":\"hold-alpha-01\",\"held_micro_usd\":3000000}",
                now_ms: t0_ms + 1_600,
            })?;
            * = sm_a.registerCompensation(RegisterCompensationInput {
                tenant_id: tenant_a,
                workflow_id: wf_sig_id,
                step_id: "step-1-hold-budget",
                compensation_id: "comp-1-release-alpha-hold",
                action_name: "billing.releaseHold",
                payload: hold_id,
                now_ms: t0_ms + 1_620,
            })?;

            let w_sig = sm_a.awaitSignal(alloc, AwaitSignalInput {
                tenant_id: tenant_a,
                workflow_id: wf_sig_id,
                signal_name: "human_approval",
                timeout_at_ms: t0_ms + 3_600_000,
                now_ms: t0_ms + 1_650,
            })?;
            defer w_sig.deinit();
            expect(w_sig.workflow_status == WorkflowStatus.SuspendedSignal);

            let st_tmr = sm_a.startWorkflow(alloc, StartWorkflowInput {
                tenant_id: tenant_a,
                workflow_id: wf_tmr_id,
                workflow_type: "cooldown_timer_agent",
                idempotency_key: "idem-wf-alpha-tmr",
                input_payload: "{\"window\":\"60s\"}",
                now_ms: t0_ms + 1_700,
            })?;
            st_tmr.deinit();
            sm_a.awaitTimer(AwaitTimerInput {
                tenant_id: tenant_a,
                workflow_id: wf_tmr_id,
                timer_id: "tm-alpha-deploy-window",
                fire_at_ms: t0_ms + 60_000,
                reason: "Wait for canary soak window",
                now_ms: t0_ms + 1_750,
            })?;

            let wi: usize = 0;
            while (wi < 4) {
                let wbuf: [48]u8 = undefined;
                const wid = std.fmt.bufPrint(&wbuf, "wf-alpha-bg-{d}", .{wi}) catch unreachable;
                let bg = sm_a.startWorkflow(alloc, StartWorkflowInput {
                    tenant_id: tenant_a,
                    workflow_id: wid,
                    workflow_type: "pr_release_billing_saga",
                    input_payload: "{\"repo\":\"cap-lang/cp\",\"mode\":\"durable-saga\"}",
                    now_ms: t0_ms + 1_800 + @as(i64, @intCast(wi * 10)),
                })?;
                bg.deinit();
                wi += 1;
            }

            let st_b = sm_a.startWorkflow(alloc, StartWorkflowInput {
                tenant_id: tenant_b,
                workflow_id: "wf-beta-isolated-01",
                workflow_type: "private_tenant_workflow",
                input_payload: "{\"secret\":\"beta-only\"}",
                now_ms: t0_ms + 1_900,
            })?;
            st_b.deinit();

            // 4. AuditTrailHub events for tenant_a
            let ai: usize = 0;
            while (ai < 4) {
                let abuf: [128]u8 = undefined;
                const msg = std.fmt.bufPrint(&abuf, "Durable Saga hibernation checkpoint #{d} for {s}", .{ ai, tenant_a }) catch unreachable;
                * = aud_a.recordEvent(tenant_a, AuditEventInput {
                    ts_ms: t0_ms + 2_000 + @as(i64, @intCast(ai * 50)),
                    category: AuditCategory.BudgetEvent,
                    actor_id: "agent-state-machine",
                    action: "saga.hibernation_checkpoint",
                    summary: msg,
                })?;
                ai += 1;
            }
            const aud_ver_a = aud_a.verifyTenantChain(tenant_a)?;
            expect(aud_ver_a.ok);
            pre_aud_head_a = aud_ver_a.head_hash;
            pre_aud_events_a = aud_ver_a.verified_events;

            // 5. Export all 4 Zstd archives: "STM1", "BLG1", "APG1", "AUD1"
            const stm_archive = sm_a.exportArchive(alloc)?;
            defer alloc.free(stm_archive);
            expect(std.mem.eql(u8, stm_archive[0..4], STM_MAGIC));
            const stm_hdr = inspectStmArchiveHeader(stm_archive)?;
            expect_eq(stm_hdr.tenant_count, 2 as u32);
            expect(stm_hdr.compressed_len < stm_hdr.raw_len);

            const blg_archive = blg_a.exportArchive(alloc)?;
            defer alloc.free(blg_archive);
            expect(std.mem.eql(u8, blg_archive[0..4], BLG_MAGIC));
            const blg_hdr = inspectBlgArchiveHeader(blg_archive)?;
            expect_eq(blg_hdr.tenant_count, 2 as u16);
            expect(blg_hdr.compressed_size < blg_hdr.raw_size);

            const apg_archive = gate_a.exportArchive(alloc)?;
            defer alloc.free(apg_archive);
            expect(std.mem.eql(u8, apg_archive[0..4], APG_MAGIC));
            const apg_hdr = inspectApgArchiveHeader(apg_archive)?;
            expect(apg_hdr.compressed_size < apg_hdr.raw_size);

            let aud_arch: AuditArchive = aud_a.exportArchive(alloc, tenant_a)?;
            defer aud_arch.deinit(alloc);
            expect(std.mem.eql(u8, aud_arch.bytes[0..4], AUD_MAGIC));
            * = inspectAudArchiveHeader(aud_arch.bytes)?;

            // 6. Store all 4 Zstd archives into TieredMemoryPool -> Hot -> Warm -> Cold ("AMS1")
            let pool_a = TieredMemoryPool.initWithConfig(alloc, PoolConfig {
                hot_budget_bytes: 512 * 1024,
                warm_budget_bytes: 512 * 1024,
                hot_idle_ttl_ms: 1_000,
                warm_idle_ttl_ms: 5_000,
                zstd_level: 3,
                cold_zstd_level: 6,
            })?;
            defer pool_a.deinit();

            const t_put: i64 = 5_000_000;
            * = pool_a.put(tenant_a, "stm_archive", stm_archive, t_put, EntryPriority.Normal)?;
            * = pool_a.put(tenant_a, "blg_archive", blg_archive, t_put, EntryPriority.Normal)?;
            * = pool_a.put(tenant_a, "apg_archive", apg_archive, t_put, EntryPriority.Normal)?;
            * = pool_a.put(tenant_a, "aud_archive", aud_arch.bytes, t_put, EntryPriority.Normal)?;

            expect(pool_a.peekTier(tenant_a, "stm_archive").? == MemoryTier.Hot);
            const tick_warm = pool_a.tick(t_put + 2_000)?;
            expect_eq(tick_warm.demoted_hot_to_warm, 4 as usize);

            const tick_cold = pool_a.tick(t_put + 10_000)?;
            expect_eq(tick_cold.evicted_warm_to_cold, 4 as usize);
            expect_eq(pool_a.pendingColdFrameCount(tenant_a), 4 as usize);

            cold_frames = pool_a.exportColdFrames(alloc, tenant_a)?;
        }
        defer cold_frames.deinit(alloc);

        expect_eq(cold_frames.len(), 4 as usize);
        let fi: usize = 0;
        while (fi < cold_frames.len()) {
            const fb = cold_frames.frames.items[fi].frame_bytes;
            expect(std.mem.eql(u8, fb[0..4], AMS_MAGIC));
            const ams_hdr = inspectColdFrameHeader(fb)?;
            expect(std.mem.eql(u8, ams_hdr.tenant_id, tenant_a));
            fi += 1;
        }

        // --------------------------------------------------------------------
        // Phase B: Brand-New Instances -> Cross-Tenant Isolation Intercept +
        //          Single-Bit Tamper Detection (`ChecksumMismatch`) ->
        //          Lossless Cold Restore -> `wakeDueTimers` & Final Quorum
        //          Approval + `deliverSignal` -> Lossless Settlement & Finish
        // --------------------------------------------------------------------
        {
            const pending_ticket_id = pending_ticket_id_buf[0..pending_ticket_id_len];

            let pool_b = TieredMemoryPool.init(alloc);
            defer pool_b.deinit();

            // 1. Cross-tenant cold hydration MUST be rejected with TenantMismatch
            let cross_rejected = false;
            * = pool_b.hydrateColdFrameForTenant(
                alloc,
                tenant_b,
                cold_frames.frames.items[0].frame_bytes,
                5_100_000,
            ) catch |e| {
                if (e == MemorySyncError.TenantMismatch) cross_rejected = true;
            };
            expect(cross_rejected);

            // 2. Authorized tenant_a hydrates all 4 AMS1 frames
            let hi: usize = 0;
            while (hi < cold_frames.len()) {
                let hsum = pool_b.hydrateColdFrameForTenant(
                    alloc,
                    tenant_a,
                    cold_frames.frames.items[hi].frame_bytes,
                    5_100_000 + @as(i64, @intCast(hi * 10)),
                )?;
                hsum.deinit(alloc);
                hi += 1;
            }

            let stm_get = pool_b.get(alloc, tenant_a, "stm_archive", 5_100_100)?;
            defer stm_get.deinit(alloc);
            let blg_get = pool_b.get(alloc, tenant_a, "blg_archive", 5_100_110)?;
            defer blg_get.deinit(alloc);
            let apg_get = pool_b.get(alloc, tenant_a, "apg_archive", 5_100_120)?;
            defer apg_get.deinit(alloc);
            let aud_get = pool_b.get(alloc, tenant_a, "aud_archive", 5_100_130)?;
            defer aud_get.deinit(alloc);

            // 3. Single-bit tamper detection across STM1, BLG1 & APG1 -> ChecksumMismatch
            let tampered_stm = alloc.dupe(u8, stm_get.payload) catch return error.OutOfMemory;
            defer alloc.free(tampered_stm);
            expect(tampered_stm.len > STM_HEADER_SIZE + 3);
            tampered_stm[STM_HEADER_SIZE + 3] ^= 0x01;
            let stm_tamper_caught = false;
            * = inspectStmArchiveHeader(tampered_stm) catch |e| {
                if (e == StateMachineError.ChecksumMismatch) stm_tamper_caught = true;
            };
            expect(stm_tamper_caught);

            let tampered_blg = alloc.dupe(u8, blg_get.payload) catch return error.OutOfMemory;
            defer alloc.free(tampered_blg);
            expect(tampered_blg.len > BLG_HEADER_SIZE);
            tampered_blg[BLG_HEADER_SIZE] ^= 0x01;
            let blg_tamper_caught = false;
            * = inspectBlgArchiveHeader(tampered_blg) catch |e| {
                if (e == BillingError.ChecksumMismatch) blg_tamper_caught = true;
            };
            expect(blg_tamper_caught);

            let tampered_apg = alloc.dupe(u8, apg_get.payload) catch return error.OutOfMemory;
            defer alloc.free(tampered_apg);
            expect(tampered_apg.len > APG_HEADER_SIZE);
            tampered_apg[APG_HEADER_SIZE] ^= 0x01;
            let apg_tamper_caught = false;
            * = inspectApgArchiveHeader(tampered_apg) catch |e| {
                if (e == ApprovalGateError.ChecksumMismatch) apg_tamper_caught = true;
            };
            expect(apg_tamper_caught);

            // 4. Lossless restore into brand-new instances
            let sm_b = AgentStateMachine.init(alloc)?;
            defer sm_b.deinit();
            const stm_rep = sm_b.importArchive(stm_get.payload, true)?;
            expect_eq(stm_rep.tenants_imported, 2 as usize);
            expect_eq(stm_rep.workflows_imported, 7 as usize);

            let blg_b = BillingLedgerHub.init(alloc);
            defer blg_b.deinit();
            blg_b.registerDefaultPresets()?;
            const blg_rep = blg_b.importArchive(blg_get.payload)?;
            expect_eq(blg_rep.tenants_restored, 2 as usize);
            const blg_snap_b = blg_b.getTenantSnapshot(tenant_a)?;
            expect_eq(blg_snap_b.balance_micro_usd, pre_blg_balance_a);
            expect_eq(blg_snap_b.held_micro_usd, pre_blg_held_a);
            expect_eq(blg_snap_b.chain_head_hash, pre_blg_head_a);

            let gate_b = ApprovalGateHub.init(alloc);
            defer gate_b.deinit();
            const apg_rep = gate_b.importArchive(apg_get.payload)?;
            expect_eq(apg_rep.tenants_restored, 1 as usize);

            let aud_b = AuditTrailHub.init(alloc);
            defer aud_b.deinit();
            const aud_ver_b = aud_b.importArchive(tenant_a, aud_get.payload, true)?;
            expect(aud_ver_b.ok);
            expect_eq(aud_ver_b.verified_events, pre_aud_events_a);
            expect(hashEql(aud_ver_b.head_hash, pre_aud_head_a));

            // 5. Wake SuspendedTimer workflow via `wakeDueTimers` & complete it losslessly
            let wake_rep = sm_b.wakeDueTimers(alloc, tenant_a, t0_ms + 65_000)?;
            defer wake_rep.deinit();
            expect_eq(wake_rep.len(), 1 as usize);
            expect_eq(wake_rep.woken_timers, 1 as usize);

            let tmr_snap = sm_b.getWorkflowSnapshot(alloc, tenant_a, wf_tmr_id)?;
            defer tmr_snap.deinit();
            expect(tmr_snap.status == WorkflowStatus.Running);
            sm_b.completeWorkflow(tenant_a, wf_tmr_id, "{\"soak\":\"passed\"}", t0_ms + 66_000)?;

            // 6. Cast 2nd/final quorum vote on restored ApprovalGateHub -> wake SuspendedSignal
            //    workflow via `deliverSignal` -> verify Step 1 ReplayedHit -> settle hold -> finish!
            let final_vote = gate_b.approve(
                alloc,
                tenant_a,
                pending_ticket_id,
                "approver-rel-2",
                "release-mgr",
                "Final quorum approval after cold hibernation wakeup",
                t0_ms + 70_000,
            )?;
            defer final_vote.deinit();
            expect(final_vote.quorum_reached);
            expect(final_vote.status == TicketStatus.Approved);

            const sig_wake = sm_b.deliverSignal(DeliverSignalInput {
                tenant_id: tenant_a,
                workflow_id: wf_sig_id,
                signal_name: "human_approval",
                sender_id: "agent-approval-gate",
                payload: final_vote.grant_token,
                now_ms: t0_ms + 70_100,
            })?;
            expect(sig_wake.woke_workflow);
            expect(sig_wake.workflow_status == WorkflowStatus.Running);

            // Re-entering Step 1 after cold hibernation MUST hit ReplayedHit (zero duplicate hold)
            let replay_step1 = sm_b.beginStep(alloc, BeginStepInput {
                tenant_id: tenant_a,
                workflow_id: wf_sig_id,
                step_id: "step-1-hold-budget",
                step_name: "billing_hold_estimate",
                input_payload: hold_id,
                now_ms: t0_ms + 70_200,
            })?;
            defer replay_step1.deinit();
            expect(replay_step1.outcome == StepBeginOutcome.ReplayedHit);
            expect(std.mem.eql(u8, replay_step1.cached_output, "{\"hold_id\":\"hold-alpha-01\",\"held_micro_usd\":3000000}"));

            // Consume execution grant & settle the restored pre-auth hold
            let grant_ok = gate_b.consumeExecutionGrant(alloc, ConsumeGrantInput {
                tenant_id: tenant_a,
                ticket_id: pending_ticket_id,
                grant_token: final_vote.grant_token,
                payload_bytes: release_payload,
                executor_id: "alpha-release-agent",
                now_ms: t0_ms + 70_300,
            })?;
            defer grant_ok.deinit();

            const settle_after = blg_b.settleHold(
                tenant_a,
                hold_id,
                "idem-alpha-settle-01",
                TokenUsageInput {
                    model_id: "claude-sonnet-4",
                    agent_id: "alpha-release-agent",
                    input_tokens: 30_000,
                    cached_input_tokens: 40_000,
                    output_tokens: 4_000,
                },
                t0_u64 + 70_400,
                "Settled after cold hibernation wakeup",
            )?;
            expect_eq(settle_after.held_after_micro_usd, 0 as i64);
            expect(settle_after.balance_after_micro_usd < pre_blg_balance_a);

            sm_b.completeWorkflow(tenant_a, wf_sig_id, "{\"completed_after_hibernation\":true}", t0_ms + 70_500)?;

            * = aud_b.recordEvent(tenant_a, AuditEventInput {
                ts_ms: t0_ms + 70_600,
                category: AuditCategory.BudgetEvent,
                actor_id: "alpha-release-agent",
                action: "saga.cold_wakeup_completed",
                summary: "Cold-restored SuspendedSignal and SuspendedTimer workflows completed losslessly",
            })?;

            const aud_final = aud_b.verifyTenantChain(tenant_a)?;
            expect(aud_final.ok);
            expect_eq(aud_final.verified_events, pre_aud_events_a + 1);

            const blg_final = blg_b.verifyTenantLedgerChain(tenant_a)?;
            expect(blg_final.valid);
            expect(blg_final.balance_invariant_ok);
        }
    }

    expect(gpa.deinit() == .ok);
});
