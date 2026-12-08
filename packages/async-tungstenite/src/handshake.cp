// async-tungstenite/src/handshake.cp
// Async WebSocket client & server opening handshakes (RFC 6455), MidHandshake resumption,
// HeaderCallback / NoCallback, HandshakeFuture, and SkippedHandshakeFuture (reusing cap:ws).

const std = @import("std");
import { Base64 } from "cap:encoding";
import { WsError, ProtocolError, IoError } from "./error.cp";
import { WS_MAGIC_GUID, fillRandomBytes, Role, WebSocketConfig, ClientRequest, ServerResponse, HttpHeaders, HeaderEntry } from "./protocol.cp";

fn containsIgnoreCaseAscii(haystack: []const u8, needle: []const u8): bool {
    if (needle.len == 0) return true;
    if (haystack.len < needle.len) return false;
    let i: usize = 0;
    while (i + needle.len <= haystack.len) : (i += 1) {
        if (std.ascii.eqlIgnoreCase(haystack[i .. i + needle.len], needle)) return true;
    }
    return false;
}

pub fn generateClientKey(dst: []u8): ([]const u8)! {
    if (dst.len < 24) return err.BufferTooSmall;
    let nonce: [16]u8 = undefined;
    fillRandomBytes(nonce[0..]);
    const written = Base64.encode(dst, nonce[0..16]);
    return dst[0..written];
}

pub fn computeAcceptKey(client_key: []const u8, dst: []u8): ([]const u8)! {
    const trimmed = std.mem.trim(u8, client_key, " \t\r");
    if (trimmed.len == 0) return err.InvalidHandshake;
    if (dst.len < 28) return err.BufferTooSmall;
    let combined: [160]u8 = undefined;
    if (trimmed.len + WS_MAGIC_GUID.len > combined.len) return err.InvalidHandshake;
    @memcpy(combined[0..trimmed.len], trimmed);
    @memcpy(combined[trimmed.len .. trimmed.len + WS_MAGIC_GUID.len], WS_MAGIC_GUID);
    let digest: [20]u8 = undefined;
    std.crypto.hash.Sha1.hash(combined[0 .. trimmed.len + WS_MAGIC_GUID.len], &digest, .{});
    const encoded_len = Base64.encode(dst, digest[0..20]);
    return dst[0..encoded_len];
}
import { PollStatus, TaskContext, AllowStd, MemoryTransport } from "./compat.cp";
import { WebSocketCore, WebSocketStream } from "./websocket.cp";

pub enum HandshakeRoleKind: u8 { Client = 0, Server = 1 }
pub enum HandshakePhase: u8 { Init = 0, Writing = 1, Reading = 2, Done = 3, Failed = 4 }

pub struct CallbackDecision {
    accept: bool = true,
    reject_status: u16 = 403,
    reject_reason: []const u8 = "Forbidden",
    extra_headers: std.ArrayList(HeaderEntry) = .empty,

    static fn allow(): CallbackDecision { return CallbackDecision{ accept: true }; }
    static fn reject(status: u16, reason: []const u8): CallbackDecision {
        return CallbackDecision{ accept: false, reject_status: status, reject_reason: reason };
    }
    fn addHeader(*_, alloc: std.mem.Allocator, name: []const u8, value: []const u8): ! {
        _.extra_headers.append(alloc, HeaderEntry{ name: name, value: value })?;
    }
    fn deinit(*_, alloc: std.mem.Allocator) { _.extra_headers.deinit(alloc); }
}

/// Server-side header inspection callback invoked during `acceptHdrAsync`.
pub struct HeaderCallback {
    required_protocol: ([]const u8)? = null,
    extra_header_name: ([]const u8)? = null,
    extra_header_value: ([]const u8)? = null,
    reject_status: u16? = null,
    reject_reason: []const u8 = "Forbidden",

    static fn none(): HeaderCallback { return HeaderCallback{}; }
    static fn withSubprotocol(proto: []const u8): HeaderCallback {
        return HeaderCallback{ required_protocol: proto, extra_header_name: "Sec-WebSocket-Protocol", extra_header_value: proto };
    }
    static fn withExtraHeader(name: []const u8, value: []const u8): HeaderCallback {
        return HeaderCallback{ extra_header_name: name, extra_header_value: value };
    }
    static fn rejecting(status: u16, reason: []const u8): HeaderCallback {
        return HeaderCallback{ reject_status: status, reject_reason: reason };
    }

