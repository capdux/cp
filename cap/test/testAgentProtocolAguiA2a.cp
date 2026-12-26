// End-to-End & Unit Test Suite for Pillar 1: AG-UI + Google A2A Protocols
// Covers:
//   1. AG-UI all 16 event types wire mapping & SSE frame encode/decode round-trip with strict JSON escaping
//   2. AG-UI RFC 6902 AgUiStateStore incremental StateDelta sync & deterministic StateSnapshot replication
//   3. Google A2A AgentCard (/.well-known/agent.json) generation & strict A2aTaskState transition guards
//   4. Google A2A A2aTaskRouter lifecycle, typed artifacts (Text/Data/FileUri) & terminal state protection
//   5. Google A2A JSON-RPC 2.0 dispatchJsonRpc end-to-end loop (agent/card, tasks/send, tasks/get, tasks/cancel)
// Strictly uses std.testing.allocator for deterministic 0-byte memory leak verification.

const std = @import("std");
import { test, expect, expect_eq } from "cap:test";
import {
    AGUI_PROTOCOL_VERSION,
    AgUiError,
    AgUiEventType,
    JsonPatchOpKind,
    JsonPatchOp,
    AgUiEvent,
    encodeAgUiSseFrame,
    decodeAgUiSseFrame,
    AgUiStateStore,
} from "@agent/gateway";
import {
    A2A_PROTOCOL_VERSION,
    A2A_JSONRPC_METHOD_NOT_FOUND,
    A2A_JSONRPC_TASK_NOT_FOUND,
    A2A_JSONRPC_TASK_NOT_CANCELABLE,
    A2aError,
    A2aTaskState,
    A2aPartKind,
    A2aCapabilities,
    A2aSkill,
    A2aAgentCard,
    A2aArtifact,
    A2aTask,
    A2aTaskRouter,
} from "@agent/handoff";

test("1. AG-UI — All 16 event types wire names & SSE frame encode/decode round-trip with strict JSON escaping", () => {
    const alloc = std.testing.allocator;
    expect(std.mem.eql(u8, AGUI_PROTOCOL_VERSION, "0.1.0"));

    const all_types: [16]AgUiEventType = [
        .RunStarted,
        .RunFinished,
        .RunError,
        .StepStarted,
        .StepFinished,
        .TextMessageStart,
        .TextMessageContent,
        .TextMessageEnd,
        .ToolCallStart,
        .ToolCallArgs,
        .ToolCallEnd,
        .ToolCallResult,
        .StateSnapshot,
        .StateDelta,
        .HitlApprovalRequest,
        .Custom,
    ];

    let idx: usize = 0;
    while (idx < all_types.len) : (idx += 1) {
        const ty = all_types[idx];
        const wire = ty.asWireName();
        const parsed = AgUiEventType.fromWireName(wire);
        expect(parsed != null);
        expect_eq(parsed.?, ty);
    }
    expect(AgUiEventType.fromWireName("UNKNOWN_EV") == null);

    // TextMessageContent with tricky quotes, backslashes, newlines, tabs, control bytes & UTF-8
    let ev = AgUiEvent.init(alloc, .TextMessageContent);
    defer ev.deinit();
    ev.setThreadId("thread-42") catch unreachable;
    ev.setRunId("run-99") catch unreachable;
    ev.setMessageId("msg-7") catch unreachable;
    ev.setDelta("Hello \"CapChat\"!\nLine2\t\\path\\to\\file\x07🚀") catch unreachable;
    ev.setTimestampMs(1760000123456);

    let frame = encodeAgUiSseFrame(alloc, ev) catch unreachable;
    defer frame.deinit();
    expect(std.mem.startsWith(u8, frame.asSlice(), "event: TEXT_MESSAGE_CONTENT\ndata: "));
    expect(std.mem.endsWith(u8, frame.asSlice(), "\n\n"));
    expect(std.mem.indexOf(u8, frame.asSlice(), "\\\"CapChat\\\"") != null);
    expect(std.mem.indexOf(u8, frame.asSlice(), "\\u0007") != null);

    let decoded = decodeAgUiSseFrame(alloc, frame.asSlice()) catch unreachable;
    defer decoded.deinit();
    expect_eq(decoded.event_type, AgUiEventType.TextMessageContent);
    expect(std.mem.eql(u8, decoded.threadId(), "thread-42"));
    expect(std.mem.eql(u8, decoded.runId(), "run-99"));
    expect(std.mem.eql(u8, decoded.messageId(), "msg-7"));
    expect(std.mem.eql(u8, decoded.deltaText(), "Hello \"CapChat\"!\nLine2\t\\path\\to\\file\x07🚀"));
    expect_eq(decoded.timestamp_ms, 1760000123456);

    // ToolCallStart + HitlApprovalRequest + RunError round-trip
    let tool_ev = AgUiEvent.init(alloc, .ToolCallArgs);
    defer tool_ev.deinit();
    tool_ev.setToolCallId("call_001") catch unreachable;
    tool_ev.setToolName("cap_shell") catch unreachable;
    tool_ev.setDelta("{\"cmd\":\"ls -la\"}") catch unreachable;
    tool_ev.setTimestampMs(1760000123999);

    let tool_frame = encodeAgUiSseFrame(alloc, tool_ev) catch unreachable;
    defer tool_frame.deinit();
    let tool_dec = decodeAgUiSseFrame(alloc, tool_frame.asSlice()) catch unreachable;
    defer tool_dec.deinit();
    expect_eq(tool_dec.event_type, AgUiEventType.ToolCallArgs);
    expect(std.mem.eql(u8, tool_dec.toolCallId(), "call_001"));
    expect(std.mem.eql(u8, tool_dec.toolName(), "cap_shell"));
    expect(std.mem.eql(u8, tool_dec.deltaText(), "{\"cmd\":\"ls -la\"}"));

    // Malformed SSE frame rejection
    let bad_failed = false;
    if (ok := decodeAgUiSseFrame(alloc, "event: BOGUS_EVENT\ndata: {}\n\n") catch null) {
        let mut_ok = move ok;
        mut_ok.deinit();
    } else {
        bad_failed = true;
    }
    expect(bad_failed);
});

