// @cap/pty-ws — Combined Test Suite: RFC 6455 WS PTY cursor/replay, handoff, RPC,
// Persistent PTY v9 framing, and MemoryFsDriver with symlink-loop protection (0B leak).

const std = @import("std");
import { test, expect_eq } from "cap:test";
import { OwnedBytes } from "cap:col";
import {
    WS_ACCEPT_KEY_LEN,
    WS_CLOSE_NORMAL,
    WS_CLOSE_SERVICE_RESTART,
    WsError,
    WsOpcode,
    WsHandshakeRequest,
    PtyWsProtocol,
    PtyMuxError,
    PtyMsgKind,
    PtyStreamMultiplexer,
    HandoffState,
    PersistentPtyHandoffCoordinator,
    RpcDispatchError,
    RpcErrorCode,
    RpcCallContext,
    parseRpcPath,
    RpcMethodDispatcher,
    EnvPtyError,
    LOCAL_ENV_ID,
    PTY_PROTOCOL_VERSION,
    FIRST_CHUNK_BYTES,
    REMOTE_CHUNK_BYTES,
    PathPlatform,
    parseEnvPath,
    typedEnvPath,
    formatEnvPath,
    formatEnvResource,
    isHomePath,
    ResolvePrefixedOptions,
    resolvePrefixedPath,
    escapeLocalPath,
    FileType,
    ReadRange,
    StreamOptions,
    planReadAheadChunks,
    parseExecStatInfo,
    parseExecFindList,
    validateSpawnToFileCommand,
    FailureTag,
    isTransientLinkFailure,
    MemoryFsDriver,
    EnvironmentKind,
    EnvironmentDescriptor,
    resolveWorkingDirectory,
    formatPersistentPtyId,
    parsePersistentPtyId,
    encodeDaemonFrame,
    DaemonFrameDecoder,
    encodeBinaryOutputFrame,
    decodeBinaryOutputFrame,
    ProcessMode,
    ProcessLifecycleStatus,
    PtyRole,
    ProcessSignal,
    DaemonErrorKind,
    isRetryablePipeError,
    PersistentPtyService,
    InstanceState,
    InstanceSelector,
    WORKSPACE_TABLE_DDL,
    WorkspaceState,
    WorkspaceProviderRegistry,
} from "../../packages/@cap/pty-ws/src/index.cp";

fn containsSubstr(haystack: []const u8, needle: []const u8): bool {
    return std.mem.indexOf(u8, haystack, needle) != null;
}

fn rpcEchoHandler(
    alloc: std.mem.Allocator,
    ctx: RpcCallContext,
    input_json: []const u8,
    out_json: *OwnedBytes,
): RpcErrorCode {
    * = alloc;
    if (input_json.len == 0) return RpcErrorCode.InvalidParams;
    out_json.appendFmt(
        "{{\"tenant\":\"{s}\",\"echo\":{s}}}",
        .{ ctx.tenant_id, input_json },
    ) catch return RpcErrorCode.InternalError;
    return RpcErrorCode.Ok;
}

fn rpcEmptyOkHandler(
    alloc: std.mem.Allocator,
    ctx: RpcCallContext,
    input_json: []const u8,
    out_json: *OwnedBytes,
): RpcErrorCode {
    * = alloc;
    * = ctx;
    * = input_json;
    * = out_json;
    return RpcErrorCode.Ok;
}

fn rpcFailInternalHandler(
    alloc: std.mem.Allocator,
    ctx: RpcCallContext,
    input_json: []const u8,
    out_json: *OwnedBytes,
): RpcErrorCode {
    * = alloc;
    * = ctx;
    * = input_json;
    * = out_json;
    return RpcErrorCode.InternalError;
}

