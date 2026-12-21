// packages/socket.io/src/socket.cp
// Socket.IO v4 Socket: rooms, event emission, acknowledgements, timeouts,
// middleware, recovery session state, and packet dispatch.

import { Packet, PacketType } from "socket.io-parser";
import {
    Handshake,
    DisconnectReason,
    EmitFlags,
    KVEntry,
    StrictEventEmitter,
    isSocketReservedEvent,
} from "./types.cp";
import { BroadcastOperator } from "./broadcast_operator.cp";

const std = @import("std");

import { OwnedBytes } from "cap:col";

pub const PendingAck = struct {
    id: u64,
    event: []u8,
    deadline_ms: i64? = null,
    resolved: bool = false,
    timed_out: bool = false,
    response: ([]u8)? = null,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        unsafe { alloc.free(_.event); }
        if (r := _.response) unsafe { alloc.free(r); }
    }
};

pub const OutboundPacket = struct {
    packet_type: PacketType,
    nsp: []u8,
    event: []u8,
    payload: []u8,
    ack_id: u64? = null,
    flags: EmitFlags,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        unsafe { alloc.free(_.nsp); }
        unsafe { alloc.free(_.event); }
        unsafe { alloc.free(_.payload); }
    }
};

pub const SocketMiddleware = struct {
    name: []u8,
    deny_event: ([]u8)? = null,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        unsafe { alloc.free(_.name); }
        if (d := _.deny_event) unsafe { alloc.free(d); }
    }
};

pub struct Socket {
    alloc: std.mem.Allocator,
    id: []u8,
    pid: ([]u8)? = null,
    nsp_name: []u8,
    client_id: []u8,
    handshake: Handshake,
    connected: bool = true,
    recovered: bool = false,
    rooms: std.ArrayList([]u8),
    data: std.ArrayList(KVEntry),
    emitter: StrictEventEmitter,
    outbound: std.ArrayList(OutboundPacket),
    acks: std.ArrayList(PendingAck),
    middlewares: std.ArrayList(SocketMiddleware),
    flags: EmitFlags,
    next_ack_id: u64 = 1,
    disconnect_reason: DisconnectReason? = null,

    pub static fn init(
        alloc: std.mem.Allocator,
        id: []const u8,
        nsp_name: []const u8,
        client_id: []const u8,
        handshake: Handshake,
    ): !Socket {
        const dup_id = try unsafe { alloc.dupe(u8, id) };
        errdefer { unsafe { alloc.free(dup_id); } }
        const dup_nsp = try unsafe { alloc.dupe(u8, nsp_name) };
        errdefer { unsafe { alloc.free(dup_nsp); } }
        const dup_cid = try unsafe { alloc.dupe(u8, client_id) };
        errdefer { unsafe { alloc.free(dup_cid); } }

        let sock = Socket{
            alloc: alloc,
            id: dup_id,
            pid: null,
            nsp_name: dup_nsp,
            client_id: dup_cid,
            handshake: handshake,
            connected: true,
            recovered: false,
            rooms: .empty,
            data: .empty,
            emitter: StrictEventEmitter.init(alloc),
            outbound: .empty,
            acks: .empty,
            middlewares: .empty,
            flags: .{},
            next_ack_id: 1,
            disconnect_reason: null,
        };
        // Every socket automatically joins its own private room (its id)
        try sock.join(id);
        return sock;
    }

    pub fn deinit(*_) {
        unsafe { _.alloc.free(_.id); }
        if (p := _.pid) unsafe { _.alloc.free(p); }
        unsafe { _.alloc.free(_.nsp_name); }
        unsafe { _.alloc.free(_.client_id); }
        _.handshake.deinit();
        for (r of _.rooms.items) unsafe { _.alloc.free(r); }
        _.rooms.deinit(_.alloc);
        for (*d of _.data.items) d.deinit(_.alloc);
        _.data.deinit(_.alloc);
        _.emitter.deinit();
        for (*o of _.outbound.items) o.deinit(_.alloc);
        _.outbound.deinit(_.alloc);
        for (*a of _.acks.items) a.deinit(_.alloc);
        _.acks.deinit(_.alloc);
        for (*m of _.middlewares.items) m.deinit(_.alloc);
        _.middlewares.deinit(_.alloc);
    }

