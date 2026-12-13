// Protobuf & gRPC definitions for `moby.buildkit.secrets.v1`
// 1:1 port from crates.io/bollard-buildkit-proto@0.10.0/src/generated/moby.buildkit.secrets.v1.rs

const std = @import("std");
import { ProtoKeyValue, GrpcMethodDescriptor, ProtoWriter } from "./proto_wire.cp";

pub const PACKAGE_MOBY_BUILDKIT_SECRETS_V1: []const u8 = "moby.buildkit.secrets.v1";

pub struct SecretsGetSecretRequest {
    pub id: []const u8;
    pub annotations: []const ProtoKeyValue;

    pub static fn default(): SecretsGetSecretRequest {
        return SecretsGetSecretRequest{
            .id = "",
            .annotations = &.{},
        };
    }

    pub static fn protoFullName(): []const u8 {
        return "moby.buildkit.secrets.v1.GetSecretRequest";
    }

    pub static fn fieldCount(): usize {
        return 2;
    }

    pub fn encodeMinimalAlloc(alloc: std.mem.Allocator): ![]u8 {
        let w = ProtoWriter.init();
        defer w.deinit(alloc);
        try w.writeStringField(alloc, 1, _.id);
        return try w.toOwnedSlice(alloc);
    }
}

pub struct SecretsGetSecretResponse {
    pub data: []const u8;

    pub static fn default(): SecretsGetSecretResponse {
        return SecretsGetSecretResponse{
            .data = "",
        };
    }

    pub static fn protoFullName(): []const u8 {
        return "moby.buildkit.secrets.v1.GetSecretResponse";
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

pub const RPCS_MOBY_BUILDKIT_SECRETS_V1: [1]GrpcMethodDescriptor = [
    GrpcMethodDescriptor{
        .service = "moby.buildkit.secrets.v1.Secrets",
        .method = "GetSecret",
        .path = "/moby.buildkit.secrets.v1.Secrets/GetSecret",
        .request_type = "bytes",
        .response_type = "bytes",
        .client_streaming = false,
        .server_streaming = false,
    },
];

