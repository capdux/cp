// IPv4/IPv6 address types, Family, RFC 4291/5952 parsing & formatting, and bitmask helpers
// Mirrors crates.io/cidr@0.3.2 src/address.rs, src/family.rs, src/internal_traits.rs
const std = @import("std");

/// Represents the address family of an IP address or network.
pub enum Family {
    Ipv4,
    Ipv6,

    /// Bit length of an address in this family (32 for IPv4, 128 for IPv6).
    pub fn len() -> u8 {
        return switch (_.*) {
            .Ipv4 => 32,
            .Ipv6 => 128,
        };
    }

    /// The unspecified (all-zero) address of this family.
    pub fn unspecifiedAddress() -> IpAddr {
        return switch (_.*) {
            .Ipv4 => IpAddr { .V4 = Ipv4Addr.UNSPECIFIED },
            .Ipv6 => IpAddr { .V6 = Ipv6Addr.UNSPECIFIED },
        };
    }

    /// The loopback address (`127.0.0.1` or `::1`) of this family.
    pub fn loopbackAddress() -> IpAddr {
        return switch (_.*) {
            .Ipv4 => IpAddr { .V4 = Ipv4Addr.LOCALHOST },
            .Ipv6 => IpAddr { .V6 = Ipv6Addr.LOCALHOST },
        };
    }
}

/// IPv4 address stored as 4 octets in network byte order.
pub struct Ipv4Addr {
    bytes: [4]u8,

    pub const UNSPECIFIED: Ipv4Addr = Ipv4Addr { bytes: [0, 0, 0, 0] };
    pub const LOCALHOST: Ipv4Addr = Ipv4Addr { bytes: [127, 0, 0, 1] };
    pub const BROADCAST: Ipv4Addr = Ipv4Addr { bytes: [255, 255, 255, 255] };

    pub static fn new(a: u8, b: u8, c: u8, d: u8) -> Ipv4Addr {
        return Ipv4Addr { bytes: [a, b, c, d] };
    }

    pub static fn fromOctets(octets_in: [4]u8) -> Ipv4Addr {
        return Ipv4Addr { bytes: octets_in };
    }

    pub static fn fromBits(bits: u32) -> Ipv4Addr {
        return Ipv4Addr {
            bytes: [
                @truncate(bits >> 24),
                @truncate(bits >> 16),
                @truncate(bits >> 8),
                @truncate(bits),
            ],
        };
    }

    pub fn octets() -> [4]u8 {
        return _.bytes;
    }

    pub fn toBits() -> u32 {
        return (@as(u32, _.bytes[0]) << 24) |
            (@as(u32, _.bytes[1]) << 16) |
            (@as(u32, _.bytes[2]) << 8) |
            @as(u32, _.bytes[3]);
    }

    pub fn isUnspecified() -> bool {
        return _.toBits() == 0;
    }

    pub fn isLoopback() -> bool {
        return _.bytes[0] == 127;
    }

    pub fn isPrivate() -> bool {
        if (_.bytes[0] == 10) return true;
        if (_.bytes[0] == 172 and _.bytes[1] >= 16 and _.bytes[1] <= 31) return true;
        if (_.bytes[0] == 192 and _.bytes[1] == 168) return true;
        return false;
    }

    pub fn isLinkLocal() -> bool {
        return _.bytes[0] == 169 and _.bytes[1] == 254;
    }

    pub fn isMulticast() -> bool {
        return _.bytes[0] >= 224 and _.bytes[0] <= 239;
    }

    pub fn isBroadcast() -> bool {
        return _.toBits() == 0xffffffff;
    }

    pub fn isDocumentation() -> bool {
        if (_.bytes[0] == 192 and _.bytes[1] == 0 and _.bytes[2] == 2) return true;
        if (_.bytes[0] == 198 and _.bytes[1] == 51 and _.bytes[2] == 100) return true;
        if (_.bytes[0] == 203 and _.bytes[1] == 0 and _.bytes[2] == 113) return true;
        return false;
    }

