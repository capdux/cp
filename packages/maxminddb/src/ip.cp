// IPv4, IPv6, and CIDR network types (`Ipv4Addr`, `Ipv6Addr`, `IpAddr`,
// `Ipv4Net`, `Ipv6Net`, `IpNet`) with bit-level traversal, parsing, and
// formatting for MaxMind DB binary search tree lookups and `within` iteration.

const std = @import("std");
import { MaxMindDbError } from "./error.cp";

/// 32-bit IPv4 address stored in network byte order (big-endian octets).
pub struct Ipv4Addr {
    pub octets: [4]u8,

    pub static fn init(a: u8, b: u8, c: u8, d: u8): Ipv4Addr {
        return Ipv4Addr { octets: .{ a, b, c, d } };
    }

    pub static fn unspecified(): Ipv4Addr {
        return Ipv4Addr.init(0, 0, 0, 0);
    }

    pub static fn fromU32(val: u32): Ipv4Addr {
        return Ipv4Addr {
            octets: .{
                @intCast((val >> 24) & 0xff),
                @intCast((val >> 16) & 0xff),
                @intCast((val >> 8) & 0xff),
                @intCast(val & 0xff),
            },
        };
    }

    pub fn toU32(): u32 {
        return (@as(u32, _.octets[0]) << 24) |
            (@as(u32, _.octets[1]) << 16) |
            (@as(u32, _.octets[2]) << 8) |
            @as(u32, _.octets[3]);
    }

    /// Return the bit at position `bit_idx` (0 = MSB, 31 = LSB).
    pub fn bitAt(bit_idx: u8): u1 {
        const byte_idx: usize = @as(usize, bit_idx / 8);
        const shift: u3 = @intCast(7 - (bit_idx % 8));
        return @intCast((_.octets[byte_idx] >> shift) & 1);
    }

    /// Return a new IPv4 address with the host bits beyond `prefix_len` cleared.
    pub fn maskPrefix(prefix_len: u8): Ipv4Addr {
        if (prefix_len == 0) {
            return Ipv4Addr.unspecified();
        }
        if (prefix_len >= 32) {
            return _.*;
        }
        const shift: u5 = @intCast(32 - prefix_len);
        const mask: u32 = (~@as(u32, 0)) << shift;
        return Ipv4Addr.fromU32(_.toU32() & mask);
    }

    /// Convert to an IPv4-compatible IPv6 address (`::a.b.c.d`, used by MMDB trees).
    pub fn toIpv6Compatible(): Ipv6Addr {
        return Ipv6Addr {
            octets: .{
                0, 0, 0, 0, 0, 0, 0, 0,
                0, 0, 0, 0, _.octets[0], _.octets[1], _.octets[2], _.octets[3],
            },
        };
    }

    /// Convert to an IPv4-mapped IPv6 address (`::ffff:a.b.c.d`).
    pub fn toIpv6Mapped(): Ipv6Addr {
        return Ipv6Addr {
            octets: .{
                0, 0, 0, 0, 0, 0, 0, 0,
                0, 0, 0xff, 0xff, _.octets[0], _.octets[1], _.octets[2], _.octets[3],
            },
        };
    }

    pub fn eql(other: Ipv4Addr): bool {
        return _.toU32() == other.toU32();
    }

    /// Parse dotted-quad IPv4 string such as `"8.8.8.8"`.
    pub static fn parse(s: []const u8): MaxMindDbError!Ipv4Addr {
        let out: [4]u8 = std.mem.zeroes([4]u8);
        let part: usize = 0;
        let start: usize = 0;
        let i: usize = 0;
        while (true) {
            const at_end = i == s.len;
            if (at_end or s[i] == '.') {
                if (part >= 4) {
                    return MaxMindDbError.InvalidNetwork;
                }
                const seg = s[start..i];
                if (seg.len == 0 or seg.len > 3) {
                    return MaxMindDbError.InvalidNetwork;
                }
                if (seg.len > 1 and seg[0] == '0') {
                    return MaxMindDbError.InvalidNetwork;
                }
                let acc: u16 = 0;
                for (j of 0..seg.len) {
                    const ch = seg[j];
                    if (ch < '0' or ch > '9') {
                        return MaxMindDbError.InvalidNetwork;
                    }
                    acc = acc * 10 + @as(u16, ch - '0');
                }
                if (acc > 255) {
                    return MaxMindDbError.InvalidNetwork;
                }
                out[part] = @intCast(acc);
                part += 1;
                if (at_end) {
                    break;
                }
                start = i + 1;
            }
            i += 1;
        }
        if (part != 4) {
            return MaxMindDbError.InvalidNetwork;
        }
        return Ipv4Addr { octets: out };
    }

