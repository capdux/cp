// packages/no-std-net/src/ipv6.cp
// An IPv6 address implementation with RFC 5952 formatting matching no_std_net::Ipv6Addr

import { Ipv4Addr } from "./ipv4.cp";
const std = @import("std");

/// Multicast scopes defined for IPv6 addresses in IETF RFC 4291 & RFC 7346.
pub enum Ipv6MulticastScope {
    /// Interface-Local scope (0x1).
    InterfaceLocal,
    /// Link-Local scope (0x2).
    LinkLocal,
    /// Realm-Local scope (0x3).
    RealmLocal,
    /// Admin-Local scope (0x4).
    AdminLocal,
    /// Site-Local scope (0x5).
    SiteLocal,
    /// Organization-Local scope (0x8).
    OrganizationLocal,
    /// Global scope (0xE).
    Global,

    fn toScopeBits(): u8 {
        return switch (_) {
            Ipv6MulticastScope.InterfaceLocal => 0x1,
            Ipv6MulticastScope.LinkLocal => 0x2,
            Ipv6MulticastScope.RealmLocal => 0x3,
            Ipv6MulticastScope.AdminLocal => 0x4,
            Ipv6MulticastScope.SiteLocal => 0x5,
            Ipv6MulticastScope.OrganizationLocal => 0x8,
            Ipv6MulticastScope.Global => 0xE,
        };
    }

    static fn fromScopeBits(bits: u8): Ipv6MulticastScope? {
        return switch (bits & 0x0f) {
            0x1 => Ipv6MulticastScope.InterfaceLocal,
            0x2 => Ipv6MulticastScope.LinkLocal,
            0x3 => Ipv6MulticastScope.RealmLocal,
            0x4 => Ipv6MulticastScope.AdminLocal,
            0x5 => Ipv6MulticastScope.SiteLocal,
            0x8 => Ipv6MulticastScope.OrganizationLocal,
            0xE => Ipv6MulticastScope.Global,
            else => null,
        };
    }

    fn eql(other: Ipv6MulticastScope): bool {
        return @intFromEnum(_) == @intFromEnum(other);
    }

    fn name(): string {
        return switch (_) {
            Ipv6MulticastScope.InterfaceLocal => "InterfaceLocal",
            Ipv6MulticastScope.LinkLocal => "LinkLocal",
            Ipv6MulticastScope.RealmLocal => "RealmLocal",
            Ipv6MulticastScope.AdminLocal => "AdminLocal",
            Ipv6MulticastScope.SiteLocal => "SiteLocal",
            Ipv6MulticastScope.OrganizationLocal => "OrganizationLocal",
            Ipv6MulticastScope.Global => "Global",
        };
    }
}

/// An IPv6 address.
///
/// IPv6 addresses are defined as 128-bit integers in IETF RFC 4291.
/// They are usually represented as eight 16-bit hexadecimal segments
/// separated by colons (e.g. `2001:db8::1`), formatted according to
/// IETF RFC 5952.
pub struct Ipv6Addr {
    octets_val: [16]u8,

    /// An IPv6 address representing localhost: `::1`.
    static fn localhost(): Ipv6Addr {
        return Ipv6Addr.init(0, 0, 0, 0, 0, 0, 0, 1);
    }

    /// An IPv6 address representing the unspecified address: `::`.
    static fn unspecified(): Ipv6Addr {
        return Ipv6Addr.init(0, 0, 0, 0, 0, 0, 0, 0);
    }

    /// Creates a new IPv6 address from eight 16-bit segments.
    ///
    /// The result will represent the IP address `a:b:c:d:e:f:g:h`.
    static fn init(a: u16, b: u16, c: u16, d: u16, e: u16, f: u16, g: u16, h: u16): Ipv6Addr {
        return Ipv6Addr {
            octets_val: [
                @intCast((a >> 8) & 0xff), @intCast(a & 0xff),
                @intCast((b >> 8) & 0xff), @intCast(b & 0xff),
                @intCast((c >> 8) & 0xff), @intCast(c & 0xff),
                @intCast((d >> 8) & 0xff), @intCast(d & 0xff),
                @intCast((e >> 8) & 0xff), @intCast(e & 0xff),
                @intCast((f >> 8) & 0xff), @intCast(f & 0xff),
                @intCast((g >> 8) & 0xff), @intCast(g & 0xff),
                @intCast((h >> 8) & 0xff), @intCast(h & 0xff),
            ],
        };
    }

    /// Creates a new IPv6 address from 16 octets in network byte order.
    static fn fromOctets(bytes: [16]u8): Ipv6Addr {
        return Ipv6Addr { octets_val: bytes };
    }