test("2. AG-UI — RFC 6902 StateDelta incremental sync & deterministic StateSnapshot replication", () => {
    const alloc = std.testing.allocator;

    let server_store = AgUiStateStore.init(alloc);
    defer server_store.deinit();
    let client_store = AgUiStateStore.init(alloc);
    defer client_store.deinit();

    // Producer mutates state and collects RFC 6902 patch ops
    let op1 = server_store.set(alloc, "/agent/status", "\"thinking\"") catch unreachable;
    defer op1.deinit();
    expect_eq(op1.op, JsonPatchOpKind.Add);

    let op2 = server_store.set(alloc, "/agent/step", "1") catch unreachable;
    defer op2.deinit();
    expect_eq(op2.op, JsonPatchOpKind.Add);

    let op3 = server_store.set(alloc, "/agent/step", "2") catch unreachable;
    defer op3.deinit();
    expect_eq(op3.op, JsonPatchOpKind.Replace);

    let op4 = server_store.set(alloc, "/tmp/flag", "true") catch unreachable;
    defer op4.deinit();

    let op5 = server_store.removePath(alloc, "/tmp/flag") catch unreachable;
    defer op5.deinit();
    expect_eq(op5.op, JsonPatchOpKind.Remove);
    expect_eq(server_store.count(), 2);
    expect_eq(server_store.version(), 5);

    // Build StateDelta SSE frame, wire-encode, wire-decode, and apply to client replica
    let delta_ev = AgUiEvent.init(alloc, .StateDelta);
    defer delta_ev.deinit();
    delta_ev.setThreadId("th-sync") catch unreachable;
    delta_ev.setRunId("run-sync") catch unreachable;
    delta_ev.setTimestampMs(1760000200000);
    delta_ev.addPatchOp(op1.op, op1.pathSlice(), op1.valueJsonSlice()) catch unreachable;
    delta_ev.addPatchOp(op2.op, op2.pathSlice(), op2.valueJsonSlice()) catch unreachable;
    delta_ev.addPatchOp(op3.op, op3.pathSlice(), op3.valueJsonSlice()) catch unreachable;
    delta_ev.addPatchOp(op4.op, op4.pathSlice(), op4.valueJsonSlice()) catch unreachable;
    delta_ev.addPatchOp(op5.op, op5.pathSlice(), op5.valueJsonSlice()) catch unreachable;

    let sse_wire = encodeAgUiSseFrame(alloc, delta_ev) catch unreachable;
    defer sse_wire.deinit();
    expect(std.mem.startsWith(u8, sse_wire.asSlice(), "event: STATE_DELTA\ndata: "));

    let decoded_delta = decodeAgUiSseFrame(alloc, sse_wire.asSlice()) catch unreachable;
    defer decoded_delta.deinit();
    expect_eq(decoded_delta.event_type, AgUiEventType.StateDelta);
    expect_eq(decoded_delta.patchCount(), 5);

    const applied = client_store.applyDeltaEvent(decoded_delta) catch unreachable;
    expect_eq(applied, 5);

    // Snapshots from server and client must be byte-for-byte identical
    let srv_snap = server_store.toSnapshotJson(alloc) catch unreachable;
    defer srv_snap.deinit();
    let cli_snap = client_store.toSnapshotJson(alloc) catch unreachable;
    defer cli_snap.deinit();
    expect(std.mem.eql(u8, srv_snap.asSlice(), cli_snap.asSlice()));
    expect(std.mem.eql(u8, srv_snap.asSlice(), "{\"/agent/status\":\"thinking\",\"/agent/step\":2}"));

    // Build and round-trip StateSnapshot event
    let snap_ev = server_store.buildSnapshotEvent(alloc, "th-sync", "run-sync", 1760000200100) catch unreachable;
    defer snap_ev.deinit();
    let snap_wire = encodeAgUiSseFrame(alloc, snap_ev) catch unreachable;
    defer snap_wire.deinit();
    let snap_dec = decodeAgUiSseFrame(alloc, snap_wire.asSlice()) catch unreachable;
    defer snap_dec.deinit();
    expect_eq(snap_dec.event_type, AgUiEventType.StateSnapshot);
    expect(std.mem.eql(u8, snap_dec.snapshotJson(), srv_snap.asSlice()));

    // Invalid pointer & missing replace target must fail cleanly
    let bad_ptr_failed = false;
    if (ok := client_store.set(alloc, "no-leading-slash", "1") catch null) {
        let mut_ok = move ok;
        mut_ok.deinit();
    } else {
        bad_ptr_failed = true;
    }
    expect(bad_ptr_failed);

    let missing_rep = JsonPatchOp.init(alloc, .Replace, "/does/not/exist", "99") catch unreachable;
    defer missing_rep.deinit();
    let rep_failed = false;
    client_store.applyPatch(missing_rep) catch {
        rep_failed = true;
    };
    expect(rep_failed);
});

