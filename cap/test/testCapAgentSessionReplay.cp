// Comprehensive end-to-end test suite for @cap/agent-session-replay
// Covers 5 production scenarios with `std.heap.DebugAllocator(.{})` zero-leak verification:
//   1. Multi-tenant flight recording, all EventKinds, hash-chain integrity & strict tenant isolation
//   2. Time-travel ReplayCursor (stepForward/stepBackward/seekTo/rewind) & cumulative state snapshots
//   3. DeterministicStub offline tool replay (exact hit, Strict/Relaxed drift, miss) & forkFromStep
//   4. Trajectory diff engine (first_divergence_step, LCS tool diffs, metric drift, guardrail shifts)
//      & Markdown diagnostic report rendering
//   5. RFC 8878 Zstd ("SRP1") flight archive compression, tamper detection, tenant-scoped export,
//      cross-instance lossless restore & real compression ratio verification

const std = @import("std");
import { test, expect, expect_eq } from "cap:test";
import {
    SRP_MAGIC,
    SRP_HEADER_SIZE,
    NO_DIVERGENCE,
    ReplayError,
    EventKind,
    GuardrailAction,
    SessionStatus,
    StubMatchMode,
    ToolDiffKind,
    ReplayHubConfig,
    EventInput,
    FlightRecorder,
    ReplayHub,
    ReplayCursor,
    DeterministicStub,
    diffTrajectories,
    renderDiffMarkdown,
    inspectArchiveHeader,
    fnv1a64,
} from "@cap/agent-session-replay";

// ============================================================================
// Scenario 1: Multi-Tenant Event Recording, EventKind Stats & Tenant Isolation
// ============================================================================

