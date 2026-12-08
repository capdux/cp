// packages/bitcoin-io/src/error.cp
// Error, ErrorKind, and ReadError types for bitcoin-io

const std = @import("std");

pub error IoError {
    NotFound,
    PermissionDenied,
    ConnectionRefused,
    ConnectionReset,
    ConnectionAborted,
    NotConnected,
    AddrInUse,
    AddrNotAvailable,
    BrokenPipe,
    AlreadyExists,
    WouldBlock,
    InvalidInput,
    InvalidData,
    TimedOut,
    WriteZero,
    Interrupted,
    UnexpectedEof,
    Unsupported,
    OutOfMemory,
    Other,
    DecodeFailed,
}

/// Categories of I/O errors matching bitcoin_io::ErrorKind / std::io::ErrorKind.
pub enum ErrorKind {
    NotFound,
    PermissionDenied,
    ConnectionRefused,
    ConnectionReset,
    ConnectionAborted,
    NotConnected,
    AddrInUse,
    AddrNotAvailable,
    BrokenPipe,
    AlreadyExists,
    WouldBlock,
    InvalidInput,
    InvalidData,
    TimedOut,
    WriteZero,
    Interrupted,
    UnexpectedEof,
    Unsupported,
    OutOfMemory,
    Other,

    fn description(): string {
        return switch (_) {
            ErrorKind.NotFound => "entity not found",
            ErrorKind.PermissionDenied => "permission denied",
            ErrorKind.ConnectionRefused => "connection refused",
            ErrorKind.ConnectionReset => "connection reset",
            ErrorKind.ConnectionAborted => "connection aborted",
            ErrorKind.NotConnected => "not connected",
            ErrorKind.AddrInUse => "address in use",
            ErrorKind.AddrNotAvailable => "address not available",
            ErrorKind.BrokenPipe => "broken pipe",
            ErrorKind.AlreadyExists => "entity already exists",
            ErrorKind.WouldBlock => "operation would block",
            ErrorKind.InvalidInput => "invalid input parameter",
            ErrorKind.InvalidData => "invalid data",
            ErrorKind.TimedOut => "timed out",
            ErrorKind.WriteZero => "write zero",
            ErrorKind.Interrupted => "operation interrupted",
            ErrorKind.UnexpectedEof => "unexpected end of file",
            ErrorKind.Unsupported => "unsupported",
            ErrorKind.OutOfMemory => "out of memory",
            ErrorKind.Other => "other error",
        };
    }

    fn toIoError(): IoError {
        return switch (_) {
            ErrorKind.NotFound => error.NotFound,
            ErrorKind.PermissionDenied => error.PermissionDenied,
            ErrorKind.ConnectionRefused => error.ConnectionRefused,
            ErrorKind.ConnectionReset => error.ConnectionReset,
            ErrorKind.ConnectionAborted => error.ConnectionAborted,
            ErrorKind.NotConnected => error.NotConnected,
            ErrorKind.AddrInUse => error.AddrInUse,
            ErrorKind.AddrNotAvailable => error.AddrNotAvailable,
            ErrorKind.BrokenPipe => error.BrokenPipe,
            ErrorKind.AlreadyExists => error.AlreadyExists,
            ErrorKind.WouldBlock => error.WouldBlock,
            ErrorKind.InvalidInput => error.InvalidInput,
            ErrorKind.InvalidData => error.InvalidData,
            ErrorKind.TimedOut => error.TimedOut,
            ErrorKind.WriteZero => error.WriteZero,
            ErrorKind.Interrupted => error.Interrupted,
            ErrorKind.UnexpectedEof => error.UnexpectedEof,
            ErrorKind.Unsupported => error.Unsupported,
            ErrorKind.OutOfMemory => error.OutOfMemory,
            ErrorKind.Other => error.Other,
        };
    }

    static fn fromIoError(err: IoError): ErrorKind {
        return switch (err) {
            error.NotFound => ErrorKind.NotFound,
            error.PermissionDenied => ErrorKind.PermissionDenied,
            error.ConnectionRefused => ErrorKind.ConnectionRefused,
            error.ConnectionReset => ErrorKind.ConnectionReset,
            error.ConnectionAborted => ErrorKind.ConnectionAborted,
            error.NotConnected => ErrorKind.NotConnected,
            error.AddrInUse => ErrorKind.AddrInUse,
            error.AddrNotAvailable => ErrorKind.AddrNotAvailable,
            error.BrokenPipe => ErrorKind.BrokenPipe,
            error.AlreadyExists => ErrorKind.AlreadyExists,
            error.WouldBlock => ErrorKind.WouldBlock,
            error.InvalidInput => ErrorKind.InvalidInput,
            error.InvalidData => ErrorKind.InvalidData,
            error.TimedOut => ErrorKind.TimedOut,
            error.WriteZero => ErrorKind.WriteZero,
            error.Interrupted => ErrorKind.Interrupted,
            error.UnexpectedEof => ErrorKind.UnexpectedEof,
            error.Unsupported => ErrorKind.Unsupported,
            error.OutOfMemory => ErrorKind.OutOfMemory,
            error.Other => ErrorKind.Other,
            error.DecodeFailed => ErrorKind.InvalidData,
        };
    }

    fn eql(other: ErrorKind): bool {
        return @intFromEnum(_) == @intFromEnum(other);
    }
}

/// Structured I/O error carrying an ErrorKind and optional message.
pub struct BitcoinIoError {
    kind_val: ErrorKind,
    message: string?,

    static fn init(k: ErrorKind, message: string?): BitcoinIoError {
        return BitcoinIoError { kind_val: k, message: message };
    }

    static fn fromKind(k: ErrorKind): BitcoinIoError {
        return BitcoinIoError { kind_val: k, message: null };
    }

    static fn fromIoError(err: IoError): BitcoinIoError {
        return BitcoinIoError { kind_val: ErrorKind.fromIoError(err), message: null };
    }

    fn kind(): ErrorKind {
        return _.kind_val;
    }

    fn getMessage(): string? {
        return _.message;
    }

    fn format(buf: []u8): []const u8 {
        if (msg := _.message) {
            return std.fmt.bufPrint(buf, "I/O Error: {s}. {s}", .{_.kind_val.description(), msg}) catch "";
        }
        return std.fmt.bufPrint(buf, "I/O Error: {s}", .{_.kind_val.description()}) catch "";
    }
}

/// Error returned while reading and decoding a Bitcoin object from a stream.
pub enum ReadError {
    Decode: string,
    Io: BitcoinIoError,

    fn isIo(): bool {
        return switch (_) {
            ReadError.Io => true,
            ReadError.Decode => false,
        };
    }

    fn isDecode(): bool {
        return switch (_) {
            ReadError.Decode => true,
            ReadError.Io => false,
        };
    }

    fn format(buf: []u8): []const u8 {
        return switch (_) {
            ReadError.Decode => |msg| std.fmt.bufPrint(buf, "Decode error: {s}", .{msg}) catch "",
            ReadError.Io => |err| err.format(buf),
        };
    }
}
