// Image references, GenericImage, ExecCommand, ContainerState, and ContainerRequest (src/core/image*.rs, containers/request.rs, images/generic.rs).

const std = @import("std");
import { strEq } from "cap:ascii";
import { TcErr } from "./error.cp";
import { ContainerPort, PortMapping, Ports } from "./ports.cp";
import { Mount } from "./mounts.cp";
import { NetworkAttachment } from "./network.cp";
import { Healthcheck } from "./healthcheck.cp";
import { WaitFor, CmdWaitFor } from "./wait.cp";
import { CopyToContainer } from "./copy.cp";

/// Image selector: either a mutable tag (e.g. `"16-alpine"`) or an immutable digest (`"sha256:..."`).
pub enum ImageSelectionKind: u8 {
    Tag,
    Digest,
}

pub struct ImageSelection {
    kind: ImageSelectionKind = .Tag,
    value: []u8 = [],

    pub static fn fromTag(alloc: std.mem.Allocator, tag: []const u8): ImageSelection! {
        return ImageSelection{ kind: .Tag, value: alloc.dupe(u8, tag)? };
    }

    pub static fn fromDigest(alloc: std.mem.Allocator, digest: []const u8): ImageSelection! {
        return ImageSelection{ kind: .Digest, value: alloc.dupe(u8, digest)? };
    }

    pub fn clone(alloc: std.mem.Allocator): ImageSelection! {
        return ImageSelection{ kind: _.kind, value: alloc.dupe(u8, _.value)? };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.value.len > 0) { alloc.free(_.value); _.value = []; }
    }
}

/// Full container image reference combining repository name and tag/digest selection.
pub struct ImageReference {
    name: []u8 = [],
    selection: ImageSelection = ImageSelection{},

    pub static fn fromNameAndTag(alloc: std.mem.Allocator, name: []const u8, tag: []const u8): ImageReference! {
        const n = alloc.dupe(u8, name)?;
        errdefer alloc.free(n);
        return ImageReference{ name: n, selection: ImageSelection.fromTag(alloc, tag)? };
    }

    pub static fn fromNameAndDigest(alloc: std.mem.Allocator, name: []const u8, digest: []const u8): ImageReference! {
        const n = alloc.dupe(u8, name)?;
        errdefer alloc.free(n);
        return ImageReference{ name: n, selection: ImageSelection.fromDigest(alloc, digest)? };
    }

    /// Parse `"repo:tag"` or `"repo@sha256:..."` (defaults to tag `"latest"` if omitted).
    pub static fn parse(alloc: std.mem.Allocator, raw: []const u8): ImageReference! {
        if (raw.len == 0) return TcErr.InvalidImageReference;
        if (at := std.mem.indexOfScalar(u8, raw, '@')) {
            return ImageReference.fromNameAndDigest(alloc, raw[0..at], raw[at + 1 ..]);
        }
        if (colon := std.mem.lastIndexOfScalar(u8, raw, ':')) {
            // Avoid treating registry port `localhost:5000/repo` as tag
            const after = raw[colon + 1 ..];
            if (std.mem.indexOfScalar(u8, after, '/') == null) {
                return ImageReference.fromNameAndTag(alloc, raw[0..colon], after);
            }
        }
        return ImageReference.fromNameAndTag(alloc, raw, "latest");
    }

    pub fn clone(alloc: std.mem.Allocator): ImageReference! {
        const n = alloc.dupe(u8, _.name)?;
        errdefer alloc.free(n);
        return ImageReference{ name: n, selection: _.selection.clone(alloc)? };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.name.len > 0) { alloc.free(_.name); _.name = []; }
        _.selection.deinit(alloc);
    }

    pub fn formatFull(alloc: std.mem.Allocator): ([]u8)! {
        const sep: []const u8 = if (_.selection.kind == .Digest) "@" else ":";
        return std.fmt.allocPrint(alloc, "{s}{s}{s}", .{ _.name, sep, _.selection.value });
    }
}

