// Compile-time & runtime IPv4, IPv6, IpAddr, and SocketAddr parsing & formatting matching `const-str/__ctfe/net.rs`.

const std = @import("std");

import { OwnedBytes } from "cap:col";

/// Error set for IP and socket address parsing.
pub error AddrParseError {
    EmptyInput,
    InvalidIpv4,
    InvalidIpv6,
    InvalidPort,
    InvalidSocketAddr,
    InvalidBracket,
    InvalidScopeId,
}

/// An IPv4 address (`a.b.c.d`).
pub struct Ipv4Addr {
    octets: [4]u8;

    pub static fn init(a: u8, b: u8, c: u8, d: u8): Ipv4Addr {
        const octets: [4]u8 = [a, b, c, d];
        return Ipv4Addr{ .octets = octets };
    }

    pub static fn localhost(): Ipv4Addr { return init(127, 0, 0, 1); }
    pub static fn unspecified(): Ipv4Addr { return init(0, 0, 0, 0); }
    pub static fn broadcast(): Ipv4Addr { return init(255, 255, 255, 255); }

    pub fn toU32(): u32 {
        return (@as(u32, _.octets[0]) << 24) | (@as(u32, _.octets[1]) << 16) |
            (@as(u32, _.octets[2]) << 8) | @as(u32, _.octets[3]);
    }

    pub static fn fromU32(ip: u32): Ipv4Addr {
        return init(
            @intCast((ip >> 24) & 0xFF),
            @intCast((ip >> 16) & 0xFF),
            @intCast((ip >> 8) & 0xFF),
            @intCast(ip & 0xFF),
        );
    }

    pub fn eql(other: Ipv4Addr): bool {
        return _.toU32() == other.toU32();
    }

    pub fn isUnspecified(): bool { return _.toU32() == 0; }
    pub fn isLoopback(): bool { return _.octets[0] == 127; }
    pub fn isBroadcast(): bool { return _.toU32() == 0xFFFFFFFF; }
    pub fn isMulticast(): bool { return _.octets[0] >= 224 and _.octets[0] <= 239; }
    pub fn isLinkLocal(): bool { return _.octets[0] == 169 and _.octets[1] == 254; }
    pub fn isPrivate(): bool {
        if (_.octets[0] == 10) return true;
        if (_.octets[0] == 172 and _.octets[1] >= 16 and _.octets[1] <= 31) return true;
        if (_.octets[0] == 192 and _.octets[1] == 168) return true;
        return false;
    }
    pub fn isDocumentation(): bool {
        if (_.octets[0] == 192 and _.octets[1] == 0 and _.octets[2] == 2) return true;
        if (_.octets[0] == 198 and _.octets[1] == 51 and _.octets[2] == 100) return true;
        if (_.octets[0] == 203 and _.octets[1] == 0 and _.octets[2] == 113) return true;
        return false;
    }

    pub fn toIpv6Mapped(): Ipv6Addr {
        const hi: u16 = (@as(u16, _.octets[0]) << 8) | @as(u16, _.octets[1]);
        const lo: u16 = (@as(u16, _.octets[2]) << 8) | @as(u16, _.octets[3]);
        return Ipv6Addr.init(0, 0, 0, 0, 0, 0xFFFF, hi, lo);
    }

    pub fn format(allocator: std.mem.Allocator): ([]u8)! {
        return std.fmt.allocPrint(allocator, "{d}.{d}.{d}.{d}", .{
            _.octets[0], _.octets[1], _.octets[2], _.octets[3],
        });
    }
}

/// An IPv6 address (8 x 16-bit segments).
pub struct Ipv6Addr {
    segments: [8]u16;

    pub static fn init(a: u16, b: u16, c: u16, d: u16, e: u16, f: u16, g: u16, h: u16): Ipv6Addr {
        const segments: [8]u16 = [a, b, c, d, e, f, g, h];
        return Ipv6Addr{ .segments = segments };
    }

    pub static fn localhost(): Ipv6Addr { return init(0, 0, 0, 0, 0, 0, 0, 1); }
    pub static fn unspecified(): Ipv6Addr { return init(0, 0, 0, 0, 0, 0, 0, 0); }

    pub fn octets(): [16]u8 {
        let out: [16]u8 = undefined;
        for (i of 0..8) {
            out[i * 2] = @intCast((_.segments[i] >> 8) & 0xFF);
            out[i * 2 + 1] = @intCast(_.segments[i] & 0xFF);
        }
        return out;
    }

