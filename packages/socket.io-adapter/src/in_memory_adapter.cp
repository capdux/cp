// Socket.IO in-memory Adapter & SessionAwareAdapter (in-memory-adapter.js 1:1 port)
const std = @import("std");
import { yeastEncode, YeastGenerator } from "./yeast.cp";

pub type SocketId = []const u8;
pub type PrivateSessionId = []const u8;
pub type Room = []const u8;

/// Broadcast flags controlling delivery semantics (`BroadcastFlags`).
pub struct BroadcastFlags {
    pub is_volatile: bool = false,
    pub compress: bool = true,
    pub local: bool = false,
    pub broadcast: bool = false,
    pub binary: bool = false,
    pub timeout_ms: u64? = null,

    pub static fn defaults(): BroadcastFlags {
        return BroadcastFlags {};
    }
}

/// Filtering and delivery options for broadcast and room operations (`BroadcastOptions`).
pub struct BroadcastOptions {
    pub rooms: []const Room = &.{},
    pub except: []const Room = &.{},
    pub flags: BroadcastFlags = BroadcastFlags.defaults(),

    pub static fn all(): BroadcastOptions {
        return BroadcastOptions {};
    }

    pub static fn toRooms(rooms: []const Room): BroadcastOptions {
        return BroadcastOptions { rooms: rooms };
    }

    pub static fn toRoomsExcept(rooms: []const Room, except: []const Room): BroadcastOptions {
        return BroadcastOptions { rooms: rooms, except: except };
    }
}

/// Socket.IO packet payload representation (`Packet`).
pub struct Packet {
    pub packet_type: u8 = 2, // EVENT
    pub nsp: []const u8 = "/",
    pub event: []const u8 = "",
    pub payload: []const u8 = "",
    pub ack_id: i64? = null,
    pub offset: ([]const u8)? = null,

    pub static fn eventPacket(nsp: []const u8, event: []const u8, payload: []const u8): Packet {
        return Packet { packet_type: 2, nsp: nsp, event: event, payload: payload };
    }

    pub fn withNsp(nsp: []const u8): Packet {
        return Packet { packet_type: _.packet_type, nsp: nsp, event: _.event, payload: _.payload, ack_id: _.ack_id, offset: _.offset };
    }

    pub fn withNspOffset(nsp: []const u8, off: ([]const u8)?): Packet {
        return Packet { packet_type: _.packet_type, nsp: nsp, event: _.event, payload: _.payload, ack_id: _.ack_id, offset: off };
    }
}

/// Lifecycle events emitted by `Adapter` (matching Node EventEmitter events).
pub enum AdapterEventKind {
    create_room,
    delete_room,
    join_room,
    leave_room,
}

pub struct AdapterEvent {
    pub kind: AdapterEventKind,
    pub room: []const u8,
    pub sid: []const u8,
}

/// Record of a packet delivered to a socket (for inspection & ack verification).
pub struct DeliveredPacket {
    pub sid: []const u8,
    pub event: []const u8,
    pub payload: []const u8,
    pub offset: ([]const u8)?,
    pub is_volatile: bool,
    pub compress: bool,
}

/// Lightweight socket handle managed by the namespace & adapter.
pub struct SocketHandle {
    pub id: []const u8,
    pub connected: bool,
    pub closed_underlying: bool,
    pub data: []const u8,
    pub delivered: std.ArrayListUnmanaged(DeliveredPacket),

