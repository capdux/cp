// packages/engine.io-client/src/socket.cp
// Engine.IO v4 client Socket state machine: URI parsing, transport filtering,
// handshake, heartbeat/pingTimeout, transport probing & upgrade, write buffer
// flushing, cookie jar, and close semantics.

import { Packet, PacketType, BinaryType, protocol as EIO_PROTOCOL } from "engine.io-parser";
import { ParsedUri, parseUri, CookieJar, QueryParam } from "./contrib.cp";
import { TransportKind, TransportOptions, TransportReadyState } from "./transport.cp";
import { Polling, WebSocketTransport, WebTransportClient } from "./transports.cp";

const std = @import("std");

import { ManagedVec, OwnedBytes } from "cap:col";

pub const SocketReadyState = enum(u8) {
    opening = 0,
    open = 1,
    closing = 2,
    closed = 3,

    pub fn toString(): []const u8 {
        return switch (_) {
            .opening => "opening",
            .open => "open",
            .closing => "closing",
            .closed => "closed",
        };
    }
};

pub const SocketOptions = struct {
    hostname: ([]const u8)? = null,
    port: u16? = null,
    secure: bool? = null,
    path: []const u8 = "/engine.io/",
    upgrade: bool = true,
    rememberUpgrade: bool = false,
    transports: []const TransportKind = &.{ .polling, .websocket },
    tryAllTransports: bool = false,
    timestampRequests: bool = false,
    timestampParam: []const u8 = "t",
    withCredentials: bool = false,
    forceBase64: bool = false,
    binaryType: BinaryType = .arraybuffer,
    closeOnBeforeunload: bool = false,
    autoUnref: bool = false,
    requestTimeout: u64 = 0,
};

pub const HandshakeData = struct {
    sid: []u8,
    upgrades: std.ArrayList(TransportKind),
    pingInterval: u64 = 25000,
    pingTimeout: u64 = 20000,
    maxPayload: usize = 1_000_000,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        unsafe { alloc.free(_.sid); }
        _.upgrades.deinit(alloc);
    }
};

pub const SocketEventKind = enum(u8) {
    open = 0,
    handshake = 1,
    message = 2,
    ping = 3,
    pong = 4,
    upgrading = 5,
    upgrade = 6,
    upgradeError = 7,
    packet = 8,
    packetCreate = 9,
    flush = 10,
    drain = 11,
    close = 12,
    err = 13,
    heartbeat = 14,
};

pub const SocketEvent = struct {
    kind: SocketEventKind,
    data: []u8,
    detail: []u8,
    transport_kind: TransportKind? = null,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        unsafe { alloc.free(_.data); }
        unsafe { alloc.free(_.detail); }
    }
};

pub const QueuedPacket = struct {
    packetType: PacketType,
    data: []u8,
    is_binary: bool = false,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        unsafe { alloc.free(_.data); }
    }

    pub fn toParserPacket(): Packet {
        if (_.data.len == 0) {
            return .{ packetType: _.packetType, data: .none, owned: false };
        }
        if (_.is_binary) {
            return .{ packetType: _.packetType, data: .{ .binary = _.data }, owned: false };
        }
        return .{ packetType: _.packetType, data: .{ .text = _.data }, owned: false };
    }
};

pub const ActiveTransport = union(enum) {
    none,
    polling: Polling,
    websocket: WebSocketTransport,
    webtransport: WebTransportClient,

    pub fn deinit(*_) {
        switch (_.*) {
            .none => {},
            .polling => |*p| p.deinit(),
            .websocket => |*w| w.deinit(),
            .webtransport => |*wt| wt.deinit(),
        }
    }

    pub fn kind(): TransportKind? {
        return switch (_) {
            .none => null,
            .polling => .polling,
            .websocket => .websocket,
            .webtransport => .webtransport,
        };
    }

    pub fn isWritable(): bool {
        return switch (_) {
            .none => false,
            .polling => |p| p.base.writable,
            .websocket => |w| w.base.writable,
            .webtransport => |wt| wt.base.writable,
        };
    }

    pub fn write(*_, packets: []const Packet): !void {
        switch (_.*) {
            .none => return error.NoActiveTransport,
            .polling => |*p| try p.write(packets),
            .websocket => |*w| try w.write(packets),
            .webtransport => |*wt| try wt.write(packets),
        }
    }

    pub fn open(*_): !void {
        switch (_.*) {
            .none => return error.NoActiveTransport,
            .polling => |*p| try p.open(),
            .websocket => |*w| try w.open(),
            .webtransport => |*wt| try wt.open(),
        }
    }

    pub fn close(*_): !void {
        switch (_.*) {
            .none => {},
            .polling => |*p| try p.close(),
            .websocket => |*w| try w.close(),
            .webtransport => |*wt| try wt.close(),
        }
    }
};

