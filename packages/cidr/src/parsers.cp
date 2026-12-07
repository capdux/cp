// Custom CIDR/Inet parsers: PostgreSQL short IPv4 notation, inet_addr, and combinators
// Mirrors crates.io/cidr@0.3.2 src/parsers/ (ipv4_short.rs, inetaddr.rs, combinators.rs)
const std = @import("std");
import {
    Ipv4Addr,
    Ipv6Addr,
    IpAddr,
    parsePrefixLen,
} from "./address.cp";
import { CidrError } from "./errors.cp";
import { Ipv4Cidr } from "./cidr_v4.cp";
import { Ipv6Cidr } from "./cidr_v6.cp";
import { IpCidr, AnyIpCidr } from "./cidr_combined.cp";
import { Ipv4Inet, Ipv6Inet, IpInet } from "./inet.cp";

/// Result of parsing a short IPv4 address (e.g. `127` -> `127.0.0.0`, default prefix 8;
/// `10.1` -> `10.1.0.0`, default prefix 16; `192.168.1` -> `192.168.1.0`, default prefix 24).
pub struct ShortIpv4Result {
    addr: Ipv4Addr,
    default_prefix: u8,
}

/// Parse short IPv4 notation (`a`, `a.b`, `a.b.c`, or `a.b.c.d`) used by PostgreSQL CIDR/Inet.
/// Mirrors upstream `cidr::parsers::parse_short_ipv4_address_as_cidr`.
pub fn parseShortIpv4(s: []const u8) -> ShortIpv4Result? {
    if (s.len == 0 or s.len > 15) return null;
    let octets: [4]u8 = [0, 0, 0, 0];
    let count: usize = 0;
    let i: usize = 0;

    while (i < s.len) {
        if (count >= 4) return null;
        const start = i;
        let val: u32 = 0;
        let digits: usize = 0;
        while (i < s.len and s[i] != '.') {
            const ch = s[i];
            if (ch < '0' or ch > '9') return null;
            if (digits > 0 and s[start] == '0') return null;
            val = val * 10 + @as(u32, ch - '0');
            if (val > 255) return null;
            digits += 1;
            i += 1;
        }
        if (digits == 0) return null;
        octets[count] = @intCast(val);
        count += 1;
        if (i < s.len) {
            if (s[i] != '.') return null;
            i += 1;
            if (i == s.len) return null; // trailing dot
        }
    }

    if (count == 0) return null;
    return ShortIpv4Result {
        addr: Ipv4Addr.fromOctets(octets),
        default_prefix: @intCast(count * 8),
    };
}

/// Parse a short IPv4 CIDR string (e.g. `127/8`, `10.1/16`, `192.168.1` -> `192.168.1.0/24`).
/// Mirrors upstream `cidr::parsers::parse_short_ipv4_cidr`.
pub fn parseShortIpv4Cidr(s: []const u8) -> CidrError!Ipv4Cidr {
    if (slash := std.mem.indexOfScalar(u8, s, '/')) {
        const res = parseShortIpv4(s[0..slash]) orelse return CidrError.AddrParseError;
        const len = parsePrefixLen(s[(slash + 1)..]) orelse return CidrError.NetworkLengthParseError;
        return Ipv4Cidr.new(res.addr, len);
    }
    const res = parseShortIpv4(s) orelse return CidrError.AddrParseError;
    return Ipv4Cidr.new(res.addr, res.default_prefix);
}

/// Parse a short IPv4 CIDR string, ignoring non-zero host bits.
pub fn parseShortIpv4CidrIgnoreHostbits(s: []const u8) -> CidrError!Ipv4Cidr {
    if (slash := std.mem.indexOfScalar(u8, s, '/')) {
        const res = parseShortIpv4(s[0..slash]) orelse return CidrError.AddrParseError;
        const len = parsePrefixLen(s[(slash + 1)..]) orelse return CidrError.NetworkLengthParseError;
        return Ipv4Cidr.newMasked(res.addr, len);
    }
    const res = parseShortIpv4(s) orelse return CidrError.AddrParseError;
    return Ipv4Cidr.newMasked(res.addr, res.default_prefix);
}

/// Parse a short IPv4 Inet string (e.g. `127.0.1/8` -> `127.0.1.0/8`).
/// Mirrors upstream `cidr::parsers::parse_short_ipv4_inet`.
pub fn parseShortIpv4Inet(s: []const u8) -> CidrError!Ipv4Inet {
    if (slash := std.mem.indexOfScalar(u8, s, '/')) {
        const res = parseShortIpv4(s[0..slash]) orelse return CidrError.AddrParseError;
        const len = parsePrefixLen(s[(slash + 1)..]) orelse return CidrError.NetworkLengthParseError;
        return Ipv4Inet.new(res.addr, len);
    }
    const res = parseShortIpv4(s) orelse return CidrError.AddrParseError;
    return Ipv4Inet.new(res.addr, res.default_prefix);
}

/// Parse a short IPv4 or standard IPv6 CIDR string.
pub fn parseShortIpCidr(s: []const u8) -> CidrError!IpCidr {
    if (std.mem.indexOfScalar(u8, s, ':') != null) {
        return IpCidr { .V6 = try Ipv6Cidr.fromStr(s) };
    }
    return IpCidr { .V4 = try parseShortIpv4Cidr(s) };
}

/// Parse `"any"`, a short IPv4 CIDR, or a standard IPv6 CIDR string.
pub fn parseShortAnyIpCidr(s: []const u8) -> CidrError!AnyIpCidr {
    if (std.mem.eql(u8, s, "any")) {
        return AnyIpCidr.Any;
    }
    return AnyIpCidr.fromIpCidr(try parseShortIpCidr(s));
}

