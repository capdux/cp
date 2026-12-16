// End-to-end test suite for @cap/acp (Agent Client Protocol JSON-RPC 2.0 codec & session bridge)

const std = @import("std");
import { test, expect, expect_eq } from "cap:test";
import {
    ACP_JSONRPC_VERSION,
    ACP_DEFAULT_PROTOCOL_VERSION,
    ACP_ERR_METHOD_NOT_FOUND,
    ACP_ERR_SESSION_NOT_FOUND,
    AcpError,
    AcpMethod,
    AcpMessageKind,
    AcpFrame,
    acpMethodFromString,
    acpMethodToString,
    parseAcpFrame,
    encodeAcpRequest,
    encodeAcpResponse,
    encodeAcpError,
    encodeAcpNotification,
    AcpSessionBridge,
} from "@cap/acp";

test("1. @cap/acp — Request, Response, Notification, and ErrorResponse encode/decode round-trip", () => {
    const alloc = std.heap.page_allocator;
    expect(std.mem.eql(u8, ACP_JSONRPC_VERSION, "2.0")).toBe(true);
    expect_eq(ACP_DEFAULT_PROTOCOL_VERSION, 1 as u32);

    // 1a. Request round-trip
    const req_raw = encodeAcpRequest(alloc, 42, AcpMethod.SessionPrompt, "{\"sessionId\":\"sess_1\",\"prompt\":[{\"type\":\"text\",\"text\":\"hi\"}]}")?;
    defer alloc.free(req_raw);
    const req_frame = parseAcpFrame(req_raw)?;
    expect(req_frame.kind == AcpMessageKind.Request).toBe(true);
    expect(req_frame.has_id).toBe(true);
    expect_eq(req_frame.id, 42 as i64);
    expect(req_frame.method == AcpMethod.SessionPrompt).toBe(true);
    expect(std.mem.eql(u8, req_frame.method_raw, "session/prompt")).toBe(true);
    expect(std.mem.eql(u8, req_frame.params_json, "{\"sessionId\":\"sess_1\",\"prompt\":[{\"type\":\"text\",\"text\":\"hi\"}]}")).toBe(true);

    // 1b. Response round-trip
    const res_raw = encodeAcpResponse(alloc, 42, "{\"stopReason\":\"end_turn\"}")?;
    defer alloc.free(res_raw);
    const res_frame = parseAcpFrame(res_raw)?;
    expect(res_frame.kind == AcpMessageKind.Response).toBe(true);
    expect_eq(res_frame.id, 42 as i64);
    expect(std.mem.eql(u8, res_frame.result_json, "{\"stopReason\":\"end_turn\"}")).toBe(true);

    // 1c. Notification round-trip (no id)
    const notif_raw = encodeAcpNotification(alloc, AcpMethod.SessionUpdate, "{\"sessionId\":\"sess_1\",\"delta\":\"hello\"}")?;
    defer alloc.free(notif_raw);
    const notif_frame = parseAcpFrame(notif_raw)?;
    expect(notif_frame.kind == AcpMessageKind.Notification).toBe(true);
    expect(notif_frame.has_id).toBe(false);
    expect(notif_frame.method == AcpMethod.SessionUpdate).toBe(true);
    expect(std.mem.eql(u8, notif_frame.params_json, "{\"sessionId\":\"sess_1\",\"delta\":\"hello\"}")).toBe(true);

    // 1d. ErrorResponse round-trip (including special characters in error message)
    const err_raw = encodeAcpError(alloc, 99, ACP_ERR_SESSION_NOT_FOUND, "session \"s1\" not found")?;
    defer alloc.free(err_raw);
    const err_frame = parseAcpFrame(err_raw)?;
    expect(err_frame.kind == AcpMessageKind.ErrorResponse).toBe(true);
    expect_eq(err_frame.id, 99 as i64);
    expect_eq(err_frame.error_code, ACP_ERR_SESSION_NOT_FOUND);
    expect(std.mem.eql(u8, err_frame.error_message, "session \\\"s1\\\" not found")).toBe(true);
});

test("2. @cap/acp — method mapping and strict JSON-RPC 2.0 validation errors", () => {
    expect(acpMethodFromString("initialize") == AcpMethod.Initialize).toBe(true);
    expect(acpMethodFromString("session/new") == AcpMethod.SessionNew).toBe(true);
    expect(acpMethodFromString("session/load") == AcpMethod.SessionLoad).toBe(true);
    expect(acpMethodFromString("session/cancel") == AcpMethod.SessionCancel).toBe(true);
    expect(acpMethodFromString("fs/read_text_file") == AcpMethod.FsReadTextFile).toBe(true);
    expect(acpMethodFromString("fs/write_text_file") == AcpMethod.FsWriteTextFile).toBe(true);
    expect(acpMethodFromString("terminal/create") == AcpMethod.TerminalCreate).toBe(true);
    expect(acpMethodFromString("session/request_permission") == AcpMethod.RequestPermission).toBe(true);
    expect(acpMethodFromString("custom/unknown") == AcpMethod.Unknown).toBe(true);
    expect(std.mem.eql(u8, acpMethodToString(AcpMethod.FsReadTextFile), "fs/read_text_file")).toBe(true);

    // Invalid JSON-RPC version
    let bad_ver = false;
    let _f1 = parseAcpFrame("{\"jsonrpc\":\"1.0\",\"id\":1,\"method\":\"initialize\"}") catch |e| {
        if (std.mem.eql(u8, @errorName(e), "InvalidJsonRpcVersion")) {
            bad_ver = true;
        }
        AcpFrame {}
    };
    expect(bad_ver).toBe(true);

    // Malformed JSON
    let bad_json = false;
    let _f2 = parseAcpFrame("{broken") catch |e| {
        if (std.mem.eql(u8, @errorName(e), "InvalidJson")) {
            bad_json = true;
        }
        AcpFrame {}
    };
    expect(bad_json).toBe(true);

    // Trailing garbage rejected
    let bad_trail = false;
    let _f3 = parseAcpFrame("{\"jsonrpc\":\"2.0\",\"id\":1,\"result\":{}} junk") catch |e| {
        if (std.mem.eql(u8, @errorName(e), "InvalidJson")) {
            bad_trail = true;
        }
        AcpFrame {}
    };
    expect(bad_trail).toBe(true);
});