/// Key-value string pair used for environment variables, labels, and extra hosts.
pub struct StringKV {
    key: []u8 = [],
    value: []u8 = [],

    pub static fn init(alloc: std.mem.Allocator, key: []const u8, value: []const u8): StringKV! {
        const k = alloc.dupe(u8, key)?;
        errdefer alloc.free(k);
        return StringKV{ key: k, value: alloc.dupe(u8, value)? };
    }

    pub fn clone(alloc: std.mem.Allocator): StringKV! {
        return StringKV.init(alloc, _.key, _.value);
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.key.len > 0) { alloc.free(_.key); _.key = []; }
        if (_.value.len > 0) { alloc.free(_.value); _.value = []; }
    }
}

/// Command executed inside a running container (`docker exec`), with readiness conditions.
pub struct ExecCommand {
    cmd: std.ArrayList([]u8) = std.ArrayList([]u8).empty,
    env_vars: std.ArrayList(StringKV) = std.ArrayList(StringKV).empty,
    cmd_ready_condition: CmdWaitFor = CmdWaitFor.nothing(),
    container_ready_conditions: std.ArrayList(WaitFor) = std.ArrayList(WaitFor).empty,

    pub static fn init(alloc: std.mem.Allocator, args: []const []const u8): ExecCommand! {
        let ec = ExecCommand{};
        errdefer ec.deinit(alloc);
        for (a of args) {
            ec.cmd.append(alloc, alloc.dupe(u8, a)?)?;
        }
        return ec;
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        for (a of _.cmd.items) alloc.free(a);
        _.cmd.deinit(alloc);
        for (*kv of _.env_vars.items) kv.deinit(alloc);
        _.env_vars.deinit(alloc);
        _.cmd_ready_condition.deinit(alloc);
        for (*w of _.container_ready_conditions.items) w.deinit(alloc);
        _.container_ready_conditions.deinit(alloc);
    }

    pub fn addEnvVar(*_, alloc: std.mem.Allocator, key: []const u8, val: []const u8): !void {
        _.env_vars.append(alloc, StringKV.init(alloc, key, val)?)?;
    }

    pub fn withCmdReadyCondition(*_, cond: CmdWaitFor): *ExecCommand {
        _.cmd_ready_condition = cond;
        return _;
    }

    pub fn addContainerReadyCondition(*_, alloc: std.mem.Allocator, cond: WaitFor): !void {
        _.container_ready_conditions.append(alloc, cond)?;
    }
}

/// Container reuse policy (src/core/image/image_ext.rs `ReuseDirective`).
pub enum ReuseDirective: u8 {
    Never,
    CurrentSession,
    Always,

    pub fn asStr(): []const u8 {
        return switch (_) {
            .Never => "never",
            .CurrentSession => "current_session",
            .Always => "always",
        };
    }
}

/// Cgroup namespace mode for a container (src/core/containers/request.rs).
pub enum CgroupnsMode: u8 {
    Private,
    Host,

    pub fn asStr(): []const u8 {
        return switch (_) { .Private => "private", .Host => "host" };
    }
}

/// Extra `/etc/hosts` mapping target.
pub enum HostTargetKind: u8 {
    IpAddress,
    HostGateway,
}

pub struct ExtraHost {
    hostname: []u8 = [],
    kind: HostTargetKind = .HostGateway,
    ip: []u8 = [],

    pub static fn hostGateway(alloc: std.mem.Allocator, hostname: []const u8): ExtraHost! {
        return ExtraHost{ hostname: alloc.dupe(u8, hostname)?, kind: .HostGateway };
    }

    pub static fn ipAddr(alloc: std.mem.Allocator, hostname: []const u8, ip: []const u8): ExtraHost! {
        const h = alloc.dupe(u8, hostname)?;
        errdefer alloc.free(h);
        return ExtraHost{ hostname: h, kind: .IpAddress, ip: alloc.dupe(u8, ip)? };
    }

