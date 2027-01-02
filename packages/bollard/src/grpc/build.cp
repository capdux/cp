// BuildKit image build frontend options, secrets, platforms, named contexts, and cache entries.
// Mirrors `crates.io/bollard@0.22.0/src/grpc/build.rs`.

const std = @import("std");
import { ManagedVec, OwnedBytes } from "cap:col";
import { StringPair } from "../docker_types.cp";

/// Source for a BuildKit build secret (`RUN --mount=type=secret,id=...`).
pub enum SecretSourceKind: u8 {
    /// Load secret bytes from a file on the host.
    File,
    /// Load secret bytes from an environment variable.
    Env,
    /// Supply raw secret bytes directly in memory.
    Bytes,
}

pub struct SecretSource {
    pub kind: SecretSourceKind,
    pub path_or_env: []const u8 = "",
    pub data: []const u8 = "",

    pub static fn file(path: []const u8): SecretSource {
        return SecretSource { kind: SecretSourceKind.File, path_or_env: path };
    }

    pub static fn env(var_name: []const u8): SecretSource {
        return SecretSource { kind: SecretSourceKind.Env, path_or_env: var_name };
    }

    pub static fn bytes(data: []const u8): SecretSource {
        return SecretSource { kind: SecretSourceKind.Bytes, data: data };
    }
}

/// Named secret entry registered on a BuildKit session.
pub struct NamedSecret {
    pub id: []const u8,
    pub source: SecretSource,
}

/// Source for a BuildKit SSH agent socket or private key (`RUN --mount=type=ssh`).
pub enum SshAgentSourceKind: u8 {
    /// Use the host `$SSH_AUTH_SOCK` environment variable.
    Default,
    /// Connect to a specific Unix domain socket path.
    SocketPath,
    /// Forward one or more PEM key file paths.
    KeyFile,
}

pub struct SshAgentSource {
    pub kind: SshAgentSourceKind,
    pub path: []const u8 = "",

    pub static fn defaultAgent(): SshAgentSource {
        return SshAgentSource { kind: SshAgentSourceKind.Default };
    }

    pub static fn socketPath(path: []const u8): SshAgentSource {
        return SshAgentSource { kind: SshAgentSourceKind.SocketPath, path: path };
    }

    pub static fn keyFile(path: []const u8): SshAgentSource {
        return SshAgentSource { kind: SshAgentSourceKind.KeyFile, path: path };
    }
}

/// Named SSH agent entry registered on a BuildKit session.
pub struct NamedSshAgent {
    pub id: []const u8,
    pub source: SshAgentSource,
}

/// Session providers attached to a BuildKit build (secrets + SSH agent forwarding).
pub struct ImageBuildSessionProviders {
    pub secrets: ManagedVec<NamedSecret>,
    pub ssh_agents: ManagedVec<NamedSshAgent>,
    pub ssh_enabled: bool,

    pub static fn init(): ImageBuildSessionProviders {
        return ImageBuildSessionProviders {
            secrets: ManagedVec<NamedSecret>.init(std.heap.page_allocator),
            ssh_agents: ManagedVec<NamedSshAgent>.init(std.heap.page_allocator),
            ssh_enabled: false,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        * = alloc;
        _.secrets.deinit();
        _.ssh_agents.deinit();
    }

    pub fn setSecret(*_, alloc: std.mem.Allocator, key: []const u8, value: SecretSource): !void {
        let i: usize = 0;
        while (i < _.secrets.items.len) {
            if (std.mem.eql(u8, _.secrets.items[i].id, key)) {
                _.secrets.items[i].source = value;
                return;
            }
            i += 1;
        }
        if (_.secrets.buf.len == 0) _.secrets.alloc = alloc;
        try _.secrets.push(NamedSecret { id: key, source: value });
    }

    pub fn setSshAgent(*_, alloc: std.mem.Allocator, id: ([]const u8)?, value: SshAgentSource): !void {
        const key = id orelse "default";
        _.ssh_enabled = true;
        let i: usize = 0;
        while (i < _.ssh_agents.items.len) {
            if (std.mem.eql(u8, _.ssh_agents.items[i].id, key)) {
                _.ssh_agents.items[i].source = value;
                return;
            }
            i += 1;
        }
        if (_.ssh_agents.buf.len == 0) _.ssh_agents.alloc = alloc;
        try _.ssh_agents.push(NamedSshAgent { id: key, source: value });
    }

    pub fn enableSsh(*_, enabled: bool) {
        _.ssh_enabled = enabled;
    }

    pub fn hasProviders(): bool {
        return _.secrets.items.len > 0 || _.ssh_agents.items.len > 0 || _.ssh_enabled;
    }
}

/// Host-to-IP extra host mapping (`--add-host host:ip`).
pub struct ImageBuildHostIp {
    pub host: []const u8,
    pub ip: []const u8,

