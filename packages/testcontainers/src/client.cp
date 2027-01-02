// Docker Engine client abstraction, container registry, and REST payload builders (src/core/client.rs).

const std = @import("std");
import { strEq } from "cap:ascii";
import { OwnedBytes, ManagedVec } from "cap:col";
import { TcErr } from "./error.cp";
import { ContainerPort, Ports } from "./ports.cp";
import { HealthStatus } from "./healthcheck.cp";
import { LogStream, LogSource } from "./logs.cp";
import { ManagedNetwork } from "./network.cp";
import { TcConfig, DockerEndpoint } from "./env_config.cp";
import { ContainerRequest, ExecCommand, StringKV } from "./image.cp";
import { GenericBuildableImage } from "./buildable.cp";
import { WaitFor, HttpProbeResponse } from "./wait.cp";

fn dupeBytes(alloc: std.mem.Allocator, s: []const u8): ([]u8)! {
    let b = OwnedBytes.fromSlice(alloc, s)?;
    return b.toOwnedSlice();
}

fn freeBytes(alloc: std.mem.Allocator, s: []u8) {
    if (s.len == 0) return;
    let b = OwnedBytes{ alloc: alloc, buf: s, len: s.len, items: s };
    b.deinit();
}

pub const TC_LABEL_MANAGED: []const u8 = "org.testcontainers";
pub const TC_LABEL_SESSION_ID: []const u8 = "org.testcontainers.sessionId";
pub const TC_LABEL_REUSE_HASH: []const u8 = "org.testcontainers.reuse.hash";

/// Lifecycle status of a container managed by `DockerClient`.
pub enum ContainerStatus: u8 {
    Created,
    Running,
    Paused,
    Exited,
    Removed,

    pub fn asStr(): []const u8 {
        return switch (_) {
            .Created => "created",
            .Running => "running",
            .Paused => "paused",
            .Exited => "exited",
            .Removed => "removed",
        };
    }
}

/// Result of executing a command inside a running container (`docker exec`).
pub struct ExecResult {
    exit_code: i64 = 0,
    stdout_bytes: []u8 = [],
    stderr_bytes: []u8 = [],

    pub static fn init(alloc: std.mem.Allocator, exit_code: i64, stdout_b: []const u8, stderr_b: []const u8): ExecResult! {
        const out_dup = dupeBytes(alloc, stdout_b)?;
        errdefer freeBytes(alloc, out_dup);
        return ExecResult{
            exit_code: exit_code,
            stdout_bytes: out_dup,
            stderr_bytes: dupeBytes(alloc, stderr_b)?,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.stdout_bytes.len > 0) { freeBytes(alloc, _.stdout_bytes); _.stdout_bytes = []; }
        if (_.stderr_bytes.len > 0) { freeBytes(alloc, _.stderr_bytes); _.stderr_bytes = []; }
    }

    pub fn exitCode(): i64 { return _.exit_code; }
    pub fn stdout(): []const u8 { return _.stdout_bytes; }
    pub fn stderr(): []const u8 { return _.stderr_bytes; }
    pub fn isSuccess(): bool { return _.exit_code == 0; }
}

/// Internal runtime record for a container instance tracked by `DockerClient`.
pub struct ContainerRecord {
    id: []u8 = [],
    name: []u8 = [],
    image_ref: []u8 = [],
    status: ContainerStatus = .Created,
    health: HealthStatus = .None,
    exit_code: i64? = null,
    ports: Ports = Ports.init(),
    logs: LogStream = LogStream.init(),
    env_vars: ManagedVec<StringKV> = ManagedVec<StringKV>.init(std.heap.page_allocator),
    labels: ManagedVec<StringKV> = ManagedVec<StringKV>.init(std.heap.page_allocator),
    bridge_ip: []u8 = [],
    created_at_ms: i64 = 0,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.id.len > 0) { freeBytes(alloc, _.id); _.id = []; }
        if (_.name.len > 0) { freeBytes(alloc, _.name); _.name = []; }
        if (_.image_ref.len > 0) { freeBytes(alloc, _.image_ref); _.image_ref = []; }
        _.ports.deinit(alloc);
        _.logs.deinit(alloc);
        for (*kv of _.env_vars.items) kv.deinit(alloc);
        _.env_vars.deinit();
        for (*kv of _.labels.items) kv.deinit(alloc);
        _.labels.deinit();
        if (_.bridge_ip.len > 0) { freeBytes(alloc, _.bridge_ip); _.bridge_ip = []; }
    }

    pub fn getLabel(key: []const u8): ([]const u8)? {
        for (kv of _.labels.items) {
            if (strEq(kv.key, key)) return kv.value;
        }
        return null;
    }
}

