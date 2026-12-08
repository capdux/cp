// packages/no-std-net/src/cidr.cp
// CIDR network prefix types (Ipv4Net, Ipv6Net, IpNet) with subnetting and host iteration

import { Ipv4Addr } from "./ipv4.cp";
import { Ipv6Addr } from "./ipv6.cp";
import { IpAddr } from "./ip.cp";
import { parseIpv4Addr, parseIpv6Addr, AddrParseError } from "./parser.cp";
import { isDigit } from "cap:ascii";
const std = @import("std");

pub error PrefixLenError {
    PrefixTooLong,
    InvalidCidrSyntax,
}

fn parsePrefixU8(s: []const u8, max_len: u8): u8 ! PrefixLenError {
    if (s.len == 0 || s.len > 3) return error.InvalidCidrSyntax;
    if (s.len > 1 && s[0] == '0') return error.InvalidCidrSyntax;
    let val: u32 = 0;
    for (c of s) {
        if (!isDigit(c)) return error.InvalidCidrSyntax;
        val = val * 10 + @as(u32, c - '0');
    }
    if (val > @as(u32, max_len)) return error.PrefixTooLong;
    return @intCast(val);
}

/// An IPv4 CIDR network (`addr/prefix_len`).
pub struct Ipv4Net {
    addr_val: Ipv4Addr,
    prefix_len_val: u8,

    /// Creates a new IPv4 CIDR network, validating `prefix_len <= 32`.
    static fn init(ip_addr: Ipv4Addr, prefix_len: u8): Ipv4Net ! PrefixLenError {
        if (prefix_len > 32) return error.PrefixTooLong;
        return Ipv4Net { addr_val: ip_addr, prefix_len_val: prefix_len };
    }

    /// Creates a new IPv4 CIDR network with host bits truncated to zero.
    static fn initTrunc(ip_addr: Ipv4Addr, prefix_len: u8): Ipv4Net ! PrefixLenError {
        if (prefix_len > 32) return error.PrefixTooLong;
        return Ipv4Net { addr_val: ip_addr.networkAddr(prefix_len), prefix_len_val: prefix_len };
    }

    /// Creates a `/32` host network for a single IPv4 address.
    static fn fromAddr(ip_addr: Ipv4Addr): Ipv4Net {
        return Ipv4Net { addr_val: ip_addr, prefix_len_val: 32 };
    }

    /// Parses an IPv4 CIDR string such as `"192.168.1.0/24"`.
    static fn parse(input: []const u8): Ipv4Net ! PrefixLenError {
        const slash = std.mem.indexOfScalar(u8, input, '/') orelse return error.InvalidCidrSyntax;
        const ip = parseIpv4Addr(input[0..slash]) catch return error.InvalidCidrSyntax;
        const plen = try parsePrefixU8(input[slash + 1 ..], 32);
        return Ipv4Net { addr_val: ip, prefix_len_val: plen };
    }

    fn addr(): Ipv4Addr {
        return _.addr_val;
    }

    fn prefixLen(): u8 {
        return _.prefix_len_val;
    }

    fn maxPrefixLen(): u8 {
        return 32;
    }

    /// Returns a copy with all host bits zeroed.
    fn trunc(): Ipv4Net {
        return Ipv4Net { addr_val: _.network(), prefix_len_val: _.prefix_len_val };
    }

    /// Returns the network address (first address in the CIDR block).
    fn network(): Ipv4Addr {
        return _.addr_val.networkAddr(_.prefix_len_val);
    }

    /// Returns the broadcast address (last address in the CIDR block).
    fn broadcast(): Ipv4Addr {
        return _.addr_val.broadcastAddr(_.prefix_len_val);
    }

    /// Returns the subnet mask (e.g. `255.255.255.0` for `/24`).
    fn netmask(): Ipv4Addr {
        if (_.prefix_len_val == 0) return Ipv4Addr.unspecified();
        if (_.prefix_len_val >= 32) return Ipv4Addr.broadcast();
        const shift: u5 = @intCast(32 - _.prefix_len_val);
        return Ipv4Addr.fromBits(@as(u32, 0xFFFF_FFFF) << shift);
    }

