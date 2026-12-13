// Docker Compose orchestration options, stack model, and command builder (src/compose/*.rs).

const std = @import("std");
import { strEq } from "cap:ascii";
import { TcErr } from "./error.cp";
import { StringKV, ContainerRequest } from "./image.cp";
import { ContainerPort } from "./ports.cp";
import { DockerClient } from "./client.cp";
import { Container, Watchdog } from "./container.cp";

/// Execution mode for Docker Compose (local `docker compose` CLI vs containerised `docker:cli`).
pub enum ComposeMode: u8 {
    Local,
    Containerised,
    Auto,
}

/// Options for local `docker compose` execution (src/compose/mod.rs `LocalComposeOptions`).
pub struct LocalComposeOptions {
    compose_files: std.ArrayList([]u8) = std.ArrayList([]u8).empty,
    project_name: ([]u8)? = null,
    env_vars: std.ArrayList(StringKV) = std.ArrayList(StringKV).empty,
    profiles: std.ArrayList([]u8) = std.ArrayList([]u8).empty,
    build: bool = false,
    pull: bool = false,
    remove_volumes: bool = true,
    wait_timeout_secs: u64 = 60,

    pub static fn init(): LocalComposeOptions {
        return LocalComposeOptions{};
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        for (f of _.compose_files.items) alloc.free(f);
        _.compose_files.deinit(alloc);
        if (p := _.project_name) alloc.free(p);
        for (*kv of _.env_vars.items) kv.deinit(alloc);
        _.env_vars.deinit(alloc);
        for (pr of _.profiles.items) alloc.free(pr);
        _.profiles.deinit(alloc);
    }

    pub fn addFile(*_, alloc: std.mem.Allocator, path: []const u8): !void {
        _.compose_files.append(alloc, alloc.dupe(u8, path)?)?;
    }

    pub fn setProjectName(*_, alloc: std.mem.Allocator, name: []const u8): !void {
        if (old := _.project_name) alloc.free(old);
        _.project_name = alloc.dupe(u8, name)?;
    }

    pub fn addEnvVar(*_, alloc: std.mem.Allocator, key: []const u8, val: []const u8): !void {
        _.env_vars.append(alloc, StringKV.init(alloc, key, val)?)?;
    }

    pub fn addProfile(*_, alloc: std.mem.Allocator, profile: []const u8): !void {
        _.profiles.append(alloc, alloc.dupe(u8, profile)?)?;
    }

    pub fn withBuild(*_, enabled: bool): *LocalComposeOptions { _.build = enabled; return _; }
    pub fn withPull(*_, enabled: bool): *LocalComposeOptions { _.pull = enabled; return _; }
    pub fn withRemoveVolumes(*_, enabled: bool): *LocalComposeOptions { _.remove_volumes = enabled; return _; }
    pub fn withWaitTimeoutSecs(*_, secs: u64): *LocalComposeOptions { _.wait_timeout_secs = secs; return _; }

    /// Build the `docker compose ... up -d` CLI argv list.
    pub fn buildUpArgs(alloc: std.mem.Allocator): std.ArrayList([]u8)! {
        if (_.compose_files.items.len == 0) return TcErr.ComposeFailed;
        let args: std.ArrayList([]u8) = std.ArrayList([]u8).empty;
        errdefer {
            for (a of args.items) alloc.free(a);
            args.deinit(alloc);
        }
        args.append(alloc, alloc.dupe(u8, "docker")?)?;
        args.append(alloc, alloc.dupe(u8, "compose")?)?;
        if (pn := _.project_name) {
            args.append(alloc, alloc.dupe(u8, "-p")?)?;
            args.append(alloc, alloc.dupe(u8, pn)?)?;
        }
        for (f of _.compose_files.items) {
            args.append(alloc, alloc.dupe(u8, "-f")?)?;
            args.append(alloc, alloc.dupe(u8, f)?)?;
        }
        for (pr of _.profiles.items) {
            args.append(alloc, alloc.dupe(u8, "--profile")?)?;
            args.append(alloc, alloc.dupe(u8, pr)?)?;
        }
        args.append(alloc, alloc.dupe(u8, "up")?)?;
        args.append(alloc, alloc.dupe(u8, "-d")?)?;
        if (_.build) args.append(alloc, alloc.dupe(u8, "--build")?)?;
        if (_.pull) {
            args.append(alloc, alloc.dupe(u8, "--pull")?)?;
            args.append(alloc, alloc.dupe(u8, "always")?)?;
        }
        return args;
    }

    /// Build the `docker compose ... down` CLI argv list.
    pub fn buildDownArgs(alloc: std.mem.Allocator): std.ArrayList([]u8)! {
        let args: std.ArrayList([]u8) = std.ArrayList([]u8).empty;
        errdefer {
            for (a of args.items) alloc.free(a);
            args.deinit(alloc);
        }
        args.append(alloc, alloc.dupe(u8, "docker")?)?;
        args.append(alloc, alloc.dupe(u8, "compose")?)?;
        if (pn := _.project_name) {
            args.append(alloc, alloc.dupe(u8, "-p")?)?;
            args.append(alloc, alloc.dupe(u8, pn)?)?;
        }
        for (f of _.compose_files.items) {
            args.append(alloc, alloc.dupe(u8, "-f")?)?;
            args.append(alloc, alloc.dupe(u8, f)?)?;
        }
        args.append(alloc, alloc.dupe(u8, "down")?)?;
        if (_.remove_volumes) args.append(alloc, alloc.dupe(u8, "-v")?)?;
        return args;
    }
}

/// Service entry inside a running `ComposeStack`.
pub struct ComposeServiceEntry {
    service_name: []u8 = [],
    container_id: []u8 = [],

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.service_name.len > 0) { alloc.free(_.service_name); _.service_name = []; }
        if (_.container_id.len > 0) { alloc.free(_.container_id); _.container_id = []; }
    }
}

/// Running Docker Compose project stack tracking per-service containers.
pub struct ComposeStack {
    project_name: []u8 = [],
    mode: ComposeMode = .Local,
    services: std.ArrayList(ComposeServiceEntry) = std.ArrayList(ComposeServiceEntry).empty,
    client: *DockerClient,
    is_down: bool = false,

    pub static fn init(alloc: std.mem.Allocator, project_name: []const u8, mode: ComposeMode, client: *DockerClient): ComposeStack! {
        return ComposeStack{
            project_name: alloc.dupe(u8, project_name)?,
            mode: mode,
            client: client,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (!_.is_down) {
            _.down(alloc);
        }
        if (_.project_name.len > 0) { alloc.free(_.project_name); _.project_name = []; }
        for (*s of _.services.items) s.deinit(alloc);
        _.services.deinit(alloc);
    }

    pub fn startService(*_, alloc: std.mem.Allocator, service_name: []const u8, req: *ContainerRequest): ([]const u8)! {
        req.addLabel(alloc, "com.docker.compose.project", _.project_name)?;
        req.addLabel(alloc, "com.docker.compose.service", service_name)?;
        const cid = _.client.createContainer(alloc, req)?;
        errdefer alloc.free(cid);
        _.client.startContainer(cid)?;
        const sn = alloc.dupe(u8, service_name)?;
        errdefer alloc.free(sn);
        _.services.append(alloc, ComposeServiceEntry{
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
