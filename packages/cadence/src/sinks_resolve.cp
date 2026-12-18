// Network address parsing and resolution helpers (`cadence::sinks::resolve`).
// Supports IPv4 (`127.0.0.1:8125`), IPv6 (`[::1]:8125`), and `"localhost:8125"`
// targets for UDP StatsD sinks.

const std = @import("std");
import { CadenceError } from "./types.cp";

pub const DEFAULT_STATSD_PORT: u16 = 8125;

/// Parsed IPv4 or IPv6 address.
pub const IpAddr = union(enum) {
    v4: [4]u8,
    v6: [16]u8,

    pub static fn localhostV4(): IpAddr {
        const b: [4]u8 = [127, 0, 0, 1];
        return IpAddr{ .v4 = b };
    }

    pub static fn localhostV6(): IpAddr {
        const b: [16]u8 = [0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 1];
        return IpAddr{ .v6 = b };
    }

    pub static fn unspecifiedV4(): IpAddr {
        const b: [4]u8 = [0, 0, 0, 0];
        return IpAddr{ .v4 = b };
    }

    pub fn isLoopback(): bool {
        return switch (_) {
            .v4 => |o| o[0] == 127,
            .v6 => |b| {
                for (i of 0..15) {
                    if (b[i] != 0) return false;
                }
                return b[15] == 1;
            },
        };
    }

    pub fn eql(other: IpAddr): bool {
        return switch (_) {
            .v4 => |a| switch (other) {
                .v4 => |b| std.mem.eql(u8, &a, &b),
                .v6 => false,
            },
            .v6 => |a| switch (other) {
                .v6 => |b| std.mem.eql(u8, &a, &b),
                .v4 => false,
            },
        };
    }

    /// Parses a dotted-quad IPv4 literal (`a.b.c.d`).
    pub static fn parseIpv4(s: []const u8): IpAddr? {
        let octets: [4]u8 = [0, 0, 0, 0];
        let it = std.mem.splitScalar(u8, s, '.');
        let idx: usize = 0;
        while (part := it.next()) {
            if (idx >= 4 || part.len == 0 || part.len > 3) return null;
            const val = std.fmt.parseInt(u8, part, 10) catch return null;
            octets[idx] = val;
            idx += 1;
        }
        if (idx != 4) return null;
        return IpAddr{ .v4 = octets };
    }

    /// Parses an IPv6 literal (supports `::` zero-compression and full 8-group form).
    pub static fn parseIpv6(s: []const u8): IpAddr? {
        if (s.len < 2) return null;
        if (std.mem.eql(u8, s, "::")) {
            const b: [16]u8 = [0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0];
            return IpAddr{ .v6 = b };
        }
        if (std.mem.eql(u8, s, "::1")) {
            return IpAddr.localhostV6();
        }
        let groups: [8]u16 = [0, 0, 0, 0, 0, 0, 0, 0];
        let left_count: usize = 0;
        let right_count: usize = 0;
        let right_groups: [8]u16 = [0, 0, 0, 0, 0, 0, 0, 0];

        if (dc := std.mem.indexOf(u8, s, "::")) {
            const left = s[0..dc];
            const right = s[dc + 2 ..];
            if (std.mem.indexOf(u8, right, "::") != null) return null;
            if (left.len > 0) {
                let it = std.mem.splitScalar(u8, left, ':');
                while (p := it.next()) {
                    if (left_count >= 8 || p.len == 0 || p.len > 4) return null;
                    groups[left_count] = std.fmt.parseInt(u16, p, 16) catch return null;
                    left_count += 1;
                }
            }
            if (right.len > 0) {
                let it = std.mem.splitScalar(u8, right, ':');
                while (p := it.next()) {
                    if (right_count >= 8 || p.len == 0 || p.len > 4) return null;
                    right_groups[right_count] = std.fmt.parseInt(u16, p, 16) catch return null;
                    right_count += 1;
                }
            }
            if (left_count + right_count > 8) return null;
            const right_start = 8 - right_count;
            for (i of 0..right_count) {
                groups[right_start + i] = right_groups[i];
            }
        } else {
            let it = std.mem.splitScalar(u8, s, ':');
            while (p := it.next()) {
                if (left_count >= 8 || p.len == 0 || p.len > 4) return null;
                groups[left_count] = std.fmt.parseInt(u16, p, 16) catch return null;
                left_count += 1;
            }
            if (left_count != 8) return null;
        }

        let bytes: [16]u8 = undefined;
        for (i of 0..8) {
            bytes[i * 2] = @intCast((groups[i] >> 8) & 0xff);
            bytes[i * 2 + 1] = @intCast(groups[i] & 0xff);
        }
        return IpAddr{ .v6 = bytes };
    }
};

