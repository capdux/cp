// packages/no-std-net/src/ipv4.cp
// An IPv4 address implementation matching no_std_net::Ipv4Addr

import { readU32BE, writeU32BE } from "cap:bin";
const std = @import("std");

/// An IPv4 address.
///
/// IPv4 addresses are defined as 32-bit integers in IETF RFC 791.
/// They are usually represented as four octets written in decimal
/// and separated by dots (e.g. `127.0.0.1`).
///
/// The size of an `Ipv4Addr` struct is 4 bytes stored in network
/// byte order (big-endian octets `[a, b, c, d]`).
pub struct Ipv4Addr {
    octets_val: [4]u8,

    /// An IPv4 address with the address pointing to localhost: `127.0.0.1`.
    static fn localhost(): Ipv4Addr {
        return Ipv4Addr { octets_val: [127, 0, 0, 1] };
    }

    /// An IPv4 address representing an unspecified address: `0.0.0.0`.
    ///
    /// This corresponds to the constant `INADDR_ANY` in other languages.
    static fn unspecified(): Ipv4Addr {
        return Ipv4Addr { octets_val: [0, 0, 0, 0] };
    }

    /// An IPv4 address representing the broadcast address: `255.255.255.255`.
    ///
    /// This corresponds to the constant `INADDR_BROADCAST` in other languages.
    static fn broadcast(): Ipv4Addr {
        return Ipv4Addr { octets_val: [255, 255, 255, 255] };
    }

    /// Creates a new IPv4 address from four eight-bit octets.
    ///
    /// The result will represent the IP address `a.b.c.d`.
    static fn init(a: u8, b: u8, c: u8, d: u8): Ipv4Addr {
        return Ipv4Addr { octets_val: [a, b, c, d] };
    }

    /// Creates a new IPv4 address from a 4-byte array in network byte order.
    static fn fromOctets(bytes: [4]u8): Ipv4Addr {
        return Ipv4Addr { octets_val: bytes };
    }

    /// Creates a new IPv4 address from a 32-bit integer in host byte order.
    ///
    /// For example, `0x7f000001` produces `127.0.0.1`.
    static fn fromBits(bits: u32): Ipv4Addr {
        let out: [4]u8 = undefined;
        * = writeU32BE(&out, 0, bits);
        return Ipv4Addr { octets_val: out };
    }

    /// Converts this IPv4 address into a 32-bit integer in host byte order.
    ///
    /// For example, `127.0.0.1` produces `0x7f000001`.
    fn toBits(): u32 {
        return (@as(u32, _.octets_val[0]) << 24)
            | (@as(u32, _.octets_val[1]) << 16)
            | (@as(u32, _.octets_val[2]) << 8)
            | @as(u32, _.octets_val[3]);
    }

    /// Returns the four eight-bit integers that make up this address.
    fn octets(): [4]u8 {
        return _.octets_val;
    }

    /// Returns `true` for the special 'unspecified' address (`0.0.0.0`).
    ///
    /// This property is defined in UNIX Network Programming, Second Edition,
    /// W. Richard Stevens, p. 891; see also IETF RFC 1122.
    fn isUnspecified(): bool {
        return _.toBits() == 0;
    }

    /// Returns `true` if this is a loopback address (`127.0.0.0/8`).
    ///
    /// This property is defined by IETF RFC 1122.
    fn isLoopback(): bool {
        return _.octets_val[0] == 127;
    }

    /// Returns `true` if this is a private address.
    ///
    /// The private address ranges are defined in IETF RFC 1918 and include:
    /// - `10.0.0.0/8`
    /// - `172.16.0.0/12`
    /// - `192.168.0.0/16`
    fn isPrivate(): bool {
        const a = _.octets_val[0];
        const b = _.octets_val[1];
        if (a == 10) return true;
        if (a == 172 && b >= 16 && b <= 31) return true;
        if (a == 192 && b == 168) return true;
        return false;
    }

    /// Returns `true` if the address is link-local (`169.254.0.0/16`).
    ///
    /// This property is defined by IETF RFC 3927.
    fn isLinkLocal(): bool {
        return _.octets_val[0] == 169 && _.octets_val[1] == 254;
    }

    /// Returns `true` if the address appears to be globally routable.
    ///
    /// See IANA IPv4 Special-Purpose Address Registry.
    /// The following return `false`:
    /// - private addresses (`isPrivate`)
    /// - loopback addresses (`isLoopback`)
    /// - link-local addresses (`isLinkLocal`)
    /// - broadcast address (`isBroadcast`)
    /// - documentation addresses (`isDocumentation`)
    /// - unspecified address (`isUnspecified`)
    /// - shared address space (`isShared`, `100.64.0.0/10`)
    /// - `0.0.0.0/8` ("this network")
    /// - IETF protocol assignments (`192.0.0.0/24`) except `192.0.0.9` and `192.0.0.10`
    /// - benchmarking (`198.18.0.0/15`)
    /// - reserved (`240.0.0.0/4`)
    fn isGlobal(): bool {
        // Check if this address is 192.0.0.9 or 192.0.0.10 (globally reachable).
        const bits = _.toBits();
        if (bits == 0xc0000009 || bits == 0xc000000a) return true;

        return !_.isPrivate()
            && !_.isLoopback()
            && !_.isLinkLocal()
            && !_.isBroadcast()
            && !_.isDocumentation()
            && !_.isShared()
            && !_.isIetfProtocolAssignment()
            && !_.isReserved()
            && !_.isBenchmarking()
            && _.octets_val[0] != 0;
    }

