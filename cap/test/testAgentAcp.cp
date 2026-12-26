// Regression tests for @agent/acp v0.1.0:
// JSON-RPC 2.0 ACP wire protocol, Chat<->Terminal session state machine,
// OpenCode / Antigravity (agy) / Claude Code dialect adapters, Agent Hooks
// "Needs You" tracker, multi-account quota pool, and AG-UI SSE bridge (0B leaks).

const std = @import("std");
import { test, expect } from "cap:test";
import {
    // Protocol (protocol.cp)
    AcpDialectKind,
    AcpMethod,
    AcpStopReason,
    AcpContextUsage,
    encodeAcpRequest,
    encodeAcpPermissionReply,
    parseAcpRpcFrame,
    // Session (session.cp)
    AcpViewMode,
    AcpSessionState,
    // Dialects (dialects.cp)
    DialectSource,
    NormalizedEventKind,
    parseQuotaResetDurationMs,
    normalizeDialectLine,
    // Hooks & Quota (hooksQuota.cp)
    AgentHookKind,
    NeedsYouReason,
    NeedsYouTracker,
    classifyAgyQuotaGroup,
    AccountQuotaPool,
    // AG-UI Bridge (aguiBridge.cp)
    AcpBridgeEventKind,
    AcpBridgePayload,
    AcpAgUiBridge,
} from "../../packages/@agent/acp/src/index.cp";
import { AgUiEventType } from "../../packages/@agent/gateway/src/agui.cp";

test("agent-acp protocol & session: JSON-RPC 2.0 codec and seamless Chat<->Terminal toggle", () => {
    const alloc = std.testing.allocator;

    const req = encodeAcpRequest(alloc, 7, AcpMethod.SessionPrompt, "{\"sessionId\":\"s-1\",\"prompt\":\"hi\"}")?;
    const parsed = parseAcpRpcFrame(alloc, req.asSlice())?;
    expect(parsed.id).toBe(7);
    expect(parsed.is_notification).toBe(false);
    expect(parsed.method == .SessionPrompt).toBe(true);
    expect(parsed.session_id.asSlice()).toEqual("s-1");

    const reply = encodeAcpPermissionReply(alloc, 9, "allow_once", true)?;
    expect(std.mem.indexOf(u8, reply.asSlice(), "\"allow_once\"") != null).toBe(true);

    // Chat <-> Terminal switching preserves session, PTY handle, tool calls & pending approvals
    let sess = AcpSessionState.init(alloc, "s-1", "office-mac", "/repo/app", AcpDialectKind.ClaudeCode)?;
    sess.bindTerminalPty(42);
    sess.startTurn("turn-1")?;
    sess.recordToolStart("call-1", "bash", false)?;
    sess.enqueueApproval("req-1", "bash", "Run rm -rf build?", 1000)?;
    expect(sess.needs_user_attention).toBe(true);
    expect(sess.pendingApprovalCount()).toBe(1);
    expect(sess.view_mode == .StructuredChat).toBe(true);

    sess.switchViewMode(.RawTerminal);
    expect(sess.view_mode == .RawTerminal).toBe(true);
    expect(sess.terminal_pty_id).toBe(42);
    expect(sess.pendingApprovalCount()).toBe(1);
    expect(sess.activeToolCount()).toBe(1);

    expect(sess.resolveApproval("req-1", true)).toBe(true);
    expect(sess.needs_user_attention).toBe(false);
    sess.recordToolFinish("call-1", 0)?;
    expect(sess.activeToolCount()).toBe(0);
    sess.finishTurn(.EndTurn);

    sess.setContextUsage(AcpContextUsage{
        input_tokens: 40_000,
        output_tokens: 10_000,
        cache_read_tokens: 5_000,
        context_window: 200_000,
    });
    const status_json = sess.serializeStatusJson(alloc)?;
    expect(std.mem.indexOf(u8, status_json.asSlice(), "\"raw_terminal\"") != null).toBe(true);
    expect(std.mem.indexOf(u8, status_json.asSlice(), "\"office-mac\"") != null).toBe(true);
});

