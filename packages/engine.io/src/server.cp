// packages/engine.io/src/server.cp
// Engine.IO BaseServer, Server, and uServer: request verification, CORS,
// handshake, session table, transport upgrades, error responses, and cleanup.

import { Packet, PacketType } from "engine.io-parser";
import {
    Base64Id,
    CookieOptions,
    serializeCookie,
    ServerErrorCode,
    ServerRequest,
    ServerResponse,
} from "./contrib.cp";
import { ServerTransportKind } from "./transport.cp";
import { ServerPolling, ServerWebSocket, ServerWebTransport } from "./transports.cp";
import { ServerSocket, ServerActiveTransport, SocketTimingConfig } from "./socket.cp";

const std = @import("std");

pub const CorsOptions = struct {
    enabled: bool = false,
    origin: []const u8 = "*",
    methods: []const u8 = "GET,HEAD,PUT,PATCH,POST,DELETE",
    credentials: bool = false,
    allowedHeaders: ([]const u8)? = null,
};

pub const ServerOptions = struct {
    path: []const u8 = "/engine.io/",
    pingTimeout: u64 = 20000,
    pingInterval: u64 = 25000,
    upgradeTimeout: u64 = 10000,
    maxHttpBufferSize: usize = 1_000_000,
    allowUpgrades: bool = true,
    allowEIO3: bool = false,
    perMessageDeflate: bool = false,
    httpCompression: bool = true,
    transports: []const []const u8 = &.{ "polling", "websocket" },
    cookie: CookieOptions? = null,
    cors: CorsOptions = .{},
    destroyUpgrade: bool = true,
    destroyUpgradeTimeout: u64 = 1000,
};

pub const VerifyResult = union(enum) {
    ok,
    err: ServerErrorCode,
};

pub const ServerEventKind = enum(u8) {
    initial_headers = 0,
    headers = 1,
    connection = 2,
    connection_error = 3,
    close = 4,
};

pub const ServerEvent = struct {
    kind: ServerEventKind,
    sid: []u8,
    detail: []u8,
    code: u8 = 0,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        unsafe { alloc.free(_.sid); }
        unsafe { alloc.free(_.detail); }
    }
};

pub struct BaseServer {
    alloc: std.mem.Allocator,
    opts: ServerOptions,
    id_gen: Base64Id,
    clients: std.ArrayList(*ServerSocket),
    events: std.ArrayList(ServerEvent),
    closed: bool = false,
    is_uws: bool = false,

    pub static fn init(alloc: std.mem.Allocator, opts: ServerOptions): BaseServer {
        return .{
            alloc: alloc,
            opts: opts,
            id_gen: Base64Id.init(0x20260613_E10_4),
            clients: .empty,
            events: .empty,
            closed: false,
            is_uws: false,
        };
    }

    pub fn deinit(*_) {
        for (c of _.clients.items) {
            c.deinit();
            unsafe { _.alloc.destroy(c); }
        }
        _.clients.deinit(_.alloc);
        for (*ev of _.events.items) ev.deinit(_.alloc);
        _.events.deinit(_.alloc);
    }

    pub fn clientsCount(): usize {
        return _.clients.items.len;
    }

    pub fn findClient(sid: []const u8): (*ServerSocket)? {
        for (c of _.clients.items) {
            if (std.mem.eql(u8, c.id, sid)) return c;
        }
        return null;
    }

    pub fn hasTransport(name: []const u8): bool {
        for (t of _.opts.transports) {
            if (std.mem.eql(u8, t, name)) return true;
        }
        return false;
    }

    pub fn upgrades(from_transport: []const u8): !std.ArrayList([]const u8) {
        let out: std.ArrayList([]const u8) = .empty;
        errdefer out.deinit(_.alloc);
        if (!_.opts.allowUpgrades) return out;
        if (std.mem.eql(u8, from_transport, "polling")) {
            if (_.hasTransport("websocket")) try out.append(_.alloc, "websocket");
            if (_.hasTransport("webtransport")) try out.append(_.alloc, "webtransport");
        }
        return out;
    }

