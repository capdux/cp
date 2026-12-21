// packages/socket.io/src/types.cp
// Socket.IO v4 core types: Handshake, DisconnectReason, EmitFlags,
// ReservedEvents, ConnectionStateRecoveryOptions, and StrictEventEmitter.

const std = @import("std");

pub const SOCKET_RESERVED_EVENTS: [8][]const u8 = [
    "connect",
    "connect_error",
    "disconnect",
    "disconnecting",
    "newListener",
    "removeListener",
    "error",
    "connection",
];

pub const NAMESPACE_RESERVED_EVENTS: [3][]const u8 = [
    "connect",
    "connection",
    "new_namespace",
];

pub fn isSocketReservedEvent(ev: []const u8): bool {
    for (r of SOCKET_RESERVED_EVENTS) {
        if (std.mem.eql(u8, r, ev)) return true;
    }
    return false;
}

pub fn isNamespaceReservedEvent(ev: []const u8): bool {
    for (r of NAMESPACE_RESERVED_EVENTS) {
        if (std.mem.eql(u8, r, ev)) return true;
    }
    return false;
}

pub const DisconnectReason = enum(u8) {
    io_server_disconnect = 0,
    io_client_disconnect = 1,
    ping_timeout = 2,
    transport_close = 3,
    transport_error = 4,
    parse_error = 5,
    forced_close = 6,
    forced_server_close = 7,

    pub fn toString(): []const u8 {
        return switch (_) {
            .io_server_disconnect => "server namespace disconnect",
            .io_client_disconnect => "client namespace disconnect",
            .ping_timeout => "ping timeout",
            .transport_close => "transport close",
            .transport_error => "transport error",
            .parse_error => "parse error",
            .forced_close => "forced close",
            .forced_server_close => "forced server close",
        };
    }
};

pub const EmitFlags = struct {
    compress: bool = true,
    is_volatile: bool = false,
    local: bool = false,
    broadcast: bool = false,
    expect_single_response: bool = false,
    timeout_ms: u64? = null,
};

pub const ConnectionStateRecoveryOptions = struct {
    enabled: bool = false,
    maxDisconnectionDuration: u64 = 2 * 60 * 1000,
    skipMiddlewares: bool = true,
};

pub const KVEntry = struct {
    key: []u8,
    value: []u8,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        unsafe { alloc.free(_.key); }
        unsafe { alloc.free(_.value); }
    }
};

pub struct Handshake {
    alloc: std.mem.Allocator,
    headers: std.ArrayList(KVEntry),
    query: std.ArrayList(KVEntry),
    auth: std.ArrayList(KVEntry),
    time: []u8,
    address: []u8,
    xdomain: bool = false,
    secure: bool = false,
    issued_ms: i64 = 0,
    url: []u8,

    pub static fn init(alloc: std.mem.Allocator, address: []const u8, url: []const u8, issued_ms: i64): !Handshake {
        return .{
            alloc: alloc,
            headers: .empty,
            query: .empty,
            auth: .empty,
            time: try unsafe { alloc.dupe(u8, "") },
            address: try unsafe { alloc.dupe(u8, address) },
            xdomain: false,
            secure: false,
            issued_ms: issued_ms,
            url: try unsafe { alloc.dupe(u8, url) },
        };
    }

    pub fn deinit(*_) {
        for (*h of _.headers.items) h.deinit(_.alloc);
        _.headers.deinit(_.alloc);
        for (*q of _.query.items) q.deinit(_.alloc);
        _.query.deinit(_.alloc);
        for (*a of _.auth.items) a.deinit(_.alloc);
        _.auth.deinit(_.alloc);
        unsafe { _.alloc.free(_.time); }
        unsafe { _.alloc.free(_.address); }
        unsafe { _.alloc.free(_.url); }
    }

    pub fn setAuth(*_, key: []const u8, val: []const u8): !void {
        const k = try unsafe { _.alloc.dupe(u8, key) };
        errdefer { unsafe { _.alloc.free(k); } }
        const v = try unsafe { _.alloc.dupe(u8, val) };
        try _.auth.append(_.alloc, .{ key: k, value: v });
    }

    pub fn getAuth(key: []const u8): ([]const u8)? {
        for (a of _.auth.items) {
            if (std.mem.eql(u8, a.key, key)) return a.value;
        }
        return null;
    }

