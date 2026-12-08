// net2/src/sockopts.cp — Low-level POSIX/Linux setsockopt, getsockopt, fcntl, and option constants
const std = @import("std");
import { Net2Error, Duration, rcErr, errnoFromRc, mapErrno, int2bool } from "./utils.cp";

// Socket protocol levels
pub const SOL_SOCKET: i32 = 1;
pub const IPPROTO_IP: i32 = 0;
pub const IPPROTO_TCP: i32 = 6;
pub const IPPROTO_IPV6: i32 = 41;

// SOL_SOCKET options (Linux x86_64)
pub const SO_REUSEADDR: u32 = 2;
pub const SO_ERROR: u32 = 4;
pub const SO_BROADCAST: u32 = 6;
pub const SO_SNDBUF: u32 = 7;
pub const SO_RCVBUF: u32 = 8;
pub const SO_KEEPALIVE: u32 = 9;
pub const SO_LINGER: u32 = 13;
pub const SO_REUSEPORT: u32 = 15;
pub const SO_RCVTIMEO: u32 = 20;
pub const SO_SNDTIMEO: u32 = 21;
pub const SO_MARK: u32 = 36;

// IPPROTO_TCP options
pub const TCP_NODELAY: u32 = 1;
pub const TCP_KEEPIDLE: u32 = 4;
pub const TCP_KEEPINTVL: u32 = 5;
pub const TCP_KEEPCNT: u32 = 6;
pub const TCP_QUICKACK: u32 = 12;

// IPPROTO_IP options
pub const IP_TTL: u32 = 2;
pub const IP_MULTICAST_IF: u32 = 32;
pub const IP_MULTICAST_TTL: u32 = 33;
pub const IP_MULTICAST_LOOP: u32 = 34;
pub const IP_ADD_MEMBERSHIP: u32 = 35;
pub const IP_DROP_MEMBERSHIP: u32 = 36;

// IPPROTO_IPV6 options
pub const IPV6_UNICAST_HOPS: u32 = 16;
pub const IPV6_MULTICAST_IF: u32 = 17;
pub const IPV6_MULTICAST_HOPS: u32 = 18;
pub const IPV6_MULTICAST_LOOP: u32 = 19;
pub const IPV6_ADD_MEMBERSHIP: u32 = 20;
pub const IPV6_DROP_MEMBERSHIP: u32 = 21;
pub const IPV6_V6ONLY: u32 = 26;

// MSG flags
pub const MSG_PEEK: u32 = 2;

// fcntl commands & flags
const F_GETFL: i32 = 3;
const F_SETFL: i32 = 4;
const O_NONBLOCK: usize = 0o4000;

/// C `struct linger` layout.
pub const CLinger = extern struct {
    l_onoff: i32,
    l_linger: i32,
};

/// C `struct timeval` layout.
pub const CTimeval = extern struct {
    tv_sec: i64,
    tv_usec: i64,
};

/// C `struct ip_mreq` layout for IPv4 multicast membership.
pub const CIpMreq = extern struct {
    imr_multiaddr: [4]u8,
    imr_interface: [4]u8,
};

/// C `struct ipv6_mreq` layout for IPv6 multicast membership.
pub const CIpv6Mreq = extern struct {
    ipv6mr_multiaddr: [16]u8,
    ipv6mr_interface: u32,
};

/// Set a 32-bit integer socket option.
pub fn setOptInt(fd: i32, level: i32, optname: u32, val: i32): !void {
    let v: i32 = val;
    let rc: usize = 0;
    unsafe {
        rc = std.os.linux.setsockopt(fd, level, optname, @ptrCast(&v), @sizeOf(i32));
    }
    if (rcErr(rc)) return Net2Error.SetSockOptFailed;
}

/// Get a 32-bit integer socket option.
pub fn getOptInt(fd: i32, level: i32, optname: u32): !i32 {
    let v: i32 = 0;
    let len: std.posix.socklen_t = @sizeOf(i32);
    let rc: usize = 0;
    unsafe {
        rc = std.os.linux.getsockopt(fd, level, optname, @ptrCast(&v), &len);
    }
    if (rcErr(rc)) return Net2Error.GetSockOptFailed;
    return v;
}