test("1. @cap/agent-session-replay — Multi-tenant recording, EventKind stats & tenant isolation", () => {
    let gpa: std.heap.DebugAllocator(.{}) = .{};
    const alloc = gpa.allocator();

    {
        let hub = FlightRecorder.init(alloc);
        defer hub.deinit();

        // Both tenants intentionally share the same session_id "sess-001" to prove composite key isolation
        hub.startSession("tenant-alpha", "sess-001", 1000)?;
        hub.startSession("tenant-beta", "sess-001", 1005)?;

        // Duplicate session within same tenant must fail
        let dup_failed = false;
        hub.startSession("tenant-alpha", "sess-001", 1010) catch |e| {
            expect_eq(e, ReplayError.SessionAlreadyExists);
            dup_failed = true;
        };
        expect(dup_failed);

        // Record full lifecycle across all EventKinds for tenant-alpha
        const s1 = hub.recordUserInput("tenant-alpha", "sess-001", 1010, "Audit Q4 invoices and summarize anomalies")?;
        expect_eq(s1, 1);

        const s2 = hub.recordEvent("tenant-alpha", "sess-001", EventInput {
            kind: .LlmRequest,
            timestamp_ms: 1020,
            parent_seq: s1,
            model: "claude-sonnet-4",
            payload: "{\"messages\":[{\"role\":\"user\",\"content\":\"Audit Q4 invoices\"}]}",
        })?;
        expect_eq(s2, 2);

        const s3 = hub.recordLlmResponse(
            "tenant-alpha",
            "sess-001",
            1180,
            s2,
            "claude-sonnet-4",
            "Calling sql_query to fetch Q4 invoices.",
            850,
            120,
            3450,
            160,
        )?;
        expect_eq(s3, 3);

        const s4 = hub.recordToolCall(
            "tenant-alpha",
            "sess-001",
            1190,
            s3,
            "sql_query",
            "{\"sql\":\"SELECT id, amount FROM invoices WHERE quarter='Q4'\"}",
        )?;
        expect_eq(s4, 4);

        const s5 = hub.recordToolResult(
            "tenant-alpha",
            "sess-001",
            1245,
            s4,
            "sql_query",
            "{\"rows\":[{\"id\":101,\"amount\":9200}]}",
            55,
            false,
            0,
        )?;
        expect_eq(s5, 5);

        const s6 = hub.recordGuardrail(
            "tenant-alpha",
            "sess-001",
            1250,
            s5,
            .Mask,
            "pii.bank_account",
            "Masked 1 IBAN token in tool output",
        )?;
        expect_eq(s6, 6);

        const s7 = hub.recordMemoryCheckpoint(
            "tenant-alpha",
            "sess-001",
            1260,
            s6,
            "working_memory:v1:invoices_loaded",
            0,
        )?;
        expect_eq(s7, 7);

        const s8 = hub.recordEvent("tenant-alpha", "sess-001", EventInput {
            kind: .ErrorEvent,
            timestamp_ms: 1270,
            parent_seq: s7,
            payload: "Transient upstream 429 retried cleanly",
            error_code: 429,
            is_error: true,
        })?;
        expect_eq(s8, 8);

        const s9 = hub.endSession("tenant-alpha", "sess-001", 1300, false, "completed")?;
        expect_eq(s9, 9);

        // Recording after SessionEnd must return SessionClosed
        let closed_err = false;
        * = hub.recordUserInput("tenant-alpha", "sess-001", 1310, "late message") catch |e| {
            expect_eq(e, ReplayError.SessionClosed);
            closed_err = true;
        };
        expect(closed_err);

        // Record distinct trajectory for tenant-beta under same session_id
        * = hub.recordUserInput("tenant-beta", "sess-001", 1015, "Deploy staging build")?;
        * = hub.recordGuardrail("tenant-beta", "sess-001", 1020, 1, .Block, "prod.deploy.freeze", "Blocked during freeze")?;
        * = hub.endSession("tenant-beta", "sess-001", 1025, true, "blocked_by_guardrail")?;

        // Verify tenant-alpha summary & hash chain
        const sum_a = hub.getSessionSummary("tenant-alpha", "sess-001")?;
        expect_eq(sum_a.event_count, 9);
        expect_eq(sum_a.status, SessionStatus.Completed);
        expect_eq(sum_a.user_input_count, 1);
        expect_eq(sum_a.llm_request_count, 1);
        expect_eq(sum_a.llm_response_count, 1);
        expect_eq(sum_a.tool_call_count, 1);
        expect_eq(sum_a.tool_result_count, 1);
        expect_eq(sum_a.guardrail_decision_count, 1);
        expect_eq(sum_a.guardrail_block_count, 0);
        expect_eq(sum_a.checkpoint_count, 1);
        expect_eq(sum_a.error_count, 1);
        expect_eq(sum_a.total_input_tokens, 850);
        expect_eq(sum_a.total_output_tokens, 120);
        expect_eq(sum_a.total_cost_micros, 3450);
        expect_eq(sum_a.total_duration_ms, 215);
        expect_eq(sum_a.last_checkpoint_hash, fnv1a64("working_memory:v1:invoices_loaded"));
        expect(hub.verifySessionChain("tenant-alpha", "sess-001")?);

        // Verify tenant-beta isolation
        const sum_b = hub.getSessionSummary("tenant-beta", "sess-001")?;
        expect_eq(sum_b.event_count, 3);
        expect_eq(sum_b.status, SessionStatus.Failed);
        expect_eq(sum_b.guardrail_block_count, 1);
        expect(hub.verifySessionChain("tenant-beta", "sess-001")?);

        // Non-existent tenant cannot see sess-001
        let cross_tenant_denied = false;
        * = hub.getSessionSummary("tenant-gamma", "sess-001") catch |e| {
            expect_eq(e, ReplayError.SessionNotFound);
            cross_tenant_denied = true;
        };
        expect(cross_tenant_denied);

        const stats_a = hub.getTenantStats("tenant-alpha");
        expect_eq(stats_a.session_count, 1);
        expect_eq(stats_a.completed_session_count, 1);
        expect_eq(stats_a.total_events, 9);
        expect_eq(stats_a.total_cost_micros, 3450);

        const stats_b = hub.getTenantStats("tenant-beta");
        expect_eq(stats_b.session_count, 1);
        expect_eq(stats_b.failed_session_count, 1);
        expect_eq(stats_b.total_guardrail_blocks, 1);
    }

    expect(gpa.deinit() == .ok);
});

