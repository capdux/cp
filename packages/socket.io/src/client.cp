// packages/socket.io/src/client.cp
// Socket.IO v4 Client: multiplexes multiple Namespace Sockets over a single
// Engine.IO connection, handles connectTimeout, packet encoding/decoding, and cleanup.

import { Packet, PacketType, Encoder, Decoder, PayloadValue } from "socket.io-parser";
import { DisconnectReason } from "./types.cp";
import { Socket } from "./socket.cp";

const std = @import("std");

import { OwnedBytes } from "cap:col";

pub const NamespaceBinding = struct {
    nsp: []u8,
    socket_id: []u8,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        unsafe { alloc.free(_.nsp); }
        unsafe { alloc.free(_.socket_id); }
    }
};

pub struct Client {
    alloc: std.mem.Allocator,
    id: []u8,
    remoteAddress: []u8,
    connect_timeout_ms: u64 = 45000,
    connect_deadline_ms: i64 = 0,
    connected_nsps: std.ArrayList(NamespaceBinding),
    encoded_frames: std.ArrayList([]u8),
    closed: bool = false,
    close_reason: DisconnectReason? = null,

    pub static fn init(alloc: std.mem.Allocator, id: []const u8, remote: []const u8, connect_timeout_ms: u64, now_ms: i64): !Client {
        const dup_id = try unsafe { alloc.dupe(u8, id) };
        errdefer { unsafe { alloc.free(dup_id); } }
        const dup_remote = try unsafe { alloc.dupe(u8, remote) };
        return .{
            alloc: alloc,
            id: dup_id,
            remoteAddress: dup_remote,
            connect_timeout_ms: connect_timeout_ms,
            connect_deadline_ms: now_ms + i64(connect_timeout_ms),
            connected_nsps: .empty,
            encoded_frames: .empty,
            closed: false,
            close_reason: null,
        };
    }

    pub fn deinit(*_) {
        unsafe { _.alloc.free(_.id); }
        unsafe { _.alloc.free(_.remoteAddress); }
        for (*b of _.connected_nsps.items) b.deinit(_.alloc);
        _.connected_nsps.deinit(_.alloc);
        for (f of _.encoded_frames.items) unsafe { _.alloc.free(f); }
        _.encoded_frames.deinit(_.alloc);
    }

    pub fn bindNamespace(*_, nsp: []const u8, socket_id: []const u8): !void {
        for (*b of _.connected_nsps.items) {
            if (std.mem.eql(u8, b.nsp, nsp)) {
                unsafe { _.alloc.free(b.socket_id); }
                b.socket_id = try unsafe { _.alloc.dupe(u8, socket_id) };
                _.connect_deadline_ms = 0;
                return;
            }
        }
        const n = try unsafe { _.alloc.dupe(u8, nsp) };
        errdefer { unsafe { _.alloc.free(n); } }
        const sid = try unsafe { _.alloc.dupe(u8, socket_id) };
        try _.connected_nsps.append(_.alloc, .{ nsp: n, socket_id: sid });
        // Once at least one namespace is connected, clear connectTimeout
        _.connect_deadline_ms = 0;
    }

    pub fn unbindNamespace(*_, nsp: []const u8): bool {
        let i: usize = 0;
        while (i < _.connected_nsps.items.len) {
            if (std.mem.eql(u8, _.connected_nsps.items[i].nsp, nsp)) {
                _.connected_nsps.items[i].deinit(_.alloc);
                * = _.connected_nsps.orderedRemove(i);
                return true;
            }
            i += 1;
        }
        return false;
    }

    pub fn socketIdForNamespace(nsp: []const u8): ([]const u8)? {
        for (b of _.connected_nsps.items) {
            if (std.mem.eql(u8, b.nsp, nsp)) return b.socket_id;
        }
        return null;
    }

    pub fn isConnectedTo(nsp: []const u8): bool {
        return _.socketIdForNamespace(nsp) != null;
    }

    pub fn namespaceCount(): usize {
        return _.connected_nsps.items.len;
    }

    pub fn checkConnectTimeout(*_, now_ms: i64): bool {
        if (_.closed or _.connected_nsps.items.len > 0) return false;
        if (_.connect_deadline_ms > 0 and now_ms >= _.connect_deadline_ms) {
            _.close(.forced_close);
            return true;
        }
        return false;
    }

    pub fn encodeAndQueuePacket(*_, packet: Packet): !void {
        if (_.closed) return;
        let enc = Encoder.init();
        let out = try enc.encode(_.alloc, packet);
        defer out.deinit(_.alloc);
        for (item of out.items) {
            switch (item) {
                .str => |s| try _.encoded_frames.append(_.alloc, try unsafe { _.alloc.dupe(u8, s) }),
                .binary => |b| try _.encoded_frames.append(_.alloc, try unsafe { _.alloc.dupe(u8, b) }),
            }
        }
    }

    pub fn encodeConnectError(*_, nsp: []const u8, message: []const u8): ![]u8 {
        let buf = OwnedBytes.init(_.alloc);
        try buf.appendByte('4'); // PacketType.CONNECT_ERROR
        if (!std.mem.eql(u8, nsp, "/")) {
            try buf.appendSlice(nsp);
            try buf.appendByte(',');
        }
        try buf.appendSlice("{\"message\":\"");
        try buf.appendSlice(message);
        try buf.appendSlice("\"}");
        const wire = try buf.toOwnedSlice();
        try _.encoded_frames.append(_.alloc, try unsafe { _.alloc.dupe(u8, wire) });
        return wire;
    }

    pub fn close(*_, reason: DisconnectReason) {
        if (_.closed) return;
        _.closed = true;
        _.close_reason = reason;
        for (*b of _.connected_nsps.items) b.deinit(_.alloc);
        _.connected_nsps.clearRetainingCapacity();
    }

    pub fn clearFrames(*_) {
        for (f of _.encoded_frames.items) unsafe { _.alloc.free(f); }
        _.encoded_frames.clearRetainingCapacity();
    }
}
