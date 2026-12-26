// Origin: /data/dev/capcode/src/opencode/core/machineLink.cp (CapCode v2.6.0, upstreamed via task-capcode-20261227-cp-ecosystem-upstream-v2 on 2026-12-27)
// lib/security/ssrf.cp — Loopback, Private/Reserved CIDR & URL SSRF Target Validator (`cap:security/ssrf`)
// Zero-allocation IPv4/IPv6/CIDR classifier + anti-smuggling URL & host validator supporting:
//   - Strict outbound SSRF protection (blocks RFC1918, loopback, CGNAT, link-local, cloud metadata,
//     IPv6 ULA/link-local/IPv4-mapped bypasses, octal/hex/decimal/short-form IPv4 obfuscation, `@` userinfo)
//   - Loopback-only guard (for local preview proxies & development tunnels)
//   - Custom allowlist / denylist CIDR rules via `SsrfValidator` (Strict-RAII `~init()`)
// 100% Pure Safe CP (Strict-RAII compliant, zero manual heap allocations).

const std = @import("std");
import { ManagedVec } from "cap:col";

pub err SsrfError {
    OutOfMemory,
    InvalidHost,
    InvalidUrl,
    InvalidPort,
    InvalidIp,
    InvalidCidr,
    SchemeNotAllowed,
    UserinfoNotAllowed,
    LoopbackBlocked,
    PrivateNetworkBlocked,
    LinkLocalBlocked,
    MetadataBlocked,
    MulticastBlocked,
    UnspecifiedBlocked,
    ReservedBlocked,
    NotLoopback,
    HostDenied,
}

/// Network address classification for SSRF policy decisions.
pub enum IpClass: u8 {
    Public = 0,
    Hostname = 1,
    Loopback = 2,
    Private = 3,
    LinkLocal = 4,
    Metadata = 5,
    Unspecified = 6,
    Multicast = 7,
    Reserved = 8,

    fn asStr(): []const u8 {
        return switch (_) {
            .Public => "public",
            .Hostname => "hostname",
            .Loopback => "loopback",
            .Private => "private",
            .LinkLocal => "link_local",
            .Metadata => "metadata",
            .Unspecified => "unspecified",
            .Multicast => "multicast",
            .Reserved => "reserved",
        };
    }

    fn isRestricted(): bool {
        return _ != .Public && _ != .Hostname;
    }
}

/// High-level validation mode for `SsrfPolicy`.
pub enum SsrfPolicyMode: u8 {
    /// Standard outbound HTTP/webhook guard: blocks loopback, private, link-local, metadata, reserved.
    BlockPrivateAndLoopback = 0,
    /// Local preview proxy / tunnel guard: permits ONLY strict loopback targets.
    LoopbackOnly = 1,
    /// Permits RFC 1918 / ULA private LAN targets while still blocking cloud metadata, unspecified, and smuggling.
    AllowPrivate = 2,
}

fn asciiLower(c: u8): u8 {
    if (c >= 'A' && c <= 'Z') return c + 32;
    return c;
}

fn hasNulOrControl(s: []const u8): bool {
    let i: usize = 0;
    while (i < s.len) : (i += 1) {
        const c = s[i];
        if (c <= 0x1F || c == 0x7F) return true;
    }
    return false;
}

fn hasHostSmugglingChars(s: []const u8): bool {
    let i: usize = 0;
    while (i < s.len) : (i += 1) {
        const c = s[i];
        if (c <= 0x20 || c == 0x7F || c == '@' || c == '/' || c == '\\' || c == '?' || c == '#') {
            return true;
        }
    }
    return false;
}

fn hexDigitVal(c: u8): u8? {
    if (c >= '0' && c <= '9') return c - '0';
    if (c >= 'a' && c <= 'f') return c - 'a' + 10;
    if (c >= 'A' && c <= 'F') return c - 'A' + 10;
    return null;
}

fn parseU8Decimal(s: []const u8): u8? {
    if (s.len == 0 || s.len > 3) return null;
    if (s.len > 1 && s[0] == '0') return null;
    let v: u32 = 0;
    let i: usize = 0;
    while (i < s.len) : (i += 1) {
        if (s[i] < '0' || s[i] > '9') return null;
        v = v * 10 + ((s[i] - '0') as u32);
    }
    if (v > 255) return null;
    return v as u8;
}

fn parseU16Decimal(s: []const u8): u16? {
    if (s.len == 0 || s.len > 5) return null;
    let v: u32 = 0;
    let i: usize = 0;
    while (i < s.len) : (i += 1) {
        if (s[i] < '0' || s[i] > '9') return null;
        v = v * 10 + ((s[i] - '0') as u32);
    }
    if (v > 65535) return null;
    return v as u16;
}

fn copyLowerFixed(dst: []u8, src: []const u8): usize? {
    if (src.len > dst.len) return null;
    let i: usize = 0;
    while (i < src.len) : (i += 1) {
        dst[i] = asciiLower(src[i]);
    }
    return src.len;
}