    pub fn toU128(): u128 {
        let acc: u128 = 0;
        for (seg of _.segments) {
            acc = (acc << 16) | @as(u128, seg);
        }
        return acc;
    }

    pub fn eql(other: Ipv6Addr): bool {
        return _.toU128() == other.toU128();
    }

    pub fn isUnspecified(): bool { return _.toU128() == 0; }
    pub fn isLoopback(): bool { return _.toU128() == 1; }
    pub fn isMulticast(): bool { return (_.segments[0] & 0xFF00) == 0xFF00; }
    pub fn isUnicastLinkLocal(): bool { return (_.segments[0] & 0xFFC0) == 0xFE80; }
    pub fn isUniqueLocal(): bool { return (_.segments[0] & 0xFE00) == 0xFC00; }

    pub fn toIpv4Mapped(): Ipv4Addr? {
        if (_.segments[0] == 0 and _.segments[1] == 0 and _.segments[2] == 0 and
            _.segments[3] == 0 and _.segments[4] == 0 and _.segments[5] == 0xFFFF)
        {
            return Ipv4Addr.init(
                @intCast((_.segments[6] >> 8) & 0xFF),
                @intCast(_.segments[6] & 0xFF),
                @intCast((_.segments[7] >> 8) & 0xFF),
                @intCast(_.segments[7] & 0xFF),
            );
        }
        return null;
    }

    /// Formats the IPv6 address in canonical RFC 5952 compressed notation.
    pub fn format(allocator: std.mem.Allocator): ([]u8)! {
        if (v4 := _.toIpv4Mapped()) {
            const v4_str = try v4.format(allocator);
            defer { unsafe { allocator.free(v4_str); } }
            return std.fmt.allocPrint(allocator, "::ffff:{s}", .{v4_str});
        }

        // Find longest run of >= 2 zero segments
        let best_start: usize = 8;
        let best_len: usize = 0;
        let i: usize = 0;
        while (i < 8) {
            if (_.segments[i] == 0) {
                const start = i;
                while (i < 8 and _.segments[i] == 0) : (i += 1) {}
                const run_len = i - start;
                if (run_len >= 2 and run_len > best_len) {
                    best_start = start;
                    best_len = run_len;
                }
            } else {
                i += 1;
            }
        }

        let buf = OwnedBytes.init(allocator);
        let idx: usize = 0;
        while (idx < 8) {
            if (best_len >= 2 and idx == best_start) {
                try buf.appendSlice("::");
                idx += best_len;
                continue;
            }
            if (idx > 0 and !(best_len >= 2 and idx == best_start + best_len)) {
                try buf.appendByte(':');
            }
            let tmp: [8]u8 = undefined;
            const seg_s = std.fmt.bufPrint(&tmp, "{x}", .{_.segments[idx]}) catch "0";
            try buf.appendSlice(seg_s);
            idx += 1;
        }
        return buf.toOwnedSlice();
    }
}

/// Union of IPv4 or IPv6 address.
pub union(enum) IpAddr {
    V4: Ipv4Addr,
    V6: Ipv6Addr,

    pub fn isIpv4(): bool {
        return switch (_) {
            .V4 => true,
            .V6 => false,
        };
    }

    pub fn isIpv6(): bool { return !_.isIpv4(); }

    pub fn isLoopback(): bool {
        return switch (_) {
            .V4 => |v| v.isLoopback(),
            .V6 => |v| v.isLoopback(),
        };
    }

    pub fn isUnspecified(): bool {
        return switch (_) {
            .V4 => |v| v.isUnspecified(),
            .V6 => |v| v.isUnspecified(),
        };
    }

    pub fn format(allocator: std.mem.Allocator): ([]u8)! {
        return switch (_) {
            .V4 => |v| v.format(allocator),
            .V6 => |v| v.format(allocator),
        };
    }
}

/// IPv4 socket address (`ip:port`).
pub struct SocketAddrV4 {
    ip: Ipv4Addr;
    port: u16;

    pub static fn init(ip: Ipv4Addr, port: u16): SocketAddrV4 {
        return .{ .ip = ip, .port = port };
    }

    pub fn format(allocator: std.mem.Allocator): ([]u8)! {
        const ip_s = try _.ip.format(allocator);
        defer { unsafe { allocator.free(ip_s); } }
        return std.fmt.allocPrint(allocator, "{s}:{d}", .{ ip_s, _.port });
    }
}

/// IPv6 socket address (`[ip]:port`).
pub struct SocketAddrV6 {
    ip: Ipv6Addr;
    port: u16;
    flowinfo: u32 = 0;
    scope_id: u32 = 0;

