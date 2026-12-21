// IPv6 CIDR network type (Ipv6Cidr)
// Mirrors crates.io/cidr@0.3.2 src/cidr/direct.rs (IPv6)
const std = @import("std");
import {
    Family,
    Ipv6Addr,
    v6PrefixMask,
    v6HostMask,
    v6NetworkAddress,
    v6LastAddress,
    v6HasHostBits,
    parsePrefixLen,
} from "./address.cp";
import { CidrError } from "./errors.cp";
import {
    Ipv6AddressIterator,
    Ipv6InetIterator,
    Ipv6SubnetIterator,
} from "./iterators.cp";

/// Represents an IPv6 network (host bits are guaranteed to be zero).
pub struct Ipv6Cidr {
    address: Ipv6Addr,
    network_length: u8,

    /// The `::/0` network containing every IPv6 address.
    pub const ANY: Ipv6Cidr = Ipv6Cidr {
        address: Ipv6Addr.UNSPECIFIED,
        network_length: 0,
    };

    /// Create a new `Ipv6Cidr`, rejecting prefix lengths > 128 or non-zero host bits.
    pub static fn new(addr: Ipv6Addr, len: u8) -> CidrError!Ipv6Cidr {
        if (len > 128) return CidrError.NetworkLengthTooLong;
        if (v6HasHostBits(addr, len)) return CidrError.InvalidHostPart;
        return Ipv6Cidr {
            address: addr,
            network_length: len,
        };
    }

    /// Create a new `Ipv6Cidr`, masking out any host bits automatically.
    pub static fn newMasked(addr: Ipv6Addr, len: u8) -> CidrError!Ipv6Cidr {
        if (len > 128) return CidrError.NetworkLengthTooLong;
        return Ipv6Cidr {
            address: v6NetworkAddress(addr, len),
            network_length: len,
        };
    }

    /// Create a single-host `/128` CIDR network for `addr`.
    pub static fn newHost(addr: Ipv6Addr) -> Ipv6Cidr {
        return Ipv6Cidr {
            address: addr,
            network_length: 128,
        };
    }

    /// Create an `Ipv6Cidr` without validating host bits (caller guarantees invariant).
    pub static fn newUnchecked(addr: Ipv6Addr, len: u8) -> Ipv6Cidr {
        std.debug.assert(len <= 128);
        std.debug.assert(!v6HasHostBits(addr, len));
        return Ipv6Cidr {
            address: addr,
            network_length: len,
        };
    }

    /// Parse a strict IPv6 CIDR string (`addr/len` or bare host `addr` -> `/128`).
    pub static fn fromStr(s: []const u8) -> CidrError!Ipv6Cidr {
        if (slash := std.mem.indexOfScalar(u8, s, '/')) {
            const addr = Ipv6Addr.parse(s[0..slash]) orelse return CidrError.AddrParseError;
            const len = parsePrefixLen(s[(slash + 1)..]) orelse return CidrError.NetworkLengthParseError;
            return Ipv6Cidr.new(addr, len);
        }
        const addr = Ipv6Addr.parse(s) orelse return CidrError.AddrParseError;
        return Ipv6Cidr.newHost(addr);
    }

    /// Parse an IPv6 CIDR string, zeroing any non-zero host bits instead of erroring.
    pub static fn fromStrIgnoreHostbits(s: []const u8) -> CidrError!Ipv6Cidr {
        if (slash := std.mem.indexOfScalar(u8, s, '/')) {
            const addr = Ipv6Addr.parse(s[0..slash]) orelse return CidrError.AddrParseError;
            const len = parsePrefixLen(s[(slash + 1)..]) orelse return CidrError.NetworkLengthParseError;
            return Ipv6Cidr.newMasked(addr, len);
        }
        const addr = Ipv6Addr.parse(s) orelse return CidrError.AddrParseError;
        return Ipv6Cidr.newHost(addr);
    }

    /// Address family (`Family.Ipv6`).
    pub fn family() -> Family {
        return Family.Ipv6;
    }

    /// First (network) address in this CIDR block.
    pub fn firstAddress() -> Ipv6Addr {
        return _.address;
    }

    /// Last address in this CIDR block.
    pub fn lastAddress() -> Ipv6Addr {
        return v6LastAddress(_.address, _.network_length);
    }

    /// Network prefix length in bits (`0..=128`).
    pub fn networkLength() -> u8 {
        return _.network_length;
    }

    /// Network bitmask as an `Ipv6Addr`.
    pub fn mask() -> Ipv6Addr {
        return Ipv6Addr.fromBits(v6PrefixMask(_.network_length));
    }

    /// Host (wildcard) bitmask as an `Ipv6Addr`.
    pub fn hostMask() -> Ipv6Addr {
        return Ipv6Addr.fromBits(v6HostMask(_.network_length));
    }

    /// Returns true if this CIDR represents a single `/128` host.
    pub fn isHostAddress() -> bool {
        return _.network_length == 128;
    }

    /// Total number of addresses in this CIDR block, or `null` for `/0` (`2^128`).
    pub fn hostCount() -> u128? {
        if (_.network_length == 0) return null;
        const shift: u7 = @intCast(128 - _.network_length);
        return @as(u128, 1) << shift;
    }

    /// Returns true if `addr` is contained within this CIDR network.
    pub fn contains(addr: Ipv6Addr) -> bool {
        const m = v6PrefixMask(_.network_length);
        return (addr.toBits() & m) == _.address.toBits();
    }