    pub static fn init(id: []const u8, data: []const u8): SocketHandle {
        return SocketHandle {
            id: id,
            connected: true,
            closed_underlying: false,
            data: data,
            delivered: std.ArrayListUnmanaged(DeliveredPacket).empty,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        for (d of _.delivered.items) {
            unsafe { alloc.free(d.sid); }
            unsafe { alloc.free(d.event); }
            unsafe { alloc.free(d.payload); }
            if (off := d.offset) unsafe { alloc.free(off); }
        }
        _.delivered.deinit(alloc);
    }

    pub fn deliver(*_, alloc: std.mem.Allocator, packet: Packet, flags: BroadcastFlags): !void {
        if (!_.connected) return;
        const sid_dup = try unsafe { alloc.dupe(u8, _.id) };
        const ev_dup = try unsafe { alloc.dupe(u8, packet.event) };
        const pl_dup = try unsafe { alloc.dupe(u8, packet.payload) };
        let off_dup: ([]const u8)? = null;
        if (off := packet.offset) {
            off_dup = try unsafe { alloc.dupe(u8, off) };
        }
        try _.delivered.append(alloc, DeliveredPacket {
            sid: sid_dup,
            event: ev_dup,
            payload: pl_dup,
            offset: off_dup,
            is_volatile: flags.is_volatile,
            compress: flags.compress,
        });
    }
}

/// Session state persisted for Socket.IO connection state recovery (`SessionToPersist`).
pub struct SessionToPersist {
    pub sid: []const u8,
    pub pid: []const u8,
    pub rooms: []const []const u8,
    pub data: []const u8,
    pub persisted_at_ms: u64 = 0,
}

/// Restored session returned by `restoreSession` including missed packets (`Session`).
pub struct RestoredSession {
    pub sid: []const u8,
    pub pid: []const u8,
    pub rooms: [][]const u8,
    pub data: []const u8,
    pub missed_packets: []Packet,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        unsafe { alloc.free(_.sid); }
        unsafe { alloc.free(_.pid); }
        for (r of _.rooms) unsafe { alloc.free(r); }
        unsafe { alloc.free(_.rooms); }
        unsafe { alloc.free(_.data); }
        for (p of _.missed_packets) {
            unsafe { alloc.free(p.nsp); }
            unsafe { alloc.free(p.event); }
            unsafe { alloc.free(p.payload); }
            if (off := p.offset) unsafe { alloc.free(off); }
        }
        unsafe { alloc.free(_.missed_packets); }
    }
}

/// Stored packet entry in `SessionAwareAdapter` recovery log.
pub struct PersistedPacket {
    pub id: []const u8,
    pub emitted_at_ms: u64,
    pub packet: Packet,
    pub rooms: [][]const u8,
    pub except: [][]const u8,
}

/// Callback invoked for each matching socket in `broadcastWithAck`.
pub type AckCallbackFn = fn([]const u8, []const u8, *anyopaque): void;

/// Default in-memory Socket.IO `Adapter` (1:1 port of `in-memory-adapter.js`).
pub struct Adapter {
    pub alloc: std.mem.Allocator,
    pub nsp: []const u8,
    pub rooms: std.StringHashMapUnmanaged(std.StringHashMapUnmanaged(u8)),
    pub sids: std.StringHashMapUnmanaged(std.StringHashMapUnmanaged(u8)),
    pub sockets_map: std.StringHashMapUnmanaged(*SocketHandle),
    pub events: std.ArrayListUnmanaged(AdapterEvent),
    pub server_side_emits: std.ArrayListUnmanaged([]const u8),

    pub static fn init(alloc: std.mem.Allocator, nsp: []const u8): Adapter {
        return Adapter {
            alloc: alloc,
            nsp: nsp,
            rooms: .{},
            sids: .{},
            sockets_map: .{},
            events: std.ArrayListUnmanaged(AdapterEvent).empty,
            server_side_emits: std.ArrayListUnmanaged([]const u8).empty,
        };
    }

    pub fn deinit(*_) {
        let r_it = _.rooms.iterator();
        while (entry := r_it.next()) {
            let s_it = entry.value_ptr.iterator();
            while (se := s_it.next()) {
                unsafe { _.alloc.free(se.key_ptr.*); }
            }
            entry.value_ptr.deinit(_.alloc);
            unsafe { _.alloc.free(entry.key_ptr.*); }
        }
        _.rooms.deinit(_.alloc);

        let sid_it = _.sids.iterator();
        while (entry := sid_it.next()) {
            let rm_it = entry.value_ptr.iterator();
            while (re := rm_it.next()) {
                unsafe { _.alloc.free(re.key_ptr.*); }
            }
            entry.value_ptr.deinit(_.alloc);
            unsafe { _.alloc.free(entry.key_ptr.*); }
        }
        _.sids.deinit(_.alloc);

        _.sockets_map.deinit(_.alloc);

        for (ev of _.events.items) {
            unsafe { _.alloc.free(ev.room); }
            unsafe { _.alloc.free(ev.sid); }
        }
        _.events.deinit(_.alloc);

        for (msg of _.server_side_emits.items) {
            unsafe { _.alloc.free(msg); }
        }
        _.server_side_emits.deinit(_.alloc);
    }

