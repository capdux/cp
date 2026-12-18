// Strict RFC 3986 IPv4, IPv6, and IPvFuture address parser and canonical RFC 5952 formatter.
const std = @import("std");
import { isHexDigit, hexVal, isUnreserved, isSubDelim } from "./utility.cp";

pub error IpAddrError {
    InvalidIpv4,
    InvalidIpv6,
    InvalidIpFuture,
    LeadingZeroInOctet,
    TooManyGroups,
    TooFewGroups,
    MultipleCompressions,
}

/// Strict RFC 3986 IPv4 address (`dec-octet "." dec-octet "." dec-octet "." dec-octet`).
/// Rejects leading zeros such as `01.2.3.4` per RFC 3986 Section 3.2.2.
pub struct Ipv4Addr {
    pub octets: [4]u8,

    pub static fn new(a: u8, b: u8, c: u8, d: u8): Ipv4Addr {
        return Ipv4Addr { octets: [ a, b, c, d ] };
    }

    pub static fn parse(input: []const u8): IpAddrError!Ipv4Addr {
        let octets: [4]u8 = [ 0, 0, 0, 0 ];
        let part: usize = 0;
        let i: usize = 0;
        if (input.len == 0) return IpAddrError.InvalidIpv4;

        while (part < 4) {
            if (i >= input.len) return IpAddrError.InvalidIpv4;
            const start = i;
            let val: u32 = 0;
            let digits: usize = 0;
            while (i < input.len && input[i] != '.') {
                const ch = input[i];
                if (ch < '0' || ch > '9') return IpAddrError.InvalidIpv4;
                if (digits == 1 && input[start] == '0') {
                    return IpAddrError.LeadingZeroInOctet;
                }
                val = val * 10 + @as(u32, ch - '0');
                digits += 1;
                if (digits > 3 || val > 255) return IpAddrError.InvalidIpv4;
                i += 1;
            }
            if (digits == 0) return IpAddrError.InvalidIpv4;
            octets[part] = @intCast(val);
            part += 1;
            if (part < 4) {
                if (i >= input.len || input[i] != '.') return IpAddrError.InvalidIpv4;
                i += 1;
            }
        }
        if (i != input.len) return IpAddrError.InvalidIpv4;
        return Ipv4Addr { octets: octets };
    }

    pub fn toU32(): u32 {
        return (@as(u32, _.octets[0]) << 24) |
            (@as(u32, _.octets[1]) << 16) |
            (@as(u32, _.octets[2]) << 8) |
            @as(u32, _.octets[3]);
    }

    pub fn isLoopback(): bool {
        return _.octets[0] == 127;
    }

    pub fn isPrivate(): bool {
        if (_.octets[0] == 10) return true;
        if (_.octets[0] == 172 && _.octets[1] >= 16 && _.octets[1] <= 31) return true;
        if (_.octets[0] == 192 && _.octets[1] == 168) return true;
        return false;
    }

    pub fn isUnspecified(): bool {
        return _.octets[0] == 0 && _.octets[1] == 0 && _.octets[2] == 0 && _.octets[3] == 0;
    }

    pub fn eql(other: Ipv4Addr): bool {
        return _.octets[0] == other.octets[0] &&
            _.octets[1] == other.octets[1] &&
            _.octets[2] == other.octets[2] &&
            _.octets[3] == other.octets[3];
    }

    pub fn writeTo(out: *std.ArrayListUnmanaged(u8), alloc: std.mem.Allocator): !void {
        let buf: [20]u8 = undefined;
        const s = std.fmt.bufPrint(&buf, "{d}.{d}.{d}.{d}", .{
            _.octets[0], _.octets[1], _.octets[2], _.octets[3],
        }) catch unreachable;
        try out.appendSlice(alloc, s);
    }

    pub fn toString(alloc: std.mem.Allocator): ![]u8 {
        let out: std.ArrayListUnmanaged(u8) = .empty;
        errdefer out.deinit(alloc);
        try _.writeTo(&out, alloc);
        return try out.toOwnedSlice(alloc);
    }
}

/// Strict RFC 3986 IPv6 address (8 x 16-bit segments, supporting `::` compression and embedded IPv4).
pub struct Ipv6Addr {
    pub segments: [8]u16,

    pub static fn new(s0: u16, s1: u16, s2: u16, s3: u16, s4: u16, s5: u16, s6: u16, s7: u16): Ipv6Addr {
        return Ipv6Addr { segments: [ s0, s1, s2, s3, s4, s5, s6, s7 ] };
    }

    pub static fn localhost(): Ipv6Addr {
        return Ipv6Addr.new(0, 0, 0, 0, 0, 0, 0, 1);
    }

    pub static fn unspecified(): Ipv6Addr {
        return Ipv6Addr.new(0, 0, 0, 0, 0, 0, 0, 0);
    }

