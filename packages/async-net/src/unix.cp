// Async-ergonomic Unix domain sockets: UnixListener, UnixStream, UnixDatagram.
// Ported 1:1 from crates.io/async-net@2.0.0 src/unix.rs.

import {
    Shutdown,
    setFdNonblocking,
    pollFd,
    AF_UNIX_VAL,
    SOCK_STREAM_VAL,
    SOCK_DGRAM_VAL,
    SOCK_CLOEXEC_VAL,
    MSG_PEEK_VAL,
    MSG_NOSIGNAL_VAL,
    POLLIN_VAL,
    POLLOUT_VAL,
    EINTR_VAL,
    EAGAIN_VAL,
} from "./addr.cp";

const std = @import("std");
const c = std.c;

/// Unix domain socket address (`async_net::unix::SocketAddr`).
pub struct UnixSocketAddr {
    pub path_buf: [108]u8,
    pub path_len: usize,

    pub static fn unnamed(): UnixSocketAddr {
        return UnixSocketAddr { path_buf: unsafe { std.mem.zeroes([108]u8) }, path_len: 0 };
    }

    pub static fn fromPath(path: []const u8): !UnixSocketAddr {
        if (path.len >= 108) return error.PathTooLong;
        let out = UnixSocketAddr.unnamed();
        std.mem.copyForwards(u8, out.path_buf[0..path.len], path);
        out.path_len = path.len;
        return out;
    }

    pub fn isUnnamed(): bool {
        return _.path_len == 0;
    }

    pub fn asPathname(): ([]const u8)? {
        if (_.path_len == 0 or _.path_buf[0] == 0) return null;
        return _.path_buf[0.._.path_len];
    }

    pub fn toPosix(): c.sockaddr.un {
        let sa: c.sockaddr.un = unsafe { std.mem.zeroes(c.sockaddr.un) };
        sa.family = AF_UNIX_VAL;
        let i: usize = 0;
        while (i < _.path_len and i < 107) {
            sa.path[i] = _.path_buf[i];
            i += 1;
        }
        return sa;
    }

    pub fn posixLen(): c.socklen_t {
        if (_.path_len == 0) return 2;
        return @intCast(2 + _.path_len + 1);
    }

    pub static fn fromPosix(sa: c.sockaddr.un, len: c.socklen_t): UnixSocketAddr {
        let out = UnixSocketAddr.unnamed();
        if (len <= 2) return out;
        let max_n: usize = @intCast(len - 2);
        if (max_n > 108) max_n = 108;
        let n: usize = 0;
        while (n < max_n and sa.path[n] != 0) {
            out.path_buf[n] = sa.path[n];
            n += 1;
        }
        out.path_len = n;
        return out;
    }
}

fn unixLocalAddr(fd: i32): !UnixSocketAddr {
    let sa: c.sockaddr.un = unsafe { std.mem.zeroes(c.sockaddr.un) };
    let len: c.socklen_t = @sizeOf(c.sockaddr.un);
    if (unsafe { c.getsockname(fd, @ptrCast(&sa), &len) } != 0) return error.GetSockNameFailed;
    return UnixSocketAddr.fromPosix(sa, len);
}

fn unixPeerAddr(fd: i32): !UnixSocketAddr {
    let sa: c.sockaddr.un = unsafe { std.mem.zeroes(c.sockaddr.un) };
    let len: c.socklen_t = @sizeOf(c.sockaddr.un);
    if (unsafe { c.getpeername(fd, @ptrCast(&sa), &len) } != 0) return error.GetPeerNameFailed;
    return UnixSocketAddr.fromPosix(sa, len);
}

/// Result of `UnixListener.accept()`.
pub struct UnixAccepted {
    pub stream: UnixStream,
    pub peer_addr: UnixSocketAddr,
}

/// Pair of connected `UnixStream` sockets returned by `UnixStream.pair()`.
pub struct UnixStreamPair {
    pub a: UnixStream,
    pub b: UnixStream,
}

