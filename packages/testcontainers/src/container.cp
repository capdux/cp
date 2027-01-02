// Container handles (RawContainer, Container, ContainerAsync), runners, and Watchdog (src/core/containers/*, runners/*, watchdog.rs).

const std = @import("std");
import { strEq } from "cap:ascii";
import { OwnedBytes, ManagedVec } from "cap:col";
import { TcErr } from "./error.cp";
import { ContainerPort, Ports } from "./ports.cp";
import { LogSource } from "./logs.cp";
import { ContainerRequest, ExecCommand, ReuseDirective } from "./image.cp";
import { DockerClient, ExecResult, TC_LABEL_SESSION_ID } from "./client.cp";
import { ContainerDropCommand } from "./env_config.cp";

fn dupeBytes(alloc: std.mem.Allocator, s: []const u8): ([]u8)! {
    let b = OwnedBytes.fromSlice(alloc, s)?;
    return b.toOwnedSlice();
}

fn freeBytes(alloc: std.mem.Allocator, s: []u8) {
    if (s.len == 0) return;
    let b = OwnedBytes{ alloc: alloc, buf: s, len: s.len, items: s };
    b.deinit();
}

/// Low-level handle to a running or stopped container (src/core/containers/async_container/raw.rs).
pub struct RawContainer {
    id: []u8 = [],
    image_ref: []u8 = [],
    client: *DockerClient,
    dropped: bool = false,
    keep_on_drop: bool = false,

    pub static fn init(alloc: std.mem.Allocator, id: []const u8, image_ref: []const u8, client: *DockerClient, keep: bool): RawContainer! {
        const id_dup = dupeBytes(alloc, id)?;
        errdefer freeBytes(alloc, id_dup);
        return RawContainer{
            id: id_dup,
            image_ref: dupeBytes(alloc, image_ref)?,
            client: client,
            dropped: false,
            keep_on_drop: keep,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (!_.dropped && !_.keep_on_drop) {
            _.client.stopContainer(_.id) catch {};
            _.client.removeContainer(alloc, _.id) catch {};
            _.dropped = true;
        }
        if (_.id.len > 0) { freeBytes(alloc, _.id); _.id = []; }
        if (_.image_ref.len > 0) { freeBytes(alloc, _.image_ref); _.image_ref = []; }
    }

    pub fn containerId(): []const u8 { return _.id; }
    pub fn imageName(): []const u8 { return _.image_ref; }

    pub fn ports(alloc: std.mem.Allocator): Ports! {
        return _.client.getPorts(alloc, _.id);
    }

    pub fn getHostPortIpv4(alloc: std.mem.Allocator, internal_port: ContainerPort): u16! {
        let p = _.client.getPorts(alloc, _.id)?;
        defer p.deinit(alloc);
        return p.mapToHostPortIpv4(internal_port) orelse TcErr.PortNotExposed;
    }

    pub fn getHostPortIpv6(alloc: std.mem.Allocator, internal_port: ContainerPort): u16! {
        let p = _.client.getPorts(alloc, _.id)?;
        defer p.deinit(alloc);
        return p.mapToHostPortIpv6(internal_port) orelse TcErr.PortNotExposed;
    }

    pub fn getHost(alloc: std.mem.Allocator): ([]u8)! {
        return _.client.resolveHost(alloc);
    }

    pub fn getBridgeIpAddress(alloc: std.mem.Allocator): ([]u8)! {
        const rec = _.client.findContainer(_.id) orelse return TcErr.ContainerNotFound;
        return dupeBytes(alloc, rec.bridge_ip);
    }

    pub fn isRunning(): bool! {
        return _.client.isRunning(_.id);
    }

    pub fn exitCode(): i64?! {
        return _.client.exitCode(_.id);
    }

    pub fn start(): !void {
        return _.client.startContainer(_.id);
    }

    pub fn stop(): !void {
        return _.client.stopContainer(_.id);
    }

    pub fn pause(): !void {
        return _.client.pauseContainer(_.id);
    }

    pub fn unpause(): !void {
        return _.client.unpauseContainer(_.id);
    }

    pub fn rm(*_, alloc: std.mem.Allocator): !void {
        _.client.removeContainer(alloc, _.id)?;
        _.dropped = true;
    }

    pub fn stdoutToVec(alloc: std.mem.Allocator): ([]u8)! {
        const rec = _.client.findContainer(_.id) orelse return TcErr.ContainerNotFound;
        return rec.logs.collectBytes(alloc, .StdOut);
    }

    pub fn stderrToVec(alloc: std.mem.Allocator): ([]u8)! {
        const rec = _.client.findContainer(_.id) orelse return TcErr.ContainerNotFound;
        return rec.logs.collectBytes(alloc, .StdErr);
    }

    pub fn exec(alloc: std.mem.Allocator, cmd: *ExecCommand): ExecResult! {
        return _.client.execCommand(alloc, _.id, cmd);
    }
}

/// High-level synchronous container handle (src/core/containers/sync_container.rs `Container`).
pub struct Container {
    raw: RawContainer,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.raw.deinit(alloc);
    }

