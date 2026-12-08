// net2/src/udp.cp — UdpBuilder and UdpSocket (with full UdpSocketExt options)
const std = @import("std");
import { Net2Error, Duration, SocketAddr } from "./utils.cp";
import { RawSocket, RecvFromResult } from "./socket.cp";
import {
    SOL_SOCKET,
    IPPROTO_IP,
    IPPROTO_IPV6,
    SO_REUSEADDR,
    SO_REUSEPORT,
    SO_BROADCAST,
    SO_RCVBUF,
    SO_SNDBUF,
    SO_RCVTIMEO,
    SO_SNDTIMEO,
    IP_TTL,
    IP_MULTICAST_TTL,
    IP_MULTICAST_LOOP,
    IP_ADD_MEMBERSHIP,
    IP_DROP_MEMBERSHIP,
    IPV6_V6ONLY,
    IPV6_MULTICAST_IF,
    IPV6_MULTICAST_HOPS,
    IPV6_MULTICAST_LOOP,
    IPV6_ADD_MEMBERSHIP,
    IPV6_DROP_MEMBERSHIP,
    setOptInt,
    getOptInt,
    setOptBool,
    getOptBool,
    setTimeoutOpt,
    getTimeoutOpt,
    setMulticastIfV4Opt,
    getMulticastIfV4Opt,
    setMulticastMembershipV4,
    setMulticastMembershipV6,
} from "./sockopts.cp";

/// UDP datagram socket with full `net2::UdpSocketExt` socket option surface.
pub struct UdpSocket {
    sock: RawSocket,

    pub static fn fromRawSocket(sock: RawSocket): UdpSocket {
        return UdpSocket { sock: sock };
    }

    pub static fn bind(addr: SocketAddr): !UdpSocket {
        let sock = if (addr.isIpv4()) try RawSocket.newV4Dgram() else try RawSocket.newV6Dgram();
        errdefer sock.close();
        try sock.bind(addr);
        return UdpSocket { sock: sock };
    }

    pub fn asRawFd(): i32 { return _.sock.asRawFd(); }
    pub fn localAddr(): !SocketAddr { return _.sock.getsockname(); }
    pub fn connect(addr: SocketAddr): !void { return _.sock.connect(addr); }
    pub fn send(data: []const u8): !usize { return _.sock.write(data); }
    pub fn recv(buf: []u8): !usize { return _.sock.read(buf); }
    pub fn sendTo(data: []const u8, addr: SocketAddr): !usize { return _.sock.sendTo(data, addr); }
    pub fn recvFrom(buf: []u8): !RecvFromResult { return _.sock.recvFrom(buf); }
    pub fn peek(buf: []u8): !usize { return _.sock.peek(buf); }
    pub fn peekFrom(buf: []u8): !RecvFromResult { return _.sock.peekFrom(buf); }
    pub fn tryClone(): !UdpSocket { return UdpSocket { sock: try _.sock.tryClone() }; }
    pub fn setNonblocking(nb: bool): !void { return _.sock.setNonblocking(nb); }
    pub fn isNonblocking(): !bool { return _.sock.isNonblocking(); }
    pub fn takeError(): !i32? { return _.sock.takeError(); }
    pub fn close(*_) { _.sock.close(); }

    // --- UdpSocketExt options ---

    pub fn setBroadcast(enabled: bool): !void {
        return setOptBool(_.sock.fd, SOL_SOCKET, SO_BROADCAST, enabled);
    }

    pub fn broadcast(): !bool {
        return getOptBool(_.sock.fd, SOL_SOCKET, SO_BROADCAST);
    }

    pub fn setTtl(ttl_val: u32): !void {
        return setOptInt(_.sock.fd, IPPROTO_IP, IP_TTL, @intCast(ttl_val));
    }

    pub fn ttl(): !u32 {
        const v = try getOptInt(_.sock.fd, IPPROTO_IP, IP_TTL);
        return if (v < 0) 0 else @intCast(v);
    }

