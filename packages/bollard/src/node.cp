// Node API: list, inspect, update, and delete Docker Swarm nodes.
// Mirrors `crates.io/bollard@0.22.0/src/node.rs`.

const std = @import("std");
import { appendJsonEscaped } from "./auth.cp";
import { escapeSegmentAlloc, QueryBuilder } from "./uri.cp";
import {
    BuildRequestResult,
    FilterEntry,
    StringPair,
    serializeFiltersJsonAlloc,
    serializeStringMapJsonAlloc,
} from "./docker_types.cp";
import { Docker } from "./docker_client.cp";

/// Swarm node role (`worker` or `manager`).
pub enum NodeRole: u8 {
    Worker,
    Manager,

    pub fn asStr(): []const u8 {
        return if (_ == NodeRole.Manager) "manager" else "worker";
    }
}

/// Swarm node scheduling availability (`active`, `pause`, or `drain`).
pub enum NodeAvailability: u8 {
    Active,
    Pause,
    Drain,

    pub fn asStr(): []const u8 {
        if (_ == NodeAvailability.Active) return "active";
        if (_ == NodeAvailability.Pause) return "pause";
        return "drain";
    }
}

/// Node specification body for `POST /nodes/{id}/update`.
pub struct NodeSpec {
    pub name: ([]const u8)? = null,
    pub labels: []const StringPair = [],
    pub role: NodeRole? = null,
    pub availability: NodeAvailability? = null,

    pub fn toJsonAlloc(alloc: std.mem.Allocator): ![]u8 {
        let out = std.ArrayList(u8).empty;
        errdefer out.deinit(alloc);
        try out.append(alloc, '{');
        let first = true;
        if (n := _.name) {
            try out.appendSlice(alloc, "\"Name\":");
            try appendJsonEscaped(alloc, &out, n);
            first = false;
        }
        if (_.labels.len > 0) {
            if (!first) try out.append(alloc, ',');
            first = false;
            try out.appendSlice(alloc, "\"Labels\":");
            const lj = try serializeStringMapJsonAlloc(alloc, _.labels);
            defer { unsafe { alloc.free(lj); } }
            try out.appendSlice(alloc, lj);
        }
        if (r := _.role) {
            if (!first) try out.append(alloc, ',');
            first = false;
            try out.appendSlice(alloc, "\"Role\":");
            try appendJsonEscaped(alloc, &out, r.asStr());
        }
        if (a := _.availability) {
            if (!first) try out.append(alloc, ',');
            try out.appendSlice(alloc, "\"Availability\":");
            try appendJsonEscaped(alloc, &out, a.asStr());
        }
        try out.append(alloc, '}');
        return out.toOwnedSlice(alloc);
    }
}

/// Query options for `GET /nodes`.
pub struct ListNodesOptions {
    pub filters: []const FilterEntry = [],

    pub fn toQueryAlloc(alloc: std.mem.Allocator): ![]u8 {
        let qb = QueryBuilder.init();
        defer qb.deinit(alloc);
        if (_.filters.len > 0) {
            const fj = try serializeFiltersJsonAlloc(alloc, _.filters);
            defer { unsafe { alloc.free(fj); } }
            try qb.add(alloc, "filters", fj);
        }
        return qb.toOwnedSlice(alloc);
    }
}

/// Query options for `DELETE /nodes/{id}`.
pub struct DeleteNodeOptions {
    pub force: bool = false,

    pub fn toQueryAlloc(alloc: std.mem.Allocator): ![]u8 {
        let qb = QueryBuilder.init();
        defer qb.deinit(alloc);
        if (_.force) try qb.addBool(alloc, "force", true);
        return qb.toOwnedSlice(alloc);
    }
}

/// Query options for `POST /nodes/{id}/update`.
pub struct UpdateNodeOptions {
    pub version: i64 = 0,

    pub fn toQueryAlloc(alloc: std.mem.Allocator): ![]u8 {
        let qb = QueryBuilder.init();
        defer qb.deinit(alloc);
        try qb.addInt(alloc, "version", _.version);
        return qb.toOwnedSlice(alloc);
    }
}

/// 1. `GET /nodes` — List Swarm nodes.
pub fn buildListNodesRequest(
    alloc: std.mem.Allocator,
    docker: *const Docker,
    options: ListNodesOptions?,
): !BuildRequestResult {
    if (opts := options) {
        const qs = try opts.toQueryAlloc(alloc);
        defer { unsafe { alloc.free(qs); } }
        return docker.buildGet(alloc, "/nodes", if (qs.len > 0) qs else null);
    }
    return docker.buildGet(alloc, "/nodes", null);
}

/// 2. `GET /nodes/{id}` — Inspect a Swarm node.
pub fn buildInspectNodeRequest(
    alloc: std.mem.Allocator,
    docker: *const Docker,
    node_name: []const u8,
): !BuildRequestResult {
    const escaped = try escapeSegmentAlloc(alloc, node_name);
    defer { unsafe { alloc.free(escaped); } }
    const path = try std.fmt.allocPrint(alloc, "/nodes/{s}", .{ escaped });
    defer { unsafe { alloc.free(path); } }
    return docker.buildGet(alloc, path, null);
}

/// 3. `DELETE /nodes/{id}` — Delete a Swarm node.
pub fn buildDeleteNodeRequest(
    alloc: std.mem.Allocator,
    docker: *const Docker,
    node_name: []const u8,
    options: DeleteNodeOptions?,
): !BuildRequestResult {
    const escaped = try escapeSegmentAlloc(alloc, node_name);
    defer { unsafe { alloc.free(escaped); } }
    const path = try std.fmt.allocPrint(alloc, "/nodes/{s}", .{ escaped });
    defer { unsafe { alloc.free(path); } }
    if (opts := options) {
        const qs = try opts.toQueryAlloc(alloc);
        defer { unsafe { alloc.free(qs); } }
        return docker.buildDelete(alloc, path, if (qs.len > 0) qs else null);
    }
    return docker.buildDelete(alloc, path, null);
}

/// 4. `POST /nodes/{id}/update` — Update a Swarm node.
pub fn buildUpdateNodeRequest(
    alloc: std.mem.Allocator,
    docker: *const Docker,
    node_name: []const u8,
    spec: NodeSpec,
    options: UpdateNodeOptions,
): !BuildRequestResult {
    const escaped = try escapeSegmentAlloc(alloc, node_name);
    defer { unsafe { alloc.free(escaped); } }
    const path = try std.fmt.allocPrint(alloc, "/nodes/{s}/update", .{ escaped });
    defer { unsafe { alloc.free(path); } }
    const qs = try options.toQueryAlloc(alloc);
    defer { unsafe { alloc.free(qs); } }
    const body = try spec.toJsonAlloc(alloc);
    defer { unsafe { alloc.free(body); } }
    return docker.buildPostJson(alloc, path, qs, body);
}
