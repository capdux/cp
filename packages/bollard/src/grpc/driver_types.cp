// BuildKit driver types: exporters, entitlements, DefinitionSolveOptions/Request/Result,
// MobyImageBuildRequest, and LLB Definition graph descriptors.
// Mirrors `crates.io/bollard@0.22.0/src/grpc/driver/mod.rs`.

const std = @import("std");
import { ManagedVec } from "cap:col";
import { DockerCredentials } from "../auth.cp";
import { StringPair } from "../docker_types.cp";
import { GrpcError } from "./error.cp";
import { SecretSource, SshAgentSource, CacheOptionsEntry, OwnedAttrPair, freeOwnedAttrs } from "./build.cp";
import { ImageExporterRequest } from "./export.cp";
import { ImageRegistryOutput } from "./registry.cp";
import { BuildRef } from "./session.cp";

/// BuildKit execution entitlements (`--allow`).
pub enum Entitlement: u8 {
    /// Allow `RUN --network=host` (`network.host`).
    NetworkHost,
    /// Allow `RUN --security=insecure` (`security.insecure`).
    SecurityInsecure,
    /// Allow `RUN --device=...` (`device`).
    Device,

    pub fn asStr(): []const u8 {
        if (_ == Entitlement.NetworkHost) return "network.host";
        if (_ == Entitlement.SecurityInsecure) return "security.insecure";
        return "device";
    }

    pub static fn parse(s: []const u8): Entitlement? {
        if (std.mem.eql(u8, s, "network.host")) return Entitlement.NetworkHost;
        if (std.mem.eql(u8, s, "security.insecure")) return Entitlement.SecurityInsecure;
        if (std.mem.eql(u8, s, "device")) return Entitlement.Device;
        return null;
    }
}

/// Exporter selection for `build_image` (OCI/Docker tar file, registry push, or local directory).
pub enum ImageExporterKind: u8 {
    Oci,
    Docker,
    Image,
    Local,
    None,

    pub fn exporterName(): []const u8 {
        if (_ == ImageExporterKind.Oci) return "oci";
        if (_ == ImageExporterKind.Docker) return "docker";
        if (_ == ImageExporterKind.Image) return "image";
        if (_ == ImageExporterKind.Local) return "local";
        return "";
    }
}

/// Unified exporter specification for LLB `DefinitionSolveRequest`.
pub struct DefinitionExporter {
    pub kind: ImageExporterKind,
    pub dest_path: ([]const u8)? = null,
    pub image_name: ([]const u8)? = null,
    pub push: bool = false,
    pub oci_mediatypes: bool = false,

    pub static fn none(): DefinitionExporter {
        return DefinitionExporter { kind: ImageExporterKind.None };
    }

    pub static fn localDir(dest_path: []const u8): DefinitionExporter {
        return DefinitionExporter {
            kind: ImageExporterKind.Local,
            dest_path: dest_path,
        };
    }

    pub static fn ociTar(name: []const u8, dest_path: []const u8): DefinitionExporter {
        return DefinitionExporter {
            kind: ImageExporterKind.Oci,
            dest_path: dest_path,
            image_name: name,
            oci_mediatypes: true,
        };
    }

    pub static fn dockerTar(name: []const u8, dest_path: []const u8): DefinitionExporter {
        return DefinitionExporter {
            kind: ImageExporterKind.Docker,
            dest_path: dest_path,
            image_name: name,
        };
    }

    pub static fn registryImage(name: []const u8, push: bool): DefinitionExporter {
        return DefinitionExporter {
            kind: ImageExporterKind.Image,
            image_name: name,
            push: push,
        };
    }
}

/// Local host directory mounted into an LLB `local://` source op.
pub struct LocalMount {
    pub name: []const u8,
    pub host_path: []const u8,
}

/// Credential binding for a registry host during LLB solve.
pub struct SolveCredential {
    pub host: []const u8,
    pub credentials: DockerCredentials,
}

/// Secret binding for an LLB solve.
pub struct SolveSecret {
    pub id: []const u8,
    pub source: SecretSource,
}

/// SSH agent binding for an LLB solve.
pub struct SolveSshAgent {
    pub id: []const u8,
    pub source: SshAgentSource,
}

/// Complete options for solving a BuildKit LLB `Definition`.
pub struct DefinitionSolveOptions {
    pub cache_to: ManagedVec<CacheOptionsEntry>,
    pub cache_from: ManagedVec<CacheOptionsEntry>,
    pub credentials: ManagedVec<SolveCredential>,
    pub secrets: ManagedVec<SolveSecret>,
    pub ssh_agents: ManagedVec<SolveSshAgent>,
    pub ssh_enabled: bool = false,
    pub entitlements: ManagedVec<Entitlement>,
    pub timeout_secs: u64? = null,
    pub max_files: u64? = null,
    pub max_bytes: u64? = null,
    pub local_mounts: ManagedVec<LocalMount>,

