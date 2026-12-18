// Capability-based network authority pool (mirrors src/net/pool.rs & ipnet).
const std = @import("std");
import { AmbientAuthority } from "./ambient_authority.cp";
import { CapIoError } from "./errors.cp";

/// IPv4 address (4 octets).
pub struct Ipv4Addr {
    octets: [4]u8 = [0, 0, 0, 0];

    pub static fn init(a: u8, b: u8, c: u8, d: u8): Ipv4Addr {
        const octets: [4]u8 = [a, b, c, d];
        return Ipv4Addr{ .octets = octets };
    }

    pub static fn localhost(): Ipv4Addr {
        return Ipv4Addr.init(127, 0, 0, 1);
    }

    pub static fn unspecified(): Ipv4Addr {
        return Ipv4Addr.init(0, 0, 0, 0);
    }

    pub static fn broadcast(): Ipv4Addr {
        return Ipv4Addr.init(255, 255, 255, 255);
    }

    pub static fn fromBits(bits: u32): Ipv4Addr {
        const octets: [4]u8 = [
            @intCast((bits >> 24) & 0xFF),
            @intCast((bits >> 16) & 0xFF),
            @intCast((bits >> 8) & 0xFF),
            @intCast(bits & 0xFF),
        ];
        return Ipv4Addr{ .octets = octets };
    }

    pub fn toBits(): u32 {
        return (@as(u32, _.octets[0]) << 24) |
            (@as(u32, _.octets[1]) << 16) |
            (@as(u32, _.octets[2]) << 8) |
            @as(u32, _.octets[3]);
    }

    pub fn isLoopback(): bool {
        return _.octets[0] == 127;
    }

    pub fn isPrivate(): bool {
        if (_.octets[0] == 10) return true;
        if (_.octets[0] == 172 && _.octets[1] >= 16 && _.octets[1] <= 31) return true;
        if (_.octets[0] == 192 && _.octets[1] == 168) return true;
        return false;
    }

    pub fn isUnspecified(): bool {
        return _.toBits() == 0;
    }

    pub fn isMulticast(): bool {
        return _.octets[0] >= 224 && _.octets[0] <= 239;
    }

    pub fn eql(other: Ipv4Addr): bool {
        return _.toBits() == other.toBits();
    }

    pub static fn parse(text: []const u8): Ipv4Addr! {
        let parts: [4]u8 = [0, 0, 0, 0];
        let part_idx: usize = 0;
        let i: usize = 0;
        let start: usize = 0;
        while (i <= text.len) {
            if (i == text.len || text[i] == '.') {
                if (part_idx >= 4 || i == start) {
                    return CapIoError.InvalidInput;
                }
                const val = std.fmt.parseInt(u8, text[start..i], 10) catch {
                    return CapIoError.InvalidInput;
                };
                parts[part_idx] = val;
                part_idx += 1;
                start = i + 1;
            }
            i += 1;
        }
        if (part_idx != 4) {
            return CapIoError.InvalidInput;
        }
        return .{ .octets = parts };
    }
}

/// IPv6 address (16 octets / 8 16-bit segments).
pub struct Ipv6Addr {
    octets: [16]u8 = [0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0];

    pub static fn fromSegments(a: u16, b: u16, c: u16, d: u16, e: u16, f: u16, g: u16, h: u16): Ipv6Addr {
        const segs: [8]u16 = [a, b, c, d, e, f, g, h];
        let out: [16]u8 = [0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0];
        let i: usize = 0;
        while (i < 8) {
            out[i * 2] = @intCast((segs[i] >> 8) & 0xFF);
            out[i * 2 + 1] = @intCast(segs[i] & 0xFF);
            i += 1;
        }
        return .{ .octets = out };
    }

    pub static fn localhost(): Ipv6Addr {
        return Ipv6Addr.fromSegments(0, 0, 0, 0, 0, 0, 0, 1);
    }

    pub static fn unspecified(): Ipv6Addr {
        return .{};
    }

    pub fn toBits(): u128 {
        let acc: u128 = 0;
        let i: usize = 0;
        while (i < 16) {
            acc = (acc << 8) | @as(u128, _.octets[i]);
            i += 1;
        }
        return acc;
    }

    pub static fn fromBits(bits: u128): Ipv6Addr {
        let out: [16]u8 = [0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0];
        let i: usize = 0;
        while (i < 16) {
            const shift: u7 = @intCast((15 - i) * 8);
            out[i] = @intCast((bits >> shift) & 0xFF);
            i += 1;
        }
        return .{ .octets = out };
    }

    pub fn isLoopback(): bool {
        return _.toBits() == 1;
    }