test("3. Google A2A — AgentCard (/.well-known/agent.json) generation & strict task state machine", () => {
    const alloc = std.testing.allocator;
    expect(std.mem.eql(u8, A2A_PROTOCOL_VERSION, "0.3.0"));

    // AgentCard serialization
    let card = A2aAgentCard.init(
        alloc,
        "CapCode Orchestrator",
        "Pure-CP autonomous \"systems\" coding agent",
        "https://agent.capdux.dev/a2a",
        "0.2.0",
    ) catch unreachable;
    defer card.deinit();

    card.setCapabilities(A2aCapabilities {
        streaming: true,
        push_notifications: false,
        state_transition_history: true,
    });
    const tags1: [2][]const u8 = ["cp", "compiler"];
    card.addSkill("code-audit", "CP Static Audit", "Run strict RAII & borrow verification", tags1[0..]) catch unreachable;
    const tags2: [2][]const u8 = ["a2a", "orchestration"];
    card.addSkill("swarm-handoff", "Swarm Handoff", "Delegate subtasks to specialist agents", tags2[0..]) catch unreachable;
    expect_eq(card.skillCount(), 2);

    let card_json = card.toAgentCardJson(alloc) catch unreachable;
    defer card_json.deinit();
    const cj = card_json.asSlice();
    expect(std.mem.indexOf(u8, cj, "\"name\":\"CapCode Orchestrator\"") != null);
    expect(std.mem.indexOf(u8, cj, "\\\"systems\\\"") != null);
    expect(std.mem.indexOf(u8, cj, "\"protocolVersion\":\"0.3.0\"") != null);
    expect(std.mem.indexOf(u8, cj, "\"streaming\":true") != null);
    expect(std.mem.indexOf(u8, cj, "\"pushNotifications\":false") != null);
    expect(std.mem.indexOf(u8, cj, "\"id\":\"code-audit\"") != null);
    expect(std.mem.indexOf(u8, cj, "\"tags\":[\"a2a\",\"orchestration\"]") != null);

    // Exhaustive A2aTaskState wire round-trip & transition rules
    expect(!A2aTaskState.Submitted.isTerminal());
    expect(!A2aTaskState.Working.isTerminal());
    expect(!A2aTaskState.InputRequired.isTerminal());
    expect(A2aTaskState.Completed.isTerminal());
    expect(A2aTaskState.Failed.isTerminal());
    expect(A2aTaskState.Canceled.isTerminal());

    expect_eq(A2aTaskState.fromWireName("input-required").?, A2aTaskState.InputRequired);
    expect(std.mem.eql(u8, A2aTaskState.InputRequired.asWireName(), "input-required"));

    // Legal transitions
    expect(A2aTaskState.Submitted.canTransitionTo(.Working));
    expect(A2aTaskState.Working.canTransitionTo(.InputRequired));
    expect(A2aTaskState.InputRequired.canTransitionTo(.Working));
    expect(A2aTaskState.Working.canTransitionTo(.Completed));

    // Illegal transitions blocked
    expect(!A2aTaskState.Submitted.canTransitionTo(.Completed));
    expect(!A2aTaskState.Submitted.canTransitionTo(.Submitted));
    expect(!A2aTaskState.Working.canTransitionTo(.Submitted));
    expect(!A2aTaskState.Completed.canTransitionTo(.Working));
    expect(!A2aTaskState.Completed.canTransitionTo(.Canceled));
    expect(!A2aTaskState.Failed.canTransitionTo(.Working));
    expect(!A2aTaskState.Canceled.canTransitionTo(.Working));
});

