// packages/socket.io/src/server.cp
// Socket.IO v4 Server: namespace routing (`of`, dynamic ParentNamespace),
// Engine.IO integration, client connection lifecycle, broadcast proxies,
// `socketsJoin`/`socketsLeave`/`disconnectSockets`/`fetchSockets`/`serverSideEmit`,
// `listen`, `attach`, `attachApp`, and `close`.

import {
    ServerOptions as EngineOptions,
    BaseServer,
    ServerRequest,
    ServerResponse,
} from "engine.io";
import {
    Handshake,
    DisconnectReason,
    ConnectionStateRecoveryOptions,
    StrictEventEmitter,
} from "./types.cp";
import { BroadcastOperator, RemoteSocket } from "./broadcast_operator.cp";
import { Socket } from "./socket.cp";
import { Client } from "./client.cp";
import { Namespace } from "./namespace.cp";
import { ParentNamespace } from "./parent_namespace.cp";
import { UwsAdapterPatch, resolveClientAsset } from "./uws.cp";

const std = @import("std");

import { OwnedBytes } from "cap:col";

pub const ServerOptions = struct {
    path: []const u8 = "/socket.io",
    serveClient: bool = true,
    connectTimeout: u64 = 45000,
    cleanupEmptyChildNamespaces: bool = false,
    connectionStateRecovery: ConnectionStateRecoveryOptions = .{},
    engine: EngineOptions = .{ path: "/socket.io/" },
};

pub struct Server {
    alloc: std.mem.Allocator,
    opts: ServerOptions,
    _path: []u8,
    _serveClient: bool,
    _connectTimeout: u64,
    eio: BaseServer,
    nsps: std.ArrayList(*Namespace),
    parentNsps: std.ArrayList(*ParentNamespace),
    clients: std.ArrayList(*Client),
    emitter: StrictEventEmitter,
    uws_patch: UwsAdapterPatch,
    port: u16 = 0,
    attached: bool = false,
    closed: bool = false,

    pub static fn init(alloc: std.mem.Allocator, opts: ServerOptions): !Server {
        const norm_path = try stripTrailingSlash(alloc, opts.path);
        errdefer { unsafe { alloc.free(norm_path); } }

        let eio_opts = opts.engine;
        eio_opts.path = opts.path;

        let srv = Server{
            alloc: alloc,
            opts: opts,
            _path: norm_path,
            _serveClient: opts.serveClient,
            _connectTimeout: opts.connectTimeout,
            eio: BaseServer.init(alloc, eio_opts),
            nsps: .empty,
            parentNsps: .empty,
            clients: .empty,
            emitter: StrictEventEmitter.init(alloc),
            uws_patch: UwsAdapterPatch.init(alloc),
            port: 0,
            attached: false,
            closed: false,
        };
        errdefer srv.deinit();

        // Always create the default "/" namespace
        * = try srv.of("/");
        return srv;
    }

    pub fn deinit(*_) {
        unsafe { _.alloc.free(_.path_slice()); }
        _.eio.deinit();
        for (n of _.nsps.items) {
            n.deinit();
            unsafe { _.alloc.destroy(n); }
        }
        _.nsps.deinit(_.alloc);
        for (p of _.parentNsps.items) {
            p.deinit();
            unsafe { _.alloc.destroy(p); }
        }
        _.parentNsps.deinit(_.alloc);
        for (c of _.clients.items) {
            c.deinit();
            unsafe { _.alloc.destroy(c); }
        }
        _.clients.deinit(_.alloc);
        _.emitter.deinit();
        _.uws_patch.deinit();
    }

    fn path_slice(): []u8 {
        return _._path;
    }

    pub fn path(): []const u8 {
        return _._path;
    }

    pub fn setPath(*_, v: []const u8): !void {
        const next = try stripTrailingSlash(_.alloc, v);
        unsafe { _.alloc.free(_._path); }
        _._path = next;
    }

    pub fn serveClient(): bool {
        return _._serveClient;
    }

    pub fn setServeClient(*_, v: bool) {
        _._serveClient = v;
    }

    pub fn connectTimeout(): u64 {
        return _._connectTimeout;
    }

    pub fn setConnectTimeout(*_, ms: u64) {
        _._connectTimeout = ms;
    }

    pub fn sockets(*_): *Namespace {
        return _.nsps.items[0];
    }

    pub fn of(*_, name: []const u8): !*Namespace {
        let norm: []u8 = undefined;
        if (name.len == 0) {
            norm = try unsafe { _.alloc.dupe(u8, "/") };
        } else if (name[0] != '/') {
            let b = OwnedBytes.init(_.alloc);
            try b.appendByte('/');
            try b.appendSlice(name);
            norm = try b.toOwnedSlice();
        } else {
            norm = try unsafe { _.alloc.dupe(u8, name) };
        }
        defer { unsafe { _.alloc.free(norm); } }

        for (n of _.nsps.items) {
            if (std.mem.eql(u8, n.name, norm)) return n;
        }

        // Check parent dynamic namespaces
        for (pn of _.parentNsps.items) {
            if (pn.matches(norm)) {
                const child = try pn.createChild(norm);
                * = try _.emitter.emitRecord("new_namespace", norm, "/", null);
                return child;
            }
        }

        let ptr = try unsafe { _.alloc.create(Namespace) };
        errdefer { unsafe { _.alloc.destroy(ptr); } }
        ptr.* = try Namespace.init(_.alloc, norm, _.opts.connectionStateRecovery);
        try _.nsps.append(_.alloc, ptr);
        * = try _.emitter.emitRecord("new_namespace", norm, "/", null);
        return ptr;
    }

