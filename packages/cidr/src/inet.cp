// IP host-within-network types: Ipv4Inet, Ipv6Inet, IpInet
// Mirrors crates.io/cidr@0.3.2 src/inet/direct.rs and src/inet/combined.rs
const std = @import("std");
import {
    Family,
    Ipv4Addr,
    Ipv6Addr,
    IpAddr,
    v4PrefixMask,
    v4HostMask,
    v4NetworkAddress,
    v4LastAddress,
    v6PrefixMask,
    v6HostMask,
    v6NetworkAddress,
    v6LastAddress,
    parsePrefixLen,
} from "./address.cp";
import { CidrError } from "./errors.cp";
import {
    Ipv4AddressIterator,
    Ipv6AddressIterator,
    IpAddressIterator,
    Ipv4InetIterator,
    Ipv6InetIterator,
} from "./iterators.cp";
import { Ipv4Cidr } from "./cidr_v4.cp";
import { Ipv6Cidr } from "./cidr_v6.cp";
import { IpCidr } from "./cidr_combined.cp";

/// Represents an IPv4 host address together with its containing network prefix length
/// (e.g. `192.168.1.42/24`, preserving host bits unlike `Ipv4Cidr`).
pub struct Ipv4Inet {
    addr: Ipv4Addr,
    network_length: u8,

    /// Create a new `Ipv4Inet` validating `len <= 32`.
    pub static fn new(addr: Ipv4Addr, len: u8) -> CidrError!Ipv4Inet {
        if (len > 32) return CidrError.NetworkLengthTooLong;
        return Ipv4Inet {
            addr: addr,
            network_length: len,
        };
    }

    /// Create a single-host `/32` `Ipv4Inet`.
    pub static fn newHost(addr: Ipv4Addr) -> Ipv4Inet {
        return Ipv4Inet {
            addr: addr,
            network_length: 32,
        };
    }

    /// Parse `a.b.c.d/len` or bare `a.b.c.d` (`/32`), preserving host bits.
    pub static fn fromStr(s: []const u8) -> CidrError!Ipv4Inet {
        if (slash := std.mem.indexOfScalar(u8, s, '/')) {
            const a = Ipv4Addr.parse(s[0..slash]) orelse return CidrError.AddrParseError;
            const len = parsePrefixLen(s[(slash + 1)..]) orelse return CidrError.NetworkLengthParseError;
            return Ipv4Inet.new(a, len);
        }
        const a = Ipv4Addr.parse(s) orelse return CidrError.AddrParseError;
        return Ipv4Inet.newHost(a);
    }

    pub fn family() -> Family {
        return Family.Ipv4;
    }

    pub fn address() -> Ipv4Addr {
        return _.addr;
    }

    pub fn networkLength() -> u8 {
        return _.network_length;
    }

    /// Return the containing `Ipv4Cidr` network (host bits zeroed).
    pub fn network() -> Ipv4Cidr {
        return Ipv4Cidr.newUnchecked(v4NetworkAddress(_.addr, _.network_length), _.network_length);
    }

    pub fn firstAddress() -> Ipv4Addr {
        return v4NetworkAddress(_.addr, _.network_length);
    }

    pub fn lastAddress() -> Ipv4Addr {
        return v4LastAddress(_.addr, _.network_length);
    }

    pub fn first() -> Ipv4Inet {
        return Ipv4Inet {
            addr: _.firstAddress(),
            network_length: _.network_length,
        };
    }

    pub fn last() -> Ipv4Inet {
        return Ipv4Inet {
            addr: _.lastAddress(),
            network_length: _.network_length,
        };
    }

    pub fn mask() -> Ipv4Addr {
        return Ipv4Addr.fromBits(v4PrefixMask(_.network_length));
    }

    pub fn hostMask() -> Ipv4Addr {
        return Ipv4Addr.fromBits(v4HostMask(_.network_length));
    }

    pub fn isHostAddress() -> bool {
        return _.network_length == 32;
    }

    pub fn isNetworkAddress() -> bool {
        return _.addr.eql(_.firstAddress());
    }

    pub fn isBroadcastAddress() -> bool {
        return _.addr.eql(_.lastAddress());
    }

