// packages/socket.io/src/packet_router.cp
// Socket.IO v5 wire packet router, event/ack serialization helpers,
// onAny/onAnyOutgoing hooks, per-socket rate limiter, and diagnostics snapshot.

import { PacketType } from "socket.io-parser";

const std = @import("std");

pub const ParsedWireFrame = struct {
    packet_type: PacketType,
    attachments: usize = 0,
    nsp: []u8,
    ack_id: u64? = null,
    data: []u8,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        unsafe { alloc.free(_.nsp); }
        unsafe { alloc.free(_.data); }
    }
};

/// Parse a Socket.IO v5 text wire packet:
/// `<type>[<attachments>-][<nsp>,][<id>][<json_data>]`
pub fn parseWirePacket(alloc: std.mem.Allocator, raw: []const u8): !ParsedWireFrame {
    if (raw.len == 0) return error.EmptyPacket;
    const ptype: PacketType = switch (raw[0]) {
        '0' => .CONNECT,
        '1' => .DISCONNECT,
        '2' => .EVENT,
        '3' => .ACK,
        '4' => .CONNECT_ERROR,
        '5' => .BINARY_EVENT,
        '6' => .BINARY_ACK,
        else => return error.InvalidPacketType,
    };

    let i: usize = 1;
    let attachments: usize = 0;

    // Binary attachments count: <num>-
    if (ptype == .BINARY_EVENT or ptype == .BINARY_ACK) {
        const dash = std.mem.indexOfScalarPos(u8, raw, i, '-') orelse return error.InvalidAttachments;
        attachments = std.fmt.parseInt(usize, raw[i..dash], 10) catch return error.InvalidAttachments;
        i = dash + 1;
    }

    // Namespace prefix: starts with '/'
    let nsp_slice: []const u8 = "/";
    if (i < raw.len and raw[i] == '/') {
        if (comma := std.mem.indexOfScalarPos(u8, raw, i, ',')) {
            nsp_slice = raw[i..comma];
            i = comma + 1;
        } else {
            nsp_slice = raw[i..];
            i = raw.len;
        }
    }

    // Optional ack ID (digits before '[' or '{')
    let ack_id: u64? = null;
    if (i < raw.len and raw[i] >= '0' and raw[i] <= '9') {
        const id_start = i;
        while (i < raw.len and raw[i] >= '0' and raw[i] <= '9') {
            i += 1;
        }
        ack_id = std.fmt.parseInt(u64, raw[id_start..i], 10) catch return error.InvalidAckId;
    }

    const data_slice = if (i < raw.len) raw[i..] else "";
    const dup_nsp = try unsafe { alloc.dupe(u8, nsp_slice) };
    errdefer { unsafe { alloc.free(dup_nsp); } }
    const dup_data = try unsafe { alloc.dupe(u8, data_slice) };

    return .{
        packet_type: ptype,
        attachments: attachments,
        nsp: dup_nsp,
        ack_id: ack_id,
        data: dup_data,
    };
}

/// Format a Socket.IO v5 text wire packet.
pub fn formatWirePacket(
    alloc: std.mem.Allocator,
    ptype: PacketType,
    nsp: []const u8,
    ack_id: u64?,
    data: []const u8,
    attachments: usize,
): ![]u8 {
    let out: std.ArrayList(u8) = .empty;
    errdefer out.deinit(alloc);

    const type_char: u8 = switch (ptype) {
        .CONNECT => '0',
        .DISCONNECT => '1',
        .EVENT => '2',
        .ACK => '3',
        .CONNECT_ERROR => '4',
        .BINARY_EVENT => '5',
        .BINARY_ACK => '6',
    };
    try out.append(alloc, type_char);

    if (ptype == .BINARY_EVENT or ptype == .BINARY_ACK) {
        let abuf: [24]u8 = undefined;
        const astr = std.fmt.bufPrint(&abuf, "{d}-", .{attachments}) catch "0-";
        try out.appendSlice(alloc, astr);
    }

    if (nsp.len > 0 and !std.mem.eql(u8, nsp, "/")) {
        try out.appendSlice(alloc, nsp);
        try out.append(alloc, ',');
    }

    if (aid := ack_id) {
        let ibuf: [24]u8 = undefined;
        const istr = std.fmt.bufPrint(&ibuf, "{d}", .{aid}) catch "";
        try out.appendSlice(alloc, istr);
    }

    if (data.len > 0) {
        try out.appendSlice(alloc, data);
    }
    return try out.toOwnedSlice(alloc);
}

