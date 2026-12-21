// IPv4 CIDR network type (Ipv4Cidr)
// Mirrors crates.io/cidr@0.3.2 src/cidr/direct.rs (IPv4)
const std = @import("std");
import {
    Family,
    Ipv4Addr,
    v4PrefixMask,
    v4HostMask,
    v4NetworkAddress,
    v4LastAddress,
    v4HasHostBits,
    parsePrefixLen,
} from "./address.cp";
import { CidrError } from "./errors.cp";
import {
    Ipv4AddressIterator,
    Ipv4InetIterator,
    Ipv4SubnetIterator,
} from "./iterators.cp";

/// Represents an IPv4 network (host bits are guaranteed to be zero).
pub struct Ipv4Cidr {
    address: Ipv4Addr,
    network_length: u8,

    /// The `0.0.0.0/0` network containing every IPv4 address.
    pub const ANY: Ipv4Cidr = Ipv4Cidr {
        address: Ipv4Addr.UNSPECIFIED,
        network_length: 0,
    };

    /// Create a new `Ipv4Cidr`, rejecting prefix lengths > 32 or non-zero host bits.
    pub static fn new(addr: Ipv4Addr, len: u8) -> CidrError!Ipv4Cidr {
        if (len > 32) return CidrError.NetworkLengthTooLong;
        if (v4HasHostBits(addr, len)) return CidrError.InvalidHostPart;
        return Ipv4Cidr {
            address: addr,
            network_length: len,
        };
    }

    /// Create a new `Ipv4Cidr`, masking out any host bits automatically.
    pub static fn newMasked(addr: Ipv4Addr, len: u8) -> CidrError!Ipv4Cidr {
        if (len > 32) return CidrError.NetworkLengthTooLong;
        return Ipv4Cidr {
            address: v4NetworkAddress(addr, len),
            network_length: len,
        };
    }

    /// Create a single-host `/32` CIDR network for `addr`.
    pub static fn newHost(addr: Ipv4Addr) -> Ipv4Cidr {
        return Ipv4Cidr {
            address: addr,
            network_length: 32,
        };
    }

    /// Create an `Ipv4Cidr` without validating host bits (caller guarantees invariant).
    pub static fn newUnchecked(addr: Ipv4Addr, len: u8) -> Ipv4Cidr {
        std.debug.assert(len <= 32);
        std.debug.assert(!v4HasHostBits(addr, len));
        return Ipv4Cidr {
            address: addr,
            network_length: len,
        };
    }

    /// Parse a strict IPv4 CIDR string (`a.b.c.d/len` or bare host `a.b.c.d` -> `/32`).
    pub static fn fromStr(s: []const u8) -> CidrError!Ipv4Cidr {
        if (slash := std.mem.indexOfScalar(u8, s, '/')) {
            const addr = Ipv4Addr.parse(s[0..slash]) orelse return CidrError.AddrParseError;
            const len = parsePrefixLen(s[(slash + 1)..]) orelse return CidrError.NetworkLengthParseError;
            return Ipv4Cidr.new(addr, len);
        }
        const addr = Ipv4Addr.parse(s) orelse return CidrError.AddrParseError;
        return Ipv4Cidr.newHost(addr);
    }

    /// Parse an IPv4 CIDR string, zeroing any non-zero host bits instead of erroring.
    pub static fn fromStrIgnoreHostbits(s: []const u8) -> CidrError!Ipv4Cidr {
        if (slash := std.mem.indexOfScalar(u8, s, '/')) {
            const addr = Ipv4Addr.parse(s[0..slash]) orelse return CidrError.AddrParseError;
            const len = parsePrefixLen(s[(slash + 1)..]) orelse return CidrError.NetworkLengthParseError;
            return Ipv4Cidr.newMasked(addr, len);
        }
        const addr = Ipv4Addr.parse(s) orelse return CidrError.AddrParseError;
        return Ipv4Cidr.newHost(addr);
    }

    /// Address family (`Family.Ipv4`).
    pub fn family() -> Family {
        return Family.Ipv4;
    }

    /// First (network) address in this CIDR block.
    pub fn firstAddress() -> Ipv4Addr {
        return _.address;
    }

    /// Last (broadcast) address in this CIDR block.
    pub fn lastAddress() -> Ipv4Addr {
        return v4LastAddress(_.address, _.network_length);
    }

    /// Network prefix length in bits (`0..=32`).
    pub fn networkLength() -> u8 {
        return _.network_length;
    }

    /// Network bitmask as an `Ipv4Addr` (e.g. `255.255.255.0` for `/24`).
    pub fn mask() -> Ipv4Addr {
        return Ipv4Addr.fromBits(v4PrefixMask(_.network_length));
    }

    /// Host (wildcard) bitmask as an `Ipv4Addr` (e.g. `0.0.0.255` for `/24`).
    pub fn hostMask() -> Ipv4Addr {
        return Ipv4Addr.fromBits(v4HostMask(_.network_length));
    }

    /// Returns true if this CIDR represents a single `/32` host.
    pub fn isHostAddress() -> bool {
        return _.network_length == 32;
    }

    /// Total number of addresses in this CIDR block (`2^(32 - network_length)`).
    pub fn hostCount() -> u64 {
        const shift: u6 = @intCast(32 - _.network_length);
        return @as(u64, 1) << shift;
    }

