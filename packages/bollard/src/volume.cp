// Volume API: list, create, inspect, remove, and prune Docker volumes.
// Mirrors `crates.io/bollard@0.22.0/src/volume.rs`.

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

/// Query options for `GET /volumes`.
pub struct ListVolumesOptions {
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

/// Request body for `POST /volumes/create`.
pub struct VolumeCreateRequest {
    pub name: ([]const u8)? = null,
    pub driver: ([]const u8)? = null,
    pub driver_opts: []const StringPair = [],
    pub labels: []const StringPair = [],

    pub static fn init(name: []const u8): VolumeCreateRequest {
        return VolumeCreateRequest { name: name };
    }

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
        if (d := _.driver) {
            if (!first) try out.append(alloc, ',');
            first = false;
            try out.appendSlice(alloc, "\"Driver\":");
            try appendJsonEscaped(alloc, &out, d);
        }
        if (_.driver_opts.len > 0) {
            if (!first) try out.append(alloc, ',');
            first = false;
            try out.appendSlice(alloc, "\"DriverOpts\":");
            const dj = try serializeStringMapJsonAlloc(alloc, _.driver_opts);
            defer { unsafe { alloc.free(dj); } }
            try out.appendSlice(alloc, dj);
        }
        if (_.labels.len > 0) {
            if (!first) try out.append(alloc, ',');
            try out.appendSlice(alloc, "\"Labels\":");
            const lj = try serializeStringMapJsonAlloc(alloc, _.labels);
            defer { unsafe { alloc.free(lj); } }
            try out.appendSlice(alloc, lj);
        }
        try out.append(alloc, '}');
        return out.toOwnedSlice(alloc);
    }
}

/// Query options for `DELETE /volumes/{name}`.
pub struct RemoveVolumeOptions {
    pub force: bool = false,

    pub fn toQueryAlloc(alloc: std.mem.Allocator): ![]u8 {
        let qb = QueryBuilder.init();
        defer qb.deinit(alloc);
        if (_.force) try qb.addBool(alloc, "force", true);
        return qb.toOwnedSlice(alloc);
    }
}

/// Query options for `POST /volumes/prune`.
pub struct PruneVolumesOptions {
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

/// 1. `GET /volumes` — List volumes.
pub fn buildListVolumesRequest(
    alloc: std.mem.Allocator,
    docker: *const Docker,
    options: ListVolumesOptions?,
): !BuildRequestResult {
    if (opts := options) {
        const qs = try opts.toQueryAlloc(alloc);
        defer { unsafe { alloc.free(qs); } }
        return docker.buildGet(alloc, "/volumes", if (qs.len > 0) qs else null);
    }
    return docker.buildGet(alloc, "/volumes", null);
}

/// 2. `POST /volumes/create` — Create a volume.
pub fn buildCreateVolumeRequest(
    alloc: std.mem.Allocator,
    docker: *const Docker,
    config: VolumeCreateRequest,
): !BuildRequestResult {
    const body = try config.toJsonAlloc(alloc);
    defer { unsafe { alloc.free(body); } }
    return docker.buildPostJson(alloc, "/volumes/create", null, body);
}

/// 3. `GET /volumes/{name}` — Inspect a volume.
pub fn buildInspectVolumeRequest(
    alloc: std.mem.Allocator,
    docker: *const Docker,
    volume_name: []const u8,
): !BuildRequestResult {
    const escaped = try escapeSegmentAlloc(alloc, volume_name);
    defer { unsafe { alloc.free(escaped); } }
    const path = try std.fmt.allocPrint(alloc, "/volumes/{s}", .{ escaped });
    defer { unsafe { alloc.free(path); } }
    return docker.buildGet(alloc, path, null);
}

/// 4. `DELETE /volumes/{name}` — Remove a volume.
pub fn buildRemoveVolumeRequest(
    alloc: std.mem.Allocator,
    docker: *const Docker,
    volume_name: []const u8,
    options: RemoveVolumeOptions?,
): !BuildRequestResult {
    const escaped = try escapeSegmentAlloc(alloc, volume_name);
    defer { unsafe { alloc.free(escaped); } }
    const path = try std.fmt.allocPrint(alloc, "/volumes/{s}", .{ escaped });
    defer { unsafe { alloc.free(path); } }
    if (opts := options) {
        const qs = try opts.toQueryAlloc(alloc);
        defer { unsafe { alloc.free(qs); } }
        return docker.buildDelete(alloc, path, if (qs.len > 0) qs else null);
    }
    return docker.buildDelete(alloc, path, null);
}

/// 5. `POST /volumes/prune` — Delete unused volumes.
pub fn buildPruneVolumesRequest(
    alloc: std.mem.Allocator,
    docker: *const Docker,
    options: PruneVolumesOptions?,
): !BuildRequestResult {
    if (opts := options) {
        const qs = try opts.toQueryAlloc(alloc);
        defer { unsafe { alloc.free(qs); } }
        return docker.buildPostJson(alloc, "/volumes/prune", if (qs.len > 0) qs else null, null);
    }
    return docker.buildPostJson(alloc, "/volumes/prune", null, null);
}