pub struct Socket {
    alloc: std.mem.Allocator,
    opts: SocketOptions,
    hostname: []u8,
    port: u16,
    secure: bool,
    path: []u8,
    ipv6: bool = false,
    id: ([]u8)? = null,
    readyState: SocketReadyState = .opening,
    upgrading: bool = false,
    upgraded: bool = false,
    pingInterval: u64 = 25000,
    pingTimeout: u64 = 20000,
    maxPayload: usize = 1_000_000,
    last_ping_ms: i64 = 0,
    ping_deadline_ms: i64 = 0,
    prevBufferLen: usize = 0,
    transports: std.ArrayList(TransportKind),
    upgrades: std.ArrayList(TransportKind),
    writeBuffer: std.ArrayList(QueuedPacket),
    query: std.ArrayList(QueryParam),
    events: std.ArrayList(SocketEvent),
    cookieJar: CookieJar,
    transport: ActiveTransport = .none,
    probing_transport: TransportKind? = null,
    priorWebsocketSuccess: bool = false,

    pub const protocol: u8 = EIO_PROTOCOL;

    pub static fn init(alloc: std.mem.Allocator, uri_str: ([]const u8)?, opts: SocketOptions): !Socket {
        let host: []const u8 = opts.hostname orelse "localhost";
        let port: u16 = opts.port orelse 80;
        let secure: bool = opts.secure orelse false;
        let ipv6: bool = false;
        let parsed_query = ManagedVec<QueryParam>.init(alloc);
        errdefer {
            for (*q of parsed_query.items) q.deinit(alloc);
            parsed_query.deinit();
        }

        let owned_host: []u8 = undefined;
        if (u := uri_str) {
            let parsed = try parseUri(alloc, u);
            defer parsed.deinit(alloc);
            if (parsed.host.len > 0) host = parsed.host;
            if (opts.secure == null) secure = parsed.isSecure();
            if (opts.port == null) port = parsed.effectivePort();
            ipv6 = parsed.ipv6;
            owned_host = try unsafe { alloc.dupe(u8, host) };
            for (q of parsed.queryKey.items) {
                try parsed_query.push(.{
                    key: try unsafe { alloc.dupe(u8, q.key) },
                    value: try unsafe { alloc.dupe(u8, q.value) },
                });
            }
        } else {
            if (opts.port == null) port = if (secure) 443 else 80;
            owned_host = try unsafe { alloc.dupe(u8, host) };
        }
        errdefer { unsafe { alloc.free(owned_host); } }

        // Normalize path: ensure leading and trailing '/'
        let norm_path = try normalizePath(alloc, opts.path);
        errdefer { unsafe { alloc.free(norm_path); } }

        let tlist = ManagedVec<TransportKind>.init(alloc);
        for (tk of opts.transports) {
            try tlist.push(tk);
        }
        if (tlist.items.len == 0) {
            try tlist.push(.polling);
            try tlist.push(.websocket);
        }

        let sock = Socket{
            alloc: alloc,
            opts: opts,
            hostname: owned_host,
            port: port,
            secure: secure,
            path: norm_path,
            ipv6: ipv6,
            id: null,
            readyState: .opening,
            upgrading: false,
            upgraded: false,
            pingInterval: 25000,
            pingTimeout: 20000,
            maxPayload: 1_000_000,
            last_ping_ms: 0,
            ping_deadline_ms: 0,
            prevBufferLen: 0,
            transports: tlist,
            upgrades: .empty,
            writeBuffer: .empty,
            query: parsed_query,
            events: .empty,
            cookieJar: CookieJar.init(alloc),
            transport: .none,
            probing_transport: null,
            priorWebsocketSuccess: false,
        };
        return sock;
    }

    pub fn deinit(*_) {
        _.transport.deinit();
        unsafe { _.alloc.free(_.hostname); }
        unsafe { _.alloc.free(_.path); }
        if (sid := _.id) unsafe { _.alloc.free(sid); }
        _.transports.deinit(_.alloc);
        _.upgrades.deinit(_.alloc);
        for (*p of _.writeBuffer.items) p.deinit(_.alloc);
        _.writeBuffer.deinit(_.alloc);
        for (*q of _.query.items) q.deinit(_.alloc);
        _.query.deinit(_.alloc);
        for (*ev of _.events.items) ev.deinit(_.alloc);
        _.events.deinit(_.alloc);
        _.cookieJar.deinit();
    }

