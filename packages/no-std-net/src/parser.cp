// packages/no-std-net/src/parser.cp
// Strict RFC-compliant IPv4, IPv6, and SocketAddr parser matching no_std_net::parser

import { Ipv4Addr } from "./ipv4.cp";
import { Ipv6Addr } from "./ipv6.cp";
import { IpAddr } from "./ip.cp";
import { SocketAddr, SocketAddrV4, SocketAddrV6 } from "./addr.cp";
import { isDigit, isHexDigit } from "cap:ascii";
const std = @import("std");

pub error AddrParseError {
    InvalidIpAddress,
    InvalidIpv4Address,
    InvalidIpv6Address,
    InvalidSocketAddress,
    InvalidSocketAddressV4,
    InvalidSocketAddressV6,
}

pub enum AddrKind {
    Ip,
    Ipv4,
    Ipv6,
    Socket,
    SocketV4,
    SocketV6,

    fn description(): string {
        return switch (_) {
            AddrKind.Ip => "invalid IP address syntax",
            AddrKind.Ipv4 => "invalid IPv4 address syntax",
            AddrKind.Ipv6 => "invalid IPv6 address syntax",
            AddrKind.Socket => "invalid socket address syntax",
            AddrKind.SocketV4 => "invalid IPv4 socket address syntax",
            AddrKind.SocketV6 => "invalid IPv6 socket address syntax",
        };
    }

    fn toError(): AddrParseError {
        return switch (_) {
            AddrKind.Ip => error.InvalidIpAddress,
            AddrKind.Ipv4 => error.InvalidIpv4Address,
            AddrKind.Ipv6 => error.InvalidIpv6Address,
            AddrKind.Socket => error.InvalidSocketAddress,
            AddrKind.SocketV4 => error.InvalidSocketAddressV4,
            AddrKind.SocketV6 => error.InvalidSocketAddressV6,
        };
    }
}

fn hexDigitValue(b: u8): u32? {
    if (b >= '0' && b <= '9') return @as(u32, b - '0');
    if (b >= 'a' && b <= 'f') return @as(u32, b - 'a' + 10);
    if (b >= 'A' && b <= 'F') return @as(u32, b - 'A' + 10);
    return null;
}

struct GroupReadResult {
    count: usize,
    invalid: bool,
}

/// Zero-allocation recursive-descent IP and socket address parser.
pub struct IpParser {
    state: []const u8,

    static fn init(input: []const u8): IpParser {
        return IpParser { state: input };
    }

    fn isEof(): bool {
        return _.state.len == 0;
    }

    fn peekChar(): u8? {
        if (_.state.len == 0) return null;
        return _.state[0];
    }

    fn readChar(*_): u8? {
        if (_.state.len == 0) return null;
        const c = _.state[0];
        _.state = _.state[1..];
        return c;
    }

    fn readGivenChar(*_, target: u8): bool {
        if (_.state.len > 0 && _.state[0] == target) {
            _.state = _.state[1..];
            return true;
        }
        return false;
    }

    /// Reads a base-`radix` unsigned integer with at most `max_digits` digits.
    /// When `allow_zero_prefix` is false, multi-digit numbers starting with '0' are rejected.
    fn readNumber(*_, radix: u32, max_digits: usize, allow_zero_prefix: bool, max_val: u32): u32? {
        const saved = _.state;
        let result: u32 = 0;
        let digit_count: usize = 0;
        let has_leading_zero = false;

        while (_.state.len > 0) {
            const c = _.state[0];
            const d_opt: u32? = if (radix == 16) blk: {
                if (!isHexDigit(c)) break :blk null;
                break :blk hexDigitValue(c);
            } else blk: {
                if (!isDigit(c)) break :blk null;
                break :blk @as(u32, c - '0');
            };
            if (d := d_opt) {
                if (digit_count == 0 && d == 0) {
                    has_leading_zero = true;
                } else if (has_leading_zero && !allow_zero_prefix) {
                    _.state = saved;
                    return null;
                }
                digit_count += 1;
                if (digit_count > max_digits) {
                    _.state = saved;
                    return null;
                }
                const next = @as(u64, result) * @as(u64, radix) + @as(u64, d);
                if (next > @as(u64, max_val)) {
                    _.state = saved;
                    return null;
                }
                result = @intCast(next);
                _.state = _.state[1..];
            } else {
                break;
            }
        }

        if (digit_count == 0) {
            _.state = saved;
            return null;
        }
        if (has_leading_zero && digit_count > 1 && !allow_zero_prefix) {
            _.state = saved;
            return null;
        }
        return result;
    }

    /// Reads an IPv4 address (`a.b.c.d`) rejecting leading zeros in octets.
    fn readIpv4Addr(*_): Ipv4Addr? {
        const saved = _.state;
        let parts: [4]u8 = undefined;
        for (i of 0..4) {
            const iu: usize = @intCast(i);
            if (iu > 0 && !_.readGivenChar('.')) {
                _.state = saved;
                return null;
            }
            if (octet := _.readNumber(10, 3, false, 255)) {
                parts[iu] = @intCast(octet);
            } else {
                _.state = saved;
                return null;
            }
        }
        return Ipv4Addr.fromOctets(parts);
    }

