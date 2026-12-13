// Docker CLI command argument builders for run, build, exec, network, and volume operations.

const std = @import("std");
import { ContainerRequest, ExecCommand } from "./image.cp";
import { BuildImageOptions } from "./buildable.cp";
import { NetworkCreateOptions } from "./network.cp";

/// Helper container holding an owned argv list (`[]u8` elements) with shell formatting.
pub struct DockerCliCommand {
    args: std.ArrayList([]u8) = std.ArrayList([]u8).empty,

    pub static fn init(): DockerCliCommand { return DockerCliCommand{}; }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        for (a of _.args.items) alloc.free(a);
        _.args.deinit(alloc);
    }

    pub fn push(*_, alloc: std.mem.Allocator, arg: []const u8): !void {
        _.args.append(alloc, alloc.dupe(u8, arg)?)?;
    }

    pub fn pushFlag(*_, alloc: std.mem.Allocator, flag: []const u8, val: []const u8): !void {
        _.push(alloc, flag)?;
        _.push(alloc, val)?;
    }

    pub fn len(): usize { return _.args.items.len; }

    /// Format as a single POSIX shell command string with safe single-quoting where needed.
    pub fn formatShellString(alloc: std.mem.Allocator): ([]u8)! {
        let out: std.ArrayList(u8) = std.ArrayList(u8).empty;
        errdefer out.deinit(alloc);
        for (i of 0.._.args.items.len) {
            if (i > 0) out.append(alloc, ' ')?;
            const arg = _.args.items[i];
            if (needsShellQuote(arg)) {
                out.append(alloc, '\'')?;
                for (c of arg) {
                    if (c == '\'') {
                        out.appendSlice(alloc, "'\\''")?;
                    } else {
                        out.append(alloc, c)?;
                    }
                }
                out.append(alloc, '\'')?;
            } else {
                out.appendSlice(alloc, arg)?;
            }
        }
        return out.toOwnedSlice(alloc);
    }
}

/// Constructs exact `docker run`, `docker build`, `docker exec`, and `docker network create`
/// CLI commands from `testcontainers` request structs.
pub struct DockerCliBuilder {
    /// Translate a `ContainerRequest` into an equivalent `docker run -d ...` CLI command.
    pub static fn buildRunCommand(alloc: std.mem.Allocator, req: *ContainerRequest): DockerCliCommand! {
        let cmd = DockerCliCommand.init();
        errdefer cmd.deinit(alloc);

        cmd.push(alloc, "docker")?;
        cmd.push(alloc, "run")?;
        cmd.push(alloc, "-d")?;

        if (name := req.container_name) cmd.pushFlag(alloc, "--name", name)?;
        if (hn := req.hostname) cmd.pushFlag(alloc, "--hostname", hn)?;
        if (ep := req.entrypoint) cmd.pushFlag(alloc, "--entrypoint", ep)?;
        if (usr := req.user) cmd.pushFlag(alloc, "--user", usr)?;
        if (wd := req.working_dir) cmd.pushFlag(alloc, "--workdir", wd)?;
        if (plat := req.platform) cmd.pushFlag(alloc, "--platform", plat)?;
        if (net := req.network) cmd.pushFlag(alloc, "--network", net)?;
        if (req.privileged) cmd.push(alloc, "--privileged")?;
        if (req.readonly_rootfs) cmd.push(alloc, "--read-only")?;

        if (shm := req.shm_size) {
            const s = std.fmt.allocPrint(alloc, "{d}", .{shm})?;
            defer alloc.free(s);
            cmd.pushFlag(alloc, "--shm-size", s)?;
        }

        for (mp of req.mapped_ports.items) {
            const ps = mp.formatCliFlag(alloc)?;
            defer alloc.free(ps);
            cmd.pushFlag(alloc, "-p", ps)?;
        }
        for (kv of req.env_vars.items) {
            const es = std.fmt.allocPrint(alloc, "{s}={s}", .{ kv.key, kv.value })?;
            defer alloc.free(es);
            cmd.pushFlag(alloc, "-e", es)?;
        }
        for (kv of req.labels.items) {
            const ls = std.fmt.allocPrint(alloc, "{s}={s}", .{ kv.key, kv.value })?;
            defer alloc.free(ls);
            cmd.pushFlag(alloc, "--label", ls)?;
        }
        for (m of req.mounts.items) {
            const ms = m.formatCliMount(alloc)?;
            defer alloc.free(ms);
            cmd.pushFlag(alloc, "--mount", ms)?;
        }
        for (eh of req.extra_hosts.items) {
            const hs = eh.formatSpec(alloc)?;
            defer alloc.free(hs);
            cmd.pushFlag(alloc, "--add-host", hs)?;
        }
        for (cap of req.cap_add.items) cmd.pushFlag(alloc, "--cap-add", cap)?;
        for (cap of req.cap_drop.items) cmd.pushFlag(alloc, "--cap-drop", cap)?;

        const img = req.image.formatFull(alloc)?;
        defer alloc.free(img);
        cmd.push(alloc, img)?;

        for (a of req.cmd.items) cmd.push(alloc, a)?;
        return cmd;
    }

