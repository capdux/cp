// Async-ergonomic TCP listener, incoming stream, and TCP stream.
// Ported 1:1 from crates.io/async-net@2.0.0 src/tcp.rs.

import {
    SocketAddr,
    SocketAddrKind,
    Shutdown,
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
    SOCK_STREAM_VAL,
    SOCK_CLOEXEC_VAL,
    SOL_SOCKET_VAL,
    SO_REUSEADDR_VAL,
    SO_ERROR_VAL,
    IPPROTO_IP_VAL,
    IPPROTO_TCP_VAL,
    IP_TTL_VAL,
    TCP_NODELAY_VAL,
    MSG_PEEK_VAL,
    MSG_NOSIGNAL_VAL,
    POLLIN_VAL,
    POLLOUT_VAL,
    EINTR_VAL,
    EAGAIN_VAL,
    EINPROGRESS_VAL,
} from "./addr.cp";

const std = @import("std");
const c = std.c;

/// Result of `TcpListener.accept()` / `tryAccept()`.
pub struct TcpAccepted {
    pub stream: TcpStream,
    pub peer_addr: SocketAddr,
}

/// A TCP socket server, listening for connections (`async_net::TcpListener`).
pub struct TcpListener {
    pub fd: i32,
    pub nonblocking: bool,

    /// Bind a new `TcpListener` to a string address such as `"127.0.0.1:0"` or `"localhost:8080"`.
    pub static fn bind(allocator: std.mem.Allocator, addr_str: []const u8): !TcpListener {
        let addrs = try resolve(allocator, addr_str);
        defer addrs.deinit();
        let last_err: anyerror = error.BindFailed;
        for (a of addrs.items) {
            const listener = TcpListener.bindAddr(a) catch |e| {
                last_err = e;
                continue;
            };
            return listener;
        }
        return last_err;
    }

    /// Bind a new `TcpListener` to a specific `SocketAddr`.
    pub static fn bindAddr(addr: SocketAddr): !TcpListener {
        const domain: c_uint = if (addr.isIpv4()) @intCast(AF_INET_VAL) else @intCast(AF_INET6_VAL);
        const fd = unsafe { c.socket(domain, SOCK_STREAM_VAL | SOCK_CLOEXEC_VAL, 0) };
        if (fd < 0) return error.SocketCreateFailed;
        errdefer * = unsafe { c.close(fd) };

        try setSockOptInt(@intCast(fd), SOL_SOCKET_VAL, SO_REUSEADDR_VAL, 1);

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

        if (unsafe { c.listen(fd, 128) } != 0) {
            return error.ListenFailed;
        }
        return TcpListener { fd: @intCast(fd), nonblocking: false };
    }

    /// Wrap an existing raw file descriptor.
    pub static fn fromRawFd(fd: i32): TcpListener {
        return TcpListener { fd: fd, nonblocking: false };
    }

    /// Close the listener socket.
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

    pub fn localAddr(): !SocketAddr {
        return try fdLocalAddr(_.fd);
    }

    pub fn setNonblocking(*_, nb: bool): !void {
        try setFdNonblocking(_.fd, nb);
        _.nonblocking = nb;
    }

    pub fn setTtl(ttl_val: u32): !void {
        try setSockOptInt(_.fd, IPPROTO_IP_VAL, IP_TTL_VAL, @intCast(ttl_val));
    }

    pub fn ttl(): !u32 {
        const v = try getSockOptInt(_.fd, IPPROTO_IP_VAL, IP_TTL_VAL);
        return @intCast(v);
    }

    /// Accept a new incoming TCP connection, waiting until one arrives (`async_net::TcpListener::accept`).
    pub fn accept(*_): !TcpAccepted {
        while (true) {
            let storage: c.sockaddr.storage = unsafe { std.mem.zeroes(c.sockaddr.storage) };
            let len: c.socklen_t = @sizeOf(c.sockaddr.storage);
            const cfd = unsafe { c.accept(_.fd, @ptrCast(&storage), &len) };
            if (cfd < 0) {
                const err_no = unsafe { c._errno().* };
                if (err_no == EINTR_VAL) continue;
                if (err_no == EAGAIN_VAL and _.nonblocking) {
                    * = try pollFd(_.fd, POLLIN_VAL, -1);
                    continue;
                }
                return error.AcceptFailed;
            }
            const peer = try socketAddrFromStorage(&storage);
            return TcpAccepted {
                stream: TcpStream { fd: @intCast(cfd), nonblocking: false },
                peer_addr: peer,
            };
        }
    }

