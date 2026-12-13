// Protobuf & gRPC definitions for `moby.upload.v1`
// 1:1 port from crates.io/bollard-buildkit-proto@0.10.0/src/generated/moby.upload.v1.rs

const std = @import("std");
import { ProtoKeyValue, GrpcMethodDescriptor, ProtoWriter } from "./proto_wire.cp";

pub const PACKAGE_MOBY_UPLOAD_V1: []const u8 = "moby.upload.v1";

/// BytesMessage contains a chunk of byte data
pub struct UploadBytesMessage {
    pub data: []const u8;

    pub static fn default(): UploadBytesMessage {
        return UploadBytesMessage{
            .data = "",
        };
    }

    pub static fn protoFullName(): []const u8 {
        return "moby.upload.v1.BytesMessage";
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

pub const RPCS_MOBY_UPLOAD_V1: [1]GrpcMethodDescriptor = [
    GrpcMethodDescriptor{
        .service = "moby.upload.v1.Upload",
        .method = "Pull",
        .path = "/moby.upload.v1.Upload/Pull",
        .request_type = "bytes",
        .response_type = "bytes",
        .client_streaming = false,
        .server_streaming = false,
    },
];

