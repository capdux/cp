// Protobuf & gRPC definitions for `moby.buildkit.v1`
// 1:1 port from crates.io/bollard-buildkit-proto@0.10.0/src/generated/moby.buildkit.v1.rs

const std = @import("std");
import { ProtoKeyValue, GrpcMethodDescriptor, ProtoWriter } from "./proto_wire.cp";

pub const PACKAGE_MOBY_BUILDKIT_V1: []const u8 = "moby.buildkit.v1";

pub enum ControlBuildHistoryEventType {
    Started,
    Complete,
    Deleted,

    pub static fn default(): ControlBuildHistoryEventType {
        return ControlBuildHistoryEventType.Started;
    }

    pub fn toI32(): i32 {
        switch (_) {
            ControlBuildHistoryEventType.Started => return 0,
            ControlBuildHistoryEventType.Complete => return 1,
            ControlBuildHistoryEventType.Deleted => return 2,
        }
    }

    pub static fn fromI32(val: i32): ControlBuildHistoryEventType? {
        switch (val) {
            0 => return ControlBuildHistoryEventType.Started,
            1 => return ControlBuildHistoryEventType.Complete,
            2 => return ControlBuildHistoryEventType.Deleted,
            else => return null,
        }
    }

    pub fn asStrName(): []const u8 {
        switch (_) {
            ControlBuildHistoryEventType.Started => return "Started",
            ControlBuildHistoryEventType.Complete => return "Complete",
            ControlBuildHistoryEventType.Deleted => return "Deleted",
        }
    }
}

pub struct ControlPruneRequest {
    pub filter: []const []const u8;
    pub all: bool;
    pub keep_duration: i64;
    pub reserved_space: i64;
    pub max_used_space: i64;
    pub min_free_space: i64;

    pub static fn default(): ControlPruneRequest {
        return ControlPruneRequest{
            .filter = &.{},
            .all = false,
            .keep_duration = 0,
            .reserved_space = 0,
            .max_used_space = 0,
            .min_free_space = 0,
        };
    }

    pub static fn protoFullName(): []const u8 {
        return "moby.buildkit.v1.PruneRequest";
    }

    pub static fn fieldCount(): usize {
        return 6;
    }

    pub fn encodeMinimalAlloc(alloc: std.mem.Allocator): ![]u8 {
        let w = ProtoWriter.init();
        defer w.deinit(alloc);
        try w.writeBoolField(alloc, 2, _.all);
        try w.writeInt64Field(alloc, 3, _.keep_duration);
        try w.writeInt64Field(alloc, 4, _.reserved_space);
        try w.writeInt64Field(alloc, 5, _.max_used_space);
        try w.writeInt64Field(alloc, 6, _.min_free_space);
        return try w.toOwnedSlice(alloc);
    }
}

pub struct ControlDiskUsageRequest {
    pub filter: []const []const u8;
    pub age_limit: i64;

    pub static fn default(): ControlDiskUsageRequest {
        return ControlDiskUsageRequest{
            .filter = &.{},
            .age_limit = 0,
        };
    }

    pub static fn protoFullName(): []const u8 {
        return "moby.buildkit.v1.DiskUsageRequest";
    }

    pub static fn fieldCount(): usize {
        return 2;
    }

    pub fn encodeMinimalAlloc(alloc: std.mem.Allocator): ![]u8 {
        let w = ProtoWriter.init();
        defer w.deinit(alloc);
        try w.writeInt64Field(alloc, 2, _.age_limit);
        return try w.toOwnedSlice(alloc);
    }
}

pub struct ControlDiskUsageResponse {
    pub record: []const []const u8;

    pub static fn default(): ControlDiskUsageResponse {
        return ControlDiskUsageResponse{
            .record = &.{},
        };
    }

    pub static fn protoFullName(): []const u8 {
        return "moby.buildkit.v1.DiskUsageResponse";
    }

    pub static fn fieldCount(): usize {
        return 1;
    }