    pub fn formatBuf(buf: *[15]u8): []const u8 {
        return std.fmt.bufPrint(buf, "{d}.{d}.{d}.{d}", .{
            _.octets[0], _.octets[1], _.octets[2], _.octets[3],
        }) catch unreachable;
    }
}

/// 128-bit IPv6 address stored in network byte order (16 big-endian octets).
pub struct Ipv6Addr {
    pub octets: [16]u8,

    pub static fn unspecified(): Ipv6Addr {
        return Ipv6Addr { octets: std.mem.zeroes([16]u8) };
    }

    pub static fn fromOctets(octets: [16]u8): Ipv6Addr {
        return Ipv6Addr { octets: octets };
    }

    pub static fn fromSegments(segs: [8]u16): Ipv6Addr {
        let out: [16]u8 = undefined;
        for (i of 0..8) {
            out[i * 2] = @intCast((segs[i] >> 8) & 0xff);
            out[i * 2 + 1] = @intCast(segs[i] & 0xff);
        }
        return Ipv6Addr { octets: out };
    }

    pub static fn fromU128(val: u128): Ipv6Addr {
        let out: [16]u8 = undefined;
        for (i of 0..16) {
            const shift: u7 = @intCast((15 - i) * 8);
            out[i] = @intCast((val >> shift) & 0xff);
        }
        return Ipv6Addr { octets: out };
    }

    pub fn toU128(): u128 {
        let acc: u128 = 0;
        for (i of 0..16) {
            acc = (acc << 8) | @as(u128, _.octets[i]);
        }
        return acc;
    }

    pub fn segments(): [8]u16 {
        let out: [8]u16 = undefined;
        for (i of 0..8) {
            out[i] = (@as(u16, _.octets[i * 2]) << 8) | @as(u16, _.octets[i * 2 + 1]);
        }
        return out;
    }

    /// Return the bit at position `bit_idx` (0 = MSB, 127 = LSB).
    pub fn bitAt(bit_idx: u8): u1 {
        const byte_idx: usize = @as(usize, bit_idx / 8);
        const shift: u3 = @intCast(7 - (bit_idx % 8));
        return @intCast((_.octets[byte_idx] >> shift) & 1);
    }

    /// Return a new IPv6 address with host bits beyond `prefix_len` cleared.
    pub fn maskPrefix(prefix_len: u8): Ipv6Addr {
        if (prefix_len == 0) {
            return Ipv6Addr.unspecified();
        }
        if (prefix_len >= 128) {
            return _.*;
        }
        const shift: u7 = @intCast(128 - prefix_len);
        const mask: u128 = (~@as(u128, 0)) << shift;
        return Ipv6Addr.fromU128(_.toU128() & mask);
    }

    /// Extract IPv4 address if this is an IPv4-compatible (`::/96`) or
    /// IPv4-mapped (`::ffff:0:0/96`) IPv6 address.
    pub fn toIpv4Mapped(): Ipv4Addr? {
        for (i of 0..10) {
            if (_.octets[i] != 0) {
                return null;
            }
        }
        if (_.octets[10] == 0xff and _.octets[11] == 0xff) {
            return Ipv4Addr.init(_.octets[12], _.octets[13], _.octets[14], _.octets[15]);
        }
        return null;
    }

    pub fn isIpv4Compatible(): bool {
        for (i of 0..12) {
            if (_.octets[i] != 0) {
                return false;
            }
        }
        return true;
    }

    pub fn eql(other: Ipv6Addr): bool {
        return _.toU128() == other.toU128();
    }

