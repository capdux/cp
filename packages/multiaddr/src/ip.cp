// IPv4 and IPv6 address parsing & formatting for multiaddr (crates.io/multiaddr@0.19.1)

const std = @import("std");
import { isDigit, hexVal, hexCharLower } from "cap:ascii";
import { MultiaddrError } from "./errors.cp";

/// IPv4 address (4 octets in network byte order).
pub struct Ipv4Addr {
    pub octets: [4]u8,

    pub static fn new(a: u8, b: u8, c: u8, d: u8): Ipv4Addr {
        return Ipv4Addr{ octets: [a, b, c, d] };
    }

    pub static fn fromBytes(b: [4]u8): Ipv4Addr {
        return Ipv4Addr{ octets: b };
    }

    /// Parses a dotted-quad IPv4 string (e.g. `"127.0.0.1"`).
    pub static fn parse(s: []const u8): MultiaddrError!Ipv4Addr {
        if (s.len < 7 || s.len > 15) {
            return MultiaddrError.InvalidIpAddress;
        }
        let octs: [4]u8 = [0, 0, 0, 0];
        let part: usize = 0;
        let idx: usize = 0;

        while (idx < s.len) {
            if (part >= 4) return MultiaddrError.InvalidIpAddress;
            const start = idx;
            let val: u32 = 0;
            while (idx < s.len && s[idx] != '.') {
                if (!isDigit(s[idx])) return MultiaddrError.InvalidIpAddress;
                val = val * 10 + @as(u32, s[idx] - '0');
                if (val > 255) return MultiaddrError.InvalidIpAddress;
                idx += 1;
            }
            const digits = idx - start;
            if (digits == 0 || (digits > 1 && s[start] == '0')) {
                return MultiaddrError.InvalidIpAddress;
            }
            octs[part] = @intCast(val);
            part += 1;
            if (idx < s.len) {
                if (s[idx] != '.' || idx + 1 == s.len) return MultiaddrError.InvalidIpAddress;
                idx += 1;
            }
        }
        if (part != 4) return MultiaddrError.InvalidIpAddress;
        return Ipv4Addr{ octets: octs };
    }

    /// Appends canonical dotted-quad formatting to `out`.
    pub fn formatInto(out: *std.ArrayList(u8), alloc: std.mem.Allocator): !void {
        for (i of 0..4) {
            if (i > 0) try out.append(alloc, '.');
            try appendU8Dec(out, alloc, _.octets[i]);
        }
    }

    pub fn eql(other: Ipv4Addr): bool {
        return _.octets[0] == other.octets[0] &&
            _.octets[1] == other.octets[1] &&
            _.octets[2] == other.octets[2] &&
            _.octets[3] == other.octets[3];
    }
}

/// IPv6 address (16 octets in network byte order).
pub struct Ipv6Addr {
    pub octets: [16]u8,

    pub static fn fromBytes(b: [16]u8): Ipv6Addr {
        return Ipv6Addr{ octets: b };
    }

    pub static fn fromSegments(segs: [8]u16): Ipv6Addr {
        let out: [16]u8 = [0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0];
        let i: usize = 0; while (i < 8) : (i += 1) {
            out[i * 2] = @intCast(segs[i] >> 8);
            out[i * 2 + 1] = @intCast(segs[i] & 0xFF);
        }
        return Ipv6Addr{ octets: out };
    }

    pub fn toSegments(): [8]u16 {
        let segs: [8]u16 = [0, 0, 0, 0, 0, 0, 0, 0];
        let i: usize = 0; while (i < 8) : (i += 1) {
            segs[i] = (@as(u16, _.octets[i * 2]) << 8) | @as(u16, _.octets[i * 2 + 1]);
        }
        return segs;
    }

    /// Parses an IPv6 address string (supports `::` compression and embedded IPv4 tail).
    pub static fn parse(s: []const u8): MultiaddrError!Ipv6Addr {
        if (s.len < 2 || s.len > 45) {
            return MultiaddrError.InvalidIpAddress;
        }
        let head: [8]u16 = [0, 0, 0, 0, 0, 0, 0, 0];
        let head_len: usize = 0;
        let tail: [8]u16 = [0, 0, 0, 0, 0, 0, 0, 0];
        let tail_len: usize = 0;
        let seen_double = false;

        let idx: usize = 0;
        if (s[0] == ':') {
            if (s.len < 2 || s[1] != ':') return MultiaddrError.InvalidIpAddress;
            seen_double = true;
            idx = 2;
        }

        while (idx < s.len) {
            // Check for embedded IPv4 tail (e.g. ::ffff:192.0.2.1)
            let has_dot = false;
            let scan = idx;
            while (scan < s.len && s[scan] != ':') {
                if (s[scan] == '.') has_dot = true;
                scan += 1;
            }
            if (has_dot) {
                const v4 = try Ipv4Addr.parse(s[idx..]);
                const hi: u16 = (@as(u16, v4.octets[0]) << 8) | @as(u16, v4.octets[1]);
                const lo: u16 = (@as(u16, v4.octets[2]) << 8) | @as(u16, v4.octets[3]);
                if (seen_double) {
                    if (tail_len + 2 > 8) return MultiaddrError.InvalidIpAddress;
                    tail[tail_len] = hi;
                    tail[tail_len + 1] = lo;
                    tail_len += 2;
                } else {
                    if (head_len + 2 > 8) return MultiaddrError.InvalidIpAddress;
                    head[head_len] = hi;
                    head[head_len + 1] = lo;
                    head_len += 2;
                }
                idx = s.len;
                break;
            }

            const start = idx;
            let val: u32 = 0;
            while (idx < s.len && s[idx] != ':') {
                const d = hexVal(s[idx]) ?? return MultiaddrError.InvalidIpAddress;
                val = (val << 4) | @as(u32, d);
                idx += 1;
                if (idx - start > 4) return MultiaddrError.InvalidIpAddress;
            }
            if (idx == start) return MultiaddrError.InvalidIpAddress;

            if (seen_double) {
                if (tail_len >= 8) return MultiaddrError.InvalidIpAddress;
                tail[tail_len] = @intCast(val);
                tail_len += 1;
            } else {
                if (head_len >= 8) return MultiaddrError.InvalidIpAddress;
                head[head_len] = @intCast(val);
                head_len += 1;
            }

            if (idx < s.len) {
                // s[idx] == ':'
                if (idx + 1 < s.len && s[idx + 1] == ':') {
                    if (seen_double) return MultiaddrError.InvalidIpAddress;
                    seen_double = true;
                    idx += 2;
                } else {
                    idx += 1;
                    if (idx == s.len) return MultiaddrError.InvalidIpAddress;
                }
            }
        }

        let segs: [8]u16 = [0, 0, 0, 0, 0, 0, 0, 0];
        if (seen_double) {
            if (head_len + tail_len >= 8) return MultiaddrError.InvalidIpAddress;
            for (i of 0..head_len) {
                segs[i] = head[i];
            }
            const tail_start = 8 - tail_len;
            for (i of 0..tail_len) {
                segs[tail_start + i] = tail[i];
            }
        } else {
            if (head_len != 8) return MultiaddrError.InvalidIpAddress;
            let i: usize = 0; while (i < 8) : (i += 1) {
                segs[i] = head[i];
            }
        }
        return Ipv6Addr.fromSegments(segs);
    }

