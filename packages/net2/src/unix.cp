// net2/src/unix.cp — Unix-specific builder & stream extensions (SO_REUSEPORT, TCP keepalive/quickack, SO_MARK)
const std = @import("std");
import { Duration } from "./utils.cp";
import { TcpBuilder, TcpStream, TcpListener } from "./tcp.cp";
import { UdpBuilder, UdpSocket } from "./udp.cp";
import {
    SOL_SOCKET,
    IPPROTO_TCP,
    SO_REUSEPORT,
    SO_RCVBUF,
    SO_SNDBUF,
    SO_MARK,
    TCP_KEEPIDLE,
    TCP_KEEPINTVL,
    TCP_KEEPCNT,
    TCP_QUICKACK,
    setOptInt,
    getOptInt,
    setOptBool,
    getOptBool,
} from "./sockopts.cp";

/// Unix-specific extensions for `TcpBuilder` (mirroring `net2::unix::UnixTcpBuilderExt`).
pub struct UnixTcpBuilderExt {
    pub static fn reusePort(b: *TcpBuilder, reuse: bool): !*TcpBuilder {
        return b.reusePort(reuse);
    }

    pub static fn getReusePort(b: TcpBuilder): !bool {
        return b.getReusePort();
    }

    pub static fn setRecvBufferSize(b: *TcpBuilder, size: usize): !*TcpBuilder {
        try setOptInt(b.asRawFd(), SOL_SOCKET, SO_RCVBUF, @intCast(size));
        return b;
    }

    pub static fn setSendBufferSize(b: *TcpBuilder, size: usize): !*TcpBuilder {
        try setOptInt(b.asRawFd(), SOL_SOCKET, SO_SNDBUF, @intCast(size));
        return b;
    }

    pub static fn setMark(b: *TcpBuilder, mark: u32): !*TcpBuilder {
        try setOptInt(b.asRawFd(), SOL_SOCKET, SO_MARK, @intCast(mark));
        return b;
    }

    pub static fn getMark(b: TcpBuilder): !u32 {
        const v = try getOptInt(b.asRawFd(), SOL_SOCKET, SO_MARK);
        return if (v < 0) 0 else @intCast(v);
    }
}

/// Unix-specific extensions for `UdpBuilder` (mirroring `net2::unix::UnixUdpBuilderExt`).
pub struct UnixUdpBuilderExt {
    pub static fn reusePort(b: *UdpBuilder, reuse: bool): !*UdpBuilder {
        return b.reusePort(reuse);
    }

    pub static fn getReusePort(b: UdpBuilder): !bool {
        return b.getReusePort();
    }

    pub static fn setRecvBufferSize(b: *UdpBuilder, size: usize): !*UdpBuilder {
        try setOptInt(b.asRawFd(), SOL_SOCKET, SO_RCVBUF, @intCast(size));
        return b;
    }

    pub static fn setSendBufferSize(b: *UdpBuilder, size: usize): !*UdpBuilder {
        try setOptInt(b.asRawFd(), SOL_SOCKET, SO_SNDBUF, @intCast(size));
        return b;
    }
}

/// Unix-specific TCP tuning extensions on `TcpStream`.
pub struct UnixTcpStreamExt {
    pub static fn setKeepaliveIdle(s: TcpStream, secs: u32): !void {
        return setOptInt(s.asRawFd(), IPPROTO_TCP, TCP_KEEPIDLE, @intCast(secs));
    }

    pub static fn keepaliveIdle(s: TcpStream): !u32 {
        const v = try getOptInt(s.asRawFd(), IPPROTO_TCP, TCP_KEEPIDLE);
        return if (v < 0) 0 else @intCast(v);
    }

    pub static fn setKeepaliveInterval(s: TcpStream, secs: u32): !void {
        return setOptInt(s.asRawFd(), IPPROTO_TCP, TCP_KEEPINTVL, @intCast(secs));
    }

    pub static fn keepaliveInterval(s: TcpStream): !u32 {
        const v = try getOptInt(s.asRawFd(), IPPROTO_TCP, TCP_KEEPINTVL);
        return if (v < 0) 0 else @intCast(v);
    }

    pub static fn setKeepaliveRetries(s: TcpStream, count: u32): !void {
        return setOptInt(s.asRawFd(), IPPROTO_TCP, TCP_KEEPCNT, @intCast(count));
    }

    pub static fn keepaliveRetries(s: TcpStream): !u32 {
        const v = try getOptInt(s.asRawFd(), IPPROTO_TCP, TCP_KEEPCNT);
        return if (v < 0) 0 else @intCast(v);
    }

    pub static fn setQuickack(s: TcpStream, enabled: bool): !void {
        return setOptBool(s.asRawFd(), IPPROTO_TCP, TCP_QUICKACK, enabled);
    }

    pub static fn quickack(s: TcpStream): !bool {
        return getOptBool(s.asRawFd(), IPPROTO_TCP, TCP_QUICKACK);
    }
}

