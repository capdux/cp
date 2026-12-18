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

    pub fn toPosixHow(): c_int {
        return switch (_) {
            .read => 0,
            .write => 1,
            .both => 2,
        };
    }
};

/// POSIX socket address container replacing removed Zig `std.net.Address`.
pub const PosixAddr = extern union {
    any: std.posix.sockaddr,
    in: std.posix.sockaddr.in,
    in6: std.posix.sockaddr.in6,
    un: std.posix.sockaddr.un,
    storage: std.posix.sockaddr.storage,

    pub fn getOsSockLen(): std.posix.socklen_t {
        return switch (_.any.family) {
            std.posix.AF.INET => @sizeOf(std.posix.sockaddr.in),
            std.posix.AF.INET6 => @sizeOf(std.posix.sockaddr.in6),
            std.posix.AF.UNIX => @sizeOf(std.posix.sockaddr.un),
            else => @sizeOf(std.posix.sockaddr.storage),
        };
    }

    pub fn getPort(): u16 {
        return switch (_.any.family) {
            std.posix.AF.INET => std.mem.bigToNative(u16, _.in.port),
            std.posix.AF.INET6 => std.mem.bigToNative(u16, _.in6.port),
            else => 0,
        };
    }

    pub static fn initIp4(octets: [4]u8, port: u16): PosixAddr {
        let sa: PosixAddr = std.mem.zeroes(PosixAddr);
        sa.in = .{
            .family = std.posix.AF.INET,
            .port = std.mem.nativeToBig(u16, port),
            .addr = @bitCast(octets),
            .zero = .{ 0, 0, 0, 0, 0, 0, 0, 0 },
        };
        return sa;
    }

    pub static fn initIp6(octets: [16]u8, port: u16, flowinfo: u32, scope_id: u32): PosixAddr {
        let sa: PosixAddr = std.mem.zeroes(PosixAddr);
        sa.in6 = .{
            .family = std.posix.AF.INET6,
            .port = std.mem.nativeToBig(u16, port),
            .flowinfo = flowinfo,
            .addr = octets,
            .scope_id = scope_id,
        };
        return sa;
    }

    pub static fn initUnix(path: []const u8): PosixAddr! {
        let sa: PosixAddr = std.mem.zeroes(PosixAddr);
        if (path.len >= sa.un.path.len) return CapIoError.NameTooLong;
        sa.un.family = std.posix.AF.UNIX;
        @memcpy(sa.un.path[0..path.len], path);
        sa.un.path[path.len] = 0;
        return sa;
    }
};

/// Convert a `cap-primitives` `SocketAddr` into a `PosixAddr`.
pub fn toZigNetAddr(addr: SocketAddr): PosixAddr {
    return switch (addr.ip) {
        .v4 => |v4| PosixAddr.initIp4(v4.octets, addr.port),
        .v6 => |v6| PosixAddr.initIp6(v6.octets, addr.port, 0, 0),
    };
}

/// Convert a `PosixAddr` into a `cap-primitives` `SocketAddr`.
pub fn fromZigNetAddr(addr: PosixAddr): SocketAddr {
    return switch (addr.any.family) {
        std.posix.AF.INET => blk: {
            const bytes: [4]u8 = @bitCast(addr.in.addr);
            break :blk SocketAddr.initV4(bytes[0], bytes[1], bytes[2], bytes[3], addr.getPort());
        },
        std.posix.AF.INET6 => blk: {
            const v6 = Ipv6Addr{ .octets = addr.in6.addr };
            break :blk SocketAddr.initV6(v6, addr.getPort());
        },
        else => SocketAddr.initV4(0, 0, 0, 0, 0),
    };
}

pub fn posixClose(fd: std.posix.fd_t) {
    * = std.c.close(fd);
}

pub fn posixSocket(domain: u32, sock_type: u32, protocol: u32): std.posix.socket_t! {
    const rc = std.c.socket(@intCast(domain), @intCast(sock_type), @intCast(protocol));
    if (rc < 0) return CapIoError.IoFailure;
    return @intCast(rc);
}

pub fn posixConnect(fd: std.posix.socket_t, addr: *const std.posix.sockaddr, len: std.posix.socklen_t): void! {
    const rc = std.c.connect(fd, addr, len);
    if (rc < 0) return CapIoError.IoFailure;
}