    /// Advance to the next host address within the same network; returns `null` if at `lastAddress()`.
    pub fn next() -> Ipv4Inet? {
        const cur = _.addr.toBits();
        const hi = _.lastAddress().toBits();
        if (cur >= hi) return null;
        return Ipv4Inet {
            addr: Ipv4Addr.fromBits(cur + 1),
            network_length: _.network_length,
        };
    }

    /// Step back to the previous host address within the same network; returns `null` if at `firstAddress()`.
    pub fn prev() -> Ipv4Inet? {
        const cur = _.addr.toBits();
        const lo = _.firstAddress().toBits();
        if (cur <= lo) return null;
        return Ipv4Inet {
            addr: Ipv4Addr.fromBits(cur - 1),
            network_length: _.network_length,
        };
    }

    /// Mutate in-place to the next host in the network; returns `true` if overflowed past `lastAddress()`.
    pub fn increment(*_) -> bool {
        if (nxt := _.next()) {
            _.addr = nxt.addr;
            return false;
        }
        return true;
    }

    /// Mutate in-place to the previous host in the network; returns `true` if underflowed before `firstAddress()`.
    pub fn decrement(*_) -> bool {
        if (prv := _.prev()) {
            _.addr = prv.addr;
            return false;
        }
        return true;
    }

    /// Returns true if `other_addr` lies in the same network as `self`.
    pub fn contains(other_addr: Ipv4Addr) -> bool {
        return _.network().contains(other_addr);
    }

    /// Iterate addresses from `self.address()` through `self.lastAddress()` (inclusive).
    pub fn addresses() -> Ipv4AddressIterator {
        return Ipv4AddressIterator.init(_.addr, _.lastAddress());
    }

    /// Iterate `(address, network_length)` entries from `self.address()` through `self.lastAddress()`.
    pub fn iter() -> Ipv4InetIterator {
        return Ipv4InetIterator.init(_.addr, _.lastAddress(), _.network_length);
    }

    pub fn eql(other: Ipv4Inet) -> bool {
        return _.network_length == other.network_length and _.addr.eql(other.addr);
    }

    pub fn order(other: Ipv4Inet) -> std.math.Order {
        const ao = _.addr.order(other.addr);
        if (ao != .eq) return ao;
        return std.math.order(_.network_length, other.network_length);
    }

    pub fn formatBuf(buf: []u8) -> []const u8 {
        let abuf: [16]u8 = undefined;
        const astr = _.addr.formatBuf(&abuf);
        if (_.network_length == 32) {
            return std.fmt.bufPrint(buf, "{s}", .{astr}) catch "";
        }
        return std.fmt.bufPrint(buf, "{s}/{d}", .{ astr, _.network_length }) catch "";
    }

    pub fn formatAltBuf(buf: []u8) -> []const u8 {
        let abuf: [16]u8 = undefined;
        const astr = _.addr.formatBuf(&abuf);
        return std.fmt.bufPrint(buf, "{s}/{d}", .{ astr, _.network_length }) catch "";
    }

    pub fn encodeBinary() -> [5]u8 {
        return [
            _.network_length,
            _.addr.bytes[0],
            _.addr.bytes[1],
            _.addr.bytes[2],
            _.addr.bytes[3],
        ];
    }

    pub static fn decodeBinary(raw: []const u8) -> CidrError!Ipv4Inet {
        if (raw.len != 5 or raw[0] > 0x20) return CidrError.InvalidBinaryFormat;
        return Ipv4Inet.new(Ipv4Addr.new(raw[1], raw[2], raw[3], raw[4]), raw[0]);
    }
}

/// Represents an IPv6 host address together with its containing network prefix length.
pub struct Ipv6Inet {
    addr: Ipv6Addr,
    network_length: u8,

    pub static fn new(addr: Ipv6Addr, len: u8) -> CidrError!Ipv6Inet {
        if (len > 128) return CidrError.NetworkLengthTooLong;
        return Ipv6Inet {
            addr: addr,
            network_length: len,
        };
    }

    pub static fn newHost(addr: Ipv6Addr) -> Ipv6Inet {
        return Ipv6Inet {
            addr: addr,
            network_length: 128,
        };
    }

