// Standalone Integration Test for @agent/harness DeerFlow 2.0 Subagent Batch Robustness
// Verifies ALL 5 subsystems with std.heap.DebugAllocator strict 0-leak check:
//   1. Batch Lease & Timeout Renewal (acquire, heartbeat renew, expiry, stale takeover, fencing, cancel, release)
//   2. Subtask DAG Dependency Scheduling & Capacity Gate (topo sort, cycle detect, capacity gate, failure/cancel cascade)
//   3. Model Provider Failure Classification (429 rate_limit, 401/403 auth, context_length_exceeded, 503/504 transient, timeout)
//   4. Conservative Partial-Failure Recovery / Continuation Planner (retry wave, outage pause, unknown escalation, fatal stop, partial proceed)
//   5. Batch Acceptance Checker (pass, critical task fail, ratio fail, partial, JSON key validation)

const std = @import("std");
import {
    SubagentBatchError,
    BatchLease,
    BatchLeaseManager,
    BatchDepStatus,
    BatchDagScheduler,
    ProviderFailureKind,
    classifyProviderFailure,
    inspectProviderFailure,
    isProviderOutageReason,
    isNonOutageErrorCode,
    ContinuationAction,
    ContinuationPolicy,
    BatchItemOutcome,
    ContinuationContext,
    BatchContinuationPlanner,
    AcceptanceVerdict,
    AcceptanceCriteria,
    AcceptanceItemResult,
    evaluateBatchAcceptance,
} from "../../packages/@agent/harness/src/index.cp";

fn assertTrue(cond: bool, label: []const u8): void! {
    if (!cond) {
        std.debug.print("ASSERT FAILED: {s}\n", .{label});
        return error.TestAssertionFailed;
    }
}

fn testBatchLeaseLifecycle(): void! {
    let gpa: std.heap.DebugAllocator(.{}) = .{};
    const alloc = gpa.allocator();

    {
        let mgr = BatchLeaseManager.init(alloc);
        defer mgr.deinit();

        const l1 = mgr.acquire("item-1", "worker-A", "tok-1", 10000, 1000)?;
        assertTrue(l1.generation == 1, "initial lease generation == 1")?;
        assertTrue(!l1.isExpired(5000), "lease active before expiry")?;
        assertTrue(l1.isExpired(11000), "lease expired at expires_at_ms")?;
        assertTrue(l1.heartbeatIntervalMs() == 3333, "heartbeat interval == ttl / 3")?;
        assertTrue(mgr.activeLeaseCount(5000) == 1, "activeLeaseCount == 1")?;

        // Competing worker cannot steal a live lease
        let conflict_hit = false;
        * = mgr.acquire("item-1", "worker-B", "tok-2", 10000, 5000) catch |e| {
            if (e == SubagentBatchError.LeaseConflict) conflict_hit = true;
        };
        assertTrue(conflict_hit, "live lease rejects competing acquire")?;

        // Heartbeat renewal extends expiry
        const r1 = mgr.renew("item-1", "worker-A", "tok-1", 10000, 6000);
        assertTrue(r1.valid && !r1.cancel_requested, "valid owner+token renews")?;
        assertTrue(r1.expires_at_ms == 16000, "renew extends expires_at_ms")?;

        // Wrong owner / token fencing check
        const r_wrong = mgr.renew("item-1", "worker-B", "tok-1", 10000, 7000);
        assertTrue(!r_wrong.valid && !r_wrong.cancel_requested, "wrong owner cannot renew")?;

        // Stale takeover after expiry bumps generation and fences old holder
        assertTrue(mgr.isExpired("item-1", 16000), "item-1 expired at t=16000")?;
        const l2 = mgr.takeoverStale("item-1", "worker-B", "tok-2", 12000, 16500)?;
        assertTrue(l2.generation == 2, "takeover increments generation")?;
        assertTrue(std.mem.eql(u8, l2.owner, "worker-B"), "takeover updates owner")?;

        // Stale holder cannot release or renew reclaimed lease
        assertTrue(!mgr.release("item-1", "worker-A", "tok-1"), "stale owner cannot release reclaimed lease")?;
        const r_stale = mgr.renew("item-1", "worker-A", "tok-1", 10000, 17000);
        assertTrue(!r_stale.valid, "stale owner cannot renew reclaimed lease")?;

        // Explicit cancel reports cancel_requested=true on next renew
        * = mgr.acquire("item-2", "worker-C", "tok-3", 9000, 17000)?;
        assertTrue(mgr.activeLeaseCount(17500) == 2, "2 active leases")?;
        assertTrue(mgr.requestCancel("item-2"), "requestCancel returns true")?;
        const r_cancel = mgr.renew("item-2", "worker-C", "tok-3", 9000, 17600);
        assertTrue(!r_cancel.valid && r_cancel.cancel_requested, "cancel_requested surfaced on renew")?;

        // Valid release drops active count to 0
        assertTrue(mgr.release("item-1", "worker-B", "tok-2"), "current owner releases lease")?;
        assertTrue(mgr.activeLeaseCount(17600) == 0, "0 active leases after release and cancel")?;
    }

    assertTrue(gpa.deinit() == .ok, "testBatchLeaseLifecycle 0 memory leaks")?;
}