/// Strict IPv4 address (4 canonical decimal octets, rejects octal/hex/short-form).
pub struct Ipv4Addr {
    pub octets: [4]u8 = [0, 0, 0, 0],

    pub static fn fromOctets(a: u8, b: u8, c: u8, d: u8): Ipv4Addr {
        return Ipv4Addr{ octets: [a, b, c, d] };
    }

    pub static fn fromU32(v: u32): Ipv4Addr {
        return Ipv4Addr{
            octets: [
                ((v >> 24) & 0xFF) as u8,
                ((v >> 16) & 0xFF) as u8,
                ((v >> 8) & 0xFF) as u8,
                (v & 0xFF) as u8,
            ],
        };
    }

    pub fn toU32(): u32 {
        return ((_.octets[0] as u32) << 24) |
            ((_.octets[1] as u32) << 16) |
            ((_.octets[2] as u32) << 8) |
            (_.octets[3] as u32);
    }

    /// Parses strict dotted-quad IPv4 (`a.b.c.d`, no leading zeros like `0177.0.0.1`).
    pub static fn parseStrict(raw: []const u8): Ipv4Addr? {
        if (raw.len < 7 || raw.len > 15) return null;
        let out: [4]u8 = [0, 0, 0, 0];
        let part: usize = 0;
        let pos: usize = 0;
        while (part < 4) : (part += 1) {
            if (pos >= raw.len) return null;
            const start = pos;
            while (pos < raw.len && raw[pos] != '.') : (pos += 1) {}
            const oct = parseU8Decimal(raw[start..pos]) orelse return null;
            out[part] = oct;
            if (part < 3) {
                if (pos >= raw.len || raw[pos] != '.') return null;
                pos += 1;
            }
        }
        if (pos != raw.len) return null;
        return Ipv4Addr{ octets: out };
    }

    pub fn classify(): IpClass {
        const a = _.octets[0];
        const b = _.octets[1];
        const c = _.octets[2];
        const d = _.octets[3];

        // Cloud metadata endpoints (AWS/GCP/Azure IMDS `169.254.169.254`, ECS `169.254.170.2`, Alibaba `100.100.100.200`)
        if (a == 169 && b == 254 && ((c == 169 && d == 254) || (c == 170 && d == 2))) {
            return IpClass.Metadata;
        }
        if (a == 100 && b == 100 && c == 100 && d == 200) {
            return IpClass.Metadata;
        }
        // 0.0.0.0/8 ("this network" / unspecified)
        if (a == 0) return IpClass.Unspecified;
        // 127.0.0.0/8 (loopback)
        if (a == 127) return IpClass.Loopback;
        // 10.0.0.0/8, 172.16.0.0/12, 192.168.0.0/16 (RFC 1918), 100.64.0.0/10 (RFC 6598 CGNAT)
        if (a == 10) return IpClass.Private;
        if (a == 172 && b >= 16 && b <= 31) return IpClass.Private;
        if (a == 192 && b == 168) return IpClass.Private;
        if (a == 100 && b >= 64 && b <= 127) return IpClass.Private;
        // 169.254.0.0/16 (RFC 3927 link-local)
        if (a == 169 && b == 254) return IpClass.LinkLocal;
        // 224.0.0.0/4 (multicast)
        if (a >= 224 && a <= 239) return IpClass.Multicast;
        // 240.0.0.0/4 (reserved + broadcast 255.255.255.255)
        if (a >= 240) return IpClass.Reserved;
        // Benchmarking / documentation / IETF protocol assignments
        if (a == 192 && b == 0 && (c == 0 || c == 2)) return IpClass.Reserved;
        if (a == 198 && (b == 18 || b == 19)) return IpClass.Reserved;
        if (a == 198 && b == 51 && c == 100) return IpClass.Reserved;
        if (a == 203 && b == 0 && c == 113) return IpClass.Reserved;

        return IpClass.Public;
    }
}

/// IPv4 CIDR block (`a.b.c.d/prefix`).
pub struct Ipv4Cidr {
    pub network: u32 = 0,
    pub prefix_len: u8 = 0,

    pub static fn init(ip: Ipv4Addr, prefix_len: u8): Ipv4Cidr? {
        if (prefix_len > 32) return null;
        const mask = ipv4PrefixMask(prefix_len);
        return Ipv4Cidr{
            network: ip.toU32() & mask,
            prefix_len: prefix_len,
        };
    }

    pub static fn parse(raw: []const u8): Ipv4Cidr? {
        const slash = std.mem.indexOfScalar(u8, raw, '/') orelse return null;
        const ip = Ipv4Addr.parseStrict(raw[0..slash]) orelse return null;
        const pfx = parseU8Decimal(raw[slash + 1 ..]) orelse return null;
        return Ipv4Cidr.init(ip, pfx);
    }

    pub fn contains(ip: Ipv4Addr): bool {
        const mask = ipv4PrefixMask(_.prefix_len);
        return (ip.toU32() & mask) == _.network;
    }
}

