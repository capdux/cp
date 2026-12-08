// Async-ergonomic UDP datagram socket.
// Ported 1:1 from crates.io/async-net@2.0.0 src/udp.rs.

import { Ipv4Addr } from "cap:net";
import {
    SocketAddr,
    resolve,
    socketAddrFromStorage,
    setFdNonblocking,
    pollFd,
    fdLocalAddr,
    fdPeerAddr,
    setSockOptInt,
    getSockOptInt,
    AF_INET_VAL,
    AF_INET6_VAL,
    SOCK_DGRAM_VAL,
    SOCK_CLOEXEC_VAL,
    SOL_SOCKET_VAL,
    SO_BROADCAST_VAL,
    IPPROTO_IP_VAL,
    IP_TTL_VAL,
    IP_MULTICAST_TTL_VAL,
    IP_MULTICAST_LOOP_VAL,
    IP_ADD_MEMBERSHIP_VAL,
    IP_DROP_MEMBERSHIP_VAL,
    MSG_PEEK_VAL,
    MSG_NOSIGNAL_VAL,
    POLLIN_VAL,
    POLLOUT_VAL,
    EINTR_VAL,
    EAGAIN_VAL,
} from "./addr.cp";

const std = @import("std");
const c = std.c;

/// Result of `UdpSocket.recvFrom()` / `peekFrom()`.
pub struct UdpRecvResult {
    pub bytes: usize,
    pub peer_addr: SocketAddr,
}

/// IPv4 multicast membership request struct (`struct ip_mreq`).
@[repr(C)]
pub struct IpMreq {
    pub imr_multiaddr: u32,
    pub imr_interface: u32,
}

fn ipv4ToNetU32(ip: Ipv4Addr): u32 {
    const o = ip.octets;
    return @as(u32, o[0]) | (@as(u32, o[1]) << 8) | (@as(u32, o[2]) << 16) | (@as(u32, o[3]) << 24);
}

/// A UDP socket (`async_net::UdpSocket`).
pub struct UdpSocket {
    pub fd: i32,
    pub nonblocking: bool,

    /// Bind a new UDP socket to a string address such as `"127.0.0.1:0"`.
    pub static fn bind(allocator: std.mem.Allocator, addr_str: []const u8): !UdpSocket {
        let addrs = try resolve(allocator, addr_str);
        defer addrs.deinit();
        let last_err: anyerror = error.BindFailed;
        for (a of addrs.items) {
            const sock = UdpSocket.bindAddr(a) catch |e| {
                last_err = e;
                continue;
            };
            return sock;
        }
        return last_err;
    }

    /// Bind a new UDP socket to a specific `SocketAddr`.
    pub static fn bindAddr(addr: SocketAddr): !UdpSocket {
        const domain: c_uint = if (addr.isIpv4()) @intCast(AF_INET_VAL) else @intCast(AF_INET6_VAL);
        const fd = unsafe { c.socket(domain, SOCK_DGRAM_VAL | SOCK_CLOEXEC_VAL, 0) };
        if (fd < 0) return error.SocketCreateFailed;
        errdefer * = unsafe { c.close(fd) };

        if (addr.isIpv4()) {
            const sin = addr.v4.toPosix();
            if (unsafe { c.bind(fd, @ptrCast(&sin), @sizeOf(c.sockaddr.in)) } != 0) {
                return error.BindFailed;
            }
        } else {
            const sin6 = addr.v6.toPosix();
            if (unsafe { c.bind(fd, @ptrCast(&sin6), @sizeOf(c.sockaddr.in6)) } != 0) {
                return error.BindFailed;
            }
        }
        return UdpSocket { fd: @intCast(fd), nonblocking: false };
    }

    pub static fn fromRawFd(fd: i32): UdpSocket {
        return UdpSocket { fd: fd, nonblocking: false };
    }

    pub fn close(*_) {
        if (_.fd >= 0) {
            * = unsafe { c.close(_.fd) };
            _.fd = -1;
        }
    }

    pub fn deinit(*_) {
        _.close();
    }

    pub fn asRawFd(): i32 {
        return _.fd;
    }

    pub fn cloneFd(): !UdpSocket {
        const dup_fd = unsafe { c.dup(_.fd) };
        if (dup_fd < 0) return error.DupFailed;
        return UdpSocket { fd: @intCast(dup_fd), nonblocking: _.nonblocking };
    }

    pub fn localAddr(): !SocketAddr { return try fdLocalAddr(_.fd); }
    pub fn peerAddr(): !SocketAddr { return try fdPeerAddr(_.fd); }

