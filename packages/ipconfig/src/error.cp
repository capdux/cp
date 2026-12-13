// Error types mirroring `ipconfig::error`.

const std = @import("std");

pub const IpConfigError = error{
    Utf8Error,
    FromUtf16Error,
    HResultError,
    IoError,
    OsError,
    BufferOverflow,
    UnexpectedOperStatus,
    InvalidSockAddr,
    InvalidIpAddress,
    OutOfMemory,
};

pub enum ErrorKind {
    Utf8,
    FromUtf16,
    HResult,
    Io,
    Os,
}

pub struct ErrorInfo {
    pub kind: ErrorKind,
    pub os_code: u32,
    pub hresult: i32,
    pub message: []const u8,

    pub static fn os(code: u32): ErrorInfo {
        return .{ .kind = .Os, .os_code = code, .hresult = 0, .message = "OS error" };
    }

    pub static fn fromHResult(hr: i32): ErrorInfo {
        return .{ .kind = .HResult, .os_code = 0, .hresult = hr, .message = "HRESULT error" };
    }

    pub static fn utf8(msg: []const u8): ErrorInfo {
        return .{ .kind = .Utf8, .os_code = 0, .hresult = 0, .message = msg };
    }

    pub static fn fromUtf16(msg: []const u8): ErrorInfo {
        return .{ .kind = .FromUtf16, .os_code = 0, .hresult = 0, .message = msg };
    }

    pub static fn io(msg: []const u8): ErrorInfo {
        return .{ .kind = .Io, .os_code = 0, .hresult = 0, .message = msg };
    }

    pub fn formatMessage(allocator: std.mem.Allocator): ![]u8 {
        return switch (_.kind) {
            .Utf8 => std.fmt.allocPrint(allocator, "Utf8 error: {s}", .{_.message}),
            .FromUtf16 => std.fmt.allocPrint(allocator, "FromUtf16 error: {s}", .{_.message}),
            .HResult => std.fmt.allocPrint(allocator, "HRESULT error: 0x{x}", .{@as(u32, @bitCast(_.hresult))}),
            .Io => std.fmt.allocPrint(allocator, "IO error: {s}", .{_.message}),
            .Os => std.fmt.allocPrint(allocator, "OS error: {d}", .{_.os_code}),
        };
    }

    pub fn toError(): IpConfigError {
        return switch (_.kind) {
            .Utf8 => IpConfigError.Utf8Error,
            .FromUtf16 => IpConfigError.FromUtf16Error,
            .HResult => IpConfigError.HResultError,
            .Io => IpConfigError.IoError,
            .Os => IpConfigError.OsError,
        };
    }
}