fn ipv4PrefixMask(prefix_len: u8): u32 {
    if (prefix_len == 0) return 0;
    if (prefix_len >= 32) return 0xFFFFFFFF;
    const shift: u5 = @intCast(32 - prefix_len);
    return (~@as(u32, 0)) << shift;
}

/// RFC 4291 IPv6 address parser & classifier (handles `::`, brackets, and IPv4-mapped `::ffff:x.y.z.w`).
pub struct Ipv6Addr {
    pub bytes: [16]u8 = [0; 16],

    pub static fn parse(raw_in: []const u8): Ipv6Addr? {
        let s = raw_in;
        if (s.len >= 2 && s[0] == '[' && s[s.len - 1] == ']') {
            s = s[1 .. s.len - 1];
        }
        if (s.len < 2 || s.len > 45) return null;

        // Strip optional zone ID? Reject zone IDs in SSRF host strings to avoid parser discrepancies.
        if (std.mem.indexOfScalar(u8, s, '%') != null) return null;

        let groups: [8]u16 = [0; 8];
        let head_count: usize = 0;
        let tail: [8]u16 = [0; 8];
        let tail_count: usize = 0;
        let seen_double_colon = false;

        let pos: usize = 0;
        if (s[0] == ':') {
            if (s.len < 2 || s[1] != ':') return null;
            seen_double_colon = true;
            pos = 2;
        }

        while (pos < s.len) {
            if (head_count + tail_count >= 8) return null;

            // Check for embedded dotted-quad IPv4 suffix (e.g. `::ffff:127.0.0.1`).
            const rem = s[pos..];
            if (std.mem.indexOfScalar(u8, rem, ':') == null && std.mem.indexOfScalar(u8, rem, '.') != null) {
                const v4 = Ipv4Addr.parseStrict(rem) orelse return null;
                if (head_count + tail_count + 2 > 8) return null;
                const hi: u16 = ((v4.octets[0] as u16) << 8) | (v4.octets[1] as u16);
                const lo: u16 = ((v4.octets[2] as u16) << 8) | (v4.octets[3] as u16);
                if (seen_double_colon) {
                    tail[tail_count] = hi;
                    tail[tail_count + 1] = lo;
                    tail_count += 2;
                } else {
                    groups[head_count] = hi;
                    groups[head_count + 1] = lo;
                    head_count += 2;
                }
                pos = s.len;
                break;
            }

            let val: u16 = 0;
            let digits: usize = 0;
            while (pos < s.len && s[pos] != ':') : (pos += 1) {
                const d = hexDigitVal(s[pos]) orelse return null;
                digits += 1;
                if (digits > 4) return null;
                val = (val << 4) | (d as u16);
            }
            if (digits == 0) return null;

            if (seen_double_colon) {
                tail[tail_count] = val;
                tail_count += 1;
            } else {
                groups[head_count] = val;
                head_count += 1;
            }

            if (pos < s.len) {
                if (s[pos] != ':') return null;
                pos += 1;
                if (pos == s.len) return null; // trailing single ':'
                if (s[pos] == ':') {
                    if (seen_double_colon) return null; // second '::'
                    seen_double_colon = true;
                    pos += 1;
                    if (pos == s.len) break;
                }
            }
        }

        if (!seen_double_colon && head_count != 8) return null;
        if (seen_double_colon && head_count + tail_count >= 8) return null;

        let final_groups: [8]u16 = [0; 8];
        let gi: usize = 0;
        while (gi < head_count) : (gi += 1) {
            final_groups[gi] = groups[gi];
        }
        const tail_start = 8 - tail_count;
        let ti: usize = 0;
        while (ti < tail_count) : (ti += 1) {
            final_groups[tail_start + ti] = tail[ti];
        }

        let out = Ipv6Addr{};
        let bi: usize = 0;
        while (bi < 8) : (bi += 1) {
            out.bytes[bi * 2] = ((final_groups[bi] >> 8) & 0xFF) as u8;
            out.bytes[bi * 2 + 1] = (final_groups[bi] & 0xFF) as u8;
        }
        return out;
    }

    /// Extracts the underlying IPv4 address if this IPv6 address is IPv4-mapped (`::ffff:0:0/96`)
    /// or NAT64 well-known prefix (`64:ff9b::/96`).
    pub fn toEmbeddedIpv4(): Ipv4Addr? {
        // Check ::ffff:a.b.c.d
        let mapped = true;
        let i: usize = 0;
        while (i < 10) : (i += 1) {
            if (_.bytes[i] != 0) {
                mapped = false;
                break;
            }
        }
        if (mapped && _.bytes[10] == 0xFF && _.bytes[11] == 0xFF) {
            return Ipv4Addr.fromOctets(_.bytes[12], _.bytes[13], _.bytes[14], _.bytes[15]);
        }
        // Check 64:ff9b::/96
        if (_.bytes[0] == 0x00 && _.bytes[1] == 0x64 && _.bytes[2] == 0xFF && _.bytes[3] == 0x9B) {
            let zeros = true;
            let j: usize = 4;
            while (j < 12) : (j += 1) {
                if (_.bytes[j] != 0) {
                    zeros = false;
                    break;
                }
            }
            if (zeros) {
                return Ipv4Addr.fromOctets(_.bytes[12], _.bytes[13], _.bytes[14], _.bytes[15]);
            }
        }
        return null;
    }