    pub static fn fromStr(s: []const u8) -> CidrError!Ipv6Inet {
        if (slash := std.mem.indexOfScalar(u8, s, '/')) {
            const a = Ipv6Addr.parse(s[0..slash]) orelse return CidrError.AddrParseError;
            const len = parsePrefixLen(s[(slash + 1)..]) orelse return CidrError.NetworkLengthParseError;
            return Ipv6Inet.new(a, len);
        }
        const a = Ipv6Addr.parse(s) orelse return CidrError.AddrParseError;
        return Ipv6Inet.newHost(a);
    }

    pub fn family() -> Family {
        return Family.Ipv6;
    }

    pub fn address() -> Ipv6Addr {
        return _.addr;
    }

    pub fn networkLength() -> u8 {
        return _.network_length;
    }

    pub fn network() -> Ipv6Cidr {
        return Ipv6Cidr.newUnchecked(v6NetworkAddress(_.addr, _.network_length), _.network_length);
    }

    pub fn firstAddress() -> Ipv6Addr {
        return v6NetworkAddress(_.addr, _.network_length);
    }

    pub fn lastAddress() -> Ipv6Addr {
        return v6LastAddress(_.addr, _.network_length);
    }

    pub fn first() -> Ipv6Inet {
        return Ipv6Inet {
            addr: _.firstAddress(),
            network_length: _.network_length,
        };
    }

    pub fn last() -> Ipv6Inet {
        return Ipv6Inet {
            addr: _.lastAddress(),
            network_length: _.network_length,
        };
    }

    pub fn mask() -> Ipv6Addr {
        return Ipv6Addr.fromBits(v6PrefixMask(_.network_length));
    }

    pub fn hostMask() -> Ipv6Addr {
        return Ipv6Addr.fromBits(v6HostMask(_.network_length));
    }

    pub fn isHostAddress() -> bool {
        return _.network_length == 128;
    }

    pub fn isNetworkAddress() -> bool {
        return _.addr.eql(_.firstAddress());
    }

    pub fn next() -> Ipv6Inet? {
        const cur = _.addr.toBits();
        const hi = _.lastAddress().toBits();
        if (cur >= hi) return null;
        return Ipv6Inet {
            addr: Ipv6Addr.fromBits(cur + 1),
            network_length: _.network_length,
        };
    }

    pub fn prev() -> Ipv6Inet? {
        const cur = _.addr.toBits();
        const lo = _.firstAddress().toBits();
        if (cur <= lo) return null;
        return Ipv6Inet {
            addr: Ipv6Addr.fromBits(cur - 1),
            network_length: _.network_length,
        };
    }

    pub fn increment(*_) -> bool {
        if (nxt := _.next()) {
            _.addr = nxt.addr;
            return false;
        }
        return true;
    }

    pub fn decrement(*_) -> bool {
        if (prv := _.prev()) {
            _.addr = prv.addr;
            return false;
        }
        return true;
    }

    pub fn contains(other_addr: Ipv6Addr) -> bool {
        return _.network().contains(other_addr);
    }

    pub fn addresses() -> Ipv6AddressIterator {
        return Ipv6AddressIterator.init(_.addr, _.lastAddress());
    }

    pub fn iter() -> Ipv6InetIterator {
        return Ipv6InetIterator.init(_.addr, _.lastAddress(), _.network_length);
    }

    pub fn eql(other: Ipv6Inet) -> bool {
        return _.network_length == other.network_length and _.addr.eql(other.addr);
    }

    pub fn order(other: Ipv6Inet) -> std.math.Order {
        const ao = _.addr.order(other.addr);
        if (ao != .eq) return ao;
        return std.math.order(_.network_length, other.network_length);
    }

    pub fn formatBuf(buf: []u8) -> []const u8 {
        let abuf: [48]u8 = undefined;
        const astr = _.addr.formatBuf(&abuf);
        if (_.network_length == 128) {
            return std.fmt.bufPrint(buf, "{s}", .{astr}) catch "";
        }
        return std.fmt.bufPrint(buf, "{s}/{d}", .{ astr, _.network_length }) catch "";
    }

    pub fn formatAltBuf(buf: []u8) -> []const u8 {
        let abuf: [48]u8 = undefined;
        const astr = _.addr.formatBuf(&abuf);
        return std.fmt.bufPrint(buf, "{s}/{d}", .{ astr, _.network_length }) catch "";
    }

    pub fn encodeBinary() -> [17]u8 {
        let out: [17]u8 = undefined;
        out[0] = 0x40 + _.network_length;
        for (i of 0..16) {
            out[i + 1] = _.addr.bytes[i];
        }
        return out;
    }