    /// Appends canonical RFC 5952 compressed IPv6 string to `out`.
    pub fn formatInto(out: *std.ArrayList(u8), alloc: std.mem.Allocator): !void {
        const segs = _.toSegments();

        // Find longest run of consecutive zero segments (length >= 2)
        let best_start: usize = 8;
        let best_len: usize = 0;
        let cur_start: usize = 0;
        let cur_len: usize = 0;

        let __j: usize = 0; while (__j < 8) : (__j += 1) {
            if (segs[__j] == 0) {
                if (cur_len == 0) cur_start = __j;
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

        let i: usize = 0;
        while (i < 8) {
            if (best_len >= 2 && i == best_start) {
                try out.appendSlice(alloc, "::");
                i += best_len;
                continue;
            }
            if (i > 0 && !(best_len >= 2 && i == best_start + best_len)) {
                try out.append(alloc, ':');
            }
            try appendU16Hex(out, alloc, segs[i]);
            i += 1;
        }
    }

    pub fn eql(other: Ipv6Addr): bool {
        for (i of 0..16) {
            if (_.octets[i] != other.octets[i]) return false;
        }
        return true;
    }
}

fn appendU8Dec(out: *std.ArrayList(u8), alloc: std.mem.Allocator, v: u8): !void {
    if (v >= 100) {
        try out.append(alloc, '0' + (v / 100));
        try out.append(alloc, '0' + ((v / 10) % 10));
        try out.append(alloc, '0' + (v % 10));
    } else if (v >= 10) {
        try out.append(alloc, '0' + (v / 10));
        try out.append(alloc, '0' + (v % 10));
    } else {
        try out.append(alloc, '0' + v);
    }
}

fn appendU16Hex(out: *std.ArrayList(u8), alloc: std.mem.Allocator, v: u16): !void {
    if (v == 0) {
        try out.append(alloc, '0');
        return;
    }
    let started = false;
    const shifts: [4]u4 = [12, 8, 4, 0];
    for (i of 0..4) {
        const nib: u8 = @intCast((v >> shifts[i]) & 0x0F);
        if (nib != 0 || started) {
            started = true;
            try out.append(alloc, hexCharLower(nib));
        }
    }
}

/// Parses an unsigned decimal u16 (port number).
pub fn parseU16Dec(s: []const u8): MultiaddrError!u16 {
    if (s.len == 0 || s.len > 5) return MultiaddrError.InvalidPort;
    let val: u32 = 0;
    for (i of 0..s.len) {
        if (!isDigit(s[i])) return MultiaddrError.InvalidPort;
        val = val * 10 + @as(u32, s[i] - '0');
        if (val > 65535) return MultiaddrError.InvalidPort;
    }
    return @intCast(val);
}

/// Parses an unsigned decimal u64 (memory port).
pub fn parseU64Dec(s: []const u8): MultiaddrError!u64 {
    if (s.len == 0 || s.len > 20) return MultiaddrError.ParsingError;
    let val: u64 = 0;
    for (i of 0..s.len) {
        if (!isDigit(s[i])) return MultiaddrError.ParsingError;
        const d: u64 = @as(u64, s[i] - '0');
        if (val > (std.math.maxInt(u64) - d) / 10) return MultiaddrError.ParsingError;
        val = val * 10 + d;
    }
    return val;
}

/// Appends an unsigned decimal u64 to `out`.
pub fn appendU64Dec(out: *std.ArrayList(u8), alloc: std.mem.Allocator, v_in: u64): !void {
    if (v_in == 0) {
        try out.append(alloc, '0');
        return;
    }
    let buf: [20]u8 = undefined;
    let n: usize = 0;
    let v = v_in;
    while (v > 0) {
        buf[n] = '0' + @as(u8, @intCast(v % 10));
        v /= 10;
        n += 1;
    }
    let i = n;
    while (i > 0) {
        i -= 1;
        try out.append(alloc, buf[i]);
    }
}
