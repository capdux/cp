// Protobuf & gRPC definitions for `moby.filesync.v1`
// 1:1 port from crates.io/bollard-buildkit-proto@0.10.0/src/generated/moby.filesync.v1.rs

const std = @import("std");
import { ProtoKeyValue, GrpcMethodDescriptor, ProtoWriter } from "./proto_wire.cp";

pub const PACKAGE_MOBY_FILESYNC_V1: []const u8 = "moby.filesync.v1";

pub struct FileSyncCredentialsRequest {
    pub host: []const u8;

    pub static fn default(): FileSyncCredentialsRequest {
        return FileSyncCredentialsRequest{
            .host = "",
        };
    }

    pub static fn protoFullName(): []const u8 {
        return "moby.filesync.v1.CredentialsRequest";
    }

    pub static fn fieldCount(): usize {
        return 1;
    }

    pub fn encodeMinimalAlloc(alloc: std.mem.Allocator): ![]u8 {
        let w = ProtoWriter.init();
        defer w.deinit(alloc);
        try w.writeStringField(alloc, 1, _.host);
        return try w.toOwnedSlice(alloc);
    }
}

pub struct FileSyncCredentialsResponse {
    pub username: []const u8;
    pub secret: []const u8;

    pub static fn default(): FileSyncCredentialsResponse {
        return FileSyncCredentialsResponse{
            .username = "",
            .secret = "",
        };
    }

    pub static fn protoFullName(): []const u8 {
        return "moby.filesync.v1.CredentialsResponse";
    }

    pub static fn fieldCount(): usize {
        return 2;
    }

    pub fn encodeMinimalAlloc(alloc: std.mem.Allocator): ![]u8 {
        let w = ProtoWriter.init();
        defer w.deinit(alloc);
        try w.writeStringField(alloc, 1, _.username);
        try w.writeStringField(alloc, 2, _.secret);
        return try w.toOwnedSlice(alloc);
    }
}

pub struct FileSyncFetchTokenRequest {
    pub client_id: []const u8;
    pub host: []const u8;
    pub realm: []const u8;
    pub service: []const u8;
    pub scopes: []const []const u8;

    pub static fn default(): FileSyncFetchTokenRequest {
        return FileSyncFetchTokenRequest{
            .client_id = "",
            .host = "",
            .realm = "",
            .service = "",
            .scopes = &.{},
        };
    }

    pub static fn protoFullName(): []const u8 {
        return "moby.filesync.v1.FetchTokenRequest";
    }

    pub static fn fieldCount(): usize {
        return 5;
    }

    pub fn encodeMinimalAlloc(alloc: std.mem.Allocator): ![]u8 {
        let w = ProtoWriter.init();
        defer w.deinit(alloc);
        try w.writeStringField(alloc, 1, _.client_id);
        try w.writeStringField(alloc, 2, _.host);
        try w.writeStringField(alloc, 3, _.realm);
        try w.writeStringField(alloc, 4, _.service);
        return try w.toOwnedSlice(alloc);
    }
}

pub struct FileSyncFetchTokenResponse {
    pub token: []const u8;
    /// seconds
    pub expires_in: i64;
    /// timestamp
    pub issued_at: i64;

    pub static fn default(): FileSyncFetchTokenResponse {
        return FileSyncFetchTokenResponse{
            .token = "",
            .expires_in = 0,
            .issued_at = 0,
        };
    }

    pub static fn protoFullName(): []const u8 {
        return "moby.filesync.v1.FetchTokenResponse";
    }

    pub static fn fieldCount(): usize {
        return 3;
    }

    pub fn encodeMinimalAlloc(alloc: std.mem.Allocator): ![]u8 {
        let w = ProtoWriter.init();
        defer w.deinit(alloc);
        try w.writeStringField(alloc, 1, _.token);
        try w.writeInt64Field(alloc, 2, _.expires_in);
        try w.writeInt64Field(alloc, 3, _.issued_at);
        return try w.toOwnedSlice(alloc);
    }
}

pub struct FileSyncGetTokenAuthorityRequest {
    pub host: []const u8;
    pub salt: []const u8;

    pub static fn default(): FileSyncGetTokenAuthorityRequest {
        return FileSyncGetTokenAuthorityRequest{
            .host = "",
            .salt = "",
        };
    }

    pub static fn protoFullName(): []const u8 {
        return "moby.filesync.v1.GetTokenAuthorityRequest";
    }

    pub static fn fieldCount(): usize {
        return 2;
    }