    /// Parses an IPv6 address string (without surrounding `[` `]`).
    pub static fn parse(input: []const u8): IpAddrError!Ipv6Addr {
        if (input.len < 2) return IpAddrError.InvalidIpv6;

        let head: [8]u16 = [ 0, 0, 0, 0, 0, 0, 0, 0 ];
        let head_len: usize = 0;
        let tail: [8]u16 = [ 0, 0, 0, 0, 0, 0, 0, 0 ];
        let tail_len: usize = 0;
        let has_compress = false;

        let i: usize = 0;
        if (input[0] == ':') {
            if (input.len < 2 || input[1] != ':') return IpAddrError.InvalidIpv6;
            has_compress = true;
            i = 2;
        }

        while (i < input.len) {
            if (has_compress && tail_len >= 7) return IpAddrError.TooManyGroups;
            if (!has_compress && head_len >= 8) return IpAddrError.TooManyGroups;

            // Check if the remainder is an embedded IPv4 address (contains '.')
            let look = i;
            let has_dot = false;
            while (look < input.len && input[look] != ':') {
                if (input[look] == '.') {
                    has_dot = true;
                    break;
                }
                look += 1;
            }
            if (has_dot) {
                const v4 = try Ipv4Addr.parse(input[i..]);
                const hi: u16 = (@as(u16, v4.octets[0]) << 8) | @as(u16, v4.octets[1]);
                const lo: u16 = (@as(u16, v4.octets[2]) << 8) | @as(u16, v4.octets[3]);
                if (has_compress) {
                    if (tail_len + 2 > 7) return IpAddrError.TooManyGroups;
                    tail[tail_len] = hi;
                    tail[tail_len + 1] = lo;
                    tail_len += 2;
                } else {
                    if (head_len + 2 > 8) return IpAddrError.TooManyGroups;
                    head[head_len] = hi;
                    head[head_len + 1] = lo;
                    head_len += 2;
                }
                i = input.len;
                break;
            }

            // Parse 1..4 hex digits
            let val: u16 = 0;
            let digits: usize = 0;
            while (i < input.len && input[i] != ':') {
                const hv = hexVal(input[i]) orelse return IpAddrError.InvalidIpv6;
                if (digits >= 4) return IpAddrError.InvalidIpv6;
                val = (val << 4) | @as(u16, hv);
                digits += 1;
                i += 1;
            }
            if (digits == 0) return IpAddrError.InvalidIpv6;

            if (has_compress) {
                tail[tail_len] = val;
                tail_len += 1;
            } else {
                head[head_len] = val;
                head_len += 1;
            }

            if (i < input.len) {
                // Must be ':'
                if (input[i] != ':') return IpAddrError.InvalidIpv6;
                i += 1;
                if (i == input.len) return IpAddrError.InvalidIpv6; // trailing single ':'
                if (input[i] == ':') {
                    if (has_compress) return IpAddrError.MultipleCompressions;
                    has_compress = true;
                    i += 1;
                }
            }
        }

        let segs: [8]u16 = [ 0, 0, 0, 0, 0, 0, 0, 0 ];
        if (has_compress) {
            if (head_len + tail_len >= 8) return IpAddrError.TooManyGroups;
            for (k of 0..head_len) {
                segs[k] = head[k];
            }
            const tail_start = 8 - tail_len;
            for (k of 0..tail_len) {
                segs[tail_start + k] = tail[k];
            }
        } else {
            if (head_len != 8) return IpAddrError.TooFewGroups;
            for (k of 0..8) {
                segs[k] = head[k];
            }
        }
        return Ipv6Addr { segments: segs };
    }

    pub fn isLoopback(): bool {
        return _.segments[0] == 0 && _.segments[1] == 0 && _.segments[2] == 0 && _.segments[3] == 0 &&
            _.segments[4] == 0 && _.segments[5] == 0 && _.segments[6] == 0 && _.segments[7] == 1;
    }

    pub fn isUnspecified(): bool {
        for (i of 0..8) {
            if (_.segments[i] != 0) return false;
        }
        return true;
    }

    pub fn eql(other: Ipv6Addr): bool {
        for (i of 0..8) {
            if (_.segments[i] != other.segments[i]) return false;
        }
        return true;
    }

    /// Formats the IPv6 address in canonical RFC 5952 compressed lowercase hex form.
    pub fn writeTo(out: *std.ArrayListUnmanaged(u8), alloc: std.mem.Allocator): !void {
        // Find longest run of >= 2 consecutive zero segments
        let best_start: usize = 8;
        let best_len: usize = 0;
        let cur_start: usize = 0;
        let cur_len: usize = 0;
        for (i of 0..8) {
            if (_.segments[i] == 0) {
                if (cur_len == 0) cur_start = @as(usize, @intCast(i));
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

        let buf: [8]u8 = undefined;
        let i: usize = 0;
        while (i < 8) {
            if (i == best_start) {
                try out.appendSlice(alloc, "::");
                i += best_len;
                continue;
            }
            if (i > 0 && i != best_start + best_len) {
                try out.append(alloc, ':');
            }
            const s = std.fmt.bufPrint(&buf, "{x}", .{_.segments[i]}) catch unreachable;
            try out.appendSlice(alloc, s);
            i += 1;
        }
    }

    pub fn toString(alloc: std.mem.Allocator): ![]u8 {
        let out: std.ArrayListUnmanaged(u8) = .empty;
        errdefer out.deinit(alloc);
        try _.writeTo(&out, alloc);
        return try out.toOwnedSlice(alloc);
    }
}

/// Validates RFC 3986 Section 3.2.2 `IPvFuture = "v" 1*HEXDIG "." 1*( unreserved / sub-delims / ":" )`.
pub fn validateIpFuture(input: []const u8): bool {
    if (input.len < 4) return false;
    if (input[0] != 'v' && input[0] != 'V') return false;
    let i: usize = 1;
    let hex_cnt: usize = 0;
    while (i < input.len && isHexDigit(input[i])) {
        hex_cnt += 1;
        i += 1;
    }
    if (hex_cnt == 0 || i >= input.len || input[i] != '.') return false;
    i += 1;
    if (i >= input.len) return false;
    while (i < input.len) {
        const b = input[i];
        if (!isUnreserved(b) && !isSubDelim(b) && b != ':') return false;
        i += 1;
    }
    return true;
}