pub fn posixBind(fd: std.posix.socket_t, addr: *const std.posix.sockaddr, len: std.posix.socklen_t): void! {
    const rc = std.c.bind(fd, addr, len);
    if (rc < 0) return CapIoError.IoFailure;
}

pub fn posixListen(fd: std.posix.socket_t, backlog: u31): void! {
    const rc = std.c.listen(fd, @intCast(backlog));
    if (rc < 0) return CapIoError.IoFailure;
}

pub fn posixAccept(fd: std.posix.socket_t, addr: (*std.posix.sockaddr)?, len: (*std.posix.socklen_t)?, flags: u32): std.posix.socket_t! {
    const rc = std.os.linux.accept4(fd, addr, len, flags);
    if (std.posix.errno(rc) != .SUCCESS) return CapIoError.IoFailure;
    return @intCast(rc);
}

pub fn posixRead(fd: std.posix.fd_t, buf: []u8): usize! {
    const rc = std.c.read(fd, buf.ptr, buf.len);
    if (rc < 0) return CapIoError.IoFailure;
    return @intCast(rc);
}

pub fn posixWrite(fd: std.posix.fd_t, data: []const u8): usize! {
    const rc = std.c.write(fd, data.ptr, data.len);
    if (rc < 0) return CapIoError.IoFailure;
    return @intCast(rc);
}

pub fn posixRecv(fd: std.posix.socket_t, buf: []u8, flags: u32): usize! {
    const rc = std.c.recv(fd, buf.ptr, buf.len, @intCast(flags));
    if (rc < 0) return CapIoError.IoFailure;
    return @intCast(rc);
}

pub fn posixRecvFrom(fd: std.posix.socket_t, buf: []u8, flags: u32, addr: (*std.posix.sockaddr)?, len: (*std.posix.socklen_t)?): usize! {
    const rc = std.c.recvfrom(fd, buf.ptr, buf.len, @intCast(flags), addr, len);
    if (rc < 0) return CapIoError.IoFailure;
    return @intCast(rc);
}

pub fn posixSend(fd: std.posix.socket_t, data: []const u8, flags: u32): usize! {
    const rc = std.c.send(fd, data.ptr, data.len, @intCast(flags));
    if (rc < 0) return CapIoError.IoFailure;
    return @intCast(rc);
}

pub fn posixSendTo(fd: std.posix.socket_t, data: []const u8, flags: u32, addr: *const std.posix.sockaddr, len: std.posix.socklen_t): usize! {
    const rc = std.c.sendto(fd, data.ptr, data.len, @intCast(flags), addr, len);
    if (rc < 0) return CapIoError.IoFailure;
    return @intCast(rc);
}

pub fn posixShutdown(fd: std.posix.socket_t, how: c_int): void! {
    const rc = std.c.shutdown(fd, how);
    if (rc < 0) return CapIoError.IoFailure;
}

pub fn posixGetSockName(fd: std.posix.socket_t, addr: *std.posix.sockaddr, len: *std.posix.socklen_t): void! {
    const rc = std.c.getsockname(fd, addr, len);
    if (rc < 0) return CapIoError.IoFailure;
}

pub fn posixGetPeerName(fd: std.posix.socket_t, addr: *std.posix.sockaddr, len: *std.posix.socklen_t): void! {
    const rc = std.c.getpeername(fd, addr, len);
    if (rc < 0) return CapIoError.IoFailure;
}

pub fn posixSetSockOpt(fd: std.posix.socket_t, level: i32, optname: u32, opt: []const u8): void! {
    const rc = std.c.setsockopt(fd, level, @intCast(optname), opt.ptr, @intCast(opt.len));
    if (rc < 0) return CapIoError.IoFailure;
}

pub fn posixSetNonblocking(fd: std.posix.fd_t, nonblocking: bool): void! {
    const cur_rc = std.c.fcntl(fd, std.posix.F.GETFL, @as(c_int, 0));
    if (cur_rc < 0) return CapIoError.IoFailure;
    const o_nonblock: c_int = 0o4000;
    const next: c_int = if (nonblocking) (cur_rc | o_nonblock) else (cur_rc & (~o_nonblock));
    const set_rc = std.c.fcntl(fd, std.posix.F.SETFL, next);
    if (set_rc < 0) return CapIoError.IoFailure;
}

