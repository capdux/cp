// packages/local-ip-address/src/ip.cp — IPv4, IPv6, IpAddr, NetIfa, and error definitions

const std = @import("std");

/// Error set returned by `local-ip-address` operations.
pub err LocalIpError {
    /// Unable to find the system's local IP address in the network interfaces table.
    LocalIpAddressNotFound,
    /// An error occurred executing the underlying OS strategy (Netlink / procfs / socket).
    StrategyError,
    /// The current platform is not supported.
    PlatformNotSupported,
    /// Memory allocation failed.
    OutOfMemory,
}

/// Human-readable error message matching upstream `local_ip_address::Error::Display`.
pub fn errorDescription(e: LocalIpError): []const u8 {
    return switch (e) {
        error.LocalIpAddressNotFound => "The Local IP Address wasn't available in the network interfaces list/table",
        error.StrategyError => "An error occurred executing the underlying strategy error.",
        error.PlatformNotSupported => "The current platform is not supported",
        error.OutOfMemory => "Out of memory",
    };
}

/// IPv4 address represented as 4 octets in network byte order.
pub struct Ipv4Addr {
    pub octets: [4]u8,

    /// Construct an IPv4 address from 4 octets (`a.b.c.d`).
    pub static fn new(a: u8, b: u8, c: u8, d: u8): Ipv4Addr {
        return Ipv4Addr { octets: [a, b, c, d] };
    }

    /// Construct from a host-order `u32` (`(a << 24) | (b << 16) | (c << 8) | d`).
    pub static fn fromU32(ip: u32): Ipv4Addr {
        return Ipv4Addr {
            octets: [
                @intCast((ip >> 24) & 0xFF),
                @intCast((ip >> 16) & 0xFF),
                @intCast((ip >> 8) & 0xFF),
                @intCast(ip & 0xFF),
            ],
        };
    }

    /// Construct from 4 big-endian network bytes.
    pub static fn fromBeBytes(bytes: [4]u8): Ipv4Addr {
        return Ipv4Addr { octets: bytes };
    }

    /// Construct from a little-endian `u32` (as stored in `/proc/net/route`).
    pub static fn fromLeU32(le: u32): Ipv4Addr {
        return Ipv4Addr {
            octets: [
                @intCast(le & 0xFF),
                @intCast((le >> 8) & 0xFF),
                @intCast((le >> 16) & 0xFF),
                @intCast((le >> 24) & 0xFF),
            ],
        };
    }

    /// Convert to host-order `u32`.
    pub fn toU32(): u32 {
        return (@as(u32, _.octets[0]) << 24)
            | (@as(u32, _.octets[1]) << 16)
            | (@as(u32, _.octets[2]) << 8)
            | @as(u32, _.octets[3]);
    }

    /// Parse dotted-quad IPv4 string (e.g. `"192.168.1.10"`).
    pub static fn parse(s: []const u8): Ipv4Addr? {
        let parts: [4]u8 = [0, 0, 0, 0];
        let count: usize = 0;
        let start: usize = 0;
        for (i of 0..(s.len + 1)) {
            if (i == s.len || s[i] == '.') {
                if (count >= 4) return null;
                let seg = s[start..i];
                if (seg.len == 0 || seg.len > 3) return null;
                if (seg.len > 1 && seg[0] == '0') return null;
                let val = std.fmt.parseInt(u8, seg, 10) catch return null;
                parts[count] = val;
                count += 1;
                start = i + 1;
            }
        }
        if (count != 4) return null;
        return Ipv4Addr { octets: parts };
    }

    /// Returns true for `127.0.0.0/8`.
    pub fn isLoopback(): bool {
        return _.octets[0] == 127;
    }

    /// Returns true for `0.0.0.0`.
    pub fn isUnspecified(): bool {
        return _.octets[0] == 0 && _.octets[1] == 0 && _.octets[2] == 0 && _.octets[3] == 0;
    }

    /// Returns true for RFC 1918 private ranges (`10/8`, `172.16/12`, `192.168/16`).
    pub fn isPrivate(): bool {
        if (_.octets[0] == 10) return true;
        if (_.octets[0] == 172 && _.octets[1] >= 16 && _.octets[1] <= 31) return true;
        if (_.octets[0] == 192 && _.octets[1] == 168) return true;
        return false;
    }

    /// Returns true for `169.254.0.0/16`.
    pub fn isLinkLocal(): bool {
        return _.octets[0] == 169 && _.octets[1] == 254;
    }

