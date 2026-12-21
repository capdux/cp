// Container API option types, request bodies, checkpoint models, and query serializers.
// Mirrors types & query parameters in `crates.io/bollard@0.22.0/src/container.rs`.

const std = @import("std");
import { appendJsonEscaped } from "./auth.cp";
import { QueryBuilder } from "./uri.cp";
import {
    FilterEntry,
    StringPair,
    serializeFiltersJsonAlloc,
    serializeStringMapJsonAlloc,
    serializeStringArrayJsonAlloc,
} from "./docker_types.cp";

/// Response decoded from the base64 `X-Docker-Container-Path-Stat` header.
pub struct PathStatResponse {
    pub name: []const u8 = "",
    pub size: u64 = 0,
    pub mode: u32 = 0,
    pub mtime: []const u8 = "",
    pub link_target: ([]const u8)? = null,
}

/// Endpoint network configuration attached to a container.
pub struct EndpointSettings {
    pub ip_address: ([]const u8)? = null,
    pub gateway: ([]const u8)? = null,
    pub mac_address: ([]const u8)? = null,
    pub network_id: ([]const u8)? = null,
    pub aliases: []const []const u8 = [],
    pub driver_opts: []const StringPair = [],
}

/// Named network endpoint entry inside `NetworkingConfig`.
pub struct NamedEndpoint {
    pub network_name: []const u8,
    pub settings: EndpointSettings,
}

/// Container networking configuration mapping network names to `EndpointSettings`.
pub struct NetworkingConfig {
    pub endpoints_config: []const NamedEndpoint = [],
}

/// Result of `start_container` distinguishing started vs already-started (HTTP 304).
pub enum StartContainerResult: u8 {
    Started,
    AlreadyStarted,
}

/// Result of `stop_container` distinguishing stopped vs already-stopped (HTTP 304).
pub enum StopContainerResult: u8 {
    Stopped,
    AlreadyStopped,
}

/// Restart policy for a container.
pub struct RestartPolicy {
    pub name: []const u8 = "",
    pub maximum_retry_count: i64? = null,
}

/// Host port binding entry.
pub struct PortBinding {
    pub host_ip: ([]const u8)? = null,
    pub host_port: ([]const u8)? = null,
}

/// Named port mapping (`"80/tcp"` -> bindings).
pub struct PortMapping {
    pub container_port: []const u8,
    pub bindings: []const PortBinding,
}

/// Subset of Docker `HostConfig` for container creation and updates.
pub struct HostConfig {
    pub binds: []const []const u8 = [],
    pub network_mode: ([]const u8)? = null,
    pub restart_policy: RestartPolicy? = null,
    pub auto_remove: bool? = null,
    pub privileged: bool? = null,
    pub readonly_rootfs: bool? = null,
    pub publish_all_ports: bool? = null,
    pub memory: i64? = null,
    pub memory_swap: i64? = null,
    pub nano_cpus: i64? = null,
    pub cpu_shares: i64? = null,
    pub cpu_period: i64? = null,
    pub cpu_quota: i64? = null,
    pub pids_limit: i64? = null,
    pub shm_size: i64? = null,
    pub runtime: ([]const u8)? = null,
    pub init: bool? = null,
    pub extra_hosts: []const []const u8 = [],
    pub dns: []const []const u8 = [],
    pub cap_add: []const []const u8 = [],
    pub cap_drop: []const []const u8 = [],
    pub port_bindings: []const PortMapping = [],