    pub fn toIpv6Mapped() -> Ipv6Addr {
        return Ipv6Addr {
            bytes: [
                0, 0, 0, 0, 0, 0, 0, 0,
                0, 0, 0xff, 0xff,
                _.bytes[0], _.bytes[1], _.bytes[2], _.bytes[3],
            ],
        };
    }

    pub fn toIpv6Compatible() -> Ipv6Addr {
        return Ipv6Addr {
            bytes: [
                0, 0, 0, 0, 0, 0, 0, 0,
                0, 0, 0, 0,
                _.bytes[0], _.bytes[1], _.bytes[2], _.bytes[3],
            ],
        };
    }

    pub fn eql(other: Ipv4Addr) -> bool {
        return _.toBits() == other.toBits();
    }

    pub fn order(other: Ipv4Addr) -> std.math.Order {
        return std.math.order(_.toBits(), other.toBits());
    }

    /// Format IPv4 address into a caller-provided buffer (max 15 bytes).
    pub fn formatBuf(buf: []u8) -> []const u8 {
        return std.fmt.bufPrint(buf, "{d}.{d}.{d}.{d}", .{
            _.bytes[0],
            _.bytes[1],
            _.bytes[2],
            _.bytes[3],
        }) catch "";
    }

    /// Strict RFC dotted-quad IPv4 parser (rejects leading zeros like `01`).
    pub static fn parse(s: []const u8) -> Ipv4Addr? {
        if (s.len < 7 or s.len > 15) return null;
        let out: [4]u8 = [0, 0, 0, 0];
        let part_idx: usize = 0;
        let i: usize = 0;

        while (part_idx < 4) {
            if (i >= s.len) return null;
            const start = i;
            let val: u32 = 0;
            let digits: usize = 0;
            while (i < s.len and s[i] != '.') {
                const ch = s[i];
                if (ch < '0' or ch > '9') return null;
                if (digits > 0 and s[start] == '0') return null; // no leading zeros
                val = val * 10 + @as(u32, ch - '0');
                if (val > 255) return null;
                digits += 1;
                i += 1;
            }
            if (digits == 0) return null;
            out[part_idx] = @intCast(val);
            part_idx += 1;
            if (part_idx < 4) {
                if (i >= s.len or s[i] != '.') return null;
                i += 1;
            }
        }
        if (i != s.len) return null;
        return Ipv4Addr { bytes: out };
    }
}

/// IPv6 address stored as 16 octets in network byte order.
pub struct Ipv6Addr {
    bytes: [16]u8,

    pub const UNSPECIFIED: Ipv6Addr = Ipv6Addr {
        bytes: [0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0],
    };
    pub const LOCALHOST: Ipv6Addr = Ipv6Addr {
        bytes: [0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 1],
    };

    pub static fn new(a: u16, b: u16, c: u16, d: u16, e: u16, f: u16, g: u16, h: u16) -> Ipv6Addr {
        return Ipv6Addr.fromSegments([a, b, c, d, e, f, g, h]);
    }

    pub static fn fromOctets(octets_in: [16]u8) -> Ipv6Addr {
        return Ipv6Addr { bytes: octets_in };
    }

    pub static fn fromSegments(segs: [8]u16) -> Ipv6Addr {
        let out: [16]u8 = undefined;
        for (i of 0..8) {
            out[i * 2] = @truncate(segs[i] >> 8);
            out[i * 2 + 1] = @truncate(segs[i]);
        }
        return Ipv6Addr { bytes: out };
    }

    pub static fn fromBits(bits: u128) -> Ipv6Addr {
        let out: [16]u8 = undefined;
        for (i of 0..16) {
            const shift: u7 = @intCast((15 - i) * 8);
            out[i] = @truncate(bits >> shift);
        }
        return Ipv6Addr { bytes: out };
    }

    pub fn octets() -> [16]u8 {
        return _.bytes;
    }