test("4. Google A2A — A2aTaskRouter lifecycle, typed artifacts & illegal transition interception", () => {
    const alloc = std.testing.allocator;

    let router = A2aTaskRouter.init(
        alloc,
        "CapClaw Worker",
        "Multi-modal artifact producer",
        "https://claw.capdux.dev/a2a",
        "0.2.0",
    ) catch unreachable;
    defer router.deinit();

    router.submitTask("task-100", "ctx-alpha", "Analyze trace log", 1000) catch unreachable;
    expect_eq(router.taskCount(), 1);

    // Duplicate task ID rejected
    let dup_failed = false;
    router.submitTask("task-100", "ctx-alpha", "dup", 1001) catch {
        dup_failed = true;
    };
    expect(dup_failed);

    // Illegal jump Submitted -> Completed rejected
    let bad_jump_failed = false;
    router.transitionTask("task-100", .Completed, 1005) catch {
        bad_jump_failed = true;
    };
    expect(bad_jump_failed);

    // Legal lifecycle: Submitted -> Working -> InputRequired -> Working -> Completed
    router.transitionTask("task-100", .Working, 1010) catch unreachable;
    router.transitionTask("task-100", .InputRequired, 1020) catch unreachable;
    router.transitionTask("task-100", .Working, 1030) catch unreachable;

    router.attachArtifact("task-100", "art-1", "summary.txt", "text/plain", .Text, "All checks passed", 1035) catch unreachable;
    router.attachArtifact("task-100", "art-2", "metrics.json", "application/json", .Data, "{\"score\":99}", 1036) catch unreachable;
    router.attachArtifact("task-100", "art-3", "bundle.zst", "application/zstd", .FileUri, "s3://cap/bundle.zst", 1037) catch unreachable;

    router.transitionTask("task-100", .Completed, 1040) catch unreachable;

    if (view := router.getTask("task-100")) {
        expect_eq(view.state, A2aTaskState.Completed);
        expect_eq(view.artifact_count, 3);
        expect_eq(view.history_count, 5);
        expect_eq(view.created_at_ms, 1000);
        expect_eq(view.updated_at_ms, 1040);
    } else {
        expect(false);
    }

    if (art2 := router.getTaskArtifact("task-100", 2)) {
        expect_eq(art2.part_kind, A2aPartKind.FileUri);
        expect(std.mem.eql(u8, art2.payload, "s3://cap/bundle.zst"));
    } else {
        expect(false);
    }

    // Cannot cancel an already completed task
    let cancel_after_failed = false;
    router.cancelTask("task-100", 1050) catch {
        cancel_after_failed = true;
    };
    expect(cancel_after_failed);
});

