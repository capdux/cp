// Docker Engine REST API v1.44 request/response models, HostConfig, and endpoint path builders (src/core/client.rs, bollard_client.rs).

const std = @import("std");
import { strEq } from "cap:ascii";
import { OwnedBytes, ManagedVec } from "cap:col";
import { TcErr } from "./error.cp";
import { ContainerPort, Ports } from "./ports.cp";
import { Mount } from "./mounts.cp";
import { HealthStatus, Healthcheck } from "./healthcheck.cp";
import { StringKV, CgroupnsMode, ExtraHost, Ulimit, ContainerRequest } from "./image.cp";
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

pub const DOCKER_API_VERSION: []const u8 = "v1.44";

/// Container restart policy matching Docker Engine `RestartPolicy`.
pub enum RestartPolicyName: u8 {
    Empty,
    No,
    Always,
    UnlessStopped,
    OnFailure,

    pub fn asStr(): []const u8 {
        return switch (_) {
            .Empty => "",
            .No => "no",
            .Always => "always",
            .UnlessStopped => "unless-stopped",
            .OnFailure => "on-failure",
        };
    }

    pub static fn parse(s: []const u8): RestartPolicyName {
        if (strEq(s, "no")) return .No;
        if (strEq(s, "always")) return .Always;
        if (strEq(s, "unless-stopped")) return .UnlessStopped;
        if (strEq(s, "on-failure")) return .OnFailure;
        return .Empty;
    }
}

pub struct RestartPolicy {
    name: RestartPolicyName = .Empty,
    maximum_retry_count: i64 = 0,

    pub static fn no(): RestartPolicy { return RestartPolicy{ name: .No }; }
    pub static fn always(): RestartPolicy { return RestartPolicy{ name: .Always }; }
    pub static fn unlessStopped(): RestartPolicy { return RestartPolicy{ name: .UnlessStopped }; }
    pub static fn onFailure(max_retries: i64): RestartPolicy {
        return RestartPolicy{ name: .OnFailure, maximum_retry_count: max_retries };
    }

    pub fn toJson(alloc: std.mem.Allocator): ([]u8)! {
        return std.fmt.allocPrint(alloc, "{{\"Name\":\"{s}\",\"MaximumRetryCount\":{d}}}", .{
            _.name.asStr(), _.maximum_retry_count,
        });
    }
}

/// Host device mapping passed to Docker `HostConfig.Devices`.
pub struct DeviceMapping {
    path_on_host: []u8 = [],
    path_in_container: []u8 = [],
    cgroup_permissions: []u8 = [],

    pub static fn init(alloc: std.mem.Allocator, host_path: []const u8, container_path: []const u8, perms: []const u8): DeviceMapping! {
        const hp = dupeBytes(alloc, host_path)?;
        errdefer freeBytes(alloc, hp);
        const cp = dupeBytes(alloc, container_path)?;
        errdefer freeBytes(alloc, cp);
        return DeviceMapping{
            path_on_host: hp,
            path_in_container: cp,
            cgroup_permissions: dupeBytes(alloc, if (perms.len > 0) perms else "rwm")?,
        };
    }

    pub fn clone(alloc: std.mem.Allocator): DeviceMapping! {
        return DeviceMapping.init(alloc, _.path_on_host, _.path_in_container, _.cgroup_permissions);
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.path_on_host.len > 0) { freeBytes(alloc, _.path_on_host); _.path_on_host = []; }
        if (_.path_in_container.len > 0) { freeBytes(alloc, _.path_in_container); _.path_in_container = []; }
        if (_.cgroup_permissions.len > 0) { freeBytes(alloc, _.cgroup_permissions); _.cgroup_permissions = []; }
    }

    pub fn toJson(alloc: std.mem.Allocator): ([]u8)! {
        return std.fmt.allocPrint(
            alloc,
            "{{\"PathOnHost\":\"{s}\",\"PathInContainer\":\"{s}\",\"CgroupPermissions\":\"{s}\"}}",
            .{ _.path_on_host, _.path_in_container, _.cgroup_permissions },
        );
    }
}

/// Docker container logging driver configuration (`HostConfig.LogConfig`).
pub struct DockerLogConfig {
    driver_type: []u8 = [],
    options: ManagedVec<StringKV> = ManagedVec<StringKV>.init(std.heap.page_allocator),