    pub fn setOnlyV6(only_v6: bool): !void {
        return setOptBool(_.sock.fd, IPPROTO_IPV6, IPV6_V6ONLY, only_v6);
    }

    pub fn onlyV6(): !bool {
        return getOptBool(_.sock.fd, IPPROTO_IPV6, IPV6_V6ONLY);
    }

    pub fn setReadTimeout(dur: Duration?): !void {
        return setTimeoutOpt(_.sock.fd, SO_RCVTIMEO, dur);
    }

    pub fn readTimeout(): !Duration? {
        return getTimeoutOpt(_.sock.fd, SO_RCVTIMEO);
    }

    pub fn setWriteTimeout(dur: Duration?): !void {
        return setTimeoutOpt(_.sock.fd, SO_SNDTIMEO, dur);
    }

    pub fn writeTimeout(): !Duration? {
        return getTimeoutOpt(_.sock.fd, SO_SNDTIMEO);
    }

    pub fn setRecvBufferSize(size: usize): !void {
        return setOptInt(_.sock.fd, SOL_SOCKET, SO_RCVBUF, @intCast(size));
    }

    pub fn recvBufferSize(): !usize {
        const v = try getOptInt(_.sock.fd, SOL_SOCKET, SO_RCVBUF);
        return if (v < 0) 0 else @intCast(v);
    }

    pub fn setSendBufferSize(size: usize): !void {
        return setOptInt(_.sock.fd, SOL_SOCKET, SO_SNDBUF, @intCast(size));
    }

    pub fn sendBufferSize(): !usize {
        const v = try getOptInt(_.sock.fd, SOL_SOCKET, SO_SNDBUF);
        return if (v < 0) 0 else @intCast(v);
    }

    // --- Multicast v4 options ---

    pub fn setMulticastLoopV4(loop: bool): !void {
        return setOptBool(_.sock.fd, IPPROTO_IP, IP_MULTICAST_LOOP, loop);
    }

    pub fn multicastLoopV4(): !bool {
        return getOptBool(_.sock.fd, IPPROTO_IP, IP_MULTICAST_LOOP);
    }

    pub fn setMulticastTtlV4(ttl_val: u32): !void {
        return setOptInt(_.sock.fd, IPPROTO_IP, IP_MULTICAST_TTL, @intCast(ttl_val));
    }

    pub fn multicastTtlV4(): !u32 {
        const v = try getOptInt(_.sock.fd, IPPROTO_IP, IP_MULTICAST_TTL);
        return if (v < 0) 0 else @intCast(v);
    }

    pub fn setMulticastIfV4(iface: [4]u8): !void {
        return setMulticastIfV4Opt(_.sock.fd, iface);
    }

    pub fn multicastIfV4(): ![4]u8 {
        return getMulticastIfV4Opt(_.sock.fd);
    }

    pub fn joinMulticastV4(multiaddr: [4]u8, iface: [4]u8): !void {
        return setMulticastMembershipV4(_.sock.fd, IP_ADD_MEMBERSHIP, multiaddr, iface);
    }

    pub fn leaveMulticastV4(multiaddr: [4]u8, iface: [4]u8): !void {
        return setMulticastMembershipV4(_.sock.fd, IP_DROP_MEMBERSHIP, multiaddr, iface);
    }

    // --- Multicast v6 options ---

    pub fn setMulticastLoopV6(loop: bool): !void {
        return setOptBool(_.sock.fd, IPPROTO_IPV6, IPV6_MULTICAST_LOOP, loop);
    }

    pub fn multicastLoopV6(): !bool {
        return getOptBool(_.sock.fd, IPPROTO_IPV6, IPV6_MULTICAST_LOOP);
    }

    pub fn setMulticastHopsV6(hops: u32): !void {
        return setOptInt(_.sock.fd, IPPROTO_IPV6, IPV6_MULTICAST_HOPS, @intCast(hops));
    }