    /// Returns true for `255.255.255.255`.
    pub fn isBroadcast(): bool {
        return _.octets[0] == 255 && _.octets[1] == 255 && _.octets[2] == 255 && _.octets[3] == 255;
    }

    /// Returns true for `224.0.0.0/4`.
    pub fn isMulticast(): bool {
        return _.octets[0] >= 224 && _.octets[0] <= 239;
    }

    /// Returns true for RFC 5737 documentation ranges (`192.0.2/24`, `198.51.100/24`, `203.0.113/24`).
    pub fn isDocumentation(): bool {
        if (_.octets[0] == 192 && _.octets[1] == 0 && _.octets[2] == 2) return true;
        if (_.octets[0] == 198 && _.octets[1] == 51 && _.octets[2] == 100) return true;
        if (_.octets[0] == 203 && _.octets[1] == 0 && _.octets[2] == 113) return true;
        return false;
    }

    /// Equality comparison.
    pub fn eql(other: Ipv4Addr): bool {
        return _.octets[0] == other.octets[0]
            && _.octets[1] == other.octets[1]
            && _.octets[2] == other.octets[2]
            && _.octets[3] == other.octets[3];
    }

    /// Format as dotted-quad ASCII string (e.g. `"192.168.1.1"`).
    pub fn format(alloc: std.mem.Allocator): std.mem.Allocator.Error![]u8 {
        return std.fmt.allocPrint(alloc, "{d}.{d}.{d}.{d}", .{
            _.octets[0], _.octets[1], _.octets[2], _.octets[3],
        });
    }
}

/// IPv6 address represented as 16 bytes in network byte order.
pub struct Ipv6Addr {
    pub octets: [16]u8,

    /// Construct from eight 16-bit segments.
    pub static fn new(a: u16, b: u16, c: u16, d: u16, e: u16, f: u16, g: u16, h: u16): Ipv6Addr {
        return Ipv6Addr {
            octets: [
                @intCast(a >> 8), @intCast(a & 0xFF),
                @intCast(b >> 8), @intCast(b & 0xFF),
                @intCast(c >> 8), @intCast(c & 0xFF),
                @intCast(d >> 8), @intCast(d & 0xFF),
                @intCast(e >> 8), @intCast(e & 0xFF),
                @intCast(f >> 8), @intCast(f & 0xFF),
                @intCast(g >> 8), @intCast(g & 0xFF),
                @intCast(h >> 8), @intCast(h & 0xFF),
            ],
        };
    }

    /// Construct from 16 network-order bytes.
    pub static fn fromBytes(bytes: [16]u8): Ipv6Addr {
        return Ipv6Addr { octets: bytes };
    }

    /// Parse a 32-hex-digit contiguous IPv6 address (as found in `/proc/net/if_inet6`).
    pub static fn parseHex32(hex: []const u8): Ipv6Addr? {
        if (hex.len != 32) return null;
        let out: [16]u8 = undefined;
        let i: usize = 0;
        while (i < 16) : (i += 1) {
            let byte = std.fmt.parseInt(u8, hex[(i * 2)..(i * 2 + 2)], 16) catch return null;
            out[i] = byte;
        }
        return Ipv6Addr { octets: out };
    }

    /// Return the eight 16-bit big-endian segments.
    pub fn segments(): [8]u16 {
        let segs: [8]u16 = undefined;
        for (i of 0..8) {
            segs[i] = (@as(u16, _.octets[i * 2]) << 8) | @as(u16, _.octets[i * 2 + 1]);
        }
        return segs;
    }

    /// Returns true for `::1`.
    pub fn isLoopback(): bool {
        for (i of 0..15) {
            if (_.octets[i] != 0) return false;
        }
        return _.octets[15] == 1;
    }

    /// Returns true for `::`.
    pub fn isUnspecified(): bool {
        for (i of 0..16) {
            if (_.octets[i] != 0) return false;
        }
        return true;
    }

    /// Returns true for `ff00::/8`.
    pub fn isMulticast(): bool {
        return _.octets[0] == 0xFF;
    }

    /// Returns true for `fe80::/10` link-local unicast.
    pub fn isUnicastLinkLocal(): bool {
        return _.octets[0] == 0xFE && (_.octets[1] & 0xC0) == 0x80;
    }

    /// Returns true for `fc00::/7` unique local address.
    pub fn isUniqueLocal(): bool {
        return (_.octets[0] & 0xFE) == 0xFC;
    }