test("agent-acp dialects: OpenCode v2, Antigravity (agy) & Claude Code stream-json normalization", () => {
    const alloc = std.testing.allocator;
    const now_ms: i64 = 1_700_000_000_000;

    // Quota duration parser
    const dur = parseQuotaResetDurationMs("Quota exhausted. Resets in 1h23m45s.") orelse 0;
    expect(dur).toBe((1 * 3600 + 23 * 60 + 45) * 1000);

    // 1. OpenCode v2 rate-limit & rawOutput.metadata normalization & -32602 wrong folder
    const oc_rl = normalizeDialectLine(
        alloc,
        .OpenCode,
        "{\"jsonrpc\":\"2.0\",\"id\":1,\"error\":{\"code\":-32000,\"message\":\"limit\",\"data\":{\"errorName\":\"provider.rate-limit\",\"retryAfterMs\":45000}}}",
        now_ms,
    )?;
    expect(oc_rl.kind == .RateLimit).toBe(true);
    expect(oc_rl.retry_after_ms).toBe(45_000);

    const oc_wf = normalizeDialectLine(
        alloc,
        .OpenCode,
        "{\"jsonrpc\":\"2.0\",\"id\":2,\"error\":{\"code\":-32602,\"message\":\"wrong dir\",\"data\":{\"sessionId\":\"oc-9\",\"cwd\":\"/other\"}}}",
        now_ms,
    )?;
    expect(oc_wf.kind == .SessionWrongFolder).toBe(true);

    const oc_tool = normalizeDialectLine(
        alloc,
        .OpenCode,
        "{\"jsonrpc\":\"2.0\",\"method\":\"session/update\",\"params\":{\"sessionId\":\"oc-9\",\"update\":{\"sessionUpdate\":\"tool_call_update\",\"toolCallId\":\"tc-1\",\"rawOutput\":{\"metadata\":{\"exit\":0,\"output\":\"all tests ok\"}}}}}",
        now_ms,
    )?;
    expect(oc_tool.kind == .ToolOutput || oc_tool.kind == .ToolEnd).toBe(true);
    expect(oc_tool.has_exit_code).toBe(true);
    expect(oc_tool.exit_code).toBe(0);

    // 2. Antigravity (agy) quota notice (JSON-RPC error & raw banner) + elicitation prompt
    const agy_q = normalizeDialectLine(
        alloc,
        .Antigravity,
        "{\"jsonrpc\":\"2.0\",\"id\":4,\"error\":{\"code\":-32000,\"message\":\"Rate limit hit. Resets in 2m30s\"}}",
        now_ms,
    )?;
    expect(agy_q.kind == .RateLimit).toBe(true);
    expect(agy_q.retry_after_ms).toBe(150_000);

    const agy_perm = normalizeDialectLine(
        alloc,
        .Antigravity,
        "{\"jsonrpc\":\"2.0\",\"id\":5,\"method\":\"session/request_permission\",\"params\":{\"sessionId\":\"agy-1\",\"toolCall\":{\"toolCallId\":\"c-5\",\"title\":\"run_command\"}}}",
        now_ms,
    )?;
    expect(agy_perm.kind == .ApprovalRequest).toBe(true);
    expect(agy_perm.needs_approval).toBe(true);

    // 3. Claude Code stream-json assistant tool_use, control_request & result tokens
    const cc_tool = normalizeDialectLine(
        alloc,
        .ClaudeCode,
        "{\"type\":\"assistant\",\"session_id\":\"cc-1\",\"message\":{\"content\":[{\"type\":\"tool_use\",\"id\":\"tu_1\",\"name\":\"Bash\",\"input\":{\"command\":\"git status\"}}]}}",
        now_ms,
    )?;
    expect(cc_tool.kind == .ToolStart).toBe(true);
    expect(cc_tool.tool_name.asSlice()).toEqual("Bash");

    const cc_perm = normalizeDialectLine(
        alloc,
        .ClaudeCode,
        "{\"type\":\"control_request\",\"session_id\":\"cc-1\",\"request_id\":\"cr_1\",\"request\":{\"tool_name\":\"Bash\",\"description\":\"Allow shell?\"}}",
        now_ms,
    )?;
    expect(cc_perm.kind == .ApprovalRequest).toBe(true);
    expect(cc_perm.needs_approval).toBe(true);

    const cc_res = normalizeDialectLine(
        alloc,
        .ClaudeCode,
        "{\"type\":\"result\",\"session_id\":\"cc-1\",\"usage\":{\"input_tokens\":1200,\"output_tokens\":340}}",
        now_ms,
    )?;
    expect(cc_res.kind == .TurnFinished).toBe(true);
    expect(cc_res.input_tokens).toBe(1200);
    expect(cc_res.output_tokens).toBe(340);
});

