// Capability-based TCP Listener, TCP Stream, and Incoming iterator
// (mirrors cap-std/src/net/tcp_listener.rs, tcp_stream.rs, incoming.rs).
const std = @import("std");
import {
    CapIoError,
    Duration,
    IpAddr,
    Ipv4Addr,
    Ipv6Addr,
    SocketAddr,
    mapZigFsError,
} from "cap-primitives";

/// Shutdown direction matching `std::net::Shutdown`.
pub const Shutdown = enum(u8) {
    read,
    write,
    both,

    pub fn toPosixHow(): std.posix.ShutdownHow {
        return switch (_) {
            .read => .recv,
            .write => .send,
            .both => .both,
        };
    }
};

/// Convert a `cap-primitives` `SocketAddr` into a Zig `std.net.Address`.
pub fn toZigNetAddr(addr: SocketAddr): std.net.Address {
    return switch (addr.ip) {
        .v4 => |v4| std.net.Address.initIp4(v4.octets, addr.port),
        .v6 => |v6| std.net.Address.initIp6(v6.octets, addr.port, 0, 0),
    };
}

/// Convert a Zig `std.net.Address` into a `cap-primitives` `SocketAddr`.
pub fn fromZigNetAddr(addr: std.net.Address): SocketAddr {
    return switch (addr.any.family) {
        std.posix.AF.INET => blk: {
            const bytes: [4]u8 = @bitCast(addr.in.sa.addr);
            break :blk SocketAddr.initV4(bytes[0], bytes[1], bytes[2], bytes[3], addr.getPort());
        },
        std.posix.AF.INET6 => blk: {
            const v6 = Ipv6Addr{ .octets = addr.in6.sa.addr };
            break :blk SocketAddr.initV6(v6, addr.getPort());
        },
        else => SocketAddr.initV4(0, 0, 0, 0, 0),
    };
}

/// Capability-authorized TCP stream (mirrors `cap_std::net::TcpStream`).
pub struct TcpStream {
    fd: std.posix.socket_t;
    owned: bool = true;
    nodelay_cached: bool = false;
    nonblocking_cached: bool = false;

    pub static fn fromSocketFd(fd: std.posix.socket_t): TcpStream {
        return .{ .fd = fd, .owned = true };
    }

    /// Connect to a pre-authorized `SocketAddr` (called through `CapPool.connectTcpStream`).
    pub static fn connectAuthorized(addr: SocketAddr): TcpStream! {
        const zig_addr = toZigNetAddr(addr);
        const sock_fd = std.posix.socket(
            zig_addr.any.family,
            std.posix.SOCK.STREAM | std.posix.SOCK.CLOEXEC,
            std.posix.IPPROTO.TCP,
        ) catch |e| return mapZigFsError(e);
        errdefer std.posix.close(sock_fd);

        std.posix.connect(sock_fd, &zig_addr.any, zig_addr.getOsSockLen()) catch |e| return mapZigFsError(e);
        return .{ .fd = sock_fd, .owned = true };
    }

    pub fn close(*_) {
        if (_.owned) {
            std.posix.close(_.fd);
            _.owned = false;
        }
    }

    pub fn rawFd(): std.posix.socket_t {
        return _.fd;
    }

    pub fn read(*_, buf: []u8): usize! {
        return std.posix.read(_.fd, buf) catch |e| return mapZigFsError(e);
    }

    pub fn readExact(*_, buf: []u8): void! {
        let filled: usize = 0;
        while (filled < buf.len) {
            const n = try _.read(buf[filled..]);
            if (n == 0) return CapIoError.UnexpectedEof;
            filled += n;
        }
    }

    pub fn write(*_, data: []const u8): usize! {
        return std.posix.write(_.fd, data) catch |e| return mapZigFsError(e);
    }

    pub fn writeAll(*_, data: []const u8): void! {
        let sent: usize = 0;
        while (sent < data.len) {
            const n = try _.write(data[sent..]);
            if (n == 0) return CapIoError.BrokenPipe;
            sent += n;
        }
    }

    pub fn peek(buf: []u8): usize! {
        return std.posix.recv(_.fd, buf, std.posix.MSG.PEEK) catch |e| return mapZigFsError(e);
    }

    pub fn shutdown(*_, how: Shutdown): void! {
        std.posix.shutdown(_.fd, how.toPosixHow()) catch |e| return mapZigFsError(e);
    }

    pub fn localAddr(): SocketAddr! {
        let sa: std.net.Address = undefined;
        let len: std.posix.socklen_t = @sizeOf(std.net.Address);
        std.posix.getsockname(_.fd, &sa.any, &len) catch |e| return mapZigFsError(e);
        return fromZigNetAddr(sa);
    }

    pub fn peerAddr(): SocketAddr! {
        let sa: std.net.Address = undefined;
        let len: std.posix.socklen_t = @sizeOf(std.net.Address);
        std.posix.getpeername(_.fd, &sa.any, &len) catch |e| return mapZigFsError(e);
        return fromZigNetAddr(sa);
    }

