// Secret API: manage and inspect Docker Swarm secrets.
// Mirrors `crates.io/bollard@0.22.0/src/secret.rs`.

const std = @import("std");
import { appendJsonEscaped, base64StandardEncodeAlloc } from "./auth.cp";
import { escapeSegmentAlloc, QueryBuilder } from "./uri.cp";
import {
    BuildRequestResult,
    FilterEntry,
    StringPair,
    serializeFiltersJsonAlloc,
    serializeStringMapJsonAlloc,
} from "./docker_types.cp";
import { Docker } from "./docker_client.cp";
import { DriverSpec } from "./config.cp";

/// User-defined specification for creating or updating a Swarm secret.
pub struct SecretSpec {
    pub name: ([]const u8)? = null,
    pub labels: []const StringPair = [],
    /// Base64-encoded secret payload data.
    pub data: ([]const u8)? = null,
    pub driver: DriverSpec? = null,
    pub templating: DriverSpec? = null,

    pub static fn init(name: []const u8, data_b64: []const u8): SecretSpec {
        return SecretSpec {
            name: name,
            data: data_b64,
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
        if (d := _.data) {
            if (!first) try out.append(alloc, ',');
            first = false;
            try out.appendSlice(alloc, "\"Data\":");
            try appendJsonEscaped(alloc, &out, d);
        }
        if (drv := _.driver) {
            if (!first) try out.append(alloc, ',');
            first = false;
            try appendDriverField(alloc, &out, "Driver", drv);
        }
        if (tpl := _.templating) {
            if (!first) try out.append(alloc, ',');
            try appendDriverField(alloc, &out, "Templating", tpl);
        }
        try out.append(alloc, '}');
        return out.toOwnedSlice(alloc);
    }
}

fn appendDriverField(alloc: std.mem.Allocator, out: *std.ArrayList(u8), field_name: []const u8, drv: DriverSpec): !void {
    try out.append(alloc, '"');
    try out.appendSlice(alloc, field_name);
    try out.appendSlice(alloc, "\":{\"Name\":");
    try appendJsonEscaped(alloc, out, drv.name);
    if (drv.options.len > 0) {
        try out.appendSlice(alloc, ",\"Options\":");
        const oj = try serializeStringMapJsonAlloc(alloc, drv.options);
        defer { unsafe { alloc.free(oj); } }
        try out.appendSlice(alloc, oj);
    }
    try out.append(alloc, '}');
}

/// Query options for `GET /secrets`.
pub struct ListSecretsOptions {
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

/// Query options for `POST /secrets/{id}/update`.
pub struct UpdateSecretOptions {
    pub version: i64 = 0,

    pub fn toQueryAlloc(alloc: std.mem.Allocator): ![]u8 {
        let qb = QueryBuilder.init();
        defer qb.deinit(alloc);
        try qb.addInt(alloc, "version", _.version);
        return qb.toOwnedSlice(alloc);
    }
}

/// 1. `GET /secrets` — List secrets.
pub fn buildListSecretsRequest(
    alloc: std.mem.Allocator,
    docker: *const Docker,
    options: ListSecretsOptions?,
): !BuildRequestResult {
    if (opts := options) {
        const qs = try opts.toQueryAlloc(alloc);
        defer { unsafe { alloc.free(qs); } }
        return docker.buildGet(alloc, "/secrets", if (qs.len > 0) qs else null);
    }
    return docker.buildGet(alloc, "/secrets", null);
}

/// 2. `POST /secrets/create` — Create a secret.
pub fn buildCreateSecretRequest(
    alloc: std.mem.Allocator,
    docker: *const Docker,
    spec: SecretSpec,
): !BuildRequestResult {
    const body = try spec.toJsonAlloc(alloc);
    defer { unsafe { alloc.free(body); } }
    return docker.buildPostJson(alloc, "/secrets/create", null, body);
}

/// Convenience helper: create a secret from raw unencoded bytes.
pub fn buildCreateSecretFromBytesRequest(
    alloc: std.mem.Allocator,
    docker: *const Docker,
    name: []const u8,
    raw_data: []const u8,
    labels: []const StringPair,
): !BuildRequestResult {
    const b64 = try base64StandardEncodeAlloc(alloc, raw_data);
    defer { unsafe { alloc.free(b64); } }
    let spec = SecretSpec.init(name, b64);
    spec.labels = labels;
    return buildCreateSecretRequest(alloc, docker, spec);
}

/// 3. `GET /secrets/{id}` — Inspect a secret.
pub fn buildInspectSecretRequest(
    alloc: std.mem.Allocator,
    docker: *const Docker,
    secret_id: []const u8,
): !BuildRequestResult {
    const escaped = try escapeSegmentAlloc(alloc, secret_id);
    defer { unsafe { alloc.free(escaped); } }
    const path = try std.fmt.allocPrint(alloc, "/secrets/{s}", .{ escaped });
    defer { unsafe { alloc.free(path); } }
    return docker.buildGet(alloc, path, null);
}

/// 4. `DELETE /secrets/{id}` — Delete a secret.
pub fn buildDeleteSecretRequest(
    alloc: std.mem.Allocator,
    docker: *const Docker,
    secret_id: []const u8,
): !BuildRequestResult {
    const escaped = try escapeSegmentAlloc(alloc, secret_id);
    defer { unsafe { alloc.free(escaped); } }
    const path = try std.fmt.allocPrint(alloc, "/secrets/{s}", .{ escaped });
    defer { unsafe { alloc.free(path); } }
    return docker.buildDelete(alloc, path, null);
}

/// 5. `POST /secrets/{id}/update` — Update a secret.
pub fn buildUpdateSecretRequest(
    alloc: std.mem.Allocator,
    docker: *const Docker,
    secret_id: []const u8,
    spec: SecretSpec,
    options: UpdateSecretOptions,
): !BuildRequestResult {
    const escaped = try escapeSegmentAlloc(alloc, secret_id);
    defer { unsafe { alloc.free(escaped); } }
    const path = try std.fmt.allocPrint(alloc, "/secrets/{s}/update", .{ escaped });
    defer { unsafe { alloc.free(path); } }
    const qs = try options.toQueryAlloc(alloc);
    defer { unsafe { alloc.free(qs); } }
    const body = try spec.toJsonAlloc(alloc);
    defer { unsafe { alloc.free(body); } }
    return docker.buildPostJson(alloc, path, qs, body);
}
