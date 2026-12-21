// Source: crates.io/mac_address@1.2.2 (https://github.com/repnop/mac_address, MIT OR Apache-2.0) | Upstream LOC: 629 -> CP LOC: 702 (111.6%)
//
// `mac-address` provides a cross-platform way to represent, parse, format,
// inspect, and retrieve the 6-byte IEEE 802.3 MAC address of network hardware.
//
// Ported 1:1 from `crates.io/mac_address` v1.2.2 (`src/lib.rs`, `src/linux.rs`,
// `src/windows.rs`, `src/iter/`).

const std = @import("std");
import {
    DEFAULT_SYSFS_NET_DIR,
    InterfaceMac,
    MacAddressIterator,
    collectInterfacesFromDir,
    getIfnameFromDir,
    getMacFromDir,
    isLoopbackName,
    parseSysfsAddressContent,
    readInterfaceMacFromDir,
} from "./os.cp";

pub {
    DEFAULT_SYSFS_NET_DIR,
    InterfaceMac,
    MacAddressIterator,
    collectInterfacesFromDir,
    getIfnameFromDir,
    getMacFromDir,
    isLoopbackName,
    parseSysfsAddressContent,
    readInterfaceMacFromDir,
};

// ============================================================================
// Error Types
// ============================================================================

/// Possible errors when attempting to retrieve a MAC address from the OS.
pub const MacAddressError = error{
    /// Signifies an internal OS API error has occurred.
    InternalError,
};

/// Human-readable description of `MacAddressError` (mirrors `Display`).
pub fn macAddressErrorMessage(err: MacAddressError): []const u8 {
    return switch (err) {
        MacAddressError.InternalError => "Internal API error",
    };
}

/// An error that may occur when parsing a MAC address string.
pub const MacParseError = error{
    /// Parsing of the MAC address contained an invalid hexadecimal digit or separator.
    InvalidDigit,
    /// The MAC address string did not have a valid length or non-ASCII bytes.
    InvalidLength,
};

/// Human-readable description of `MacParseError` (mirrors `Display`).
pub fn macParseErrorMessage(err: MacParseError): []const u8 {
    return switch (err) {
        MacParseError.InvalidDigit => "invalid digit",
        MacParseError.InvalidLength => "invalid length",
    };
}

// ============================================================================
// Formatting Options
// ============================================================================

/// Output format styles for `MacAddress`.
pub enum MacFormat {
    /// Canonical uppercase colon-separated: `00:11:22:33:44:55` (upstream `Display` default)
    colon_upper,
    /// Lowercase colon-separated: `00:11:22:33:44:55`
    colon_lower,
    /// Uppercase hyphen-separated (IEEE 802 canonical): `00-11-22-33-44-55`
    hyphen_upper,
    /// Lowercase hyphen-separated: `00-11-22-33-44-55`
    hyphen_lower,
    /// Uppercase Cisco dot notation: `0011.2233.4455`
    dot_upper,
    /// Lowercase Cisco dot notation: `0011.2233.4455`
    dot_lower,
    /// Uppercase raw 12 hex digits: `001122334455`
    raw_upper,
    /// Lowercase raw 12 hex digits: `001122334455`
    raw_lower,
}

// ============================================================================
// Internal Hex Helpers
// ============================================================================

const HEX_UPPER: []const u8 = "0123456789ABCDEF";
const HEX_LOWER: []const u8 = "0123456789abcdef";

fn hexVal(ch: u8): u8? {
    if (ch >= '0' && ch <= '9') {
        return ch - '0';
    }
    if (ch >= 'a' && ch <= 'f') {
        return ch - 'a' + 10;
    }
    if (ch >= 'A' && ch <= 'F') {
        return ch - 'A' + 10;
    }
    return null;
}

fn parseHexByte(hi_ch: u8, lo_ch: u8): u8 ! MacParseError {
    const hi = hexVal(hi_ch) orelse return MacParseError.InvalidDigit;
    const lo = hexVal(lo_ch) orelse return MacParseError.InvalidDigit;
    return (hi << 4) | lo;
}