    pub fn classify(): IpClass {
        if (v4 := _.toEmbeddedIpv4()) {
            return v4.classify();
        }

        // Check all zeros `::` and loopback `::1`
        let all_zero_prefix = true;
        let i: usize = 0;
        while (i < 15) : (i += 1) {
            if (_.bytes[i] != 0) {
                all_zero_prefix = false;
                break;
            }
        }
        if (all_zero_prefix) {
            if (_.bytes[15] == 0) return IpClass.Unspecified;
            if (_.bytes[15] == 1) return IpClass.Loopback;
        }

        // AWS IPv6 IMDS `fd00:ec2::254`
        if (_.bytes[0] == 0xFD && _.bytes[1] == 0x00 && _.bytes[2] == 0x0E && _.bytes[3] == 0xC2 &&
            _.bytes[14] == 0x02 && _.bytes[15] == 0x54)
        {
            return IpClass.Metadata;
        }

        // ULA `fc00::/7`
        if ((_.bytes[0] & 0xFE) == 0xFC) return IpClass.Private;
        // Link-local `fe80::/10`
        if (_.bytes[0] == 0xFE && (_.bytes[1] & 0xC0) == 0x80) return IpClass.LinkLocal;
        // Multicast `ff00::/8`
        if (_.bytes[0] == 0xFF) return IpClass.Multicast;
        // Discard `100::/64` & documentation `2001:db8::/32`
        if (_.bytes[0] == 0x01 && _.bytes[1] == 0x00 && _.bytes[2] == 0x00 && _.bytes[3] == 0x00) {
            return IpClass.Reserved;
        }
        if (_.bytes[0] == 0x20 && _.bytes[1] == 0x01 && _.bytes[2] == 0x0D && _.bytes[3] == 0xB8) {
            return IpClass.Reserved;
        }

        return IpClass.Public;
    }
}

/// IPv6 CIDR block (`addr/prefix`).
pub struct Ipv6Cidr {
    pub bytes: [16]u8 = [0; 16],
    pub prefix_len: u8 = 0,

    pub static fn init(ip: Ipv6Addr, prefix_len: u8): Ipv6Cidr? {
        if (prefix_len > 128) return null;
        return Ipv6Cidr{
            bytes: ip.bytes,
            prefix_len: prefix_len,
        };
    }

    pub static fn parse(raw: []const u8): Ipv6Cidr? {
        const slash = std.mem.indexOfScalar(u8, raw, '/') orelse return null;
        const ip = Ipv6Addr.parse(raw[0..slash]) orelse return null;
        const pfx = parseU8Decimal(raw[slash + 1 ..]) orelse return null;
        return Ipv6Cidr.init(ip, pfx);
    }

    pub fn contains(ip: Ipv6Addr): bool {
        const full_bytes: usize = (_.prefix_len / 8) as usize;
        const rem_bits: u8 = _.prefix_len % 8;
        let i: usize = 0;
        while (i < full_bytes) : (i += 1) {
            if (ip.bytes[i] != _.bytes[i]) return false;
        }
        if (rem_bits > 0 && full_bytes < 16) {
            const shift: u3 = @intCast(8 - rem_bits);
            const mask: u8 = (~@as(u8, 0)) << shift;
            if ((ip.bytes[full_bytes] & mask) != (_.bytes[full_bytes] & mask)) return false;
        }
        return true;
    }
}

/// Detects obfuscated/ambiguous IPv4 representations (`0177.0.0.1`, `0x7f000001`, `2130706433`, `127.1`).
pub fn isObfuscatedIpv4Host(lower_host: []const u8): bool {
    if (lower_host.len == 0) return false;
    // Pure decimal integer IP (e.g. `2130706433`)
    let all_digits = true;
    let i: usize = 0;
    while (i < lower_host.len) : (i += 1) {
        if (lower_host[i] < '0' || lower_host[i] > '9') {
            all_digits = false;
            break;
        }
    }
    if (all_digits) return true;

    // Hex integer IP (`0x7f000001`)
    if (lower_host.len > 2 && lower_host[0] == '0' && lower_host[1] == 'x') {
        let all_hex = true;
        let hi: usize = 2;
        while (hi < lower_host.len) : (hi += 1) {
            if (hexDigitVal(lower_host[hi]) == null) {
                all_hex = false;
                break;
            }
        }
        if (all_hex) return true;
    }

    // Dotted numeric labels with fewer than 4 parts (`127.1`, `127.0.1`) or octal/hex octets (`0177.0.0.1`, `0x7f.0.0.1`)
    let parts: usize = 0;
    let all_numeric_parts = true;
    let has_weird_octet = false;
    let pos: usize = 0;
    while (pos <= lower_host.len) {
        const start = pos;
        while (pos < lower_host.len && lower_host[pos] != '.') : (pos += 1) {}
        const seg = lower_host[start..pos];
        if (seg.len == 0) {
            all_numeric_parts = false;
            break;
        }
        parts += 1;
        if (seg.len > 2 && seg[0] == '0' && seg[1] == 'x') {
            has_weird_octet = true;
            let k: usize = 2;
            while (k < seg.len) : (k += 1) {
                if (hexDigitVal(seg[k]) == null) {
                    all_numeric_parts = false;
                    break;
                }
            }
        } else {
            if (seg.len > 1 && seg[0] == '0') has_weird_octet = true;
            let k: usize = 0;
            while (k < seg.len) : (k += 1) {
                if (seg[k] < '0' || seg[k] > '9') {
                    all_numeric_parts = false;
                    break;
                }
            }
        }
        if (!all_numeric_parts) break;
        if (pos == lower_host.len) break;
        pos += 1;
    }
    if (all_numeric_parts && (parts != 4 || has_weird_octet)) {
        return true;
    }
    return false;
}

