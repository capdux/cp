// Container inspect response model, health log history, and network endpoint details.

const std = @import("std");
import { strEq } from "cap:ascii";
import { OwnedBytes, ManagedVec } from "cap:col";
import { ContainerStatus, ContainerRecord } from "./client.cp";
import { HealthStatus } from "./healthcheck.cp";
import { Ports, ContainerPort } from "./ports.cp";
import { StringKV } from "./image.cp";

fn dupeBytes(alloc: std.mem.Allocator, s: []const u8): ([]u8)! {
    let b = OwnedBytes.fromSlice(alloc, s)?;
    return b.toOwnedSlice();
}

fn freeBytes(alloc: std.mem.Allocator, s: []u8) {
    if (s.len == 0) return;
    let b = OwnedBytes{ alloc: alloc, buf: s, len: s.len, items: s };
    b.deinit();
}

/// Single healthcheck execution entry inside Docker `State.Health.Log`.
pub struct HealthLogEntry {
    exit_code: i64 = 0,
    output: []u8 = [],
    start_ms: i64 = 0,
    end_ms: i64 = 0,

    pub static fn init(alloc: std.mem.Allocator, exit_code: i64, output: []const u8, start_ms: i64, end_ms: i64): HealthLogEntry! {
        return HealthLogEntry{
            exit_code: exit_code,
            output: dupeBytes(alloc, output)?,
            start_ms: start_ms,
            end_ms: end_ms,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        freeBytes(alloc, _.output);
    }

    pub fn durationMs(): i64 {
        return if (_.end_ms >= _.start_ms) _.end_ms - _.start_ms else 0;
    }
}

/// Container health state block (`State.Health`).
pub struct ContainerHealthState {
    status: HealthStatus = .None,
    failing_streak: u32 = 0,
    log: ManagedVec<HealthLogEntry> = ManagedVec<HealthLogEntry>.init(std.heap.page_allocator),

    pub static fn init(status: HealthStatus): ContainerHealthState {
        return ContainerHealthState{ status: status };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        for (*e of _.log.items) e.deinit(alloc);
        _.log.deinit();
    }

    pub fn recordProbe(*_, alloc: std.mem.Allocator, exit_code: i64, output: []const u8, start_ms: i64, end_ms: i64, max_retries: u32): !void {
        if (_.log.buf.len == 0) _.log.alloc = alloc;
        _.log.push(HealthLogEntry.init(alloc, exit_code, output, start_ms, end_ms)?)?;
        if (exit_code == 0) {
            _.failing_streak = 0;
            _.status = .Healthy;
        } else {
            _.failing_streak += 1;
            if (_.failing_streak >= max_retries) {
                _.status = .Unhealthy;
            }
        }
    }
}

/// Per-network endpoint metadata inside `NetworkSettings.Networks`.
pub struct EndpointNetworkInfo {
    network_name: []u8 = [],
    network_id: []u8 = [],
    ip_address: []u8 = [],
    gateway: []u8 = [],
    mac_address: []u8 = [],
    aliases: ManagedVec<[]u8> = ManagedVec<[]u8>.init(std.heap.page_allocator),

    pub static fn init(alloc: std.mem.Allocator, net_name: []const u8, net_id: []const u8, ip: []const u8, gw: []const u8): EndpointNetworkInfo! {
        let info = EndpointNetworkInfo{
            aliases: ManagedVec<[]u8>.init(alloc),
        };
        errdefer info.deinit(alloc);
        info.network_name = dupeBytes(alloc, net_name)?;
        info.network_id = dupeBytes(alloc, net_id)?;
        info.ip_address = dupeBytes(alloc, ip)?;
        info.gateway = dupeBytes(alloc, gw)?;
        info.mac_address = dupeBytes(alloc, "02:42:ac:11:00:02")?;
        return info;
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        freeBytes(alloc, _.network_name);
        freeBytes(alloc, _.network_id);
        freeBytes(alloc, _.ip_address);
        freeBytes(alloc, _.gateway);
        freeBytes(alloc, _.mac_address);
        for (a of _.aliases.items) freeBytes(alloc, a);
        _.aliases.deinit();
    }