fn testBatchDagScheduler(): void! {
    let gpa: std.heap.DebugAllocator(.{}) = .{};
    const alloc = gpa.allocator();

    {
        let sched = BatchDagScheduler.init(alloc, 2)?;
        defer sched.deinit();

        const d_deps: [2][]const u8 = .{ "a", "b" };
        const e_deps: [1][]const u8 = .{ "d" };
        const empty_deps: []const []const u8 = d_deps[0..0];

        // Forward reference supported (d declared before a, b)
        sched.addTask("d", "Combine A and B", d_deps[0..], 2, true)?;
        sched.addTask("a", "Read sales", empty_deps, 2, true)?;
        sched.addTask("b", "Read risks", empty_deps, 2, false)?;
        sched.addTask("c", "Independent appendix", empty_deps, 1, false)?;
        sched.addTask("e", "Final report from D", e_deps[0..], 1, false)?;

        // Topological sort succeeds with all 5 nodes
        let topo = sched.topologicalOrder(alloc)?;
        defer topo.deinit();
        assertTrue(topo.len() == 5, "topologicalOrder has 5 tasks")?;

        // Cycle detection rejects adding a -> e (a -> d -> e -> a)
        let cycle_hit = false;
        sched.addDependency("a", "e") catch |e| {
            if (e == SubagentBatchError.CycleDetected) cycle_hit = true;
        };
        assertTrue(cycle_hit, "cycle detection blocks cyclic edge")?;

        // Ready set respects max_concurrency=2 even though a, b, c are all runnable
        let ready1 = sched.computeReadySet(alloc)?;
        defer ready1.deinit();
        assertTrue(ready1.len() == 2, "capacity gate caps ready set to max_concurrency=2")?;
        assertTrue(std.mem.eql(u8, ready1.get(0) orelse "", "a"), "first ready is a")?;
        assertTrue(std.mem.eql(u8, ready1.get(1) orelse "", "b"), "second ready is b")?;

        sched.startTask("a")?;
        sched.startTask("b")?;
        // Starting c while 2 running must hit CapacityExceeded
        let cap_hit = false;
        sched.startTask("c") catch |e| {
            if (e == SubagentBatchError.CapacityExceeded) cap_hit = true;
        };
        assertTrue(cap_hit, "capacity gate blocks 3rd concurrent task")?;

        // Complete b, fail a -> cascades Blocked to d and e, keeps independent c Pending
        sched.completeTask("b", "risk summary")?;
        const blocked_cnt = sched.failTask("a", "upstream source 404", true)?;
        assertTrue(blocked_cnt == 2, "transitive failure cascade blocks d and e")?;
        assertTrue((sched.getTask("d") orelse return error.TestAssertionFailed).status == .Blocked, "d is Blocked")?;
        assertTrue((sched.getTask("e") orelse return error.TestAssertionFailed).status == .Blocked, "e is Blocked")?;
        assertTrue((sched.getTask("c") orelse return error.TestAssertionFailed).status == .Pending, "independent c remains Pending")?;

        // Independent c is now ready and can complete
        let ready2 = sched.computeReadySet(alloc)?;
        defer ready2.deinit();
        assertTrue(ready2.len() == 1 && std.mem.eql(u8, ready2.get(0) orelse "", "c"), "independent c becomes ready")?;
        sched.startTask("c")?;
        sched.completeTask("c", "appendix ok")?;
        assertTrue(sched.countByStatus(.Succeeded) == 2, "2 tasks succeeded")?;
        assertTrue(sched.countByStatus(.Blocked) == 2, "2 tasks blocked")?;
        assertTrue(sched.countByStatus(.Failed) == 1, "1 task failed")?;
    }

    assertTrue(gpa.deinit() == .ok, "testBatchDagScheduler 0 memory leaks")?;
}

