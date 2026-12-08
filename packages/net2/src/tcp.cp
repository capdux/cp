// net2/src/tcp.cp — TcpBuilder, TcpStream (with TcpStreamExt), and TcpListener (with TcpListenerExt)
const std = @import("std");
import { Net2Error, Duration, ShutdownHow, SocketAddr } from "./utils.cp";
import { RawSocket } from "./socket.cp";
import {
    SOL_SOCKET,
    IPPROTO_IP,
    IPPROTO_IPV6,
    IPPROTO_TCP,
    SO_REUSEADDR,
    SO_REUSEPORT,
    SO_KEEPALIVE,
    SO_RCVBUF,
    SO_SNDBUF,
    SO_RCVTIMEO,
    SO_SNDTIMEO,
    TCP_NODELAY,
    TCP_KEEPIDLE,
    IP_TTL,
    IPV6_V6ONLY,
    setOptInt,
    getOptInt,
    setOptBool,
    getOptBool,
    setLingerOpt,
    getLingerOpt,
    setTimeoutOpt,
    getTimeoutOpt,
} from "./sockopts.cp";

/// Accepted TCP connection + peer address returned by `TcpListener.accept()`.
pub struct TcpAcceptResult {
    stream: TcpStream,
    peer: SocketAddr,
}

/// TCP stream with full `net2::TcpStreamExt` socket option surface.
pub struct TcpStream {
    sock: RawSocket,

    pub static fn fromRawSocket(sock: RawSocket): TcpStream {
        return TcpStream { sock: sock };
    }

    pub static fn connect(addr: SocketAddr): !TcpStream {
        let sock = if (addr.isIpv4()) try RawSocket.newV4Stream() else try RawSocket.newV6Stream();
        errdefer sock.close();
        try sock.connect(addr);
        return TcpStream { sock: sock };
    }

    pub fn asRawFd(): i32 { return _.sock.asRawFd(); }
    pub fn localAddr(): !SocketAddr { return _.sock.getsockname(); }
    pub fn peerAddr(): !SocketAddr { return _.sock.getpeername(); }
    pub fn read(buf: []u8): !usize { return _.sock.read(buf); }
    pub fn write(data: []const u8): !usize { return _.sock.write(data); }
    pub fn writeAll(data: []const u8): !void { return _.sock.writeAll(data); }
    pub fn peek(buf: []u8): !usize { return _.sock.peek(buf); }
    pub fn shutdown(how: ShutdownHow): !void { return _.sock.shutdown(how); }
    pub fn tryClone(): !TcpStream { return TcpStream { sock: try _.sock.tryClone() }; }
    pub fn setNonblocking(nb: bool): !void { return _.sock.setNonblocking(nb); }
    pub fn isNonblocking(): !bool { return _.sock.isNonblocking(); }
    pub fn takeError(): !i32? { return _.sock.takeError(); }
    pub fn close(*_) { _.sock.close(); }

    // --- TcpStreamExt options ---

    pub fn setNodelay(enabled: bool): !void {
        return setOptBool(_.sock.fd, IPPROTO_TCP, TCP_NODELAY, enabled);
    }

    pub fn nodelay(): !bool {
        return getOptBool(_.sock.fd, IPPROTO_TCP, TCP_NODELAY);
    }

    pub fn setKeepalive(ka_dur: Duration?): !void {
        if (dur := ka_dur) {
            try setOptBool(_.sock.fd, SOL_SOCKET, SO_KEEPALIVE, true);
            const secs: i32 = @intCast(if (dur.asSecs() == 0) 1 else dur.asSecs());
            try setOptInt(_.sock.fd, IPPROTO_TCP, TCP_KEEPIDLE, secs);
        } else {
            try setOptBool(_.sock.fd, SOL_SOCKET, SO_KEEPALIVE, false);
        }
    }

    pub fn keepalive(): !Duration? {
        const enabled = try getOptBool(_.sock.fd, SOL_SOCKET, SO_KEEPALIVE);
        if (!enabled) return null;
        const secs = try getOptInt(_.sock.fd, IPPROTO_TCP, TCP_KEEPIDLE);
        return Duration.fromSecs(if (secs < 0) 0 else @intCast(secs));
    }

    pub fn setKeepaliveMs(keepalive_ms: u32?): !void {
        if (ms := keepalive_ms) {
            return _.setKeepalive(Duration.fromMillis(@intCast(ms)));
        }
        return _.setKeepalive(null);
    }

    pub fn keepaliveMs(): !u32? {
        const ka = try _.keepalive();
        if (dur := ka) {
            return @intCast(dur.asMillis());
        }
        return null;
    }

    pub fn setLinger(dur: Duration?): !void {
        return setLingerOpt(_.sock.fd, dur);
    }

    pub fn linger(): !Duration? {
        return getLingerOpt(_.sock.fd);
    }

    pub fn setTtl(ttl_val: u32): !void {
        return setOptInt(_.sock.fd, IPPROTO_IP, IP_TTL, @intCast(ttl_val));
    }