    pub fn id(): []const u8 { return _.raw.containerId(); }
    pub fn imageRef(): []const u8 { return _.raw.imageName(); }
    pub fn getHost(alloc: std.mem.Allocator): ([]u8)! { return _.raw.getHost(alloc); }
    pub fn getHostPortIpv4(alloc: std.mem.Allocator, port: ContainerPort): u16! { return _.raw.getHostPortIpv4(alloc, port); }
    pub fn getHostPortIpv6(alloc: std.mem.Allocator, port: ContainerPort): u16! { return _.raw.getHostPortIpv6(alloc, port); }
    pub fn getBridgeIpAddress(alloc: std.mem.Allocator): ([]u8)! { return _.raw.getBridgeIpAddress(alloc); }
    pub fn isRunning(): bool! { return _.raw.isRunning(); }
    pub fn exitCode(): i64?! { return _.raw.exitCode(); }
    pub fn start(): !void { return _.raw.start(); }
    pub fn stop(): !void { return _.raw.stop(); }
    pub fn pause(): !void { return _.raw.pause(); }
    pub fn unpause(): !void { return _.raw.unpause(); }
    pub fn rm(*_, alloc: std.mem.Allocator): !void { return _.raw.rm(alloc); }
    pub fn stdoutToVec(alloc: std.mem.Allocator): ([]u8)! { return _.raw.stdoutToVec(alloc); }
    pub fn stderrToVec(alloc: std.mem.Allocator): ([]u8)! { return _.raw.stderrToVec(alloc); }
    pub fn exec(alloc: std.mem.Allocator, cmd: *ExecCommand): ExecResult! { return _.raw.exec(alloc, cmd); }

    /// Format `"host:port"` endpoint string for a mapped container port.
    pub fn getEndpoint(alloc: std.mem.Allocator, port: ContainerPort): ([]u8)! {
        const host = _.getHost(alloc)?;
        defer freeBytes(alloc, host);
        const hp = _.getHostPortIpv4(alloc, port)?;
        let out = OwnedBytes.init(alloc);
        errdefer out.deinit();
        out.appendFmt("{s}:{d}", .{ host, hp })?;
        return out.toOwnedSlice();
    }
}

/// High-level asynchronous container handle (src/core/containers/async_container.rs `ContainerAsync`).
pub struct ContainerAsync {
    raw: RawContainer,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.raw.deinit(alloc);
    }

    pub fn id(): []const u8 { return _.raw.containerId(); }
    pub fn imageRef(): []const u8 { return _.raw.imageName(); }
    pub fn getHost(alloc: std.mem.Allocator): ([]u8)! { return _.raw.getHost(alloc); }
    pub fn getHostPortIpv4(alloc: std.mem.Allocator, port: ContainerPort): u16! { return _.raw.getHostPortIpv4(alloc, port); }
    pub fn getBridgeIpAddress(alloc: std.mem.Allocator): ([]u8)! { return _.raw.getBridgeIpAddress(alloc); }
    pub fn isRunning(): bool! { return _.raw.isRunning(); }
    pub fn start(): !void { return _.raw.start(); }
    pub fn stop(): !void { return _.raw.stop(); }
    pub fn rm(*_, alloc: std.mem.Allocator): !void { return _.raw.rm(alloc); }
    pub fn exec(alloc: std.mem.Allocator, cmd: *ExecCommand): ExecResult! { return _.raw.exec(alloc, cmd); }
}

/// Container lifecycle runner (src/runners/sync_runner.rs & async_runner.rs).
pub struct ContainerRunner {
    client: *DockerClient,
    watchdog: *Watchdog,

