// Capability-based UDP Socket (mirrors cap-std/src/net/udp_socket.rs).
const std = @import("std");
import {
    CapIoError,
    SocketAddr,
    mapZigFsError,
} from "cap-primitives";
import { fromZigNetAddr, toZigNetAddr } from "./net_tcp.cp";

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
        const sock_fd = std.posix.socket(
            zig_addr.any.family,
            std.posix.SOCK.DGRAM | std.posix.SOCK.CLOEXEC,
            std.posix.IPPROTO.UDP,
        ) catch |e| return mapZigFsError(e);
        errdefer std.posix.close(sock_fd);

        std.posix.bind(sock_fd, &zig_addr.any, zig_addr.getOsSockLen()) catch |e| return mapZigFsError(e);
        return .{ .fd = sock_fd, .owned = true };
    }

    /// Create an unbound UDP socket and connect it to a pre-authorized `SocketAddr`.
    pub static fn connectAuthorized(addr: SocketAddr): UdpSocket! {
        const zig_addr = toZigNetAddr(addr);
        const sock_fd = std.posix.socket(
            zig_addr.any.family,
            std.posix.SOCK.DGRAM | std.posix.SOCK.CLOEXEC,
            std.posix.IPPROTO.UDP,
        ) catch |e| return mapZigFsError(e);
        errdefer std.posix.close(sock_fd);

        std.posix.connect(sock_fd, &zig_addr.any, zig_addr.getOsSockLen()) catch |e| return mapZigFsError(e);
        return .{ .fd = sock_fd, .owned = true, .connected = true };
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

    pub fn peerAddr(): SocketAddr! {
        let sa: std.net.Address = undefined;
        let len: std.posix.socklen_t = @sizeOf(std.net.Address);
        std.posix.getpeername(_.fd, &sa.any, &len) catch |e| return mapZigFsError(e);
        return fromZigNetAddr(sa);
    }

    pub fn send(*_, data: []const u8): usize! {
        return std.posix.send(_.fd, data, 0) catch |e| return mapZigFsError(e);
    }

    pub fn sendToAuthorized(*_, data: []const u8, dest: SocketAddr): usize! {
        const zig_addr = toZigNetAddr(dest);
        return std.posix.sendto(_.fd, data, 0, &zig_addr.any, zig_addr.getOsSockLen()) catch |e| return mapZigFsError(e);
    }

    pub fn recv(*_, buf: []u8): usize! {
        return std.posix.recv(_.fd, buf, 0) catch |e| return mapZigFsError(e);
    }

    pub fn recvFrom(*_, buf: []u8): UdpRecvResult! {
        let peer_sa: std.net.Address = undefined;
        let peer_len: std.posix.socklen_t = @sizeOf(std.net.Address);
        const n = std.posix.recvfrom(_.fd, buf, 0, &peer_sa.any, &peer_len) catch |e| return mapZigFsError(e);
        return .{
            .bytes_read = n,
            .peer = fromZigNetAddr(peer_sa),
        };
    }

    pub fn peek(buf: []u8): usize! {
        return std.posix.recv(_.fd, buf, std.posix.MSG.PEEK) catch |e| return mapZigFsError(e);
    }

    pub fn peekFrom(buf: []u8): UdpRecvResult! {
        let peer_sa: std.net.Address = undefined;
        let peer_len: std.posix.socklen_t = @sizeOf(std.net.Address);
        const n = std.posix.recvfrom(_.fd, buf, std.posix.MSG.PEEK, &peer_sa.any, &peer_len) catch |e| return mapZigFsError(e);
        return .{
            .bytes_read = n,
            .peer = fromZigNetAddr(peer_sa),
        };
    }

    pub fn setBroadcast(*_, enable: bool): void! {
        const val: c_int = if (enable) 1 else 0;
        std.posix.setsockopt(
            _.fd,
            std.posix.SOL.SOCKET,
            std.posix.SO.BROADCAST,
            std.mem.asBytes(&val),
        ) catch |e| return mapZigFsError(e);
        _.broadcast_cached = enable;
    }

    pub fn broadcast(): bool {
        return _.broadcast_cached;
    }

    pub fn setNonblocking(*_, nonblocking: bool): void! {
        const cur = std.posix.fcntl(_.fd, std.posix.F.GETFL, 0) catch |e| return mapZigFsError(e);
        const o_nonblock: usize = 0o4000;
        const next = if (nonblocking) (cur | o_nonblock) else (cur & (~o_nonblock));
        * = std.posix.fcntl(_.fd, std.posix.F.SETFL, next) catch |e| return mapZigFsError(e);
        _.nonblocking_cached = nonblocking;
    }

    pub fn tryClone(): UdpSocket! {
        const dup_fd = std.posix.dup(_.fd) catch |e| return mapZigFsError(e);
        return .{
            .fd = dup_fd,
            .owned = true,
            .connected = _.connected,
            .nonblocking_cached = _.nonblocking_cached,
            .broadcast_cached = _.broadcast_cached,
        };
    }
}