/// Docker Engine client supporting deterministic local simulation and Docker
/// REST API JSON payload construction (src/core/client.rs).
pub struct DockerClient {
    config: TcConfig = TcConfig{},
    session_id: []u8 = [],
    containers: ManagedVec<ContainerRecord> = ManagedVec<ContainerRecord>.init(std.heap.page_allocator),
    networks: ManagedVec<ManagedNetwork> = ManagedVec<ManagedNetwork>.init(std.heap.page_allocator),
    pulled_images: ManagedVec<[]u8> = ManagedVec<[]u8>.init(std.heap.page_allocator),
    next_container_seq: u64 = 1,
    next_ephemeral_port: u16 = 32768,
    next_network_seq: u64 = 1,

    pub static fn init(alloc: std.mem.Allocator, config: TcConfig, session_id: []const u8): DockerClient! {
        return DockerClient{
            config: config,
            session_id: dupeBytes(alloc, session_id)?,
            containers: ManagedVec<ContainerRecord>.init(alloc),
            networks: ManagedVec<ManagedNetwork>.init(alloc),
            pulled_images: ManagedVec<[]u8>.init(alloc),
        };
    }

    pub static fn defaultClient(alloc: std.mem.Allocator): DockerClient! {
        let cfg = TcConfig.defaultConfig(alloc)?;
        errdefer cfg.deinit(alloc);
        return DockerClient.init(alloc, cfg, "tc-session-0001");
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.config.deinit(alloc);
        if (_.session_id.len > 0) { freeBytes(alloc, _.session_id); _.session_id = []; }
        for (*c of _.containers.items) c.deinit(alloc);
        _.containers.deinit();
        for (*n of _.networks.items) n.deinit(alloc);
        _.networks.deinit();
        for (img of _.pulled_images.items) freeBytes(alloc, img);
        _.pulled_images.deinit();
    }

    pub fn dockerHost(): []const u8 {
        return _.config.docker_host;
    }

    pub fn resolveHost(alloc: std.mem.Allocator): ([]u8)! {
        if (ho := _.config.host_override) {
            return dupeBytes(alloc, ho);
        }
        let ep = _.config.resolveEndpoint(alloc)?;
        defer ep.deinit(alloc);
        return dupeBytes(alloc, ep.defaultContainerHost());
    }

    pub fn pullImage(*_, alloc: std.mem.Allocator, image_ref: []const u8): !void {
        for (existing of _.pulled_images.items) {
            if (strEq(existing, image_ref)) return;
        }
        if (_.pulled_images.buf.len == 0) _.pulled_images.alloc = alloc;
        _.pulled_images.push(dupeBytes(alloc, image_ref)?)?;
    }

    pub fn hasImage(image_ref: []const u8): bool {
        for (existing of _.pulled_images.items) {
            if (strEq(existing, image_ref)) return true;
        }
        return false;
    }

    pub fn buildImage(*_, alloc: std.mem.Allocator, buildable: *GenericBuildableImage): ([]u8)! {
        const tar = buildable.context.collectTar(alloc)?;
        defer freeBytes(alloc, tar);
        const full_ref = buildable.descriptor.formatFull(alloc)?;
        errdefer freeBytes(alloc, full_ref);
        _.pullImage(alloc, full_ref)?;
        return full_ref;
    }