    /// Returns true if `addr` is contained within this CIDR network.
    pub fn contains(addr: Ipv4Addr) -> bool {
        const m = v4PrefixMask(_.network_length);
        return (addr.toBits() & m) == _.address.toBits();
    }

    /// Returns true if every address in `other` is contained within this CIDR network.
    pub fn containsCidr(other: Ipv4Cidr) -> bool {
        if (other.network_length < _.network_length) return false;
        return _.contains(other.address);
    }

    /// Returns true if `self` and `other` share at least one IP address.
    pub fn overlaps(other: Ipv4Cidr) -> bool {
        const min_len = if (_.network_length < other.network_length) _.network_length else other.network_length;
        const m = v4PrefixMask(min_len);
        return (_.address.toBits() & m) == (other.address.toBits() & m);
    }

    /// Returns true if `self` strictly contains `other` (supernet).
    pub fn isSupernetOf(other: Ipv4Cidr) -> bool {
        return other.network_length > _.network_length and _.contains(other.address);
    }

    /// Returns true if `self` is strictly contained within `other` (subnet).
    pub fn isSubnetOf(other: Ipv4Cidr) -> bool {
        return other.isSupernetOf(_);
    }

    /// Return the parent supernet with `network_length - 1`, or `null` if `/0`.
    pub fn supernet() -> Ipv4Cidr? {
        if (_.network_length == 0) return null;
        const parent_len = _.network_length - 1;
        return Ipv4Cidr {
            address: v4NetworkAddress(_.address, parent_len),
            network_length: parent_len,
        };
    }

    /// Split this CIDR into two equal halves at `network_length + 1`, or `null` if `/32`.
    pub fn split() -> ([2]Ipv4Cidr)? {
        if (_.network_length >= 32) return null;
        const child_len = _.network_length + 1;
        const bit: u32 = @as(u32, 1) << @intCast(32 - child_len);
        const lo = Ipv4Cidr {
            address: _.address,
            network_length: child_len,
        };
        const hi = Ipv4Cidr {
            address: Ipv4Addr.fromBits(_.address.toBits() | bit),
            network_length: child_len,
        };
        return [lo, hi];
    }

    /// Return an iterator over all `/sub_prefix` subnets of this network.
    pub fn subnets(sub_prefix: u8) -> CidrError!Ipv4SubnetIterator {
        if (sub_prefix > 32) return CidrError.NetworkLengthTooLong;
        if (sub_prefix < _.network_length) return CidrError.InvalidHostPart;
        return Ipv4SubnetIterator.init(_.firstAddress(), _.lastAddress(), sub_prefix);
    }

    /// Return an iterator over all `Ipv4Addr` addresses in this network.
    pub fn addresses() -> Ipv4AddressIterator {
        return Ipv4AddressIterator.init(_.firstAddress(), _.lastAddress());
    }

    /// Return an iterator over all `(address, network_length)` entries in this network.
    pub fn iter() -> Ipv4InetIterator {
        return Ipv4InetIterator.init(_.firstAddress(), _.lastAddress(), _.network_length);
    }

    pub fn eql(other: Ipv4Cidr) -> bool {
        return _.network_length == other.network_length and _.address.eql(other.address);
    }

    pub fn order(other: Ipv4Cidr) -> std.math.Order {
        const addr_ord = _.address.order(other.address);
        if (addr_ord != .eq) return addr_ord;
        return std.math.order(_.network_length, other.network_length);
    }

    /// Format into `buf` (omitting `/32` for host addresses, matching upstream `Display`).
    pub fn formatBuf(buf: []u8) -> []const u8 {
        let abuf: [16]u8 = undefined;
        const astr = _.address.formatBuf(&abuf);
        if (_.network_length == 32) {
            return std.fmt.bufPrint(buf, "{s}", .{astr}) catch "";
        }
        return std.fmt.bufPrint(buf, "{s}/{d}", .{ astr, _.network_length }) catch "";
    }

    /// Alternate format (`{:#}`): always includes `/network_length` even for `/32`.
    pub fn formatAltBuf(buf: []u8) -> []const u8 {
        let abuf: [16]u8 = undefined;
        const astr = _.address.formatBuf(&abuf);
        return std.fmt.bufPrint(buf, "{s}/{d}", .{ astr, _.network_length }) catch "";
    }

    /// Allocate a formatted string matching `Display`.
    pub fn toString(alloc: std.mem.Allocator) -> CidrError![]u8 {
        let buf: [24]u8 = undefined;
        const s = _.formatBuf(&buf);
        return unsafe { alloc.dupe(u8, s) } catch return CidrError.OutOfMemory;
    }

    /// Encode in upstream `cidr` compact binary format: `[tag: u8 (0x00..=0x20), octets: [4]u8]`.
    pub fn encodeBinary() -> [5]u8 {
        return [
            _.network_length,
            _.address.bytes[0],
            _.address.bytes[1],
            _.address.bytes[2],
            _.address.bytes[3],
        ];
    }

    /// Decode from upstream `cidr` 5-byte binary format.
    pub static fn decodeBinary(raw: []const u8) -> CidrError!Ipv4Cidr {
        if (raw.len != 5) return CidrError.InvalidBinaryFormat;
        const tag = raw[0];
        if (tag > 0x20) return CidrError.InvalidBinaryFormat;
        const addr = Ipv4Addr.new(raw[1], raw[2], raw[3], raw[4]);
        return Ipv4Cidr.new(addr, tag);
    }
}