    pub static fn init(alloc: std.mem.Allocator, driver: []const u8): DockerLogConfig! {
        return DockerLogConfig{ driver_type: dupeBytes(alloc, driver)? };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.driver_type.len > 0) { freeBytes(alloc, _.driver_type); _.driver_type = []; }
        for (*kv of _.options.items) kv.deinit(alloc);
        _.options.deinit();
    }

    pub fn addOption(*_, alloc: std.mem.Allocator, key: []const u8, val: []const u8): !void {
        if (_.options.buf.len == 0) _.options.alloc = alloc;
        _.options.push(StringKV.init(alloc, key, val)?)?;
    }

    pub fn toJson(alloc: std.mem.Allocator): ([]u8)! {
        let buf = OwnedBytes.init(alloc);
        errdefer buf.deinit();
        buf.appendFmt("{{\"Type\":\"{s}\",\"Config\":{{", .{_.driver_type})?;
        for (i of 0.._.options.items.len) {
            if (i > 0) buf.appendByte(',')?;
            const kv = _.options.items[i];
            buf.appendFmt("\"{s}\":\"{s}\"", .{ kv.key, kv.value })?;
        }
        buf.appendSlice("}}")?;
        return buf.toOwnedSlice();
    }
}

/// CPU/Memory/PIDs resource constraints inside Docker `HostConfig`.
pub struct ResourceLimits {
    memory_bytes: i64? = null,
    memory_swap_bytes: i64? = null,
    memory_reservation_bytes: i64? = null,
    nano_cpus: i64? = null,
    cpu_shares: i64? = null,
    cpu_period: i64? = null,
    cpu_quota: i64? = null,
    pids_limit: i64? = null,
    oom_kill_disable: bool = false,

    pub static fn init(): ResourceLimits { return ResourceLimits{}; }

    pub fn withMemoryMb(*_, mb: i64): *ResourceLimits {
        _.memory_bytes = mb * 1024 * 1024;
        return _;
    }

    pub fn withCpus(*_, cpus: f64): *ResourceLimits {
        _.nano_cpus = @intFromFloat(cpus * 1_000_000_000.0);
        return _;
    }

    pub fn withPidsLimit(*_, limit: i64): *ResourceLimits {
        _.pids_limit = limit;
        return _;
    }

    pub fn hasAnyLimit(): bool {
        return _.memory_bytes != null || _.nano_cpus != null || _.cpu_shares != null || _.pids_limit != null;
    }
}

/// Complete Docker Engine `HostConfig` structure built from `ContainerRequest`.
pub struct DockerHostConfig {
    binds: ManagedVec<[]u8> = ManagedVec<[]u8>.init(std.heap.page_allocator),
    mounts: ManagedVec<Mount> = ManagedVec<Mount>.init(std.heap.page_allocator),
    extra_hosts: ManagedVec<ExtraHost> = ManagedVec<ExtraHost>.init(std.heap.page_allocator),
    cap_add: ManagedVec<[]u8> = ManagedVec<[]u8>.init(std.heap.page_allocator),
    cap_drop: ManagedVec<[]u8> = ManagedVec<[]u8>.init(std.heap.page_allocator),
    security_opt: ManagedVec<[]u8> = ManagedVec<[]u8>.init(std.heap.page_allocator),
    sysctls: ManagedVec<StringKV> = ManagedVec<StringKV>.init(std.heap.page_allocator),
    devices: ManagedVec<DeviceMapping> = ManagedVec<DeviceMapping>.init(std.heap.page_allocator),
    ulimits: ManagedVec<Ulimit> = ManagedVec<Ulimit>.init(std.heap.page_allocator),
    network_mode: ([]u8)? = null,
    pid_mode: ([]u8)? = null,
    ipc_mode: ([]u8)? = null,
    uts_mode: ([]u8)? = null,
    userns_mode: ([]u8)? = null,
    cgroupns_mode: CgroupnsMode? = null,
    restart_policy: RestartPolicy = RestartPolicy{},
    log_config: DockerLogConfig? = null,
    limits: ResourceLimits = ResourceLimits.init(),
    privileged: bool = false,
    publish_all_ports: bool = false,
    readonly_rootfs: bool = false,
    auto_remove: bool = false,
    shm_size: u64? = null,