    pub fn encodeMinimalAlloc(alloc: std.mem.Allocator): ![]u8 {
        let w = ProtoWriter.init();
        defer w.deinit(alloc);
        * = _;
        return try w.toOwnedSlice(alloc);
    }
}

pub struct ControlUsageRecord {
    pub id: []const u8;
    pub mutable: bool;
    pub in_use: bool;
    pub size: i64;
    pub parent: []const u8;
    pub created_at: ([]const u8)?;
    pub last_used_at: ([]const u8)?;
    pub usage_count: i64;
    pub description: []const u8;
    pub record_type: []const u8;
    pub shared: bool;
    pub parents: []const []const u8;

    pub static fn default(): ControlUsageRecord {
        return ControlUsageRecord{
            .id = "",
            .mutable = false,
            .in_use = false,
            .size = 0,
            .parent = "",
            .created_at = null,
            .last_used_at = null,
            .usage_count = 0,
            .description = "",
            .record_type = "",
            .shared = false,
            .parents = &.{},
        };
    }

    pub static fn protoFullName(): []const u8 {
        return "moby.buildkit.v1.UsageRecord";
    }

    pub static fn fieldCount(): usize {
        return 12;
    }

    pub fn encodeMinimalAlloc(alloc: std.mem.Allocator): ![]u8 {
        let w = ProtoWriter.init();
        defer w.deinit(alloc);
        try w.writeStringField(alloc, 1, _.id);
        try w.writeBoolField(alloc, 2, _.mutable);
        try w.writeBoolField(alloc, 3, _.in_use);
        try w.writeInt64Field(alloc, 4, _.size);
        try w.writeStringField(alloc, 5, _.parent);
        try w.writeInt64Field(alloc, 8, _.usage_count);
        try w.writeStringField(alloc, 9, _.description);
        try w.writeStringField(alloc, 10, _.record_type);
        try w.writeBoolField(alloc, 11, _.shared);
        return try w.toOwnedSlice(alloc);
    }
}

pub struct ControlSolveRequest {
    pub ref_: []const u8;
    pub definition: ([]const u8)?;
    /// ExporterDeprecated and ExporterAttrsDeprecated are deprecated in favor
    /// of the new Exporters. If these fields are set, then they will be
    /// appended to the Exporters field if Exporters was not explicitly set.
    pub exporter_deprecated: []const u8;
    pub exporter_attrs_deprecated: []const ProtoKeyValue;
    pub session: []const u8;
    pub frontend: []const u8;
    pub frontend_attrs: []const ProtoKeyValue;
    pub cache: ([]const u8)?;
    pub entitlements: []const []const u8;
    pub frontend_inputs: []const ProtoKeyValue;
    /// Internal builds are not recorded in build history
    pub internal: bool;
    pub source_policy: ([]const u8)?;
    pub exporters: []const []const u8;
    pub enable_session_exporter: bool;
    pub source_policy_session: []const u8;
    pub compatibility_version: i64;
    pub proxy_network: bool;

    pub static fn default(): ControlSolveRequest {
        return ControlSolveRequest{
            .ref_ = "",
            .definition = null,
            .exporter_deprecated = "",
            .exporter_attrs_deprecated = &.{},
            .session = "",
            .frontend = "",
            .frontend_attrs = &.{},
            .cache = null,
            .entitlements = &.{},
            .frontend_inputs = &.{},
            .internal = false,
            .source_policy = null,
            .exporters = &.{},
            .enable_session_exporter = false,
            .source_policy_session = "",
            .compatibility_version = 0,
            .proxy_network = false,
        };
    }

    pub static fn protoFullName(): []const u8 {
        return "moby.buildkit.v1.SolveRequest";
    }

    pub static fn fieldCount(): usize {
        return 17;
    }

