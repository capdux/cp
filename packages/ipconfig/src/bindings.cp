// Windows IP Helper API (`iphlpapi.dll`) constants and ABI structures mirroring `ipconfig/src/bindings.rs`.

const std = @import("std");

pub const AF_UNSPEC: u32 = 0;
pub const AF_INET: u16 = 2;
pub const AF_INET6: u16 = 23;

pub const ERROR_SUCCESS: u32 = 0;
pub const ERROR_BUFFER_OVERFLOW: u32 = 111;
pub const ERROR_NO_DATA: u32 = 232;
pub const ERROR_NOT_ENOUGH_MEMORY: u32 = 8;

pub const GAA_FLAG_SKIP_UNICAST: u32 = 0x0001;
pub const GAA_FLAG_SKIP_ANYCAST: u32 = 0x0002;
pub const GAA_FLAG_SKIP_MULTICAST: u32 = 0x0004;
pub const GAA_FLAG_SKIP_DNS_SERVER: u32 = 0x0008;
pub const GAA_FLAG_INCLUDE_PREFIX: u32 = 0x0010;
pub const GAA_FLAG_SKIP_FRIENDLY_NAME: u32 = 0x0020;
pub const GAA_FLAG_INCLUDE_WINS_INFO: u32 = 0x0040;
pub const GAA_FLAG_INCLUDE_GATEWAYS: u32 = 0x0080;
pub const GAA_FLAG_INCLUDE_ALL_INTERFACES: u32 = 0x0100;
pub const GAA_FLAG_INCLUDE_ALL_COMPARTMENTS: u32 = 0x0200;
pub const GAA_FLAG_INCLUDE_TUNNEL_BINDINGORDER: u32 = 0x0400;

pub const MAX_ADAPTER_ADDRESS_LENGTH: usize = 8;
pub const MAX_DHCPV6_DUID_LENGTH: usize = 130;
pub const MAX_DNS_SUFFIX_STRING_LENGTH: usize = 256;

/// Recommended initial buffer size (16 KB) for `GetAdaptersAddresses`.
pub const INITIAL_ADAPTER_BUFFER_SIZE: usize = 16384;

pub const E_FILE_NOT_FOUND_HRESULT: i32 = @bitCast(@as(u32, 0x80070002));

/// IPv4 or IPv6 address representation.
pub enum IpAddrKind {
    V4,
    V6,
}

pub struct IpAddr {
    pub kind: IpAddrKind,
    pub v4: [4]u8,
    pub v6: [16]u8,

    pub static fn ipv4(a: u8, b: u8, c: u8, d: u8): IpAddr {
        return .{ .kind = .V4, .v4 = .{ a, b, c, d }, .v6 = std.mem.zeroes([16]u8) };
    }

    pub static fn ipv6(bytes: [16]u8): IpAddr {
        return .{ .kind = .V6, .v4 = std.mem.zeroes([4]u8), .v6 = bytes };
    }

    pub static fn loopbackV4(): IpAddr {
        return IpAddr.ipv4(127, 0, 0, 1);
    }

    pub static fn loopbackV6(): IpAddr {
        let b: [16]u8 = std.mem.zeroes([16]u8);
        b[15] = 1;
        return IpAddr.ipv6(b);
    }

    pub fn isIpv4(): bool {
        return _.kind == .V4;
    }

    pub fn isIpv6(): bool {
        return _.kind == .V6;
    }

    pub fn isLoopback(): bool {
        if (_.kind == .V4) return _.v4[0] == 127;
        let i: usize = 0;
        while (i < 15) {
            if (_.v6[i] != 0) return false;
            i += 1;
        }
        return _.v6[15] == 1;
    }

    pub fn eql(other: IpAddr): bool {
        if (_.kind != other.kind) return false;
        if (_.kind == .V4) {
            return _.v4[0] == other.v4[0] and _.v4[1] == other.v4[1] and _.v4[2] == other.v4[2] and _.v4[3] == other.v4[3];
        }
        let i: usize = 0;
        while (i < 16) {
            if (_.v6[i] != other.v6[i]) return false;
            i += 1;
        }
        return true;
    }