    pub fn multicastHopsV6(): !u32 {
        const v = try getOptInt(_.sock.fd, IPPROTO_IPV6, IPV6_MULTICAST_HOPS);
        return if (v < 0) 0 else @intCast(v);
    }

    pub fn setMulticastIfV6(iface_idx: u32): !void {
        return setOptInt(_.sock.fd, IPPROTO_IPV6, IPV6_MULTICAST_IF, @intCast(iface_idx));
    }

    pub fn multicastIfV6(): !u32 {
        const v = try getOptInt(_.sock.fd, IPPROTO_IPV6, IPV6_MULTICAST_IF);
        return if (v < 0) 0 else @intCast(v);
    }

    pub fn joinMulticastV6(multiaddr: [16]u8, iface_idx: u32): !void {
        return setMulticastMembershipV6(_.sock.fd, IPV6_ADD_MEMBERSHIP, multiaddr, iface_idx);
    }

    pub fn leaveMulticastV6(multiaddr: [16]u8, iface_idx: u32): !void {
        return setMulticastMembershipV6(_.sock.fd, IPV6_DROP_MEMBERSHIP, multiaddr, iface_idx);
    }
}

/// An "in progress" UDP socket builder mirroring `net2::UdpBuilder`.
pub struct UdpBuilder {
    sock: RawSocket,
    consumed: bool,

    /// Create a new IPv4 UDP socket builder.
    pub static fn newV4(): !UdpBuilder {
        return UdpBuilder {
            sock: try RawSocket.newV4Dgram(),
            consumed: false,
        };
    }

    /// Create a new IPv6 UDP socket builder.
    pub static fn newV6(): !UdpBuilder {
        return UdpBuilder {
            sock: try RawSocket.newV6Dgram(),
            consumed: false,
        };
    }

    pub fn asRawFd(): i32 {
        return _.sock.asRawFd();
    }

    /// Bind this UDP socket to `addr` and consume the builder into a `UdpSocket`.
    pub fn bind(*_, addr: SocketAddr): !UdpSocket {
        if (_.consumed) return Net2Error.SocketClosed;
        try _.sock.bind(addr);
        const fd = _.sock.intoRawFd();
        _.consumed = true;
        return UdpSocket.fromRawSocket(RawSocket.fromRawFd(fd, _.sock.family));
    }

    pub fn ttl(*_, ttl_val: u32): !*UdpBuilder {
        if (_.consumed) return Net2Error.SocketClosed;
        try setOptInt(_.sock.fd, IPPROTO_IP, IP_TTL, @intCast(ttl_val));
        return _;
    }

    pub fn onlyV6(*_, only_v6: bool): !*UdpBuilder {
        if (_.consumed) return Net2Error.SocketClosed;
        try setOptBool(_.sock.fd, IPPROTO_IPV6, IPV6_V6ONLY, only_v6);
        return _;
    }

    pub fn reuseAddress(*_, reuse: bool): !*UdpBuilder {
        if (_.consumed) return Net2Error.SocketClosed;
        try setOptBool(_.sock.fd, SOL_SOCKET, SO_REUSEADDR, reuse);
        return _;
    }

    pub fn getReuseAddress(): !bool {
        if (_.consumed) return Net2Error.SocketClosed;
        return getOptBool(_.sock.fd, SOL_SOCKET, SO_REUSEADDR);
    }

    pub fn reusePort(*_, reuse: bool): !*UdpBuilder {
        if (_.consumed) return Net2Error.SocketClosed;
        try setOptBool(_.sock.fd, SOL_SOCKET, SO_REUSEPORT, reuse);
        return _;
    }

    pub fn getReusePort(): !bool {
        if (_.consumed) return Net2Error.SocketClosed;
        return getOptBool(_.sock.fd, SOL_SOCKET, SO_REUSEPORT);
    }

    pub fn takeError(): !i32? {
        if (_.consumed) return Net2Error.SocketClosed;
        return _.sock.takeError();
    }

    pub fn close(*_) {
        if (!_.consumed) {
            _.sock.close();
            _.consumed = true;
        }
    }
}