    pub fn encodeMinimalAlloc(alloc: std.mem.Allocator): ![]u8 {
        let w = ProtoWriter.init();
        defer w.deinit(alloc);
        try w.writeStringField(alloc, 1, _.ref_);
        try w.writeStringField(alloc, 3, _.exporter_deprecated);
        try w.writeStringField(alloc, 5, _.session);
        try w.writeStringField(alloc, 6, _.frontend);
        try w.writeBoolField(alloc, 11, _.internal);
        try w.writeBoolField(alloc, 14, _.enable_session_exporter);
        try w.writeStringField(alloc, 15, _.source_policy_session);
        try w.writeInt64Field(alloc, 16, _.compatibility_version);
        try w.writeBoolField(alloc, 17, _.proxy_network);
        return try w.toOwnedSlice(alloc);
    }
}

pub struct ControlCacheOptions {
    /// ExportRefDeprecated is deprecated in favor or the new Exports since BuildKit v0.4.0.
    /// When ExportRefDeprecated is set, the solver appends
    /// {.Type = "registry", .Attrs = ExportAttrs.add("ref", ExportRef)}
    /// to Exports for compatibility. (planned to be removed)
    pub export_ref_deprecated: []const u8;
    /// ImportRefsDeprecated is deprecated in favor or the new Imports since BuildKit v0.4.0.
    /// When ImportRefsDeprecated is set, the solver appends
    /// {.Type = "registry", .Attrs = {"ref": importRef}}
    /// for each of the ImportRefs entry to Imports for compatibility. (planned to be removed)
    pub import_refs_deprecated: []const []const u8;
    /// ExportAttrsDeprecated is deprecated since BuildKit v0.4.0.
    /// See the description of ExportRefDeprecated.
    pub export_attrs_deprecated: []const ProtoKeyValue;
    /// Exports was introduced in BuildKit v0.4.0.
    pub exports: []const []const u8;
    /// Imports was introduced in BuildKit v0.4.0.
    pub imports: []const []const u8;

    pub static fn default(): ControlCacheOptions {
        return ControlCacheOptions{
            .export_ref_deprecated = "",
            .import_refs_deprecated = &.{},
            .export_attrs_deprecated = &.{},
            .exports = &.{},
            .imports = &.{},
        };
    }

    pub static fn protoFullName(): []const u8 {
        return "moby.buildkit.v1.CacheOptions";
    }

    pub static fn fieldCount(): usize {
        return 5;
    }

    pub fn encodeMinimalAlloc(alloc: std.mem.Allocator): ![]u8 {
        let w = ProtoWriter.init();
        defer w.deinit(alloc);
        try w.writeStringField(alloc, 1, _.export_ref_deprecated);
        return try w.toOwnedSlice(alloc);
    }
}

pub struct ControlCacheOptionsEntry {
    /// Type is like "registry" or "local"
    pub type_: []const u8;
    /// Attrs are like mode=(min,max), ref=example.com:5000/foo/bar .
    /// See cache importer/exporter implementations' documentation.
    pub attrs: []const ProtoKeyValue;

    pub static fn default(): ControlCacheOptionsEntry {
        return ControlCacheOptionsEntry{
            .type_ = "",
            .attrs = &.{},
        };
    }

    pub static fn protoFullName(): []const u8 {
        return "moby.buildkit.v1.CacheOptionsEntry";
    }

    pub static fn fieldCount(): usize {
        return 2;
    }

    pub fn encodeMinimalAlloc(alloc: std.mem.Allocator): ![]u8 {
        let w = ProtoWriter.init();
        defer w.deinit(alloc);
        try w.writeStringField(alloc, 1, _.type_);
        return try w.toOwnedSlice(alloc);
    }
}

pub struct ControlSolveResponse {
    pub exporter_response: []const ProtoKeyValue;

    pub static fn default(): ControlSolveResponse {
        return ControlSolveResponse{
            .exporter_response = &.{},
        };
    }

    pub static fn protoFullName(): []const u8 {
        return "moby.buildkit.v1.SolveResponse";
    }

    pub static fn fieldCount(): usize {
        return 1;
    }