    pub fn setNodelay(*_, enable: bool): void! {
        const val: c_int = if (enable) 1 else 0;
        std.posix.setsockopt(
            _.fd,
            std.posix.IPPROTO.TCP,
            std.posix.TCP.NODELAY,
            std.mem.asBytes(&val),
        ) catch |e| return mapZigFsError(e);
        _.nodelay_cached = enable;
    }

    pub fn nodelay(): bool {
        return _.nodelay_cached;
    }

    pub fn setNonblocking(*_, nonblocking: bool): void! {
        const cur = std.posix.fcntl(_.fd, std.posix.F.GETFL, 0) catch |e| return mapZigFsError(e);
        const o_nonblock: usize = 0o4000;
        const next = if (nonblocking) (cur | o_nonblock) else (cur & (~o_nonblock));
        * = std.posix.fcntl(_.fd, std.posix.F.SETFL, next) catch |e| return mapZigFsError(e);
        _.nonblocking_cached = nonblocking;
    }

    pub fn tryClone(): TcpStream! {
        const dup_fd = std.posix.dup(_.fd) catch |e| return mapZigFsError(e);
        return .{
            .fd = dup_fd,
            .owned = true,
            .nodelay_cached = _.nodelay_cached,
            .nonblocking_cached = _.nonblocking_cached,
        };
    }
}

/// Accepted TCP connection pairing the new `TcpStream` with its peer `SocketAddr`.
pub struct AcceptedTcp {
    stream: TcpStream;
    peer: SocketAddr;
}

/// Capability-authorized TCP listener (mirrors `cap_std::net::TcpListener`).
pub struct TcpListener {
    fd: std.posix.socket_t;
    owned: bool = true;
    nonblocking_cached: bool = false;

    /// Bind and listen on a pre-authorized `SocketAddr` (called through `CapPool.bindTcpListener`).
    pub static fn bindAuthorized(addr: SocketAddr, backlog: u31): TcpListener! {
        const zig_addr = toZigNetAddr(addr);
        const sock_fd = std.posix.socket(
            zig_addr.any.family,
            std.posix.SOCK.STREAM | std.posix.SOCK.CLOEXEC,
            std.posix.IPPROTO.TCP,
        ) catch |e| return mapZigFsError(e);
        errdefer std.posix.close(sock_fd);

        const reuse: c_int = 1;
        std.posix.setsockopt(
            sock_fd,
            std.posix.SOL.SOCKET,
            std.posix.SO.REUSEADDR,
            std.mem.asBytes(&reuse),
        ) catch {};

        std.posix.bind(sock_fd, &zig_addr.any, zig_addr.getOsSockLen()) catch |e| return mapZigFsError(e);
        std.posix.listen(sock_fd, backlog) catch |e| return mapZigFsError(e);
        return .{ .fd = sock_fd, .owned = true };
    }

    pub fn close(*_) {
        if (_.owned) {
            std.posix.close(_.fd);
            _.owned = false;
        }
    }

    pub fn rawFd(): std.posix.socket_t {
        return _.fd;
    }

    pub fn localAddr(): SocketAddr! {
        let sa: std.net.Address = undefined;
        let len: std.posix.socklen_t = @sizeOf(std.net.Address);
        std.posix.getsockname(_.fd, &sa.any, &len) catch |e| return mapZigFsError(e);
        return fromZigNetAddr(sa);
    }

    pub fn accept(*_): AcceptedTcp! {
        let peer_sa: std.net.Address = undefined;
        let peer_len: std.posix.socklen_t = @sizeOf(std.net.Address);
        const client_fd = std.posix.accept(
            _.fd,
            &peer_sa.any,
            &peer_len,
            std.posix.SOCK.CLOEXEC,
        ) catch |e| return mapZigFsError(e);
        return .{
            .stream = TcpStream.fromSocketFd(client_fd),
            .peer = fromZigNetAddr(peer_sa),
        };
    }

    pub fn incoming(*_): Incoming {
        return .{ .listener = _ };
    }

    pub fn setNonblocking(*_, nonblocking: bool): void! {
        const cur = std.posix.fcntl(_.fd, std.posix.F.GETFL, 0) catch |e| return mapZigFsError(e);
        const o_nonblock: usize = 0o4000;
        const next = if (nonblocking) (cur | o_nonblock) else (cur & (~o_nonblock));
        * = std.posix.fcntl(_.fd, std.posix.F.SETFL, next) catch |e| return mapZigFsError(e);
        _.nonblocking_cached = nonblocking;
    }

    pub fn tryClone(): TcpListener! {
        const dup_fd = std.posix.dup(_.fd) catch |e| return mapZigFsError(e);
        return .{
            .fd = dup_fd,
            .owned = true,
            .nonblocking_cached = _.nonblocking_cached,
        };
    }
}

/// Iterator over incoming TCP connections (`cap_std::net::Incoming`).
pub struct Incoming {
    listener: *TcpListener;

    pub fn next(*_): AcceptedTcp! {
        return _.listener.accept();
    }
}