    pub static fn init(client: *DockerClient, watchdog: *Watchdog): ContainerRunner {
        return ContainerRunner{ client: client, watchdog: watchdog };
    }

    /// Pull image, create container, start it, and register it with the watchdog.
    pub fn startSync(*_, alloc: std.mem.Allocator, req: *ContainerRequest): Container! {
        const cid = _.client.createContainer(alloc, req)?;
        defer freeBytes(alloc, cid);
        _.client.startContainer(cid)?;
        const keep = req.reuse != .Never || _.client.config.command == .Keep;
        if (!keep) {
            _.watchdog.register(alloc, cid)?;
        }
        const img_ref = req.image.formatFull(alloc)?;
        defer freeBytes(alloc, img_ref);
        return Container{
            raw: RawContainer.init(alloc, cid, img_ref, _.client, keep)?,
        };
    }

    /// Start container returning an async handle (`ContainerAsync`).
    pub fn startAsync(*_, alloc: std.mem.Allocator, req: *ContainerRequest): ContainerAsync! {
        const cid = _.client.createContainer(alloc, req)?;
        defer freeBytes(alloc, cid);
        _.client.startContainer(cid)?;
        const keep = req.reuse != .Never || _.client.config.command == .Keep;
        if (!keep) {
            _.watchdog.register(alloc, cid)?;
        }
        const img_ref = req.image.formatFull(alloc)?;
        defer freeBytes(alloc, img_ref);
        return ContainerAsync{
            raw: RawContainer.init(alloc, cid, img_ref, _.client, keep)?,
        };
    }
}

/// Container cleanup watchdog (src/watchdog.rs).
/// Tracks container IDs started in the current test session and guarantees
/// deterministic stop+remove cleanup on process/session shutdown.
pub struct Watchdog {
    tracked_ids: ManagedVec<[]u8> = ManagedVec<[]u8>.init(std.heap.page_allocator),
    cleaned_count: u64 = 0,

    pub static fn init(): Watchdog {
        return Watchdog{};
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        for (id of _.tracked_ids.items) freeBytes(alloc, id);
        _.tracked_ids.deinit();
    }

    pub fn register(*_, alloc: std.mem.Allocator, container_id: []const u8): !void {
        for (existing of _.tracked_ids.items) {
            if (strEq(existing, container_id)) return;
        }
        if (_.tracked_ids.buf.len == 0) _.tracked_ids.alloc = alloc;
        _.tracked_ids.push(dupeBytes(alloc, container_id)?)?;
    }

    pub fn unregister(*_, alloc: std.mem.Allocator, container_id: []const u8): bool {
        for (i of 0.._.tracked_ids.items.len) {
            if (strEq(_.tracked_ids.items[i], container_id)) {
                if (removed := _.tracked_ids.swapRemove(i)) {
                    freeBytes(alloc, removed);
                }
                return true;
            }
        }
        return false;
    }

    pub fn trackedCount(): usize {
        return _.tracked_ids.items.len;
    }

    /// Stop and remove all tracked containers that still exist in `client`.
    pub fn cleanupAll(*_, alloc: std.mem.Allocator, client: *DockerClient): usize {
        let removed: usize = 0;
        for (cid of _.tracked_ids.items) {
            if (client.findContainer(cid) != null) {
                client.stopContainer(cid) catch {};
                client.removeContainer(alloc, cid) catch {};
                removed += 1;
            }
            freeBytes(alloc, cid);
        }
        _.tracked_ids.clearRetainingCapacity();
        _.cleaned_count += removed;
        return removed;
    }

    /// Cleanup all containers matching a specific `org.testcontainers.sessionId` label.
    pub fn cleanupBySession(*_, alloc: std.mem.Allocator, client: *DockerClient, session_id: []const u8): usize! {
        let to_remove = ManagedVec<[]u8>.init(alloc);
        defer {
            for (cid of to_remove.items) freeBytes(alloc, cid);
            to_remove.deinit();
        }
        for (c of client.containers.items) {
            if (sid := c.getLabel(TC_LABEL_SESSION_ID)) {
                if (strEq(sid, session_id)) {
                    to_remove.push(dupeBytes(alloc, c.id)?)?;
                }
            }
        }
        let count: usize = 0;
        for (cid of to_remove.items) {
            client.stopContainer(cid) catch {};
            client.removeContainer(alloc, cid) catch {};
            count += 1;
        }
        _.cleaned_count += count;
        return count;
    }
}