fn main() {
    // --- Part 1: RFC 6455 WebSocket PTY, Stream Multiplexer, Handoff & RPC ---

    test("1. pty-ws: RFC 6455 Sec-WebSocket-Accept derivation & HTTP 101 handshake", () => {
        let gpa = std.heap.DebugAllocator(.{}){};
        {
            const alloc = gpa.allocator();
            // Official RFC 6455 §1.3 test vector
            let accept_buf: [WS_ACCEPT_KEY_LEN]u8 = [0; WS_ACCEPT_KEY_LEN];
            const accept = PtyWsProtocol.deriveAcceptKey("dGhlIHNhbXBsZSBub25jZQ==", &accept_buf) catch unreachable;
            expect_eq(std.mem.eql(u8, accept, "s3pPLMBiTxaQ9kYGzzhZRbK+xOo="), true);

            let owned_accept = PtyWsProtocol.deriveAcceptKeyOwned(alloc, "dGhlIHNhbXBsZSBub25jZQ==") catch unreachable;
            defer owned_accept.deinit();
            expect_eq(std.mem.eql(u8, owned_accept.asSlice(), "s3pPLMBiTxaQ9kYGzzhZRbK+xOo="), true);

            let resp = PtyWsProtocol.buildHandshakeResponse(alloc, WsHandshakeRequest {
                sec_websocket_key: "dGhlIHNhbXBsZSBub25jZQ==",
                sec_websocket_version: "13",
                upgrade: "WebSocket",
                connection: "keep-alive, Upgrade",
                sec_websocket_protocol: "opencode.pty.v1",
            }) catch unreachable;
            defer resp.deinit();
            expect_eq(containsSubstr(resp.asSlice(), "HTTP/1.1 101 Switching Protocols\r\n"), true);
            expect_eq(containsSubstr(resp.asSlice(), "Sec-WebSocket-Accept: s3pPLMBiTxaQ9kYGzzhZRbK+xOo=\r\n"), true);
            expect_eq(containsSubstr(resp.asSlice(), "Sec-WebSocket-Protocol: opencode.pty.v1\r\n"), true);

            // Reject invalid version & empty key
            let bad_ver = false;
            * = PtyWsProtocol.buildHandshakeResponse(alloc, WsHandshakeRequest {
                sec_websocket_key: "dGhlIHNhbXBsZSBub25jZQ==",
                sec_websocket_version: "12",
                upgrade: "websocket",
                connection: "Upgrade",
            }) catch |e| {
                bad_ver = (e == WsError.InvalidUpgradeRequest);
            };
            expect_eq(bad_ver, true);

            let bad_key = false;
            * = PtyWsProtocol.deriveAcceptKey("", &accept_buf) catch |e| {
                bad_key = (e == WsError.InvalidHandshakeKey);
            };
            expect_eq(bad_key, true);
        }
        expect_eq(gpa.deinit() == .ok, true);
    });

    test("2. pty-ws: RFC 6455 7-bit/16-bit/64-bit frames, masking & control frames", () => {
        let gpa = std.heap.DebugAllocator(.{}){};
        {
            const alloc = gpa.allocator();
            const ws = PtyWsProtocol.init(128 * 1024, false);

            // 7-bit unmasked text frame
            let wire_txt = ws.encodeTextFrame(alloc, "hello pty", null) catch unreachable;
            defer wire_txt.deinit();
            let f_txt = ws.decodeFrame(alloc, wire_txt.asSlice()) catch unreachable;
            defer f_txt.deinit();
            expect_eq(f_txt.fin, true);
            expect_eq(f_txt.opcode == WsOpcode.Text, true);
            expect_eq(f_txt.masked, false);
            expect_eq(f_txt.bytes_consumed, wire_txt.length());
            expect_eq(std.mem.eql(u8, f_txt.payloadSlice(), "hello pty"), true);

            // 7-bit masked binary frame
            const mask: [4]u8 = [0x37, 0xFA, 0x21, 0x3D];
            let wire_bin = ws.encodeBinaryFrame(alloc, "secret-pty-input", mask) catch unreachable;
            defer wire_bin.deinit();
            const ws_strict = PtyWsProtocol.init(128 * 1024, true);
            let f_bin = ws_strict.decodeFrame(alloc, wire_bin.asSlice()) catch unreachable;
            defer f_bin.deinit();
            expect_eq(f_bin.opcode == WsOpcode.Binary, true);
            expect_eq(f_bin.masked, true);
            expect_eq(std.mem.eql(u8, f_bin.payloadSlice(), "secret-pty-input"), true);

            // 16-bit extended payload (300 bytes)
            let p16 = OwnedBytes.init(alloc);
            defer p16.deinit();
            let i: usize = 0;
            while (i < 300) : (i += 1) {
                p16.appendByte((i & 0xFF) as u8) catch unreachable;
            }
            let wire_16 = ws.encodeBinaryFrame(alloc, p16.asSlice(), mask) catch unreachable;
            defer wire_16.deinit();
            expect_eq((wire_16.asSlice()[1] & 0x7F) == 126, true);
            let f16 = ws.decodeFrame(alloc, wire_16.asSlice()) catch unreachable;
            defer f16.deinit();
            expect_eq(f16.payloadSlice().len, 300);
            expect_eq(std.mem.eql(u8, f16.payloadSlice(), p16.asSlice()), true);

            // 64-bit extended payload (70,000 bytes)
            let p64 = OwnedBytes.init(alloc);
            defer p64.deinit();
            let j: usize = 0;
            while (j < 70_000) : (j += 1) {
                p64.appendByte(((j * 7) & 0xFF) as u8) catch unreachable;
            }
            let wire_64 = ws.encodeBinaryFrame(alloc, p64.asSlice(), null) catch unreachable;
            defer wire_64.deinit();
            expect_eq((wire_64.asSlice()[1] & 0x7F) == 127, true);
            let f64 = ws.decodeFrame(alloc, wire_64.asSlice()) catch unreachable;
            defer f64.deinit();
            expect_eq(f64.payloadSlice().len, 70_000);
            expect_eq(std.mem.eql(u8, f64.payloadSlice(), p64.asSlice()), true);

            // Control frames: Ping, Pong, Close (1012 location shut down)
            let w_ping = ws.encodePingFrame(alloc, "hb-1", null) catch unreachable;
            defer w_ping.deinit();
            let f_ping = ws.decodeFrame(alloc, w_ping.asSlice()) catch unreachable;
            defer f_ping.deinit();
            expect_eq(f_ping.opcode == WsOpcode.Ping, true);
            expect_eq(std.mem.eql(u8, f_ping.payloadSlice(), "hb-1"), true);

            let w_pong = ws.encodePongFrame(alloc, "hb-1", null) catch unreachable;
            defer w_pong.deinit();
            let f_pong = ws.decodeFrame(alloc, w_pong.asSlice()) catch unreachable;
            defer f_pong.deinit();
            expect_eq(f_pong.opcode == WsOpcode.Pong, true);

            let w_close = ws.encodeLocationShutdownCloseFrame(alloc) catch unreachable;
            defer w_close.deinit();
            let f_close = ws.decodeFrame(alloc, w_close.asSlice()) catch unreachable;
            defer f_close.deinit();
            expect_eq(f_close.opcode == WsOpcode.Close, true);
            const info = PtyWsProtocol.parseClosePayload(f_close.payloadSlice()) catch unreachable;
            expect_eq(info.code, WS_CLOSE_SERVICE_RESTART);
            expect_eq(std.mem.eql(u8, info.reason, "location shut down"), true);

            // Empty close payload defaults to 1000
            const empty_close = PtyWsProtocol.parseClosePayload("") catch unreachable;
            expect_eq(empty_close.code, WS_CLOSE_NORMAL);
        }
        expect_eq(gpa.deinit() == .ok, true);
    });

    test("3. pty-ws: max frame size guard & RFC 6455 protocol violation checks", () => {
        let gpa = std.heap.DebugAllocator(.{}){};
        {
            const alloc = gpa.allocator();
            const small_ws = PtyWsProtocol.init(16, true);

            // Encode frame exceeding max_frame_bytes
            let too_big_enc = false;
            * = small_ws.encodeTextFrame(alloc, "0123456789abcdef0", null) catch |e| {
                too_big_enc = (e == WsError.FrameTooLarge);
            };
            expect_eq(too_big_enc, true);

            // Decode unmasked frame when require_client_mask == true
            const open_ws = PtyWsProtocol.init(64, false);
            let unmasked = open_ws.encodeTextFrame(alloc, "hi", null) catch unreachable;
            defer unmasked.deinit();
            let proto_err = false;
            * = small_ws.decodeFrame(alloc, unmasked.asSlice()) catch |e| {
                proto_err = (e == WsError.ProtocolViolation);
            };
            expect_eq(proto_err, true);

            // Decode frame exceeding max_frame_bytes
            const mask: [4]u8 = [1, 2, 3, 4];
            let big_masked = open_ws.encodeTextFrame(alloc, "0123456789abcdef0123", mask) catch unreachable;
            defer big_masked.deinit();
            let too_big_dec = false;
            * = small_ws.decodeFrame(alloc, big_masked.asSlice()) catch |e| {
                too_big_dec = (e == WsError.FrameTooLarge);
            };
            expect_eq(too_big_dec, true);

            // Incomplete frame
            let inc = false;
            * = open_ws.decodeFrame(alloc, unmasked.asSlice()[0..2]) catch |e| {
                inc = (e == WsError.IncompleteFrame);
            };
            expect_eq(inc, true);

            // Non-zero RSV bit rejected
            const bad_rsv: [2]u8 = [0xC1, 0x00];
            let rsv_err = false;
            * = open_ws.decodeFrame(alloc, bad_rsv[0..]) catch |e| {
                rsv_err = (e == WsError.ReservedBitsNonZero);
            };
            expect_eq(rsv_err, true);

            // Fragmented control frame rejected
            let frag_ctrl = false;
            * = open_ws.encodeFrame(alloc, WsOpcode.Ping, "x", false, null) catch |e| {
                frag_ctrl = (e == WsError.ControlFrameFragmented);
            };
            expect_eq(frag_ctrl, true);
        }
        expect_eq(gpa.deinit() == .ok, true);
    });

    test("4. pty-mux: all 7 message kinds, seq ordering, backpressure drops & keepalive", () => {
        let gpa = std.heap.DebugAllocator(.{}){};
        {
            const alloc = gpa.allocator();
            const t0: i64 = 1_766_710_000_000;
            let mux = PtyStreamMultiplexer.init(alloc, 7, 4096, 1024, 30_000, t0);
            defer mux.deinit();

            const s1 = mux.enqueueStdin("ls -la\n", t0 + 1) catch unreachable;
            const s2 = mux.enqueueStdout("README.md\n", t0 + 2) catch unreachable;
            const s3 = mux.enqueueResize(120, 40, t0 + 3) catch unreachable;
            const s4 = mux.enqueuePing("p1", t0 + 4) catch unreachable;
            const s5 = mux.enqueuePong("p1", t0 + 5) catch unreachable;
            const s6 = mux.enqueueHandoff("ticket_abc", 1000, true, t0 + 6) catch unreachable;
            const s7 = mux.enqueueExit(-15, "terminated", t0 + 7) catch unreachable;
            expect_eq(s1, 1);
            expect_eq(s7, 7);
            expect_eq(mux.stats.queued_frames, 7);

            // Queue is full (max_queue_frames = 7) -> next enqueue drops with backpressure accounting
            let dropped = false;
            * = mux.enqueueStdout("overflow-data", t0 + 8) catch |e| {
                dropped = (e == PtyMuxError.BackpressureDropped);
            };
            expect_eq(dropped, true);
            expect_eq(mux.stats.dropped_frames, 1);
            expect_eq(mux.stats.dropped_bytes, 24 + 13);

            // Drain and decode all 7 frames in strict FIFO order
            const expected_kinds: [7]PtyMsgKind = [
                PtyMsgKind.Stdin,
                PtyMsgKind.Stdout,
                PtyMsgKind.Resize,
                PtyMsgKind.Ping,
                PtyMsgKind.Pong,
                PtyMsgKind.Handoff,
                PtyMsgKind.Exit,
            ];
            let idx: usize = 0;
            while (idx < 7) : (idx += 1) {
                let raw = mux.dequeueFrame() orelse unreachable;
                defer raw.deinit();
                let msg = PtyStreamMultiplexer.decodeRaw(alloc, raw.asSlice(), 1024) catch unreachable;
                defer msg.deinit();
                expect_eq(msg.kind == expected_kinds[idx], true);
                expect_eq(msg.seq, (idx + 1) as u64);
                if (idx == 0) expect_eq(std.mem.eql(u8, msg.payloadSlice(), "ls -la\n"), true);
                if (idx == 2) {
                    expect_eq(msg.cols, 120);
                    expect_eq(msg.rows, 40);
                }
                if (idx == 5) {
                    expect_eq(msg.timeout_ms, 1000);
                    expect_eq(msg.prepared_scripts, true);
                    expect_eq(std.mem.eql(u8, msg.payloadSlice(), "ticket_abc"), true);
                }
                if (idx == 6) {
                    expect_eq(msg.exit_code, -15);
                    expect_eq(std.mem.eql(u8, msg.payloadSlice(), "terminated"), true);
                }
            }
            expect_eq(mux.stats.queued_frames, 0);
            expect_eq(mux.stats.queued_bytes, 0);
            expect_eq(mux.stats.dequeued_frames, 7);

            // Keepalive cadence check + WS binary frame wrapping
            expect_eq(mux.emitKeepaliveIfDue(t0 + 10_000) catch unreachable, false);
            expect_eq(mux.emitKeepaliveIfDue(t0 + 35_000) catch unreachable, true);
            let ka_raw = mux.dequeueFrame() orelse unreachable;
            defer ka_raw.deinit();

            const ws = PtyWsProtocol.init(64 * 1024, false);
            let ws_bin = PtyStreamMultiplexer.wrapAsWsBinaryFrame(alloc, &ws, ka_raw.asSlice()) catch unreachable;
            defer ws_bin.deinit();
            let ws_dec = ws.decodeFrame(alloc, ws_bin.asSlice()) catch unreachable;
            defer ws_dec.deinit();
            let ka_msg = PtyStreamMultiplexer.decodeRaw(alloc, ws_dec.payloadSlice(), 1024) catch unreachable;
            defer ka_msg.deinit();
            expect_eq(ka_msg.kind == PtyMsgKind.Ping, true);
            expect_eq(ka_msg.seq, 8);
            expect_eq(std.mem.eql(u8, ka_msg.payloadSlice(), "ka"), true);
        }
        expect_eq(gpa.deinit() == .ok, true);
    });

    test("5. pty-handoff: single-flight TTL cache, 1s script timeout budget & rollback", () => {
        let gpa = std.heap.DebugAllocator(.{}){};
        {
            const alloc = gpa.allocator();
            const t0: i64 = 1_766_710_000_000;
            let coord = PersistentPtyHandoffCoordinator.init(alloc, 10_000);
            defer coord.deinit();

            // Without scripts -> uncapped timeout
            expect_eq(coord.beginHandoff(t0, false), true);
            expect_eq(coord.effectiveTimeoutMs() == null, true);
            coord.completeHandoff("daemon-ticket-1", t0 + 2_500) catch unreachable;
            expect_eq(coord.state == HandoffState.Completed, true);
            expect_eq(std.mem.eql(u8, coord.cachedTicketSlice(), "daemon-ticket-1"), true);

            // Retry within TTL hits cache without starting a second handoff
            expect_eq(coord.beginHandoff(t0 + 5_000, true), false);
            expect_eq(coord.cache_hits, 1);
            expect_eq(coord.handoff_runs, 1);

            // After TTL expires, new handoff with prepared scripts enforces 1s budget
            expect_eq(coord.beginHandoff(t0 + 15_000, true), true);
            expect_eq(coord.effectiveTimeoutMs().?, 1_000);
            let timed_out = false;
            coord.completeHandoff("daemon-ticket-2", t0 + 16_500) catch |e| {
                timed_out = (e == PtyMuxError.HandoffTimedOut);
            };
            expect_eq(timed_out, true);
            expect_eq(coord.signal_active, false);
            expect_eq(coord.discarded_runs, 1);
            expect_eq(coord.cachedTicketSlice().len, 0);
        }
        expect_eq(gpa.deinit() == .ok, true);
    });

    test("6. rpc-dispatcher: /api/rpc/:rpcID/:method routing, error mapping & per-method counters", () => {
        let gpa = std.heap.DebugAllocator(.{}){};
        {
            const alloc = gpa.allocator();

            // Route parser checks
            const p1 = parseRpcPath("/api/rpc/session/echo?trace=1") catch unreachable;
            expect_eq(std.mem.eql(u8, p1.rpc_id, "session"), true);
            expect_eq(std.mem.eql(u8, p1.method, "echo"), true);

            let bad_route = false;
            * = parseRpcPath("/api/rpc/onlyone") catch |e| {
                bad_route = (e == RpcDispatchError.InvalidRoutePath);
            };
            expect_eq(bad_route, true);

            let disp = RpcMethodDispatcher.init(alloc);
            defer disp.deinit();

            disp.registerMethod("session", "echo", rpcEchoHandler, true) catch unreachable;
            disp.registerMethod("session", "ping", rpcEmptyOkHandler, false) catch unreachable;
            disp.registerMethod("session", "boom", rpcFailInternalHandler, false) catch unreachable;
            expect_eq(disp.methodCount(), 3);

            // Duplicate registration rejected
            let dup = false;
            disp.registerMethod("session", "echo", rpcEchoHandler, true) catch |e| {
                dup = (e == RpcDispatchError.MethodAlreadyRegistered);
            };
            expect_eq(dup, true);

            // 1. Authorized OK call
            let r_ok = disp.dispatchPath("/api/rpc/session/echo", "alice", true, 101, "{\"x\":42}") catch unreachable;
            defer r_ok.deinit();
            expect_eq(r_ok.ok, true);
            expect_eq(r_ok.http_status, 200);
            expect_eq(containsSubstr(r_ok.bodySlice(), "\"tenant\":\"alice\""), true);
            expect_eq(containsSubstr(r_ok.bodySlice(), "\"echo\":{\"x\":42}"), true);

            // 2. Unauthorized call -> -32001 / HTTP 401
            let r_unauth = disp.dispatchPath("/api/rpc/session/echo", "alice", false, 102, "{\"x\":1}") catch unreachable;
            defer r_unauth.deinit();
            expect_eq(r_unauth.ok, false);
            expect_eq(r_unauth.error_code == RpcErrorCode.Unauthorized, true);
            expect_eq(r_unauth.http_status, 401);
            expect_eq(r_unauth.json_rpc_code, -32001);
            expect_eq(containsSubstr(r_unauth.bodySlice(), "\"rpc.unauthorized\""), true);

            // 3. InvalidParams -> -32602 / HTTP 400
            let r_inv = disp.dispatchPath("/api/rpc/session/echo", "alice", true, 103, "") catch unreachable;
            defer r_inv.deinit();
            expect_eq(r_inv.error_code == RpcErrorCode.InvalidParams, true);
            expect_eq(r_inv.http_status, 400);
            expect_eq(r_inv.json_rpc_code, -32602);
            expect_eq(containsSubstr(r_inv.bodySlice(), "\"rpc.invalid_params\""), true);

            // 4. MethodNotFound -> -32601 / HTTP 404
            let r_nf = disp.dispatchPath("/api/rpc/session/missing", "alice", true, 104, "{}") catch unreachable;
            defer r_nf.deinit();
            expect_eq(r_nf.error_code == RpcErrorCode.MethodNotFound, true);
            expect_eq(r_nf.http_status, 404);
            expect_eq(r_nf.json_rpc_code, -32601);

            // 5. InternalError -> -32603 / HTTP 500
            let r_err = disp.dispatchPath("/api/rpc/session/boom", "alice", true, 105, "{}") catch unreachable;
            defer r_err.deinit();
            expect_eq(r_err.error_code == RpcErrorCode.InternalError, true);
            expect_eq(r_err.http_status, 500);
            expect_eq(r_err.json_rpc_code, -32603);

            // 6. Empty output handler returns {"jsonrpc":"2.0","id":106,"output":{}}
            let r_empty = disp.dispatchPath("/api/rpc/session/ping", "alice", false, 106, "") catch unreachable;
            defer r_empty.deinit();
            expect_eq(r_empty.ok, true);
            expect_eq(containsSubstr(r_empty.bodySlice(), "\"output\":{}"), true);

            // Verify per-method and global counters
            const echo_stats = disp.getMethodStats("session", "echo") orelse unreachable;
            expect_eq(echo_stats.invocations, 3);
            expect_eq(echo_stats.successes, 1);
            expect_eq(echo_stats.errors, 2);
            expect_eq(echo_stats.last_error == RpcErrorCode.InvalidParams, true);

            expect_eq(disp.total_calls, 6);
            expect_eq(disp.total_successes, 2);
            expect_eq(disp.total_errors, 4);
            expect_eq(disp.unknown_method_calls, 1);
            expect_eq(disp.unauthorized_calls, 1);

            expect_eq(disp.unregisterMethod("session", "boom"), true);
            expect_eq(disp.methodCount(), 2);
        }
        expect_eq(gpa.deinit() == .ok, true);
    });

    // --- Part 2: EnvironmentPath, MemoryFsDriver (Symlink Loop Guard), Persistent PTY v9 & Workspace ---

    test("1. EnvironmentPath: parse, typed errors, resource formatting, tilde & Windows UNC rules", () => {
        let gpa = std.heap.DebugAllocator(.{}){};
        {
            const alloc = gpa.allocator();

            // Valid environment paths
            const p_local = parseEnvPath("local:/etc/hosts", false).?;
            expect_eq(std.mem.eql(u8, p_local.envSlice(), "local"), true);
            expect_eq(std.mem.eql(u8, p_local.pathSlice(), "/etc/hosts"), true);

            const p_wrk = parseEnvPath("wrk_abc123:/workspace/app", false).?;
            expect_eq(std.mem.eql(u8, p_wrk.envSlice(), "wrk_abc123"), true);
            expect_eq(std.mem.eql(u8, p_wrk.pathSlice(), "/workspace/app"), true);

            const p_win = parseEnvPath("winbox:C:\\Users\\dev", false).?;
            expect_eq(std.mem.eql(u8, p_win.envSlice(), "winbox"), true);
            expect_eq(std.mem.eql(u8, p_win.pathSlice(), "C:\\Users\\dev"), true);

            // Bare Windows drive and URLs are not environment paths
            expect_eq(parseEnvPath("C:\\Windows\\System32", true) == null, true);
            expect_eq(parseEnvPath("https://code.capdux.app", false) == null, true);

            // typedEnvPath: rejects uppercase machine typo and non-rooted known env
            let got_typo = false;
            * = typedEnvPath("GPU:/work/model", false, false) catch |e| {
                if (e == EnvPtyError.MachineNotFound) got_typo = true;
            };
            expect_eq(got_typo, true);

            let got_non_abs = false;
            * = typedEnvPath("local:relative/file.txt", true, false) catch |e| {
                if (e == EnvPtyError.NotAbsolute) got_non_abs = true;
            };
            expect_eq(got_non_abs, true);

            // formatEnvPath & formatEnvResource
            let fmt1 = formatEnvPath(alloc, "gpu", "/work/a") catch unreachable;
            defer fmt1.deinit();
            expect_eq(std.mem.eql(u8, fmt1.asSlice(), "gpu:/work/a"), true);

            let res_win_drive = formatEnvResource(alloc, "winbox", "C:\\proj\\src", PathPlatform.Windows) catch unreachable;
            defer res_win_drive.deinit();
            expect_eq(std.mem.eql(u8, res_win_drive.asSlice(), "winbox:C:/proj/src"), true);

            let res_win_unc = formatEnvResource(alloc, "winbox", "\\\\srv\\share\\f", PathPlatform.Windows) catch unreachable;
            defer res_win_unc.deinit();
            expect_eq(std.mem.eql(u8, res_win_unc.asSlice(), "winbox:\\\\srv\\share\\f"), true);

            // isHomePath & resolvePrefixedPath
            expect_eq(isHomePath("~/code", PathPlatform.Posix), true);
            expect_eq(isHomePath("~\\code", PathPlatform.Windows), true);
            expect_eq(isHomePath("~\\code", PathPlatform.Posix), false);

            let home_resolved = resolvePrefixedPath(alloc, "~/src/../app", ResolvePrefixedOptions {
                platform: PathPlatform.Posix,
                home: "/home/alice",
                require_absolute: true,
            }) catch unreachable;
            defer home_resolved.deinit();
            expect_eq(std.mem.eql(u8, home_resolved.asSlice(), "/home/alice/app"), true);

            let got_unc_err = false;
            const unc_res = resolvePrefixedPath(alloc, "\\\\server\\share", ResolvePrefixedOptions {
                platform: PathPlatform.Windows,
                reject_windows_share: true,
            }) catch |e| blk: {
                if (e == EnvPtyError.WindowsShareNotAllowed) got_unc_err = true;
                break :blk OwnedBytes.init(alloc);
            };
            expect_eq(unc_res.asSlice().len, 0);
            expect_eq(got_unc_err, true);

            let got_bare_drive = false;
            const bare_res = resolvePrefixedPath(alloc, "C:sub\\file", ResolvePrefixedOptions {
                platform: PathPlatform.Windows,
                require_absolute: false,
            }) catch |e| blk: {
                if (e == EnvPtyError.NotAbsolute) got_bare_drive = true;
                break :blk OwnedBytes.init(alloc);
            };
            expect_eq(bare_res.asSlice().len, 0);
            expect_eq(got_bare_drive, true);

            // escapeLocalPath
            let esc1 = escapeLocalPath(alloc, "local:/tmp", true, false) catch unreachable;
            defer esc1.deinit();
            expect_eq(std.mem.eql(u8, esc1.asSlice(), "./local:/tmp"), true);

            let esc2 = escapeLocalPath(alloc, "gpu:/tmp", true, false) catch unreachable;
            defer esc2.deinit();
            expect_eq(std.mem.eql(u8, esc2.asSlice(), "gpu:/tmp"), true);
        }
        expect_eq(gpa.deinit() == .ok, true);
    });

    test("2. EnvironmentFiles, ExecDefaults & Driver transient link classification", () => {
        let gpa = std.heap.DebugAllocator(.{}){};
        {
            const alloc = gpa.allocator();

            // Progressive readAhead plan: 256KiB -> 512KiB -> 1024KiB -> remaining
            let plan = planReadAheadChunks(
                alloc,
                StreamOptions { offset: 0, has_bytes_to_read: true, bytes_to_read: 2 * 1024 * 1024 },
                16 * 1024 * 1024,
                REMOTE_CHUNK_BYTES,
            ) catch unreachable;
            defer plan.deinit();
            expect_eq(plan.length(), 4);
            expect_eq(plan.get(0).?.length, FIRST_CHUNK_BYTES);
            expect_eq(plan.get(1).?.length, 512 * 1024);
            expect_eq(plan.get(2).?.length, 1024 * 1024);
            expect_eq(plan.get(3).?.length, 256 * 1024);

            // parseExecStatInfo
            const st = parseExecStatInfo("regular file\t4096\t1700000100\n") catch unreachable;
            expect_eq(st.file_type, FileType.File);
            expect_eq(st.size, 4096);
            expect_eq(st.mtime_ms, 1700000100000);

            // parseExecFindList
            const raw_find = "f\x00main.cp\x00d\x00src\x00l\x00link\x00";
            let entries = parseExecFindList(alloc, raw_find) catch unreachable;
            defer entries.deinit();
            expect_eq(entries.length(), 3);
            expect_eq(entries.get(0).?.file_type, FileType.File);
            expect_eq(std.mem.eql(u8, entries.atMut(0).?.nameSlice(), "main.cp"), true);
            expect_eq(entries.get(1).?.file_type, FileType.Directory);
            expect_eq(entries.get(2).?.file_type, FileType.Symlink);

            // validateSpawnToFileCommand rejects leading dash
            let got_dash_err = false;
            validateSpawnToFileCommand("-rf") catch |e| {
                if (e == EnvPtyError.InvalidArgument) got_dash_err = true;
            };
            expect_eq(got_dash_err, true);
            validateSpawnToFileCommand("rg") catch unreachable;

            // isTransientLinkFailure
            expect_eq(isTransientLinkFailure(FailureTag.LinkClosed, false, FailureTag.None, false), true);
            expect_eq(isTransientLinkFailure(FailureTag.EnvFailed, true, FailureTag.None, false), true);
            expect_eq(isTransientLinkFailure(FailureTag.EnvFailed, false, FailureTag.None, false), false);
            expect_eq(isTransientLinkFailure(FailureTag.WorkspaceDriverError, false, FailureTag.LinkClosed, false), true);
        }
        expect_eq(gpa.deinit() == .ok, true);
    });

    test("3. MemoryFsDriver: files, ranges, lstat vs follow-symlink, cycles, move & remove", () => {
        let gpa = std.heap.DebugAllocator(.{}){};
        {
            const alloc = gpa.allocator();
            let fs = MemoryFsDriver.init(alloc) catch unreachable;
            defer fs.deinit();
            fs.setClock(1700000500000);

            fs.write("/work/src/hello.txt", "hello world") catch unreachable;
            fs.append("/work/src/hello.txt", "!") catch unreachable;

            let full = fs.read("/work/src/hello.txt", null) catch unreachable;
            defer full.deinit();
            expect_eq(std.mem.eql(u8, full.asSlice(), "hello world!"), true);

            let ranged = fs.read("/work/src/hello.txt", ReadRange { offset: 6, length: 5 }) catch unreachable;
            defer ranged.deinit();
            expect_eq(std.mem.eql(u8, ranged.asSlice(), "world"), true);

            // Symlink: stat reports Symlink, typeFollowing & read follow target
            fs.symlink("hello.txt", "/work/src/link.txt") catch unreachable;
            const st_link = fs.stat("/work/src/link.txt") catch unreachable;
            expect_eq(st_link.file_type, FileType.Symlink);
            expect_eq(fs.typeFollowing("/work/src/link.txt") catch unreachable, FileType.File);
            expect_eq(fs.exists("/work/src/link.txt"), true);

            // Dangling symlink does not exist when followed
            fs.symlink("missing.txt", "/work/src/dangling") catch unreachable;
            expect_eq(fs.exists("/work/src/dangling"), false);

            // Symlink cycle terminates cleanly as NotFound
            fs.symlink("/work/src/loop_b", "/work/src/loop_a") catch unreachable;
            fs.symlink("/work/src/loop_a", "/work/src/loop_b") catch unreachable;
            expect_eq(fs.exists("/work/src/loop_a"), false);

            // List directory
            let listed = fs.list("/work/src") catch unreachable;
            defer listed.deinit();
            expect_eq(listed.length(), 5);

            // Move directory & reject moving directory into itself
            fs.mkdir("/work/dst") catch unreachable;
            fs.movePath("/work/src/hello.txt", "/work/dst") catch unreachable;
            expect_eq(fs.exists("/work/dst/hello.txt"), true);
            expect_eq(fs.exists("/work/src/hello.txt"), false);

            let got_self_move = false;
            fs.movePath("/work", "/work/dst/sub") catch |e| {
                if (e == EnvPtyError.Failed) got_self_move = true;
            };
            expect_eq(got_self_move, true);

            // Remove subtree
            fs.remove("/work/dst") catch unreachable;
            expect_eq(fs.exists("/work/dst"), false);
        }
        expect_eq(gpa.deinit() == .ok, true);
    });

    test("4. EnvironmentDescriptor & CurrentWorkingDirectory resolution", () => {
        const local_env = EnvironmentDescriptor.makeLocal("/home/dev", false, false);
        expect_eq(local_env.kind, EnvironmentKind.Local);
        expect_eq(local_env.local, true);
        expect_eq(local_env.available, true);
        expect_eq(std.mem.eql(u8, local_env.idSlice(), LOCAL_ENV_ID), true);
        expect_eq(std.mem.eql(u8, local_env.rgSlice(), "rg"), true);

        const bare_env = EnvironmentDescriptor.makeBare();
        expect_eq(bare_env.local, false);
        expect_eq(bare_env.available, false);

        const wrk_env = EnvironmentDescriptor.makeWorkspace("wrk_99", "");
        expect_eq(wrk_env.kind, EnvironmentKind.Workspace);
        expect_eq(std.mem.eql(u8, wrk_env.shellSlice(), "sh"), true);

        const unavail = EnvironmentDescriptor.makeUnavailable("gpu");
        expect_eq(unavail.available, false);

        expect_eq(std.mem.eql(u8, resolveWorkingDirectory("/session/dir", "/loc/dir"), "/session/dir"), true);
        expect_eq(std.mem.eql(u8, resolveWorkingDirectory(null, "/loc/dir"), "/loc/dir"), true);
    });

    test("5. PersistentPty Wire Frame Codec & Binary Output Frame", () => {
        let gpa = std.heap.DebugAllocator(.{}){};
        {
            const alloc = gpa.allocator();

            // ID formatting and parsing
            let id_buf: [64]u8 = [0; 64];
            const id_str = formatPersistentPtyId(42, id_buf[0..]);
            expect_eq(std.mem.eql(u8, id_str, "pty_persistent_42"), true);
            expect_eq(parsePersistentPtyId(id_str).?, 42);
            expect_eq(parsePersistentPtyId("pty_persistent_0") == null, true);
            expect_eq(parsePersistentPtyId("invalid_1") == null, true);

            // Length-prefixed frame encode + streaming chunked decode
            let f1 = encodeDaemonFrame(alloc, "{\"op\":\"ping\"}") catch unreachable;
            defer f1.deinit();
            let f2 = encodeDaemonFrame(alloc, "{\"type\":\"ok\"}") catch unreachable;
            defer f2.deinit();

            let frame_dec = DaemonFrameDecoder.init(alloc);
            defer frame_dec.deinit();

            // Feed partial bytes across frames
            frame_dec.feed(f1.asSlice()[0..6]) catch unreachable;
            expect_eq((frame_dec.nextFrame() catch unreachable) == null, true);
            frame_dec.feed(f1.asSlice()[6..]) catch unreachable;
            frame_dec.feed(f2.asSlice()) catch unreachable;

            let out1 = (frame_dec.nextFrame() catch unreachable).?;
            defer out1.deinit();
            expect_eq(std.mem.eql(u8, out1.asSlice(), "{\"op\":\"ping\"}"), true);

            let out2 = (frame_dec.nextFrame() catch unreachable).?;
            defer out2.deinit();
            expect_eq(std.mem.eql(u8, out2.asSlice(), "{\"type\":\"ok\"}"), true);
            frame_dec.checkEof() catch unreachable;

            // Binary output frame encode/decode
            let bin = encodeBinaryOutputFrame(alloc, 100, 105, "hello") catch unreachable;
            defer bin.deinit();
            let parsed_bin = decodeBinaryOutputFrame(alloc, bin.asSlice()) catch unreachable;
            defer parsed_bin.deinit();
            expect_eq(parsed_bin.start, 100);
            expect_eq(parsed_bin.end, 105);
            expect_eq(std.mem.eql(u8, parsed_bin.data.asSlice(), "hello"), true);

            // Pipe retry classification
            expect_eq(isRetryablePipeError(DaemonErrorKind.Connect), true);
            expect_eq(isRetryablePipeError(DaemonErrorKind.Spawn), true);
            expect_eq(isRetryablePipeError(DaemonErrorKind.Request), false);
            expect_eq(isRetryablePipeError(DaemonErrorKind.Response), false);
        }
        expect_eq(gpa.deinit() == .ok, true);
    });

    test("6. PersistentPtyService: protocol v9, handoff, controller/observer attach & session cleanup", () => {
        let gpa = std.heap.DebugAllocator(.{}){};
        {
            const alloc = gpa.allocator();
            let svc = PersistentPtyService.init(alloc, "/var/run/capcode/pty");
            defer svc.deinit();

            // Protocol mismatch rejected
            let got_bad_proto = false;
            svc.registerDaemon("inst-1", 1234, 8, "/tmp/pty.sock") catch |e| {
                if (e == EnvPtyError.ProtocolMismatch) got_bad_proto = true;
            };
            expect_eq(got_bad_proto, true);
            svc.registerDaemon("inst-1", 1234, PTY_PROTOCOL_VERSION, "/tmp/pty.sock") catch unreachable;

            // Handoff preparation & adoption
            const ticket = svc.prepareHandoff("tkt-abc", 2000) catch unreachable;
            expect_eq(svc.handoffPrepared(1500), true);
            expect_eq(svc.handoffPrepared(2500), false);
            svc.adoptHandoff(ticket, 1500) catch unreachable;
            let got_exp = false;
            svc.adoptHandoff(ticket, 2500) catch |e| {
                if (e == EnvPtyError.HandoffExpired) got_exp = true;
            };
            expect_eq(got_exp, true);

            // Create PTY (reject relative cwd)
            let got_bad_cwd = false;
            * = svc.createPty("sess-1", "bash", "relative/dir", "term1", 80, 24, 1000) catch |e| {
                if (e == EnvPtyError.InvalidCwd) got_bad_cwd = true;
            };
            expect_eq(got_bad_cwd, true);

            const id1 = svc.createPty("sess-1", "bash", "/workspace", "term1", 100, 30, 1000) catch unreachable;
            let pty_str_buf: [64]u8 = [0; 64];
            const pty_str = formatPersistentPtyId(id1, pty_str_buf[0..]);

            // Observer attach does NOT select current terminal for session
            const obs_att = svc.attach(pty_str, "att-obs", PtyRole.Observer, 0, false) catch unreachable;
            expect_eq(obs_att.role, PtyRole.Observer);
            expect_eq((svc.readCurrentForSession("sess-1", null) catch unreachable) == null, true);

            // Controller attach + input + resize + rename
            const ctrl_att = svc.attach(pty_str, "att-ctrl", PtyRole.Controller, 0, true) catch unreachable;
            expect_eq(ctrl_att.generation, 2);
            svc.writeInput(pty_str, "att-ctrl", "ls -la\n") catch unreachable;
            svc.resize(pty_str, 120, 40) catch unreachable;
            svc.rename(pty_str, "Build Shell") catch unreachable;

            const screen = (svc.readCurrentForSession("sess-1", 20) catch unreachable).?;
            expect_eq(std.mem.eql(u8, screen, "ls -la\n"), true);

            // Invalid lines count rejected
            let got_bad_lines = false;
            * = svc.readCurrentForSession("sess-1", 0) catch |e| {
                if (e == EnvPtyError.InvalidArgument) got_bad_lines = true;
            };
            expect_eq(got_bad_lines, true);

            // Session cleanup removes all PTYs for that session
            * = svc.createPty("sess-1", "sh", "/workspace", "term2", 80, 24, 1001) catch unreachable;
            expect_eq(svc.countByMode(ProcessMode.Pty), 2);
            const removed_count = svc.removeSessionPtys("sess-1") catch unreachable;
            expect_eq(removed_count, 2);
            expect_eq(svc.countByMode(ProcessMode.Pty), 0);
        }
        expect_eq(gpa.deinit() == .ok, true);
    });

    test("7. PersistentPtyService: background pipe lifecycle & daemon shutdown", () => {
        let gpa = std.heap.DebugAllocator(.{}){};
        {
            const alloc = gpa.allocator();
            let svc = PersistentPtyService.init(alloc, "/var/run/capcode/pty");
            defer svc.deinit();

            const pid = svc.createPipe(
                "cap",
                "/workspace",
                "sess-pipe",
                "/tmp/out.log",
                "{\"step\":\"build\"}",
                1000,
            ) catch unreachable;
            expect_eq(svc.countByMode(ProcessMode.Pipe), 1);

            svc.signalPipe(pid, ProcessSignal.SigTerm) catch unreachable;
            svc.setPipeMetadata(pid, "{\"step\":\"done\"}") catch unreachable;
            svc.markPipeExited(pid, 0, 1024, 42, 1500) catch unreachable;
            svc.terminatePipe(pid) catch unreachable;
            expect_eq(svc.countByMode(ProcessMode.Pipe), 0);

            * = svc.createPipe("rg", "/workspace", "sess-pipe", "/tmp/rg.log", "{}", 1600) catch unreachable;
            svc.shutdown();
            expect_eq(svc.countByMode(ProcessMode.Pipe), 0);
            expect_eq(svc.handoffPrepared(1700), false);
        }
        expect_eq(gpa.deinit() == .ok, true);
    });

    test("8. InstanceSelector & WorkspaceProviderRegistry: caching, idempotency, suspend/wake & SQL DDL", () => {
        let gpa = std.heap.DebugAllocator(.{}){};
        {
            const alloc = gpa.allocator();

            // InstanceSelector
            let selector = InstanceSelector.init(alloc);
            defer selector.deinit();

            const e1 = selector.provide("sess-A", "wrk_alpha", "wrk_alpha", 1000) catch unreachable;
            expect_eq(e1.state, InstanceState.Booting);
            expect_eq(selector.isLive("sess-A"), true);
            expect_eq(selector.liveCount(), 1);

            selector.markLive("sess-A") catch unreachable;
            const e2 = selector.provide("sess-A", "wrk_alpha", "wrk_alpha", 2000) catch unreachable;
            expect_eq(e2.state, InstanceState.Live);
            expect_eq(e2.reuse_count, 1);

            expect_eq(selector.dispose("sess-A"), true);
            expect_eq(selector.isLive("sess-A"), false);
            expect_eq(selector.liveCount(), 0);

            // WorkspaceProviderRegistry
            let reg = WorkspaceProviderRegistry.init(alloc);
            defer reg.deinit();

            expect_eq(std.mem.indexOf(u8, WORKSPACE_TABLE_DDL, "CREATE TABLE IF NOT EXISTS workspace") != null, true);

            let got_missing_prov = false;
            * = reg.getProvider("capdux-container") catch |e| {
                if (e == EnvPtyError.ProviderNotFound) got_missing_prov = true;
            };
            expect_eq(got_missing_prov, true);

            reg.registerProvider("capdux-container", "bash", PathPlatform.Posix, true) catch unreachable;
            const pcfg = reg.getProvider("capdux-container") catch unreachable;
            expect_eq(pcfg.exposes_seed, false);
            expect_eq(std.mem.eql(u8, pcfg.defaultShellSlice(), "bash"), true);

            // Idempotent createOrAdopt
            const st1 = reg.createOrAdopt("wrk_alpha", "capdux-container", "{\"cid\":\"c1\"}", 1000) catch unreachable;
            expect_eq(st1, WorkspaceState.Running);
            const st2 = reg.createOrAdopt("wrk_alpha", "capdux-container", "{\"cid\":\"c2\"}", 1100) catch unreachable;
            expect_eq(st2, WorkspaceState.Running);
            expect_eq(reg.count(), 1);

            // Suspend for idle, save binding, wake on connect
            reg.suspendForIdle("wrk_alpha", 2000) catch unreachable;
            expect_eq(reg.getRecord("wrk_alpha").?.state, WorkspaceState.Suspended);

            reg.saveBinding("wrk_alpha", "{\"cid\":\"c1\",\"snap\":2}", 2100) catch unreachable;
            expect_eq(std.mem.eql(u8, reg.getRecord("wrk_alpha").?.bindingSlice(), "{\"cid\":\"c1\",\"snap\":2}"), true);

            const env_desc = reg.connectWorkspace("wrk_alpha", 3000) catch unreachable;
            expect_eq(env_desc.kind, EnvironmentKind.Workspace);
            expect_eq(std.mem.eql(u8, env_desc.shellSlice(), "bash"), true);
            expect_eq(reg.getRecord("wrk_alpha").?.state, WorkspaceState.Running);

            // Idempotent destroy (works even for non-existent workspace)
            reg.destroyWorkspace("wrk_alpha");
            reg.destroyWorkspace("wrk_never_created");
            expect_eq(reg.count(), 0);
        }
        expect_eq(gpa.deinit() == .ok, true);
    });

}
