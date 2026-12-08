// net2/src/utils.cp — Byte-order helpers, Duration, SocketAddr, and error mapping
const std = @import("std");
import { Ipv4Addr, Ipv6Addr } from "cap:net";

pub const Net2Error = error {
    InvalidAddress,
    InvalidTimeout,
    SocketCreateFailed,
    BindFailed,
    ListenFailed,
    ConnectFailed,
    AcceptFailed,
    SetSockOptFailed,
    GetSockOptFailed,
    FcntlFailed,
    DupFailed,
    IoFailed,
    WouldBlock,
    ConnectionRefused,
    ConnectionReset,
    TimedOut,
    AddrInUse,
    AddrNotAvailable,
    SocketClosed,
    UnsupportedFamily,
    OutOfMemory,
};

pub fn rcErr(rc: usize): bool {
    return @as(isize, @bitCast(rc)) < 0;
}

pub fn errnoFromRc(rc: usize): i32 {
    const signed: isize = @bitCast(rc);
    if (signed < 0) return @intCast(-signed);
    return 0;
}

pub fn mapErrno(errno_val: i32): Net2Error {
    return switch (errno_val) {
        11 => Net2Error.WouldBlock,         // EAGAIN / EWOULDBLOCK
        98 => Net2Error.AddrInUse,          // EADDRINUSE
        99 => Net2Error.AddrNotAvailable,   // EADDRNOTAVAIL
        104 => Net2Error.ConnectionReset,   // ECONNRESET
        110 => Net2Error.TimedOut,          // ETIMEDOUT
        111 => Net2Error.ConnectionRefused, // ECONNREFUSED
        else => Net2Error.IoFailed,
    };
}

pub fn int2bool(n: i32): bool {
    return n != 0;
}

pub fn int2usize(n: i32): usize {
    if (n <= 0) return 0;
    return @intCast(n);
}

pub fn htons(v: u16): u16 {
    return std.mem.nativeToBig(u16, v);
}

pub fn ntohs(v: u16): u16 {
    return std.mem.bigToNative(u16, v);
}

pub fn htonl(v: u32): u32 {
    return std.mem.nativeToBig(u32, v);
}

pub fn ntohl(v: u32): u32 {
    return std.mem.bigToNative(u32, v);
}

/// Shutdown direction matching `std::net::Shutdown`.
pub enum ShutdownHow {
    Read,
    Write,
    Both,

    pub fn toPosix(): i32 {
        return switch (_) {
            .Read => 0,
            .Write => 1,
            .Both => 2,
        };
    }
}

/// Non-negative duration for socket timeouts, keepalive, and linger.
pub struct Duration {
    secs: u64,
    nanos: u32,

    pub static fn fromSecs(s: u64): Duration {
        return Duration { secs: s, nanos: 0 };
    }

    pub static fn fromMillis(ms: u64): Duration {
        return Duration {
            secs: ms / 1000,
            nanos: @intCast((ms % 1000) * 1000000),
        };
    }

    pub static fn fromNanos(ns: u64): Duration {
        return Duration {
            secs: ns / 1000000000,
            nanos: @intCast(ns % 1000000000),
        };
    }

    pub static fn new(s: u64, ns: u32): Duration {
        const extra = ns / 1000000000;
        return Duration {
            secs: s + extra,
            nanos: ns % 1000000000,
        };
    }

    pub fn asSecs(): u64 {
        return _.secs;
    }

    pub fn subsecNanos(): u32 {
        return _.nanos;
    }

    pub fn asMillis(): u64 {
        return _.secs * 1000 + @as(u64, _.nanos / 1000000);
    }

    pub fn isZero(): bool {
        return _.secs == 0 && _.nanos == 0;
    }

    pub fn eql(other: Duration): bool {
        return _.secs == other.secs && _.nanos == other.nanos;
    }
}

/// IPv4 socket address (4 octets + host-order port).
pub struct SocketAddrV4 {
    ip: [4]u8,
    port: u16,

    pub static fn new(a: u8, b: u8, c: u8, d: u8, port: u16): SocketAddrV4 {
        return SocketAddrV4 { ip: [ a, b, c, d ], port: port };
    }

    pub static fn localhost(port: u16): SocketAddrV4 {
        return SocketAddrV4.new(127, 0, 0, 1, port);
    }

    pub static fn unspecified(port: u16): SocketAddrV4 {
        return SocketAddrV4.new(0, 0, 0, 0, port);
    }

    pub static fn fromCapIpv4(addr: Ipv4Addr, port: u16): SocketAddrV4 {
        return SocketAddrV4 { ip: addr.octets, port: port };
    }