    /// Non-blocking accept: returns `null` immediately if no connection is pending.
    pub fn tryAccept(*_): !TcpAccepted? {
        const ready = try pollFd(_.fd, POLLIN_VAL, 0);
        if (!ready) return null;
        return try _.accept();
    }

    /// Wait up to `timeout_ms` for an incoming connection.
    pub fn acceptTimeout(*_, timeout_ms: i32): !TcpAccepted? {
        const ready = try pollFd(_.fd, POLLIN_VAL, timeout_ms);
        if (!ready) return null;
        return try _.accept();
    }

    /// Create an `Incoming` iterator over connections accepted by this listener.
    pub fn incoming(*_): TcpIncoming {
        return TcpIncoming { listener: _ };
    }
}

/// Iterator over incoming `TcpStream` connections (`async_net::Incoming`).
pub struct TcpIncoming {
    pub listener: *TcpListener,

    pub fn next(*_): !TcpStream {
        const acc = try _.listener.accept();
        return acc.stream;
    }

    pub fn tryNext(*_): !TcpStream? {
        if (acc := try _.listener.tryAccept()) {
            return acc.stream;
        }
        return null;
    }
}

/// A TCP stream between a local and a remote socket (`async_net::TcpStream`).
pub struct TcpStream {
    pub fd: i32,
    pub nonblocking: bool,

    /// Connect to a `"host:port"` string address (`async_net::TcpStream::connect`).
    pub static fn connect(allocator: std.mem.Allocator, addr_str: []const u8): !TcpStream {
        let addrs = try resolve(allocator, addr_str);
        defer addrs.deinit();
        let last_err: anyerror = error.ConnectFailed;
        for (a of addrs.items) {
            const stream = TcpStream.connectAddr(a) catch |e| {
                last_err = e;
                continue;
            };
            return stream;
        }
        return last_err;
    }

    /// Connect to a specific `SocketAddr`.
    pub static fn connectAddr(addr: SocketAddr): !TcpStream {
        const domain: c_uint = if (addr.isIpv4()) @intCast(AF_INET_VAL) else @intCast(AF_INET6_VAL);
        const fd = unsafe { c.socket(domain, SOCK_STREAM_VAL | SOCK_CLOEXEC_VAL, 0) };
        if (fd < 0) return error.SocketCreateFailed;
        errdefer * = unsafe { c.close(fd) };

        if (addr.isIpv4()) {
            const sin = addr.v4.toPosix();
            if (unsafe { c.connect(fd, @ptrCast(&sin), @sizeOf(c.sockaddr.in)) } != 0) {
                return error.ConnectFailed;
            }
        } else {
            const sin6 = addr.v6.toPosix();
            if (unsafe { c.connect(fd, @ptrCast(&sin6), @sizeOf(c.sockaddr.in6)) } != 0) {
                return error.ConnectFailed;
            }
        }
        return TcpStream { fd: @intCast(fd), nonblocking: false };
    }

    /// Connect to a `SocketAddr` with a timeout in milliseconds.
    pub static fn connectTimeout(addr: SocketAddr, timeout_ms: i32): !TcpStream {
        const domain: c_uint = if (addr.isIpv4()) @intCast(AF_INET_VAL) else @intCast(AF_INET6_VAL);
        const fd = unsafe { c.socket(domain, SOCK_STREAM_VAL | SOCK_CLOEXEC_VAL, 0) };
        if (fd < 0) return error.SocketCreateFailed;
        errdefer * = unsafe { c.close(fd) };

        try setFdNonblocking(@intCast(fd), true);
        let rc: c_int = -1;
        if (addr.isIpv4()) {
            const sin = addr.v4.toPosix();
            rc = unsafe { c.connect(fd, @ptrCast(&sin), @sizeOf(c.sockaddr.in)) };
        } else {
            const sin6 = addr.v6.toPosix();
            rc = unsafe { c.connect(fd, @ptrCast(&sin6), @sizeOf(c.sockaddr.in6)) };
        }
        if (rc != 0) {
            const err_no = unsafe { c._errno().* };
            if (err_no != EINPROGRESS_VAL) return error.ConnectFailed;
            const writable = try pollFd(@intCast(fd), POLLOUT_VAL, timeout_ms);
            if (!writable) return error.ConnectTimeout;
            const so_err = try getSockOptInt(@intCast(fd), SOL_SOCKET_VAL, SO_ERROR_VAL);
            if (so_err != 0) return error.ConnectFailed;
        }
        try setFdNonblocking(@intCast(fd), false);
        return TcpStream { fd: @intCast(fd), nonblocking: false };
    }