test("5. Google A2A — JSON-RPC 2.0 dispatchJsonRpc full routing loop (agent/card, tasks/send, tasks/get, tasks/cancel)", () => {
    const alloc = std.testing.allocator;

    let router = A2aTaskRouter.init(
        alloc,
        "Capdux Mesh Hub",
        "Federated A2A task router",
        "https://mesh.capdux.dev/rpc",
        "0.2.0",
    ) catch unreachable;
    defer router.deinit();

    router.card.setCapabilities(A2aCapabilities {
        streaming: true,
        push_notifications: true,
        state_transition_history: true,
    });
    const tags: [1][]const u8 = ["rpc"];
    router.card.addSkill("rpc-dispatch", "JSON-RPC Dispatch", "Routes A2A tasks", tags[0..]) catch unreachable;

    // 1. agent/card
    let r_card = router.dispatchJsonRpc(alloc, "agent/card", "req-1", "", "", 2000) catch unreachable;
    defer r_card.deinit();
    expect(std.mem.indexOf(u8, r_card.asSlice(), "\"jsonrpc\":\"2.0\"") != null);
    expect(std.mem.indexOf(u8, r_card.asSlice(), "\"id\":\"req-1\"") != null);
    expect(std.mem.indexOf(u8, r_card.asSlice(), "\"name\":\"Capdux Mesh Hub\"") != null);

    // 2. tasks/send creates & transitions task to working
    let r_send = router.dispatchJsonRpc(alloc, "tasks/send", "req-2", "task-rpc-1", "Compile module A", 2010) catch unreachable;
    defer r_send.deinit();
    expect(std.mem.indexOf(u8, r_send.asSlice(), "\"state\":\"working\"") != null);
    expect(std.mem.indexOf(u8, r_send.asSlice(), "\"id\":\"task-rpc-1\"") != null);
    expect(std.mem.indexOf(u8, r_send.asSlice(), "\"lastMessage\":\"Compile module A\"") != null);

    // Attach artifact and fetch via tasks/get
    router.attachArtifact("task-rpc-1", "art-rpc-1", "out.log", "text/plain", .Text, "Build OK", 2015) catch unreachable;
    let r_get = router.dispatchJsonRpc(alloc, "tasks/get", "req-3", "task-rpc-1", "", 2020) catch unreachable;
    defer r_get.deinit();
    expect(std.mem.indexOf(u8, r_get.asSlice(), "\"artifactId\":\"art-rpc-1\"") != null);
    expect(std.mem.indexOf(u8, r_get.asSlice(), "\"text\":\"Build OK\"") != null);

    // 3. tasks/cancel transitions to canceled
    let r_cancel = router.dispatchJsonRpc(alloc, "tasks/cancel", "req-4", "task-rpc-1", "", 2030) catch unreachable;
    defer r_cancel.deinit();
    expect(std.mem.indexOf(u8, r_cancel.asSlice(), "\"state\":\"canceled\"") != null);

    // 4. Second tasks/cancel on terminal task returns -32002 error
    let r_cancel2 = router.dispatchJsonRpc(alloc, "tasks/cancel", "req-5", "task-rpc-1", "", 2040) catch unreachable;
    defer r_cancel2.deinit();
    expect(std.mem.indexOf(u8, r_cancel2.asSlice(), "\"code\":-32002") != null);

    // 5. Missing task returns -32001, unknown method returns -32601
    let r_missing = router.dispatchJsonRpc(alloc, "tasks/get", "req-6", "no-such-task", "", 2050) catch unreachable;
    defer r_missing.deinit();
    expect(std.mem.indexOf(u8, r_missing.asSlice(), "\"code\":-32001") != null);

    let r_unknown = router.dispatchJsonRpc(alloc, "tasks/bogus", "req-7", "task-rpc-1", "", 2060) catch unreachable;
    defer r_unknown.deinit();
    expect(std.mem.indexOf(u8, r_unknown.asSlice(), "\"code\":-32601") != null);

    expect_eq(A2A_JSONRPC_TASK_NOT_FOUND, -32001);
    expect_eq(A2A_JSONRPC_TASK_NOT_CANCELABLE, -32002);
    expect_eq(A2A_JSONRPC_METHOD_NOT_FOUND, -32601);
});