pub fn formatEventArrayJson(alloc: std.mem.Allocator, event: []const u8, payload_json: []const u8): ![]u8 {
    let out: std.ArrayList(u8) = .empty;
    errdefer out.deinit(alloc);
    try out.appendSlice(alloc, "[\"");
    try out.appendSlice(alloc, event);
    try out.append(alloc, '"');
    if (payload_json.len > 0) {
        try out.append(alloc, ',');
        try out.appendSlice(alloc, payload_json);
    }
    try out.append(alloc, ']');
    return try out.toOwnedSlice(alloc);
}

pub const AnyHookEntry = struct {
    id: u32,
    is_outgoing: bool = false,
    call_count: u64 = 0,
    last_event: ([]u8)? = null,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (le := _.last_event) unsafe { alloc.free(le); }
    }
};

pub struct AnyHookRegistry {
    alloc: std.mem.Allocator,
    hooks: std.ArrayList(AnyHookEntry),

    pub static fn init(alloc: std.mem.Allocator): AnyHookRegistry {
        return .{ alloc: alloc, hooks: .empty };
    }

    pub fn deinit(*_) {
        for (*h of _.hooks.items) h.deinit(_.alloc);
        _.hooks.deinit(_.alloc);
    }

    pub fn onAny(*_, id: u32): !void {
        try _.hooks.append(_.alloc, .{ id: id, is_outgoing: false, call_count: 0, last_event: null });
    }

    pub fn prependAny(*_, id: u32): !void {
        try _.hooks.insert(_.alloc, 0, .{ id: id, is_outgoing: false, call_count: 0, last_event: null });
    }

    pub fn onAnyOutgoing(*_, id: u32): !void {
        try _.hooks.append(_.alloc, .{ id: id, is_outgoing: true, call_count: 0, last_event: null });
    }

    pub fn offAny(*_, id: u32): bool {
        let i: usize = 0;
        while (i < _.hooks.items.len) {
            if (_.hooks.items[i].id == id) {
                _.hooks.items[i].deinit(_.alloc);
                * = _.hooks.orderedRemove(i);
                return true;
            }
            i += 1;
        }
        return false;
    }

    pub fn notify(*_, is_outgoing: bool, event: []const u8): !usize {
        let notified: usize = 0;
        for (*h of _.hooks.items) {
            if (h.is_outgoing == is_outgoing) {
                h.call_count += 1;
                if (old := h.last_event) unsafe { _.alloc.free(old); }
                h.last_event = try unsafe { _.alloc.dupe(u8, event) };
                notified += 1;
            }
        }
        return notified;
    }

    pub fn count(is_outgoing: bool): usize {
        let n: usize = 0;
        for (h of _.hooks.items) {
            if (h.is_outgoing == is_outgoing) n += 1;
        }
        return n;
    }
}

pub const TokenBucketLimiter = struct {
    capacity: u32,
    tokens: u32,
    refill_per_sec: u32,
    last_refill_ms: i64,

    pub static fn init(capacity: u32, refill_per_sec: u32, now_ms: i64): TokenBucketLimiter {
        return .{
            capacity: capacity,
            tokens: capacity,
            refill_per_sec: refill_per_sec,
            last_refill_ms: now_ms,
        };
    }

    pub fn allow(*_, now_ms: i64): bool {
        if (now_ms > _.last_refill_ms) {
            const elapsed_ms = u64(now_ms - _.last_refill_ms);
            const added = u32((elapsed_ms * u64(_.refill_per_sec)) / 1000);
            if (added > 0) {
                _.tokens = @min(_.capacity, _.tokens + added);
                _.last_refill_ms = now_ms;
            }
        }
        if (_.tokens == 0) return false;
        _.tokens -= 1;
        return true;
    }
};

pub const NamespaceSnapshot = struct {
    name: []const u8,
    socket_count: usize,
    room_count: usize,
    event_offset: u64,
};

pub fn formatSnapshotJson(alloc: std.mem.Allocator, snap: NamespaceSnapshot): ![]u8 {
    let out: std.ArrayList(u8) = .empty;
    errdefer out.deinit(alloc);
    try out.appendSlice(alloc, "{\"namespace\":\"");
    try out.appendSlice(alloc, snap.name);
    let buf: [128]u8 = undefined;
    const rest = std.fmt.bufPrint(
        &buf,
        "\",\"sockets\":{d},\"rooms\":{d},\"offset\":{d}}}",
        .{ snap.socket_count, snap.room_count, snap.event_offset },
    ) catch "\"}";
    try out.appendSlice(alloc, rest);
    return try out.toOwnedSlice(alloc);
}