    fn evaluate(alloc: std.mem.Allocator, req_headers: HttpHeaders): CallbackDecision! {
        if (st := _.reject_status) return CallbackDecision.reject(st, _.reject_reason);
        if (req_proto := _.required_protocol) {
            const client_proto = req_headers.get("Sec-WebSocket-Protocol") ?? "";
            if (std.mem.indexOf(u8, client_proto, req_proto) == null) return CallbackDecision.reject(400, "Unsupported Subprotocol");
        }
        let decision = CallbackDecision.allow();
        if (hn := _.extra_header_name) {
            if (hv := _.extra_header_value) decision.addHeader(alloc, hn, hv)?;
        }
        return decision;
    }
}

pub struct NoCallback {
    static fn instance(): HeaderCallback { return HeaderCallback.none(); }
}

pub struct ClientHandshakeOutput {
    stream: WebSocketStream = undefined,
    response: ServerResponse = ServerResponse{},
}

pub struct ClientHandshakeResult {
    status: PollStatus = .Pending,
    output: ClientHandshakeOutput? = null,
    err_val: WsError? = null,

    static fn pending(): ClientHandshakeResult { return ClientHandshakeResult{ status: .Pending }; }
    static fn readyOk(ws: WebSocketStream, resp: ServerResponse): ClientHandshakeResult {
        return ClientHandshakeResult{ status: .Ready, output: ClientHandshakeOutput{ stream: ws, response: resp }, err_val: null };
    }
    static fn readyErr(e: WsError): ClientHandshakeResult { return ClientHandshakeResult{ status: .Ready, output: null, err_val: e }; }
    fn isPending(): bool { return _.status == .Pending; }
    fn isReady(): bool { return _.status == .Ready; }
}

pub struct ServerHandshakeResult {
    status: PollStatus = .Pending,
    stream: WebSocketStream? = null,
    err_val: WsError? = null,

    static fn pending(): ServerHandshakeResult { return ServerHandshakeResult{ status: .Pending }; }
    static fn readyOk(ws: WebSocketStream): ServerHandshakeResult { return ServerHandshakeResult{ status: .Ready, stream: ws, err_val: null }; }
    static fn readyErr(e: WsError): ServerHandshakeResult { return ServerHandshakeResult{ status: .Ready, stream: null, err_val: e }; }
    fn isPending(): bool { return _.status == .Pending; }
    fn isReady(): bool { return _.status == .Ready; }
}

/// Non-blocking RFC 6455 Client opening handshake state machine.
pub struct ClientHandshake {
    allocator: std.mem.Allocator = undefined,
    stream: AllowStd = undefined,
    config: WebSocketConfig? = null,
    phase: HandshakePhase = .Init,
    client_key: [24]u8 = undefined,
    expected_accept: [28]u8 = undefined,
    write_buf: std.ArrayList(u8) = .empty,
    write_pos: usize = 0,
    read_buf: std.ArrayList(u8) = .empty,

    static fn start(alloc: std.mem.Allocator, stream: AllowStd, request: ClientRequest, config: WebSocketConfig?): ClientHandshake! {
        let hs = ClientHandshake{ allocator: alloc, stream: stream, config: config, phase: .Writing };
        const key_slice = generateClientKey(hs.client_key[0..])?;
        * = computeAcceptKey(key_slice, hs.expected_accept[0..])?;

        let host_buf: [256]u8 = undefined;
        const host_hdr = request.hostHeader(host_buf[0..])?;
        const req_path = if (request.parts.path_and_query.len > 0) request.parts.path_and_query else "/";

        hs.write_buf.appendSlice(alloc, "GET ")?;
        hs.write_buf.appendSlice(alloc, req_path)?;
        hs.write_buf.appendSlice(alloc, " HTTP/1.1\r\nHost: ")?;
        hs.write_buf.appendSlice(alloc, host_hdr)?;
        hs.write_buf.appendSlice(alloc, "\r\nUpgrade: websocket\r\nConnection: Upgrade\r\nSec-WebSocket-Key: ")?;
        hs.write_buf.appendSlice(alloc, key_slice)?;
        hs.write_buf.appendSlice(alloc, "\r\nSec-WebSocket-Version: 13\r\n")?;
        for (h of request.headers.entries.items) {
            hs.write_buf.appendSlice(alloc, h.name)?;
            hs.write_buf.appendSlice(alloc, ": ")?;
            hs.write_buf.appendSlice(alloc, h.value)?;
            hs.write_buf.appendSlice(alloc, "\r\n")?;
        }
        hs.write_buf.appendSlice(alloc, "\r\n")?;
        return hs;
    }