    pub static fn init(): DockerHostConfig { return DockerHostConfig{}; }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        for (b of _.binds.items) freeBytes(alloc, b);
        _.binds.deinit();
        for (*m of _.mounts.items) m.deinit(alloc);
        _.mounts.deinit();
        for (*h of _.extra_hosts.items) h.deinit(alloc);
        _.extra_hosts.deinit();
        for (c of _.cap_add.items) freeBytes(alloc, c);
        _.cap_add.deinit();
        for (c of _.cap_drop.items) freeBytes(alloc, c);
        _.cap_drop.deinit();
        for (s of _.security_opt.items) freeBytes(alloc, s);
        _.security_opt.deinit();
        for (*kv of _.sysctls.items) kv.deinit(alloc);
        _.sysctls.deinit();
        for (*d of _.devices.items) d.deinit(alloc);
        _.devices.deinit();
        for (*u of _.ulimits.items) u.deinit(alloc);
        _.ulimits.deinit();
        if (s := _.network_mode) freeBytes(alloc, s);
        if (s := _.pid_mode) freeBytes(alloc, s);
        if (s := _.ipc_mode) freeBytes(alloc, s);
        if (s := _.uts_mode) freeBytes(alloc, s);
        if (s := _.userns_mode) freeBytes(alloc, s);
        if (*lc := _.log_config) lc.deinit(alloc);
    }

    pub static fn fromRequest(alloc: std.mem.Allocator, req: *ContainerRequest): DockerHostConfig! {
        let hc = DockerHostConfig{
            cgroupns_mode: req.cgroupns_mode,
            privileged: req.privileged,
            readonly_rootfs: req.readonly_rootfs,
            shm_size: req.shm_size,
            publish_all_ports: req.mapped_ports.items.len == 0 && req.exposed_ports.items.len > 0,
        };
        errdefer hc.deinit(alloc);
        if (nm := req.network_mode) hc.network_mode = dupeBytes(alloc, nm)?;
        for (m of req.mounts.items) {
            if (hc.mounts.buf.len == 0) hc.mounts.alloc = alloc;
            hc.mounts.push(m.clone(alloc)?)?;
        }
        for (h of req.extra_hosts.items) {
            if (hc.extra_hosts.buf.len == 0) hc.extra_hosts.alloc = alloc;
            hc.extra_hosts.push(h.clone(alloc)?)?;
        }
        for (c of req.cap_add.items) {
            if (hc.cap_add.buf.len == 0) hc.cap_add.alloc = alloc;
            hc.cap_add.push(dupeBytes(alloc, c)?)?;
        }
        for (c of req.cap_drop.items) {
            if (hc.cap_drop.buf.len == 0) hc.cap_drop.alloc = alloc;
            hc.cap_drop.push(dupeBytes(alloc, c)?)?;
        }
        for (u of req.ulimits.items) {
            if (hc.ulimits.buf.len == 0) hc.ulimits.alloc = alloc;
            hc.ulimits.push(u.clone(alloc)?)?;
        }
        return hc;
    }

    pub fn addSecurityOpt(*_, alloc: std.mem.Allocator, opt: []const u8): !void {
        if (_.security_opt.buf.len == 0) _.security_opt.alloc = alloc;
        _.security_opt.push(dupeBytes(alloc, opt)?)?;
    }

    pub fn addSysctl(*_, alloc: std.mem.Allocator, key: []const u8, val: []const u8): !void {
        if (_.sysctls.buf.len == 0) _.sysctls.alloc = alloc;
        _.sysctls.push(StringKV.init(alloc, key, val)?)?;
    }

    pub fn addDevice(*_, alloc: std.mem.Allocator, dev: DeviceMapping): !void {
        if (_.devices.buf.len == 0) _.devices.alloc = alloc;
        _.devices.push(dev)?;
    }

    pub fn toJson(alloc: std.mem.Allocator): ([]u8)! {
        let buf = OwnedBytes.init(alloc);
        errdefer buf.deinit();
        buf.appendFmt(
            "{{\"Privileged\":{s},\"PublishAllPorts\":{s},\"ReadonlyRootfs\":{s},\"AutoRemove\":{s}",
            .{
                if (_.privileged) "true" else "false",
                if (_.publish_all_ports) "true" else "false",
                if (_.readonly_rootfs) "true" else "false",
                if (_.auto_remove) "true" else "false",
            },
        )?;

        if (nm := _.network_mode) {
            buf.appendFmt(",\"NetworkMode\":\"{s}\"", .{nm})?;
        }
        if (cm := _.cgroupns_mode) {
            buf.appendFmt(",\"CgroupnsMode\":\"{s}\"", .{cm.asStr()})?;
        }
        if (shm := _.shm_size) {
            buf.appendFmt(",\"ShmSize\":{d}", .{shm})?;
        }
        if (mem := _.limits.memory_bytes) {
            buf.appendFmt(",\"Memory\":{d}", .{mem})?;
        }
        if (nc := _.limits.nano_cpus) {
            buf.appendFmt(",\"NanoCpus\":{d}", .{nc})?;
        }
        if (_.mounts.items.len > 0) {
            buf.appendSlice(",\"Mounts\":[")?;
            for (i of 0.._.mounts.items.len) {
                if (i > 0) buf.appendByte(',')?;
                const mj = _.mounts.items[i].toDockerJson(alloc)?;
                defer freeBytes(alloc, mj);
                buf.appendSlice(mj)?;
            }
            buf.appendByte(']')?;
        }
        if (_.extra_hosts.items.len > 0) {
            buf.appendSlice(",\"ExtraHosts\":[")?;
            for (i of 0.._.extra_hosts.items.len) {
                if (i > 0) buf.appendByte(',')?;
                const hs = _.extra_hosts.items[i].formatSpec(alloc)?;
                defer freeBytes(alloc, hs);
                buf.appendFmt("\"{s}\"", .{hs})?;
            }
            buf.appendByte(']')?;
        }
        if (_.cap_add.items.len > 0) {
            buf.appendSlice(",\"CapAdd\":[")?;
            for (i of 0.._.cap_add.items.len) {
                if (i > 0) buf.appendByte(',')?;
                buf.appendFmt("\"{s}\"", .{_.cap_add.items[i]})?;
            }
            buf.appendByte(']')?;
        }
        buf.appendByte('}')?;
        return buf.toOwnedSlice();
    }
}

