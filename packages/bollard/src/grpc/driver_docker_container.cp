// BuildKit `docker-container` driver: bootstraps and manages a `moby/buildkit` container,
// builds container creation specs with entitlements/mounts/env/cgroup settings, and tunnels
// gRPC over `buildctl dial-stdio`.
// Mirrors `crates.io/bollard@0.22.0/src/grpc/driver/docker_container.rs`.

const std = @import("std");
import { ManagedVec } from "cap:col";

import { Docker } from "../docker_client.cp";
import { BuildRequestResult, StringPair } from "../docker_types.cp";
import { ContainerCreateBody, HostConfig, CreateContainerOptions, RemoveContainerOptions } from "../container_opts.cp";
import { buildCreateContainerRequest, buildStartContainerRequest, buildStopContainerRequest, buildRemoveContainerRequest } from "../container_api.cp";
import { GrpcError } from "./error.cp";
import { BuildkitChannel, ChannelEndpointKind, BuildkitControlClient } from "./client.cp";
import { Entitlement, DriverKind } from "./driver_types.cp";

pub const DEFAULT_BUILDKIT_IMAGE: []const u8 = "moby/buildkit:buildx-stable-1";
pub const DEFAULT_BUILDKIT_CONTAINER_PREFIX: []const u8 = "buildx_buildkit_";
pub const DEFAULT_BUILDKIT_STATE_MOUNT: []const u8 = "/var/lib/buildkit";
pub const DEFAULT_BOOTSTRAP_TIMEOUT_SECS: u64 = 120;

/// Lifecycle policy controlling whether the BuildKit container persists or is removed on teardown.
pub enum DockerContainerLifecycle: u8 {
    /// Leave the container running and retain its build cache state volume across runs.
    Persistent,
    /// Stop and remove the container (and optionally its state volume) on teardown.
    Ephemeral,
}

/// Options for removing a managed BuildKit container (`DockerContainer.remove`).
pub struct DockerContainerRemoveOptions {
    pub keep_state: bool = false,
    pub force: bool = true,

    pub static fn init(): DockerContainerRemoveOptions {
        return DockerContainerRemoveOptions {};
    }

    pub fn withKeepState(keep: bool): DockerContainerRemoveOptions {
        let next = DockerContainerRemoveOptions { keep_state: _.keep_state, force: _.force };
        next.keep_state = keep;
        return next;
    }

    pub fn withForce(force: bool): DockerContainerRemoveOptions {
        let next = DockerContainerRemoveOptions { keep_state: _.keep_state, force: _.force };
        next.force = force;
        return next;
    }
}

/// Builder for configuring and bootstrapping a `moby/buildkit` container driver.
pub struct DockerContainerBuilder {
    pub docker: *const Docker,
    pub container_name: []const u8 = "bollard_buildkit",
    pub image: []const u8 = DEFAULT_BUILDKIT_IMAGE,
    pub network_mode: ([]const u8)? = null,
    pub cgroup_parent: ([]const u8)? = null,
    pub env_vars: ManagedVec<[]const u8>,
    pub buildkitd_args: ManagedVec<[]const u8>,
    pub entitlements: ManagedVec<Entitlement>,
    pub timeout_secs: u64 = DEFAULT_BOOTSTRAP_TIMEOUT_SECS,
    pub lifecycle: DockerContainerLifecycle = DockerContainerLifecycle.Persistent,
    pub state_volume_name: ([]const u8)? = null,

