// Error types for netlink-proto (mirrors src/errors.rs).
const std = @import("std");
import { ErrorMessage } from "netlink-packet-core";

/// Low-level Zig error set for netlink-proto operations.
pub const ProtoError = error{
    ConnectionClosed,
    NetlinkError,
    SocketIo,
    BufferTooSmall,
    IncompleteWrite,
    InvalidDatagram,
    OutOfMemory,
};

/// Category of an OS/socket I/O error.
pub const IoErrorKind = enum(u8) {
    broken_pipe,
    connection_reset,
    would_block,
    interrupted,
    buffer_overrun,
    invalid_input,
    permission_denied,
    other,

    pub fn label(): []const u8 {
        return switch (_) {
            .broken_pipe => "broken pipe",
            .connection_reset => "connection reset",
            .would_block => "operation would block",
            .interrupted => "interrupted",
            .buffer_overrun => "no buffer space available",
            .invalid_input => "invalid input",
            .permission_denied => "permission denied",
            .other => "other socket I/O error",
        };
    }
};

/// Rich socket I/O error payload.
pub struct SocketIoError {
    kind: IoErrorKind = .other;
    os_errno: i32? = null;
    message: []const u8 = "";

    pub static fn init(kind: IoErrorKind, message: []const u8): SocketIoError {
        return .{
            .kind = kind,
            .os_errno = null,
            .message = message,
        };
    }

    pub static fn fromErrno(code: i32, message: []const u8): SocketIoError {
        const k: IoErrorKind = switch (code) {
            32 => .broken_pipe,
            104 => .connection_reset,
            11 => .would_block,
            4 => .interrupted,
            105 => .buffer_overrun,
            22 => .invalid_input,
            13 => .permission_denied,
            else => .other,
        };
        return .{
            .kind = k,
            .os_errno = code,
            .message = message,
        };
    }

    pub fn rawOsError(): i32? {
        return _.os_errno;
    }

    pub fn displayText(): []const u8 {
        if (_.message.len > 0) {
            return _.message;
        }
        return _.kind.label();
    }
}

/// Top-level error enum matching upstream `netlink_proto::NetlinkProtoError`.
pub const NetlinkProtoError = union(enum) {
    /// The netlink connection is closed.
    connection_closed: void,
    /// Received an error message encoded in a netlink packet as a response.
    netlink_error: ErrorMessage,
    /// Error while reading from or writing to the netlink socket.
    socket_io: SocketIoError,

    pub static fn connectionClosed(): NetlinkProtoError {
        return .connection_closed;
    }

    pub static fn fromErrorMessage(msg: ErrorMessage): NetlinkProtoError {
        return .{ .netlink_error = msg };
    }

    pub static fn fromSocketIo(err: SocketIoError): NetlinkProtoError {
        return .{ .socket_io = err };
    }

    pub fn isConnectionClosed(): bool {
        return switch (_) {
            .connection_closed => true,
            else => false,
        };
    }

    pub fn isNetlinkError(): bool {
        return switch (_) {
            .netlink_error => true,
            else => false,
        };
    }

    pub fn isSocketIo(): bool {
        return switch (_) {
            .socket_io => true,
            else => false,
        };
    }

    pub fn sourceSocketIo(): SocketIoError? {
        return switch (_) {
            .socket_io => |e| e,
            else => null,
        };
    }

    pub fn formatAlloc(allocator: std.mem.Allocator): ([]u8)! {
        return switch (_) {
            .connection_closed => unsafe { allocator.dupe(u8, "the netlink connection is closed") },
            .netlink_error => |msg| blk: {
                if (c := msg.code) {
                    break :blk std.fmt.allocPrint(
                        allocator,
                        "received an error message as a response: ErrorMessage {{ code: {d}, header_len: {d} }}",
                        .{ c, msg.header.len },
                    );
                }
                break :blk std.fmt.allocPrint(
                    allocator,
                    "received an error message as a response: ErrorMessage {{ code: None, header_len: {d} }}",
                    .{msg.header.len},
                );
            },
            .socket_io => |err| std.fmt.allocPrint(
                allocator,
                "error while reading from or writing to the netlink socket: {s}",
                .{err.displayText()},
            ),
        };
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        switch (_.*) {
            .netlink_error => |*m| m.deinit(allocator),
            else => {},
        }
    }
};