    pub fn verify(req: *const ServerRequest, upgrade: bool): VerifyResult {
        const transport = req.getQuery("transport") orelse return .{ .err = .UNKNOWN_TRANSPORT };
        if (!_.hasTransport(transport)) {
            return .{ .err = .UNKNOWN_TRANSPORT };
        }

        // Check origin header sanity (basic header injection guard)
        if (origin := req.getHeader("origin")) {
            if (std.mem.indexOfAny(u8, origin, "\r\n") != null) {
                return .{ .err = .BAD_REQUEST };
            }
        }

        const sid = req.getQuery("sid");
        if (sid != null) {
            const client = _.findClient(sid.?) orelse return .{ .err = .UNKNOWN_SID };
            const tname = client.transport.name();
            if (!upgrade and !std.mem.eql(u8, tname, transport)) {
                return .{ .err = .BAD_REQUEST };
            }
        } else {
            if (!std.mem.eql(u8, req.method, "GET")) {
                return .{ .err = .BAD_HANDSHAKE_METHOD };
            }
            const rev = req.protocolRevision();
            if (rev == 4) {
                return .ok;
            } else if (rev == 3 and _.opts.allowEIO3) {
                return .ok;
            } else {
                return .{ .err = .UNSUPPORTED_PROTOCOL_VERSION };
            }
        }
        return .ok;
    }

    pub fn applyCorsHeaders(*_, req: *const ServerRequest, res: *ServerResponse): !void {
        if (!_.opts.cors.enabled) return;
        const req_origin = req.getHeader("origin") orelse _.opts.cors.origin;
        const allow_origin = if (std.mem.eql(u8, _.opts.cors.origin, "*")) "*" else req_origin;
        try res.setHeader("Access-Control-Allow-Origin", allow_origin);
        try res.setHeader("Access-Control-Allow-Methods", _.opts.cors.methods);
        if (_.opts.cors.credentials) {
            try res.setHeader("Access-Control-Allow-Credentials", "true");
        }
        if (ah := _.opts.cors.allowedHeaders) {
            try res.setHeader("Access-Control-Allow-Headers", ah);
        }
    }

    pub fn sendErrorMessage(*_, res: *ServerResponse, code: ServerErrorCode): !void {
        try res.setHeader("Content-Type", "application/json");
        res.writeHead(400);
        let buf: [160]u8 = undefined;
        const body = std.fmt.bufPrint(&buf, "{{\"code\":{d},\"message\":\"{s}\"}}", .{ code.code(), code.message() }) catch "{\"code\":3,\"message\":\"Bad request\"}";
        try res.end(body);
        try _.events.append(_.alloc, .{
            kind: .connection_error,
            sid: try unsafe { _.alloc.dupe(u8, "") },
            detail: try unsafe { _.alloc.dupe(u8, code.message()) },
            code: code.code(),
        });
    }