    pub fn encodeMinimalAlloc(alloc: std.mem.Allocator): ![]u8 {
        let w = ProtoWriter.init();
        defer w.deinit(alloc);
        * = _;
        return try w.toOwnedSlice(alloc);
    }
}

pub struct ControlStatusRequest {
    pub ref_: []const u8;

    pub static fn default(): ControlStatusRequest {
        return ControlStatusRequest{
            .ref_ = "",
        };
    }

    pub static fn protoFullName(): []const u8 {
        return "moby.buildkit.v1.StatusRequest";
    }

    pub static fn fieldCount(): usize {
        return 1;
    }

    pub fn encodeMinimalAlloc(alloc: std.mem.Allocator): ![]u8 {
        let w = ProtoWriter.init();
        defer w.deinit(alloc);
        try w.writeStringField(alloc, 1, _.ref_);
        return try w.toOwnedSlice(alloc);
    }
}

pub struct ControlStatusResponse {
    pub vertexes: []const []const u8;
    pub statuses: []const []const u8;
    pub logs: []const []const u8;
    pub warnings: []const []const u8;

    pub static fn default(): ControlStatusResponse {
        return ControlStatusResponse{
            .vertexes = &.{},
            .statuses = &.{},
            .logs = &.{},
            .warnings = &.{},
        };
    }

    pub static fn protoFullName(): []const u8 {
        return "moby.buildkit.v1.StatusResponse";
    }

    pub static fn fieldCount(): usize {
        return 4;
    }

    pub fn encodeMinimalAlloc(alloc: std.mem.Allocator): ![]u8 {
        let w = ProtoWriter.init();
        defer w.deinit(alloc);
        * = _;
        return try w.toOwnedSlice(alloc);
    }
}

pub struct ControlVertex {
    pub digest: []const u8;
    pub inputs: []const []const u8;
    pub name: []const u8;
    pub cached: bool;
    pub started: ([]const u8)?;
    pub completed: ([]const u8)?;
    /// typed errors?
    pub error_: []const u8;
    pub progress_group: ([]const u8)?;

    pub static fn default(): ControlVertex {
        return ControlVertex{
            .digest = "",
            .inputs = &.{},
            .name = "",
            .cached = false,
            .started = null,
            .completed = null,
            .error_ = "",
            .progress_group = null,
        };
    }

    pub static fn protoFullName(): []const u8 {
        return "moby.buildkit.v1.Vertex";
    }

    pub static fn fieldCount(): usize {
        return 8;
    }

    pub fn encodeMinimalAlloc(alloc: std.mem.Allocator): ![]u8 {
        let w = ProtoWriter.init();
        defer w.deinit(alloc);
        try w.writeStringField(alloc, 1, _.digest);
        try w.writeStringField(alloc, 3, _.name);
        try w.writeBoolField(alloc, 4, _.cached);
        try w.writeStringField(alloc, 7, _.error_);
        return try w.toOwnedSlice(alloc);
    }
}

pub struct ControlVertexStatus {
    pub id: []const u8;
    pub vertex: []const u8;
    pub name: []const u8;
    pub current: i64;
    pub total: i64;
    pub timestamp: ([]const u8)?;
    pub started: ([]const u8)?;
    pub completed: ([]const u8)?;

    pub static fn default(): ControlVertexStatus {
        return ControlVertexStatus{
            .id = "",
            .vertex = "",
            .name = "",
            .current = 0,
            .total = 0,
            .timestamp = null,
            .started = null,
            .completed = null,
        };
    }

    pub static fn protoFullName(): []const u8 {
        return "moby.buildkit.v1.VertexStatus";
    }

    pub static fn fieldCount(): usize {
        return 8;
    }

    pub fn encodeMinimalAlloc(alloc: std.mem.Allocator): ![]u8 {
        let w = ProtoWriter.init();
        defer w.deinit(alloc);
        try w.writeStringField(alloc, 1, _.id);
        try w.writeStringField(alloc, 2, _.vertex);
        try w.writeStringField(alloc, 3, _.name);
        try w.writeInt64Field(alloc, 4, _.current);
        try w.writeInt64Field(alloc, 5, _.total);
        return try w.toOwnedSlice(alloc);
    }
}

