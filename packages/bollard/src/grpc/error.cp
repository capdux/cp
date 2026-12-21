// BuildKit gRPC, registry authentication, and SSH agent forwarding error types.
// Mirrors `crates.io/bollard@0.22.0/src/grpc/error.rs`.

const std = @import("std");
import { BollardError } from "../errors.cp";

/// Error categories for BuildKit gRPC client, session, and driver operations.
pub enum GrpcErrorKind: u8 {
    None,
    /// Underlying gRPC transport or status error.
    TonicStatus,
    /// Underlying gRPC channel connection error.
    TonicTransport,
    /// Invalid gRPC endpoint URI.
    InvalidUri,
    /// BuildKit session error.
    SessionError,
    /// Underlying Docker Engine API error.
    DockerError,
    /// Filesystem or stream I/O error.
    IoError,
    /// Registry authentication error.
    AuthError,
    /// SSH agent forwarding error.
    SshError,
    /// Invalid configuration or option value.
    InvalidConfig,
    /// Operation timed out.
    Timeout,
    /// BuildKit container driver bootstrap or lifecycle error.
    DriverError,
    /// FileSync walk, stat, or transfer error.
    FileSyncError,
    /// Limit exceeded (e.g., `max_files` or `max_bytes`).
    LimitExceeded,
    /// BuildKit gateway solve or frontend error.
    GatewayError,
    /// Export / tar / OCI image writer error.
    ExportError,
    /// Build was cancelled.
    Cancelled,
}

/// Structured error for BuildKit gRPC operations.
pub struct GrpcError {
    pub kind: GrpcErrorKind,
    pub message: []const u8,
    pub grpc_code: i32,
    pub owned_message: bool,

    pub static fn ok(): GrpcError {
        return GrpcError {
            kind: GrpcErrorKind.None,
            message: "",
            grpc_code: 0,
            owned_message: false,
        };
    }

    pub static fn init(kind: GrpcErrorKind, message: []const u8): GrpcError {
        return GrpcError {
            kind: kind,
            message: message,
            grpc_code: 0,
            owned_message: false,
        };
    }

    pub static fn tonicStatus(code: i32, message: []const u8): GrpcError {
        return GrpcError {
            kind: GrpcErrorKind.TonicStatus,
            message: message,
            grpc_code: code,
            owned_message: false,
        };
    }

    pub static fn fromDocker(err: BollardError): GrpcError {
        return GrpcError {
            kind: GrpcErrorKind.DockerError,
            message: err.message,
            grpc_code: 0,
            owned_message: false,
        };
    }

    pub static fn invalidConfig(msg: []const u8): GrpcError {
        return GrpcError.init(GrpcErrorKind.InvalidConfig, msg);
    }

    pub static fn ioError(msg: []const u8): GrpcError {
        return GrpcError.init(GrpcErrorKind.IoError, msg);
    }

    pub static fn sessionError(msg: []const u8): GrpcError {
        return GrpcError.init(GrpcErrorKind.SessionError, msg);
    }

    pub static fn driverError(msg: []const u8): GrpcError {
        return GrpcError.init(GrpcErrorKind.DriverError, msg);
    }

    pub static fn fileSyncError(msg: []const u8): GrpcError {
        return GrpcError.init(GrpcErrorKind.FileSyncError, msg);
    }

    pub static fn limitExceeded(msg: []const u8): GrpcError {
        return GrpcError.init(GrpcErrorKind.LimitExceeded, msg);
    }

    pub static fn gatewayError(msg: []const u8): GrpcError {
        return GrpcError.init(GrpcErrorKind.GatewayError, msg);
    }

    pub static fn exportError(msg: []const u8): GrpcError {
        return GrpcError.init(GrpcErrorKind.ExportError, msg);
    }

    pub static fn timeout(msg: []const u8): GrpcError {
        return GrpcError.init(GrpcErrorKind.Timeout, msg);
    }

    pub static fn cancelled(msg: []const u8): GrpcError {
        return GrpcError.init(GrpcErrorKind.Cancelled, msg);
    }