    pub fn addAlias(*_, alloc: std.mem.Allocator, alias: []const u8): !void {
        if (_.aliases.buf.len == 0) _.aliases.alloc = alloc;
        _.aliases.push(dupeBytes(alloc, alias)?)?;
    }
}

/// Complete container inspection snapshot mirroring Docker Engine `GET /containers/{id}/json`.
pub struct ContainerInspectSnapshot {
    id: []u8 = [],
    name: []u8 = [],
    image_ref: []u8 = [],
    status: ContainerStatus = .Created,
    running: bool = false,
    paused: bool = false,
    restarting: bool = false,
    oom_killed: bool = false,
    pid: i64 = 0,
    exit_code: i64 = 0,
    health: ContainerHealthState = ContainerHealthState.init(.None),
    bridge_ip: []u8 = [],
    ports: Ports = Ports.init(),
    networks: ManagedVec<EndpointNetworkInfo> = ManagedVec<EndpointNetworkInfo>.init(std.heap.page_allocator),
    env_vars: ManagedVec<StringKV> = ManagedVec<StringKV>.init(std.heap.page_allocator),
    labels: ManagedVec<StringKV> = ManagedVec<StringKV>.init(std.heap.page_allocator),

    pub static fn fromRecord(alloc: std.mem.Allocator, rec: *ContainerRecord): ContainerInspectSnapshot! {
        let snap = ContainerInspectSnapshot{
            status: rec.status,
            running: rec.status == .Running,
            paused: rec.status == .Paused,
            pid: if (rec.status == .Running) 1001 else 0,
            exit_code: rec.exit_code orelse 0,
            health: ContainerHealthState.init(rec.health),
            networks: ManagedVec<EndpointNetworkInfo>.init(alloc),
            env_vars: ManagedVec<StringKV>.init(alloc),
            labels: ManagedVec<StringKV>.init(alloc),
        };
        errdefer snap.deinit(alloc);
        snap.id = dupeBytes(alloc, rec.id)?;
        snap.name = dupeBytes(alloc, rec.name)?;
        snap.image_ref = dupeBytes(alloc, rec.image_ref)?;
        snap.bridge_ip = dupeBytes(alloc, rec.bridge_ip)?;
        snap.ports = rec.ports.clone(alloc)?;
        for (kv of rec.env_vars.items) snap.env_vars.push(kv.clone(alloc)?)?;
        for (kv of rec.labels.items) snap.labels.push(kv.clone(alloc)?)?;
        snap.networks.push(EndpointNetworkInfo.init(alloc, "bridge", "bridge-default", rec.bridge_ip, "172.17.0.1")?)?;
        return snap;
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        freeBytes(alloc, _.id);
        freeBytes(alloc, _.name);
        freeBytes(alloc, _.image_ref);
        _.health.deinit(alloc);
        freeBytes(alloc, _.bridge_ip);
        _.ports.deinit(alloc);
        for (*n of _.networks.items) n.deinit(alloc);
        _.networks.deinit();
        for (*kv of _.env_vars.items) kv.deinit(alloc);
        _.env_vars.deinit();
        for (*kv of _.labels.items) kv.deinit(alloc);
        _.labels.deinit();
    }

    pub fn getLabel(key: []const u8): ([]const u8)? {
        for (kv of _.labels.items) {
            if (strEq(kv.key, key)) return kv.value;
        }
        return null;
    }

    pub fn getEnv(key: []const u8): ([]const u8)? {
        for (kv of _.env_vars.items) {
            if (strEq(kv.key, key)) return kv.value;
        }
        return null;
    }

    pub fn networkIp(network_name: []const u8): ([]const u8)? {
        for (n of _.networks.items) {
            if (strEq(n.network_name, network_name)) return n.ip_address;
        }
        return null;
    }

    pub fn toJson(alloc: std.mem.Allocator): ([]u8)! {
        const ports_json = _.ports.toJson(alloc)?;
        defer freeBytes(alloc, ports_json);
        let out = OwnedBytes.init(alloc);
        errdefer out.deinit();
        out.appendFmt(
            "{{\"Id\":\"{s}\",\"Name\":\"/{s}\",\"Image\":\"{s}\",\"State\":{{\"Status\":\"{s}\",\"Running\":{s},\"Paused\":{s},\"Pid\":{d},\"ExitCode\":{d}}},\"NetworkSettings\":{{\"IPAddress\":\"{s}\",\"Ports\":{s}}}}}",
            .{
                _.id,
                _.name,
                _.image_ref,
                _.status.asStr(),
                if (_.running) "true" else "false",
                if (_.paused) "true" else "false",
                _.pid,
                _.exit_code,
                _.bridge_ip,
                ports_json,
            },
        )?;
        return out.toOwnedSlice();
    }
}