/// Parse a short IPv4 or standard IPv6 Inet string.
pub fn parseShortIpInet(s: []const u8) -> CidrError!IpInet {
    if (std.mem.indexOfScalar(u8, s, ':') != null) {
        return IpInet { .V6 = try Ipv6Inet.fromStr(s) };
    }
    return IpInet { .V4 = try parseShortIpv4Inet(s) };
}

/// Parse a BSD `inet_addr`-style IPv4 address supporting 1..4 parts in decimal, octal (`0`),
/// or hexadecimal (`0x`/`0X`), where the final part fills all remaining low bytes.
/// Mirrors upstream `cidr::parsers::parse_inet_addr`.
pub fn parseInetAddr(s: []const u8) -> Ipv4Addr? {
    if (s.len == 0) return null;
    let parts: [4]u32 = [0, 0, 0, 0];
    let count: usize = 0;
    let i: usize = 0;

    while (i < s.len) {
        if (count >= 4) return null;
        const start = i;
        while (i < s.len and s[i] != '.') {
            i += 1;
        }
        const tok = s[start..i];
        if (tok.len == 0) return null;
        parts[count] = parseCIntU32(tok) orelse return null;
        count += 1;
        if (i < s.len) {
            i += 1;
            if (i == s.len) return null;
        }
    }

    if (count == 1) {
        return Ipv4Addr.fromBits(parts[0]);
    }
    if (count == 2) {
        if (parts[0] > 0xff or parts[1] > 0xffffff) return null;
        return Ipv4Addr.fromBits((parts[0] << 24) | parts[1]);
    }
    if (count == 3) {
        if (parts[0] > 0xff or parts[1] > 0xff or parts[2] > 0xffff) return null;
        return Ipv4Addr.fromBits((parts[0] << 24) | (parts[1] << 16) | parts[2]);
    }
    if (count == 4) {
        if (parts[0] > 0xff or parts[1] > 0xff or parts[2] > 0xff or parts[3] > 0xff) return null;
        return Ipv4Addr.new(@intCast(parts[0]), @intCast(parts[1]), @intCast(parts[2]), @intCast(parts[3]));
    }
    return null;
}

fn parseCIntU32(tok: []const u8) -> u32? {
    if (tok.len == 0) return null;
    if (tok.len >= 2 and tok[0] == '0' and (tok[1] == 'x' or tok[1] == 'X')) {
        if (tok.len == 2) return null;
        return std.fmt.parseInt(u32, tok[2..], 16) catch return null;
    }
    if (tok.len >= 2 and tok[0] == '0') {
        return std.fmt.parseInt(u32, tok[1..], 8) catch return null;
    }
    return std.fmt.parseInt(u32, tok, 10) catch return null;
}

/// Combinator: parse a CIDR string using a custom address parser, failing on non-zero host bits.
pub fn parseCidrWith(
    comptime AddrT: type,
    comptime CidrT: type,
    s: []const u8,
    comptime parse_addr: fn ([]const u8) -> AddrT?,
) -> CidrError!CidrT {
    if (slash := std.mem.indexOfScalar(u8, s, '/')) {
        const a = parse_addr(s[0..slash]) orelse return CidrError.AddrParseError;
        const len = parsePrefixLen(s[(slash + 1)..]) orelse return CidrError.NetworkLengthParseError;
        return CidrT.new(a, len);
    }
    const a = parse_addr(s) orelse return CidrError.AddrParseError;
    return CidrT.newHost(a);
}

/// Combinator: parse an Inet string using a custom address parser.
pub fn parseInetWith(
    comptime AddrT: type,
    comptime InetT: type,
    s: []const u8,
    comptime parse_addr: fn ([]const u8) -> AddrT?,
) -> CidrError!InetT {
    if (slash := std.mem.indexOfScalar(u8, s, '/')) {
        const a = parse_addr(s[0..slash]) orelse return CidrError.AddrParseError;
        const len = parsePrefixLen(s[(slash + 1)..]) orelse return CidrError.NetworkLengthParseError;
        return InetT.new(a, len);
    }
    const a = parse_addr(s) orelse return CidrError.AddrParseError;
    return InetT.newHost(a);
}

/// Parse an `Ipv4Cidr` using BSD `inet_addr` address syntax (e.g. `0x7f.0/8`).
pub fn parseInetAddrCidr(s: []const u8) -> CidrError!Ipv4Cidr {
    return parseCidrWith(Ipv4Addr, Ipv4Cidr, s, parseInetAddr);
}

/// Parse an `Ipv4Inet` using BSD `inet_addr` address syntax.
pub fn parseInetAddrInet(s: []const u8) -> CidrError!Ipv4Inet {
    return parseInetWith(Ipv4Addr, Ipv4Inet, s, parseInetAddr);
}

/// Summarize (find the smallest containing supernet CIDR for) a pair of IPv4 addresses.
pub fn summarizeIpv4Range(first: Ipv4Addr, second: Ipv4Addr) -> Ipv4Cidr {
    const diff = first.toBits() ^ second.toBits();
    const prefix: u8 = @intCast(@clz(diff));
    return Ipv4Cidr.newMasked(first, prefix) catch unreachable;
}

/// Summarize (find the smallest containing supernet CIDR for) a pair of IPv6 addresses.
pub fn summarizeIpv6Range(first: Ipv6Addr, second: Ipv6Addr) -> Ipv6Cidr {
    const diff = first.toBits() ^ second.toBits();
    const prefix: u8 = @intCast(@clz(diff));
    return Ipv6Cidr.newMasked(first, prefix) catch unreachable;
}
