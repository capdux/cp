// Buildable images, Docker build context builder, and helper images (src/core/build/*, buildables/generic.rs, images/socat.rs, docker_cli.rs).

const std = @import("std");
import { strEq } from "cap:ascii";
import { OwnedBytes, ManagedVec } from "cap:col";
import { ImageReference, StringKV, ContainerRequest } from "./image.cp";
import { TarArchiveBuilder } from "./copy.cp";
import { ContainerPort } from "./ports.cp";

fn dupeBytes(alloc: std.mem.Allocator, s: []const u8): ([]u8)! {
    let b = OwnedBytes.fromSlice(alloc, s)?;
    return b.toOwnedSlice();
}

fn freeBytes(alloc: std.mem.Allocator, s: []u8) {
    if (s.len == 0) return;
    let b = OwnedBytes{ alloc: alloc, buf: s, len: s.len, items: s };
    b.deinit();
}

/// Options for `docker build` (src/core/build/build_options.rs `BuildImageOptions`).
pub struct BuildImageOptions {
    skip_if_exists: bool = false,
    no_cache: bool = false,
    pull: bool = false,
    rm_intermediate: bool = true,
    target_stage: ([]u8)? = null,
    platform: ([]u8)? = null,
    build_args: ManagedVec<StringKV> = ManagedVec<StringKV>.init(std.heap.page_allocator),
    labels: ManagedVec<StringKV> = ManagedVec<StringKV>.init(std.heap.page_allocator),

    pub static fn init(): BuildImageOptions {
        return BuildImageOptions{};
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (t := _.target_stage) { freeBytes(alloc, t); _.target_stage = null; }
        if (p := _.platform) { freeBytes(alloc, p); _.platform = null; }
        for (*kv of _.build_args.items) kv.deinit(alloc);
        _.build_args.deinit();
        for (*kv of _.labels.items) kv.deinit(alloc);
        _.labels.deinit();
    }

    pub fn withSkipIfExists(*_, skip: bool): *BuildImageOptions { _.skip_if_exists = skip; return _; }
    pub fn withNoCache(*_, no_cache: bool): *BuildImageOptions { _.no_cache = no_cache; return _; }
    pub fn withPull(*_, pull: bool): *BuildImageOptions { _.pull = pull; return _; }

    pub fn addBuildArg(*_, alloc: std.mem.Allocator, key: []const u8, val: []const u8): !void {
        if (_.build_args.buf.len == 0) _.build_args.alloc = alloc;
        _.build_args.push(StringKV.init(alloc, key, val)?)?;
    }

    pub fn addLabel(*_, alloc: std.mem.Allocator, key: []const u8, val: []const u8): !void {
        if (_.labels.buf.len == 0) _.labels.alloc = alloc;
        _.labels.push(StringKV.init(alloc, key, val)?)?;
    }

    pub fn setTargetStage(*_, alloc: std.mem.Allocator, stage: []const u8): !void {
        if (old := _.target_stage) freeBytes(alloc, old);
        _.target_stage = dupeBytes(alloc, stage)?;
    }

    pub fn setPlatform(*_, alloc: std.mem.Allocator, plat: []const u8): !void {
        if (old := _.platform) freeBytes(alloc, old);
        _.platform = dupeBytes(alloc, plat)?;
    }
}

/// Entry staged inside a `BuildContextBuilder`.
pub struct BuildContextFile {
    target_path: []u8 = [],
    content: []u8 = [],
    mode: u32 = 0o644,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.target_path.len > 0) { freeBytes(alloc, _.target_path); _.target_path = []; }
        if (_.content.len > 0) { freeBytes(alloc, _.content); _.content = []; }
    }
}

/// Assembles a Dockerfile and auxiliary files into a tar build context (src/core/build/build_context.rs).
pub struct BuildContextBuilder {
    files: ManagedVec<BuildContextFile> = ManagedVec<BuildContextFile>.init(std.heap.page_allocator),

    pub static fn init(): BuildContextBuilder {
        return BuildContextBuilder{};
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        for (*f of _.files.items) f.deinit(alloc);
        _.files.deinit();
    }

