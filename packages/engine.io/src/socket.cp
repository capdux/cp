// packages/engine.io/src/socket.cp
// Server-side Engine.IO Socket: handshake payload generation, ping/pong
// heartbeat scheduling, transport upgrade (probe + noop + upgrade),
// writeBuffer flushing, and close lifecycle.

import { Packet, PacketType } from "engine.io-parser";
import { ServerResponse } from "./contrib.cp";
import { ServerTransportKind } from "./transport.cp";
import { ServerPolling, ServerWebSocket, ServerWebTransport } from "./transports.cp";

const std = @import("std");

import { OwnedBytes } from "cap:col";

pub const ServerSocketReadyState = enum(u8) {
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

pub const ServerSocketEventKind = enum(u8) {
    open = 0,
    data = 1,
    message = 2,
    packet = 3,
    packetCreate = 4,
    heartbeat = 5,
    upgrading = 6,
    upgrade = 7,
    upgradeError = 8,
    flush = 9,
    drain = 10,
    close = 11,
    err = 12,
};

pub const ServerSocketEvent = struct {
    kind: ServerSocketEventKind,
    data: []u8,
    detail: []u8,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        unsafe { alloc.free(_.data); }
        unsafe { alloc.free(_.detail); }
    }
};

pub const ServerQueuedPacket = struct {
    packetType: PacketType,
    data: []u8,
    is_binary: bool = false,
    compress: bool = true,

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

pub const ServerActiveTransport = union(enum) {
    none,
    polling: ServerPolling,
    websocket: ServerWebSocket,
    webtransport: ServerWebTransport,

    pub fn deinit(*_) {
        switch (_.*) {
            .none => {},
            .polling => |*p| p.deinit(),
            .websocket => |*w| w.deinit(),
            .webtransport => |*wt| wt.deinit(),
        }
    }

    pub fn kind(): ServerTransportKind? {
        return switch (_) {
            .none => null,
            .polling => |p| p.base.kind,
            .websocket => |w| w.base.kind,
            .webtransport => |wt| wt.base.kind,
        };
    }

    pub fn name(): []const u8 {
        return switch (_) {
            .none => "none",
            .polling => |p| p.base.name(),
            .websocket => |w| w.base.name(),
            .webtransport => |wt| wt.base.name(),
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

    pub fn sentFramesCount(): usize {
        return switch (_) {
            .none => 0,
            .polling => |p| p.base.sent_frames.items.len,
            .websocket => |w| w.base.sent_frames.items.len,
            .webtransport => |wt| wt.base.sent_frames.items.len,
        };
    }
};

pub const SocketTimingConfig = struct {
    pingInterval: u64 = 25000,
    pingTimeout: u64 = 20000,
    upgradeTimeout: u64 = 10000,
    maxHttpBufferSize: usize = 1_000_000,
    allowUpgrades: bool = true,
};

pub struct ServerSocket {
    alloc: std.mem.Allocator,
    id: []u8,
    protocol: u8 = 4,
    remoteAddress: []u8,
    readyState: ServerSocketReadyState = .opening,
    upgrading: bool = false,
    upgraded: bool = false,
    timing: SocketTimingConfig,
    next_ping_ms: i64 = 0,
    ping_timeout_ms: i64 = 0,
    upgrade_deadline_ms: i64 = 0,
    transport: ServerActiveTransport = .none,
    writeBuffer: std.ArrayList(ServerQueuedPacket),
    events: std.ArrayList(ServerSocketEvent),

    pub static fn init(
        alloc: std.mem.Allocator,
        id: []const u8,
        protocol: u8,
        remote: []const u8,
        timing: SocketTimingConfig,
    ): !ServerSocket {
        const dup_id = try unsafe { alloc.dupe(u8, id) };
        errdefer { unsafe { alloc.free(dup_id); } }
        const dup_remote = try unsafe { alloc.dupe(u8, remote) };
        return .{
            alloc: alloc,
            id: dup_id,
            protocol: protocol,
            remoteAddress: dup_remote,
            readyState: .opening,
            upgrading: false,
            upgraded: false,
            timing: timing,
            next_ping_ms: 0,
            ping_timeout_ms: 0,
            upgrade_deadline_ms: 0,
            transport: .none,
            writeBuffer: .empty,
            events: .empty,
        };
    }

    pub fn deinit(*_) {
        _.transport.deinit();
        unsafe { _.alloc.free(_.id); }
        unsafe { _.alloc.free(_.remoteAddress); }
        for (*p of _.writeBuffer.items) p.deinit(_.alloc);
        _.writeBuffer.deinit(_.alloc);
        for (*ev of _.events.items) ev.deinit(_.alloc);
        _.events.deinit(_.alloc);
    }

    fn emit(*_, kind: ServerSocketEventKind, data: []const u8, detail: []const u8): !void {
        try _.events.append(_.alloc, .{
            kind: kind,
            data: try unsafe { _.alloc.dupe(u8, data) },
            detail: try unsafe { _.alloc.dupe(u8, detail) },
        });
    }

    pub fn setTransport(*_, transport: ServerActiveTransport) {
        _.transport.deinit();
        _.transport = transport;
    }

    pub fn formatHandshakeJson(upgrades: []const []const u8): ![]u8 {
        let out = OwnedBytes.init(_.alloc);
        try out.appendSlice("{\"sid\":\"");
        try out.appendSlice(_.id);
        try out.appendSlice("\",\"upgrades\":[");
        let idx: usize = 0;
        for (u of upgrades) {
            if (idx > 0) try out.appendByte(',');
            try out.appendByte('"');
            try out.appendSlice(u);
            try out.appendByte('"');
            idx += 1;
        }
        let num_buf: [128]u8 = undefined;
        const tail = std.fmt.bufPrint(
            &num_buf,
            "],\"pingInterval\":{d},\"pingTimeout\":{d},\"maxPayload\":{d}}}",
            .{ _.timing.pingInterval, _.timing.pingTimeout, _.timing.maxHttpBufferSize },
        ) catch "]}";
        try out.appendSlice(tail);
        return try out.toOwnedSlice();
    }

    pub fn onOpen(*_, upgrades: []const []const u8, now_ms: i64): !void {
        _.readyState = .open;
        const hs = try _.formatHandshakeJson(upgrades);
        defer { unsafe { _.alloc.free(hs); } }
        try _.sendPacket(.open, hs, false);
        try _.emit(.open, _.id, _.transport.name());
        if (_.protocol == 3) {
            _.resetPingTimeout(now_ms, _.timing.pingInterval + _.timing.pingTimeout);
        } else {
            _.schedulePing(now_ms);
        }
    }

    pub fn schedulePing(*_, now_ms: i64) {
        _.next_ping_ms = now_ms + i64(_.timing.pingInterval);
    }

    pub fn resetPingTimeout(*_, now_ms: i64, timeout_ms: u64) {
        _.ping_timeout_ms = now_ms + i64(timeout_ms);
    }

    pub fn tick(*_, now_ms: i64, res: (*ServerResponse)?): !bool {
        if (_.readyState != .open) return false;
        if (_.ping_timeout_ms > 0 and now_ms >= _.ping_timeout_ms) {
            try _.onClose("ping timeout", "");
            return true;
        }
        if (_.protocol >= 4 and _.next_ping_ms > 0 and now_ms >= _.next_ping_ms) {
            _.next_ping_ms = 0;
            try _.sendPacket(.ping, "", false);
            try _.flush(res);
            _.resetPingTimeout(now_ms, _.timing.pingTimeout);
        }
        if (_.upgrading and _.upgrade_deadline_ms > 0 and now_ms >= _.upgrade_deadline_ms) {
            _.upgrading = false;
            try _.emit(.upgradeError, "upgrade timeout", "");
        }
        return false;
    }

    pub fn onPacket(*_, pkt: Packet, now_ms: i64, res: (*ServerResponse)?): !void {
        if (_.readyState != .open) return;
        const payload = switch (pkt.data) {
            .none => "",
            .text => |t| t,
            .binary => |b| b,
        };
        try _.emit(.packet, payload, pkt.packetType.toName());

        switch (pkt.packetType) {
            .ping => {
                if (_.protocol == 3) {
                    _.resetPingTimeout(now_ms, _.timing.pingInterval + _.timing.pingTimeout);
                    try _.sendPacket(.pong, payload, false);
                    try _.flush(res);
                    try _.emit(.heartbeat, "", "");
                } else {
                    try _.onError("invalid ping from client in EIO v4");
                }
            },
            .pong => {
                if (_.protocol >= 4) {
                    _.ping_timeout_ms = 0;
                    _.schedulePing(now_ms);
                    try _.emit(.heartbeat, "", "");
                }
            },
            .error_type => {
                try _.onClose("parse error", payload);
            },
            .message => {
                try _.emit(.data, payload, "");
                try _.emit(.message, payload, "");
            },
            .close => {
                try _.onClose("transport close", "");
            },
            else => {},
        }
    }

    pub fn maybeUpgrade(*_, next_transport: ServerActiveTransport, probe_data: []const u8, now_ms: i64): !bool {
        if (!_.timing.allowUpgrades or _.readyState != .open) {
            let tmp = next_transport;
            tmp.deinit();
            return false;
        }
        if (!std.mem.eql(u8, probe_data, "probe")) {
            let tmp = next_transport;
            tmp.deinit();
            try _.emit(.upgradeError, "invalid probe", probe_data);
            return false;
        }
        _.upgrading = true;
        _.upgrade_deadline_ms = now_ms + i64(_.timing.upgradeTimeout);
        try _.emit(.upgrading, next_transport.name(), "");

        // Send pong "probe" on new transport and upgrade
        let upgraded_t = next_transport;
        const pong_pkt: [1]Packet = [.{ packetType: .pong, data: .{ .text = "probe" }, owned: false }];
        switch (upgraded_t) {
            .websocket => |*w| try w.writePackets(pong_pkt[0..]),
            .webtransport => |*wt| try wt.writePackets(pong_pkt[0..]),
            else => {},
        }
        _.setTransport(upgraded_t);
        _.upgrading = false;
        _.upgraded = true;
        _.upgrade_deadline_ms = 0;
        try _.emit(.upgrade, _.transport.name(), "");
        try _.flush(null);
        return true;
    }

    pub fn sendMsg(*_, msg: []const u8): !void {
        try _.sendPacket(.message, msg, false);
    }

    pub fn sendBinary(*_, data: []const u8): !void {
        try _.sendPacket(.message, data, true);
    }

    pub fn sendPacket(*_, ptype: PacketType, data: []const u8, is_binary: bool): !void {
        if (_.readyState == .closing or _.readyState == .closed) return;
        try _.writeBuffer.append(_.alloc, .{
            packetType: ptype,
            data: try unsafe { _.alloc.dupe(u8, data) },
            is_binary: is_binary,
            compress: true,
        });
        try _.emit(.packetCreate, data, ptype.toName());
    }

    pub fn flush(*_, res: (*ServerResponse)?): !void {
        if (_.readyState == .closed or _.writeBuffer.items.len == 0) return;
        if (!_.transport.isWritable()) return;

        let pkts = try unsafe { _.alloc.alloc(Packet, _.writeBuffer.items.len) };
        defer { unsafe { _.alloc.free(pkts); } }
        for (i of 0.._.writeBuffer.items.len) {
            pkts[i] = _.writeBuffer.items[i].toParserPacket();
        }

        switch (_.transport) {
            .polling => |*p| {
                if (r := res) {
                    try p.writePackets(pkts, r);
                } else {
                    return;
                }
            },
            .websocket => |*w| try w.writePackets(pkts),
            .webtransport => |*wt| try wt.writePackets(pkts),
            .none => {
                return;
            },
        }

        for (*qp of _.writeBuffer.items) qp.deinit(_.alloc);
        _.writeBuffer.clearRetainingCapacity();
        try _.emit(.flush, "", "");
        try _.emit(.drain, "", "");
    }

    pub fn onError(*_, reason: []const u8): !void {
        try _.emit(.err, reason, "");
        try _.onClose("transport error", reason);
    }

    pub fn close(*_, discard: bool): !void {
        if (_.readyState != .open) return;
        _.readyState = .closing;
        if (discard) {
            switch (_.transport) {
                .polling => |*p| p.base.discard(),
                .websocket => |*w| w.base.discard(),
                .webtransport => |*wt| wt.base.discard(),
                .none => {},
            }
        }
        try _.onClose("forced close", "");
    }

    pub fn onClose(*_, reason: []const u8, desc: []const u8): !void {
        if (_.readyState == .closed) return;
        _.readyState = .closed;
        _.upgrading = false;
        for (*qp of _.writeBuffer.items) qp.deinit(_.alloc);
        _.writeBuffer.clearRetainingCapacity();
        try _.emit(.close, reason, desc);
    }
}
