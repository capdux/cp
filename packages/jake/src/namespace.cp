import { JakeError } from "./logger.cp";
import { ManagedVec } from "cap:col";
const std = @import("std");

pub struct SplitNamespace {
    pub ns_path: []const u8 = "",
    pub name: []const u8 = "",
}

/// Split a colon-delimited task name such as `"db:migrate:up"` into `("db:migrate", "up")`.
pub fn splitNamespace(full_name: []const u8): SplitNamespace {
    if (last_colon := std.mem.lastIndexOfScalar(u8, full_name, ':')) {
        return SplitNamespace{
            ns_path: full_name[0..last_colon],
            name: full_name[last_colon + 1 ..],
        };
    }
    return SplitNamespace{ ns_path: "", name: full_name };
}

/// Join a namespace path and a local task/child name into a canonical full name.
pub fn joinNamespace(allocator: std.mem.Allocator, ns_path: []const u8, local_name: []const u8): ![]u8 {
    if (ns_path.len == 0 || std.mem.eql(u8, ns_path, "default")) {
        return try unsafe { allocator.dupe(u8, local_name) };
    }
    if (local_name.len == 0) return try unsafe { allocator.dupe(u8, ns_path) };
    return try std.fmt.allocPrint(allocator, "{s}:{s}", .{ ns_path, local_name });
}

/// Resolve a relative or absolute prerequisite name within `current_ns`.
/// Leading `^` or root-prefixed names resolve from root; otherwise try current_ns first.
pub fn resolveNamespaceName(
    allocator: std.mem.Allocator,
    current_ns: []const u8,
    raw_name: []const u8,
): ![]u8 {
    if (raw_name.len == 0) return try unsafe { allocator.dupe(u8, "") };
    if (raw_name[0] == '^') {
        return try unsafe { allocator.dupe(u8, raw_name[1..]) };
    }
    if (std.mem.indexOfScalar(u8, raw_name, ':') != null) {
        return try unsafe { allocator.dupe(u8, raw_name) };
    }
    return try joinNamespace(allocator, current_ns, raw_name);
}

pub struct Namespace {
    pub name: []u8 = "",
    pub full_path: []u8 = "",
    pub parent_path: []u8 = "",
    pub task_full_names: ManagedVec<[]u8> = ManagedVec<[]u8>.init(std.heap.page_allocator),
    pub child_ns_paths: ManagedVec<[]u8> = ManagedVec<[]u8>.init(std.heap.page_allocator),
    pub rule_indices: ManagedVec<usize> = ManagedVec<usize>.init(std.heap.page_allocator),

    pub static fn init(allocator: std.mem.Allocator, name: []const u8, parent_path: []const u8): !Namespace {
        const full = try joinNamespace(allocator, parent_path, name);
        errdefer { unsafe { allocator.free(full); } }
        const ndup = try unsafe { allocator.dupe(u8, name) };
        errdefer { unsafe { allocator.free(ndup); } }
        const pdup = if (parent_path.len > 0) try unsafe { allocator.dupe(u8, parent_path) } else try unsafe { allocator.alloc(u8, 0) };
        return Namespace{
            name: ndup,
            full_path: full,
            parent_path: pdup,
            task_full_names: ManagedVec<[]u8>.init(allocator),
            child_ns_paths: ManagedVec<[]u8>.init(allocator),
            rule_indices: ManagedVec<usize>.init(allocator),
        };
    }

    pub static fn initRoot(allocator: std.mem.Allocator): !Namespace {
        return Namespace{
            name: try unsafe { allocator.dupe(u8, "default") },
            full_path: try unsafe { allocator.alloc(u8, 0) },
            parent_path: try unsafe { allocator.alloc(u8, 0) },
            task_full_names: ManagedVec<[]u8>.init(allocator),
            child_ns_paths: ManagedVec<[]u8>.init(allocator),
            rule_indices: ManagedVec<usize>.init(allocator),
        };
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        if (_.name.len > 0) unsafe { allocator.free(_.name); }
        if (_.full_path.len > 0) unsafe { allocator.free(_.full_path); }
        if (_.parent_path.len > 0) unsafe { allocator.free(_.parent_path); }
        for (t of _.task_full_names.items) unsafe { allocator.free(t); }
        _.task_full_names.deinit();
        for (c of _.child_ns_paths.items) unsafe { allocator.free(c); }
        _.child_ns_paths.deinit();
        _.rule_indices.deinit();
    }

    pub fn isRootNamespace(): bool {
        return _.full_path.len == 0;
    }

    pub fn addTask(*_, allocator: std.mem.Allocator, full_name: []const u8): !void {
        if (_.task_full_names.buf.len == 0) _.task_full_names.alloc = allocator;
        for (t of _.task_full_names.items) {
            if (std.mem.eql(u8, t, full_name)) return;
        }
        try _.task_full_names.push(try unsafe { allocator.dupe(u8, full_name) });
    }

    pub fn addChildNamespace(*_, allocator: std.mem.Allocator, child_path: []const u8): !void {
        if (_.child_ns_paths.buf.len == 0) _.child_ns_paths.alloc = allocator;
        for (c of _.child_ns_paths.items) {
            if (std.mem.eql(u8, c, child_path)) return;
        }
        try _.child_ns_paths.push(try unsafe { allocator.dupe(u8, child_path) });
    }

    pub fn addRule(*_, allocator: std.mem.Allocator, rule_idx: usize): !void {
        if (_.rule_indices.buf.len == 0) _.rule_indices.alloc = allocator;
        try _.rule_indices.push(rule_idx);
    }

    pub fn hasTask(full_name: []const u8): bool {
        for (t of _.task_full_names.items) {
            if (std.mem.eql(u8, t, full_name)) return true;
        }
        return false;
    }
}
