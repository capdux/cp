// net2/src/socket.cp — Low-level cross-family RawSocket wrapper
const std = @import("std");
import {
    Net2Error,
    ShutdownHow,
    SocketAddr,
    SocketAddrKind,
    SocketAddrV4,
    SocketAddrV6,
    rcErr,
    errnoFromRc,
    mapErrno,
} from "./utils.cp";
import {
    MSG_PEEK,
    setNonblockingFd,
    isNonblockingFd,
    dupSocketFd,
    takeSocketError,
} from "./sockopts.cp";

/// Result of a datagram `recvFrom` / `peekFrom` call.
pub struct RecvFromResult {
    bytes_read: usize,
    peer: SocketAddr,
}

/// Owned POSIX socket wrapper mirroring `net2::socket::Socket`.
pub struct RawSocket {
    fd: i32,
    family: u32,
    open: bool,

    pub static fn new(family: u32, sock_type: u32, protocol: u32): !RawSocket {
        const rc = std.os.linux.socket(family, sock_type | std.posix.SOCK.CLOEXEC, protocol);
        if (rcErr(rc)) return Net2Error.SocketCreateFailed;
        return RawSocket {
            fd: @intCast(rc),
            family: family,
            open: true,
        };
    }

    pub static fn newV4Stream(): !RawSocket {
        return RawSocket.new(std.posix.AF.INET, std.posix.SOCK.STREAM, 0);
    }

    pub static fn newV6Stream(): !RawSocket {
        return RawSocket.new(std.posix.AF.INET6, std.posix.SOCK.STREAM, 0);
    }

    pub static fn newV4Dgram(): !RawSocket {
        return RawSocket.new(std.posix.AF.INET, std.posix.SOCK.DGRAM, 0);
    }

    pub static fn newV6Dgram(): !RawSocket {
        return RawSocket.new(std.posix.AF.INET6, std.posix.SOCK.DGRAM, 0);
    }

    pub static fn fromRawFd(fd: i32, family: u32): RawSocket {
        return RawSocket { fd: fd, family: family, open: true };
    }

    pub fn asRawFd(): i32 {
        return _.fd;
    }

    pub fn isOpen(): bool {
        return _.open;
    }

    pub fn intoRawFd(*_): i32 {
        const out = _.fd;
        _.open = false;
        _.fd = -1;
        return out;
    }

    pub fn bind(addr: SocketAddr): !void {
        if (!_.open) return Net2Error.SocketClosed;
        let rc: usize = 0;
        if (addr.kind == SocketAddrKind.V4) {
            const sa = addr.v4_addr.toSockAddrIn();
            const len: std.posix.socklen_t = @sizeOf(std.posix.sockaddr.in);
            unsafe {
                rc = std.os.linux.bind(_.fd, @ptrCast(&sa), len);
            }
        } else {
            const sa6 = addr.v6_addr.toSockAddrIn6();
            const len6: std.posix.socklen_t = @sizeOf(std.posix.sockaddr.in6);
            unsafe {
                rc = std.os.linux.bind(_.fd, @ptrCast(&sa6), len6);
            }
        }
        if (rcErr(rc)) return mapErrno(errnoFromRc(rc));
    }

    pub fn listen(backlog: i32): !void {
        if (!_.open) return Net2Error.SocketClosed;
        const bl: u31 = if (backlog < 0) 0 else @intCast(backlog);
        const rc = std.os.linux.listen(_.fd, bl);
        if (rcErr(rc)) return Net2Error.ListenFailed;
    }

    pub fn connect(addr: SocketAddr): !void {
        if (!_.open) return Net2Error.SocketClosed;
        let rc: usize = 0;
        if (addr.kind == SocketAddrKind.V4) {
            const sa = addr.v4_addr.toSockAddrIn();
            const len: std.posix.socklen_t = @sizeOf(std.posix.sockaddr.in);
            unsafe {
                rc = std.os.linux.connect(_.fd, @ptrCast(&sa), len);
            }
        } else {
            const sa6 = addr.v6_addr.toSockAddrIn6();
            const len6: std.posix.socklen_t = @sizeOf(std.posix.sockaddr.in6);
            unsafe {
                rc = std.os.linux.connect(_.fd, @ptrCast(&sa6), len6);
            }
        }
        if (rcErr(rc)) return mapErrno(errnoFromRc(rc));
    }

    pub fn accept(): !AcceptResult {
        if (!_.open) return Net2Error.SocketClosed;
        let storage: std.posix.sockaddr.storage = std.mem.zeroes(std.posix.sockaddr.storage);
        let slen: std.posix.socklen_t = @sizeOf(std.posix.sockaddr.storage);
        let rc: usize = 0;
        unsafe {
            rc = std.os.linux.accept(_.fd, @ptrCast(&storage), &slen);
        }
        if (rcErr(rc)) return mapErrno(errnoFromRc(rc));
        const peer = try decodeSockAddrStorage(&storage);
        return AcceptResult {
            socket: RawSocket.fromRawFd(@intCast(rc), _.family),
            peer: peer,
        };
    }

    pub fn getsockname(): !SocketAddr {
        if (!_.open) return Net2Error.SocketClosed;
        let storage: std.posix.sockaddr.storage = std.mem.zeroes(std.posix.sockaddr.storage);
        let slen: std.posix.socklen_t = @sizeOf(std.posix.sockaddr.storage);
        let rc: usize = 0;
        unsafe {
            rc = std.os.linux.getsockname(_.fd, @ptrCast(&storage), &slen);
        }
        if (rcErr(rc)) return Net2Error.IoFailed;
        return decodeSockAddrStorage(&storage);
    }