    /// Returns the inverse host mask (e.g. `0.0.0.255` for `/24`).
    fn hostmask(): Ipv4Addr {
        return _.netmask().bitNot();
    }

    /// Returns the total number of addresses in this CIDR block (up to 2^32).
    fn totalAddresses(): u64 {
        const host_bits: u6 = @intCast(32 - _.prefix_len_val);
        return @as(u64, 1) << host_bits;
    }

    /// Returns the first usable host address (or network for /31 and /32).
    fn firstHost(): Ipv4Addr {
        if (_.prefix_len_val >= 31) return _.network();
        return Ipv4Addr.fromBits(_.network().toBits() + 1);
    }

    /// Returns the last usable host address (or broadcast for /31 and /32).
    fn lastHost(): Ipv4Addr {
        if (_.prefix_len_val >= 31) return _.broadcast();
        return Ipv4Addr.fromBits(_.broadcast().toBits() - 1);
    }

    /// Returns `true` if `ip` belongs to this CIDR block.
    fn contains(ip: Ipv4Addr): bool {
        return _.addr_val.containsInCidr(_.prefix_len_val, ip);
    }

    /// Returns `true` if `other` is completely contained within this CIDR block.
    fn containsNet(other: Ipv4Net): bool {
        return _.prefix_len_val <= other.prefix_len_val && _.contains(other.network());
    }

    /// Returns `true` if the two CIDR blocks share at least one address.
    fn overlaps(other: Ipv4Net): bool {
        return _.contains(other.network()) || other.contains(_.network());
    }

    /// Returns the immediate supernet (prefix_len - 1), or `null` if already `/0`.
    fn supernet(): Ipv4Net? {
        if (_.prefix_len_val == 0) return null;
        const new_len = _.prefix_len_val - 1;
        return Ipv4Net { addr_val: _.addr_val.networkAddr(new_len), prefix_len_val: new_len };
    }

    /// Splits this CIDR block into two equal halves at `prefix_len + 1`.
    fn splitHalves(): ([2]Ipv4Net)? {
        if (_.prefix_len_val >= 32) return null;
        const new_len = _.prefix_len_val + 1;
        const base = _.network().toBits();
        const shift: u5 = @intCast(32 - new_len);
        const half_bit: u32 = @as(u32, 1) << shift;
        const out: [2]Ipv4Net = [
            Ipv4Net { addr_val: Ipv4Addr.fromBits(base), prefix_len_val: new_len },
            Ipv4Net { addr_val: Ipv4Addr.fromBits(base | half_bit), prefix_len_val: new_len },
        ];
        return out;
    }

    /// Returns `true` if two networks are adjacent siblings that can merge into a supernet.
    fn canAggregateWith(other: Ipv4Net): bool {
        if (_.prefix_len_val != other.prefix_len_val || _.prefix_len_val == 0) return false;
        const a = _.network().toBits();
        const b = other.network().toBits();
        const shift: u5 = @intCast(32 - _.prefix_len_val);
        const bit: u32 = @as(u32, 1) << shift;
        return (a ^ b) == bit;
    }

    /// Merges two adjacent sibling networks into their common supernet.
    fn aggregateWith(other: Ipv4Net): Ipv4Net? {
        if (!_.canAggregateWith(other)) return null;
        return _.supernet();
    }

    /// Returns an iterator over all usable host addresses in this network.
    fn hosts(): Ipv4HostIter {
        return Ipv4HostIter.init(_.firstHost().toBits(), _.lastHost().toBits());
    }

    fn cmp(other: Ipv4Net): i32 {
        const c = _.network().cmp(other.network());
        if (c != 0) return c;
        if (_.prefix_len_val < other.prefix_len_val) return -1;
        if (_.prefix_len_val > other.prefix_len_val) return 1;
        return 0;
    }

