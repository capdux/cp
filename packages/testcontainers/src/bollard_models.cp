// Docker Engine REST API v1.44 response models: SystemVersion, ImageInspect, VolumeInfo, NetworkInspect, Stats, and Events.

const std = @import("std");
import { strEq } from "cap:ascii";
import { OwnedBytes, ManagedVec } from "cap:col";
import { StringKV } from "./image.cp";
import { HealthStatus } from "./healthcheck.cp";
import { ContainerStatus } from "./client.cp";

fn dupeBytes(alloc: std.mem.Allocator, s: []const u8): ([]u8)! {
    let b = OwnedBytes.fromSlice(alloc, s)?;
    return b.toOwnedSlice();
}

fn freeBytes(alloc: std.mem.Allocator, s: []u8) {
    if (s.len == 0) return;
    let b = OwnedBytes{ alloc: alloc, buf: s, len: s.len, items: s };
    b.deinit();
}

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
        v.version = dupeBytes(alloc, "27.3.1")?;
        v.api_version = dupeBytes(alloc, "1.47")?;
        v.min_api_version = dupeBytes(alloc, "1.24")?;
        v.os_name = dupeBytes(alloc, "linux")?;
        v.arch = dupeBytes(alloc, "amd64")?;
        return v;
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        freeBytes(alloc, _.version);
        freeBytes(alloc, _.api_version);
        freeBytes(alloc, _.min_api_version);
        freeBytes(alloc, _.git_commit);
        freeBytes(alloc, _.go_version);
        freeBytes(alloc, _.os_name);
        freeBytes(alloc, _.arch);
        freeBytes(alloc, _.kernel_version);
    }

    pub fn toJson(alloc: std.mem.Allocator): ([]u8)! {
        let out = OwnedBytes.init(alloc);
        errdefer out.deinit();
        out.appendFmt(
            "{{\"Version\":\"{s}\",\"ApiVersion\":\"{s}\",\"MinAPIVersion\":\"{s}\",\"Os\":\"{s}\",\"Arch\":\"{s}\"}}",
            .{ _.version, _.api_version, _.min_api_version, _.os_name, _.arch },
        )?;
        return out.toOwnedSlice();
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
        info.id = dupeBytes(alloc, "TC-DOCKER-DAEMON")?;
        info.driver = dupeBytes(alloc, "overlay2")?;
        info.server_version = dupeBytes(alloc, "27.3.1")?;
        info.cgroup_version = dupeBytes(alloc, "2")?;
        return info;
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        freeBytes(alloc, _.id);
        freeBytes(alloc, _.driver);
        freeBytes(alloc, _.server_version);
        freeBytes(alloc, _.cgroup_version);
    }

    pub fn toJson(alloc: std.mem.Allocator): ([]u8)! {
        let out = OwnedBytes.init(alloc);
        errdefer out.deinit();
        out.appendFmt(
            "{{\"ID\":\"{s}\",\"Containers\":{d},\"ContainersRunning\":{d},\"Images\":{d},\"Driver\":\"{s}\",\"NCPU\":{d},\"MemTotal\":{d},\"ServerVersion\":\"{s}\"}}",
            .{ _.id, _.containers, _.containers_running, _.images, _.driver, _.ncpu, _.mem_total, _.server_version },
        )?;
        return out.toOwnedSlice();
    }
}

/// Summary of an image returned by `GET /images/json`.
pub struct ImageSummary {
    id: []u8 = [],
    repo_tags: ManagedVec<[]u8> = ManagedVec<[]u8>.init(std.heap.page_allocator),
    repo_digests: ManagedVec<[]u8> = ManagedVec<[]u8>.init(std.heap.page_allocator),
    created: i64 = 0,
    size: i64 = 0,
    shared_size: i64 = 0,
    containers: i64 = 0,