    pub fn encodeMinimalAlloc(alloc: std.mem.Allocator): ![]u8 {
        let w = ProtoWriter.init();
        defer w.deinit(alloc);
        try w.writeStringField(alloc, 1, _.host);
        try w.writeStringField(alloc, 2, _.salt);
        return try w.toOwnedSlice(alloc);
    }
}

pub struct FileSyncGetTokenAuthorityResponse {
    pub public_key: []const u8;

    pub static fn default(): FileSyncGetTokenAuthorityResponse {
        return FileSyncGetTokenAuthorityResponse{
            .public_key = "",
        };
    }

    pub static fn protoFullName(): []const u8 {
        return "moby.filesync.v1.GetTokenAuthorityResponse";
    }

    pub static fn fieldCount(): usize {
        return 1;
    }

    pub fn encodeMinimalAlloc(alloc: std.mem.Allocator): ![]u8 {
        let w = ProtoWriter.init();
        defer w.deinit(alloc);
        try w.writeStringField(alloc, 1, _.public_key);
        return try w.toOwnedSlice(alloc);
    }
}

pub struct FileSyncVerifyTokenAuthorityRequest {
    pub host: []const u8;
    pub payload: []const u8;
    pub salt: []const u8;

    pub static fn default(): FileSyncVerifyTokenAuthorityRequest {
        return FileSyncVerifyTokenAuthorityRequest{
            .host = "",
            .payload = "",
            .salt = "",
        };
    }

    pub static fn protoFullName(): []const u8 {
        return "moby.filesync.v1.VerifyTokenAuthorityRequest";
    }

    pub static fn fieldCount(): usize {
        return 3;
    }

    pub fn encodeMinimalAlloc(alloc: std.mem.Allocator): ![]u8 {
        let w = ProtoWriter.init();
        defer w.deinit(alloc);
        try w.writeStringField(alloc, 1, _.host);
        try w.writeStringField(alloc, 2, _.payload);
        try w.writeStringField(alloc, 3, _.salt);
        return try w.toOwnedSlice(alloc);
    }
}

pub struct FileSyncVerifyTokenAuthorityResponse {
    pub signed: []const u8;

    pub static fn default(): FileSyncVerifyTokenAuthorityResponse {
        return FileSyncVerifyTokenAuthorityResponse{
            .signed = "",
        };
    }

    pub static fn protoFullName(): []const u8 {
        return "moby.filesync.v1.VerifyTokenAuthorityResponse";
    }

    pub static fn fieldCount(): usize {
        return 1;
    }

    pub fn encodeMinimalAlloc(alloc: std.mem.Allocator): ![]u8 {
        let w = ProtoWriter.init();
        defer w.deinit(alloc);
        try w.writeStringField(alloc, 1, _.signed);
        return try w.toOwnedSlice(alloc);
    }
}

/// BytesMessage contains a chunk of byte data
pub struct FileSyncBytesMessage {
    pub data: []const u8;

    pub static fn default(): FileSyncBytesMessage {
        return FileSyncBytesMessage{
            .data = "",
        };
    }

    pub static fn protoFullName(): []const u8 {
        return "moby.filesync.v1.BytesMessage";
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

pub const RPCS_MOBY_FILESYNC_V1: [7]GrpcMethodDescriptor = [
    GrpcMethodDescriptor{
        .service = "moby.filesync.v1.Auth",
        .method = "Credentials",
        .path = "/moby.filesync.v1.Auth/Credentials",
        .request_type = "bytes",
        .response_type = "bytes",
        .client_streaming = false,
        .server_streaming = false,
    },
    GrpcMethodDescriptor{
        .service = "moby.filesync.v1.Auth",
        .method = "FetchToken",
        .path = "/moby.filesync.v1.Auth/FetchToken",
        .request_type = "bytes",
        .response_type = "bytes",
        .client_streaming = false,
        .server_streaming = false,
    },
    GrpcMethodDescriptor{
        .service = "moby.filesync.v1.Auth",
        .method = "GetTokenAuthority",
        .path = "/moby.filesync.v1.Auth/GetTokenAuthority",
        .request_type = "bytes",
        .response_type = "bytes",
        .client_streaming = false,
        .server_streaming = false,
    },
    GrpcMethodDescriptor{
        .service = "moby.filesync.v1.Auth",
        .method = "VerifyTokenAuthority",
        .path = "/moby.filesync.v1.Auth/VerifyTokenAuthority",
        .request_type = "bytes",
        .response_type = "bytes",
        .client_streaming = false,
        .server_streaming = false,
    },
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

