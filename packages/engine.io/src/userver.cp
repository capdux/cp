// packages/engine.io/src/userver.cp
// uWebSockets.js-compatible ResponseWrapper, corking buffer, backpressure
// tracking, route matcher, and uWS upgrade descriptor for Engine.IO uServer.

import { ServerRequest, ServerResponse, ServerErrorCode } from "./contrib.cp";
import { ServerOptions, BaseServer } from "./server.cp";
import { ServerSocket } from "./socket.cp";

const std = @import("std");

pub const UwsBackpressureState = enum(u8) {
    ok = 0,
    backpressure = 1,
    dropped = 2,
};

pub const UwsUpgradeInfo = struct {
    sec_ws_key: []u8,
    sec_ws_protocol: []u8,
    sec_ws_extensions: []u8,
    url: []u8,
    query: []u8,

    pub static fn fromRequest(alloc: std.mem.Allocator, req: *const ServerRequest): !UwsUpgradeInfo {
        const key = req.getHeader("sec-websocket-key") orelse "";
        const proto = req.getHeader("sec-websocket-protocol") orelse "";
        const ext = req.getHeader("sec-websocket-extensions") orelse "";
        let q: []const u8 = "";
        if (qidx := std.mem.indexOfScalar(u8, req.url, '?')) {
            q = req.url[qidx + 1 ..];
        }
        return .{
            sec_ws_key: try unsafe { alloc.dupe(u8, key) },
            sec_ws_protocol: try unsafe { alloc.dupe(u8, proto) },
            sec_ws_extensions: try unsafe { alloc.dupe(u8, ext) },
            url: try unsafe { alloc.dupe(u8, req.url) },
            query: try unsafe { alloc.dupe(u8, q) },
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        unsafe { alloc.free(_.sec_ws_key); }
        unsafe { alloc.free(_.sec_ws_protocol); }
        unsafe { alloc.free(_.sec_ws_extensions); }
        unsafe { alloc.free(_.url); }
        unsafe { alloc.free(_.query); }
    }
};

pub struct ResponseWrapper {
    alloc: std.mem.Allocator,
    statusCode: u16 = 200,
    statusLine: []const u8 = "200 OK",
    corked: bool = false,
    aborted: bool = false,
    finished: bool = false,
    headers: std.ArrayList(HeaderPair),
    cork_buffer: std.ArrayList(u8),
    flushed_body: std.ArrayList(u8),
    max_backpressure: usize = 1024 * 1024,

    pub const HeaderPair = struct {
        key: []u8,
        val: []u8,

        pub fn deinit(*_, alloc: std.mem.Allocator) {
            unsafe { alloc.free(_.key); }
            unsafe { alloc.free(_.val); }
        }
    };

    pub static fn init(alloc: std.mem.Allocator): ResponseWrapper {
        return .{
            alloc: alloc,
            statusCode: 200,
            statusLine: "200 OK",
            corked: false,
            aborted: false,
            finished: false,
            headers: .empty,
            cork_buffer: .empty,
            flushed_body: .empty,
            max_backpressure: 1024 * 1024,
        };
    }

    pub fn deinit(*_) {
        for (*h of _.headers.items) h.deinit(_.alloc);
        _.headers.deinit(_.alloc);
        _.cork_buffer.deinit(_.alloc);
        _.flushed_body.deinit(_.alloc);
    }

    pub fn writeStatus(*_, code: u16) {
        _.statusCode = code;
        _.statusLine = switch (code) {
            200 => "200 OK",
            204 => "204 No Content",
            400 => "400 Bad Request",
            403 => "403 Forbidden",
            404 => "404 Not Found",
            413 => "413 Payload Too Large",
            500 => "500 Internal Server Error",
            else => "200 OK",
        };
    }

    pub fn writeHeader(*_, key: []const u8, val: []const u8): !void {
        if (_.aborted) return;
        const k = try unsafe { _.alloc.dupe(u8, key) };
        errdefer { unsafe { _.alloc.free(k); } }
        const v = try unsafe { _.alloc.dupe(u8, val) };
        try _.headers.append(_.alloc, .{ key: k, val: v });
    }

    pub fn getHeader(key: []const u8): ([]const u8)? {
        for (h of _.headers.items) {
            if (std.ascii.eqlIgnoreCase(h.key, key)) return h.val;
        }
        return null;
    }

    pub fn cork(*_) {
        _.corked = true;
    }

    pub fn uncork(*_): !void {
        if (!_.corked) return;
        _.corked = false;
        if (!_.aborted and _.cork_buffer.items.len > 0) {
            try _.flushed_body.appendSlice(_.alloc, _.cork_buffer.items);
            _.cork_buffer.clearRetainingCapacity();
        }
    }

    pub fn writeChunk(*_, data: []const u8): !UwsBackpressureState {
        if (_.aborted) return .dropped;
        if (_.getBufferedAmount() + data.len > _.max_backpressure) {
            return .backpressure;
        }
        if (_.corked) {
            try _.cork_buffer.appendSlice(_.alloc, data);
        } else {
            try _.flushed_body.appendSlice(_.alloc, data);
        }
        return .ok;
    }

    pub fn end(*_, data: []const u8): !void {
        if (_.aborted or _.finished) return;
        if (data.len > 0) {
            * = try _.writeChunk(data);
        }
        try _.uncork();
        _.finished = true;
    }

    pub fn abort(*_) {
        _.aborted = true;
        _.cork_buffer.clearRetainingCapacity();
    }

    pub fn getBufferedAmount(): usize {
        return _.cork_buffer.items.len;
    }

    pub fn toServerResponse(*_): !ServerResponse {
        let res = ServerResponse.init(_.alloc);
        errdefer res.deinit();
        res.statusCode = _.statusCode;
        for (h of _.headers.items) {
            try res.setHeader(h.key, h.val);
        }
        try res.end(_.flushed_body.items);
        return res;
    }
}

pub struct UwsAppRouter {
    alloc: std.mem.Allocator,
    base_path: []u8,
    server: BaseServer,
    ws_idle_timeout_sec: u32 = 120,
    max_payload_length: usize = 1_000_000,
    max_backpressure: usize = 1024 * 1024,

    pub static fn init(alloc: std.mem.Allocator, opts: ServerOptions): !UwsAppRouter {
        let b = BaseServer.init(alloc, opts);
        b.is_uws = true;
        return .{
            alloc: alloc,
            base_path: try unsafe { alloc.dupe(u8, opts.path) },
            server: b,
            ws_idle_timeout_sec: 120,
            max_payload_length: opts.maxHttpBufferSize,
            max_backpressure: 1024 * 1024,
        };
    }

    pub fn deinit(*_) {
        unsafe { _.alloc.free(_.base_path); }
        _.server.deinit();
    }

    pub fn matchesPath(req_path: []const u8): bool {
        if (std.mem.eql(u8, req_path, _.base_path)) return true;
        if (_.base_path.len > 1 and _.base_path[_.base_path.len - 1] == '/') {
            const without_slash = _.base_path[0 .. _.base_path.len - 1];
            if (std.mem.eql(u8, req_path, without_slash)) return true;
        }
        return false;
    }

    pub fn dispatchHttp(*_, req: *ServerRequest, wrapper: *ResponseWrapper, now_ms: i64): !void {
        if (!_.matchesPath(req.path)) {
            wrapper.writeStatus(404);
            try wrapper.end("Not Found");
            return;
        }
        let res = ServerResponse.init(_.alloc);
        defer res.deinit();
        try _.server.handleRequest(req, &res, now_ms);

        wrapper.cork();
        wrapper.writeStatus(res.statusCode);
        for (h of res.headers.items) {
            try wrapper.writeHeader(h.name, h.value);
        }
        try wrapper.end(res.body.items);
    }

    pub fn dispatchUpgrade(*_, req: *ServerRequest, now_ms: i64): !(*ServerSocket)? {
        if (!_.matchesPath(req.path)) return null;
        return try _.server.handleUpgrade(req, now_ms);
    }

    pub fn clientsCount(): usize {
        return _.server.clientsCount();
    }

    pub fn close(*_): !void {
        try _.server.close();
    }
}