    pub fn initAdapter(*_) {}
    pub fn close(*_) {}

    pub fn serverCount(): usize {
        return 1;
    }

    /// Register a socket handle with this adapter's namespace and automatically join its own sid room.
    pub fn registerSocket(*_, sock: *SocketHandle): !void {
        try _.sockets_map.put(_.alloc, sock.id, sock);
        const own_room: []const Room = [sock.id];
        try _.addAll(sock.id, own_room);
    }

    fn emitEvent(*_, kind: AdapterEventKind, room: []const u8, sid: []const u8): !void {
        try _.events.append(_.alloc, AdapterEvent {
            kind: kind,
            room: try unsafe { _.alloc.dupe(u8, room) },
            sid: try unsafe { _.alloc.dupe(u8, sid) },
        });
    }

    /// Adds a socket to a list of rooms (`addAll`).
    pub fn addAll(*_, id: SocketId, rooms_to_join: []const Room): !void {
        const sid_gop = try _.sids.getOrPut(_.alloc, id);
        if (!sid_gop.found_existing) {
            sid_gop.key_ptr.* = try unsafe { _.alloc.dupe(u8, id) };
            sid_gop.value_ptr.* = .{};
        }

        for (room of rooms_to_join) {
            if (!sid_gop.value_ptr.contains(room)) {
                try sid_gop.value_ptr.put(_.alloc, try unsafe { _.alloc.dupe(u8, room) }, 1);
            }

            const room_gop = try _.rooms.getOrPut(_.alloc, room);
            if (!room_gop.found_existing) {
                room_gop.key_ptr.* = try unsafe { _.alloc.dupe(u8, room) };
                room_gop.value_ptr.* = .{};
                try _.emitEvent(.create_room, room, "");
            }

            if (!room_gop.value_ptr.contains(id)) {
                try room_gop.value_ptr.put(_.alloc, try unsafe { _.alloc.dupe(u8, id) }, 1);
                try _.emitEvent(.join_room, room, id);
            }
        }
    }

    /// Removes a socket from a single room (`del`).
    pub fn del(*_, id: SocketId, room: Room): !void {
        if (sid_rooms := _.sids.getPtr(id)) {
            if (kv := sid_rooms.fetchRemove(room)) {
                unsafe { _.alloc.free(kv.key); }
            }
        }
        try _.delFromRoom(id, room);
    }

    fn delFromRoom(*_, id: SocketId, room: Room): !void {
        if (room_sids := _.rooms.getPtr(room)) {
            if (kv := room_sids.fetchRemove(id)) {
                try _.emitEvent(.leave_room, room, id);
                unsafe { _.alloc.free(kv.key); }
            }
            if (room_sids.count() == 0) {
                if (rkv := _.rooms.fetchRemove(room)) {
                    let mut_set = rkv.value;
                    mut_set.deinit(_.alloc);
                    try _.emitEvent(.delete_room, room, "");
                    unsafe { _.alloc.free(rkv.key); }
                }
            }
        }
    }

    /// Removes a socket from all rooms it has joined (`delAll`).
    pub fn delAll(*_, id: SocketId): !void {
        if (sid_kv := _.sids.fetchRemove(id)) {
            let rooms_set = sid_kv.value;
            let it = rooms_set.iterator();
            while (entry := it.next()) {
                try _.delFromRoom(id, entry.key_ptr.*);
                unsafe { _.alloc.free(entry.key_ptr.*); }
            }
            rooms_set.deinit(_.alloc);
            unsafe { _.alloc.free(sid_kv.key); }
        }
        let * = _.sockets_map.remove(id);
    }

