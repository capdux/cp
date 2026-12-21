// packages/engine.io-client/src/transports.cp
// Concrete Engine.IO v4 client transports: Polling, XHR / NodeXHR, Fetch,
// WebSocket / NodeWebSocket, and WebTransport.

import {
    Packet,
    PacketType,
    encodePacket,
    encodePayload,
    decodePayload,
    freePackets,
} from "engine.io-parser";
import {
    Transport,
    TransportKind,
    TransportOptions,
    TransportReadyState,
    HeaderPair,
} from "./transport.cp";

const std = @import("std");

import { OwnedBytes } from "cap:col";

pub const HttpMethod = enum(u8) {
    GET = 0,
    POST = 1,

    pub fn toString(): []const u8 {
        return switch (_) {
            .GET => "GET",
            .POST => "POST",
        };
    }
};

pub const XhrRequestState = enum(u8) {
    idle = 0,
    sending = 1,
    done = 2,
    aborted = 3,
    errored = 4,
};

pub const XhrRequest = struct {
    alloc: std.mem.Allocator,
    method: HttpMethod = .GET,
    uri: []u8,
    data: ([]u8)? = null,
    status: u16 = 0,
    response_body: ([]u8)? = null,
    state: XhrRequestState = .idle,
    with_credentials: bool = false,
    timeout_ms: u64 = 0,
    headers: std.ArrayList(HeaderPair),
    response_headers: std.ArrayList(HeaderPair),

    pub static fn init(alloc: std.mem.Allocator, method: HttpMethod, uri: []const u8, data: ([]const u8)?, with_credentials: bool, timeout_ms: u64): !XhrRequest {
        const dup_data: ([]u8)? = if (d := data) try unsafe { alloc.dupe(u8, d) } else null;
        return .{
            alloc: alloc,
            method: method,
            uri: try unsafe { alloc.dupe(u8, uri) },
            data: dup_data,
            status: 0,
            response_body: null,
            state: .sending,
            with_credentials: with_credentials,
            timeout_ms: timeout_ms,
            headers: .empty,
            response_headers: .empty,
        };
    }

    pub fn deinit(*_) {
        unsafe { _.alloc.free(_.uri); }
        if (d := _.data) unsafe { _.alloc.free(d); }
        if (b := _.response_body) unsafe { _.alloc.free(b); }
        for (*h of _.headers.items) h.deinit(_.alloc);
        _.headers.deinit(_.alloc);
        for (*rh of _.response_headers.items) rh.deinit(_.alloc);
        _.response_headers.deinit(_.alloc);
    }

    pub fn setRequestHeader(*_, name: []const u8, value: []const u8): !void {
        const k = try unsafe { _.alloc.dupe(u8, name) };
        errdefer { unsafe { _.alloc.free(k); } }
        const v = try unsafe { _.alloc.dupe(u8, value) };
        try _.headers.append(_.alloc, .{ name: k, value: v });
    }

    pub fn onResponse(*_, status: u16, body: []const u8): !void {
        _.status = status;
        if (old := _.response_body) unsafe { _.alloc.free(old); }
        _.response_body = try unsafe { _.alloc.dupe(u8, body) };
        _.state = if (status >= 200 and status < 300) .done else .errored;
    }

    pub fn abort(*_) {
        _.state = .aborted;
    }

    pub fn buildHttp1Wire(*_, host: []const u8): ![]u8 {
        let out = OwnedBytes.init(_.alloc);
        try out.appendSlice(_.method.toString());
        try out.appendByte(' ');
        try out.appendSlice(_.uri);
        try out.appendSlice(" HTTP/1.1\r\nHost: ");
        try out.appendSlice(host);
        try out.appendSlice("\r\n");
        for (h of _.headers.items) {
            try out.appendSlice(h.name);
            try out.appendSlice(": ");
            try out.appendSlice(h.value);
            try out.appendSlice("\r\n");
        }
        if (d := _.data) {
            let cl_buf: [32]u8 = undefined;
            const cl = std.fmt.bufPrint(&cl_buf, "Content-Length: {d}\r\n", .{d.len}) catch "";
            try out.appendSlice(cl);
            try out.appendSlice("Content-Type: text/plain;charset=UTF-8\r\n\r\n");
            try out.appendSlice(d);
        } else {
            try out.appendSlice("\r\n");
        }
        return try out.toOwnedSlice();
    }
};

pub struct Polling {
    base: Transport,
    polling: bool = false,
    paused: bool = false,
    should_close: bool = false,
    pending_requests: std.ArrayList(XhrRequest),
    use_fetch: bool = false,

    pub static fn init(alloc: std.mem.Allocator, opts: TransportOptions): Polling {
        return .{
            base: Transport.init(alloc, .polling, opts),
            polling: false,
            paused: false,
            should_close: false,
            pending_requests: .empty,
            use_fetch: false,
        };
    }

