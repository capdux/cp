// Cross-platform socket types, protocol constants, address families, and IpAddr helpers.
// Ported 1:1 from crates.io/dns-lookup@4.0.2 src/types.rs.

import {
    AddressFamily,
    Ipv4Addr,
    Ipv6Addr,
    SocketAddress,
} from "../../../lib/net/address.cp";

const std = @import("std");

/// Standard `getnameinfo` flags (POSIX / Linux values).
pub const NI_NUMERICHOST: i32 = 1;
pub const NI_NUMERICSERV: i32 = 2;
pub const NI_NOFQDN: i32 = 4;
pub const NI_NAMEREQD: i32 = 8;
pub const NI_DGRAM: i32 = 16;

/// Standard `getaddrinfo` hint flags (POSIX / Linux values).
pub const AI_PASSIVE: i32 = 0x0001;
pub const AI_CANONNAME: i32 = 0x0002;
pub const AI_NUMERICHOST: i32 = 0x0004;
pub const AI_V4MAPPED: i32 = 0x0008;
pub const AI_ALL: i32 = 0x0010;
pub const AI_ADDRCONFIG: i32 = 0x0020;
pub const AI_NUMERICSERV: i32 = 0x0400;

/// Common socket types (`SOCK_STREAM`, `SOCK_DGRAM`, `SOCK_RAW`, `SOCK_RDM`).
pub enum SockType {
    Stream,
    DGram,
    Raw,
    Rdm,

    pub fn toCInt(): i32 {
        switch (_) {
            SockType.Stream => return @intCast(std.c.SOCK.STREAM),
            SockType.DGram => return @intCast(std.c.SOCK.DGRAM),
            SockType.Raw => return @intCast(std.c.SOCK.RAW),
            SockType.Rdm => return @intCast(std.c.SOCK.RDM),
        }
    }

    pub static fn fromCInt(v: i32): SockType? {
        if (v == @as(i32, @intCast(std.c.SOCK.STREAM))) return SockType.Stream;
        if (v == @as(i32, @intCast(std.c.SOCK.DGRAM))) return SockType.DGram;
        if (v == @as(i32, @intCast(std.c.SOCK.RAW))) return SockType.Raw;
        if (v == @as(i32, @intCast(std.c.SOCK.RDM))) return SockType.Rdm;
        return null;
    }

    pub fn eqlCInt(other: i32): bool {
        return _.toCInt() == other;
    }
}

/// Common socket protocols (`IPPROTO_ICMP`, `IPPROTO_TCP`, `IPPROTO_UDP`).
pub enum Protocol {
    Icmp,
    Tcp,
    Udp,

    pub fn toCInt(): i32 {
        switch (_) {
            Protocol.Icmp => return @intCast(std.c.IPPROTO.ICMP),
            Protocol.Tcp => return @intCast(std.c.IPPROTO.TCP),
            Protocol.Udp => return @intCast(std.c.IPPROTO.UDP),
        }
    }

    pub static fn fromCInt(v: i32): Protocol? {
        if (v == @as(i32, @intCast(std.c.IPPROTO.ICMP))) return Protocol.Icmp;
        if (v == @as(i32, @intCast(std.c.IPPROTO.TCP))) return Protocol.Tcp;
        if (v == @as(i32, @intCast(std.c.IPPROTO.UDP))) return Protocol.Udp;
        return null;
    }

    pub fn eqlCInt(other: i32): bool {
        return _.toCInt() == other;
    }
}

/// Common address families (`AF_UNIX`, `AF_INET`, `AF_INET6`).
pub enum AddrFamily {
    Unix,
    Inet,
    Inet6,

    pub fn toCInt(): i32 {
        switch (_) {
            AddrFamily.Unix => return @intCast(std.c.AF.UNIX),
            AddrFamily.Inet => return @intCast(std.c.AF.INET),
            AddrFamily.Inet6 => return @intCast(std.c.AF.INET6),
        }
    }