/// Pair of connected `UnixDatagram` sockets returned by `UnixDatagram.pair()`.
pub struct UnixDatagramPair {
    pub a: UnixDatagram,
    pub b: UnixDatagram,
}

/// Result of `UnixDatagram.recvFrom()` / `peekFrom()`.
pub struct UnixRecvResult {
    pub bytes: usize,
    pub peer_addr: UnixSocketAddr,
}

/// A Unix domain socket server (`async_net::unix::UnixListener`).
pub struct UnixListener {
    pub fd: i32,
    pub nonblocking: bool,

    pub static fn bind(path: []const u8): !UnixListener {
        const uaddr = try UnixSocketAddr.fromPath(path);
        const fd = unsafe { c.socket(@intCast(AF_UNIX_VAL), SOCK_STREAM_VAL | SOCK_CLOEXEC_VAL, 0) };
        if (fd < 0) return error.SocketCreateFailed;
        errdefer * = unsafe { c.close(fd) };

        const sa = uaddr.toPosix();
        if (unsafe { c.bind(fd, @ptrCast(&sa), uaddr.posixLen()) } != 0) {
            return error.BindFailed;
        }
        if (unsafe { c.listen(fd, 128) } != 0) {
            return error.ListenFailed;
        }
        return UnixListener { fd: @intCast(fd), nonblocking: false };
    }

    pub fn close(*_) {
        if (_.fd >= 0) {
            * = unsafe { c.close(_.fd) };
            _.fd = -1;
        }
    }

    pub fn deinit(*_) { _.close(); }
    pub fn asRawFd(): i32 { return _.fd; }
    pub fn localAddr(): !UnixSocketAddr { return try unixLocalAddr(_.fd); }

    pub fn setNonblocking(*_, nb: bool): !void {
        try setFdNonblocking(_.fd, nb);
        _.nonblocking = nb;
    }

    pub fn accept(*_): !UnixAccepted {
        while (true) {
            let sa: c.sockaddr.un = unsafe { std.mem.zeroes(c.sockaddr.un) };
            let len: c.socklen_t = @sizeOf(c.sockaddr.un);
            const cfd = unsafe { c.accept(_.fd, @ptrCast(&sa), &len) };
            if (cfd < 0) {
                const err_no = unsafe { c._errno().* };
                if (err_no == EINTR_VAL) continue;
                if (err_no == EAGAIN_VAL and _.nonblocking) {
                    * = try pollFd(_.fd, POLLIN_VAL, -1);
                    continue;
                }
                return error.AcceptFailed;
            }
            return UnixAccepted {
                stream: UnixStream { fd: @intCast(cfd), nonblocking: false },
                peer_addr: UnixSocketAddr.fromPosix(sa, len),
            };
        }
    }

    pub fn tryAccept(*_): !UnixAccepted? {
        const ready = try pollFd(_.fd, POLLIN_VAL, 0);
        if (!ready) return null;
        return try _.accept();
    }

    pub fn incoming(*_): UnixIncoming {
        return UnixIncoming { listener: _ };
    }
}

/// Iterator over incoming `UnixStream` connections (`async_net::unix::Incoming`).
pub struct UnixIncoming {
    pub listener: *UnixListener,

    pub fn next(*_): !UnixStream {
        const acc = try _.listener.accept();
        return acc.stream;
    }
}

/// A Unix domain stream socket (`async_net::unix::UnixStream`).
pub struct UnixStream {
    pub fd: i32,
    pub nonblocking: bool,

    pub static fn connect(path: []const u8): !UnixStream {
        const uaddr = try UnixSocketAddr.fromPath(path);
        const fd = unsafe { c.socket(@intCast(AF_UNIX_VAL), SOCK_STREAM_VAL | SOCK_CLOEXEC_VAL, 0) };
        if (fd < 0) return error.SocketCreateFailed;
        errdefer * = unsafe { c.close(fd) };

        const sa = uaddr.toPosix();
        if (unsafe { c.connect(fd, @ptrCast(&sa), uaddr.posixLen()) } != 0) {
            return error.ConnectFailed;
        }
        return UnixStream { fd: @intCast(fd), nonblocking: false };
    }