    pub fn segments() -> [8]u16 {
        let segs: [8]u16 = undefined;
        for (i of 0..8) {
            segs[i] = (@as(u16, _.bytes[i * 2]) << 8) | @as(u16, _.bytes[i * 2 + 1]);
        }
        return segs;
    }

    pub fn toBits() -> u128 {
        let acc: u128 = 0;
        for (i of 0..16) {
            acc = (acc << 8) | @as(u128, _.bytes[i]);
        }
        return acc;
    }

    pub fn isUnspecified() -> bool {
        return _.toBits() == 0;
    }

    pub fn isLoopback() -> bool {
        return _.toBits() == 1;
    }

    pub fn isMulticast() -> bool {
        return _.bytes[0] == 0xff;
    }

    pub fn isUniqueLocal() -> bool {
        return (_.bytes[0] & 0xfe) == 0xfc;
    }

    pub fn isUnicastLinkLocal() -> bool {
        return _.bytes[0] == 0xfe and (_.bytes[1] & 0xc0) == 0x80;
    }

    pub fn toIpv4Mapped() -> Ipv4Addr? {
        const segs = _.segments();
        if (segs[0] == 0 and segs[1] == 0 and segs[2] == 0 and segs[3] == 0 and segs[4] == 0 and segs[5] == 0xffff) {
            return Ipv4Addr.new(_.bytes[12], _.bytes[13], _.bytes[14], _.bytes[15]);
        }
        return null;
    }

    pub fn eql(other: Ipv6Addr) -> bool {
        return _.toBits() == other.toBits();
    }

    pub fn order(other: Ipv6Addr) -> std.math.Order {
        return std.math.order(_.toBits(), other.toBits());
    }

    /// Format IPv6 address in canonical RFC 5952 compressed form into `buf` (max 45 bytes).
    pub fn formatBuf(buf: []u8) -> []const u8 {
        const segs = _.segments();

        // Special IPv4-mapped form `::ffff:a.b.c.d`
        if (v4 := _.toIpv4Mapped()) {
            let v4buf: [16]u8 = undefined;
            const v4s = v4.formatBuf(&v4buf);
            return std.fmt.bufPrint(buf, "::ffff:{s}", .{v4s}) catch "";
        }

        // Find longest run of >= 2 consecutive zero segments
        let best_start: usize = 8;
        let best_len: usize = 0;
        let cur_start: usize = 0;
        let cur_len: usize = 0;
        for (i of 0..8) {
            if (segs[i] == 0) {
                if (cur_len == 0) cur_start = i;
                cur_len += 1;
                if (cur_len > best_len) {
                    best_len = cur_len;
                    best_start = cur_start;
                }
            } else {
                cur_len = 0;
            }
        }
        if (best_len < 2) {
            best_start = 8;
            best_len = 0;
        }

        let pos: usize = 0;
        let idx: usize = 0;
        while (idx < 8) {
            if (idx == best_start) {
                if (pos + 2 > buf.len) return "";
                buf[pos] = ':';
                buf[pos + 1] = ':';
                pos += 2;
                idx += best_len;
                continue;
            }
            if (idx > 0 and idx != best_start + best_len) {
                if (pos + 1 > buf.len) return "";
                buf[pos] = ':';
                pos += 1;
            }
            const written = std.fmt.bufPrint(buf[pos..], "{x}", .{segs[idx]}) catch return "";
            pos += written.len;
            idx += 1;
        }
        return buf[0..pos];
    }

