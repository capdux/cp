// Source: crates.io/ipnet@2.12.2 (src/parser.rs)
// Private/public parser implementation for IPv4, IPv6, and CIDR network addresses,
// plus zero-allocation decimal/hex formatting (including RFC 5952 IPv6 `::` compression).

import {
    Ipv4Addr,
    Ipv6Addr,
    IpAddrKind,
    IpAddr,
} from "./ipext.cp";
import {
    IpDisplay,
} from "./mask.cp";

// ============================================================================
// 1. AddrParseError & Parsed Raw CIDR Payloads
// ============================================================================

/// An error which can be returned when parsing an IP network address (mirrors `ipnet::AddrParseError`).
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct AddrParseError {
    /// Byte offset where parsing failed (0 when unspecified).
    pub offset: usize,

    /// Constructs a default `AddrParseError`.
    pub static fn init(): AddrParseError {
        return AddrParseError{ offset: 0 };
    }

    /// Constructs an `AddrParseError` at byte offset `offset`.
    pub static fn at(offset: usize): AddrParseError {
        return AddrParseError{ offset: offset };
    }
}

impl IpDisplay for AddrParseError {
    pub fn fmtDisplay(): string {
        return "invalid IP address syntax";
    }
}

/// Raw parsed IPv4 CIDR pair `(addr_bits, prefix_len)`.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct ParsedIpv4Cidr {
    /// Parsed 32-bit IPv4 address.
    pub addr: u32,
    /// Parsed prefix length (`0..=32`).
    pub prefix_len: u8,
}

/// Raw parsed IPv6 CIDR pair `(addr_bits, prefix_len)`.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct ParsedIpv6Cidr {
    /// Parsed 128-bit IPv6 address.
    pub addr: u128,
    /// Parsed prefix length (`0..=128`).
    pub prefix_len: u8,
}

/// Result of reading a sequence of IPv6 16-bit groups (mirrors `read_groups` return tuple).
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct ReadGroupsResult {
    /// Number of 16-bit groups parsed.
    pub count: usize,
    /// `true` if the trailing two groups came from an embedded IPv4 address.
    pub has_ipv4: bool,
}

// ============================================================================
// 2. Recursive-Descent Backtracking Parser (1:1 port of src/parser.rs::Parser)
// ============================================================================

/// ASCII byte-slice backtracking parser for IPv4, IPv6, and CIDR network strings.
@[Copy, Clone, PartialEq, Eq, Debug]
pub struct Parser {
    /// Input ASCII string slice.
    pub s: string,
    /// Current byte cursor position.
    pub pos: usize,

    /// Creates a new `Parser` positioned at byte 0 of `s`.
    pub static fn new(s: string): Parser {
        return Parser{ s: s, pos: 0 };
    }

    /// Returns `true` if the cursor has reached the end of the input.
    pub fn isEof(): bool {
        return _.pos >= _.s.len;
    }

    /// Reads the next byte and advances the cursor, or returns `null` at EOF.
    pub fn readChar(*_): u8? {
        if (_.isEof()) {
            return null;
        }
        const b = _.s[_.pos];
        _.pos += 1;
        return b;
    }

    /// Advances and returns `c` iff the next byte equals `c`, otherwise leaves cursor unchanged.
    pub fn readGivenChar(*_, c: u8): u8? {
        if (_.isEof() || _.s[_.pos] != c) {
            return null;
        }
        _.pos += 1;
        return c;
    }

    /// Parses a single digit in `radix` (10 or 16) and advances cursor, or returns `null`.
    pub fn readDigit(*_, radix: u8): u8? {
        if (_.isEof()) {
            return null;
        }
        const c = _.s[_.pos];
        if (c >= 48 && c <= 57) { // '0'..'9'
            _.pos += 1;
            return c - 48;
        }
        if (radix > 10 && c >= 97 && c < 97 + (radix - 10)) { // 'a'..'f'
            _.pos += 1;
            return (c - 97) + 10;
        }
        if (radix > 10 && c >= 65 && c < 65 + (radix - 10)) { // 'A'..'F'
            _.pos += 1;
            return (c - 65) + 10;
        }
        return null;
    }

