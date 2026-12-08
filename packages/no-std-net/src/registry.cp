// packages/no-std-net/src/registry.cp
// IANA Special-Purpose IP Registry (RFC 6890), reverse DNS PTR formatting, and address arithmetic

import { Ipv4Addr } from "./ipv4.cp";
import { Ipv6Addr } from "./ipv6.cp";
import { IpAddr } from "./ip.cp";
import { SocketAddr, SocketAddrV4, SocketAddrV6 } from "./addr.cp";
import { parseSocketAddr } from "./parser.cp";
const std = @import("std");

/// IANA Special-Purpose Address Registry classification (RFC 6890 / RFC 8190).
pub enum AddressScope {
    /// Unspecified address (`0.0.0.0` or `::`).
    Unspecified,
    /// This host on this network (`0.0.0.0/8`).
    ThisNetwork,
    /// Loopback (`127.0.0.0/8` or `::1/128`).
    Loopback,
    /// Private-use (`10/8`, `172.16/12`, `192.168/16`, `fc00::/7`).
    Private,
    /// Shared CGNAT address space (`100.64.0.0/10`, RFC 6598).
    Shared,
    /// Link-local unicast (`169.254.0.0/16` or `fe80::/10`).
    LinkLocal,
    /// Site-local unicast (`fec0::/10`, deprecated RFC 3879).
    SiteLocal,
    /// IETF protocol assignment (`192.0.0.0/24`).
    IetfProtocol,
    /// Documentation (`192.0.2/24`, `198.51.100/24`, `203.0.113/24`, `2001:db8::/32`).
    Documentation,
    /// Benchmarking (`198.18.0.0/15` or `2001:2::/48`).
    Benchmarking,
    /// Multicast (`224.0.0.0/4` or `ff00::/8`).
    Multicast,
    /// Limited broadcast (`255.255.255.255/32`).
    Broadcast,
    /// Reserved for future use (`240.0.0.0/4`).
    Reserved,
    /// IPv4-mapped IPv6 (`::ffff:0:0/96`).
    Ipv4Mapped,
    /// Globally routable unicast address.
    Global,

    fn name(): string {
        return switch (_) {
            AddressScope.Unspecified => "Unspecified",
            AddressScope.ThisNetwork => "ThisNetwork",
            AddressScope.Loopback => "Loopback",
            AddressScope.Private => "Private",
            AddressScope.Shared => "Shared",
            AddressScope.LinkLocal => "LinkLocal",
            AddressScope.SiteLocal => "SiteLocal",
            AddressScope.IetfProtocol => "IetfProtocol",
            AddressScope.Documentation => "Documentation",
            AddressScope.Benchmarking => "Benchmarking",
            AddressScope.Multicast => "Multicast",
            AddressScope.Broadcast => "Broadcast",
            AddressScope.Reserved => "Reserved",
            AddressScope.Ipv4Mapped => "Ipv4Mapped",
            AddressScope.Global => "Global",
        };
    }

    fn eql(other: AddressScope): bool {
        return @intFromEnum(_) == @intFromEnum(other);
    }
}

/// Metadata describing an address's IANA RFC 6890 routing properties.
pub struct SpecialPurposeInfo {
    scope: AddressScope,
    source_allowed: bool,
    destination_allowed: bool,
    forwardable: bool,
    globally_reachable: bool,
    rfc: string,
}