    /// Equality comparison.
    pub fn eql(other: Ipv6Addr): bool {
        for (i of 0..16) {
            if (_.octets[i] != other.octets[i]) return false;
        }
        return true;
    }

    /// Format as RFC 5952 compressed lowercase IPv6 string.
    pub fn format(alloc: std.mem.Allocator): std.mem.Allocator.Error![]u8 {
        let segs = _.segments();
        // Find longest run of >= 2 zeros
        let best_start: usize = 8;
        let best_len: usize = 0;
        let cur_start: usize = 0;
        let cur_len: usize = 0;
        let j: usize = 0;
        while (j < 8) : (j += 1) {
            if (segs[j] == 0) {
                if (cur_len == 0) cur_start = j;
                cur_len += 1;
                if (cur_len > best_len) {
                    best_start = cur_start;
                    best_len = cur_len;
                }
            } else {
                cur_len = 0;
            }
        }
        if (best_len < 2) {
            best_start = 8;
            best_len = 0;
        }

        let out = std.ArrayList(u8).empty;
        errdefer out.deinit(alloc);
        let i: usize = 0;
        while (i < 8) {
            if (i == best_start) {
                try out.appendSlice(alloc, "::");
                i += best_len;
                continue;
            }
            if (i > 0 && !(best_len >= 2 && i == best_start + best_len)) {
                try out.append(alloc, ':');
            }
            let tmp = try std.fmt.allocPrint(alloc, "{x}", .{ segs[i] });
            defer { unsafe { alloc.free(tmp); } }
            try out.appendSlice(alloc, tmp);
            i += 1;
        }
        return out.toOwnedSlice(alloc);
    }
}

/// Tagged IP address union (IPv4 or IPv6), matching `std::net::IpAddr`.
pub enum IpAddr {
    V4: Ipv4Addr,
    V6: Ipv6Addr,

    pub fn isIpv4(): bool {
        return switch (_) {
            .V4 => true,
            .V6 => false,
        };
    }

    pub fn isIpv6(): bool {
        return switch (_) {
            .V4 => false,
            .V6 => true,
        };
    }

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

    pub fn isMulticast(): bool {
        return switch (_) {
            .V4 => |v| v.isMulticast(),
            .V6 => |v| v.isMulticast(),
        };
    }

    pub fn eql(other: IpAddr): bool {
        return switch (_) {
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

    pub fn format(alloc: std.mem.Allocator): std.mem.Allocator.Error![]u8 {
        return switch (_) {
            .V4 => |v| v.format(alloc),
            .V6 => |v| v.format(alloc),
        };
    }
}

/// Detailed network interface address record (mirrors upstream `AfInetInfo` / `(String, IpAddr)`).
pub struct NetIfa {
    /// Interface name (e.g. `"eth0"`, `"ens4f0"`, `"lo"`). Owned by `NetIfaList`.
    pub name: []u8,
    /// Assigned IPv4 or IPv6 address.
    pub addr: IpAddr,
    /// Optional broadcast IPv4 address.
    pub broadcast: IpAddr?,
    /// Prefix length (CIDR mask bits, e.g. 24 or 64).
    pub prefix_len: u8,
    /// Address scope (0 = global/universe, 253 = link, 254 = host).
    pub scope: u8,
    /// OS interface index.
    pub if_index: u32,
    /// True if this interface is a loopback interface.
    pub is_loopback: bool,

    /// Check whether this interface name indicates a cellular/mobile data interface
    /// (mirrors upstream `unix.rs::is_mobile_data` for iOS/Android/Linux WWAN).
    pub fn isMobileData(): bool {
        if (std.mem.startsWith(u8, _.name, "pdp_ip")) return true;
        if (std.mem.startsWith(u8, _.name, "rmnet")) return true;
        if (std.mem.startsWith(u8, _.name, "ccmni")) return true;
        if (std.mem.startsWith(u8, _.name, "wwan")) return true;
        return false;
    }

    /// Free owned interface name memory.
    pub fn deinit(alloc: std.mem.Allocator) {
        unsafe { alloc.free(_.name); }
    }
}

/// Owned collection of `NetIfa` records.
pub struct NetIfaList {
    pub items: []NetIfa,

    pub fn len(): usize {
        return _.items.len;
    }

    pub fn deinit(alloc: std.mem.Allocator) {
        for (item of _.items) {
            unsafe { alloc.free(item.name); }
        }
        unsafe { alloc.free(_.items); }
    }
}
