// packages/socket.io/src/namespace.cp
// Socket.IO v4 Namespace: socket registry, middleware chain, room broadcast
// dispatch, socketsJoin/Leave, disconnectSockets, fetchSockets, serverSideEmit,
// and connection state recovery session cache.

import { Base64Id } from "engine.io";
import {
    Handshake,
    DisconnectReason,
    ConnectionStateRecoveryOptions,
    StrictEventEmitter,
    isNamespaceReservedEvent,
} from "./types.cp";
import { BroadcastOperator, BroadcastAction, RemoteSocket } from "./broadcast_operator.cp";
import { Socket } from "./socket.cp";

const std = @import("std");

import { OwnedBytes, ManagedVec } from "cap:col";

pub const NamespaceMiddleware = struct {
    name: []u8,
    require_auth_key: ([]u8)? = null,
    expected_auth_value: ([]u8)? = null,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        unsafe { alloc.free(_.name); }
        if (k := _.require_auth_key) unsafe { alloc.free(k); }
        if (v := _.expected_auth_value) unsafe { alloc.free(v); }
    }
};

pub const RecoveredSession = struct {
    pid: []u8,
    sid: []u8,
    rooms: std.ArrayList([]u8),
    disconnected_at_ms: i64,
    missed_events: std.ArrayList(MissedPacket),

    pub const MissedPacket = struct {
        offset: u64,
        event: []u8,
        payload: []u8,

        pub fn deinit(*_, alloc: std.mem.Allocator) {
            unsafe { alloc.free(_.event); }
            unsafe { alloc.free(_.payload); }
        }
    };

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        unsafe { alloc.free(_.pid); }
        unsafe { alloc.free(_.sid); }
        for (r of _.rooms.items) unsafe { alloc.free(r); }
        _.rooms.deinit(alloc);
        for (*m of _.missed_events.items) m.deinit(alloc);
        _.missed_events.deinit(alloc);
    }
};

pub struct Namespace {
    alloc: std.mem.Allocator,
    name: []u8,
    sockets: std.ArrayList(*Socket),
    middlewares: std.ArrayList(NamespaceMiddleware),
    emitter: StrictEventEmitter,
    id_gen: Base64Id,
    recovery_opts: ConnectionStateRecoveryOptions,
    sessions: std.ArrayList(RecoveredSession),
    event_offset: u64 = 1,
    server_side_events: std.ArrayList([]u8),

    pub static fn init(alloc: std.mem.Allocator, name: []const u8, recovery: ConnectionStateRecoveryOptions): !Namespace {
        let norm_name: []u8 = undefined;
        if (name.len == 0) {
            norm_name = try unsafe { alloc.dupe(u8, "/") };
        } else if (name[0] != '/') {
            let buf = OwnedBytes.init(alloc);
            try buf.appendByte('/');
            try buf.appendSlice(name);
            norm_name = try buf.toOwnedSlice();
        } else {
            norm_name = try unsafe { alloc.dupe(u8, name) };
        }
        return .{
            alloc: alloc,
            name: norm_name,
            sockets: .empty,
            middlewares: .empty,
            emitter: StrictEventEmitter.init(alloc),
            id_gen: Base64Id.init(0x50C4E710_484),
            recovery_opts: recovery,
            sessions: .empty,
            event_offset: 1,
            server_side_events: .empty,
        };
    }

    pub fn deinit(*_) {
        unsafe { _.alloc.free(_.name); }
        for (s of _.sockets.items) {
            s.deinit();
            unsafe { _.alloc.destroy(s); }
        }
        _.sockets.deinit(_.alloc);
        for (*m of _.middlewares.items) m.deinit(_.alloc);
        _.middlewares.deinit(_.alloc);
        _.emitter.deinit();
        for (*sess of _.sessions.items) sess.deinit(_.alloc);
        _.sessions.deinit(_.alloc);
        for (se of _.server_side_events.items) unsafe { _.alloc.free(se); }
        _.server_side_events.deinit(_.alloc);
    }

    pub fn useRequireAuth(*_, mw_name: []const u8, auth_key: []const u8, expected_val: ([]const u8)?): !void {
        const n = try unsafe { _.alloc.dupe(u8, mw_name) };
        errdefer { unsafe { _.alloc.free(n); } }
        const k = try unsafe { _.alloc.dupe(u8, auth_key) };
        errdefer { unsafe { _.alloc.free(k); } }
        const v: ([]u8)? = if (ev := expected_val) try unsafe { _.alloc.dupe(u8, ev) } else null;
        try _.middlewares.append(_.alloc, .{
            name: n,
            require_auth_key: k,
            expected_auth_value: v,
        });
    }

