// packages/socket.io/src/adapter_bridge.cp
// Socket.IO v4 Adapter bridge, RoomIndex, SessionRecoveryStore (missed packet
// ring buffer with offset tracking & TTL eviction), and ClusterMessageCodec.

import { YeastGenerator } from "socket.io-adapter";

const std = @import("std");

pub const ClusterMessageType = enum(u8) {
    INITIAL_HEARTBEAT = 1,
    HEARTBEAT = 2,
    BROADCAST = 3,
    SOCKETS_JOIN = 4,
    SOCKETS_LEAVE = 5,
    DISCONNECT_SOCKETS = 6,
    FETCH_SOCKETS = 7,
    FETCH_SOCKETS_RESPONSE = 8,
    SERVER_SIDE_EMIT = 9,
    SERVER_SIDE_EMIT_RESPONSE = 10,
    BROADCAST_CLIENT_COUNT = 11,
    BROADCAST_ACK = 12,
    ADAPTER_CLOSE = 13,
};

pub const ClusterMessage = struct {
    uid: []u8,
    nsp: []u8,
    msg_type: ClusterMessageType,
    room: ([]u8)? = null,
    event: ([]u8)? = null,
    payload: []u8,
    request_id: ([]u8)? = null,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        unsafe { alloc.free(_.uid); }
        unsafe { alloc.free(_.nsp); }
        if (r := _.room) unsafe { alloc.free(r); }
        if (e := _.event) unsafe { alloc.free(e); }
        unsafe { alloc.free(_.payload); }
        if (rid := _.request_id) unsafe { alloc.free(rid); }
    }

    pub fn encodeJson(alloc: std.mem.Allocator): ![]u8 {
        let out: std.ArrayList(u8) = .empty;
        errdefer out.deinit(alloc);
        let tbuf: [16]u8 = undefined;
        const tstr = std.fmt.bufPrint(&tbuf, "{d}", .{@intFromEnum(_.msg_type)}) catch "0";
        try out.appendSlice(alloc, "{\"uid\":\"");
        try out.appendSlice(alloc, _.uid);
        try out.appendSlice(alloc, "\",\"nsp\":\"");
        try out.appendSlice(alloc, _.nsp);
        try out.appendSlice(alloc, "\",\"type\":");
        try out.appendSlice(alloc, tstr);
        if (r := _.room) {
            try out.appendSlice(alloc, ",\"room\":\"");
            try out.appendSlice(alloc, r);
            try out.append(alloc, '"');
        }
        if (e := _.event) {
            try out.appendSlice(alloc, ",\"event\":\"");
            try out.appendSlice(alloc, e);
            try out.append(alloc, '"');
        }
        if (rid := _.request_id) {
            try out.appendSlice(alloc, ",\"requestId\":\"");
            try out.appendSlice(alloc, rid);
            try out.append(alloc, '"');
        }
        try out.appendSlice(alloc, ",\"payload\":\"");
        try out.appendSlice(alloc, _.payload);
        try out.appendSlice(alloc, "\"}");
        return try out.toOwnedSlice(alloc);
    }
};

pub const RoomEntry = struct {
    room: []u8,
    sids: std.ArrayList([]u8),

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        unsafe { alloc.free(_.room); }
        for (s of _.sids.items) unsafe { alloc.free(s); }
        _.sids.deinit(alloc);
    }

    pub fn addSid(*_, alloc: std.mem.Allocator, sid: []const u8): !bool {
        for (s of _.sids.items) {
            if (std.mem.eql(u8, s, sid)) return false;
        }
        try _.sids.append(alloc, try unsafe { alloc.dupe(u8, sid) });
        return true;
    }

    pub fn removeSid(*_, alloc: std.mem.Allocator, sid: []const u8): bool {
        let i: usize = 0;
        while (i < _.sids.items.len) {
            if (std.mem.eql(u8, _.sids.items[i], sid)) {
                unsafe { alloc.free(_.sids.items[i]); }
                * = _.sids.orderedRemove(i);
                return true;
            }
            i += 1;
        }
        return false;
    }
};

pub struct RoomIndex {
    alloc: std.mem.Allocator,
    rooms: std.ArrayList(RoomEntry),
    room_created_events: u64 = 0,
    room_deleted_events: u64 = 0,
    join_events: u64 = 0,
    leave_events: u64 = 0,

    pub static fn init(alloc: std.mem.Allocator): RoomIndex {
        return .{
            alloc: alloc,
            rooms: .empty,
            room_created_events: 0,
            room_deleted_events: 0,
            join_events: 0,
            leave_events: 0,
        };
    }

    pub fn deinit(*_) {
        for (*r of _.rooms.items) r.deinit(_.alloc);
        _.rooms.deinit(_.alloc);
    }

    pub fn add(*_, sid: []const u8, room: []const u8): !void {
        for (*r of _.rooms.items) {
            if (std.mem.eql(u8, r.room, room)) {
                if (try r.addSid(_.alloc, sid)) {
                    _.join_events += 1;
                }
                return;
            }
        }
        let entry = RoomEntry{
            room: try unsafe { _.alloc.dupe(u8, room) },
            sids: .empty,
        };
        errdefer entry.deinit(_.alloc);
        * = try entry.addSid(_.alloc, sid);
        try _.rooms.append(_.alloc, entry);
        _.room_created_events += 1;
        _.join_events += 1;
    }

    pub fn del(*_, sid: []const u8, room: []const u8): bool {
        let i: usize = 0;
        while (i < _.rooms.items.len) {
            if (std.mem.eql(u8, _.rooms.items[i].room, room)) {
                const removed = _.rooms.items[i].removeSid(_.alloc, sid);
                if (removed) _.leave_events += 1;
                if (_.rooms.items[i].sids.items.len == 0) {
                    _.rooms.items[i].deinit(_.alloc);
                    * = _.rooms.orderedRemove(i);
                    _.room_deleted_events += 1;
                }
                return removed;
            }
            i += 1;
        }
        return false;
    }