    fn emit(*_, kind: SocketEventKind, data: []const u8, detail: []const u8, tk: TransportKind?): !void {
        try _.events.append(_.alloc, .{
            kind: kind,
            data: try unsafe { _.alloc.dupe(u8, data) },
            detail: try unsafe { _.alloc.dupe(u8, detail) },
            transport_kind: tk,
        });
    }

    pub fn makeTransportOptions(): TransportOptions {
        return .{
            hostname: _.hostname,
            port: _.port,
            secure: _.secure,
            path: _.path,
            timestampRequests: _.opts.timestampRequests,
            timestampParam: _.opts.timestampParam,
            withCredentials: _.opts.withCredentials,
            forceBase64: _.opts.forceBase64,
            binaryType: _.opts.binaryType,
            requestTimeout: _.opts.requestTimeout,
            sid: _.id,
            eio_protocol: EIO_PROTOCOL,
            ipv6: _.ipv6,
        };
    }

    pub fn open(*_): !void {
        if (_.transports.items.len == 0) {
            try _.emit(.err, "No transports available", "", null);
            return;
        }
        let chosen = _.transports.items[0];
        if (_.opts.rememberUpgrade and _.priorWebsocketSuccess) {
            for (tk of _.transports.items) {
                if (tk == .websocket) {
                    chosen = .websocket;
                    break;
                }
            }
        }
        _.readyState = .opening;
        try _.setTransport(chosen);
        try _.transport.open();
    }

    pub fn setTransport(*_, kind: TransportKind): !void {
        _.transport.deinit();
        const topts = _.makeTransportOptions();
        _.transport = switch (kind) {
            .polling => .{ .polling = Polling.init(_.alloc, topts) },
            .websocket => .{ .websocket = WebSocketTransport.init(_.alloc, topts) },
            .webtransport => .{ .webtransport = WebTransportClient.init(_.alloc, topts) },
        };
        // Propagate socket query params into transport
        for (q of _.query.items) {
            switch (_.transport) {
                .polling => |*p| try p.base.setQueryParam(q.key, q.value),
                .websocket => |*w| try w.base.setQueryParam(q.key, q.value),
                .webtransport => |*wt| try wt.base.setQueryParam(q.key, q.value),
                .none => {},
            }
        }
    }

    pub fn filterUpgrades(server_upgrades: []const TransportKind): !std.ArrayList(TransportKind) {
        let filtered: std.ArrayList(TransportKind) = .empty;
        errdefer filtered.deinit(_.alloc);
        for (su of server_upgrades) {
            for (ct of _.transports.items) {
                if (su == ct) {
                    try filtered.append(_.alloc, su);
                    break;
                }
            }
        }
        return filtered;
    }

    pub fn onPacket(*_, pkt: Packet, now_ms: i64): !void {
        if (_.readyState != .opening and _.readyState != .open and _.readyState != .closing) return;

        const payload = switch (pkt.data) {
            .none => "",
            .text => |t| t,
            .binary => |b| b,
        };
        try _.emit(.packet, payload, pkt.packetType.toName(), _.transport.kind());

        switch (pkt.packetType) {
            .open => {
                let hs = try parseHandshakeJson(_.alloc, payload);
                defer hs.deinit(_.alloc);
                try _.onHandshake(&hs, now_ms);
            },
            .ping => {
                _.resetPingTimeout(now_ms);
                try _.sendPacket(.pong, "", false);
                try _.emit(.ping, "", "", _.transport.kind());
                try _.emit(.pong, "", "", _.transport.kind());
            },
            .error_type => {
                try _.emit(.err, "server error", payload, _.transport.kind());
                try _.onClose("parse error", payload);
            },
            .message => {
                try _.emit(.message, payload, "", _.transport.kind());
            },
            .close => {
                try _.onClose("transport close", "");
            },
            else => {},
        }
    }

    pub fn onHandshake(*_, data: *const HandshakeData, now_ms: i64): !void {
        if (old := _.id) unsafe { _.alloc.free(old); }
        _.id = try unsafe { _.alloc.dupe(u8, data.sid) };
        _.pingInterval = data.pingInterval;
        _.pingTimeout = data.pingTimeout;
        _.maxPayload = data.maxPayload;

        _.upgrades.clearRetainingCapacity();
        let filtered = try _.filterUpgrades(data.upgrades.items);
        defer filtered.deinit(_.alloc);
        for (u of filtered.items) {
            try _.upgrades.append(_.alloc, u);
        }

        try _.emit(.handshake, data.sid, "", _.transport.kind());
        try _.onOpen(now_ms);
    }