    pub fn toJsonAlloc(alloc: std.mem.Allocator): ![]u8 {
        let out = std.ArrayList(u8).empty;
        errdefer out.deinit(alloc);
        try out.append(alloc, '{');
        let first = true;

        if (_.binds.len > 0) {
            try appendSep(alloc, &out, &first);
            try out.appendSlice(alloc, "\"Binds\":");
            const j = try serializeStringArrayJsonAlloc(alloc, _.binds);
            defer { unsafe { alloc.free(j); } }
            try out.appendSlice(alloc, j);
        }
        if (nm := _.network_mode) {
            try appendSep(alloc, &out, &first);
            try out.appendSlice(alloc, "\"NetworkMode\":");
            try appendJsonEscaped(alloc, &out, nm);
        }
        if (rp := _.restart_policy) {
            try appendSep(alloc, &out, &first);
            try out.appendSlice(alloc, "\"RestartPolicy\":{\"Name\":");
            try appendJsonEscaped(alloc, &out, rp.name);
            if (rc := rp.maximum_retry_count) {
                try appendIntField(alloc, &out, ",\"MaximumRetryCount\":", rc);
            }
            try out.append(alloc, '}');
        }
        if (ar := _.auto_remove) {
            try appendBoolField(alloc, &out, &first, "AutoRemove", ar);
        }
        if (pr := _.privileged) {
            try appendBoolField(alloc, &out, &first, "Privileged", pr);
        }
        if (ro := _.readonly_rootfs) {
            try appendBoolField(alloc, &out, &first, "ReadonlyRootfs", ro);
        }
        if (pa := _.publish_all_ports) {
            try appendBoolField(alloc, &out, &first, "PublishAllPorts", pa);
        }
        if (m := _.memory) {
            try appendSep(alloc, &out, &first);
            try appendIntField(alloc, &out, "\"Memory\":", m);
        }
        if (ms := _.memory_swap) {
            try appendSep(alloc, &out, &first);
            try appendIntField(alloc, &out, "\"MemorySwap\":", ms);
        }
        if (nc := _.nano_cpus) {
            try appendSep(alloc, &out, &first);
            try appendIntField(alloc, &out, "\"NanoCpus\":", nc);
        }
        if (cs := _.cpu_shares) {
            try appendSep(alloc, &out, &first);
            try appendIntField(alloc, &out, "\"CpuShares\":", cs);
        }
        if (cp := _.cpu_period) {
            try appendSep(alloc, &out, &first);
            try appendIntField(alloc, &out, "\"CpuPeriod\":", cp);
        }
        if (cq := _.cpu_quota) {
            try appendSep(alloc, &out, &first);
            try appendIntField(alloc, &out, "\"CpuQuota\":", cq);
        }
        if (pl := _.pids_limit) {
            try appendSep(alloc, &out, &first);
            try appendIntField(alloc, &out, "\"PidsLimit\":", pl);
        }
        if (ss := _.shm_size) {
            try appendSep(alloc, &out, &first);
            try appendIntField(alloc, &out, "\"ShmSize\":", ss);
        }
        if (rt := _.runtime) {
            try appendSep(alloc, &out, &first);
            try out.appendSlice(alloc, "\"Runtime\":");
            try appendJsonEscaped(alloc, &out, rt);
        }
        if (in_val := _.init) {
            try appendBoolField(alloc, &out, &first, "Init", in_val);
        }
        if (_.extra_hosts.len > 0) {
            try appendSep(alloc, &out, &first);
            try out.appendSlice(alloc, "\"ExtraHosts\":");
            const j = try serializeStringArrayJsonAlloc(alloc, _.extra_hosts);
            defer { unsafe { alloc.free(j); } }
            try out.appendSlice(alloc, j);
        }
        if (_.dns.len > 0) {
            try appendSep(alloc, &out, &first);
            try out.appendSlice(alloc, "\"Dns\":");
            const j = try serializeStringArrayJsonAlloc(alloc, _.dns);
            defer { unsafe { alloc.free(j); } }
            try out.appendSlice(alloc, j);
        }
        if (_.cap_add.len > 0) {
            try appendSep(alloc, &out, &first);
            try out.appendSlice(alloc, "\"CapAdd\":");
            const j = try serializeStringArrayJsonAlloc(alloc, _.cap_add);
            defer { unsafe { alloc.free(j); } }
            try out.appendSlice(alloc, j);
        }
        if (_.cap_drop.len > 0) {
            try appendSep(alloc, &out, &first);
            try out.appendSlice(alloc, "\"CapDrop\":");
            const j = try serializeStringArrayJsonAlloc(alloc, _.cap_drop);
            defer { unsafe { alloc.free(j); } }
            try out.appendSlice(alloc, j);
        }
        try out.append(alloc, '}');
        return out.toOwnedSlice(alloc);
    }
}