/// Docker Engine `POST /containers/{id}/exec` request payload.
pub struct ExecCreateConfig {
    attach_stdin: bool = false,
    attach_stdout: bool = true,
    attach_stderr: bool = true,
    tty: bool = false,
    privileged: bool = false,
    user: ([]u8)? = null,
    working_dir: ([]u8)? = null,
    cmd: ManagedVec<[]u8> = ManagedVec<[]u8>.init(std.heap.page_allocator),
    env: ManagedVec<StringKV> = ManagedVec<StringKV>.init(std.heap.page_allocator),

    pub static fn init(alloc: std.mem.Allocator, args: []const []const u8): ExecCreateConfig! {
        let cfg = ExecCreateConfig{};
        errdefer cfg.deinit(alloc);
        for (a of args) {
            if (cfg.cmd.buf.len == 0) cfg.cmd.alloc = alloc;
            cfg.cmd.push(dupeBytes(alloc, a)?)?;
        }
        return cfg;
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (u := _.user) freeBytes(alloc, u);
        if (w := _.working_dir) freeBytes(alloc, w);
        for (a of _.cmd.items) freeBytes(alloc, a);
        _.cmd.deinit();
        for (*kv of _.env.items) kv.deinit(alloc);
        _.env.deinit();
    }

    pub fn toJson(alloc: std.mem.Allocator): ([]u8)! {
        let buf = OwnedBytes.init(alloc);
        errdefer buf.deinit();
        buf.appendFmt(
            "{{\"AttachStdout\":{s},\"AttachStderr\":{s},\"Tty\":{s},\"Cmd\":[",
            .{
                if (_.attach_stdout) "true" else "false",
                if (_.attach_stderr) "true" else "false",
                if (_.tty) "true" else "false",
            },
        )?;
        for (i of 0.._.cmd.items.len) {
            if (i > 0) buf.appendByte(',')?;
            buf.appendFmt("\"{s}\"", .{_.cmd.items[i]})?;
        }
        buf.appendSlice("]}")?;
        return buf.toOwnedSlice();
    }
}

/// Docker Engine REST API endpoint path builder (v1.44).
pub struct DockerApiPaths {
    api_version: []const u8 = DOCKER_API_VERSION,

    pub static fn init(): DockerApiPaths { return DockerApiPaths{}; }