    pub fn runMiddlewares(handshake: *const Handshake): bool {
        for (mw of _.middlewares.items) {
            if (ak := mw.require_auth_key) {
                const actual = handshake.getAuth(ak) orelse return false;
                if (exp := mw.expected_auth_value) {
                    if (!std.mem.eql(u8, actual, exp)) return false;
                }
            }
        }
        return true;
    }

    pub fn addSocket(*_, client_id: []const u8, move handshake: Handshake, now_ms: i64): !(*Socket)? {
        let mut_hs = move handshake;
        // Check connection state recovery first
        let recovered_sid: ([]u8)? = null;
        let recovered_rooms = ManagedVec<[]u8>.init(_.alloc);
        defer {
            if (rs := recovered_sid) unsafe { _.alloc.free(rs); }
            for (r of recovered_rooms.items) unsafe { _.alloc.free(r); }
            recovered_rooms.deinit();
        }
        let is_recovered = false;

        if (_.recovery_opts.enabled) {
            if (req_pid := mut_hs.getAuth("pid")) {
                let i: usize = 0;
                while (i < _.sessions.items.len) {
                    if (std.mem.eql(u8, _.sessions.items[i].pid, req_pid)) {
                        const age = now_ms - _.sessions.items[i].disconnected_at_ms;
                        if (age <= i64(_.recovery_opts.maxDisconnectionDuration)) {
                            recovered_sid = try unsafe { _.alloc.dupe(u8, _.sessions.items[i].sid) };
                            for (r of _.sessions.items[i].rooms.items) {
                                try recovered_rooms.push(try unsafe { _.alloc.dupe(u8, r) });
                            }
                            is_recovered = true;
                        }
                        _.sessions.items[i].deinit(_.alloc);
                        * = _.sessions.orderedRemove(i);
                        break;
                    }
                    i += 1;
                }
            }
        }

        const should_run_mw = !is_recovered or !_.recovery_opts.skipMiddlewares;
        if (should_run_mw and !_.runMiddlewares(&mut_hs)) {
            mut_hs.deinit();
            return null;
        }

        const sid = if (rs := recovered_sid) try unsafe { _.alloc.dupe(u8, rs) } else try _.id_gen.generateId(_.alloc);
        defer { unsafe { _.alloc.free(sid); } }

        let sock_ptr = try unsafe { _.alloc.create(Socket) };
        errdefer { unsafe { _.alloc.destroy(sock_ptr); } }
        sock_ptr.* = try Socket.init(_.alloc, sid, _.name, client_id, move mut_hs);
        errdefer sock_ptr.deinit();

        if (_.recovery_opts.enabled) {
            const new_pid = try _.id_gen.generateId(_.alloc);
            defer { unsafe { _.alloc.free(new_pid); } }
            try sock_ptr.setPrivateSessionId(new_pid);
            if (is_recovered) {
                sock_ptr.recovered = true;
                for (r of recovered_rooms.items) {
                    try sock_ptr.join(r);
                }
            }
        }

        try sock_ptr.sendConnectPacket();
        try _.sockets.append(_.alloc, sock_ptr);
        * = try _.emitter.emitRecord("connection", sock_ptr.id, _.name, null);
        return sock_ptr;
    }

    pub fn persistSessionForRecovery(*_, sock: *const Socket, now_ms: i64): !void {
        if (!_.recovery_opts.enabled) return;
        const pid = sock.pid orelse return;
        let sess = RecoveredSession{
            pid: try unsafe { _.alloc.dupe(u8, pid) },
            sid: try unsafe { _.alloc.dupe(u8, sock.id) },
            rooms: .empty,
            disconnected_at_ms: now_ms,
            missed_events: .empty,
        };
        errdefer sess.deinit(_.alloc);
        for (r of sock.rooms.items) {
            if (!std.mem.eql(u8, r, sock.id)) {
                try sess.rooms.append(_.alloc, try unsafe { _.alloc.dupe(u8, r) });
            }
        }
        try _.sessions.append(_.alloc, sess);
    }

    pub fn removeSocket(*_, socket_id: []const u8, reason: DisconnectReason, now_ms: i64): !bool {
        let i: usize = 0;
        while (i < _.sockets.items.len) {
            if (std.mem.eql(u8, _.sockets.items[i].id, socket_id)) {
                const ptr = _.sockets.orderedRemove(i);
                if (reason != .io_server_disconnect and reason != .io_client_disconnect) {
                    try _.persistSessionForRecovery(ptr, now_ms);
                }
                try ptr.onClose(reason);
                ptr.deinit();
                unsafe { _.alloc.destroy(ptr); }
                return true;
            }
            i += 1;
        }
        return false;
    }