    pub fn format(allocator: std.mem.Allocator): ![]u8 {
        if (_.kind == .V4) {
            return std.fmt.allocPrint(allocator, "{d}.{d}.{d}.{d}", .{ _.v4[0], _.v4[1], _.v4[2], _.v4[3] });
        }
        return std.fmt.allocPrint(
            allocator,
            "{x:0>2}{x:0>2}:{x:0>2}{x:0>2}:{x:0>2}{x:0>2}:{x:0>2}{x:0>2}:{x:0>2}{x:0>2}:{x:0>2}{x:0>2}:{x:0>2}{x:0>2}:{x:0>2}{x:0>2}",
            .{
                _.v6[0],  _.v6[1],  _.v6[2],  _.v6[3],
                _.v6[4],  _.v6[5],  _.v6[6],  _.v6[7],
                _.v6[8],  _.v6[9],  _.v6[10], _.v6[11],
                _.v6[12], _.v6[13], _.v6[14], _.v6[15],
            },
        );
    }
}

/// Parse a dotted-quad IPv4 string (`"192.168.1.1"`) into an `IpAddr`.
pub fn parseIpv4(s: []const u8): IpAddr? {
    const t = std.mem.trim(u8, s, " \t\r\n");
    let parts: [4]u8 = std.mem.zeroes([4]u8);
    let idx: usize = 0;
    let start: usize = 0;
    let i: usize = 0;
    while (i <= t.len) {
        if (i == t.len or t[i] == '.') {
            if (idx >= 4 or i == start) return null;
            const v = std.fmt.parseInt(u8, t[start..i], 10) catch return null;
            parts[idx] = v;
            idx += 1;
            start = i + 1;
        }
        i += 1;
    }
    if (idx != 4) return null;
    return IpAddr.ipv4(parts[0], parts[1], parts[2], parts[3]);
}

/// Parse a raw `SOCKADDR` byte buffer (`AF_INET` = 16 bytes or `AF_INET6` = 28 bytes) into `IpAddr`.
pub fn parseSockAddrBytes(raw: []const u8): IpAddr? {
    if (raw.len < 2) return null;
    const family: u16 = @as(u16, raw[0]) | (@as(u16, raw[1]) << 8);
    if (family == AF_INET) {
        if (raw.len < 8) return null;
        return IpAddr.ipv4(raw[4], raw[5], raw[6], raw[7]);
    }
    if (family == AF_INET6) {
        if (raw.len < 24) return null;
        let b: [16]u8 = std.mem.zeroes([16]u8);
        let i: usize = 0;
        while (i < 16) {
            b[i] = raw[8 + i];
            i += 1;
        }
        return IpAddr.ipv6(b);
    }
    return null;
}

/// Windows `IP_PREFIX_ORIGIN` enum values.
pub enum IpPrefixOrigin {
    Other = 0,
    Manual = 1,
    WellKnown = 2,
    Dhcp = 3,
    RouterAdvertisement = 4,
    Unchanged = 16,
}

/// Windows `IP_SUFFIX_ORIGIN` enum values.
pub enum IpSuffixOrigin {
    Other = 0,
    Manual = 1,
    WellKnown = 2,
    Dhcp = 3,
    LinkLayerAddress = 4,
    Random = 5,
    Unchanged = 16,
}

/// Windows `IP_DAD_STATE` enum values.
pub enum IpDadState {
    Invalid = 0,
    Tentative = 1,
    Duplicate = 2,
    Deprecated = 3,
    Preferred = 4,
}

/// Decoded UTF-16LE null-terminated wide string into UTF-8.
pub fn decodeWideString(allocator: std.mem.Allocator, units: []const u16): ![]u8 {
    let end: usize = 0;
    while (end < units.len and units[end] != 0) : (end += 1) {}
    return std.unicode.utf16LeToUtf8Alloc(allocator, units[0..end]);
}