    pub fn handshake(*_, transport_name: []const u8, req: *ServerRequest, res: (*ServerResponse)?, now_ms: i64): !*ServerSocket {
        const sid = try _.id_gen.generateId(_.alloc);
        defer { unsafe { _.alloc.free(sid); } }

        const rev = req.protocolRevision();
        const proto: u8 = if (rev == 3) 3 else 4;
        const timing = SocketTimingConfig{
            pingInterval: _.opts.pingInterval,
            pingTimeout: _.opts.pingTimeout,
            upgradeTimeout: _.opts.upgradeTimeout,
            maxHttpBufferSize: _.opts.maxHttpBufferSize,
            allowUpgrades: _.opts.allowUpgrades,
        };

        let sock_ptr = try unsafe { _.alloc.create(ServerSocket) };
        errdefer { unsafe { _.alloc.destroy(sock_ptr); } }
        sock_ptr.* = try ServerSocket.init(_.alloc, sid, proto, req.remoteAddress, timing);
        errdefer sock_ptr.deinit();

        if (std.mem.eql(u8, transport_name, "polling")) {
            if (j := req.getQuery("j")) {
                let jp = try ServerPolling.initJsonp(_.alloc, proto, _.opts.maxHttpBufferSize, j);
                try jp.base.setSid(sid);
                sock_ptr.setTransport(.{ .polling = jp });
            } else if (_.is_uws) {
                let up = ServerPolling.initUws(_.alloc, proto, _.opts.maxHttpBufferSize);
                try up.base.setSid(sid);
                sock_ptr.setTransport(.{ .polling = up });
            } else {
                let sp = ServerPolling.init(_.alloc, proto, _.opts.maxHttpBufferSize);
                try sp.base.setSid(sid);
                sock_ptr.setTransport(.{ .polling = sp });
            }
        } else if (std.mem.eql(u8, transport_name, "websocket")) {
            let ws = if (_.is_uws)
                ServerWebSocket.initUws(_.alloc, proto, _.opts.maxHttpBufferSize)
            else
                ServerWebSocket.init(_.alloc, proto, _.opts.maxHttpBufferSize);
            try ws.base.setSid(sid);
            sock_ptr.setTransport(.{ .websocket = ws });
        } else if (std.mem.eql(u8, transport_name, "webtransport")) {
            let wt = ServerWebTransport.init(_.alloc, proto, _.opts.maxHttpBufferSize);
            try wt.base.setSid(sid);
            sock_ptr.setTransport(.{ .webtransport = wt });
        } else {
            return error.UnknownTransport;
        }

        if (r := res) {
            if (copts := _.opts.cookie) {
                const cookie_val = try serializeCookie(_.alloc, copts.name, sid, copts);
                defer { unsafe { _.alloc.free(cookie_val); } }
                try r.setHeader("Set-Cookie", cookie_val);
            }
            try _.events.append(_.alloc, .{
                kind: .initial_headers,
                sid: try unsafe { _.alloc.dupe(u8, sid) },
                detail: try unsafe { _.alloc.dupe(u8, transport_name) },
                code: 0,
            });
        }

        let ups = try _.upgrades(transport_name);
        defer ups.deinit(_.alloc);

        try _.clients.append(_.alloc, sock_ptr);
        try sock_ptr.onOpen(ups.items, now_ms);

        // If polling request, immediately bind and flush handshake packet
        if (r := res) {
            switch (sock_ptr.transport) {
                .polling => |*p| {
                    try p.onRequest(req, r);
                    try sock_ptr.flush(r);
                },
                else => {
                    try sock_ptr.flush(null);
                },
            }
        } else {
            try sock_ptr.flush(null);
        }

        try _.events.append(_.alloc, .{
            kind: .connection,
            sid: try unsafe { _.alloc.dupe(u8, sid) },
            detail: try unsafe { _.alloc.dupe(u8, transport_name) },
            code: 0,
        });
        return sock_ptr;
    }

    pub fn handleRequest(*_, req: *ServerRequest, res: *ServerResponse, now_ms: i64): !void {
        try _.applyCorsHeaders(req, res);
        if (std.mem.eql(u8, req.method, "OPTIONS")) {
            res.writeHead(204);
            try res.end("");
            return;
        }

        switch (_.verify(req, false)) {
            .err => |code| {
                try _.sendErrorMessage(res, code);
                return;
            },
            .ok => {},
        }

        if (sid := req.getQuery("sid")) {
            if (client := _.findClient(sid)) {
                switch (client.transport) {
                    .polling => |*p| {
                        try p.onRequest(req, res);
                        // Forward decoded packets from transport to socket
                        for (ev of p.base.events.items) {
                            if (ev.kind == .packet) {
                                const pkt = Packet{
                                    packetType: ev.packet_type,
                                    data: if (ev.data.len > 0) .{ .text = ev.data } else .none,
                                    owned: false,
                                };
                                try client.onPacket(pkt, now_ms, res);
                            }
                        }
                        p.base.clearEvents();
                        try client.flush(res);
                    },
                    else => {
                        try _.sendErrorMessage(res, .BAD_REQUEST);
                    },
                }
            } else {
                try _.sendErrorMessage(res, .UNKNOWN_SID);
            }
        } else {
            const transport = req.getQuery("transport") orelse "polling";
            * = try _.handshake(transport, req, res, now_ms);
        }
    }

