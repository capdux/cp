// BuildKit Control API gRPC client, channel descriptor, Solve/Status/Prune/DiskUsage/Info models.
// Mirrors `crates.io/bollard@0.22.0/src/grpc/driver/channel.rs` and Control RPC handling in `grpc/mod.rs`.

const std = @import("std");
import { ManagedVec } from "cap:col";
import { StringPair } from "../docker_types.cp";
import { GrpcError } from "./error.cp";
import { OwnedAttrPair, CacheOptionsEntry } from "./build.cp";

pub const CONTROL_SERVICE_NAME: []const u8 = "moby.buildkit.v1.Control";
pub const CONTROL_SOLVE_METHOD: []const u8 = "/moby.buildkit.v1.Control/Solve";
pub const CONTROL_STATUS_METHOD: []const u8 = "/moby.buildkit.v1.Control/Status";
pub const CONTROL_SESSION_METHOD: []const u8 = "/moby.buildkit.v1.Control/Session";
pub const CONTROL_LIST_WORKERS_METHOD: []const u8 = "/moby.buildkit.v1.Control/ListWorkers";
pub const CONTROL_INFO_METHOD: []const u8 = "/moby.buildkit.v1.Control/Info";
pub const CONTROL_DISK_USAGE_METHOD: []const u8 = "/moby.buildkit.v1.Control/DiskUsage";
pub const CONTROL_PRUNE_METHOD: []const u8 = "/moby.buildkit.v1.Control/Prune";

/// Endpoint transport kind for a `BuildkitChannel`.
pub enum ChannelEndpointKind: u8 {
    /// Connected to a standalone `buildkitd` over TCP/TLS (`tcp://...` or `https://...`).
    Tcp,
    /// Connected to a local `buildkitd` Unix socket (`unix:///run/buildkit/buildkitd.sock`).
    UnixSocket,
    /// Tunneled over Docker Engine `/grpc` HTTP/2 hijack (`Moby` driver).
    DockerGrpcHijack,
    /// Tunneled over `docker exec <container> buildctl dial-stdio` (`DockerContainer` driver).
    ContainerDialStdio,
}

/// gRPC channel handle to a BuildKit daemon (`BuildkitChannel`).
pub struct BuildkitChannel {
    pub endpoint_kind: ChannelEndpointKind,
    pub endpoint_uri: []u8,
    pub timeout_secs: u64,
    pub max_decoding_message_size: usize,

    pub static fn init(
        alloc: std.mem.Allocator,
        kind: ChannelEndpointKind,
        uri: []const u8,
    ): !BuildkitChannel {
        return BuildkitChannel {
            endpoint_kind: kind,
            endpoint_uri: try unsafe { alloc.dupe(u8, uri) },
            timeout_secs: 300,
            max_decoding_message_size: 16 * 1024 * 1024,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.endpoint_uri.len > 0) {
            unsafe { alloc.free(_.endpoint_uri); }
            _.endpoint_uri = [];
        }
    }
}

/// BuildKit `moby.buildkit.v1.Control/Solve` request descriptor.
pub struct ControlSolveRequest {
    pub ref_id: []const u8,
    pub session_id: []const u8,
    pub frontend: []const u8 = "dockerfile.v0",
    pub exporter: []const u8 = "",
    pub frontend_attrs: []const OwnedAttrPair = [],
    pub exporter_attrs: []const OwnedAttrPair = [],
    pub cache_imports: []const CacheOptionsEntry = [],
    pub cache_exports: []const CacheOptionsEntry = [],
    pub entitlements: []const []const u8 = [],
    pub has_definition: bool = false,
}

/// BuildKit `moby.buildkit.v1.Control/Solve` response descriptor.
pub struct ControlSolveResponse {
    pub exporter_response: ManagedVec<OwnedAttrPair>,

    pub static fn init(): ControlSolveResponse {
        return ControlSolveResponse {
            exporter_response: ManagedVec<OwnedAttrPair>.init(std.heap.page_allocator),
        };
    }

    pub fn getAttr(key: []const u8): ([]const u8)? {
        let i: usize = 0;
        while (i < _.exporter_response.items.len) {
            if (std.mem.eql(u8, _.exporter_response.items[i].key, key)) {
                return _.exporter_response.items[i].value;
            }
            i += 1;
        }
        return null;
    }

    pub fn containerImageDigest(): ([]const u8)? {
        return _.getAttr("containerimage.digest");
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        let i: usize = 0;
        while (i < _.exporter_response.items.len) {
            unsafe { alloc.free(_.exporter_response.items[i].key); }
            unsafe { alloc.free(_.exporter_response.items[i].value); }
            i += 1;
        }
        _.exporter_response.deinit();
    }
}