    fn eql(other: Ipv4Net): bool {
        return _.addr_val.eql(other.addr_val) && _.prefix_len_val == other.prefix_len_val;
    }

    fn format(buf: []u8): []const u8 {
        let ip_buf: [16]u8 = undefined;
        const ip_str = _.addr_val.format(&ip_buf);
        return std.fmt.bufPrint(buf, "{s}/{d}", .{ip_str, _.prefix_len_val}) catch "";
    }
}

/// Iterator over a contiguous inclusive range of IPv4 addresses.
pub struct Ipv4HostIter {
    cur: u64,
    end: u64,

    static fn init(start_bits: u32, end_bits: u32): Ipv4HostIter {
        return Ipv4HostIter { cur: @as(u64, start_bits), end: @as(u64, end_bits) };
    }

    fn next(*_): Ipv4Addr? {
        if (_.cur > _.end) return null;
        const addr = Ipv4Addr.fromBits(@intCast(_.cur));
        _.cur += 1;
        return addr;
    }

    fn remaining(): u64 {
        if (_.cur > _.end) return 0;
        return _.end - _.cur + 1;
    }
}

/// An IPv6 CIDR network (`addr/prefix_len`).
pub struct Ipv6Net {
    addr_val: Ipv6Addr,
    prefix_len_val: u8,

    /// Creates a new IPv6 CIDR network, validating `prefix_len <= 128`.
    static fn init(ip_addr: Ipv6Addr, prefix_len: u8): Ipv6Net ! PrefixLenError {
        if (prefix_len > 128) return error.PrefixTooLong;
        return Ipv6Net { addr_val: ip_addr, prefix_len_val: prefix_len };
    }

    /// Creates a new IPv6 CIDR network with host bits truncated to zero.
    static fn initTrunc(ip_addr: Ipv6Addr, prefix_len: u8): Ipv6Net ! PrefixLenError {
        if (prefix_len > 128) return error.PrefixTooLong;
        return Ipv6Net { addr_val: ip_addr.networkAddr(prefix_len), prefix_len_val: prefix_len };
    }

    /// Creates a `/128` host network for a single IPv6 address.
    static fn fromAddr(ip_addr: Ipv6Addr): Ipv6Net {
        return Ipv6Net { addr_val: ip_addr, prefix_len_val: 128 };
    }

    /// Parses an IPv6 CIDR string such as `"2001:db8::/32"`.
    static fn parse(input: []const u8): Ipv6Net ! PrefixLenError {
        const slash = std.mem.indexOfScalar(u8, input, '/') orelse return error.InvalidCidrSyntax;
        const ip = parseIpv6Addr(input[0..slash]) catch return error.InvalidCidrSyntax;
        const plen = try parsePrefixU8(input[slash + 1 ..], 128);
        return Ipv6Net { addr_val: ip, prefix_len_val: plen };
    }

    fn addr(): Ipv6Addr {
        return _.addr_val;
    }

    fn prefixLen(): u8 {
        return _.prefix_len_val;
    }

    fn maxPrefixLen(): u8 {
        return 128;
    }

    /// Returns a copy with all host bits zeroed.
    fn trunc(): Ipv6Net {
        return Ipv6Net { addr_val: _.network(), prefix_len_val: _.prefix_len_val };
    }

    /// Returns the network address (first address in the CIDR block).
    fn network(): Ipv6Addr {
        return _.addr_val.networkAddr(_.prefix_len_val);
    }

    /// Returns the subnet mask for this IPv6 prefix.
    fn netmask(): Ipv6Addr {
        if (_.prefix_len_val == 0) return Ipv6Addr.unspecified();
        if (_.prefix_len_val >= 128) return Ipv6Addr.fromBits(~@as(u128, 0));
        const shift: u7 = @intCast(128 - _.prefix_len_val);
        return Ipv6Addr.fromBits((~@as(u128, 0)) << shift);
    }

    /// Returns the inverse host mask for this IPv6 prefix.
    fn hostmask(): Ipv6Addr {
        return _.netmask().bitNot();
    }