    pub static fn init(alloc: std.mem.Allocator, id: []const u8, tag: []const u8, size: i64): ImageSummary! {
        let s = ImageSummary{
            id: dupeBytes(alloc, id)?,
            repo_tags: ManagedVec<[]u8>.init(alloc),
            repo_digests: ManagedVec<[]u8>.init(alloc),
            size: size,
        };
        errdefer s.deinit(alloc);
        if (tag.len > 0) s.repo_tags.push(dupeBytes(alloc, tag)?)?;
        return s;
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        freeBytes(alloc, _.id);
        for (t of _.repo_tags.items) freeBytes(alloc, t);
        _.repo_tags.deinit();
        for (d of _.repo_digests.items) freeBytes(alloc, d);
        _.repo_digests.deinit();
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
    repo_tags: ManagedVec<[]u8> = ManagedVec<[]u8>.init(std.heap.page_allocator),
    architecture: []u8 = [],
    os_name: []u8 = [],
    size: i64 = 0,
    exposed_ports: ManagedVec<[]u8> = ManagedVec<[]u8>.init(std.heap.page_allocator),
    env: ManagedVec<StringKV> = ManagedVec<StringKV>.init(std.heap.page_allocator),
    cmd: ManagedVec<[]u8> = ManagedVec<[]u8>.init(std.heap.page_allocator),
    entrypoint: ManagedVec<[]u8> = ManagedVec<[]u8>.init(std.heap.page_allocator),
    working_dir: []u8 = [],
    labels: ManagedVec<StringKV> = ManagedVec<StringKV>.init(std.heap.page_allocator),

    pub static fn init(alloc: std.mem.Allocator, id: []const u8): ImageInspect! {
        let ins = ImageInspect{
            repo_tags: ManagedVec<[]u8>.init(alloc),
            exposed_ports: ManagedVec<[]u8>.init(alloc),
            env: ManagedVec<StringKV>.init(alloc),
            cmd: ManagedVec<[]u8>.init(alloc),
            entrypoint: ManagedVec<[]u8>.init(alloc),
            labels: ManagedVec<StringKV>.init(alloc),
        };
        errdefer ins.deinit(alloc);
        ins.id = dupeBytes(alloc, id)?;
        ins.architecture = dupeBytes(alloc, "amd64")?;
        ins.os_name = dupeBytes(alloc, "linux")?;
        return ins;
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        freeBytes(alloc, _.id);
        for (t of _.repo_tags.items) freeBytes(alloc, t);
        _.repo_tags.deinit();
        freeBytes(alloc, _.architecture);
        freeBytes(alloc, _.os_name);
        for (p of _.exposed_ports.items) freeBytes(alloc, p);
        _.exposed_ports.deinit();
        for (*kv of _.env.items) kv.deinit(alloc);
        _.env.deinit();
        for (c of _.cmd.items) freeBytes(alloc, c);
        _.cmd.deinit();
        for (e of _.entrypoint.items) freeBytes(alloc, e);
        _.entrypoint.deinit();
        freeBytes(alloc, _.working_dir);
        for (*kv of _.labels.items) kv.deinit(alloc);
        _.labels.deinit();
    }
}

/// Docker volume descriptor returned by `GET /volumes/{name}`.
pub struct VolumeInfo {
    name: []u8 = [],
    driver: []u8 = [],
    mountpoint: []u8 = [],
    scope: []u8 = [],
    labels: ManagedVec<StringKV> = ManagedVec<StringKV>.init(std.heap.page_allocator),

    pub static fn init(alloc: std.mem.Allocator, name: []const u8): VolumeInfo! {
        let v = VolumeInfo{
            labels: ManagedVec<StringKV>.init(alloc),
        };
        errdefer v.deinit(alloc);
        v.name = dupeBytes(alloc, name)?;
        v.driver = dupeBytes(alloc, "local")?;
        let mp = OwnedBytes.init(alloc);
        errdefer mp.deinit();
        mp.appendFmt("/var/lib/docker/volumes/{s}/_data", .{name})?;
        v.mountpoint = mp.toOwnedSlice()?;
        v.scope = dupeBytes(alloc, "local")?;
        return v;
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        freeBytes(alloc, _.name);
        freeBytes(alloc, _.driver);
        freeBytes(alloc, _.mountpoint);
        freeBytes(alloc, _.scope);
        for (*kv of _.labels.items) kv.deinit(alloc);
        _.labels.deinit();
    }