/// Vertex execution record streamed by `moby.buildkit.v1.Control/Status`.
pub struct StatusVertex {
    pub digest: []const u8 = "",
    pub name: []const u8 = "",
    pub cached: bool = false,
    pub started_unix_ns: i64? = null,
    pub completed_unix_ns: i64? = null,
    pub error_msg: ([]const u8)? = null,

    pub fn isCompleted(): bool {
        return _.completed_unix_ns != null;
    }

    pub fn hasError(): bool {
        if (e := _.error_msg) return e.len > 0;
        return false;
    }

    pub fn durationMs(): i64? {
        const s = _.started_unix_ns orelse return null;
        const c = _.completed_unix_ns orelse return null;
        if (c < s) return 0;
        return @divTrunc(c - s, 1_000_000);
    }
}

/// Progress update on an individual BuildKit vertex (e.g. layer download or cache export).
pub struct StatusVertexProgress {
    pub id: []const u8 = "",
    pub vertex_digest: []const u8 = "",
    pub name: []const u8 = "",
    pub current: i64 = 0,
    pub total: i64 = 0,

    pub fn percentComplete(): f64 {
        if (_.total <= 0) return 0.0;
        return (f64(_.current) * 100.0) / f64(_.total);
    }
}

/// Log line emitted by a BuildKit build vertex (`stream = 1` stdout, `stream = 2` stderr).
pub struct StatusVertexLog {
    pub vertex_digest: []const u8 = "",
    pub stream: i64 = 1,
    pub msg: []const u8 = "",
}

/// BuildKit `StatusResponse` frame aggregating vertex states, progress items, and logs.
pub struct BuildkitStatusUpdate {
    pub vertexes: ManagedVec<StatusVertex>,
    pub statuses: ManagedVec<StatusVertexProgress>,
    pub logs: ManagedVec<StatusVertexLog>,

    pub static fn init(): BuildkitStatusUpdate {
        return BuildkitStatusUpdate {
            vertexes: ManagedVec<StatusVertex>.init(std.heap.page_allocator),
            statuses: ManagedVec<StatusVertexProgress>.init(std.heap.page_allocator),
            logs: ManagedVec<StatusVertexLog>.init(std.heap.page_allocator),
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        * = alloc;
        _.vertexes.deinit();
        _.statuses.deinit();
        _.logs.deinit();
    }
}

/// BuildKit worker metadata returned by `ListWorkers`.
pub struct BuildkitWorkerRecord {
    pub id: []const u8 = "",
    pub labels: []const StringPair = [],
    pub platforms: []const []const u8 = [],
    pub buildkit_version: []const u8 = "",
}

/// BuildKit daemon info returned by `Info`.
pub struct BuildkitDaemonInfo {
    pub package: []const u8 = "",
    pub version: []const u8 = "",
    pub revision: []const u8 = "",
}

/// Disk usage query options for `moby.buildkit.v1.Control/DiskUsage`.
pub struct BuildkitDiskUsageOptions {
    pub filter: []const []const u8 = [],
}

/// Disk usage record returned by `moby.buildkit.v1.Control/DiskUsage`.
pub struct BuildkitUsageRecord {
    pub id: []const u8 = "",
    pub mutable: bool = false,
    pub in_use: bool = false,
    pub size: i64 = 0,
    pub description: []const u8 = "",
    pub usage_count: i64 = 0,
    pub shared: bool = false,
}

/// Cache prune options for `moby.buildkit.v1.Control/Prune`.
pub struct BuildkitPruneOptions {
    pub filter: []const []const u8 = [],
    pub all: bool = false,
    pub keep_duration_ns: i64 = 0,
    pub keep_bytes: i64 = 0,
}

/// High-level BuildKit Control API client bound to a `BuildkitChannel`.
pub struct BuildkitControlClient {
    pub channel: BuildkitChannel,

    pub static fn init(channel: BuildkitChannel): BuildkitControlClient {
        return BuildkitControlClient { channel: channel };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.channel.deinit(alloc);
    }

    /// Validate a `ControlSolveRequest` before dispatching over gRPC.
    pub fn validateSolveRequest(req: *const ControlSolveRequest): GrpcError {
        if (req.ref_id.len == 0) {
            return GrpcError.invalidConfig("SolveRequest requires a non-empty build ref");
        }
        if (req.session_id.len == 0) {
            return GrpcError.invalidConfig("SolveRequest requires a non-empty session id");
        }
        if (!req.has_definition && req.frontend.len == 0) {
            return GrpcError.invalidConfig("SolveRequest requires either an LLB definition or a frontend");
        }
        return GrpcError.ok();
    }

    pub fn endpointUri(): []const u8 {
        return _.channel.endpoint_uri;
    }
}
