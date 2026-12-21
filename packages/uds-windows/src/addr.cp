// uds_windows::stdnet::addr — AF_UNIX SocketAddr, AddressKind, SOCKADDR_UN, ASCII escaping
const std = @import("std");

/// Address family constant for Unix domain sockets (`AF_UNIX` = 1 on both Windows & POSIX).
pub const AF_UNIX: u16 = 1;

/// Maximum `sun_path` byte capacity in `SOCKADDR_UN` (Windows & POSIX standard 108 bytes).
pub const UNIX_PATH_MAX: usize = 108;

/// Byte size of `SockAddrUn` (`2 + 108 = 110` bytes).
pub const SOCKADDR_UN_SIZE: usize = 110;

/// Error set for Unix domain socket operations (`uds_windows`).
pub const UdsError = error{
    PathTooLong,
    InvalidPath,
    InvalidAddressFamily,
    InvalidAddressLength,
    AlreadyConnected,
    NotConnected,
    AlreadyClosed,
    AddressInUse,
    AddressNotAvailable,
    ConnectionRefused,
    ConnectionReset,
    BrokenPipe,
    WouldBlock,
    TimedOut,
    InvalidInput,
    UnsupportedOperation,
    OverlappedPending,
    OverlappedBufferTooSmall,
    WsaNotInitialized,
    SystemError,
    OutOfMemory,
};

/// Shutdown direction matching `std::net::Shutdown` and WinSock `SD_*` constants.
pub const Shutdown = enum(c_int) {
    Read = 0,
    Write = 1,
    Both = 2,

    pub fn toWinSockFlag(): c_int {
        return @intFromEnum(_);
    }

    pub fn name(): []const u8 {
        return switch (_) {
            .Read => "Read",
            .Write => "Write",
            .Both => "Both",
        };
    }
};

/// Raw C-ABI `SOCKADDR_UN` layout (`afunix.h` / `sys/un.h`).
pub const SockAddrUn = extern struct {
    sun_family: u16 = AF_UNIX,
    sun_path: [UNIX_PATH_MAX]u8 = std.mem.zeroes([UNIX_PATH_MAX]u8),

    pub static fn zeroed(): SockAddrUn {
        return .{
            .sun_family = AF_UNIX,
            .sun_path = std.mem.zeroes([UNIX_PATH_MAX]u8),
        };
    }

    pub static fn sunPathOffset(): usize {
        return @offsetOf(SockAddrUn, "sun_path");
    }

    pub fn pathBytes(len: usize): []const u8 {
        const clamped = if (len > UNIX_PATH_MAX) UNIX_PATH_MAX else len;
        return _.sun_path[0..clamped];
    }
};

/// Classification of a Unix domain socket address (`uds_windows::stdnet::AddressKind`).
pub const AddressKind = enum {
    Unnamed,
    Pathname,
    Abstract,

    pub fn label(): []const u8 {
        return switch (_) {
            .Unnamed => "unnamed",
            .Pathname => "pathname",
            .Abstract => "abstract",
        };
    }
};

/// Address associated with a Windows/POSIX Unix domain socket (`uds_windows::SocketAddr`).
pub struct SocketAddr {
    pub addr: SockAddrUn,
    pub len: usize,

    /// Create an unnamed `SocketAddr`.
    pub static fn unnamed(): SocketAddr {
        return .{
            .addr = SockAddrUn.zeroed(),
            .len = SockAddrUn.sunPathOffset(),
        };
    }

    /// Construct a `SocketAddr` from a filesystem path.
    pub static fn fromPath(path: []const u8): !SocketAddr {
        if (path.len == 0) return UdsError.InvalidPath;
        if (std.mem.indexOfScalar(u8, path, 0) != null) return UdsError.InvalidPath;
        // Must leave room for NUL terminator in `sun_path[108]`
        if (path.len >= UNIX_PATH_MAX) return UdsError.PathTooLong;

        let raw = SockAddrUn.zeroed();
        @memcpy(raw.sun_path[0..path.len], path);
        raw.sun_path[path.len] = 0;

        return .{
            .addr = raw,
            .len = SockAddrUn.sunPathOffset() + path.len + 1,
        };
    }