    pub fn setNonblocking(*_, nb: bool): !void {
        try setFdNonblocking(_.fd, nb);
        _.nonblocking = nb;
    }

    pub fn pollReadable(timeout_ms: i32): !bool { return try pollFd(_.fd, POLLIN_VAL, timeout_ms); }
    pub fn pollWritable(timeout_ms: i32): !bool { return try pollFd(_.fd, POLLOUT_VAL, timeout_ms); }

    /// Connect this UDP socket to a default remote address (`async_net::UdpSocket::connect`).
    pub fn connect(*_, allocator: std.mem.Allocator, addr_str: []const u8): !void {
        let addrs = try resolve(allocator, addr_str);
        defer addrs.deinit();
        let last_err: anyerror = error.ConnectFailed;
        for (a of addrs.items) {
            _.connectAddr(a) catch |e| {
                last_err = e;
                continue;
            };
            return;
        }
        return last_err;
    }

    pub fn connectAddr(*_, addr: SocketAddr): !void {
        if (addr.isIpv4()) {
            const sin = addr.v4.toPosix();
            if (unsafe { c.connect(_.fd, @ptrCast(&sin), @sizeOf(c.sockaddr.in)) } != 0) {
                return error.ConnectFailed;
            }
        } else {
            const sin6 = addr.v6.toPosix();
            if (unsafe { c.connect(_.fd, @ptrCast(&sin6), @sizeOf(c.sockaddr.in6)) } != 0) {
                return error.ConnectFailed;
            }
        }
    }

    /// Send data to the connected remote address (`async_net::UdpSocket::send`).
    pub fn send(*_, data: []const u8): !usize {
        while (true) {
            const n = unsafe { c.send(_.fd, data.ptr, data.len, MSG_NOSIGNAL_VAL) };
            if (n < 0) {
                const err_no = unsafe { c._errno().* };
                if (err_no == EINTR_VAL) continue;
                if (err_no == EAGAIN_VAL and _.nonblocking) {
                    * = try pollFd(_.fd, POLLOUT_VAL, -1);
                    continue;
                }
                return error.SendFailed;
            }
            return @intCast(n);
        }
    }

    /// Send a datagram to a specific `SocketAddr` (`async_net::UdpSocket::send_to`).
    pub fn sendTo(*_, data: []const u8, target: SocketAddr): !usize {
        while (true) {
            let n: isize = -1;
            if (target.isIpv4()) {
                const sin = target.v4.toPosix();
                n = unsafe { c.sendto(_.fd, data.ptr, data.len, MSG_NOSIGNAL_VAL, @ptrCast(&sin), @sizeOf(c.sockaddr.in)) };
            } else {
                const sin6 = target.v6.toPosix();
                n = unsafe { c.sendto(_.fd, data.ptr, data.len, MSG_NOSIGNAL_VAL, @ptrCast(&sin6), @sizeOf(c.sockaddr.in6)) };
            }
            if (n < 0) {
                const err_no = unsafe { c._errno().* };
                if (err_no == EINTR_VAL) continue;
                if (err_no == EAGAIN_VAL and _.nonblocking) {
                    * = try pollFd(_.fd, POLLOUT_VAL, -1);
                    continue;
                }
                return error.SendToFailed;
            }
            return @intCast(n);
        }
    }

    /// Receive a datagram from the connected remote address (`async_net::UdpSocket::recv`).
    pub fn recv(*_, buf: []u8): !usize {
        while (true) {
            const n = unsafe { c.recv(_.fd, buf.ptr, buf.len, 0) };
            if (n < 0) {
                const err_no = unsafe { c._errno().* };
                if (err_no == EINTR_VAL) continue;
                if (err_no == EAGAIN_VAL and _.nonblocking) {
                    * = try pollFd(_.fd, POLLIN_VAL, -1);
                    continue;
                }
                return error.RecvFailed;
            }
            return @intCast(n);
        }
    }

    /// Receive a datagram along with the sender's `SocketAddr` (`async_net::UdpSocket::recv_from`).
    pub fn recvFrom(*_, buf: []u8): !UdpRecvResult {
        while (true) {
            let storage: c.sockaddr.storage = unsafe { std.mem.zeroes(c.sockaddr.storage) };
            let len: c.socklen_t = @sizeOf(c.sockaddr.storage);
            const n = unsafe { c.recvfrom(_.fd, buf.ptr, buf.len, 0, @ptrCast(&storage), &len) };
            if (n < 0) {
                const err_no = unsafe { c._errno().* };
                if (err_no == EINTR_VAL) continue;
                if (err_no == EAGAIN_VAL and _.nonblocking) {
                    * = try pollFd(_.fd, POLLIN_VAL, -1);
                    continue;
                }
                return error.RecvFromFailed;
            }
            const peer = try socketAddrFromStorage(&storage);
            return UdpRecvResult { bytes: @intCast(n), peer_addr: peer };
        }
    }

