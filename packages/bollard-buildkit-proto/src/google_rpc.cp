// Protobuf & gRPC definitions for `google.rpc`
// 1:1 port from crates.io/bollard-buildkit-proto@0.10.0/src/generated/google.rpc.rs

const std = @import("std");
import { ProtoKeyValue, GrpcMethodDescriptor, ProtoWriter } from "./proto_wire.cp";

pub const PACKAGE_GOOGLE_RPC: []const u8 = "google.rpc";

/// The `Status` type defines a logical error model that is suitable for
/// different programming environments, including REST APIs and RPC APIs. It is
/// used by [gRPC](<https://github.com/grpc>). Each `Status` message contains
/// three pieces of data: error code, error message, and error details.
/// 
/// You can find out more about this error model and how to work with it in the
/// [API Design Guide](<https://cloud.google.com/apis/design/errors>).
pub struct RpcStatus {
    /// The status code, which should be an enum value of
    /// \[google.rpc.Code\]\[google.rpc.Code\].
    pub code: i32;
    /// A developer-facing error message, which should be in English. Any
    /// user-facing error message should be localized and sent in the
    /// \[google.rpc.Status.details\]\[google.rpc.Status.details\] field, or localized
    /// by the client.
    pub message: []const u8;
    /// A list of messages that carry the error details.  There is a common set of
    /// message types for APIs to use.
    pub details: []const []const u8;

    pub static fn default(): RpcStatus {
        return RpcStatus{
            .code = 0,
            .message = "",
            .details = &.{},
        };
    }

    pub static fn protoFullName(): []const u8 {
        return "google.rpc.Status";
    }

    pub static fn fieldCount(): usize {
        return 3;
    }

    pub fn encodeMinimalAlloc(alloc: std.mem.Allocator): ![]u8 {
        let w = ProtoWriter.init();
        defer w.deinit(alloc);
        try w.writeInt32Field(alloc, 1, _.code);
        try w.writeStringField(alloc, 2, _.message);
        return try w.toOwnedSlice(alloc);
    }
}

