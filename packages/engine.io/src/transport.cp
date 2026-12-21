// packages/engine.io/src/transport.cp
// Server-side base Transport state machine for Engine.IO.

import { Packet, PacketType, decodePacket, BinaryType } from "engine.io-parser";
import { decodePacketV3 } from "./parser_v3.cp";

const std = @import("std");

pub const ServerTransportReadyState = enum(u8) {
    open = 0,
    closing = 1,
    closed = 2,

    pub fn toString(): []const u8 {
        return switch (_) {
            .open => "open",
            .closing => "closing",
            .closed => "closed",
        };
    }
};

pub const ServerTransportKind = enum(u8) {
    polling = 0,
    jsonp = 1,
    websocket = 2,
    webtransport = 3,
    uws_polling = 4,
    uws_websocket = 5,

    pub fn toName(): []const u8 {
        return switch (_) {
            .polling, .jsonp, .uws_polling => "polling",
            .websocket, .uws_websocket => "websocket",
            .webtransport => "webtransport",
        };
    }

    pub fn handlesUpgrades(): bool {
        return switch (_) {
            .websocket, .webtransport, .uws_websocket => true,
            .polling, .jsonp, .uws_polling => false,
        };
    }

    pub fn supportsFraming(): bool {
        return switch (_) {
            .websocket, .webtransport, .uws_websocket => true,
            .polling, .jsonp, .uws_polling => false,
        };
    }
};

pub const ServerTransportEventKind = enum(u8) {
    packet = 0,
    drain = 1,
    err = 2,
    close = 3,
    headers = 4,
};

pub const ServerTransportEvent = struct {
    kind: ServerTransportEventKind,
    packet_type: PacketType = .noop,
    data: []u8,
    detail: []u8,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        unsafe { alloc.free(_.data); }
        unsafe { alloc.free(_.detail); }
    }
};

pub struct ServerTransport {
    alloc: std.mem.Allocator,
    kind: ServerTransportKind,
    protocol: u8 = 4,
    sid: ([]u8)? = null,
    readyState: ServerTransportReadyState = .open,
    writable: bool = false,
    discarded: bool = false,
    supportsBinary: bool = true,
    maxHttpBufferSize: usize = 1_000_000,
    events: std.ArrayList(ServerTransportEvent),
    sent_frames: std.ArrayList([]u8),

    pub static fn init(alloc: std.mem.Allocator, kind: ServerTransportKind, protocol: u8, max_http_buf: usize): ServerTransport {
        return .{
            alloc: alloc,
            kind: kind,
            protocol: protocol,
            sid: null,
            readyState: .open,
            writable: kind.supportsFraming(),
            discarded: false,
            supportsBinary: true,
            maxHttpBufferSize: max_http_buf,
            events: .empty,
            sent_frames: .empty,
        };
    }

    pub fn deinit(*_) {
        if (s := _.sid) unsafe { _.alloc.free(s); }
        for (*ev of _.events.items) ev.deinit(_.alloc);
        _.events.deinit(_.alloc);
        for (f of _.sent_frames.items) unsafe { _.alloc.free(f); }
        _.sent_frames.deinit(_.alloc);
    }

    pub fn name(): []const u8 {
        return _.kind.toName();
    }

    pub fn handlesUpgrades(): bool {
        return _.kind.handlesUpgrades();
    }

    pub fn supportsFraming(): bool {
        return _.kind.supportsFraming();
    }

    pub fn setSid(*_, sid: []const u8): !void {
        if (old := _.sid) unsafe { _.alloc.free(old); }
        _.sid = try unsafe { _.alloc.dupe(u8, sid) };
    }

    pub fn discard(*_) {
        _.discarded = true;
    }

    pub fn emitEvent(*_, kind: ServerTransportEventKind, pt: PacketType, data: []const u8, detail: []const u8): !void {
        try _.events.append(_.alloc, .{
            kind: kind,
            packet_type: pt,
            data: try unsafe { _.alloc.dupe(u8, data) },
            detail: try unsafe { _.alloc.dupe(u8, detail) },
        });
    }

    pub fn onPacket(*_, pkt: Packet): !void {
        const payload = switch (pkt.data) {
            .none => "",
            .text => |t| t,
            .binary => |b| b,
        };
        try _.emitEvent(.packet, pkt.packetType, payload, pkt.packetType.toName());
    }

    pub fn onData(*_, data: []const u8, is_binary: bool): !void {
        let pkt: Packet = undefined;
        if (_.protocol == 3) {
            pkt = try decodePacketV3(_.alloc, data, is_binary);
        } else {
            pkt = if (is_binary)
                try decodePacket(_.alloc, .{ .binary = data }, .nodebuffer)
            else
                try decodePacket(_.alloc, .{ .text = data }, .nodebuffer);
        }
        defer pkt.deinit(_.alloc);
        try _.onPacket(pkt);
    }

    pub fn onError(*_, msg: []const u8, desc: []const u8): !void {
        try _.emitEvent(.err, .error_type, msg, desc);
    }

    pub fn onClose(*_): !void {
        if (_.readyState == .closed) return;
        _.readyState = .closed;
        _.writable = false;
        try _.emitEvent(.close, .close, "transport close", "");
    }

    pub fn close(*_): !void {
        if (_.readyState == .closed or _.readyState == .closing) return;
        _.readyState = .closing;
        try _.onClose();
    }

    pub fn clearEvents(*_) {
        for (*ev of _.events.items) ev.deinit(_.alloc);
        _.events.clearRetainingCapacity();
    }
}