    pub fn clone(alloc: std.mem.Allocator): ExtraHost! {
        const h = alloc.dupe(u8, _.hostname)?;
        errdefer alloc.free(h);
        return ExtraHost{
            hostname: h,
            kind: _.kind,
            ip: if (_.ip.len > 0) alloc.dupe(u8, _.ip)? else [],
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.hostname.len > 0) { alloc.free(_.hostname); _.hostname = []; }
        if (_.ip.len > 0) { alloc.free(_.ip); _.ip = []; }
    }

    pub fn formatSpec(alloc: std.mem.Allocator): ([]u8)! {
        const rhs = if (_.kind == .HostGateway) "host-gateway" else _.ip;
        return std.fmt.allocPrint(alloc, "{s}:{s}", .{ _.hostname, rhs });
    }
}

/// Resource ulimit entry (`nofile`, `nproc`, etc.).
pub struct Ulimit {
    name: []u8 = [],
    soft: i64 = 0,
    hard: i64 = 0,

    pub static fn init(alloc: std.mem.Allocator, name: []const u8, soft: i64, hard: i64): Ulimit! {
        return Ulimit{ name: alloc.dupe(u8, name)?, soft: soft, hard: hard };
    }

    pub fn clone(alloc: std.mem.Allocator): Ulimit! {
        return Ulimit.init(alloc, _.name, _.soft, _.hard);
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.name.len > 0) { alloc.free(_.name); _.name = []; }
    }
}

/// Runtime state snapshot passed to `Image` lifecycle hooks (src/core/image.rs `ContainerState`).
pub struct ContainerState {
    host: []u8 = [],
    ports: Ports = Ports.init(),

    pub static fn init(alloc: std.mem.Allocator, host: []const u8, ports: Ports): ContainerState! {
        return ContainerState{
            host: alloc.dupe(u8, host)?,
            ports: ports,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.host.len > 0) { alloc.free(_.host); _.host = []; }
        _.ports.deinit(alloc);
    }

    pub fn hostPortIpv4(port: ContainerPort): u16! {
        return _.ports.mapToHostPortIpv4(port) orelse TcErr.PortNotExposed;
    }

    pub fn hostPortIpv6(port: ContainerPort): u16! {
        return _.ports.mapToHostPortIpv6(port) orelse TcErr.PortNotExposed;
    }
}

/// Full container creation & startup specification (combines `GenericImage` + `ContainerRequest` + `ImageExt`).
pub struct ContainerRequest {
    image: ImageReference = ImageReference{},
    container_name: ([]u8)? = null,
    hostname: ([]u8)? = null,
    entrypoint: ([]u8)? = null,
    user: ([]u8)? = null,
    working_dir: ([]u8)? = null,
    platform: ([]u8)? = null,
    network: ([]u8)? = null,
    network_mode: ([]u8)? = null,
    cmd: std.ArrayList([]u8) = std.ArrayList([]u8).empty,
    env_vars: std.ArrayList(StringKV) = std.ArrayList(StringKV).empty,
    labels: std.ArrayList(StringKV) = std.ArrayList(StringKV).empty,
    exposed_ports: std.ArrayList(ContainerPort) = std.ArrayList(ContainerPort).empty,
    mapped_ports: std.ArrayList(PortMapping) = std.ArrayList(PortMapping).empty,
    mounts: std.ArrayList(Mount) = std.ArrayList(Mount).empty,
    networks: std.ArrayList(NetworkAttachment) = std.ArrayList(NetworkAttachment).empty,
    extra_hosts: std.ArrayList(ExtraHost) = std.ArrayList(ExtraHost).empty,
    copy_to_sources: std.ArrayList(CopyToContainer) = std.ArrayList(CopyToContainer).empty,
    wait_for: std.ArrayList(WaitFor) = std.ArrayList(WaitFor).empty,
    cap_add: std.ArrayList([]u8) = std.ArrayList([]u8).empty,
    cap_drop: std.ArrayList([]u8) = std.ArrayList([]u8).empty,
    ulimits: std.ArrayList(Ulimit) = std.ArrayList(Ulimit).empty,
    healthcheck: Healthcheck? = null,
    cgroupns_mode: CgroupnsMode? = null,
    reuse: ReuseDirective = .Never,
    privileged: bool = false,
    readonly_rootfs: bool = false,
    shm_size: u64? = null,
    startup_timeout_ms: u64 = 60_000,