    fn deinit(*_) {
        _.write_buf.deinit(_.allocator);
        _.read_buf.deinit(_.allocator);
        if (_.phase != .Done) _.stream.deinit();
    }

    fn setWaker(*_, waker_id: u64) { _.stream.setHandshakeWaker(waker_id); }

    fn step(*_, cx: *TaskContext): ClientHandshakeResult {
        _.setWaker(cx.waker_id);

        if (_.phase == .Writing) {
            while (_.write_pos < _.write_buf.items.len) {
                const res = _.stream.write(_.write_buf.items[_.write_pos..]);
                if (!res.ok) {
                    if (res.isWouldBlock()) return ClientHandshakeResult.pending();
                    _.phase = .Failed;
                    return ClientHandshakeResult.readyErr(WsError.fromIo(res.err_val));
                }
                if (res.value == 0) { _.phase = .Failed; return ClientHandshakeResult.readyErr(WsError.fromIo(IoError.fromKind(.WriteZero))); }
                _.write_pos += res.value;
            }
            const fl = _.stream.flush();
            if (!fl.ok) {
                if (fl.isWouldBlock()) return ClientHandshakeResult.pending();
                _.phase = .Failed;
                return ClientHandshakeResult.readyErr(WsError.fromIo(fl.err_val));
            }
            _.phase = .Reading;
        }

        if (_.phase == .Reading) {
            while (true) {
                if (header_end := std.mem.indexOf(u8, _.read_buf.items, "\r\n\r\n")) {
                    const header_block = _.read_buf.items[0 .. header_end + 4];
                    const trailing = _.read_buf.items[header_end + 4 ..];
                    const maybe_crlf = std.mem.indexOf(u8, header_block, "\r\n");
                    if (maybe_crlf == null) {
                        _.phase = .Failed;
                        return ClientHandshakeResult.readyErr(WsError.fromProtocol(.HttparseError));
                    }
                    const first_crlf = maybe_crlf.?;
                    if (!std.mem.startsWith(u8, header_block[0..first_crlf], "HTTP/1.1 101")) {
                        _.phase = .Failed;
                        return ClientHandshakeResult.readyErr(WsError.httpStatus(400, "Expected HTTP 101 Switching Protocols"));
                    }

                    let resp = ServerResponse.switchingProtocols();
                    let lines = std.mem.splitSequence(u8, header_block[first_crlf + 2 ..], "\r\n");
                    let accept_ok = false;
                    let upgrade_ok = false;
                    let conn_ok = false;

                    while (line := lines.next()) {
                        if (line.len == 0) break;
                        if (colon := std.mem.indexOfScalar(u8, line, ':')) {
                            const hname = std.mem.trim(u8, line[0..colon], " \t");
                            const hval = std.mem.trim(u8, line[colon + 1 ..], " \t");
                            resp.headers.append(_.allocator, hname, hval) catch {};
                            if (std.ascii.eqlIgnoreCase(hname, "Sec-WebSocket-Accept") && std.mem.eql(u8, hval, _.expected_accept[0..])) accept_ok = true;
                            else if (std.ascii.eqlIgnoreCase(hname, "Upgrade") && std.ascii.eqlIgnoreCase(hval, "websocket")) upgrade_ok = true;
                            else if (std.ascii.eqlIgnoreCase(hname, "Connection") && containsIgnoreCaseAscii(hval, "upgrade")) conn_ok = true;
                        }
                    }

                    if (!upgrade_ok) { resp.deinit(_.allocator); _.phase = .Failed; return ClientHandshakeResult.readyErr(WsError.fromProtocol(.MissingUpgradeWebSocketHeader)); }
                    if (!conn_ok) { resp.deinit(_.allocator); _.phase = .Failed; return ClientHandshakeResult.readyErr(WsError.fromProtocol(.MissingConnectionUpgradeHeader)); }
                    if (!accept_ok) { resp.deinit(_.allocator); _.phase = .Failed; return ClientHandshakeResult.readyErr(WsError.fromProtocol(.SecWebSocketAcceptKeyMismatch)); }

                    const core = WebSocketCore.fromPartiallyRead(_.allocator, _.stream, trailing, .Client, _.config) catch {
                        resp.deinit(_.allocator);
                        _.phase = .Failed;
                        return ClientHandshakeResult.readyErr(WsError.fromIo(IoError.other("out of memory")));
                    };
                    _.phase = .Done;
                    return ClientHandshakeResult.readyOk(WebSocketStream.new(core), resp);
                }

                let tmp: [1024]u8 = undefined;
                const rd = _.stream.read(tmp[0..]);
                if (!rd.ok) {
                    if (rd.isWouldBlock()) return ClientHandshakeResult.pending();
                    _.phase = .Failed;
                    return ClientHandshakeResult.readyErr(WsError.fromIo(rd.err_val));
                }
                if (rd.value == 0) { _.phase = .Failed; return ClientHandshakeResult.readyErr(WsError.fromProtocol(.HandshakeIncomplete)); }
                _.read_buf.appendSlice(_.allocator, tmp[0..rd.value]) catch {
                    _.phase = .Failed;
                    return ClientHandshakeResult.readyErr(WsError.fromIo(IoError.other("out of memory")));
                };
            }
        }
        return ClientHandshakeResult.readyErr(WsError.fromProtocol(.HandshakeIncomplete));
    }
}