    pub fn toJson(alloc: std.mem.Allocator): ([]u8)! {
        let out = OwnedBytes.init(alloc);
        errdefer out.deinit();
        out.appendFmt(
            "{{\"Name\":\"{s}\",\"Driver\":\"{s}\",\"Mountpoint\":\"{s}\",\"Scope\":\"{s}\"}}",
            .{ _.name, _.driver, _.mountpoint, _.scope },
        )?;
        return out.toOwnedSlice();
    }
}

/// IPAM pool configuration entry inside a Docker network inspect response.
pub struct IpamPoolConfig {
    subnet: []u8 = [],
    gateway: []u8 = [],
    ip_range: []u8 = [],

    pub static fn init(alloc: std.mem.Allocator, subnet: []const u8, gateway: []const u8): IpamPoolConfig! {
        const s = dupeBytes(alloc, subnet)?;
        errdefer freeBytes(alloc, s);
        return IpamPoolConfig{
            subnet: s,
            gateway: dupeBytes(alloc, gateway)?,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        freeBytes(alloc, _.subnet);
        freeBytes(alloc, _.gateway);
        freeBytes(alloc, _.ip_range);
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
    ipam_pools: ManagedVec<IpamPoolConfig> = ManagedVec<IpamPoolConfig>.init(std.heap.page_allocator),
    labels: ManagedVec<StringKV> = ManagedVec<StringKV>.init(std.heap.page_allocator),

    pub static fn init(alloc: std.mem.Allocator, id: []const u8, name: []const u8, driver: []const u8): NetworkInspect! {
        let ni = NetworkInspect{
            ipam_pools: ManagedVec<IpamPoolConfig>.init(alloc),
            labels: ManagedVec<StringKV>.init(alloc),
        };
        errdefer ni.deinit(alloc);
        ni.id = dupeBytes(alloc, id)?;
        ni.name = dupeBytes(alloc, name)?;
        ni.driver = dupeBytes(alloc, driver)?;
        ni.scope = dupeBytes(alloc, "local")?;
        return ni;
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        freeBytes(alloc, _.id);
        freeBytes(alloc, _.name);
        freeBytes(alloc, _.driver);
        freeBytes(alloc, _.scope);
        for (*p of _.ipam_pools.items) p.deinit(alloc);
        _.ipam_pools.deinit();
        for (*kv of _.labels.items) kv.deinit(alloc);
        _.labels.deinit();
    }

    pub fn addIpamPool(*_, alloc: std.mem.Allocator, subnet: []const u8, gateway: []const u8): !void {
        if (_.ipam_pools.buf.len == 0) _.ipam_pools.alloc = alloc;
        _.ipam_pools.push(IpamPoolConfig.init(alloc, subnet, gateway)?)?;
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
        const lid = dupeBytes(alloc, layer_id)?;
        errdefer freeBytes(alloc, lid);
        return StreamProgressEvent{
            id: lid,
            status: dupeBytes(alloc, status)?,
            current_bytes: cur,
            total_bytes: total,
        };
    }

    pub static fn buildStream(alloc: std.mem.Allocator, line: []const u8): StreamProgressEvent! {
        return StreamProgressEvent{
            stream: dupeBytes(alloc, line)?,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        freeBytes(alloc, _.id);
        freeBytes(alloc, _.status);
        freeBytes(alloc, _.stream);
        if (e := _.error_msg) freeBytes(alloc, e);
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
        const act = dupeBytes(alloc, action)?;
        errdefer freeBytes(alloc, act);
        return DockerEventMessage{
            event_type: etype,
            action: act,
            actor_id: dupeBytes(alloc, actor_id)?,
            time_secs: ts_secs,
            time_nano: ts_secs * 1_000_000_000,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        freeBytes(alloc, _.action);
        freeBytes(alloc, _.actor_id);
    }
}