    pub static fn init(docker: *const Docker): DockerContainerBuilder {
        return DockerContainerBuilder {
            docker: docker,
            env_vars: ManagedVec<[]const u8>.init(std.heap.page_allocator),
            buildkitd_args: ManagedVec<[]const u8>.init(std.heap.page_allocator),
            entitlements: ManagedVec<Entitlement>.init(std.heap.page_allocator),
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        * = alloc;
        _.env_vars.deinit();
        _.buildkitd_args.deinit();
        _.entitlements.deinit();
    }

    pub fn setName(*_, name: []const u8) {
        _.container_name = name;
    }

    pub fn setImage(*_, image: []const u8) {
        _.image = image;
    }

    pub fn setNetwork(*_, net: []const u8) {
        _.network_mode = net;
    }

    pub fn setCgroupParent(*_, cgroup_parent: []const u8) {
        _.cgroup_parent = cgroup_parent;
    }

    pub fn setTimeoutSecs(*_, secs: u64) {
        _.timeout_secs = secs;
    }

    pub fn setLifecycle(*_, lc: DockerContainerLifecycle) {
        _.lifecycle = lc;
    }

    pub fn setStateVolumeName(*_, vol: []const u8) {
        _.state_volume_name = vol;
    }

    pub fn addEnv(*_, alloc: std.mem.Allocator, entry: []const u8): !void {
        if (_.env_vars.buf.len == 0) _.env_vars.alloc = alloc;
        try _.env_vars.push(entry);
    }

    pub fn addArg(*_, alloc: std.mem.Allocator, arg: []const u8): !void {
        if (_.buildkitd_args.buf.len == 0) _.buildkitd_args.alloc = alloc;
        try _.buildkitd_args.push(arg);
    }

    pub fn allowEntitlement(*_, alloc: std.mem.Allocator, ent: Entitlement): !void {
        let i: usize = 0;
        while (i < _.entitlements.items.len) {
            if (_.entitlements.items[i] == ent) return;
            i += 1;
        }
        if (_.entitlements.buf.len == 0) _.entitlements.alloc = alloc;
        try _.entitlements.push(ent);
    }

    /// Compute the full container name (`buildx_buildkit_<name>` if not already prefixed).
    pub fn fullContainerNameAlloc(alloc: std.mem.Allocator): ![]u8 {
        if (std.mem.startsWith(u8, _.container_name, DEFAULT_BUILDKIT_CONTAINER_PREFIX)) {
            return unsafe { alloc.dupe(u8, _.container_name) };
        }
        return std.fmt.allocPrint(alloc, "{s}{s}", .{ DEFAULT_BUILDKIT_CONTAINER_PREFIX, _.container_name });
    }

    /// Compute the full `buildkitd` argv including `--allow-insecure-entitlement` flags.
    pub fn buildCommandArgsAlloc(alloc: std.mem.Allocator): !ManagedVec<[]u8> {
        let cmd = ManagedVec<[]u8>.init(alloc);
        errdefer {
            let i: usize = 0;
            while (i < cmd.items.len) {
                unsafe { alloc.free(cmd.items[i]); }
                i += 1;
            }
            cmd.deinit();
        }

        let i: usize = 0;
        while (i < _.entitlements.items.len) {
            const flag = try std.fmt.allocPrint(alloc, "--allow-insecure-entitlement={s}", .{ _.entitlements.items[i].asStr() });
            try cmd.push(flag);
            i += 1;
        }
        let j: usize = 0;
        while (j < _.buildkitd_args.items.len) {
            try cmd.push(try unsafe { alloc.dupe(u8, _.buildkitd_args.items[j]) });
            j += 1;
        }
        return cmd;
    }

    /// Build the Docker Engine `POST /containers/create` request that would bootstrap this BuildKit container.
    pub fn buildBootstrapCreateRequest(alloc: std.mem.Allocator): !BuildRequestResult {
        const full_name = try _.fullContainerNameAlloc(alloc);
        defer { unsafe { alloc.free(full_name); } }

        let cmd_owned = try _.buildCommandArgsAlloc(alloc);
        defer {
            let i: usize = 0;
            while (i < cmd_owned.items.len) {
                unsafe { alloc.free(cmd_owned.items[i]); }
                i += 1;
            }
            cmd_owned.deinit();
        }

        let cmd_slices = ManagedVec<[]const u8>.init(alloc);
        let c: usize = 0;
        while (c < cmd_owned.items.len) {
            try cmd_slices.push(cmd_owned.items[c]);
            c += 1;
        }

        let binds_buf = ManagedVec<[]u8>.init(alloc);
        defer {
            let b: usize = 0;
            while (b < binds_buf.items.len) {
                unsafe { alloc.free(binds_buf.items[b]); }
                b += 1;
            }
            binds_buf.deinit();
        }
        const vol_name = _.state_volume_name orelse full_name;
        const bind_spec = try std.fmt.allocPrint(alloc, "{s}_state:{s}", .{ vol_name, DEFAULT_BUILDKIT_STATE_MOUNT });
        try binds_buf.push(bind_spec);

        let bind_slices = ManagedVec<[]const u8>.init(alloc);
        try bind_slices.push(binds_buf.items[0]);

        const host_cfg = HostConfig {
            binds: bind_slices.items,
            network_mode: _.network_mode,
            privileged: true,
        };

        const body = ContainerCreateBody {
            image: _.image,
            cmd: cmd_slices.items,
            env: _.env_vars.items,
            host_config: host_cfg,
        };

        return buildCreateContainerRequest(
            alloc,
            _.docker,
            CreateContainerOptions.withName(full_name),
            body,
        );
    }

    /// Materialize a `DockerContainerDriver` handle from this builder configuration.
    pub fn buildDriverHandleAlloc(alloc: std.mem.Allocator): !DockerContainerDriver {
        const full_name = try _.fullContainerNameAlloc(alloc);
        return DockerContainerDriver {
            docker: _.docker,
            container_name: full_name,
            image: try unsafe { alloc.dupe(u8, _.image) },
            lifecycle: _.lifecycle,
            timeout_secs: _.timeout_secs,
        };
    }
}

/// Active handle to a BuildKit `docker-container` driver instance.
pub struct DockerContainerDriver {
    pub docker: *const Docker,
    pub container_name: []u8,
    pub image: []u8,
    pub lifecycle: DockerContainerLifecycle,
    pub timeout_secs: u64,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.container_name.len > 0) unsafe { alloc.free(_.container_name); }
        if (_.image.len > 0) unsafe { alloc.free(_.image); }
        _.container_name = [];
        _.image = [];
    }

    pub fn name(): []const u8 {
        return _.container_name;
    }

    pub fn driverKind(): DriverKind {
        return DriverKind.DockerContainer;
    }

    /// Build the `POST /containers/{name}/start` request.
    pub fn buildStartRequest(alloc: std.mem.Allocator): !BuildRequestResult {
        return buildStartContainerRequest(alloc, _.docker, _.container_name, null);
    }

    /// Build the `POST /containers/{name}/stop` request.
    pub fn buildStopRequest(alloc: std.mem.Allocator): !BuildRequestResult {
        return buildStopContainerRequest(alloc, _.docker, _.container_name, null);
    }

    /// Build the `DELETE /containers/{name}` request honoring `DockerContainerRemoveOptions`.
    pub fn buildRemoveRequest(
        alloc: std.mem.Allocator,
        options: DockerContainerRemoveOptions,
    ): !BuildRequestResult {
        return buildRemoveContainerRequest(
            alloc,
            _.docker,
            _.container_name,
            RemoveContainerOptions {
                v: !options.keep_state,
                force: options.force,
                link: false,
            },
        );
    }

    /// Build a `BuildkitControlClient` descriptor backed by `docker exec <name> buildctl dial-stdio`.
    pub fn controlClientAlloc(alloc: std.mem.Allocator): !BuildkitControlClient {
        const uri = try std.fmt.allocPrint(alloc, "docker-container://{s}", .{ _.container_name });
        defer { unsafe { alloc.free(uri); } }
        let ch = try BuildkitChannel.init(alloc, ChannelEndpointKind.ContainerDialStdio, uri);
        ch.timeout_secs = _.timeout_secs;
        return BuildkitControlClient.init(ch);
    }
}
