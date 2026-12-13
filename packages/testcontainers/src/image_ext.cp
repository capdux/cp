// Fluent ImageExt builder wrapper over ContainerRequest (src/core/image/image_ext.rs).

const std = @import("std");
import { ContainerPort, PortMapping } from "./ports.cp";
import { Mount } from "./mounts.cp";
import { Healthcheck } from "./healthcheck.cp";
import { WaitFor } from "./wait.cp";
import { CopyToContainer } from "./copy.cp";
import { ContainerRequest, ReuseDirective, CgroupnsMode, ExtraHost, Ulimit } from "./image.cp";

/// Ergonomic fluent builder wrapping `ContainerRequest`, mirroring the full
/// `ImageExt` trait extension methods in `testcontainers/src/core/image/image_ext.rs`.
pub struct ImageRequestBuilder {
    alloc: std.mem.Allocator,
    req: ContainerRequest,

    pub static fn init(alloc: std.mem.Allocator, name: []const u8, tag: []const u8): ImageRequestBuilder! {
        return ImageRequestBuilder{
            alloc: alloc,
            req: ContainerRequest.init(alloc, name, tag)?,
        };
    }

    pub static fn fromRef(alloc: std.mem.Allocator, full_ref: []const u8): ImageRequestBuilder! {
        return ImageRequestBuilder{
            alloc: alloc,
            req: ContainerRequest.fromImageRef(alloc, full_ref)?,
        };
    }

    pub fn deinit(*_) {
        _.req.deinit(_.alloc);
    }

    pub fn withTag(*_, tag: []const u8): (*ImageRequestBuilder)! {
        _.req.setTag(_.alloc, tag)?;
        return _;
    }

    pub fn withContainerName(*_, name: []const u8): (*ImageRequestBuilder)! {
        _.req.setContainerName(_.alloc, name)?;
        return _;
    }

    pub fn withHostname(*_, hostname: []const u8): (*ImageRequestBuilder)! {
        _.req.setHostname(_.alloc, hostname)?;
        return _;
    }

    pub fn withEntrypoint(*_, ep: []const u8): (*ImageRequestBuilder)! {
        _.req.setEntrypoint(_.alloc, ep)?;
        return _;
    }

    pub fn withUser(*_, user: []const u8): (*ImageRequestBuilder)! {
        _.req.setUser(_.alloc, user)?;
        return _;
    }

    pub fn withWorkingDir(*_, dir: []const u8): (*ImageRequestBuilder)! {
        _.req.setWorkingDir(_.alloc, dir)?;
        return _;
    }

    pub fn withPlatform(*_, plat: []const u8): (*ImageRequestBuilder)! {
        _.req.setPlatform(_.alloc, plat)?;
        return _;
    }

    pub fn withNetwork(*_, net: []const u8): (*ImageRequestBuilder)! {
        _.req.setNetwork(_.alloc, net)?;
        return _;
    }

    pub fn withEnvVar(*_, key: []const u8, val: []const u8): (*ImageRequestBuilder)! {
        _.req.addEnvVar(_.alloc, key, val)?;
        return _;
    }

    pub fn withLabel(*_, key: []const u8, val: []const u8): (*ImageRequestBuilder)! {
        _.req.addLabel(_.alloc, key, val)?;
        return _;
    }

    pub fn withCmdArg(*_, arg: []const u8): (*ImageRequestBuilder)! {
        _.req.addCmdArg(_.alloc, arg)?;
        return _;
    }

    pub fn withCmd(*_, args: []const []const u8): (*ImageRequestBuilder)! {
        _.req.setCmd(_.alloc, args)?;
        return _;
    }

    pub fn withExposedPort(*_, port: ContainerPort): (*ImageRequestBuilder)! {
        _.req.addExposedPort(_.alloc, port)?;
        return _;
    }

    pub fn withMappedPort(*_, host_port: u16, container_port: ContainerPort): (*ImageRequestBuilder)! {
        _.req.addMappedPort(_.alloc, PortMapping.init(host_port, container_port))?;
        return _;
    }

    pub fn withBindMount(*_, host_path: []const u8, container_path: []const u8): (*ImageRequestBuilder)! {
        _.req.addMount(_.alloc, Mount.bindMount(_.alloc, host_path, container_path)?)?;
        return _;
    }

    pub fn withVolumeMount(*_, vol_name: []const u8, container_path: []const u8): (*ImageRequestBuilder)! {
        _.req.addMount(_.alloc, Mount.volumeMount(_.alloc, vol_name, container_path)?)?;
        return _;
    }

    pub fn withTmpfsMount(*_, container_path: []const u8): (*ImageRequestBuilder)! {
        _.req.addMount(_.alloc, Mount.tmpfsMount(_.alloc, container_path)?)?;
        return _;
    }

    pub fn withHostGateway(*_, hostname: []const u8): (*ImageRequestBuilder)! {
        _.req.extra_hosts.append(_.alloc, ExtraHost.hostGateway(_.alloc, hostname)?)?;
        return _;
    }

    pub fn withCopyToData(*_, data: []const u8, target_path: []const u8): (*ImageRequestBuilder)! {
        _.req.addCopyTo(_.alloc, CopyToContainer.fromData(_.alloc, data, target_path)?)?;
        return _;
    }

    pub fn withWaitFor(*_, cond: WaitFor): (*ImageRequestBuilder)! {
        _.req.addWaitFor(_.alloc, cond)?;
        return _;
    }

    pub fn withWaitStdout(*_, msg: []const u8): (*ImageRequestBuilder)! {
        _.req.addWaitFor(_.alloc, WaitFor.messageOnStdout(_.alloc, msg)?)?;
        return _;
    }

    pub fn withWaitStderr(*_, msg: []const u8): (*ImageRequestBuilder)! {
        _.req.addWaitFor(_.alloc, WaitFor.messageOnStderr(_.alloc, msg)?)?;
        return _;
    }

    pub fn withCapAdd(*_, cap: []const u8): (*ImageRequestBuilder)! {
        _.req.addCapAdd(_.alloc, cap)?;
        return _;
    }

    pub fn withUlimit(*_, name: []const u8, soft: i64, hard: i64): (*ImageRequestBuilder)! {
        _.req.ulimits.append(_.alloc, Ulimit.init(_.alloc, name, soft, hard)?)?;
        return _;
    }

    pub fn withPrivileged(*_, is_priv: bool): *ImageRequestBuilder {
        _.req.privileged = is_priv;
        return _;
    }

    pub fn withShmSize(*_, bytes: u64): *ImageRequestBuilder {
        _.req.shm_size = bytes;
        return _;
    }

    pub fn withReuse(*_, reuse: ReuseDirective): *ImageRequestBuilder {
        _.req.reuse = reuse;
        return _;
    }

    pub fn withStartupTimeoutMs(*_, ms: u64): *ImageRequestBuilder {
        _.req.startup_timeout_ms = ms;
        return _;
    }

    pub fn withCgroupnsMode(*_, mode: CgroupnsMode): *ImageRequestBuilder {
        _.req.cgroupns_mode = mode;
        return _;
    }

    pub fn withHealthcheck(*_, hc: Healthcheck): *ImageRequestBuilder {
        _.req.healthcheck = hc;
        return _;
    }

    /// Consume the builder and return the assembled `ContainerRequest`.
    pub fn build(*_): ContainerRequest {
        const out = _.req;
        _.req = ContainerRequest{};
        return out;
    }
}