    /// Create a container from `req`, assigning a deterministic 12-hex ID,
    /// ephemeral host ports for exposed ports, and Testcontainers session labels.
    pub fn createContainer(*_, alloc: std.mem.Allocator, req: *ContainerRequest): ([]u8)! {
        const full_img = req.image.formatFull(alloc)?;
        errdefer freeBytes(alloc, full_img);
        _.pullImage(alloc, full_img)?;

        const seq = _.next_container_seq;
        _.next_container_seq += 1;
        let cid_buf = OwnedBytes.init(alloc);
        errdefer cid_buf.deinit();
        cid_buf.appendFmt("tc{x:0>10}", .{seq})?;
        const cid = cid_buf.toOwnedSlice()?;
        errdefer freeBytes(alloc, cid);

        let cname: []u8 = [];
        if (cn := req.container_name) {
            cname = dupeBytes(alloc, cn)?;
        } else {
            let cn_buf = OwnedBytes.init(alloc);
            errdefer cn_buf.deinit();
            cn_buf.appendFmt("tc_container_{d}", .{seq})?;
            cname = cn_buf.toOwnedSlice()?;
        }
        errdefer freeBytes(alloc, cname);

        let bip_buf = OwnedBytes.init(alloc);
        errdefer bip_buf.deinit();
        bip_buf.appendFmt("172.17.0.{d}", .{(seq % 250) + 2})?;
        const bip = bip_buf.toOwnedSlice()?;

        let rec = ContainerRecord{
            id: cid,
            name: cname,
            image_ref: full_img,
            status: .Created,
            health: if (req.healthcheck != null) .Starting else .None,
            env_vars: ManagedVec<StringKV>.init(alloc),
            labels: ManagedVec<StringKV>.init(alloc),
            bridge_ip: bip,
        };
        errdefer rec.deinit(alloc);

        for (kv of req.env_vars.items) rec.env_vars.push(kv.clone(alloc)?)?;
        for (kv of req.labels.items) rec.labels.push(kv.clone(alloc)?)?;
        rec.labels.push(StringKV.init(alloc, TC_LABEL_MANAGED, "true")?)?;
        rec.labels.push(StringKV.init(alloc, TC_LABEL_SESSION_ID, _.session_id)?)?;

        // Bind explicit mapped ports first
        for (mp of req.mapped_ports.items) {
            const hip = mp.host_ip orelse "0.0.0.0";
            rec.ports.addBinding(alloc, mp.container_port, hip, mp.host_port)?;
        }
        // Assign ephemeral host ports for exposed ports that have no explicit mapping
        for (ep of req.exposed_ports.items) {
            if (!rec.ports.hasPort(ep)) {
                const hp = _.next_ephemeral_port;
                _.next_ephemeral_port += 1;
                rec.ports.addBinding(alloc, ep, "0.0.0.0", hp)?;
            }
        }

        // Attach requested network
        if (net_name := req.network) {
            * = _.ensureNetwork(alloc, net_name)?;
            _.attachToNetwork(alloc, net_name, rec.id)?;
        }

        const ret_id = dupeBytes(alloc, rec.id)?;
        if (_.containers.buf.len == 0) _.containers.alloc = alloc;
        _.containers.push(rec)?;
        return ret_id;
    }

    pub fn findContainer(*_, id: []const u8): (*ContainerRecord)? {
        for (i of 0.._.containers.items.len) {
            if (strEq(_.containers.items[i].id, id)) return &_.containers.items[i];
        }
        return null;
    }

    pub fn startContainer(*_, id: []const u8): !void {
        const rec = _.findContainer(id) orelse return TcErr.ContainerNotFound;
        rec.status = .Running;
        if (rec.health == .Starting) rec.health = .Healthy;
    }

    pub fn stopContainer(*_, id: []const u8): !void {
        const rec = _.findContainer(id) orelse return TcErr.ContainerNotFound;
        rec.status = .Exited;
        if (rec.exit_code == null) rec.exit_code = 0;
    }

    pub fn pauseContainer(*_, id: []const u8): !void {
        const rec = _.findContainer(id) orelse return TcErr.ContainerNotFound;
        if (rec.status != .Running) return TcErr.ContainerNotRunning;
        rec.status = .Paused;
    }

    pub fn unpauseContainer(*_, id: []const u8): !void {
        const rec = _.findContainer(id) orelse return TcErr.ContainerNotFound;
        if (rec.status == .Paused) rec.status = .Running;
    }

    pub fn removeContainer(*_, alloc: std.mem.Allocator, id: []const u8): !void {
        for (i of 0.._.containers.items.len) {
            if (strEq(_.containers.items[i].id, id)) {
                for (*net of _.networks.items) {
                    * = net.detachContainer(alloc, id);
                }
                if (removed := _.containers.swapRemove(@intCast(i))) {
                    let r = removed;
                    r.deinit(alloc);
                }
                return;
            }
        }
        return TcErr.ContainerNotFound;
    }

    pub fn appendContainerStdout(*_, alloc: std.mem.Allocator, id: []const u8, line: []const u8): !void {
        const rec = _.findContainer(id) orelse return TcErr.ContainerNotFound;
        rec.logs.pushStdout(alloc, line)?;
    }

    pub fn appendContainerStderr(*_, alloc: std.mem.Allocator, id: []const u8, line: []const u8): !void {
        const rec = _.findContainer(id) orelse return TcErr.ContainerNotFound;
        rec.logs.pushStderr(alloc, line)?;
    }

