// Docker Engine REST API v1.44 response models: SystemVersion, ImageInspect, VolumeInfo, NetworkInspect, Stats, and Events.

const std = @import("std");
import { strEq } from "cap:ascii";
import { StringKV } from "./image.cp";
import { HealthStatus } from "./healthcheck.cp";
import { ContainerStatus } from "./client.cp";

/// Docker daemon version info returned by `GET /version`.
pub struct SystemVersion {
    version: []u8 = [],
    api_version: []u8 = [],
    min_api_version: []u8 = [],
    git_commit: []u8 = [],
    go_version: []u8 = [],
    os_name: []u8 = [],
    arch: []u8 = [],
    kernel_version: []u8 = [],

    pub static fn initDefault(alloc: std.mem.Allocator): SystemVersion! {
        let v = SystemVersion{};
        errdefer v.deinit(alloc);
        v.version = alloc.dupe(u8, "27.3.1")?;
        v.api_version = alloc.dupe(u8, "1.47")?;
        v.min_api_version = alloc.dupe(u8, "1.24")?;
        v.os_name = alloc.dupe(u8, "linux")?;
        v.arch = alloc.dupe(u8, "amd64")?;
        return v;
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.version.len > 0) alloc.free(_.version);
        if (_.api_version.len > 0) alloc.free(_.api_version);
        if (_.min_api_version.len > 0) alloc.free(_.min_api_version);
        if (_.git_commit.len > 0) alloc.free(_.git_commit);
        if (_.go_version.len > 0) alloc.free(_.go_version);
        if (_.os_name.len > 0) alloc.free(_.os_name);
        if (_.arch.len > 0) alloc.free(_.arch);
        if (_.kernel_version.len > 0) alloc.free(_.kernel_version);
    }

    pub fn toJson(alloc: std.mem.Allocator): ([]u8)! {
        return std.fmt.allocPrint(
            alloc,
            "{{\"Version\":\"{s}\",\"ApiVersion\":\"{s}\",\"MinAPIVersion\":\"{s}\",\"Os\":\"{s}\",\"Arch\":\"{s}\"}}",
            .{ _.version, _.api_version, _.min_api_version, _.os_name, _.arch },
        );
    }
}

/// Docker daemon host summary returned by `GET /info`.
pub struct SystemInfo {
    id: []u8 = [],
    containers: i64 = 0,
    containers_running: i64 = 0,
    containers_paused: i64 = 0,
    containers_stopped: i64 = 0,
    images: i64 = 0,
    driver: []u8 = [],
    ncpu: i64 = 4,
    mem_total: i64 = 8 * 1024 * 1024 * 1024,
    server_version: []u8 = [],
    cgroup_version: []u8 = [],

    pub static fn initDefault(alloc: std.mem.Allocator): SystemInfo! {
        let info = SystemInfo{};
        errdefer info.deinit(alloc);
        info.id = alloc.dupe(u8, "TC-DOCKER-DAEMON")?;
        info.driver = alloc.dupe(u8, "overlay2")?;
        info.server_version = alloc.dupe(u8, "27.3.1")?;
        info.cgroup_version = alloc.dupe(u8, "2")?;
        return info;
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.id.len > 0) alloc.free(_.id);
        if (_.driver.len > 0) alloc.free(_.driver);
        if (_.server_version.len > 0) alloc.free(_.server_version);
        if (_.cgroup_version.len > 0) alloc.free(_.cgroup_version);
    }

    pub fn toJson(alloc: std.mem.Allocator): ([]u8)! {
        return std.fmt.allocPrint(
            alloc,
            "{{\"ID\":\"{s}\",\"Containers\":{d},\"ContainersRunning\":{d},\"Images\":{d},\"Driver\":\"{s}\",\"NCPU\":{d},\"MemTotal\":{d},\"ServerVersion\":\"{s}\"}}",
            .{ _.id, _.containers, _.containers_running, _.images, _.driver, _.ncpu, _.mem_total, _.server_version },
        );
    }
}

