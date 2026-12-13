// Protobuf & gRPC definitions for `moby.filesync.packet`
// 1:1 port from crates.io/bollard-buildkit-proto@0.10.0/src/generated/moby.filesync.packet.rs

const std = @import("std");
import { ProtoKeyValue, GrpcMethodDescriptor, ProtoWriter } from "./proto_wire.cp";

pub const PACKAGE_MOBY_FILESYNC_PACKET: []const u8 = "moby.filesync.packet";

/// BytesMessage contains a chunk of byte data
pub struct FileSyncPktBytesMessage {
    pub data: []const u8;

    pub static fn default(): FileSyncPktBytesMessage {
        return FileSyncPktBytesMessage{
            .data = "",
        };
    }

    pub static fn protoFullName(): []const u8 {
        return "moby.filesync.packet.BytesMessage";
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

pub const RPCS_MOBY_FILESYNC_PACKET: [3]GrpcMethodDescriptor = [
    GrpcMethodDescriptor{
        .service = "moby.filesync.v1.FileSync",
        .method = "DiffCopy",
        .path = "/moby.filesync.v1.FileSync/DiffCopy",
        .request_type = "bytes",
        .response_type = "bytes",
        .client_streaming = false,
        .server_streaming = false,
    },
    GrpcMethodDescriptor{
        .service = "moby.filesync.v1.FileSync",
        .method = "TarStream",
        .path = "/moby.filesync.v1.FileSync/TarStream",
        .request_type = "bytes",
        .response_type = "bytes",
        .client_streaming = false,
        .server_streaming = false,
    },
    GrpcMethodDescriptor{
        .service = "moby.filesync.v1.FileSend",
        .method = "DiffCopy",
        .path = "/moby.filesync.v1.FileSend/DiffCopy",
        .request_type = "bytes",
        .response_type = "bytes",
        .client_streaming = false,
        .server_streaming = false,
    },
];