    pub static fn init(ip: Ipv6Addr, port: u16, flowinfo: u32, scope_id: u32): SocketAddrV6 {
        return .{ .ip = ip, .port = port, .flowinfo = flowinfo, .scope_id = scope_id };
    }

    pub fn format(allocator: std.mem.Allocator): ([]u8)! {
        const ip_s = try _.ip.format(allocator);
        defer { unsafe { allocator.free(ip_s); } }
        return std.fmt.allocPrint(allocator, "[{s}]:{d}", .{ ip_s, _.port });
    }
}

/// Union of IPv4 or IPv6 socket address.
pub union(enum) SocketAddr {
    V4: SocketAddrV4,
    V6: SocketAddrV6,

    pub fn port(): u16 {
        return switch (_) {
            .V4 => |v| v.port,
            .V6 => |v| v.port,
        };
    }

    pub fn ip(): IpAddr {
        return switch (_) {
            .V4 => |v| IpAddr{ .V4 = v.ip },
            .V6 => |v| IpAddr{ .V6 = v.ip },
        };
    }

    pub fn format(allocator: std.mem.Allocator): ([]u8)! {
        return switch (_) {
            .V4 => |v| v.format(allocator),
            .V6 => |v| v.format(allocator),
        };
    }
}

fn parseDecimalU8Strict(s: []const u8): AddrParseError!u8 {
    if (s.len == 0 or s.len > 3) return AddrParseError.InvalidIpv4;
    if (s.len > 1 and s[0] == '0') return AddrParseError.InvalidIpv4;
    let val: u16 = 0;
    for (c of s) {
        if (c < '0' or c > '9') return AddrParseError.InvalidIpv4;
        val = val * 10 + @as(u16, c - '0');
    }
    if (val > 255) return AddrParseError.InvalidIpv4;
    return @intCast(val);
}

fn parseDecimalPortStrict(s: []const u8): AddrParseError!u16 {
    if (s.len == 0 or s.len > 5) return AddrParseError.InvalidPort;
    if (s.len > 1 and s[0] == '0') return AddrParseError.InvalidPort;
    let val: u32 = 0;
    for (c of s) {
        if (c < '0' or c > '9') return AddrParseError.InvalidPort;
        val = val * 10 + @as(u32, c - '0');
    }
    if (val > 65535) return AddrParseError.InvalidPort;
    return @intCast(val);
}

fn parseHexU16Strict(s: []const u8): AddrParseError!u16 {
    if (s.len == 0 or s.len > 4) return AddrParseError.InvalidIpv6;
    let val: u16 = 0;
    for (c of s) {
        let d: u16 = 0;
        if (c >= '0' and c <= '9') {
            d = c - '0';
        } else if (c >= 'a' and c <= 'f') {
            d = c - 'a' + 10;
        } else if (c >= 'A' and c <= 'F') {
            d = c - 'A' + 10;
        } else {
            return AddrParseError.InvalidIpv6;
        }
        val = (val << 4) | d;
    }
    return val;
}

/// Parses an IPv4 address string (`"127.0.0.1"`).
pub fn parseIpv4Addr(s: []const u8): AddrParseError!Ipv4Addr {
    if (s.len == 0) return AddrParseError.EmptyInput;
    let octets: [4]u8 = [0, 0, 0, 0];
    let part_idx: usize = 0;
    let start: usize = 0;
    for (i of 0..s.len) {
        if (s[i] == '.') {
            if (part_idx >= 3) return AddrParseError.InvalidIpv4;
            octets[part_idx] = try parseDecimalU8Strict(s[start..i]);
            part_idx += 1;
            start = i + 1;
        }
    }
    if (part_idx != 3) return AddrParseError.InvalidIpv4;
    octets[3] = try parseDecimalU8Strict(s[start..]);
    return .{ .octets = octets };
}