    pub fn toSockAddrIn(): std.posix.sockaddr.in {
        let sa: std.posix.sockaddr.in = std.mem.zeroes(std.posix.sockaddr.in);
        sa.family = std.posix.AF.INET;
        sa.port = htons(_.port);
        sa.addr = std.mem.bytesToValue(u32, &_.ip);
        return sa;
    }

    pub static fn fromSockAddrIn(sa: std.posix.sockaddr.in): SocketAddrV4 {
        const octets = std.mem.toBytes(sa.addr);
        return SocketAddrV4 {
            ip: octets,
            port: ntohs(sa.port),
        };
    }

    pub fn eql(other: SocketAddrV4): bool {
        return _.port == other.port && std.mem.eql(u8, &_.ip, &other.ip);
    }
}

/// IPv6 socket address (16 octets + host-order port + flowinfo + scope_id).
pub struct SocketAddrV6 {
    ip: [16]u8,
    port: u16,
    flowinfo: u32,
    scope_id: u32,

    pub static fn new(ip: [16]u8, port: u16, flowinfo: u32, scope_id: u32): SocketAddrV6 {
        return SocketAddrV6 {
            ip: ip,
            port: port,
            flowinfo: flowinfo,
            scope_id: scope_id,
        };
    }

    pub static fn localhost(port: u16): SocketAddrV6 {
        let ip: [16]u8 = std.mem.zeroes([16]u8);
        ip[15] = 1;
        return SocketAddrV6.new(ip, port, 0, 0);
    }

    pub static fn unspecified(port: u16): SocketAddrV6 {
        return SocketAddrV6.new(std.mem.zeroes([16]u8), port, 0, 0);
    }

    pub static fn fromCapIpv6(addr: Ipv6Addr, port: u16): SocketAddrV6 {
        return SocketAddrV6.new(addr.octets, port, 0, 0);
    }

    pub fn toSockAddrIn6(): std.posix.sockaddr.in6 {
        let sa: std.posix.sockaddr.in6 = std.mem.zeroes(std.posix.sockaddr.in6);
        sa.family = std.posix.AF.INET6;
        sa.port = htons(_.port);
        sa.flowinfo = _.flowinfo;
        sa.addr = _.ip;
        sa.scope_id = _.scope_id;
        return sa;
    }

    pub static fn fromSockAddrIn6(sa: std.posix.sockaddr.in6): SocketAddrV6 {
        return SocketAddrV6 {
            ip: sa.addr,
            port: ntohs(sa.port),
            flowinfo: sa.flowinfo,
            scope_id: sa.scope_id,
        };
    }

    pub fn eql(other: SocketAddrV6): bool {
        return _.port == other.port &&
            _.flowinfo == other.flowinfo &&
            _.scope_id == other.scope_id &&
            std.mem.eql(u8, &_.ip, &other.ip);
    }
}

/// Tagged IPv4/IPv6 socket address analogous to `std::net::SocketAddr`.
pub enum SocketAddrKind {
    V4,
    V6,
}

pub struct SocketAddr {
    kind: SocketAddrKind,
    v4_addr: SocketAddrV4,
    v6_addr: SocketAddrV6,

    pub static fn fromV4(a: SocketAddrV4): SocketAddr {
        return SocketAddr {
            kind: SocketAddrKind.V4,
            v4_addr: a,
            v6_addr: SocketAddrV6.unspecified(0),
        };
    }

    pub static fn fromV6(a: SocketAddrV6): SocketAddr {
        return SocketAddr {
            kind: SocketAddrKind.V6,
            v4_addr: SocketAddrV4.unspecified(0),
            v6_addr: a,
        };
    }

    pub static fn v4(a: u8, b: u8, c: u8, d: u8, p: u16): SocketAddr {
        return SocketAddr.fromV4(SocketAddrV4.new(a, b, c, d, p));
    }

    pub static fn localhostV4(p: u16): SocketAddr {
        return SocketAddr.fromV4(SocketAddrV4.localhost(p));
    }

    pub static fn localhostV6(p: u16): SocketAddr {
        return SocketAddr.fromV6(SocketAddrV6.localhost(p));
    }