    pub fn ttl(): !u32 {
        const v = try getOptInt(_.sock.fd, IPPROTO_IP, IP_TTL);
        return if (v < 0) 0 else @intCast(v);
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
}

/// TCP listener with full `net2::TcpListenerExt` socket option surface.
pub struct TcpListener {
    sock: RawSocket,

    pub static fn fromRawSocket(sock: RawSocket): TcpListener {
        return TcpListener { sock: sock };
    }

    pub fn asRawFd(): i32 { return _.sock.asRawFd(); }
    pub fn localAddr(): !SocketAddr { return _.sock.getsockname(); }
    pub fn tryClone(): !TcpListener { return TcpListener { sock: try _.sock.tryClone() }; }
    pub fn setNonblocking(nb: bool): !void { return _.sock.setNonblocking(nb); }
    pub fn isNonblocking(): !bool { return _.sock.isNonblocking(); }
    pub fn takeError(): !i32? { return _.sock.takeError(); }
    pub fn close(*_) { _.sock.close(); }

    pub fn accept(): !TcpAcceptResult {
        const res = try _.sock.accept();
        return TcpAcceptResult {
            stream: TcpStream.fromRawSocket(res.socket),
            peer: res.peer,
        };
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
}

/// An "in progress" TCP socket builder mirroring `net2::TcpBuilder`.
/// Allows configuring socket options (SO_REUSEADDR, SO_REUSEPORT, IPV6_V6ONLY, IP_TTL)
/// prior to calling `bind()`, `listen()`, or `connect()`.
pub struct TcpBuilder {
    sock: RawSocket,
    consumed: bool,

    /// Create a new IPv4 TCP socket builder.
    pub static fn newV4(): !TcpBuilder {
        return TcpBuilder {
            sock: try RawSocket.newV4Stream(),
            consumed: false,
        };
    }

    /// Create a new IPv6 TCP socket builder.
    pub static fn newV6(): !TcpBuilder {
        return TcpBuilder {
            sock: try RawSocket.newV6Stream(),
            consumed: false,
        };
    }

    pub fn asRawFd(): i32 {
        return _.sock.asRawFd();
    }

    /// Bind this TCP socket to `addr`.
    pub fn bind(*_, addr: SocketAddr): !*TcpBuilder {
        if (_.consumed) return Net2Error.SocketClosed;
        try _.sock.bind(addr);
        return _;
    }

    /// Mark the socket as listening with the given `backlog` and convert into `TcpListener`.
    pub fn listen(*_, backlog: i32): !TcpListener {
        if (_.consumed) return Net2Error.SocketClosed;
        try _.sock.listen(backlog);
        return _.toTcpListener();
    }

    /// Connect this socket to `addr` and convert into `TcpStream`.
    pub fn connect(*_, addr: SocketAddr): !TcpStream {
        if (_.consumed) return Net2Error.SocketClosed;
        try _.sock.connect(addr);
        return _.toTcpStream();
    }

    /// Consume this builder and transfer ownership of the underlying fd into a `TcpStream`.
    pub fn toTcpStream(*_): !TcpStream {
        if (_.consumed) return Net2Error.SocketClosed;
        const fd = _.sock.intoRawFd();
        _.consumed = true;
        return TcpStream.fromRawSocket(RawSocket.fromRawFd(fd, _.sock.family));
    }

    /// Consume this builder and transfer ownership of the underlying fd into a `TcpListener`.
    pub fn toTcpListener(*_): !TcpListener {
        if (_.consumed) return Net2Error.SocketClosed;
        const fd = _.sock.intoRawFd();
        _.consumed = true;
        return TcpListener.fromRawSocket(RawSocket.fromRawFd(fd, _.sock.family));
    }

    pub fn localAddr(): !SocketAddr {
        if (_.consumed) return Net2Error.SocketClosed;
        return _.sock.getsockname();
    }

    pub fn ttl(*_, ttl_val: u32): !*TcpBuilder {
        if (_.consumed) return Net2Error.SocketClosed;
        try setOptInt(_.sock.fd, IPPROTO_IP, IP_TTL, @intCast(ttl_val));
        return _;
    }

    pub fn onlyV6(*_, only_v6: bool): !*TcpBuilder {
        if (_.consumed) return Net2Error.SocketClosed;
        try setOptBool(_.sock.fd, IPPROTO_IPV6, IPV6_V6ONLY, only_v6);
        return _;
    }

    pub fn reuseAddress(*_, reuse: bool): !*TcpBuilder {
        if (_.consumed) return Net2Error.SocketClosed;
        try setOptBool(_.sock.fd, SOL_SOCKET, SO_REUSEADDR, reuse);
        return _;
    }

    pub fn getReuseAddress(): !bool {
        if (_.consumed) return Net2Error.SocketClosed;
        return getOptBool(_.sock.fd, SOL_SOCKET, SO_REUSEADDR);
    }

    pub fn reusePort(*_, reuse: bool): !*TcpBuilder {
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