/// Request body for `POST /containers/create`.
pub struct ContainerCreateBody {
    pub hostname: ([]const u8)? = null,
    pub domainname: ([]const u8)? = null,
    pub user: ([]const u8)? = null,
    pub attach_stdin: bool? = null,
    pub attach_stdout: bool? = null,
    pub attach_stderr: bool? = null,
    pub tty: bool? = null,
    pub open_stdin: bool? = null,
    pub stdin_once: bool? = null,
    pub env: []const []const u8 = [],
    pub cmd: []const []const u8 = [],
    pub entrypoint: []const []const u8 = [],
    pub image: ([]const u8)? = null,
    pub labels: []const StringPair = [],
    pub working_dir: ([]const u8)? = null,
    pub network_disabled: bool? = null,
    pub stop_signal: ([]const u8)? = null,
    pub stop_timeout: i64? = null,
    pub host_config: HostConfig? = null,

    pub static fn withImage(image: []const u8): ContainerCreateBody {
        return ContainerCreateBody { image: image };
    }

    pub fn toJsonAlloc(alloc: std.mem.Allocator): ![]u8 {
        let out = std.ArrayList(u8).empty;
        errdefer out.deinit(alloc);
        try out.append(alloc, '{');
        let first = true;

        if (v := _.hostname) {
            try appendSep(alloc, &out, &first);
            try out.appendSlice(alloc, "\"Hostname\":");
            try appendJsonEscaped(alloc, &out, v);
        }
        if (v := _.domainname) {
            try appendSep(alloc, &out, &first);
            try out.appendSlice(alloc, "\"Domainname\":");
            try appendJsonEscaped(alloc, &out, v);
        }
        if (v := _.user) {
            try appendSep(alloc, &out, &first);
            try out.appendSlice(alloc, "\"User\":");
            try appendJsonEscaped(alloc, &out, v);
        }
        if (v := _.attach_stdin) try appendBoolField(alloc, &out, &first, "AttachStdin", v);
        if (v := _.attach_stdout) try appendBoolField(alloc, &out, &first, "AttachStdout", v);
        if (v := _.attach_stderr) try appendBoolField(alloc, &out, &first, "AttachStderr", v);
        if (v := _.tty) try appendBoolField(alloc, &out, &first, "Tty", v);
        if (v := _.open_stdin) try appendBoolField(alloc, &out, &first, "OpenStdin", v);
        if (v := _.stdin_once) try appendBoolField(alloc, &out, &first, "StdinOnce", v);

        if (_.env.len > 0) {
            try appendSep(alloc, &out, &first);
            try out.appendSlice(alloc, "\"Env\":");
            const j = try serializeStringArrayJsonAlloc(alloc, _.env);
            defer { unsafe { alloc.free(j); } }
            try out.appendSlice(alloc, j);
        }
        if (_.cmd.len > 0) {
            try appendSep(alloc, &out, &first);
            try out.appendSlice(alloc, "\"Cmd\":");
            const j = try serializeStringArrayJsonAlloc(alloc, _.cmd);
            defer { unsafe { alloc.free(j); } }
            try out.appendSlice(alloc, j);
        }
        if (_.entrypoint.len > 0) {
            try appendSep(alloc, &out, &first);
            try out.appendSlice(alloc, "\"Entrypoint\":");
            const j = try serializeStringArrayJsonAlloc(alloc, _.entrypoint);
            defer { unsafe { alloc.free(j); } }
            try out.appendSlice(alloc, j);
        }
        if (v := _.image) {
            try appendSep(alloc, &out, &first);
            try out.appendSlice(alloc, "\"Image\":");
            try appendJsonEscaped(alloc, &out, v);
        }
        if (_.labels.len > 0) {
            try appendSep(alloc, &out, &first);
            try out.appendSlice(alloc, "\"Labels\":");
            const j = try serializeStringMapJsonAlloc(alloc, _.labels);
            defer { unsafe { alloc.free(j); } }
            try out.appendSlice(alloc, j);
        }
        if (v := _.working_dir) {
            try appendSep(alloc, &out, &first);
            try out.appendSlice(alloc, "\"WorkingDir\":");
            try appendJsonEscaped(alloc, &out, v);
        }
        if (v := _.network_disabled) try appendBoolField(alloc, &out, &first, "NetworkDisabled", v);
        if (v := _.stop_signal) {
            try appendSep(alloc, &out, &first);
            try out.appendSlice(alloc, "\"StopSignal\":");
            try appendJsonEscaped(alloc, &out, v);
        }
        if (v := _.stop_timeout) {
            try appendSep(alloc, &out, &first);
            try appendIntField(alloc, &out, "\"StopTimeout\":", v);
        }
        if (hc := _.host_config) {
            try appendSep(alloc, &out, &first);
            try out.appendSlice(alloc, "\"HostConfig\":");
            const hj = try hc.toJsonAlloc(alloc);
            defer { unsafe { alloc.free(hj); } }
            try out.appendSlice(alloc, hj);
        }
        try out.append(alloc, '}');
        return out.toOwnedSlice(alloc);
    }
}