fn isAllAscii(s: []const u8): bool {
    for (i of 0..s.len) {
        if (s[i] >= 0x80) {
            return false;
        }
    }
    return true;
}

// ============================================================================
// MacAddress Core Type
// ============================================================================

/// Contains the 6 individual bytes of an IEEE 802.3 EUI-48 MAC address.
pub struct MacAddress {
    pub bytes: [6]u8,

    /// Creates a new `MacAddress` from the given 6 bytes.
    pub static fn init(raw: [6]u8): MacAddress {
        return MacAddress { bytes: raw };
    }

    /// Creates the all-zero (nil) MAC address `00:00:00:00:00:00`.
    pub static fn default(): MacAddress {
        return MacAddress { bytes: [ 0, 0, 0, 0, 0, 0 ] };
    }

    /// Alias for `default()`: all-zero MAC address `00:00:00:00:00:00`.
    pub static fn nil(): MacAddress {
        return MacAddress.default();
    }

    /// Creates the Ethernet broadcast MAC address `FF:FF:FF:FF:FF:FF`.
    pub static fn broadcast(): MacAddress {
        return MacAddress { bytes: [ 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF ] };
    }

    /// Creates a `MacAddress` from a 6-byte slice.
    pub static fn fromSlice(slice: []const u8): MacAddress ! MacParseError {
        if (slice.len != 6) {
            return MacParseError.InvalidLength;
        }
        return MacAddress {
            bytes: [ slice[0], slice[1], slice[2], slice[3], slice[4], slice[5] ],
        };
    }

    /// Creates a `MacAddress` from the lower 48 bits of a big-endian `u64`.
    pub static fn fromU64(val: u64): MacAddress {
        return MacAddress {
            bytes: [
                @intCast((val >> 40) & 0xFF),
                @intCast((val >> 32) & 0xFF),
                @intCast((val >> 24) & 0xFF),
                @intCast((val >> 16) & 0xFF),
                @intCast((val >> 8) & 0xFF),
                @intCast(val & 0xFF),
            ],
        };
    }

    /// Converts this `MacAddress` into a 48-bit big-endian integer inside `u64`.
    pub fn toU64(): u64 {
        return ((_.bytes[0] as u64) << 40) |
            ((_.bytes[1] as u64) << 32) |
            ((_.bytes[2] as u64) << 24) |
            ((_.bytes[3] as u64) << 16) |
            ((_.bytes[4] as u64) << 8) |
            (_.bytes[5] as u64);
    }

    /// Parse a MAC address string in upstream `FromStr` format:
    /// - 17-character colon or hyphen separated: `00:11:22:33:44:55` or `00-11-22-33-44-55`
    /// - 12-character raw hexadecimal: `001122334455`
    pub static fn parse(input: []const u8): MacAddress ! MacParseError {
        if (!isAllAscii(input)) {
            return MacParseError.InvalidLength;
        }

        let out: [6]u8 = [ 0, 0, 0, 0, 0, 0 ];

        if (input.len == 17) {
            for (i of 0..6) {
                const pos = i * 3;
                if (i > 0) {
                    const sep = input[pos - 1];
                    if (sep != ':' && sep != '-') {
                        return MacParseError.InvalidDigit;
                    }
                }
                out[i] = try parseHexByte(input[pos], input[pos + 1]);
            }
            return MacAddress.init(out);
        }

        if (input.len == 12) {
            for (i of 0..6) {
                const pos = i * 2;
                out[i] = try parseHexByte(input[pos], input[pos + 1]);
            }
            return MacAddress.init(out);
        }

        return MacParseError.InvalidLength;
    }