/// Summary of an image returned by `GET /images/json`.
pub struct ImageSummary {
    id: []u8 = [],
    repo_tags: std.ArrayList([]u8) = std.ArrayList([]u8).empty,
    repo_digests: std.ArrayList([]u8) = std.ArrayList([]u8).empty,
    created: i64 = 0,
    size: i64 = 0,
    shared_size: i64 = 0,
    containers: i64 = 0,

    pub static fn init(alloc: std.mem.Allocator, id: []const u8, tag: []const u8, size: i64): ImageSummary! {
        let s = ImageSummary{
            id: alloc.dupe(u8, id)?,
            size: size,
        };
        errdefer s.deinit(alloc);
        if (tag.len > 0) s.repo_tags.append(alloc, alloc.dupe(u8, tag)?)?;
        return s;
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.id.len > 0) alloc.free(_.id);
        for (t of _.repo_tags.items) alloc.free(t);
        _.repo_tags.deinit(alloc);
        for (d of _.repo_digests.items) alloc.free(d);
        _.repo_digests.deinit(alloc);
    }

    pub fn hasTag(tag: []const u8): bool {
        for (t of _.repo_tags.items) {
            if (strEq(t, tag)) return true;
        }
        return false;
    }
}

/// Detailed image metadata returned by `GET /images/{name}/json`.
pub struct ImageInspect {
    id: []u8 = [],
    repo_tags: std.ArrayList([]u8) = std.ArrayList([]u8).empty,
    architecture: []u8 = [],
    os_name: []u8 = [],
    size: i64 = 0,
    exposed_ports: std.ArrayList([]u8) = std.ArrayList([]u8).empty,
    env: std.ArrayList(StringKV) = std.ArrayList(StringKV).empty,
    cmd: std.ArrayList([]u8) = std.ArrayList([]u8).empty,
    entrypoint: std.ArrayList([]u8) = std.ArrayList([]u8).empty,
    working_dir: []u8 = [],
    labels: std.ArrayList(StringKV) = std.ArrayList(StringKV).empty,

    pub static fn init(alloc: std.mem.Allocator, id: []const u8): ImageInspect! {
        let ins = ImageInspect{
            id: alloc.dupe(u8, id)?,
            architecture: alloc.dupe(u8, "amd64")?,
            os_name: alloc.dupe(u8, "linux")?,
        };
        return ins;
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.id.len > 0) alloc.free(_.id);
        for (t of _.repo_tags.items) alloc.free(t);
        _.repo_tags.deinit(alloc);
        if (_.architecture.len > 0) alloc.free(_.architecture);
        if (_.os_name.len > 0) alloc.free(_.os_name);
        for (p of _.exposed_ports.items) alloc.free(p);
        _.exposed_ports.deinit(alloc);
        for (*kv of _.env.items) kv.deinit(alloc);
        _.env.deinit(alloc);
        for (c of _.cmd.items) alloc.free(c);
        _.cmd.deinit(alloc);
        for (e of _.entrypoint.items) alloc.free(e);
        _.entrypoint.deinit(alloc);
        if (_.working_dir.len > 0) alloc.free(_.working_dir);
        for (*kv of _.labels.items) kv.deinit(alloc);
        _.labels.deinit(alloc);
    }
}

/// Docker volume descriptor returned by `GET /volumes/{name}`.
pub struct VolumeInfo {
    name: []u8 = [],
    driver: []u8 = [],
    mountpoint: []u8 = [],
    scope: []u8 = [],
    labels: std.ArrayList(StringKV) = std.ArrayList(StringKV).empty,