pub fn posixDup(fd: std.posix.fd_t): std.posix.fd_t! {
    const rc = std.c.dup(fd);
    if (rc < 0) return CapIoError.IoFailure;
    return @intCast(rc);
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
        const sock_fd = try posixSocket(
            zig_addr.any.family,
            std.posix.SOCK.STREAM | std.posix.SOCK.CLOEXEC,
            std.posix.IPPROTO.TCP,
        );
        errdefer posixClose(sock_fd);

        try posixConnect(sock_fd, &zig_addr.any, zig_addr.getOsSockLen());
        return .{ .fd = sock_fd, .owned = true };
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

    pub fn readExact(*_, buf: []u8): void! {
        let filled: usize = 0;
        while (filled < buf.len) {
            const n = try _.read(buf[filled..]);
            if (n == 0) return CapIoError.UnexpectedEof;
            filled += n;
        }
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

    pub fn peek(buf: []u8): usize! {
        return posixRecv(_.fd, buf, std.posix.MSG.PEEK);
    }

    pub fn shutdown(*_, how: Shutdown): void! {
        try posixShutdown(_.fd, how.toPosixHow());
    }

    pub fn localAddr(): SocketAddr! {
        let sa: PosixAddr = std.mem.zeroes(PosixAddr);
        let len: std.posix.socklen_t = @sizeOf(PosixAddr);
        try posixGetSockName(_.fd, &sa.any, &len);
        return fromZigNetAddr(sa);
    }

    pub fn peerAddr(): SocketAddr! {
        let sa: PosixAddr = std.mem.zeroes(PosixAddr);
        let len: std.posix.socklen_t = @sizeOf(PosixAddr);
        try posixGetPeerName(_.fd, &sa.any, &len);
        return fromZigNetAddr(sa);
    }

    pub fn setNodelay(*_, enable: bool): void! {
        const val: c_int = if (enable) 1 else 0;
        try posixSetSockOpt(
            _.fd,
            std.posix.IPPROTO.TCP,
            std.posix.TCP.NODELAY,
            std.mem.asBytes(&val),
        );
        _.nodelay_cached = enable;
    }

    pub fn nodelay(): bool {
        return _.nodelay_cached;
    }

    pub fn setNonblocking(*_, nonblocking: bool): void! {
        try posixSetNonblocking(_.fd, nonblocking);
        _.nonblocking_cached = nonblocking;
    }

    pub fn tryClone(): TcpStream! {
        const dup_fd = try posixDup(_.fd);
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
        const sock_fd = try posixSocket(
            zig_addr.any.family,
            std.posix.SOCK.STREAM | std.posix.SOCK.CLOEXEC,
            std.posix.IPPROTO.TCP,
        );
        errdefer posixClose(sock_fd);

        const reuse: c_int = 1;
        posixSetSockOpt(
            sock_fd,
            std.posix.SOL.SOCKET,
            std.posix.SO.REUSEADDR,
            std.mem.asBytes(&reuse),
        ) catch {};

        try posixBind(sock_fd, &zig_addr.any, zig_addr.getOsSockLen());
        try posixListen(sock_fd, backlog);
        return .{ .fd = sock_fd, .owned = true };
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

    pub fn localAddr(): SocketAddr! {
        let sa: PosixAddr = std.mem.zeroes(PosixAddr);
        let len: std.posix.socklen_t = @sizeOf(PosixAddr);
        try posixGetSockName(_.fd, &sa.any, &len);
        return fromZigNetAddr(sa);
    }

    pub fn accept(*_): AcceptedTcp! {
        let peer_sa: PosixAddr = std.mem.zeroes(PosixAddr);
        let peer_len: std.posix.socklen_t = @sizeOf(PosixAddr);
        const client_fd = try posixAccept(
            _.fd,
            &peer_sa.any,
            &peer_len,
            std.posix.SOCK.CLOEXEC,
        );
        return .{
            .stream = TcpStream.fromSocketFd(client_fd),
            .peer = fromZigNetAddr(peer_sa),
        };
    }

    pub fn incoming(*_): Incoming {
        return .{ .listener = _ };
    }

    pub fn setNonblocking(*_, nonblocking: bool): void! {
        try posixSetNonblocking(_.fd, nonblocking);
        _.nonblocking_cached = nonblocking;
    }

    pub fn tryClone(): TcpListener! {
        const dup_fd = try posixDup(_.fd);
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