    pub fn handleUpgrade(*_, req: *ServerRequest, now_ms: i64): !(*ServerSocket)? {
        switch (_.verify(req, true)) {
            .err => |code| {
                try _.events.append(_.alloc, .{
                    kind: .connection_error,
                    sid: try unsafe { _.alloc.dupe(u8, "") },
                    detail: try unsafe { _.alloc.dupe(u8, code.message()) },
                    code: code.code(),
                });
                return null;
            },
            .ok => {},
        }

        const transport = req.getQuery("transport") orelse "websocket";
        if (sid := req.getQuery("sid")) {
            const client = _.findClient(sid) orelse return null;
            if (client.upgraded or client.upgrading) return null;
            const rev = client.protocol;
            let ws = if (_.is_uws)
                ServerWebSocket.initUws(_.alloc, rev, _.opts.maxHttpBufferSize)
            else
                ServerWebSocket.init(_.alloc, rev, _.opts.maxHttpBufferSize);
            try ws.base.setSid(sid);
            const ok = try client.maybeUpgrade(.{ .websocket = ws }, "probe", now_ms);
            return if (ok) client else null;
        } else {
            return try _.handshake(transport, req, null, now_ms);
        }
    }

    pub fn removeClient(*_, sid: []const u8): bool {
        let i: usize = 0;
        while (i < _.clients.items.len) {
            if (std.mem.eql(u8, _.clients.items[i].id, sid)) {
                const ptr = _.clients.orderedRemove(i);
                ptr.deinit();
                unsafe { _.alloc.destroy(ptr); }
                return true;
            }
            i += 1;
        }
        return false;
    }

    pub fn close(*_): !void {
        if (_.closed) return;
        _.closed = true;
        for (c of _.clients.items) {
            try c.close(true);
            c.deinit();
            unsafe { _.alloc.destroy(c); }
        }
        _.clients.clearRetainingCapacity();
        try _.events.append(_.alloc, .{
            kind: .close,
            sid: try unsafe { _.alloc.dupe(u8, "") },
            detail: try unsafe { _.alloc.dupe(u8, "server closed") },
            code: 0,
        });
    }
}

pub struct Server {
    base: BaseServer,
    port: u16 = 0,
    attached: bool = false,

    pub static fn init(alloc: std.mem.Allocator, opts: ServerOptions): Server {
        return .{
            base: BaseServer.init(alloc, opts),
            port: 0,
            attached: false,
        };
    }

    pub fn deinit(*_) {
        _.base.deinit();
    }

    pub fn clientsCount(): usize {
        return _.base.clientsCount();
    }

    pub fn handleRequest(*_, req: *ServerRequest, res: *ServerResponse, now_ms: i64): !void {
        try _.base.handleRequest(req, res, now_ms);
    }

    pub fn handleUpgrade(*_, req: *ServerRequest, now_ms: i64): !(*ServerSocket)? {
        return try _.base.handleUpgrade(req, now_ms);
    }

    pub fn close(*_): !void {
        try _.base.close();
    }
}

pub struct uServer {
    base: BaseServer,

    pub static fn init(alloc: std.mem.Allocator, opts: ServerOptions): uServer {
        let b = BaseServer.init(alloc, opts);
        b.is_uws = true;
        return .{ base: b };
    }

    pub fn deinit(*_) {
        _.base.deinit();
    }

    pub fn clientsCount(): usize {
        return _.base.clientsCount();
    }

    pub fn handleRequest(*_, req: *ServerRequest, res: *ServerResponse, now_ms: i64): !void {
        try _.base.handleRequest(req, res, now_ms);
    }

    pub fn handleUpgrade(*_, req: *ServerRequest, now_ms: i64): !(*ServerSocket)? {
        return try _.base.handleUpgrade(req, now_ms);
    }

    pub fn close(*_): !void {
        try _.base.close();
    }
}

pub fn listen(alloc: std.mem.Allocator, port: u16, opts: ServerOptions): Server {
    let srv = Server.init(alloc, opts);
    srv.port = port;
    srv.attached = true;
    return srv;
}

pub fn attach(alloc: std.mem.Allocator, opts: ServerOptions): Server {
    let srv = Server.init(alloc, opts);
    srv.attached = true;
    return srv;
}