    pub fn deinit(*_) {
        for (*r of _.pending_requests.items) r.deinit();
        _.pending_requests.deinit(_.base.alloc);
        _.base.deinit();
    }

    pub fn uri(*_): ![]u8 {
        const schema = if (_.base.opts.secure) "https" else "http";
        return try _.base.buildUri(schema);
    }

    pub fn open(*_): !void {
        try _.base.open();
        try _.poll();
    }

    pub fn poll(*_): !void {
        if (_.polling or _.paused) return;
        _.polling = true;
        try _.doPoll();
        try _.base.emitEvent(.poll, .noop, "", 0);
    }

    pub fn doPoll(*_): !void {
        const u = try _.uri();
        defer { unsafe { _.base.alloc.free(u); } }
        let req = try XhrRequest.init(
            _.base.alloc,
            .GET,
            u,
            null,
            _.base.opts.withCredentials,
            _.base.opts.requestTimeout,
        );
        for (h of _.base.opts.extraHeaders) {
            try req.setRequestHeader(h.name, h.value);
        }
        try _.pending_requests.append(_.base.alloc, req);
    }

    pub fn onPollResponse(*_, status: u16, body: []const u8): !void {
        _.polling = false;
        if (status < 200 or status >= 300) {
            try _.base.onError("xhr poll error", i32(status));
            return;
        }
        try _.onData(body);
        if (_.base.readyState != .closed) {
            try _.base.emitEvent(.pollComplete, .noop, "", 0);
            if (_.base.readyState == .open and !_.paused) {
                try _.poll();
            }
        }
    }

    pub fn onData(*_, payload: []const u8): !void {
        const packets = try decodePayload(_.base.alloc, payload, _.base.opts.binaryType);
        defer freePackets(_.base.alloc, packets);

        for (pkt of packets) {
            if (_.base.readyState == .opening and pkt.packetType == .open) {
                try _.base.onOpen();
            }
            if (pkt.packetType == .close) {
                try _.base.onClose("transport close");
                return;
            }
            try _.base.onPacket(pkt);
        }
    }

    pub fn write(*_, packets: []const Packet): !void {
        _.base.writable = false;
        const encoded = try encodePayload(_.base.alloc, packets);
        defer { unsafe { _.base.alloc.free(encoded); } }
        try _.doWrite(encoded);
    }

    pub fn doWrite(*_, payload: []const u8): !void {
        const u = try _.uri();
        defer { unsafe { _.base.alloc.free(u); } }
        let req = try XhrRequest.init(
            _.base.alloc,
            .POST,
            u,
            payload,
            _.base.opts.withCredentials,
            _.base.opts.requestTimeout,
        );
        try req.setRequestHeader("Content-Type", "text/plain;charset=UTF-8");
        for (h of _.base.opts.extraHeaders) {
            try req.setRequestHeader(h.name, h.value);
        }
        try _.pending_requests.append(_.base.alloc, req);
        try _.base.sent_wire.append(_.base.alloc, try unsafe { _.base.alloc.dupe(u8, payload) });
    }

    pub fn onWriteComplete(*_, status: u16): !void {
        if (status >= 200 and status < 300) {
            _.base.writable = true;
            try _.base.emitEvent(.drain, .noop, "", 0);
            if (_.should_close) {
                _.should_close = false;
                try _.base.onClose("transport close");
            }
        } else {
            try _.base.onError("xhr post error", i32(status));
        }
    }

    pub fn pause(*_): bool {
        _.base.readyState = .paused;
        _.paused = true;
        return !_.polling and _.base.writable;
    }

    pub fn close(*_): !void {
        if (_.base.readyState == .open) {
            const close_pkt: [1]Packet = [.{ packetType: .close, data: .none, owned: false }];
            _.should_close = true;
            try _.write(close_pkt[0..]);
        } else {
            for (*r of _.pending_requests.items) r.abort();
            try _.base.close();
        }
    }
}

pub struct Fetch {
    polling: Polling,

    pub static fn init(alloc: std.mem.Allocator, opts: TransportOptions): Fetch {
        let p = Polling.init(alloc, opts);
        p.use_fetch = true;
        return .{ polling: p };
    }

    pub fn deinit(*_) {
        _.polling.deinit();
    }

    pub fn open(*_): !void {
        try _.polling.open();
    }

    pub fn write(*_, packets: []const Packet): !void {
        try _.polling.write(packets);
    }

    pub fn close(*_): !void {
        try _.polling.close();
    }
}

pub struct XHR {
    polling: Polling,
    is_node: bool = false,

    pub static fn init(alloc: std.mem.Allocator, opts: TransportOptions): XHR {
        return .{ polling: Polling.init(alloc, opts), is_node: false };
    }

