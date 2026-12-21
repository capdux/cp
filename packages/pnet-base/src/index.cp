// Source: crates.io/pnet_base@0.35.0 (https://github.com/libpnet/libpnet, MIT OR Apache-2.0) | Upstream LOC: 248 -> CP LOC: 250 (100.8%)
//
// Fundamental types and definitions for libpnet: 48-bit Ethernet MAC address
// (`MacAddr`), parser (`fromStr`), formatter (`formatBuf` / `toString`), and
// address classification predicates.

const std = @import("std");

/// The number of bytes in an Ethernet (MAC) address.
pub const ETHER_ADDR_LEN: usize = 6;

/// Structure of a 48-bit Ethernet address as a fixed 6-byte array.
pub const EtherAddr = [ETHER_ADDR_LEN]u8;

const LOCAL_ADDR_BIT: u8 = 0x02;
const MULTICAST_ADDR_BIT: u8 = 0x01;

const HEX_LOWER: []const u8 = "0123456789abcdef";

/// Represents an error which occurred whilst parsing a MAC address.
pub const ParseMacAddrErr = error {
    /// The MAC address has too many components, eg. `00:11:22:33:44:55:66`.
    TooManyComponents,
    /// The MAC address has too few components, eg. `00:11`.
    TooFewComponents,
    /// One of the components contains an invalid value, eg. `00:GG:22:33:44:55`.
    InvalidComponent,
};

/// Human-readable description for a `ParseMacAddrErr`.
pub fn parseMacAddrErrDescription(err: ParseMacAddrErr): []const u8 {
    return switch (err) {
        ParseMacAddrErr.TooManyComponents => "Too many components in a MAC address string",
        ParseMacAddrErr.TooFewComponents => "Too few components in a MAC address string",
        ParseMacAddrErr.InvalidComponent => "Invalid component in a MAC address string",
    };
}

/// A 48-bit Ethernet MAC address.
pub struct MacAddr {
    pub a: u8,
    pub b: u8,
    pub c: u8,
    pub d: u8,
    pub e: u8,
    pub f: u8,

    /// Construct a new `MacAddr` instance from six octets.
    pub static fn new(a: u8, b: u8, c: u8, d: u8, e: u8, f: u8): MacAddr {
        return MacAddr { a: a, b: b, c: c, d: d, e: e, f: f };
    }

    /// Construct an all-zero `MacAddr` instance (`00:00:00:00:00:00`).
    pub static fn zero(): MacAddr {
        return MacAddr { a: 0, b: 0, c: 0, d: 0, e: 0, f: 0 };
    }

    /// Default value is the all-zero MAC address.
    pub static fn default(): MacAddr {
        return MacAddr.zero();
    }

    /// Construct a broadcast `MacAddr` instance (`ff:ff:ff:ff:ff:ff`).
    pub static fn broadcast(): MacAddr {
        return MacAddr { a: 0xff, b: 0xff, c: 0xff, d: 0xff, e: 0xff, f: 0xff };
    }

    /// Construct a `MacAddr` from a 6-byte `EtherAddr` array.
    pub static fn fromOctets(addr: EtherAddr): MacAddr {
        return MacAddr {
            a: addr[0],
            b: addr[1],
            c: addr[2],
            d: addr[3],
            e: addr[4],
            f: addr[5],
        };
    }

    /// Construct a `MacAddr` from a byte slice of length 6.
    pub static fn fromSlice(bytes: []const u8): ParseMacAddrErr!MacAddr {
        if (bytes.len < ETHER_ADDR_LEN) {
            return ParseMacAddrErr.TooFewComponents;
        }
        if (bytes.len > ETHER_ADDR_LEN) {
            return ParseMacAddrErr.TooManyComponents;
        }
        return MacAddr.new(bytes[0], bytes[1], bytes[2], bytes[3], bytes[4], bytes[5]);
    }

    /// Parse a colon-separated hexadecimal MAC address string such as
    /// `"12:34:56:78:90:ab"`.
    pub static fn fromStr(s: []const u8): ParseMacAddrErr!MacAddr {
        let parts: [ETHER_ADDR_LEN]u8 = std.mem.zeroes([ETHER_ADDR_LEN]u8);
        let count: usize = 0;
        let start: usize = 0;
        let idx: usize = 0;

        while (true) {
            const at_end = idx == s.len;
            if (at_end or s[idx] == ':') {
                const seg = s[start..idx];
                if (count == ETHER_ADDR_LEN) {
                    return ParseMacAddrErr.TooManyComponents;
                }
                if (seg.len == 0) {
                    return ParseMacAddrErr.InvalidComponent;
                }
                const parsed = parseHexByte(seg) catch {
                    return ParseMacAddrErr.InvalidComponent;
                };
                parts[count] = parsed;
                count += 1;
                if (at_end) {
                    break;
                }
                start = idx + 1;
            }
            idx += 1;
        }

        if (count == ETHER_ADDR_LEN) {
            return MacAddr.fromOctets(parts);
        }
        return ParseMacAddrErr.TooFewComponents;
    }