pub struct ControlVertexLog {
    pub vertex: []const u8;
    pub timestamp: ([]const u8)?;
    pub stream: i64;
    pub msg: []const u8;

    pub static fn default(): ControlVertexLog {
        return ControlVertexLog{
            .vertex = "",
            .timestamp = null,
            .stream = 0,
            .msg = "",
        };
    }

    pub static fn protoFullName(): []const u8 {
        return "moby.buildkit.v1.VertexLog";
    }

    pub static fn fieldCount(): usize {
        return 4;
    }

    pub fn encodeMinimalAlloc(alloc: std.mem.Allocator): ![]u8 {
        let w = ProtoWriter.init();
        defer w.deinit(alloc);
        try w.writeStringField(alloc, 1, _.vertex);
        try w.writeInt64Field(alloc, 3, _.stream);
        try w.writeStringField(alloc, 4, _.msg);
        return try w.toOwnedSlice(alloc);
    }
}

pub struct ControlVertexWarning {
    pub vertex: []const u8;
    pub level: i64;
    pub short: []const u8;
    pub detail: []const []const u8;
    pub url: []const u8;
    pub info: ([]const u8)?;
    pub ranges: []const []const u8;

    pub static fn default(): ControlVertexWarning {
        return ControlVertexWarning{
            .vertex = "",
            .level = 0,
            .short = "",
            .detail = &.{},
            .url = "",
            .info = null,
            .ranges = &.{},
        };
    }

    pub static fn protoFullName(): []const u8 {
        return "moby.buildkit.v1.VertexWarning";
    }

    pub static fn fieldCount(): usize {
        return 7;
    }

    pub fn encodeMinimalAlloc(alloc: std.mem.Allocator): ![]u8 {
        let w = ProtoWriter.init();
        defer w.deinit(alloc);
        try w.writeStringField(alloc, 1, _.vertex);
        try w.writeInt64Field(alloc, 2, _.level);
        try w.writeStringField(alloc, 3, _.short);
        try w.writeStringField(alloc, 5, _.url);
        return try w.toOwnedSlice(alloc);
    }
}

pub struct ControlBytesMessage {
    pub data: []const u8;

    pub static fn default(): ControlBytesMessage {
        return ControlBytesMessage{
            .data = "",
        };
    }

    pub static fn protoFullName(): []const u8 {
        return "moby.buildkit.v1.BytesMessage";
    }

    pub static fn fieldCount(): usize {
        return 1;
    }

    pub fn encodeMinimalAlloc(alloc: std.mem.Allocator): ![]u8 {
        let w = ProtoWriter.init();
        defer w.deinit(alloc);
        try w.writeStringField(alloc, 1, _.data);
        return try w.toOwnedSlice(alloc);
    }
}

pub struct ControlListWorkersRequest {
    /// containerd style
    pub filter: []const []const u8;

    pub static fn default(): ControlListWorkersRequest {
        return ControlListWorkersRequest{
            .filter = &.{},
        };
    }

    pub static fn protoFullName(): []const u8 {
        return "moby.buildkit.v1.ListWorkersRequest";
    }

    pub static fn fieldCount(): usize {
        return 1;
    }

    pub fn encodeMinimalAlloc(alloc: std.mem.Allocator): ![]u8 {
        let w = ProtoWriter.init();
        defer w.deinit(alloc);
        * = _;
        return try w.toOwnedSlice(alloc);
    }
}

pub struct ControlListWorkersResponse {
    pub record: []const []const u8;

    pub static fn default(): ControlListWorkersResponse {
        return ControlListWorkersResponse{
            .record = &.{},
        };
    }

    pub static fn protoFullName(): []const u8 {
        return "moby.buildkit.v1.ListWorkersResponse";
    }