    pub static fn init(alloc: std.mem.Allocator, name: []const u8): VolumeInfo! {
        let v = VolumeInfo{};
        errdefer v.deinit(alloc);
        v.name = alloc.dupe(u8, name)?;
        v.driver = alloc.dupe(u8, "local")?;
        v.mountpoint = std.fmt.allocPrint(alloc, "/var/lib/docker/volumes/{s}/_data", .{name})?;
        v.scope = alloc.dupe(u8, "local")?;
        return v;
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.name.len > 0) alloc.free(_.name);
        if (_.driver.len > 0) alloc.free(_.driver);
        if (_.mountpoint.len > 0) alloc.free(_.mountpoint);
        if (_.scope.len > 0) alloc.free(_.scope);
        for (*kv of _.labels.items) kv.deinit(alloc);
        _.labels.deinit(alloc);
    }

    pub fn toJson(alloc: std.mem.Allocator): ([]u8)! {
        return std.fmt.allocPrint(
            alloc,
            "{{\"Name\":\"{s}\",\"Driver\":\"{s}\",\"Mountpoint\":\"{s}\",\"Scope\":\"{s}\"}}",
            .{ _.name, _.driver, _.mountpoint, _.scope },
        );
    }
}

/// IPAM pool configuration entry inside a Docker network inspect response.
pub struct IpamPoolConfig {
    subnet: []u8 = [],
    gateway: []u8 = [],
    ip_range: []u8 = [],

    pub static fn init(alloc: std.mem.Allocator, subnet: []const u8, gateway: []const u8): IpamPoolConfig! {
        const s = alloc.dupe(u8, subnet)?;
        errdefer alloc.free(s);
        return IpamPoolConfig{
            subnet: s,
            gateway: alloc.dupe(u8, gateway)?,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.subnet.len > 0) alloc.free(_.subnet);
        if (_.gateway.len > 0) alloc.free(_.gateway);
        if (_.ip_range.len > 0) alloc.free(_.ip_range);
    }
}

/// Detailed Docker network inspection payload (`GET /networks/{id}`).
pub struct NetworkInspect {
    id: []u8 = [],
    name: []u8 = [],
    driver: []u8 = [],
    scope: []u8 = [],
    enable_ipv6: bool = false,
    internal: bool = false,
    attachable: bool = true,
    ipam_pools: std.ArrayList(IpamPoolConfig) = std.ArrayList(IpamPoolConfig).empty,
    labels: std.ArrayList(StringKV) = std.ArrayList(StringKV).empty,

    pub static fn init(alloc: std.mem.Allocator, id: []const u8, name: []const u8, driver: []const u8): NetworkInspect! {
        let ni = NetworkInspect{};
        errdefer ni.deinit(alloc);
        ni.id = alloc.dupe(u8, id)?;
        ni.name = alloc.dupe(u8, name)?;
        ni.driver = alloc.dupe(u8, driver)?;
        ni.scope = alloc.dupe(u8, "local")?;
        return ni;
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.id.len > 0) alloc.free(_.id);
        if (_.name.len > 0) alloc.free(_.name);
        if (_.driver.len > 0) alloc.free(_.driver);
        if (_.scope.len > 0) alloc.free(_.scope);
        for (*p of _.ipam_pools.items) p.deinit(alloc);
        _.ipam_pools.deinit(alloc);
        for (*kv of _.labels.items) kv.deinit(alloc);
        _.labels.deinit(alloc);
    }

    pub fn addIpamPool(*_, alloc: std.mem.Allocator, subnet: []const u8, gateway: []const u8): !void {
        _.ipam_pools.append(alloc, IpamPoolConfig.init(alloc, subnet, gateway)?)?;
    }
}

/// Streaming progress event emitted during `docker pull` or `docker build`.
pub struct StreamProgressEvent {
    id: []u8 = [],
    status: []u8 = [],
    stream: []u8 = [],
    error_msg: ([]u8)? = null,
    current_bytes: u64 = 0,
    total_bytes: u64 = 0,