test("agent-acp hooks & quota: NeedsYouTracker and multi-account automatic rotation", () => {
    const alloc = std.testing.allocator;

    // Agent Hooks "Needs You" tracker
    let tracker = NeedsYouTracker.init(alloc);
    tracker.ingestHook("sess-a", .SessionStart, "boot", 100)?;
    expect(tracker.getNeedsYouCount()).toBe(0);
    tracker.ingestHook("sess-a", .PermissionPrompt, "Approve npm test?", 200)?;
    expect(tracker.isSessionWaiting("sess-a")).toBe(true);
    expect(tracker.getReason("sess-a") == .ApprovalRequired).toBe(true);
    expect(tracker.getNeedsYouCount()).toBe(1);
    expect(tracker.acknowledgeUser("sess-a")).toBe(true);
    expect(tracker.getNeedsYouCount()).toBe(0);

    // Multi-account quota pool with sticky affinity, failover & reset auto-recovery
    expect(classifyAgyQuotaGroup("claude-sonnet-4-6").len > 0).toBe(true);
    let pool = AccountQuotaPool.init(alloc);
    pool.registerAccount("acc-1", "antigravity", "gemini-pro", 80, 1)?;
    pool.registerAccount("acc-2", "antigravity", "gemini-pro", 95, 2)?;

    // Sticky affinity keeps acc-1 while healthy
    expect(pool.selectBestAccount("antigravity", "gemini-pro", "acc-1", 1000) orelse "").toEqual("acc-1");

    // Rate-limit acc-1 -> auto-failover to acc-2
    expect(pool.reportRateLimit("acc-1", 5000, 1000)).toBe(true);
    expect(pool.selectBestAccount("antigravity", "gemini-pro", "acc-1", 1500) orelse "").toEqual("acc-2");

    // Rate-limit acc-2 too -> null + earliestResetMs = 5000
    expect(pool.reportRateLimit("acc-2", 8000, 1500)).toBe(true);
    expect(pool.selectBestAccount("antigravity", "gemini-pro", "acc-1", 2000) == null).toBe(true);
    expect(pool.earliestResetMs("antigravity", "gemini-pro") orelse 0).toBe(5000);

    // After t=5500, acc-1 auto-recovers
    expect(pool.refreshExpiredLimits(5500)).toBe(1);
    expect(pool.selectBestAccount("antigravity", "gemini-pro", "acc-1", 5500) orelse "").toEqual("acc-1");
});

test("agent-acp aguiBridge: ACP -> AG-UI SSE & RFC 6902 STATE_DELTA + Remote Host snapshot", () => {
    const alloc = std.testing.allocator;

    // 1. ApprovalNeeded -> HITL_APPROVAL_REQUEST
    const approval_ev = AcpAgUiBridge.toAgUiEvent(alloc, AcpBridgePayload{
        kind: .ApprovalNeeded,
        thread_id: "thr-1",
        run_id: "run-1",
        tool_call_id: "tc-9",
        tool_name: "bash",
        text: "Run deploy script?",
        host_id: "office-mac",
        dialect_name: "claude-code",
        timestamp_ms: 1700000100,
    })?;
    expect(approval_ev.event_type == AgUiEventType.HitlApprovalRequest).toBe(true);
    expect(approval_ev.toolName()).toEqual("bash");

    // 2. ViewModeSwitch -> STATE_DELTA with RFC 6902 patch
    const sse_view = AcpAgUiBridge.encodeToAgUiSse(alloc, AcpBridgePayload{
        kind: .ViewModeSwitch,
        thread_id: "thr-1",
        run_id: "run-1",
        host_id: "office-mac",
        view_mode: "terminal",
        timestamp_ms: 1700000200,
    })?;
    expect(std.mem.indexOf(u8, sse_view.asSlice(), "STATE_DELTA") != null).toBe(true);
    expect(std.mem.indexOf(u8, sse_view.asSlice(), "/viewMode") != null).toBe(true);
    expect(std.mem.indexOf(u8, sse_view.asSlice(), "terminal") != null).toBe(true);

    // 3. Remote Host hydration snapshot SSE
    const snap_sse = AcpAgUiBridge.buildRemoteHostSnapshotSse(
        alloc,
        "thr-1",
        "office-mac",
        "antigravity",
        "chat",
        true,
        true,
        2,
        1700000300,
    )?;
    expect(std.mem.indexOf(u8, snap_sse.asSlice(), "STATE_SNAPSHOT") != null).toBe(true);
    expect(std.mem.indexOf(u8, snap_sse.asSlice(), "office-mac") != null).toBe(true);
    expect(std.mem.indexOf(u8, snap_sse.asSlice(), "antigravity") != null).toBe(true);
});
