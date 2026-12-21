// Task API: list, inspect, and stream logs from Docker Swarm tasks.
// Mirrors `crates.io/bollard@0.22.0/src/task.rs`.

const std = @import("std");
import { escapeSegmentAlloc, QueryBuilder } from "./uri.cp";
import { BuildRequestResult, FilterEntry, serializeFiltersJsonAlloc } from "./docker_types.cp";
import { Docker } from "./docker_client.cp";

/// Query options for `GET /tasks`.
pub struct ListTasksOptions {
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

/// Query options for `GET /tasks/{id}/logs`.
pub struct TaskLogsOptions {
    pub details: bool = false,
    pub follow: bool = false,
    pub stdout: bool = false,
    pub stderr: bool = false,
    pub since: i64 = 0,
    pub timestamps: bool = false,
    pub tail: []const u8 = "all",

    pub fn toQueryAlloc(alloc: std.mem.Allocator): ![]u8 {
        let qb = QueryBuilder.init();
        defer qb.deinit(alloc);
        if (_.details) try qb.addBool(alloc, "details", true);
        if (_.follow) try qb.addBool(alloc, "follow", true);
        if (_.stdout) try qb.addBool(alloc, "stdout", true);
        if (_.stderr) try qb.addBool(alloc, "stderr", true);
        if (_.since > 0) try qb.addInt(alloc, "since", _.since);
        if (_.timestamps) try qb.addBool(alloc, "timestamps", true);
        if (_.tail.len > 0) try qb.add(alloc, "tail", _.tail);
        return qb.toOwnedSlice(alloc);
    }
}

/// 1. `GET /tasks` — List Swarm tasks.
pub fn buildListTasksRequest(
    alloc: std.mem.Allocator,
    docker: *const Docker,
    options: ListTasksOptions?,
): !BuildRequestResult {
    if (opts := options) {
        const qs = try opts.toQueryAlloc(alloc);
        defer { unsafe { alloc.free(qs); } }
        return docker.buildGet(alloc, "/tasks", if (qs.len > 0) qs else null);
    }
    return docker.buildGet(alloc, "/tasks", null);
}

/// 2. `GET /tasks/{id}` — Inspect a Swarm task.
pub fn buildInspectTaskRequest(
    alloc: std.mem.Allocator,
    docker: *const Docker,
    task_id: []const u8,
): !BuildRequestResult {
    const escaped = try escapeSegmentAlloc(alloc, task_id);
    defer { unsafe { alloc.free(escaped); } }
    const path = try std.fmt.allocPrint(alloc, "/tasks/{s}", .{ escaped });
    defer { unsafe { alloc.free(path); } }
    return docker.buildGet(alloc, path, null);
}

/// 3. `GET /tasks/{id}/logs` — Fetch Swarm task logs.
pub fn buildTaskLogsRequest(
    alloc: std.mem.Allocator,
    docker: *const Docker,
    task_id: []const u8,
    options: TaskLogsOptions?,
): !BuildRequestResult {
    const escaped = try escapeSegmentAlloc(alloc, task_id);
    defer { unsafe { alloc.free(escaped); } }
    const path = try std.fmt.allocPrint(alloc, "/tasks/{s}/logs", .{ escaped });
    defer { unsafe { alloc.free(path); } }
    if (opts := options) {
        const qs = try opts.toQueryAlloc(alloc);
        defer { unsafe { alloc.free(qs); } }
        return docker.buildGet(alloc, path, if (qs.len > 0) qs else null);
    }
    return docker.buildGet(alloc, path, null);
}
