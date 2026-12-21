// Plugin API: list, inspect, install, enable, disable, upgrade, push, configure, and remove Docker plugins.
// Mirrors `crates.io/bollard@0.22.0/src/plugin.rs`.

const std = @import("std");
import { OwnedBytes } from "cap:col";

import { Method } from "cap:http";
import { appendJsonEscaped, DockerCredentials, DockerCredentialsHeader } from "./auth.cp";
import { escapeReferenceAlloc, QueryBuilder } from "./uri.cp";
import {
    BuildRequestResult,
    BodyType,
    FilterEntry,
    serializeFiltersJsonAlloc,
    serializeStringArrayJsonAlloc,
} from "./docker_types.cp";
import { Docker } from "./docker_client.cp";

/// Privilege granted to a Docker plugin during install or upgrade.
pub struct PluginPrivilege {
    pub name: []const u8,
    pub description: []const u8 = "",
    pub value: []const []const u8 = [],

    pub fn toJsonAlloc(alloc: std.mem.Allocator): ![]u8 {
        let out = std.ArrayList(u8).empty;
        errdefer out.deinit(alloc);
        try out.appendSlice(alloc, "{\"Name\":");
        try appendJsonEscaped(alloc, &out, _.name);
        try out.appendSlice(alloc, ",\"Description\":");
        try appendJsonEscaped(alloc, &out, _.description);
        try out.appendSlice(alloc, ",\"Value\":");
        const vj = try serializeStringArrayJsonAlloc(alloc, _.value);
        defer { unsafe { alloc.free(vj); } }
        try out.appendSlice(alloc, vj);
        try out.append(alloc, '}');
        return out.toOwnedSlice(alloc);
    }
}

/// Serialize a list of `PluginPrivilege` items as a JSON array.
pub fn serializePrivilegesJsonAlloc(alloc: std.mem.Allocator, privileges: []const PluginPrivilege): ![]u8 {
    let out = OwnedBytes.init(alloc);
    try out.appendByte('[');
    let i: usize = 0;
    while (i < privileges.len) {
        if (i > 0) try out.appendByte(',');
        const pj = try privileges[i].toJsonAlloc(alloc);
        defer { unsafe { alloc.free(pj); } }
        try out.appendSlice(pj);
        i += 1;
    }
    try out.appendByte(']');
    return out.toOwnedSlice();
}

/// Query options for `GET /plugins`.
pub struct ListPluginsOptions {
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

/// Query options for `DELETE /plugins/{name}`.
pub struct RemovePluginOptions {
    pub force: bool = false,

    pub fn toQueryAlloc(alloc: std.mem.Allocator): ![]u8 {
        let qb = QueryBuilder.init();
        defer qb.deinit(alloc);
        if (_.force) try qb.addBool(alloc, "force", true);
        return qb.toOwnedSlice(alloc);
    }
}

/// Query options for `POST /plugins/{name}/enable`.
pub struct EnablePluginOptions {
    pub timeout: i64 = 0,

    pub fn toQueryAlloc(alloc: std.mem.Allocator): ![]u8 {
        let qb = QueryBuilder.init();
        defer qb.deinit(alloc);
        if (_.timeout > 0) try qb.addInt(alloc, "timeout", _.timeout);
        return qb.toOwnedSlice(alloc);
    }
}

/// Query options for `POST /plugins/{name}/disable`.
pub struct DisablePluginOptions {
    pub force: bool = false,

    pub fn toQueryAlloc(alloc: std.mem.Allocator): ![]u8 {
        let qb = QueryBuilder.init();
        defer qb.deinit(alloc);
        if (_.force) try qb.addBool(alloc, "force", true);
        return qb.toOwnedSlice(alloc);
    }
}

/// Query options for `GET /plugins/privileges`.
pub struct GetPluginPrivilegesOptions {
    pub remote: []const u8,

    pub fn toQueryAlloc(alloc: std.mem.Allocator): ![]u8 {
        let qb = QueryBuilder.init();
        defer qb.deinit(alloc);
        try qb.add(alloc, "remote", _.remote);
        return qb.toOwnedSlice(alloc);
    }
}

/// Query options for `POST /plugins/pull` (`install_plugin`).
pub struct InstallPluginOptions {
    pub remote: []const u8,
    pub name: ([]const u8)? = null,