    /// Creates a new IPv6 address from eight 16-bit segments.
    static fn fromSegments(segs: [8]u16): Ipv6Addr {
        return Ipv6Addr.init(segs[0], segs[1], segs[2], segs[3], segs[4], segs[5], segs[6], segs[7]);
    }

    /// Creates a new IPv6 address from a 128-bit integer in host byte order.
    static fn fromBits(bits: u128): Ipv6Addr {
        let out: [16]u8 = undefined;
        let v = bits;
        let i: usize = 16;
        while (i > 0) {
            i -= 1;
            out[i] = @intCast(v & 0xff);
            v >>= 8;
        }
        return Ipv6Addr { octets_val: out };
    }

    /// Converts this IPv6 address into a 128-bit integer in host byte order.
    fn toBits(): u128 {
        let v: u128 = 0;
        for (b of _.octets_val) {
            v = (v << 8) | @as(u128, b);
        }
        return v;
    }

    /// Returns the eight 16-bit segments that make up this address.
    fn segments(): [8]u16 {
        const out: [8]u16 = [
            (@as(u16, _.octets_val[0]) << 8) | @as(u16, _.octets_val[1]),
            (@as(u16, _.octets_val[2]) << 8) | @as(u16, _.octets_val[3]),
            (@as(u16, _.octets_val[4]) << 8) | @as(u16, _.octets_val[5]),
            (@as(u16, _.octets_val[6]) << 8) | @as(u16, _.octets_val[7]),
            (@as(u16, _.octets_val[8]) << 8) | @as(u16, _.octets_val[9]),
            (@as(u16, _.octets_val[10]) << 8) | @as(u16, _.octets_val[11]),
            (@as(u16, _.octets_val[12]) << 8) | @as(u16, _.octets_val[13]),
            (@as(u16, _.octets_val[14]) << 8) | @as(u16, _.octets_val[15]),
        ];
        return out;
    }

    /// Returns the sixteen eight-bit integers the IPv6 address consists of.
    fn octets(): [16]u8 {
        return _.octets_val;
    }

    /// Returns `true` for the special 'unspecified' address (`::`).
    ///
    /// This property is defined in IETF RFC 4291.
    fn isUnspecified(): bool {
        return _.toBits() == 0;
    }

    /// Returns `true` if this is a loopback address (`::1`).
    ///
    /// This property is defined in IETF RFC 4291.
    fn isLoopback(): bool {
        return _.toBits() == 1;
    }

    /// Returns `true` if the address appears to be globally routable.
    ///
    /// See IANA IPv6 Special-Purpose Address Registry.
    fn isGlobal(): bool {
        if (scope := _.multicastScope()) {
            return scope.eql(Ipv6MulticastScope.Global);
        }
        return _.isUnicastGlobal();
    }

    /// Returns `true` if this is a unique local address (`fc00::/7`).
    ///
    /// This property is defined in IETF RFC 4193.
    fn isUniqueLocal(): bool {
        return (_.segments()[0] & 0xfe00) == 0xfc00;
    }

    /// Returns `true` if the address is a unicast address, as defined by IETF RFC 4291.
    /// Any address that is not a multicast address (`ff00::/8`) is unicast.
    fn isUnicast(): bool {
        return !_.isMulticast();
    }

    /// Returns `true` if the address is a unicast address with link-local scope (`fe80::/10`).
    ///
    /// This property is defined in IETF RFC 4291.
    fn isUnicastLinkLocal(): bool {
        return (_.segments()[0] & 0xffc0) == 0xfe80;
    }

    /// Returns `true` if the address is a unicast address with site-local scope (`fec0::/10`).
    ///
    /// This property is defined in IETF RFC 4291 (deprecated by RFC 3879).
    fn isUnicastSiteLocal(): bool {
        return (_.segments()[0] & 0xffc0) == 0xfec0;
    }

    /// Returns `true` if this is an address reserved for documentation (`2001:db8::/32`).
    ///
    /// This property is defined in IETF RFC 3849.
    fn isDocumentation(): bool {
        const s = _.segments();
        return s[0] == 0x2001 && s[1] == 0x0db8;
    }

    /// Returns `true` if the address is a globally routable unicast address.
    ///
    /// Excludes:
    /// - unspecified (`::`)
    /// - loopback (`::1`)
    /// - IPv4-mapped (`::ffff:0:0/96`)
    /// - unique local (`fc00::/7`)
    /// - unicast link-local (`fe80::/10`)
    /// - documentation (`2001:db8::/32`)
    /// - multicast (`ff00::/8`)
    fn isUnicastGlobal(): bool {
        return _.isUnicast()
            && !_.isLoopback()
            && !_.isUnspecified()
            && !_.isUnicastLinkLocal()
            && !_.isUniqueLocal()
            && !_.isDocumentation()
            && _.toIpv4Mapped() == null;
    }