fn testProviderFailureClassification(): void! {
    // 429 rate_limit
    const k429 = classifyProviderFailure(429, "rate_limit_exceeded: try again shortly");
    assertTrue(k429 == .RateLimit, "429 classifies as RateLimit")?;
    assertTrue(k429.isRetryable(), "RateLimit is retryable")?;
    assertTrue(k429.suggestedBackoffMs(1) == 5000 && k429.suggestedBackoffMs(2) == 10000, "RateLimit exponential backoff")?;

    // 401/403 auth
    const k401 = classifyProviderFailure(401, "invalid_api_key");
    const k403 = classifyProviderFailure(403, "permission_denied");
    assertTrue(k401 == .Auth && !k401.isRetryable() && k401.isFatalBatchFailure(), "401 classifies as non-retryable fatal Auth")?;
    assertTrue(k403 == .Auth && !k403.isRetryable(), "403 classifies as non-retryable Auth")?;

    // context_length_exceeded (even with HTTP 400)
    const kctx = classifyProviderFailure(400, "This model's maximum context length exceeded: context_length_exceeded");
    assertTrue(kctx == .ContextOverflow && !kctx.isRetryable() && kctx.isFatalBatchFailure(), "context_length_exceeded classifies as ContextOverflow")?;

    // 503/504 transient
    const k503 = classifyProviderFailure(503, "Service Unavailable");
    const k504 = classifyProviderFailure(504, "Gateway Timeout");
    assertTrue(k503 == .Transient && k503.isRetryable(), "503 classifies as retryable Transient")?;
    assertTrue(k504 == .Transient && k504.isRetryable(), "504 classifies as retryable Transient")?;

    // Client timeout
    const kto = classifyProviderFailure(0, "upstream request timed out after 30s");
    assertTrue(kto == .Timeout && kto.isRetryable() && kto.suggestedBackoffMs(1) == 2000, "timeout classifies as retryable Timeout")?;

    // InvalidRequest & Unknown
    const k400 = classifyProviderFailure(400, "invalid_request_error: bad parameter");
    const kunk = classifyProviderFailure(0, "unexpected parser invariant");
    assertTrue(k400 == .InvalidRequest && !k400.isRetryable(), "400 classifies as InvalidRequest")?;
    assertTrue(kunk == .Unknown && !kunk.isRetryable(), "generic message classifies as Unknown")?;

    // DeerFlow outage reason vs non-outage error code batch-pause rules
    assertTrue(isProviderOutageReason("circuit_open") && isProviderOutageReason("busy") && isProviderOutageReason("transient"), "DeerFlow PROVIDER_OUTAGE_REASONS match")?;
    assertTrue(isNonOutageErrorCode("rate_limit_exceeded") && isNonOutageErrorCode("invalid_api_key"), "DeerFlow _NON_OUTAGE_ERROR_CODES match")?;
    const info_429 = inspectProviderFailure(429, "rate_limit_exceeded", "transient", "rate_limit_exceeded", 1);
    assertTrue(info_429.retryable && !info_429.pauses_batch, "429 rate limit retries item without pausing whole batch")?;
    const info_503 = inspectProviderFailure(503, "service unavailable", "circuit_open", "", 2);
    assertTrue(info_503.retryable && info_503.pauses_batch && info_503.suggested_backoff_ms == 3000, "503 circuit_open pauses batch")?;
}