test("3. @cap/acp — AcpSessionBridge direct session lifecycle API", () => {
    let bridge = AcpSessionBridge.init();
    expect(bridge.isInitialized()).toBe(false);
    expect_eq(bridge.activeSessionCount(), 0 as usize);

    const s1 = bridge.createSession("/data/workspace/a")?;
    const s2 = bridge.createSession("/data/workspace/b")?;
    expect(std.mem.eql(u8, s1, "sess_1")).toBe(true);
    expect(std.mem.eql(u8, s2, "sess_2")).toBe(true);
    expect_eq(bridge.activeSessionCount(), 2 as usize);
    expect(bridge.isCancelled("sess_1")).toBe(false);

    bridge.cancelSession("sess_1")?;
    expect(bridge.isCancelled("sess_1")).toBe(true);
    expect(bridge.isCancelled("sess_2")).toBe(false);

    // Cancelling unknown session returns SessionNotFound
    let got_not_found = false;
    bridge.cancelSession("sess_999") catch |e| {
        if (std.mem.eql(u8, @errorName(e), "SessionNotFound")) {
            got_not_found = true;
        }
    };
    expect(got_not_found).toBe(true);

    expect(bridge.closeSession("sess_1")).toBe(true);
    expect(bridge.closeSession("sess_1")).toBe(false);
    expect_eq(bridge.activeSessionCount(), 1 as usize);
    expect(bridge.hasSession("sess_1")).toBe(false);
    expect(bridge.hasSession("sess_2")).toBe(true);
});

test("4. @cap/acp — AcpSessionBridge handleFrame handshake + session/new + session/cancel + errors", () => {
    const alloc = std.heap.page_allocator;
    let bridge = AcpSessionBridge.init();

    // 4a. initialize handshake
    const init_req = encodeAcpRequest(alloc, 1, AcpMethod.Initialize, "{\"protocolVersion\":1,\"clientInfo\":{\"name\":\"capclaw\"}}")?;
    defer alloc.free(init_req);
    const init_resp = bridge.handleFrame(alloc, init_req)?;
    defer alloc.free(init_resp);

    expect(bridge.isInitialized()).toBe(true);
    expect_eq(bridge.protocolVersion(), 1 as u32);
    const init_parsed = parseAcpFrame(init_resp)?;
    expect(init_parsed.kind == AcpMessageKind.Response).toBe(true);
    expect_eq(init_parsed.id, 1 as i64);
    expect(std.mem.indexOf(u8, init_parsed.result_json, "\"protocolVersion\":1") != null).toBe(true);

    // 4b. session/new
    const new_req = encodeAcpRequest(alloc, 2, AcpMethod.SessionNew, "{\"cwd\":\"/data/dev/capclaw\"}")?;
    defer alloc.free(new_req);
    const new_resp = bridge.handleFrame(alloc, new_req)?;
    defer alloc.free(new_resp);

    const new_parsed = parseAcpFrame(new_resp)?;
    expect(new_parsed.kind == AcpMessageKind.Response).toBe(true);
    expect_eq(new_parsed.id, 2 as i64);
    expect(std.mem.eql(u8, new_parsed.result_json, "{\"sessionId\":\"sess_1\"}")).toBe(true);
    expect_eq(bridge.activeSessionCount(), 1 as usize);

    // 4c. session/cancel notification
    const cancel_notif = encodeAcpNotification(alloc, AcpMethod.SessionCancel, "{\"sessionId\":\"sess_1\"}")?;
    defer alloc.free(cancel_notif);
    const cancel_reply = bridge.handleFrame(alloc, cancel_notif)?;
    defer alloc.free(cancel_reply);
    expect_eq(cancel_reply.len, 0 as usize);
    expect(bridge.isCancelled("sess_1")).toBe(true);

    // 4d. session/prompt on cancelled session -> stopReason: cancelled
    const prompt_req = encodeAcpRequest(alloc, 3, AcpMethod.SessionPrompt, "{\"sessionId\":\"sess_1\"}")?;
    defer alloc.free(prompt_req);
    const prompt_resp = bridge.handleFrame(alloc, prompt_req)?;
    defer alloc.free(prompt_resp);
    const prompt_parsed = parseAcpFrame(prompt_resp)?;
    expect(std.mem.eql(u8, prompt_parsed.result_json, "{\"stopReason\":\"cancelled\"}")).toBe(true);

    // 4e. Unknown method request -> JSON-RPC -32601 error response
    const unk_resp = bridge.handleFrame(alloc, "{\"jsonrpc\":\"2.0\",\"id\":4,\"method\":\"custom/nope\",\"params\":{}}")?;
    defer alloc.free(unk_resp);
    const unk_parsed = parseAcpFrame(unk_resp)?;
    expect(unk_parsed.kind == AcpMessageKind.ErrorResponse).toBe(true);
    expect_eq(unk_parsed.id, 4 as i64);
    expect_eq(unk_parsed.error_code, ACP_ERR_METHOD_NOT_FOUND);
});