    pub fn delAll(*_, sid: []const u8): usize {
        let removed_count: usize = 0;
        let i: usize = 0;
        while (i < _.rooms.items.len) {
            if (_.rooms.items[i].removeSid(_.alloc, sid)) {
                _.leave_events += 1;
                removed_count += 1;
                if (_.rooms.items[i].sids.items.len == 0) {
                    _.rooms.items[i].deinit(_.alloc);
                    * = _.rooms.orderedRemove(i);
                    _.room_deleted_events += 1;
                    continue;
                }
            }
            i += 1;
        }
        return removed_count;
    }

    pub fn roomSize(room: []const u8): usize {
        for (r of _.rooms.items) {
            if (std.mem.eql(u8, r.room, room)) return r.sids.items.len;
        }
        return 0;
    }

    pub fn roomCount(): usize {
        return _.rooms.items.len;
    }

    pub fn socketsInRoom(alloc: std.mem.Allocator, room: []const u8): !std.ArrayList([]u8) {
        let out: std.ArrayList([]u8) = .empty;
        errdefer {
            for (s of out.items) unsafe { alloc.free(s); }
            out.deinit(alloc);
        }
        for (r of _.rooms.items) {
            if (std.mem.eql(u8, r.room, room)) {
                for (s of r.sids.items) {
                    try out.append(alloc, try unsafe { alloc.dupe(u8, s) });
                }
                break;
            }
        }
        return out;
    }
}

pub const PersistedPacket = struct {
    id: []u8,
    emitted_at_ms: i64,
    event: []u8,
    payload: []u8,
    rooms: std.ArrayList([]u8),
    except_rooms: std.ArrayList([]u8),

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        unsafe { alloc.free(_.id); }
        unsafe { alloc.free(_.event); }
        unsafe { alloc.free(_.payload); }
        for (r of _.rooms.items) unsafe { alloc.free(r); }
        _.rooms.deinit(alloc);
        for (e of _.except_rooms.items) unsafe { alloc.free(e); }
        _.except_rooms.deinit(alloc);
    }

    pub fn matchesRooms(socket_rooms: []const []const u8): bool {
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
};

pub struct SessionRecoveryStore {
    alloc: std.mem.Allocator,
    max_duration_ms: i64,
    yeast: YeastGenerator,
    packets: std.ArrayList(PersistedPacket),

    pub static fn init(alloc: std.mem.Allocator, max_duration_ms: i64): SessionRecoveryStore {
        return .{
            alloc: alloc,
            max_duration_ms: max_duration_ms,
            yeast: YeastGenerator.init(),
            packets: .empty,
        };
    }

    pub fn deinit(*_) {
        for (*p of _.packets.items) p.deinit(_.alloc);
        _.packets.deinit(_.alloc);
    }

    pub fn persistPacket(
        *_,
        event: []const u8,
        payload: []const u8,
        rooms: []const []const u8,
        except_rooms: []const []const u8,
        now_ms: i64,
    ): ![]u8 {
        const ts: u64 = if (now_ms > 0) u64(now_ms) else 1;
        const pkt_id = try _.yeast.nextAtAlloc(_.alloc, ts);
        errdefer { unsafe { _.alloc.free(pkt_id); } }

        let p = PersistedPacket{
            id: try unsafe { _.alloc.dupe(u8, pkt_id) },
            emitted_at_ms: now_ms,
            event: try unsafe { _.alloc.dupe(u8, event) },
            payload: try unsafe { _.alloc.dupe(u8, payload) },
            rooms: .empty,
            except_rooms: .empty,
        };
        errdefer p.deinit(_.alloc);

        for (r of rooms) try p.rooms.append(_.alloc, try unsafe { _.alloc.dupe(u8, r) });
        for (e of except_rooms) try p.except_rooms.append(_.alloc, try unsafe { _.alloc.dupe(u8, e) });

        try _.packets.append(_.alloc, p);
        return pkt_id;
    }

    pub fn collectMissedPackets(
        alloc: std.mem.Allocator,
        last_offset: []const u8,
        socket_rooms: []const []const u8,
    ): !std.ArrayList([]u8)? {
        let found_idx: usize? = null;
        let idx: usize = 0;
        while (idx < _.packets.items.len) {
            if (std.mem.eql(u8, _.packets.items[idx].id, last_offset)) {
                found_idx = idx;
                break;
            }
            idx += 1;
        }
        const start = (found_idx orelse return null) + 1;

        let missed: std.ArrayList([]u8) = .empty;
        errdefer {
            for (m of missed.items) unsafe { alloc.free(m); }
            missed.deinit(alloc);
        }
        let j: usize = start;
        while (j < _.packets.items.len) {
            const p = _.packets.items[j];
            if (p.matchesRooms(socket_rooms)) {
                try missed.append(alloc, try unsafe { alloc.dupe(u8, p.payload) });
            }
            j += 1;
        }
        return missed;
    }

    pub fn pruneExpired(*_, now_ms: i64): usize {
        let removed: usize = 0;
        let i: usize = 0;
        while (i < _.packets.items.len) {
            if (now_ms - _.packets.items[i].emitted_at_ms > _.max_duration_ms) {
                _.packets.items[i].deinit(_.alloc);
                * = _.packets.orderedRemove(i);
                removed += 1;
                continue;
            }
            i += 1;
        }
        return removed;
    }

    pub fn packetCount(): usize {
        return _.packets.items.len;
    }
}