    /// Returns `true` if this address is part of the Shared Address Space
    /// defined in IETF RFC 6598 (`100.64.0.0/10`).
    fn isShared(): bool {
        return _.octets_val[0] == 100 && (_.octets_val[1] & 0b1100_0000) == 0b0100_0000;
    }

    /// Returns `true` if this address is part of `192.0.0.0/24`, which is
    /// reserved to IANA for IETF protocol assignments (IETF RFC 6890).
    fn isIetfProtocolAssignment(): bool {
        return _.octets_val[0] == 192 && _.octets_val[1] == 0 && _.octets_val[2] == 0;
    }

    /// Returns `true` if this address is reserved for benchmarking
    /// as defined in IETF RFC 2544 (`198.18.0.0/15`).
    fn isBenchmarking(): bool {
        return _.octets_val[0] == 198 && (_.octets_val[1] & 0xfe) == 18;
    }

    /// Returns `true` if this address is reserved by IANA for future use.
    /// IETF RFC 1112 defines the block `240.0.0.0/4` as reserved, excluding
    /// the broadcast address `255.255.255.255`.
    fn isReserved(): bool {
        return (_.octets_val[0] & 240) == 240 && !_.isBroadcast();
    }

    /// Returns `true` if this is a multicast address (`224.0.0.0/4`).
    ///
    /// Multicast addresses have a most significant octet between 224 and 239,
    /// and are defined by IETF RFC 5771.
    fn isMulticast(): bool {
        return _.octets_val[0] >= 224 && _.octets_val[0] <= 239;
    }

    /// Returns `true` if this is a broadcast address (`255.255.255.255`).
    ///
    /// A broadcast address has all octets set to 255 as defined in IETF RFC 919.
    fn isBroadcast(): bool {
        return _.toBits() == 0xFFFF_FFFF;
    }

    /// Returns `true` if this address is in a range designated for documentation.
    ///
    /// This is defined in IETF RFC 5737:
    /// - `192.0.2.0/24` (TEST-NET-1)
    /// - `198.51.100.0/24` (TEST-NET-2)
    /// - `203.0.113.0/24` (TEST-NET-3)
    fn isDocumentation(): bool {
        const a = _.octets_val[0];
        const b = _.octets_val[1];
        const c = _.octets_val[2];
        if (a == 192 && b == 0 && c == 2) return true;
        if (a == 198 && b == 51 && c == 100) return true;
        if (a == 203 && b == 0 && c == 113) return true;
        return false;
    }

    /// Returns `true` if this address is in the "this network" range (`0.0.0.0/8`, RFC 1122).
    fn isThisNetwork(): bool {
        return _.octets_val[0] == 0;
    }

    /// Returns `true` if this address is unicast (neither multicast nor broadcast nor unspecified).
    fn isUnicast(): bool {
        return !_.isMulticast() && !_.isBroadcast() && !_.isUnspecified();
    }

    /// Returns the 16-byte IPv4-compatible IPv6 representation (`::a.b.c.d`).
    fn toIpv6CompatibleOctets(): [16]u8 {
        const out: [16]u8 = [
            0, 0, 0, 0,
            0, 0, 0, 0,
            0, 0, 0, 0,
            _.octets_val[0], _.octets_val[1], _.octets_val[2], _.octets_val[3],
        ];
        return out;
    }

    /// Returns the 16-byte IPv4-mapped IPv6 representation (`::ffff:a.b.c.d`).
    fn toIpv6MappedOctets(): [16]u8 {
        const out: [16]u8 = [
            0, 0, 0, 0,
            0, 0, 0, 0,
            0, 0, 0xff, 0xff,
            _.octets_val[0], _.octets_val[1], _.octets_val[2], _.octets_val[3],
        ];
        return out;
    }

    /// Returns the 8-segment IPv4-compatible IPv6 representation.
    fn toIpv6CompatibleSegments(): [8]u16 {
        const hi: u16 = (@as(u16, _.octets_val[0]) << 8) | @as(u16, _.octets_val[1]);
        const lo: u16 = (@as(u16, _.octets_val[2]) << 8) | @as(u16, _.octets_val[3]);
        const out: [8]u16 = [0, 0, 0, 0, 0, 0, hi, lo];
        return out;
    }