    pub static fn init(): DefinitionSolveOptions {
        return DefinitionSolveOptions {
            cache_to: ManagedVec<CacheOptionsEntry>.init(std.heap.page_allocator),
            cache_from: ManagedVec<CacheOptionsEntry>.init(std.heap.page_allocator),
            credentials: ManagedVec<SolveCredential>.init(std.heap.page_allocator),
            secrets: ManagedVec<SolveSecret>.init(std.heap.page_allocator),
            ssh_agents: ManagedVec<SolveSshAgent>.init(std.heap.page_allocator),
            entitlements: ManagedVec<Entitlement>.init(std.heap.page_allocator),
            local_mounts: ManagedVec<LocalMount>.init(std.heap.page_allocator),
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        * = alloc;
        _.cache_to.deinit();
        _.cache_from.deinit();
        _.credentials.deinit();
        _.secrets.deinit();
        _.ssh_agents.deinit();
        _.entitlements.deinit();
        _.local_mounts.deinit();
    }

    pub fn addCacheTo(*_, alloc: std.mem.Allocator, entry: CacheOptionsEntry): !void {
        if (_.cache_to.buf.len == 0) _.cache_to.alloc = alloc;
        try _.cache_to.push(entry);
    }

    pub fn addCacheFrom(*_, alloc: std.mem.Allocator, entry: CacheOptionsEntry): !void {
        if (_.cache_from.buf.len == 0) _.cache_from.alloc = alloc;
        try _.cache_from.push(entry);
    }

    pub fn addCredential(*_, alloc: std.mem.Allocator, host: []const u8, creds: DockerCredentials): !void {
        if (_.credentials.buf.len == 0) _.credentials.alloc = alloc;
        try _.credentials.push(SolveCredential { host: host, credentials: creds });
    }

    pub fn addSecret(*_, alloc: std.mem.Allocator, id: []const u8, source: SecretSource): !void {
        if (_.secrets.buf.len == 0) _.secrets.alloc = alloc;
        try _.secrets.push(SolveSecret { id: id, source: source });
    }

    pub fn enableSsh(*_, enabled: bool) {
        _.ssh_enabled = enabled;
    }

    pub fn setSshAgent(*_, alloc: std.mem.Allocator, id: ([]const u8)?, source: SshAgentSource): !void {
        _.ssh_enabled = true;
        if (_.ssh_agents.buf.len == 0) _.ssh_agents.alloc = alloc;
        try _.ssh_agents.push(SolveSshAgent {
            id: id orelse "default",
            source: source,
        });
    }

    pub fn addEntitlement(*_, alloc: std.mem.Allocator, ent: Entitlement): !void {
        let i: usize = 0;
        while (i < _.entitlements.items.len) {
            if (_.entitlements.items[i] == ent) return;
            i += 1;
        }
        if (_.entitlements.buf.len == 0) _.entitlements.alloc = alloc;
        try _.entitlements.push(ent);
    }

    pub fn setTimeoutSecs(*_, secs: u64) {
        _.timeout_secs = secs;
    }

    pub fn setMaxFiles(*_, max_files: u64) {
        _.max_files = max_files;
    }

    pub fn setMaxBytes(*_, max_bytes: u64) {
        _.max_bytes = max_bytes;
    }

    pub fn addLocalMount(*_, alloc: std.mem.Allocator, name: []const u8, host_path: []const u8): !void {
        if (_.local_mounts.buf.len == 0) _.local_mounts.alloc = alloc;
        try _.local_mounts.push(LocalMount { name: name, host_path: host_path });
    }
}

/// Minimal serialized LLB Definition graph (`pb.Definition`).
pub struct LlbDefinition {
    pub ops: ManagedVec<[]u8>,

    pub static fn init(): LlbDefinition {
        return LlbDefinition { ops: ManagedVec<[]u8>.init(std.heap.page_allocator) };
    }

    pub fn addOpBytes(*_, alloc: std.mem.Allocator, op_proto: []const u8): !void {
        if (_.ops.buf.len == 0) _.ops.alloc = alloc;
        try _.ops.push(try unsafe { alloc.dupe(u8, op_proto) });
    }

    pub fn opCount(): usize {
        return _.ops.items.len;
    }

    pub fn isEmpty(): bool {
        return _.ops.items.len == 0;
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        let i: usize = 0;
        while (i < _.ops.items.len) {
            unsafe { alloc.free(_.ops.items[i]); }
            i += 1;
        }
        _.ops.deinit();
    }
}

/// Complete LLB solve request submitted to any BuildKit driver (`Moby`, `BuildkitDaemon`, `DockerContainer`).
pub struct DefinitionSolveRequest {
    pub definition: LlbDefinition,
    pub exporter: DefinitionExporter,
    pub options: DefinitionSolveOptions,
    pub build_ref: BuildRef?,

    pub static fn init(definition: LlbDefinition, exporter: DefinitionExporter): DefinitionSolveRequest {
        return DefinitionSolveRequest {
            definition: definition,
            exporter: exporter,
            options: DefinitionSolveOptions.init(),
            build_ref: null,
        };
    }

    pub fn setBuildRef(*_, ref_id: BuildRef) {
        _.build_ref = ref_id;
    }

    pub fn validate(): GrpcError {
        if (_.definition.isEmpty()) {
            return GrpcError.invalidConfig("LLB definition contains zero operations");
        }
        return GrpcError.ok();
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.definition.deinit(alloc);
        _.options.deinit(alloc);
        if (_.build_ref != null) {
            _.build_ref.?.deinit(alloc);
        }
    }
}

/// Result returned by solving an LLB definition on a BuildKit driver.
pub struct DefinitionSolveResult {
    pub build_ref: BuildRef,
    pub exporter_response: ManagedVec<OwnedAttrPair>,

    pub fn getExporterAttr(key: []const u8): ([]const u8)? {
        let i: usize = 0;
        while (i < _.exporter_response.items.len) {
            if (std.mem.eql(u8, _.exporter_response.items[i].key, key)) {
                return _.exporter_response.items[i].value;
            }
            i += 1;
        }
        return null;
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.build_ref.deinit(alloc);
        freeOwnedAttrs(alloc, &_.exporter_response);
    }
}

/// BuildKit driver backend classification.
pub enum DriverKind: u8 {
    Moby,
    BuildkitDaemon,
    DockerContainer,

    pub fn name(): []const u8 {
        if (_ == DriverKind.Moby) return "docker";
        if (_ == DriverKind.BuildkitDaemon) return "remote";
        return "docker-container";
    }
}