/// Request body for `POST /containers/{id}/update`.
pub struct ContainerUpdateBody {
    pub cpu_shares: i64? = null,
    pub memory: i64? = null,
    pub memory_swap: i64? = null,
    pub nano_cpus: i64? = null,
    pub cpu_period: i64? = null,
    pub cpu_quota: i64? = null,
    pub pids_limit: i64? = null,
    pub restart_policy: RestartPolicy? = null,

    pub fn toJsonAlloc(alloc: std.mem.Allocator): ![]u8 {
        let out = std.ArrayList(u8).empty;
        errdefer out.deinit(alloc);
        try out.append(alloc, '{');
        let first = true;
        if (v := _.cpu_shares) {
            try appendSep(alloc, &out, &first);
            try appendIntField(alloc, &out, "\"CpuShares\":", v);
        }
        if (v := _.memory) {
            try appendSep(alloc, &out, &first);
            try appendIntField(alloc, &out, "\"Memory\":", v);
        }
        if (v := _.memory_swap) {
            try appendSep(alloc, &out, &first);
            try appendIntField(alloc, &out, "\"MemorySwap\":", v);
        }
        if (v := _.nano_cpus) {
            try appendSep(alloc, &out, &first);
            try appendIntField(alloc, &out, "\"NanoCpus\":", v);
        }
        if (v := _.cpu_period) {
            try appendSep(alloc, &out, &first);
            try appendIntField(alloc, &out, "\"CpuPeriod\":", v);
        }
        if (v := _.cpu_quota) {
            try appendSep(alloc, &out, &first);
            try appendIntField(alloc, &out, "\"CpuQuota\":", v);
        }
        if (v := _.pids_limit) {
            try appendSep(alloc, &out, &first);
            try appendIntField(alloc, &out, "\"PidsLimit\":", v);
        }
        if (rp := _.restart_policy) {
            try appendSep(alloc, &out, &first);
            try out.appendSlice(alloc, "\"RestartPolicy\":{\"Name\":");
            try appendJsonEscaped(alloc, &out, rp.name);
            if (rc := rp.maximum_retry_count) {
                try appendIntField(alloc, &out, ",\"MaximumRetryCount\":", rc);
            }
            try out.append(alloc, '}');
        }
        try out.append(alloc, '}');
        return out.toOwnedSlice(alloc);
    }
}

/// Query options for `GET /containers/json`.
pub struct ListContainersOptions {
    pub all: bool = false,
    pub limit: i64? = null,
    pub size: bool = false,
    pub filters: []const FilterEntry = [],

    pub static fn defaultOptions(): ListContainersOptions {
        return ListContainersOptions {};
    }

    pub fn toQueryAlloc(alloc: std.mem.Allocator): ![]u8 {
        let qb = QueryBuilder.init();
        defer qb.deinit(alloc);
        if (_.all) try qb.addBool(alloc, "all", true);
        if (l := _.limit) try qb.addInt(alloc, "limit", l);
        if (_.size) try qb.addBool(alloc, "size", true);
        if (_.filters.len > 0) {
            const fj = try serializeFiltersJsonAlloc(alloc, _.filters);
            defer { unsafe { alloc.free(fj); } }
            try qb.add(alloc, "filters", fj);
        }
        return qb.toOwnedSlice(alloc);
    }
}

/// Query options for `POST /containers/create`.
pub struct CreateContainerOptions {
    pub name: ([]const u8)? = null,
    pub platform: ([]const u8)? = null,

