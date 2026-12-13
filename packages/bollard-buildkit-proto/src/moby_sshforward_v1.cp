// Protobuf & gRPC definitions for `moby.sshforward.v1`
// 1:1 port from crates.io/bollard-buildkit-proto@0.10.0/src/generated/moby.sshforward.v1.rs

const std = @import("std");
import { ProtoKeyValue, GrpcMethodDescriptor, ProtoWriter } from "./proto_wire.cp";

pub const PACKAGE_MOBY_SSHFORWARD_V1: []const u8 = "moby.sshforward.v1";

/// BytesMessage contains a chunk of byte data
pub struct SshForwardBytesMessage {
    pub data: []const u8;

    pub static fn default(): SshForwardBytesMessage {
        return SshForwardBytesMessage{
            .data = "",
        };
    }

    pub static fn protoFullName(): []const u8 {
        return "moby.sshforward.v1.BytesMessage";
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

pub struct SshForwardCheckAgentRequest {
    pub id: []const u8;

    pub static fn default(): SshForwardCheckAgentRequest {
        return SshForwardCheckAgentRequest{
            .id = "",
        };
    }

    pub static fn protoFullName(): []const u8 {
        return "moby.sshforward.v1.CheckAgentRequest";
    }

    pub static fn fieldCount(): usize {
        return 1;
    }

    pub fn encodeMinimalAlloc(alloc: std.mem.Allocator): ![]u8 {
        let w = ProtoWriter.init();
        defer w.deinit(alloc);
        try w.writeStringField(alloc, 1, _.id);
        return try w.toOwnedSlice(alloc);
    }
}

pub struct SshForwardCheckAgentResponse {

    pub static fn default(): SshForwardCheckAgentResponse {
        return SshForwardCheckAgentResponse{};
    }

    pub static fn protoFullName(): []const u8 {
        return "moby.sshforward.v1.CheckAgentResponse";
    }

    pub static fn fieldCount(): usize {
        return 0;
    }

    pub fn encodeMinimalAlloc(alloc: std.mem.Allocator): ![]u8 {
        let w = ProtoWriter.init();
        defer w.deinit(alloc);
        * = _;
        return try w.toOwnedSlice(alloc);
    }
}

pub const RPCS_MOBY_SSHFORWARD_V1: [2]GrpcMethodDescriptor = [
    GrpcMethodDescriptor{
        .service = "moby.sshforward.v1.SSH",
        .method = "CheckAgent",
        .path = "/moby.sshforward.v1.SSH/CheckAgent",
        .request_type = "bytes",
        .response_type = "bytes",
        .client_streaming = false,
        .server_streaming = false,
    },
    GrpcMethodDescriptor{
        .service = "moby.sshforward.v1.SSH",
        .method = "ForwardAgent",
        .path = "/moby.sshforward.v1.SSH/ForwardAgent",
        .request_type = "bytes",
        .response_type = "bytes",
        .client_streaming = false,
        .server_streaming = false,
    },
];