    pub static fn initNode(alloc: std.mem.Allocator, opts: TransportOptions): XHR {
        return .{ polling: Polling.init(alloc, opts), is_node: true };
    }

    pub fn deinit(*_) {
        _.polling.deinit();
    }

    pub fn open(*_): !void {
        try _.polling.open();
    }

    pub fn write(*_, packets: []const Packet): !void {
        try _.polling.write(packets);
    }

    pub fn close(*_): !void {
        try _.polling.close();
    }
}

pub struct WebSocketTransport {
    base: Transport,
    is_node: bool = false,
    connected: bool = false,
    subprotocol: ([]u8)? = null,
    close_code: u16 = 0,
    close_reason: ([]u8)? = null,

    pub static fn init(alloc: std.mem.Allocator, opts: TransportOptions): WebSocketTransport {
        return .{
            base: Transport.init(alloc, .websocket, opts),
            is_node: false,
            connected: false,
            subprotocol: null,
            close_code: 0,
            close_reason: null,
        };
    }

    pub static fn initNode(alloc: std.mem.Allocator, opts: TransportOptions): WebSocketTransport {
        let ws = WebSocketTransport.init(alloc, opts);
        ws.is_node = true;
        return ws;
    }

    pub fn deinit(*_) {
        if (s := _.subprotocol) unsafe { _.base.alloc.free(s); }
        if (r := _.close_reason) unsafe { _.base.alloc.free(r); }
        _.base.deinit();
    }

    pub fn uri(*_): ![]u8 {
        const schema = if (_.base.opts.secure) "wss" else "ws";
        return try _.base.buildUri(schema);
    }

    pub fn open(*_): !void {
        try _.base.open();
    }

    pub fn onSocketOpen(*_): !void {
        _.connected = true;
        try _.base.onOpen();
    }

    pub fn onSocketMessage(*_, data: []const u8, is_binary: bool): !void {
        try _.base.onData(data, is_binary);
    }

    pub fn write(*_, packets: []const Packet): !void {
        _.base.writable = false;
        for (pkt of packets) {
            let enc = try encodePacket(_.base.alloc, pkt, _.base.supportsBinary);
            defer enc.deinit(_.base.alloc);
            switch (enc) {
                .text => |t| try _.base.sent_wire.append(_.base.alloc, try unsafe { _.base.alloc.dupe(u8, t) }),
                .binary => |b| try _.base.sent_wire.append(_.base.alloc, try unsafe { _.base.alloc.dupe(u8, b) }),
            }
        }
        _.base.writable = true;
        try _.base.emitEvent(.drain, .noop, "", 0);
    }

    pub fn onSocketClose(*_, code: u16, reason: []const u8): !void {
        _.connected = false;
        _.close_code = code;
        if (r := _.close_reason) unsafe { _.base.alloc.free(r); }
        _.close_reason = try unsafe { _.base.alloc.dupe(u8, reason) };
        try _.base.onClose(if (reason.len > 0) reason else "transport close");
    }

    pub fn close(*_): !void {
        _.connected = false;
        try _.base.close();
    }
}

pub struct WebTransportClient {
    base: Transport,
    connected: bool = false,
    stream_open: bool = false,

    pub static fn init(alloc: std.mem.Allocator, opts: TransportOptions): WebTransportClient {
        return .{
            base: Transport.init(alloc, .webtransport, opts),
            connected: false,
            stream_open: false,
        };
    }

    pub fn deinit(*_) {
        _.base.deinit();
    }

    pub fn uri(*_): ![]u8 {
        return try _.base.buildUri("https");
    }

    pub fn open(*_): !void {
        try _.base.open();
    }

    pub fn onSessionReady(*_): !void {
        _.connected = true;
        _.stream_open = true;
        try _.base.onOpen();
    }

    pub fn write(*_, packets: []const Packet): !void {
        _.base.writable = false;
        for (pkt of packets) {
            let enc = try encodePacket(_.base.alloc, pkt, true);
            defer enc.deinit(_.base.alloc);
            switch (enc) {
                .text => |t| try _.base.sent_wire.append(_.base.alloc, try unsafe { _.base.alloc.dupe(u8, t) }),
                .binary => |b| try _.base.sent_wire.append(_.base.alloc, try unsafe { _.base.alloc.dupe(u8, b) }),
            }
        }
        _.base.writable = true;
        try _.base.emitEvent(.drain, .noop, "", 0);
    }

    pub fn onStreamData(*_, data: []const u8, is_binary: bool): !void {
        try _.base.onData(data, is_binary);
    }

    pub fn close(*_): !void {
        _.connected = false;
        _.stream_open = false;
        try _.base.close();
    }
}