    pub fn setPrivateSessionId(*_, pid: []const u8): !void {
        if (old := _.pid) unsafe { _.alloc.free(old); }
        _.pid = try unsafe { _.alloc.dupe(u8, pid) };
    }

    pub fn join(*_, room: []const u8): !void {
        for (r of _.rooms.items) {
            if (std.mem.eql(u8, r, room)) return;
        }
        try _.rooms.append(_.alloc, try unsafe { _.alloc.dupe(u8, room) });
    }

    pub fn joinMany(*_, room_list: []const []const u8): !void {
        for (r of room_list) {
            try _.join(r);
        }
    }

    pub fn leave(*_, room: []const u8): bool {
        let i: usize = 0;
        while (i < _.rooms.items.len) {
            if (std.mem.eql(u8, _.rooms.items[i], room)) {
                unsafe { _.alloc.free(_.rooms.items[i]); }
                * = _.rooms.orderedRemove(i);
                return true;
            }
            i += 1;
        }
        return false;
    }

    pub fn inRoom(room: []const u8): bool {
        for (r of _.rooms.items) {
            if (std.mem.eql(u8, r, room)) return true;
        }
        return false;
    }

    pub fn setData(*_, key: []const u8, val: []const u8): !void {
        for (*d of _.data.items) {
            if (std.mem.eql(u8, d.key, key)) {
                unsafe { _.alloc.free(d.value); }
                d.value = try unsafe { _.alloc.dupe(u8, val) };
                return;
            }
        }
        const k = try unsafe { _.alloc.dupe(u8, key) };
        errdefer { unsafe { _.alloc.free(k); } }
        const v = try unsafe { _.alloc.dupe(u8, val) };
        try _.data.append(_.alloc, .{ key: k, value: v });
    }

    pub fn getData(key: []const u8): ([]const u8)? {
        for (d of _.data.items) {
            if (std.mem.eql(u8, d.key, key)) return d.value;
        }
        return null;
    }

    pub fn compress(*_, enabled: bool): *Socket {
        _.flags.compress = enabled;
        return _;
    }

    pub fn setVolatile(*_): *Socket {
        _.flags.is_volatile = true;
        return _;
    }

    pub fn timeout(*_, ms: u64): *Socket {
        _.flags.timeout_ms = ms;
        return _;
    }

    pub fn to(room: []const u8): !BroadcastOperator {
        let op = try BroadcastOperator.init(_.alloc, _.nsp_name);
        errdefer op.deinit();
        op.flags = _.flags;
        * = try op.except(_.id);
        * = try op.to(room);
        return op;
    }

    pub fn broadcast(): !BroadcastOperator {
        let op = try BroadcastOperator.init(_.alloc, _.nsp_name);
        errdefer op.deinit();
        op.flags = _.flags;
        op.flags.broadcast = true;
        * = try op.except(_.id);
        return op;
    }

    pub fn except(room: []const u8): !BroadcastOperator {
        let op = try BroadcastOperator.init(_.alloc, _.nsp_name);
        errdefer op.deinit();
        op.flags = _.flags;
        * = try op.except(_.id);
        * = try op.except(room);
        return op;
    }

    pub fn on(*_, event: []const u8, tag: u32): !void {
        try _.emitter.on(event, tag);
    }

    pub fn once(*_, event: []const u8, tag: u32): !void {
        try _.emitter.once(event, tag);
    }

    pub fn useDenyEvent(*_, name: []const u8, denied_event: []const u8): !void {
        const n = try unsafe { _.alloc.dupe(u8, name) };
        errdefer { unsafe { _.alloc.free(n); } }
        const d = try unsafe { _.alloc.dupe(u8, denied_event) };
        try _.middlewares.append(_.alloc, .{ name: n, deny_event: d });
    }

    pub fn emit(*_, event: []const u8, payload: []const u8): !void {
        if (isSocketReservedEvent(event)) return error.ReservedEvent;
        const cur_flags = _.flags;
        _.flags = .{};
        try _.outbound.append(_.alloc, .{
            packet_type: .EVENT,
            nsp: try unsafe { _.alloc.dupe(u8, _.nsp_name) },
            event: try unsafe { _.alloc.dupe(u8, event) },
            payload: try unsafe { _.alloc.dupe(u8, payload) },
            ack_id: null,
            flags: cur_flags,
        });
    }