    /// Reads an unsigned integer in `radix` with at most `max_digits` digits and value `< upto`.
    /// Restores cursor atomically on failure.
    pub fn readNumber(*_, radix: u8, max_digits: u32, upto: u32, reject_leading_zero: bool): u32? {
        const saved = _.pos;
        let r: u32 = 0;
        let digit_count: u32 = 0;
        let first_digit: u8 = 0;
        while (true) {
            const d_opt = _.readDigit(radix);
            if (d_opt == null) {
                if (digit_count == 0) {
                    _.pos = saved;
                    return null;
                }
                if (reject_leading_zero && digit_count > 1 && first_digit == 0) {
                    _.pos = saved;
                    return null;
                }
                return r;
            }
            const d = d_opt ?? 0;
            if (digit_count == 0) {
                first_digit = d;
            }
            r = r * (radix as u32) + (d as u32);
            digit_count += 1;
            if (digit_count > max_digits || r >= upto) {
                _.pos = saved;
                return null;
            }
        }
        return null;
    }

    /// Reads a dotted-quad IPv4 address (`a.b.c.d`), restoring cursor atomically on failure.
    pub fn readIpv4Addr(*_): Ipv4Addr? {
        const saved = _.pos;
        let bs: [4]u8 = [0, 0, 0, 0];
        let i: usize = 0;
        while (i < 4) {
            if (i != 0 && _.readGivenChar(46) == null) { // '.'
                _.pos = saved;
                return null;
            }
            const oct_opt = _.readNumber(10, 3, 256, true);
            if (oct_opt == null) {
                _.pos = saved;
                return null;
            }
            bs[i] = (oct_opt ?? 0) as u8;
            i += 1;
        }
        return Ipv4Addr.new(bs[0], bs[1], bs[2], bs[3]);
    }

    /// Reads up to `limit` colon-separated IPv6 16-bit groups (or an embedded IPv4 tail).
    fn readGroups(*_, groups: *[8]u16, limit: usize): ReadGroupsResult {
        let i: usize = 0;
        while (i < limit) {
            if (i + 1 < limit) {
                const saved_v4 = _.pos;
                let can_try_v4: bool = true;
                if (i != 0 && _.readGivenChar(58) == null) { // ':'
                    can_try_v4 = false;
                }
                if (can_try_v4) {
                    const v4_opt = _.readIpv4Addr();
                    if (v4_opt != null) {
                        const octets = (v4_opt ?? unreachable).octets();
                        groups.*[i] = ((octets[0] as u16) << 8) | (octets[1] as u16);
                        groups.*[i + 1] = ((octets[2] as u16) << 8) | (octets[3] as u16);
                        return ReadGroupsResult{ count: i + 2, has_ipv4: true };
                    }
                }
                _.pos = saved_v4;
            }

            const saved_g = _.pos;
            if (i != 0 && _.readGivenChar(58) == null) { // ':'
                _.pos = saved_g;
                return ReadGroupsResult{ count: i, has_ipv4: false };
            }
            const g_opt = _.readNumber(16, 4, 65536, false);
            if (g_opt == null) {
                _.pos = saved_g;
                return ReadGroupsResult{ count: i, has_ipv4: false };
            }
            groups.*[i] = (g_opt ?? 0) as u16;
            i += 1;
        }
        return ReadGroupsResult{ count: i, has_ipv4: false };
    }

    /// Reads an IPv6 address (supporting `::` zero-compression and embedded IPv4 suffix).
    /// Restores cursor atomically on failure.
    pub fn readIpv6Addr(*_): Ipv6Addr? {
        const saved = _.pos;
        let head: [8]u16 = [0, 0, 0, 0, 0, 0, 0, 0];
        const head_res = _.readGroups(*head, 8);

        if (head_res.count == 8) {
            return Ipv6Addr.new(
                head[0], head[1], head[2], head[3],
                head[4], head[5], head[6], head[7],
            );
        }

        // Embedded IPv4 part is not allowed before `::`
        if (head_res.has_ipv4) {
            _.pos = saved;
            return null;
        }

        // Must have `::` when fewer than 8 groups were read
        if (_.readGivenChar(58) == null || _.readGivenChar(58) == null) {
            _.pos = saved;
            return null;
        }

        let tail: [8]u16 = [0, 0, 0, 0, 0, 0, 0, 0];
        const tail_res = _.readGroups(*tail, 8 - head_res.count);
        if (head_res.count + tail_res.count > 8) {
            _.pos = saved;
            return null;
        }

        let gs: [8]u16 = [0, 0, 0, 0, 0, 0, 0, 0];
        let hi: usize = 0;
        while (hi < head_res.count) {
            gs[hi] = head[hi];
            hi += 1;
        }
        const tail_offset = 8 - tail_res.count;
        let ti: usize = 0;
        while (ti < tail_res.count) {
            gs[tail_offset + ti] = tail[ti];
            ti += 1;
        }
        return Ipv6Addr.new(gs[0], gs[1], gs[2], gs[3], gs[4], gs[5], gs[6], gs[7]);
    }