    /// Parse a MAC address string in any common format, including Cisco dot notation
    /// (`0011.2233.4455`), colon-separated, hyphen-separated, or raw 12 hex digits.
    pub static fn parseFlexible(input: []const u8): MacAddress ! MacParseError {
        if (!isAllAscii(input)) {
            return MacParseError.InvalidLength;
        }

        if (input.len == 14 && input[4] == '.' && input[9] == '.') {
            let out: [6]u8 = [ 0, 0, 0, 0, 0, 0 ];
            out[0] = try parseHexByte(input[0], input[1]);
            out[1] = try parseHexByte(input[2], input[3]);
            out[2] = try parseHexByte(input[5], input[6]);
            out[3] = try parseHexByte(input[7], input[8]);
            out[4] = try parseHexByte(input[10], input[11]);
            out[5] = try parseHexByte(input[12], input[13]);
            return MacAddress.init(out);
        }

        return MacAddress.parse(input);
    }

    /// Returns a copy of the 6-byte MAC address array.
    pub fn getBytes(): [6]u8 {
        return _.bytes;
    }

    /// Returns a read-only slice view of the 6 bytes.
    pub fn asSlice(*_): []const u8 {
        return &_.bytes;
    }

    /// Format into caller-provided 17-byte buffer as uppercase colon-separated
    /// (`XX:XX:XX:XX:XX:XX`), matching upstream `Display`.
    pub fn formatBuf(buf: *[17]u8): []const u8 {
        return _.formatWithBuf(.colon_upper, buf);
    }

    /// Format into caller-provided 17-byte buffer using the specified `MacFormat`.
    pub fn formatWithBuf(fmt_kind: MacFormat, buf: *[17]u8): []const u8 {
        const table = switch (fmt_kind) {
            .colon_upper, .hyphen_upper, .dot_upper, .raw_upper => HEX_UPPER,
            .colon_lower, .hyphen_lower, .dot_lower, .raw_lower => HEX_LOWER,
        };

        switch (fmt_kind) {
            .colon_upper, .colon_lower, .hyphen_upper, .hyphen_lower => {
                const sep: u8 = if (fmt_kind == .colon_upper || fmt_kind == .colon_lower) ':' else '-';
                for (i of 0..6) {
                    const b = _.bytes[i];
                    const pos = i * 3;
                    buf.*[pos] = table[(b >> 4) & 0x0F];
                    buf.*[pos + 1] = table[b & 0x0F];
                    if (i < 5) {
                        buf.*[pos + 2] = sep;
                    }
                }
                return buf.*[0..17];
            },
            .dot_upper, .dot_lower => {
                let idx: usize = 0;
                for (i of 0..6) {
                    const b = _.bytes[i];
                    buf.*[idx] = table[(b >> 4) & 0x0F];
                    buf.*[idx + 1] = table[b & 0x0F];
                    idx += 2;
                    if (i == 1 || i == 3) {
                        buf.*[idx] = '.';
                        idx += 1;
                    }
                }
                return buf.*[0..14];
            },
            .raw_upper, .raw_lower => {
                for (i of 0..6) {
                    const b = _.bytes[i];
                    buf.*[i * 2] = table[(b >> 4) & 0x0F];
                    buf.*[i * 2 + 1] = table[b & 0x0F];
                }
                return buf.*[0..12];
            },
        }
    }

    /// Allocate and return the canonical uppercase colon-separated string (`XX:XX:XX:XX:XX:XX`).
    pub fn toString(alloc: std.mem.Allocator): ![]u8 {
        return _.toStringWith(alloc, .colon_upper);
    }

    /// Allocate and return a formatted string using the requested `MacFormat`.
    pub fn toStringWith(alloc: std.mem.Allocator, fmt_kind: MacFormat): ![]u8 {
        let buf: [17]u8 = undefined;
        const formatted = _.formatWithBuf(fmt_kind, &buf);
        return unsafe { alloc.dupe(u8, formatted) };
    }

    /// Equality comparison with another `MacAddress`.
    pub fn eql(other: MacAddress): bool {
        for (i of 0..6) {
            if (_.bytes[i] != other.bytes[i]) {
                return false;
            }
        }
        return true;
    }

    /// Lexicographical ordering comparison with another `MacAddress`.
    pub fn order(other: MacAddress): std.math.Order {
        for (i of 0..6) {
            if (_.bytes[i] < other.bytes[i]) { return .lt; }
            if (_.bytes[i] > other.bytes[i]) { return .gt; }
        }
        return .eq;
    }