    /// Parse standard IPv6 text notation (supporting `::` compression and
    /// trailing IPv4 dotted-quad).
    pub static fn parse(s: []const u8): MaxMindDbError!Ipv6Addr {
        if (s.len < 2) {
            return MaxMindDbError.InvalidNetwork;
        }
        let head: [8]u16 = std.mem.zeroes([8]u16);
        let head_len: usize = 0;
        let tail: [8]u16 = std.mem.zeroes([8]u16);
        let tail_len: usize = 0;
        let seen_double = false;

        let i: usize = 0;
        if (s.len >= 2 and s[0] == ':' and s[1] == ':') {
            seen_double = true;
            i = 2;
            if (i == s.len) {
                return Ipv6Addr.unspecified();
            }
        } else if (s[0] == ':') {
            return MaxMindDbError.InvalidNetwork;
        }

        while (i < s.len) {
            const seg_start = i;
            let has_dot = false;
            while (i < s.len and s[i] != ':') {
                if (s[i] == '.') {
                    has_dot = true;
                }
                i += 1;
            }
            const seg = s[seg_start..i];
            if (seg.len == 0) {
                return MaxMindDbError.InvalidNetwork;
            }
            if (has_dot) {
                if (i != s.len) {
                    return MaxMindDbError.InvalidNetwork;
                }
                const v4 = try Ipv4Addr.parse(seg);
                const hi: u16 = (@as(u16, v4.octets[0]) << 8) | @as(u16, v4.octets[1]);
                const lo: u16 = (@as(u16, v4.octets[2]) << 8) | @as(u16, v4.octets[3]);
                if (seen_double) {
                    if (tail_len + 2 > 8) return MaxMindDbError.InvalidNetwork;
                    tail[tail_len] = hi;
                    tail[tail_len + 1] = lo;
                    tail_len += 2;
                } else {
                    if (head_len + 2 > 8) return MaxMindDbError.InvalidNetwork;
                    head[head_len] = hi;
                    head[head_len + 1] = lo;
                    head_len += 2;
                }
                break;
            } else {
                const val = try parseHexU16(seg);
                if (seen_double) {
                    if (tail_len >= 8) return MaxMindDbError.InvalidNetwork;
                    tail[tail_len] = val;
                    tail_len += 1;
                } else {
                    if (head_len >= 8) return MaxMindDbError.InvalidNetwork;
                    head[head_len] = val;
                    head_len += 1;
                }
            }

            if (i == s.len) {
                break;
            }
            // Consume ':'
            i += 1;
            if (i == s.len) {
                return MaxMindDbError.InvalidNetwork;
            }
            if (s[i] == ':') {
                if (seen_double) {
                    return MaxMindDbError.InvalidNetwork;
                }
                seen_double = true;
                i += 1;
                if (i == s.len) {
                    break;
                }
            }
        }

        let full: [8]u16 = std.mem.zeroes([8]u16);
        if (seen_double) {
            if (head_len + tail_len >= 8) {
                return MaxMindDbError.InvalidNetwork;
            }
            for (k of 0..head_len) {
                full[k] = head[k];
            }
            const tail_start = 8 - tail_len;
            for (k of 0..tail_len) {
                full[tail_start + k] = tail[k];
            }
        } else {
            if (head_len != 8) {
                return MaxMindDbError.InvalidNetwork;
            }
            for (k of 0..8) {
                full[k] = head[k];
            }
        }
        return Ipv6Addr.fromSegments(full);
    }

    pub fn formatAlloc(alloc: std.mem.Allocator): ![]u8 {
        const segs = _.segments();
        return try std.fmt.allocPrint(alloc, "{x}:{x}:{x}:{x}:{x}:{x}:{x}:{x}", .{
            segs[0], segs[1], segs[2], segs[3], segs[4], segs[5], segs[6], segs[7],
        });
    }
}

fn parseHexU16(seg: []const u8): MaxMindDbError!u16 {
    if (seg.len == 0 or seg.len > 4) {
        return MaxMindDbError.InvalidNetwork;
    }
    let val: u16 = 0;
    for (i of 0..seg.len) {
        const ch = seg[i];
        const d: u16 = if (ch >= '0' and ch <= '9')
            @as(u16, ch - '0')
        else if (ch >= 'a' and ch <= 'f')
            @as(u16, ch - 'a' + 10)
        else if (ch >= 'A' and ch <= 'F')
            @as(u16, ch - 'A' + 10)
        else
            return MaxMindDbError.InvalidNetwork;
        val = (val << 4) | d;
    }
    return val;
}