    /// Returns the 8-segment IPv4-mapped IPv6 representation.
    fn toIpv6MappedSegments(): [8]u16 {
        const hi: u16 = (@as(u16, _.octets_val[0]) << 8) | @as(u16, _.octets_val[1]);
        const lo: u16 = (@as(u16, _.octets_val[2]) << 8) | @as(u16, _.octets_val[3]);
        const out: [8]u16 = [0, 0, 0, 0, 0, 0xffff, hi, lo];
        return out;
    }

    /// Applies a CIDR prefix length (`0..=32`) to compute the network address.
    fn networkAddr(prefix_len: u8): Ipv4Addr {
        if (prefix_len == 0) return Ipv4Addr.unspecified();
        if (prefix_len >= 32) return _;
        const shift: u5 = @intCast(32 - prefix_len);
        const mask: u32 = @as(u32, 0xFFFF_FFFF) << shift;
        return Ipv4Addr.fromBits(_.toBits() & mask);
    }

    /// Applies a CIDR prefix length (`0..=32`) to compute the directed broadcast address.
    fn broadcastAddr(prefix_len: u8): Ipv4Addr {
        if (prefix_len == 0) return Ipv4Addr.broadcast();
        if (prefix_len >= 32) return _;
        const shift: u5 = @intCast(32 - prefix_len);
        const mask: u32 = @as(u32, 0xFFFF_FFFF) << shift;
        return Ipv4Addr.fromBits(_.toBits() | ~mask);
    }

    /// Returns `true` if `other` falls inside the CIDR block `self/prefix_len`.
    fn containsInCidr(prefix_len: u8, other: Ipv4Addr): bool {
        return _.networkAddr(prefix_len).eql(other.networkAddr(prefix_len));
    }

    /// Bitwise AND of two IPv4 addresses.
    fn bitAnd(other: Ipv4Addr): Ipv4Addr {
        return Ipv4Addr.fromBits(_.toBits() & other.toBits());
    }

    /// Bitwise OR of two IPv4 addresses.
    fn bitOr(other: Ipv4Addr): Ipv4Addr {
        return Ipv4Addr.fromBits(_.toBits() | other.toBits());
    }

    /// Bitwise NOT of an IPv4 address.
    fn bitNot(): Ipv4Addr {
        return Ipv4Addr.fromBits(~_.toBits());
    }

    /// Total ordering comparison between two IPv4 addresses.
    fn cmp(other: Ipv4Addr): i32 {
        const a = _.toBits();
        const b = other.toBits();
        if (a < b) return -1;
        if (a > b) return 1;
        return 0;
    }

    /// Returns `true` if both IPv4 addresses are equal.
    fn eql(other: Ipv4Addr): bool {
        return _.toBits() == other.toBits();
    }

    /// Computes a 64-bit hash of the IPv4 address.
    fn hash(): u64 {
        let h: u64 = 0xcbf29ce484222325;
        for (b of _.octets_val) {
            h ^= @as(u64, b);
            h *%= 0x100000001b3;
        }
        return h;
    }

    /// Formats the IPv4 address in standard dotted-decimal notation (`a.b.c.d`) into `buf`.
    /// A buffer of at least 15 bytes is guaranteed sufficient for all IPv4 addresses.
    fn format(buf: []u8): []const u8 {
        return std.fmt.bufPrint(buf, "{d}.{d}.{d}.{d}", .{
            _.octets_val[0],
            _.octets_val[1],
            _.octets_val[2],
            _.octets_val[3],
        }) catch "";
    }

    /// Allocates and returns the formatted dotted-decimal string.
    fn toString(alloc: std.mem.Allocator): ![]u8 {
        return std.fmt.allocPrint(alloc, "{d}.{d}.{d}.{d}", .{
            _.octets_val[0],
            _.octets_val[1],
            _.octets_val[2],
            _.octets_val[3],
        });
    }

    /// Reads an IPv4 address from a 4-byte big-endian slice at `offset`.
    static fn readFromSlice(data: []const u8, offset: usize): Ipv4Addr? {
        if (bits := readU32BE(data, offset)) {
            return Ipv4Addr.fromBits(bits);
        }
        return null;
    }

    /// Writes this IPv4 address as 4 big-endian bytes into `out` at `offset`.
    fn writeToSlice(out: []u8, offset: usize): bool {
        return writeU32BE(out, offset, _.toBits());
    }
}

/// Constants matching `Ipv4Addr::LOCALHOST`, `UNSPECIFIED`, `BROADCAST`.
pub const IPV4_LOCALHOST = Ipv4Addr { octets_val: [127, 0, 0, 1] };
pub const IPV4_UNSPECIFIED = Ipv4Addr { octets_val: [0, 0, 0, 0] };
pub const IPV4_BROADCAST = Ipv4Addr { octets_val: [255, 255, 255, 255] };
