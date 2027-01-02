// Swarm API: initialize, inspect, join, leave, and update a Docker Swarm cluster.
// Mirrors `crates.io/bollard@0.22.0/src/swarm.rs`.

const std = @import("std");
import { OwnedBytes } from "cap:col";
import { appendJsonEscaped } from "./auth.cp";
import { QueryBuilder } from "./uri.cp";
import { BuildRequestResult, StringPair, serializeStringArrayJsonAlloc, serializeStringMapJsonAlloc } from "./docker_types.cp";
import { Docker } from "./docker_client.cp";

/// Request body for `POST /swarm/init`.
pub struct SwarmInitRequest {
    pub listen_addr: []const u8 = "0.0.0.0:2377",
    pub advertise_addr: ([]const u8)? = null,
    pub data_path_addr: ([]const u8)? = null,
    pub data_path_port: u32? = null,
    pub force_new_cluster: bool = false,
    pub subnet_size: u32? = null,
    pub default_addr_pool: []const []const u8 = [],

    pub fn toJsonAlloc(alloc: std.mem.Allocator): ![]u8 {
        let out = OwnedBytes.init(alloc);
        try out.appendSlice("{\"ListenAddr\":");
        try appendJsonEscaped(alloc, &out, _.listen_addr);
        if (a := _.advertise_addr) {
            try out.appendSlice(",\"AdvertiseAddr\":");
            try appendJsonEscaped(alloc, &out, a);
        }
        if (d := _.data_path_addr) {
            try out.appendSlice(",\"DataPathAddr\":");
            try appendJsonEscaped(alloc, &out, d);
        }
        if (p := _.data_path_port) {
            const s = try std.fmt.allocPrint(alloc, ",\"DataPathPort\":{d}", .{ p });
            defer { unsafe { alloc.free(s); } }
            try out.appendSlice(s);
        }
        try out.appendSlice(",\"ForceNewCluster\":");
        try out.appendSlice(if (_.force_new_cluster) "true" else "false");
        if (ss := _.subnet_size) {
            const s = try std.fmt.allocPrint(alloc, ",\"SubnetSize\":{d}", .{ ss });
            defer { unsafe { alloc.free(s); } }
            try out.appendSlice(s);
        }
        if (_.default_addr_pool.len > 0) {
            try out.appendSlice(",\"DefaultAddrPool\":");
            const j = try serializeStringArrayJsonAlloc(alloc, _.default_addr_pool);
            defer { unsafe { alloc.free(j); } }
            try out.appendSlice(j);
        }
        try out.appendByte('}');
        return out.toOwnedSlice();
    }
}

/// Request body for `POST /swarm/join`.
pub struct SwarmJoinRequest {
    pub listen_addr: []const u8 = "0.0.0.0:2377",
    pub advertise_addr: ([]const u8)? = null,
    pub data_path_addr: ([]const u8)? = null,
    pub remote_addrs: []const []const u8 = [],
    pub join_token: []const u8 = "",

    pub fn toJsonAlloc(alloc: std.mem.Allocator): ![]u8 {
        let out = OwnedBytes.init(alloc);
        try out.appendSlice("{\"ListenAddr\":");
        try appendJsonEscaped(alloc, &out, _.listen_addr);
        if (a := _.advertise_addr) {
            try out.appendSlice(",\"AdvertiseAddr\":");
            try appendJsonEscaped(alloc, &out, a);
        }
        if (d := _.data_path_addr) {
            try out.appendSlice(",\"DataPathAddr\":");
            try appendJsonEscaped(alloc, &out, d);
        }
        if (_.remote_addrs.len > 0) {
            try out.appendSlice(",\"RemoteAddrs\":");
            const j = try serializeStringArrayJsonAlloc(alloc, _.remote_addrs);
            defer { unsafe { alloc.free(j); } }
            try out.appendSlice(j);
        }
        try out.appendSlice(",\"JoinToken\":");
        try appendJsonEscaped(alloc, &out, _.join_token);
        try out.appendByte('}');
        return out.toOwnedSlice();
    }
}

/// User-modifiable swarm specification for `POST /swarm/update`.
pub struct SwarmSpec {
    pub name: ([]const u8)? = null,
    pub labels: []const StringPair = [],
    pub autolock_managers: bool? = null,