    pub static fn fieldCount(): usize {
        return 1;
    }

    pub fn encodeMinimalAlloc(alloc: std.mem.Allocator): ![]u8 {
        let w = ProtoWriter.init();
        defer w.deinit(alloc);
        * = _;
        return try w.toOwnedSlice(alloc);
    }
}

pub struct ControlInfoRequest {
    pub buildkit_version: ([]const u8)?;

    pub static fn default(): ControlInfoRequest {
        return ControlInfoRequest{
            .buildkit_version = null,
        };
    }

    pub static fn protoFullName(): []const u8 {
        return "moby.buildkit.v1.InfoRequest";
    }

    pub static fn fieldCount(): usize {
        return 1;
    }

    pub fn encodeMinimalAlloc(alloc: std.mem.Allocator): ![]u8 {
        let w = ProtoWriter.init();
        defer w.deinit(alloc);
        * = _;
        return try w.toOwnedSlice(alloc);
    }
}

pub struct ControlBuildHistoryRequest {
    pub active_only: bool;
    pub ref_: []const u8;
    pub early_exit: bool;
    pub filter: []const []const u8;
    pub limit: i32;

    pub static fn default(): ControlBuildHistoryRequest {
        return ControlBuildHistoryRequest{
            .active_only = false,
            .ref_ = "",
            .early_exit = false,
            .filter = &.{},
            .limit = 0,
        };
    }

    pub static fn protoFullName(): []const u8 {
        return "moby.buildkit.v1.BuildHistoryRequest";
    }

    pub static fn fieldCount(): usize {
        return 5;
    }

    pub fn encodeMinimalAlloc(alloc: std.mem.Allocator): ![]u8 {
        let w = ProtoWriter.init();
        defer w.deinit(alloc);
        try w.writeBoolField(alloc, 1, _.active_only);
        try w.writeStringField(alloc, 2, _.ref_);
        try w.writeBoolField(alloc, 3, _.early_exit);
        try w.writeInt32Field(alloc, 5, _.limit);
        return try w.toOwnedSlice(alloc);
    }
}

pub struct ControlBuildHistoryEvent {
    pub type_: i32;
    pub record: ([]const u8)?;

    pub static fn default(): ControlBuildHistoryEvent {
        return ControlBuildHistoryEvent{
            .type_ = 0,
            .record = null,
        };
    }

    pub static fn protoFullName(): []const u8 {
        return "moby.buildkit.v1.BuildHistoryEvent";
    }

    pub static fn fieldCount(): usize {
        return 2;
    }

    pub fn encodeMinimalAlloc(alloc: std.mem.Allocator): ![]u8 {
        let w = ProtoWriter.init();
        defer w.deinit(alloc);
        try w.writeInt32Field(alloc, 1, _.type_);
        return try w.toOwnedSlice(alloc);
    }
}

pub struct ControlBuildHistoryRecord {
    pub ref_: []const u8;
    pub frontend: []const u8;
    pub frontend_attrs: []const ProtoKeyValue;
    pub exporters: []const []const u8;
    pub error_: ([]const u8)?;
    pub created_at: ([]const u8)?;
    pub completed_at: ([]const u8)?;
    pub logs: ([]const u8)?;
    pub exporter_response: []const ProtoKeyValue;
    pub result: ([]const u8)?;
    pub results: []const ProtoKeyValue;
    pub generation: i32;
    pub trace: ([]const u8)?;
    pub pinned: bool;
    pub num_cached_steps: i32;
    pub num_total_steps: i32;
    pub num_completed_steps: i32;
    pub external_error: ([]const u8)?;
    /// TODO: tags
    /// TODO: unclipped logs
    pub num_warnings: i32;