    /// Construct an abstract-namespace `SocketAddr` (leading NUL byte in `sun_path`).
    pub static fn fromAbstract(name: []const u8): !SocketAddr {
        if (name.len == 0) return UdsError.InvalidPath;
        if (name.len + 1 > UNIX_PATH_MAX) return UdsError.PathTooLong;

        let raw = SockAddrUn.zeroed();
        raw.sun_path[0] = 0;
        @memcpy(raw.sun_path[1 .. 1 + name.len], name);

        return .{
            .addr = raw,
            .len = SockAddrUn.sunPathOffset() + 1 + name.len,
        };
    }

    /// Reconstruct a validated `SocketAddr` from a raw `SockAddrUn` and byte length.
    pub static fn fromSockaddrUn(raw: SockAddrUn, raw_len: usize): !SocketAddr {
        const offset = SockAddrUn.sunPathOffset();
        if (raw_len < offset or raw_len > @sizeOf(SockAddrUn)) {
            return UdsError.InvalidAddressLength;
        }
        if (raw.sun_family != AF_UNIX) {
            return UdsError.InvalidAddressFamily;
        }
        let copy = SockAddrUn{
            .sun_family = raw.sun_family,
            .sun_path = raw.sun_path,
        };
        if (raw_len == offset) {
            return .{ .addr = copy, .len = offset };
        }
        const path_len = raw_len - offset;
        if (copy.sun_path[0] == 0) {
            // Abstract or unnamed
            if (path_len == 1) {
                return .{ .addr = copy, .len = offset };
            }
            return .{ .addr = copy, .len = raw_len };
        }
        // Pathname: trim trailing NULs if present
        let actual_len = path_len;
        while (actual_len > 0 and copy.sun_path[actual_len - 1] == 0) {
            actual_len -= 1;
        }
        if (actual_len == 0) {
            return .{ .addr = copy, .len = offset };
        }
        if (actual_len < UNIX_PATH_MAX) {
            copy.sun_path[actual_len] = 0;
            return .{ .addr = copy, .len = offset + actual_len + 1 };
        }
        return .{ .addr = copy, .len = offset + actual_len };
    }

    /// Return the classification (`Unnamed`, `Pathname`, or `Abstract`) of this address.
    pub fn kind(): AddressKind {
        const offset = SockAddrUn.sunPathOffset();
        if (_.len <= offset) return .Unnamed;
        const path_len = _.len - offset;
        if (path_len == 0) return .Unnamed;
        if (_.addr.sun_path[0] == 0) {
            return if (path_len <= 1) .Unnamed else .Abstract;
        }
        return .Pathname;
    }

    /// Returns `true` if the address is unnamed.
    pub fn isUnnamed(): bool {
        return _.kind() == .Unnamed;
    }

    /// Returns the filesystem path bytes if this is a `Pathname` address, else `null`.
    pub fn asPathname(*_): ([]const u8)? {
        if (_.kind() != .Pathname) return null;
        const offset = SockAddrUn.sunPathOffset();
        let path_len = _.len - offset;
        while (path_len > 0 and _.addr.sun_path[path_len - 1] == 0) {
            path_len -= 1;
        }
        if (path_len == 0) return null;
        return _.addr.sun_path[0..path_len];
    }

    /// Returns the abstract namespace bytes (excluding leading NUL) if `Abstract`, else `null`.
    pub fn asAbstractNamespace(*_): ([]const u8)? {
        if (_.kind() != .Abstract) return null;
        const offset = SockAddrUn.sunPathOffset();
        const path_len = _.len - offset;
        if (path_len <= 1) return null;
        return _.addr.sun_path[1..path_len];
    }