    pub fn onOpen(*_, now_ms: i64): !void {
        _.readyState = .open;
        if (tk := _.transport.kind()) {
            if (tk == .websocket) _.priorWebsocketSuccess = true;
        }
        try _.emit(.open, "", "", _.transport.kind());
        _.resetPingTimeout(now_ms);
        try _.flush();

        if (_.readyState == .open and _.opts.upgrade and _.upgrades.items.len > 0) {
            for (up of _.upgrades.items) {
                if (_.transport.kind() != up) {
                    try _.probe(up);
                    break;
                }
            }
        }
    }

    pub fn resetPingTimeout(*_, now_ms: i64) {
        _.last_ping_ms = now_ms;
        _.ping_deadline_ms = now_ms + i64(_.pingInterval + _.pingTimeout);
    }

    pub fn checkPingTimeout(*_, now_ms: i64): !bool {
        if (_.readyState != .open) return false;
        if (_.ping_deadline_ms > 0 and now_ms >= _.ping_deadline_ms) {
            try _.onClose("ping timeout", "");
            return true;
        }
        return false;
    }

    pub fn probe(*_, kind: TransportKind): !void {
        _.probing_transport = kind;
        try _.emit(.upgrading, kind.toName(), "probe", kind);
    }

    pub fn completeProbeUpgrade(*_, kind: TransportKind, probe_reply: []const u8): !bool {
        if (!std.mem.eql(u8, probe_reply, "probe")) {
            _.probing_transport = null;
            try _.emit(.upgradeError, "probe error", kind.toName(), kind);
            return false;
        }
        _.upgrading = true;
        try _.setTransport(kind);
        switch (_.transport) {
            .websocket => |*w| try w.onSocketOpen(),
            .webtransport => |*wt| try wt.onSessionReady(),
            .polling => |*p| try p.base.onOpen(),
            .none => {},
        }
        const up_pkt: [1]Packet = [.{ packetType: .upgrade, data: .none, owned: false }];
        try _.transport.write(up_pkt[0..]);
        _.upgrading = false;
        _.upgraded = true;
        _.probing_transport = null;
        if (kind == .websocket) _.priorWebsocketSuccess = true;
        try _.emit(.upgrade, kind.toName(), "", kind);
        try _.flush();
        return true;
    }

    pub fn send(*_, msg: []const u8): !void {
        try _.sendPacket(.message, msg, false);
    }

    pub fn sendBinary(*_, data: []const u8): !void {
        try _.sendPacket(.message, data, true);
    }

    pub fn write(*_, msg: []const u8): !void {
        try _.sendPacket(.message, msg, false);
    }

    pub fn sendPacket(*_, ptype: PacketType, data: []const u8, is_binary: bool): !void {
        if (_.readyState == .closing or _.readyState == .closed) return;
        try _.writeBuffer.append(_.alloc, .{
            packetType: ptype,
            data: try unsafe { _.alloc.dupe(u8, data) },
            is_binary: is_binary,
        });
        try _.emit(.packetCreate, data, ptype.toName(), _.transport.kind());
        try _.flush();
    }

    pub fn flush(*_): !void {
        if (_.readyState != .closed and _.transport.isWritable() and !_.upgrading and _.writeBuffer.items.len > 0) {
            const packets = try _.getWritablePackets();
            defer { unsafe { _.alloc.free(packets); } }
            if (packets.len == 0) return;
            _.prevBufferLen = packets.len;
            try _.transport.write(packets);
            try _.emit(.flush, "", "", _.transport.kind());
            try _.onDrain();
        }
    }

    pub fn getWritablePackets(): ![]Packet {
        const should_check = _.maxPayload > 0 and _.transport.kind() == .polling and _.writeBuffer.items.len > 1;
        if (!should_check) {
            let out = try unsafe { _.alloc.alloc(Packet, _.writeBuffer.items.len) };
            for (i of 0.._.writeBuffer.items.len) {
                out[i] = _.writeBuffer.items[i].toParserPacket();
            }
            return out;
        }
        let payload_len: usize = 1;
        let count: usize = 0;
        for (i of 0.._.writeBuffer.items.len) {
            const qp = _.writeBuffer.items[i];
            payload_len += qp.data.len + 2;
            if (i > 0 and payload_len > _.maxPayload) break;
            count += 1;
        }
        if (count == 0) count = 1;
        let out = try unsafe { _.alloc.alloc(Packet, count) };
        for (i of 0..count) {
            out[i] = _.writeBuffer.items[i].toParserPacket();
        }
        return out;
    }

