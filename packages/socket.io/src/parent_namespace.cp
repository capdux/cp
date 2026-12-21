// packages/socket.io/src/parent_namespace.cp
// Socket.IO v4 ParentNamespace: dynamic namespace pattern matching (prefix/wildcard),
// automatic child namespace spawning, middleware inheritance, and cross-child broadcast.

import { ConnectionStateRecoveryOptions } from "./types.cp";
import { BroadcastOperator, RemoteSocket } from "./broadcast_operator.cp";
import { Namespace } from "./namespace.cp";

const std = @import("std");

pub struct ParentNamespace {
    alloc: std.mem.Allocator,
    pattern_prefix: []u8,
    children: std.ArrayList(*Namespace),
    recovery_opts: ConnectionStateRecoveryOptions,
    inherited_auth_key: ([]u8)? = null,
    inherited_auth_val: ([]u8)? = null,
    child_counter: u64 = 0,

    pub static fn init(alloc: std.mem.Allocator, pattern_prefix: []const u8, recovery: ConnectionStateRecoveryOptions): !ParentNamespace {
        return .{
            alloc: alloc,
            pattern_prefix: try unsafe { alloc.dupe(u8, pattern_prefix) },
            children: .empty,
            recovery_opts: recovery,
            inherited_auth_key: null,
            inherited_auth_val: null,
            child_counter: 0,
        };
    }

    pub fn deinit(*_) {
        unsafe { _.alloc.free(_.pattern_prefix); }
        if (k := _.inherited_auth_key) unsafe { _.alloc.free(k); }
        if (v := _.inherited_auth_val) unsafe { _.alloc.free(v); }
        for (c of _.children.items) {
            c.deinit();
            unsafe { _.alloc.destroy(c); }
        }
        _.children.deinit(_.alloc);
    }

    pub fn matches(nsp_name: []const u8): bool {
        return std.mem.startsWith(u8, nsp_name, _.pattern_prefix);
    }

    pub fn useRequireAuth(*_, key: []const u8, expected: ([]const u8)?): !void {
        if (old := _.inherited_auth_key) unsafe { _.alloc.free(old); }
        if (old := _.inherited_auth_val) unsafe { _.alloc.free(old); }
        _.inherited_auth_key = try unsafe { _.alloc.dupe(u8, key) };
        _.inherited_auth_val = if (e := expected) try unsafe { _.alloc.dupe(u8, e) } else null;
        for (c of _.children.items) {
            try c.useRequireAuth("parent_inherited", key, expected);
        }
    }

    pub fn createChild(*_, name: []const u8): !*Namespace {
        for (c of _.children.items) {
            if (std.mem.eql(u8, c.name, name)) return c;
        }
        let ptr = try unsafe { _.alloc.create(Namespace) };
        errdefer { unsafe { _.alloc.destroy(ptr); } }
        ptr.* = try Namespace.init(_.alloc, name, _.recovery_opts);
        errdefer ptr.deinit();

        if (k := _.inherited_auth_key) {
            try ptr.useRequireAuth("parent_inherited", k, _.inherited_auth_val);
        }
        _.child_counter += 1;
        try _.children.append(_.alloc, ptr);
        return ptr;
    }

    pub fn emit(*_, event: []const u8, payload: []const u8): !usize {
        let total: usize = 0;
        for (c of _.children.items) {
            total += try c.emit(event, payload);
        }
        return total;
    }

    pub fn fetchSockets(filter: (*const BroadcastOperator)?): !std.ArrayList(RemoteSocket) {
        let out: std.ArrayList(RemoteSocket) = .empty;
        errdefer {
            for (*rs of out.items) rs.deinit();
            out.deinit(_.alloc);
        }
        for (c of _.children.items) {
            let child_socks = try c.fetchSockets(filter);
            defer child_socks.deinit(_.alloc);
            for (rs of child_socks.items) {
                try out.append(_.alloc, rs);
            }
        }
        return out;
    }

    pub fn childCount(): usize {
        return _.children.items.len;
    }
}