/// Strictly validates that `raw_host` resolves ONLY to a loopback address (`localhost`, `127.0.0.0/8`, `::1`, `[::1]`, `0:0:0:0:0:0:0:1`).
/// Blocks SSRF targets (cloud metadata, RFC1918, `0.0.0.0`, public hosts, IPv6 link-local/ULA, userinfo `@`, and obfuscated IPs).
pub fn isLoopbackHost(raw_host: []const u8): bool {
    if (raw_host.len == 0 || raw_host.len > 253) return false;
    if (hasHostSmugglingChars(raw_host)) return false;

    let lower_buf: [256]u8 = [0; 256];
    const len = copyLowerFixed(lower_buf[0..], raw_host) orelse return false;
    const host = lower_buf[0..len];

    if (std.mem.eql(u8, host, "localhost")) return true;
    if (v4 := Ipv4Addr.parseStrict(host)) {
        return v4.classify() == IpClass.Loopback;
    }
    if (v6 := Ipv6Addr.parse(host)) {
        return v6.classify() == IpClass.Loopback;
    }
    return false;
}

/// Classifies a host string (IPv4, IPv6, metadata/localhost DNS name, or public hostname).
pub fn classifyHost(raw_host: []const u8): IpClass ! SsrfError {
    if (raw_host.len == 0 || raw_host.len > 253) return SsrfError.InvalidHost;
    if (hasHostSmugglingChars(raw_host)) return SsrfError.InvalidHost;

    let lower_buf: [256]u8 = [0; 256];
    const len = copyLowerFixed(lower_buf[0..], raw_host) orelse return SsrfError.InvalidHost;
    let host = lower_buf[0..len];

    // Strip single trailing FQDN dot for hostname comparisons (`localhost.` -> `localhost`)
    if (host.len > 1 && host[host.len - 1] == '.') {
        host = host[0 .. host.len - 1];
    }

    if (std.mem.eql(u8, host, "localhost") || std.mem.endsWith(u8, host, ".localhost")) {
        return IpClass.Loopback;
    }
    if (std.mem.eql(u8, host, "metadata.google.internal") ||
        std.mem.eql(u8, host, "metadata.goog") ||
        std.mem.eql(u8, host, "instance-data"))
    {
        return IpClass.Metadata;
    }
    if (std.mem.endsWith(u8, host, ".local") || std.mem.endsWith(u8, host, ".internal")) {
        return IpClass.Private;
    }

    if (v4 := Ipv4Addr.parseStrict(host)) {
        return v4.classify();
    }
    if (v6 := Ipv6Addr.parse(host)) {
        return v6.classify();
    }
    if (isObfuscatedIpv4Host(host)) {
        return SsrfError.InvalidHost;
    }
    return IpClass.Hostname;
}

/// Returns `true` if `raw_host` is loopback, RFC1918 private, CGNAT, link-local, metadata, unspecified, multicast, reserved, or obfuscated.
pub fn isPrivateOrReservedIp(raw_host: []const u8): bool {
    const cls = classifyHost(raw_host) catch return true;
    return cls.isRestricted();
}

/// Parsed URL target components produced by `SsrfPolicy.validateUrl` / `SsrfValidator.validateUrl`.
pub struct ParsedTargetUrl {
    pub scheme_buf: [16]u8 = [0; 16],
    pub scheme_len: usize = 0,
    pub host_buf: [256]u8 = [0; 256],
    pub host_len: usize = 0,
    pub port: u16 = 0,
    pub ip_class: IpClass = IpClass.Hostname,

    pub fn schemeSlice(): []const u8 {
        return _.scheme_buf[0.._.scheme_len];
    }

    pub fn hostSlice(): []const u8 {
        return _.host_buf[0.._.host_len];
    }
}