    pub static fn withName(name: []const u8): CreateContainerOptions {
        return CreateContainerOptions { name: name };
    }

    pub fn toQueryAlloc(alloc: std.mem.Allocator): ![]u8 {
        let qb = QueryBuilder.init();
        defer qb.deinit(alloc);
        if (n := _.name) try qb.add(alloc, "name", n);
        if (p := _.platform) try qb.add(alloc, "platform", p);
        return qb.toOwnedSlice(alloc);
    }
}

/// Query options for `POST /containers/{id}/start`.
pub struct StartContainerOptions {
    pub detach_keys: ([]const u8)? = null,

    pub fn toQueryAlloc(alloc: std.mem.Allocator): ![]u8 {
        let qb = QueryBuilder.init();
        defer qb.deinit(alloc);
        if (dk := _.detach_keys) try qb.add(alloc, "detachKeys", dk);
        return qb.toOwnedSlice(alloc);
    }
}

/// Query options for `POST /containers/{id}/stop`.
pub struct StopContainerOptions {
    pub signal: ([]const u8)? = null,
    pub t: i64? = null,

    pub fn toQueryAlloc(alloc: std.mem.Allocator): ![]u8 {
        let qb = QueryBuilder.init();
        defer qb.deinit(alloc);
        if (s := _.signal) try qb.add(alloc, "signal", s);
        if (sec := _.t) try qb.addInt(alloc, "t", sec);
        return qb.toOwnedSlice(alloc);
    }
}

/// Query options for `DELETE /containers/{id}`.
pub struct RemoveContainerOptions {
    pub v: bool = false,
    pub force: bool = false,
    pub link: bool = false,

    pub fn toQueryAlloc(alloc: std.mem.Allocator): ![]u8 {
        let qb = QueryBuilder.init();
        defer qb.deinit(alloc);
        if (_.v) try qb.addBool(alloc, "v", true);
        if (_.force) try qb.addBool(alloc, "force", true);
        if (_.link) try qb.addBool(alloc, "link", true);
        return qb.toOwnedSlice(alloc);
    }
}

/// Query options for `POST /containers/{id}/wait`.
pub struct WaitContainerOptions {
    pub condition: []const u8 = "not-running",

    pub fn toQueryAlloc(alloc: std.mem.Allocator): ![]u8 {
        let qb = QueryBuilder.init();
        defer qb.deinit(alloc);
        if (_.condition.len > 0) try qb.add(alloc, "condition", _.condition);
        return qb.toOwnedSlice(alloc);
    }
}

/// Query options for `POST /containers/{id}/attach` and `/attach/ws`.
pub struct AttachContainerOptions {
    pub detach_keys: ([]const u8)? = null,
    pub logs: bool = false,
    pub stream: bool = false,
    pub stdin: bool = false,
    pub stdout: bool = false,
    pub stderr: bool = false,

    pub fn toQueryAlloc(alloc: std.mem.Allocator): ![]u8 {
        let qb = QueryBuilder.init();
        defer qb.deinit(alloc);
        if (dk := _.detach_keys) try qb.add(alloc, "detachKeys", dk);
        if (_.logs) try qb.addBool(alloc, "logs", true);
        if (_.stream) try qb.addBool(alloc, "stream", true);
        if (_.stdin) try qb.addBool(alloc, "stdin", true);
        if (_.stdout) try qb.addBool(alloc, "stdout", true);
        if (_.stderr) try qb.addBool(alloc, "stderr", true);
        return qb.toOwnedSlice(alloc);
    }
}

/// Query options for `POST /containers/{id}/resize`.
pub struct ResizeContainerTtyOptions {
    pub width: u16 = 80,
    pub height: u16 = 24,

    pub fn toQueryAlloc(alloc: std.mem.Allocator): ![]u8 {
        let qb = QueryBuilder.init();
        defer qb.deinit(alloc);
        try qb.addInt(alloc, "w", i64(_.width));
        try qb.addInt(alloc, "h", i64(_.height));
        return qb.toOwnedSlice(alloc);
    }
}

/// Query options for `POST /containers/{id}/restart`.
pub struct RestartContainerOptions {
    pub signal: ([]const u8)? = null,
    pub t: i64? = null,