    pub static fn init(alloc: std.mem.Allocator, name: []const u8, tag: []const u8): ContainerRequest! {
        return ContainerRequest{
            image: ImageReference.fromNameAndTag(alloc, name, tag)?,
        };
    }

    pub static fn fromImageRef(alloc: std.mem.Allocator, full_ref: []const u8): ContainerRequest! {
        return ContainerRequest{
            image: ImageReference.parse(alloc, full_ref)?,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.image.deinit(alloc);
        if (s := _.container_name) alloc.free(s);
        if (s := _.hostname) alloc.free(s);
        if (s := _.entrypoint) alloc.free(s);
        if (s := _.user) alloc.free(s);
        if (s := _.working_dir) alloc.free(s);
        if (s := _.platform) alloc.free(s);
        if (s := _.network) alloc.free(s);
        if (s := _.network_mode) alloc.free(s);
        for (a of _.cmd.items) alloc.free(a);
        _.cmd.deinit(alloc);
        for (*kv of _.env_vars.items) kv.deinit(alloc);
        _.env_vars.deinit(alloc);
        for (*kv of _.labels.items) kv.deinit(alloc);
        _.labels.deinit(alloc);
        _.exposed_ports.deinit(alloc);
        _.mapped_ports.deinit(alloc);
        for (*m of _.mounts.items) m.deinit(alloc);
        _.mounts.deinit(alloc);
        for (*n of _.networks.items) n.deinit(alloc);
        _.networks.deinit(alloc);
        for (*h of _.extra_hosts.items) h.deinit(alloc);
        _.extra_hosts.deinit(alloc);
        for (*c of _.copy_to_sources.items) c.deinit(alloc);
        _.copy_to_sources.deinit(alloc);
        for (*w of _.wait_for.items) w.deinit(alloc);
        _.wait_for.deinit(alloc);
        for (c of _.cap_add.items) alloc.free(c);
        _.cap_add.deinit(alloc);
        for (c of _.cap_drop.items) alloc.free(c);
        _.cap_drop.deinit(alloc);
        for (*u of _.ulimits.items) u.deinit(alloc);
        _.ulimits.deinit(alloc);
        if (*hc := _.healthcheck) hc.deinit(alloc);
    }

    pub fn setTag(*_, alloc: std.mem.Allocator, tag: []const u8): !void {
        _.image.selection.deinit(alloc);
        _.image.selection = ImageSelection.fromTag(alloc, tag)?;
    }

    pub fn setContainerName(*_, alloc: std.mem.Allocator, name: []const u8): !void {
        if (old := _.container_name) alloc.free(old);
        _.container_name = alloc.dupe(u8, name)?;
    }

    pub fn setHostname(*_, alloc: std.mem.Allocator, hostname: []const u8): !void {
        if (old := _.hostname) alloc.free(old);
        _.hostname = alloc.dupe(u8, hostname)?;
    }

    pub fn setEntrypoint(*_, alloc: std.mem.Allocator, ep: []const u8): !void {
        if (old := _.entrypoint) alloc.free(old);
        _.entrypoint = alloc.dupe(u8, ep)?;
    }

    pub fn setUser(*_, alloc: std.mem.Allocator, user: []const u8): !void {
        if (old := _.user) alloc.free(old);
        _.user = alloc.dupe(u8, user)?;
    }

    pub fn setWorkingDir(*_, alloc: std.mem.Allocator, dir: []const u8): !void {
        if (old := _.working_dir) alloc.free(old);
        _.working_dir = alloc.dupe(u8, dir)?;
    }

    pub fn setPlatform(*_, alloc: std.mem.Allocator, plat: []const u8): !void {
        if (old := _.platform) alloc.free(old);
        _.platform = alloc.dupe(u8, plat)?;
    }

    pub fn setNetwork(*_, alloc: std.mem.Allocator, net: []const u8): !void {
        if (old := _.network) alloc.free(old);
        _.network = alloc.dupe(u8, net)?;
    }

    pub fn addCmdArg(*_, alloc: std.mem.Allocator, arg: []const u8): !void {
        _.cmd.append(alloc, alloc.dupe(u8, arg)?)?;
    }

    pub fn setCmd(*_, alloc: std.mem.Allocator, args: []const []const u8): !void {
        for (a of _.cmd.items) alloc.free(a);
        _.cmd.clearRetainingCapacity();
        for (a of args) _.cmd.append(alloc, alloc.dupe(u8, a)?)?;
    }

    pub fn addEnvVar(*_, alloc: std.mem.Allocator, key: []const u8, val: []const u8): !void {
        for (*kv of _.env_vars.items) {
            if (strEq(kv.key, key)) {
                alloc.free(kv.value);
                kv.value = alloc.dupe(u8, val)?;
                return;
            }
        }
        _.env_vars.append(alloc, StringKV.init(alloc, key, val)?)?;
    }

    pub fn getEnvVar(key: []const u8): ([]const u8)? {
        for (kv of _.env_vars.items) {
            if (strEq(kv.key, key)) return kv.value;
        }
        return null;
    }

    pub fn addLabel(*_, alloc: std.mem.Allocator, key: []const u8, val: []const u8): !void {
        for (*kv of _.labels.items) {
            if (strEq(kv.key, key)) {
                alloc.free(kv.value);
                kv.value = alloc.dupe(u8, val)?;
                return;
            }
        }
        _.labels.append(alloc, StringKV.init(alloc, key, val)?)?;
    }

    pub fn addExposedPort(*_, alloc: std.mem.Allocator, port: ContainerPort): !void {
        for (p of _.exposed_ports.items) {
            if (p.eql(port)) return;
        }
        _.exposed_ports.append(alloc, port)?;
    }

    pub fn addMappedPort(*_, alloc: std.mem.Allocator, mapping: PortMapping): !void {
        _.mapped_ports.append(alloc, mapping)?;
        _.addExposedPort(alloc, mapping.container_port)?;
    }

    pub fn addMount(*_, alloc: std.mem.Allocator, mount: Mount): !void {
        _.mounts.append(alloc, mount)?;
    }

    pub fn addWaitFor(*_, alloc: std.mem.Allocator, cond: WaitFor): !void {
        _.wait_for.append(alloc, cond)?;
    }

    pub fn addCopyTo(*_, alloc: std.mem.Allocator, copy_item: CopyToContainer): !void {
        _.copy_to_sources.append(alloc, copy_item)?;
    }

    pub fn addCapAdd(*_, alloc: std.mem.Allocator, cap: []const u8): !void {
        _.cap_add.append(alloc, alloc.dupe(u8, cap)?)?;
    }

    pub fn withPrivileged(*_, is_priv: bool): *ContainerRequest { _.privileged = is_priv; return _; }
    pub fn withShmSize(*_, bytes: u64): *ContainerRequest { _.shm_size = bytes; return _; }
    pub fn withReuse(*_, reuse: ReuseDirective): *ContainerRequest { _.reuse = reuse; return _; }
    pub fn withStartupTimeoutMs(*_, ms: u64): *ContainerRequest { _.startup_timeout_ms = ms; return _; }
    pub fn withCgroupnsMode(*_, mode: CgroupnsMode): *ContainerRequest { _.cgroupns_mode = mode; return _; }
    pub fn withHealthcheck(*_, hc: Healthcheck): *ContainerRequest { _.healthcheck = hc; return _; }
}