    pub fn onDrain(*_): !void {
        const n = @min(_.prevBufferLen, _.writeBuffer.items.len);
        let idx: usize = 0;
        while (idx < n) {
            _.writeBuffer.items[0].deinit(_.alloc);
            * = _.writeBuffer.orderedRemove(0);
            idx += 1;
        }
        _.prevBufferLen = 0;
        if (_.writeBuffer.items.len == 0) {
            try _.emit(.drain, "", "", _.transport.kind());
        } else {
            try _.flush();
        }
    }

    pub fn close(*_): !void {
        if (_.readyState == .opening or _.readyState == .open) {
            _.readyState = .closing;
            try _.transport.close();
            try _.onClose("forced close", "");
        }
    }

    pub fn onClose(*_, reason: []const u8, desc: []const u8): !void {
        if (_.readyState == .closed) return;
        _.readyState = .closed;
        _.upgrading = false;
        for (*p of _.writeBuffer.items) p.deinit(_.alloc);
        _.writeBuffer.clearRetainingCapacity();
        _.prevBufferLen = 0;
        try _.emit(.close, reason, desc, _.transport.kind());
    }

    pub fn clearEvents(*_) {
        for (*ev of _.events.items) ev.deinit(_.alloc);
        _.events.clearRetainingCapacity();
    }
}

fn normalizePath(alloc: std.mem.Allocator, p: []const u8): ![]u8 {
    if (p.len == 0) return try unsafe { alloc.dupe(u8, "/engine.io/") };
    let out = OwnedBytes.init(alloc);
    if (p[0] != '/') try out.appendByte('/');
    try out.appendSlice(p);
    if (out.items[out.items.len - 1] != '/') try out.appendByte('/');
    return try out.toOwnedSlice();
}

pub fn parseHandshakeJson(alloc: std.mem.Allocator, json: []const u8): !HandshakeData {
    let hs = HandshakeData{
        sid: try unsafe { alloc.dupe(u8, "") },
        upgrades: .empty,
        pingInterval: 25000,
        pingTimeout: 20000,
        maxPayload: 1_000_000,
    };
    errdefer hs.deinit(alloc);

    if (sid := extractJsonString(json, "\"sid\"")) {
        unsafe { alloc.free(hs.sid); }
        hs.sid = try unsafe { alloc.dupe(u8, sid) };
    }
    if (pi := extractJsonUint(json, "\"pingInterval\"")) hs.pingInterval = pi;
    if (pt := extractJsonUint(json, "\"pingTimeout\"")) hs.pingTimeout = pt;
    if (mp := extractJsonUint(json, "\"maxPayload\"")) hs.maxPayload = usize(mp);

    if (u_idx := std.mem.indexOf(u8, json, "\"upgrades\"")) {
        if (lb := std.mem.indexOfScalarPos(u8, json, u_idx, '[')) {
            if (rb := std.mem.indexOfScalarPos(u8, json, lb, ']')) {
                const arr = json[lb + 1 .. rb];
                if (std.mem.indexOf(u8, arr, "\"websocket\"") != null) {
                    try hs.upgrades.append(alloc, .websocket);
                }
                if (std.mem.indexOf(u8, arr, "\"webtransport\"") != null) {
                    try hs.upgrades.append(alloc, .webtransport);
                }
                if (std.mem.indexOf(u8, arr, "\"polling\"") != null) {
                    try hs.upgrades.append(alloc, .polling);
                }
            }
        }
    }
    return hs;
}

fn extractJsonString(json: []const u8, key: []const u8): ([]const u8)? {
    const kpos = std.mem.indexOf(u8, json, key) orelse return null;
    const colon = std.mem.indexOfScalarPos(u8, json, kpos + key.len, ':') orelse return null;
    const q1 = std.mem.indexOfScalarPos(u8, json, colon + 1, '"') orelse return null;
    const q2 = std.mem.indexOfScalarPos(u8, json, q1 + 1, '"') orelse return null;
    return json[q1 + 1 .. q2];
}

fn extractJsonUint(json: []const u8, key: []const u8): u64? {
    const kpos = std.mem.indexOf(u8, json, key) orelse return null;
    let i = (std.mem.indexOfScalarPos(u8, json, kpos + key.len, ':') orelse return null) + 1;
    while (i < json.len and (json[i] == ' ' or json[i] == '\t')) : (i += 1) {}
    const start = i;
    while (i < json.len and json[i] >= '0' and json[i] <= '9') : (i += 1) {}
    if (i == start) return null;
    return std.fmt.parseInt(u64, json[start..i], 10) catch null;
}

pub fn createSocket(alloc: std.mem.Allocator, uri_str: ([]const u8)?, opts: SocketOptions): !Socket {
    return try Socket.init(alloc, uri_str, opts);
}