    /// Parse an RFC 4291 IPv6 address (supports `::` compression and embedded IPv4 tail).
    pub static fn parse(s: []const u8) -> Ipv6Addr? {
        if (s.len < 2 or s.len > 45) return null;

        let head: [8]u16 = [0, 0, 0, 0, 0, 0, 0, 0];
        let tail: [8]u16 = [0, 0, 0, 0, 0, 0, 0, 0];
        let head_len: usize = 0;
        let tail_len: usize = 0;
        let seen_double_colon = false;

        let i: usize = 0;
        if (s[0] == ':') {
            if (s.len < 2 or s[1] != ':') return null;
            seen_double_colon = true;
            i = 2;
            if (i == s.len) {
                return Ipv6Addr.UNSPECIFIED;
            }
        }

        while (i < s.len) {
            // Check if the remainder contains a '.' (embedded IPv4 tail)
            let has_dot = false;
            let scan = i;
            while (scan < s.len) {
                if (s[scan] == '.') {
                    has_dot = true;
                    break;
                }
                if (s[scan] == ':') break;
                scan += 1;
            }

            if (has_dot) {
                const v4 = Ipv4Addr.parse(s[i..]) orelse return null;
                const hi: u16 = (@as(u16, v4.bytes[0]) << 8) | @as(u16, v4.bytes[1]);
                const lo: u16 = (@as(u16, v4.bytes[2]) << 8) | @as(u16, v4.bytes[3]);
                if (seen_double_colon) {
                    if (tail_len + 2 > 8) return null;
                    tail[tail_len] = hi;
                    tail[tail_len + 1] = lo;
                    tail_len += 2;
                } else {
                    if (head_len + 2 > 8) return null;
                    head[head_len] = hi;
                    head[head_len + 1] = lo;
                    head_len += 2;
                }
                i = s.len;
                break;
            }

            // Parse 1..4 hex digits
            let val: u32 = 0;
            let digits: usize = 0;
            while (i < s.len and s[i] != ':') {
                const d = hexVal(s[i]) orelse return null;
                if (digits >= 4) return null;
                val = (val << 4) | @as(u32, d);
                digits += 1;
                i += 1;
            }
            if (digits == 0) return null;

            if (seen_double_colon) {
                if (tail_len >= 8) return null;
                tail[tail_len] = @intCast(val);
                tail_len += 1;
            } else {
                if (head_len >= 8) return null;
                head[head_len] = @intCast(val);
                head_len += 1;
            }

            if (i < s.len) {
                // Must be ':'
                if (s[i] != ':') return null;
                i += 1;
                if (i >= s.len) return null; // trailing single ':'
                if (s[i] == ':') {
                    if (seen_double_colon) return null; // only one '::' allowed
                    seen_double_colon = true;
                    i += 1;
                    if (i == s.len) break;
                }
            }
        }

        let segs: [8]u16 = [0, 0, 0, 0, 0, 0, 0, 0];
        if (seen_double_colon) {
            if (head_len + tail_len >= 8) return null;
            for (k of 0..head_len) {
                segs[k] = head[k];
            }
            const tail_start = 8 - tail_len;
            for (k of 0..tail_len) {
                segs[tail_start + k] = tail[k];
            }
        } else {
            if (head_len != 8) return null;
            segs = head;
        }
        return Ipv6Addr.fromSegments(segs);
    }
}

fn hexVal(ch: u8) -> u8? {
    if (ch >= '0' and ch <= '9') return ch - '0';
    if (ch >= 'a' and ch <= 'f') return ch - 'a' + 10;
    if (ch >= 'A' and ch <= 'F') return ch - 'A' + 10;
    return null;
}