/// Tagged IP address union (IPv4 or IPv6).
pub const IpAddr = union(enum) {
    v4: Ipv4Addr,
    v6: Ipv6Addr,

    pub static fn parse(s: []const u8): MaxMindDbError!IpAddr {
        if (std.mem.indexOfScalar(u8, s, ':') != null) {
            return IpAddr { .v6 = try Ipv6Addr.parse(s) };
        }
        return IpAddr { .v4 = try Ipv4Addr.parse(s) };
    }

    pub fn isV4(): bool {
        return _.* == .v4;
    }

    pub fn isV6(): bool {
        return _.* == .v6;
    }

    /// Returns `true` for IPv4 `127.0.0.0/8` or IPv6 `::1`.
    pub fn isLoopback(): bool {
        return switch (_.*) {
            .v4 => |a| a.octets[0] == 127,
            .v6 => |a| a.toU128() == 1,
        };
    }

    /// Returns `true` for RFC 1918 IPv4 private ranges or RFC 4193 IPv6 ULA (`fc00::/7`).
    pub fn isPrivate(): bool {
        return switch (_.*) {
            .v4 => |a| (a.octets[0] == 10) or
                (a.octets[0] == 172 and (a.octets[1] >= 16 and a.octets[1] <= 31)) or
                (a.octets[0] == 192 and a.octets[1] == 168),
            .v6 => |a| (a.octets[0] & 0xfe) == 0xfc,
        };
    }

    /// Returns `true` for multicast addresses (`224.0.0.0/4` or `ff00::/8`).
    pub fn isMulticast(): bool {
        return switch (_.*) {
            .v4 => |a| (a.octets[0] & 0xf0) == 0xe0,
            .v6 => |a| a.octets[0] == 0xff,
        };
    }

    /// Returns `true` for RFC 5737 IPv4 or RFC 3849 IPv6 documentation ranges.
    pub fn isDocumentation(): bool {
        return switch (_.*) {
            .v4 => |a| (a.octets[0] == 192 and a.octets[1] == 0 and a.octets[2] == 2) or
                (a.octets[0] == 198 and a.octets[1] == 51 and a.octets[2] == 100) or
                (a.octets[0] == 203 and a.octets[1] == 0 and a.octets[2] == 113),
            .v6 => |a| a.octets[0] == 0x20 and a.octets[1] == 0x01 and
                a.octets[2] == 0x0d and a.octets[3] == 0xb8,
        };
    }

    /// Returns `true` for the unspecified address (`0.0.0.0` or `::`).
    pub fn isUnspecified(): bool {
        return switch (_.*) {
            .v4 => |a| a.toU32() == 0,
            .v6 => |a| a.toU128() == 0,
        };
    }

    pub fn eql(other: IpAddr): bool {
        return switch (_.*) {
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

    pub fn formatAlloc(alloc: std.mem.Allocator): ![]u8 {
        return switch (_.*) {
            .v4 => |a| blk: {
                let buf: [15]u8 = undefined;
                const s = a.formatBuf(&buf);
                const dup = try alloc.dupe(u8, s);
                break :blk dup;
            },
            .v6 => |a| try a.formatAlloc(alloc),
        };
    }
};

/// IPv4 CIDR network (`network/prefix_len`).
pub struct Ipv4Net {
    pub addr: Ipv4Addr,
    pub prefix_len: u8,

    pub static fn init(addr: Ipv4Addr, prefix_len: u8): MaxMindDbError!Ipv4Net {
        if (prefix_len > 32) {
            return MaxMindDbError.InvalidNetwork;
        }
        return Ipv4Net {
            addr: addr.maskPrefix(prefix_len),
            prefix_len: prefix_len,
        };
    }

    pub fn contains(ip: Ipv4Addr): bool {
        return ip.maskPrefix(_.prefix_len).eql(_.addr);
    }

    /// Return the IPv4 subnet mask for this CIDR prefix.
    pub fn netmask(): Ipv4Addr {
        if (_.prefix_len == 0) {
            return Ipv4Addr.unspecified();
        }
        if (_.prefix_len >= 32) {
            return Ipv4Addr.fromU32(0xffffffff);
        }
        const shift: u5 = @intCast(32 - _.prefix_len);
        return Ipv4Addr.fromU32((~@as(u32, 0)) << shift);
    }

    /// Return the broadcast (last) IPv4 address in this CIDR block.
    pub fn broadcast(): Ipv4Addr {
        const mask = _.netmask().toU32();
        return Ipv4Addr.fromU32(_.addr.toU32() | (~mask));
    }

    /// Return the immediately enclosing supernet (`prefix_len - 1`), or `null` for `/0`.
    pub fn supernet(): Ipv4Net? {
        if (_.prefix_len == 0) {
            return null;
        }
        const new_len = _.prefix_len - 1;
        return Ipv4Net {
            addr: _.addr.maskPrefix(new_len),
            prefix_len: new_len,
        };
    }

    /// Split this CIDR block into its two child `/prefix_len+1` halves, or `null` for `/32`.
    pub fn split(): ([2]Ipv4Net)? {
        if (_.prefix_len >= 32) {
            return null;
        }
        const next_len = _.prefix_len + 1;
        const bit_shift: u5 = @intCast(32 - next_len);
        const hi_addr = Ipv4Addr.fromU32(_.addr.toU32() | (@as(u32, 1) << bit_shift));
        return [
            Ipv4Net { addr: _.addr, prefix_len: next_len },
            Ipv4Net { addr: hi_addr, prefix_len: next_len },
        ];
    }

    pub fn eql(other: Ipv4Net): bool {
        return _.prefix_len == other.prefix_len and _.addr.eql(other.addr);
    }
}

/// IPv6 CIDR network (`network/prefix_len`).
pub struct Ipv6Net {
    pub addr: Ipv6Addr,
    pub prefix_len: u8,

    pub static fn init(addr: Ipv6Addr, prefix_len: u8): MaxMindDbError!Ipv6Net {
        if (prefix_len > 128) {
            return MaxMindDbError.InvalidNetwork;
        }
        return Ipv6Net {
            addr: addr.maskPrefix(prefix_len),
            prefix_len: prefix_len,
        };
    }

    pub fn contains(ip: Ipv6Addr): bool {
        return ip.maskPrefix(_.prefix_len).eql(_.addr);
    }

    /// Return the IPv6 subnet mask for this CIDR prefix.
    pub fn netmask(): Ipv6Addr {
        if (_.prefix_len == 0) {
            return Ipv6Addr.unspecified();
        }
        if (_.prefix_len >= 128) {
            return Ipv6Addr.fromU128(~@as(u128, 0));
        }
        const shift: u7 = @intCast(128 - _.prefix_len);
        return Ipv6Addr.fromU128((~@as(u128, 0)) << shift);
    }

    /// Return the last IPv6 address in this CIDR block.
    pub fn lastAddr(): Ipv6Addr {
        const mask = _.netmask().toU128();
        return Ipv6Addr.fromU128(_.addr.toU128() | (~mask));
    }

    /// Return the immediately enclosing supernet (`prefix_len - 1`), or `null` for `/0`.
    pub fn supernet(): Ipv6Net? {
        if (_.prefix_len == 0) {
            return null;
        }
        const new_len = _.prefix_len - 1;
        return Ipv6Net {
            addr: _.addr.maskPrefix(new_len),
            prefix_len: new_len,
        };
    }

    pub fn eql(other: Ipv6Net): bool {
        return _.prefix_len == other.prefix_len and _.addr.eql(other.addr);
    }
}

/// Tagged IPv4 or IPv6 CIDR network returned by `lookup` and `within`.
pub const IpNet = union(enum) {
    v4: Ipv4Net,
    v6: Ipv6Net,

    pub static fn parse(s: []const u8): MaxMindDbError!IpNet {
        const slash = std.mem.indexOfScalar(u8, s, '/');
        if (idx := slash) {
            const ip_part = s[0..idx];
            const prefix_part = s[idx + 1..];
            const prefix_len = std.fmt.parseInt(u8, prefix_part, 10) catch {
                return MaxMindDbError.InvalidNetwork;
            };
            const ip = try IpAddr.parse(ip_part);
            return switch (ip) {
                .v4 => |a| IpNet { .v4 = try Ipv4Net.init(a, prefix_len) },
                .v6 => |a| IpNet { .v6 = try Ipv6Net.init(a, prefix_len) },
            };
        }
        const ip = try IpAddr.parse(s);
        return switch (ip) {
            .v4 => |a| IpNet { .v4 = try Ipv4Net.init(a, 32) },
            .v6 => |a| IpNet { .v6 = try Ipv6Net.init(a, 128) },
        };
    }

    pub fn prefixLen(): u8 {
        return switch (_.*) {
            .v4 => |n| n.prefix_len,
            .v6 => |n| n.prefix_len,
        };
    }

    pub fn network(): IpAddr {
        return switch (_.*) {
            .v4 => |n| IpAddr { .v4 = n.addr },
            .v6 => |n| IpAddr { .v6 = n.addr },
        };
    }

    /// Returns `true` if `ip` is contained within this CIDR network.
    pub fn containsIp(ip: IpAddr): bool {
        return switch (_.*) {
            .v4 => |n| switch (ip) {
                .v4 => |a| n.contains(a),
                .v6 => false,
            },
            .v6 => |n| switch (ip) {
                .v6 => |a| n.contains(a),
                .v4 => false,
            },
        };
    }

    pub fn eql(other: IpNet): bool {
        return switch (_.*) {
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

    pub fn formatAlloc(alloc: std.mem.Allocator): ![]u8 {
        const ip_str = try _.network().formatAlloc(alloc);
        defer alloc.free(ip_str);
        return try std.fmt.allocPrint(alloc, "{s}/{d}", .{ ip_str, _.prefixLen() });
    }
};
