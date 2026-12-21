// packages/engine.io-client/src/transport.cp
// Base Transport abstraction, TransportError, options, URI builder,
// and event recording for Engine.IO v4 client.

import { Packet, PacketType, BinaryType, decodePacket } from "engine.io-parser";
import { QueryParam, encodeQueryString, randomString } from "./contrib.cp";

const std = @import("std");

import { OwnedBytes } from "cap:col";

pub const TransportReadyState = enum(u8) {
    opening = 0,
    open = 1,
    closing = 2,
    closed = 3,
    paused = 4,

    pub fn toString(): []const u8 {
        return switch (_) {
            .opening => "opening",
            .open => "open",
            .closing => "closing",
            .closed => "closed",
            .paused => "paused",
        };
    }
};

pub const TransportKind = enum(u8) {
    polling = 0,
    websocket = 1,
    webtransport = 2,

    pub fn toName(): []const u8 {
        return switch (_) {
            .polling => "polling",
            .websocket => "websocket",
            .webtransport => "webtransport",
        };
    }

    pub fn fromName(name: []const u8): TransportKind? {
        if (std.mem.eql(u8, name, "polling")) return .polling;
        if (std.mem.eql(u8, name, "websocket")) return .websocket;
        if (std.mem.eql(u8, name, "webtransport")) return .webtransport;
        return null;
    }
};

pub const TransportError = struct {
    message: []u8,
    description: []u8,
    code: i32 = 0,
    transport_name: []const u8 = "",

    pub fn init(alloc: std.mem.Allocator, msg: []const u8, desc: []const u8, code: i32, tname: []const u8): !TransportError {
        return .{
            message: try unsafe { alloc.dupe(u8, msg) },
            description: try unsafe { alloc.dupe(u8, desc) },
            code: code,
            transport_name: tname,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        unsafe { alloc.free(_.message); }
        unsafe { alloc.free(_.description); }
    }
};

pub const HeaderPair = struct {
    name: []u8,
    value: []u8,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        unsafe { alloc.free(_.name); }
        unsafe { alloc.free(_.value); }
    }
};

pub const TransportOptions = struct {
    hostname: []const u8 = "localhost",
    port: u16 = 80,
    secure: bool = false,
    path: []const u8 = "/engine.io/",
    timestampRequests: bool = false,
    timestampParam: []const u8 = "t",
    withCredentials: bool = false,
    forceBase64: bool = false,
    binaryType: BinaryType = .arraybuffer,
    protocols: []const []const u8 = &.{},
    requestTimeout: u64 = 0,
    extraHeaders: []const HeaderPair = &.{},
    sid: ([]const u8)? = null,
    eio_protocol: u8 = 4,
    ipv6: bool = false,
};

pub const TransportEventKind = enum(u8) {
    open = 0,
    packet = 1,
    drain = 2,
    err = 3,
    close = 4,
    poll = 5,
    pollComplete = 6,
};

pub const TransportEvent = struct {
    kind: TransportEventKind,
    packet_type: PacketType = .noop,
    data: []u8,
    code: i32 = 0,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        unsafe { alloc.free(_.data); }
    }
};

pub struct Transport {
    alloc: std.mem.Allocator,
    kind: TransportKind,
    opts: TransportOptions,
    readyState: TransportReadyState = .closed,
    writable: bool = false,
    supportsBinary: bool = true,
    query: std.ArrayList(QueryParam),
    events: std.ArrayList(TransportEvent),
    sent_wire: std.ArrayList([]u8),
    seq_counter: u64 = 1,

    pub static fn init(alloc: std.mem.Allocator, kind: TransportKind, opts: TransportOptions): Transport {
        return .{
            alloc: alloc,
            kind: kind,
            opts: opts,
            readyState: .closed,
            writable: false,
            supportsBinary: !opts.forceBase64,
            query: .empty,
            events: .empty,
            sent_wire: .empty,
            seq_counter: 1,
        };
    }

    pub fn deinit(*_) {
        for (*q of _.query.items) q.deinit(_.alloc);
        _.query.deinit(_.alloc);
        for (*ev of _.events.items) ev.deinit(_.alloc);
        _.events.deinit(_.alloc);
        for (w of _.sent_wire.items) unsafe { _.alloc.free(w); }
        _.sent_wire.deinit(_.alloc);
    }

    pub fn name(): []const u8 {
        return _.kind.toName();
    }

    pub fn setQueryParam(*_, key: []const u8, value: []const u8): !void {
        for (*q of _.query.items) {
            if (std.mem.eql(u8, q.key, key)) {
                unsafe { _.alloc.free(q.value); }
                q.value = try unsafe { _.alloc.dupe(u8, value) };
                return;
            }
        }
        const k = try unsafe { _.alloc.dupe(u8, key) };
        errdefer { unsafe { _.alloc.free(k); } }
        const v = try unsafe { _.alloc.dupe(u8, value) };
        try _.query.append(_.alloc, .{ key: k, value: v });
    }