    pub static fn fromCInt(v: i32): AddrFamily? {
        if (v == @as(i32, @intCast(std.c.AF.UNIX))) return AddrFamily.Unix;
        if (v == @as(i32, @intCast(std.c.AF.INET))) return AddrFamily.Inet;
        if (v == @as(i32, @intCast(std.c.AF.INET6))) return AddrFamily.Inet6;
        return null;
    }

    pub fn eqlCInt(other: i32): bool {
        return _.toCInt() == other;
    }
}

/// IP address (IPv4 or IPv6) reusing `cap:net`'s `Ipv4Addr` and `Ipv6Addr`.
pub struct IpAddr {
    pub is_v6: bool,
    pub v4_addr: Ipv4Addr,
    pub v6_addr: Ipv6Addr,

    pub static fn v4(a: u8, b: u8, c: u8, d: u8): IpAddr {
        return IpAddr {
            is_v6: false,
            v4_addr: Ipv4Addr.init(a, b, c, d),
            v6_addr: Ipv6Addr.any(),
        };
    }

    pub static fn fromV4(addr: Ipv4Addr): IpAddr {
        return IpAddr {
            is_v6: false,
            v4_addr: addr,
            v6_addr: Ipv6Addr.any(),
        };
    }

    pub static fn fromV6(addr: Ipv6Addr): IpAddr {
        return IpAddr {
            is_v6: true,
            v4_addr: Ipv4Addr.any(),
            v6_addr: addr,
        };
    }

    pub static fn fromV6Bytes(bytes: [16]u8): IpAddr {
        let segs: [8]u16 = [0, 0, 0, 0, 0, 0, 0, 0];
        let i: usize = 0;
        while (i < 8) {
            segs[i] = (@as(u16, bytes[i * 2]) << 8) | @as(u16, bytes[i * 2 + 1]);
            i += 1;
        }
        return IpAddr.fromV6(Ipv6Addr { segments: segs });
    }

    pub static fn fromSocketAddress(sock: SocketAddress): IpAddr {
        if (sock.family == AddressFamily.INET6) {
            return IpAddr.fromV6(sock.ipv6);
        }
        return IpAddr.fromV4(sock.ipv4);
    }

    pub static fn loopbackV4(): IpAddr {
        return IpAddr.fromV4(Ipv4Addr.loopback());
    }

    pub static fn loopbackV6(): IpAddr {
        return IpAddr.fromV6(Ipv6Addr.loopback());
    }

    pub static fn parseV4(text: []const u8): IpAddr? {
        if (ip := Ipv4Addr.parse(text)) {
            return IpAddr.fromV4(ip);
        }
        return null;
    }

    pub fn isV4(): bool { return !_.is_v6; }
    pub fn isV6(): bool { return _.is_v6; }

    pub fn toSocketAddress(port: u16): SocketAddress {
        if (_.is_v6) {
            return SocketAddress.v6(_.v6_addr, port, 0, 0);
        }
        return SocketAddress.v4(_.v4_addr, port);
    }

    pub fn eql(other: IpAddr): bool {
        if (_.is_v6 != other.is_v6) return false;
        if (!_.is_v6) {
            return _.v4_addr.octets[0] == other.v4_addr.octets[0] &&
                _.v4_addr.octets[1] == other.v4_addr.octets[1] &&
                _.v4_addr.octets[2] == other.v4_addr.octets[2] &&
                _.v4_addr.octets[3] == other.v4_addr.octets[3];
        }
        let i: usize = 0;
        while (i < 8) {
            if (_.v6_addr.segments[i] != other.v6_addr.segments[i]) return false;
            i += 1;
        }
        return true;
    }

    pub fn v6Bytes(): [16]u8 {
        let out: [16]u8 = [0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0];
        let i: usize = 0;
        while (i < 8) {
            out[i * 2] = @intCast((_.v6_addr.segments[i] >> 8) & 0xFF);
            out[i * 2 + 1] = @intCast(_.v6_addr.segments[i] & 0xFF);
            i += 1;
        }
        return out;
    }
}