    /// Returns the address's multicast scope if the address is multicast.
    ///
    /// This property is defined by IETF RFC 7346.
    fn multicastScope(): Ipv6MulticastScope? {
        if (!_.isMulticast()) return null;
        return Ipv6MulticastScope.fromScopeBits(@intCast(_.segments()[0] & 0x000f));
    }

    /// Returns `true` if this is a multicast address (`ff00::/8`).
    ///
    /// This property is defined by IETF RFC 4291.
    fn isMulticast(): bool {
        return (_.segments()[0] & 0xff00) == 0xff00;
    }

    /// Returns `true` if this address is in the benchmarking range (`2001:2::/48`, RFC 5180).
    fn isBenchmarking(): bool {
        const s = _.segments();
        return s[0] == 0x2001 && s[1] == 0x0002 && s[2] == 0x0000;
    }

    /// Converts this address to an `Ipv4Addr` if it is an IPv4-mapped address
    /// (`::ffff:a.b.c.d`), otherwise returns `null`.
    fn toIpv4Mapped(): Ipv4Addr? {
        const s = _.segments();
        if (s[0] == 0 && s[1] == 0 && s[2] == 0 && s[3] == 0 && s[4] == 0 && s[5] == 0xffff) {
            return Ipv4Addr.init(_.octets_val[12], _.octets_val[13], _.octets_val[14], _.octets_val[15]);
        }
        return null;
    }

    /// Converts this address to an `Ipv4Addr` if it is either an IPv4-compatible
    /// address (`::a.b.c.d`) or an IPv4-mapped address (`::ffff:a.b.c.d`).
    fn toIpv4(): Ipv4Addr? {
        const s = _.segments();
        if (s[0] == 0 && s[1] == 0 && s[2] == 0 && s[3] == 0 && s[4] == 0 && (s[5] == 0 || s[5] == 0xffff)) {
            return Ipv4Addr.init(_.octets_val[12], _.octets_val[13], _.octets_val[14], _.octets_val[15]);
        }
        return null;
    }

    /// Applies a CIDR prefix length (`0..=128`) to compute the IPv6 network address.
    fn networkAddr(prefix_len: u8): Ipv6Addr {
        if (prefix_len == 0) return Ipv6Addr.unspecified();
        if (prefix_len >= 128) return _;
        const shift: u7 = @intCast(128 - prefix_len);
        const mask: u128 = (~@as(u128, 0)) << shift;
        return Ipv6Addr.fromBits(_.toBits() & mask);
    }

    /// Returns `true` if `other` falls inside the IPv6 CIDR block `self/prefix_len`.
    fn containsInCidr(prefix_len: u8, other: Ipv6Addr): bool {
        return _.networkAddr(prefix_len).eql(other.networkAddr(prefix_len));
    }

    /// Bitwise AND of two IPv6 addresses.
    fn bitAnd(other: Ipv6Addr): Ipv6Addr {
        return Ipv6Addr.fromBits(_.toBits() & other.toBits());
    }

    /// Bitwise OR of two IPv6 addresses.
    fn bitOr(other: Ipv6Addr): Ipv6Addr {
        return Ipv6Addr.fromBits(_.toBits() | other.toBits());
    }

    /// Bitwise NOT of an IPv6 address.
    fn bitNot(): Ipv6Addr {
        return Ipv6Addr.fromBits(~_.toBits());
    }

    /// Total ordering comparison between two IPv6 addresses.
    fn cmp(other: Ipv6Addr): i32 {
        const a = _.toBits();
        const b = other.toBits();
        if (a < b) return -1;
        if (a > b) return 1;
        return 0;
    }

    /// Returns `true` if both IPv6 addresses are equal.
    fn eql(other: Ipv6Addr): bool {
        return _.toBits() == other.toBits();
    }

    /// Computes a 64-bit FNV-1a hash of the IPv6 address.
    fn hash(): u64 {
        let h: u64 = 0xcbf29ce484222325;
        for (b of _.octets_val) {
            h ^= @as(u64, b);
            h *%= 0x100000001b3;
        }
        return h;
    }