/// Non-blocking RFC 6455 Server opening handshake state machine with optional `HeaderCallback`.
pub struct ServerHandshake {
    allocator: std.mem.Allocator = undefined,
    stream: AllowStd = undefined,
    callback: HeaderCallback = HeaderCallback{},
    config: WebSocketConfig? = null,
    phase: HandshakePhase = .Reading,
    read_buf: std.ArrayList(u8) = .empty,
    write_buf: std.ArrayList(u8) = .empty,
    write_pos: usize = 0,
    trailing_start: usize = 0,

    static fn start(alloc: std.mem.Allocator, stream: AllowStd, callback: HeaderCallback, config: WebSocketConfig?): ServerHandshake {
        return ServerHandshake{ allocator: alloc, stream: stream, callback: callback, config: config, phase: .Reading };
    }

    fn deinit(*_) {
        _.read_buf.deinit(_.allocator);
        _.write_buf.deinit(_.allocator);
        if (_.phase != .Done) _.stream.deinit();
    }

    fn setWaker(*_, waker_id: u64) { _.stream.setHandshakeWaker(waker_id); }

    fn step(*_, cx: *TaskContext): ServerHandshakeResult {
        _.setWaker(cx.waker_id);

        if (_.phase == .Reading) {
            while (true) {
                if (header_end := std.mem.indexOf(u8, _.read_buf.items, "\r\n\r\n")) {
                    const header_block = _.read_buf.items[0 .. header_end + 4];
                    _.trailing_start = header_end + 4;
                    const maybe_crlf = std.mem.indexOf(u8, header_block, "\r\n");
                    if (maybe_crlf == null) {
                        _.phase = .Failed;
                        return ServerHandshakeResult.readyErr(WsError.fromProtocol(.HttparseError));
                    }
                    const first_crlf = maybe_crlf.?;
                    const req_line = header_block[0..first_crlf];
                    if (!std.mem.startsWith(u8, req_line, "GET ")) { _.phase = .Failed; return ServerHandshakeResult.readyErr(WsError.fromProtocol(.WrongHttpMethod)); }
                    if (std.mem.indexOf(u8, req_line, "HTTP/1.1") == null) { _.phase = .Failed; return ServerHandshakeResult.readyErr(WsError.fromProtocol(.WrongHttpVersion)); }

                    let req_headers = HttpHeaders.init();
                    defer req_headers.deinit(_.allocator);
                    let lines = std.mem.splitSequence(u8, header_block[first_crlf + 2 ..], "\r\n");
                    while (line := lines.next()) {
                        if (line.len == 0) break;
                        if (colon := std.mem.indexOfScalar(u8, line, ':')) {
                            req_headers.append(_.allocator, std.mem.trim(u8, line[0..colon], " \t"), std.mem.trim(u8, line[colon + 1 ..], " \t")) catch {};
                        }
                    }

                    if (!std.ascii.eqlIgnoreCase(req_headers.get("Upgrade") ?? "", "websocket")) { _.phase = .Failed; return ServerHandshakeResult.readyErr(WsError.fromProtocol(.MissingUpgradeWebSocketHeader)); }
                    if (!containsIgnoreCaseAscii(req_headers.get("Connection") ?? "", "upgrade")) { _.phase = .Failed; return ServerHandshakeResult.readyErr(WsError.fromProtocol(.MissingConnectionUpgradeHeader)); }
                    if (!std.mem.eql(u8, req_headers.get("Sec-WebSocket-Version") ?? "", "13")) { _.phase = .Failed; return ServerHandshakeResult.readyErr(WsError.fromProtocol(.MissingSecWebSocketVersionHeader)); }
                    const maybe_ws_key = req_headers.get("Sec-WebSocket-Key");
                    if (maybe_ws_key == null) {
                        _.phase = .Failed;
                        return ServerHandshakeResult.readyErr(WsError.fromProtocol(.MissingSecWebSocketKey));
                    }
                    const ws_key = maybe_ws_key.?;

                    let decision = _.callback.evaluate(_.allocator, req_headers) catch {
                        _.phase = .Failed;
                        return ServerHandshakeResult.readyErr(WsError.fromIo(IoError.other("out of memory")));
                    };
                    defer decision.deinit(_.allocator);
                    if (!decision.accept) {
                        _.phase = .Failed;
                        return ServerHandshakeResult.readyErr(WsError.httpStatus(decision.reject_status, decision.reject_reason));
                    }

                    let accept_buf: [28]u8 = undefined;
                    const accept_key = computeAcceptKey(ws_key, accept_buf[0..]) catch {
                        _.phase = .Failed;
                        return ServerHandshakeResult.readyErr(WsError.fromProtocol(.MissingSecWebSocketKey));
                    };

                    _.write_buf.appendSlice(_.allocator, "HTTP/1.1 101 Switching Protocols\r\nUpgrade: websocket\r\nConnection: Upgrade\r\nSec-WebSocket-Accept: ") catch return ServerHandshakeResult.readyErr(WsError.fromIo(IoError.other("out of memory")));
                    _.write_buf.appendSlice(_.allocator, accept_key) catch return ServerHandshakeResult.readyErr(WsError.fromIo(IoError.other("out of memory")));
                    _.write_buf.appendSlice(_.allocator, "\r\n") catch return ServerHandshakeResult.readyErr(WsError.fromIo(IoError.other("out of memory")));
                    for (eh of decision.extra_headers.items) {
                        _.write_buf.appendSlice(_.allocator, eh.name) catch {};
                        _.write_buf.appendSlice(_.allocator, ": ") catch {};
                        _.write_buf.appendSlice(_.allocator, eh.value) catch {};
                        _.write_buf.appendSlice(_.allocator, "\r\n") catch {};
                    }
                    _.write_buf.appendSlice(_.allocator, "\r\n") catch {};
                    _.phase = .Writing;
                    break;
                }

                let tmp: [1024]u8 = undefined;
                const rd = _.stream.read(tmp[0..]);
                if (!rd.ok) {
                    if (rd.isWouldBlock()) return ServerHandshakeResult.pending();
                    _.phase = .Failed;
                    return ServerHandshakeResult.readyErr(WsError.fromIo(rd.err_val));
                }
                if (rd.value == 0) { _.phase = .Failed; return ServerHandshakeResult.readyErr(WsError.fromProtocol(.HandshakeIncomplete)); }
                _.read_buf.appendSlice(_.allocator, tmp[0..rd.value]) catch return ServerHandshakeResult.readyErr(WsError.fromIo(IoError.other("out of memory")));
            }
        }

        if (_.phase == .Writing) {
            while (_.write_pos < _.write_buf.items.len) {
                const res = _.stream.write(_.write_buf.items[_.write_pos..]);
                if (!res.ok) {
                    if (res.isWouldBlock()) return ServerHandshakeResult.pending();
                    _.phase = .Failed;
                    return ServerHandshakeResult.readyErr(WsError.fromIo(res.err_val));
                }
                _.write_pos += res.value;
            }
            const fl = _.stream.flush();
            if (!fl.ok) {
                if (fl.isWouldBlock()) return ServerHandshakeResult.pending();
                _.phase = .Failed;
                return ServerHandshakeResult.readyErr(WsError.fromIo(fl.err_val));
            }
            const core = WebSocketCore.fromPartiallyRead(_.allocator, _.stream, _.read_buf.items[_.trailing_start..], .Server, _.config) catch {
                _.phase = .Failed;
                return ServerHandshakeResult.readyErr(WsError.fromIo(IoError.other("out of memory")));
            };
            _.phase = .Done;
            return ServerHandshakeResult.readyOk(WebSocketStream.new(core));
        }
        return ServerHandshakeResult.readyErr(WsError.fromProtocol(.HandshakeIncomplete));
    }
}