/// Classifies an IPv4 address according to the IANA Special-Purpose Address Registry.
pub fn classifyIpv4(addr: Ipv4Addr): SpecialPurposeInfo {
    if (addr.isUnspecified()) {
        return SpecialPurposeInfo {
            scope: AddressScope.Unspecified,
            source_allowed: true,
            destination_allowed: false,
            forwardable: false,
            globally_reachable: false,
            rfc: "RFC 1122",
        };
    }
    if (addr.isThisNetwork()) {
        return SpecialPurposeInfo {
            scope: AddressScope.ThisNetwork,
            source_allowed: true,
            destination_allowed: false,
            forwardable: false,
            globally_reachable: false,
            rfc: "RFC 1122",
        };
    }
    if (addr.isLoopback()) {
        return SpecialPurposeInfo {
            scope: AddressScope.Loopback,
            source_allowed: false,
            destination_allowed: false,
            forwardable: false,
            globally_reachable: false,
            rfc: "RFC 1122",
        };
    }
    if (addr.isPrivate()) {
        return SpecialPurposeInfo {
            scope: AddressScope.Private,
            source_allowed: true,
            destination_allowed: true,
            forwardable: true,
            globally_reachable: false,
            rfc: "RFC 1918",
        };
    }
    if (addr.isShared()) {
        return SpecialPurposeInfo {
            scope: AddressScope.Shared,
            source_allowed: true,
            destination_allowed: true,
            forwardable: true,
            globally_reachable: false,
            rfc: "RFC 6598",
        };
    }
    if (addr.isLinkLocal()) {
        return SpecialPurposeInfo {
            scope: AddressScope.LinkLocal,
            source_allowed: true,
            destination_allowed: true,
            forwardable: false,
            globally_reachable: false,
            rfc: "RFC 3927",
        };
    }
    if (addr.isDocumentation()) {
        return SpecialPurposeInfo {
            scope: AddressScope.Documentation,
            source_allowed: false,
            destination_allowed: false,
            forwardable: false,
            globally_reachable: false,
            rfc: "RFC 5737",
        };
    }
    if (addr.isIetfProtocolAssignment()) {
        const global_ok = addr.isGlobal();
        return SpecialPurposeInfo {
            scope: AddressScope.IetfProtocol,
            source_allowed: global_ok,
            destination_allowed: global_ok,
            forwardable: global_ok,
            globally_reachable: global_ok,
            rfc: "RFC 6890",
        };
    }
    if (addr.isBenchmarking()) {
        return SpecialPurposeInfo {
            scope: AddressScope.Benchmarking,
            source_allowed: true,
            destination_allowed: true,
            forwardable: true,
            globally_reachable: false,
            rfc: "RFC 2544",
        };
    }
    if (addr.isBroadcast()) {
        return SpecialPurposeInfo {
            scope: AddressScope.Broadcast,
            source_allowed: false,
            destination_allowed: true,
            forwardable: false,
            globally_reachable: false,
            rfc: "RFC 919",
        };
    }
    if (addr.isMulticast()) {
        return SpecialPurposeInfo {
            scope: AddressScope.Multicast,
            source_allowed: false,
            destination_allowed: true,
            forwardable: true,
            globally_reachable: true,
            rfc: "RFC 5771",
        };
    }
    if (addr.isReserved()) {
        return SpecialPurposeInfo {
            scope: AddressScope.Reserved,
            source_allowed: false,
            destination_allowed: false,
            forwardable: false,
            globally_reachable: false,
            rfc: "RFC 1112",
        };
    }
    return SpecialPurposeInfo {
        scope: AddressScope.Global,
        source_allowed: true,
        destination_allowed: true,
        forwardable: true,
        globally_reachable: true,
        rfc: "RFC 791",
    };
}

/// Classifies an IPv6 address according to the IANA Special-Purpose Address Registry.
pub fn classifyIpv6(addr: Ipv6Addr): SpecialPurposeInfo {
    if (addr.isUnspecified()) {
        return SpecialPurposeInfo {
            scope: AddressScope.Unspecified,
            source_allowed: true,
            destination_allowed: false,
            forwardable: false,
            globally_reachable: false,
            rfc: "RFC 4291",
        };
    }
    if (addr.isLoopback()) {
        return SpecialPurposeInfo {
            scope: AddressScope.Loopback,
            source_allowed: false,
            destination_allowed: false,
            forwardable: false,
            globally_reachable: false,
            rfc: "RFC 4291",
        };
    }
    if (addr.toIpv4Mapped() != null) {
        return SpecialPurposeInfo {
            scope: AddressScope.Ipv4Mapped,
            source_allowed: false,
            destination_allowed: false,
            forwardable: false,
            globally_reachable: false,
            rfc: "RFC 4291",
        };
    }
    if (addr.isUniqueLocal()) {
        return SpecialPurposeInfo {
            scope: AddressScope.Private,
            source_allowed: true,
            destination_allowed: true,
            forwardable: true,
            globally_reachable: false,
            rfc: "RFC 4193",
        };
    }
    if (addr.isUnicastLinkLocal()) {
        return SpecialPurposeInfo {
            scope: AddressScope.LinkLocal,
            source_allowed: true,
            destination_allowed: true,
            forwardable: false,
            globally_reachable: false,
            rfc: "RFC 4291",
        };
    }
    if (addr.isUnicastSiteLocal()) {
        return SpecialPurposeInfo {
            scope: AddressScope.SiteLocal,
            source_allowed: true,
            destination_allowed: true,
            forwardable: true,
            globally_reachable: false,
            rfc: "RFC 3879",
        };
    }
    if (addr.isDocumentation()) {
        return SpecialPurposeInfo {
            scope: AddressScope.Documentation,
            source_allowed: false,
            destination_allowed: false,
            forwardable: false,
            globally_reachable: false,
            rfc: "RFC 3849",
        };
    }
    if (addr.isBenchmarking()) {
        return SpecialPurposeInfo {
            scope: AddressScope.Benchmarking,
            source_allowed: true,
            destination_allowed: true,
            forwardable: true,
            globally_reachable: false,
            rfc: "RFC 5180",
        };
    }
    if (addr.isMulticast()) {
        return SpecialPurposeInfo {
            scope: AddressScope.Multicast,
            source_allowed: false,
            destination_allowed: true,
            forwardable: true,
            globally_reachable: addr.isGlobal(),
            rfc: "RFC 4291",
        };
    }
    return SpecialPurposeInfo {
        scope: AddressScope.Global,
        source_allowed: true,
        destination_allowed: true,
        forwardable: true,
        globally_reachable: true,
        rfc: "RFC 4291",
    };
}