    pub static fn pullStatus(alloc: std.mem.Allocator, layer_id: []const u8, status: []const u8, cur: u64, total: u64): StreamProgressEvent! {
        const lid = alloc.dupe(u8, layer_id)?;
        errdefer alloc.free(lid);
        return StreamProgressEvent{
            id: lid,
            status: alloc.dupe(u8, status)?,
            current_bytes: cur,
            total_bytes: total,
        };
    }

    pub static fn buildStream(alloc: std.mem.Allocator, line: []const u8): StreamProgressEvent! {
        return StreamProgressEvent{
            stream: alloc.dupe(u8, line)?,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.id.len > 0) alloc.free(_.id);
        if (_.status.len > 0) alloc.free(_.status);
        if (_.stream.len > 0) alloc.free(_.stream);
        if (e := _.error_msg) alloc.free(e);
    }

    pub fn progressPercent(): f64 {
        if (_.total_bytes == 0) return 0.0;
        const pct = (@as(f64, @floatFromInt(_.current_bytes)) * 100.0) / @as(f64, @floatFromInt(_.total_bytes));
        return if (pct > 100.0) 100.0 else pct;
    }

    pub fn isError(): bool {
        return _.error_msg != null;
    }
}

/// Real-time container resource utilization snapshot (`GET /containers/{id}/stats`).
pub struct ContainerStatsSnapshot {
    cpu_total_usage_ns: u64 = 0,
    system_cpu_usage_ns: u64 = 0,
    online_cpus: u32 = 1,
    memory_usage_bytes: u64 = 0,
    memory_limit_bytes: u64 = 0,
    rx_bytes: u64 = 0,
    tx_bytes: u64 = 0,
    pids_current: u64 = 0,

    pub fn memoryPercent(): f64 {
        if (_.memory_limit_bytes == 0) return 0.0;
        return (@as(f64, @floatFromInt(_.memory_usage_bytes)) * 100.0) / @as(f64, @floatFromInt(_.memory_limit_bytes));
    }

    pub fn cpuPercentDelta(prev: ContainerStatsSnapshot): f64 {
        if (_.cpu_total_usage_ns <= prev.cpu_total_usage_ns) return 0.0;
        if (_.system_cpu_usage_ns <= prev.system_cpu_usage_ns) return 0.0;
        const cpu_delta: f64 = @floatFromInt(_.cpu_total_usage_ns - prev.cpu_total_usage_ns);
        const sys_delta: f64 = @floatFromInt(_.system_cpu_usage_ns - prev.system_cpu_usage_ns);
        const cpus: f64 = @floatFromInt(if (_.online_cpus == 0) 1 else _.online_cpus);
        return (cpu_delta / sys_delta) * cpus * 100.0;
    }
}

/// Docker Engine lifecycle event (`GET /events`).
pub enum DockerEventType: u8 {
    Container,
    Image,
    Network,
    Volume,
    Daemon,

    pub fn asStr(): []const u8 {
        return switch (_) {
            .Container => "container",
            .Image => "image",
            .Network => "network",
            .Volume => "volume",
            .Daemon => "daemon",
        };
    }
}

pub struct DockerEventMessage {
    event_type: DockerEventType = .Container,
    action: []u8 = [],
    actor_id: []u8 = [],
    time_secs: i64 = 0,
    time_nano: i64 = 0,

    pub static fn init(alloc: std.mem.Allocator, etype: DockerEventType, action: []const u8, actor_id: []const u8, ts_secs: i64): DockerEventMessage! {
        const act = alloc.dupe(u8, action)?;
        errdefer alloc.free(act);
        return DockerEventMessage{
            event_type: etype,
            action: act,
            actor_id: alloc.dupe(u8, actor_id)?,
            time_secs: ts_secs,
            time_nano: ts_secs * 1_000_000_000,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.action.len > 0) alloc.free(_.action);
        if (_.actor_id.len > 0) alloc.free(_.actor_id);
    }
}
