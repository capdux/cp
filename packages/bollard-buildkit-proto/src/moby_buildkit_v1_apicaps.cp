// Protobuf & gRPC definitions for `moby.buildkit.v1.apicaps`
// 1:1 port from crates.io/bollard-buildkit-proto@0.10.0/src/generated/moby.buildkit.v1.apicaps.rs

const std = @import("std");
import { ProtoKeyValue, GrpcMethodDescriptor, ProtoWriter } from "./proto_wire.cp";

pub const PACKAGE_MOBY_BUILDKIT_V1_APICAPS: []const u8 = "moby.buildkit.v1.apicaps";

/// APICap defines a capability supported by the service
pub struct ApicapsApiCap {
    pub id: []const u8;
    pub enabled: bool;
    /// Unused. May be used for warnings in the future
    pub deprecated: bool;
    /// Reason key for detection code
    pub disabled_reason: []const u8;
    /// Message to the user
    pub disabled_reason_msg: []const u8;
    /// Identifier that updated client could catch.
    pub disabled_alternative: []const u8;

    pub static fn default(): ApicapsApiCap {
        return ApicapsApiCap{
            .id = "",
            .enabled = false,
            .deprecated = false,
            .disabled_reason = "",
            .disabled_reason_msg = "",
            .disabled_alternative = "",
        };
    }

    pub static fn protoFullName(): []const u8 {
        return "moby.buildkit.v1.apicaps.ApiCap";
    }

    pub static fn fieldCount(): usize {
        return 6;
    }

    pub fn encodeMinimalAlloc(alloc: std.mem.Allocator): ![]u8 {
        let w = ProtoWriter.init();
        defer w.deinit(alloc);
        try w.writeStringField(alloc, 1, _.id);
        try w.writeBoolField(alloc, 2, _.enabled);
        try w.writeBoolField(alloc, 3, _.deprecated);
        try w.writeStringField(alloc, 4, _.disabled_reason);
        try w.writeStringField(alloc, 5, _.disabled_reason_msg);
        try w.writeStringField(alloc, 6, _.disabled_alternative);
        return try w.toOwnedSlice(alloc);
    }
}