pub struct MidClientHandshake {
    inner: ClientHandshake? = null,
    static fn new(hs: ClientHandshake): MidClientHandshake { return MidClientHandshake{ inner: hs }; }
    fn deinit(*_) { if (*h := _.inner) h.deinit(); _.inner = null; }
    fn poll(*_, cx: *TaskContext): ClientHandshakeResult {
        if (*h := _.inner) {
            const res = h.step(cx);
            if (res.isReady()) { h.deinit(); _.inner = null; }
            return res;
        }
        return ClientHandshakeResult.readyErr(WsError.fromProtocol(.HandshakeIncomplete));
    }
}

pub struct MidServerHandshake {
    inner: ServerHandshake? = null,
    static fn new(hs: ServerHandshake): MidServerHandshake { return MidServerHandshake{ inner: hs }; }
    fn deinit(*_) { if (*h := _.inner) h.deinit(); _.inner = null; }
    fn poll(*_, cx: *TaskContext): ServerHandshakeResult {
        if (*h := _.inner) {
            const res = h.step(cx);
            if (res.isReady()) { h.deinit(); _.inner = null; }
            return res;
        }
        return ServerHandshakeResult.readyErr(WsError.fromProtocol(.HandshakeIncomplete));
    }
}

pub fn withoutHandshake(alloc: std.mem.Allocator, transport: MemoryTransport, role: Role, config: WebSocketConfig?): WebSocketStream {
    return WebSocketStream.fromRawSocket(alloc, transport, role, config);
}

