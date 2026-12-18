// Capability-based UDP Socket (mirrors cap-std/src/net/udp_socket.rs).
const std = @import("std");
import {
    CapIoError,
    SocketAddr,
    mapZigFsError,
} from "cap-primitives";
import {
    PosixAddr,
    fromZigNetAddr,
    toZigNetAddr,
    posixClose,
    posixSocket,
    posixBind,
    posixConnect,
    posixGetSockName,
    posixGetPeerName,
    posixSend,
    posixSendTo,
    posixRecv,
    posixRecvFrom,
    posixSetSockOpt,
    posixSetNonblocking,
    posixDup,
} from "./net_tcp.cp";

/// Result of `UdpSocket.recvFrom` or `peekFrom`.
pub struct UdpRecvResult {
    bytes_read: usize;
    peer: SocketAddr;
}

/// Capability-authorized UDP socket (mirrors `cap_std::net::UdpSocket`).
pub struct UdpSocket {
    fd: std.posix.socket_t;
    owned: bool = true;
    connected: bool = false;
    nonblocking_cached: bool = false;
    broadcast_cached: bool = false;

    /// Bind a UDP socket on a pre-authorized `SocketAddr` (called through `CapPool.bindUdpSocket`).
    pub static fn bindAuthorized(addr: SocketAddr): UdpSocket! {
        const zig_addr = toZigNetAddr(addr);
        const sock_fd = try posixSocket(
            zig_addr.any.family,
            std.posix.SOCK.DGRAM | std.posix.SOCK.CLOEXEC,
            std.posix.IPPROTO.UDP,
        );
        errdefer posixClose(sock_fd);

        try posixBind(sock_fd, &zig_addr.any, zig_addr.getOsSockLen());
        return .{ .fd = sock_fd, .owned = true };
    }

    /// Create an unbound UDP socket and connect it to a pre-authorized `SocketAddr`.
    pub static fn connectAuthorized(addr: SocketAddr): UdpSocket! {
        const zig_addr = toZigNetAddr(addr);
        const sock_fd = try posixSocket(
            zig_addr.any.family,
            std.posix.SOCK.DGRAM | std.posix.SOCK.CLOEXEC,
            std.posix.IPPROTO.UDP,
        );
        errdefer posixClose(sock_fd);

        try posixConnect(sock_fd, &zig_addr.any, zig_addr.getOsSockLen());
        return .{ .fd = sock_fd, .owned = true, .connected = true };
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

    pub fn peerAddr(): SocketAddr! {
        let sa: PosixAddr = std.mem.zeroes(PosixAddr);
        let len: std.posix.socklen_t = @sizeOf(PosixAddr);
        try posixGetPeerName(_.fd, &sa.any, &len);
        return fromZigNetAddr(sa);
    }

    pub fn send(*_, data: []const u8): usize! {
        return posixSend(_.fd, data, 0);
    }

    pub fn sendToAuthorized(*_, data: []const u8, dest: SocketAddr): usize! {
        const zig_addr = toZigNetAddr(dest);
        return posixSendTo(_.fd, data, 0, &zig_addr.any, zig_addr.getOsSockLen());
    }

    pub fn recv(*_, buf: []u8): usize! {
        return posixRecv(_.fd, buf, 0);
    }

    pub fn recvFrom(*_, buf: []u8): UdpRecvResult! {
        let peer_sa: PosixAddr = std.mem.zeroes(PosixAddr);
        let peer_len: std.posix.socklen_t = @sizeOf(PosixAddr);
        const n = try posixRecvFrom(_.fd, buf, 0, &peer_sa.any, &peer_len);
        return .{
            .bytes_read = n,
            .peer = fromZigNetAddr(peer_sa),
        };
    }

    pub fn peek(buf: []u8): usize! {
        return posixRecv(_.fd, buf, std.posix.MSG.PEEK);
    }

    pub fn peekFrom(buf: []u8): UdpRecvResult! {
        let peer_sa: PosixAddr = std.mem.zeroes(PosixAddr);
        let peer_len: std.posix.socklen_t = @sizeOf(PosixAddr);
        const n = try posixRecvFrom(_.fd, buf, std.posix.MSG.PEEK, &peer_sa.any, &peer_len);
        return .{
            .bytes_read = n,
            .peer = fromZigNetAddr(peer_sa),
        };
    }

    pub fn setBroadcast(*_, enable: bool): void! {
        const val: c_int = if (enable) 1 else 0;
        try posixSetSockOpt(
            _.fd,
            std.posix.SOL.SOCKET,
            std.posix.SO.BROADCAST,
            std.mem.asBytes(&val),
        );
        _.broadcast_cached = enable;
    }

    pub fn broadcast(): bool {
        return _.broadcast_cached;
    }

    pub fn setNonblocking(*_, nonblocking: bool): void! {
        try posixSetNonblocking(_.fd, nonblocking);
        _.nonblocking_cached = nonblocking;
    }

    pub fn tryClone(): UdpSocket! {
        const dup_fd = try posixDup(_.fd);
        return .{
            .fd = dup_fd,
            .owned = true,
            .connected = _.connected,
            .nonblocking_cached = _.nonblocking_cached,
            .broadcast_cached = _.broadcast_cached,
        };
    }
}