    pub static fn decodeBinary(raw: []const u8) -> CidrError!Ipv6Inet {
        if (raw.len != 17 or raw[0] < 0x40 or raw[0] > 0xc0) return CidrError.InvalidBinaryFormat;
        let octets: [16]u8 = undefined;
        for (i of 0..16) {
            octets[i] = raw[i + 1];
        }
        return Ipv6Inet.new(Ipv6Addr.fromOctets(octets), raw[0] - 0x40);
    }
}

/// Combined IPv4/IPv6 host-within-network type (mirrors `IpInet`).
pub const IpInet = union(enum) {
    V4: Ipv4Inet,
    V6: Ipv6Inet,

    pub static fn new(addr: IpAddr, len: u8) -> CidrError!IpInet {
        return switch (addr) {
            .V4 => |a| IpInet { .V4 = try Ipv4Inet.new(a, len) },
            .V6 => |a| IpInet { .V6 = try Ipv6Inet.new(a, len) },
        };
    }

    pub static fn newHost(addr: IpAddr) -> IpInet {
        return switch (addr) {
            .V4 => |a| IpInet { .V4 = Ipv4Inet.newHost(a) },
            .V6 => |a| IpInet { .V6 = Ipv6Inet.newHost(a) },
        };
    }

    pub static fn fromStr(s: []const u8) -> CidrError!IpInet {
        if (slash := std.mem.indexOfScalar(u8, s, '/')) {
            const a = IpAddr.parse(s[0..slash]) orelse return CidrError.AddrParseError;
            const len = parsePrefixLen(s[(slash + 1)..]) orelse return CidrError.NetworkLengthParseError;
            return IpInet.new(a, len);
        }
        const a = IpAddr.parse(s) orelse return CidrError.AddrParseError;
        return IpInet.newHost(a);
    }

    pub fn family() -> Family {
        return switch (_.*) {
            .V4 => Family.Ipv4,
            .V6 => Family.Ipv6,
        };
    }

    pub fn address() -> IpAddr {
        return switch (_.*) {
            .V4 => |i| IpAddr { .V4 = i.address() },
            .V6 => |i| IpAddr { .V6 = i.address() },
        };
    }

    pub fn network() -> IpCidr {
        return switch (_.*) {
            .V4 => |i| IpCidr { .V4 = i.network() },
            .V6 => |i| IpCidr { .V6 = i.network() },
        };
    }

    pub fn networkLength() -> u8 {
        return switch (_.*) {
            .V4 => |i| i.networkLength(),
            .V6 => |i| i.networkLength(),
        };
    }

    pub fn firstAddress() -> IpAddr {
        return switch (_.*) {
            .V4 => |i| IpAddr { .V4 = i.firstAddress() },
            .V6 => |i| IpAddr { .V6 = i.firstAddress() },
        };
    }

    pub fn lastAddress() -> IpAddr {
        return switch (_.*) {
            .V4 => |i| IpAddr { .V4 = i.lastAddress() },
            .V6 => |i| IpAddr { .V6 = i.lastAddress() },
        };
    }

    pub fn contains(addr: IpAddr) -> bool {
        return _.network().contains(addr);
    }

    pub fn addresses() -> IpAddressIterator {
        return switch (_.*) {
            .V4 => |i| IpAddressIterator { .V4 = i.addresses() },
            .V6 => |i| IpAddressIterator { .V6 = i.addresses() },
        };
    }

    pub fn eql(other: IpInet) -> bool {
        return switch (_.*) {
            .V4 => |a| switch (other) {
                .V4 => |b| a.eql(b),
                .V6 => false,
            },
            .V6 => |a| switch (other) {
                .V4 => false,
                .V6 => |b| a.eql(b),
            },
        };
    }

    pub fn formatBuf(buf: []u8) -> []const u8 {
        return switch (_.*) {
            .V4 => |i| i.formatBuf(buf),
            .V6 => |i| i.formatBuf(buf),
        };
    }

    pub fn formatAltBuf(buf: []u8) -> []const u8 {
        return switch (_.*) {
            .V4 => |i| i.formatAltBuf(buf),
            .V6 => |i| i.formatAltBuf(buf),
        };
    }
};
