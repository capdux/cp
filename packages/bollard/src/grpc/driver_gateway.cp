// BuildKit LLB Gateway protocol (`moby.buildkit.v1.frontend.LLBBridge`):
// frontend solve, image config resolution, file stat/read/readdir, and container exec mounts.
// Mirrors `crates.io/bollard@0.22.0/src/grpc/driver/gateway.rs`.

const std = @import("std");
import { ManagedVec } from "cap:col";
import { StringPair } from "../docker_types.cp";
import { GrpcError } from "./error.cp";
import { ImageBuildPlatform, OwnedAttrPair, freeOwnedAttrs } from "./build.cp";
import { LlbDefinition } from "./driver_types.cp";

pub const GATEWAY_SERVICE_NAME: []const u8 = "moby.buildkit.v1.frontend.LLBBridge";
pub const GATEWAY_RESOLVE_IMAGE_CONFIG_METHOD: []const u8 = "/moby.buildkit.v1.frontend.LLBBridge/ResolveImageConfig";
pub const GATEWAY_SOLVE_METHOD: []const u8 = "/moby.buildkit.v1.frontend.LLBBridge/Solve";
pub const GATEWAY_READ_FILE_METHOD: []const u8 = "/moby.buildkit.v1.frontend.LLBBridge/ReadFile";
pub const GATEWAY_STAT_FILE_METHOD: []const u8 = "/moby.buildkit.v1.frontend.LLBBridge/StatFile";
pub const GATEWAY_READ_DIR_METHOD: []const u8 = "/moby.buildkit.v1.frontend.LLBBridge/ReadDir";
pub const GATEWAY_PING_METHOD: []const u8 = "/moby.buildkit.v1.frontend.LLBBridge/Ping";
pub const GATEWAY_NEW_CONTAINER_METHOD: []const u8 = "/moby.buildkit.v1.frontend.LLBBridge/NewContainer";
pub const GATEWAY_RELEASE_CONTAINER_METHOD: []const u8 = "/moby.buildkit.v1.frontend.LLBBridge/ReleaseContainer";
pub const GATEWAY_EXEC_PROCESS_METHOD: []const u8 = "/moby.buildkit.v1.frontend.LLBBridge/ExecProcess";

/// Image resolution mode for `ResolveImageConfig`.
pub enum GatewayResolveMode: u8 {
    Default,
    ForcePull,
    PreferLocal,

    pub fn asStr(): []const u8 {
        if (_ == GatewayResolveMode.ForcePull) return "pull";
        if (_ == GatewayResolveMode.PreferLocal) return "local";
        return "default";
    }
}

/// Request for `LLBBridge.ResolveImageConfig`.
pub struct GatewayResolveImageConfigRequest {
    pub image_ref: []const u8,
    pub platform: ImageBuildPlatform? = null,
    pub resolve_mode: GatewayResolveMode = GatewayResolveMode.Default,
    pub log_name: ([]const u8)? = null,

    pub static fn init(image_ref: []const u8): GatewayResolveImageConfigRequest {
        return GatewayResolveImageConfigRequest { image_ref: image_ref };
    }
}

/// Response from `LLBBridge.ResolveImageConfig`.
pub struct GatewayResolveImageConfigResponse {
    pub digest: []u8,
    pub config_json: []u8,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.digest.len > 0) unsafe { alloc.free(_.digest); }
        if (_.config_json.len > 0) unsafe { alloc.free(_.config_json); }
        _.digest = [];
        _.config_json = [];
    }
}

/// Request for `LLBBridge.ReadFile`.
pub struct GatewayReadFileRequest {
    pub ref_id: []const u8,
    pub file_path: []const u8,
    pub offset: i64 = 0,
    pub length: i64 = 0,
}

/// Request for `LLBBridge.StatFile`.
pub struct GatewayStatFileRequest {
    pub ref_id: []const u8,
    pub path: []const u8,
    pub follow_links: bool = true,
}

/// Request for `LLBBridge.ReadDir`.
pub struct GatewayReadDirRequest {
    pub ref_id: []const u8,
    pub path: []const u8,
    pub include_pattern: ([]const u8)? = null,
}

/// Mount type inside a BuildKit gateway container (`NewContainer`).
pub enum GatewayMountType: u8 {
    Bind = 0,
    Secret = 1,
    Ssh = 2,
    Cache = 3,
    Tmpfs = 4,
}

/// Mount specification attached to a Gateway `NewContainer` request.
pub struct GatewayMount {
    pub input_ref: []const u8 = "",
    pub dest: []const u8 = "/",
    pub selector: []const u8 = "",
    pub readonly: bool = false,
    pub mount_type: GatewayMountType = GatewayMountType.Bind,
}