    /// Returns the last address in this IPv6 CIDR block.
    fn lastAddr(): Ipv6Addr {
        return _.network().bitOr(_.hostmask());
    }

    /// Returns `true` if `ip` belongs to this IPv6 CIDR block.
    fn contains(ip: Ipv6Addr): bool {
        return _.addr_val.containsInCidr(_.prefix_len_val, ip);
    }

    /// Returns `true` if `other` is completely contained within this CIDR block.
    fn containsNet(other: Ipv6Net): bool {
        return _.prefix_len_val <= other.prefix_len_val && _.contains(other.network());
    }

    /// Returns `true` if the two IPv6 CIDR blocks overlap.
    fn overlaps(other: Ipv6Net): bool {
        return _.contains(other.network()) || other.contains(_.network());
    }

    /// Returns the immediate supernet (prefix_len - 1), or `null` if already `/0`.
    fn supernet(): Ipv6Net? {
        if (_.prefix_len_val == 0) return null;
        const new_len = _.prefix_len_val - 1;
        return Ipv6Net { addr_val: _.addr_val.networkAddr(new_len), prefix_len_val: new_len };
    }

    /// Splits this IPv6 CIDR block into two equal halves at `prefix_len + 1`.
    fn splitHalves(): ([2]Ipv6Net)? {
        if (_.prefix_len_val >= 128) return null;
        const new_len = _.prefix_len_val + 1;
        const base = _.network().toBits();
        const shift: u7 = @intCast(128 - new_len);
        const half_bit: u128 = @as(u128, 1) << shift;
        const out: [2]Ipv6Net = [
            Ipv6Net { addr_val: Ipv6Addr.fromBits(base), prefix_len_val: new_len },
            Ipv6Net { addr_val: Ipv6Addr.fromBits(base | half_bit), prefix_len_val: new_len },
        ];
        return out;
    }

    fn cmp(other: Ipv6Net): i32 {
        const c = _.network().cmp(other.network());
        if (c != 0) return c;
        if (_.prefix_len_val < other.prefix_len_val) return -1;
        if (_.prefix_len_val > other.prefix_len_val) return 1;
        return 0;
    }

    fn eql(other: Ipv6Net): bool {
        return _.addr_val.eql(other.addr_val) && _.prefix_len_val == other.prefix_len_val;
    }

    fn format(buf: []u8): []const u8 {
        let ip_buf: [48]u8 = undefined;
        const ip_str = _.addr_val.format(&ip_buf);
        return std.fmt.bufPrint(buf, "{s}/{d}", .{ip_str, _.prefix_len_val}) catch "";
    }
}

/// Unified IP CIDR network enum (`V4` or `V6`).
pub enum IpNet {
    V4: Ipv4Net,
    V6: Ipv6Net,

    static fn parse(input: []const u8): IpNet ! PrefixLenError {
        if (v4 := Ipv4Net.parse(input) catch null) {
            return IpNet { V4: v4 };
        }
        if (v6 := Ipv6Net.parse(input) catch null) {
            return IpNet { V6: v6 };
        }
        return error.InvalidCidrSyntax;
    }

    fn prefixLen(): u8 {
        return switch (_) {
            IpNet.V4 => |v4| v4.prefixLen(),
            IpNet.V6 => |v6| v6.prefixLen(),
        };
    }

    fn contains(ip: IpAddr): bool {
        return switch (_) {
            IpNet.V4 => |net4| switch (ip) {
                IpAddr.V4 => |a4| net4.contains(a4),
                IpAddr.V6 => false,
            },
            IpNet.V6 => |net6| switch (ip) {
                IpAddr.V4 => false,
                IpAddr.V6 => |a6| net6.contains(a6),
            },
        };
    }

    fn format(buf: []u8): []const u8 {
        return switch (_) {
            IpNet.V4 => |v4| v4.format(buf),
            IpNet.V6 => |v6| v6.format(buf),
        };
    }
}