    pub fn withDockerfileString(*_, alloc: std.mem.Allocator, dockerfile: []const u8): !void {
        _.withData(alloc, "Dockerfile", dockerfile)?;
    }

    pub fn withData(*_, alloc: std.mem.Allocator, target_path: []const u8, data: []const u8): !void {
        for (*f of _.files.items) {
            if (strEq(f.target_path, target_path)) {
                freeBytes(alloc, f.content);
                f.content = dupeBytes(alloc, data)?;
                return;
            }
        }
        const p = dupeBytes(alloc, target_path)?;
        errdefer freeBytes(alloc, p);
        if (_.files.buf.len == 0) _.files.alloc = alloc;
        _.files.push(BuildContextFile{
            target_path: p,
            content: dupeBytes(alloc, data)?,
            mode: 0o644,
        })?;
    }

    pub fn fileCount(): usize {
        return _.files.items.len;
    }

    pub fn hasDockerfile(): bool {
        for (f of _.files.items) {
            if (strEq(f.target_path, "Dockerfile")) return true;
        }
        return false;
    }

    /// Collect all staged files into a POSIX ustar tar archive ready for Docker `/build`.
    pub fn collectTar(alloc: std.mem.Allocator): ([]u8)! {
        let tar = TarArchiveBuilder.init();
        defer tar.deinit(alloc);
        for (f of _.files.items) {
            tar.addFile(alloc, f.target_path, f.content, f.mode)?;
        }
        return tar.finish(alloc);
    }
}

/// Buildable container image with descriptor, Dockerfile/context, and build options (src/buildables/generic.rs).
pub struct GenericBuildableImage {
    descriptor: ImageReference = ImageReference{},
    context: BuildContextBuilder = BuildContextBuilder.init(),
    options: BuildImageOptions = BuildImageOptions.init(),

    pub static fn init(alloc: std.mem.Allocator, name: []const u8, tag: []const u8): GenericBuildableImage! {
        return GenericBuildableImage{
            descriptor: ImageReference.fromNameAndTag(alloc, name, tag)?,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.descriptor.deinit(alloc);
        _.context.deinit(alloc);
        _.options.deinit(alloc);
    }

    pub fn withDockerfileString(*_, alloc: std.mem.Allocator, content: []const u8): !void {
        _.context.withDockerfileString(alloc, content)?;
    }

    pub fn withData(*_, alloc: std.mem.Allocator, target_path: []const u8, data: []const u8): !void {
        _.context.withData(alloc, target_path, data)?;
    }

    /// Convert into a `ContainerRequest` targeting the built image descriptor.
    pub fn intoContainerRequest(alloc: std.mem.Allocator): ContainerRequest! {
        return ContainerRequest{
            image: _.descriptor.clone(alloc)?,
        };
    }
}

/// Helper builder for `alpine/socat` TCP port-forwarding sidecar (src/images/socat.rs).
pub fn buildSocatRequest(alloc: std.mem.Allocator, listen_port: u16, target_host: []const u8, target_port: u16): ContainerRequest! {
    let req = ContainerRequest.init(alloc, "alpine/socat", "1.7.4.3-r0")?;
    errdefer req.deinit(alloc);
    req.addExposedPort(alloc, ContainerPort.tcp(listen_port))?;
    let listen_arg = OwnedBytes.init(alloc);
    defer listen_arg.deinit();
    listen_arg.appendFmt("TCP-LISTEN:{d},fork,reuseaddr", .{listen_port})?;
    let target_arg = OwnedBytes.init(alloc);
    defer target_arg.deinit();
    target_arg.appendFmt("TCP:{s}:{d}", .{ target_host, target_port })?;
    req.addCmdArg(alloc, listen_arg.asSlice())?;
    req.addCmdArg(alloc, target_arg.asSlice())?;
    return req;
}

/// Helper builder for `docker:cli` containerised compose runner (src/images/docker_cli.rs).
pub fn buildDockerCliRequest(alloc: std.mem.Allocator, tag: []const u8): ContainerRequest! {
    return ContainerRequest.init(alloc, "docker", if (tag.len > 0) tag else "27-cli");
}
