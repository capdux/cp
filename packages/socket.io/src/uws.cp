// packages/socket.io/src/uws.cp
// Socket.IO v4 uWebSockets.js integration helpers: topic formatting,
// pub/sub subscription tracking, adapter patch state, and static client file metadata.

const std = @import("std");

import { OwnedBytes } from "cap:col";

pub const UwsTopicSubscription = struct {
    socket_id: []u8,
    topic: []u8,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        unsafe { alloc.free(_.socket_id); }
        unsafe { alloc.free(_.topic); }
    }
};

pub fn computeUwsTopic(alloc: std.mem.Allocator, nsp_name: []const u8, room: ([]const u8)?): ![]u8 {
    let out = OwnedBytes.init(alloc);
    try out.appendSlice(nsp_name);
    try out.appendByte('#');
    if (r := room) {
        try out.appendSlice(r);
    }
    return try out.toOwnedSlice();
}

pub struct UwsAdapterPatch {
    alloc: std.mem.Allocator,
    patched: bool = false,
    subscriptions: std.ArrayList(UwsTopicSubscription),
    published_count: u64 = 0,

    pub static fn init(alloc: std.mem.Allocator): UwsAdapterPatch {
        return .{
            alloc: alloc,
            patched: false,
            subscriptions: .empty,
            published_count: 0,
        };
    }

    pub fn deinit(*_) {
        for (*sub of _.subscriptions.items) sub.deinit(_.alloc);
        _.subscriptions.deinit(_.alloc);
    }

    pub fn patchAdapter(*_) {
        _.patched = true;
    }

    pub fn restoreAdapter(*_) {
        _.patched = false;
        for (*sub of _.subscriptions.items) sub.deinit(_.alloc);
        _.subscriptions.clearRetainingCapacity();
    }

    pub fn subscribe(*_, nsp_name: []const u8, socket_id: []const u8, room: ([]const u8)?): !void {
        const topic = try computeUwsTopic(_.alloc, nsp_name, room);
        errdefer { unsafe { _.alloc.free(topic); } }
        for (sub of _.subscriptions.items) {
            if (std.mem.eql(u8, sub.socket_id, socket_id) and std.mem.eql(u8, sub.topic, topic)) {
                unsafe { _.alloc.free(topic); }
                return;
            }
        }
        const sid = try unsafe { _.alloc.dupe(u8, socket_id) };
        try _.subscriptions.append(_.alloc, .{ socket_id: sid, topic: topic });
    }

    pub fn unsubscribe(*_, nsp_name: []const u8, socket_id: []const u8, room: ([]const u8)?): !bool {
        const topic = try computeUwsTopic(_.alloc, nsp_name, room);
        defer { unsafe { _.alloc.free(topic); } }
        let i: usize = 0;
        while (i < _.subscriptions.items.len) {
            if (std.mem.eql(u8, _.subscriptions.items[i].socket_id, socket_id) and
                std.mem.eql(u8, _.subscriptions.items[i].topic, topic))
            {
                _.subscriptions.items[i].deinit(_.alloc);
                * = _.subscriptions.orderedRemove(i);
                return true;
            }
            i += 1;
        }
        return false;
    }

    pub fn publish(*_, nsp_name: []const u8, room: ([]const u8)?): !usize {
        const topic = try computeUwsTopic(_.alloc, nsp_name, room);
        defer { unsafe { _.alloc.free(topic); } }
        let recipients: usize = 0;
        for (sub of _.subscriptions.items) {
            if (std.mem.eql(u8, sub.topic, topic)) recipients += 1;
        }
        _.published_count += 1;
        return recipients;
    }

    pub fn subscriptionCount(): usize {
        return _.subscriptions.items.len;
    }
}

pub const ClientBundleFile = struct {
    filename: []const u8,
    content_type: []const u8,
    etag: []const u8,
};

pub fn resolveClientAsset(req_path: []const u8, base_path: []const u8): ClientBundleFile? {
    if (!std.mem.startsWith(u8, req_path, base_path)) return null;
    const suffix = req_path[base_path.len..];
    if (std.mem.eql(u8, suffix, "/socket.io.js") or std.mem.eql(u8, suffix, "socket.io.js")) {
        return .{ filename: "socket.io.js", content_type: "application/javascript", etag: "\"4.8.4-js\"" };
    }
    if (std.mem.eql(u8, suffix, "/socket.io.min.js") or std.mem.eql(u8, suffix, "socket.io.min.js")) {
        return .{ filename: "socket.io.min.js", content_type: "application/javascript", etag: "\"4.8.4-min\"" };
    }
    if (std.mem.eql(u8, suffix, "/socket.io.esm.min.js") or std.mem.eql(u8, suffix, "socket.io.esm.min.js")) {
        return .{ filename: "socket.io.esm.min.js", content_type: "application/javascript", etag: "\"4.8.4-esm\"" };
    }
    if (std.mem.eql(u8, suffix, "/socket.io.js.map") or std.mem.eql(u8, suffix, "socket.io.js.map")) {
        return .{ filename: "socket.io.js.map", content_type: "application/json", etag: "\"4.8.4-map\"" };
    }
    return null;
}