    pub fn getpeername(): !SocketAddr {
        if (!_.open) return Net2Error.SocketClosed;
        let storage: std.posix.sockaddr.storage = std.mem.zeroes(std.posix.sockaddr.storage);
        let slen: std.posix.socklen_t = @sizeOf(std.posix.sockaddr.storage);
        let rc: usize = 0;
        unsafe {
            rc = std.os.linux.getpeername(_.fd, @ptrCast(&storage), &slen);
        }
        if (rcErr(rc)) return Net2Error.IoFailed;
        return decodeSockAddrStorage(&storage);
    }

    pub fn read(buf: []u8): !usize {
        if (!_.open) return Net2Error.SocketClosed;
        const rc = std.os.linux.read(_.fd, buf.ptr, buf.len);
        if (rcErr(rc)) return mapErrno(errnoFromRc(rc));
        return rc;
    }

    pub fn write(data: []const u8): !usize {
        if (!_.open) return Net2Error.SocketClosed;
        const rc = std.os.linux.write(_.fd, data.ptr, data.len);
        if (rcErr(rc)) return mapErrno(errnoFromRc(rc));
        return rc;
    }

    pub fn writeAll(data: []const u8): !void {
        let off: usize = 0;
        while (off < data.len) {
            const n = try _.write(data[off..]);
            if (n == 0) return Net2Error.IoFailed;
            off += n;
        }
    }

    pub fn recvFlags(buf: []u8, flags: u32): !usize {
        if (!_.open) return Net2Error.SocketClosed;
        const rc = std.os.linux.recvfrom(_.fd, buf.ptr, buf.len, flags, null, null);
        if (rcErr(rc)) return mapErrno(errnoFromRc(rc));
        return rc;
    }

    pub fn peek(buf: []u8): !usize {
        return _.recvFlags(buf, MSG_PEEK);
    }

    pub fn sendTo(data: []const u8, addr: SocketAddr): !usize {
        if (!_.open) return Net2Error.SocketClosed;
        let rc: usize = 0;
        if (addr.kind == SocketAddrKind.V4) {
            const sa = addr.v4_addr.toSockAddrIn();
            const len: std.posix.socklen_t = @sizeOf(std.posix.sockaddr.in);
            unsafe {
                rc = std.os.linux.sendto(_.fd, data.ptr, data.len, 0, @ptrCast(&sa), len);
            }
        } else {
            const sa6 = addr.v6_addr.toSockAddrIn6();
            const len6: std.posix.socklen_t = @sizeOf(std.posix.sockaddr.in6);
            unsafe {
                rc = std.os.linux.sendto(_.fd, data.ptr, data.len, 0, @ptrCast(&sa6), len6);
            }
        }
        if (rcErr(rc)) return mapErrno(errnoFromRc(rc));
        return rc;
    }

    pub fn recvFromFlags(buf: []u8, flags: u32): !RecvFromResult {
        if (!_.open) return Net2Error.SocketClosed;
        let storage: std.posix.sockaddr.storage = std.mem.zeroes(std.posix.sockaddr.storage);
        let slen: std.posix.socklen_t = @sizeOf(std.posix.sockaddr.storage);
        let rc: usize = 0;
        unsafe {
            rc = std.os.linux.recvfrom(_.fd, buf.ptr, buf.len, flags, @ptrCast(&storage), &slen);
        }
        if (rcErr(rc)) return mapErrno(errnoFromRc(rc));
        const peer = try decodeSockAddrStorage(&storage);
        return RecvFromResult { bytes_read: rc, peer: peer };
    }

    pub fn recvFrom(buf: []u8): !RecvFromResult {
        return _.recvFromFlags(buf, 0);
    }

    pub fn peekFrom(buf: []u8): !RecvFromResult {
        return _.recvFromFlags(buf, MSG_PEEK);
    }

    pub fn shutdown(how: ShutdownHow): !void {
        if (!_.open) return Net2Error.SocketClosed;
        const rc = std.os.linux.shutdown(_.fd, how.toPosix());
        if (rcErr(rc)) return Net2Error.IoFailed;
    }

    pub fn tryClone(): !RawSocket {
        if (!_.open) return Net2Error.SocketClosed;
        const new_fd = try dupSocketFd(_.fd);
        return RawSocket.fromRawFd(new_fd, _.family);
    }

    pub fn setNonblocking(nonblocking: bool): !void {
        if (!_.open) return Net2Error.SocketClosed;
        return setNonblockingFd(_.fd, nonblocking);
    }

    pub fn isNonblocking(): !bool {
        if (!_.open) return Net2Error.SocketClosed;
        return isNonblockingFd(_.fd);
    }

    pub fn takeError(): !i32? {
        if (!_.open) return Net2Error.SocketClosed;
        return takeSocketError(_.fd);
    }

    pub fn close(*_) {
        if (_.open) {
            * = std.os.linux.close(_.fd);
            _.open = false;
            _.fd = -1;
        }
    }
}

pub struct AcceptResult {
    socket: RawSocket,
    peer: SocketAddr,
}

fn decodeSockAddrStorage(storage: *const std.posix.sockaddr.storage): !SocketAddr {
    if (storage.family == std.posix.AF.INET) {
        let sa: *const std.posix.sockaddr.in = undefined;
        unsafe {
            sa = @ptrCast(@alignCast(storage));
        }
        return SocketAddr.fromV4(SocketAddrV4.fromSockAddrIn(sa.*));
    }
    if (storage.family == std.posix.AF.INET6) {
        let sa6: *const std.posix.sockaddr.in6 = undefined;
        unsafe {
            sa6 = @ptrCast(@alignCast(storage));
        }
        return SocketAddr.fromV6(SocketAddrV6.fromSockAddrIn6(sa6.*));
    }
    return Net2Error.UnsupportedFamily;
}