    /// Create an unnamed connected pair of `UnixStream` sockets (`async_net::unix::UnixStream::pair`).
    pub static fn pair(): !UnixStreamPair {
        let fds: [2]c_int = [-1, -1];
        if (unsafe { c.socketpair(@intCast(AF_UNIX_VAL), SOCK_STREAM_VAL | SOCK_CLOEXEC_VAL, 0, &fds) } != 0) {
            return error.SocketPairFailed;
        }
        return UnixStreamPair {
            a: UnixStream { fd: @intCast(fds[0]), nonblocking: false },
            b: UnixStream { fd: @intCast(fds[1]), nonblocking: false },
        };
    }

    pub fn close(*_) {
        if (_.fd >= 0) {
            * = unsafe { c.close(_.fd) };
            _.fd = -1;
        }
    }

    pub fn deinit(*_) { _.close(); }
    pub fn asRawFd(): i32 { return _.fd; }
    pub fn localAddr(): !UnixSocketAddr { return try unixLocalAddr(_.fd); }
    pub fn peerAddr(): !UnixSocketAddr { return try unixPeerAddr(_.fd); }

    pub fn setNonblocking(*_, nb: bool): !void {
        try setFdNonblocking(_.fd, nb);
        _.nonblocking = nb;
    }

    pub fn shutdown(how: Shutdown): !void {
        if (unsafe { c.shutdown(_.fd, how.toPosix()) } != 0) return error.ShutdownFailed;
    }

    pub fn pollReadable(timeout_ms: i32): !bool { return try pollFd(_.fd, POLLIN_VAL, timeout_ms); }
    pub fn pollWritable(timeout_ms: i32): !bool { return try pollFd(_.fd, POLLOUT_VAL, timeout_ms); }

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

    pub fn readExact(*_, buf: []u8): !void {
        let off: usize = 0;
        while (off < buf.len) {
            const n = try _.read(buf[off..]);
            if (n == 0) return error.UnexpectedEof;
            off += n;
        }
    }

    pub fn peek(*_, buf: []u8): !usize {
        if (buf.len == 0) return 0;
        while (true) {
            const n = unsafe { c.recv(_.fd, buf.ptr, buf.len, MSG_PEEK_VAL) };
            if (n < 0) {
                const err_no = unsafe { c._errno().* };
                if (err_no == EINTR_VAL) continue;
                return error.PeekFailed;
            }
            return @intCast(n);
        }
    }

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

    pub fn writeAll(*_, data: []const u8): !void {
        let off: usize = 0;
        while (off < data.len) {
            const n = try _.write(data[off..]);
            if (n == 0) return error.WriteZero;
            off += n;
        }
    }
}

/// A Unix domain datagram socket (`async_net::unix::UnixDatagram`).
pub struct UnixDatagram {
    pub fd: i32,
    pub nonblocking: bool,

    pub static fn bind(path: []const u8): !UnixDatagram {
        const uaddr = try UnixSocketAddr.fromPath(path);
        const fd = unsafe { c.socket(@intCast(AF_UNIX_VAL), SOCK_DGRAM_VAL | SOCK_CLOEXEC_VAL, 0) };
        if (fd < 0) return error.SocketCreateFailed;
        errdefer * = unsafe { c.close(fd) };

        const sa = uaddr.toPosix();
        if (unsafe { c.bind(fd, @ptrCast(&sa), uaddr.posixLen()) } != 0) {
            return error.BindFailed;
        }
        return UnixDatagram { fd: @intCast(fd), nonblocking: false };
    }

    pub static fn unbound(): !UnixDatagram {
        const fd = unsafe { c.socket(@intCast(AF_UNIX_VAL), SOCK_DGRAM_VAL | SOCK_CLOEXEC_VAL, 0) };
        if (fd < 0) return error.SocketCreateFailed;
        return UnixDatagram { fd: @intCast(fd), nonblocking: false };
    }