fn testConservativeContinuationPlanner(): void! {
    let gpa: std.heap.DebugAllocator(.{}) = .{};
    const alloc = gpa.allocator();

    {
        const planner = BatchContinuationPlanner.init(ContinuationPolicy {
            conservative: true,
            max_retries_per_task: 3,
            outage_pause_threshold: 2,
            allow_partial_continuation: true,
            min_success_ratio_bps: 5000,
            escalate_on_unknown_outcome: true,
            suppress_on_source_stop: true,
        });
        const ok_ctx = ContinuationContext {};

        // Case A: Partial success + 1 retryable 429 -> RetryWave preserving completed artifact
        const wave1: [2]BatchItemOutcome = .{
            BatchItemOutcome { task_id: "t1", status: .Succeeded, artifact_id: "art-1" },
            BatchItemOutcome { task_id: "t2", status: .Failed, attempts_used: 1, status_code: 429, error_text: "rate_limit_exceeded" },
        };
        let d1 = planner.plan(alloc, wave1[0..], ok_ctx)?;
        defer d1.deinit();
        assertTrue(d1.action == .RetryWave, "partial + retryable 429 -> RetryWave")?;
        assertTrue(d1.preserved_artifacts.len() == 1 && d1.preserved_artifacts.contains("art-1"), "preserves art-1")?;
        assertTrue(d1.next_wave_retry_ids.len() == 1 && d1.next_wave_retry_ids.contains("t2"), "schedules t2 for next wave")?;
        assertTrue(d1.suggested_wait_ms == 5000, "wait backoff == 5000ms")?;

        // Case B: 2 concurrent 503 outages -> PauseForOutage
        const wave2: [3]BatchItemOutcome = .{
            BatchItemOutcome { task_id: "t1", status: .Succeeded, artifact_id: "art-1" },
            BatchItemOutcome { task_id: "t2", status: .Failed, attempts_used: 1, status_code: 503, error_text: "service unavailable" },
            BatchItemOutcome { task_id: "t3", status: .Failed, attempts_used: 1, status_code: 504, error_text: "gateway timeout" },
        };
        let d2 = planner.plan(alloc, wave2[0..], ok_ctx)?;
        defer d2.deinit();
        assertTrue(d2.action == .PauseForOutage, "2 outages -> PauseForOutage")?;
        assertTrue(d2.next_wave_retry_ids.len() == 2, "both failed items queued for resume")?;

        // Case C: Fatal 401 Auth failure -> StopFatal while still preserving completed artifact
        const wave3: [2]BatchItemOutcome = .{
            BatchItemOutcome { task_id: "t1", status: .Succeeded, artifact_id: "art-1" },
            BatchItemOutcome { task_id: "t2", status: .Failed, attempts_used: 1, status_code: 401, error_text: "invalid_api_key" },
        };
        let d3 = planner.plan(alloc, wave3[0..], ok_ctx)?;
        defer d3.deinit();
        assertTrue(d3.action == .StopFatal, "401 auth -> StopFatal")?;
        assertTrue(d3.fatal_task_ids.contains("t2") && d3.preserved_artifacts.contains("art-1"), "records fatal task and preserves artifact")?;

        // Case D: Conservative OutcomeUnknown -> EscalateHuman and NEVER auto-replays
        const wave4: [2]BatchItemOutcome = .{
            BatchItemOutcome { task_id: "t1", status: .Succeeded, artifact_id: "art-1" },
            BatchItemOutcome { task_id: "t2", status: .OutcomeUnknown, attempts_used: 1, dispatch_started: true },
        };
        let d4 = planner.plan(alloc, wave4[0..], ok_ctx)?;
        defer d4.deinit();
        assertTrue(d4.action == .EscalateHuman, "OutcomeUnknown escalates under conservative policy")?;
        assertTrue(d4.next_wave_retry_ids.isEmpty() && d4.unknown_outcome_ids.contains("t2"), "OutcomeUnknown is never auto-replayed")?;

        // Case E: Exhausted non-critical failure with 2/3 succeeded -> ProceedPartial
        const wave5: [3]BatchItemOutcome = .{
            BatchItemOutcome { task_id: "t1", status: .Succeeded, artifact_id: "art-1" },
            BatchItemOutcome { task_id: "t2", status: .Succeeded, artifact_id: "art-2" },
            BatchItemOutcome { task_id: "t3", status: .Failed, critical: false, attempts_used: 3, status_code: 400, error_text: "invalid_request" },
        };
        let d5 = planner.plan(alloc, wave5[0..], ok_ctx)?;
        defer d5.deinit();
        assertTrue(d5.action == .ProceedPartial, "2/3 succeeded non-critical fail -> ProceedPartial")?;
        assertTrue(d5.preserved_artifacts.len() == 2, "preserves both completed artifacts")?;

        // Case F: Source run stopped suppresses follow-up
        const stopped_ctx = ContinuationContext { source_run_stopped: true };
        let d6 = planner.plan(alloc, wave5[0..], stopped_ctx)?;
        defer d6.deinit();
        assertTrue(d6.action == .StopFatal, "stopped source run suppresses continuation")?;
    }

    assertTrue(gpa.deinit() == .ok, "testConservativeContinuationPlanner 0 memory leaks")?;
}