    /// Compute the set of excluded socket IDs from `opts.except` (`computeExceptSids`).
    pub fn computeExceptSids(alloc: std.mem.Allocator, except_rooms: []const Room): !std.StringHashMapUnmanaged(u8) {
        let excluded: std.StringHashMapUnmanaged(u8) = .{};
        for (room of except_rooms) {
            if (room_sids := _.rooms.getPtr(room)) {
                let it = room_sids.iterator();
                while (entry := it.next()) {
                    try excluded.put(alloc, entry.key_ptr.*, 1);
                }
            }
        }
        return excluded;
    }

    /// Collect matching target socket IDs for `opts` (shared by `broadcast`, `fetchSockets`, `addSockets`, etc.).
    pub fn resolveTargetSids(alloc: std.mem.Allocator, opts: BroadcastOptions): ![][]const u8 {
        let excluded = try _.computeExceptSids(alloc, opts.except);
        defer excluded.deinit(alloc);

        let seen: std.StringHashMapUnmanaged(u8) = .{};
        defer seen.deinit(alloc);
        let out = std.ArrayListUnmanaged([]const u8).empty;
        errdefer out.deinit(alloc);

        if (opts.rooms.len > 0) {
            for (room of opts.rooms) {
                if (room_sids := _.rooms.getPtr(room)) {
                    let it = room_sids.iterator();
                    while (entry := it.next()) {
                        const sid = entry.key_ptr.*;
                        if (excluded.contains(sid) || seen.contains(sid)) continue;
                        if (_.sockets_map.contains(sid)) {
                            try seen.put(alloc, sid, 1);
                            try out.append(alloc, sid);
                        }
                    }
                }
            }
        } else {
            let it = _.sids.iterator();
            while (entry := it.next()) {
                const sid = entry.key_ptr.*;
                if (excluded.contains(sid) || seen.contains(sid)) continue;
                if (_.sockets_map.contains(sid)) {
                    try seen.put(alloc, sid, 1);
                    try out.append(alloc, sid);
                }
            }
        }
        return try out.toOwnedSlice(alloc);
    }

    /// Broadcasts a packet to all matching sockets (`broadcast`). Returns delivered count.
    pub fn broadcast(*_, packet_in: Packet, opts: BroadcastOptions): !usize {
        const packet = packet_in.withNsp(_.nsp);
        const targets = try _.resolveTargetSids(_.alloc, opts);
        defer { unsafe { _.alloc.free(targets); } }

        let delivered_count: usize = 0;
        for (sid of targets) {
            if (sock := _.sockets_map.get(sid)) {
                try sock.deliver(_.alloc, packet, opts.flags);
                delivered_count += 1;
            }
        }
        return delivered_count;
    }

    /// Broadcasts a packet and reports client count + invokes `ack_cb` for each delivered client (`broadcastWithAck`).
    pub fn broadcastWithAck(*_, packet_in: Packet, opts: BroadcastOptions, ack_cb: AckCallbackFn?, ctx: *anyopaque): !usize {
        const packet = packet_in.withNsp(_.nsp);
        const targets = try _.resolveTargetSids(_.alloc, opts);
        defer { unsafe { _.alloc.free(targets); } }

        let delivered_count: usize = 0;
        for (sid of targets) {
            if (sock := _.sockets_map.get(sid)) {
                try sock.deliver(_.alloc, packet, opts.flags);
                delivered_count += 1;
                if (cb := ack_cb) {
                    cb(sid, packet.payload, ctx);
                }
            }
        }
        return delivered_count;
    }

    /// Gets the list of socket IDs in the given rooms (or all sockets if `rooms_filter` is empty) (`sockets`).
    pub fn sockets(alloc: std.mem.Allocator, rooms_filter: []const Room): ![][]const u8 {
        return try _.resolveTargetSids(alloc, BroadcastOptions.toRooms(rooms_filter));
    }

