// packages/no-std-net/src/range.cp
// Inclusive IPv4 and IPv6 address ranges with containment, intersection, and iteration

import { Ipv4Addr } from "./ipv4.cp";
import { Ipv6Addr } from "./ipv6.cp";
import { Ipv4Net, Ipv6Net } from "./cidr.cp";
const std = @import("std");

/// An inclusive range of IPv4 addresses `[start, end]`.
pub struct Ipv4AddrRange {
    start_val: Ipv4Addr,
    end_val: Ipv4Addr,

    /// Creates a new inclusive IPv4 address range, normalizing if `start > end`.
    static fn init(a: Ipv4Addr, b: Ipv4Addr): Ipv4AddrRange {
        if (a.cmp(b) <= 0) {
            return Ipv4AddrRange { start_val: a, end_val: b };
        }
        return Ipv4AddrRange { start_val: b, end_val: a };
    }

    /// Creates a range covering all addresses in an `Ipv4Net` CIDR block.
    static fn fromNet(net: Ipv4Net): Ipv4AddrRange {
        return Ipv4AddrRange { start_val: net.network(), end_val: net.broadcast() };
    }

    fn start(): Ipv4Addr {
        return _.start_val;
    }

    fn end(): Ipv4Addr {
        return _.end_val;
    }

    /// Returns the number of IPv4 addresses in this range (inclusive).
    fn count(): u64 {
        return @as(u64, _.end_val.toBits()) - @as(u64, _.start_val.toBits()) + 1;
    }

    /// Returns `true` if `ip` falls within `[start, end]`.
    fn contains(ip: Ipv4Addr): bool {
        const b = ip.toBits();
        return b >= _.start_val.toBits() && b <= _.end_val.toBits();
    }

    /// Returns `true` if `other` is completely contained within this range.
    fn containsRange(other: Ipv4AddrRange): bool {
        return other.start_val.toBits() >= _.start_val.toBits()
            && other.end_val.toBits() <= _.end_val.toBits();
    }

    /// Returns `true` if two ranges overlap.
    fn overlaps(other: Ipv4AddrRange): bool {
        return _.start_val.toBits() <= other.end_val.toBits()
            && other.start_val.toBits() <= _.end_val.toBits();
    }

    /// Returns the intersection of two ranges, or `null` if disjoint.
    fn intersect(other: Ipv4AddrRange): Ipv4AddrRange? {
        const lo = @max(_.start_val.toBits(), other.start_val.toBits());
        const hi = @min(_.end_val.toBits(), other.end_val.toBits());
        if (lo > hi) return null;
        return Ipv4AddrRange {
            start_val: Ipv4Addr.fromBits(lo),
            end_val: Ipv4Addr.fromBits(hi),
        };
    }

    /// Returns the smallest bounding range enclosing both ranges.
    fn boundingUnion(other: Ipv4AddrRange): Ipv4AddrRange {
        return Ipv4AddrRange {
            start_val: Ipv4Addr.fromBits(@min(_.start_val.toBits(), other.start_val.toBits())),
            end_val: Ipv4Addr.fromBits(@max(_.end_val.toBits(), other.end_val.toBits())),
        };
    }

    fn eql(other: Ipv4AddrRange): bool {
        return _.start_val.eql(other.start_val) && _.end_val.eql(other.end_val);
    }

    fn format(buf: []u8): []const u8 {
        let sbuf: [16]u8 = undefined;
        let ebuf: [16]u8 = undefined;
        return std.fmt.bufPrint(buf, "{s}-{s}", .{_.start_val.format(&sbuf), _.end_val.format(&ebuf)}) catch "";
    }
}

/// An inclusive range of IPv6 addresses `[start, end]`.
pub struct Ipv6AddrRange {
    start_val: Ipv6Addr,
    end_val: Ipv6Addr,

    /// Creates a new inclusive IPv6 address range, normalizing if `start > end`.
    static fn init(a: Ipv6Addr, b: Ipv6Addr): Ipv6AddrRange {
        if (a.cmp(b) <= 0) {
            return Ipv6AddrRange { start_val: a, end_val: b };
        }
        return Ipv6AddrRange { start_val: b, end_val: a };
    }

    /// Creates a range covering all addresses in an `Ipv6Net` CIDR block.
    static fn fromNet(net: Ipv6Net): Ipv6AddrRange {
        return Ipv6AddrRange { start_val: net.network(), end_val: net.lastAddr() };
    }

    fn start(): Ipv6Addr {
        return _.start_val;
    }

    fn end(): Ipv6Addr {
        return _.end_val;
    }

    /// Returns `true` if `ip` falls within `[start, end]`.
    fn contains(ip: Ipv6Addr): bool {
        const b = ip.toBits();
        return b >= _.start_val.toBits() && b <= _.end_val.toBits();
    }

    /// Returns `true` if `other` is completely contained within this range.
    fn containsRange(other: Ipv6AddrRange): bool {
        return other.start_val.toBits() >= _.start_val.toBits()
            && other.end_val.toBits() <= _.end_val.toBits();
    }

    /// Returns `true` if two IPv6 ranges overlap.
    fn overlaps(other: Ipv6AddrRange): bool {
        return _.start_val.toBits() <= other.end_val.toBits()
            && other.start_val.toBits() <= _.end_val.toBits();
    }

    /// Returns the intersection of two IPv6 ranges, or `null` if disjoint.
    fn intersect(other: Ipv6AddrRange): Ipv6AddrRange? {
        const lo = @max(_.start_val.toBits(), other.start_val.toBits());
        const hi = @min(_.end_val.toBits(), other.end_val.toBits());
        if (lo > hi) return null;
        return Ipv6AddrRange {
            start_val: Ipv6Addr.fromBits(lo),
            end_val: Ipv6Addr.fromBits(hi),
        };
    }

    /// Returns the smallest bounding range enclosing both IPv6 ranges.
    fn boundingUnion(other: Ipv6AddrRange): Ipv6AddrRange {
        return Ipv6AddrRange {
            start_val: Ipv6Addr.fromBits(@min(_.start_val.toBits(), other.start_val.toBits())),
            end_val: Ipv6Addr.fromBits(@max(_.end_val.toBits(), other.end_val.toBits())),
        };
    }

    fn eql(other: Ipv6AddrRange): bool {
        return _.start_val.eql(other.start_val) && _.end_val.eql(other.end_val);
    }

    fn format(buf: []u8): []const u8 {
        let sbuf: [48]u8 = undefined;
        let ebuf: [48]u8 = undefined;
        return std.fmt.bufPrint(buf, "{s}-{s}", .{_.start_val.format(&sbuf), _.end_val.format(&ebuf)}) catch "";
    }
}
