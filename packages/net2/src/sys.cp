// net2/src/sys.cp — Cross-platform socket capabilities, poll readiness, socketpair, and option inspection
const std = @import("std");
import { Net2Error, Duration, rcErr, errnoFromRc, mapErrno } from "./utils.cp";
import { RawSocket } from "./socket.cp";
import {
    SOL_SOCKET,
    IPPROTO_IP,
    IPPROTO_TCP,
    SO_REUSEADDR,
    SO_REUSEPORT,
    SO_BROADCAST,
    SO_KEEPALIVE,
    SO_RCVBUF,
    SO_SNDBUF,
    SO_ERROR,
    TCP_NODELAY,
    IP_TTL,
    getOptBool,
    getOptInt,
    getLingerOpt,
    getTimeoutOpt,
    isNonblockingFd,
    SO_RCVTIMEO,
    SO_SNDTIMEO,
} from "./sockopts.cp";

pub const POLLIN: i16 = 0x0001;
pub const POLLOUT: i16 = 0x0004;
pub const POLLERR: i16 = 0x0008;
pub const POLLHUP: i16 = 0x0010;
pub const POLLNVAL: i16 = 0x0020;

/// Target platform family mirroring `net2/src/sys/{unix,windows,wasi}`.
pub enum PlatformKind {
    Unix,
    Windows,
    Wasi,

    pub static fn current(): PlatformKind {
        return PlatformKind.Unix;
    }

    pub fn supportsReusePort(): bool {
        return _ == PlatformKind.Unix;
    }

    pub fn supportsKeepaliveTuning(): bool {
        return _ == PlatformKind.Unix || _ == PlatformKind.Windows;
    }

    pub fn supportsMulticast(): bool {
        return _ != PlatformKind.Wasi;
    }

    pub fn name(): []const u8 {
        return switch (_) {
            .Unix => "unix",
            .Windows => "windows",
            .Wasi => "wasi",
        };
    }
}

/// Result of polling a single socket descriptor for I/O readiness.
pub struct PollReadiness {
    readable: bool,
    writable: bool,
    err_flag: bool,
    hangup: bool,
    timed_out: bool,

    pub fn isReady(): bool {
        return _.readable || _.writable || _.err_flag || _.hangup;
    }
}

/// Poll a socket file descriptor for `events` (`POLLIN | POLLOUT`) up to `timeout_ms` milliseconds.
pub fn pollSocketReady(fd: i32, events: i16, timeout_ms: i32): !PollReadiness {
    let pfd: [1]std.posix.pollfd = undefined;
    pfd[0].fd = fd;
    pfd[0].events = events;
    pfd[0].revents = 0;
    const rc = std.os.linux.poll(&pfd, 1, timeout_ms);
    if (rcErr(rc)) return mapErrno(errnoFromRc(rc));
    if (rc == 0) {
        return PollReadiness {
            readable: false,
            writable: false,
            err_flag: false,
            hangup: false,
            timed_out: true,
        };
    }
    const rev = pfd[0].revents;
    return PollReadiness {
        readable: (rev & POLLIN) != 0,
        writable: (rev & POLLOUT) != 0,
        err_flag: (rev & POLLERR) != 0,
        hangup: (rev & POLLHUP) != 0,
        timed_out: false,
    };
}

/// Poll an arbitrary slice of socket file descriptors with a common `events` mask and timeout.
/// Returns a newly allocated slice of `PollReadiness` entries corresponding 1-to-1 with `fds`.
pub fn pollManySockets(
    alloc: std.mem.Allocator,
    fds: []const i32,
    events: i16,
    timeout_ms: i32,
): ![]PollReadiness {
    let out = try unsafe { alloc.alloc(PollReadiness, fds.len) };
    errdefer { unsafe { alloc.free(out); } }
    if (fds.len == 0) return out;

    let pfds = try unsafe { alloc.alloc(std.posix.pollfd, fds.len) };
    defer { unsafe { alloc.free(pfds); } }
    let i: usize = 0;
    while (i < fds.len) {
        pfds[i].fd = fds[i];
        pfds[i].events = events;
        pfds[i].revents = 0;
        i += 1;
    }
    const rc = std.os.linux.poll(pfds.ptr, @intCast(fds.len), timeout_ms);
    if (rcErr(rc)) return mapErrno(errnoFromRc(rc));

    i = 0;
    while (i < fds.len) {
        const rev = pfds[i].revents;
        out[i] = PollReadiness {
            readable: (rev & POLLIN) != 0,
            writable: (rev & POLLOUT) != 0,
            err_flag: (rev & POLLERR) != 0,
            hangup: (rev & POLLHUP) != 0,
            timed_out: rc == 0,
        };
        i += 1;
    }
    return out;
}