    pub static fn init(host: []const u8, ip: []const u8): ImageBuildHostIp {
        return ImageBuildHostIp { host: host, ip: ip };
    }

    pub fn formatAlloc(alloc: std.mem.Allocator): ![]u8 {
        return std.fmt.allocPrint(alloc, "{s}={s}", .{ _.host, _.ip });
    }
}

/// Network mode forced for `RUN` instructions during BuildKit builds.
pub enum ImageBuildNetworkMode: u8 {
    Default,
    Host,
    None,

    pub fn asStr(): []const u8 {
        if (_ == ImageBuildNetworkMode.Host) return "host";
        if (_ == ImageBuildNetworkMode.None) return "none";
        return "default";
    }
}

/// Target platform triple (`os/architecture[/variant]`, e.g. `linux/amd64`, `linux/arm/v7`).
pub struct ImageBuildPlatform {
    pub os: []const u8,
    pub architecture: []const u8,
    pub variant: ([]const u8)? = null,

    pub static fn init(os: []const u8, arch: []const u8, variant: ([]const u8)?): ImageBuildPlatform {
        return ImageBuildPlatform {
            os: os,
            architecture: arch,
            variant: variant,
        };
    }

    pub fn formatAlloc(alloc: std.mem.Allocator): ![]u8 {
        if (v := _.variant) {
            return std.fmt.allocPrint(alloc, "{s}/{s}/{s}", .{ _.os, _.architecture, v });
        }
        return std.fmt.allocPrint(alloc, "{s}/{s}", .{ _.os, _.architecture });
    }
}

/// Compression algorithm for BuildKit image/OCI exports.
pub enum ImageBuildOutputCompression: u8 {
    Uncompressed,
    Gzip,
    EStargz,
    Zstd,

    pub fn asStr(): []const u8 {
        if (_ == ImageBuildOutputCompression.Uncompressed) return "uncompressed";
        if (_ == ImageBuildOutputCompression.Gzip) return "gzip";
        if (_ == ImageBuildOutputCompression.EStargz) return "estargz";
        return "zstd";
    }
}

/// Named build context source (`--build-context name=value`).
pub enum NamedContextKind: u8 {
    /// Local host directory synced over FileSync.
    LocalDir,
    /// Docker image reference (`docker-image://...`).
    DockerImage,
    /// OCI layout directory (`oci-layout://...`).
    OciLayout,
    /// HTTP/HTTPS URL or Git repository URL.
    Url,
}

pub struct NamedContext {
    pub name: []const u8,
    pub kind: NamedContextKind,
    pub location: []const u8,

    pub static fn localDir(name: []const u8, path: []const u8): NamedContext {
        return NamedContext { name: name, kind: NamedContextKind.LocalDir, location: path };
    }

    pub static fn dockerImage(name: []const u8, image_ref: []const u8): NamedContext {
        return NamedContext { name: name, kind: NamedContextKind.DockerImage, location: image_ref };
    }

    pub static fn ociLayout(name: []const u8, path: []const u8): NamedContext {
        return NamedContext { name: name, kind: NamedContextKind.OciLayout, location: path };
    }

    pub static fn url(name: []const u8, target_url: []const u8): NamedContext {
        return NamedContext { name: name, kind: NamedContextKind.Url, location: target_url };
    }

    pub fn frontendValueAlloc(alloc: std.mem.Allocator): ![]u8 {
        if (_.kind == NamedContextKind.LocalDir) {
            return std.fmt.allocPrint(alloc, "local:{s}", .{ _.name });
        }
        if (_.kind == NamedContextKind.DockerImage) {
            return std.fmt.allocPrint(alloc, "docker-image://{s}", .{ _.location });
        }
        if (_.kind == NamedContextKind.OciLayout) {
            return std.fmt.allocPrint(alloc, "oci-layout://{s}", .{ _.location });
        }
        return unsafe { alloc.dupe(u8, _.location) };
    }
}

/// BuildKit cache import/export entry (`type=registry,ref=...`, `type=local,dest=...`, `type=gha`, etc.).
pub struct CacheOptionsEntry {
    pub cache_type: []const u8,
    pub attrs: []const StringPair = [],

    pub static fn registry(ref_name: []const u8): CacheOptionsEntry {
        return CacheOptionsEntry {
            cache_type: "registry",
            attrs: &.{ StringPair { key: "ref", value: ref_name } },
        };
    }

    pub static fn inlineCache(): CacheOptionsEntry {
        return CacheOptionsEntry {
            cache_type: "inline",
            attrs: [],
        };
    }