    pub static fn fromRawFd(fd: i32): TcpStream {
        return TcpStream { fd: fd, nonblocking: false };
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

    /// Duplicate the underlying OS socket descriptor (`TcpStream::clone`).
    pub fn cloneFd(): !TcpStream {
        const dup_fd = unsafe { c.dup(_.fd) };
        if (dup_fd < 0) return error.DupFailed;
        return TcpStream { fd: @intCast(dup_fd), nonblocking: _.nonblocking };
    }

    pub fn localAddr(): !SocketAddr { return try fdLocalAddr(_.fd); }
    pub fn peerAddr(): !SocketAddr { return try fdPeerAddr(_.fd); }

    pub fn setNonblocking(*_, nb: bool): !void {
        try setFdNonblocking(_.fd, nb);
        _.nonblocking = nb;
    }

    pub fn setNodelay(nodelay_val: bool): !void {
        try setSockOptInt(_.fd, IPPROTO_TCP_VAL, TCP_NODELAY_VAL, if (nodelay_val) 1 else 0);
    }

    pub fn nodelay(): !bool {
        const v = try getSockOptInt(_.fd, IPPROTO_TCP_VAL, TCP_NODELAY_VAL);
        return v != 0;
    }

    pub fn setTtl(ttl_val: u32): !void {
        try setSockOptInt(_.fd, IPPROTO_IP_VAL, IP_TTL_VAL, @intCast(ttl_val));
    }

    pub fn ttl(): !u32 {
        const v = try getSockOptInt(_.fd, IPPROTO_IP_VAL, IP_TTL_VAL);
        return @intCast(v);
    }

    /// Shut down the read, write, or both halves of this connection (`async_net::TcpStream::shutdown`).
    pub fn shutdown(how: Shutdown): !void {
        if (unsafe { c.shutdown(_.fd, how.toPosix()) } != 0) {
            return error.ShutdownFailed;
        }
    }

    /// Poll for read readiness (`timeout_ms = 0` non-blocking, `-1` blocking).
    pub fn pollReadable(timeout_ms: i32): !bool {
        return try pollFd(_.fd, POLLIN_VAL, timeout_ms);
    }

    /// Poll for write readiness.
    pub fn pollWritable(timeout_ms: i32): !bool {
        return try pollFd(_.fd, POLLOUT_VAL, timeout_ms);
    }

    /// Read bytes from the TCP stream into `buf`. Returns `0` on EOF.
    pub fn read(*_, buf: []u8): !usize {
        if (buf.len == 0) return 0;
        while (true) {
            const n = unsafe { c.recv(_.fd, buf.ptr, buf.len, 0) };
            if (n < 0) {
                const err_no = unsafe { c._errno().* };
                if (err_no == EINTR_VAL) continue;
                if (err_no == EAGAIN_VAL and _.nonblocking) {
                    * = try pollFd(_.fd, POLLIN_VAL, -1);
                    continue;
                }
                return error.ReadFailed;
            }
            return @intCast(n);
        }
    }

    /// Read the exact number of bytes required to fill `buf`.
    pub fn readExact(*_, buf: []u8): !void {
        let off: usize = 0;
        while (off < buf.len) {
            const n = try _.read(buf[off..]);
            if (n == 0) return error.UnexpectedEof;
            off += n;
        }
    }

    /// Peek at incoming data without removing it from the receive queue (`async_net::TcpStream::peek`).
    pub fn peek(*_, buf: []u8): !usize {
        if (buf.len == 0) return 0;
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

    /// Write bytes to the TCP stream.
    pub fn write(*_, data: []const u8): !usize {
        if (data.len == 0) return 0;
        while (true) {
            const n = unsafe { c.send(_.fd, data.ptr, data.len, MSG_NOSIGNAL_VAL) };
            if (n < 0) {
                const err_no = unsafe { c._errno().* };
                if (err_no == EINTR_VAL) continue;
                if (err_no == EAGAIN_VAL and _.nonblocking) {
                    * = try pollFd(_.fd, POLLOUT_VAL, -1);
                    continue;
                }
                return error.WriteFailed;
            }
            return @intCast(n);
        }
    }

    /// Write all bytes in `data` to the TCP stream.
    pub fn writeAll(*_, data: []const u8): !void {
        let off: usize = 0;
        while (off < data.len) {
            const n = try _.write(data[off..]);
            if (n == 0) return error.WriteZero;
            off += n;
        }
    }
}
