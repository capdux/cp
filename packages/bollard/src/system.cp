// System API: version, info, ping, ping_info, events, and disk usage (df).
// Mirrors `crates.io/bollard@0.22.0/src/system.rs`.

const std = @import("std");
import { QueryBuilder } from "./uri.cp";
import {
    BuildRequestResult,
    BollardResponse,
    FilterEntry,
    serializeFiltersJsonAlloc,
} from "./docker_types.cp";
import { Docker } from "./docker_client.cp";
import { BuilderVersion } from "./image_opts.cp";

/// Swarm status parsed from the `Swarm` response header of `/_ping`.
pub struct SwarmStatus {
    pub node_state: []const u8,
    pub is_control_available: bool,

    /// Parse a Docker `Swarm` header value such as `"active/manager"`, `"active/worker"`, `"inactive"`, `"locked"`.
    pub static fn parse(raw: []const u8): SwarmStatus {
        if (slash := std.mem.indexOfScalar(u8, raw, '/')) {
            const state = raw[0..slash];
            const role = raw[slash + 1 ..];
            return SwarmStatus {
                node_state: state,
                is_control_available: std.ascii.eqlIgnoreCase(role, "manager"),
            };
        }
        return SwarmStatus {
            node_state: raw,
            is_control_available: false,
        };
    }

    pub fn isActive(): bool {
        return std.ascii.eqlIgnoreCase(_.node_state, "active");
    }
}

/// Metadata parsed from the `/_ping` HTTP response headers (`Api-Version`, `OSType`, `Builder-Version`, etc.).
pub struct PingInfo {
    pub api_version: ([]const u8)? = null,
    pub os_type: ([]const u8)? = null,
    pub experimental: bool = false,
    pub builder_version: BuilderVersion? = null,
    pub swarm: SwarmStatus? = null,

    /// Extract `PingInfo` fields from a `/_ping` `BollardResponse`.
    pub static fn fromResponse(resp: *const BollardResponse): PingInfo {
        let info = PingInfo {};
        if (v := resp.getHeader("Api-Version")) {
            info.api_version = v;
        }
        if (v := resp.getHeader("OSType")) {
            info.os_type = v;
        }
        if (v := resp.getHeader("Docker-Experimental")) {
            info.experimental = std.ascii.eqlIgnoreCase(v, "true");
        }
        if (v := resp.getHeader("Builder-Version")) {
            if (std.mem.eql(u8, v, "2")) {
                info.builder_version = BuilderVersion.BuilderBuildKit;
            } else if (std.mem.eql(u8, v, "1")) {
                info.builder_version = BuilderVersion.BuilderV1;
            }
        }
        if (v := resp.getHeader("Swarm")) {
            info.swarm = SwarmStatus.parse(v);
        }
        return info;
    }
}

/// Query options for `GET /events`.
pub struct EventsOptions {
    pub since: ([]const u8)? = null,
    pub until: ([]const u8)? = null,
    pub filters: []const FilterEntry = [],

    pub fn toQueryAlloc(alloc: std.mem.Allocator): ![]u8 {
        let qb = QueryBuilder.init();
        defer qb.deinit(alloc);
        if (s := _.since) try qb.add(alloc, "since", s);
        if (u := _.until) try qb.add(alloc, "until", u);
        if (_.filters.len > 0) {
            const fj = try serializeFiltersJsonAlloc(alloc, _.filters);
            defer { unsafe { alloc.free(fj); } }
            try qb.add(alloc, "filters", fj);
        }
        return qb.toOwnedSlice(alloc);
    }
}

/// Query options for `GET /system/df`.
pub struct DataUsageOptions {
    pub types: []const []const u8 = [],

    pub fn toQueryAlloc(alloc: std.mem.Allocator): ![]u8 {
        let qb = QueryBuilder.init();
        defer qb.deinit(alloc);
        let i: usize = 0;
        while (i < _.types.len) {
            try qb.add(alloc, "type", _.types[i]);
            i += 1;
        }
        return qb.toOwnedSlice(alloc);
    }
}

/// 1. `GET /version` — Get Docker daemon version information.
pub fn buildVersionRequest(alloc: std.mem.Allocator, docker: *const Docker): !BuildRequestResult {
    return docker.buildGet(alloc, "/version", null);
}

/// 2. `GET /info` — Get system-wide Docker daemon information.
pub fn buildInfoRequest(alloc: std.mem.Allocator, docker: *const Docker): !BuildRequestResult {
    return docker.buildGet(alloc, "/info", null);
}

/// 3. `GET /_ping` — Ping the Docker server.
pub fn buildPingRequest(alloc: std.mem.Allocator, docker: *const Docker): !BuildRequestResult {
    return docker.buildGet(alloc, "/_ping", null);
}

/// 4. `HEAD /_ping` — Lightweight header-only ping (`ping_info`).
pub fn buildPingHeadRequest(alloc: std.mem.Allocator, docker: *const Docker): !BuildRequestResult {
    return docker.buildHead(alloc, "/_ping", null);
}

/// 5. `GET /events` — Monitor real-time Docker daemon events.
pub fn buildEventsRequest(
    alloc: std.mem.Allocator,
    docker: *const Docker,
    options: EventsOptions?,
): !BuildRequestResult {
    if (opts := options) {
        const qs = try opts.toQueryAlloc(alloc);
        defer { unsafe { alloc.free(qs); } }
        return docker.buildGet(alloc, "/events", if (qs.len > 0) qs else null);
    }
    return docker.buildGet(alloc, "/events", null);
}

/// 6. `GET /system/df` — Get data usage information.
pub fn buildDfRequest(
    alloc: std.mem.Allocator,
    docker: *const Docker,
    options: DataUsageOptions?,
): !BuildRequestResult {
    if (opts := options) {
        const qs = try opts.toQueryAlloc(alloc);
        defer { unsafe { alloc.free(qs); } }
        return docker.buildGet(alloc, "/system/df", if (qs.len > 0) qs else null);
    }
    return docker.buildGet(alloc, "/system/df", null);
}