/// Stateless SSRF target validation policy.
pub struct SsrfPolicy {
    pub mode: SsrfPolicyMode = SsrfPolicyMode.BlockPrivateAndLoopback,
    pub allow_http: bool = true,
    pub allow_https: bool = true,
    pub allow_userinfo: bool = false,
    pub require_non_zero_port: bool = true,

    /// Standard strict outbound SSRF policy (blocks loopback, private, link-local, metadata, reserved).
    pub static fn strictOutbound(): SsrfPolicy {
        return SsrfPolicy{
            mode: SsrfPolicyMode.BlockPrivateAndLoopback,
            allow_http: true,
            allow_https: true,
            allow_userinfo: false,
        };
    }

    /// Strict HTTPS-only outbound SSRF policy.
    pub static fn strictHttpsOnly(): SsrfPolicy {
        return SsrfPolicy{
            mode: SsrfPolicyMode.BlockPrivateAndLoopback,
            allow_http: false,
            allow_https: true,
            allow_userinfo: false,
        };
    }

    /// Loopback-only guard for local preview proxies and tunnel routers.
    pub static fn loopbackOnly(): SsrfPolicy {
        return SsrfPolicy{
            mode: SsrfPolicyMode.LoopbackOnly,
            allow_http: true,
            allow_https: true,
            allow_userinfo: false,
        };
    }

    /// Validates a bare host string against this policy and returns its `IpClass`.
    pub fn validateHost(raw_host: []const u8): IpClass ! SsrfError {
        const cls = classifyHost(raw_host)?;
        switch (_.mode) {
            .LoopbackOnly => {
                if (cls != IpClass.Loopback) return SsrfError.NotLoopback;
                return cls;
            },
            .BlockPrivateAndLoopback => {
                return switch (cls) {
                    .Public, .Hostname => cls,
                    .Loopback => SsrfError.LoopbackBlocked,
                    .Private => SsrfError.PrivateNetworkBlocked,
                    .LinkLocal => SsrfError.LinkLocalBlocked,
                    .Metadata => SsrfError.MetadataBlocked,
                    .Unspecified => SsrfError.UnspecifiedBlocked,
                    .Multicast => SsrfError.MulticastBlocked,
                    .Reserved => SsrfError.ReservedBlocked,
                };
            },
            .AllowPrivate => {
                return switch (cls) {
                    .Public, .Hostname, .Private => cls,
                    .Loopback => SsrfError.LoopbackBlocked,
                    .LinkLocal => SsrfError.LinkLocalBlocked,
                    .Metadata => SsrfError.MetadataBlocked,
                    .Unspecified => SsrfError.UnspecifiedBlocked,
                    .Multicast => SsrfError.MulticastBlocked,
                    .Reserved => SsrfError.ReservedBlocked,
                };
            },
        }
    }

    /// Parses and validates an `http://` or `https://` target URL against SSRF and smuggling guards.
    pub fn validateUrl(raw_url: []const u8): ParsedTargetUrl ! SsrfError {
        if (raw_url.len < 8 || hasNulOrControl(raw_url)) return SsrfError.InvalidUrl;
        const sep = std.mem.indexOf(u8, raw_url, "://") orelse return SsrfError.InvalidUrl;
        const raw_scheme = raw_url[0..sep];
        if (raw_scheme.len == 0 || raw_scheme.len > 16) return SsrfError.SchemeNotAllowed;

        let scheme_buf: [16]u8 = [0; 16];
        const scheme_len = copyLowerFixed(scheme_buf[0..], raw_scheme) orelse return SsrfError.SchemeNotAllowed;
        const scheme = scheme_buf[0..scheme_len];

        let default_port: u16 = 0;
        if (std.mem.eql(u8, scheme, "http")) {
            if (!_.allow_http) return SsrfError.SchemeNotAllowed;
            default_port = 80;
        } else if (std.mem.eql(u8, scheme, "https")) {
            if (!_.allow_https) return SsrfError.SchemeNotAllowed;
            default_port = 443;
        } else {
            return SsrfError.SchemeNotAllowed;
        }

        const after_scheme = raw_url[sep + 3 ..];
        let auth_end: usize = after_scheme.len;
        let i: usize = 0;
        while (i < after_scheme.len) : (i += 1) {
            const c = after_scheme[i];
            if (c == '/' || c == '?' || c == '#') {
                auth_end = i;
                break;
            }
            if (c == '\\') return SsrfError.InvalidUrl;
        }
        const authority = after_scheme[0..auth_end];
        if (authority.len == 0) return SsrfError.InvalidUrl;

        // Reject userinfo (`user:pass@host`) unless explicitly allowed.
        let hostport = authority;
        if (at_idx := std.mem.indexOfScalar(u8, authority, '@')) {
            if (!_.allow_userinfo) return SsrfError.UserinfoNotAllowed;
            hostport = authority[at_idx + 1 ..];
            if (std.mem.indexOfScalar(u8, hostport, '@') != null) return SsrfError.InvalidUrl;
        }

        let host_slice: []const u8 = "";
        let port: u16 = default_port;

        if (hostport.len == 0) return SsrfError.InvalidHost;
        if (hostport[0] == '[') {
            const close_bracket = std.mem.indexOfScalar(u8, hostport, ']') orelse return SsrfError.InvalidHost;
            host_slice = hostport[0 .. close_bracket + 1];
            const rest = hostport[close_bracket + 1 ..];
            if (rest.len > 0) {
                if (rest[0] != ':') return SsrfError.InvalidUrl;
                const p = parseU16Decimal(rest[1..]) orelse return SsrfError.InvalidPort;
                if (_.require_non_zero_port && p == 0) return SsrfError.InvalidPort;
                port = p;
            }
        } else {
            if (colon := std.mem.lastIndexOfScalar(u8, hostport, ':')) {
                host_slice = hostport[0..colon];
                const p = parseU16Decimal(hostport[colon + 1 ..]) orelse return SsrfError.InvalidPort;
                if (_.require_non_zero_port && p == 0) return SsrfError.InvalidPort;
                port = p;
            } else {
                host_slice = hostport;
            }
        }

        const cls = _.validateHost(host_slice)?;
        let out = ParsedTargetUrl{
            scheme_buf: scheme_buf,
            scheme_len: scheme_len,
            port: port,
            ip_class: cls,
        };
        out.host_len = copyLowerFixed(out.host_buf[0..], host_slice) orelse return SsrfError.InvalidHost;
        return out;
    }
}