    pub fn isUnspecified(): bool {
        return _.toBits() == 0;
    }

    pub fn isMulticast(): bool {
        return _.octets[0] == 0xFF;
    }

    pub fn eql(other: Ipv6Addr): bool {
        return _.toBits() == other.toBits();
    }
}

/// IP address union (IPv4 or IPv6).
pub const IpAddr = union(enum) {
    v4: Ipv4Addr,
    v6: Ipv6Addr,

    pub static fn fromV4(a: u8, b: u8, c: u8, d: u8): IpAddr {
        return .{ .v4 = Ipv4Addr.init(a, b, c, d) };
    }

    pub static fn fromV6(addr: Ipv6Addr): IpAddr {
        return .{ .v6 = addr };
    }

    pub fn isV4(): bool {
        return switch (_) {
            .v4 => true,
            .v6 => false,
        };
    }

    pub fn isV6(): bool {
        return switch (_) {
            .v6 => true,
            .v4 => false,
        };
    }

    pub fn isLoopback(): bool {
        return switch (_) {
            .v4 => |a| a.isLoopback(),
            .v6 => |a| a.isLoopback(),
        };
    }

    pub fn eql(other: IpAddr): bool {
        return switch (_) {
            .v4 => |a| switch (other) {
                .v4 => |b| a.eql(b),
                .v6 => false,
            },
            .v6 => |a| switch (other) {
                .v6 => |b| a.eql(b),
                .v4 => false,
            },
        };
    }
};

/// IPv4 CIDR subnet.
pub struct Ipv4Net {
    addr: Ipv4Addr = Ipv4Addr.unspecified();
    prefix_len: u8 = 32;

    pub static fn init(addr: Ipv4Addr, prefix_len: u8): Ipv4Net! {
        if (prefix_len > 32) {
            return CapIoError.InvalidInput;
        }
        return .{ .addr = addr, .prefix_len = prefix_len };
    }

    pub static fn host(addr: Ipv4Addr): Ipv4Net {
        return .{ .addr = addr, .prefix_len = 32 };
    }

    pub fn netmask(): u32 {
        if (_.prefix_len == 0) return 0;
        if (_.prefix_len >= 32) return 0xFFFF_FFFF;
        const shift: u5 = @intCast(32 - _.prefix_len);
        return (~@as(u32, 0)) << shift;
    }

    pub fn network(): Ipv4Addr {
        return Ipv4Addr.fromBits(_.addr.toBits() & _.netmask());
    }

    pub fn broadcast(): Ipv4Addr {
        return Ipv4Addr.fromBits(_.addr.toBits() | (~_.netmask()));
    }

    pub fn contains(ip: Ipv4Addr): bool {
        const mask = _.netmask();
        return (ip.toBits() & mask) == (_.addr.toBits() & mask);
    }

    pub static fn parse(text: []const u8): Ipv4Net! {
        const slash = std.mem.indexOfScalar(u8, text, '/') orelse return CapIoError.InvalidInput;
        const addr = try Ipv4Addr.parse(text[0..slash]);
        const prefix = std.fmt.parseInt(u8, text[slash + 1..], 10) catch {
            return CapIoError.InvalidInput;
        };
        return Ipv4Net.init(addr, prefix);
    }
}

/// IPv6 CIDR subnet.
pub struct Ipv6Net {
    addr: Ipv6Addr = Ipv6Addr.unspecified();
    prefix_len: u8 = 128;

    pub static fn init(addr: Ipv6Addr, prefix_len: u8): Ipv6Net! {
        if (prefix_len > 128) {
            return CapIoError.InvalidInput;
        }
        return .{ .addr = addr, .prefix_len = prefix_len };
    }

    pub static fn host(addr: Ipv6Addr): Ipv6Net {
        return .{ .addr = addr, .prefix_len = 128 };
    }

    pub fn netmask(): u128 {
        if (_.prefix_len == 0) return 0;
        if (_.prefix_len >= 128) return ~@as(u128, 0);
        const shift: u7 = @intCast(128 - _.prefix_len);
        return (~@as(u128, 0)) << shift;
    }

    pub fn contains(ip: Ipv6Addr): bool {
        const mask = _.netmask();
        return (ip.toBits() & mask) == (_.addr.toBits() & mask);
    }
}