    pub fn findSocket(socket_id: []const u8): (*Socket)? {
        for (s of _.sockets.items) {
            if (std.mem.eql(u8, s.id, socket_id)) return s;
        }
        return null;
    }

    pub fn socketCount(): usize {
        return _.sockets.items.len;
    }

    pub fn to(room: []const u8): !BroadcastOperator {
        let op = try BroadcastOperator.init(_.alloc, _.name);
        errdefer op.deinit();
        * = try op.to(room);
        return op;
    }

    pub fn except(room: []const u8): !BroadcastOperator {
        let op = try BroadcastOperator.init(_.alloc, _.name);
        errdefer op.deinit();
        * = try op.except(room);
        return op;
    }

    pub fn emit(*_, event: []const u8, payload: []const u8): !usize {
        if (isNamespaceReservedEvent(event)) return error.ReservedEvent;
        let delivered: usize = 0;
        for (s of _.sockets.items) {
            if (s.connected) {
                try s.emit(event, payload);
                delivered += 1;
            }
        }
        _.event_offset += 1;
        return delivered;
    }

    pub fn applyBroadcast(*_, action: *const BroadcastAction): !usize {
        let affected: usize = 0;
        for (s of _.sockets.items) {
            if (!s.connected) continue;
            if (!action.matchesSocket(s.rooms.items)) continue;
            switch (action.kind) {
                .emit => {
                    try s.emit(action.event, action.payload);
                    affected += 1;
                },
                .join => {
                    try s.join(action.payload);
                    affected += 1;
                },
                .leave => {
                    if (s.leave(action.payload)) affected += 1;
                },
                .disconnect => {
                    try s.disconnect(action.close_underlying);
                    affected += 1;
                },
                .server_side_emit => {},
            }
        }
        return affected;
    }

    pub fn socketsJoin(*_, target_room: []const u8, filter: (*const BroadcastOperator)?): !usize {
        let count: usize = 0;
        for (s of _.sockets.items) {
            if (!s.connected) continue;
            if (f := filter) {
                if (!f.matchesSocket(s.rooms.items)) continue;
            }
            try s.join(target_room);
            count += 1;
        }
        return count;
    }

    pub fn socketsLeave(*_, target_room: []const u8, filter: (*const BroadcastOperator)?): usize {
        let count: usize = 0;
        for (s of _.sockets.items) {
            if (!s.connected) continue;
            if (f := filter) {
                if (!f.matchesSocket(s.rooms.items)) continue;
            }
            if (s.leave(target_room)) count += 1;
        }
        return count;
    }

    pub fn disconnectSockets(*_, close_underlying: bool, filter: (*const BroadcastOperator)?): !usize {
        let count: usize = 0;
        for (s of _.sockets.items) {
            if (!s.connected) continue;
            if (f := filter) {
                if (!f.matchesSocket(s.rooms.items)) continue;
            }
            try s.disconnect(close_underlying);
            count += 1;
        }
        return count;
    }

    pub fn fetchSockets(filter: (*const BroadcastOperator)?): !std.ArrayList(RemoteSocket) {
        let out: std.ArrayList(RemoteSocket) = .empty;
        errdefer {
            for (*rs of out.items) rs.deinit();
            out.deinit(_.alloc);
        }
        for (s of _.sockets.items) {
            if (!s.connected) continue;
            if (f := filter) {
                if (!f.matchesSocket(s.rooms.items)) continue;
            }
            let rs = try RemoteSocket.init(_.alloc, s.id, _.name);
            errdefer rs.deinit();
            for (r of s.rooms.items) try rs.addRoom(r);
            for (d of s.data.items) try rs.setData(d.key, d.value);
            try out.append(_.alloc, rs);
        }
        return out;
    }

    pub fn serverSideEmit(*_, event: []const u8, payload: []const u8): !void {
        if (isNamespaceReservedEvent(event)) return error.ReservedEvent;
        let entry = OwnedBytes.init(_.alloc);
        try entry.appendSlice(event);
        try entry.appendByte(':');
        try entry.appendSlice(payload);
        try _.server_side_events.append(_.alloc, try entry.toOwnedSlice());
    }

    pub fn allSockets(): !std.ArrayList([]u8) {
        let ids: std.ArrayList([]u8) = .empty;
        errdefer {
            for (id of ids.items) unsafe { _.alloc.free(id); }
            ids.deinit(_.alloc);
        }
        for (s of _.sockets.items) {
            if (s.connected) try ids.append(_.alloc, try unsafe { _.alloc.dupe(u8, s.id) });
        }
        return ids;
    }
}