pub fn clientAsync(alloc: std.mem.Allocator, uri: []const u8, transport: MemoryTransport): MidClientHandshake! {
    return clientAsyncWithConfig(alloc, uri, transport, null);
}

pub fn clientAsyncWithConfig(alloc: std.mem.Allocator, uri: []const u8, transport: MemoryTransport, config: WebSocketConfig?): MidClientHandshake! {
    let req = ClientRequest.fromUri(uri)?;
    defer req.deinit(alloc);
    return clientAsyncRequestWithConfig(alloc, req, transport, config);
}

pub fn clientAsyncRequestWithConfig(alloc: std.mem.Allocator, request: ClientRequest, transport: MemoryTransport, config: WebSocketConfig?): MidClientHandshake! {
    return MidClientHandshake.new(ClientHandshake.start(alloc, AllowStd.new(transport, 1), request, config)?);
}

pub fn acceptAsync(alloc: std.mem.Allocator, transport: MemoryTransport): MidServerHandshake {
    return acceptHdrAsyncWithConfig(alloc, transport, NoCallback.instance(), null);
}

pub fn acceptAsyncWithConfig(alloc: std.mem.Allocator, transport: MemoryTransport, config: WebSocketConfig?): MidServerHandshake {
    return acceptHdrAsyncWithConfig(alloc, transport, NoCallback.instance(), config);
}

pub fn acceptHdrAsync(alloc: std.mem.Allocator, transport: MemoryTransport, callback: HeaderCallback): MidServerHandshake {
    return acceptHdrAsyncWithConfig(alloc, transport, callback, null);
}

pub fn acceptHdrAsyncWithConfig(alloc: std.mem.Allocator, transport: MemoryTransport, callback: HeaderCallback, config: WebSocketConfig?): MidServerHandshake {
    return MidServerHandshake.new(ServerHandshake.start(alloc, AllowStd.new(transport, 1), callback, config));
}