    pub fn emitWithAck(*_, event: []const u8, payload: []const u8, now_ms: i64): !u64 {
        if (isSocketReservedEvent(event)) return error.ReservedEvent;
        const cur_flags = _.flags;
        _.flags = .{};
        const ack_id = _.next_ack_id;
        _.next_ack_id += 1;

        const deadline: i64? = if (t := cur_flags.timeout_ms) now_ms + i64(t) else null;
        try _.acks.append(_.alloc, .{
            id: ack_id,
            event: try unsafe { _.alloc.dupe(u8, event) },
            deadline_ms: deadline,
            resolved: false,
            timed_out: false,
            response: null,
        });

        try _.outbound.append(_.alloc, .{
            packet_type: .EVENT,
            nsp: try unsafe { _.alloc.dupe(u8, _.nsp_name) },
            event: try unsafe { _.alloc.dupe(u8, event) },
            payload: try unsafe { _.alloc.dupe(u8, payload) },
            ack_id: ack_id,
            flags: cur_flags,
        });
        return ack_id;
    }

    pub fn onIncomingEvent(*_, event: []const u8, payload: []const u8, ack_id: u64?): !bool {
        for (mw of _.middlewares.items) {
            if (de := mw.deny_event) {
                if (std.mem.eql(u8, de, event)) {
                    * = try _.emitter.emitRecord("error", "middleware rejected event", _.nsp_name, null);
                    return false;
                }
            }
        }
        * = try _.emitter.emitRecord(event, payload, _.nsp_name, ack_id);
        return true;
    }

    pub fn onAck(*_, ack_id: u64, response: []const u8): !bool {
        for (*a of _.acks.items) {
            if (a.id == ack_id and !a.resolved and !a.timed_out) {
                a.resolved = true;
                a.response = try unsafe { _.alloc.dupe(u8, response) };
                return true;
            }
        }
        return false;
    }

    pub fn checkAckTimeouts(*_, now_ms: i64): usize {
        let count: usize = 0;
        for (*a of _.acks.items) {
            if (!a.resolved and !a.timed_out) {
                if (dl := a.deadline_ms) {
                    if (now_ms >= dl) {
                        a.timed_out = true;
                        count += 1;
                    }
                }
            }
        }
        return count;
    }

    pub fn sendConnectPacket(*_): !void {
        let body = OwnedBytes.init(_.alloc);
        try body.appendSlice("{\"sid\":\"");
        try body.appendSlice(_.id);
        if (pid := _.pid) {
            try body.appendSlice("\",\"pid\":\"");
            try body.appendSlice(pid);
        }
        try body.appendSlice("\"}");

        try _.outbound.append(_.alloc, .{
            packet_type: .CONNECT,
            nsp: try unsafe { _.alloc.dupe(u8, _.nsp_name) },
            event: try unsafe { _.alloc.dupe(u8, "") },
            payload: try unsafe { _.alloc.dupe(u8, body.items) },
            ack_id: null,
            flags: .{},
        });
    }

    pub fn disconnect(*_, close_underlying: bool): !void {
        if (!_.connected) return;
        * = close_underlying;
        try _.outbound.append(_.alloc, .{
            packet_type: .DISCONNECT,
            nsp: try unsafe { _.alloc.dupe(u8, _.nsp_name) },
            event: try unsafe { _.alloc.dupe(u8, "") },
            payload: try unsafe { _.alloc.dupe(u8, "") },
            ack_id: null,
            flags: .{},
        });
        try _.onClose(.io_server_disconnect);
    }

    pub fn onClose(*_, reason: DisconnectReason): !void {
        if (!_.connected) return;
        * = try _.emitter.emitRecord("disconnecting", reason.toString(), _.nsp_name, null);
        _.connected = false;
        _.disconnect_reason = reason;
        for (r of _.rooms.items) unsafe { _.alloc.free(r); }
        _.rooms.clearRetainingCapacity();
        * = try _.emitter.emitRecord("disconnect", reason.toString(), _.nsp_name, null);
    }

    pub fn outboundCount(): usize {
        return _.outbound.items.len;
    }
}
