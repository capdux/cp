// packages/socket.io/src/handshake_codec.cp
// Socket.IO v4 CONNECT auth payload parser, broadcast ACK coordinator,
// and server-side emit request/response tracker.

import { trim } from "cap:ascii";
import { KVEntry } from "./types.cp";

const std = @import("std");

import { OwnedBytes } from "cap:col";

/// Parse a flat JSON object string (e.g. `{"token":"abc","pid":"p1","offset":"o2"}`)
/// from a Socket.IO v4 CONNECT packet into key-value auth entries.
pub fn parseConnectAuthJson(alloc: std.mem.Allocator, raw: []const u8): !std.ArrayList(KVEntry) {
    let entries: std.ArrayList(KVEntry) = .empty;
    errdefer {
        for (*e of entries.items) e.deinit(alloc);
        entries.deinit(alloc);
    }

    const trimmed = trim(raw);
    if (trimmed.len < 2 or trimmed[0] != '{' or trimmed[trimmed.len - 1] != '}') {
        return entries;
    }
    const inner = trimmed[1 .. trimmed.len - 1];
    let i: usize = 0;
    while (i < inner.len) {
        while (i < inner.len and (inner[i] == ' ' or inner[i] == '\t' or inner[i] == ',' or inner[i] == '\n' or inner[i] == '\r')) {
            i += 1;
        }
        if (i >= inner.len or inner[i] != '"') break;
        i += 1;
        const k_start = i;
        while (i < inner.len and inner[i] != '"') {
            if (inner[i] == '\\' and i + 1 < inner.len) i += 1;
            i += 1;
        }
        if (i >= inner.len) break;
        const key_slice = inner[k_start..i];
        i += 1;

        while (i < inner.len and (inner[i] == ' ' or inner[i] == '\t')) i += 1;
        if (i >= inner.len or inner[i] != ':') break;
        i += 1;
        while (i < inner.len and (inner[i] == ' ' or inner[i] == '\t')) i += 1;
        if (i >= inner.len) break;

        let val_slice: []const u8 = "";
        if (inner[i] == '"') {
            i += 1;
            const v_start = i;
            while (i < inner.len and inner[i] != '"') {
                if (inner[i] == '\\' and i + 1 < inner.len) i += 1;
                i += 1;
            }
            val_slice = inner[v_start..i];
            if (i < inner.len) i += 1;
        } else {
            const v_start = i;
            while (i < inner.len and inner[i] != ',' and inner[i] != '}') {
                i += 1;
            }
            val_slice = trim(inner[v_start..i]);
        }

        const k = try unsafe { alloc.dupe(u8, key_slice) };
        errdefer { unsafe { alloc.free(k); } }
        const v = try unsafe { alloc.dupe(u8, val_slice) };
        try entries.append(alloc, .{ key: k, value: v });
    }
    return entries;
}

pub const BroadcastAckRequest = struct {
    request_id: []u8,
    expected_clients: usize,
    deadline_ms: i64,
    responses: std.ArrayList([]u8),
    completed: bool = false,
    timed_out: bool = false,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        unsafe { alloc.free(_.request_id); }
        for (r of _.responses.items) unsafe { alloc.free(r); }
        _.responses.deinit(alloc);
    }

    pub fn addResponse(*_, alloc: std.mem.Allocator, payload: []const u8): !bool {
        if (_.completed or _.timed_out) return false;
        try _.responses.append(alloc, try unsafe { alloc.dupe(u8, payload) });
        if (_.responses.items.len >= _.expected_clients) {
            _.completed = true;
            return true;
        }
        return false;
    }

    pub fn checkTimeout(*_, now_ms: i64): bool {
        if (_.completed or _.timed_out) return false;
        if (now_ms >= _.deadline_ms) {
            _.timed_out = true;
            return true;
        }
        return false;
    }
};

pub struct BroadcastAckCoordinator {
    alloc: std.mem.Allocator,
    requests: std.ArrayList(BroadcastAckRequest),
    seq: u64 = 1,

    pub static fn init(alloc: std.mem.Allocator): BroadcastAckCoordinator {
        return .{
            alloc: alloc,
            requests: .empty,
            seq: 1,
        };
    }

    pub fn deinit(*_) {
        for (*r of _.requests.items) r.deinit(_.alloc);
        _.requests.deinit(_.alloc);
    }

    pub fn createRequest(*_, expected_clients: usize, timeout_ms: u64, now_ms: i64): ![]u8 {
        let buf: [32]u8 = undefined;
        const rid = std.fmt.bufPrint(&buf, "ack-{d}", .{_.seq}) catch "ack-0";
        _.seq += 1;

        try _.requests.append(_.alloc, .{
            request_id: try unsafe { _.alloc.dupe(u8, rid) },
            expected_clients: expected_clients,
            deadline_ms: now_ms + i64(timeout_ms),
            responses: .empty,
            completed: expected_clients == 0,
            timed_out: false,
        });
        return try unsafe { _.alloc.dupe(u8, rid) };
    }

    pub fn recordResponse(*_, request_id: []const u8, payload: []const u8): !bool {
        for (*r of _.requests.items) {
            if (std.mem.eql(u8, r.request_id, request_id)) {
                return try r.addResponse(_.alloc, payload);
            }
        }
        return false;
    }

    pub fn tick(*_, now_ms: i64): usize {
        let expired: usize = 0;
        for (*r of _.requests.items) {
            if (r.checkTimeout(now_ms)) expired += 1;
        }
        return expired;
    }

    pub fn findRequest(*_, request_id: []const u8): (*const BroadcastAckRequest)? {
        for (i of 0.._.requests.items.len) {
            if (std.mem.eql(u8, _.requests.items[i].request_id, request_id)) {
                return &_.requests.items[i];
            }
        }
        return null;
    }

    pub fn pendingCount(): usize {
        let n: usize = 0;
        for (r of _.requests.items) {
            if (!r.completed and !r.timed_out) n += 1;
        }
        return n;
    }
}

pub fn formatConnectResponseJson(alloc: std.mem.Allocator, sid: []const u8, pid: ([]const u8)?): ![]u8 {
    let out = OwnedBytes.init(alloc);
    try out.appendSlice("{\"sid\":\"");
    try out.appendSlice(sid);
    if (p := pid) {
        try out.appendSlice("\",\"pid\":\"");
        try out.appendSlice(p);
    }
    try out.appendSlice("\"}");
    return try out.toOwnedSlice();
}

pub fn isValidNamespaceName(name: []const u8): bool {
    if (name.len == 0) return false;
    if (name[0] != '/') return false;
    for (c of name) {
        if (c == ' ' or c == '\r' or c == '\n' or c == ',') return false;
    }
    return true;
}