    pub fn toJsonAlloc(alloc: std.mem.Allocator): ![]u8 {
        let out = OwnedBytes.init(alloc);
        try out.appendByte('{');
        let first = true;
        if (n := _.name) {
            try out.appendSlice("\"Name\":");
            try appendJsonEscaped(alloc, &out, n);
            first = false;
        }
        if (_.labels.len > 0) {
            if (!first) try out.appendByte(',');
            first = false;
            try out.appendSlice("\"Labels\":");
            const j = try serializeStringMapJsonAlloc(alloc, _.labels);
            defer { unsafe { alloc.free(j); } }
            try out.appendSlice(j);
        }
        if (al := _.autolock_managers) {
            if (!first) try out.appendByte(',');
            try out.appendSlice("\"EncryptionConfig\":{\"AutoLockManagers\":");
            try out.appendSlice(if (al) "true" else "false");
            try out.appendByte('}');
        }
        try out.appendByte('}');
        return out.toOwnedSlice();
    }
}

/// Query options for `POST /swarm/leave`.
pub struct LeaveSwarmOptions {
    pub force: bool = false,

    pub fn toQueryAlloc(alloc: std.mem.Allocator): ![]u8 {
        let qb = QueryBuilder.init();
        defer qb.deinit(alloc);
        if (_.force) try qb.addBool(alloc, "force", true);
        return qb.toOwnedSlice(alloc);
    }
}

/// Query options for `POST /swarm/update`.
pub struct UpdateSwarmOptions {
    pub version: i64 = 0,
    pub rotate_worker_token: bool = false,
    pub rotate_manager_token: bool = false,
    pub rotate_manager_unlock_key: bool = false,

    pub fn toQueryAlloc(alloc: std.mem.Allocator): ![]u8 {
        let qb = QueryBuilder.init();
        defer qb.deinit(alloc);
        try qb.addInt(alloc, "version", _.version);
        if (_.rotate_worker_token) try qb.addBool(alloc, "rotateWorkerToken", true);
        if (_.rotate_manager_token) try qb.addBool(alloc, "rotateManagerToken", true);
        if (_.rotate_manager_unlock_key) try qb.addBool(alloc, "rotateManagerUnlockKey", true);
        return qb.toOwnedSlice(alloc);
    }
}

/// 1. `POST /swarm/init` — Initialize a new Swarm.
pub fn buildInitSwarmRequest(
    alloc: std.mem.Allocator,
    docker: *const Docker,
    config: SwarmInitRequest,
): !BuildRequestResult {
    const body = try config.toJsonAlloc(alloc);
    defer { unsafe { alloc.free(body); } }
    return docker.buildPostJson(alloc, "/swarm/init", null, body);
}

/// 2. `GET /swarm` — Inspect the current Swarm.
pub fn buildInspectSwarmRequest(alloc: std.mem.Allocator, docker: *const Docker): !BuildRequestResult {
    return docker.buildGet(alloc, "/swarm", null);
}

/// 3. `POST /swarm/join` — Join an existing Swarm.
pub fn buildJoinSwarmRequest(
    alloc: std.mem.Allocator,
    docker: *const Docker,
    config: SwarmJoinRequest,
): !BuildRequestResult {
    const body = try config.toJsonAlloc(alloc);
    defer { unsafe { alloc.free(body); } }
    return docker.buildPostJson(alloc, "/swarm/join", null, body);
}

/// 4. `POST /swarm/leave` — Leave a Swarm.
pub fn buildLeaveSwarmRequest(
    alloc: std.mem.Allocator,
    docker: *const Docker,
    options: LeaveSwarmOptions?,
): !BuildRequestResult {
    if (opts := options) {
        const qs = try opts.toQueryAlloc(alloc);
        defer { unsafe { alloc.free(qs); } }
        return docker.buildPostJson(alloc, "/swarm/leave", if (qs.len > 0) qs else null, null);
    }
    return docker.buildPostJson(alloc, "/swarm/leave", null, null);
}

/// 5. `POST /swarm/update` — Update Swarm configuration.
pub fn buildUpdateSwarmRequest(
    alloc: std.mem.Allocator,
    docker: *const Docker,
    spec: SwarmSpec,
    options: UpdateSwarmOptions,
): !BuildRequestResult {
    const qs = try options.toQueryAlloc(alloc);
    defer { unsafe { alloc.free(qs); } }
    const body = try spec.toJsonAlloc(alloc);
    defer { unsafe { alloc.free(body); } }
    return docker.buildPostJson(alloc, "/swarm/update", qs, body);
}