/// Classifies an `IpAddr` (either IPv4 or IPv6).
pub fn classifyIp(addr: IpAddr): SpecialPurposeInfo {
    return switch (addr) {
        IpAddr.V4 => |v4| classifyIpv4(v4),
        IpAddr.V6 => |v6| classifyIpv6(v6),
    };
}

/// Formats an IPv4 address as a reverse-DNS PTR domain (`d.c.b.a.in-addr.arpa`).
pub fn formatIpv4Ptr(addr: Ipv4Addr, buf: []u8): []const u8 {
    const o = addr.octets();
    return std.fmt.bufPrint(buf, "{d}.{d}.{d}.{d}.in-addr.arpa", .{o[3], o[2], o[1], o[0]}) catch "";
}

/// Formats an IPv6 address as a reverse-DNS PTR domain (`<32 reversed hex nibbles>.ip6.arpa`).
/// Requires a buffer of at least 72 bytes.
pub fn formatIpv6Ptr(addr: Ipv6Addr, buf: []u8): []const u8 {
    if (buf.len < 72) return "";
    const o = addr.octets();
    const hex = "0123456789abcdef";
    let pos: usize = 0;
    let i: usize = 16;
    while (i > 0) {
        i -= 1;
        const b = o[i];
        buf[pos] = hex[b & 0x0f];
        buf[pos + 1] = '.';
        buf[pos + 2] = hex[(b >> 4) & 0x0f];
        buf[pos + 3] = '.';
        pos += 4;
    }
    const suffix = "ip6.arpa";
    @memcpy(buf[pos .. pos + suffix.len], suffix);
    pos += suffix.len;
    return buf[0..pos];
}

/// Formats an `IpAddr` as its reverse-DNS PTR domain name.
pub fn formatIpPtr(addr: IpAddr, buf: []u8): []const u8 {
    return switch (addr) {
        IpAddr.V4 => |v4| formatIpv4Ptr(v4, buf),
        IpAddr.V6 => |v6| formatIpv6Ptr(v6, buf),
    };
}

/// Returns the next IPv4 address (`addr + 1`), or `null` if `255.255.255.255`.
pub fn ipv4Next(addr: Ipv4Addr): Ipv4Addr? {
    const bits = addr.toBits();
    if (bits == 0xFFFF_FFFF) return null;
    return Ipv4Addr.fromBits(bits + 1);
}

/// Returns the previous IPv4 address (`addr - 1`), or `null` if `0.0.0.0`.
pub fn ipv4Prev(addr: Ipv4Addr): Ipv4Addr? {
    const bits = addr.toBits();
    if (bits == 0) return null;
    return Ipv4Addr.fromBits(bits - 1);
}

/// Saturating addition on an IPv4 address.
pub fn ipv4SaturatingAdd(addr: Ipv4Addr, delta: u32): Ipv4Addr {
    const sum: u64 = @as(u64, addr.toBits()) + @as(u64, delta);
    if (sum >= 0xFFFF_FFFF) return Ipv4Addr.broadcast();
    return Ipv4Addr.fromBits(@intCast(sum));
}

/// Saturating subtraction on an IPv4 address.
pub fn ipv4SaturatingSub(addr: Ipv4Addr, delta: u32): Ipv4Addr {
    const bits = addr.toBits();
    if (delta >= bits) return Ipv4Addr.unspecified();
    return Ipv4Addr.fromBits(bits - delta);
}

/// Returns the next IPv6 address (`addr + 1`), or `null` on overflow.
pub fn ipv6Next(addr: Ipv6Addr): Ipv6Addr? {
    const bits = addr.toBits();
    if (bits == ~@as(u128, 0)) return null;
    return Ipv6Addr.fromBits(bits + 1);
}

/// Returns the previous IPv6 address (`addr - 1`), or `null` if `::`.
pub fn ipv6Prev(addr: Ipv6Addr): Ipv6Addr? {
    const bits = addr.toBits();
    if (bits == 0) return null;
    return Ipv6Addr.fromBits(bits - 1);
}

/// Resolves a string socket address (mirroring `ToSocketAddrs` for `&str`).
pub fn resolveSocketAddrStr(input: []const u8): SocketAddr? {
    return parseSocketAddr(input) catch null;
}

/// Resolves an `(IpAddr, u16)` pair into a `SocketAddr`.
pub fn resolveIpPort(ip: IpAddr, port: u16): SocketAddr {
    return SocketAddr.init(ip, port);
}

/// Resolves an `(Ipv4Addr, u16)` pair into a `SocketAddr`.
pub fn resolveIpv4Port(ip: Ipv4Addr, port: u16): SocketAddr {
    return SocketAddr { V4: SocketAddrV4.init(ip, port) };
}

/// Resolves an `(Ipv6Addr, u16)` pair into a `SocketAddr`.
pub fn resolveIpv6Port(ip: Ipv6Addr, port: u16): SocketAddr {
    return SocketAddr { V6: SocketAddrV6.init(ip, port, 0, 0) };
}