    /// Gets the list of rooms a given socket has joined (`socketRooms`).
    pub fn socketRooms(alloc: std.mem.Allocator, id: SocketId): !([][]const u8)? {
        if (sid_rooms := _.sids.getPtr(id)) {
            let out = std.ArrayListUnmanaged([]const u8).empty;
            errdefer out.deinit(alloc);
            let it = sid_rooms.iterator();
            while (entry := it.next()) {
                try out.append(alloc, entry.key_ptr.*);
            }
            return try out.toOwnedSlice(alloc);
        }
        return null;
    }

    /// Returns the matching socket handles (`fetchSockets`).
    pub fn fetchSockets(alloc: std.mem.Allocator, opts: BroadcastOptions): ![]*SocketHandle {
        const targets = try _.resolveTargetSids(alloc, opts);
        defer { unsafe { alloc.free(targets); } }
        let out = std.ArrayListUnmanaged(*SocketHandle).empty;
        errdefer out.deinit(alloc);
        for (sid of targets) {
            if (sock := _.sockets_map.get(sid)) {
                try out.append(alloc, sock);
            }
        }
        return try out.toOwnedSlice(alloc);
    }

    /// Makes matching socket instances join the specified rooms (`addSockets`).
    pub fn addSockets(*_, opts: BroadcastOptions, rooms_to_add: []const Room): !usize {
        const targets = try _.resolveTargetSids(_.alloc, opts);
        defer { unsafe { _.alloc.free(targets); } }
        for (sid of targets) {
            try _.addAll(sid, rooms_to_add);
        }
        return targets.len;
    }

    /// Makes matching socket instances leave the specified rooms (`delSockets`).
    pub fn delSockets(*_, opts: BroadcastOptions, rooms_to_del: []const Room): !usize {
        const targets = try _.resolveTargetSids(_.alloc, opts);
        defer { unsafe { _.alloc.free(targets); } }
        let owned = try unsafe { _.alloc.alloc([]u8, targets.len) };
        for (i of 0..targets.len) owned[i] = try unsafe { _.alloc.dupe(u8, targets[i]) };
        defer {
            for (s of owned) unsafe { _.alloc.free(s); }
            unsafe { _.alloc.free(owned); }
        }
        for (sid of owned) {
            for (r of rooms_to_del) {
                try _.del(sid, r);
            }
        }
        return owned.len;
    }

    /// Makes matching socket instances disconnect (`disconnectSockets`).
    pub fn disconnectSockets(*_, opts: BroadcastOptions, close_underlying: bool): !usize {
        const targets = try _.resolveTargetSids(_.alloc, opts);
        defer { unsafe { _.alloc.free(targets); } }
        let owned = try unsafe { _.alloc.alloc([]u8, targets.len) };
        for (i of 0..targets.len) owned[i] = try unsafe { _.alloc.dupe(u8, targets[i]) };
        defer {
            for (s of owned) unsafe { _.alloc.free(s); }
            unsafe { _.alloc.free(owned); }
        }
        for (sid of owned) {
            if (sock := _.sockets_map.get(sid)) {
                sock.connected = false;
                sock.closed_underlying = close_underlying;
            }
            try _.delAll(sid);
        }
        return owned.len;
    }

    /// Records a server-side emit packet (`serverSideEmit`).
    pub fn serverSideEmit(*_, payload: []const u8): !void {
        try _.server_side_emits.append(_.alloc, try unsafe { _.alloc.dupe(u8, payload) });
    }

    pub fn roomSize(room: Room): usize {
        if (room_sids := _.rooms.getPtr(room)) {
            return room_sids.count();
        }
        return 0;
    }
}

/// In-memory `SessionAwareAdapter` implementing Socket.IO Connection State Recovery.
pub struct SessionAwareAdapter {
    pub base: Adapter,
    pub max_disconnection_duration_ms: u64,
    pub sessions: std.StringHashMapUnmanaged(SessionToPersist),
    pub packets: std.ArrayListUnmanaged(PersistedPacket),
    pub yeast: YeastGenerator,