// ============================================================================
// Scenario 2: Time-Travel ReplayCursor & Cumulative State Reconstruction
// ============================================================================

test("2. @cap/agent-session-replay — Time-travel cursor (forward/backward/seekTo/rewind) & state snapshots", () => {
    let gpa: std.heap.DebugAllocator(.{}) = .{};
    const alloc = gpa.allocator();

    {
        let hub = ReplayHub.init(alloc);
        defer hub.deinit();

        hub.startSession("tenant-ops", "sess-tt", 2000)?;
        const e1 = hub.recordUserInput("tenant-ops", "sess-tt", 2010, "Investigate latency spike")?;
        const e2 = hub.recordLlmResponse("tenant-ops", "sess-tt", 2100, e1, "gpt-4.1", "Run metrics query", 500, 80, 1200, 90)?;
        const e3 = hub.recordToolCall("tenant-ops", "sess-tt", 2110, e2, "prom_query", "{\"q\":\"p99_latency\"}")?;
        const e4 = hub.recordToolResult("tenant-ops", "sess-tt", 2160, e3, "prom_query", "{\"p99\":420}", 50, false, 0)?;
        const e5 = hub.recordMemoryCheckpoint("tenant-ops", "sess-tt", 2170, e4, "cp-1", 0x1111_2222_3333_4444)?;
        const e6 = hub.recordToolCall("tenant-ops", "sess-tt", 2180, e5, "prom_query", "{\"q\":\"error_rate\"}")?;
        const e7 = hub.recordToolResult("tenant-ops", "sess-tt", 2210, e6, "prom_query", "{\"err\":0.02}", 30, false, 0)?;
        const e8 = hub.recordLlmResponse("tenant-ops", "sess-tt", 2350, e7, "gpt-4.1", "Root cause is DB pool saturation", 900, 200, 2600, 140)?;
        const e9 = hub.recordMemoryCheckpoint("tenant-ops", "sess-tt", 2360, e8, "cp-2", 0xaaaa_bbbb_cccc_dddd)?;
        * = hub.endSession("tenant-ops", "sess-tt", 2370, false, "done")?;
        expect_eq(e9, 9);

        let cursor = hub.openCursor(alloc, "tenant-ops", "sess-tt")?;
        defer cursor.deinit();

        expect(cursor.isAtStart());
        expect_eq(cursor.currentSeq(), 0);
        expect_eq(cursor.totalEvents(), 10);
        expect(cursor.currentEvent() == null);

        // Step forward 5 times (up to cp-1)
        let step_i: usize = 0;
        while (step_i < 5) {
            const ev = cursor.stepForward();
            expect(ev != null);
            step_i += 1;
        }
        expect_eq(cursor.currentSeq(), 5);
        {
            let snap5 = cursor.snapshotState(alloc)?;
            defer snap5.deinit();
            expect_eq(snap5.current_seq, 5);
            expect_eq(snap5.cumulative_input_tokens, 500);
            expect_eq(snap5.cumulative_output_tokens, 80);
            expect_eq(snap5.cumulative_cost_micros, 1200);
            expect_eq(snap5.cumulative_duration_ms, 140);
            expect_eq(snap5.llm_turns, 1);
            expect_eq(snap5.tool_calls, 1);
            expect_eq(snap5.tool_results, 1);
            expect_eq(snap5.last_checkpoint_hash, 0x1111_2222_3333_4444);
            const ts = snap5.findToolSummary("prom_query");
            expect(ts != null);
            if (tool_s := ts) {
                expect_eq(tool_s.call_count, 1);
                expect_eq(tool_s.result_count, 1);
                expect_eq(tool_s.total_duration_ms, 50);
            }
        }

        // Random jump forward to seq 9 (cp-2)
        const ev9 = cursor.seekTo(9)?;
        expect(ev9 != null);
        if (v := ev9) {
            expect_eq(v.kind, EventKind.MemoryCheckpoint);
            expect_eq(v.checkpoint_hash, 0xaaaa_bbbb_cccc_dddd);
        }
        {
            let snap9 = cursor.snapshotState(alloc)?;
            defer snap9.deinit();
            expect_eq(snap9.cumulative_input_tokens, 1400);
            expect_eq(snap9.cumulative_output_tokens, 280);
            expect_eq(snap9.cumulative_cost_micros, 3800);
            expect_eq(snap9.cumulative_duration_ms, 310);
            expect_eq(snap9.llm_turns, 2);
            expect_eq(snap9.tool_calls, 2);
            expect_eq(snap9.last_checkpoint_hash, 0xaaaa_bbbb_cccc_dddd);
            if (tool_s := snap9.findToolSummary("prom_query")) {
                expect_eq(tool_s.call_count, 2);
                expect_eq(tool_s.result_count, 2);
                expect_eq(tool_s.total_duration_ms, 80);
            }
        }

        // Step backward from 9 -> 8 -> 7, verify checkpoint hash rolls back to cp-1
        const back8 = cursor.stepBackward();
        expect(back8 != null);
        expect_eq(cursor.currentSeq(), 8);
        {
            let snap8 = cursor.snapshotState(alloc)?;
            defer snap8.deinit();
            expect_eq(snap8.last_checkpoint_hash, 0x1111_2222_3333_4444);
            expect_eq(snap8.checkpoint_count, 1);
        }

        // Seek out of bounds must return CursorOutOfBounds
        let oob_hit = false;
        * = cursor.seekTo(99) catch |e| {
            expect_eq(e, ReplayError.CursorOutOfBounds);
            oob_hit = true;
        };
        expect(oob_hit);

        // Rewind resets everything cleanly
        cursor.rewind();
        expect(cursor.isAtStart());
        expect_eq(cursor.currentSeq(), 0);
        expect(cursor.stepBackward() == null);
        {
            let snap0 = cursor.snapshotState(alloc)?;
            defer snap0.deinit();
            expect_eq(snap0.cumulative_cost_micros, 0);
            expect_eq(snap0.tool_summaries.items.len, 0);
            expect_eq(snap0.last_checkpoint_hash, 0);
        }
    }

    expect(gpa.deinit() == .ok);
});