    /// Compare two `SocketAddr` instances for semantic equality.
    pub fn eql(other: SocketAddr): bool {
        if (_.len != other.len) return false;
        if (_.addr.sun_family != other.addr.sun_family) return false;
        const offset = SockAddrUn.sunPathOffset();
        if (_.len <= offset) return true;
        const n = _.len - offset;
        let i: usize = 0;
        while (i < n) : (i += 1) {
            if (_.addr.sun_path[i] != other.addr.sun_path[i]) return false;
        }
        return true;
    }

    /// Serialize to raw bytes of length `SOCKADDR_UN_SIZE`.
    pub fn toBytes(): [SOCKADDR_UN_SIZE]u8 {
        return std.mem.toBytes(_.addr);
    }

    /// Format this `SocketAddr` in Rust `Debug` style (`(unnamed)`, `"/tmp/a.sock" (pathname)`, `"@name" (abstract)`).
    pub fn formatDebug(allocator: std.mem.Allocator): ![]u8 {
        const k = _.kind();
        switch (k) {
            .Unnamed => return try unsafe { allocator.dupe(u8, "(unnamed)") },
            .Pathname => {
                const offset = SockAddrUn.sunPathOffset();
                let plen = _.len - offset;
                while (plen > 0 and _.addr.sun_path[plen - 1] == 0) plen -= 1;
                const esc = try formatAsciiEscaped(allocator, _.addr.sun_path[0..plen]);
                defer { unsafe { allocator.free(esc); } }
                return try std.fmt.allocPrint(allocator, "\"{s}\" (pathname)", .{esc});
            },
            .Abstract => {
                const offset = SockAddrUn.sunPathOffset();
                const plen = _.len - offset;
                const esc = try formatAsciiEscaped(allocator, _.addr.sun_path[1..plen]);
                defer { unsafe { allocator.free(esc); } }
                return try std.fmt.allocPrint(allocator, "\"{s}\" (abstract)", .{esc});
            },
        }
    }
}

/// Escape arbitrary bytes using Rust's `AsciiEscaped` convention for debug printing socket paths.
pub fn formatAsciiEscaped(allocator: std.mem.Allocator, bytes: []const u8): ![]u8 {
    let out: std.ArrayList(u8) = .empty;
    errdefer out.deinit(allocator);

    for (b of bytes) {
        if (b == '\t') {
            try out.appendSlice(allocator, "\\t");
        } else if (b == '\r') {
            try out.appendSlice(allocator, "\\r");
        } else if (b == '\n') {
            try out.appendSlice(allocator, "\\n");
        } else if (b == '\\') {
            try out.appendSlice(allocator, "\\\\");
        } else if (b == '"') {
            try out.appendSlice(allocator, "\\\"");
        } else if (b >= 0x20 and b <= 0x7E) {
            try out.append(allocator, b);
        } else {
            const hex = try std.fmt.allocPrint(allocator, "\\x{x:0>2}", .{b});
            defer { unsafe { allocator.free(hex); } }
            try out.appendSlice(allocator, hex);
        }
    }
    return try out.toOwnedSlice(allocator);
}

/// Convert a Windows-style backslash path to a normalized UTF-8 socket path slice.
pub fn normalizeSocketPath(allocator: std.mem.Allocator, raw_path: []const u8): ![]u8 {
    if (raw_path.len == 0) return UdsError.InvalidPath;
    let out = try unsafe { allocator.dupe(u8, raw_path) };
    let i: usize = 0;
    while (i < out.len) : (i += 1) {
        if (out[i] == '\\') out[i] = '/';
    }
    return out;
}

/// Check whether a signed C return code represents `-1` (`IsMinusOne` trait equivalent).
pub fn isMinusOne(code: c_int): bool {
    return code == -1;
}

/// Convert a C return code to `UdsError.SystemError` if `-1`.
pub fn cvt(code: c_int): !c_int {
    if (isMinusOne(code)) return UdsError.SystemError;
    return code;
}

/// Convert a zero-failure Win32 return code to `UdsError.SystemError` if `0`.
pub fn cvtZero(code: c_int): !c_int {
    if (code == 0) return UdsError.SystemError;
    return code;
}