/// IP CIDR subnet union (IPv4 or IPv6).
pub const IpNet = union(enum) {
    v4: Ipv4Net,
    v6: Ipv6Net,

    pub static fn fromIp(ip: IpAddr): IpNet {
        return switch (ip) {
            .v4 => |a| .{ .v4 = Ipv4Net.host(a) },
            .v6 => |a| .{ .v6 = Ipv6Net.host(a) },
        };
    }

    pub fn contains(ip: IpAddr): bool {
        return switch (_) {
            .v4 => |net| switch (ip) {
                .v4 => |a| net.contains(a),
                .v6 => false,
            },
            .v6 => |net| switch (ip) {
                .v6 => |a| net.contains(a),
                .v4 => false,
            },
        };
    }
};

/// Socket address pairing an `IpAddr` and TCP/UDP port.
pub struct SocketAddr {
    ip: IpAddr = IpAddr.fromV4(0, 0, 0, 0);
    port: u16 = 0;

    pub static fn init(ip: IpAddr, port: u16): SocketAddr {
        return .{ .ip = ip, .port = port };
    }

    pub static fn initV4(a: u8, b: u8, c: u8, d: u8, port: u16): SocketAddr {
        return .{ .ip = IpAddr.fromV4(a, b, c, d), .port = port };
    }

    pub static fn initV6(addr: Ipv6Addr, port: u16): SocketAddr {
        return .{ .ip = IpAddr.fromV6(addr), .port = port };
    }

    pub fn ipAddr(): IpAddr {
        return _.ip;
    }

    pub fn portNum(): u16 {
        return _.port;
    }

    pub fn eql(other: SocketAddr): bool {
        return _.port == other.port && _.ip.eql(other.ip);
    }
}

/// Individual grant inside a capability network `Pool`.
pub struct IpGrant {
    net: IpNet;
    ports_start: u16;
    ports_end: u16?;

    pub fn contains(addr: SocketAddr): bool {
        if (!_.net.contains(addr.ip)) {
            return false;
        }
        if (addr.port < _.ports_start) {
            return false;
        }
        if (end := _.ports_end) {
            if (addr.port >= end) {
                return false;
            }
        }
        return true;
    }
}

/// Capability-based network authority pool matching `cap_primitives::net::Pool`.
pub struct Pool {
    allocator: std.mem.Allocator;
    grants: std.ArrayListUnmanaged(IpGrant);

    pub static fn init(allocator: std.mem.Allocator): Pool {
        return .{
            .allocator = allocator,
            .grants = .empty,
        };
    }

    pub fn deinit(*_) {
        _.grants.deinit(_.allocator);
    }

    pub fn clone(allocator: std.mem.Allocator): Pool! {
        let out = Pool.init(allocator);
        try out.grants.appendSlice(allocator, _.grants.items);
        return out;
    }

    pub fn grantCount(): usize {
        return _.grants.items.len;
    }

    pub fn isEmpty(): bool {
        return _.grants.items.len == 0;
    }

    /// Add a specific `SocketAddr` grant.
    pub fn insertSocketAddr(*_, addr: SocketAddr, _auth: AmbientAuthority): void! {
        try _.insertIpNet(IpNet.fromIp(addr.ip), addr.port, _auth);
    }

    /// Add a CIDR subnet accepting a single port.
    pub fn insertIpNet(*_, ip_net: IpNet, port: u16, _auth: AmbientAuthority): void! {
        const end: u16? = if (port == 65535) null else port + 1;
        try _.insertIpNetPortRange(ip_net, port, end, _auth);
    }

    /// Add a CIDR subnet accepting any port.
    pub fn insertIpNetPortAny(*_, ip_net: IpNet, _auth: AmbientAuthority): void! {
        try _.insertIpNetPortRange(ip_net, 0, null, _auth);
    }

    /// Add a CIDR subnet accepting ports in `[ports_start, ports_end)` (or `>= ports_start` if null).
    pub fn insertIpNetPortRange(*_, ip_net: IpNet, ports_start: u16, ports_end: u16?, _auth: AmbientAuthority): void! {
        * = _auth;
        try _.grants.append(_.allocator, .{
            .net = ip_net,
            .ports_start = ports_start,
            .ports_end = ports_end,
        });
    }

    /// Check whether `addr` is permitted by at least one grant in this pool.
    pub fn checkAddr(addr: SocketAddr): void! {
        let i: usize = 0;
        while (i < _.grants.items.len) {
            if (_.grants.items[i].contains(addr)) {
                return;
            }
            i += 1;
        }
        return CapIoError.AddrDenied;
    }

    pub fn allows(addr: SocketAddr): bool {
        let i: usize = 0;
        while (i < _.grants.items.len) {
            if (_.grants.items[i].contains(addr)) {
                return true;
            }
            i += 1;
        }
        return false;
    }

    pub fn clear(*_) {
        _.grants.clearRetainingCapacity();
    }
}