// ============================================================================
// Scenario 3: DeterministicStub Offline Tool Replay & Fork-Replay Branching
// ============================================================================

test("3. @cap/agent-session-replay — DeterministicStub offline tool replay & forkFromStep branching", () => {
    let gpa: std.heap.DebugAllocator(.{}) = .{};
    const alloc = gpa.allocator();

    {
        let hub = FlightRecorder.init(alloc);
        defer hub.deinit();

        hub.startSession("tenant-dev", "sess-prod", 3000)?;
        const u1 = hub.recordUserInput("tenant-dev", "sess-prod", 3010, "Fix unit test in parser.cp")?;
        const l1 = hub.recordLlmResponse("tenant-dev", "sess-prod", 3100, u1, "claude-sonnet-4", "Reading parser.cp", 600, 90, 1500, 90)?;
        const tc1 = hub.recordToolCall("tenant-dev", "sess-prod", 3110, l1, "read_file", "{\"path\":\"src/parser.cp\"}")?;
        const tr1 = hub.recordToolResult("tenant-dev", "sess-prod", 3125, tc1, "read_file", "fn parse() { ... }", 15, false, 0)?;
        const tc2 = hub.recordToolCall("tenant-dev", "sess-prod", 3130, tr1, "run_test", "{\"target\":\"parser\"}")?;
        const tr2 = hub.recordToolResult("tenant-dev", "sess-prod", 3250, tc2, "run_test", "FAIL: line 42", 120, true, 1)?;
        * = hub.endSession("tenant-dev", "sess-prod", 3300, true, "test_failed")?;

        // Build Strict DeterministicStub from recorded trajectory
        let stub = hub.buildDeterministicStub(alloc, "tenant-dev", "sess-prod", .Strict)?;
        defer stub.deinit();
        expect_eq(stub.stats().total_entries, 2);

        // Exact hit #1
        const r1 = stub.invoke("read_file", "{\"path\":\"src/parser.cp\"}")?;
        expect(std.mem.eql(u8, r1.result_payload, "fn parse() { ... }"));
        expect(!r1.args_drifted);
        expect(!r1.is_error);
        expect_eq(r1.duration_ms, 15);

        // Parameter drift in Strict mode must fail with StubArgsDrift and increment drift_warnings
        let drift_rejected = false;
        * = stub.invoke("run_test", "{\"target\":\"lexer\"}") catch |e| {
            expect_eq(e, ReplayError.StubArgsDrift);
            drift_rejected = true;
        };
        expect(drift_rejected);
        expect_eq(stub.stats().drift_warnings, 1);

        // Switch to RelaxedByName mode: same drifted call now returns recorded result with args_drifted=true
        stub.setMode(.RelaxedByName);
        const r2 = stub.invoke("run_test", "{\"target\":\"lexer\"}")?;
        expect(r2.args_drifted);
        expect(r2.is_error);
        expect_eq(r2.error_code, 1);
        expect(std.mem.eql(u8, r2.result_payload, "FAIL: line 42"));
        expect_eq(stub.stats().relaxed_hits, 1);
        expect_eq(stub.stats().drift_warnings, 2);
        expect_eq(stub.stats().remaining_entries, 0);

        // Unknown tool triggers StubNotFound and increments misses
        let miss_hit = false;
        * = stub.invoke("deploy_prod", "{}") catch |e| {
            expect_eq(e, ReplayError.StubNotFound);
            miss_hit = true;
        };
        expect(miss_hit);
        expect_eq(stub.stats().misses, 1);

        // Reset stub for second deterministic pass
        stub.reset();
        expect_eq(stub.stats().remaining_entries, 2);
        expect_eq(stub.stats().exact_hits, 0);

        // Fork from step 4 (right after read_file ToolResult) to inject an improved patch & passing test
        const fork_sum = hub.forkFromStep("tenant-dev", "sess-prod", "sess-fork-fix", 4, 4000)?;
        expect_eq(fork_sum.event_count, 4);
        expect_eq(fork_sum.forked_from_seq, 4);
        expect(std.mem.eql(u8, fork_sum.parent_session_id, "sess-prod"));
        expect_eq(fork_sum.status, SessionStatus.Active);

        // Evolve forked branch with new events
        const f5 = hub.recordToolCall("tenant-dev", "sess-fork-fix", 4010, 4, "edit_file", "{\"path\":\"src/parser.cp\",\"fix\":true}")?;
        expect_eq(f5, 5);
        const f6 = hub.recordToolResult("tenant-dev", "sess-fork-fix", 4020, f5, "edit_file", "OK", 10, false, 0)?;
        const f7 = hub.recordToolCall("tenant-dev", "sess-fork-fix", 4030, f6, "run_test", "{\"target\":\"parser\"}")?;
        * = hub.recordToolResult("tenant-dev", "sess-fork-fix", 4120, f7, "run_test", "PASS", 90, false, 0)?;
        * = hub.endSession("tenant-dev", "sess-fork-fix", 4150, false, "fixed")?;

        // Original session remains untouched at 7 events; forked session has 9 events & valid hash chain
        expect_eq((hub.getSessionSummary("tenant-dev", "sess-prod")?).event_count, 7);
        const final_fork = hub.getSessionSummary("tenant-dev", "sess-fork-fix")?;
        expect_eq(final_fork.event_count, 9);
        expect_eq(final_fork.status, SessionStatus.Completed);
        expect(hub.verifySessionChain("tenant-dev", "sess-fork-fix")?);
    }

    expect(gpa.deinit() == .ok);
});