/// Compatibility extension namespaces mirroring `net2::{TcpStreamExt, TcpListenerExt, UdpSocketExt}`.
pub struct TcpStreamExt {
    pub static fn setNodelay(s: TcpStream, enabled: bool): !void { return s.setNodelay(enabled); }
    pub static fn nodelay(s: TcpStream): !bool { return s.nodelay(); }
    pub static fn setKeepalive(s: TcpStream, dur: Duration?): !void { return s.setKeepalive(dur); }
    pub static fn keepalive(s: TcpStream): !Duration? { return s.keepalive(); }
    pub static fn setKeepaliveMs(s: TcpStream, ms: u32?): !void { return s.setKeepaliveMs(ms); }
    pub static fn keepaliveMs(s: TcpStream): !u32? { return s.keepaliveMs(); }
    pub static fn setLinger(s: TcpStream, dur: Duration?): !void { return s.setLinger(dur); }
    pub static fn linger(s: TcpStream): !Duration? { return s.linger(); }
    pub static fn setTtl(s: TcpStream, ttl_val: u32): !void { return s.setTtl(ttl_val); }
    pub static fn ttl(s: TcpStream): !u32 { return s.ttl(); }
    pub static fn setReadTimeout(s: TcpStream, dur: Duration?): !void { return s.setReadTimeout(dur); }
    pub static fn readTimeout(s: TcpStream): !Duration? { return s.readTimeout(); }
    pub static fn setWriteTimeout(s: TcpStream, dur: Duration?): !void { return s.setWriteTimeout(dur); }
    pub static fn writeTimeout(s: TcpStream): !Duration? { return s.writeTimeout(); }
    pub static fn setRecvBufferSize(s: TcpStream, size: usize): !void { return s.setRecvBufferSize(size); }
    pub static fn recvBufferSize(s: TcpStream): !usize { return s.recvBufferSize(); }
    pub static fn setSendBufferSize(s: TcpStream, size: usize): !void { return s.setSendBufferSize(size); }
    pub static fn sendBufferSize(s: TcpStream): !usize { return s.sendBufferSize(); }
    pub static fn setNonblocking(s: TcpStream, nb: bool): !void { return s.setNonblocking(nb); }
    pub static fn takeError(s: TcpStream): !i32? { return s.takeError(); }
    pub static fn peek(s: TcpStream, buf: []u8): !usize { return s.peek(buf); }
}

pub struct TcpListenerExt {
    pub static fn setTtl(l: TcpListener, ttl_val: u32): !void { return l.setTtl(ttl_val); }
    pub static fn ttl(l: TcpListener): !u32 { return l.ttl(); }
    pub static fn setOnlyV6(l: TcpListener, only_v6: bool): !void { return l.setOnlyV6(only_v6); }
    pub static fn onlyV6(l: TcpListener): !bool { return l.onlyV6(); }
    pub static fn setNonblocking(l: TcpListener, nb: bool): !void { return l.setNonblocking(nb); }
    pub static fn takeError(l: TcpListener): !i32? { return l.takeError(); }
}

pub struct UdpSocketExt {
    pub static fn setBroadcast(u: UdpSocket, b: bool): !void { return u.setBroadcast(b); }
    pub static fn broadcast(u: UdpSocket): !bool { return u.broadcast(); }
    pub static fn setTtl(u: UdpSocket, ttl_val: u32): !void { return u.setTtl(ttl_val); }
    pub static fn ttl(u: UdpSocket): !u32 { return u.ttl(); }
    pub static fn setOnlyV6(u: UdpSocket, only_v6: bool): !void { return u.setOnlyV6(only_v6); }
    pub static fn onlyV6(u: UdpSocket): !bool { return u.onlyV6(); }
    pub static fn setReadTimeout(u: UdpSocket, dur: Duration?): !void { return u.setReadTimeout(dur); }
    pub static fn readTimeout(u: UdpSocket): !Duration? { return u.readTimeout(); }
    pub static fn setWriteTimeout(u: UdpSocket, dur: Duration?): !void { return u.setWriteTimeout(dur); }
    pub static fn writeTimeout(u: UdpSocket): !Duration? { return u.writeTimeout(); }
    pub static fn setRecvBufferSize(u: UdpSocket, size: usize): !void { return u.setRecvBufferSize(size); }
    pub static fn recvBufferSize(u: UdpSocket): !usize { return u.recvBufferSize(); }
    pub static fn setSendBufferSize(u: UdpSocket, size: usize): !void { return u.setSendBufferSize(size); }
    pub static fn sendBufferSize(u: UdpSocket): !usize { return u.sendBufferSize(); }
    pub static fn setMulticastLoopV4(u: UdpSocket, loop: bool): !void { return u.setMulticastLoopV4(loop); }
    pub static fn multicastLoopV4(u: UdpSocket): !bool { return u.multicastLoopV4(); }
    pub static fn setMulticastTtlV4(u: UdpSocket, ttl_val: u32): !void { return u.setMulticastTtlV4(ttl_val); }
    pub static fn multicastTtlV4(u: UdpSocket): !u32 { return u.multicastTtlV4(); }
    pub static fn setMulticastLoopV6(u: UdpSocket, loop: bool): !void { return u.setMulticastLoopV6(loop); }
    pub static fn multicastLoopV6(u: UdpSocket): !bool { return u.multicastLoopV6(); }
    pub static fn setMulticastHopsV6(u: UdpSocket, hops: u32): !void { return u.setMulticastHopsV6(hops); }
    pub static fn multicastHopsV6(u: UdpSocket): !u32 { return u.multicastHopsV6(); }
    pub static fn setNonblocking(u: UdpSocket, nb: bool): !void { return u.setNonblocking(nb); }
    pub static fn takeError(u: UdpSocket): !i32? { return u.takeError(); }
}
