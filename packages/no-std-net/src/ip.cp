// packages/no-std-net/src/ip.cp
// Unified IpAddr enum (V4 | V6) matching no_std_net::IpAddr

import { Ipv4Addr } from "./ipv4.cp";
import { Ipv6Addr } from "./ipv6.cp";
const std = @import("std");

/// An IP address, either IPv4 or IPv6.
///
/// This enum can contain either an `Ipv4Addr` or an `Ipv6Addr`.
/// It provides unified classification, formatting, ordering, and conversion methods.
pub enum IpAddr {
    /// An IPv4 address.
    V4: Ipv4Addr,
    /// An IPv6 address.
    V6: Ipv6Addr,

    static fn fromV4(a: u8, b: u8, c: u8, d: u8): IpAddr {
        return IpAddr { V4: Ipv4Addr.init(a, b, c, d) };
    }

    static fn fromV6(a: u16, b: u16, c: u16, d: u16, e: u16, f: u16, g: u16, h: u16): IpAddr {
        return IpAddr { V6: Ipv6Addr.init(a, b, c, d, e, f, g, h) };
    }

    /// Returns `true` for the special 'unspecified' address (`0.0.0.0` or `::`).
    fn isUnspecified(): bool {
        return switch (_) {
            IpAddr.V4 => |v4| v4.isUnspecified(),
            IpAddr.V6 => |v6| v6.isUnspecified(),
        };
    }

    /// Returns `true` if this is a loopback address (`127.0.0.0/8` or `::1`).
    fn isLoopback(): bool {
        return switch (_) {
            IpAddr.V4 => |v4| v4.isLoopback(),
            IpAddr.V6 => |v6| v6.isLoopback(),
        };
    }

    /// Returns `true` if the address appears to be globally routable.
    fn isGlobal(): bool {
        return switch (_) {
            IpAddr.V4 => |v4| v4.isGlobal(),
            IpAddr.V6 => |v6| v6.isGlobal(),
        };
    }

    /// Returns `true` if this is a multicast address.
    fn isMulticast(): bool {
        return switch (_) {
            IpAddr.V4 => |v4| v4.isMulticast(),
            IpAddr.V6 => |v6| v6.isMulticast(),
        };
    }

    /// Returns `true` if this address is in a range designated for documentation.
    fn isDocumentation(): bool {
        return switch (_) {
            IpAddr.V4 => |v4| v4.isDocumentation(),
            IpAddr.V6 => |v6| v6.isDocumentation(),
        };
    }

    /// Returns `true` if this address is an IPv4 address, and `false` otherwise.
    fn isIpv4(): bool {
        return switch (_) {
            IpAddr.V4 => true,
            IpAddr.V6 => false,
        };
    }

    /// Returns `true` if this address is an IPv6 address, and `false` otherwise.
    fn isIpv6(): bool {
        return switch (_) {
            IpAddr.V4 => false,
            IpAddr.V6 => true,
        };
    }

    /// Converts IPv4-mapped IPv6 addresses to `IpAddr.V4`, returning all other addresses unchanged.
    fn toCanonical(): IpAddr {
        return switch (_) {
            IpAddr.V4 => _,
            IpAddr.V6 => |v6| blk: {
                if (mapped := v6.toIpv4Mapped()) {
                    break :blk IpAddr { V4: mapped };
                }
                break :blk _;
            },
        };
    }

    /// Total ordering: V4 addresses sort before V6 addresses.
    fn cmp(other: IpAddr): i32 {
        return switch (_) {
            IpAddr.V4 => |a| switch (other) {
                IpAddr.V4 => |b| a.cmp(b),
                IpAddr.V6 => -1,
            },
            IpAddr.V6 => |a| switch (other) {
                IpAddr.V4 => 1,
                IpAddr.V6 => |b| a.cmp(b),
            },
        };
    }

    fn eql(other: IpAddr): bool {
        return _.cmp(other) == 0;
    }

    fn hash(): u64 {
        return switch (_) {
            IpAddr.V4 => |v4| v4.hash() ^ 0x04040404,
            IpAddr.V6 => |v6| v6.hash() ^ 0x06060606,
        };
    }

    fn format(buf: []u8): []const u8 {
        return switch (_) {
            IpAddr.V4 => |v4| v4.format(buf),
            IpAddr.V6 => |v6| v6.format(buf),
        };
    }

    fn toString(alloc: std.mem.Allocator): ![]u8 {
        return switch (_) {
            IpAddr.V4 => |v4| v4.toString(alloc),
            IpAddr.V6 => |v6| v6.toString(alloc),
        };
    }
}
