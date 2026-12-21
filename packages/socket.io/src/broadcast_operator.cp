// packages/socket.io/src/broadcast_operator.cp
// Socket.IO v4 BroadcastOperator (chained room targeting, exclusions, flags,
// timeout, socketsJoin/Leave, disconnectSockets, fetchSockets) & RemoteSocket.

import { EmitFlags, KVEntry } from "./types.cp";

const std = @import("std");

import { ManagedVec } from "cap:col";

pub const RemoteSocket = struct {
    alloc: std.mem.Allocator,
    id: []u8,
    nsp: []u8,
    rooms: std.ArrayList([]u8),
    data: std.ArrayList(KVEntry),
    connected: bool = true,

    pub static fn init(alloc: std.mem.Allocator, id: []const u8, nsp: []const u8): !RemoteSocket {
        const dup_id = try unsafe { alloc.dupe(u8, id) };
        errdefer { unsafe { alloc.free(dup_id); } }
        const dup_nsp = try unsafe { alloc.dupe(u8, nsp) };
        return .{
            alloc: alloc,
            id: dup_id,
            nsp: dup_nsp,
            rooms: .empty,
            data: .empty,
            connected: true,
        };
    }

    pub fn deinit(*_) {
        unsafe { _.alloc.free(_.id); }
        unsafe { _.alloc.free(_.nsp); }
        for (r of _.rooms.items) unsafe { _.alloc.free(r); }
        _.rooms.deinit(_.alloc);
        for (*d of _.data.items) d.deinit(_.alloc);
        _.data.deinit(_.alloc);
    }

    pub fn addRoom(*_, room: []const u8): !void {
        for (r of _.rooms.items) {
            if (std.mem.eql(u8, r, room)) return;
        }
        try _.rooms.append(_.alloc, try unsafe { _.alloc.dupe(u8, room) });
    }

    pub fn hasRoom(room: []const u8): bool {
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
};

pub const BroadcastActionKind = enum(u8) {
    emit = 0,
    join = 1,
    leave = 2,
    disconnect = 3,
    server_side_emit = 4,
};

pub const BroadcastAction = struct {
    kind: BroadcastActionKind,
    event: []u8,
    payload: []u8,
    rooms: std.ArrayList([]u8),
    except_rooms: std.ArrayList([]u8),
    flags: EmitFlags,
    close_underlying: bool = false,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        unsafe { alloc.free(_.event); }
        unsafe { alloc.free(_.payload); }
        for (r of _.rooms.items) unsafe { alloc.free(r); }
        _.rooms.deinit(alloc);
        for (e of _.except_rooms.items) unsafe { alloc.free(e); }
        _.except_rooms.deinit(alloc);
    }

    pub fn matchesSocket(socket_rooms: []const []u8): bool {
        // First check exclusions: if socket is in any excluded room, skip
        for (ex of _.except_rooms.items) {
            for (sr of socket_rooms) {
                if (std.mem.eql(u8, ex, sr)) return false;
            }
        }
        // If no target rooms specified, matches all sockets
        if (_.rooms.items.len == 0) return true;
        // Otherwise socket must be in at least one target room
        for (tr of _.rooms.items) {
            for (sr of socket_rooms) {
                if (std.mem.eql(u8, tr, sr)) return true;
            }
        }
        return false;
    }
};

pub struct BroadcastOperator {
    alloc: std.mem.Allocator,
    nsp: []u8,
    rooms: std.ArrayList([]u8),
    except_rooms: std.ArrayList([]u8),
    flags: EmitFlags,

    pub static fn init(alloc: std.mem.Allocator, nsp: []const u8): !BroadcastOperator {
        return .{
            alloc: alloc,
            nsp: try unsafe { alloc.dupe(u8, nsp) },
            rooms: .empty,
            except_rooms: .empty,
            flags: .{},
        };
    }

