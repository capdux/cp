// Capability-based Unix Domain Sockets (mirrors cap-std/src/os/unix/net/).
const std = @import("std");
import {
    CapIoError,
    mapZigFsError,
    resolvePathBeneathDir,
} from "cap-primitives";
import { Dir } from "./fs_dir.cp";
import {
    PosixAddr,
    Shutdown,
    posixClose,
    posixSocket,
    posixBind,
    posixListen,
    posixConnect,
    posixAccept,
    posixRead,
    posixWrite,
    posixSend,
    posixRecv,
    posixShutdown,
    posixDup,
} from "./net_tcp.cp";

/// Unix domain socket address wrapper.
pub struct UnixSocketAddr {
    allocator: std.mem.Allocator;
    path: ([]u8)?;

    pub static fn unnamed(allocator: std.mem.Allocator): UnixSocketAddr {
        return .{ .allocator = allocator, .path = null };
    }

    pub static fn fromPath(allocator: std.mem.Allocator, p: []const u8): UnixSocketAddr! {
        return .{ .allocator = allocator, .path = try unsafe { allocator.dupe(u8, p) } };
    }

    pub fn deinit(*_) {
        if (p := _.path) {
            unsafe { _.allocator.free(p); }
            _.path = null;
        }
    }

    pub fn isUnnamed(): bool {
        return _.path == null;
    }

    pub fn asPathname(): ([]const u8)? {
        return _.path;
    }
}

/// Pair of connected anonymous Unix domain stream sockets (`socketpair`).
pub struct UnixStreamPair {
    a: UnixStream;
    b: UnixStream;
}

/// Pair of connected anonymous Unix domain datagram sockets (`socketpair`).
pub struct UnixDatagramPair {
    a: UnixDatagram;
    b: UnixDatagram;
}

/// Capability-confined Unix domain stream socket (`cap_std::os::unix::net::UnixStream`).
pub struct UnixStream {
    fd: std.posix.socket_t;
    owned: bool = true;

    pub static fn fromSocketFd(fd: std.posix.socket_t): UnixStream {
        return .{ .fd = fd, .owned = true };
    }

    /// Create an unnamed pair of connected Unix stream sockets (no ambient authority needed).
    pub static fn pair(): UnixStreamPair! {
        let fds: [2]std.posix.fd_t = undefined;
        const rc = std.os.linux.socketpair(
            std.posix.AF.UNIX,
            std.posix.SOCK.STREAM | std.posix.SOCK.CLOEXEC,
            0,
            &fds,
        );
        if (std.posix.errno(rc) != .SUCCESS) {
            return CapIoError.IoFailure;
        }
        return .{
            .a = .{ .fd = fds[0], .owned = true },
            .b = .{ .fd = fds[1], .owned = true },
        };
    }

    pub fn close(*_) {
        if (_.owned) {
            posixClose(_.fd);
            _.owned = false;
        }
    }

    pub fn rawFd(): std.posix.socket_t {
        return _.fd;
    }

    pub fn read(*_, buf: []u8): usize! {
        return posixRead(_.fd, buf);
    }

    pub fn write(*_, data: []const u8): usize! {
        return posixWrite(_.fd, data);
    }

    pub fn writeAll(*_, data: []const u8): void! {
        let sent: usize = 0;
        while (sent < data.len) {
            const n = try _.write(data[sent..]);
            if (n == 0) return CapIoError.BrokenPipe;
            sent += n;
        }
    }

    pub fn shutdown(*_, how: Shutdown): void! {
        try posixShutdown(_.fd, how.toPosixHow());
    }

    pub fn tryClone(): UnixStream! {
        const dup_fd = try posixDup(_.fd);
        return .{ .fd = dup_fd, .owned = true };
    }
}

/// Capability-confined Unix domain datagram socket (`cap_std::os::unix::net::UnixDatagram`).
pub struct UnixDatagram {
    fd: std.posix.socket_t;
    owned: bool = true;

    pub static fn unbound(): UnixDatagram! {
        const sock_fd = try posixSocket(
            std.posix.AF.UNIX,
            std.posix.SOCK.DGRAM | std.posix.SOCK.CLOEXEC,
            0,
        );
        return .{ .fd = sock_fd, .owned = true };
    }