/// Connected pair of unnamed Unix domain sockets created via `socketpair`.
pub struct SocketPair {
    left: RawSocket,
    right: RawSocket,

    pub static fn createStream(): !SocketPair {
        let fds: [2]i32 = [ -1, -1 ];
        const rc = std.os.linux.socketpair(
            std.posix.AF.UNIX,
            std.posix.SOCK.STREAM | std.posix.SOCK.CLOEXEC,
            0,
            &fds,
        );
        if (rcErr(rc)) return Net2Error.SocketCreateFailed;
        return SocketPair {
            left: RawSocket.fromRawFd(fds[0], std.posix.AF.UNIX),
            right: RawSocket.fromRawFd(fds[1], std.posix.AF.UNIX),
        };
    }

    pub static fn createDgram(): !SocketPair {
        let fds: [2]i32 = [ -1, -1 ];
        const rc = std.os.linux.socketpair(
            std.posix.AF.UNIX,
            std.posix.SOCK.DGRAM | std.posix.SOCK.CLOEXEC,
            0,
            &fds,
        );
        if (rcErr(rc)) return Net2Error.SocketCreateFailed;
        return SocketPair {
            left: RawSocket.fromRawFd(fds[0], std.posix.AF.UNIX),
            right: RawSocket.fromRawFd(fds[1], std.posix.AF.UNIX),
        };
    }

    pub fn close(*_) {
        _.left.close();
        _.right.close();
    }
}

/// Diagnostic snapshot of all major socket options on an open descriptor.
pub struct SocketOptionSnapshot {
    fd: i32,
    reuse_addr: bool,
    reuse_port: bool,
    broadcast: bool,
    keepalive: bool,
    nodelay: bool?,
    nonblocking: bool,
    ttl: u32?,
    recv_buf_size: usize,
    send_buf_size: usize,
    linger: Duration?,
    read_timeout: Duration?,
    write_timeout: Duration?,
    pending_error: i32,

    pub static fn inspect(fd: i32): !SocketOptionSnapshot {
        const reuse_addr = getOptBool(fd, SOL_SOCKET, SO_REUSEADDR) catch false;
        const reuse_port = getOptBool(fd, SOL_SOCKET, SO_REUSEPORT) catch false;
        const broadcast = getOptBool(fd, SOL_SOCKET, SO_BROADCAST) catch false;
        const keepalive = getOptBool(fd, SOL_SOCKET, SO_KEEPALIVE) catch false;
        const nodelay: bool? = getOptBool(fd, IPPROTO_TCP, TCP_NODELAY) catch null;
        const nonblocking = isNonblockingFd(fd) catch false;
        const ttl_raw: i32? = getOptInt(fd, IPPROTO_IP, IP_TTL) catch null;
        const ttl_val: u32? = if (t := ttl_raw) (if (t < 0) 0 else @as(u32, @intCast(t))) else null;
        const rbuf_raw = getOptInt(fd, SOL_SOCKET, SO_RCVBUF) catch 0;
        const sbuf_raw = getOptInt(fd, SOL_SOCKET, SO_SNDBUF) catch 0;
        const linger_val: Duration? = getLingerOpt(fd) catch null;
        const rtimeo: Duration? = getTimeoutOpt(fd, SO_RCVTIMEO) catch null;
        const stimeo: Duration? = getTimeoutOpt(fd, SO_SNDTIMEO) catch null;
        const so_err = getOptInt(fd, SOL_SOCKET, SO_ERROR) catch 0;

        return SocketOptionSnapshot {
            fd: fd,
            reuse_addr: reuse_addr,
            reuse_port: reuse_port,
            broadcast: broadcast,
            keepalive: keepalive,
            nodelay: nodelay,
            nonblocking: nonblocking,
            ttl: ttl_val,
            recv_buf_size: if (rbuf_raw < 0) 0 else @intCast(rbuf_raw),
            send_buf_size: if (sbuf_raw < 0) 0 else @intCast(sbuf_raw),
            linger: linger_val,
            read_timeout: rtimeo,
            write_timeout: stimeo,
            pending_error: so_err,
        };
    }

    pub fn formatAlloc(alloc: std.mem.Allocator): ![]u8 {
        const nd_str = if (nd := _.nodelay) (if (nd) "true" else "false") else "n/a";
        return std.fmt.allocPrint(
            alloc,
            "Socket(fd={d}, reuse_addr={}, reuse_port={}, keepalive={}, nodelay={s}, nonblocking={}, rcvbuf={d}, sndbuf={d})",
            .{
                _.fd,
                _.reuse_addr,
                _.reuse_port,
                _.keepalive,
                nd_str,
                _.nonblocking,
                _.recv_buf_size,
                _.send_buf_size,
            },
        );
    }
}
