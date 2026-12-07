// Shared-network host pairs: Ipv4InetPair, Ipv6InetPair, IpInetPair
// Mirrors crates.io/cidr@0.3.2 src/inet_pair/direct.rs and src/inet_pair/combined.rs
const std = @import("std");
import {
    Family,
    Ipv4Addr,
    Ipv6Addr,
    IpAddr,
    v4NetworkAddress,
    v6NetworkAddress,
} from "./address.cp";
import { CidrError } from "./errors.cp";
import { Ipv4Cidr } from "./cidr_v4.cp";
import { Ipv6Cidr } from "./cidr_v6.cp";
import { IpCidr } from "./cidr_combined.cp";
import { Ipv4Inet, Ipv6Inet, IpInet } from "./inet.cp";

/// Pair of IPv4 addresses guaranteed to belong to the same `/network_length` network.
pub struct Ipv4InetPair {
    first_addr: Ipv4Addr,
    second_addr: Ipv4Addr,
    network_length: u8,

    /// Construct from two `Ipv4Addr`s and a shared `network_length`.
    pub static fn new(first_in: Ipv4Addr, second_in: Ipv4Addr, len: u8) -> CidrError!Ipv4InetPair {
        if (len > 32) return CidrError.NetworkLengthTooLong;
        if (!v4NetworkAddress(first_in, len).eql(v4NetworkAddress(second_in, len))) {
            return CidrError.NotInSharedNetwork;
        }
        return Ipv4InetPair {
            first_addr: first_in,
            second_addr: second_in,
            network_length: len,
        };
    }

    /// Construct from two `Ipv4Inet`s (must have identical prefix length and shared network).
    pub static fn fromInets(first_in: Ipv4Inet, second_in: Ipv4Inet) -> CidrError!Ipv4InetPair {
        if (first_in.networkLength() != second_in.networkLength()) {
            return CidrError.NotInSharedNetwork;
        }
        return Ipv4InetPair.new(first_in.address(), second_in.address(), first_in.networkLength());
    }

    /// Construct from two `Ipv4Addr`s using the longest common prefix as their shared network.
    pub static fn newFromAddresses(first_in: Ipv4Addr, second_in: Ipv4Addr) -> Ipv4InetPair {
        const diff = first_in.toBits() ^ second_in.toBits();
        const common_prefix: u8 = @intCast(@clz(diff));
        return Ipv4InetPair {
            first_addr: first_in,
            second_addr: second_in,
            network_length: common_prefix,
        };
    }

    pub fn family() -> Family {
        return Family.Ipv4;
    }

    pub fn first() -> Ipv4Inet {
        return Ipv4Inet {
            addr: _.first_addr,
            network_length: _.network_length,
        };
    }

    pub fn second() -> Ipv4Inet {
        return Ipv4Inet {
            addr: _.second_addr,
            network_length: _.network_length,
        };
    }

    pub fn firstAddress() -> Ipv4Addr {
        return _.first_addr;
    }

    pub fn secondAddress() -> Ipv4Addr {
        return _.second_addr;
    }

    pub fn networkLength() -> u8 {
        return _.network_length;
    }

    pub fn network() -> Ipv4Cidr {
        return Ipv4Cidr.newUnchecked(v4NetworkAddress(_.first_addr, _.network_length), _.network_length);
    }

    pub fn contains(addr: Ipv4Addr) -> bool {
        return _.network().contains(addr);
    }

    pub fn eql(other: Ipv4InetPair) -> bool {
        return _.network_length == other.network_length and
            _.first_addr.eql(other.first_addr) and
            _.second_addr.eql(other.second_addr);
    }

    pub fn order(other: Ipv4InetPair) -> std.math.Order {
        const o1 = _.first_addr.order(other.first_addr);
        if (o1 != .eq) return o1;
        const o2 = _.second_addr.order(other.second_addr);
        if (o2 != .eq) return o2;
        return std.math.order(_.network_length, other.network_length);
    }
}

/// Pair of IPv6 addresses guaranteed to belong to the same `/network_length` network.
pub struct Ipv6InetPair {
    first_addr: Ipv6Addr,
    second_addr: Ipv6Addr,
    network_length: u8,

    pub static fn new(first_in: Ipv6Addr, second_in: Ipv6Addr, len: u8) -> CidrError!Ipv6InetPair {
        if (len > 128) return CidrError.NetworkLengthTooLong;
        if (!v6NetworkAddress(first_in, len).eql(v6NetworkAddress(second_in, len))) {
            return CidrError.NotInSharedNetwork;
        }
        return Ipv6InetPair {
            first_addr: first_in,
            second_addr: second_in,
            network_length: len,
        };
    }

