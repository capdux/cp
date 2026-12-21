// Network API: create, inspect, list, connect, disconnect, remove, and prune Docker networks.
// Mirrors `crates.io/bollard@0.22.0/src/network.rs`.

const std = @import("std");
import { appendJsonEscaped } from "./auth.cp";
import { escapeSegmentAlloc, QueryBuilder } from "./uri.cp";
import {
    BuildRequestResult,
    FilterEntry,
    StringPair,
    serializeFiltersJsonAlloc,
    serializeStringMapJsonAlloc,
    serializeStringArrayJsonAlloc,
} from "./docker_types.cp";
import { Docker } from "./docker_client.cp";

/// IPAM pool subnet/gateway configuration.
pub struct IpamConfig {
    pub subnet: ([]const u8)? = null,
    pub ip_range: ([]const u8)? = null,
    pub gateway: ([]const u8)? = null,
}

/// IPAM driver settings for network creation.
pub struct Ipam {
    pub driver: ([]const u8)? = null,
    pub config: []const IpamConfig = [],
    pub options: []const StringPair = [],
}

/// Request body for `POST /networks/create`.
pub struct NetworkCreateRequest {
    pub name: []const u8,
    pub driver: ([]const u8)? = null,
    pub internal: bool? = null,
    pub attachable: bool? = null,
    pub ingress: bool? = null,
    pub enable_ipv6: bool? = null,
    pub ipam: Ipam? = null,
    pub options: []const StringPair = [],
    pub labels: []const StringPair = [],

    pub static fn init(name: []const u8): NetworkCreateRequest {
        return NetworkCreateRequest { name: name };
    }

    pub fn toJsonAlloc(alloc: std.mem.Allocator): ![]u8 {
        let out = std.ArrayList(u8).empty;
        errdefer out.deinit(alloc);
        try out.appendSlice(alloc, "{\"Name\":");
        try appendJsonEscaped(alloc, &out, _.name);

        if (d := _.driver) {
            try out.appendSlice(alloc, ",\"Driver\":");
            try appendJsonEscaped(alloc, &out, d);
        }
        if (v := _.internal) {
            try out.appendSlice(alloc, ",\"Internal\":");
            try out.appendSlice(alloc, if (v) "true" else "false");
        }
        if (v := _.attachable) {
            try out.appendSlice(alloc, ",\"Attachable\":");
            try out.appendSlice(alloc, if (v) "true" else "false");
        }
        if (v := _.ingress) {
            try out.appendSlice(alloc, ",\"Ingress\":");
            try out.appendSlice(alloc, if (v) "true" else "false");
        }
        if (v := _.enable_ipv6) {
            try out.appendSlice(alloc, ",\"EnableIPv6\":");
            try out.appendSlice(alloc, if (v) "true" else "false");
        }
        if (_.options.len > 0) {
            try out.appendSlice(alloc, ",\"Options\":");
            const oj = try serializeStringMapJsonAlloc(alloc, _.options);
            defer { unsafe { alloc.free(oj); } }
            try out.appendSlice(alloc, oj);
        }
        if (_.labels.len > 0) {
            try out.appendSlice(alloc, ",\"Labels\":");
            const lj = try serializeStringMapJsonAlloc(alloc, _.labels);
            defer { unsafe { alloc.free(lj); } }
            try out.appendSlice(alloc, lj);
        }
        try out.append(alloc, '}');
        return out.toOwnedSlice(alloc);
    }
}

/// Query options for `GET /networks/{id}`.
pub struct InspectNetworkOptions {
    pub verbose: bool = false,
    pub scope: ([]const u8)? = null,

    pub fn toQueryAlloc(alloc: std.mem.Allocator): ![]u8 {
        let qb = QueryBuilder.init();
        defer qb.deinit(alloc);
        if (_.verbose) try qb.addBool(alloc, "verbose", true);
        if (s := _.scope) try qb.add(alloc, "scope", s);
        return qb.toOwnedSlice(alloc);
    }
}

/// Query options for `GET /networks`.
pub struct ListNetworksOptions {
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

/// Request body for `POST /networks/{id}/connect`.
pub struct NetworkConnectRequest {
    pub container: []const u8,
    pub ipv4_address: ([]const u8)? = null,
    pub ipv6_address: ([]const u8)? = null,
    pub aliases: []const []const u8 = [],

    pub fn toJsonAlloc(alloc: std.mem.Allocator): ![]u8 {
        let out = std.ArrayList(u8).empty;
        errdefer out.deinit(alloc);
        try out.appendSlice(alloc, "{\"Container\":");
        try appendJsonEscaped(alloc, &out, _.container);
        if (_.ipv4_address != null || _.ipv6_address != null || _.aliases.len > 0) {
            try out.appendSlice(alloc, ",\"EndpointConfig\":{");
            let first = true;
            if (_.aliases.len > 0) {
                try out.appendSlice(alloc, "\"Aliases\":");
                const aj = try serializeStringArrayJsonAlloc(alloc, _.aliases);
                defer { unsafe { alloc.free(aj); } }
                try out.appendSlice(alloc, aj);
                first = false;
            }
            if (_.ipv4_address != null || _.ipv6_address != null) {
                if (!first) try out.append(alloc, ',');
                try out.appendSlice(alloc, "\"IPAMConfig\":{");
                let ip_first = true;
                if (v4 := _.ipv4_address) {
                    try out.appendSlice(alloc, "\"IPv4Address\":");
                    try appendJsonEscaped(alloc, &out, v4);
                    ip_first = false;
                }
                if (v6 := _.ipv6_address) {
                    if (!ip_first) try out.append(alloc, ',');
                    try out.appendSlice(alloc, "\"IPv6Address\":");
                    try appendJsonEscaped(alloc, &out, v6);
                }
                try out.append(alloc, '}');
            }
            try out.append(alloc, '}');
        }
        try out.append(alloc, '}');
        return out.toOwnedSlice(alloc);
    }
}

/// Request body for `POST /networks/{id}/disconnect`.
pub struct NetworkDisconnectRequest {
    pub container: []const u8,
    pub force: bool = false,