    pub static fn init(cache_type: []const u8, attrs: []const StringPair): CacheOptionsEntry {
        return CacheOptionsEntry {
            cache_type: cache_type,
            attrs: attrs,
        };
    }
}

/// Input mode for loading build contexts into BuildKit.
pub enum ImageBuildLoadInputKind: u8 {
    /// Load context from a local filesystem directory via FileSync.
    LocalDir,
    /// Load context from an in-memory tar archive buffer.
    TarBuffer,
    /// Load context from a remote Git/HTTP URL.
    RemoteUrl,
}

pub struct ImageBuildLoadInput {
    pub kind: ImageBuildLoadInputKind,
    pub path_or_url: []const u8 = "",
    pub tar_bytes: []const u8 = "",

    pub static fn fromPath(path: []const u8): ImageBuildLoadInput {
        return ImageBuildLoadInput { kind: ImageBuildLoadInputKind.LocalDir, path_or_url: path };
    }

    pub static fn fromTar(tar_bytes: []const u8): ImageBuildLoadInput {
        return ImageBuildLoadInput { kind: ImageBuildLoadInputKind.TarBuffer, tar_bytes: tar_bytes };
    }

    pub static fn fromUrl(url: []const u8): ImageBuildLoadInput {
        return ImageBuildLoadInput { kind: ImageBuildLoadInputKind.RemoteUrl, path_or_url: url };
    }
}

/// Complete frontend configuration for BuildKit Dockerfile/LLB builds.
pub struct ImageBuildFrontendOptions {
    pub dockerfile: []const u8 = "Dockerfile",
    pub pull: bool = false,
    pub target: ([]const u8)? = null,
    pub nocache: bool = false,
    pub shmsize: u64? = null,
    pub force_network_mode: ImageBuildNetworkMode? = null,
    pub build_args: ManagedVec<StringPair>,
    pub labels: ManagedVec<StringPair>,
    pub platforms: ManagedVec<ImageBuildPlatform>,
    pub extra_hosts: ManagedVec<ImageBuildHostIp>,
    pub cache_to: ManagedVec<CacheOptionsEntry>,
    pub cache_from: ManagedVec<CacheOptionsEntry>,
    pub named_contexts: ManagedVec<NamedContext>,
    pub providers: ImageBuildSessionProviders,

