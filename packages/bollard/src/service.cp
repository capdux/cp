// Service API: manage Docker Swarm services and stream service logs.
// Mirrors `crates.io/bollard@0.22.0/src/service.rs`.

const std = @import("std");
import { Method } from "cap:http";
import { appendJsonEscaped, DockerCredentials, DockerCredentialsHeader } from "./auth.cp";
import { escapeSegmentAlloc, QueryBuilder } from "./uri.cp";
import {
    BuildRequestResult,
    BodyType,
    FilterEntry,
    StringPair,
    serializeFiltersJsonAlloc,
    serializeStringMapJsonAlloc,
    serializeStringArrayJsonAlloc,
} from "./docker_types.cp";
import { Docker } from "./docker_client.cp";

/// Container spec inside a Swarm service task template.
pub struct ServiceContainerSpec {
    pub image: []const u8,
    pub args: []const []const u8 = [],
    pub env: []const []const u8 = [],
    pub labels: []const StringPair = [],
}

/// Specification for creating or updating a Swarm service.
pub struct ServiceSpec {
    pub name: ([]const u8)? = null,
    pub labels: []const StringPair = [],
    pub container_spec: ServiceContainerSpec? = null,
    pub replicas: u64? = null,

    pub static fn init(name: []const u8, image: []const u8): ServiceSpec {
        return ServiceSpec {
            name: name,
            container_spec: ServiceContainerSpec { image: image },
        };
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
        if (_.labels.len > 0) {
            if (!first) try out.append(alloc, ',');
            first = false;
            try out.appendSlice(alloc, "\"Labels\":");
            const lj = try serializeStringMapJsonAlloc(alloc, _.labels);
            defer { unsafe { alloc.free(lj); } }
            try out.appendSlice(alloc, lj);
        }
        if (cs := _.container_spec) {
            if (!first) try out.append(alloc, ',');
            first = false;
            try out.appendSlice(alloc, "\"TaskTemplate\":{\"ContainerSpec\":{\"Image\":");
            try appendJsonEscaped(alloc, &out, cs.image);
            if (cs.args.len > 0) {
                try out.appendSlice(alloc, ",\"Args\":");
                const aj = try serializeStringArrayJsonAlloc(alloc, cs.args);
                defer { unsafe { alloc.free(aj); } }
                try out.appendSlice(alloc, aj);
            }
            if (cs.env.len > 0) {
                try out.appendSlice(alloc, ",\"Env\":");
                const ej = try serializeStringArrayJsonAlloc(alloc, cs.env);
                defer { unsafe { alloc.free(ej); } }
                try out.appendSlice(alloc, ej);
            }
            if (cs.labels.len > 0) {
                try out.appendSlice(alloc, ",\"Labels\":");
                const clj = try serializeStringMapJsonAlloc(alloc, cs.labels);
                defer { unsafe { alloc.free(clj); } }
                try out.appendSlice(alloc, clj);
            }
            try out.appendSlice(alloc, "}}");
        }
        if (r := _.replicas) {
            if (!first) try out.append(alloc, ',');
            const rs = try std.fmt.allocPrint(alloc, "\"Mode\":{{\"Replicated\":{{\"Replicas\":{d}}}}}", .{ r });
            defer { unsafe { alloc.free(rs); } }
            try out.appendSlice(alloc, rs);
        }
        try out.append(alloc, '}');
        return out.toOwnedSlice(alloc);
    }
}

/// Query options for `GET /services`.
pub struct ListServicesOptions {
    pub filters: []const FilterEntry = [],
    pub status: bool = false,

    pub fn toQueryAlloc(alloc: std.mem.Allocator): ![]u8 {
        let qb = QueryBuilder.init();
        defer qb.deinit(alloc);
        if (_.filters.len > 0) {
            const fj = try serializeFiltersJsonAlloc(alloc, _.filters);
            defer { unsafe { alloc.free(fj); } }
            try qb.add(alloc, "filters", fj);
        }
        if (_.status) try qb.addBool(alloc, "status", true);
        return qb.toOwnedSlice(alloc);
    }
}

/// Query options for `GET /services/{id}`.
pub struct InspectServiceOptions {
    pub insert_defaults: bool = false,

    pub fn toQueryAlloc(alloc: std.mem.Allocator): ![]u8 {
        let qb = QueryBuilder.init();
        defer qb.deinit(alloc);
        if (_.insert_defaults) try qb.addBool(alloc, "insertDefaults", true);
        return qb.toOwnedSlice(alloc);
    }
}

/// Query options for `POST /services/{id}/update`.
pub struct UpdateServiceOptions {
    pub version: i64 = 0,
    pub registry_auth_from: []const u8 = "spec",
    pub rollback: ([]const u8)? = null,