    pub static fn default(): ControlBuildHistoryRecord {
        return ControlBuildHistoryRecord{
            .ref_ = "",
            .frontend = "",
            .frontend_attrs = &.{},
            .exporters = &.{},
            .error_ = null,
            .created_at = null,
            .completed_at = null,
            .logs = null,
            .exporter_response = &.{},
            .result = null,
            .results = &.{},
            .generation = 0,
            .trace = null,
            .pinned = false,
            .num_cached_steps = 0,
            .num_total_steps = 0,
            .num_completed_steps = 0,
            .external_error = null,
            .num_warnings = 0,
        };
    }

    pub static fn protoFullName(): []const u8 {
        return "moby.buildkit.v1.BuildHistoryRecord";
    }

    pub static fn fieldCount(): usize {
        return 19;
    }

    pub fn encodeMinimalAlloc(alloc: std.mem.Allocator): ![]u8 {
        let w = ProtoWriter.init();
        defer w.deinit(alloc);
        try w.writeStringField(alloc, 1, _.ref_);
        try w.writeStringField(alloc, 2, _.frontend);
        try w.writeInt32Field(alloc, 12, _.generation);
        try w.writeBoolField(alloc, 14, _.pinned);
        try w.writeInt32Field(alloc, 15, _.num_cached_steps);
        try w.writeInt32Field(alloc, 16, _.num_total_steps);
        try w.writeInt32Field(alloc, 17, _.num_completed_steps);
        try w.writeInt32Field(alloc, 19, _.num_warnings);
        return try w.toOwnedSlice(alloc);
    }
}

pub struct ControlUpdateBuildHistoryRequest {
    pub ref_: []const u8;
    pub pinned: bool;
    pub delete: bool;
    pub finalize: bool;

    pub static fn default(): ControlUpdateBuildHistoryRequest {
        return ControlUpdateBuildHistoryRequest{
            .ref_ = "",
            .pinned = false,
            .delete = false,
            .finalize = false,
        };
    }

    pub static fn protoFullName(): []const u8 {
        return "moby.buildkit.v1.UpdateBuildHistoryRequest";
    }

    pub static fn fieldCount(): usize {
        return 4;
    }

    pub fn encodeMinimalAlloc(alloc: std.mem.Allocator): ![]u8 {
        let w = ProtoWriter.init();
        defer w.deinit(alloc);
        try w.writeStringField(alloc, 1, _.ref_);
        try w.writeBoolField(alloc, 2, _.pinned);
        try w.writeBoolField(alloc, 3, _.delete);
        try w.writeBoolField(alloc, 4, _.finalize);
        return try w.toOwnedSlice(alloc);
    }
}

pub struct ControlUpdateBuildHistoryResponse {
    pub media_type: []const u8;
    pub digest: []const u8;
    pub size: i64;
    pub annotations: []const ProtoKeyValue;

    pub static fn default(): ControlUpdateBuildHistoryResponse {
        return ControlUpdateBuildHistoryResponse{
            .media_type = "",
            .digest = "",
            .size = 0,
            .annotations = &.{},
        };
    }

    pub static fn protoFullName(): []const u8 {
        return "moby.buildkit.v1.UpdateBuildHistoryResponse";
    }

    pub static fn fieldCount(): usize {
        return 4;
    }

    pub fn encodeMinimalAlloc(alloc: std.mem.Allocator): ![]u8 {
        let w = ProtoWriter.init();
        defer w.deinit(alloc);
        try w.writeStringField(alloc, 1, _.media_type);
        try w.writeStringField(alloc, 2, _.digest);
        try w.writeInt64Field(alloc, 3, _.size);
        return try w.toOwnedSlice(alloc);
    }
}

pub struct ControlBuildResultInfo {
    pub result_deprecated: ([]const u8)?;
    pub attestations: []const []const u8;
    pub results: []const ProtoKeyValue;

    pub static fn default(): ControlBuildResultInfo {
        return ControlBuildResultInfo{
            .result_deprecated = null,
            .attestations = &.{},
            .results = &.{},
        };
    }

    pub static fn protoFullName(): []const u8 {
        return "moby.buildkit.v1.BuildResultInfo";
    }

    pub static fn fieldCount(): usize {
        return 3;
    }