    /// Returns true if every address in `other` is contained within this CIDR network.
    pub fn containsCidr(other: Ipv6Cidr) -> bool {
        if (other.network_length < _.network_length) return false;
        return _.contains(other.address);
    }

    /// Returns true if `self` and `other` share at least one IPv6 address.
    pub fn overlaps(other: Ipv6Cidr) -> bool {
        const min_len = if (_.network_length < other.network_length) _.network_length else other.network_length;
        const m = v6PrefixMask(min_len);
        return (_.address.toBits() & m) == (other.address.toBits() & m);
    }

    /// Returns true if `self` strictly contains `other` (supernet).
    pub fn isSupernetOf(other: Ipv6Cidr) -> bool {
        return other.network_length > _.network_length and _.contains(other.address);
    }

    /// Returns true if `self` is strictly contained within `other` (subnet).
    pub fn isSubnetOf(other: Ipv6Cidr) -> bool {
        return other.isSupernetOf(_);
    }

    /// Return the parent supernet with `network_length - 1`, or `null` if `/0`.
    pub fn supernet() -> Ipv6Cidr? {
        if (_.network_length == 0) return null;
        const parent_len = _.network_length - 1;
        return Ipv6Cidr {
            address: v6NetworkAddress(_.address, parent_len),
            network_length: parent_len,
        };
    }

    /// Split this CIDR into two equal halves at `network_length + 1`, or `null` if `/128`.
    pub fn split() -> ([2]Ipv6Cidr)? {
        if (_.network_length >= 128) return null;
        const child_len = _.network_length + 1;
        const bit: u128 = @as(u128, 1) << @intCast(128 - child_len);
        const lo = Ipv6Cidr {
            address: _.address,
            network_length: child_len,
        };
        const hi = Ipv6Cidr {
            address: Ipv6Addr.fromBits(_.address.toBits() | bit),
            network_length: child_len,
        };
        return [lo, hi];
    }

    /// Return an iterator over all `/sub_prefix` subnets of this network.
    pub fn subnets(sub_prefix: u8) -> CidrError!Ipv6SubnetIterator {
        if (sub_prefix > 128) return CidrError.NetworkLengthTooLong;
        if (sub_prefix < _.network_length) return CidrError.InvalidHostPart;
        return Ipv6SubnetIterator.init(_.firstAddress(), _.lastAddress(), sub_prefix);
    }

    /// Return an iterator over all `Ipv6Addr` addresses in this network.
    pub fn addresses() -> Ipv6AddressIterator {
        return Ipv6AddressIterator.init(_.firstAddress(), _.lastAddress());
    }

    /// Return an iterator over all `(address, network_length)` entries in this network.
    pub fn iter() -> Ipv6InetIterator {
        return Ipv6InetIterator.init(_.firstAddress(), _.lastAddress(), _.network_length);
    }

    pub fn eql(other: Ipv6Cidr) -> bool {
        return _.network_length == other.network_length and _.address.eql(other.address);
    }

    pub fn order(other: Ipv6Cidr) -> std.math.Order {
        const addr_ord = _.address.order(other.address);
        if (addr_ord != .eq) return addr_ord;
        return std.math.order(_.network_length, other.network_length);
    }

    /// Format into `buf` (omitting `/128` for host addresses, matching upstream `Display`).
    pub fn formatBuf(buf: []u8) -> []const u8 {
        let abuf: [48]u8 = undefined;
        const astr = _.address.formatBuf(&abuf);
        if (_.network_length == 128) {
            return std.fmt.bufPrint(buf, "{s}", .{astr}) catch "";
        }
        return std.fmt.bufPrint(buf, "{s}/{d}", .{ astr, _.network_length }) catch "";
    }

    /// Alternate format (`{:#}`): always includes `/network_length` even for `/128`.
    pub fn formatAltBuf(buf: []u8) -> []const u8 {
        let abuf: [48]u8 = undefined;
        const astr = _.address.formatBuf(&abuf);
        return std.fmt.bufPrint(buf, "{s}/{d}", .{ astr, _.network_length }) catch "";
    }

    /// Allocate a formatted string matching `Display`.
    pub fn toString(alloc: std.mem.Allocator) -> CidrError![]u8 {
        let buf: [64]u8 = undefined;
        const s = _.formatBuf(&buf);
        return unsafe { alloc.dupe(u8, s) } catch return CidrError.OutOfMemory;
    }

    /// Encode in upstream `cidr` compact binary format: `[tag: u8 (0x40..=0xc0), octets: [16]u8]`.
    pub fn encodeBinary() -> [17]u8 {
        let out: [17]u8 = undefined;
        out[0] = 0x40 + _.network_length;
        for (i of 0..16) {
            out[i + 1] = _.address.bytes[i];
        }
        return out;
    }

    /// Decode from upstream `cidr` 17-byte binary format.
    pub static fn decodeBinary(raw: []const u8) -> CidrError!Ipv6Cidr {
        if (raw.len != 17) return CidrError.InvalidBinaryFormat;
        const tag = raw[0];
        if (tag < 0x40 or tag > 0xc0) return CidrError.InvalidBinaryFormat;
        let octets: [16]u8 = undefined;
        for (i of 0..16) {
            octets[i] = raw[i + 1];
        }
        return Ipv6Cidr.new(Ipv6Addr.fromOctets(octets), tag - 0x40);
    }
}