    pub static fn pair(): !UnixDatagramPair {
        let fds: [2]c_int = [-1, -1];
        if (unsafe { c.socketpair(@intCast(AF_UNIX_VAL), SOCK_DGRAM_VAL | SOCK_CLOEXEC_VAL, 0, &fds) } != 0) {
            return error.SocketPairFailed;
        }
        return UnixDatagramPair {
            a: UnixDatagram { fd: @intCast(fds[0]), nonblocking: false },
            b: UnixDatagram { fd: @intCast(fds[1]), nonblocking: false },
        };
    }

    pub fn close(*_) {
        if (_.fd >= 0) {
            * = unsafe { c.close(_.fd) };
            _.fd = -1;
        }
    }

    pub fn deinit(*_) { _.close(); }
    pub fn asRawFd(): i32 { return _.fd; }
    pub fn localAddr(): !UnixSocketAddr { return try unixLocalAddr(_.fd); }
    pub fn peerAddr(): !UnixSocketAddr { return try unixPeerAddr(_.fd); }

    pub fn setNonblocking(*_, nb: bool): !void {
        try setFdNonblocking(_.fd, nb);
        _.nonblocking = nb;
    }

    pub fn connect(*_, path: []const u8): !void {
        const uaddr = try UnixSocketAddr.fromPath(path);
        const sa = uaddr.toPosix();
        if (unsafe { c.connect(_.fd, @ptrCast(&sa), uaddr.posixLen()) } != 0) {
            return error.ConnectFailed;
        }
    }

    pub fn shutdown(how: Shutdown): !void {
        if (unsafe { c.shutdown(_.fd, how.toPosix()) } != 0) return error.ShutdownFailed;
    }

    pub fn send(*_, data: []const u8): !usize {
        while (true) {
            const n = unsafe { c.send(_.fd, data.ptr, data.len, MSG_NOSIGNAL_VAL) };
            if (n < 0) {
                const err_no = unsafe { c._errno().* };
                if (err_no == EINTR_VAL) continue;
                return error.SendFailed;
            }
            return @intCast(n);
        }
    }

    pub fn sendTo(*_, data: []const u8, path: []const u8): !usize {
        const uaddr = try UnixSocketAddr.fromPath(path);
        const sa = uaddr.toPosix();
        while (true) {
            const n = unsafe { c.sendto(_.fd, data.ptr, data.len, MSG_NOSIGNAL_VAL, @ptrCast(&sa), uaddr.posixLen()) };
            if (n < 0) {
                const err_no = unsafe { c._errno().* };
                if (err_no == EINTR_VAL) continue;
                return error.SendToFailed;
            }
            return @intCast(n);
        }
    }

    pub fn recv(*_, buf: []u8): !usize {
        while (true) {
            const n = unsafe { c.recv(_.fd, buf.ptr, buf.len, 0) };
            if (n < 0) {
                const err_no = unsafe { c._errno().* };
                if (err_no == EINTR_VAL) continue;
                return error.RecvFailed;
            }
            return @intCast(n);
        }
    }

    pub fn recvFrom(*_, buf: []u8): !UnixRecvResult {
        while (true) {
            let sa: c.sockaddr.un = unsafe { std.mem.zeroes(c.sockaddr.un) };
            let len: c.socklen_t = @sizeOf(c.sockaddr.un);
            const n = unsafe { c.recvfrom(_.fd, buf.ptr, buf.len, 0, @ptrCast(&sa), &len) };
            if (n < 0) {
                const err_no = unsafe { c._errno().* };
                if (err_no == EINTR_VAL) continue;
                return error.RecvFromFailed;
            }
            return UnixRecvResult {
                bytes: @intCast(n),
                peer_addr: UnixSocketAddr.fromPosix(sa, len),
            };
        }
    }
}
