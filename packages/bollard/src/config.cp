// Config API: manage and inspect Docker Swarm configs.
// Mirrors `crates.io/bollard@0.22.0/src/config.rs`.

const std = @import("std");
import { Method } from "cap:http";
import { appendJsonEscaped, base64StandardEncodeAlloc } from "./auth.cp";
import { escapeSegmentAlloc, QueryBuilder } from "./uri.cp";
import { BuildRequestResult, BodyType, FilterEntry, StringPair, serializeFiltersJsonAlloc, serializeStringMapJsonAlloc } from "./docker_types.cp";
import { Docker } from "./docker_client.cp";

/// Swarm object version index used for optimistic concurrency on updates.
pub struct ObjectVersion {
    pub index: u64 = 0,
}

/// Generic ID response returned by create endpoints (`{"ID": "..."}`).
pub struct IdResponse {
    pub id: []const u8 = "",
}

/// Driver descriptor for templating or external secret/config backends.
pub struct DriverSpec {
    pub name: []const u8 = "",
    pub options: []const StringPair = [],
}

/// User-defined specification for creating or updating a Swarm config.
pub struct ConfigSpec {
    pub name: ([]const u8)? = null,
    pub labels: []const StringPair = [],
    /// Base64-url-safe or standard-base64 encoded config data.
    pub data: ([]const u8)? = null,
    pub templating: DriverSpec? = null,

    pub static fn init(name: []const u8, data_b64: []const u8): ConfigSpec {
        return ConfigSpec {
            name: name,
            data: data_b64,
        };
    }

    /// Encode raw bytes as base64 and serialize this `ConfigSpec` to JSON.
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
        if (d := _.data) {
            if (!first) try out.append(alloc, ',');
            first = false;
            try out.appendSlice(alloc, "\"Data\":");
            try appendJsonEscaped(alloc, &out, d);
        }
        if (tpl := _.templating) {
            if (!first) try out.append(alloc, ',');
            try out.appendSlice(alloc, "\"Templating\":{\"Name\":");
            try appendJsonEscaped(alloc, &out, tpl.name);
            if (tpl.options.len > 0) {
                try out.appendSlice(alloc, ",\"Options\":");
                const oj = try serializeStringMapJsonAlloc(alloc, tpl.options);
                defer { unsafe { alloc.free(oj); } }
                try out.appendSlice(alloc, oj);
            }
            try out.append(alloc, '}');
        }
        try out.append(alloc, '}');
        return out.toOwnedSlice(alloc);
    }
}

/// Swarm Config resource model returned by Docker Engine API.
pub struct Config {
    pub id: ([]const u8)? = null,
    pub version: ObjectVersion? = null,
    pub created_at: ([]const u8)? = null,
    pub updated_at: ([]const u8)? = null,
    pub spec: ConfigSpec? = null,
}

/// Query options for `GET /configs`.
pub struct ListConfigsOptions {
    pub filters: []const FilterEntry = [],

    pub static fn defaultOptions(): ListConfigsOptions {
        return ListConfigsOptions {};
    }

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

/// Query options for `POST /configs/{id}/update`.
pub struct UpdateConfigOptions {
    pub version: i64 = 0,

    pub static fn init(version: i64): UpdateConfigOptions {
        return UpdateConfigOptions { version: version };
    }

    pub fn toQueryAlloc(alloc: std.mem.Allocator): ![]u8 {
        let qb = QueryBuilder.init();
        defer qb.deinit(alloc);
        try qb.addInt(alloc, "version", _.version);
        return qb.toOwnedSlice(alloc);
    }
}

/// Build `GET /configs` request.
pub fn buildListConfigsRequest(
    alloc: std.mem.Allocator,
    docker: *const Docker,
    options: ListConfigsOptions?,
): !BuildRequestResult {
    if (opts := options) {
        const qs = try opts.toQueryAlloc(alloc);
        defer { unsafe { alloc.free(qs); } }
        return docker.buildGet(alloc, "/configs", if (qs.len > 0) qs else null);
    }
    return docker.buildGet(alloc, "/configs", null);
}

/// Build `POST /configs/create` request.
pub fn buildCreateConfigRequest(
    alloc: std.mem.Allocator,
    docker: *const Docker,
    spec: ConfigSpec,
): !BuildRequestResult {
    const body = try spec.toJsonAlloc(alloc);
    defer { unsafe { alloc.free(body); } }
    return docker.buildPostJson(alloc, "/configs/create", null, body);
}

/// Build `POST /configs/create` request from raw (unencoded) config payload bytes.
pub fn buildCreateConfigFromBytesRequest(
    alloc: std.mem.Allocator,
    docker: *const Docker,
    name: []const u8,
    raw_data: []const u8,
    labels: []const StringPair,
): !BuildRequestResult {
    const b64 = try base64StandardEncodeAlloc(alloc, raw_data);
    defer { unsafe { alloc.free(b64); } }
    let spec = ConfigSpec.init(name, b64);
    spec.labels = labels;
    return buildCreateConfigRequest(alloc, docker, spec);
}

/// Build `GET /configs/{id}` request.
pub fn buildInspectConfigRequest(
    alloc: std.mem.Allocator,
    docker: *const Docker,
    config_id: []const u8,
): !BuildRequestResult {
    const escaped = try escapeSegmentAlloc(alloc, config_id);
    defer { unsafe { alloc.free(escaped); } }
    const path = try std.fmt.allocPrint(alloc, "/configs/{s}", .{ escaped });
    defer { unsafe { alloc.free(path); } }
    return docker.buildGet(alloc, path, null);
}

/// Build `DELETE /configs/{id}` request.
pub fn buildDeleteConfigRequest(
    alloc: std.mem.Allocator,
    docker: *const Docker,
    config_id: []const u8,
): !BuildRequestResult {
    const escaped = try escapeSegmentAlloc(alloc, config_id);
    defer { unsafe { alloc.free(escaped); } }
    const path = try std.fmt.allocPrint(alloc, "/configs/{s}", .{ escaped });
    defer { unsafe { alloc.free(path); } }
    return docker.buildDelete(alloc, path, null);
}

/// Build `POST /configs/{id}/update` request.
pub fn buildUpdateConfigRequest(
    alloc: std.mem.Allocator,
    docker: *const Docker,
    config_id: []const u8,
    spec: ConfigSpec,
    options: UpdateConfigOptions,
): !BuildRequestResult {
    const escaped = try escapeSegmentAlloc(alloc, config_id);
    defer { unsafe { alloc.free(escaped); } }
    const path = try std.fmt.allocPrint(alloc, "/configs/{s}/update", .{ escaped });
    defer { unsafe { alloc.free(path); } }
    const qs = try options.toQueryAlloc(alloc);
    defer { unsafe { alloc.free(qs); } }
    const body = try spec.toJsonAlloc(alloc);
    defer { unsafe { alloc.free(body); } }
    return docker.buildPostJson(alloc, path, qs, body);
}
