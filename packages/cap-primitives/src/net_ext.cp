// Extended capability network primitives: CIDR subnet algebra, port policy sets,
// PoolBinder / PoolConnecter capability attenuators, and IPv4/IPv6 formatting & classification.
const std = @import("std");
import { AmbientAuthority } from "./ambient_authority.cp";
import { CapIoError } from "./errors.cp";
import { IpAddr, IpNet, Ipv4Addr, Ipv4Net, Ipv6Addr, Ipv6Net, Pool, SocketAddr } from "./net.cp";

/// Well-known IPv4 CIDR ranges (RFC 1918, RFC 5737, loopback, link-local, CGNAT).
pub const WellKnownNets = struct {
    pub static fn loopbackV4(): Ipv4Net {
        return .{ .addr = Ipv4Addr.init(127, 0, 0, 0), .prefix_len = 8 };
    }

    pub static fn private10(): Ipv4Net {
        return .{ .addr = Ipv4Addr.init(10, 0, 0, 0), .prefix_len = 8 };
    }

    pub static fn private172(): Ipv4Net {
        return .{ .addr = Ipv4Addr.init(172, 16, 0, 0), .prefix_len = 12 };
    }

    pub static fn private192(): Ipv4Net {
        return .{ .addr = Ipv4Addr.init(192, 168, 0, 0), .prefix_len = 16 };
    }

    pub static fn linkLocalV4(): Ipv4Net {
        return .{ .addr = Ipv4Addr.init(169, 254, 0, 0), .prefix_len = 16 };
    }

    pub static fn cgnatV4(): Ipv4Net {
        return .{ .addr = Ipv4Addr.init(100, 64, 0, 0), .prefix_len = 10 };
    }

    pub static fn documentationV4(): Ipv4Net {
        return .{ .addr = Ipv4Addr.init(192, 0, 2, 0), .prefix_len = 24 };
    }

    pub static fn allV4(): Ipv4Net {
        return .{ .addr = Ipv4Addr.init(0, 0, 0, 0), .prefix_len = 0 };
    }

    pub static fn loopbackV6(): Ipv6Net {
        return .{ .addr = Ipv6Addr.localhost(), .prefix_len = 128 };
    }

    pub static fn allV6(): Ipv6Net {
        return .{ .addr = Ipv6Addr.unspecified(), .prefix_len = 0 };
    }
};

/// Check whether IPv4 subnet `a` completely contains IPv4 subnet `b` (`b ⊆ a`).
pub fn ipv4NetContainsSubnet(a: Ipv4Net, b: Ipv4Net): bool {
    if (a.prefix_len > b.prefix_len) {
        return false;
    }
    return a.contains(b.network());
}

/// Check whether two IPv4 subnets overlap.
pub fn ipv4NetOverlaps(a: Ipv4Net, b: Ipv4Net): bool {
    return ipv4NetContainsSubnet(a, b) || ipv4NetContainsSubnet(b, a);
}

/// Return the supernet of `net` with prefix length reduced by 1, or null if `/0`.
pub fn ipv4Supernet(net: Ipv4Net): Ipv4Net? {
    if (net.prefix_len == 0) {
        return null;
    }
    const new_prefix = net.prefix_len - 1;
    let out = Ipv4Net{ .addr = net.addr, .prefix_len = new_prefix };
    out.addr = out.network();
    return out;
}

/// Split an IPv4 subnet into its two half-size child subnets (`/p+1`), or null if `/32`.
pub struct Ipv4SubnetPair {
    lower: Ipv4Net;
    upper: Ipv4Net;
}

pub fn ipv4SplitSubnets(net: Ipv4Net): Ipv4SubnetPair? {
    if (net.prefix_len >= 32) {
        return null;
    }
    const next_prefix = net.prefix_len + 1;
    const base = net.network().toBits();
    const shift: u5 = @intCast(32 - next_prefix);
    const bit: u32 = @as(u32, 1) << shift;
    return .{
        .lower = .{ .addr = Ipv4Addr.fromBits(base), .prefix_len = next_prefix },
        .upper = .{ .addr = Ipv4Addr.fromBits(base | bit), .prefix_len = next_prefix },
    };
}

/// Return the total number of addresses in an IPv4 CIDR block (`2^(32 - prefix_len)`).
pub fn ipv4HostCapacity(net: Ipv4Net): u64 {
    const shift: u6 = @intCast(32 - net.prefix_len);
    return @as(u64, 1) << shift;
}

/// Format an `Ipv4Addr` as dotted decimal (e.g. `"127.0.0.1"`).
pub fn formatIpv4Alloc(allocator: std.mem.Allocator, addr: Ipv4Addr): ([]u8)! {
    return std.fmt.allocPrint(allocator, "{d}.{d}.{d}.{d}", .{
        addr.octets[0],
        addr.octets[1],
        addr.octets[2],
        addr.octets[3],
    });
}

/// Format an `Ipv4Net` as CIDR notation (e.g. `"10.0.0.0/8"`).
pub fn formatIpv4NetAlloc(allocator: std.mem.Allocator, net: Ipv4Net): ([]u8)! {
    const ip_str = try formatIpv4Alloc(allocator, net.addr);
    defer { unsafe { allocator.free(ip_str); } }
    return std.fmt.allocPrint(allocator, "{s}/{d}", .{ ip_str, net.prefix_len });
}