    pub fn encodeMinimalAlloc(alloc: std.mem.Allocator): ![]u8 {
        let w = ProtoWriter.init();
        defer w.deinit(alloc);
        * = _;
        return try w.toOwnedSlice(alloc);
    }
}

/// Exporter describes the output exporter
pub struct ControlExporter {
    /// Type identifies the exporter
    pub type_: []const u8;
    /// Attrs specifies exporter configuration
    pub attrs: []const ProtoKeyValue;

    pub static fn default(): ControlExporter {
        return ControlExporter{
            .type_ = "",
            .attrs = &.{},
        };
    }

    pub static fn protoFullName(): []const u8 {
        return "moby.buildkit.v1.Exporter";
    }

    pub static fn fieldCount(): usize {
        return 2;
    }

    pub fn encodeMinimalAlloc(alloc: std.mem.Allocator): ![]u8 {
        let w = ProtoWriter.init();
        defer w.deinit(alloc);
        try w.writeStringField(alloc, 1, _.type_);
        return try w.toOwnedSlice(alloc);
    }
}

pub const RPCS_MOBY_BUILDKIT_V1: [9]GrpcMethodDescriptor = [
    GrpcMethodDescriptor{
        .service = "moby.buildkit.v1.Control",
        .method = "DiskUsage",
        .path = "/moby.buildkit.v1.Control/DiskUsage",
        .request_type = "bytes",
        .response_type = "bytes",
        .client_streaming = false,
        .server_streaming = false,
    },
    GrpcMethodDescriptor{
        .service = "moby.buildkit.v1.Control",
        .method = "Prune",
        .path = "/moby.buildkit.v1.Control/Prune",
        .request_type = "bytes",
        .response_type = "bytes",
        .client_streaming = false,
        .server_streaming = false,
    },
    GrpcMethodDescriptor{
        .service = "moby.buildkit.v1.Control",
        .method = "Solve",
        .path = "/moby.buildkit.v1.Control/Solve",
        .request_type = "bytes",
        .response_type = "bytes",
        .client_streaming = false,
        .server_streaming = false,
    },
    GrpcMethodDescriptor{
        .service = "moby.buildkit.v1.Control",
        .method = "Status",
        .path = "/moby.buildkit.v1.Control/Status",
        .request_type = "bytes",
        .response_type = "bytes",
        .client_streaming = false,
        .server_streaming = false,
    },
    GrpcMethodDescriptor{
        .service = "moby.buildkit.v1.Control",
        .method = "Session",
        .path = "/moby.buildkit.v1.Control/Session",
        .request_type = "bytes",
        .response_type = "bytes",
        .client_streaming = false,
        .server_streaming = false,
    },
    GrpcMethodDescriptor{
        .service = "moby.buildkit.v1.Control",
        .method = "ListWorkers",
        .path = "/moby.buildkit.v1.Control/ListWorkers",
        .request_type = "bytes",
        .response_type = "bytes",
        .client_streaming = false,
        .server_streaming = false,
    },
    GrpcMethodDescriptor{
        .service = "moby.buildkit.v1.Control",
        .method = "Info",
        .path = "/moby.buildkit.v1.Control/Info",
        .request_type = "bytes",
        .response_type = "bytes",
        .client_streaming = false,
        .server_streaming = false,
    },
    GrpcMethodDescriptor{
        .service = "moby.buildkit.v1.Control",
        .method = "ListenBuildHistory",
        .path = "/moby.buildkit.v1.Control/ListenBuildHistory",
        .request_type = "bytes",
        .response_type = "bytes",
        .client_streaming = false,
        .server_streaming = false,
    },
    GrpcMethodDescriptor{
        .service = "moby.buildkit.v1.Control",
        .method = "UpdateBuildHistory",
        .path = "/moby.buildkit.v1.Control/UpdateBuildHistory",
        .request_type = "bytes",
        .response_type = "bytes",
        .client_streaming = false,
        .server_streaming = false,
    },
];