    /// Peek at an incoming datagram without removing it (`async_net::UdpSocket::peek`).
    pub fn peek(*_, buf: []u8): !usize {
        while (true) {
            const n = unsafe { c.recv(_.fd, buf.ptr, buf.len, MSG_PEEK_VAL) };
            if (n < 0) {
                const err_no = unsafe { c._errno().* };
                if (err_no == EINTR_VAL) continue;
                if (err_no == EAGAIN_VAL and _.nonblocking) {
                    * = try pollFd(_.fd, POLLIN_VAL, -1);
                    continue;
                }
                return error.PeekFailed;
            }
            return @intCast(n);
        }
    }

    /// Peek at an incoming datagram and sender address (`async_net::UdpSocket::peek_from`).
    pub fn peekFrom(*_, buf: []u8): !UdpRecvResult {
        while (true) {
            let storage: c.sockaddr.storage = unsafe { std.mem.zeroes(c.sockaddr.storage) };
            let len: c.socklen_t = @sizeOf(c.sockaddr.storage);
            const n = unsafe { c.recvfrom(_.fd, buf.ptr, buf.len, MSG_PEEK_VAL, @ptrCast(&storage), &len) };
            if (n < 0) {
                const err_no = unsafe { c._errno().* };
                if (err_no == EINTR_VAL) continue;
                if (err_no == EAGAIN_VAL and _.nonblocking) {
                    * = try pollFd(_.fd, POLLIN_VAL, -1);
                    continue;
                }
                return error.PeekFromFailed;
            }
            const peer = try socketAddrFromStorage(&storage);
            return UdpRecvResult { bytes: @intCast(n), peer_addr: peer };
        }
    }

    pub fn setBroadcast(on: bool): !void {
        try setSockOptInt(_.fd, SOL_SOCKET_VAL, SO_BROADCAST_VAL, if (on) 1 else 0);
    }

    pub fn broadcast(): !bool {
        return (try getSockOptInt(_.fd, SOL_SOCKET_VAL, SO_BROADCAST_VAL)) != 0;
    }

    pub fn setTtl(ttl_val: u32): !void {
        try setSockOptInt(_.fd, IPPROTO_IP_VAL, IP_TTL_VAL, @intCast(ttl_val));
    }

    pub fn ttl(): !u32 {
        return @intCast(try getSockOptInt(_.fd, IPPROTO_IP_VAL, IP_TTL_VAL));
    }

    pub fn setMulticastLoopV4(on: bool): !void {
        try setSockOptInt(_.fd, IPPROTO_IP_VAL, IP_MULTICAST_LOOP_VAL, if (on) 1 else 0);
    }

    pub fn multicastLoopV4(): !bool {
        return (try getSockOptInt(_.fd, IPPROTO_IP_VAL, IP_MULTICAST_LOOP_VAL)) != 0;
    }

    pub fn setMulticastTtlV4(ttl_val: u32): !void {
        try setSockOptInt(_.fd, IPPROTO_IP_VAL, IP_MULTICAST_TTL_VAL, @intCast(ttl_val));
    }

    pub fn multicastTtlV4(): !u32 {
        return @intCast(try getSockOptInt(_.fd, IPPROTO_IP_VAL, IP_MULTICAST_TTL_VAL));
    }

    pub fn joinMulticastV4(multiaddr: Ipv4Addr, iface: Ipv4Addr): !void {
        const mreq = IpMreq {
            imr_multiaddr: ipv4ToNetU32(multiaddr),
            imr_interface: ipv4ToNetU32(iface),
        };
        if (unsafe { c.setsockopt(_.fd, IPPROTO_IP_VAL, IP_ADD_MEMBERSHIP_VAL, @ptrCast(&mreq), @sizeOf(IpMreq)) } != 0) {
            return error.JoinMulticastFailed;
        }
    }

    pub fn leaveMulticastV4(multiaddr: Ipv4Addr, iface: Ipv4Addr): !void {
        const mreq = IpMreq {
            imr_multiaddr: ipv4ToNetU32(multiaddr),
            imr_interface: ipv4ToNetU32(iface),
        };
        if (unsafe { c.setsockopt(_.fd, IPPROTO_IP_VAL, IP_DROP_MEMBERSHIP_VAL, @ptrCast(&mreq), @sizeOf(IpMreq)) } != 0) {
            return error.LeaveMulticastFailed;
        }
    }
}