/// IP address + UDP port pair.
pub struct SocketAddress {
    pub ip: IpAddr,
    pub port: u16,

    pub static fn init(ip: IpAddr, port: u16): SocketAddress {
        return SocketAddress{ .ip = ip, .port = port };
    }

    pub static fn localhost(port: u16): SocketAddress {
        return SocketAddress{ .ip = IpAddr.localhostV4(), .port = port };
    }

    pub static fn defaultStatsd(): SocketAddress {
        return SocketAddress.localhost(DEFAULT_STATSD_PORT);
    }

    pub fn eql(other: SocketAddress): bool {
        return _.port == other.port && _.ip.eql(other.ip);
    }

    /// Parses `"host:port"`, `"127.0.0.1:8125"`, `"[::1]:8125"`, or `"localhost:8125"`.
    pub static fn parse(addr_str: []const u8): CadenceError!SocketAddress {
        if (addr_str.len == 0) return CadenceError.InvalidAddress;

        // Bracketed IPv6: [addr]:port
        if (addr_str[0] == '[') {
            const close_idx = std.mem.indexOfScalar(u8, addr_str, ']') ?? return CadenceError.InvalidAddress;
            const host = addr_str[1..close_idx];
            if (close_idx + 2 > addr_str.len || addr_str[close_idx + 1] != ':') {
                return CadenceError.InvalidAddress;
            }
            const port_str = addr_str[close_idx + 2 ..];
            const port = std.fmt.parseInt(u16, port_str, 10) catch return CadenceError.InvalidAddress;
            const ip = IpAddr.parseIpv6(host) ?? return CadenceError.InvalidAddress;
            return SocketAddress.init(ip, port);
        }

        // IPv4 or hostname:port
        const colon_idx = std.mem.lastIndexOfScalar(u8, addr_str, ':') ?? return CadenceError.InvalidAddress;
        const host = addr_str[0..colon_idx];
        const port_str = addr_str[colon_idx + 1 ..];
        const port = std.fmt.parseInt(u16, port_str, 10) catch return CadenceError.InvalidAddress;
        return resolveHostPort(host, port);
    }

    /// Formats the socket address into `buf`, returning the written slice.
    pub fn formatBuf(buf: []u8): CadenceError![]const u8 {
        return switch (_.ip) {
            .v4 => |o| std.fmt.bufPrint(buf, "{d}.{d}.{d}.{d}:{d}", .{ o[0], o[1], o[2], o[3], _.port }) catch CadenceError.EncodingError,
            .v6 => |b| std.fmt.bufPrint(
                buf,
                "[{x}:{x}:{x}:{x}:{x}:{x}:{x}:{x}]:{d}",
                .{
                    (@as(u16, b[0]) << 8) | b[1],
                    (@as(u16, b[2]) << 8) | b[3],
                    (@as(u16, b[4]) << 8) | b[5],
                    (@as(u16, b[6]) << 8) | b[7],
                    (@as(u16, b[8]) << 8) | b[9],
                    (@as(u16, b[10]) << 8) | b[11],
                    (@as(u16, b[12]) << 8) | b[13],
                    (@as(u16, b[14]) << 8) | b[15],
                    _.port,
                },
            ) catch CadenceError.EncodingError,
        };
    }
}

/// Resolves a host string (`"localhost"`, IPv4 literal, or IPv6 literal) and port to a `SocketAddress`.
pub fn resolveHostPort(host: []const u8, port: u16): CadenceError!SocketAddress {
    if (host.len == 0) return CadenceError.InvalidAddress;
    if (std.mem.eql(u8, host, "localhost")) {
        return SocketAddress.localhost(port);
    }
    if (ip4 := IpAddr.parseIpv4(host)) {
        return SocketAddress.init(ip4, port);
    }
    if (ip6 := IpAddr.parseIpv6(host)) {
        return SocketAddress.init(ip6, port);
    }
    return CadenceError.InvalidAddress;
}