/// Format a `SocketAddr` (IPv4 or IPv6) as `ip:port` or `[ipv6]:port`.
pub fn formatSocketAddrAlloc(allocator: std.mem.Allocator, addr: SocketAddr): ([]u8)! {
    switch (addr.ip) {
        .v4 => |v4| {
            const s = try formatIpv4Alloc(allocator, v4);
            defer { unsafe { allocator.free(s); } }
            return std.fmt.allocPrint(allocator, "{s}:{d}", .{ s, addr.port });
        },
        .v6 => |v6| {
            return std.fmt.allocPrint(
                allocator,
                "[{x:0>2}{x:0>2}:{x:0>2}{x:0>2}:{x:0>2}{x:0>2}:{x:0>2}{x:0>2}:{x:0>2}{x:0>2}:{x:0>2}{x:0>2}:{x:0>2}{x:0>2}:{x:0>2}{x:0>2}]:{d}",
                .{
                    v6.octets[0],  v6.octets[1],  v6.octets[2],  v6.octets[3],
                    v6.octets[4],  v6.octets[5],  v6.octets[6],  v6.octets[7],
                    v6.octets[8],  v6.octets[9],  v6.octets[10], v6.octets[11],
                    v6.octets[12], v6.octets[13], v6.octets[14], v6.octets[15],
                    addr.port,
                },
            );
        },
    }
}

/// Parse an IPv4 `host:port` socket address string (e.g. `"127.0.0.1:8080"`).
pub fn parseSocketAddrV4(text: []const u8): SocketAddr! {
    const colon = std.mem.lastIndexOfScalar(u8, text, ':') orelse return CapIoError.InvalidInput;
    const ip = try Ipv4Addr.parse(text[0..colon]);
    const port = std.fmt.parseInt(u16, text[colon + 1..], 10) catch {
        return CapIoError.InvalidInput;
    };
    return SocketAddr.init(.{ .v4 = ip }, port);
}

/// Protocol restriction for attenuated network capabilities.
pub const NetProtocol = enum(u8) {
    tcp,
    udp,
    any,
};

/// Attenuated capability allowing only outbound connections to addresses authorized by its pool.
pub struct PoolConnecter {
    pool: Pool;
    protocol: NetProtocol = .any;

    pub static fn fromPool(allocator: std.mem.Allocator, pool: *const Pool, protocol: NetProtocol): PoolConnecter! {
        return .{
            .pool = try pool.clone(allocator),
            .protocol = protocol,
        };
    }

    pub fn deinit(*_) {
        _.pool.deinit();
    }

    pub fn checkConnect(addr: SocketAddr, proto: NetProtocol): void! {
        if (_.protocol != .any && _.protocol != proto) {
            return CapIoError.PermissionDenied;
        }
        return _.pool.checkAddr(addr);
    }

    pub fn canConnect(addr: SocketAddr, proto: NetProtocol): bool {
        if (_.protocol != .any && _.protocol != proto) {
            return false;
        }
        return _.pool.allows(addr);
    }
}

/// Attenuated capability allowing only local socket binds on addresses authorized by its pool.
pub struct PoolBinder {
    pool: Pool;
    protocol: NetProtocol = .any;
    allow_ephemeral_port: bool = true;

    pub static fn fromPool(allocator: std.mem.Allocator, pool: *const Pool, protocol: NetProtocol): PoolBinder! {
        return .{
            .pool = try pool.clone(allocator),
            .protocol = protocol,
            .allow_ephemeral_port = true,
        };
    }

    pub fn deinit(*_) {
        _.pool.deinit();
    }

    pub fn setAllowEphemeralPort(*_, allow: bool) {
        _.allow_ephemeral_port = allow;
    }

    pub fn checkBind(addr: SocketAddr, proto: NetProtocol): void! {
        if (_.protocol != .any && _.protocol != proto) {
            return CapIoError.PermissionDenied;
        }
        if (addr.port == 0 && !_.allow_ephemeral_port) {
            return CapIoError.PortDenied;
        }
        return _.pool.checkAddr(addr);
    }
}

/// Convenience builder for constructing capability network pools cleanly.
pub struct PoolBuilder {
    pool: Pool;
    auth: AmbientAuthority;

    pub static fn init(allocator: std.mem.Allocator, auth: AmbientAuthority): PoolBuilder {
        return .{
            .pool = Pool.init(allocator),
            .auth = auth,
        };
    }

    pub fn allowLoopbackAnyPort(*_): void! {
        try _.pool.insertIpNetPortAny(.{ .v4 = WellKnownNets.loopbackV4() }, _.auth);
        try _.pool.insertIpNetPortAny(.{ .v6 = WellKnownNets.loopbackV6() }, _.auth);
    }

    pub fn allowSocketV4(*_, text: []const u8): void! {
        const addr = try parseSocketAddrV4(text);
        try _.pool.insertSocketAddr(addr, _.auth);
    }

    pub fn allowCidrV4PortRange(*_, cidr: []const u8, start_port: u16, end_port: u16?): void! {
        const net = try Ipv4Net.parse(cidr);
        try _.pool.insertIpNetPortRange(.{ .v4 = net }, start_port, end_port, _.auth);
    }

    pub fn build(*_): Pool {
        const out = _.pool;
        _.pool = Pool.init(_.pool.allocator);
        return out;
    }
}