/// Combined IPv4 or IPv6 address (mirrors `core::net::IpAddr`).
pub const IpAddr = union(enum) {
    V4: Ipv4Addr,
    V6: Ipv6Addr,

    pub fn family() -> Family {
        return switch (_.*) {
            .V4 => Family.Ipv4,
            .V6 => Family.Ipv6,
        };
    }

    pub fn isIpv4() -> bool {
        return _.* == .V4;
    }

    pub fn isIpv6() -> bool {
        return _.* == .V6;
    }

    pub fn isUnspecified() -> bool {
        return switch (_.*) {
            .V4 => |v| v.isUnspecified(),
            .V6 => |v| v.isUnspecified(),
        };
    }

    pub fn isLoopback() -> bool {
        return switch (_.*) {
            .V4 => |v| v.isLoopback(),
            .V6 => |v| v.isLoopback(),
        };
    }

    pub fn eql(other: IpAddr) -> bool {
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

    pub fn order(other: IpAddr) -> std.math.Order {
        return switch (_.*) {
            .V4 => |a| switch (other) {
                .V4 => |b| a.order(b),
                .V6 => std.math.Order.lt,
            },
            .V6 => |a| switch (other) {
                .V4 => std.math.Order.gt,
                .V6 => |b| a.order(b),
            },
        };
    }

    pub fn formatBuf(buf: []u8) -> []const u8 {
        return switch (_.*) {
            .V4 => |v| v.formatBuf(buf),
            .V6 => |v| v.formatBuf(buf),
        };
    }

    pub static fn parse(s: []const u8) -> IpAddr? {
        if (v4 := Ipv4Addr.parse(s)) {
            return IpAddr { .V4 = v4 };
        }
        if (v6 := Ipv6Addr.parse(s)) {
            return IpAddr { .V6 = v6 };
        }
        return null;
    }
};

// ============================================================================
// Prefix / Host Bitmask Arithmetic for IPv4 (u32) and IPv6 (u128)
// ============================================================================

/// Network prefix mask for IPv4 (`prefix_len` in `0..=32`).
pub fn v4PrefixMask(prefix_len: u8) -> u32 {
    if (prefix_len == 0) return 0;
    if (prefix_len >= 32) return 0xffffffff;
    const shift: u5 = @intCast(32 - prefix_len);
    return ~@as(u32, 0) << shift;
}

/// Host mask (inverse of prefix mask) for IPv4 (`prefix_len` in `0..=32`).
pub fn v4HostMask(prefix_len: u8) -> u32 {
    return ~v4PrefixMask(prefix_len);
}

/// Network prefix mask for IPv6 (`prefix_len` in `0..=128`).
pub fn v6PrefixMask(prefix_len: u8) -> u128 {
    if (prefix_len == 0) return 0;
    if (prefix_len >= 128) return ~@as(u128, 0);
    const shift: u7 = @intCast(128 - prefix_len);
    return ~@as(u128, 0) << shift;
}

/// Host mask (inverse of prefix mask) for IPv6 (`prefix_len` in `0..=128`).
pub fn v6HostMask(prefix_len: u8) -> u128 {
    return ~v6PrefixMask(prefix_len);
}

pub fn v4NetworkAddress(addr: Ipv4Addr, prefix_len: u8) -> Ipv4Addr {
    return Ipv4Addr.fromBits(addr.toBits() & v4PrefixMask(prefix_len));
}

pub fn v4LastAddress(addr: Ipv4Addr, prefix_len: u8) -> Ipv4Addr {
    return Ipv4Addr.fromBits(addr.toBits() | v4HostMask(prefix_len));
}

pub fn v4HasHostBits(addr: Ipv4Addr, prefix_len: u8) -> bool {
    return (addr.toBits() & v4HostMask(prefix_len)) != 0;
}

pub fn v6NetworkAddress(addr: Ipv6Addr, prefix_len: u8) -> Ipv6Addr {
    return Ipv6Addr.fromBits(addr.toBits() & v6PrefixMask(prefix_len));
}

pub fn v6LastAddress(addr: Ipv6Addr, prefix_len: u8) -> Ipv6Addr {
    return Ipv6Addr.fromBits(addr.toBits() | v6HostMask(prefix_len));
}

pub fn v6HasHostBits(addr: Ipv6Addr, prefix_len: u8) -> bool {
    return (addr.toBits() & v6HostMask(prefix_len)) != 0;
}

/// Parse a decimal network prefix length (0..=max_len) strictly (no leading '+', '-', whitespace).
pub fn parsePrefixLen(s: []const u8) -> u8? {
    if (s.len == 0 or s.len > 3) return null;
    let val: u16 = 0;
    for (ch of s) {
        if (ch < '0' or ch > '9') return null;
        val = val * 10 + @as(u16, ch - '0');
        if (val > 255) return null;
    }
    return @intCast(val);
}
