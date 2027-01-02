// Docker Compose orchestration options, stack model, and command builder (src/compose/*.rs).

const std = @import("std");
import { strEq } from "cap:ascii";
import { OwnedBytes, ManagedVec } from "cap:col";
import { TcErr } from "./error.cp";
import { StringKV, ContainerRequest } from "./image.cp";
import { ContainerPort } from "./ports.cp";
import { DockerClient } from "./client.cp";
import { Container, Watchdog } from "./container.cp";

fn dupeBytes(alloc: std.mem.Allocator, s: []const u8): ([]u8)! {
    let b = OwnedBytes.fromSlice(alloc, s)?;
    return b.toOwnedSlice();
}

fn freeBytes(alloc: std.mem.Allocator, s: []u8) {
    if (s.len == 0) return;
    let b = OwnedBytes{ alloc: alloc, buf: s, len: s.len, items: s };
    b.deinit();
}

/// Execution mode for Docker Compose (local `docker compose` CLI vs containerised `docker:cli`).
pub enum ComposeMode: u8 {
    Local,
    Containerised,
    Auto,
}

/// Options for local `docker compose` execution (src/compose/mod.rs `LocalComposeOptions`).
pub struct LocalComposeOptions {
    compose_files: ManagedVec<[]u8> = ManagedVec<[]u8>.init(std.heap.page_allocator),
    project_name: ([]u8)? = null,
    env_vars: ManagedVec<StringKV> = ManagedVec<StringKV>.init(std.heap.page_allocator),
    profiles: ManagedVec<[]u8> = ManagedVec<[]u8>.init(std.heap.page_allocator),
    build: bool = false,
    pull: bool = false,
    remove_volumes: bool = true,
    wait_timeout_secs: u64 = 60,

    pub static fn init(): LocalComposeOptions {
        return LocalComposeOptions{};
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        for (f of _.compose_files.items) freeBytes(alloc, f);
        _.compose_files.deinit();
        if (p := _.project_name) freeBytes(alloc, p);
        for (*kv of _.env_vars.items) kv.deinit(alloc);
        _.env_vars.deinit();
        for (pr of _.profiles.items) freeBytes(alloc, pr);
        _.profiles.deinit();
    }

    pub fn addFile(*_, alloc: std.mem.Allocator, path: []const u8): !void {
        if (_.compose_files.buf.len == 0) _.compose_files.alloc = alloc;
        _.compose_files.push(dupeBytes(alloc, path)?)?;
    }

    pub fn setProjectName(*_, alloc: std.mem.Allocator, name: []const u8): !void {
        if (old := _.project_name) freeBytes(alloc, old);
        _.project_name = dupeBytes(alloc, name)?;
    }

    pub fn addEnvVar(*_, alloc: std.mem.Allocator, key: []const u8, val: []const u8): !void {
        if (_.env_vars.buf.len == 0) _.env_vars.alloc = alloc;
        _.env_vars.push(StringKV.init(alloc, key, val)?)?;
    }

    pub fn addProfile(*_, alloc: std.mem.Allocator, profile: []const u8): !void {
        if (_.profiles.buf.len == 0) _.profiles.alloc = alloc;
        _.profiles.push(dupeBytes(alloc, profile)?)?;
    }

    pub fn withBuild(*_, enabled: bool): *LocalComposeOptions { _.build = enabled; return _; }
    pub fn withPull(*_, enabled: bool): *LocalComposeOptions { _.pull = enabled; return _; }
    pub fn withRemoveVolumes(*_, enabled: bool): *LocalComposeOptions { _.remove_volumes = enabled; return _; }
    pub fn withWaitTimeoutSecs(*_, secs: u64): *LocalComposeOptions { _.wait_timeout_secs = secs; return _; }

    /// Build the `docker compose ... up -d` CLI argv list.
    pub fn buildUpArgs(alloc: std.mem.Allocator): ManagedVec<[]u8>! {
        if (_.compose_files.items.len == 0) return TcErr.ComposeFailed;
        let args = ManagedVec<[]u8>.init(alloc);
        errdefer {
            for (a of args.items) freeBytes(alloc, a);
            args.deinit();
        }
        args.push(dupeBytes(alloc, "docker")?)?;
        args.push(dupeBytes(alloc, "compose")?)?;
        if (pn := _.project_name) {
            args.push(dupeBytes(alloc, "-p")?)?;
            args.push(dupeBytes(alloc, pn)?)?;
        }
        for (f of _.compose_files.items) {
            args.push(dupeBytes(alloc, "-f")?)?;
            args.push(dupeBytes(alloc, f)?)?;
        }
        for (pr of _.profiles.items) {
            args.push(dupeBytes(alloc, "--profile")?)?;
            args.push(dupeBytes(alloc, pr)?)?;
        }
        args.push(dupeBytes(alloc, "up")?)?;
        args.push(dupeBytes(alloc, "-d")?)?;
        if (_.build) args.push(dupeBytes(alloc, "--build")?)?;
        if (_.pull) {
            args.push(dupeBytes(alloc, "--pull")?)?;
            args.push(dupeBytes(alloc, "always")?)?;
        }
        return args;
    }