/// Stateful SSRF validator supporting custom IPv4/IPv6 CIDR allowlists & denylists with RAII `~init()`.
pub struct SsrfValidator {
    alloc: std.mem.Allocator,
    pub policy: SsrfPolicy = SsrfPolicy.strictOutbound(),
    denied_v4: ManagedVec<Ipv4Cidr>,
    allowed_v4: ManagedVec<Ipv4Cidr>,
    denied_v6: ManagedVec<Ipv6Cidr>,
    allowed_v6: ManagedVec<Ipv6Cidr>,
    active: bool = true,

    pub static fn init(alloc: std.mem.Allocator, policy: SsrfPolicy): SsrfValidator {
        return SsrfValidator{
            alloc: alloc,
            policy: policy,
            denied_v4: ManagedVec<Ipv4Cidr>.init(alloc),
            allowed_v4: ManagedVec<Ipv4Cidr>.init(alloc),
            denied_v6: ManagedVec<Ipv6Cidr>.init(alloc),
            allowed_v6: ManagedVec<Ipv6Cidr>.init(alloc),
            active: true,
        };
    }

    ~init() {
        if (_.active) {
            _.denied_v4.deinit();
            _.allowed_v4.deinit();
            _.denied_v6.deinit();
            _.allowed_v6.deinit();
            _.active = false;
        }
    }

    pub fn deinit(*_) {
        _.~init();
    }

    pub fn addDeniedIpv4Cidr(*_, cidr_str: []const u8): void ! SsrfError {
        const cidr = Ipv4Cidr.parse(cidr_str) orelse return SsrfError.InvalidCidr;
        _.denied_v4.push(cidr) catch return SsrfError.OutOfMemory;
    }

    pub fn addAllowedIpv4Cidr(*_, cidr_str: []const u8): void ! SsrfError {
        const cidr = Ipv4Cidr.parse(cidr_str) orelse return SsrfError.InvalidCidr;
        _.allowed_v4.push(cidr) catch return SsrfError.OutOfMemory;
    }

    pub fn addDeniedIpv6Cidr(*_, cidr_str: []const u8): void ! SsrfError {
        const cidr = Ipv6Cidr.parse(cidr_str) orelse return SsrfError.InvalidCidr;
        _.denied_v6.push(cidr) catch return SsrfError.OutOfMemory;
    }

    pub fn addAllowedIpv6Cidr(*_, cidr_str: []const u8): void ! SsrfError {
        const cidr = Ipv6Cidr.parse(cidr_str) orelse return SsrfError.InvalidCidr;
        _.allowed_v6.push(cidr) catch return SsrfError.OutOfMemory;
    }

    /// Validates a host against custom denylists (highest priority), custom allowlists, and the base `SsrfPolicy`.
    pub fn validateHost(raw_host: []const u8): IpClass ! SsrfError {
        const cls = classifyHost(raw_host)?;

        let lower_buf: [256]u8 = [0; 256];
        const len = copyLowerFixed(lower_buf[0..], raw_host) orelse return SsrfError.InvalidHost;
        const host = lower_buf[0..len];

        if (v4 := Ipv4Addr.parseStrict(host)) {
            for (c of _.denied_v4.asSlice()) {
                if (c.contains(v4)) return SsrfError.HostDenied;
            }
            for (c of _.allowed_v4.asSlice()) {
                if (c.contains(v4)) return cls;
            }
        } else if (v6 := Ipv6Addr.parse(host)) {
            for (c of _.denied_v6.asSlice()) {
                if (c.contains(v6)) return SsrfError.HostDenied;
            }
            if (emb4 := v6.toEmbeddedIpv4()) {
                for (c of _.denied_v4.asSlice()) {
                    if (c.contains(emb4)) return SsrfError.HostDenied;
                }
            }
            for (c of _.allowed_v6.asSlice()) {
                if (c.contains(v6)) return cls;
            }
            if (emb4 := v6.toEmbeddedIpv4()) {
                for (c of _.allowed_v4.asSlice()) {
                    if (c.contains(emb4)) return cls;
                }
            }
        }

        return _.policy.validateHost(raw_host);
    }

