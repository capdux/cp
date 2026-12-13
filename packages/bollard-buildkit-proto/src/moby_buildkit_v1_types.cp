// Protobuf & gRPC definitions for `moby.buildkit.v1.types`
// 1:1 port from crates.io/bollard-buildkit-proto@0.10.0/src/generated/moby.buildkit.v1.types.rs

const std = @import("std");
import { ProtoKeyValue, GrpcMethodDescriptor, ProtoWriter } from "./proto_wire.cp";

pub const PACKAGE_MOBY_BUILDKIT_V1_TYPES: []const u8 = "moby.buildkit.v1.types";

pub struct BkTypesWorkerRecord {
    pub id: []const u8;
    pub labels: []const ProtoKeyValue;
    pub platforms: []const []const u8;
    pub gc_policy: []const []const u8;
    pub buildkit_version: ([]const u8)?;
    pub cdi_devices: []const []const u8;

    pub static fn default(): BkTypesWorkerRecord {
        return BkTypesWorkerRecord{
            .id = "",
            .labels = &.{},
            .platforms = &.{},
            .gc_policy = &.{},
            .buildkit_version = null,
            .cdi_devices = &.{},
        };
    }

    pub static fn protoFullName(): []const u8 {
        return "moby.buildkit.v1.types.WorkerRecord";
    }

    pub static fn fieldCount(): usize {
        return 6;
    }

    pub fn encodeMinimalAlloc(alloc: std.mem.Allocator): ![]u8 {
        let w = ProtoWriter.init();
        defer w.deinit(alloc);
        try w.writeStringField(alloc, 1, _.id);
        return try w.toOwnedSlice(alloc);
    }
}

pub struct BkTypesGcPolicy {
    pub all: bool;
    pub keep_duration: i64;
    pub filters: []const []const u8;
    /// reservedSpace was renamed from freeBytes
    pub reserved_space: i64;
    pub max_used_space: i64;
    pub min_free_space: i64;

    pub static fn default(): BkTypesGcPolicy {
        return BkTypesGcPolicy{
            .all = false,
            .keep_duration = 0,
            .filters = &.{},
            .reserved_space = 0,
            .max_used_space = 0,
            .min_free_space = 0,
        };
    }

    pub static fn protoFullName(): []const u8 {
        return "moby.buildkit.v1.types.GcPolicy";
    }

    pub static fn fieldCount(): usize {
        return 6;
    }

    pub fn encodeMinimalAlloc(alloc: std.mem.Allocator): ![]u8 {
        let w = ProtoWriter.init();
        defer w.deinit(alloc);
        try w.writeBoolField(alloc, 1, _.all);
        try w.writeInt64Field(alloc, 2, _.keep_duration);
        try w.writeInt64Field(alloc, 3, _.reserved_space);
        try w.writeInt64Field(alloc, 5, _.max_used_space);
        try w.writeInt64Field(alloc, 6, _.min_free_space);
        return try w.toOwnedSlice(alloc);
    }
}

pub struct BkTypesBuildkitVersion {
    pub package_: []const u8;
    pub version: []const u8;
    pub revision: []const u8;
    pub dockerfile_version: []const u8;

    pub static fn default(): BkTypesBuildkitVersion {
        return BkTypesBuildkitVersion{
            .package_ = "",
            .version = "",
            .revision = "",
            .dockerfile_version = "",
        };
    }

    pub static fn protoFullName(): []const u8 {
        return "moby.buildkit.v1.types.BuildkitVersion";
    }

    pub static fn fieldCount(): usize {
        return 4;
    }

    pub fn encodeMinimalAlloc(alloc: std.mem.Allocator): ![]u8 {
        let w = ProtoWriter.init();
        defer w.deinit(alloc);
        try w.writeStringField(alloc, 1, _.package_);
        try w.writeStringField(alloc, 2, _.version);
        try w.writeStringField(alloc, 3, _.revision);
        try w.writeStringField(alloc, 4, _.dockerfile_version);
        return try w.toOwnedSlice(alloc);
    }
}

pub struct BkTypesCdiDevice {
    pub name: []const u8;
    pub auto_allow: bool;
    pub annotations: []const ProtoKeyValue;
    pub on_demand: bool;

    pub static fn default(): BkTypesCdiDevice {
        return BkTypesCdiDevice{
            .name = "",
            .auto_allow = false,
            .annotations = &.{},
            .on_demand = false,
        };
    }

    pub static fn protoFullName(): []const u8 {
        return "moby.buildkit.v1.types.CdiDevice";
    }

    pub static fn fieldCount(): usize {
        return 4;
    }

    pub fn encodeMinimalAlloc(alloc: std.mem.Allocator): ![]u8 {
        let w = ProtoWriter.init();
        defer w.deinit(alloc);
        try w.writeStringField(alloc, 1, _.name);
        try w.writeBoolField(alloc, 2, _.auto_allow);
        try w.writeBoolField(alloc, 4, _.on_demand);
        return try w.toOwnedSlice(alloc);
    }
}