fn testBatchAcceptanceGate(): void! {
    let gpa: std.heap.DebugAllocator(.{}) = .{};
    const alloc = gpa.allocator();

    {
        const req_keys: [2][]const u8 = .{ "summary", "score" };
        const crit_tasks: [1][]const u8 = .{ "core-analysis" };
        const criteria = AcceptanceCriteria {
            min_pass_ratio_bps: 8000,
            partial_pass_ratio_bps: 5000,
            require_non_empty_artifact: true,
            require_valid_json_artifact: true,
            required_json_keys: req_keys[0..],
            required_critical_tasks: crit_tasks[0..],
            allow_partial_on_non_critical_failure: true,
        };

        // 1. PASS: all items valid JSON with required keys
        const items_pass: [2]AcceptanceItemResult = .{
            AcceptanceItemResult {
                task_id: "core-analysis",
                succeeded: true,
                critical: true,
                artifact_content: "{\"summary\":\"ok\",\"score\":98}",
                schema_valid: true,
            },
            AcceptanceItemResult {
                task_id: "appendix",
                succeeded: true,
                critical: false,
                artifact_content: "{\"summary\":\"extra\",\"score\":90}",
                schema_valid: true,
            },
        };
        let rep_pass = evaluateBatchAcceptance(alloc, criteria, items_pass[0..])?;
        defer rep_pass.deinit();
        assertTrue(rep_pass.verdict == .Pass && rep_pass.verdict.isAccepted(), "valid batch passes acceptance")?;
        assertTrue(rep_pass.pass_ratio_bps == 10000 && rep_pass.rejectionCount() == 0, "100% pass ratio, 0 rejections")?;

        // 2. FAIL: critical task fails (even if non-critical tasks pass)
        const items_crit_fail: [3]AcceptanceItemResult = .{
            AcceptanceItemResult { task_id: "core-analysis", succeeded: false, critical: true, error_text: "timeout" },
            AcceptanceItemResult { task_id: "aux-1", succeeded: true, artifact_content: "{\"summary\":\"a\",\"score\":1}" },
            AcceptanceItemResult { task_id: "aux-2", succeeded: true, artifact_content: "{\"summary\":\"b\",\"score\":2}" },
        };
        let rep_crit = evaluateBatchAcceptance(alloc, criteria, items_crit_fail[0..])?;
        defer rep_crit.deinit();
        assertTrue(rep_crit.verdict == .Fail && rep_crit.critical_failed == 1, "critical task failure forces Fail")?;
        assertTrue(rep_crit.rejectionCount() >= 1, "critical task failure populates rejection_reasons")?;

        // 3. PARTIAL vs RATIO FAIL: critical passes, 1/3 total passes (33.33% < 50% partial) -> Fail;
        //    and 2/3 passes (66.66% >= 50% partial, < 80% target) -> Partial!
        const items_ratio_fail: [3]AcceptanceItemResult = .{
            AcceptanceItemResult { task_id: "core-analysis", succeeded: true, artifact_content: "{\"summary\":\"ok\",\"score\":95}" },
            AcceptanceItemResult { task_id: "aux-1", succeeded: true, artifact_content: "   " }, // empty artifact!
            AcceptanceItemResult { task_id: "aux-2", succeeded: true, artifact_content: "{\"summary\":\"missing-score\"}" }, // missing key!
        };
        let rep_ratio = evaluateBatchAcceptance(alloc, criteria, items_ratio_fail[0..])?;
        defer rep_ratio.deinit();
        assertTrue(rep_ratio.verdict == .Fail, "33.33% ratio fails acceptance")?;
        assertTrue(rep_ratio.artifact_empty_failures == 1 && rep_ratio.schema_failures == 1, "tracks empty artifact & JSON key failure")?;

        const items_partial: [3]AcceptanceItemResult = .{
            AcceptanceItemResult { task_id: "core-analysis", succeeded: true, artifact_content: "{\"summary\":\"ok\",\"score\":95}" },
            AcceptanceItemResult { task_id: "aux-1", succeeded: true, artifact_content: "{\"summary\":\"ok2\",\"score\":88}" },
            AcceptanceItemResult { task_id: "aux-2", succeeded: false, error_text: "non-critical failure" },
        };
        let rep_partial = evaluateBatchAcceptance(alloc, criteria, items_partial[0..])?;
        defer rep_partial.deinit();
        assertTrue(rep_partial.verdict == .Partial && rep_partial.pass_ratio_bps == 6666, "66.66% with critical passed yields Partial")?;
    }

    assertTrue(gpa.deinit() == .ok, "testBatchAcceptanceGate 0 memory leaks")?;
}

fn main(): void! {
    testBatchLeaseLifecycle()?;
    testBatchDagScheduler()?;
    testProviderFailureClassification()?;
    testConservativeContinuationPlanner()?;
    testBatchAcceptanceGate()?;
    std.debug.print("ALL 5 @agent/harness DeerFlow 2.0 Subagent Batch tests PASSED (0 leaks)!\n", .{});
}