    pub static fn fromInets(first_in: Ipv6Inet, second_in: Ipv6Inet) -> CidrError!Ipv6InetPair {
        if (first_in.networkLength() != second_in.networkLength()) {
            return CidrError.NotInSharedNetwork;
        }
        return Ipv6InetPair.new(first_in.address(), second_in.address(), first_in.networkLength());
    }

    /// Construct from two `Ipv6Addr`s using their longest common prefix.
    pub static fn newFromAddresses(first_in: Ipv6Addr, second_in: Ipv6Addr) -> Ipv6InetPair {
        const diff = first_in.toBits() ^ second_in.toBits();
        const common_prefix: u8 = @intCast(@clz(diff));
        return Ipv6InetPair {
            first_addr: first_in,
            second_addr: second_in,
            network_length: common_prefix,
        };
    }

    pub fn family() -> Family {
        return Family.Ipv6;
    }

    pub fn first() -> Ipv6Inet {
        return Ipv6Inet {
            addr: _.first_addr,
            network_length: _.network_length,
        };
    }

    pub fn second() -> Ipv6Inet {
        return Ipv6Inet {
            addr: _.second_addr,
            network_length: _.network_length,
        };
    }

    pub fn firstAddress() -> Ipv6Addr {
        return _.first_addr;
    }

    pub fn secondAddress() -> Ipv6Addr {
        return _.second_addr;
    }

    pub fn networkLength() -> u8 {
        return _.network_length;
    }

    pub fn network() -> Ipv6Cidr {
        return Ipv6Cidr.newUnchecked(v6NetworkAddress(_.first_addr, _.network_length), _.network_length);
    }

    pub fn contains(addr: Ipv6Addr) -> bool {
        return _.network().contains(addr);
    }

    pub fn eql(other: Ipv6InetPair) -> bool {
        return _.network_length == other.network_length and
            _.first_addr.eql(other.first_addr) and
            _.second_addr.eql(other.second_addr);
    }

    pub fn order(other: Ipv6InetPair) -> std.math.Order {
        const o1 = _.first_addr.order(other.first_addr);
        if (o1 != .eq) return o1;
        const o2 = _.second_addr.order(other.second_addr);
        if (o2 != .eq) return o2;
        return std.math.order(_.network_length, other.network_length);
    }
}

/// Combined IPv4/IPv6 shared-network pair (mirrors `IpInetPair`).
pub const IpInetPair = union(enum) {
    V4: Ipv4InetPair,
    V6: Ipv6InetPair,

    pub static fn new(first_in: IpAddr, second_in: IpAddr, len: u8) -> CidrError!IpInetPair {
        return switch (first_in) {
            .V4 => |a| switch (second_in) {
                .V4 => |b| IpInetPair { .V4 = try Ipv4InetPair.new(a, b, len) },
                .V6 => CidrError.FamilyMismatch,
            },
            .V6 => |a| switch (second_in) {
                .V4 => CidrError.FamilyMismatch,
                .V6 => |b| IpInetPair { .V6 = try Ipv6InetPair.new(a, b, len) },
            },
        };
    }

    pub static fn newFromAddresses(first_in: IpAddr, second_in: IpAddr) -> CidrError!IpInetPair {
        return switch (first_in) {
            .V4 => |a| switch (second_in) {
                .V4 => |b| IpInetPair { .V4 = Ipv4InetPair.newFromAddresses(a, b) },
                .V6 => CidrError.FamilyMismatch,
            },
            .V6 => |a| switch (second_in) {
                .V4 => CidrError.FamilyMismatch,
                .V6 => |b| IpInetPair { .V6 = Ipv6InetPair.newFromAddresses(a, b) },
            },
        };
    }

    pub fn family() -> Family {
        return switch (_.*) {
            .V4 => Family.Ipv4,
            .V6 => Family.Ipv6,
        };
    }

    pub fn first() -> IpInet {
        return switch (_.*) {
            .V4 => |p| IpInet { .V4 = p.first() },
            .V6 => |p| IpInet { .V6 = p.first() },
        };
    }

    pub fn second() -> IpInet {
        return switch (_.*) {
            .V4 => |p| IpInet { .V4 = p.second() },
            .V6 => |p| IpInet { .V6 = p.second() },
        };
    }

    pub fn network() -> IpCidr {
        return switch (_.*) {
            .V4 => |p| IpCidr { .V4 = p.network() },
            .V6 => |p| IpCidr { .V6 = p.network() },
        };
    }

    pub fn networkLength() -> u8 {
        return switch (_.*) {
            .V4 => |p| p.networkLength(),
            .V6 => |p| p.networkLength(),
        };
    }

    pub fn contains(addr: IpAddr) -> bool {
        return _.network().contains(addr);
    }

    pub fn eql(other: IpInetPair) -> bool {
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
};