    pub static fn init(alloc: std.mem.Allocator, nsp: []const u8, max_disconnection_duration_ms: u64): SessionAwareAdapter {
        return SessionAwareAdapter {
            base: Adapter.init(alloc, nsp),
            max_disconnection_duration_ms: max_disconnection_duration_ms,
            sessions: .{},
            packets: std.ArrayListUnmanaged(PersistedPacket).empty,
            yeast: YeastGenerator.init(),
        };
    }

    pub fn deinit(*_) {
        const alloc = _.base.alloc;
        let it = _.sessions.iterator();
        while (entry := it.next()) {
            unsafe { alloc.free(entry.value_ptr.sid); }
            unsafe { alloc.free(entry.value_ptr.pid); }
            for (r of entry.value_ptr.rooms) unsafe { alloc.free(r); }
            unsafe { alloc.free(entry.value_ptr.rooms); }
            unsafe { alloc.free(entry.value_ptr.data); }
            unsafe { alloc.free(entry.key_ptr.*); }
        }
        _.sessions.deinit(alloc);

        for (pp of _.packets.items) {
            unsafe { alloc.free(pp.id); }
            unsafe { alloc.free(pp.packet.nsp); }
            unsafe { alloc.free(pp.packet.event); }
            unsafe { alloc.free(pp.packet.payload); }
            if (off := pp.packet.offset) unsafe { alloc.free(off); }
            for (r of pp.rooms) unsafe { alloc.free(r); }
            unsafe { alloc.free(pp.rooms); }
            for (e of pp.except) unsafe { alloc.free(e); }
            unsafe { alloc.free(pp.except); }
        }
        _.packets.deinit(alloc);
        _.base.deinit();
    }

    /// Persist a disconnected client's session (`persistSession`).
    pub fn persistSession(*_, session: SessionToPersist, now_ms: u64): !void {
        const alloc = _.base.alloc;
        let rooms_copy = try unsafe { alloc.alloc([]const u8, session.rooms.len) };
        for (i of 0..session.rooms.len) {
            rooms_copy[i] = try unsafe { alloc.dupe(u8, session.rooms[i]) };
        }
        const stored = SessionToPersist {
            sid: try unsafe { alloc.dupe(u8, session.sid) },
            pid: try unsafe { alloc.dupe(u8, session.pid) },
            rooms: rooms_copy,
            data: try unsafe { alloc.dupe(u8, session.data) },
            persisted_at_ms: now_ms,
        };
        const key = try unsafe { alloc.dupe(u8, session.pid) };
        try _.sessions.put(alloc, key, stored);
    }

    /// Broadcast and record packet with a monotonic Yeast offset for recovery (`broadcast`).
    pub fn broadcastAt(*_, packet_in: Packet, opts: BroadcastOptions, now_ms: u64): ![]const u8 {
        const alloc = _.base.alloc;
        const offset_id = try _.yeast.nextAtAlloc(alloc, now_ms);
        const packet = packet_in.withNspOffset(_.base.nsp, offset_id);

        let * = try _.base.broadcast(packet, opts);

        let rooms_copy = try unsafe { alloc.alloc([]const u8, opts.rooms.len) };
        for (i of 0..opts.rooms.len) rooms_copy[i] = try unsafe { alloc.dupe(u8, opts.rooms[i]) };
        let except_copy = try unsafe { alloc.alloc([]const u8, opts.except.len) };
        for (i of 0..opts.except.len) except_copy[i] = try unsafe { alloc.dupe(u8, opts.except[i]) };

        try _.packets.append(alloc, PersistedPacket {
            id: offset_id,
            emitted_at_ms: now_ms,
            packet: Packet {
                packet_type: packet.packet_type,
                nsp: try unsafe { alloc.dupe(u8, packet.nsp) },
                event: try unsafe { alloc.dupe(u8, packet.event) },
                payload: try unsafe { alloc.dupe(u8, packet.payload) },
                ack_id: packet.ack_id,
                offset: try unsafe { alloc.dupe(u8, offset_id) },
            },
            rooms: rooms_copy,
            except: except_copy,
        });
        return offset_id;
    }

    fn sliceContains(haystack: []const []const u8, needle: []const u8): bool {
        for (item of haystack) {
            if (std.mem.eql(u8, item, needle)) return true;
        }
        return false;
    }