    pub fn toQueryAlloc(alloc: std.mem.Allocator): ![]u8 {
        let qb = QueryBuilder.init();
        defer qb.deinit(alloc);
        if (s := _.signal) try qb.add(alloc, "signal", s);
        if (sec := _.t) try qb.addInt(alloc, "t", sec);
        return qb.toOwnedSlice(alloc);
    }
}

/// Query options for `GET /containers/{id}/json`.
pub struct InspectContainerOptions {
    pub size: bool = false,

    pub fn toQueryAlloc(alloc: std.mem.Allocator): ![]u8 {
        let qb = QueryBuilder.init();
        defer qb.deinit(alloc);
        if (_.size) try qb.addBool(alloc, "size", true);
        return qb.toOwnedSlice(alloc);
    }
}

/// Query options for `HEAD /containers/{id}/archive`.
pub struct ContainerArchiveInfoOptions {
    pub path: []const u8 = "/",

    pub fn toQueryAlloc(alloc: std.mem.Allocator): ![]u8 {
        let qb = QueryBuilder.init();
        defer qb.deinit(alloc);
        try qb.add(alloc, "path", _.path);
        return qb.toOwnedSlice(alloc);
    }
}

/// Query options for `GET /containers/{id}/top`.
pub struct TopOptions {
    pub ps_args: []const u8 = "-ef",

    pub fn toQueryAlloc(alloc: std.mem.Allocator): ![]u8 {
        let qb = QueryBuilder.init();
        defer qb.deinit(alloc);
        if (_.ps_args.len > 0) try qb.add(alloc, "ps_args", _.ps_args);
        return qb.toOwnedSlice(alloc);
    }
}

/// Query options for `GET /containers/{id}/logs`.
pub struct LogsOptions {
    pub follow: bool = false,
    pub stdout: bool = false,
    pub stderr: bool = false,
    pub since: i64 = 0,
    pub until: i64 = 0,
    pub timestamps: bool = false,
    pub tail: []const u8 = "all",

    pub fn toQueryAlloc(alloc: std.mem.Allocator): ![]u8 {
        let qb = QueryBuilder.init();
        defer qb.deinit(alloc);
        if (_.follow) try qb.addBool(alloc, "follow", true);
        if (_.stdout) try qb.addBool(alloc, "stdout", true);
        if (_.stderr) try qb.addBool(alloc, "stderr", true);
        if (_.since > 0) try qb.addInt(alloc, "since", _.since);
        if (_.until > 0) try qb.addInt(alloc, "until", _.until);
        if (_.timestamps) try qb.addBool(alloc, "timestamps", true);
        if (_.tail.len > 0) try qb.add(alloc, "tail", _.tail);
        return qb.toOwnedSlice(alloc);
    }
}

/// Query options for `GET /containers/{id}/stats`.
pub struct StatsOptions {
    pub stream: bool = true,
    pub one_shot: bool = false,

    pub fn toQueryAlloc(alloc: std.mem.Allocator): ![]u8 {
        let qb = QueryBuilder.init();
        defer qb.deinit(alloc);
        try qb.addBool(alloc, "stream", _.stream);
        if (_.one_shot) try qb.addBool(alloc, "one-shot", true);
        return qb.toOwnedSlice(alloc);
    }
}

/// Query options for `POST /containers/{id}/kill`.
pub struct KillContainerOptions {
    pub signal: []const u8 = "SIGKILL",

    pub fn toQueryAlloc(alloc: std.mem.Allocator): ![]u8 {
        let qb = QueryBuilder.init();
        defer qb.deinit(alloc);
        if (_.signal.len > 0) try qb.add(alloc, "signal", _.signal);
        return qb.toOwnedSlice(alloc);
    }
}

/// Query options for `POST /containers/{id}/rename`.
pub struct RenameContainerOptions {
    pub name: []const u8,

    pub fn toQueryAlloc(alloc: std.mem.Allocator): ![]u8 {
        let qb = QueryBuilder.init();
        defer qb.deinit(alloc);
        try qb.add(alloc, "name", _.name);
        return qb.toOwnedSlice(alloc);
    }
}