    pub fn toQueryAlloc(alloc: std.mem.Allocator): ![]u8 {
        let qb = QueryBuilder.init();
        defer qb.deinit(alloc);
        try qb.add(alloc, "remote", _.remote);
        if (n := _.name) try qb.add(alloc, "name", n);
        return qb.toOwnedSlice(alloc);
    }
}

/// Query options for `POST /plugins/create`.
pub struct CreatePluginOptions {
    pub name: []const u8,

    pub fn toQueryAlloc(alloc: std.mem.Allocator): ![]u8 {
        let qb = QueryBuilder.init();
        defer qb.deinit(alloc);
        try qb.add(alloc, "name", _.name);
        return qb.toOwnedSlice(alloc);
    }
}

/// Query options for `POST /plugins/{name}/upgrade`.
pub struct UpgradePluginOptions {
    pub remote: []const u8,

    pub fn toQueryAlloc(alloc: std.mem.Allocator): ![]u8 {
        let qb = QueryBuilder.init();
        defer qb.deinit(alloc);
        try qb.add(alloc, "remote", _.remote);
        return qb.toOwnedSlice(alloc);
    }
}

/// 1. `GET /plugins` — List installed plugins.
pub fn buildListPluginsRequest(
    alloc: std.mem.Allocator,
    docker: *const Docker,
    options: ListPluginsOptions?,
): !BuildRequestResult {
    if (opts := options) {
        const qs = try opts.toQueryAlloc(alloc);
        defer { unsafe { alloc.free(qs); } }
        return docker.buildGet(alloc, "/plugins", if (qs.len > 0) qs else null);
    }
    return docker.buildGet(alloc, "/plugins", null);
}

/// 2. `GET /plugins/{name}/json` — Inspect a plugin.
pub fn buildInspectPluginRequest(
    alloc: std.mem.Allocator,
    docker: *const Docker,
    plugin_name: []const u8,
): !BuildRequestResult {
    const escaped = try escapeReferenceAlloc(alloc, plugin_name);
    defer { unsafe { alloc.free(escaped); } }
    const path = try std.fmt.allocPrint(alloc, "/plugins/{s}/json", .{ escaped });
    defer { unsafe { alloc.free(path); } }
    return docker.buildGet(alloc, path, null);
}

/// 3. `DELETE /plugins/{name}` — Remove a plugin.
pub fn buildRemovePluginRequest(
    alloc: std.mem.Allocator,
    docker: *const Docker,
    plugin_name: []const u8,
    options: RemovePluginOptions?,
): !BuildRequestResult {
    const escaped = try escapeReferenceAlloc(alloc, plugin_name);
    defer { unsafe { alloc.free(escaped); } }
    const path = try std.fmt.allocPrint(alloc, "/plugins/{s}", .{ escaped });
    defer { unsafe { alloc.free(path); } }
    if (opts := options) {
        const qs = try opts.toQueryAlloc(alloc);
        defer { unsafe { alloc.free(qs); } }
        return docker.buildDelete(alloc, path, if (qs.len > 0) qs else null);
    }
    return docker.buildDelete(alloc, path, null);
}

/// 4. `POST /plugins/{name}/enable` — Enable a plugin.
pub fn buildEnablePluginRequest(
    alloc: std.mem.Allocator,
    docker: *const Docker,
    plugin_name: []const u8,
    options: EnablePluginOptions?,
): !BuildRequestResult {
    const escaped = try escapeReferenceAlloc(alloc, plugin_name);
    defer { unsafe { alloc.free(escaped); } }
    const path = try std.fmt.allocPrint(alloc, "/plugins/{s}/enable", .{ escaped });
    defer { unsafe { alloc.free(path); } }
    if (opts := options) {
        const qs = try opts.toQueryAlloc(alloc);
        defer { unsafe { alloc.free(qs); } }
        return docker.buildPostJson(alloc, path, if (qs.len > 0) qs else null, null);
    }
    return docker.buildPostJson(alloc, path, null, null);
}

/// 5. `POST /plugins/{name}/disable` — Disable a plugin.
pub fn buildDisablePluginRequest(
    alloc: std.mem.Allocator,
    docker: *const Docker,
    plugin_name: []const u8,
    options: DisablePluginOptions?,
): !BuildRequestResult {
    const escaped = try escapeReferenceAlloc(alloc, plugin_name);
    defer { unsafe { alloc.free(escaped); } }
    const path = try std.fmt.allocPrint(alloc, "/plugins/{s}/disable", .{ escaped });
    defer { unsafe { alloc.free(path); } }
    if (opts := options) {
        const qs = try opts.toQueryAlloc(alloc);
        defer { unsafe { alloc.free(qs); } }
        return docker.buildPostJson(alloc, path, if (qs.len > 0) qs else null, null);
    }
    return docker.buildPostJson(alloc, path, null, null);
}

/// 6. `GET /plugins/privileges` — Fetch privileges required by a remote plugin.
pub fn buildGetPluginPrivilegesRequest(
    alloc: std.mem.Allocator,
    docker: *const Docker,
    options: GetPluginPrivilegesOptions,
): !BuildRequestResult {
    const qs = try options.toQueryAlloc(alloc);
    defer { unsafe { alloc.free(qs); } }
    return docker.buildGet(alloc, "/plugins/privileges", qs);
}

/// 7. `POST /plugins/pull` — Pull and install a plugin with granted privileges.
pub fn buildInstallPluginRequest(
    alloc: std.mem.Allocator,
    docker: *const Docker,
    options: InstallPluginOptions,
    privileges: []const PluginPrivilege,
    credentials: DockerCredentials?,
): !BuildRequestResult {
    const qs = try options.toQueryAlloc(alloc);
    defer { unsafe { alloc.free(qs); } }
    const body = try serializePrivilegesJsonAlloc(alloc, privileges);
    defer { unsafe { alloc.free(body); } }
    return docker.buildRequest(
        alloc,
        "/plugins/pull",
        Method.POST,
        qs,
        try BodyType.full(alloc, body),
        DockerCredentialsHeader.fromAuth(credentials),
        "application/json",
    );
}

/// 8. `POST /plugins/create` — Create a plugin from a tar archive context.
pub fn buildCreatePluginRequest(
    alloc: std.mem.Allocator,
    docker: *const Docker,
    options: CreatePluginOptions,
    tar_payload: []const u8,
): !BuildRequestResult {
    const qs = try options.toQueryAlloc(alloc);
    defer { unsafe { alloc.free(qs); } }
    return docker.buildPostBinary(alloc, "/plugins/create", qs, tar_payload, "application/x-tar", DockerCredentialsHeader.none());
}

/// 9. `POST /plugins/{name}/upgrade` — Upgrade an installed plugin.
pub fn buildUpgradePluginRequest(
    alloc: std.mem.Allocator,
    docker: *const Docker,
    plugin_name: []const u8,
    options: UpgradePluginOptions,
    privileges: []const PluginPrivilege,
    credentials: DockerCredentials?,
): !BuildRequestResult {
    const escaped = try escapeReferenceAlloc(alloc, plugin_name);
    defer { unsafe { alloc.free(escaped); } }
    const path = try std.fmt.allocPrint(alloc, "/plugins/{s}/upgrade", .{ escaped });
    defer { unsafe { alloc.free(path); } }
    const qs = try options.toQueryAlloc(alloc);
    defer { unsafe { alloc.free(qs); } }
    const body = try serializePrivilegesJsonAlloc(alloc, privileges);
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

/// 10. `POST /plugins/{name}/push` — Push a plugin to a registry.
pub fn buildPushPluginRequest(
    alloc: std.mem.Allocator,
    docker: *const Docker,
    plugin_name: []const u8,
    credentials: DockerCredentials?,
): !BuildRequestResult {
    const escaped = try escapeReferenceAlloc(alloc, plugin_name);
    defer { unsafe { alloc.free(escaped); } }
    const path = try std.fmt.allocPrint(alloc, "/plugins/{s}/push", .{ escaped });
    defer { unsafe { alloc.free(path); } }
    return docker.buildRequest(
        alloc,
        path,
        Method.POST,
        null,
        BodyType.empty(),
        DockerCredentialsHeader.fromAuth(credentials),
        null,
    );
}

/// 11. `POST /plugins/{name}/set` — Configure plugin settings (`["KEY=VAL", ...]`).
pub fn buildSetPluginConfigRequest(
    alloc: std.mem.Allocator,
    docker: *const Docker,
    plugin_name: []const u8,
    settings: []const []const u8,
): !BuildRequestResult {
    const escaped = try escapeReferenceAlloc(alloc, plugin_name);
    defer { unsafe { alloc.free(escaped); } }
    const path = try std.fmt.allocPrint(alloc, "/plugins/{s}/set", .{ escaped });
    defer { unsafe { alloc.free(path); } }
    const body = try serializeStringArrayJsonAlloc(alloc, settings);
    defer { unsafe { alloc.free(body); } }
    return docker.buildPostJson(alloc, path, null, body);
}