    pub fn isOk(): bool {
        return _.kind == GrpcErrorKind.None;
    }

    pub fn isErr(): bool {
        return _.kind != GrpcErrorKind.None;
    }

    pub fn formatAlloc(alloc: std.mem.Allocator): ![]u8 {
        if (_.kind == GrpcErrorKind.TonicStatus) {
            return std.fmt.allocPrint(alloc, "gRPC status ({d}): {s}", .{ _.grpc_code, _.message });
        }
        return unsafe { alloc.dupe(u8, _.message) };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.owned_message && _.message.len > 0) {
            unsafe { alloc.free(_.message); }
        }
        _.message = "";
        _.owned_message = false;
    }
}

/// Error kinds for BuildKit gRPC registry auth provider (`moby.filesync.v1.Auth`).
pub enum GrpcAuthErrorKind: u8 {
    None,
    CredentialsNotFound,
    InvalidCredentials,
    TokenFetchFailed,
    Unauthorized,
    IoError,
    ConfigParseError,
}

/// Structured error for BuildKit registry authentication.
pub struct GrpcAuthError {
    pub kind: GrpcAuthErrorKind,
    pub host: []const u8,
    pub message: []const u8,

    pub static fn ok(): GrpcAuthError {
        return GrpcAuthError { kind: GrpcAuthErrorKind.None, host: "", message: "" };
    }

    pub static fn notFound(host: []const u8): GrpcAuthError {
        return GrpcAuthError {
            kind: GrpcAuthErrorKind.CredentialsNotFound,
            host: host,
            message: "registry credentials not found",
        };
    }

    pub static fn invalidCredentials(host: []const u8, msg: []const u8): GrpcAuthError {
        return GrpcAuthError {
            kind: GrpcAuthErrorKind.InvalidCredentials,
            host: host,
            message: msg,
        };
    }

    pub static fn unauthorized(host: []const u8, msg: []const u8): GrpcAuthError {
        return GrpcAuthError {
            kind: GrpcAuthErrorKind.Unauthorized,
            host: host,
            message: msg,
        };
    }

    pub fn isOk(): bool {
        return _.kind == GrpcAuthErrorKind.None;
    }

    pub fn isErr(): bool {
        return _.kind != GrpcAuthErrorKind.None;
    }

    pub fn toGrpcError(): GrpcError {
        return GrpcError.init(GrpcErrorKind.AuthError, _.message);
    }
}

/// Error kinds for BuildKit SSH agent forwarding (`moby.sshforward.v1.SSH`).
pub enum GrpcSshErrorKind: u8 {
    None,
    AgentNotConfigured,
    SocketNotFound,
    SocketConnectFailed,
    UnknownSshId,
    InvalidKeyFile,
    ProtocolError,
    IoError,
}

/// Structured error for BuildKit SSH agent forwarding.
pub struct GrpcSshError {
    pub kind: GrpcSshErrorKind,
    pub id: []const u8,
    pub message: []const u8,

    pub static fn ok(): GrpcSshError {
        return GrpcSshError { kind: GrpcSshErrorKind.None, id: "", message: "" };
    }

    pub static fn unknownId(id: []const u8): GrpcSshError {
        return GrpcSshError {
            kind: GrpcSshErrorKind.UnknownSshId,
            id: id,
            message: "unknown SSH agent id",
        };
    }

    pub static fn socketNotFound(path: []const u8): GrpcSshError {
        return GrpcSshError {
            kind: GrpcSshErrorKind.SocketNotFound,
            id: path,
            message: "SSH agent socket not found",
        };
    }

    pub static fn protocolError(msg: []const u8): GrpcSshError {
        return GrpcSshError {
            kind: GrpcSshErrorKind.ProtocolError,
            id: "",
            message: msg,
        };
    }

    pub fn isOk(): bool {
        return _.kind == GrpcSshErrorKind.None;
    }

    pub fn isErr(): bool {
        return _.kind != GrpcSshErrorKind.None;
    }

    pub fn toGrpcError(): GrpcError {
        return GrpcError.init(GrpcErrorKind.SshError, _.message);
    }
}