    /// Parse `"a.b.c.d:port"` or `"[::1]:port"` socket address string.
    pub static fn parse(s: []const u8): !SocketAddr {
        if (s.len == 0) return Net2Error.InvalidAddress;
        if (s[0] == '[') {
            const close_b = std.mem.indexOfScalar(u8, s, ']') orelse return Net2Error.InvalidAddress;
            if (close_b + 2 > s.len || s[close_b + 1] != ':') return Net2Error.InvalidAddress;
            const ip_str = s[1..close_b];
            const p = std.fmt.parseInt(u16, s[close_b + 2..], 10) catch return Net2Error.InvalidAddress;
            const ip6_bytes = try parseIpv6Bytes(ip_str);
            return SocketAddr.fromV6(SocketAddrV6.new(ip6_bytes, p, 0, 0));
        }
        const colon = std.mem.lastIndexOfScalar(u8, s, ':') orelse return Net2Error.InvalidAddress;
        const ip_str = s[0..colon];
        const p = std.fmt.parseInt(u16, s[colon + 1..], 10) catch return Net2Error.InvalidAddress;
        const ip4 = Ipv4Addr.parse(ip_str) orelse return Net2Error.InvalidAddress;
        return SocketAddr.fromV4(SocketAddrV4.fromCapIpv4(ip4, p));
    }

    pub fn isIpv4(): bool { return _.kind == SocketAddrKind.V4; }
    pub fn isIpv6(): bool { return _.kind == SocketAddrKind.V6; }

    pub fn port(): u16 {
        return if (_.kind == SocketAddrKind.V4) _.v4_addr.port else _.v6_addr.port;
    }

    pub fn eql(other: SocketAddr): bool {
        if (_.kind != other.kind) return false;
        if (_.kind == SocketAddrKind.V4) return _.v4_addr.eql(other.v4_addr);
        return _.v6_addr.eql(other.v6_addr);
    }

    pub fn formatAlloc(alloc: std.mem.Allocator): ![]u8 {
        if (_.kind == SocketAddrKind.V4) {
            const ip = _.v4_addr.ip;
            return std.fmt.allocPrint(alloc, "{d}.{d}.{d}.{d}:{d}", .{ ip[0], ip[1], ip[2], ip[3], _.v4_addr.port });
        }
        const ip6 = _.v6_addr.ip;
        return std.fmt.allocPrint(
            alloc,
            "[{x:0>2}{x:0>2}:{x:0>2}{x:0>2}:{x:0>2}{x:0>2}:{x:0>2}{x:0>2}:{x:0>2}{x:0>2}:{x:0>2}{x:0>2}:{x:0>2}{x:0>2}:{x:0>2}{x:0>2}]:{d}",
            .{
                ip6[0], ip6[1], ip6[2], ip6[3], ip6[4], ip6[5], ip6[6], ip6[7],
                ip6[8], ip6[9], ip6[10], ip6[11], ip6[12], ip6[13], ip6[14], ip6[15],
                _.v6_addr.port,
            },
        );
    }
}

fn parseIpv6Bytes(s: []const u8): ![16]u8 {
    let groups: [8]u16 = [ 0, 0, 0, 0, 0, 0, 0, 0 ];
    if (std.mem.eql(u8, s, "::")) {
        return std.mem.zeroes([16]u8);
    }
    const dc_idx = std.mem.indexOf(u8, s, "::");
    if (dc := dc_idx) {
        let head_count: usize = 0;
        if (dc > 0) {
            let hit = std.mem.splitScalar(u8, s[0..dc], ':');
            while (part := hit.next()) {
                if (head_count >= 8) return Net2Error.InvalidAddress;
                groups[head_count] = std.fmt.parseInt(u16, part, 16) catch return Net2Error.InvalidAddress;
                head_count += 1;
            }
        }
        let tail_groups: [8]u16 = [ 0, 0, 0, 0, 0, 0, 0, 0 ];
        let tail_count: usize = 0;
        const after_dc = s[dc + 2..];
        if (after_dc.len > 0) {
            let tit = std.mem.splitScalar(u8, after_dc, ':');
            while (part := tit.next()) {
                if (tail_count >= 8) return Net2Error.InvalidAddress;
                tail_groups[tail_count] = std.fmt.parseInt(u16, part, 16) catch return Net2Error.InvalidAddress;
                tail_count += 1;
            }
        }
        if (head_count + tail_count > 8) return Net2Error.InvalidAddress;
        const start_tail = 8 - tail_count;
        let ti: usize = 0;
        while (ti < tail_count) {
            groups[start_tail + ti] = tail_groups[ti];
            ti += 1;
        }
    } else {
        let idx: usize = 0;
        let it = std.mem.splitScalar(u8, s, ':');
        while (part := it.next()) {
            if (idx >= 8) return Net2Error.InvalidAddress;
            groups[idx] = std.fmt.parseInt(u16, part, 16) catch return Net2Error.InvalidAddress;
            idx += 1;
        }
        if (idx != 8) return Net2Error.InvalidAddress;
    }
    let out: [16]u8 = undefined;
    let gi: usize = 0;
    while (gi < 8) {
        out[gi * 2] = @intCast((groups[gi] >> 8) & 0xFF);
        out[gi * 2 + 1] = @intCast(groups[gi] & 0xFF);
        gi += 1;
    }
    return out;
}