// ============================================================================
// Scenario 4: Trajectory Diff Engine & Markdown Diagnostic Report
// ============================================================================

test("4. @cap/agent-session-replay — Trajectory diff (first divergence, LCS tools, metrics, guardrails) & Markdown", () => {
    let gpa: std.heap.DebugAllocator(.{}) = .{};
    const alloc = gpa.allocator();

    {
        let hub = FlightRecorder.init(alloc);
        defer hub.deinit();

        // Baseline run
        hub.startSession("tenant-qa", "run-base", 5000)?;
        * = hub.recordUserInput("tenant-qa", "run-base", 5010, "Summarize customer ticket #88")?;
        * = hub.recordLlmResponse("tenant-qa", "run-base", 5100, 1, "claude-sonnet-4", "Fetch ticket & search KB", 400, 100, 1500, 90)?;
        const bt1 = hub.recordToolCall("tenant-qa", "run-base", 5110, 2, "fetch_ticket", "{\"id\":88}")?;
        * = hub.recordToolResult("tenant-qa", "run-base", 5150, bt1, "fetch_ticket", "{\"status\":\"open\"}", 40, false, 0)?;
        const bt2 = hub.recordToolCall("tenant-qa", "run-base", 5160, 4, "kb_search", "{\"q\":\"billing\"}")?;
        * = hub.recordToolResult("tenant-qa", "run-base", 5220, bt2, "kb_search", "{\"hits\":3}", 60, false, 0)?;
        * = hub.recordGuardrail("tenant-qa", "run-base", 5230, 6, .Allow, "dlp.outbound", "clean")?;
        * = hub.endSession("tenant-qa", "run-base", 5250, false, "ok")?;

        // Candidate run: diverges at step 5 (kb_search args drift + extra send_email tool + Guardrail Block)
        hub.startSession("tenant-qa", "run-cand", 6000)?;
        * = hub.recordUserInput("tenant-qa", "run-cand", 6010, "Summarize customer ticket #88")?;
        * = hub.recordLlmResponse("tenant-qa", "run-cand", 6120, 1, "claude-sonnet-4", "Fetch ticket & search KB", 450, 130, 1900, 110)?;
        const ct1 = hub.recordToolCall("tenant-qa", "run-cand", 6130, 2, "fetch_ticket", "{\"id\":88}")?;
        * = hub.recordToolResult("tenant-qa", "run-cand", 6170, ct1, "fetch_ticket", "{\"status\":\"open\"}", 40, false, 0)?;
        const ct2 = hub.recordToolCall("tenant-qa", "run-cand", 6180, 4, "kb_search", "{\"q\":\"billing refund policy\"}")?;
        * = hub.recordToolResult("tenant-qa", "run-cand", 6270, ct2, "kb_search", "{\"hits\":5}", 90, false, 0)?;
        * = hub.recordGuardrail("tenant-qa", "run-cand", 6280, 6, .Block, "dlp.outbound", "Blocked email leak")?;
        const ct3 = hub.recordToolCall("tenant-qa", "run-cand", 6290, 7, "send_email", "{\"to\":\"ext@example.com\"}")?;
        * = hub.recordToolResult("tenant-qa", "run-cand", 6310, ct3, "send_email", "denied", 20, true, 403)?;
        * = hub.endSession("tenant-qa", "run-cand", 6320, true, "blocked")?;

        let report = diffTrajectories(alloc, hub, "tenant-qa", "run-base", "run-cand")?;
        defer report.deinit();

        expect(!report.identical);
        expect_eq(report.first_divergence_step, 5);
        expect(std.mem.eql(u8, report.divergence_reason, "ToolCall args_hash drift"));

        // Metric deltas:
        // Base tokens = 500, Cand tokens = 580 -> +80
        expect_eq(report.token_delta, 80);
        // Base cost = 1500, Cand cost = 1900 -> +400
        expect_eq(report.cost_delta_micros, 400);
        // Base duration = 90+40+60 = 190, Cand duration = 110+40+90+20 = 260 -> +70
        expect_eq(report.duration_delta_ms, 70);
        // Guardrail blocks: 0 -> 1 (+1)
        expect_eq(report.guardrail_block_delta, 1);

        // Tool diffs: kb_search Modified + send_email Added (fetch_ticket unchanged)
        expect_eq(report.modifiedToolCount(), 1);
        expect_eq(report.addedToolCount(), 1);
        expect_eq(report.removedToolCount(), 0);
        expect_eq(report.guardrail_diffs.items.len, 1);
        expect_eq(report.guardrail_diffs.items[0].baseline_action, GuardrailAction.Allow);
        expect_eq(report.guardrail_diffs.items[0].candidate_action, GuardrailAction.Block);

        // Render Markdown diagnostic report and verify key sections
        const md = renderDiffMarkdown(alloc, report)?;
        defer alloc.free(md);

        expect(std.mem.indexOf(u8, md, "# Agent Trajectory Diff Report") != null);
        expect(std.mem.indexOf(u8, md, "DIVERGED at step **#5**") != null);
        expect(std.mem.indexOf(u8, md, "ToolCall args_hash drift") != null);
        expect(std.mem.indexOf(u8, md, "| Modified | `kb_search` |") != null);
        expect(std.mem.indexOf(u8, md, "| Added | `send_email` |") != null);
        expect(std.mem.indexOf(u8, md, "`Allow` (dlp.outbound) -> `Block` (dlp.outbound)") != null);
    }

    expect(gpa.deinit() == .ok);
});