    /// Parses and validates a target URL against custom CIDR rules and `policy`.
    pub fn validateUrl(raw_url: []const u8): ParsedTargetUrl ! SsrfError {
        // First parse URL structure via permissive-mode check? No: parse scheme/authority/port cleanly, then run custom CIDR + policy check!
        let parser_policy = SsrfPolicy{
            mode: SsrfPolicyMode.AllowPrivate,
            allow_http: _.policy.allow_http,
            allow_https: _.policy.allow_https,
            allow_userinfo: _.policy.allow_userinfo,
            require_non_zero_port: _.policy.require_non_zero_port,
        };
        // Parse authority manually if target might be loopback/allowed by custom CIDR:
        const parsed_raw = parseUrlParts(raw_url, parser_policy)?;
        const cls = _.validateHost(parsed_raw.hostSlice())?;
        let out = parsed_raw;
        out.ip_class = cls;
        return out;
    }
}

fn parseUrlParts(raw_url: []const u8, pol: SsrfPolicy): ParsedTargetUrl ! SsrfError {
    if (raw_url.len < 8 || hasNulOrControl(raw_url)) return SsrfError.InvalidUrl;
    const sep = std.mem.indexOf(u8, raw_url, "://") orelse return SsrfError.InvalidUrl;
    const raw_scheme = raw_url[0..sep];
    if (raw_scheme.len == 0 || raw_scheme.len > 16) return SsrfError.SchemeNotAllowed;

    let scheme_buf: [16]u8 = [0; 16];
    const scheme_len = copyLowerFixed(scheme_buf[0..], raw_scheme) orelse return SsrfError.SchemeNotAllowed;
    const scheme = scheme_buf[0..scheme_len];

    let default_port: u16 = 0;
    if (std.mem.eql(u8, scheme, "http")) {
        if (!pol.allow_http) return SsrfError.SchemeNotAllowed;
        default_port = 80;
    } else if (std.mem.eql(u8, scheme, "https")) {
        if (!pol.allow_https) return SsrfError.SchemeNotAllowed;
        default_port = 443;
    } else {
        return SsrfError.SchemeNotAllowed;
    }

    const after_scheme = raw_url[sep + 3 ..];
    let auth_end: usize = after_scheme.len;
    let i: usize = 0;
    while (i < after_scheme.len) : (i += 1) {
        const c = after_scheme[i];
        if (c == '/' || c == '?' || c == '#') {
            auth_end = i;
            break;
        }
        if (c == '\\') return SsrfError.InvalidUrl;
    }
    const authority = after_scheme[0..auth_end];
    if (authority.len == 0) return SsrfError.InvalidUrl;

    let hostport = authority;
    if (at_idx := std.mem.indexOfScalar(u8, authority, '@')) {
        if (!pol.allow_userinfo) return SsrfError.UserinfoNotAllowed;
        hostport = authority[at_idx + 1 ..];
        if (std.mem.indexOfScalar(u8, hostport, '@') != null) return SsrfError.InvalidUrl;
    }

    let host_slice: []const u8 = "";
    let port: u16 = default_port;
    if (hostport.len == 0) return SsrfError.InvalidHost;
    if (hostport[0] == '[') {
        const close_bracket = std.mem.indexOfScalar(u8, hostport, ']') orelse return SsrfError.InvalidHost;
        host_slice = hostport[0 .. close_bracket + 1];
        const rest = hostport[close_bracket + 1 ..];
        if (rest.len > 0) {
            if (rest[0] != ':') return SsrfError.InvalidUrl;
            const p = parseU16Decimal(rest[1..]) orelse return SsrfError.InvalidPort;
            if (pol.require_non_zero_port && p == 0) return SsrfError.InvalidPort;
            port = p;
        }
    } else {
        if (colon := std.mem.lastIndexOfScalar(u8, hostport, ':')) {
            host_slice = hostport[0..colon];
            const p = parseU16Decimal(hostport[colon + 1 ..]) orelse return SsrfError.InvalidPort;
            if (pol.require_non_zero_port && p == 0) return SsrfError.InvalidPort;
            port = p;
        } else {
            host_slice = hostport;
        }
    }

    let out = ParsedTargetUrl{
        scheme_buf: scheme_buf,
        scheme_len: scheme_len,
        port: port,
        ip_class: IpClass.Hostname,
    };
    out.host_len = copyLowerFixed(out.host_buf[0..], host_slice) orelse return SsrfError.InvalidHost;
    return out;
}