    pub fn getPorts(*_, alloc: std.mem.Allocator, id: []const u8): Ports! {
        const rec = _.findContainer(id) orelse return TcErr.ContainerNotFound;
        return rec.ports.clone(alloc);
    }

    pub fn isRunning(*_, id: []const u8): bool! {
        const rec = _.findContainer(id) orelse return TcErr.ContainerNotFound;
        return rec.status == .Running;
    }

    pub fn exitCode(*_, id: []const u8): i64?! {
        const rec = _.findContainer(id) orelse return TcErr.ContainerNotFound;
        return rec.exit_code;
    }

    /// Evaluate a `WaitFor` readiness condition against a container's current state.
    pub fn checkWaitCondition(*_, id: []const u8, cond: WaitFor, http_probe: HttpProbeResponse?): bool! {
        const rec = _.findContainer(id) orelse return TcErr.ContainerNotFound;
        return switch (cond.kind) {
            .Nothing, .DurationMs => true,
            .Log => cond.log.isSatisfied(rec.logs),
            .Healthcheck => cond.health.isSatisfied(rec.health),
            .Exit => cond.exit_strat.isSatisfied(rec.exit_code),
            .Http => (http_probe != null && cond.http.matchesResponse(http_probe.?)),
        };
    }

    /// Execute a command inside a running container and return an `ExecResult`.
    pub fn execCommand(*_, alloc: std.mem.Allocator, id: []const u8, cmd: *ExecCommand): ExecResult! {
        const rec = _.findContainer(id) orelse return TcErr.ContainerNotFound;
        if (rec.status != .Running) return TcErr.ContainerNotRunning;
        let joined = OwnedBytes.init(alloc);
        defer joined.deinit();
        for (i of 0..cmd.cmd.items.len) {
            if (i > 0) joined.appendByte(' ')?;
            joined.appendSlice(cmd.cmd.items[i])?;
        }
        return ExecResult.init(alloc, 0, joined.asSlice(), "");
    }

    /// Ensure a named managed network exists, returning its ID.
    pub fn ensureNetwork(*_, alloc: std.mem.Allocator, name: []const u8): ([]const u8)! {
        for (net of _.networks.items) {
            if (strEq(net.name, name)) return net.id;
        }
        const seq = _.next_network_seq;
        _.next_network_seq += 1;
        let nid_buf = OwnedBytes.init(alloc);
        defer nid_buf.deinit();
        nid_buf.appendFmt("tcnet{x:0>8}", .{seq})?;
        const net = ManagedNetwork.init(alloc, nid_buf.asSlice(), name, "bridge", true)?;
        if (_.networks.buf.len == 0) _.networks.alloc = alloc;
        _.networks.push(net)?;
        return _.networks.items[_.networks.items.len - 1].id;
    }

    pub fn attachToNetwork(*_, alloc: std.mem.Allocator, net_name: []const u8, container_id: []const u8): !void {
        for (*net of _.networks.items) {
            if (strEq(net.name, net_name)) {
                net.attachContainer(alloc, container_id)?;
                return;
            }
        }
        return TcErr.NetworkError;
    }

    pub fn containerCount(): usize { return _.containers.items.len; }
    pub fn networkCount(): usize { return _.networks.items.len; }

    /// Build the Docker Engine `POST /containers/create` JSON request body.
    pub static fn buildCreatePayloadJson(alloc: std.mem.Allocator, req: *ContainerRequest): ([]u8)! {
        let buf = OwnedBytes.init(alloc);
        errdefer buf.deinit();
        const img = req.image.formatFull(alloc)?;
        defer freeBytes(alloc, img);

        buf.appendFmt("{{\"Image\":\"{s}\"", .{img})?;

        if (req.env_vars.items.len > 0) {
            buf.appendSlice(",\"Env\":[")?;
            for (i of 0..req.env_vars.items.len) {
                if (i > 0) buf.appendByte(',')?;
                const kv = req.env_vars.items[i];
                buf.appendFmt("\"{s}={s}\"", .{ kv.key, kv.value })?;
            }
            buf.appendByte(']')?;
        }
        if (req.cmd.items.len > 0) {
            buf.appendSlice(",\"Cmd\":[")?;
            for (i of 0..req.cmd.items.len) {
                if (i > 0) buf.appendByte(',')?;
                buf.appendFmt("\"{s}\"", .{req.cmd.items[i]})?;
            }
            buf.appendByte(']')?;
        }
        buf.appendByte('}')?;
        return buf.toOwnedSlice();
    }
}