/// Set a boolean socket option (encoded as `i32` 0 or 1).
pub fn setOptBool(fd: i32, level: i32, optname: u32, enabled: bool): !void {
    return setOptInt(fd, level, optname, if (enabled) 1 else 0);
}

/// Get a boolean socket option.
pub fn getOptBool(fd: i32, level: i32, optname: u32): !bool {
    const v = try getOptInt(fd, level, optname);
    return int2bool(v);
}

/// Set a byte-sized option (used for IP_MULTICAST_TTL / IP_MULTICAST_LOOP on some platforms).
pub fn setOptU8AsInt(fd: i32, level: i32, optname: u32, val: u8): !void {
    return setOptInt(fd, level, optname, @intCast(val));
}

/// Get a byte-sized option.
pub fn getOptU8AsInt(fd: i32, level: i32, optname: u32): !u8 {
    const v = try getOptInt(fd, level, optname);
    if (v < 0) return 0;
    if (v > 255) return 255;
    return @intCast(v);
}

/// Set `SO_LINGER` from an optional `Duration`.
pub fn setLingerOpt(fd: i32, dur: Duration?): !void {
    let lg = CLinger { l_onoff: 0, l_linger: 0 };
    if (d := dur) {
        lg.l_onoff = 1;
        lg.l_linger = @intCast(d.asSecs());
    }
    let rc: usize = 0;
    unsafe {
        rc = std.os.linux.setsockopt(fd, SOL_SOCKET, SO_LINGER, @ptrCast(&lg), @sizeOf(CLinger));
    }
    if (rcErr(rc)) return Net2Error.SetSockOptFailed;
}

/// Get `SO_LINGER` as an optional `Duration`.
pub fn getLingerOpt(fd: i32): !Duration? {
    let lg = CLinger { l_onoff: 0, l_linger: 0 };
    let len: std.posix.socklen_t = @sizeOf(CLinger);
    let rc: usize = 0;
    unsafe {
        rc = std.os.linux.getsockopt(fd, SOL_SOCKET, SO_LINGER, @ptrCast(&lg), &len);
    }
    if (rcErr(rc)) return Net2Error.GetSockOptFailed;
    if (lg.l_onoff == 0) return null;
    const secs: u64 = if (lg.l_linger < 0) 0 else @intCast(lg.l_linger);
    return Duration.fromSecs(secs);
}

/// Set `SO_RCVTIMEO` or `SO_SNDTIMEO` from an optional `Duration`.
pub fn setTimeoutOpt(fd: i32, optname: u32, dur: Duration?): !void {
    let tv = CTimeval { tv_sec: 0, tv_usec: 0 };
    if (d := dur) {
        if (d.isZero()) return Net2Error.InvalidTimeout;
        tv.tv_sec = @intCast(d.asSecs());
        tv.tv_usec = @intCast(d.subsecNanos() / 1000);
        if (tv.tv_sec == 0 && tv.tv_usec == 0) {
            tv.tv_usec = 1;
        }
    }
    let rc: usize = 0;
    unsafe {
        rc = std.os.linux.setsockopt(fd, SOL_SOCKET, optname, @ptrCast(&tv), @sizeOf(CTimeval));
    }
    if (rcErr(rc)) return Net2Error.SetSockOptFailed;
}

/// Get `SO_RCVTIMEO` or `SO_SNDTIMEO` as an optional `Duration`.
pub fn getTimeoutOpt(fd: i32, optname: u32): !Duration? {
    let tv = CTimeval { tv_sec: 0, tv_usec: 0 };
    let len: std.posix.socklen_t = @sizeOf(CTimeval);
    let rc: usize = 0;
    unsafe {
        rc = std.os.linux.getsockopt(fd, SOL_SOCKET, optname, @ptrCast(&tv), &len);
    }
    if (rcErr(rc)) return Net2Error.GetSockOptFailed;
    if (tv.tv_sec == 0 && tv.tv_usec == 0) return null;
    const secs: u64 = if (tv.tv_sec < 0) 0 else @intCast(tv.tv_sec);
    const usec: u32 = if (tv.tv_usec < 0) 0 else @intCast(tv.tv_usec);
    return Duration.new(secs, usec * 1000);
}