    /// Create an unnamed pair of connected Unix datagram sockets.
    pub static fn pair(): UnixDatagramPair! {
        let fds: [2]std.posix.fd_t = undefined;
        const rc = std.os.linux.socketpair(
            std.posix.AF.UNIX,
            std.posix.SOCK.DGRAM | std.posix.SOCK.CLOEXEC,
            0,
            &fds,
        );
        if (std.posix.errno(rc) != .SUCCESS) {
            return CapIoError.IoFailure;
        }
        return .{
            .a = .{ .fd = fds[0], .owned = true },
            .b = .{ .fd = fds[1], .owned = true },
        };
    }

    pub fn close(*_) {
        if (_.owned) {
            posixClose(_.fd);
            _.owned = false;
        }
    }

    pub fn rawFd(): std.posix.socket_t {
        return _.fd;
    }

    pub fn send(*_, data: []const u8): usize! {
        return posixSend(_.fd, data, 0);
    }

    pub fn recv(*_, buf: []u8): usize! {
        return posixRecv(_.fd, buf, 0);
    }

    pub fn shutdown(*_, how: Shutdown): void! {
        try posixShutdown(_.fd, how.toPosixHow());
    }

    pub fn tryClone(): UnixDatagram! {
        const dup_fd = try posixDup(_.fd);
        return .{ .fd = dup_fd, .owned = true };
    }
}

/// Capability-confined Unix domain listener (`cap_std::os::unix::net::UnixListener`).
pub struct UnixListener {
    fd: std.posix.socket_t;
    owned: bool = true;

    /// Bind a Unix listener at a path strictly validated beneath `dir` (using full resolved sandbox path).
    pub static fn bindInDir(
        allocator: std.mem.Allocator,
        dir: Dir,
        dir_abs_path: []const u8,
        rel_socket_path: []const u8,
    ): UnixListener! {
        const resolved_rel = try resolvePathBeneathDir(allocator, dir.innerHandle(), rel_socket_path, .no);
        defer { unsafe { allocator.free(resolved_rel); } }

        const full_path = try std.fmt.allocPrint(allocator, "{s}/{s}", .{ dir_abs_path, resolved_rel });
        defer { unsafe { allocator.free(full_path); } }

        const addr = try PosixAddr.initUnix(full_path);
        const sock_fd = try posixSocket(
            std.posix.AF.UNIX,
            std.posix.SOCK.STREAM | std.posix.SOCK.CLOEXEC,
            0,
        );
        errdefer posixClose(sock_fd);

        try posixBind(sock_fd, &addr.any, addr.getOsSockLen());
        try posixListen(sock_fd, 128);
        return .{ .fd = sock_fd, .owned = true };
    }

    /// Connect a `UnixStream` to a socket strictly validated beneath `dir`.
    pub static fn connectInDir(
        allocator: std.mem.Allocator,
        dir: Dir,
        dir_abs_path: []const u8,
        rel_socket_path: []const u8,
    ): UnixStream! {
        const resolved_rel = try resolvePathBeneathDir(allocator, dir.innerHandle(), rel_socket_path, .yes);
        defer { unsafe { allocator.free(resolved_rel); } }

        const full_path = try std.fmt.allocPrint(allocator, "{s}/{s}", .{ dir_abs_path, resolved_rel });
        defer { unsafe { allocator.free(full_path); } }

        const addr = try PosixAddr.initUnix(full_path);
        const sock_fd = try posixSocket(
            std.posix.AF.UNIX,
            std.posix.SOCK.STREAM | std.posix.SOCK.CLOEXEC,
            0,
        );
        errdefer posixClose(sock_fd);

        try posixConnect(sock_fd, &addr.any, addr.getOsSockLen());
        return UnixStream.fromSocketFd(sock_fd);
    }

    pub fn close(*_) {
        if (_.owned) {
            posixClose(_.fd);
            _.owned = false;
        }
    }

    pub fn accept(*_): UnixStream! {
        const client_fd = try posixAccept(
            _.fd,
            null,
            null,
            std.posix.SOCK.CLOEXEC,
        );
        return UnixStream.fromSocketFd(client_fd);
    }
}