    /// Build the `docker compose ... down` CLI argv list.
    pub fn buildDownArgs(alloc: std.mem.Allocator): ManagedVec<[]u8>! {
        let args = ManagedVec<[]u8>.init(alloc);
        errdefer {
            for (a of args.items) freeBytes(alloc, a);
            args.deinit();
        }
        args.push(dupeBytes(alloc, "docker")?)?;
        args.push(dupeBytes(alloc, "compose")?)?;
        if (pn := _.project_name) {
            args.push(dupeBytes(alloc, "-p")?)?;
            args.push(dupeBytes(alloc, pn)?)?;
        }
        for (f of _.compose_files.items) {
            args.push(dupeBytes(alloc, "-f")?)?;
            args.push(dupeBytes(alloc, f)?)?;
        }
        args.push(dupeBytes(alloc, "down")?)?;
        if (_.remove_volumes) args.push(dupeBytes(alloc, "-v")?)?;
        return args;
    }
}

/// Service entry inside a running `ComposeStack`.
pub struct ComposeServiceEntry {
    service_name: []u8 = [],
    container_id: []u8 = [],

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.service_name.len > 0) { freeBytes(alloc, _.service_name); _.service_name = []; }
        if (_.container_id.len > 0) { freeBytes(alloc, _.container_id); _.container_id = []; }
    }
}

/// Running Docker Compose project stack tracking per-service containers.
pub struct ComposeStack {
    project_name: []u8 = [],
    mode: ComposeMode = .Local,
    services: ManagedVec<ComposeServiceEntry> = ManagedVec<ComposeServiceEntry>.init(std.heap.page_allocator),
    client: *DockerClient,
    is_down: bool = false,

    pub static fn init(alloc: std.mem.Allocator, project_name: []const u8, mode: ComposeMode, client: *DockerClient): ComposeStack! {
        return ComposeStack{
            project_name: dupeBytes(alloc, project_name)?,
            mode: mode,
            services: ManagedVec<ComposeServiceEntry>.init(alloc),
            client: client,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (!_.is_down) {
            _.down(alloc);
        }
        if (_.project_name.len > 0) { freeBytes(alloc, _.project_name); _.project_name = []; }
        for (*s of _.services.items) s.deinit(alloc);
        _.services.deinit();
    }

    pub fn startService(*_, alloc: std.mem.Allocator, service_name: []const u8, req: *ContainerRequest): ([]const u8)! {
        req.addLabel(alloc, "com.docker.compose.project", _.project_name)?;
        req.addLabel(alloc, "com.docker.compose.service", service_name)?;
        const cid = _.client.createContainer(alloc, req)?;
        errdefer freeBytes(alloc, cid);
        _.client.startContainer(cid)?;
        const sn = dupeBytes(alloc, service_name)?;
        errdefer freeBytes(alloc, sn);
        if (_.services.buf.len == 0) _.services.alloc = alloc;
        _.services.push(ComposeServiceEntry{
            service_name: sn,
            container_id: cid,
        })?;
        return _.services.items[_.services.items.len - 1].container_id;
    }

    pub fn serviceContainerId(service_name: []const u8): ([]const u8)? {
        for (s of _.services.items) {
            if (strEq(s.service_name, service_name)) return s.container_id;
        }
        return null;
    }

    pub fn serviceHostPort(alloc: std.mem.Allocator, service_name: []const u8, port: ContainerPort): u16! {
        const cid = _.serviceContainerId(service_name) orelse return TcErr.ContainerNotFound;
        let ports = _.client.getPorts(alloc, cid)?;
        defer ports.deinit(alloc);
        return ports.mapToHostPortIpv4(port) orelse TcErr.PortNotExposed;
    }

    pub fn serviceCount(): usize {
        return _.services.items.len;
    }

    pub fn down(*_, alloc: std.mem.Allocator) {
        for (s of _.services.items) {
            _.client.stopContainer(s.container_id) catch {};
            _.client.removeContainer(alloc, s.container_id) catch {};
        }
        _.is_down = true;
    }
}