    pub fn setHeader(*_, key: []const u8, val: []const u8): !void {
        const k = try unsafe { _.alloc.dupe(u8, key) };
        errdefer { unsafe { _.alloc.free(k); } }
        const v = try unsafe { _.alloc.dupe(u8, val) };
        try _.headers.append(_.alloc, .{ key: k, value: v });
    }

    pub fn getHeader(key: []const u8): ([]const u8)? {
        for (h of _.headers.items) {
            if (std.ascii.eqlIgnoreCase(h.key, key)) return h.value;
        }
        return null;
    }

    pub fn setQuery(*_, key: []const u8, val: []const u8): !void {
        const k = try unsafe { _.alloc.dupe(u8, key) };
        errdefer { unsafe { _.alloc.free(k); } }
        const v = try unsafe { _.alloc.dupe(u8, val) };
        try _.query.append(_.alloc, .{ key: k, value: v });
    }

    pub fn getQuery(key: []const u8): ([]const u8)? {
        for (q of _.query.items) {
            if (std.mem.eql(u8, q.key, key)) return q.value;
        }
        return null;
    }
}

pub const EmittedEvent = struct {
    event: []u8,
    payload: []u8,
    ack_id: u64? = null,
    nsp: []u8,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        unsafe { alloc.free(_.event); }
        unsafe { alloc.free(_.payload); }
        unsafe { alloc.free(_.nsp); }
    }
};

pub const ListenerEntry = struct {
    event: []u8,
    once: bool = false,
    tag: u32 = 0,
    invocations: u64 = 0,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        unsafe { alloc.free(_.event); }
    }
};

pub struct StrictEventEmitter {
    alloc: std.mem.Allocator,
    listeners: std.ArrayList(ListenerEntry),
    history: std.ArrayList(EmittedEvent),

    pub static fn init(alloc: std.mem.Allocator): StrictEventEmitter {
        return .{
            alloc: alloc,
            listeners: .empty,
            history: .empty,
        };
    }

    pub fn deinit(*_) {
        for (*l of _.listeners.items) l.deinit(_.alloc);
        _.listeners.deinit(_.alloc);
        for (*h of _.history.items) h.deinit(_.alloc);
        _.history.deinit(_.alloc);
    }

    pub fn on(*_, event: []const u8, tag: u32): !void {
        try _.listeners.append(_.alloc, .{
            event: try unsafe { _.alloc.dupe(u8, event) },
            once: false,
            tag: tag,
            invocations: 0,
        });
    }

    pub fn once(*_, event: []const u8, tag: u32): !void {
        try _.listeners.append(_.alloc, .{
            event: try unsafe { _.alloc.dupe(u8, event) },
            once: true,
            tag: tag,
            invocations: 0,
        });
    }

    pub fn off(*_, event: []const u8): usize {
        let removed: usize = 0;
        let i: usize = 0;
        while (i < _.listeners.items.len) {
            if (std.mem.eql(u8, _.listeners.items[i].event, event)) {
                _.listeners.items[i].deinit(_.alloc);
                * = _.listeners.orderedRemove(i);
                removed += 1;
                continue;
            }
            i += 1;
        }
        return removed;
    }

    pub fn listenerCount(event: []const u8): usize {
        let count: usize = 0;
        for (l of _.listeners.items) {
            if (std.mem.eql(u8, l.event, event)) count += 1;
        }
        return count;
    }

    pub fn emitRecord(*_, event: []const u8, payload: []const u8, nsp: []const u8, ack_id: u64?): !usize {
        try _.history.append(_.alloc, .{
            event: try unsafe { _.alloc.dupe(u8, event) },
            payload: try unsafe { _.alloc.dupe(u8, payload) },
            ack_id: ack_id,
            nsp: try unsafe { _.alloc.dupe(u8, nsp) },
        });

        let fired: usize = 0;
        let i: usize = 0;
        while (i < _.listeners.items.len) {
            if (std.mem.eql(u8, _.listeners.items[i].event, event)) {
                _.listeners.items[i].invocations += 1;
                fired += 1;
                if (_.listeners.items[i].once) {
                    _.listeners.items[i].deinit(_.alloc);
                    * = _.listeners.orderedRemove(i);
                    continue;
                }
            }
            i += 1;
        }
        return fired;
    }
}