    pub fn toJsonAlloc(alloc: std.mem.Allocator): ![]u8 {
        let out = std.ArrayList(u8).empty;
        errdefer out.deinit(alloc);
        try out.appendSlice(alloc, "{\"Container\":");
        try appendJsonEscaped(alloc, &out, _.container);
        try out.appendSlice(alloc, ",\"Force\":");
        try out.appendSlice(alloc, if (_.force) "true" else "false");
        try out.append(alloc, '}');
        return out.toOwnedSlice(alloc);
    }
}

/// Query options for `POST /networks/prune`.
pub struct PruneNetworksOptions {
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

/// 1. `POST /networks/create` — Create a network.
pub fn buildCreateNetworkRequest(
    alloc: std.mem.Allocator,
    docker: *const Docker,
    config: NetworkCreateRequest,
): !BuildRequestResult {
    const body = try config.toJsonAlloc(alloc);
    defer { unsafe { alloc.free(body); } }
    return docker.buildPostJson(alloc, "/networks/create", null, body);
}

/// 2. `DELETE /networks/{id}` — Remove a network.
pub fn buildRemoveNetworkRequest(
    alloc: std.mem.Allocator,
    docker: *const Docker,
    network_name: []const u8,
): !BuildRequestResult {
    const escaped = try escapeSegmentAlloc(alloc, network_name);
    defer { unsafe { alloc.free(escaped); } }
    const path = try std.fmt.allocPrint(alloc, "/networks/{s}", .{ escaped });
    defer { unsafe { alloc.free(path); } }
    return docker.buildDelete(alloc, path, null);
}

/// 3. `GET /networks/{id}` — Inspect a network.
pub fn buildInspectNetworkRequest(
    alloc: std.mem.Allocator,
    docker: *const Docker,
    network_name: []const u8,
    options: InspectNetworkOptions?,
): !BuildRequestResult {
    const escaped = try escapeSegmentAlloc(alloc, network_name);
    defer { unsafe { alloc.free(escaped); } }
    const path = try std.fmt.allocPrint(alloc, "/networks/{s}", .{ escaped });
    defer { unsafe { alloc.free(path); } }
    if (opts := options) {
        const qs = try opts.toQueryAlloc(alloc);
        defer { unsafe { alloc.free(qs); } }
        return docker.buildGet(alloc, path, if (qs.len > 0) qs else null);
    }
    return docker.buildGet(alloc, path, null);
}

/// 4. `GET /networks` — List networks.
pub fn buildListNetworksRequest(
    alloc: std.mem.Allocator,
    docker: *const Docker,
    options: ListNetworksOptions?,
): !BuildRequestResult {
    if (opts := options) {
        const qs = try opts.toQueryAlloc(alloc);
        defer { unsafe { alloc.free(qs); } }
        return docker.buildGet(alloc, "/networks", if (qs.len > 0) qs else null);
    }
    return docker.buildGet(alloc, "/networks", null);
}

/// 5. `POST /networks/{id}/connect` — Connect a container to a network.
pub fn buildConnectNetworkRequest(
    alloc: std.mem.Allocator,
    docker: *const Docker,
    network_name: []const u8,
    config: NetworkConnectRequest,
): !BuildRequestResult {
    const escaped = try escapeSegmentAlloc(alloc, network_name);
    defer { unsafe { alloc.free(escaped); } }
    const path = try std.fmt.allocPrint(alloc, "/networks/{s}/connect", .{ escaped });
    defer { unsafe { alloc.free(path); } }
    const body = try config.toJsonAlloc(alloc);
    defer { unsafe { alloc.free(body); } }
    return docker.buildPostJson(alloc, path, null, body);
}

/// 6. `POST /networks/{id}/disconnect` — Disconnect a container from a network.
pub fn buildDisconnectNetworkRequest(
    alloc: std.mem.Allocator,
    docker: *const Docker,
    network_name: []const u8,
    config: NetworkDisconnectRequest,
): !BuildRequestResult {
    const escaped = try escapeSegmentAlloc(alloc, network_name);
    defer { unsafe { alloc.free(escaped); } }
    const path = try std.fmt.allocPrint(alloc, "/networks/{s}/disconnect", .{ escaped });
    defer { unsafe { alloc.free(path); } }
    const body = try config.toJsonAlloc(alloc);
    defer { unsafe { alloc.free(body); } }
    return docker.buildPostJson(alloc, path, null, body);
}

/// 7. `POST /networks/prune` — Delete unused networks.
pub fn buildPruneNetworksRequest(
    alloc: std.mem.Allocator,
    docker: *const Docker,
    options: PruneNetworksOptions?,
): !BuildRequestResult {
    if (opts := options) {
        const qs = try opts.toQueryAlloc(alloc);
        defer { unsafe { alloc.free(qs); } }
        return docker.buildPostJson(alloc, "/networks/prune", if (qs.len > 0) qs else null, null);
    }
    return docker.buildPostJson(alloc, "/networks/prune", null, null);
}