    /// Compute a 64-bit hash of the MAC address bytes.
    pub fn hash(): u64 {
        const raw = _.bytes;
        return std.hash.Wyhash.hash(0, &raw);
    }

    /// Returns true if all 6 bytes are zero (`00:00:00:00:00:00`).
    pub fn isNil(): bool {
        for (i of 0..6) {
            if (_.bytes[i] != 0) {
                return false;
            }
        }
        return true;
    }

    /// Returns true if all 6 bytes are `0xFF` (`FF:FF:FF:FF:FF:FF`).
    pub fn isBroadcast(): bool {
        for (i of 0..6) {
            if (_.bytes[i] != 0xFF) {
                return false;
            }
        }
        return true;
    }

    /// Returns true if the I/G (multicast) bit (bit 0 of byte 0) is set.
    pub fn isMulticast(): bool {
        return (_.bytes[0] & 0x01) != 0;
    }

    /// Returns true if this is a unicast address (bit 0 of byte 0 is 0).
    pub fn isUnicast(): bool {
        return (_.bytes[0] & 0x01) == 0;
    }

    /// Returns true if the U/L (local) bit (bit 1 of byte 0) is set.
    pub fn isLocallyAdministered(): bool {
        return (_.bytes[0] & 0x02) != 0;
    }

    /// Returns true if this is a universally administered (OUI-assigned) address.
    pub fn isUniversallyAdministered(): bool {
        return (_.bytes[0] & 0x02) == 0;
    }

    /// Returns the 3-byte Organizationally Unique Identifier (OUI).
    pub fn oui(): [3]u8 {
        return [ _.bytes[0], _.bytes[1], _.bytes[2] ];
    }

    /// Returns the 3-byte Network Interface Controller (NIC) specific bytes.
    pub fn nic(): [3]u8 {
        return [ _.bytes[3], _.bytes[4], _.bytes[5] ];
    }

    /// Convert this 48-bit MAC address to an IEEE EUI-64 identifier (inserting `FF:FE`).
    pub fn toEui64(): [8]u8 {
        return [
            _.bytes[0],
            _.bytes[1],
            _.bytes[2],
            0xFF,
            0xFE,
            _.bytes[3],
            _.bytes[4],
            _.bytes[5],
        ];
    }

    /// Derive the RFC 4291 IPv6 link-local address (`fe80::/64` + Modified EUI-64).
    pub fn toIpv6LinkLocal(): [16]u8 {
        return [
            0xFE, 0x80, 0x00, 0x00,
            0x00, 0x00, 0x00, 0x00,
            _.bytes[0] ^ 0x02,
            _.bytes[1],
            _.bytes[2],
            0xFF,
            0xFE,
            _.bytes[3],
            _.bytes[4],
            _.bytes[5],
        ];
    }
}

// ============================================================================
// Top-Level OS Lookup Functions (mirrors `src/lib.rs`)
// ============================================================================

/// Retrieves the MAC address of the first network device containing one,
/// ignoring local-loopback.
pub fn getMacAddress(alloc: std.mem.Allocator): (MacAddress?) ! MacAddressError {
    return getMacFromDir(alloc, DEFAULT_SYSFS_NET_DIR, null);
}

/// Attempts to look up the MAC address of an interface via its OS name.
pub fn macAddressByName(
    alloc: std.mem.Allocator,
    name: []const u8,
): (MacAddress?) ! MacAddressError {
    return getMacFromDir(alloc, DEFAULT_SYSFS_NET_DIR, name);
}

/// Attempts to look up the interface name via its MAC address.
/// Caller owns the returned slice and must free it with `alloc`.
pub fn nameByMacAddress(
    alloc: std.mem.Allocator,
    mac: MacAddress,
): (([]u8)?) ! MacAddressError {
    return getIfnameFromDir(alloc, DEFAULT_SYSFS_NET_DIR, mac);
}