    /// Reads an IPv4 CIDR string (`a.b.c.d/prefix`), restoring cursor atomically on failure.
    pub fn readIpv4NetRaw(*_): ParsedIpv4Cidr? {
        const saved = _.pos;
        const ip_opt = _.readIpv4Addr();
        if (ip_opt == null) {
            _.pos = saved;
            return null;
        }
        if (_.readGivenChar(47) == null) { // '/'
            _.pos = saved;
            return null;
        }
        const pfx_opt = _.readNumber(10, 2, 33, true);
        if (pfx_opt == null) {
            _.pos = saved;
            return null;
        }
        return ParsedIpv4Cidr{
            addr: (ip_opt ?? unreachable).bits,
            prefix_len: (pfx_opt ?? 0) as u8,
        };
    }

    /// Reads an IPv6 CIDR string (`xxxx::/prefix`), restoring cursor atomically on failure.
    pub fn readIpv6NetRaw(*_): ParsedIpv6Cidr? {
        const saved = _.pos;
        const ip_opt = _.readIpv6Addr();
        if (ip_opt == null) {
            _.pos = saved;
            return null;
        }
        if (_.readGivenChar(47) == null) { // '/'
            _.pos = saved;
            return null;
        }
        const pfx_opt = _.readNumber(10, 3, 129, true);
        if (pfx_opt == null) {
            _.pos = saved;
            return null;
        }
        return ParsedIpv6Cidr{
            addr: (ip_opt ?? unreachable).bits,
            prefix_len: (pfx_opt ?? 0) as u8,
        };
    }
}

// ============================================================================
// 3. Public Parse Functions (Preserving `parseIpv4` Exact Signature)
// ============================================================================

/// Parses a dotted-quad IPv4 address string into a big-endian `u32`, or `null` if invalid.
pub fn parseIpv4(s: string): u32? {
    let p = Parser.new(s);
    const addr = p.readIpv4Addr();
    if (addr == null || !p.isEof()) {
        return null;
    }
    return (addr ?? unreachable).bits;
}

/// Parses an IPv6 address string (with optional `::` compression and embedded IPv4) into `u128`.
pub fn parseIpv6(s: string): u128? {
    let p = Parser.new(s);
    const addr = p.readIpv6Addr();
    if (addr == null || !p.isEof()) {
        return null;
    }
    return (addr ?? unreachable).bits;
}

/// Parses either an IPv4 or IPv6 address string into an `IpAddr`.
pub fn parseIpAddr(s: string): IpAddr? {
    const v4 = parseIpv4(s);
    if (v4 != null) {
        return IpAddr.fromV4(Ipv4Addr.fromBits(v4 ?? 0));
    }
    const v6 = parseIpv6(s);
    if (v6 != null) {
        return IpAddr.fromV6(Ipv6Addr.fromBits(v6 ?? 0));
    }
    return null;
}

/// Parses an IPv4 CIDR string (`a.b.c.d/len`) ensuring the entire string is consumed.
pub fn parseIpv4CidrRaw(s: string): ParsedIpv4Cidr? {
    let p = Parser.new(s);
    const res = p.readIpv4NetRaw();
    if (res == null || !p.isEof()) {
        return null;
    }
    return res;
}

/// Parses an IPv6 CIDR string (`xxxx::/len`) ensuring the entire string is consumed.
pub fn parseIpv6CidrRaw(s: string): ParsedIpv6Cidr? {
    let p = Parser.new(s);
    const res = p.readIpv6NetRaw();
    if (res == null || !p.isEof()) {
        return null;
    }
    return res;
}

// ============================================================================
// 4. Zero-Allocation IPv4 & IPv6 Formatting (Preserving `formatIpv4` Signature)
// ============================================================================

