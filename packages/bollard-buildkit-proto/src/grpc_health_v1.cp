// Protobuf & gRPC definitions for `grpc.health.v1`
// 1:1 port from crates.io/bollard-buildkit-proto@0.10.0/src/generated/grpc.health.v1.rs

const std = @import("std");
import { ProtoKeyValue, GrpcMethodDescriptor, ProtoWriter } from "./proto_wire.cp";

pub const PACKAGE_GRPC_HEALTH_V1: []const u8 = "grpc.health.v1";

pub enum HealthHealthCheckResponseServingStatus {
    Unknown,
    Serving,
    NotServing,
    ServiceUnknown,

    pub static fn default(): HealthHealthCheckResponseServingStatus {
        return HealthHealthCheckResponseServingStatus.Unknown;
    }

    pub fn toI32(): i32 {
        switch (_) {
            HealthHealthCheckResponseServingStatus.Unknown => return 0,
            HealthHealthCheckResponseServingStatus.Serving => return 1,
            HealthHealthCheckResponseServingStatus.NotServing => return 2,
            HealthHealthCheckResponseServingStatus.ServiceUnknown => return 3,
        }
    }

    pub static fn fromI32(val: i32): HealthHealthCheckResponseServingStatus? {
        switch (val) {
            0 => return HealthHealthCheckResponseServingStatus.Unknown,
            1 => return HealthHealthCheckResponseServingStatus.Serving,
            2 => return HealthHealthCheckResponseServingStatus.NotServing,
            3 => return HealthHealthCheckResponseServingStatus.ServiceUnknown,
            else => return null,
        }
    }

    pub fn asStrName(): []const u8 {
        switch (_) {
            HealthHealthCheckResponseServingStatus.Unknown => return "Unknown",
            HealthHealthCheckResponseServingStatus.Serving => return "Serving",
            HealthHealthCheckResponseServingStatus.NotServing => return "NotServing",
            HealthHealthCheckResponseServingStatus.ServiceUnknown => return "ServiceUnknown",
        }
    }
}

pub struct HealthHealthCheckRequest {
    pub service: []const u8;

    pub static fn default(): HealthHealthCheckRequest {
        return HealthHealthCheckRequest{
            .service = "",
        };
    }

    pub static fn protoFullName(): []const u8 {
        return "grpc.health.v1.HealthCheckRequest";
    }

    pub static fn fieldCount(): usize {
        return 1;
    }

    pub fn encodeMinimalAlloc(alloc: std.mem.Allocator): ![]u8 {
        let w = ProtoWriter.init();
        defer w.deinit(alloc);
        try w.writeStringField(alloc, 1, _.service);
        return try w.toOwnedSlice(alloc);
    }
}

pub struct HealthHealthCheckResponse {
    pub status: i32;

    pub static fn default(): HealthHealthCheckResponse {
        return HealthHealthCheckResponse{
            .status = 0,
        };
    }

    pub static fn protoFullName(): []const u8 {
        return "grpc.health.v1.HealthCheckResponse";
    }

    pub static fn fieldCount(): usize {
        return 1;
    }

    pub fn encodeMinimalAlloc(alloc: std.mem.Allocator): ![]u8 {
        let w = ProtoWriter.init();
        defer w.deinit(alloc);
        try w.writeInt32Field(alloc, 1, _.status);
        return try w.toOwnedSlice(alloc);
    }
}

/// String value of the enum field names used in the ProtoBuf definition.
/// 
/// The values are not transformed in any way and thus are considered stable
/// (if the ProtoBuf definition does not change) and safe for programmatic use.
/// Creates an enum from field names used in the ProtoBuf definition.
pub struct HealthHealthListRequest {
    /// statuses contains all the services and their respective status.
    pub statuses: []const ProtoKeyValue;

    pub static fn default(): HealthHealthListRequest {
        return HealthHealthListRequest{
            .statuses = &.{},
        };
    }

    pub static fn protoFullName(): []const u8 {
        return "grpc.health.v1.HealthListRequest";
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

pub const RPCS_GRPC_HEALTH_V1: [3]GrpcMethodDescriptor = [
    GrpcMethodDescriptor{
        .service = "grpc.health.v1.Health",
        .method = "Check",
        .path = "/grpc.health.v1.Health/Check",
        .request_type = "bytes",
        .response_type = "bytes",
        .client_streaming = false,
        .server_streaming = false,
    },
    GrpcMethodDescriptor{
        .service = "grpc.health.v1.Health",
        .method = "List",
        .path = "/grpc.health.v1.Health/List",
        .request_type = "bytes",
        .response_type = "bytes",
        .client_streaming = false,
        .server_streaming = false,
    },
    GrpcMethodDescriptor{
        .service = "grpc.health.v1.Health",
        .method = "Watch",
        .path = "/grpc.health.v1.Health/Watch",
        .request_type = "bytes",
        .response_type = "bytes",
        .client_streaming = false,
        .server_streaming = false,
    },
];