/// Set IPv4 `IP_MULTICAST_IF` interface address.
pub fn setMulticastIfV4Opt(fd: i32, iface: [4]u8): !void {
    let addr: [4]u8 = iface;
    let rc: usize = 0;
    unsafe {
        rc = std.os.linux.setsockopt(fd, IPPROTO_IP, IP_MULTICAST_IF, @ptrCast(&addr), 4);
    }
    if (rcErr(rc)) return Net2Error.SetSockOptFailed;
}

/// Get IPv4 `IP_MULTICAST_IF` interface address.
pub fn getMulticastIfV4Opt(fd: i32): ![4]u8 {
    let addr: [4]u8 = [ 0, 0, 0, 0 ];
    let len: std.posix.socklen_t = @intCast(4);
    let rc: usize = 0;
    unsafe {
        rc = std.os.linux.getsockopt(fd, IPPROTO_IP, IP_MULTICAST_IF, @ptrCast(&addr), &len);
    }
    if (rcErr(rc)) return Net2Error.GetSockOptFailed;
    return addr;
}

/// Join or leave an IPv4 multicast group (`IP_ADD_MEMBERSHIP` / `IP_DROP_MEMBERSHIP`).
pub fn setMulticastMembershipV4(fd: i32, optname: u32, multiaddr: [4]u8, iface: [4]u8): !void {
    let mreq = CIpMreq {
        imr_multiaddr: multiaddr,
        imr_interface: iface,
    };
    let rc: usize = 0;
    unsafe {
        rc = std.os.linux.setsockopt(fd, IPPROTO_IP, optname, @ptrCast(&mreq), @sizeOf(CIpMreq));
    }
    if (rcErr(rc)) return Net2Error.SetSockOptFailed;
}

/// Join or leave an IPv6 multicast group (`IPV6_ADD_MEMBERSHIP` / `IPV6_DROP_MEMBERSHIP`).
pub fn setMulticastMembershipV6(fd: i32, optname: u32, multiaddr: [16]u8, iface: u32): !void {
    let mreq = CIpv6Mreq {
        ipv6mr_multiaddr: multiaddr,
        ipv6mr_interface: iface,
    };
    let rc: usize = 0;
    unsafe {
        rc = std.os.linux.setsockopt(fd, IPPROTO_IPV6, optname, @ptrCast(&mreq), @sizeOf(CIpv6Mreq));
    }
    if (rcErr(rc)) return Net2Error.SetSockOptFailed;
}

/// Toggle `O_NONBLOCK` on a socket descriptor via `fcntl`.
pub fn setNonblockingFd(fd: i32, nonblocking: bool): !void {
    const flags_rc = std.os.linux.fcntl(fd, F_GETFL, 0);
    if (rcErr(flags_rc)) return Net2Error.FcntlFailed;
    let new_flags = flags_rc;
    if (nonblocking) {
        new_flags |= O_NONBLOCK;
    } else {
        new_flags &= ~O_NONBLOCK;
    }
    const set_rc = std.os.linux.fcntl(fd, F_SETFL, new_flags);
    if (rcErr(set_rc)) return Net2Error.FcntlFailed;
}

/// Query whether `O_NONBLOCK` is set on a socket descriptor.
pub fn isNonblockingFd(fd: i32): !bool {
    const flags_rc = std.os.linux.fcntl(fd, F_GETFL, 0);
    if (rcErr(flags_rc)) return Net2Error.FcntlFailed;
    return (flags_rc & O_NONBLOCK) != 0;
}

/// Duplicate a socket file descriptor with `F_DUPFD_CLOEXEC`.
pub fn dupSocketFd(fd: i32): !i32 {
    const F_DUPFD_CLOEXEC: i32 = 1030;
    const rc = std.os.linux.fcntl(fd, F_DUPFD_CLOEXEC, 0);
    if (rcErr(rc)) return Net2Error.DupFailed;
    return @intCast(rc);
}

/// Read and clear the pending `SO_ERROR` value on `fd` (returns `null` if 0).
pub fn takeSocketError(fd: i32): !i32? {
    const err_code = try getOptInt(fd, SOL_SOCKET, SO_ERROR);
    if (err_code == 0) return null;
    return err_code;
}