    pub fn ofDynamic(*_, prefix: []const u8): !*ParentNamespace {
        for (pn of _.parentNsps.items) {
            if (std.mem.eql(u8, pn.pattern_prefix, prefix)) return pn;
        }
        let ptr = try unsafe { _.alloc.create(ParentNamespace) };
        errdefer { unsafe { _.alloc.destroy(ptr); } }
        ptr.* = try ParentNamespace.init(_.alloc, prefix, _.opts.connectionStateRecovery);
        try _.parentNsps.append(_.alloc, ptr);
        return ptr;
    }

    pub fn onConnection(*_, engine_sid: []const u8, remote_addr: []const u8, now_ms: i64): !*Client {
        let ptr = try unsafe { _.alloc.create(Client) };
        errdefer { unsafe { _.alloc.destroy(ptr); } }
        ptr.* = try Client.init(_.alloc, engine_sid, remote_addr, _._connectTimeout, now_ms);
        try _.clients.append(_.alloc, ptr);
        return ptr;
    }

    pub fn connectClientToNamespace(*_, client: *Client, nsp_name: []const u8, move handshake: Handshake, now_ms: i64): !(*Socket)? {
        const nsp = try _.of(nsp_name);
        const sock_opt = try nsp.addSocket(client.id, move handshake, now_ms);
        if (sock := sock_opt) {
            try client.bindNamespace(nsp.name, sock.id);
            return sock;
        } else {
            const err_wire = try client.encodeConnectError(nsp.name, "Invalid namespace or unauthorized");
            unsafe { _.alloc.free(err_wire); }
            return null;
        }
    }

    pub fn handleHttpRequest(*_, req: *ServerRequest, res: *ServerResponse, now_ms: i64): !bool {
        if (_._serveClient) {
            if (asset := resolveClientAsset(req.path, _._path)) {
                try res.setHeader("Content-Type", asset.content_type);
                try res.setHeader("ETag", asset.etag);
                res.writeHead(200);
                try res.end("// socket.io client bundle stub");
                return true;
            }
        }
        try _.eio.handleRequest(req, res, now_ms);
        return true;
    }

    pub fn listen(*_, port: u16): *Server {
        _.port = port;
        _.attached = true;
        return _;
    }

    pub fn attach(*_): *Server {
        _.attached = true;
        return _;
    }

    pub fn attachApp(*_): *Server {
        _.attached = true;
        _.eio.is_uws = true;
        _.uws_patch.patchAdapter();
        return _;
    }

    // Proxy methods to default "/" namespace
    pub fn emit(*_, event: []const u8, payload: []const u8): !usize {
        return try _.sockets().emit(event, payload);
    }

    pub fn to(*_, room: []const u8): !BroadcastOperator {
        return try _.sockets().to(room);
    }

    pub fn except(*_, room: []const u8): !BroadcastOperator {
        return try _.sockets().except(room);
    }

    pub fn useRequireAuth(*_, mw_name: []const u8, auth_key: []const u8, expected: ([]const u8)?): !void {
        try _.sockets().useRequireAuth(mw_name, auth_key, expected);
    }

    pub fn socketsJoin(*_, room: []const u8): !usize {
        return try _.sockets().socketsJoin(room, null);
    }

    pub fn socketsLeave(*_, room: []const u8): usize {
        return _.sockets().socketsLeave(room, null);
    }

    pub fn disconnectSockets(*_, close_underlying: bool): !usize {
        return try _.sockets().disconnectSockets(close_underlying, null);
    }

    pub fn fetchSockets(*_): !std.ArrayList(RemoteSocket) {
        return try _.sockets().fetchSockets(null);
    }

    pub fn serverSideEmit(*_, event: []const u8, payload: []const u8): !void {
        try _.sockets().serverSideEmit(event, payload);
    }

    pub fn namespaceCount(): usize {
        return _.nsps.items.len;
    }

    pub fn clientCount(): usize {
        return _.clients.items.len;
    }

    pub fn close(*_): !void {
        if (_.closed) return;
        _.closed = true;
        for (n of _.nsps.items) {
            * = try n.disconnectSockets(true, null);
        }
        for (c of _.clients.items) {
            c.close(.forced_server_close);
        }
        try _.eio.close();
        _.uws_patch.restoreAdapter();
    }
}

fn stripTrailingSlash(alloc: std.mem.Allocator, p: []const u8): ![]u8 {
    if (p.len == 0) return try unsafe { alloc.dupe(u8, "/socket.io") };
    let end = p.len;
    while (end > 1 and p[end - 1] == '/') {
        end -= 1;
    }
    return try unsafe { alloc.dupe(u8, p[0..end]) };
}