    pub fn ping(alloc: std.mem.Allocator): ([]u8)! {
        return std.fmt.allocPrint(alloc, "/{s}/_ping", .{_.api_version});
    }

    pub fn version(alloc: std.mem.Allocator): ([]u8)! {
        return std.fmt.allocPrint(alloc, "/{s}/version", .{_.api_version});
    }

    pub fn createContainer(alloc: std.mem.Allocator, name: ([]const u8)?): ([]u8)! {
        if (n := name) {
            return std.fmt.allocPrint(alloc, "/{s}/containers/create?name={s}", .{ _.api_version, n });
        }
        return std.fmt.allocPrint(alloc, "/{s}/containers/create", .{_.api_version});
    }

    pub fn startContainer(alloc: std.mem.Allocator, id: []const u8): ([]u8)! {
        return std.fmt.allocPrint(alloc, "/{s}/containers/{s}/start", .{ _.api_version, id });
    }

    pub fn stopContainer(alloc: std.mem.Allocator, id: []const u8, timeout_secs: u32?): ([]u8)! {
        if (t := timeout_secs) {
            return std.fmt.allocPrint(alloc, "/{s}/containers/{s}/stop?t={d}", .{ _.api_version, id, t });
        }
        return std.fmt.allocPrint(alloc, "/{s}/containers/{s}/stop", .{ _.api_version, id });
    }

    pub fn removeContainer(alloc: std.mem.Allocator, id: []const u8, force: bool, volumes: bool): ([]u8)! {
        return std.fmt.allocPrint(alloc, "/{s}/containers/{s}?force={s}&v={s}", .{
            _.api_version, id, if (force) "true" else "false", if (volumes) "true" else "false",
        });
    }

    pub fn inspectContainer(alloc: std.mem.Allocator, id: []const u8): ([]u8)! {
        return std.fmt.allocPrint(alloc, "/{s}/containers/{s}/json", .{ _.api_version, id });
    }

    pub fn containerLogs(alloc: std.mem.Allocator, id: []const u8, stdout_flag: bool, stderr_flag: bool, follow: bool): ([]u8)! {
        return std.fmt.allocPrint(alloc, "/{s}/containers/{s}/logs?stdout={s}&stderr={s}&follow={s}", .{
            _.api_version,
            id,
            if (stdout_flag) "true" else "false",
            if (stderr_flag) "true" else "false",
            if (follow) "true" else "false",
        });
    }

    pub fn containerArchive(alloc: std.mem.Allocator, id: []const u8, path: []const u8): ([]u8)! {
        return std.fmt.allocPrint(alloc, "/{s}/containers/{s}/archive?path={s}", .{ _.api_version, id, path });
    }

    pub fn createExec(alloc: std.mem.Allocator, id: []const u8): ([]u8)! {
        return std.fmt.allocPrint(alloc, "/{s}/containers/{s}/exec", .{ _.api_version, id });
    }

    pub fn startExec(alloc: std.mem.Allocator, exec_id: []const u8): ([]u8)! {
        return std.fmt.allocPrint(alloc, "/{s}/exec/{s}/start", .{ _.api_version, exec_id });
    }

    pub fn inspectExec(alloc: std.mem.Allocator, exec_id: []const u8): ([]u8)! {
        return std.fmt.allocPrint(alloc, "/{s}/exec/{s}/json", .{ _.api_version, exec_id });
    }

    pub fn pullImage(alloc: std.mem.Allocator, from_image: []const u8, tag: []const u8): ([]u8)! {
        return std.fmt.allocPrint(alloc, "/{s}/images/create?fromImage={s}&tag={s}", .{ _.api_version, from_image, tag });
    }

    pub fn buildImage(alloc: std.mem.Allocator, tag: []const u8, nocache: bool): ([]u8)! {
        return std.fmt.allocPrint(alloc, "/{s}/build?t={s}&nocache={s}", .{
            _.api_version, tag, if (nocache) "true" else "false",
        });
    }

    pub fn createNetwork(alloc: std.mem.Allocator): ([]u8)! {
        return std.fmt.allocPrint(alloc, "/{s}/networks/create", .{_.api_version});
    }

    pub fn removeNetwork(alloc: std.mem.Allocator, id: []const u8): ([]u8)! {
        return std.fmt.allocPrint(alloc, "/{s}/networks/{s}", .{ _.api_version, id });
    }
}