    /// Reads an IPv6 address supporting `::` compression and embedded IPv4 tails.
    fn readIpv6Addr(*_): Ipv6Addr? {
        const saved = _.state;
        let head: [8]u16 = [0; 8];
        let head_size: usize = 0;

        // Read leading groups before any "::"
        const head_res = _.readGroups(&head, 8);
        head_size = head_res.count;

        if (head_size == 8) {
            return Ipv6Addr.fromSegments(head);
        }

        // If fewer than 8 groups, "::" must appear next.
        if (!_.readGivenChar(':') || !_.readGivenChar(':')) {
            _.state = saved;
            return null;
        }

        let tail: [8]u16 = [0; 8];
        const max_tail = 8 - head_size - 1;
        let tail_size: usize = 0;
        if (max_tail > 0) {
            const tail_res = _.readGroups(&tail, max_tail);
            tail_size = tail_res.count;
            if (tail_res.invalid) {
                _.state = saved;
                return null;
            }
        }

        // Assemble final 8 segments with zero-fill in the middle
        let out: [8]u16 = [0; 8];
        for (i of 0..head_size) {
            const iu: usize = @intCast(i);
            out[iu] = head[iu];
        }
        const tail_start = 8 - tail_size;
        for (i of 0..tail_size) {
            const iu: usize = @intCast(i);
            out[tail_start + iu] = tail[iu];
        }
        return Ipv6Addr.fromSegments(out);
    }

    fn readGroups(*_, groups: *[8]u16, limit: usize): GroupReadResult {
        let count: usize = 0;
        while (count < limit) {
            if (count > 0) {
                const before_colon = _.state;
                if (!_.readGivenChar(':')) break;
                // If this is "::", rewind so caller sees "::"
                if (_.state.len > 0 && _.state[0] == ':') {
                    _.state = before_colon;
                    break;
                }
            }

            // Try embedded IPv4 address if at least 2 slots remain
            if (count + 2 <= limit) {
                if (v4 := _.readIpv4Addr()) {
                    const o = v4.octets();
                    groups.*[count] = (@as(u16, o[0]) << 8) | @as(u16, o[1]);
                    groups.*[count + 1] = (@as(u16, o[2]) << 8) | @as(u16, o[3]);
                    count += 2;
                    break;
                }
            }

            // Otherwise read a 16-bit hex group (up to 4 hex digits, leading zeros allowed)
            if (seg := _.readNumber(16, 4, true, 0xffff)) {
                groups.*[count] = @intCast(seg);
                count += 1;
            } else {
                if (count == 0) {
                    break;
                }
                return GroupReadResult { count: count, invalid: true };
            }
        }
        return GroupReadResult { count: count, invalid: false };
    }

    fn readPort(*_): u16? {
        if (p := _.readNumber(10, 5, true, 65535)) {
            return @intCast(p);
        }
        return null;
    }

    fn readScopeId(*_): u32? {
        return _.readNumber(10, 10, true, 0xFFFF_FFFF);
    }

    fn readSocketAddrV4(*_): SocketAddrV4? {
        const saved = _.state;
        const ip = _.readIpv4Addr() orelse {
            _.state = saved;
            return null;
        };
        if (!_.readGivenChar(':')) {
            _.state = saved;
            return null;
        }
        const p = _.readPort() orelse {
            _.state = saved;
            return null;
        };
        return SocketAddrV4.init(ip, p);
    }

    fn readSocketAddrV6(*_): SocketAddrV6? {
        const saved = _.state;
        if (!_.readGivenChar('[')) {
            _.state = saved;
            return null;
        }
        const ip = _.readIpv6Addr() orelse {
            _.state = saved;
            return null;
        };
        let scope_id: u32 = 0;
        if (_.readGivenChar('%')) {
            scope_id = _.readScopeId() orelse {
                _.state = saved;
                return null;
            };
        }
        if (!_.readGivenChar(']') || !_.readGivenChar(':')) {
            _.state = saved;
            return null;
        }
        const p = _.readPort() orelse {
            _.state = saved;
            return null;
        };
        return SocketAddrV6.init(ip, p, 0, scope_id);
    }
}

/// Parses an IPv4 address string (`a.b.c.d`).
pub fn parseIpv4Addr(input: []const u8): Ipv4Addr ! AddrParseError {
    let p = IpParser.init(input);
    if (addr := p.readIpv4Addr()) {
        if (p.isEof()) return addr;
    }
    return error.InvalidIpv4Address;
}

/// Parses an IPv6 address string.
pub fn parseIpv6Addr(input: []const u8): Ipv6Addr ! AddrParseError {
    let p = IpParser.init(input);
    if (addr := p.readIpv6Addr()) {
        if (p.isEof()) return addr;
    }
    return error.InvalidIpv6Address;
}

/// Parses either an IPv4 or IPv6 address string.
pub fn parseIpAddr(input: []const u8): IpAddr ! AddrParseError {
    if (v4 := parseIpv4Addr(input) catch null) {
        return IpAddr { V4: v4 };
    }
    if (v6 := parseIpv6Addr(input) catch null) {
        return IpAddr { V6: v6 };
    }
    return error.InvalidIpAddress;
}

/// Parses an IPv4 socket address string (`a.b.c.d:port`).
pub fn parseSocketAddrV4(input: []const u8): SocketAddrV4 ! AddrParseError {
    let p = IpParser.init(input);
    if (addr := p.readSocketAddrV4()) {
        if (p.isEof()) return addr;
    }
    return error.InvalidSocketAddressV4;
}

/// Parses an IPv6 socket address string (`[ip]:port` or `[ip%scope_id]:port`).
pub fn parseSocketAddrV6(input: []const u8): SocketAddrV6 ! AddrParseError {
    let p = IpParser.init(input);
    if (addr := p.readSocketAddrV6()) {
        if (p.isEof()) return addr;
    }
    return error.InvalidSocketAddressV6;
}

/// Parses either an IPv4 or IPv6 socket address string.
pub fn parseSocketAddr(input: []const u8): SocketAddr ! AddrParseError {
    if (v4 := parseSocketAddrV4(input) catch null) {
        return SocketAddr { V4: v4 };
    }
    if (v6 := parseSocketAddrV6(input) catch null) {
        return SocketAddr { V6: v6 };
    }
    return error.InvalidSocketAddress;
}