    /// Returns `true` if this `MacAddr` is the all-zero address.
    pub fn isZero(): bool {
        return _.eql(MacAddr.zero());
    }

    /// Returns `true` if this `MacAddr` is a universally administered address (UAA).
    pub fn isUniversal(): bool {
        return !_.isLocal();
    }

    /// Returns `true` if this `MacAddr` is a locally administered address (LAA).
    pub fn isLocal(): bool {
        return (_.a & LOCAL_ADDR_BIT) == LOCAL_ADDR_BIT;
    }

    /// Returns `true` if this `MacAddr` is a unicast address.
    pub fn isUnicast(): bool {
        return !_.isMulticast();
    }

    /// Returns `true` if this `MacAddr` is a multicast address.
    pub fn isMulticast(): bool {
        return (_.a & MULTICAST_ADDR_BIT) == MULTICAST_ADDR_BIT;
    }

    /// Returns `true` if this `MacAddr` is the broadcast address.
    pub fn isBroadcast(): bool {
        return _.eql(MacAddr.broadcast());
    }

    /// Returns the six octets that make up this MAC address.
    pub fn octets(): EtherAddr {
        return .{ _.a, _.b, _.c, _.d, _.e, _.f };
    }

    /// Equality comparison with another `MacAddr`.
    pub fn eql(other: MacAddr): bool {
        return _.a == other.a and
            _.b == other.b and
            _.c == other.c and
            _.d == other.d and
            _.e == other.e and
            _.f == other.f;
    }

    /// Equality comparison with a raw 6-byte `EtherAddr`.
    pub fn eqlOctets(other: EtherAddr): bool {
        return _.eql(MacAddr.fromOctets(other));
    }

    /// Lexicographical ordering comparison with another `MacAddr`.
    pub fn cmp(other: MacAddr): std.math.Order {
        const lhs = _.octets();
        const rhs = other.octets();
        return std.mem.order(u8, &lhs, &rhs);
    }

    /// Pack the 6 octets into a big-endian 48-bit integer inside a `u64`.
    pub fn toU64(): u64 {
        return (@as(u64, _.a) << 40) |
            (@as(u64, _.b) << 32) |
            (@as(u64, _.c) << 24) |
            (@as(u64, _.d) << 16) |
            (@as(u64, _.e) << 8) |
            @as(u64, _.f);
    }

    /// Format this MAC address into a caller-supplied 17-byte buffer as
    /// lowercase `"xx:xx:xx:xx:xx:xx"`.
    pub fn formatBuf(buf: *[17]u8): []const u8 {
        const bytes = _.octets();
        for (i of 0..ETHER_ADDR_LEN) {
            const b = bytes[i];
            const pos = i * 3;
            buf[pos] = HEX_LOWER[b >> 4];
            buf[pos + 1] = HEX_LOWER[b & 0x0f];
            if (i < ETHER_ADDR_LEN - 1) {
                buf[pos + 2] = ':';
            }
        }
        return buf[0..17];
    }

    /// Allocate and return the formatted `"xx:xx:xx:xx:xx:xx"` string.
    pub fn toString(alloc: std.mem.Allocator): std.mem.Allocator.Error![]u8 {
        let out = try unsafe { alloc.alloc(u8, 17) };
        let tmp: [17]u8 = undefined;
        const formatted = _.formatBuf(&tmp);
        @memcpy(out, formatted);
        return out;
    }

    /// Write the formatted MAC address to any Zig-style writer.
    pub fn writeTo(writer: anytype): !void {
        let tmp: [17]u8 = undefined;
        const formatted = _.formatBuf(&tmp);
        try writer.writeAll(formatted);
    }
}

/// Parse a 1-or-more hex digit component into a `u8` (rejecting signs/prefixes).
fn parseHexByte(seg: []const u8): ParseMacAddrErr!u8 {
    if (seg.len == 0) {
        return ParseMacAddrErr.InvalidComponent;
    }
    let val: u16 = 0;
    for (i of 0..seg.len) {
        const ch = seg[i];
        const digit: u16 = if (ch >= '0' and ch <= '9')
            @as(u16, ch - '0')
        else if (ch >= 'a' and ch <= 'f')
            @as(u16, ch - 'a' + 10)
        else if (ch >= 'A' and ch <= 'F')
            @as(u16, ch - 'A' + 10)
        else
            return ParseMacAddrErr.InvalidComponent;
        val = (val << 4) | digit;
        if (val > 0xff) {
            return ParseMacAddrErr.InvalidComponent;
        }
    }
    return @intCast(val);
}