/// Parses an IPv6 address string including `::` compression and embedded IPv4 (`::ffff:127.0.0.1`).
pub fn parseIpv6Addr(s: []const u8): AddrParseError!Ipv6Addr {
    if (s.len < 2) return AddrParseError.InvalidIpv6;
    let head: [8]u16 = [0, 0, 0, 0, 0, 0, 0, 0];
    let head_len: usize = 0;
    let tail: [8]u16 = [0, 0, 0, 0, 0, 0, 0, 0];
    let tail_len: usize = 0;
    let seen_double = false;

    let i: usize = 0;
    if (s[0] == ':') {
        if (s[1] != ':') return AddrParseError.InvalidIpv6;
        seen_double = true;
        i = 2;
        if (i == s.len) return Ipv6Addr.unspecified();
    }

    while (i < s.len) {
        // Check for embedded IPv4 tail
        const rest = s[i..];
        if (std.mem.indexOfScalar(u8, rest, '.') != null and std.mem.indexOfScalar(u8, rest, ':') == null) {
            const v4 = parseIpv4Addr(rest) catch return AddrParseError.InvalidIpv6;
            const hi: u16 = (@as(u16, v4.octets[0]) << 8) | @as(u16, v4.octets[1]);
            const lo: u16 = (@as(u16, v4.octets[2]) << 8) | @as(u16, v4.octets[3]);
            if (seen_double) {
                if (tail_len + 2 > 8) return AddrParseError.InvalidIpv6;
                tail[tail_len] = hi;
                tail[tail_len + 1] = lo;
                tail_len += 2;
            } else {
                if (head_len + 2 > 8) return AddrParseError.InvalidIpv6;
                head[head_len] = hi;
                head[head_len + 1] = lo;
                head_len += 2;
            }
            i = s.len;
            break;
        }

        // Parse 1..4 hex digits
        const seg_start = i;
        while (i < s.len and s[i] != ':') : (i += 1) {}
        const seg_val = try parseHexU16Strict(s[seg_start..i]);
        if (seen_double) {
            if (tail_len >= 8) return AddrParseError.InvalidIpv6;
            tail[tail_len] = seg_val;
            tail_len += 1;
        } else {
            if (head_len >= 8) return AddrParseError.InvalidIpv6;
            head[head_len] = seg_val;
            head_len += 1;
        }

        if (i < s.len) {
            // Current char is ':'
            i += 1;
            if (i >= s.len) return AddrParseError.InvalidIpv6;
            if (s[i] == ':') {
                if (seen_double) return AddrParseError.InvalidIpv6;
                seen_double = true;
                i += 1;
                if (i == s.len) break;
            }
        }
    }

    let segs: [8]u16 = [0, 0, 0, 0, 0, 0, 0, 0];
    if (seen_double) {
        if (head_len + tail_len >= 8) return AddrParseError.InvalidIpv6;
        for (k of 0..head_len) segs[k] = head[k];
        const tail_start = 8 - tail_len;
        for (k of 0..tail_len) segs[tail_start + k] = tail[k];
    } else {
        if (head_len != 8) return AddrParseError.InvalidIpv6;
        for (k of 0..8) segs[k] = head[k];
    }
    return .{ .segments = segs };
}

/// Parses either an IPv4 or IPv6 address into `IpAddr`.
pub fn parseIpAddr(s: []const u8): AddrParseError!IpAddr {
    if (v4 := parseIpv4Addr(s) catch null) {
        return IpAddr{ .V4 = v4 };
    }
    const v6 = try parseIpv6Addr(s);
    return IpAddr{ .V6 = v6 };
}

/// Parses an IPv4 socket address (`"127.0.0.1:8080"`).
pub fn parseSocketAddrV4(s: []const u8): AddrParseError!SocketAddrV4 {
    const colon = std.mem.lastIndexOfScalar(u8, s, ':') orelse return AddrParseError.InvalidSocketAddr;
    const ip = try parseIpv4Addr(s[0..colon]);
    const port = try parseDecimalPortStrict(s[colon + 1 ..]);
    return SocketAddrV4.init(ip, port);
}

/// Parses an IPv6 socket address (`"[::1]:8080"`).
pub fn parseSocketAddrV6(s: []const u8): AddrParseError!SocketAddrV6 {
    if (s.len < 4 or s[0] != '[') return AddrParseError.InvalidBracket;
    const close = std.mem.indexOfScalar(u8, s, ']') orelse return AddrParseError.InvalidBracket;
    if (close + 2 > s.len or s[close + 1] != ':') return AddrParseError.InvalidSocketAddr;
    const ip = try parseIpv6Addr(s[1..close]);
    const port = try parseDecimalPortStrict(s[close + 2 ..]);
    return SocketAddrV6.init(ip, port, 0, 0);
}

/// Parses either an IPv4 or IPv6 socket address into `SocketAddr`.
pub fn parseSocketAddr(s: []const u8): AddrParseError!SocketAddr {
    if (s.len > 0 and s[0] == '[') {
        const v6 = try parseSocketAddrV6(s);
        return SocketAddr{ .V6 = v6 };
    }
    const v4 = try parseSocketAddrV4(s);
    return SocketAddr{ .V4 = v4 };
}