    /// Translate `BuildImageOptions` into a `docker build ...` CLI command.
    pub static fn buildBuildCommand(alloc: std.mem.Allocator, tag: []const u8, context_dir: []const u8, opts: *BuildImageOptions): DockerCliCommand! {
        let cmd = DockerCliCommand.init();
        errdefer cmd.deinit(alloc);

        cmd.push(alloc, "docker")?;
        cmd.push(alloc, "build")?;
        cmd.pushFlag(alloc, "-t", tag)?;
        if (opts.no_cache) cmd.push(alloc, "--no-cache")?;
        if (opts.pull) cmd.push(alloc, "--pull")?;
        if (tgt := opts.target_stage) cmd.pushFlag(alloc, "--target", tgt)?;
        if (plat := opts.platform) cmd.pushFlag(alloc, "--platform", plat)?;
        for (kv of opts.build_args.items) {
            const ba = std.fmt.allocPrint(alloc, "{s}={s}", .{ kv.key, kv.value })?;
            defer alloc.free(ba);
            cmd.pushFlag(alloc, "--build-arg", ba)?;
        }
        for (kv of opts.labels.items) {
            const lb = std.fmt.allocPrint(alloc, "{s}={s}", .{ kv.key, kv.value })?;
            defer alloc.free(lb);
            cmd.pushFlag(alloc, "--label", lb)?;
        }
        cmd.push(alloc, context_dir)?;
        return cmd;
    }

    /// Translate an `ExecCommand` into a `docker exec ...` CLI command.
    pub static fn buildExecCommand(alloc: std.mem.Allocator, container_id: []const u8, exec_cmd: *ExecCommand): DockerCliCommand! {
        let cmd = DockerCliCommand.init();
        errdefer cmd.deinit(alloc);

        cmd.push(alloc, "docker")?;
        cmd.push(alloc, "exec")?;
        for (kv of exec_cmd.env_vars.items) {
            const es = std.fmt.allocPrint(alloc, "{s}={s}", .{ kv.key, kv.value })?;
            defer alloc.free(es);
            cmd.pushFlag(alloc, "-e", es)?;
        }
        cmd.push(alloc, container_id)?;
        for (a of exec_cmd.cmd.items) cmd.push(alloc, a)?;
        return cmd;
    }

    /// Translate `NetworkCreateOptions` into a `docker network create ...` CLI command.
    pub static fn buildNetworkCreateCommand(alloc: std.mem.Allocator, opts: *NetworkCreateOptions): DockerCliCommand! {
        let cmd = DockerCliCommand.init();
        errdefer cmd.deinit(alloc);

        cmd.push(alloc, "docker")?;
        cmd.push(alloc, "network")?;
        cmd.push(alloc, "create")?;
        if (opts.driver.len > 0) cmd.pushFlag(alloc, "--driver", opts.driver)?;
        if (opts.internal) cmd.push(alloc, "--internal")?;
        if (opts.attachable) cmd.push(alloc, "--attachable")?;
        if (sub := opts.subnet) cmd.pushFlag(alloc, "--subnet", sub)?;
        if (gw := opts.gateway) cmd.pushFlag(alloc, "--gateway", gw)?;
        cmd.push(alloc, opts.name)?;
        return cmd;
    }
}

fn needsShellQuote(s: []const u8): bool {
    if (s.len == 0) return true;
    for (c of s) {
        const safe = (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') ||
            c == '-' || c == '_' || c == '.' || c == '/' || c == ':' || c == '=' || c == ',';
        if (!safe) return true;
    }
    return false;
}