/// Request for `LLBBridge.NewContainer`.
pub struct GatewayNewContainerRequest {
    pub container_id: []const u8,
    pub mounts: []const GatewayMount = [],
    pub network_mode: []const u8 = "default",
    pub platform: ImageBuildPlatform? = null,
}

/// Process start request for `LLBBridge.ExecProcess`.
pub struct GatewayExecRequest {
    pub container_id: []const u8,
    pub process_id: []const u8,
    pub args: []const []const u8 = [],
    pub env: []const []const u8 = [],
    pub cwd: []const u8 = "/",
    pub user: ([]const u8)? = null,
    pub tty: bool = false,
}

/// Solve request dispatched inside a BuildKit Gateway frontend callback (`LLBBridge.Solve`).
pub struct GatewaySolveRequest {
    pub definition: LlbDefinition?,
    pub frontend: ([]const u8)? = null,
    pub frontend_opt: []const StringPair = [],
    pub allow_result_return: bool = true,
    pub allow_result_array_ref: bool = false,
    pub evaluate: bool = false,

    pub fn validate(): GrpcError {
        if (_.definition == null && _.frontend == null) {
            return GrpcError.gatewayError("GatewaySolveRequest requires either an LLB definition or a frontend");
        }
        return GrpcError.ok();
    }
}

/// Result returned by a BuildKit Gateway frontend invocation.
pub struct GatewayResult {
    pub ref_id: ([]u8)? = null,
    pub metadata: ManagedVec<OwnedAttrPair>,
    pub multi_platform_refs: ManagedVec<OwnedAttrPair>,

    pub static fn init(): GatewayResult {
        return GatewayResult {
            ref_id: null,
            metadata: ManagedVec<OwnedAttrPair>.init(std.heap.page_allocator),
            multi_platform_refs: ManagedVec<OwnedAttrPair>.init(std.heap.page_allocator),
        };
    }

    pub fn setRef(*_, alloc: std.mem.Allocator, ref_id: []const u8): !void {
        if (old := _.ref_id) unsafe { alloc.free(old); }
        _.ref_id = try unsafe { alloc.dupe(u8, ref_id) };
    }

    pub fn addMetadata(*_, alloc: std.mem.Allocator, key: []const u8, value: []const u8): !void {
        if (_.metadata.buf.len == 0) _.metadata.alloc = alloc;
        try _.metadata.push(OwnedAttrPair {
            key: try unsafe { alloc.dupe(u8, key) },
            value: try unsafe { alloc.dupe(u8, value) },
        });
    }

    pub fn addPlatformRef(*_, alloc: std.mem.Allocator, platform: []const u8, ref_id: []const u8): !void {
        if (_.multi_platform_refs.buf.len == 0) _.multi_platform_refs.alloc = alloc;
        try _.multi_platform_refs.push(OwnedAttrPair {
            key: try unsafe { alloc.dupe(u8, platform) },
            value: try unsafe { alloc.dupe(u8, ref_id) },
        });
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (r := _.ref_id) unsafe { alloc.free(r); }
        _.ref_id = null;
        freeOwnedAttrs(alloc, &_.metadata);
        freeOwnedAttrs(alloc, &_.multi_platform_refs);
    }
}

/// Gateway frontend execution context exposing build options, capabilities, and LLBBridge metadata.
pub struct GatewayContext {
    pub build_id: []u8,
    pub session_id: []u8,
    pub opts: ManagedVec<OwnedAttrPair>,
    pub active_containers: usize,

    pub static fn init(alloc: std.mem.Allocator, build_id: []const u8, session_id: []const u8): !GatewayContext {
        return GatewayContext {
            build_id: try unsafe { alloc.dupe(u8, build_id) },
            session_id: try unsafe { alloc.dupe(u8, session_id) },
            opts: ManagedVec<OwnedAttrPair>.init(alloc),
            active_containers: 0,
        };
    }

    pub fn setOpt(*_, alloc: std.mem.Allocator, key: []const u8, value: []const u8): !void {
        if (_.opts.buf.len == 0) _.opts.alloc = alloc;
        try _.opts.push(OwnedAttrPair {
            key: try unsafe { alloc.dupe(u8, key) },
            value: try unsafe { alloc.dupe(u8, value) },
        });
    }

    pub fn getOpt(key: []const u8): ([]const u8)? {
        let i: usize = 0;
        while (i < _.opts.items.len) {
            if (std.mem.eql(u8, _.opts.items[i].key, key)) {
                return _.opts.items[i].value;
            }
            i += 1;
        }
        return null;
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.build_id.len > 0) unsafe { alloc.free(_.build_id); }
        if (_.session_id.len > 0) unsafe { alloc.free(_.session_id); }
        freeOwnedAttrs(alloc, &_.opts);
    }
}