    pub static fn init(): ImageBuildFrontendOptions {
        return ImageBuildFrontendOptions {
            build_args: ManagedVec<StringPair>.init(std.heap.page_allocator),
            labels: ManagedVec<StringPair>.init(std.heap.page_allocator),
            platforms: ManagedVec<ImageBuildPlatform>.init(std.heap.page_allocator),
            extra_hosts: ManagedVec<ImageBuildHostIp>.init(std.heap.page_allocator),
            cache_to: ManagedVec<CacheOptionsEntry>.init(std.heap.page_allocator),
            cache_from: ManagedVec<CacheOptionsEntry>.init(std.heap.page_allocator),
            named_contexts: ManagedVec<NamedContext>.init(std.heap.page_allocator),
            providers: ImageBuildSessionProviders.init(),
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.build_args.deinit();
        _.labels.deinit();
        _.platforms.deinit();
        _.extra_hosts.deinit();
        _.cache_to.deinit();
        _.cache_from.deinit();
        _.named_contexts.deinit();
        _.providers.deinit(alloc);
    }

    pub fn setDockerfile(*_, path: []const u8) {
        _.dockerfile = path;
    }

    pub fn setPull(*_, pull: bool) {
        _.pull = pull;
    }

    pub fn setTarget(*_, target: []const u8) {
        _.target = target;
    }

    pub fn setNoCache(*_, nocache: bool) {
        _.nocache = nocache;
    }

    pub fn setShmSize(*_, bytes: u64) {
        _.shmsize = bytes;
    }

    pub fn setForceNetworkMode(*_, mode: ImageBuildNetworkMode) {
        _.force_network_mode = mode;
    }

    pub fn addBuildArg(*_, alloc: std.mem.Allocator, key: []const u8, value: []const u8): !void {
        if (_.build_args.buf.len == 0) _.build_args.alloc = alloc;
        try _.build_args.push(StringPair { key: key, value: value });
    }

    pub fn addLabel(*_, alloc: std.mem.Allocator, key: []const u8, value: []const u8): !void {
        if (_.labels.buf.len == 0) _.labels.alloc = alloc;
        try _.labels.push(StringPair { key: key, value: value });
    }

    pub fn addPlatform(*_, alloc: std.mem.Allocator, platform: ImageBuildPlatform): !void {
        if (_.platforms.buf.len == 0) _.platforms.alloc = alloc;
        try _.platforms.push(platform);
    }

    pub fn addExtraHost(*_, alloc: std.mem.Allocator, host_ip: ImageBuildHostIp): !void {
        if (_.extra_hosts.buf.len == 0) _.extra_hosts.alloc = alloc;
        try _.extra_hosts.push(host_ip);
    }

    pub fn addCacheTo(*_, alloc: std.mem.Allocator, entry: CacheOptionsEntry): !void {
        if (_.cache_to.buf.len == 0) _.cache_to.alloc = alloc;
        try _.cache_to.push(entry);
    }

    pub fn addCacheFrom(*_, alloc: std.mem.Allocator, entry: CacheOptionsEntry): !void {
        if (_.cache_from.buf.len == 0) _.cache_from.alloc = alloc;
        try _.cache_from.push(entry);
    }

    pub fn addNamedContext(*_, alloc: std.mem.Allocator, ctx: NamedContext): !void {
        if (_.named_contexts.buf.len == 0) _.named_contexts.alloc = alloc;
        try _.named_contexts.push(ctx);
    }

    /// Build the BuildKit `SolveRequest.frontend_attrs` key-value map.
    pub fn toFrontendAttrsAlloc(alloc: std.mem.Allocator): !ManagedVec<OwnedAttrPair> {
        let attrs = ManagedVec<OwnedAttrPair>.init(alloc);
        errdefer freeOwnedAttrs(alloc, &attrs);

        try pushAttr(alloc, &attrs, "filename", _.dockerfile);
        if (_.pull) try pushAttr(alloc, &attrs, "image-resolve-mode", "pull");
        if (t := _.target) try pushAttr(alloc, &attrs, "target", t);
        if (_.nocache) try pushAttr(alloc, &attrs, "no-cache", "");
        if (nm := _.force_network_mode) try pushAttr(alloc, &attrs, "force-network-mode", nm.asStr());
        if (shm := _.shmsize) {
            const s = try std.fmt.allocPrint(alloc, "{d}", .{ shm });
            defer { unsafe { alloc.free(s); } }
            try pushAttr(alloc, &attrs, "shm-size", s);
        }

        let i: usize = 0;
        while (i < _.build_args.items.len) {
            const k = try std.fmt.allocPrint(alloc, "build-arg:{s}", .{ _.build_args.items[i].key });
            defer { unsafe { alloc.free(k); } }
            try pushAttr(alloc, &attrs, k, _.build_args.items[i].value);
            i += 1;
        }

        i = 0;
        while (i < _.labels.items.len) {
            const k = try std.fmt.allocPrint(alloc, "label:{s}", .{ _.labels.items[i].key });
            defer { unsafe { alloc.free(k); } }
            try pushAttr(alloc, &attrs, k, _.labels.items[i].value);
            i += 1;
        }

        if (_.platforms.items.len > 0) {
            let pbuf = OwnedBytes.init(alloc);
            let p: usize = 0;
            while (p < _.platforms.items.len) {
                if (p > 0) try pbuf.appendByte(',');
                const ps = try _.platforms.items[p].formatAlloc(alloc);
                defer { unsafe { alloc.free(ps); } }
                try pbuf.appendSlice(ps);
                p += 1;
            }
            try pushAttr(alloc, &attrs, "platform", pbuf.items);
        }

        if (_.extra_hosts.items.len > 0) {
            let hbuf = OwnedBytes.init(alloc);
            let h: usize = 0;
            while (h < _.extra_hosts.items.len) {
                if (h > 0) try hbuf.appendByte(',');
                const hs = try _.extra_hosts.items[h].formatAlloc(alloc);
                defer { unsafe { alloc.free(hs); } }
                try hbuf.appendSlice(hs);
                h += 1;
            }
            try pushAttr(alloc, &attrs, "add-hosts", hbuf.items);
        }

        i = 0;
        while (i < _.named_contexts.items.len) {
            const k = try std.fmt.allocPrint(alloc, "context:{s}", .{ _.named_contexts.items[i].name });
            defer { unsafe { alloc.free(k); } }
            const v = try _.named_contexts.items[i].frontendValueAlloc(alloc);
            defer { unsafe { alloc.free(v); } }
            try pushAttr(alloc, &attrs, k, v);
            i += 1;
        }

        return attrs;
    }
}

/// Owned key-value attribute pair for BuildKit gRPC `frontend_attrs` and `exporter_attrs`.
pub struct OwnedAttrPair {
    pub key: []u8,
    pub value: []u8,
}

pub fn pushAttr(alloc: std.mem.Allocator, list: *ManagedVec<OwnedAttrPair>, key: []const u8, value: []const u8): !void {
    if (list.buf.len == 0) list.alloc = alloc;
    try list.push(OwnedAttrPair {
        key: try unsafe { alloc.dupe(u8, key) },
        value: try unsafe { alloc.dupe(u8, value) },
    });
}

pub fn freeOwnedAttrs(alloc: std.mem.Allocator, list: *ManagedVec<OwnedAttrPair>) {
    let i: usize = 0;
    while (i < list.items.len) {
        unsafe { alloc.free(list.items[i].key); }
        unsafe { alloc.free(list.items[i].value); }
        i += 1;
    }
    list.deinit();
}