    pub fn emitEvent(*_, kind: TransportEventKind, ptype: PacketType, data: []const u8, code: i32): !void {
        try _.events.append(_.alloc, .{
            kind: kind,
            packet_type: ptype,
            data: try unsafe { _.alloc.dupe(u8, data) },
            code: code,
        });
    }

    pub fn onError(*_, reason: []const u8, code: i32): !void {
        try _.emitEvent(.err, .error_type, reason, code);
    }

    pub fn open(*_): !void {
        if (_.readyState == .closed or _.readyState == .opening) {
            _.readyState = .opening;
        }
    }

    pub fn close(*_): !void {
        if (_.readyState == .opening or _.readyState == .open or _.readyState == .paused) {
            _.readyState = .closing;
            try _.onClose("transport close");
        }
    }

    pub fn onOpen(*_): !void {
        _.readyState = .open;
        _.writable = true;
        try _.emitEvent(.open, .open, "", 0);
    }

    pub fn onData(*_, raw: []const u8, is_binary: bool): !void {
        const pkt = if (is_binary)
            try decodePacket(_.alloc, .{ .binary = raw }, _.opts.binaryType)
        else
            try decodePacket(_.alloc, .{ .text = raw }, _.opts.binaryType);
        defer pkt.deinit(_.alloc);
        try _.onPacket(pkt);
    }

    pub fn onPacket(*_, pkt: Packet): !void {
        const payload = switch (pkt.data) {
            .none => "",
            .text => |t| t,
            .binary => |b| b,
        };
        try _.emitEvent(.packet, pkt.packetType, payload, 0);
    }

    pub fn onClose(*_, reason: []const u8): !void {
        if (_.readyState == .closed) return;
        _.readyState = .closed;
        _.writable = false;
        try _.emitEvent(.close, .close, reason, 0);
    }

    pub fn buildUri(*_, schema: []const u8): ![]u8 {
        let params: std.ArrayList(QueryParam) = .empty;
        defer {
            for (*q of params.items) q.deinit(_.alloc);
            params.deinit(_.alloc);
        }

        // Copy user query params
        for (q of _.query.items) {
            try params.append(_.alloc, .{
                key: try unsafe { _.alloc.dupe(u8, q.key) },
                value: try unsafe { _.alloc.dupe(u8, q.value) },
            });
        }

        // EIO protocol version
        let eio_buf: [8]u8 = undefined;
        const eio_str = std.fmt.bufPrint(&eio_buf, "{d}", .{_.opts.eio_protocol}) catch "4";
        try appendOrReplaceParam(_.alloc, &params, "EIO", eio_str);
        try appendOrReplaceParam(_.alloc, &params, "transport", _.name());
        if (sid := _.opts.sid) {
            try appendOrReplaceParam(_.alloc, &params, "sid", sid);
        }
        if (_.opts.timestampRequests) {
            _.seq_counter += 1;
            const ts = try randomString(_.alloc, _.seq_counter * 1000003);
            defer { unsafe { _.alloc.free(ts); } }
            try appendOrReplaceParam(_.alloc, &params, _.opts.timestampParam, ts);
        }
        if (!_.supportsBinary) {
            try appendOrReplaceParam(_.alloc, &params, "b64", "1");
        }

        const qs = try encodeQueryString(_.alloc, params.items);
        defer { unsafe { _.alloc.free(qs); } }

        let out = OwnedBytes.init(_.alloc);

        try out.appendSlice(schema);
        try out.appendSlice("://");
        if (_.opts.ipv6) {
            try out.appendByte('[');
            try out.appendSlice(_.opts.hostname);
            try out.appendByte(']');
        } else {
            try out.appendSlice(_.opts.hostname);
        }

        const is_default_port = (_.opts.secure and _.opts.port == 443) or (!_.opts.secure and _.opts.port == 80);
        if (!is_default_port and _.opts.port != 0) {
            let pbuf: [12]u8 = undefined;
            const pstr = std.fmt.bufPrint(&pbuf, ":{d}", .{_.opts.port}) catch "";
            try out.appendSlice(pstr);
        }

        try out.appendSlice(_.opts.path);
        if (qs.len > 0) {
            try out.appendByte('?');
            try out.appendSlice(qs);
        }
        return try out.toOwnedSlice();
    }

    pub fn clearEvents(*_) {
        for (*ev of _.events.items) ev.deinit(_.alloc);
        _.events.clearRetainingCapacity();
    }
}

fn appendOrReplaceParam(alloc: std.mem.Allocator, list: *std.ArrayList(QueryParam), key: []const u8, value: []const u8): !void {
    for (*q of list.items) {
        if (std.mem.eql(u8, q.key, key)) {
            unsafe { alloc.free(q.value); }
            q.value = try unsafe { alloc.dupe(u8, value) };
            return;
        }
    }
    const k = try unsafe { alloc.dupe(u8, key) };
    errdefer { unsafe { alloc.free(k); } }
    const v = try unsafe { alloc.dupe(u8, value) };
    try list.append(alloc, .{ key: k, value: v });
}