    fn shouldIncludePacket(session_rooms: []const []const u8, pp: PersistedPacket): bool {
        for (ex of pp.except) {
            if (sliceContains(session_rooms, ex)) return false;
        }
        if (pp.rooms.len == 0) return true;
        for (rm of pp.rooms) {
            if (sliceContains(session_rooms, rm)) return true;
        }
        return false;
    }

    /// Restore a persisted session and collect all missed packets after `offset` (`restoreSession`).
    pub fn restoreSession(*_, pid: PrivateSessionId, offset: []const u8, now_ms: u64): !RestoredSession? {
        const alloc = _.base.alloc;
        const kv = _.sessions.fetchRemove(pid) orelse return null;
        defer { unsafe { alloc.free(kv.key); } }
        const sess = kv.value;
        defer {
            unsafe { alloc.free(sess.sid); }
            unsafe { alloc.free(sess.pid); }
            for (r of sess.rooms) unsafe { alloc.free(r); }
            unsafe { alloc.free(sess.rooms); }
            unsafe { alloc.free(sess.data); }
        }

        if (now_ms > sess.persisted_at_ms && (now_ms - sess.persisted_at_ms) > _.max_disconnection_duration_ms) {
            return null;
        }

        // Locate offset in packets buffer
        let found_idx: usize? = null;
        for (i of 0.._.packets.items.len) {
            if (std.mem.eql(u8, _.packets.items[i].id, offset)) {
                found_idx = @intCast(i);
                break;
            }
        }
        const start_after = found_idx orelse return null;

        let missed = std.ArrayListUnmanaged(Packet).empty;
        errdefer missed.deinit(alloc);
        let j = start_after + 1;
        while (j < _.packets.items.len) : (j += 1) {
            const pp = _.packets.items[j];
            if (shouldIncludePacket(sess.rooms, pp)) {
                try missed.append(alloc, Packet {
                    packet_type: pp.packet.packet_type,
                    nsp: try unsafe { alloc.dupe(u8, pp.packet.nsp) },
                    event: try unsafe { alloc.dupe(u8, pp.packet.event) },
                    payload: try unsafe { alloc.dupe(u8, pp.packet.payload) },
                    ack_id: pp.packet.ack_id,
                    offset: try unsafe { alloc.dupe(u8, pp.id) },
                });
            }
        }

        let out_rooms = try unsafe { alloc.alloc([]const u8, sess.rooms.len) };
        for (i of 0..sess.rooms.len) out_rooms[i] = try unsafe { alloc.dupe(u8, sess.rooms[i]) };

        return RestoredSession {
            sid: try unsafe { alloc.dupe(u8, sess.sid) },
            pid: try unsafe { alloc.dupe(u8, sess.pid) },
            rooms: out_rooms,
            data: try unsafe { alloc.dupe(u8, sess.data) },
            missed_packets: try missed.toOwnedSlice(alloc),
        };
    }

    /// Prune expired sessions and packets older than `max_disconnection_duration_ms`.
    pub fn pruneExpired(*_, now_ms: u64): usize {
        const alloc = _.base.alloc;
        let removed: usize = 0;
        let i: usize = 0;
        while (i < _.packets.items.len) {
            const pp = _.packets.items[i];
            if (now_ms > pp.emitted_at_ms && (now_ms - pp.emitted_at_ms) > _.max_disconnection_duration_ms) {
                unsafe { alloc.free(pp.id); }
                unsafe { alloc.free(pp.packet.nsp); }
                unsafe { alloc.free(pp.packet.event); }
                unsafe { alloc.free(pp.packet.payload); }
                if (off := pp.packet.offset) unsafe { alloc.free(off); }
                for (r of pp.rooms) unsafe { alloc.free(r); }
                unsafe { alloc.free(pp.rooms); }
                for (e of pp.except) unsafe { alloc.free(e); }
                unsafe { alloc.free(pp.except); }
                let * = _.packets.orderedRemove(i);
                removed += 1;
            } else {
                i += 1;
            }
        }
        return removed;
    }
}