    /// Formats the IPv6 address according to IETF RFC 5952 into `buf`:
    /// - `::` for unspecified, `::1` for loopback
    /// - `::a.b.c.d` for IPv4-compatible (excluding `::` and `::1`)
    /// - `::ffff:a.b.c.d` for IPv4-mapped
    /// - longest run of >= 2 zero segments compressed to `::` (first tie wins)
    /// - lowercase minimal hexadecimal segments without leading zeros.
    fn format(buf: []u8): []const u8 {
        const s = _.segments();
        if (s[0] == 0 && s[1] == 0 && s[2] == 0 && s[3] == 0 && s[4] == 0) {
            if (s[5] == 0 && s[6] == 0 && s[7] == 0) {
                return std.fmt.bufPrint(buf, "::", .{}) catch "";
            }
            if (s[5] == 0 && s[6] == 0 && s[7] == 1) {
                return std.fmt.bufPrint(buf, "::1", .{}) catch "";
            }
            if (s[5] == 0) {
                const v4 = Ipv4Addr.init(_.octets_val[12], _.octets_val[13], _.octets_val[14], _.octets_val[15]);
                let v4buf: [16]u8 = undefined;
                return std.fmt.bufPrint(buf, "::{s}", .{v4.format(&v4buf)}) catch "";
            }
            if (s[5] == 0xffff) {
                const v4 = Ipv4Addr.init(_.octets_val[12], _.octets_val[13], _.octets_val[14], _.octets_val[15]);
                let v4buf: [16]u8 = undefined;
                return std.fmt.bufPrint(buf, "::ffff:{s}", .{v4.format(&v4buf)}) catch "";
            }
        }

        // Find longest run of consecutive zero segments (length >= 2)
        let best_start: usize = 8;
        let best_len: usize = 0;
        let cur_start: usize = 0;
        let cur_len: usize = 0;
        for (i of 0..8) {
            const iu: usize = @intCast(i);
            if (s[iu] == 0) {
                if (cur_len == 0) cur_start = iu;
                cur_len += 1;
                if (cur_len > best_len) {
                    best_start = cur_start;
                    best_len = cur_len;
                }
            } else {
                cur_len = 0;
            }
        }
        if (best_len < 2) {
            best_start = 8;
            best_len = 0;
        }

        let pos: usize = 0;
        let idx: usize = 0;
        while (idx < 8) {
            if (best_len >= 2 && idx == best_start) {
                if (pos + 2 > buf.len) return "";
                buf[pos] = ':';
                buf[pos + 1] = ':';
                pos += 2;
                idx += best_len;
                continue;
            }
            if (idx > 0 && !(best_len >= 2 && idx == best_start + best_len)) {
                if (pos + 1 > buf.len) return "";
                buf[pos] = ':';
                pos += 1;
            }
            const part = std.fmt.bufPrint(buf[pos..], "{x}", .{s[idx]}) catch return "";
            pos += part.len;
            idx += 1;
        }
        return buf[0..pos];
    }

    /// Allocates and returns the RFC 5952 formatted string.
    fn toString(alloc: std.mem.Allocator): ![]u8 {
        let tmp: [48]u8 = undefined;
        const s = _.format(&tmp);
        return unsafe { alloc.dupe(u8, s) };
    }

    /// Reads an IPv6 address from a 16-byte slice at `offset`.
    static fn readFromSlice(data: []const u8, offset: usize): Ipv6Addr? {
        if (offset + 16 > data.len) return null;
        let out: [16]u8 = undefined;
        @memcpy(&out, data[offset .. offset + 16]);
        return Ipv6Addr { octets_val: out };
    }

    /// Writes this IPv6 address as 16 big-endian bytes into `out` at `offset`.
    fn writeToSlice(out: []u8, offset: usize): bool {
        if (offset + 16 > out.len) return false;
        @memcpy(out[offset .. offset + 16], &_.octets_val);
        return true;
    }
}

/// Helper converting an Ipv4Addr to an IPv4-compatible Ipv6Addr (`::a.b.c.d`).
pub fn ipv4ToIpv6Compatible(v4: Ipv4Addr): Ipv6Addr {
    return Ipv6Addr.fromOctets(v4.toIpv6CompatibleOctets());
}

/// Helper converting an Ipv4Addr to an IPv4-mapped Ipv6Addr (`::ffff:a.b.c.d`).
pub fn ipv4ToIpv6Mapped(v4: Ipv4Addr): Ipv6Addr {
    return Ipv6Addr.fromOctets(v4.toIpv6MappedOctets());
}

pub const IPV6_LOCALHOST = Ipv6Addr { octets_val: [0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 1] };
pub const IPV6_UNSPECIFIED = Ipv6Addr { octets_val: [0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0] };