    pub fn toQueryAlloc(alloc: std.mem.Allocator): ![]u8 {
        let qb = QueryBuilder.init();
        defer qb.deinit(alloc);
        try qb.addInt(alloc, "version", _.version);
        if (_.registry_auth_from.len > 0) try qb.add(alloc, "registryAuthFrom", _.registry_auth_from);
        if (rb := _.rollback) try qb.add(alloc, "rollback", rb);
        return qb.toOwnedSlice(alloc);
    }
}

/// Query options for `GET /services/{id}/logs`.
pub struct ServiceLogsOptions {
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

/// 1. `GET /services` — List services.
pub fn buildListServicesRequest(
    alloc: std.mem.Allocator,
    docker: *const Docker,
    options: ListServicesOptions?,
): !BuildRequestResult {
    if (opts := options) {
        const qs = try opts.toQueryAlloc(alloc);
        defer { unsafe { alloc.free(qs); } }
        return docker.buildGet(alloc, "/services", if (qs.len > 0) qs else null);
    }
    return docker.buildGet(alloc, "/services", null);
}

/// 2. `POST /services/create` — Create a service.
pub fn buildCreateServiceRequest(
    alloc: std.mem.Allocator,
    docker: *const Docker,
    service_spec: ServiceSpec,
    credentials: DockerCredentials?,
): !BuildRequestResult {
    const body = try service_spec.toJsonAlloc(alloc);
    defer { unsafe { alloc.free(body); } }
    return docker.buildRequest(
        alloc,
        "/services/create",
        Method.POST,
        null,
        try BodyType.full(alloc, body),
        DockerCredentialsHeader.fromAuth(credentials),
        "application/json",
    );
}

/// 3. `GET /services/{id}` — Inspect a service.
pub fn buildInspectServiceRequest(
    alloc: std.mem.Allocator,
    docker: *const Docker,
    service_name: []const u8,
    options: InspectServiceOptions?,
): !BuildRequestResult {
    const escaped = try escapeSegmentAlloc(alloc, service_name);
    defer { unsafe { alloc.free(escaped); } }
    const path = try std.fmt.allocPrint(alloc, "/services/{s}", .{ escaped });
    defer { unsafe { alloc.free(path); } }
    if (opts := options) {
        const qs = try opts.toQueryAlloc(alloc);
        defer { unsafe { alloc.free(qs); } }
        return docker.buildGet(alloc, path, if (qs.len > 0) qs else null);
    }
    return docker.buildGet(alloc, path, null);
}

/// 4. `DELETE /services/{id}` — Delete a service.
pub fn buildDeleteServiceRequest(
    alloc: std.mem.Allocator,
    docker: *const Docker,
    service_name: []const u8,
): !BuildRequestResult {
    const escaped = try escapeSegmentAlloc(alloc, service_name);
    defer { unsafe { alloc.free(escaped); } }
    const path = try std.fmt.allocPrint(alloc, "/services/{s}", .{ escaped });
    defer { unsafe { alloc.free(path); } }
    return docker.buildDelete(alloc, path, null);
}

/// 5. `POST /services/{id}/update` — Update a service.
pub fn buildUpdateServiceRequest(
    alloc: std.mem.Allocator,
    docker: *const Docker,
    service_name: []const u8,
    spec: ServiceSpec,
    options: UpdateServiceOptions,
    credentials: DockerCredentials?,
): !BuildRequestResult {
    const escaped = try escapeSegmentAlloc(alloc, service_name);
    defer { unsafe { alloc.free(escaped); } }
    const path = try std.fmt.allocPrint(alloc, "/services/{s}/update", .{ escaped });
    defer { unsafe { alloc.free(path); } }
    const qs = try options.toQueryAlloc(alloc);
    defer { unsafe { alloc.free(qs); } }
    const body = try spec.toJsonAlloc(alloc);
    defer { unsafe { alloc.free(body); } }
    return docker.buildRequest(
        alloc,
        path,
        Method.POST,
        qs,
        try BodyType.full(alloc, body),
        DockerCredentialsHeader.fromAuth(credentials),
        "application/json",
    );
}

/// 6. `GET /services/{id}/logs` — Fetch service logs.
pub fn buildServiceLogsRequest(
    alloc: std.mem.Allocator,
    docker: *const Docker,
    service_name: []const u8,
    options: ServiceLogsOptions?,
): !BuildRequestResult {
    const escaped = try escapeSegmentAlloc(alloc, service_name);
    defer { unsafe { alloc.free(escaped); } }
    const path = try std.fmt.allocPrint(alloc, "/services/{s}/logs", .{ escaped });
    defer { unsafe { alloc.free(path); } }
    if (opts := options) {
        const qs = try opts.toQueryAlloc(alloc);
        defer { unsafe { alloc.free(qs); } }
        return docker.buildGet(alloc, path, if (qs.len > 0) qs else null);
    }
    return docker.buildGet(alloc, path, null);
}