/// Writes an unsigned 8-bit integer in decimal to `out[pos..]`, returning the new cursor.
pub fn ipnWriteU8Dec(v: u8, out: []u8, pos: usize): usize {
    let p: usize = pos;
    if (v >= 100) {
        const d2: u8 = v / 100;
        const rem2: u8 = v % 100;
        const d1: u8 = rem2 / 10;
        const d0: u8 = rem2 % 10;
        if (p < out.len) { out[p] = 48 + d2; p += 1; }
        if (p < out.len) { out[p] = 48 + d1; p += 1; }
        if (p < out.len) { out[p] = 48 + d0; p += 1; }
        return p;
    }
    if (v >= 10) {
        const d1: u8 = v / 10;
        const d0: u8 = v % 10;
        if (p < out.len) { out[p] = 48 + d1; p += 1; }
        if (p < out.len) { out[p] = 48 + d0; p += 1; }
        return p;
    }
    if (p < out.len) { out[p] = 48 + v; p += 1; }
    return p;
}

/// Writes a 16-bit integer in lowercase minimal hexadecimal (no leading zeros) to `out[pos..]`.
pub fn ipnWriteU16Hex(v: u16, out: []u8, pos: usize): usize {
    let p: usize = pos;
    if (v == 0) {
        if (p < out.len) { out[p] = 48; p += 1; }
        return p;
    }
    let digits: [4]u8 = [0, 0, 0, 0];
    let n: usize = 0;
    let cur = v;
    while (cur > 0) {
        const nib: u8 = (cur & 15) as u8;
        digits[n] = if (nib < 10) { 48 + nib } else { 87 + nib }; // '0'..'9' / 'a'..'f'
        n += 1;
        cur = cur >> 4;
    }
    while (n > 0) {
        n -= 1;
        if (p < out.len) {
            out[p] = digits[n];
            p += 1;
        }
    }
    return p;
}

/// Formats a 32-bit IPv4 address as dotted-quad ASCII into `out`, returning bytes written.
pub fn formatIpv4(ip: u32, out: []u8): usize {
    const o0: u8 = ((ip >> 24) & 255) as u8;
    const o1: u8 = ((ip >> 16) & 255) as u8;
    const o2: u8 = ((ip >> 8) & 255) as u8;
    const o3: u8 = (ip & 255) as u8;

    let p: usize = 0;
    p = ipnWriteU8Dec(o0, out, p);
    if (p < out.len) { out[p] = 46; p += 1; }
    p = ipnWriteU8Dec(o1, out, p);
    if (p < out.len) { out[p] = 46; p += 1; }
    p = ipnWriteU8Dec(o2, out, p);
    if (p < out.len) { out[p] = 46; p += 1; }
    p = ipnWriteU8Dec(o3, out, p);
    return p;
}

/// Formats a 128-bit IPv6 address into `out` using canonical RFC 5952 `::` zero-run compression.
pub fn formatIpv6(ip: u128, out: []u8): usize {
    const segs = Ipv6Addr.fromBits(ip).segments();

    // Find the longest run of consecutive zero segments (length >= 2)
    let best_start: usize = 8;
    let best_len: usize = 0;
    let cur_start: usize = 0;
    let cur_len: usize = 0;
    let i: usize = 0;
    while (i < 8) {
        if (segs[i] == 0) {
            if (cur_len == 0) {
                cur_start = i;
            }
            cur_len += 1;
            if (cur_len > best_len) {
                best_len = cur_len;
                best_start = cur_start;
            }
        } else {
            cur_len = 0;
        }
        i += 1;
    }
    if (best_len < 2) {
        best_start = 8;
        best_len = 0;
    }

    let p: usize = 0;
    let idx: usize = 0;
    while (idx < 8) {
        if (idx == best_start && best_len >= 2) {
            if (p < out.len) { out[p] = 58; p += 1; } // ':'
            if (p < out.len) { out[p] = 58; p += 1; } // ':'
            idx += best_len;
            continue;
        }
        if (idx > 0 && !(idx == best_start + best_len && best_len >= 2)) {
            if (p < out.len) { out[p] = 58; p += 1; } // ':'
        }
        p = ipnWriteU16Hex(segs[idx], out, p);
        idx += 1;
    }
    return p;
}

/// Formats an `IpAddr` (IPv4 or IPv6) into `out`, returning bytes written.
pub fn formatIpAddr(ip: IpAddr, out: []u8): usize {
    if (ip.kind == IpAddrKind.V4) {
        return formatIpv4(ip.v4.bits, out);
    }
    return formatIpv6(ip.v6.bits, out);
}