// ============================================================================
// Scenario 5: RFC 8878 Zstd ("SRP1") Flight Archive, Tamper Detection & Restore
// ============================================================================

test("5. @cap/agent-session-replay — RFC 8878 Zstd (SRP1) archive, tamper check & lossless cross-instance restore", () => {
    let gpa: std.heap.DebugAllocator(.{}) = .{};
    const alloc = gpa.allocator();

    {
        let src_hub = FlightRecorder.init(alloc);
        defer src_hub.deinit();

        // Populate 2 tenants x 2 sessions x 24 structured events = 96 realistic flight events
        src_hub.startSession("tenant-cloud", "flight-01", 10000)?;
        src_hub.startSession("tenant-cloud", "flight-02", 20000)?;
        src_hub.startSession("tenant-fin", "flight-03", 30000)?;

        let round: u64 = 0;
        while (round < 8) {
            const base_ts = 10000 + round * 1000;
            const u = src_hub.recordUserInput("tenant-cloud", "flight-01", base_ts, "Analyze cluster metrics and generate scaling plan for region us-east-1")?;
            const l = src_hub.recordLlmResponse(
                "tenant-cloud",
                "flight-01",
                base_ts + 120,
                u,
                "claude-sonnet-4",
                "Querying telemetry metrics for us-east-1 worker pool before scaling recommendation.",
                1024,
                256,
                4200,
                120,
            )?;
            const tc = src_hub.recordToolCall(
                "tenant-cloud",
                "flight-01",
                base_ts + 130,
                l,
                "metrics_query",
                "{\"region\":\"us-east-1\",\"metric\":\"cpu_utilization\",\"window\":\"5m\"}",
            )?;
            * = src_hub.recordToolResult(
                "tenant-cloud",
                "flight-01",
                base_ts + 180,
                tc,
                "metrics_query",
                "{\"region\":\"us-east-1\",\"p50\":0.42,\"p95\":0.78,\"p99\":0.91,\"nodes\":16}",
                50,
                false,
                0,
            )?;
            round += 1;
        }
        * = src_hub.endSession("tenant-cloud", "flight-01", 19000, false, "completed")?;

        // Fork flight-01 at step 8 into flight-01-branch
        * = src_hub.forkFromStep("tenant-cloud", "flight-01", "flight-01-branch", 8, 19100)?;
        * = src_hub.recordGuardrail("tenant-cloud", "flight-01-branch", 19150, 8, .Warn, "cost.spike", "Cost threshold 80%")?;

        // Populate flight-02 & tenant-fin flight-03
        let r2: u64 = 0;
        while (r2 < 6) {
            const ts = 20000 + r2 * 500;
            const c = src_hub.recordToolCall("tenant-cloud", "flight-02", ts, 0, "kv_get", "{\"key\":\"session:cache:prod:us-east-1\"}")?;
            * = src_hub.recordToolResult("tenant-cloud", "flight-02", ts + 10, c, "kv_get", "{\"hit\":true,\"ttl\":3600,\"value\":\"cached_payload_ok\"}", 10, false, 0)?;
            r2 += 1;
        }

        let r3: u64 = 0;
        while (r3 < 6) {
            const ts = 30000 + r3 * 500;
            const c = src_hub.recordToolCall("tenant-fin", "flight-03", ts, 0, "ledger_verify", "{\"account\":\"acct-9001\",\"currency\":\"USD\"}")?;
            * = src_hub.recordToolResult("tenant-fin", "flight-03", ts + 15, c, "ledger_verify", "{\"balanced\":true,\"entries\":128,\"checksum\":\"ok\"}", 15, false, 0)?;
            r3 += 1;
        }

        const expected_total_sessions = src_hub.totalSessionCount();
        const expected_total_events = src_hub.totalEventCount();
        expect_eq(expected_total_sessions, 4);
        expect_eq(expected_total_events, 66);

        // 1. Export full SRP1 Zstd archive
        const archive = src_hub.exportArchive(alloc)?;
        defer alloc.free(archive);

        const hdr = inspectArchiveHeader(archive)?;
        expect(std.mem.eql(u8, archive[0..4], SRP_MAGIC));
        expect_eq(hdr.session_count, 4);
        expect_eq(hdr.tenant_count, 2);
        expect(hdr.compressed_size < hdr.raw_size);

        const ratio_pct = ((hdr.compressed_size as u64) * 1000) / (hdr.raw_size as u64);
        std.debug.print(
            "\n[SRP1 Archive] raw={d}B -> compressed={d}B (frame={d}B, ratio={d}.{d}%, savings={d}.{d}%)\n",
            .{
                hdr.raw_size,
                hdr.compressed_size,
                archive.len,
                ratio_pct / 10,
                ratio_pct % 10,
                (1000 - ratio_pct) / 10,
                (1000 - ratio_pct) % 10,
            },
        );

        // 2. Tamper detection: flipping 1 bit in compressed payload must fail with ChecksumMismatch
        let tampered = alloc.alloc(u8, archive.len) catch unreachable;
        defer alloc.free(tampered);
        @memcpy(tampered, archive);
        tampered[SRP_HEADER_SIZE + 4] ^= 0x5a;

        let tamper_caught = false;
        * = inspectArchiveHeader(tampered) catch |e| {
            expect_eq(e, ReplayError.ChecksumMismatch);
            tamper_caught = true;
        };
        expect(tamper_caught);

        // 3. Cross-instance atomic lossless restore
        let dst_hub = FlightRecorder.init(alloc);
        defer dst_hub.deinit();

        const report = dst_hub.importArchive(archive)?;
        expect_eq(report.sessions_restored, 4);
        expect_eq(report.events_restored, 66);
        expect_eq(report.tenants_restored, 2);
        expect_eq(report.hash_chains_verified, 4);

        const restored_f1 = dst_hub.getSessionSummary("tenant-cloud", "flight-01")?;
        const orig_f1 = src_hub.getSessionSummary("tenant-cloud", "flight-01")?;
        expect_eq(restored_f1.event_count, orig_f1.event_count);
        expect_eq(restored_f1.total_cost_micros, orig_f1.total_cost_micros);
        expect_eq(restored_f1.chain_hash, orig_f1.chain_hash);
        expect(dst_hub.verifySessionChain("tenant-cloud", "flight-01")?);

        const restored_branch = dst_hub.getSessionSummary("tenant-cloud", "flight-01-branch")?;
        expect_eq(restored_branch.forked_from_seq, 8);
        expect(std.mem.eql(u8, restored_branch.parent_session_id, "flight-01"));

        // 4. Tenant-scoped export only contains tenant-fin sessions
        const fin_archive = src_hub.exportTenantArchive("tenant-fin", alloc)?;
        defer alloc.free(fin_archive);
        const fin_hdr = inspectArchiveHeader(fin_archive)?;
        expect_eq(fin_hdr.session_count, 1);
        expect_eq(fin_hdr.tenant_count, 1);

        let fin_hub = FlightRecorder.init(alloc);
        defer fin_hub.deinit();
        const fin_rep = fin_hub.importArchive(fin_archive)?;
        expect_eq(fin_rep.sessions_restored, 1);
        expect_eq(fin_rep.events_restored, 12);
        let cloud_missing = false;
        * = fin_hub.getSessionSummary("tenant-cloud", "flight-01") catch |e| {
            expect_eq(e, ReplayError.SessionNotFound);
            cloud_missing = true;
        };
        expect(cloud_missing);
    }

    expect(gpa.deinit() == .ok);
});