    pub fn deinit(*_) {
        unsafe { _.alloc.free(_.nsp); }
        for (r of _.rooms.items) unsafe { _.alloc.free(r); }
        _.rooms.deinit(_.alloc);
        for (e of _.except_rooms.items) unsafe { _.alloc.free(e); }
        _.except_rooms.deinit(_.alloc);
    }

    pub fn clone(): !BroadcastOperator {
        let copy = try BroadcastOperator.init(_.alloc, _.nsp);
        errdefer copy.deinit();
        copy.flags = _.flags;
        for (r of _.rooms.items) {
            try copy.rooms.append(_.alloc, try unsafe { _.alloc.dupe(u8, r) });
        }
        for (e of _.except_rooms.items) {
            try copy.except_rooms.append(_.alloc, try unsafe { _.alloc.dupe(u8, e) });
        }
        return copy;
    }

    pub fn to(*_, room: []const u8): !*BroadcastOperator {
        for (r of _.rooms.items) {
            if (std.mem.eql(u8, r, room)) return _;
        }
        try _.rooms.append(_.alloc, try unsafe { _.alloc.dupe(u8, room) });
        return _;
    }

    pub fn inRoom(*_, room: []const u8): !*BroadcastOperator {
        return try _.to(room);
    }

    pub fn except(*_, room: []const u8): !*BroadcastOperator {
        for (e of _.except_rooms.items) {
            if (std.mem.eql(u8, e, room)) return _;
        }
        try _.except_rooms.append(_.alloc, try unsafe { _.alloc.dupe(u8, room) });
        return _;
    }

    pub fn compress(*_, enabled: bool): *BroadcastOperator {
        _.flags.compress = enabled;
        return _;
    }

    pub fn setVolatile(*_): *BroadcastOperator {
        _.flags.is_volatile = true;
        return _;
    }

    pub fn local(*_): *BroadcastOperator {
        _.flags.local = true;
        return _;
    }

    pub fn timeout(*_, ms: u64): *BroadcastOperator {
        _.flags.timeout_ms = ms;
        return _;
    }

    pub fn buildEmitAction(event: []const u8, payload: []const u8): !BroadcastAction {
        let rooms_copy = ManagedVec<[]u8>.init(_.alloc);
        errdefer {
            for (r of rooms_copy.items) unsafe { _.alloc.free(r); }
            rooms_copy.deinit();
        }
        for (r of _.rooms.items) {
            try rooms_copy.push(try unsafe { _.alloc.dupe(u8, r) });
        }

        let except_copy = ManagedVec<[]u8>.init(_.alloc);
        errdefer {
            for (e of except_copy.items) unsafe { _.alloc.free(e); }
            except_copy.deinit();
        }
        for (e of _.except_rooms.items) {
            try except_copy.push(try unsafe { _.alloc.dupe(u8, e) });
        }

        const ev = try unsafe { _.alloc.dupe(u8, event) };
        errdefer { unsafe { _.alloc.free(ev); } }
        const pl = try unsafe { _.alloc.dupe(u8, payload) };
        return .{
            kind: .emit,
            event: ev,
            payload: pl,
            rooms: rooms_copy,
            except_rooms: except_copy,
            flags: _.flags,
            close_underlying: false,
        };
    }

    pub fn buildRoomAction(kind: BroadcastActionKind, target_room: []const u8): !BroadcastAction {
        let act = try _.buildEmitAction("", target_room);
        act.kind = kind;
        return act;
    }

    pub fn buildDisconnectAction(close_underlying: bool): !BroadcastAction {
        let act = try _.buildEmitAction("", "");
        act.kind = .disconnect;
        act.close_underlying = close_underlying;
        return act;
    }

    pub fn matchesSocket(socket_rooms: []const []u8): bool {
        for (ex of _.except_rooms.items) {
            for (sr of socket_rooms) {
                if (std.mem.eql(u8, ex, sr)) return false;
            }
        }
        if (_.rooms.items.len == 0) return true;
        for (tr of _.rooms.items) {
            for (sr of socket_rooms) {
                if (std.mem.eql(u8, tr, sr)) return true;
            }
        }
        return false;
    }
}