/// Query options for `POST /containers/prune`.
pub struct PruneContainersOptions {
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

/// Query options for `PUT /containers/{id}/archive`.
pub struct UploadToContainerOptions {
    pub path: []const u8 = "/",
    pub no_overwrite_dir_non_dir: bool = false,
    pub copy_uid_gid: bool = false,

    pub fn toQueryAlloc(alloc: std.mem.Allocator): ![]u8 {
        let qb = QueryBuilder.init();
        defer qb.deinit(alloc);
        try qb.add(alloc, "path", _.path);
        if (_.no_overwrite_dir_non_dir) try qb.addBool(alloc, "noOverwriteDirNonDir", true);
        if (_.copy_uid_gid) try qb.addBool(alloc, "copyUIDGID", true);
        return qb.toOwnedSlice(alloc);
    }
}

/// Query options for `GET /containers/{id}/archive`.
pub struct DownloadFromContainerOptions {
    pub path: []const u8 = "/",

    pub fn toQueryAlloc(alloc: std.mem.Allocator): ![]u8 {
        let qb = QueryBuilder.init();
        defer qb.deinit(alloc);
        try qb.add(alloc, "path", _.path);
        return qb.toOwnedSlice(alloc);
    }
}

/// Options for creating a CRIU container checkpoint (`POST /containers/{id}/checkpoints`).
pub struct CreateCheckpointOptions {
    pub checkpoint_id: []const u8,
    pub checkpoint_dir: ([]const u8)? = null,
    pub exit: bool = true,

    pub fn toJsonAlloc(alloc: std.mem.Allocator): ![]u8 {
        let out = std.ArrayList(u8).empty;
        errdefer out.deinit(alloc);
        try out.appendSlice(alloc, "{\"CheckpointID\":");
        try appendJsonEscaped(alloc, &out, _.checkpoint_id);
        if (cd := _.checkpoint_dir) {
            try out.appendSlice(alloc, ",\"CheckpointDir\":");
            try appendJsonEscaped(alloc, &out, cd);
        }
        try out.appendSlice(alloc, ",\"Exit\":");
        try out.appendSlice(alloc, if (_.exit) "true" else "false");
        try out.append(alloc, '}');
        return out.toOwnedSlice(alloc);
    }
}

/// Query options for `GET /containers/{id}/checkpoints`.
pub struct ListCheckpointsOptions {
    pub checkpoint_dir: ([]const u8)? = null,

    pub fn toQueryAlloc(alloc: std.mem.Allocator): ![]u8 {
        let qb = QueryBuilder.init();
        defer qb.deinit(alloc);
        if (cd := _.checkpoint_dir) try qb.add(alloc, "dir", cd);
        return qb.toOwnedSlice(alloc);
    }
}

/// Query options for `DELETE /containers/{id}/checkpoints/{checkpoint_id}`.
pub struct DeleteCheckpointOptions {
    pub checkpoint_dir: ([]const u8)? = null,

    pub fn toQueryAlloc(alloc: std.mem.Allocator): ![]u8 {
        let qb = QueryBuilder.init();
        defer qb.deinit(alloc);
        if (cd := _.checkpoint_dir) try qb.add(alloc, "dir", cd);
        return qb.toOwnedSlice(alloc);
    }
}

/// Checkpoint descriptor returned by `list_checkpoints`.
pub struct Checkpoint {
    pub name: []const u8 = "",
}

fn appendSep(alloc: std.mem.Allocator, out: *std.ArrayList(u8), first: *bool): !void {
    if (!first.*) try out.append(alloc, ',');
    first.* = false;
}

fn appendBoolField(alloc: std.mem.Allocator, out: *std.ArrayList(u8), first: *bool, key: []const u8, val: bool): !void {
    try appendSep(alloc, out, first);
    try out.append(alloc, '"');
    try out.appendSlice(alloc, key);
    try out.appendSlice(alloc, "\":");
    try out.appendSlice(alloc, if (val) "true" else "false");
}

fn appendIntField(alloc: std.mem.Allocator, out: *std.ArrayList(u8), prefix: []const u8, val: i64): !void {
    try out.appendSlice(alloc, prefix);
    let tmp: [32]u8 = undefined;
    const s = std.fmt.bufPrint(&tmp, "{d}", .{ val }) catch "0";
    try out.appendSlice(alloc, s);
}
